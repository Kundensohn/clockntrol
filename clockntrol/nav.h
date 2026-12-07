// ============================================================
//  nav.h – Laufzeit-Logik der Uhr (ohne Display-Treiber)
//
//  - baut aus Layout, Auswahl und Reihenfolge das Haus-Modell
//  - holt Zustände live aus Home Assistant (eine Anfrage für alles)
//  - Navigation wie im Simulator: Uhr -> Räume -> Raum (Geräte)
//  - liefert den Inhalt der 5 Displays als JSON (/api/ui). Die
//    virtuelle Seite /sim zeichnet ihn im Browser; später zeichnet
//    derselbe Inhalt die echten GC9A01-Displays.
// ============================================================
#pragma once
#include "ha_client.h"
#include <time.h>

enum NT : uint8_t { NT_LIGHT, NT_ONOFF, NT_CLIMATE, NT_CAMERA, NT_SENSOR, NT_TEXT };

struct NOpt {
  String e, name, unit, text, cls;
  bool col = false; float hue = 30, sat = 60;   // Farbkreis (hs_color)
  int ct = 0, ctmin = 0, ctmax = 0;       // Farbtemperatur in Kelvin (0 = nicht unterstützt)
  uint8_t cm = 0;                         // Lampe: Anzeige-/Bedienmodus, 0 Helligkeit, 1 Farbtemperatur, 2 Farbkreis (Umschalter unter dem Wert)
  bool pick = false;                      // Farbkreis: es wurde schon eine Farbe gewählt (Markierung zeigen)
  bool contact = false;                    // Fenster-/Türkontakt
  NT t = NT_TEXT;
  bool on = false, unav = true;
  int bri = 0;
  float set = 20, cur = 0, v = 0;
  String pe, pu;                          // Steckdose: zugehöriger Leistungssensor und dessen Einheit
  float pw = 0; bool pwOk = false;        // gemessene Leistung (W)
};
struct NRoom  { String name, aid; std::vector<NOpt> opts; };
struct NFloor { String name; std::vector<NRoom> rooms; };

static std::vector<NFloor> nHome;
static struct { uint8_t mode = 0; int fl = 0, room = 0, opt = 0; bool confirm = false;
                unsigned long last = 0; std::vector<int> lastRoom; } nS;   // mode 0 Uhr, 1 Räume, 2 Raum
static unsigned long nPolled = 0;
static String nError;

// ---- Modell bauen ----
inline NT nTypeOf(const String& id) {
  String d = id.substring(0, id.indexOf('.'));
  if (d == "light") return NT_LIGHT;
  if (d == "switch" || d == "fan" || d == "input_boolean") return NT_ONOFF;
  if (d == "climate") return NT_CLIMATE;
  if (d == "camera") return NT_CAMERA;
  if (d == "sensor") return NT_SENSOR;
  return NT_TEXT;
}

// Steckdose mit Leistungssensor im selben Gerät: die Watt erscheinen auf der Seite des Schalters,
// der Sensor bekommt keine eigene Seite. Nur wenn es eindeutig ist (genau ein Schalter, genau ein Leistungssensor).
inline void nAttachPower(std::vector<NOpt>& v, size_t first) {
  int sw = -1, pw = -1, nsw = 0, npw = 0;
  for (size_t i = first; i < v.size(); i++) {
    if (v[i].t == NT_ONOFF && v[i].e.startsWith("switch.")) { sw = (int)i; nsw++; }
    else if (v[i].t == NT_SENSOR && v[i].cls == "power")    { pw = (int)i; npw++; }
  }
  if (nsw != 1 || npw != 1) return;
  v[sw].pe = v[pw].e;
  v.erase(v.begin() + pw);
}

