# Hardware und Verkabelung

Board: **ESP32-S3-DevKitC N16R8** (16 MB Flash, 8 MB PSRAM). Fünf runde GC9A01-Displays (240x240), das mittlere mit Touch-Chip CST816.

## Stromversorgung
Fünf Displays samt Hintergrundlicht an der 3V3-Schiene des DevKit-Boards waren zu viel für dessen Spannungsregler: Gemessen lagen nur etwa 3,0 V an der 3V3-Schiene, und am 5V-Pin kamen nur 4,5 V an, obwohl Netzteil (160 W) und Kabel (dick, 30 cm) in Ordnung waren; der Verlust entsteht auf dem Board. Die Displays flackerten, besonders bei hellen Designs.

Lösung: Die 5 V kommen über eine **USB-Einbaubuchse** (zwei Kabel, Plus und Minus) in der Rückwand und gehen auf einen **Abwärtswandler 5 V auf 3,3 V** (mindestens 2 A). Dessen Ausgang speist den **3V3-Pin des ESP** und den **3V3-Streifen der Displays** (beim DevKitC sind die beiden 3V3-Pins auf der Platine verbunden; mit dem Durchgangsprüfer prüfbar), Masse gemeinsam. Der 5V-Pin des ESP bleibt frei.

- Den Wandler vor dem Anschließen auf **3,3 V** einstellen und nachmessen. Der ESP verträgt höchstens etwa 3,6 V.
- **Nie zwei Quellen gleichzeitig:** Zum Flashen über die USB-Buchse des ESP die externe Versorgung abziehen (sonst arbeiten der Regler des Boards und der Wandler gegeneinander).
- Der Elko und der Keramikkondensator (siehe unten) bleiben hinter dem Wandler am 3V3-Streifen sinnvoll.
- Ergebnis: Das Flackern wurde deutlich schwächer. Ein Rest im Takt des Doppelpunkts blieb bei hellen Designs (ab Firmware 0.31.8 schwach, die Firmware sendet beim Doppelpunkt nur noch die geänderten Bildbänder).
- Hat die USB-Einbaubuchse nur zwei Kabel, braucht sie keine Widerstände am CC-Pin. Eine nackte USB-C-Buchse braucht 5,1 kΩ von CC1 und CC2 nach GND, sonst liefert ein Netzteil am C-auf-C-Kabel keinen Strom.

## Verkabelung
- Streifenrasterplatine mit Steckleisten für die gemeinsamen Leitungen: Streifen 3V3 (alle VCC und alle Backlights), GND, dann eine Lücke, dann 11 (MOSI/DIN), 12 (CLK), 9 (DC), 8 (RST).
- Stützkondensator zwischen 3V3 und GND (optional, am besten hinter dem Wandler): Elko 470 bis 1000 µF (mindestens 6,3 V, Plus an 3V3) und 100 nF Keramik. Ohne ihn flackerten die Displays mit einem schwachen Netzteil im Halbsekundentakt (Stromversorgung, nicht Firmware). Der Kondensator verringert das Flackern, bei hellen Darstellungen blieb es aber. Ein ausreichend starkes (größeres) 5-V-Netzteil löste das Problem auch ohne Kondensator, die saubere Lösung ist der Wandler (siehe oben).
- CS je Display als einzelner Draht, von links nach rechts: **17, 16, 10 (Mitte, Touch), 15, 14**.
- Mitte zusätzlich: Backlight an GPIO 18; Touch an 4 (SDA), 5 (SCL), 6 (INT), 7 (RST).
- Am N16R8 gesperrt: GPIO 26 bis 37 (Flash/PSRAM). Meiden: 0, 3, 45, 46 (Strapping), 19, 20 (USB), 43, 44 (UART).
- Pins und SPI-Takt stehen in `clockntrol/hardware.h` (`PIN_LCD_CS`, `LCD_CENTER`, `LCD_SPI_HZ 20000000`).

## SPI-Takt
40 MHz (Bibliotheksstandard) und 27 MHz machen Fehler auf den Displays, bis 20 MHz ist es sauber. Gewählt: 20 MHz. Mehr wäre nur mit kürzeren Drähten oder Serienwiderständen denkbar.

## Arduino IDE
- Board **ESP32S3 Dev Module**, Flash 16 MB, PSRAM OPI, USB CDC On Boot Disabled, Upload Speed 921600.
- Partitionsschema **Custom**: `clockntrol/partitions.csv` liegt im Sketch-Ordner (app0/app1 je 4 MB, LittleFS ca. 7,9 MB).
- Bibliotheken über den Bibliotheksverwalter: **GFX Library for Arduino 1.7.0** und **JPEGDEC 1.8.5**.
- Serieller Monitor: Wenn er offen ist, setzt die IDE die Uhr bei jedem Verbinden zurück (sieht aus wie eine Neustart-Schleife).
- Wird die Partitionstabelle geändert, ist das LittleFS leer (Design und Einstellungen neu einrichten).

## Touch-Chip CST816
Meldet nur einen Finger (kein Pinch) und liefert zwischendurch Fehlablesungen. Die Firmware verwirft diese und nimmt Gesten nur nach einem neuen Fingerkontakt an. Details im Quelltext von `clockntrol/lcd_s3.h`.

## Test-Sketche
Im Ordner `hardware-tests/`: Displays und Touch (`hwtest`), Takt-Leiter (`hwdiag`), CS-Suche (`cscan`), Test der Mitte (`centertest`), Brücken- und Widerstandstest (`shorttest`, `padtest`), Stör-Test (`probe`).
