# Bauanleitung

Reihenfolge und Handgriffe, mit denen die Uhr gebaut und getestet wurde. Teile und Maße: [gehaeuse.md](gehaeuse.md), STL-Dateien: [`cad/`](../cad/), Verkabelung: [hardware.md](hardware.md).

## Material
- 3D-gedruckte Teile laut [gehaeuse.md](gehaeuse.md)
- ESP32-S3-DevKitC N16R8, 5 runde GC9A01-Displays (das mittlere mit Touch-Chip CST816)
- Schrauben: 16x M3x8 (4 je rundes Display), 4x M2x8 (Touch-Bügel), 4x M3x8 für die Rückwand (verschraubt in die Einschmelzhülsen)
- 4 M3-Einschmelzhülsen für die Ecksäulen des Korpus
- Streifenrasterplatine, Steckleisten, Draht, optional Elko und Keramikkondensator (siehe Hardware)
- 4 Metallringe für die runden Displays (Innendurchmesser 35 mm, Drahtstärke 3,5 mm). Die Ringe gibt es in verschiedenen Durchmessern, es wird die **35-mm-Variante** gebraucht, z. B. hier: [Amazon](https://www.amazon.de/dp/B0GRZKW27F). Das Touch-Display bekommt keinen Ring.
- Heißkleber (für den ESP und die Steckverbindungen des Sockels)
- Filament: Gehäuse in Bambu Lab PLA Wood (Walnut), Sockel in Bambu Lab PLA Matte

Gedruckt mit 0,4-mm-Düse und 0,20 mm Schichthöhe. Wandstärke und Füllung sind nicht dokumentiert (Slicer-Standard).

## 1. Displays einsetzen
1. **Runde Displays (4x):** Das Display von hinten lose in die Aussparung der `front` legen. Die Kabel zeigen nach oben. Mit einem `buegel_rund` von hinten festschrauben, **4x M3x8** je Display. Die Bügel sitzen so passgenau, dass sie nicht eingeklebt werden müssen.
2. **Touch-Display (Mitte):** Das Glas wird **von außen** in die Front eingesetzt und von innen mit dem `buegel_touch` verschraubt, **4x M2x8**. Der Sitz hält sich damit selbst, kleben ist nicht nötig.

Nicht zu fest anziehen, der Kunststoff gibt nach.

### Metallringe
Jedes der vier runden Displays hat in der Front eine Rille für einen Metallring (Rille 34,8 bis 42,2 mm Durchmesser, 2,5 mm tief). Nach dem Druck müssen die Rillen mit dem Dremel gesäubert werden. Danach passen die Ringe hinein und rasten regelrecht in der Front ein. Kleber ist nicht nötig, aber möglich. Das Touch-Display in der Mitte bleibt ohne Ring.

## 2. Einschmelzhülsen
Die vier M3-Einschmelzhülsen von hinten in die Ecksäulen des `korpus` setzen (Loch 4,0 x 7 mm tief). Die Hülsen wurden mit dem Lötkolben eingeschmolzen.

## 3. ESP
Der ESP sitzt **kopfüber** im `esp_halter`, der mit zwei Zungen in der `rueckwand` steckt. Der ESP ist mit **Heißkleber** befestigt. Wenn die Lötpunkte am ESP groß sind, muss am Halter ein wenig Kunststoff abgetragen werden. Das geht mit einem Dremel oder einfach mit einem Messer. Die USB-Buchsen zeigen durch die Öffnung unten Mitte der Rückwand nach außen.

## 4. Verdrahtung
Streifenrasterplatine mit gemeinsamen Leitungen und einzelnen CS-Drähten wie in [hardware.md](hardware.md). Wichtig ist ein ausreichend starkes 5-V-Netzteil: Mit einem größeren Netzteil verschwand das Flackern der Displays, auch ohne Kondensator. Der Stützkondensator zwischen 3V3 und GND ist **optional**. Er verringert das Flackern bei zu schwachem Netzteil, beseitigt es aber nicht ganz (bei hellen Darstellungen flackerte es weiter). Die Streifenrasterplatine ist nicht befestigt, sie liegt frei im Gehäuse; die Leitungen zu den Displays halten sie an Ort und Stelle.

## 5. Schließen
Front auf den Korpus stecken (Lippe, Spiel 0,15 mm; sie hält nur aufgesteckt, sollte aber, wenn alles läuft, am besten verklebt werden), Rückwand mit 4x M3x8 in die Einschmelzhülsen schrauben. Den Korpus mit den `verbinder` auf den `sockel` stecken (Klemmsitz). Zusätzlich sind die Steckverbindungen zwischen Sockel und Korpus mit Heißkleber gesichert.

## 6. Firmware
Per [Web-Flasher](https://kundensohn.github.io/clockntrol/flasher/) über die Buchse des ESP, die mit **USB** beschriftet ist (nicht die mit UART), erreichbar durch die Öffnung in der Rückwand. Danach Einrichtung im Browser (siehe README).