inline void nBuild() {
  nHome.clear();
  std::vector<HaFloorIdx> fl;
  haBuildIndex(fl);
  String order = haLoadOrder();
  std::stable_sort(fl.begin(), fl.end(), [&](const HaFloorIdx& a, const HaFloorIdx& b) {
    return haOrderRank(order, 'F', a.id) < haOrderRank(order, 'F', b.id); });
  for (auto& fx : fl)
    std::stable_sort(fx.areas.begin(), fx.areas.end(), [&](const HaAreaIdx& a, const HaAreaIdx& b) {
      return haOrderRank(order, 'A', a.id) < haOrderRank(order, 'A', b.id); });
  bool hasSel = haHasSelection();
  String sel = hasSel ? haLoadSelection() : String();
  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return;
  for (auto& fx : fl) {
    NFloor nf; nf.name = fx.name;
    for (auto& ax : fx.areas) {
      NRoom nr; nr.name = ax.name; nr.aid = ax.id;
      for (auto& dv : haReadArea(f, ax, order)) {
        size_t first = nr.opts.size();
        for (auto& line : dv.ents) {
          HaEnt e = haParseEnt(line);
          bool on = hasSel ? sel.indexOf("\n" + e.id + "\n") >= 0 : haDefaultOn(e.id, e.name, e.cls);
          if (!on) continue;
          NOpt o; o.e = e.id; o.name = e.name; o.t = nTypeOf(e.id); o.cls = e.cls;
          o.contact = e.id.startsWith("binary_sensor.") && (e.cls == "window" || e.cls == "door" || e.cls == "opening" || e.cls == "garage_door");
          nr.opts.push_back(o);
        }
        if (!dv.line.startsWith("D|_|")) nAttachPower(nr.opts, first);   // "Ohne Gerät" gehört nicht zusammen
      }
      if (!nr.opts.empty()) nf.rooms.push_back(nr);
    }
    if (!nf.rooms.empty()) nHome.push_back(nf);
  }
  f.close();
  nS.lastRoom.assign(nHome.size(), 0);
  if (nS.fl >= (int)nHome.size()) nS.fl = 0;
  nS.room = nS.opt = 0;
  nS.mode = 0; nS.confirm = false;
}

// ---- HA anfragen ----
inline bool nHaRequest(const String& path, const String& body, String* out) {
  HaConfig c = haLoad();
  if (c.url.isEmpty() || c.token.isEmpty()) { nError = String(LT("HA nicht eingerichtet","HA not set up")); return false; }
  if (WiFi.status() != WL_CONNECTED) { nError = String(LT("kein WLAN","no Wi-Fi")); return false; }
  String url = haResolveHost(haNormalizeUrl(c.url));
  if (url.isEmpty()) { nError = String(LT("HA-Name nicht gefunden","HA name not found")); return false; }
  WiFiClient plain; WiFiClientSecure tls; HTTPClient http;
  http.setConnectTimeout(4000); http.setTimeout(8000); http.useHTTP10(true);
  bool began;
  if (url.startsWith("https://")) { tls.setInsecure(); began = http.begin(tls, url + path); }
  else                            { began = http.begin(plain, url + path); }
  if (!began) { nError = String(LT("Adresse ungültig","Invalid address")); return false; }
  http.addHeader("Authorization", "Bearer " + c.token);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code != 200 && code != 201) { nError = haErrorText(code); http.end(); return false; }
  if (out) *out = http.getString();
  http.end();
  nError = "";
  return true;
}

inline bool nCall(const String& dom, const String& svc, const String& eid, const String& extra = "") {   // true, wenn HA den Aufruf angenommen hat
  String body = "{\"entity_id\":\"" + eid + "\"" + extra + "}";
  return nHaRequest("/api/services/" + dom + "/" + svc, body, nullptr);
}

static const char N_STATE_TPL[] PROGMEM =
  "{% for e in ids %}{{e}}|{{states(e)}}|{{state_attr(e,'brightness')}}|{{state_attr(e,'supported_color_modes')}}"
  "|{{state_attr(e,'temperature')}}|{{state_attr(e,'current_temperature')}}|{{state_attr(e,'unit_of_measurement')}}"
  "|{{state_attr(e,'color_temp_kelvin')}}|{{state_attr(e,'min_color_temp_kelvin')}}|{{state_attr(e,'max_color_temp_kelvin')}}"
  "|{{state_attr(e,'hs_color')}}\n{% endfor %}";

