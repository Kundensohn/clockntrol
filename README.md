# Clock'n'Trol

Eine anpassbare Smart-Home-Uhr für den Schreibtisch: fünf runde Displays, Touch, ein Zifferblatt-Designer im Browser und eine enge Anbindung an Home Assistant. Sie zeigt die Zeit, steuert dein Zuhause und meldet sich, wenn etwas passiert. Läuft auf einem ESP32-S3.

**[Firmware direkt im Browser aufspielen (Web-Flasher)](https://kundensohn.github.io/clockntrol/flasher/)** · [Alarme einrichten](docs/alarme.md) · [Hardware](docs/hardware.md)

*English: a customisable desk clock built from five round GC9A01 displays and an ESP32-S3. Pick or build whole watch-face designs in the browser (Nixie, Game Boy, LCD calculator, Tron, analogue and more), control Home Assistant by touch on the centre display, and let the clock take over all five displays for alerts such as doorbells, windows, leak sensors or surveillance-camera motion (with live camera image). The web interface comes in German and English; see the summary at the end.*

## Was sie kann
- **Uhr nach Maß:** Der Watchface-Builder läuft im Browser und ändert nicht nur Farben, sondern ganze Designs: Nixie-Röhren, Gameboy, LCD-Taschenrechner, Tron, Analoguhr und mehr. Die Vorschau zeigt eine virtuelle Uhr, ganz ohne angeschlossene Displays.
- **Steuerung:** Räume und Geräte aus Home Assistant, bedient per Touch auf dem mittleren Display. Wischen zwischen Räumen und Etagen mit Mitziehen, Helligkeit am Ring ziehen, Farbtemperatur, Farbkreis, Ein/Aus.
- **Alarme und Meldungen:** Alles, was in Home Assistant einen Zustand ändert, kann die Uhr durchreichen: Türklingel, Fenster- und Türkontakte, Wasser- und Rauchmelder, Bewegung an Überwachungskameras, Waschmaschine fertig. Das Popup übernimmt alle fünf Displays: Glocke außen, Titel und Restzeit in der Mitte. Auf Wunsch zeigt die Mitte das Livebild einer Kamera (zoom- und verschiebbar) und einen Aktionsknopf, der in Home Assistant etwas auslöst (Licht an, Tür öffnen, Sirene aus, was du möchtest). Mehrere Alarme gleichzeitig landen in einer Warteschlange, der nächste erscheint auf dem Seitendisplay. Siehe [docs/alarme.md](docs/alarme.md).
- **Einrichtung ohne Programmieren:** Erststart über den Hotspot `ClocknTrol-Setup`, danach alles über die Weboberfläche unter `http://clockntrol.local` (Übersicht, Geräte, Design, Alarme, Einstellungen; umschaltbar zwischen Deutsch und Englisch). Räume und Geräte sortierst du per Drag and Drop. Optionaler Passwortschutz, Datensicherung und Wiederherstellung.

## Firmware ohne Arduino IDE aufspielen
Per Browser (Chrome oder Edge, USB-Kabel): **[Web-Flasher](https://kundensohn.github.io/clockntrol/flasher/)** (GitHub Pages, Quelle „/docs“). Die Dateien liegen in `docs/flasher/`; bei jeder neuen Version dort Binärdateien und `manifest.json` austauschen.

## Bauen
1. Hardware und Verkabelung: [docs/hardware.md](docs/hardware.md). Gehäuse: [docs/gehaeuse.md](docs/gehaeuse.md), Aufbau: [docs/bauanleitung.md](docs/bauanleitung.md).
2. Arduino IDE mit ESP32-Core, Board *ESP32S3 Dev Module*, Bibliotheken *GFX Library for Arduino 1.7.0* und *JPEGDEC*. Einstellungen siehe Hardware-Doku (Partitionsschema „Custom“ mit der beiliegenden `partitions.csv`).
3. Ordner `clockntrol/` als Sketch öffnen, hochladen.
4. Mit dem Handy mit dem WLAN `ClocknTrol-Setup` verbinden, eigenes WLAN eintragen. Danach `http://clockntrol.local` öffnen, unter **Home Assistant einrichten** Adresse und ein langlebiges Zugriffstoken eintragen.

Im Quelltext ist kein Zugang fest eingebaut. WLAN und Token liegen im Speicher der Uhr; die Datensicherung enthält das Token nur, wenn du es ausdrücklich ankreuzt.

## Aufbau des Quelltexts
`clockntrol/clockntrol.ino` (Web, WLAN, Setup), `hardware.h` (Pins), `lcd_s3.h` (Displays, Touch, Animation, Alarm-Popup), `nav.h` (Navigation), `widgets.h` (Alarm-Regeln), `ha_client.h`, `ui_*.h` (eigener Renderer und Schrift), `web_pages.h`, `design_page.h`, `sim_page.h` (Weboberfläche und virtuelle Uhr).

## Stand
Firmware 0.31.10 läuft auf dem Prototyp des Autors. Bekannt: Bei Alarmen verlässt sich die Uhr auf das, was Home Assistant meldet. Kommt ein Ereignis dort verspätet an (beim Autor etwa der Push seiner Ring-Klingel), erscheint auch das Popup später; das liegt an der Integration, nicht an der Uhr.

## Haftungsausschluss
Dieses Projekt ist ein privates Hobbyprojekt und wird ohne jede Gewähr bereitgestellt, so wie es ist. Der Autor haftet, soweit gesetzlich zulässig, nicht für Schäden, die aus Bau, Betrieb oder Nutzung entstehen, insbesondere nicht für Schäden durch Elektronik und Netzteile, Fehlfunktionen der Firmware, verpasste oder falsche Alarme, unbeabsichtigtes Öffnen von Türen oder andere Aktionen in Home Assistant sowie Sicherheitslücken. Die Uhr ersetzt weder eine Alarmanlage noch einen Rauch-, Wasser- oder Einbruchmelder und ist keine sicherheitsrelevante Einrichtung. Verlasse dich nicht darauf, dass ein Alarm ankommt. Bau und Betrieb geschehen auf eigene Verantwortung. Unberührt bleibt die gesetzliche Haftung, die sich nicht ausschließen lässt (etwa bei Vorsatz, grober Fahrlässigkeit oder Verletzung von Leben, Körper und Gesundheit). Siehe auch die Haftungsklauseln der [Lizenz](LICENSE).

## Lizenz
[CC BY-NC-SA 4.0](LICENSE): Nutzung und Weitergabe mit Namensnennung, nicht kommerziell, Bearbeitungen unter gleicher Lizenz. Drittkomponenten (Schrift, Bibliotheken): [NOTICE.md](NOTICE.md).

Kommerzielle Nutzung (Verkauf, Bausätze, Einbau in ein Produkt) nur mit vorheriger schriftlicher Erlaubnis des Autors, Julian Theis. Kontakt über GitHub: [@Kundensohn](https://github.com/Kundensohn).

## English summary
- What it is: a customisable desk clock with an in-browser watch-face builder, touch control of Home Assistant rooms and devices, and alerts that take over all five displays (doorbell, windows, leak or smoke sensors, surveillance-camera motion with a live zoomable image, optional action button, alert queue).
- Hardware: ESP32-S3-DevKitC N16R8, five GC9A01 round displays on one SPI bus (CS 17, 16, 10, 15, 14), CST816 touch on the centre display. See `docs/hardware.md` (German).
- Quick start: flash the firmware from the browser with the [web flasher](https://kundensohn.github.io/clockntrol/flasher/) (Chrome or Edge, USB cable).
- Build: Arduino IDE, board ESP32S3 Dev Module, custom partition table from `clockntrol/partitions.csv`, libraries GFX Library for Arduino 1.7.0 and JPEGDEC.
- First start: join the Wi-Fi `ClocknTrol-Setup`, enter your network, then open `http://clockntrol.local` and add your Home Assistant URL and a long-lived access token.
- The web interface is available in German and English (switch in the sidebar); rooms and devices are reordered by drag and drop.
- Disclaimer: provided as is, without warranty; the author is not liable for damage from building or using it, including missed or false alerts or doors opened unintentionally, to the extent permitted by law. It is not a safety or alarm system. Build and use at your own risk.
- Licence: CC BY-NC-SA 4.0 (non-commercial). Commercial use only with written permission from the author, Julian Theis (contact via GitHub: [@Kundensohn](https://github.com/Kundensohn)).
