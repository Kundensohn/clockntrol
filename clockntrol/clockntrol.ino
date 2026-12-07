// ============================================================
//  Clock'n'Trol – Firmware
//
//  - Erster Start ohne WLAN-Daten: Hotspot "ClocknTrol-Setup" mit
//    Einrichtungsseite (öffnet sich am Handy meist von selbst)
//  - Danach im Heimnetz erreichbar unter http://clockntrol.local
//  - Weboberfläche: Übersicht, Geräte, Design, Alarme, Einstellungen (WLAN, Passwort, Sicherung, Zurücksetzen)
//  - Firmware wird über USB aus der Arduino IDE aufgespielt
//  - BOOT-Taste 5 Sekunden halten: WLAN-Daten löschen
//
//  Nur Bibliotheken, die im ESP32-Paket schon enthalten sind.
//  Arduino IDE, Entwicklungsboard: "ESP32 Dev Module",
//  Partition Scheme "No OTA (2MB APP/2MB SPIFFS)"
//  Fertige Uhr (BOARD_CLOCKNTROL_S3 in hardware.h): "ESP32S3 Dev Module", Flash 16 MB,
//  PSRAM "OPI PSRAM", USB CDC On Boot "Disabled", Partition Scheme "Custom" (partitions.csv
//  im Sketch-Ordner), zusätzlich die Bibliothek JPEGDEC und GFX Library for Arduino
// ============================================================
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <LittleFS.h>
#include "hardware.h"
#include "web_pages.h"
#include "ha_client.h"
#include "nav.h"
#include "widgets.h"
#include "backup.h"
#include "lcd_s3.h"        // Displays und Touch der echten Uhr (braucht nav.h); beim Entwicklungsboard leer
#include "sim_page.h"
#include "design_page.h"
#include "i18n_js.h"

#define FW_VERSION "0.31.10"

static const char* HOSTNAME = "clockntrol";
static const char* AP_SSID  = "ClocknTrol-Setup";

WebServer   server(80);
DNSServer   dns;
Preferences prefs;

bool          apMode = false;
String        wifiSsid, wifiPass;
unsigned long buttonDownAt = 0;
unsigned long lastBlink = 0;

// ------------------------------------------------------------
//  Einstellungen
// ------------------------------------------------------------
void loadSettings() {
  prefs.begin(PREFS_NS, true);
  wifiSsid = prefs.getString("ssid", "");
  wifiPass = prefs.getString("pass", "");
  prefs.end();
}

