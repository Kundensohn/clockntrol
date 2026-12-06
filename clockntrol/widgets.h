// ============================================================
//  widgets.h – Kacheln (Wetter, Einkaufsliste, Müll) und Ereignis-Popups (Klingel)
//
//  Kacheln: /api/widget?t=weather|todo|waste&e=<Entität>[&f=<Wörter zum Ausblenden>]
//    Die Uhr fragt Home Assistant (Template bzw. Dienst mit return_response),
//    kürzt die Antwort auf ein kleines JSON und merkt sie sich einige Minuten.
//
//  Ereignisse: bis zu 3 Regeln in /alert.txt, je Zeile
//    Auslöser|Titel|Kamera|Aktion|Beschriftung|Sekunden
//    Die Uhr fragt die Auslöser alle 2 Sekunden ab. Ändert sich einer
//    (z. B. neuer Zeitstempel eines Klingel-Ereignisses), startet das Popup.
// ============================================================
#pragma once
#include <Arduino.h>
#include <LittleFS.h>

// ---------- kleine JSON-Helfer (nur für flache Objekte, wie sie Home Assistant liefert) ----------
inline String wgUnescape(const String& s) {
  String o; o.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c != '\\' || i + 1 >= s.length()) { o += c; continue; }
    char n = s[++i];
    if (n == 'n') o += ' ';
    else if (n == 'u' && i + 4 < s.length()) {
      uint32_t cp = strtoul(s.substring(i + 1, i + 5).c_str(), nullptr, 16); i += 4;
      if (cp < 0x80) o += (char)cp;
      else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
      else { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    } else o += n;
  }
  return o;
}

// Text hinter "key":"…" zwischen from und to; leer, wenn nicht vorhanden
inline String wgJStr(const String& s, const char* key, int from, int to) {
  String k = String("\"") + key + "\":\"";
  int p = s.indexOf(k, from);
  if (p < 0 || p >= to) return "";
  p += k.length();
  int e = p;
  while (e < to && s[e] != '"') { if (s[e] == '\\') e++; e++; }
  return wgUnescape(s.substring(p, e));
}

// Zahl hinter "key":…; leer bei null oder fehlend
inline String wgJNum(const String& s, const char* key, int from, int to) {
  String k = String("\"") + key + "\":";
  int p = s.indexOf(k, from);
  if (p < 0 || p >= to) return "";
  p += k.length();
  int e = p;
  while (e < to && (isDigit(s[e]) || s[e] == '-' || s[e] == '.' || s[e] == 'e' || s[e] == 'E' || s[e] == '+')) e++;
  return s.substring(p, e);
}

// Nächstes flaches Objekt {...} ab pos; setzt a/b auf Anfang und Ende. Texte mit Klammern werden übersprungen.
inline bool wgNextObj(const String& s, int& pos, int& a, int& b) {
  a = s.indexOf('{', pos);
  if (a < 0) return false;
  bool inStr = false;
  for (int i = a + 1; i < (int)s.length(); i++) {
    char c = s[i];
    if (inStr) { if (c == '\\') i++; else if (c == '"') inStr = false; continue; }
    if (c == '"') inStr = true;
    else if (c == '}') { b = i; pos = i + 1; return true; }
  }
  return false;
}

inline String wgNumOrNull(const String& n) { return n.length() ? n : String("null"); }

// ---------- Kacheln ----------
struct WgCache { String key; String json; unsigned long at = 0; };
static WgCache wgCache[8];
static int wgNext = 0;

inline bool wgEntityOk(const String& e) {
  if (e.length() < 3 || e.length() > 80 || e.indexOf('.') < 1) return false;
  for (char c : e) if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_' && c != '.') return false;
  return true;
}

