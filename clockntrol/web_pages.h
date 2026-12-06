// ============================================================
//  web_pages.h – Rahmen und Stil der Webseiten auf der Uhr.
//  Später ersetzt durch die richtige Web-App aus dem Flash.
// ============================================================
#pragma once
#include <Arduino.h>
#include "i18n.h"

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html>
<html lang="de" data-srv><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Clock'n'Trol</title>
<style>
:root{--bg:#1d1916;--side:#161210;--panel:#2a2420;--ink:#f1e6da;--muted:#b4a594;--amber:#ff9a3c;--line:#463b33;--danger:#ff8f7a}
@media (prefers-color-scheme: light){:root{--bg:#f3eee8;--side:#e9e1d7;--panel:#fffaf4;--ink:#2a221c;--muted:#6f6257;--amber:#b5561a;--line:#ddd2c6;--danger:#b23a26}}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
.app{display:flex;min-height:100vh}
nav.side{width:208px;flex:none;background:var(--side);border-right:1px solid var(--line);padding:22px 0;position:sticky;top:0;height:100vh}
a.brand{display:block;font-size:21px;font-weight:500;color:var(--ink);text-decoration:none;padding:0 22px 22px}
a.brand span,h1.brand span{color:var(--amber)}
a.nv{display:block;padding:9px 22px;color:var(--muted);text-decoration:none;border-left:3px solid transparent}
a.nv:hover{color:var(--ink)}
a.nv.on{color:var(--ink);background:var(--panel);border-left-color:var(--amber)}
main{flex:1;min-width:0;max-width:1340px;padding:26px 38px 70px}
.lang{position:absolute;left:22px;bottom:18px;font-size:13px;color:var(--muted)}.lang a{color:var(--muted);text-decoration:none;padding:0 3px}.lang a.on{color:var(--ink);font-weight:600}
.solo main{max-width:560px;margin:0 auto;padding-top:48px}
h1{font-weight:500;font-size:26px;margin:0}
h1.brand{font-size:28px;margin-bottom:4px}
.ph{margin-bottom:20px}
p.lede{color:var(--muted);margin:4px 0 0}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(360px,1fr));gap:18px;align-items:start}
.cols{display:grid;grid-template-columns:290px minmax(0,1fr);gap:20px;align-items:start}
.cols>.colA{position:sticky;top:20px}
section{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:16px 18px;margin-bottom:18px}
.grid>section,.cols>.colA>section{margin-bottom:0}.cols>.colA>section+section{margin-top:18px}
h2{font-size:17px;font-weight:600;margin:0 0 10px}
label{display:block;font-size:13px;color:var(--muted);margin:12px 0 4px}
input,select{width:100%;font:inherit;padding:8px 10px;border-radius:6px;border:1px solid var(--line);background:var(--bg);color:var(--ink)}
input:focus-visible,select:focus-visible,button:focus-visible,summary:focus-visible{outline:2px solid var(--amber);outline-offset:2px}
button{font:inherit;padding:8px 16px;border-radius:6px;border:1px solid var(--amber);background:var(--amber);color:#1d1310;cursor:pointer}
button:disabled{opacity:.55;cursor:wait}
button.ghost{background:transparent;color:var(--ink);border-color:var(--line)}
button.ghost:hover{border-color:var(--muted)}
button.danger{background:transparent;color:var(--danger);border-color:var(--danger)}
button.danger:hover{background:var(--danger);color:#fff}
.btns{display:flex;gap:10px;flex-wrap:wrap;align-items:center;margin-top:14px}
.btns form{margin:0}
dl{display:grid;grid-template-columns:auto 1fr;gap:5px 18px;margin:0}
dt{color:var(--muted)} dd{margin:0;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
form.inline{display:inline}
section.notice{border-left:5px solid var(--amber)}
section.notice.ok{border-left-color:#5cb85c} section.notice.err{border-left-color:#e0533d}
.r2{display:grid;grid-template-columns:1fr 1fr;gap:0 14px}.r2 .full{grid-column:1/-1}
.pill{display:inline-block;font-size:12px;padding:1px 9px;border-radius:99px;border:1px solid var(--line);color:var(--muted);margin-left:8px;vertical-align:middle;font-weight:400}
.pill.on{color:#5cb85c;border-color:#5cb85c}
details.al{padding:0}details.al>summary{list-style:none;cursor:pointer;padding:12px 18px;font-weight:600;font-size:16px}
details.al>summary::-webkit-details-marker{display:none}
details.al[open]>summary{border-bottom:1px solid var(--line)}
details.al .in{padding:4px 18px 16px}
h3{font-size:15px;font-weight:600;margin:14px 0 4px;color:var(--amber)}
.fl{margin-bottom:14px}.fl h3{font-size:16px;margin:0 0 8px}
.areas{display:grid;grid-template-columns:repeat(auto-fill,minmax(330px,1fr));gap:10px;align-items:start}
details.area{border:1px solid var(--line);border-radius:6px;padding:7px 12px;background:var(--bg)}
details.area>summary{font-weight:600;cursor:pointer}
details.dev{margin:4px 0 4px 14px}
details.dev>summary{cursor:pointer;font-size:14px}
ul{margin:2px 0 8px;padding-left:4px;list-style:none}
details ul li{margin-left:18px;font-size:13px;color:var(--muted)}
details ul li label{display:block;margin:0;padding:2px 0;color:var(--muted);font-size:13px} details ul li small{opacity:.7}
h3 .mvs,summary .mvs{float:right}
.grip{cursor:grab;color:var(--muted);padding:0 8px;user-select:none;font-size:16px;line-height:1;border-radius:4px}.grip:hover,.grip:focus-visible{color:var(--ink);background:var(--line)}.grip:active{cursor:grabbing}
[data-mv].dragging{opacity:.35}
input[type=checkbox]{width:auto;margin-right:6px;accent-color:var(--amber)}
.savebar{position:sticky;bottom:0;display:flex;gap:16px;align-items:center;background:var(--side);border:1px solid var(--line);border-radius:8px;padding:10px 16px;margin-top:6px}
.tools{display:flex;gap:10px;flex-wrap:wrap;align-items:center;margin-bottom:14px}.tools input{max-width:280px}
a{color:var(--amber)}
.note{font-size:13px;color:var(--muted);margin:10px 0 0}
.help{max-width:840px}
pre{background:var(--bg);border:1px solid var(--line);border-radius:6px;padding:10px 12px;overflow-x:auto;font-size:13px;line-height:1.4}
code{font-family:ui-monospace,Consolas,monospace;font-size:.92em}
table{border-collapse:collapse;width:100%;font-size:14px} td,th{border-top:1px solid var(--line);padding:6px 8px;text-align:left;vertical-align:top}
ol,ul.txt{padding-left:22px;margin:6px 0 10px;list-style:revert} ol li,ul.txt li{margin:3px 0}
section p{margin:8px 0}
@media (max-width:860px){.app{display:block}nav.side{position:static;width:auto;height:auto;display:flex;flex-wrap:wrap;padding:10px 12px;gap:2px}a.brand{padding:4px 12px 4px 4px}a.nv{padding:6px 12px;border-left:0;border-bottom:3px solid transparent}a.nv.on{border-bottom-color:var(--amber)}main{padding:18px 14px 60px}.cols{display:block}.cols>.colA{position:static}.r2{display:block}}
</style></head><body>
)HTML";

static const char PAGE_FOOT[] PROGMEM = R"HTML(</main></div><script src="/i18n.js"></script></body></html>)HTML";

// Kopf mit Seitenleiste; active = "home" | "ha" | "design" | "alert" | "settings"
inline String pageHead(const char* active, const String& title, const String& lede = "") {
  static const char* const NAV[][3] = {
    {"home", "/", "Übersicht"}, {"ha", "/ha", "Geräte"}, {"design", "/design", "Design"},
    {"alert", "/alert", "Alarme"}, {"settings", "/settings", "Einstellungen"}};
  String s = FPSTR(PAGE_HEAD);
  if (gLang == 1) s.replace("lang=\"de\"", "lang=\"en\"");
  s += F("<div class=\"app\"><nav class=\"side\"><a class=\"brand\" href=\"/\">Clock<span>'n'</span>Trol</a>");
  for (auto& n : NAV) {
    s += F("<a class=\"nv"); if (!strcmp(active, n[0])) s += F(" on\" aria-current=\"page"); s += F("\" href=\"");
    s += n[1]; s += F("\">"); s += n[2]; s += F("</a>");
  }
  s += F("<div class=\"lang\"><a href=\"#\" data-i18n-skip onclick=\"return sl('de')\"");
  if (gLang == 0) s += F(" class=\"on\"");
  s += F(">DE</a>·<a href=\"#\" data-i18n-skip onclick=\"return sl('en')\"");
  if (gLang == 1) s += F(" class=\"on\"");
  s += F(">EN</a></div><script>function sl(l){fetch('/lang?l='+l,{method:'POST'}).then(function(){location.reload()});return false}</script>");
  s += F("</nav><main><div class=\"ph\"><h1>"); s += title; s += F("</h1>");
  if (lede.length()) { s += F("<p class=\"lede\">"); s += lede; s += F("</p>"); }
  s += F("</div>");
  return s;
}

// Fertige Seite im Rahmen mit Seitenleiste
inline String pageFull(const char* active, const String& title, const String& lede, const String& body) {
  String s = pageHead(active, title, lede);
  s += body;
  s += FPSTR(PAGE_FOOT);
  return s;
}

// Text für HTML entschärfen (z. B. WLAN-Namen mit < oder &)
inline String htmlEscape(const String& s) {
  String o; o.reserve(s.length() + 8);
  for (char c : s) {
    switch (c) {
      case '&': o += F("&amp;"); break;
      case '<': o += F("&lt;"); break;
      case '>': o += F("&gt;"); break;
      case '"': o += F("&quot;"); break;
      case '\'': o += F("&#39;"); break;
      default: o += c;
    }
  }
  return o;
}

inline String wrapPage(const String& lede, const String& body) {
  String s = FPSTR(PAGE_HEAD);
  if (gLang == 1) s.replace("lang=\"de\"", "lang=\"en\"");
  s += F("<div class=\"app solo\"><main><h1 class=\"brand\">Clock<span>'n'</span>Trol</h1><p class=\"lede\">"); s += lede; s += F("</p>");
  s += body;
  s += FPSTR(PAGE_FOOT);
  return s;
}

// Auswahllisten der Alarm-Seite: füllt die Felder mit den Entitäten aus Home Assistant (/api/ents)
static const char ALERT_JS[] PROGMEM = R"JS(<script>(function(){
var G={event:'Ereignisse',binary_sensor:'Binärsensoren',input_boolean:'Helfer-Schalter',input_text:'Helfer-Text (Text wird Titel)',camera:'Kameras',button:'Tasten',input_button:'Helfer-Tasten',lock:'Schlösser',cover:'Abdeckungen',person:'Personen',switch:'Schalter',script:'Skripte',scene:'Szenen',automation:'Automationen'};
var K={t:'event,binary_sensor,input_boolean,input_text,lock,cover,person',c:'camera',a:'button,input_button,lock,switch,script,scene,automation'};
var keys=['t','c','a'],i=0;
function next(){
  if(i>=keys.length)return;
  var k=keys[i++];
  fetch('/api/ents?d='+K[k]).then(function(r){return r.ok?r.text():''}).then(function(t){
    var items=[];
    t.split('\n').forEach(function(l){var p=l.split('|');if(p.length>=2&&p[0])items.push({e:p[0],n:p[1],a:(p[2]||'').trim()})});
    items.sort(function(a,b){if(!a.a!==!b.a)return a.a?-1:1;return (a.a||'').localeCompare(b.a||'','de')||a.n.localeCompare(b.n,'de')});
    document.querySelectorAll('select[data-k='+k+']').forEach(function(sel){
      var cur=sel.getAttribute('data-v')||'',groups={};
      while(sel.options.length>1)sel.remove(1);
      while(sel.querySelector('optgroup'))sel.removeChild(sel.querySelector('optgroup'));
      items.forEach(function(it){
        var d=it.a||'Ohne Raum',g=groups[d];
        if(!g){g=document.createElement('optgroup');g.label=d;groups[d]=g;sel.appendChild(g)}
        var o=document.createElement('option');o.value=it.e;o.textContent=it.n+' ('+it.e+')';g.appendChild(o)
      });
      if(cur){
        if(!items.some(function(it){return it.e===cur})){var o=document.createElement('option');o.value=cur;o.textContent=cur;sel.appendChild(o)}
        sel.value=cur
      }
    })
  }).catch(function(){}).then(next)
}
function pill(d){
  var t=d.querySelector('select[name^=t]'),x=d.querySelector('input[name^=x]'),p=d.querySelector('summary .pill');
  if(!t||!p)return;
  var on=!!((t.value||'')||((x&&x.value)||'').trim());
  p.className=on?'pill on':'pill';p.textContent=on?'aktiv':'frei'
}
var fm=document.querySelector('form[action="/alert"]');
if(fm){var up=function(e){var d=e.target.closest&&e.target.closest('details.al');if(d)pill(d)};fm.addEventListener('change',up);fm.addEventListener('input',up)}
next()})()</script>)JS";

static const char ALERT_HELP[] PROGMEM = R"HTML(<div class="help"><section>
<p>Hier steht, wie du auf der Uhr ein Popup bei Klingel, offenem Fenster, Wassermelder und Ähnlichem einrichtest. Du brauchst nur diese Weboberfläche und Home Assistant.</p>
<h3>Was ein Alarm macht</h3>
<p>Ändert sich ein von dir gewählter Auslöser in Home Assistant, übernimmt die Uhr alle fünf Displays: Außen läutet eine pulsierende Glocke, in der Mitte stehen Titel und Restzeit. Optional gibt es einen Knopf, der in Home Assistant etwas auslöst, etwa die Tür öffnet, und immer „Schließen". Die Alarme speichert die Uhr selbst, in Home Assistant stellst du dafür nichts ein, außer dem Auslöser.</p>
<h3>Weg 1: Ein Sensor löst direkt aus (Fenster, Wassermelder)</h3>
<ol><li>Öffne <a href="/alert">Alarme</a>.</li>
<li>Wähle bei <b>Alarm 1</b> den <b>Auslöser</b> aus der Liste (Anzeige „Name (entity_id)").</li>
<li>Trage einen <b>Titel im Popup</b> ein, zum Beispiel „Fenster Büro offen".</li>
<li>Stelle die Dauer ein (5 bis 300 Sekunden) und klicke auf <b>Speichern</b>.</li></ol>
<p>Das Popup erscheint, wenn sich der Zustand ändert und danach nicht „aus", „geschlossen", „unbekannt" oder „idle" ist. Ein Fenstersensor löst also beim Öffnen aus, nicht beim Schließen. Der Zustand direkt nach dem Start der Uhr gilt als Ausgangslage und löst nichts aus. Es gibt 5 Alarme; steht der Auslöser auf „Aus (kein Alarm)", ist der Alarm abgeschaltet.</p>
<p>Die Auswahllisten sind nach Raum aus Home Assistant gruppiert, Entitäten ohne Raum stehen unten unter „Ohne Raum". Fehlt dein Auslöser in der Liste (zum Beispiel ein normaler Sensor), trage seine entity_id bei <b>Oder eigene Entität als Auslöser</b> ein, etwa <code>sensor.haustuer_letzte_aktivitaet</code>. Mit <b>Auslösen bei Zustand</b> legst du fest, bei welchem Wert das Popup erscheint, zum Beispiel <code>on</code> oder <code>open</code>. Ohne Angabe löst jede Änderung aus, außer auf „aus", „geschlossen", „unbekannt" oder „idle".</p>
<h3>Weg 2: Sammelmeldung mit einem Text-Helfer</h3>
<p>Mit einem Text-Helfer brauchst du nur einen Alarm für beliebig viele Meldungen. Eine Automation in Home Assistant schreibt die Meldung in den Helfer, die Uhr zeigt diesen Text als Titel. Ein leerer Text heißt: kein Alarm.</p>
<p><b>Schritt 1: Helfer in Home Assistant anlegen.</b></p>
<ol><li><b>Einstellungen</b>, <b>Geräte &amp; Dienste</b>, Reiter <b>Helfer</b>, unten rechts <b>Helfer erstellen</b>, <b>Text</b>.</li>
<li>Name zum Beispiel „Alarm Uhr Meldung" (daraus wird <code>input_text.alarm_uhr_meldung</code>), <b>Maximale Länge</b> 60, <b>Erstellen</b>.</li></ol>
<p><b>Schritt 2: Alarm auf der Uhr anlegen.</b> Unter <a href="/alert">Alarme</a> bei einem freien Alarm als Auslöser in der Gruppe „Helfer-Text (Text wird Titel)" den Helfer wählen. Das Feld „Titel" gilt dann nur für „Popup testen", im Betrieb zeigt die Uhr den Text aus dem Helfer. Speichern.</p>
<p><b>Schritt 3: Automation in Home Assistant anlegen.</b> <b>Einstellungen</b>, <b>Automatisierungen &amp; Szenen</b>, <b>Automatisierung erstellen</b>, drei Punkte oben rechts, <b>In YAML bearbeiten</b>, Inhalt ersetzen (Beispiel Fenster):</p>
<pre>alias: Alarm Uhr - Fenster Büro offen
triggers:
  - trigger: state
    entity_id: binary_sensor.DEIN_FENSTERSENSOR
    to: "on"
actions:
  - action: input_text.set_value
    target:
      entity_id: input_text.alarm_uhr_meldung
    data:
      value: "Fenster Büro offen"
  - delay: "00:00:10"
  - action: input_text.set_value
    target:
      entity_id: input_text.alarm_uhr_meldung
    data:
      value: ""
mode: queued</pre>
<p>Ersetze den Sensor und den Text. Für jeden weiteren Fall legst du eine eigene Automation mit anderem Text an. Wichtig: Der Text muss mindestens etwa 5 Sekunden stehen bleiben (die Uhr fragt alle 2 Sekunden nach). Das Leeren am Ende ist nötig, damit die nächste Meldung wieder ein Popup auslöst, auch bei gleichem Text. <code>mode: queued</code> zeigt zwei Alarme kurz hintereinander nacheinander an.</p>
<h3>Weg 3: Türklingel mit Knopf zum Öffnen</h3>
<ol><li>Freien Alarm wählen. <b>Auslöser:</b> das Klingel-Ereignis deiner Gegensprechanlage (Gruppe „Ereignisse"). <b>Titel:</b> „Es klingelt".</li>
<li><b>Aktion des Knopfs:</b> die Entität, die die Tür öffnet (Taster, Schloss, Schalter, Skript oder Automatisierung). <b>Beschriftung:</b> „Tür öffnen".</li>
<li><b>Knopf gedrückt halten</b> angehakt lassen, damit die Tür nicht versehentlich aufgeht (ohne Haken genügt ein Tippen). Speichern.</li></ol>
<p><b>Sicherheit:</b> Die Aktion öffnet wirklich etwas. Teste zuerst mit einer harmlosen Entität (zum Beispiel einem Test-Taster). Jeder, der vor der Uhr steht, kann den Knopf drücken. Die Webseite der Uhr hat standardmäßig keinen Passwortschutz: Jeder in deinem Netzwerk kann Alarme und Aktionen ändern oder auslösen. Unter <b>Einstellungen</b>, Passwortschutz lässt sich ein Passwort einschalten (Benutzer admin). Es hält Zufallsbesucher fern, die Seite bleibt aber unverschlüsselt. Richte Türöffner nur ein, wenn du dir dieses Risikos bewusst bist. Außerdem gilt: Die Uhr kann Türen öffnen, also gehört nur Firmware aus einer Quelle auf sie, der du vertraust (dein eigener Build oder das offizielle Repository). Eine manipulierte Firmware könnte den Türöffner auslösen, ohne dass du es merkst. Das gilt auch für spätere Update-Wege über das Internet: Sie sind nur so sicher wie das Konto, von dem die Dateien kommen. Haftung: Die Alarmfunktion ist keine Alarmanlage und ersetzt keine Rauch-, Wasser- oder Einbruchmelder. Es gibt keine Gewähr, dass ein Alarm ankommt oder eine Aktion ausgeführt wird; für Schäden, auch durch unbeabsichtigt geöffnete Türen, haftet der Autor im gesetzlich zulässigen Rahmen nicht. Mit einer Kamera im Alarm zeigt die Mitte der Uhr ihr Bild (alle paar Sekunden neu). Oben zoomst du mit − und +, mit dem Finger verschiebst du den Ausschnitt, das X unten schließt den Alarm. Ein Kamera-Alarm läuft nicht ab.</p>
<h3>Mehrere Alarme gleichzeitig</h3>
<p>Löst ein zweiter Alarm aus, während einer läuft, wartet er in einer Schlange (bis zu vier). Das rechte Seitendisplay zeigt dann statt der Glocke den Titel des nächsten Alarms und, wie viele noch folgen. Sobald der laufende Alarm endet, rückt der nächste nach.</p>
<h3>Testen</h3>
<p>Nach dem Speichern erscheint bei jedem Alarm mit Auslöser der Knopf <b>Popup testen</b>. Er startet das Popup sofort. Für einen echten Test den Sensor auslösen oder in Home Assistant unter <b>Entwicklerwerkzeuge</b>, <b>Aktionen</b> die Aktion <code>input_text.set_value</code> mit deinem Helfer und dem Wert „Test" ausführen.</p>
<h3>Wenn etwas nicht klappt</h3>
<table><tr><td>Listen auf der Seite „Alarme" leer</td><td>Die Uhr erreicht Home Assistant nicht. Verbindung unter „Einstellungen" prüfen, Seite neu laden.</td></tr>
<tr><td>Kein Popup beim Öffnen</td><td>Die Uhr braucht bis zu 2 Sekunden. Prüfen, ob der Sensor wirklich auf „on" wechselt. Stand er schon auf „on", löst er nicht erneut aus.</td></tr>
<tr><td>Text-Helfer löst nur einmal aus</td><td>Der Helfer wurde nicht zwischendurch geleert. Das Leeren in die Automation einbauen.</td></tr>
<tr><td>Knopf zeigt „Fehlgeschlagen"</td><td>Die Aktion ließ sich in Home Assistant nicht ausführen. Entität und Berechtigung prüfen.</td></tr>
<tr><td>Popup verschwindet zu früh</td><td>Dauer beim Alarm erhöhen (bis 300 Sekunden).</td></tr></table>
<h3>Grenzen</h3>
<ul class="txt"><li>Höchstens 5 Alarme.</li><li>Der Titel ist je Alarm fest, außer bei einem Text-Helfer.</li><li>Die Aktion eines Alarms ist immer dieselbe, bei einer Sammelmeldung für alle Fälle.</li><li>Die Uhr fragt alle 2 Sekunden, sehr kurze Zustandswechsel kann sie verpassen.</li></ul>
</section></div>)HTML";
