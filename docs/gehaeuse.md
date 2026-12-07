# Gehäuse

Schlichte Variante: abgerundeter Riegel (z. B. in Nussbaum-Optik), zurückgesetzter schwarzer Sockel. 249 x 70 mm Front, **95 mm tief**, damit die USB-Buchse des ESP hinten erreichbar ist (keine separate Einbaubuchse).

Teile (FDM-Druck, Maße in mm):
- `front` 249 x 70 x 8, Mittenabstand der Displays 45, Fase 1,2, Lippe in den Korpus (Spiel 0,15); Sichtseite beim Druck unten
- `buegel_rund` 4x (2,5 dick, M3x8) und `buegel_touch` 1x (4,5 dick, M2x8) halten die Displays; Platte beim Druck unten
- `korpus` 249 x 70 x 88, Wand 2,4; hinten in den Ecksäulen Löcher für M3-Einschmelzhülsen (4,0 x 7 tief); vier Verbinderlöcher im Boden
- `rueckwand` 3 dick, 4x M3, USB-Öffnung unten Mitte, Lüftungsschlitze
- `esp_halter` hält den ESP kopfüber, steckt mit zwei Zungen in der Rückwand
- `sockel` Keil 224 x 72 mit 10° Neigung, `verbinder` 4x (Klemmsitz im Sockel, Rastzunge im Korpus)

## STL-Dateien
Alle Teile liegen im Ordner [`cad/`](../cad/) als Binär-STL (Maße in mm, Druckausrichtung siehe oben). Zu drucken: `front`, `korpus`, `rueckwand`, `sockel`, `esp_halter` je 1x, `buegel_rund` 4x, `buegel_touch` 1x, `verbinder` 4x.

Zusätzlich brauchst du Schrauben M3x8 (für die runden Bügel), M2x8 (Touch-Bügel), vier M3-Schrauben für die Rückwand (8 oder 12 mm) und vier M3-Einschmelzhülsen für die Ecksäulen des Korpus.

Aufbau Schritt für Schritt: [bauanleitung.md](bauanleitung.md).

Status: Gedruckt und zusammengebaut, die Passungen stimmen. Die STL-Dateien hat ein Python-Skript erzeugt; es ist noch nicht im Repository. Fällt dir beim Bauen etwas auf, das nicht passt, gib bitte über GitHub Bescheid.