inline String wgWeather(const String& e) {
  String out;
  String tpl = "{{ states('" + e + "') }}|{{ state_attr('" + e + "','temperature') }}|{{ state_attr('" + e + "','temperature_unit') }}|{{ state_attr('" + e +
               "','humidity') }}|{{ state_attr('" + e + "','wind_speed') }}|{{ state_attr('" + e + "','wind_speed_unit') }}";
  if (!nHaRequest("/api/template", "{\"template\":\"" + haJsonEscape(tpl) + "\"}", &out)) return "";
  String p[6]; int k = 0, s = 0;
  for (int i = 0; i <= (int)out.length() && k < 6; i++)
    if (i == (int)out.length() || out[i] == '|') { p[k++] = out.substring(s, i); s = i + 1; }
  if (k < 6 || p[0] == "unavailable" || p[0] == "unknown") return "";
  auto num = [](String v) { v.trim(); return (v.length() && v != "None" && v != "unknown") ? v : String("null"); };
  String j = "{\"t\":\"weather\",\"ok\":true,\"cond\":" + nQ(p[0]) + ",\"temp\":" + num(p[1]) + ",\"unit\":" + nQ(p[2].length() ? p[2] : String("°C")) +
             ",\"hum\":" + num(p[3]) + ",\"wind\":" + num(p[4]) + ",\"wu\":" + nQ(p[5]) + ",\"fc\":[";
  String fr;
  if (nHaRequest("/api/services/weather/get_forecasts?return_response", "{\"entity_id\":\"" + e + "\",\"type\":\"daily\"}", &fr)) {
    int pos = fr.indexOf("\"forecast\"");
    int n = 0, a, b;
    if (pos >= 0) pos = fr.indexOf('[', pos);
    while (pos >= 0 && n < 5 && wgNextObj(fr, pos, a, b)) {
      String d = wgJStr(fr, "datetime", a, b);
      if (d.length() < 10) continue;
      if (n) j += ",";
      j += "{\"d\":" + nQ(d.substring(0, 10)) + ",\"c\":" + nQ(wgJStr(fr, "condition", a, b)) + ",\"hi\":" + wgNumOrNull(wgJNum(fr, "temperature", a, b)) +
           ",\"lo\":" + wgNumOrNull(wgJNum(fr, "templow", a, b)) + ",\"p\":" + wgNumOrNull(wgJNum(fr, "precipitation_probability", a, b)) + "}";
      n++;
    }
  }
  return j + "]}";
}

inline String wgTodo(const String& e) {
  String out;
  if (!nHaRequest("/api/services/todo/get_items?return_response", "{\"entity_id\":\"" + e + "\",\"status\":\"needs_action\"}", &out)) return "";
  int pos = out.indexOf("\"items\"");
  if (pos >= 0) pos = out.indexOf('[', pos);
  String items; int n = 0, a, b;
  while (pos >= 0 && wgNextObj(out, pos, a, b)) {
    String s = wgJStr(out, "summary", a, b);
    if (!s.length()) continue;
    if (n < 8) { if (n) items += ","; items += nQ(s); }
    n++;
  }
  return "{\"t\":\"todo\",\"ok\":true,\"n\":" + String(n) + ",\"items\":[" + items + "]}";
}

inline bool wgHidden(const String& summary, const String& hide) {
  if (!hide.length()) return false;
  int pos = 0;
  while (pos <= (int)hide.length()) {
    int c = hide.indexOf(',', pos); if (c < 0) c = hide.length();
    String w = hide.substring(pos, c); w.trim(); pos = c + 1;
    if (w.length() && summary.indexOf(w) >= 0) return true;
  }
  return false;
}

inline String wgWaste(const String& e, const String& hide) {
  String out;
  if (!nHaRequest("/api/services/calendar/get_events?return_response", "{\"entity_id\":\"" + e + "\",\"duration\":{\"days\":45}}", &out)) return "";
  int pos = out.indexOf("\"events\"");
  if (pos >= 0) pos = out.indexOf('[', pos);
  String j = "{\"t\":\"waste\",\"ok\":true,\"ev\":["; int n = 0, a, b;
  while (pos >= 0 && n < 14 && wgNextObj(out, pos, a, b)) {
    String d = wgJStr(out, "start", a, b), s = wgJStr(out, "summary", a, b);
    if (d.length() < 10 || !s.length() || wgHidden(s, hide)) continue;
    if (n) j += ",";
    j += "{\"d\":" + nQ(d.substring(0, 10)) + ",\"s\":" + nQ(s) + "}";
    n++;
  }
  return j + "]}";
}

