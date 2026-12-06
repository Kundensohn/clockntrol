# Clock'n'Trol

Eine Smart-Home-Uhr im Nixie-Look mit fünf runden Displays und Touch, die Home Assistant bedient. Läuft auf einem ESP32-S3.

*English: a Nixie-style smart-home clock built from five round GC9A01 displays and an ESP32-S3. It shows the time on four displays, controls Home Assistant lights and switches by touch on the centre display, and pops up alarms (doorbell, window, camera image). The web interface is currently German only; see the summary at the end.*

## Was sie kann
- **Uhr:** Nixie-Ziffern auf den vier äußeren Displays, Aussehen im Browser-Designer einstellbar (Vorschau mit virtueller Uhr).
- **Steuerung:** Räume und Geräte aus Home Assistant, Bedienung per Touch auf dem mittleren Display. Wischen zwischen Räumen und Etagen mit Mitziehen, Helligkeit am Ring ziehen, Farbtemperatur, Farbkreis, Ein/Aus.
- **Alarme:** Ein Ereignis in Home Assistant (Klingel, Fenster, Wassermelder, Kamera-Bewegung) übernimmt alle fünf Displays: Glocke außen, Titel und optional Aktionsknopf (zum Beispiel Tür öffnen) in der Mitte, auf Wunsch das Kamerabild mit Zoom. Mehrere Alarme kommen in eine Warteschlange. Siehe [docs/alarme.md](docs/alarme.md).
- **Einrichtung ohne Programmieren:** Erststart über den Hotspot `ClocknTrol-Setup`, danach alles über die Weboberfläche unter `http://clockntrol.local`. Optionaler Passwortschutz, Datensicherung und Wiederherstellung.

## Firmware ohne Arduino IDE aufspielen
Per Browser (Chrome oder Edge, USB-Kabel): **Web-Flasher** unter `https://kundensohn.github.io/clockntrol/flasher/` (sobald das Repo öffentlich ist und GitHub Pages mit Quelle „/docs“ eingeschaltet ist). Die Dateien liegen in `docs/flasher/`; bei jeder neuen Version dort Binärdateien und `manifest.json` austauschen.

## Bauen
1. Hardware und Verkabelung: [docs/hardware.md](docs/hardware.md). Gehäuse: [docs/gehaeuse.md](docs/gehaeuse.md).
2. Arduino IDE mit ESP32-Core, Board *ESP32S3 Dev Module*, Bibliotheken *GFX Library for Arduino 1.7.0* und *JPEGDEC*. Einstellungen siehe Hardware-Doku (Partitionsschema „Custom“ mit der beiliegenden `partitions.csv`).
3. Ordner `clockntrol/` als Sketch öffnen, hochladen.
4. Mit dem Handy mit dem WLAN `ClocknTrol-Setup` verbinden, eigenes WLAN eintragen. Danach `http://clockntrol.local` öffnen, unter **Home Assistant einrichten** Adresse und ein langlebiges Zugriffstoken eintragen.

Im Quelltext ist kein Zugang fest eingebaut. WLAN und Token liegen im Speicher der Uhr; die Datensicherung enthält das Token nur, wenn du es ausdrücklich ankreuzt.

## Aufbau des Quelltexts
`clockntrol/clockntrol.ino` (Web, WLAN, Setup), `hardware.h` (Pins), `lcd_s3.h` (Displays, Touch, Animation, Alarm-Popup), `nav.h` (Navigation), `widgets.h` (Alarm-Regeln), `ha_client.h`, `ui_*.h` (eigener Renderer und Schrift), `web_pages.h`, `design_page.h`, `sim_page.h` (Weboberfläche und virtuelle Uhr).

## Stand
Firmware 0.30.0 läuft auf dem Prototyp des Autors. Bekannt: Der Ring-Push der Ring-Türklingel kam bei ihm nicht zuverlässig in Home Assistant an, daher ist die Klingel-Anbindung dort verzögert (das liegt an der Integration, nicht an der Uhr).

## Lizenz
[CC BY-NC-SA 4.0](LICENSE): Nutzung und Weitergabe mit Namensnennung, nicht kommerziell, Bearbeitungen unter gleicher Lizenz. Drittkomponenten (Schrift, Bibliotheken): [NOTICE.md](NOTICE.md).

Kommerzielle Nutzung (Verkauf, Bausätze, Einbau in ein Produkt) nur mit vorheriger schriftlicher Erlaubnis des Autors, Julian Theis. Kontakt über GitHub: [@Kundensohn](https://github.com/Kundensohn).

## English summary
- Hardware: ESP32-S3-DevKitC N16R8, five GC9A01 round displays on one SPI bus (CS 17, 16, 10, 15, 14), CST816 touch on the centre display. See `docs/hardware.md` (German).
- Build: Arduino IDE, board ESP32S3 Dev Module, custom partition table from `clockntrol/partitions.csv`, libraries GFX Library for Arduino 1.7.0 and JPEGDEC.
- First start: join the Wi-Fi `ClocknTrol-Setup`, enter your network, then open `http://clockntrol.local` and add your Home Assistant URL and a long-lived access token.
- The web interface is German for now; translating it is planned.
- Licence: CC BY-NC-SA 4.0 (non-commercial). Commercial use only with written permission from the author, Julian Theis (contact via GitHub: [@Kundensohn](https://github.com/Kundensohn)).