inline NOpt* nFind(const String& id) {
  for (auto& f : nHome) for (auto& r : f.rooms) for (auto& o : r.opts) if (o.e == id) return &o;
  return nullptr;
}

inline NOpt* nFindPwr(const String& id) {              // Schalter, dem dieser Leistungssensor zugeordnet ist
  for (auto& f : nHome) for (auto& r : f.rooms) for (auto& o : r.opts) if (o.pe.length() && o.pe == id) return &o;
  return nullptr;
}

// Zustandszeilen von Home Assistant (eine pro Entität) in das Haus-Modell übernehmen
inline void nApplyStates(const String& out) {
  int pos = 0;
  while (pos < (int)out.length()) {
    int nl = out.indexOf('\n', pos); if (nl < 0) nl = out.length();
    String line = out.substring(pos, nl); pos = nl + 1;
    String p[11]; int k = 0, s = 0;
    for (int i = 0; i <= (int)line.length() && k < 11; i++)
      if (i == (int)line.length() || line[i] == '|') { p[k++] = line.substring(s, i); s = i + 1; }
    if (k < 11) continue;
    if (NOpt* sw = nFindPwr(p[0])) {                    // Leistungssensor einer Steckdose
      char* end; const char* c = p[1].c_str();
      float v = strtof(c, &end);
      sw->pwOk = end != c && *end == 0;
      if (sw->pwOk) {
        if (p[6] == "kW") { v *= 1000; sw->pu = "W"; }
        else sw->pu = (p[6] == "None" || !p[6].length()) ? String("W") : p[6];
        sw->pw = v;
      }
      continue;
    }
    NOpt* o = nFind(p[0]);
    if (!o) continue;
    o->unav = (p[1] == "unavailable" || p[1] == "unknown");
    o->unit = p[6] == "None" ? "" : p[6];
    switch (o->t) {
      case NT_LIGHT:
        if (p[3] == "['onoff']") o->t = NT_ONOFF;
        o->on = p[1] == "on";
        o->bri = p[2] == "None" ? 0 : (int)(p[2].toInt() * 100.0 / 255.0 + 0.5);
        if (o->on && o->bri < 1) o->bri = 1;
        if (p[3].indexOf("color_temp") >= 0 && p[8] != "None" && p[9] != "None") {
          o->ctmin = p[8].toInt(); o->ctmax = p[9].toInt();
          o->ct = p[7] != "None" ? p[7].toInt() : (o->ctmin + o->ctmax) / 2;
        }
        o->col = p[3].indexOf("'hs'") >= 0 || p[3].indexOf("'xy'") >= 0 || p[3].indexOf("rgb") >= 0;
        if (o->col && p[10] != "None") {
          String h = p[10]; h.replace("(", ""); h.replace(")", ""); h.replace("[", ""); h.replace("]", "");
          int c = h.indexOf(',');
          if (c > 0) { o->hue = h.substring(0, c).toFloat(); o->sat = h.substring(c + 1).toFloat(); }
        }
        break;
      case NT_ONOFF: o->on = p[1] == "on"; break;
      case NT_CLIMATE:
        if (p[4] != "None") o->set = p[4].toFloat();
        if (p[5] != "None") o->cur = p[5].toFloat();
        break;
      case NT_SENSOR: {
        char* end; const char* c = p[1].c_str();
        float v = strtof(c, &end);
        if (end != c && *end == 0) o->v = v; else { o->t = NT_TEXT; o->text = p[1]; }
        break; }
      default: o->text = p[1]; o->on = p[1] == "on";
    }
  }
}

inline void nPoll() {
  nPolled = millis();
  String ids;
  for (auto& f : nHome) for (auto& r : f.rooms) for (auto& o : r.opts) {
    if (ids.length()) ids += ",";
    ids += "'" + o.e + "'";
    if (o.pe.length()) ids += ",'" + o.pe + "'";
  }
  if (!ids.length()) return;
  String tpl = "{% set ids=[" + ids + "] %}" + String(FPSTR(N_STATE_TPL));
  String out;
  if (!nHaRequest("/api/template", "{\"template\":\"" + haJsonEscape(tpl) + "\"}", &out)) return;
  nApplyStates(out);
}

