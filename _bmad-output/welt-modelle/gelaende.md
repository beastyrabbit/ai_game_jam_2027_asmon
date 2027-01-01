# Kerngebiet von The Lenience

[Höhenabfrage](../../art-source/world/terrain.py) und [sechs Karten](../../art-source/export/world/terrain/) zusammen übernehmen. Die PNG-Dateien über Git LFS laden. Die Abfrage läuft mit reinem Python auch in Blender. Eingabe in Metern nach Osten und Norden. Die Grenzen sind −220 bis +220 und −520 bis +320, jeweils einschließlich. Außerhalb meldet die Abfrage einen Fehler.

```python
import terrain

east, north = row["cm"][0] / 100, -row["cm"][1] / 100
z, weights = terrain.sample(east, north)
row["cm"][2] = round(z * 100, 3)
```

`terrain.height(east, north)` liefert nur die Höhe. Die Gewichte `mud`, `moss`, `litter`, `path`, `bank` stehen für Schlamm, Moos, Laub, Weg und Ufer. Zusammen ergeben sie 1. Die Höhe folgt der Dreiecksfläche unter dem Fuß, auch unter Wasser. Auf den reservierten Grundflächen von Hof, Torvorbauten, Deck und Zufahrt gilt das Bezugsniveau. Dort weiterhin die vorhandenen Böden, Treppen, Öffnungen und Kollisionen nutzen.

Die [Höhenkarte](../../art-source/export/world/terrain/height.png) hat 221 × 421 Messpunkte im Abstand von 2 m. Erste Zeile im Norden, erste Spalte im Westen. Millimeter = vorzeichenloser 16-Bit-Wert − 24.000. Die fünf Masken sind linear mit 8 Bit abgelegt. Das Skript liest die unveränderten PNGs mit Zeilenfilter 0. Der [Erzeuger](../../art-source/world/ground_map.py) erwartet als einziges Argument den Pfad zu art-source/export/plants/kern-hain.json aus jam/pflanzen 026aeb8.

Die langen Wege enden für diesen Ausschnitt wie in der Waldprobe bei (−171, 253), (85, −460) und (152, −28). Am Nordtor beginnt die bereits gebaute durchgehende Rampe mit 8 m Anstieg auf 102 m. Bei Nord 136 liegt sie auf 3,765 m statt der im Plan angenommenen 3 m. Das Gelände übernimmt diese Höhe. Der Westabzweig bleibt Teil dieser Rampe bis zu ihrem Außenrand. Die Querfahrt des Aufzugs und die Uhr bleiben im vorhandenen Hof.
