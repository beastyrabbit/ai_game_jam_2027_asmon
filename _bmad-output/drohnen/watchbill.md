# Watchbill · Flugprobe vom 2. Januar 2027

[Flugprobe mit fünf Bewegungen](watchbill.mp4) · [Drei Ansichten](watchbill.webp) · [Teileliste und FBX](../../art-source/export/drones/Watchbill/Watchbill.json) · [Messwerte](../../art-source/export/drones/Watchbill/checks.json) · [Antriebe](antriebe.md)

Watchbill ist die **06** der ersten Tafel und Bauplan **D12** für Rezept 23. Sie trägt acht Vektordüsen und vier klappbare Beine. Die eigene Waffenstudie Patience hängt als austauschbare Probe unter dem Rumpf. Film und Bild zeigen die erste Aufnahme. Der [neue Schuh](waffenschuh.md) nimmt die unveränderte Spielwaffe aus ce823c74 auf. Die folgende Tabelle enthält die vereinfachte Waffenprobe. Die Detailstufen mit der Spielwaffe stehen im [Prüfbericht](../../art-source/export/drones/Watchbill/PatienceFit.json) mit 3.002 Bytes. Die gelandete Drohne misst **151,5 × 186 × 113,4 cm** einschließlich Waffe und Antennen. Für die Durchflugprüfung sind die bewegten Teile mitzurechnen.

## Zusammenbau

Die [Teileliste](../../art-source/export/drones/Watchbill/Watchbill.json) beschreibt die sechs Einträge in `attachments`. Das Spiel kann für jeden freigegebenen Bauplan denselben Ablauf verwenden.

1. Pro Eintrag den Steckplatz `slot`, die gewählte Variante `id` und die zugehörigen Knochen `bones` lesen. Die Dateien stehen je Stufe in `lods[Stufe].parts[slot]`. Diese Lieferung enthält eine geprüfte Kombination. Ein neues Teil braucht passende Gelenke, freie Bewegung und eigene Abfrageformen.
2. Zuerst `Frame` als führendes Skelett importieren. Die übrigen Teile verwenden dieselben 28 Knochen. Alle sechs Teile am gleichen Ursprung mit Skalierung 1 zusammensetzen. Die Positionen in `hinges_cm` sind bereits eingerechnet. Jeder Eintrag enthält die Position im ruhenden Modell und den Elternknochen. Modellachsen sind +X vorwärts und +Z oben.
3. Pro Teil die weiteren Stufen einlesen und gemeinsam umschalten. Materialplätze über Namen zuordnen, da sich Reihenfolge und Anzahl in LOD2 ändern. Für Unreal ist Leader Pose vorgesehen. Die fünf Bewegungen spielt der Rumpf ab.
4. Bei reinen Fernflügen nur `sky` laden. Die statische Form enthält bereits die Schwebehöhe. Sie ersetzt die ganze Kombination einschließlich Lafette und hat keine Kollision.

| Steckplatz | Erste Variante | Bewegliche oder feste Aufnahme |
|---|---|---|
| Frame | keel | Rumpf an chassis, vier Beine an strut |
| Face | visor | Stirnvisier an brow |
| Antenna | paired_fins | Zwei Flossen an antenna |
| Drive | vector | Acht Düsen mit je einem eigenen Klappengelenk, als Satz tauschbar |
| Mount | yoke | Schwenkarm an swivel und Schuh an shoe |
| Weapon | patience | Waffe an payload unter dem Schuh |

## Bewegung und Kollision

Der Ursprung bleibt am Boden. Die Flugbahn übernimmt später der Actor. Takeoff hebt das Modell um 34 cm an und zieht die Beine ein. Hover variiert die Höhe um bis zu 3,5 cm. Bank neigt die Flanken um bis zu 22 Grad. Brake hebt die Nase und verstellt die vorderen und hinteren Klappen gegensinnig. Land setzt die vier Füße auf. Die Clips laufen mit 30 Bildern pro Sekunde. Takeoff, Hover, Bank und Land dauern jeweils 2 Sekunden, Brake dauert 1,4 Sekunden. Die stumme Blender-Vorschau zeigt jedes zweite Bild.