// ---- Texte ----
inline String nFmt(float v, int d = 1) {
  char b[16]; dtostrf(v, 0, d, b);
  String s = b;
  if (d > 0 && s.endsWith(".0")) s.remove(s.length() - 2);
  s.replace('.', ',');
  return s;
}
inline String nPowerText(const NOpt& o) {                // "12,3 W" bzw. "112 W"
  return nFmt(o.pw, (o.pw >= 100 || o.pw < 0.05) ? 0 : 1) + " " + (o.pu.length() ? o.pu : String("W"));
}
inline String nWord(const String& s) {
  if (s == "on") return LT("An","On"); if (s == "off") return LT("Aus","Off");
  if (s == "open") return LT("Offen","Open"); if (s == "closed") return LT("Zu","Closed");
  if (s == "locked") return LT("Zu","Closed"); if (s == "unlocked") return LT("Offen","Open");
  if (s == "home") return LT("Da","Home"); if (s == "not_home") return LT("Weg","Away");
  return s;
}
inline String nContactWord(const NOpt& o) { return o.text == "on" ? LT("Offen","Open") : o.text == "off" ? LT("Zu","Closed") : nWord(o.text); }
inline String nStateText(const NOpt& o) {
  if (o.unav && o.t != NT_CAMERA) return "Offline";
  switch (o.t) {
    case NT_LIGHT:   return o.on ? String(o.bri) + " %" : LT("Aus","Off");
    case NT_ONOFF:   return o.on ? LT("An","On") : LT("Aus","Off");
    case NT_CLIMATE: return nFmt(o.set) + "°";
    case NT_CAMERA:  return "Live";
    case NT_SENSOR:  return nFmt(o.v) + (o.unit == "%" ? " %" : o.unit == "°C" ? "°" : (o.unit.length() ? " " + o.unit : ""));
    default:         return o.contact ? nContactWord(o) : nWord(o.text);
  }
}
inline const NOpt* nTemp(const NRoom& r) {
  for (auto& o : r.opts) if (o.t == NT_CLIMATE) return &o;
  for (auto& o : r.opts) if (o.t == NT_SENSOR && o.unit == "°C") return &o;
  return nullptr;
}
inline String nRoomShort(const NRoom& r) {
  const NOpt* t = nTemp(r);
  if (t && !t->unav) return nFmt(t->t == NT_CLIMATE ? t->cur : t->v) + "°";
  int n = 0, on = 0;
  for (auto& o : r.opts) if (o.t == NT_LIGHT || (o.t == NT_ONOFF && o.e.startsWith("light."))) { n++; if (o.on) on++; }
  return n ? (on ? String(on) + LT(" an"," on") : String(LT("Licht aus","Lights off"))) : String();
}
inline String nRoomSummary(const NRoom& r) {
  String s;
  const NOpt* t = nTemp(r);
  if (t && !t->unav) s = nFmt(t->t == NT_CLIMATE ? t->cur : t->v) + " °C";
  int n = 0, on = 0;
  for (auto& o : r.opts) if (o.t == NT_LIGHT) { n++; if (o.on) on++; }
  if (n) { if (s.length()) s += ", "; s += on ? (on == 1 ? String(LT("1 Licht an","1 light on")) : String(on) + LT(" Lichter an"," lights on")) : String(LT("Licht aus","Lights off")); }
  if (!s.length()) s = nStateText(r.opts[0]);
  return s;
}

