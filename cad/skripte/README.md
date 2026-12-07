# CAD-Skripte

Diese Skripte erzeugen die STL-Dateien in [`cad/`](../). Sie brauchen Python 3 mit `numpy`, `scipy` und `matplotlib`.

```
cd cad/skripte
python3 probe2.py    # buegel_rund.stl, buegel_touch.stl (und probe_front.stl, nur ein Probestück)
python3 gesamt.py    # front, korpus, rueckwand, esp_halter, sockel, verbinder
```

Die Ausgabe landet im aktuellen Ordner. Rechenzeit: etwa 15 Sekunden. Ergebnis geprüft: Die erzeugten Dateien sind byteweise identisch mit denen in `cad/` (außer `probe_front.stl`, die nicht im Repo liegt).

- `passprobe.py`: Umriss des runden Displaymoduls (Ø 36 mit Verdickung unten), Hilfsfunktionen. Wird von den anderen beiden Skripten eingelesen.
- `probe2.py`: Grundfunktionen (Schnittebenen, Dreiecksnetz), Probefront und die beiden Bügel.
- `gesamt.py`: das ganze Gehäuse. Maße (Breite, Tiefe, Wand, Verbinderpositionen) stehen oben im Skript als Konstanten. Die Rückwand hat ein Loch (Ø 12,2) für die USB-Einbaubuchse, die den Strom liefert (`BUCHSE`, mittig zwischen ESP-Öffnung und Seitenwand).

Hinweis: Der `esp_halter.stl` hier ist der ursprüngliche Entwurf. Beim gebauten Gehäuse wurde er mit Dremel oder Messer etwas gestutzt, weil die Lötpunkte am ESP groß waren (nur ein wenig Kunststoff).
