// ============================================================
//  ha_client.h – Verbindung zu Home Assistant (REST, ohne Zusatz-Bibliotheken)
//
//  Etagen, Räume und Geräte holen wir mit EINER Anfrage an /api/template:
//  Home Assistant rechnet die Liste selbst aus und schickt nur eine kurze
//  Textliste zurück. Die Uhr liest sie zeilenweise und legt sie im Flash ab
//  (LittleFS), so bleibt der Arbeitsspeicher frei.
//
//  Zeilenformat der Datei /ha_layout.txt:
//    F|etage_id|Name        neue Etage
//    A|raum_id|Name         neuer Raum (gehört zur letzten Etage)
//    E|entity_id|Name       Gerät (gehört zum letzten Raum)
// ============================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <vector>
#include <algorithm>

// Name des Speicherbereichs für die Einstellungen (WLAN, Home-Assistant-Zugang, Startraum).
// Bis Version 0.14 hieß er "nixie"; prefsMigrate() holt die alten Werte beim ersten Start ab.
#define PREFS_NS "clockntrol"
inline void prefsMigrate() {
  Preferences n;
  if (!n.begin(PREFS_NS, false)) return;
  if (n.getBool("mig", false)) { n.end(); return; }
  Preferences o;
  if (o.begin("nixie", true)) {
    static const char* const K[] = {"ssid", "pass", "haurl", "hatoken", "startarea"};
    for (const char* k : K) if (o.isKey(k)) n.putString(k, o.getString(k, ""));
    o.end();
    if (o.begin("nixie", false)) { o.clear(); o.end(); }
  }
  n.putBool("mig", true);
  n.end();
}

#define HA_LAYOUT_FILE "/ha_layout.txt"

struct HaResult {
  bool   ok = false;
  String message;          // Meldung für die Webseite
  int    floors = 0, areas = 0, entities = 0;
};

// Etagen, Räume, Geräte und Entitäten in einer Anfrage (Textliste: F|A|D|E)
static const char HA_TEMPLATE[] PROGMEM =
  "{% set doms = ['light','switch','climate','camera','cover','fan','lock','media_player','sensor','binary_sensor','number','select'] %}"
  "{% macro ent(e) %}{% if e.split('.')[0] in doms and state_attr(e,'friendly_name') is not none %}\n"
  "E|{{ e }}|{{ state_attr(e,'friendly_name') | replace('|',' ') }}|{{ state_attr(e,'device_class') or '' }}\n"
  "{% endif %}{% endmacro %}"
  "{% macro block(a) %}\n"
  "A|{{ a }}|{{ area_name(a) | replace('|',' ') }}\n"
  "{% set ns = namespace(seen=[]) %}"
  "{% for d in area_devices(a) %}{% set n2 = namespace(txt='') %}"
  "{% for e in device_entities(d) if area_id(e) == a %}{% set n2.txt = n2.txt ~ ent(e) %}{% set ns.seen = ns.seen + [e] %}{% endfor %}"
  "{% if n2.txt | trim %}\nD|{{ d }}|{{ (device_attr(d,'name_by_user') or device_attr(d,'name') or d) | replace('|',' ') }}\n{{ n2.txt }}{% endif %}"
  "{% endfor %}"
  "{% set n3 = namespace(txt='') %}"
  "{% for e in area_entities(a) if e not in ns.seen %}{% set n3.txt = n3.txt ~ ent(e) %}{% endfor %}"
  "{% if n3.txt | trim %}\nD|_|Ohne Gerät\n{{ n3.txt }}{% endif %}"
  "{% endmacro %}"
  "{% set kn = namespace(k=[]) %}"
  "{% for f in floors() %}\nF|{{ f }}|{{ floor_name(f) | replace('|',' ') }}\n"
  "{% for a in floor_areas(f) %}{{ block(a) }}{% set kn.k = kn.k + [a] %}{% endfor %}{% endfor %}"
  "{% set loose = areas() | reject('in', kn.k) | list %}"
  "{% if loose %}\nF|_|Ohne Etage\n{% endif %}"
  "{% for a in loose %}{{ block(a) }}{% endfor %}";