// ---- Navigation (wie im Simulator) ----
inline NFloor& nFloor() { return nHome[nS.fl]; }
inline NRoom&  nRoom()  { return nFloor().rooms[nS.room]; }
inline NOpt&   nOpt()   { return nRoom().opts[nS.opt]; }
inline void nTouch() { nS.last = millis(); }
static bool nPin = false;                      // Uhr-Ansicht: die Entität in der Mitte ist bedienbar (siehe lcdPinSync)
inline bool nCtl() { return nS.mode == 2 || (nS.mode == 0 && nPin); }   // Geräte-Bedienung aktiv
inline bool nColMode(const NOpt& o) { return o.t == NT_LIGHT && o.cm == 2 && o.col; }       // Lampe zeigt den Farbkreis
inline void nLeaveCol() {                      // Farbkreis verlassen (alle Lampen des Raums zurück auf Helligkeit)
  if (nHome.empty() || nS.fl >= (int)nHome.size() || nS.room >= (int)nFloor().rooms.size()) return;
  for (auto& o : nRoom().opts) if (o.cm == 2) { o.cm = 0; o.pick = false; }
}

inline void nSwipeH(int dir) {                 // +1 = weiter
  if (nS.confirm || nS.mode == 0 || nHome.empty()) return;
  nTouch(); nLeaveCol();
  if (nS.mode == 1) { int n = nS.room + dir; if (n >= 0 && n < (int)nFloor().rooms.size()) nS.room = n; }
  else              { int n = nS.opt + dir;  if (n >= 0 && n < (int)nRoom().opts.size()) nS.opt = n; }
}
inline void nSwipeV(int dir) {                 // +1 = Etage tiefer
  if (nS.confirm || nS.mode == 0 || nHome.empty()) return;
  nTouch(); nLeaveCol();
  if (nS.mode == 2) { nS.mode = 1; return; }
  int n = nS.fl + dir;
  if (n < 0 || n >= (int)nHome.size()) return;
  nS.lastRoom[nS.fl] = nS.room;
  nS.fl = n; nS.room = nS.lastRoom[n]; nS.mode = 1;
}
// ---- Startraum (der Raum, in dem die Uhr steht) ----
inline String nStartArea() { Preferences p; p.begin(PREFS_NS, true); String a = p.getString("startarea", ""); p.end(); return a; }
inline void nSetStartArea(const String& a) { Preferences p; p.begin(PREFS_NS, false); p.putString("startarea", a); p.end(); }
inline void nStart(int& fl, int& room) {
  fl = 0; room = 0;
  String a = nStartArea();
  if (a.isEmpty()) return;
  for (size_t i = 0; i < nHome.size(); i++) for (size_t j = 0; j < nHome[i].rooms.size(); j++)
    if (nHome[i].rooms[j].aid == a) { fl = i; room = j; return; }
}