void saveWifi(const String& ssid, const String& pass) {
  prefs.begin(PREFS_NS, false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}

void clearWifi() {
  prefs.begin(PREFS_NS, false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}

// ------------------------------------------------------------
//  WLAN
// ------------------------------------------------------------
bool connectWifi() {
  if (wifiSsid.isEmpty()) return false;
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  Serial.printf("Verbinde mit \"%s\" ", wifiSsid.c_str());
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  return WiFi.status() == WL_CONNECTED;
}

void startSetupHotspot() {
  apMode = true;
  WiFi.mode(WIFI_AP_STA);                  // STA-Teil wird für die Netzwerksuche gebraucht
  WiFi.softAP(AP_SSID);
  delay(200);
  dns.start(53, "*", WiFi.softAPIP());     // jede Adresse zeigt auf die Uhr -> Einrichtungsseite öffnet sich
  Serial.printf("Hotspot \"%s\" aktiv, Seite: http://%s/\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

// ------------------------------------------------------------
//  Webseiten
// ------------------------------------------------------------
String uptimeText() {
  unsigned long s = millis() / 1000;
  char buf[40];
  snprintf(buf, sizeof(buf), "%lu Tg. %02lu:%02lu:%02lu", s / 86400, (s / 3600) % 24, (s / 60) % 60, s % 60);
  return String(buf);
}

void pageSetup() {
  int n = WiFi.scanNetworks();
  String opts;
  for (int i = 0; i < n; i++) {
    String name = WiFi.SSID(i);
    if (name.isEmpty()) continue;
    bool dup = false;                      // gleiche Netze (mehrere Router) nur einmal
    for (int j = 0; j < i; j++) if (WiFi.SSID(j) == name) { dup = true; break; }
    if (dup) continue;
    opts += "<option value=\"" + htmlEscape(name) + "\">" + htmlEscape(name) +
            " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
  }
  WiFi.scanDelete();

  String body;
  body += F("<section><h2>Mit dem WLAN verbinden</h2><form method=\"post\" action=\"/save\">");
  body += F("<label for=\"ssid\">Netzwerk</label><select id=\"ssid\" name=\"ssid\">");
  body += opts;
  body += F("</select>");
  body += F("<label for=\"other\">Oder Name von Hand eingeben</label><input id=\"other\" name=\"other\" autocomplete=\"off\">");
  body += F("<label for=\"pass\">Passwort</label><input id=\"pass\" name=\"pass\" type=\"password\" autocomplete=\"off\">");
  body += F("<button type=\"submit\">Speichern und verbinden</button></form>");
  body += F("<p class=\"note\">Danach startet die Uhr neu und ist in deinem Netz unter <b>http://clockntrol.local</b> erreichbar.</p></section>");
  body += F("<section><h2>Netz nicht in der Liste?</h2><form method=\"get\" action=\"/\"><button class=\"ghost\">Neu suchen</button></form></section>");
  server.send(200, "text/html; charset=utf-8", wrapPage(F("Willkommen! Wähle dein WLAN aus, damit die Uhr ins Netz kommt."), body));
}

void pageStatus() {
  HaConfig hc = haLoad();
  HaResult hs = haCachedSummary();
  bool haOk = !hc.url.isEmpty() && !hc.token.isEmpty();
  String body;
  if (!haOk)
    body += F("<section class=\"notice\"><b>Home Assistant ist noch nicht verbunden.</b> Trage Adresse und Zugriffstoken unter "
              "<a href=\"/settings#ha\">Einstellungen</a> ein, dann erscheinen deine Räume und Geräte auf der Uhr.</section>");
  body += F("<div class=\"grid\"><section><h2>Uhr</h2><dl>");
  body += "<dt>Netzwerk</dt><dd>" + htmlEscape(WiFi.SSID()) + ", " + String(WiFi.RSSI()) + " dBm</dd>";
  body += "<dt>Adresse</dt><dd>" + WiFi.localIP().toString() + " (clockntrol.local)</dd>";
  body += "<dt>Läuft seit</dt><dd>" + uptimeText() + "</dd>";
  body += "<dt>Freier Speicher</dt><dd>" + String(ESP.getFreeHeap() / 1024) + " KB</dd>";
  body += "<dt>Hardware</dt><dd>" + String(BOARD_NAME) + ", " + String(ESP.getChipModel()) + ", " + String(ESP.getFlashChipSize() / (1024 * 1024)) + " MB Flash</dd>";
  body += F("</dl></section>");

  body += F("<section><h2>Home Assistant</h2><dl>");
  body += "<dt>Adresse</dt><dd>" + (hc.url.isEmpty() ? String(F("nicht eingerichtet")) : htmlEscape(hc.url)) + "</dd>";
  if (hs.ok) body += "<dt>Gefunden</dt><dd>" + String(hs.floors) + " Etagen, " + String(hs.areas) + " Räume, " + String(hs.entities) + " Geräte</dd>"
                              "<dt>Auf der Uhr</dt><dd>" + String(haSelectedCount()) + " Geräte</dd>";
  body += F("</dl><div class=\"btns\">");
  body += haOk ? F("<form method=\"get\" action=\"/ha\"><button>Geräte auswählen</button></form>")
               : F("<form method=\"get\" action=\"/settings\"><button>Verbindung einrichten</button></form>");
  body += F("</div></section>");

  body += "<section><h2>Firmware</h2><dl><dt>Version</dt><dd>" + String(FW_VERSION) + "</dd></dl>"
          "<div class=\"btns\"><button type=\"button\" class=\"ghost\" id=\"fwb\" data-v=\"" + String(FW_VERSION) + "\">Nach neuer Version suchen</button></div>"
          "<p class=\"note\" id=\"fwm\">Die Prüfung fragt GitHub über deinen Browser. Neue Versionen spielst du mit dem Web-Flasher per USB-Kabel auf; deine Einstellungen bleiben dabei erhalten.</p></section>";
  body += F(R"JS(<script>(function(){var b=document.getElementById('fwb'),m=document.getElementById('fwm'),cur=b.dataset.v,U='https://kundensohn.github.io/clockntrol/flasher/';
function cmp(a,c){a=a.split('.').map(Number);c=c.split('.').map(Number);for(var i=0;i<3;i++){var x=a[i]||0,y=c[i]||0;if(x!==y)return x>y?1:-1}return 0}
b.onclick=function(){m.textContent='Suche …';fetch(U+'manifest.json',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
if(cmp(String(j.version),cur)>0){m.textContent='Neue Version '+j.version+' verfügbar. ';var a=document.createElement('a');a.href=U;a.target='_blank';a.rel='noopener';a.textContent='Web-Flasher öffnen';m.appendChild(a);m.appendChild(document.createTextNode(' (USB-Kabel nötig). Lade vorher unter Einstellungen eine Sicherung herunter.'))}
else m.textContent='Du hast die neueste Version ('+cur+').'}).catch(function(){m.textContent='Die Prüfung hat nicht geklappt. Ist dein Gerät mit dem Internet verbunden?'})}})()</script>)JS");
  body += F("</div>");

  server.send(200, "text/html; charset=utf-8", pageFull("home", F("Übersicht"), F("Zustand der Uhr und der Verbindung zu Home Assistant."), body));
}

// ---- Home Assistant ----
// Baum aus der gespeicherten Datei Stück für Stück an den Browser schicken
// (396 Entitäten wären als ein einziger Text zu groß für den Arbeitsspeicher)
void haStreamLayout() {
  std::vector<HaFloorIdx> fl;
  haBuildIndex(fl);
  if (fl.empty()) return;

  // gespeicherte Reihenfolge anwenden
  String order = haLoadOrder();
  std::stable_sort(fl.begin(), fl.end(), [&](const HaFloorIdx& a, const HaFloorIdx& b) {
    return haOrderRank(order, 'F', a.id) < haOrderRank(order, 'F', b.id); });
  for (auto& fx : fl)
    std::stable_sort(fx.areas.begin(), fx.areas.end(), [&](const HaAreaIdx& a, const HaAreaIdx& b) {
      return haOrderRank(order, 'A', a.id) < haOrderRank(order, 'A', b.id); });

  File f = LittleFS.open(HA_LAYOUT_FILE, "r");
  if (!f) return;
  bool hasSel = haHasSelection();
  String sel = hasSel ? haLoadSelection() : String();
  String out;
  out.reserve(2400);
  out = F("<section><h2>Räume und Geräte auf der Uhr</h2>"
          "<p class=\"note\" style=\"margin-top:0\">Häkchen bei allem, was auf der Uhr erscheinen soll; ein Häkchen bei Raum oder Gerät wählt alles darunter. "
          "Ziehe ⠿, um die Reihenfolge beim Durchwischen zu ändern. Räume ohne Häkchen erscheinen nicht.</p>"
          "<div class=\"tools\"><input type=\"search\" id=\"flt\" placeholder=\"Suchen …\" aria-label=\"Räume und Geräte suchen\" oninput=\"flt(this.value)\"> "
          "<button type=\"button\" class=\"ghost\" onclick=\"fold('details.dev')\">Geräte einklappen</button> "
          "<button type=\"button\" class=\"ghost\" onclick=\"fold('details')\">Alles einklappen</button></div>"
          "<form method=\"post\" action=\"/ha/select\">"
          "<script>"
          "function sync(){document.querySelectorAll('details').forEach(function(d){"
          "var es=d.querySelectorAll('.e'),n=0;es.forEach(function(x){if(x.checked)n++});"
          "var c=d.querySelector(':scope>summary>input[type=checkbox]');"
          "if(c){c.checked=es.length>0&&n===es.length;c.indeterminate=n>0&&n<es.length}});"
          "var k=document.querySelectorAll('input.e:checked').length,m=document.getElementById('cnt');if(m)m.textContent=k+' Geräte ausgewählt'}"
          "function tog(c){c.closest('details').querySelectorAll('.e').forEach(function(x){x.checked=c.checked});sync()}"
          "function mvk(g,d){var e=g.closest('[data-mv]');"
          "var s=d<0?e.previousElementSibling:e.nextElementSibling;if(!s||s.dataset.mv!==e.dataset.mv)return;"
          "if(d<0)e.parentNode.insertBefore(e,s);else e.parentNode.insertBefore(s,e);g.focus()}"
          "var DR=null;"
          "document.addEventListener('dragstart',function(ev){var g=ev.target.closest&&ev.target.closest('.grip');if(!g){return}"
          "DR=g.closest('[data-mv]');ev.dataTransfer.effectAllowed='move';ev.dataTransfer.setData('text/plain','x');"
          "var r=g.closest('summary,h3,li')||DR;ev.dataTransfer.setDragImage(r,12,12);setTimeout(function(){DR.classList.add('dragging')},0)});"
          "document.addEventListener('dragover',function(ev){if(!DR)return;var t=ev.target.closest&&ev.target.closest('[data-mv=\"'+DR.dataset.mv+'\"]');"
          "if(!t||t===DR||t.parentNode!==DR.parentNode)return;ev.preventDefault();"
          "var r=t.getBoundingClientRect(),d=DR.getBoundingClientRect(),ov=Math.min(r.bottom,d.bottom)-Math.max(r.top,d.top),"
          "row=ov>Math.min(r.height,d.height)/2,bef=row?ev.clientX<r.left+r.width/2:ev.clientY<r.top+r.height/2;"
          "if(bef&&t.previousElementSibling===DR)return;if(!bef&&t.nextElementSibling===DR)return;"
          "t.parentNode.insertBefore(DR,bef?t:t.nextSibling)});"
          "document.addEventListener('drop',function(ev){if(DR)ev.preventDefault()});"
          "document.addEventListener('dragend',function(){if(DR){DR.classList.remove('dragging');DR=null}});"
          "document.addEventListener('keydown',function(ev){var g=ev.target.closest&&ev.target.closest('.grip');"
          "if(g&&ev.altKey&&(ev.key==='ArrowUp'||ev.key==='ArrowDown')){ev.preventDefault();mvk(g,ev.key==='ArrowUp'?-1:1)}});"
          "function saveAll(b){b.disabled=true;b.textContent='Speichere … bitte warten, das kann bis zu 30 Sekunden dauern';"
          "var ids=[].map.call(document.querySelectorAll('input.e:checked'),function(x){return x.value});"
          "var T={f:'F',a:'A',d:'D',e:'E'},ord=[].map.call(document.querySelectorAll('[data-mv]'),function(el){return T[el.dataset.mv]+'|'+el.querySelector('input[type=hidden]').value});"
          "fetch('/ha/select',{method:'POST',body:ids.join('\\n')}).then(function(r){return r.text()}).then(function(t){"
          "if(t.indexOf('ok')!==0)throw t;return fetch('/ha/order',{method:'POST',body:ord.join('\\n')})}).then(function(r){return r.text()}).then(function(t){"
          "if(t.indexOf('ok')!==0)throw t;location.href='/ha?saved='+ids.length}).catch(function(e){b.disabled=false;b.textContent='Auswahl und Reihenfolge speichern';alert('Speichern fehlgeschlagen: '+e)})}"
          "function fold(q){document.querySelectorAll(q).forEach(function(d){d.open=false})}"
          "function flt(q){q=q.trim().toLowerCase();var tx=function(e){return e.textContent.toLowerCase()};"
          "document.querySelectorAll('details.dev').forEach(function(d){var m=!q||tx(d.querySelector(':scope>summary')).indexOf(q)>=0,any=false;"
          "d.querySelectorAll('li').forEach(function(l){var h=!!q&&!m&&tx(l).indexOf(q)<0;l.hidden=h;if(!h)any=true});"
          "d.hidden=!any&&!m;if(q&&!d.hidden)d.open=true});"
          "document.querySelectorAll('details.area').forEach(function(a){var m=!q||tx(a.querySelector(':scope>summary')).indexOf(q)>=0,any=false;"
          "a.querySelectorAll('details.dev').forEach(function(d){if(m){d.hidden=false;d.querySelectorAll('li').forEach(function(l){l.hidden=false})}if(!d.hidden)any=true});"
          "a.hidden=!any&&!m;if(q&&!a.hidden)a.open=true});"
          "document.querySelectorAll('.fl').forEach(function(f){f.hidden=!!q&&!f.querySelector('details.area:not([hidden])')})}"
          "</script>");
  const char* TOG = "<input type=\"checkbox\" onclick=\"tog(this)\"> ";
  const String MV = F("<span class=\"mvs\"><span class=\"grip\" draggable=\"true\" tabindex=\"0\" role=\"button\" "
                      "title=\"Ziehen zum Sortieren (Tastatur: Alt + Pfeil hoch oder runter)\" aria-label=\"Ziehen zum Sortieren\" "
                      "onclick=\"event.preventDefault();event.stopPropagation()\">⠿</span></span>");
  for (auto& fx : fl) {
    out += String(F("<div class=\"fl\" data-mv=\"f\"><h3><input type=\"hidden\" name=\"fo\" value=\"")) + htmlEscape(fx.id) + "\">" +
           htmlEscape(fx.name) + MV + "</h3><div class=\"areas\">";
    for (auto& ax : fx.areas) {
      out += String(F("<details class=\"area\" data-mv=\"a\"><summary><input type=\"hidden\" name=\"ao\" value=\"")) + htmlEscape(ax.id) + "\">" +
             TOG + htmlEscape(ax.name) + MV + "</summary>";
      for (auto& dv : haReadArea(f, ax, order)) {
        String did = haLineId(dv.line);
        out += String(F("<details class=\"dev\" data-mv=\"d\"><summary><input type=\"hidden\" name=\"do\" value=\"")) + haTok(did) + "\">" + TOG +
               htmlEscape(dv.line.substring(dv.line.indexOf('|', 2) + 1)) + MV + "</summary><ul>";
        for (auto& line : dv.ents) {
          HaEnt e = haParseEnt(line);
          bool on = hasSel ? sel.indexOf("\n" + e.id + "\n") >= 0 : haDefaultOn(e.id, e.name, e.cls);
          out += "<li data-mv=\"e\"><input type=\"hidden\" name=\"eo\" value=\"" + haTok(e.id) + "\"><label><input class=\"e\" type=\"checkbox\" onchange=\"sync()\" name=\"e\" value=\"" + htmlEscape(e.id) + "\"" +
                 (on ? " checked" : "") + "> " + htmlEscape(e.name) + " <small>" + haTypeLabel(e.id, e.cls) + "</small></label>" + MV + "</li>";
          if (out.length() > 1500) { server.sendContent(out); out = ""; }
        }
        out += F("</ul></details>");
      }
      out += F("</details>");
    }
    out += F("</div></div>");
  }
  f.close();
  out += F("<div class=\"savebar\"><button type=\"button\" onclick=\"saveAll(this)\">Auswahl und Reihenfolge speichern</button>"
           "<span id=\"cnt\" class=\"note\" style=\"margin:0\"></span></div></form>"
           "<script>document.querySelectorAll('details').forEach(function(d){if(d.querySelector('.e:checked'))d.open=true});sync()</script></section>");
  server.sendContent(out);
}

void pageSettings(const String& note = "", bool ok = true);
void pageHa(const String& notice = "", bool ok = true) {
  HaConfig c = haLoad();
  bool configured = !c.url.isEmpty() && !c.token.isEmpty();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  server.sendContent(pageHead("ha", F("Geräte"), F("Wähle, welche Räume und Geräte auf der Uhr erscheinen.")));
  if (!notice.isEmpty()) server.sendContent(String(F("<section class=\"notice ")) + (ok ? "ok" : "err") + "\"><b>" + notice + "</b></section>");
  else if (configured && haCachedSummary().ok && !haLayoutHasDevices())
    server.sendContent(F("<section class=\"notice err\"><b>Die gespeicherte Liste ist veraltet (ohne Geräte und Sensoren). Klicke links auf „Räume neu laden“.</b></section>"));
  if (!configured) {
    server.sendContent(F("<section class=\"notice\"><b>Home Assistant ist noch nicht verbunden.</b> Trage Adresse und Zugriffstoken unter "
                         "<a href=\"/settings#ha\">Einstellungen</a> ein.</section>"));
    server.sendContent(FPSTR(PAGE_FOOT));
    server.sendContent("");
    return;
  }
  server.sendContent(F("<div class=\"cols\"><div class=\"colA\">"));
  if (!nHome.empty()) {
    String st = F("<section><h2>Startraum</h2><form method=\"post\" action=\"/ha/start\"><label for=\"sa\">Dieser Raum öffnet sich beim Antippen der Uhr zuerst</label><select id=\"sa\" name=\"a\">");
    String cur = nStartArea();
    for (auto& fl2 : nHome) for (auto& r2 : fl2.rooms)
      st += "<option value=\"" + htmlEscape(r2.aid) + "\"" + (r2.aid == cur ? " selected" : "") + ">" + htmlEscape(fl2.name + " › " + r2.name) + "</option>";
    st += F("</select><div class=\"btns\"><button type=\"submit\">Startraum speichern</button></div></form></section>");
    server.sendContent(st);
  }
  server.sendContent(F("<section><h2>Räume neu laden</h2>"
                       "<p class=\"note\" style=\"margin-top:0\">Nach Änderungen in Home Assistant (neue Geräte, Räume, Sensoren). Deine Auswahl bleibt erhalten. Das Laden dauert bis zu 20 Sekunden.</p>"
                       "<form method=\"post\" action=\"/ha/rescan\" onsubmit=\"var b=this.querySelector('button');b.disabled=true;b.textContent='Lade … (bis zu 20 Sekunden)'\">"
                       "<div class=\"btns\"><button type=\"submit\" class=\"ghost\">Räume neu laden</button></div></form></section>"));
  server.sendContent(F("</div><div class=\"colB\">"));
  haStreamLayout();
  server.sendContent(F("</div></div>"));
  server.sendContent(FPSTR(PAGE_FOOT));
  server.sendContent("");
}

void handleHaSave() {
  haSave(haNormalizeUrl(server.arg("url")), server.arg("token"));
  Serial.println("HA: starte Abfrage");
  HaResult r = haDiscover();
  Serial.printf("HA: %s (%s)\n", r.ok ? "ok" : "Fehler", r.message.c_str());
  nBuild();
  pageSettings(htmlEscape(r.message) + (r.ok ? String(F(" <a href=\"/ha\">Geräte auswählen</a>")) : String("")), r.ok);
}

void handleHaRescan() {
  Serial.println("HA: lade Räume neu");
  HaResult r = haDiscover();
  Serial.printf("HA: %s (%s)\n", r.ok ? "ok" : "Fehler", r.message.c_str());
  nBuild();
  pageHa(htmlEscape(r.message), r.ok);
}

void handleHaStart() {
  nSetStartArea(server.arg("a"));
  pageHa(F("Startraum gespeichert."), true);
}

void handleHaSelect() {
  String blob = "\n", ord;
  for (int i = 0; i < server.args(); i++) {
    const String& k = server.argName(i);
    if (k == "e")       { blob += server.arg(i); blob += '\n'; }
    else if (k == "fo") { ord += "F|" + server.arg(i) + "\n"; }
    else if (k == "ao") { ord += "A|" + server.arg(i) + "\n"; }
    else if (k == "do") { ord += "D|" + server.arg(i) + "\n"; }
    else if (k == "eo") { ord += "E|" + server.arg(i) + "\n"; }
  }
  bool okOrd = haSaveOrder(ord);
  int n = haSaveSelection(blob);
  if (!okOrd) n = -1;
  nBuild();
  if (n < 0) pageHa(F("Speichern fehlgeschlagen (Speicher der Uhr voll?)."), false);
  else pageHa("Gespeichert: " + String(n) + " Geräte erscheinen auf der Uhr.", true);
}

void handleSave() {
  String ssid = server.arg("other");
  ssid.trim();
  if (ssid.isEmpty()) ssid = server.arg("ssid");
  if (ssid.isEmpty()) {
    server.send(400, "text/html; charset=utf-8", wrapPage(F("Bitte ein Netzwerk auswählen."), F("<a href=\"/\">Zurück</a>")));
    return;
  }
  saveWifi(ssid, server.arg("pass"));
  server.send(200, "text/html; charset=utf-8",
              wrapPage("Gespeichert. Die Uhr verbindet sich jetzt mit „" + htmlEscape(ssid) +
                       "“. Verbinde dein Handy wieder mit deinem WLAN und öffne http://clockntrol.local",
                       F("<p class=\"note\">Klappt die Verbindung nicht, erscheint der Hotspot ClocknTrol-Setup nach etwa 20 Sekunden wieder.</p>")));
  delay(1500);
  ESP.restart();
}

void handleForget() {
  clearWifi();
  server.send(200, "text/html; charset=utf-8", wrapPage(F("WLAN-Daten gelöscht. Verbinde dich mit dem Hotspot ClocknTrol-Setup."), ""));
  delay(1000);
  ESP.restart();
}

void handleReboot() {
  server.send(200, "text/html; charset=utf-8", wrapPage(F("Die Uhr startet neu. Lade die Seite in ein paar Sekunden neu."), F("<a href=\"/\">Neu laden</a>")));
  delay(800);
  ESP.restart();
}

// Auslieferungszustand: alle Einstellungen und alle Dateien im Flash löschen
void handleFactory() {
  server.send(200, "text/html; charset=utf-8",
              wrapPage(F("Die Uhr wird zurückgesetzt und startet neu. Das dauert etwa 10 Sekunden. Verbinde dich danach mit dem Hotspot ClocknTrol-Setup."), ""));
  delay(800);
  prefs.begin(PREFS_NS, false);
  prefs.clear();
  prefs.end();
  LittleFS.format();                                   // Design, Räume, Auswahl, Reihenfolge
  Serial.println("Auslieferungszustand hergestellt");
  delay(300);
  ESP.restart();
}

// ---- Design ----
String designName() {                                  // erlaubt nur [a-z0-9_], höchstens 12 Zeichen
  String n = server.arg("n");
  if (n.length() == 0 || n.length() > 12) return "";
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return "";
  }
  return n;
}