// ---- Einstellungen ----
struct HaConfig { String url, token; };

inline HaConfig haLoad() {
  Preferences p; p.begin(PREFS_NS, true);
  HaConfig c; c.url = p.getString("haurl", ""); c.token = p.getString("hatoken", "");
  p.end();
  return c;
}

inline void haSave(const String& url, const String& token) {
  Preferences p; p.begin(PREFS_NS, false);
  p.putString("haurl", url);
  if (!token.isEmpty()) p.putString("hatoken", token);   // leeres Feld = altes Token behalten
  p.end();
}

// "homeassistant.local:8123" -> "http://homeassistant.local:8123"
inline String haNormalizeUrl(String u) {
  u.trim();
  while (u.endsWith("/")) u.remove(u.length() - 1);
  if (u.isEmpty()) return u;
  if (!u.startsWith("http://") && !u.startsWith("https://")) u = "http://" + u;
  return u;
}

// ".local"-Namen löst die Uhr selbst per mDNS auf
inline String haResolveHost(const String& url) {
  int s = url.indexOf("://") + 3;
  int e = url.indexOf('/', s); if (e < 0) e = url.length();
  String hostport = url.substring(s, e);
  int colon = hostport.indexOf(':');
  String host = colon >= 0 ? hostport.substring(0, colon) : hostport;
  String port = colon >= 0 ? hostport.substring(colon) : "";
  if (!host.endsWith(".local")) return url;
  IPAddress ip = MDNS.queryHost(host.substring(0, host.length() - 6), 2000);
  if (ip == IPAddress((uint32_t)0)) return "";
  return url.substring(0, s) + ip.toString() + port + url.substring(e);
}

inline String haJsonEscape(const String& s) {
  String o; o.reserve(s.length() + 40);
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c != '\r') o += c;
  }
  return o;
}

inline String haErrorText(int code) {
  switch (code) {
    case 401: return F("Das Token wurde abgelehnt. Bitte ein neues Token erzeugen und eintragen.");
    case 403: return F("Zugriff verboten. Hat das Token die nötigen Rechte?");
    case 404: return F("Home Assistant antwortet, aber die Adresse passt nicht (404).");
    case HTTPC_ERROR_CONNECTION_REFUSED: return F("Verbindung abgelehnt. Stimmen Adresse und Port?");
    case HTTPC_ERROR_CONNECTION_LOST:
    case HTTPC_ERROR_READ_TIMEOUT: return F("Home Assistant antwortet nicht rechtzeitig.");
    default: return "Fehler " + String(code) + ".";
  }
}