inline String wgGet(const String& t, const String& e, const String& hide) {
  if (!wgEntityOk(e)) return "{\"ok\":false,\"err\":\"Entität fehlt\"}";
  String key = t + "|" + e + "|" + hide;
  unsigned long ttl = t == "weather" ? 600000UL : t == "todo" ? 20000UL : 1800000UL;
  for (auto& c : wgCache) if (c.key == key && c.json.length() && millis() - c.at < ttl) return c.json;
  String j;
  if (t == "weather") j = wgWeather(e);
  else if (t == "todo") j = wgTodo(e);
  else if (t == "waste") j = wgWaste(e, hide);
  else return "{\"ok\":false,\"err\":\"Typ\"}";
  if (!j.length()) {                                      // Fehler: alte Daten behalten, falls vorhanden
    for (auto& c : wgCache) if (c.key == key && c.json.length()) return c.json;
    return "{\"ok\":false,\"err\":" + nQ(nError.length() ? nError : String("keine Antwort")) + "}";
  }
  WgCache* slot = nullptr;
  for (auto& c : wgCache) if (c.key == key) slot = &c;
  if (!slot) slot = &wgCache[wgNext++ % 8];
  slot->key = key; slot->json = j; slot->at = millis();
  return j;
}

// ---------- Ereignisse ----------
#define AL_FILE "/alert.txt"
#define AL_MAX 5

struct AlRule { String trig, title, cam, act, actName, on; int sec = 30; bool hold = true; };   // on: Zustand, bei dem ausgelöst wird (leer: jede Änderung außer aus/geschlossen/...)   // hold: Knopf gedrückt halten (sonst einmal tippen)
static AlRule alRules[AL_MAX];
static String alLast[AL_MAX];
static bool   alHave[AL_MAX];
static int    alActive = -1;                // Regel, deren Popup gerade läuft
static unsigned long alUntil = 0, alPolled = 0;
static String alText;                       // Text des Auslösers (nur bei input_text-Helfern): wird zum Titel
static unsigned long alId = 0;              // zählt hoch, damit die virtuelle Uhr neue Ereignisse erkennt

#define AL_QMAX 4
static int    alQ[AL_QMAX];                 // wartende Folge-Alarme (Regel-Nummer), der Reihe nach
static String alQTxt[AL_QMAX];
static int    alQN = 0;

inline String alClean(String s) { s.replace("|", " "); s.replace("\n", " "); s.replace("\r", " "); s.trim(); return s; }

inline void alLoad() {
  for (auto& r : alRules) r = AlRule();
  for (auto& h : alHave) h = false;
  File f = LittleFS.open(AL_FILE, "r");
  if (!f) return;
  int i = 0;
  while (f.available() && i < AL_MAX) {
    String line = f.readStringUntil('\n'); line.trim();
    if (!line.length()) continue;
    if (line == "-") { i++; continue; }                    // freier Platz: Alarme behalten ihre Nummer
    String p[8]; int k = 0, s = 0;
    for (int c = 0; c <= (int)line.length() && k < 8; c++)
      if (c == (int)line.length() || line[c] == '|') { p[k++] = line.substring(s, c); s = c + 1; }
    if (k < 6 || !wgEntityOk(p[0])) { i++; continue; }
    alRules[i].trig = p[0]; alRules[i].title = p[1]; alRules[i].cam = p[2]; alRules[i].act = p[3]; alRules[i].actName = p[4];
    alRules[i].sec = constrain(p[5].toInt(), 5, 300);
    alRules[i].hold = !(k >= 7 && p[6] == "0");
    if (k >= 8) alRules[i].on = p[7];
    i++;
  }
  f.close();
}

inline bool alSave(const String rows[AL_MAX]) {
  File f = LittleFS.open(AL_FILE, "w");
  if (!f) return false;
  int last = -1;
  for (int i = 0; i < AL_MAX; i++) if (rows[i].length()) last = i;
  for (int i = 0; i <= last; i++) f.print((rows[i].length() ? rows[i] : String("-")) + "\n");   // leere Plätze als "-", damit die Nummern stabil bleiben
  f.close();
  alLoad(); alActive = -1; alQN = 0;
  return true;
}

inline void alStartNow(int i, const String& txt) {
  alText = alRules[i].trig.startsWith("input_text.") ? txt : String();
  alActive = i; alUntil = millis() + (unsigned long)alRules[i].sec * 1000UL; alId++;
}

// Läuft schon ein anderer Alarm, wartet der neue in der Schlange (Anzeige auf dem Seitendisplay)
inline void alStart(int i, const String& txt = "") {
  if (alActive >= 0 && alActive != i && millis() <= alUntil) {
    for (int k = 0; k < alQN; k++) if (alQ[k] == i) { alQTxt[k] = txt; return; }   // gleiche Regel wartet schon: nur Text aktualisieren
    if (alQN < AL_QMAX) { alQ[alQN] = i; alQTxt[alQN] = txt; alQN++; }
    return;
  }
  alStartNow(i, txt);
}