Die 16 Boxen in `collision` dienen nur Abfragen. Für jede Box den Versatz `center_cm` in Modellachsen zur Ruheposition des Knochens addieren und dann die Transformation von der Ruhe- zur aktuellen Pose anwenden. `size_cm` gibt die vollen Kantenlängen an. Die Boxen sind Näherungen für Rumpf, Gesicht, Aufnahme, Waffe, Beine und Düsen. Ein Unreal Physics Asset ist noch offen.

## Größe vor dem Packen

| Inhalt | Dreiecke | Dateien | Bytes |
|---|---:|---:|---:|
| LOD0 | 34.080 | 6 | 1.611.400 |
| LOD1 | 12.624 | 6 | 992.664 |
| LOD2 | 1.320 | 6 | 451.960 |
| Fernflug | 380 | 1 | 23.852 |
| Bewegungen | – | 5 | 1.445.292 |
| Alle FBX | – | 24 | 4.525.168 |

Dazu kommen 18.583 Bytes für die Teileliste und 1.458 Bytes für den Prüfbericht. Film und Tafel gehören nur zur Dokumentation. Für die ganze Familie bleiben unter 25 MB gepackt das Ziel. Der Vergleich mit diesem Ziel ist erst nach dem Packen in Unreal möglich. Insbesondere das Skelett und die Bewegungen sollten bei kompatiblen Varianten nur einmal ins Paket.

### Gemeinsame Werkstoffe

Die FBX enthalten Materialplätze ohne eingebettete Bilder. UV0 heißt Stock. Die Abnutzung liegt im roten Kanal von Wear. M_I6 verwendet die Werkstoffe aus [helmet01-stock](../../art-source/export/spare/helmet01-stock). M_I6_Light leuchtet bernsteinfarben. Die Tönungen in [hangar.py](../../art-source/drones/hangar.py) verwenden Stahl für DCH_Graphite, DCH_Optics und DCH_Rim sowie Keramik für DCH_BlueSteel. M_Field an der Waffe verwendet [T_Field](../../art-source/export/field). M_Study_6 ist dessen Messingvariante aus [arsenal.py](../../art-source/weapons/arsenal.py). Die Fernform verwendet nur M_DCH_Sky mit SkyColor als linearer Grundfarbe und Alpha als Leuchtmaske.

## Prüfung und offene Punkte

Blender hat alle 24 Dateien zurückgelesen. Geprüft sind Maße, Dreiecke, UV- und Farbkanal, Materialnamen der sechs Bauteile, Knochen, Gewichte, Flugposen und Übergänge. Auf jeder der drei beweglichen Stufen wurden 569 Zeitpunkte einschließlich Zwischenbildern geprüft. Die Beine und Schubklappen schneiden in diesen Proben keine anderen Oberflächen. Alle vier Füße erreichen beim Landen den Boden. Patience hat in der Nahansicht mindestens 11,86 cm Bodenfreiheit. Die Schwenkaufnahme bleibt während der Flugprobe in Grundstellung. Freigang beim Zielen, Schwerpunkt, Unreal-Import, Erkennbarkeit und Paketgröße sind offen. Kein Spielcode wurde angelegt.

## Nachbauen

Die [Geometrie und Bewegungen](../../art-source/drones/airframe.py) verwenden dieselben eigenen Quelldateien wie die [Antriebsstudien](antriebe.md). Aus dem Projektstamm in einen leeren Ausgabeordner schreiben. Die letzte Stelle der automatischen Vereinfachung und die FBX-Dateigröße können je nach Lauf abweichen.

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/flug
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/verify_set.py -- _bmad-output/drohnen/tmp/flug
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/bilder pictures
```

```sh
OPENBLAS_NUM_THREADS=1 nice -n 15 python art-source/drones/plates.py _bmad-output/drohnen/tmp/bilder _bmad-output/drohnen/tmp flight
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/film pictures reel
```

```sh
nice -n 15 ffmpeg -framerate 15 -start_number 1 -i _bmad-output/drohnen/tmp/film/%03d.png -c:v libx264 -preset slow -threads 3 -crf 16 -movflags +faststart -pix_fmt yuv420p -an -map_metadata -1 _bmad-output/drohnen/tmp/watchbill.mp4
```