// ---- Virtuelle Uhr ----
void nMaybePoll() { if (nS.mode != 0 && millis() - nPolled > 4000) nPoll(); }
void sendUi() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", nUiJson());
}
void handleUi() { nTick(); nMaybePoll(); sendUi(); }
void handleNav() {
  String a = server.arg("a");
  if (a == "tap") { nTapCenter(); nPolled = 0; }
  else if (a == "l") nSwipeH(1);
  else if (a == "r") nSwipeH(-1);
  else if (a == "u") nSwipeV(1);
  else if (a == "d") nSwipeV(-1);
  else nAct(a);
  nMaybePoll();
  sendUi();
}

// ---- Ereignisse (Popup bei Klingel usw.) ----
void pageAlert(const String& note) {
  String b;
  if (note.length()) b += String(F("<section class=\"notice ")) + (note.startsWith("Gespeichert") ? "ok" : "err") + "\"><b>" + htmlEscape(note) + "</b></section>";
  b += F("<section><p style=\"margin-top:0\">Ändert sich in Home Assistant ein Auslöser, den du hier wählst, übernimmt ein Popup alle fünf Displays: "
         "außen läutet eine Glocke, in der Mitte stehen Titel und Restzeit. Optional zeigt die Mitte ein Kamerabild und einen Knopf, der in Home Assistant etwas auslöst. "
         "Ein Text-Helfer als Auslöser zeigt seinen Text als Titel, so lassen sich viele Meldungen in einem Alarm sammeln. "
         "<a href=\"/alert/help\">Ausführliche Anleitung</a></p>"
         "<details><summary style=\"cursor:pointer\">Sicherheit und Haftung</summary>"
         "<p class=\"note\">Eine Aktion führt in Home Assistant wirklich etwas aus, zum Beispiel die Haustür zu öffnen. Die Weboberfläche hat standardmäßig keinen Passwortschutz "
         "(einschalten unter <a href=\"/settings#auth\">Einstellungen</a>): Jeder in deinem Netzwerk, der die Uhr aufrufen oder berühren kann, kann Alarme und Aktionen ändern oder auslösen. "
         "Richte Aktionen nur ein, wenn du dir dieses Risikos bewusst bist, und nimm für Türen nur Entitäten, die du dafür freigeben willst. "
         "Die Alarmfunktion ist keine Alarmanlage und ersetzt keine Rauch-, Wasser- oder Einbruchmelder. Es gibt keine Gewähr, dass ein Alarm ankommt oder eine Aktion ausgeführt wird; "
         "für Schäden, auch durch unbeabsichtigt geöffnete Türen, haftet der Autor im gesetzlich zulässigen Rahmen nicht.</p></details></section>");
  b += F("<form method=\"post\" action=\"/alert\"><div class=\"grid\">");
  bool firstFree = true;
  for (int i = 0; i < AL_MAX; i++) {
    AlRule& r = alRules[i]; String n = String(i);
    bool used = r.trig.length() > 0, open = used;
    if (!used && firstFree) { open = true; firstFree = false; }
    auto sel = [&](const char* k, const String& id, const String& val, const char* none) {
      String h = "<select id=\"" + id + n + "\" name=\"" + id + n + "\" data-k=\"" + k + "\" data-v=\"" + htmlEscape(val) + "\"><option value=\"\">" + none + "</option>";
      if (val.length()) h += "<option value=\"" + htmlEscape(val) + "\" selected>" + htmlEscape(val) + "</option>";
      return h + "</select>";
    };
    b += String(F("<section style=\"padding:0\"><details class=\"al\"")) + (open ? " open" : "") + "><summary>Alarm " + String(i + 1) +
         (used ? "<span class=\"pill on\">aktiv</span>" : "<span class=\"pill\">frei</span>") + "</summary><div class=\"in\"><div class=\"r2\">";
    b += "<div class=\"full\"><label for=\"t" + n + "\">Auslöser</label>" + sel("t", "t", r.trig, "Aus (kein Alarm)") + "</div>";
    b += "<div class=\"full\"><label for=\"x" + n + "\">Oder eigene Entität (ersetzt die Auswahl, zum Beispiel ein Sensor)</label><input id=\"x" + n + "\" name=\"x" + n + "\" value=\"\" placeholder=\"sensor.beispiel\" autocomplete=\"off\"></div>";
    b += "<div><label for=\"o" + n + "\">Auslösen bei Zustand</label><input id=\"o" + n + "\" name=\"o" + n + "\" value=\"" + htmlEscape(r.on) + "\" placeholder=\"leer = jede Änderung\" autocomplete=\"off\" title=\"Leer: jede Änderung außer aus, geschlossen, unbekannt, idle\"></div>";
    b += "<div><label for=\"s" + n + "\">Popup bleibt (Sekunden)</label><input id=\"s" + n + "\" name=\"s" + n + "\" type=\"number\" min=\"5\" max=\"300\" value=\"" + String(used ? r.sec : 30) + "\"></div>";
    b += "<div class=\"full\"><label for=\"n" + n + "\">Titel im Popup</label><input id=\"n" + n + "\" name=\"n" + n + "\" value=\"" + htmlEscape(r.title) + "\" placeholder=\"Es klingelt\"></div>";
    b += "<div class=\"full\"><label for=\"c" + n + "\">Kamera (zeigt ihr Bild auf der Mitte der Uhr)</label>" + sel("c", "c", r.cam, "Keine") + "</div>";
    b += "<div><label for=\"a" + n + "\">Aktion des Knopfs</label>" + sel("a", "a", r.act, "Keine") + "</div>";
    b += "<div><label for=\"b" + n + "\">Beschriftung des Knopfs</label><input id=\"b" + n + "\" name=\"b" + n + "\" value=\"" + htmlEscape(r.actName) + "\" placeholder=\"Tür öffnen\"></div>";
    b += "<div class=\"full\"><label style=\"color:var(--ink)\"><input type=\"checkbox\" name=\"h" + n + "\" value=\"1\"" + String(!used || r.hold ? " checked" : "") + ">Knopf gedrückt halten (sonst genügt ein Tippen)</label></div></div>";
    if (used) b += "<div class=\"btns\"><button type=\"button\" class=\"ghost\" onclick=\"fetch('/api/alert/test?i=" + n + "',{method:'POST'}).then(function(){this.textContent='Popup läuft'}.bind(this))\">Popup testen</button></div>";
    b += "</div></details></section>";
  }
  b += F("</div><div class=\"savebar\"><button type=\"submit\">Alarme speichern</button><span class=\"note\" style=\"margin:0\">Die Uhr fragt Home Assistant alle 2 Sekunden. Höchstens 5 Alarme.</span></div></form>");
  b += FPSTR(ALERT_JS);
  server.send(200, "text/html; charset=utf-8", pageFull("alert", F("Alarme"), F("Ereignisse, bei denen die Uhr ein Popup zeigt."), b));
}