// ---- Etagen, Räume, Geräte holen und speichern ----
inline HaResult haDiscover() {
  HaResult r;
  HaConfig c = haLoad();
  if (c.url.isEmpty() || c.token.isEmpty()) { r.message = F("Adresse oder Token fehlt."); return r; }
  if (WiFi.status() != WL_CONNECTED)       { r.message = F("Die Uhr ist nicht im WLAN."); return r; }

  String url = haResolveHost(haNormalizeUrl(c.url));
  if (url.isEmpty()) { r.message = F("Der Name wurde nicht gefunden. Probiere die IP-Adresse."); return r; }

  WiFiClient       plain;
  WiFiClientSecure tls;
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(15000);
  http.useHTTP10(true);                     // keine Chunks, wir lesen den Strom direkt
  bool began;
  if (url.startsWith("https://")) { tls.setInsecure(); began = http.begin(tls, url + "/api/template"); }
  else                            { began = http.begin(plain, url + "/api/template"); }
  if (!began) { r.message = F("Die Adresse ist ungültig."); return r; }

  http.addHeader("Authorization", "Bearer " + c.token);
  http.addHeader("Content-Type", "application/json");
  String body = "{\"template\":\"" + haJsonEscape(String(FPSTR(HA_TEMPLATE))) + "\"}";
  int code = http.POST(body);
  if (code != 200) { r.message = haErrorText(code); http.end(); return r; }

  File f = LittleFS.open(HA_LAYOUT_FILE ".tmp", "w");
  if (!f) { r.message = F("Flash-Speicher nicht beschreibbar."); http.end(); return r; }

  WiFiClient* st = http.getStreamPtr();
  unsigned long last = millis();
  while ((http.connected() || st->available()) && millis() - last < 10000) {
    if (!st->available()) { delay(5); continue; }
    last = millis();
    String line = st->readStringUntil('\n');
    line.trim();
    if (line.length() < 3 || line[1] != '|') continue;
    char t = line[0];
    if (t == 'F') r.floors++;
    else if (t == 'A') r.areas++;
    else if (t == 'E') r.entities++;
    else if (t != 'D') continue;
    f.println(line);
  }
  f.close();
  http.end();

  if (r.floors + r.areas == 0) {
    LittleFS.remove(HA_LAYOUT_FILE ".tmp");
    r.message = F("Verbunden, aber keine Räume gefunden. Sind in Home Assistant Bereiche angelegt?");
    return r;
  }
  LittleFS.remove(HA_LAYOUT_FILE);
  LittleFS.rename(HA_LAYOUT_FILE ".tmp", HA_LAYOUT_FILE);
  r.ok = true;
  r.message = "Verbunden. " + String(r.floors) + " Etagen, " + String(r.areas) + " Räume, " + String(r.entities) + " Geräte.";
  return r;
}

// ---- Auswahl: welche Geräte die Uhr zeigen soll ----
#define HA_SELECT_FILE "/ha_sel.txt"

// E-Zeile: "E|entity_id|Name|geräteklasse"
struct HaEnt { String id, name, cls; };
inline HaEnt haParseEnt(const String& line) {
  HaEnt e;
  int p2 = line.indexOf('|', 2);
  if (p2 < 0) { e.id = line.substring(2); e.name = e.id; return e; }
  int p3 = line.indexOf('|', p2 + 1);
  e.id = line.substring(2, p2);
  e.name = p3 < 0 ? line.substring(p2 + 1) : line.substring(p2 + 1, p3);
  if (p3 >= 0) e.cls = line.substring(p3 + 1);
  return e;
}

inline String haTypeLabel(const String& id, const String& cls = "") {
  if (id.startsWith("sensor.")) {
    if (cls == "temperature") return F("Temperatur");
    if (cls == "humidity")    return F("Luftfeuchte");
    if (cls == "power")       return F("Leistung");
    return F("Sensor");
  }
  if (id.startsWith("light."))   return F("Licht");
  if (id.startsWith("switch."))  return F("Schalter");
  if (id.startsWith("climate.")) return F("Thermostat");
  if (id.startsWith("camera."))  return F("Kamera");
  if (id.startsWith("cover."))   return F("Rollo");
  if (id.startsWith("binary_sensor.")) return F("Binärsensor");
  if (id.startsWith("number."))  return F("Zahl");
  if (id.startsWith("select."))  return F("Auswahl");
  if (id.startsWith("fan."))     return F("Lüfter");
  if (id.startsWith("lock."))    return F("Schloss");
  if (id.startsWith("media_player.")) return F("Medien");
  return "";
}