inline void nTapCenter() {
  nTouch();
  if (nHome.empty()) return;
  if (nS.mode == 0) {                           // von der Uhr aus öffnet sich zuerst der gewählte Startraum
    int sf = 0, sr = 0; nStart(sf, sr);
    if (sf >= 0 && sf < (int)nHome.size() && sr >= 0 && sr < (int)nHome[sf].rooms.size()) { nS.fl = sf; nS.room = sr; }
    nS.mode = 1; nS.confirm = false; return;
  }
  if (nS.mode == 1) { nS.mode = 2; nS.opt = 0; }
}
inline bool nCtMode(const NOpt& o) { return o.t == NT_LIGHT && o.cm == 1 && o.ctmax > 0; }   // Lampe steht auf Farbtemperatur
inline uint8_t nNextMode(const NOpt& o) {       // nächster Modus des Umschalters: Helligkeit -> Farbtemperatur -> Farbe -> Helligkeit
  uint8_t m[3]; int n = 0, cur = 0;
  m[n++] = 0; if (o.ctmax > 0) m[n++] = 1; if (o.col) m[n++] = 2;
  for (int k = 0; k < n; k++) if (m[k] == o.cm) cur = k;
  return n > 1 ? m[(cur + 1) % n] : o.cm;
}
inline void nSetHs(float hue, float sat) {      // Farbe im Farbkreis gewählt (Farbton 0..359, Sättigung 0..100)
  nTouch();
  if (nHome.empty() || !nCtl()) return;
  NOpt& o = nOpt();
  if (o.unav || !nColMode(o)) return;
  int h = (int)lroundf(hue) % 360, s = (int)lroundf(sat);
  o.hue = h; o.sat = s; o.on = true; o.pick = true;
  nCall("light", "turn_on", o.e, ",\"hs_color\":[" + String(h) + "," + String(s) + "]");
}
inline int nCtStep(const NOpt& o) {                     // Schritt der Tasten: ein Zehntel des Bereichs, auf 50 K gerundet, mindestens 50 K
  int st = (int)lroundf((o.ctmax - o.ctmin) / 10.0f / 50.0f) * 50;
  return st < 50 ? 50 : st;
}
inline void nAct(const String& a) {
  nTouch();
  if (nHome.empty()) return;
  if (a == "clock") { nLeaveCol(); nS.mode = 0; nS.confirm = false; return; }
  if (a == "back")  { nLeaveCol(); nS.mode = 1; nS.confirm = false; return; }
  if (!nCtl()) return;
  NOpt& o = nOpt();
  if (a == "cancel") { nS.confirm = false; return; }
  if (a == "cmode") { if (o.t == NT_LIGHT) { o.cm = nNextMode(o); o.pick = false; } return; }   // Helligkeit -> Farbtemperatur -> Farbe
  if (o.unav) return;
  String dom = o.e.substring(0, o.e.indexOf('.'));
  if (a == "toggle" && (o.t == NT_LIGHT || o.t == NT_ONOFF)) {
    // Drucker-Steckdosen nicht versehentlich abschalten
    if (o.on && o.t == NT_ONOFF && o.e.startsWith("switch.") && !nS.confirm &&
        (o.name.indexOf("P1S") >= 0 || o.name.indexOf("Drucker") >= 0)) { nS.confirm = true; return; }
    o.on = !o.on;
    nCall(dom, o.on ? "turn_on" : "turn_off", o.e);
  } else if (a == "off") {
    nS.confirm = false; o.on = false; nCall(dom, "turn_off", o.e);
  } else if ((a == "plus" || a == "minus") && o.t == NT_CLIMATE) {
    o.set = min(30.0f, max(5.0f, o.set + (a == "plus" ? 0.5f : -0.5f)));
    nCall("climate", "set_temperature", o.e, ",\"temperature\":" + String(o.set, 1));
  } else if ((a == "plus" || a == "minus") && nCtMode(o)) {      // Farbtemperatur: minus = wärmer, plus = kälter
    int k = o.ct + (a == "plus" ? nCtStep(o) : -nCtStep(o));
    o.ct = k < o.ctmin ? o.ctmin : k > o.ctmax ? o.ctmax : k; o.on = true;
    nCall("light", "turn_on", o.e, ",\"color_temp_kelvin\":" + String(o.ct));
  } else if ((a == "plus" || a == "minus") && o.t == NT_LIGHT) {
    bool up = a == "plus";
    if (!o.on && up) { o.on = true; o.bri = 10; }
    else if (o.on) o.bri = min(100, max(1, up ? (o.bri == 1 ? 10 : o.bri + 10) : o.bri - 10));
    nCall("light", "turn_on", o.e, ",\"brightness_pct\":" + String(o.bri));
  }
}
// Nach 30 s ohne Berührung zurück zur Uhr
inline void nTick() {
  if (nS.mode != 0 && millis() - nS.last > 30000) { nLeaveCol(); nS.mode = 0; nS.confirm = false; }
}

// ---- Inhalt der 5 Displays als JSON ----
inline String nQ(const String& s) {
  String o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n') o += ' '; else o += c; } return o + "\"";
}
inline String nSlot(const String& n, const String& v) { return "{\"n\":" + nQ(n) + ",\"v\":" + nQ(v) + "}"; }