void handleAlertSave() {
  String rows[AL_MAX];
  for (int i = 0; i < AL_MAX; i++) {
    String n = String(i);
    String t = server.arg("t" + n), c = server.arg("c" + n), a = server.arg("a" + n), x = server.arg("x" + n);
    t.trim(); c.trim(); a.trim(); x.trim();
    if (x.length()) t = x;                                   // eigene Entität ersetzt die Auswahl
    if (!t.length()) continue;
    if (!wgEntityOk(t) || (c.length() && !wgEntityOk(c)) || (a.length() && !wgEntityOk(a))) { pageAlert("Regel " + String(i + 1) + ": Entität nicht gültig, nichts gespeichert."); return; }
    int s = server.arg("s" + n).toInt(); if (s == 0) s = 30; s = constrain(s, 5, 300);
    rows[i] = t + "|" + alClean(server.arg("n" + n)) + "|" + c + "|" + a + "|" + alClean(server.arg("b" + n)) + "|" + String(s) + "|" + (server.hasArg("h" + n) ? "1" : "0") + "|" + alClean(server.arg("o" + n));
  }
  pageAlert(alSave(rows) ? "Gespeichert." : "Speichern fehlgeschlagen (Flash voll?).");
}

// Kamerabild von Home Assistant durchreichen (nur Kameras aus Ereignis-Regeln oder der Geräteauswahl)
void handleCamera() {
  String e = server.arg("e");
  if (!alCameraAllowed(e)) { server.send(403, "text/plain", "nein"); return; }
  HaConfig c = haLoad();
  String url = (c.url.isEmpty() || c.token.isEmpty() || WiFi.status() != WL_CONNECTED) ? String("") : haResolveHost(haNormalizeUrl(c.url));
  if (url.isEmpty()) { server.send(503, "text/plain", "HA nicht erreichbar"); return; }
  WiFiClient plain; WiFiClientSecure tls; HTTPClient http;
  http.setConnectTimeout(4000); http.setTimeout(8000); http.useHTTP10(true);
  bool began;
  if (url.startsWith("https://")) { tls.setInsecure(); began = http.begin(tls, url + "/api/camera_proxy/" + e); }
  else                            { began = http.begin(plain, url + "/api/camera_proxy/" + e); }
  if (!began) { server.send(502, "text/plain", "Adresse"); return; }
  http.addHeader("Authorization", "Bearer " + c.token);
  int code = http.GET();
  if (code != 200) { http.end(); server.send(502, "text/plain", "Kamera " + String(code)); return; }
  int len = http.getSize();
  WiFiClient* s = http.getStreamPtr();
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(len > 0 ? len : CONTENT_LENGTH_UNKNOWN);
  server.send(200, "image/jpeg", "");
  uint8_t buf[1024]; int left = len; unsigned long t0 = millis();
  while ((http.connected() || s->available()) && (len < 0 || left > 0) && millis() - t0 < 8000) {
    int av = s->available();
    if (av > 0) { int n = s->readBytes(buf, min(av, (int)sizeof(buf))); server.sendContent((const char*)buf, n); if (len > 0) left -= n; t0 = millis(); }
    else delay(2);
  }
  if (len <= 0) server.sendContent("");
  http.end();
}

