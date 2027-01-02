# Läufer 03 · Muster für die Sichtprüfung

[Alt und neu](laeufer-03-vergleich.webp) · [Ganz](laeufer-03.webp) · [2 m](laeufer-03-2m.webp) · [Kopf aus 50 cm](laeufer-03-kopf.webp) · [Rücken aus 50 cm](laeufer-03-panzer.webp) · [Maul](laeufer-03-maul.webp) · [Bernstein](laeufer-03-bernstein.webp) · [Grau](laeufer-03-grau.webp) · [Gitternetz](laeufer-03-netz.webp) · [Ausschnitte der Karten](laeufer-03-karten.webp)

Die Bilder zeigen die gebundene Nahstufe in Blender Cycles mit Wald-HDRI und Flächenleuchten. Alt und neu stehen in derselben Pose vor derselben Kulisse. Die Abstände beziehen sich auf die Kameraziele am Körper, am Auge und an der Platte. Das Maul ist bei Bild 7 von ChargeWarn geöffnet. Die graue Fassung zeigt die Form ohne Texturen und ohne das Licht des Bernsteins. Im Gitternetz sind auch die Dreiecke innerhalb der Vierecke zu sehen.

Dieses einzelne Muster erweitert die bisherige Lieferung. Die alten Varianten, Fernstufen und Bruchstücke bleiben für die Programmierung erhalten. Erst nach Freigabe der Optik die weiteren Formen anpassen.

## Modell und Export

- [Hochauflösende Vorlage](../../art-source/enemies/Runner03High.blend) mit 6.632.242 Dreiecken nach Aufteilung der Vierecke. Die Geometrie enthält die erhabenen und vertieften Strukturen. Die kleinsten Blätter und Moospolster kommen beim Ableiten der Nahstufe dazu.
- [Gebundenes Modell](../../art-source/enemies/Runner03.blend) und [FBX](../../art-source/export/enemies/Runner03/SK_Runner03.fbx) mit 99.489 Dreiecken. 51 Knochen und die [13 vorhandenen Bewegungen](../../art-source/export/enemies/Runner02/AS_Runner02.fbx). Kein zweiter Bewegungssatz. Maße in Ruhe rund 273 × 261 × 171 cm. X nach vorn, Z nach oben, Ursprung am Boden.
- [Exportordner](../../art-source/export/enemies/Runner03/) mit 3.211.436 Byte FBX und 83.141.156 Byte für 16 PNG. Zusammen **86.352.592 Byte** vor dem Packen. Das ist der Quellumfang der neuen Nahstufe ohne die geteilten Bewegungen. Die tatsächliche Größe und Laufzeit in Unreal sind offen.
- [Importdaten](../../art-source/export/enemies/Runner03/Runner03.json) mit Grenzen, Zeiten, Belegung der Karten und Maßstab der feinen Strukturen. [Materialzuordnung und UV-Messung](../../art-source/export/enemies/Runner03/uv-check.json) mit den konkreten Bildnamen pro Platz. FBX überträgt die Materialnamen. Die Bildpfade sind absichtlich entfernt. In Unreal die Bilder gemäß `material_images` binden und die Wirkung von Durchlicht und Brechung im Spiel prüfen.

## Materialien

Jede Fläche belegt einen eigenen Ausschnitt. Die zwei Seiten, alle Beine und die Innenflächen der Platten sind separat berechnet. Die Platten haben einen umgelegten Rand und eine Innenschale. Furchen, Pocken, Brüche, freiliegende hellere Kanten, Ablagerungen und Schlamm folgen Form und Lage.

| Atlas | Kantenlänge | Materialplätze mit Präfix Runner_ |
| --- | ---: | --- |
| Plate | 4096 | Chitin, Horn |
| Body | 2048 | Skin, Tendon, Joint, Membrane, Mouth, Eye, Cornea, Organ, Yolk, Inclusion |
| Moss | 1024 | Moss |

Color in sRGB laden. Normal enthält Tangentennormalen mit positivem Y. In Unreal bei DirectX-Konvention den Grünkanal einmal umkehren. ARCT linear mit Alpha einlesen. Rot enthält Umgebungsabschattung, Grün Rauheit, Blau Krümmung mit neutralem Wert 0,5 und Alpha die bis 16 cm normierte Dicke. Alle Materialien sind nichtmetallisch. Die sieben zusätzlichen Reliefbilder mit 512 Pixeln sind lineare Höhenwerte. UV-Faktor und Reliefhöhe in cm stehen unter `detail_uv_scale_and_cm`. Die Grundkarten liegen auf UV0 mit Namen Stock. Für die feinen Strukturen UV0 mit dem jeweiligen Faktor multiplizieren.

