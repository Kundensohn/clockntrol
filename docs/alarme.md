# Alarme einrichten

Typische Auslöser: Türklingel, Fenster- und Türkontakte, Wasser- und Rauchmelder, Bewegung an Überwachungskameras, „Waschmaschine fertig“ oder eine eigene Meldung aus einer Automation.

Sobald sich ein von dir gewählter Auslöser in Home Assistant ändert, übernimmt die Uhr alle fünf Displays: außen läutet eine pulsierende Glocke, in der Mitte stehen Titel und Restzeit. Optional gibt es einen Aktionsknopf (etwa Licht einschalten, Sirene stummschalten oder Tür öffnen) und immer „Schließen“. Die Uhr speichert ihre Alarme selbst (`/alert.txt` im LittleFS), in Home Assistant ist nichts einzustellen.

## Einrichten
1. Uhr im Browser öffnen (`http://clockntrol.local`), **Alarme**.
2. Pro Alarm: Auslöser aus der Liste (nach Raum sortiert) oder eigene Entität im Textfeld, optional „Auslösen bei Zustand“, Titel, Dauer (5 bis 300 s), optional Kamera, Aktion, Beschriftung, Haken „gedrückt halten“.
3. **Speichern**. „Popup testen“ startet das Popup sofort.

Ohne Zustandsangabe löst jeder Zustand aus außer aus, geschlossen, unbekannt, none, idle. Der erste Wert nach dem Start gilt als Ausgangslage. Bis zu 5 Alarme; die Uhr fragt Home Assistant alle 2 s.

## Sammelmeldung per Text-Helfer
Ein `input_text`-Helfer als Auslöser: sein Text wird der Titel, leerer Text bedeutet kein Alarm. Eine Automation setzt den Text, wartet mindestens etwa 5 s und leert ihn wieder (nur so löst derselbe Text erneut aus).

## Kamera
Mit gewählter Kamera zeigt die Mitte ihr Bild (alle 4 s neu, über den HA-Kamera-Proxy). Oben zoomen − und + (1,0x bis 3,7x), ein Finger verschiebt den Ausschnitt, ein X unten schließt. Kamera-Alarme laufen nicht ab.

## Mehrere Alarme
Läuft schon ein Alarm, wartet der nächste in einer Schlange (bis zu vier). Das rechte Seitendisplay zeigt „Als Nächstes“ mit Titel und „+N weitere“.

## Sicherheit
Eine Aktion führt in Home Assistant wirklich etwas aus. Die Weboberfläche hat standardmäßig **keinen** Passwortschutz: Jeder im Netzwerk kann Alarme und Aktionen ändern oder auslösen. Optional lässt sich auf der Startseite unter **Passwort** ein Schutz einschalten (Benutzer `admin`, 4 bis 32 Zeichen). Er läuft über unverschlüsseltes HTTP und hält nur Zufallsbesucher fern. Vergessen: Uhr auf Werkseinstellung zurücksetzen oder Flash löschen. Aktionen, die etwas öffnen oder abschalten (Türöffner, Alarmanlage), nur bewusst einrichten und zuerst mit einer harmlosen Entität testen.

Die Uhr kann damit Türen öffnen. Spiele deshalb nur Firmware aus einer Quelle auf, der du vertraust (eigener Build oder das offizielle Repository): Eine manipulierte Firmware könnte den Türöffner unbemerkt auslösen. Das gilt auch für spätere Updates über das Internet, sie sind nur so sicher wie das Konto, von dem die Dateien kommen.

Haftung: Die Alarmfunktion ist keine Alarmanlage und kein Ersatz für Rauch-, Wasser- oder Einbruchmelder. Es gibt keine Gewähr, dass ein Alarm ankommt oder eine Aktion ausgeführt wird. Für Schäden, auch durch unbeabsichtigt geöffnete Türen, haftet der Autor im gesetzlich zulässigen Rahmen nicht (siehe README, Haftungsausschluss).