// ---- Sicherung ----
void pageRestore() {
  String b = F("<section><h2>Datei wählen</h2>"
               "<p class=\"note\" style=\"margin-top:0\">Wähle die Datei, die du vorher unter „Einstellungen“, „Sicherung“ heruntergeladen hast. "
               "Geräteauswahl, Reihenfolge, Startraum, Ereignisse und Design auf der Uhr werden dadurch ersetzt. WLAN bleibt, wie es ist. "
               "Spiele nur Sicherungen aus eigener Quelle ein.</p>"
               "<input type=\"file\" id=\"bkf\" accept=\".json,application/json\">"
               "<p id=\"bkm\" class=\"note\"></p>"
               "<button type=\"button\" id=\"bkr\" disabled>Wiederherstellen</button></section>");
  b += F(R"JS(<script>(function(){
var $=function(i){return document.getElementById(i)},T=null;
$('bkf').onchange=function(){T=null;$('bkr').disabled=true;var f=this.files[0];if(!f)return;
 var r=new FileReader();r.onload=function(){var o;try{o=JSON.parse(r.result)}catch(e){}
  if(!o||o.clockback!==1||!o.files||!o.prefs){$('bkm').textContent='Das ist keine Sicherung dieser Uhr.';return}
  T=o;var n=Object.keys(o.files).length;
  $('bkm').textContent='Sicherung erkannt: '+n+' Dateien'+(o.prefs.haurl?', Home Assistant: '+o.prefs.haurl:'')+(o.prefs.hatoken?', mit Token.':', ohne Token (ein vorhandenes Token bleibt).');
  $('bkr').disabled=false};r.readAsText(f)};
function post(u,b){return fetch(u,{method:'POST',body:b}).then(function(r){if(!r.ok)throw new Error(u);return r.text()})}
function chunks(s){var a=[],i=0,e,c;while(i<s.length){e=Math.min(i+6000,s.length);c=s.charCodeAt(e-1);if(e<s.length&&c>=0xD800&&c<0xDC00)e--;a.push(s.slice(i,e));i=e}return a.length?a:['']}
$('bkr').onclick=function(){if(!T)return;
 if(!confirm('Die jetzige Einrichtung auf der Uhr wird ersetzt'+(T.prefs.haurl?' und die Home-Assistant-Adresse auf '+T.prefs.haurl+' gesetzt':'')+'. Fortfahren?'))return;
 $('bkr').disabled=true;$('bkm').textContent='Wird zurückgespielt …';
 var jobs=[],k;jobs.push(function(){return post('/restore/begin','')});
 for(k in T.prefs)(function(k){if(typeof T.prefs[k]==='string')jobs.push(function(){return post('/restore/pref?k='+encodeURIComponent(k),T.prefs[k])})})(k);
 for(k in T.files)(function(k){if(typeof T.files[k]!=='string')return;chunks(T.files[k]).forEach(function(s,i){jobs.push(function(){return post('/restore/file?p='+encodeURIComponent(k)+'&part='+i,s)})})})(k);
 var p=Promise.resolve(),done=0;
 jobs.forEach(function(j){p=p.then(j).then(function(){done++;$('bkm').textContent='Wird zurückgespielt … '+Math.round(done*100/jobs.length)+' %'})});
 p.then(function(){$('bkm').textContent='Gespeichert. Die Uhr lädt jetzt die Räume neu …';return post('/restore/done','')})
  .then(function(t){$('bkm').textContent=t})
  .catch(function(){$('bkm').textContent='Das hat nicht geklappt. Die Einrichtung auf der Uhr kann jetzt unvollständig sein. Versuche es mit derselben Datei noch einmal.';$('bkr').disabled=false})};
})()</script><p class="note"><a href="/settings">← Einstellungen</a></p>)JS");
  server.send(200, "text/html; charset=utf-8", pageFull("settings", F("Sicherung wiederherstellen"), F("Spielt eine gespeicherte Einrichtung zurück."), b));
}