// Vorauswahl: Lampen, Thermostate, Kameras, Rollos und Steckdosen ja,
// Konfigurationsschalter ("Kindersicherung", "Push-Benachrichtigungen" ...) nein.
inline bool haDefaultOn(const String& id, const String& name, const String& cls = "") {
  if (id.startsWith("sensor.")) {                 // Temperatur/Feuchte ja, Drucker- und Powerstation-Werte nein
    if (cls != "temperature" && cls != "humidity") return false;
    String s = id; s.toLowerCase();
    static const char* skip[] = {"ziel", "duse", "druck", "ams_", "river_"};
    for (const char* k : skip) if (s.indexOf(k) >= 0) return false;
    return true;
  }
  if (id.startsWith("binary_sensor.")) {          // Fenster- und Türkontakte ja
    return cls == "window" || cls == "door" || cls == "opening" || cls == "garage_door";
  }
  if (!id.startsWith("switch.")) {                // nur die gängigen Arten vorwählen
    return id.startsWith("light.") || id.startsWith("climate.") || id.startsWith("camera.") || id.startsWith("cover.");
  }
  String s = id + " " + name;
  s.toLowerCase();
  static const char* cfg[] = {"kindersicherung", "adaptiver", "ffnetes", "externer", "netzwerk", "_led", " led",
                              "push", "mail", "ftp", "audio", "sirene", "infrarot", "aufzeichn", "voralarm",
                              "privats", "enabled", "bewegungssensor", "lichtsensor", "klingel", "optischer",
                              "akustischer", "bildsensor", "aktivieren", "automation", "bildschirmstatus",
                              "trvzb_schalter", "alarm"};
  for (const char* k : cfg) if (s.indexOf(k) >= 0) return false;
  return true;
}

inline bool haHasSelection() { return LittleFS.exists(HA_SELECT_FILE); }

// Gespeicherte Auswahl als "\nid1\nid2\n"
inline String haLoadSelection() {
  String blob = "\n";
  File f = LittleFS.open(HA_SELECT_FILE, "r");
  if (!f) return blob;
  while (f.available()) {
    String l = f.readStringUntil('\n'); l.trim();
    if (!l.isEmpty()) { blob += l; blob += '\n'; }
  }
  f.close();
  return blob;
}

inline int haSaveSelection(const String& blob) {
  File f = LittleFS.open(HA_SELECT_FILE, "w");
  if (!f) return -1;
  int n = 0;
  int i = 0;
  while (i < (int)blob.length()) {
    int e = blob.indexOf('\n', i); if (e < 0) e = blob.length();
    String l = blob.substring(i, e); l.trim();
    if (!l.isEmpty()) { if (f.println(l) == 0) { f.close(); return -1; } n++; }
    i = e + 1;
  }
  f.close();
  return n;
}

// Zahl der Geräte, die auf der Uhr erscheinen (gespeicherte Auswahl oder Vorauswahl)
inline int haSelectedCount() {
  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return 0;
  bool has = haHasSelection();
  String sel = has ? haLoadSelection() : String();
  int n = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.length() < 3 || line[0] != 'E') continue;
    HaEnt e = haParseEnt(line);
    if (has ? sel.indexOf("\n" + e.id + "\n") >= 0 : haDefaultOn(e.id, e.name, e.cls)) n++;
  }
  f.close();
  return n;
}

// ---- Index und Reihenfolge von Etagen und Räumen ----
#define HA_ORDER_FILE "/ha_order.txt"

struct HaAreaIdx  { String id, name; uint32_t start = 0, end = 0; };   // Byte-Bereich des Raums in der Layout-Datei
struct HaFloorIdx { String id, name; std::vector<HaAreaIdx> areas; };

inline void haBuildIndex(std::vector<HaFloorIdx>& fl) {
  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return;
  int of = -1, oa = -1;
  while (f.available()) {
    uint32_t pos = f.position();
    String line = f.readStringUntil('\n'); line.trim();
    if (line.length() < 3 || line[1] != '|') continue;
    int p2 = line.indexOf('|', 2);
    if (line[0] == 'F') {
      if (of >= 0 && oa >= 0) fl[of].areas[oa].end = pos;
      HaFloorIdx x; x.id = line.substring(2, p2); x.name = line.substring(p2 + 1);
      fl.push_back(x); of = fl.size() - 1; oa = -1;
    } else if (line[0] == 'A' && of >= 0) {
      if (oa >= 0) fl[of].areas[oa].end = pos;
      HaAreaIdx a; a.id = line.substring(2, p2); a.name = line.substring(p2 + 1); a.start = pos;
      fl[of].areas.push_back(a); oa = fl[of].areas.size() - 1;
    }
  }
  if (of >= 0 && oa >= 0) fl[of].areas[oa].end = f.size();
  f.close();
}