- Gelenkhaut, Sehnen, weiche Haut, Zahnfleisch, Horn und Fühlermembran streuen Licht abhängig von der Dicke. Der Panzer hat eine dünne Glanzschicht. Die Spitzen von Klauen und Fangzähnen sind dunkler als der abgeriebene Mittelteil.
- Über den Facettenaugen liegt eine eigene Hornhaut mit Brechungsindex 1,375. Das Lid rotiert um die bestehende Augenachse. Der transparente Bernstein hat einen Brechungsindex von 1,49 und umschließt den leuchtenden Kern, Adern und 67 Einschlüsse. Der Blickwinkel ändert deren Lage im Bild.
- Das Moos besteht aus 2.130 einzelnen Blättern und Polstern zusammen. Bei den Blattflächen beide Seiten anzeigen. Die lokalen Farbunterschiede sind im eigenen Moosatlas enthalten.

## Prüfung und Grenzen

Die Normalen stammen aus dem hochauflösenden Gitter und werden in den Tangentenraum der vereinfachten Oberfläche übertragen. Die Krümmung folgt dem signierten Abstand zur lokal geglätteten Oberfläche. Embree verfolgt pro Punkt 24 Strahlen für Abschattung bis 18 cm und fünf nach innen für die Dicke bis zum nächsten Treffer. An dünnen und überlappenden Schichten ist das eine Näherung. Die kleinen Moosformen haben eigene, direkt berechnete Karten.

Beim erneuten FBX-Import stimmen die UVs aller 203.823 Flächenecken exakt mit der Blender-Datei überein. Alle 13 Materialplätze sind zugeordnet. 405 Ausschnitte für Körper und Panzer und 2.130 für Moos belegen getrennte Bereiche. Kein Dreieck kollabiert auf einen Punkt oder eine Linie. Die Streckung gegenüber der 3D-Fläche bleibt an stark gekrümmten Stellen messbar. Der Prüfbericht nennt je Material den flächengewichteten Median sowie das 95. und 99. Perzentil. Ein Wert von 1 wäre winkelgetreu.

[Beine und Bodenkontakt](../../art-source/export/enemies/Runner03/checks.json) sowie [Kopf und Rücken](../../art-source/export/enemies/Runner03/face-check.json) wurden an denselben 801 Zeitpunkten bei 60 Hz geprüft. Kein Schnitt zwischen den sechs Beingruppen, den zwei Rückenplatten und dem Kopf sowie in den 16 zusätzlich geprüften Paaren. Dazu gehören Auge und Lid, Zahnreihen, Wangen und Fangzähne sowie Bernstein und Rückenplatte. Der niedrigste Punkt bleibt über der Ebene. Im Stand liegt er 4,4 bis 4,7 mm darüber. Im schnellen Ansturm sind es kurz bis 3,18 cm. Die Tests prüfen keine freien Mischungen, verdeckten Ansatzstellen, Bodenunebenheiten oder Zeitpunkte zwischen den Messungen.

Offen bleiben insbesondere der Materialvergleich in Unreal, das Verhalten der transparenten Flächen bei Bewegung, der Wechsel zu Fernstufen und die Bildrate bei vielen Tieren. Die Nahaufnahmen sind für die Entscheidung über das Aussehen gedacht.

## Herstellung

Die Skripte liegen in [art-source/enemies](../../art-source/enemies). Die folgenden Befehle gelten ab dem Projektordner. Der Zwischenstand master.pkl ist nur für die lokale Verarbeitung unmittelbar nach dem Erzeugen bestimmt. Ausschließlich selbst erzeugte Zwischenstände laden. Blender 5.3.1 und lokal installiertes Embree 4 wurden verwendet.

```sh
mkdir -p /tmp/mire/RunnerStudy
```

```sh
nice -n 16 g++ -O3 -fopenmp -fPIC -shared art-source/enemies/probe03.cpp -lembree4 -o /tmp/mire/RunnerStudy/probe.so
```

```sh
nice -n 16 env OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=5 python art-source/enemies/sculpt03.py /tmp/mire/RunnerStudy
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/runner03.py -- /tmp/mire/RunnerStudy high
```

```sh
nice -n 16 env OPENBLAS_NUM_THREADS=1 python art-source/enemies/bake03.py /tmp/mire/RunnerStudy
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/runner03.py -- /tmp/mire/RunnerStudy
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/field03.py -- /tmp/mire/RunnerStudy full two head back mouth amber clay wire
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/field03.py -- /tmp/mire/RunnerStudy old full
```

Zum Aktualisieren des Exports nach Sichtprüfung die 16 erzeugten PNG in den Ordner Runner03 des Exports übernehmen. Der Aufruf von runner03.py mit dem Zusatz `publish` schreibt die Blender-Quelle mit relativen Pfaden und erzeugt FBX und Importdaten im Unterordner Runner03 der Arbeitskopie. Diese beiden Dateien in den Exportordner und Runner03High.blend neben Runner03.blend übernehmen. Die kombinierte Bildtafel und die Einzelansichten entstehen mit proofs03.py und demselben Arbeitsordner. Der Zusatz `maps` erzeugt die Ausschnitte der Karten.

Die drei Prüfungen der abgelegten Dateien schreiben ihre Berichte in den Exportordner.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/uv03.py -- art-source/export/enemies publish
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify_swarm02.py -- art-source/export/enemies/Runner03
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/face03.py
```