void handleBackup()       { bkSend(server, FW_VERSION, server.arg("t") == "1"); }
void handleRestoreBegin() { bkClear(); server.send(200, "text/plain", "ok"); }
void handleRestorePref() {
  bool ok = bkSetPref(server.arg("k"), server.arg("plain"));
  server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "abgelehnt");
}
void handleRestoreFile() {
  bool ok = bkPutFile(server.arg("p"), server.arg("part").toInt(), server.arg("plain"));
  server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "abgelehnt oder Flash voll");
}
void handleRestoreDone() {
  alLoad(); alActive = -1; authLoad();
  String msg = "Wiederhergestellt: " + String(haSelectedCount()) + " Geräte erscheinen auf der Uhr.";
  HaConfig c = haLoad();
  if (!c.url.isEmpty() && !c.token.isEmpty()) {
    HaResult r = haDiscover();
    msg += r.ok ? " " + r.message
                : " Die Räume konnten nicht geladen werden (" + r.message + "). Unter „Geräte“ kannst du sie neu laden.";
  } else {
    msg += " Home Assistant ist noch nicht verbunden. Trage das Token unter „Einstellungen“ ein.";
  }
  nBuild();
  server.send(200, "text/plain; charset=utf-8", msg);
}

// ---------- Optionaler Passwortschutz der Weboberfläche (Benutzer "admin") ----------
#define AUTH_FILE "/auth.txt"
static bool authAlert = false;                        // nach dem Setzen: Hinweis mit Benutzername als Popup zeigen
static String authPw;                                  // leer = kein Schutz (Standard)
void authLoad() {
  authPw = "";
  File f = LittleFS.open(AUTH_FILE, "r");
  if (f) { authPw = f.readStringUntil('\n'); authPw.trim(); f.close(); }
}
bool authGate() {                                      // im Einrichtungs-Hotspot nie gesperrt
  if (apMode || !authPw.length()) return true;
  if (server.authenticate("admin", authPw.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "Clock'n'Trol");
  return false;
}
void onA(const char* uri, HTTPMethod m, WebServer::THandlerFunction fn) {
  server.on(uri, m, [fn]() { if (authGate()) fn(); });
}
void pageSettings(const String& note, bool ok) {
  HaConfig c = haLoad();
  String b;
  if (note.length()) b += String(F("<section class=\"notice ")) + (ok ? "ok" : "err") + "\"><b>" + note + "</b></section>";
  if (authAlert) {
    authAlert = false;
    b += String(F("<script>addEventListener('load',function(){alert('")) + LT("Passwort gesetzt.\\n\\nZum Anmelden brauchst du:\\nBenutzername: admin\\nPasswort: das eben gesetzte", "Password set.\\n\\nTo sign in you need:\\nUser name: admin\\nPassword: the one you just set") + F("')})</script>");
  }
  b += F("<div class=\"grid\">");
  b += F("<section id=\"ha\"><h2>Verbindung zu Home Assistant</h2><form method=\"post\" action=\"/ha/save\" "
         "onsubmit=\"var b=this.querySelector('button');b.disabled=true;b.textContent='Verbinde … (bis zu 20 Sekunden)'\">"
         "<label for=\"url\">Adresse</label><input id=\"url\" name=\"url\" placeholder=\"homeassistant.local:8123\" autocomplete=\"off\" value=\"");
  b += htmlEscape(c.url);
  b += F("\"><label for=\"token\">Zugriffstoken</label><input id=\"token\" name=\"token\" type=\"password\" autocomplete=\"off\" placeholder=\"");
  b += c.token.isEmpty() ? F("Langlebiges Zugriffstoken einfügen") : F("gespeichert, leer lassen zum Behalten");
  b += F("\"><div class=\"btns\"><button type=\"submit\">Speichern und Räume laden</button></div></form>"
         "<p class=\"note\">Das Token erzeugst du in Home Assistant unter deinem Profil, ganz unten bei „Langlebige Zugriffstoken“.</p></section>");

  b += "<section><h2>WLAN</h2><dl><dt>Netzwerk</dt><dd>" + htmlEscape(WiFi.SSID()) + "</dd><dt>Signal</dt><dd>" + String(WiFi.RSSI()) + " dBm</dd></dl>"
       "<div class=\"btns\"><form method=\"post\" action=\"/forget\" onsubmit=\"return confirm('WLAN-Daten löschen? Die Uhr startet danach wieder mit dem Hotspot ClocknTrol-Setup.')\">"
       "<button class=\"ghost\">WLAN wechseln</button></form></div></section>";

  b += String(F("<section id=\"auth\"><h2>Passwortschutz")) + (authPw.length() ? "<span class=\"pill on\">aktiv</span>" : "<span class=\"pill\">aus</span>") + "</h2>";
  b += F("<p class=\"note\" style=\"margin-top:0\">Optional. Mit Passwort fragt die Uhr beim Öffnen der Webseiten nach Benutzer <b>admin</b> und dem Passwort. "
         "Das schützt vor zufälligem Zugriff im Heimnetz, mehr nicht: Die Seite läuft unverschlüsselt (HTTP). Die Touch-Bedienung an der Uhr bleibt frei. "
         "Vergessen? Dann Uhr zurücksetzen oder den Flash komplett löschen.</p>"
         "<p style=\"font-size:16px;margin:14px 0 4px;color:var(--ink)\">Benutzername zum Anmelden: <b>admin</b></p>"
         "<form method=\"post\" action=\"/auth\"><label for=\"pw\">Neues Passwort (4 bis 32 Zeichen)</label>"
         "<input id=\"pw\" type=\"password\" name=\"pw\" maxlength=\"32\" autocomplete=\"new-password\"><div class=\"btns\"><button>Passwort setzen</button>");
  if (authPw.length()) b += F("<button name=\"remove\" value=\"1\" class=\"ghost\">Passwort entfernen</button>");
  b += F("</div></form></section>");

  b += F("<section><h2>Sicherung</h2>"
         "<p class=\"note\" style=\"margin-top:0\">Speichert Home-Assistant-Adresse, Geräteauswahl, Reihenfolge, Startraum, Alarme und Design als Datei auf deinem Gerät. WLAN-Daten und Passwort sind nicht enthalten.</p>"
         "<label style=\"color:var(--ink)\"><input type=\"checkbox\" id=\"bkt\">Home-Assistant-Token mitsichern</label>"
         "<p class=\"note\">Mit Token lässt sich alles ohne Neueingabe wiederherstellen. Die Datei gibt dann aber Zugriff auf dein Home Assistant: sicher aufbewahren und nicht weitergeben.</p>"
         "<div class=\"btns\"><button type=\"button\" id=\"bkd\">Sicherung herunterladen</button>"
         "<form method=\"get\" action=\"/restore\"><button class=\"ghost\">Wiederherstellen</button></form></div>"
         "<p id=\"bkm\" class=\"note\"></p></section>");
  b += F(R"JS(<script>document.getElementById('bkd').onclick=function(){
var m=document.getElementById('bkm');m.textContent='Sicherung wird geladen …';
fetch('/backup?t='+(document.getElementById('bkt').checked?1:0),{cache:'no-store'}).then(function(r){if(!r.ok)throw 0;return r.blob()}).then(function(b){
var d=new Date(),p=function(n){return(n<10?'0':'')+n},a=document.createElement('a');
a.href=URL.createObjectURL(b);a.download='uhr-sicherung-'+d.getFullYear()+p(d.getMonth()+1)+p(d.getDate())+'.json';
document.body.appendChild(a);a.click();a.remove();
m.textContent='Gespeichert als '+a.download+' ('+Math.max(1,Math.round(b.size/1024))+' KB).'}).catch(function(){m.textContent='Das hat nicht geklappt. Versuche es noch einmal.'})}</script>)JS");

  b += F("<section><h2>Neustart und Zurücksetzen</h2>"
         "<div class=\"btns\"><form method=\"post\" action=\"/reboot\"><button class=\"ghost\">Neu starten</button></form></div>"
         "<h3 style=\"color:var(--danger);margin-top:22px\">Auslieferungszustand</h3>"
         "<p class=\"note\" style=\"margin-top:0\">Löscht WLAN-Daten, Home-Assistant-Zugang, Geräteauswahl, Reihenfolge, Startraum, Alarme, Passwort und das gespeicherte Design. "
         "Lade vorher eine Sicherung herunter, wenn du die Einrichtung behalten willst. Danach zeigt die Uhr wieder den Hotspot ClocknTrol-Setup.</p>"
         "<form method=\"post\" action=\"/factory\" onsubmit=\"return confirm('Wirklich alles löschen und die Uhr in den Auslieferungszustand zurücksetzen? Das lässt sich nicht rückgängig machen.')\">"
         "<div class=\"btns\"><button class=\"danger\">Alles zurücksetzen</button></div></form></section></div>");
  b += "<p class=\"note\">Clock'n'Trol Firmware " + String(FW_VERSION) + " · <a href=\"https://github.com/Kundensohn/clockntrol\" target=\"_blank\" rel=\"noopener\">Quellcode und Anleitungen auf GitHub</a> · Lizenz CC BY-NC-SA 4.0</p>";
  server.send(200, "text/html; charset=utf-8", pageFull("settings", F("Einstellungen"), F("Verbindung, Sicherheit und Wartung der Uhr."), b));
}
void handleAuthSave() {
  if (server.hasArg("remove")) { LittleFS.remove(AUTH_FILE); authPw = ""; pageSettings("Passwort entfernt."); return; }
  String pw = server.arg("pw"); pw.trim();
  if (pw.length() < 4 || pw.length() > 32 || pw.indexOf('\n') >= 0) { pageSettings("Das Passwort braucht 4 bis 32 Zeichen.", false); return; }
  File f = LittleFS.open(AUTH_FILE, "w");
  if (!f) { pageSettings("Speichern fehlgeschlagen.", false); return; }
  f.print(pw + "\n"); f.close();
  authPw = pw;
  authAlert = true;
  pageSettings(LT("Passwort gesetzt. Benutzername zum Anmelden: admin", "Password set. User name for signing in: admin"));   // Popup mit Benutzername; danach fragt der Browser nach dem Passwort
}