// Gespeicherte Reihenfolge als "\nF|id\nA|id\n..."
inline String haLoadOrder() {
  String s = "\n";
  File f = LittleFS.open(HA_ORDER_FILE, "r");
  if (!f) return s;
  while (f.available()) { String l = f.readStringUntil('\n'); l.trim(); if (!l.isEmpty()) { s += l; s += '\n'; } }
  f.close();
  return s;
}

inline bool haSaveOrder(const String& lines) {
  File f = LittleFS.open(HA_ORDER_FILE, "w");
  if (!f) return false;
  size_t w = f.print(lines);
  f.close();
  return w == lines.length();
}

// Platz in der gespeicherten Reihenfolge; Unbekanntes bleibt hinten in Original-Reihenfolge
inline String haTok(const String& id) {                 // kurze Kennung statt langer Entity-ID (spart Platz)
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < id.length(); i++) { h ^= (uint8_t)id[i]; h *= 16777619u; }
  char b[9]; snprintf(b, sizeof b, "%08x", (unsigned)h);
  return String(b);
}
inline int haOrderRank(const String& order, char t, const String& id) {
  int p = order.indexOf(String("\n") + t + "|" + ((t == 'D' || t == 'E') ? haTok(id) : id) + "\n");
  return p < 0 ? 0x7fffffff : p;
}

// Hat die gespeicherte Liste Geräte-Zeilen (neues Format)?
inline bool haLayoutHasDevices() {
  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return false;
  bool found = false;
  while (f.available() && !found) {
    String line = f.readStringUntil('\n');
    if (line.length() > 2 && line[0] == 'D' && line[1] == '|') found = true;
  }
  f.close();
  return found;
}

// Zahlen aus der gespeicherten Datei (für die Statusseite)
inline HaResult haCachedSummary() {
  HaResult r;
  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return r;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    if (line.length() < 2) continue;
    if (line[0] == 'F') r.floors++;
    else if (line[0] == 'A') r.areas++;
    else if (line[0] == 'E') r.entities++;
  }
  f.close();
  r.ok = (r.floors + r.areas) > 0;
  return r;
}

// ---- Ein Raum aus der Layout-Datei: Geräte mit ihren Entitäten, in der gespeicherten Reihenfolge ----
struct HaDev { String line; std::vector<String> ents; };

inline String haLineId(const String& line) {
  int p = line.indexOf('|', 2);
  return line.substring(2, p < 0 ? line.length() : p);
}

inline std::vector<HaDev> haReadArea(File& f, const HaAreaIdx& ax, const String& order) {
  std::vector<HaDev> v;
  f.seek(ax.start);
  while (f.available() && f.position() < ax.end) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.length() < 3 || line[1] != '|') continue;
    if (line[0] == 'D') { HaDev d; d.line = line; v.push_back(d); }
    else if (line[0] == 'E' && !v.empty()) v.back().ents.push_back(line);
  }
  std::stable_sort(v.begin(), v.end(), [&](const HaDev& a, const HaDev& b) {
    return haOrderRank(order, 'D', haLineId(a.line)) < haOrderRank(order, 'D', haLineId(b.line)); });
  for (auto& d : v)
    std::stable_sort(d.ents.begin(), d.ents.end(), [&](const String& a, const String& b) {
      return haOrderRank(order, 'E', haLineId(a)) < haOrderRank(order, 'E', haLineId(b)); });
  return v;
}