inline String nUiJson() {
  struct tm tm; bool haveT = getLocalTime(&tm, 5);
  char tb[8] = "--:--"; if (haveT) strftime(tb, sizeof tb, "%H:%M", &tm);
  String j = "{\"time\":\"" + String(tb) + "\",\"mode\":" + String(nS.mode) + ",\"confirm\":" + (nS.confirm ? "true" : "false") +
             ",\"err\":" + nQ(nError) + ",\"rooms\":" + String(nHome.size());
  if (nHome.empty()) return j + "}";
  NFloor& f = nFloor(); NRoom& r = nRoom();
  if (nS.mode == 1) {
    j += ",\"crumb\":" + nQ(f.name + " › " + r.name);
    j += ",\"c\":{\"floor\":" + nQ(f.name) + ",\"title\":" + nQ(r.name) + ",\"sub\":" + nQ(nRoomSummary(r));
    j += ",\"up\":" + nQ(nS.fl > 0 ? nHome[nS.fl - 1].name : "") + ",\"down\":" + nQ(nS.fl + 1 < (int)nHome.size() ? nHome[nS.fl + 1].name : "");
    j += ",\"n\":" + String(f.rooms.size()) + ",\"i\":" + String(nS.room) + "}";
    j += ",\"o\":[";
    for (int k = 0; k < 4; k++) {
      int off = k < 2 ? k - 2 : k - 1; int i = nS.room + off;
      if (k) j += ",";
      j += (i >= 0 && i < (int)f.rooms.size()) ? nSlot(f.rooms[i].name, nRoomShort(f.rooms[i])) : "null";
    }
    return j + "]}";
  }
  if (nS.mode == 2) {
    NOpt& o = nOpt();
    j += ",\"crumb\":" + nQ(f.name + " › " + r.name + " › " + o.name);
    String btn;
    switch (o.t) { case NT_LIGHT: btn = "dim"; break; case NT_ONOFF: btn = "sw"; break; case NT_CLIMATE: btn = "pm"; break; default: btn = ""; }
    float arc = -1;
    if (o.t == NT_LIGHT) arc = o.on ? o.bri / 100.0 : 0;
    else if (o.t == NT_ONOFF) arc = o.on ? 1 : 0;
    else if (o.t == NT_CLIMATE) arc = (o.set - 5) / 25.0;
    String big = o.unav ? "Offline" : (o.t == NT_LIGHT ? (o.on ? String(o.bri) + "%" : String(LT("Aus","Off"))) :
                 o.t == NT_ONOFF ? (o.on ? LT("An","On") : LT("Aus","Off")) : o.t == NT_CLIMATE ? nFmt(o.set) + "°" :
                 o.t == NT_CAMERA ? String("Live") : nStateText(o));
    String sub = o.unav ? LT("Gerät nicht erreichbar","Device unreachable") : (o.t == NT_CLIMATE ? String(LT("Raum ","Room ")) + nFmt(o.cur) + " °C" : o.t == NT_CAMERA ? LT("Bild folgt mit Display-Treiber","Image follows with display driver") : (o.pe.length() && o.pwOk ? nPowerText(o) : String("")));
    j += ",\"c\":{\"title\":" + nQ(o.name) + ",\"big\":" + nQ(big) + ",\"sub\":" + nQ(sub) + ",\"btn\":\"" + (o.unav ? "" : btn) + "\"" +
         ",\"on\":" + (o.on ? "true" : "false") + ",\"arc\":" + String(arc, 2) +
         ",\"n\":" + String(r.opts.size()) + ",\"i\":" + String(nS.opt) + "}";
    j += ",\"o\":[";
    for (int k = 0; k < 4; k++) {
      int off = k < 2 ? k - 2 : k - 1; int i = nS.opt + off;
      if (k) j += ",";
      j += (i >= 0 && i < (int)r.opts.size()) ? nSlot(r.opts[i].name, nStateText(r.opts[i])) : "null";
    }
    return j + "]}";
  }
  return j + "}";
}