void setupWeb() {
  onA("/", HTTP_GET, []() { apMode ? pageSetup() : pageStatus(); });
  onA("/save", HTTP_POST, handleSave);
  onA("/ha", HTTP_GET, []() {
    String note; bool ok = true;
    if (server.hasArg("saved")) {
      int want = server.arg("saved").toInt(), got = haSelectedCount();
      ok = want == got;
      note = ok ? "Gespeichert: " + String(got) + " Geräte erscheinen auf der Uhr." :
                  "Nur " + String(got) + " von " + String(want) + " Geräten wurden gespeichert.";
    }
    pageHa(note, ok);
  });
  onA("/ha/select", HTTP_POST, []() {            // Auswahl als Klartext: eine Entity-ID pro Zeile
    String body = server.arg("plain");
    int n = haSaveSelection("\n" + body + "\n");
    Serial.printf("HA: Auswahl %d Bytes, %d Geräte gespeichert, frei %u\n", (int)body.length(), n, (unsigned)ESP.getFreeHeap());
    server.send(n < 0 ? 500 : 200, "text/plain", n < 0 ? "Fehler: Flash voll" : "ok " + String(n));
  });
  onA("/ha/order", HTTP_POST, []() {             // Reihenfolge: Zeilen wie "F|id", "A|id", "D|kennung", "E|kennung"
    String body = server.arg("plain");
    bool ok = haSaveOrder(body + "\n");
    nBuild();
    Serial.printf("HA: Reihenfolge %d Bytes, %s\n", (int)body.length(), ok ? "ok" : "Fehler");
    server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "Fehler: Flash voll");
  });
  onA("/ha/save", HTTP_POST, handleHaSave);
  // /ha/select und /ha/order siehe oben
  onA("/ha/start", HTTP_POST, handleHaStart);
  onA("/ha/rescan", HTTP_POST, handleHaRescan);
  onA("/sim", HTTP_GET, []() {
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8", (const char*)SIM_GZ, SIM_GZ_LEN);
  });
  onA("/design", HTTP_GET, []() {                // Designer mit eingebetteter virtueller Uhr als Vorschau
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8", (const char*)DESIGN_GZ, DESIGN_GZ_LEN);
  });
  onA("/design/file", HTTP_GET, []() {           // liefert /design/<n>.txt (Base64-Bild bzw. Theme-JSON)
    String n = designName();
    if (!n.length() || !LittleFS.exists("/design/" + n + ".txt")) { server.send(404, "text/plain", "-"); return; }
    File f = LittleFS.open("/design/" + n + ".txt", "r");
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(f, n == "theme" ? "application/json" : "text/plain");
    f.close();
  });
  onA("/design/file", HTTP_POST, []() {          // Teilweise hochladen: part 0 überschreibt, danach anhängen
    String n = designName();
    if (!n.length()) { server.send(400, "text/plain", "Name"); return; }
    LittleFS.mkdir("/design");
    File f = LittleFS.open("/design/" + n + ".txt", server.arg("part").toInt() == 0 ? "w" : "a");
    if (!f) { server.send(500, "text/plain", "Fehler"); return; }
    String body = server.arg("plain");
    size_t w = f.print(body);
    f.close();
#if !DISPLAY_VIRTUAL
    lcdDesignChanged();                                // Uhr lädt das Design neu, sobald der Upload ruhig ist
#endif
    server.send(w == body.length() ? 200 : 500, "text/plain", w == body.length() ? "ok" : "Flash voll");
  });
  onA("/design/reset", HTTP_POST, []() {
    int c;
    do {                                               // in Runden löschen, damit auch mehr als 20 Dateien (Pulsieren) verschwinden
      File d = LittleFS.open("/design");
      String names[20]; c = 0;
      if (d) { for (File e = d.openNextFile(); e && c < 20; e = d.openNextFile()) { String nm = e.name(); int sl = nm.lastIndexOf('/'); names[c++] = "/design/" + nm.substring(sl + 1); } d.close(); }
      for (int i = 0; i < c; i++) LittleFS.remove(names[i]);
    } while (c == 20);
#if !DISPLAY_VIRTUAL
    lcdDesignChanged();
#endif
    server.send(200, "text/plain", "ok");
  });
