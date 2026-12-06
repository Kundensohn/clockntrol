// ============================================================
//  web_pages.h – Rahmen und Stil der Webseiten auf der Uhr.
//  Später ersetzt durch die richtige Web-App aus dem Flash.
// ============================================================
#pragma once
#include <Arduino.h>

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Clock'n'Trol</title>
<style>
:root{--bg:#1d1916;--panel:#2a2420;--ink:#f1e6da;--muted:#b4a594;--amber:#ff9a3c;--line:#463b33}
@media (prefers-color-scheme: light){:root{--bg:#f3eee8;--panel:#fffaf4;--ink:#2a221c;--muted:#6f6257;--amber:#b5561a;--line:#ddd2c6}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
main{max-width:520px;margin:0 auto;padding:24px 18px 40px}
h1{font-weight:500;font-size:28px;margin:0 0 4px}
h1 span{color:var(--amber)}
p.lede{color:var(--muted);margin:0 0 22px}
section{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:16px 18px;margin-bottom:16px}
h2{font-size:18px;font-weight:600;margin:0 0 10px}
label{display:block;font-size:14px;color:var(--muted);margin:12px 0 4px}
input,select{width:100%;font:inherit;padding:9px 10px;border-radius:6px;border:1px solid var(--line);background:var(--bg);color:var(--ink)}
input:focus-visible,select:focus-visible,button:focus-visible{outline:2px solid var(--amber);outline-offset:2px}
button{font:inherit;padding:9px 16px;border-radius:6px;border:1px solid var(--amber);background:var(--amber);color:#1d1310;cursor:pointer;margin-top:14px}
button.ghost{background:transparent;color:var(--ink);border-color:var(--line)}
button.danger{background:transparent;color:#ff8f7a;border-color:#a8503f}
button.danger:hover{background:#a8503f;color:#fff}
dl{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;margin:0}
dt{color:var(--muted)} dd{margin:0;font-variant-numeric:tabular-nums}
form.inline{display:inline}
section.notice{border-left:5px solid var(--amber)}
section.notice.ok{border-left-color:#5cb85c} section.notice.err{border-left-color:#e0533d}
h3{font-size:16px;font-weight:600;margin:14px 0 4px;color:var(--amber)}
ul{margin:2px 0 8px;padding-left:4px;list-style:none}
details.area{border-top:1px solid var(--line);padding:6px 0}
details.area>summary{font-weight:600;font-size:16px;cursor:pointer}
details.dev{margin:4px 0 4px 18px}
details.dev>summary{cursor:pointer;color:var(--ink);font-size:15px}
details ul li{margin-left:18px;font-size:14px;color:var(--muted)}
details ul li label{display:block;margin:0;padding:3px 0;color:var(--muted)} details ul li small{opacity:.7}
div.fl{margin-bottom:6px} h3 .mvs,summary .mvs{float:right}
button.mv{margin:0 0 0 4px;padding:0 9px;background:transparent;color:var(--ink);border:1px solid var(--line);font-size:13px;line-height:1.6}
input[type=checkbox]{width:auto;margin-right:6px;accent-color:var(--amber)}
a{color:var(--amber)}
.note{font-size:14px;color:var(--muted);margin-top:10px}
pre{background:var(--bg);border:1px solid var(--line);border-radius:6px;padding:10px 12px;overflow-x:auto;font-size:13px;line-height:1.4}
code{font-family:ui-monospace,Consolas,monospace;font-size:.92em}
table{border-collapse:collapse;width:100%;font-size:14px} td,th{border-top:1px solid var(--line);padding:6px 8px;text-align:left;vertical-align:top}
ol,ul.txt{padding-left:22px;margin:6px 0 10px;list-style:revert} ol li,ul.txt li{margin:3px 0}
section p{margin:8px 0}
</style></head><body><main>
<h1>Clock<span>'n'</span>Trol</h1>
)HTML";

static const char PAGE_FOOT[] PROGMEM = R"HTML(</main></body></html>)HTML";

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
  s += F("<p class=\"lede\">"); s += lede; s += F("</p>");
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
next()})()</script>)JS";

static const char ALERT_HELP[] PROGMEM = R"HTML(<section><h2>Anleitung: Alarme einrichten</h2>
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
<p><b>Sicherheit:</b> Die Aktion öffnet wirklich etwas. Teste zuerst mit einer harmlosen Entität (zum Beispiel einem Test-Taster). Jeder, der vor der Uhr steht, kann den Knopf drücken. Die Webseite der Uhr hat standardmäßig keinen Passwortschutz: Jeder in deinem Netzwerk kann Alarme und Aktionen ändern oder auslösen. Auf der Statusseite unter <b>Passwort</b> lässt sich ein Passwort einschalten (Benutzer admin). Es hält Zufallsbesucher fern, die Seite bleibt aber unverschlüsselt. Richte Türöffner nur ein, wenn du dir dieses Risikos bewusst bist. Außerdem gilt: Die Uhr kann Türen öffnen, also gehört nur Firmware aus einer Quelle auf sie, der du vertraust (dein eigener Build oder das offizielle Repository). Eine manipulierte Firmware könnte den Türöffner auslösen, ohne dass du es merkst. Das gilt auch für spätere Update-Wege über das Internet: Sie sind nur so sicher wie das Konto, von dem die Dateien kommen. Haftung: Die Alarmfunktion ist keine Alarmanlage und ersetzt keine Rauch-, Wasser- oder Einbruchmelder. Es gibt keine Gewähr, dass ein Alarm ankommt oder eine Aktion ausgeführt wird; für Schäden, auch durch unbeabsichtigt geöffnete Türen, haftet der Autor im gesetzlich zulässigen Rahmen nicht. Mit einer Kamera im Alarm zeigt die Mitte der Uhr ihr Bild (alle paar Sekunden neu). Oben zoomst du mit − und +, mit dem Finger verschiebst du den Ausschnitt, das X unten schließt den Alarm. Ein Kamera-Alarm läuft nicht ab.</p>
<h3>Mehrere Alarme gleichzeitig</h3>
<p>Löst ein zweiter Alarm aus, während einer läuft, wartet er in einer Schlange (bis zu vier). Das rechte Seitendisplay zeigt dann statt der Glocke den Titel des nächsten Alarms und, wie viele noch folgen. Sobald der laufende Alarm endet, rückt der nächste nach.</p>
<h3>Testen</h3>
<p>Nach dem Speichern erscheint bei jedem Alarm mit Auslöser der Knopf <b>Popup testen</b>. Er startet das Popup sofort. Für einen echten Test den Sensor auslösen oder in Home Assistant unter <b>Entwicklerwerkzeuge</b>, <b>Aktionen</b> die Aktion <code>input_text.set_value</code> mit deinem Helfer und dem Wert „Test" ausführen.</p>
<h3>Wenn etwas nicht klappt</h3>
<table><tr><td>Listen auf der Seite „Alarme" leer</td><td>Die Uhr erreicht Home Assistant nicht. Verbindung unter „Home Assistant einrichten" prüfen, Seite neu laden.</td></tr>
<tr><td>Kein Popup beim Öffnen</td><td>Die Uhr braucht bis zu 2 Sekunden. Prüfen, ob der Sensor wirklich auf „on" wechselt. Stand er schon auf „on", löst er nicht erneut aus.</td></tr>
<tr><td>Text-Helfer löst nur einmal aus</td><td>Der Helfer wurde nicht zwischendurch geleert. Das Leeren in die Automation einbauen.</td></tr>
<tr><td>Knopf zeigt „Fehlgeschlagen"</td><td>Die Aktion ließ sich in Home Assistant nicht ausführen. Entität und Berechtigung prüfen.</td></tr>
<tr><td>Popup verschwindet zu früh</td><td>Dauer beim Alarm erhöhen (bis 300 Sekunden).</td></tr></table>
<h3>Grenzen</h3>
<ul class="txt"><li>Höchstens 5 Alarme.</li><li>Der Titel ist je Alarm fest, außer bei einem Text-Helfer.</li><li>Die Aktion eines Alarms ist immer dieselbe, bei einer Sammelmeldung für alle Fälle.</li><li>Die Uhr fragt alle 2 Sekunden, sehr kurze Zustandswechsel kann sie verpassen.</li></ul>
<p class="note"><a href="/alert">Zurück zu den Alarmen</a></p></section>)HTML";