// Alarm beendet: den nächsten aus der Schlange holen
inline void alEnd() {
  alActive = -1;
  if (alQN > 0) {
    int i = alQ[0]; String t = alQTxt[0];
    for (int k = 1; k < alQN; k++) { alQ[k - 1] = alQ[k]; alQTxt[k - 1] = alQTxt[k]; }
    alQN--;
    alStartNow(i, t);
  }
}

inline String alQTitle(int k) {            // Titel des k-ten wartenden Alarms
  int i = alQ[k];
  if (alQTxt[k].length() && alRules[i].trig.startsWith("input_text.")) return alQTxt[k];
  return alRules[i].title.length() ? alRules[i].title : String("Ereignis");
}

inline bool alIdle(const String& s) { return s == "off" || s == "unknown" || s == "none" || s == "" || s == "closed" || s == "idle"; }

inline void alPoll() {                      // aus loop() aufrufen
  if (alActive >= 0 && millis() > alUntil) alEnd();
  if (millis() - alPolled < 2000) return;
  alPolled = millis();
  if (WiFi.status() != WL_CONNECTED) return;
  String tpl; int n = 0;
  for (int i = 0; i < AL_MAX; i++) if (alRules[i].trig.length()) { tpl += "{{ states('" + alRules[i].trig + "') }}\n"; n++; } else tpl += "-\n";
  if (!n) return;
  String out;
  if (!nHaRequest("/api/template", "{\"template\":\"" + haJsonEscape(tpl) + "\"}", &out)) return;
  int pos = 0;
  for (int i = 0; i < AL_MAX; i++) {
    int nl = out.indexOf('\n', pos); if (nl < 0) nl = out.length();
    String cur = out.substring(pos, nl); pos = nl + 1; cur.trim();
    if (!alRules[i].trig.length()) continue;
    if (cur == "unavailable" || cur == "-") continue;
    if (!alHave[i]) { alHave[i] = true; alLast[i] = cur; continue; }          // erster Wert = Ausgangslage, kein Popup
    if (cur == alLast[i]) continue;
    alLast[i] = cur;
    if (alRules[i].on.length() ? cur == alRules[i].on : !alIdle(cur)) alStart(i, cur);   // gewählter Zustand, sonst alles außer aus/geschlossen/...
  }
}

// Titel des laufenden Popups: bei einem Text-Helfer dessen Text, sonst der Titel der Regel
inline String alTitle(int i) {
  if (alText.length() && alActive == i) return alText;
  return alRules[i].title.length() ? alRules[i].title : String("Ereignis");
}

inline String alJson() {
  if (alActive >= 0 && millis() > alUntil) alEnd();
  String j = "{\"id\":" + String(alId) + ",\"active\":" + (alActive >= 0 ? "true" : "false");
  if (alActive >= 0) {
    AlRule& r = alRules[alActive];
    j += ",\"left\":" + String((alUntil - millis()) / 1000) + ",\"title\":" + nQ(alTitle(alActive)) +
         ",\"cam\":" + nQ(r.cam) + ",\"act\":" + (r.act.length() ? "true" : "false") + ",\"hold\":" + (r.hold ? "true" : "false") + ",\"actn\":" + nQ(r.actName.length() ? r.actName : String("Öffnen"));
  }
  return j + "}";
}

// Aktion der laufenden Regel ausführen (nur diese, keine frei wählbare Entität)
inline bool alRunAction() {
  if (alActive < 0 || !alRules[alActive].act.length()) return false;
  String e = alRules[alActive].act, d = e.substring(0, e.indexOf('.')), svc;
  if (d == "button" || d == "input_button") svc = "press";
  else if (d == "lock") svc = "open";
  else if (d == "switch" || d == "input_boolean" || d == "script" || d == "scene" || d == "light") svc = "turn_on";
  else if (d == "automation") svc = "trigger";
  else return false;
  return nCall(d, svc, e);                              // nur wahr, wenn Home Assistant den Aufruf angenommen hat
}

// Kamerabild der laufenden Regel (oder einer gewählten Kamera) von Home Assistant weiterreichen
inline bool alCameraAllowed(const String& e) {
  if (!e.startsWith("camera.") || !wgEntityOk(e)) return false;
  for (auto& r : alRules) if (r.cam == e) return true;
  return nFind(e) != nullptr;
}