#if !DISPLAY_VIRTUAL
  onA("/api/touchlog", HTTP_GET, []() {          // letzte Touch-Ereignisse als Text (zur Fehlersuche)
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", tpLogText());
  });
  onA("/api/lcdopt", HTTP_GET, []() {            // Einstellungen und Messwerte der Wisch-Animation: ?hw=0|1&vs=0|1&vinv=0|1&q=0|1
    int hw = server.hasArg("hw") ? server.arg("hw").toInt() : -1;
    int vs = server.hasArg("vs") ? server.arg("vs").toInt() : -1;
    int vi = server.hasArg("vinv") ? server.arg("vinv").toInt() : -1;
    int qq = server.hasArg("q") ? server.arg("q").toInt() : -1;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", lcdOptText(hw, vs, vi, qq));
  });
#endif
  onA("/api/home", HTTP_GET, []() {
    if (millis() - nPolled > 3000) nPoll();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", nHomeJson());
  });
  onA("/api/call", HTTP_POST, []() {
    bool ok = nCallChecked(server.arg("domain"), server.arg("service"), server.arg("entity_id"), server.arg("data"));
    server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "abgelehnt");
  });
  onA("/api/widget", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", wgGet(server.arg("t"), server.arg("e"), server.arg("f")));
  });
  onA("/alert", HTTP_GET, []() { pageAlert(""); });
  onA("/alert", HTTP_POST, handleAlertSave);
  onA("/alert/help", HTTP_GET, []() { server.send(200, "text/html; charset=utf-8", pageFull("alert", F("Anleitung: Alarme einrichten"), F("So richtest du Popups für Klingel, Fenster, Wassermelder und Kameras ein."), FPSTR(ALERT_HELP))); });
  onA("/api/alert", HTTP_GET, []() { server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", alJson()); });
  onA("/api/alert/test", HTTP_POST, []() {
    int i = server.arg("i").toInt();
    bool ok = i >= 0 && i < AL_MAX && alRules[i].trig.length();
    if (ok) alStart(i);
    server.send(ok ? 200 : 404, "text/plain", ok ? "ok" : "keine Regel");
  });
  onA("/api/alert/dismiss", HTTP_POST, []() { alEnd(); server.send(200, "text/plain", "ok"); });
  onA("/api/alert/open", HTTP_POST, []() { bool ok = alRunAction(); server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "abgelehnt"); });
  onA("/api/camera", HTTP_GET, handleCamera);
  onA("/api/ents", HTTP_GET, []() {
    String d = server.arg("d"), list;
    for (char c : d) if (!(c >= 'a' && c <= 'z') && c != '_' && c != ',') { server.send(400, "text/plain", "d"); return; }
    int pos = 0;
    while (pos <= (int)d.length()) { int c = d.indexOf(',', pos); if (c < 0) c = d.length(); String w = d.substring(pos, c); pos = c + 1; if (w.length()) { if (list.length()) list += ","; list += "'" + w + "'"; } }
    String tpl = "{% for s in (states | selectattr('domain','in',[" + list + "]) | list)[:500] %}{{ s.entity_id }}|{{ s.name | replace('|',' ') }}|{{ (area_name(s.entity_id) or '') | replace('|',' ') }}\n{% endfor %}", out;
    if (!nHaRequest("/api/template", "{\"template\":\"" + haJsonEscape(tpl) + "\"}", &out)) { server.send(502, "text/plain", nError); return; }
    server.send(200, "text/plain; charset=utf-8", out);
  });
  onA("/api/ui", HTTP_GET, handleUi);
  onA("/api/nav", HTTP_POST, handleNav);
  onA("/forget", HTTP_POST, handleForget);
  onA("/reboot", HTTP_POST, handleReboot);
  onA("/factory", HTTP_POST, handleFactory);
  onA("/backup", HTTP_GET, handleBackup);
  onA("/restore", HTTP_GET, pageRestore);
  onA("/restore/begin", HTTP_POST, handleRestoreBegin);
  onA("/restore/pref", HTTP_POST, handleRestorePref);
  onA("/restore/file", HTTP_POST, handleRestoreFile);
  onA("/restore/done", HTTP_POST, handleRestoreDone);
  onA("/settings", HTTP_GET, []() { pageSettings(); });
  onA("/lang", HTTP_POST, []() {                  // Sprache der Uhr und der Weboberfläche: ?l=de|en
    langSave(server.arg("l") == "en" ? 1 : 0);
    server.sendHeader("Set-Cookie", String("lang=") + (gLang == 1 ? "en" : "de") + "; Path=/; Max-Age=31536000; SameSite=Lax");
    server.send(200, "text/plain", "ok");
  });
  onA("/i18n.js", HTTP_GET, []() {                // Übersetzungsskript (Deutsch -> Englisch)
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "application/javascript; charset=utf-8", (const char*)I18N_GZ, I18N_GZ_LEN);
  });
  onA("/auth", HTTP_POST, handleAuthSave);
  server.onNotFound([]() {
    if (apMode) {                          // Handys prüfen beliebige Adressen -> zur Einrichtung umleiten
      server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain; charset=utf-8", "Nicht gefunden");
    }
  });
  server.begin();
}

// ------------------------------------------------------------
//  Start und Hauptschleife
// ------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nClock'n'Trol Firmware %s auf %s\n", FW_VERSION, BOARD_NAME);

  pinMode(PIN_SETUP_BUTTON, INPUT_PULLUP);
  if (PIN_STATUS_LED >= 0) pinMode(PIN_STATUS_LED, OUTPUT);

#if !DISPLAY_VIRTUAL
  lcdBegin();                                          // Displays zuerst, damit die Uhr schon beim Start etwas zeigt
  tpBegin();
  lcdBoot(FW_VERSION);
#endif

  if (!LittleFS.begin(true)) Serial.println("LittleFS konnte nicht gestartet werden");
  prefsMigrate();                                      // Einstellungen aus Version 0.14 und älter übernehmen
  loadSettings();
  if (connectWifi()) {
    Serial.printf("Verbunden, Adresse %s\n", WiFi.localIP().toString().c_str());
    if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
  } else {
    Serial.println("Kein WLAN, starte Einrichtung");
    startSetupHotspot();
  }
  nBuild();
  alLoad();
  langLoad();
  setupWeb();

#if !DISPLAY_VIRTUAL
  if (apMode) lcdSetStatus("Hotspot", AP_SSID);
  else        lcdSetStatus("clockntrol.local", WiFi.localIP().toString());
#endif
}

void loop() {
  if (apMode) dns.processNextRequest();
  server.handleClient();
  if (!apMode) alPoll();
#if !DISPLAY_VIRTUAL
  lcdTick(FW_VERSION);
#endif

  // BOOT-Taste 5 Sekunden halten -> WLAN vergessen
  if (digitalRead(PIN_SETUP_BUTTON) == LOW) {
    if (!buttonDownAt) buttonDownAt = millis();
    else if (millis() - buttonDownAt > 5000) {
      Serial.println("Taste gehalten: WLAN-Daten werden gelöscht");
      clearWifi();
      delay(300);
      ESP.restart();
    }
  } else {
    buttonDownAt = 0;
  }

  // LED: im Hotspot-Modus blinken, verbunden aus
  if (PIN_STATUS_LED >= 0) {
    if (apMode && millis() - lastBlink > 500) {
      lastBlink = millis();
      digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
    } else if (!apMode) {
      digitalWrite(PIN_STATUS_LED, LOW);
    }
  }
}
