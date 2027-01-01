# Schirmbaum · 12 Meter

[Blender-Szene](../../art-source/plants/Schirmbaum.blend) · [FBX und Ansatzpunkte](../../art-source/export/plants/schirm/) · [Messwerte](schirm.json)

![Stamm mit Wurzel und Bogen mit Flut, jeweils mit Krone und Aufsitzern](bilder/Schirmbaum.png)

## Vergleich mit dem Hohlstamm

Links steht der Schirmbaum, rechts der Hohlstamm. Beide stehen auf demselben Uferboden unter demselben Himmel. Pro Bildpaar bleiben Kamera und Licht fest. Der jeweilige Baum wird so verschoben, dass der mittlere Sichtstrahl die Oberfläche in der angegebenen Entfernung trifft.

![Fuß aus 3 m in 1,16 m Höhe mit 20 mm Brennweite](bilder/Vergleich-Fuss.webp)

![Rinde aus 50 cm in 3,38 m Höhe mit 40 mm Brennweite](bilder/Vergleich-Haut.webp)

## Aufbau und Einbau

Sechs Stützwurzeln gehen in die Wülste des Stamms über. Die Form wird zusammen mit Ausläufern, Furchen und Astnarben modelliert und erst nach der Reduktion bei etwa 92 cm Höhe geteilt. Die Schnittkante behält auf beiden Seiten dieselben Positionen und Normalen.

- Je einen Stamm (`SM_Schirm_Stamm` oder `SM_Schirm_Bogen`) mit einem Wurzelstock (`SM_Schirm_Wurzel` oder `SM_Schirm_Flut`) kombinieren. Beide am selben Ursprung mit gleicher Transformation platzieren und die Detailstufe gemeinsam wechseln. Die Blender-Szene stellt zwei Beispiele nebeneinander.
- Für `SM_Schirmbaum_1200` aus [plants.json](../../art-source/export/plants/plants.json) ersetzen die beiden Teile die Einträge 0 bis 7. Ab Index 8 die fünf Fächer abwechselnd mit `SM_Dach_Faecher_0` und `_1` besetzen und die 15 Harztropfen übernehmen. Auf der letzten Stufe die Tropfen ausblenden.
- [Auflage.json](../../art-source/export/plants/schirm/Auflage.json) enthält je Stamm sechs optionale Pilz- und Pflanzenansätze in lokalen Unreal-Zentimetern. Die Auflage wurde auf den ersten drei Stufen geprüft. In der Ferne ausblenden.
- Eigene Normalen und Vertexfarben importieren. Alpha steuert die Mischung mit Moos, der zweite UV-Kanal heißt `Grain`. Für die Rindenplatten gemeinsame lokale Projektionskoordinaten verwenden. Die feinen Plattenkanten entstehen im Blender-Material und müssen in Unreal nachgebaut werden. Der Import und die Wirkung im Spiel sind offen.

| Stufe | Holz | Mit Krone und Harz, ohne Aufsitzer | Gemeinsame Punkte im FBX |
|---|---:|---:|---:|
| 0 | 86.000 | 116.380 | 363 |
| 1 | 22.100 | 29.110 | 203 |
| 2 | 7.300 | 10.460 | 131 |
| 3 | 1.620 | 2.160 | 63 |

Die vier Kombinationen haben pro Stufe dieselben gemeinsamen Punkte. Die Kollisionshüllen sind separat gezählt, 36 je Stamm und 19 je Wurzelstock.

## Erzeugung

Aus dem Verzeichnis [plants](../../art-source/plants/) mit Blender 5.3.1 im Hintergrund zuerst `plants.py -- sunshade CACHE`, dann `check.py -- sunshade` und `plants.py -- sunsites CACHE` ausführen. Für die gepackte Szene und die Einzelbilder folgen `schirm/scene.py -- CACHE` und `schirm/compare.py -- CACHE`. Abschließend setzt Python mit `schirm/panels.py CACHE` die Tafeln zusammen. CACHE steht jeweils für dasselbe beschreibbare Arbeitsverzeichnis.