// ---- Haus-Modell als JSON für die virtuelle Uhr (/api/home) ----
inline String nHomeJson() {
  String j; j.reserve(14000);
  j = "{\"home\":[";
  for (size_t fi = 0; fi < nHome.size(); fi++) {
    if (fi) j += ",";
    j += "{\"id\":\"f" + String(fi) + "\",\"name\":" + nQ(nHome[fi].name) + ",\"rooms\":[";
    for (size_t ri = 0; ri < nHome[fi].rooms.size(); ri++) {
      NRoom& r = nHome[fi].rooms[ri];
      if (ri) j += ",";
      j += "{\"id\":\"r" + String(ri) + "\",\"name\":" + nQ(r.name) + ",\"opts\":[";
      for (size_t oi = 0; oi < r.opts.size(); oi++) {
        NOpt& o = r.opts[oi];
        if (oi) j += ",";
        j += "{\"name\":" + nQ(o.name) + ",\"e\":" + nQ(o.e);
        switch (o.t) {
          case NT_LIGHT:   j += ",\"t\":\"light\",\"on\":" + String(o.on ? "true" : "false") + ",\"bri\":" + String(o.bri < 1 ? 50 : o.bri);
                           if (o.ctmax > 0) j += ",\"ct\":" + String(o.ct) + ",\"ctmin\":" + String(o.ctmin) + ",\"ctmax\":" + String(o.ctmax);
                           if (o.col) j += ",\"col\":true,\"hs\":[" + String(o.hue, 0) + "," + String(o.sat, 0) + "]";
                           break;
          case NT_ONOFF:   j += String(",\"t\":\"") + (o.e.startsWith("light.") ? "lightonoff" : "switch") + "\",\"on\":" + (o.on ? "true" : "false");
                           if (o.pe.length()) j += o.pwOk ? ",\"w\":" + String(o.pw, 1) : String(",\"w\":null");
                           break;
          case NT_CLIMATE: j += ",\"t\":\"climate\",\"cur\":" + String(o.cur, 1) + ",\"set\":" + String(o.set, 1); break;
          case NT_CAMERA:  j += ",\"t\":\"camera\",\"scene\":\"terrace\",\"avail\":" + String(o.unav ? "false" : "true"); break;
          case NT_SENSOR:
            if (o.unit == "°C" || o.unit == "%") {
              bool pct = o.unit == "%";
              j += ",\"t\":\"sensor\",\"v\":" + String(o.v, 2) + ",\"unit\":\"" + o.unit + "\"";
              if (pct) j += ",\"min\":0,\"max\":100,\"d\":0";
              else if (o.v < 5 || o.v > 30) j += ",\"min\":-20,\"max\":40";
              else j += ",\"min\":5,\"max\":30";
            } else {
              String u = o.unit.length() ? " " + o.unit : "";
              j += ",\"t\":\"sensor\",\"text\":" + nQ(nFmt(o.v, 2) + u);
            }
            break;
          default: j += ",\"t\":\"sensor\",\"text\":" + nQ(o.contact ? nContactWord(o) : nWord(o.text)) + (o.contact && o.on ? ",\"open\":true" : "");
        }
        bool un = o.t == NT_TEXT ? (o.text == "unavailable") : o.unav;
        if (o.t != NT_CAMERA) j += String(",\"unav\":") + (un ? "true" : "false");
        j += "}";
      }
      j += "]}";
    }
    j += "]}";
  }
  int sf = 0, sr = 0; nStart(sf, sr);
  return j + "],\"start\":{\"f\":" + String(sf) + ",\"r\":" + String(sr) + "},\"err\":" + nQ(nError) + "}";
}

// Befehl der virtuellen Uhr an Home Assistant; nur für gewählte Geräte erlaubt
inline bool nCallChecked(const String& dom, const String& svc, const String& eid, const String& data) {
  for (char c : dom) if (!(c >= 'a' && c <= 'z') && c != '_') return false;
  for (char c : svc) if (!(c >= 'a' && c <= 'z') && c != '_') return false;
  if (!nFind(eid)) return false;
  String extra;
  if (data.length() > 2 && data[0] == '{') extra = "," + data.substring(1, data.length() - 1);
  nCall(dom, svc, eid, extra);
  nPolled = 0;
  return true;
}
