# Läufer 03 · Muster für die Sichtprüfung

[Zwei Sonnen](laeufer-03-tag.webp) · [4096 und 2048 aus 2 m](laeufer-03-aufloesung.webp) · [Alt und neu](laeufer-03-vergleich.webp) · [Ganz](laeufer-03.webp) · [2 m](laeufer-03-2m.webp) · [Kopf aus 50 cm](laeufer-03-kopf.webp) · [Rücken aus 50 cm](laeufer-03-panzer.webp) · [Maul](laeufer-03-maul.webp) · [Bernstein](laeufer-03-bernstein.webp) · [Grau](laeufer-03-grau.webp) · [Gitternetz](laeufer-03-netz.webp) · [Ausschnitte der Karten](laeufer-03-karten.webp)

Die Tagesansicht zeigt die gebundene Nahstufe in Blender Cycles unter den beiden tief stehenden Sonnen des Spiels mit Wald-HDRI als Himmelslicht. Die Winkel und Farben stammen aus distance02.py. Für diese Ansicht sind die vier Flächenleuchten ausgeschaltet. Die anderen Ansichten verwenden die Flächenleuchten und dasselbe Wald-HDRI. Alt und neu stehen in derselben Pose vor derselben Kulisse. Die Abstände beziehen sich auf die Kameraziele am Körper, am Auge und an der Platte. Das Maul ist bei Bild 7 von ChargeWarn geöffnet. Die graue Fassung zeigt die Form ohne Texturen und ohne das Licht des Bernsteins. Im Gitternetz sind auch die Dreiecke innerhalb der Vierecke zu sehen.

Dieses einzelne Muster erweitert die bisherige Lieferung. Die alten Varianten, Fernstufen und Bruchstücke bleiben für die Programmierung erhalten. Erst nach Freigabe der Optik die weiteren Formen anpassen.

## Vergleich aus zwei Metern

[Beide Auflösungen nebeneinander](laeufer-03-aufloesung.webp) mit Ausschnitten in Originalgröße. Der Abstand zum Zielpunkt am Körper beträgt rund zwei Meter. Pose, Licht, Kamerawinkel, Schärfe und alle übrigen Karten bleiben gleich. Für den Vergleich werden nur die drei Panzerkarten verkleinert. Die Farbe wird in linearem Licht gemittelt, die Normalen werden anschließend auf Länge eins gebracht.

| Kantenlängen Panzer und Körper | Drei Karten für Panzer und Horn | Alle PNG und FBX ohne geteilte Bewegungen |
| --- | ---: | ---: |
| [4096 und 2048](laeufer-03-2m.webp) | 60.428.526 Byte | 79.010.411 Byte |
| [2048 und 2048](laeufer-03-2m-2048.webp) | 18.773.232 Byte | 37.355.117 Byte |

Aus zwei Metern sind die Unterschiede am Kopf klein. Auf der vorderen Beinplatte verlieren die Poren und schmalen Bruchränder bei 2048 etwas Schärfe. Für den häufig sichtbaren Läufer empfehle ich, zuerst die kleinere Fassung in Unreal zu prüfen. Das hochauflösende Muster bleibt als Vergleich erhalten.

Die kleinere Fassung spart **41.655.294 Byte oder 52,7 Prozent**. Das sind gemessene Dateigrößen vor dem Packen. Im Export liegt nur der große Satz. Der kleinere entsteht lokal beim Berechnen der Karten im Unterordner `2048`. Die drei gleichnamigen PNG ersetzen dort für den Vergleich die großen Panzerkarten.

## Modell und Export

- [Hochauflösende Vorlage](../../art-source/enemies/Runner03High.blend) mit 7.277.852 Dreiecken nach Aufteilung der Vierecke. Die Geometrie enthält die erhabenen und vertieften Strukturen. Die Moospolster kommen beim Ableiten der Nahstufe dazu.
- [Gebundenes Modell](../../art-source/enemies/Runner03.blend) und [FBX](../../art-source/export/enemies/Runner03/SK_Runner03.fbx) mit 98.346 Dreiecken. 51 Knochen und die [13 vorhandenen Bewegungen](../../art-source/export/enemies/Runner02/AS_Runner02.fbx). Kein zweiter Bewegungssatz. Maße in Ruhe rund 273 × 261 × 171 cm. X nach vorn, Z nach oben, Ursprung am Boden.
- [Exportordner](../../art-source/export/enemies/Runner03/) mit 2.830.556 Byte FBX und 76.179.855 Byte für 17 PNG. Zusammen **79.010.411 Byte** vor dem Packen. Das ist der Quellumfang der neuen Nahstufe ohne die geteilten Bewegungen. Die tatsächliche Größe und Laufzeit in Unreal sind offen.
- [Importdaten](../../art-source/export/enemies/Runner03/Runner03.json) mit Grenzen, Zeiten, Belegung der Karten und Maßstab der feinen Strukturen. [Materialzuordnung und UV-Messung](../../art-source/export/enemies/Runner03/uv-check.json) mit den konkreten Bildnamen pro Platz. FBX überträgt die Materialnamen. Die Bildpfade sind absichtlich entfernt. In Unreal die Bilder gemäß `material_images` binden und die Wirkung von Durchlicht und Brechung im Spiel prüfen.

## Materialien

Jede Fläche belegt einen eigenen Ausschnitt. Die zwei Seiten, alle Beine und die Innenflächen der Platten sind separat berechnet. Die Platten haben einen umgelegten Rand und eine Innenschale. Furchen, Pocken, Brüche, freiliegende hellere Kanten, Ablagerungen und Schlamm folgen Form und Lage.

| Atlas | Kantenlänge | Materialplätze mit Präfix Runner_ |
| --- | ---: | --- |
| Plate | 4096 | Chitin, Horn |
| Body | 2048 | Skin, Tendon, Joint, Membrane, Mouth, Eye, Cornea, Organ, Yolk, Inclusion |
| Moss | 512 | Moss |

Color in sRGB laden. Normal enthält Tangentennormalen mit positivem Y. In Unreal bei DirectX-Konvention den Grünkanal einmal umkehren. ARCT linear mit Alpha einlesen. Rot enthält Umgebungsabschattung, Grün Rauheit, Blau Krümmung mit neutralem Wert 0,5 und Alpha die bis 16 cm normierte Dicke. Alle Materialien sind nichtmetallisch. Die sieben zusätzlichen Reliefbilder mit 512 Pixeln sind lineare Höhenwerte. UV-Faktor und Reliefhöhe in cm stehen unter `detail_uv_scale_and_cm`. Die separate Chitin-Normale mit 512 Pixeln nutzt den 16-fachen UV-Maßstab. Zum Mischen in den Bereich von −1 bis +1 umrechnen, X und Y addieren, Z multiplizieren und die Richtung normieren. Der Eintrag `detail_normal` gibt die Stärke an. Die vier Masken der Körper- und Panzerkarten sind in 64 Stufen pro Kanal gespeichert. Die Grundkarten liegen auf UV0 mit Namen Stock. Für die feinen Strukturen UV0 mit dem jeweiligen Faktor multiplizieren.

- Gelenkhaut, Sehnen, weiche Haut, Zahnfleisch, Horn und Fühlermembran streuen Licht abhängig von der Dicke. Die trockene Kalkschicht auf dem Chitin ist matt. In Poren und Rissen sinkt die Rauheit stärker. Die orangefarbenen Streifen sind entfallen. Helle Bruchstellen, Wuchsringe und der dunkle Grund folgen dem Relief. Die Spitzen von Klauen und Fangzähnen sind dunkler als der abgeriebene Mittelteil.
- Über den Facettenaugen liegt eine eigene Hornhaut mit Brechungsindex 1,375. Das Lid rotiert um die bestehende Augenachse. Der goldene Bernstein hat einen Brechungsindex von 1,49 und umschließt den leuchtenden Kern, Adern und 67 Einschlüsse. Seine unregelmäßige Randhaut streut mehr Licht und lässt weniger davon durch. Der Blickwinkel ändert deren Lage im Bild.
- 90 niedrige Moospolster folgen der Krümmung der Schalen. Ein zusätzliches Höhenbild formt die kleinen Blattrosetten und hellt ihre Spitzen auf. Die Dreiecke für Moos sinken von 16.083 auf 4.050. Auch die verdeckten Gelenkkerne und Einschlüsse sind einfacher. Für die Chitinplatten stehen damit 45.776 statt 31.120 Dreiecke zur Verfügung.

## Verteilung der Bildpunkte

Die breiten Partien der Rückenplatten erhalten mehr Platz im Atlas. Die Abwicklung folgt jeder einzelnen Querreihe und verjüngt sich zu den Spitzen. Die Poren entstehen in räumlichen Koordinaten. Für die Messung nach dem FBX-Import wird die belegte Fläche in Bildpunkten durch die Fläche in Quadratzentimetern geteilt und daraus die Quadratwurzel gezogen.

| Außenfläche | Bildpunkte je cm bei 8bc36ac4 | Bildpunkte je cm jetzt |
| --- | ---: | ---: |
| Rückenplatte | 14,21 | 17,78 |
| Oberer Plattenrand | 9,06 | 15,32 |
| Nasenschild | 13,25 | 16,01 |
| Über dem Auge | 13,20 | 16,39 |

Der flächengewichtete Median der Streckung auf der Rückenplatte sank von 1,72 auf 1,52. Besonders am unteren Plattenrand und an den gekrümmten Beinplatten bleiben Stellen mit höherer Streckung. Die Werte für die einzelnen Flächen stehen unter `plate_density` im UV-Bericht. Dort stehen auch die Farbräume und die Materialwerte für die Übernahme nach Unreal.

## Prüfung und Grenzen

Die Normalen stammen aus dem hochauflösenden Gitter und werden in den Tangentenraum der vereinfachten Oberfläche übertragen. Die Krümmung folgt dem signierten Abstand zur lokal geglätteten Oberfläche. Embree verfolgt pro Punkt 24 Strahlen für Abschattung bis 18 cm und fünf nach innen für die Dicke bis zum nächsten Treffer. An dünnen und überlappenden Schichten ist das eine Näherung. Die kleinen Moosformen haben eigene, direkt berechnete Karten.

Beim erneuten FBX-Import stimmen die UVs aller 199.546 Flächenecken exakt mit der Blender-Datei überein. Alle 13 Materialplätze sind zugeordnet. 405 Ausschnitte für Körper und Panzer und 90 für Moos belegen getrennte Bereiche. Kein Dreieck kollabiert auf einen Punkt oder eine Linie. Die Streckung gegenüber der 3D-Fläche bleibt an stark gekrümmten Stellen messbar. Der Prüfbericht nennt je Material den flächengewichteten Median sowie das 95. und 99. Perzentil. Ein Wert von 1 wäre winkelgetreu.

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

Für die Tagesansicht und den Vergleich der Auflösungen werden zwei weitere Bilder benötigt.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/field03.py -- /tmp/mire/RunnerStudy day full
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/field03.py -- /tmp/mire/RunnerStudy 2048 two
```

Zum Aktualisieren des Exports nach Sichtprüfung die 17 erzeugten PNG in den Ordner Runner03 des Exports übernehmen. Der Aufruf von runner03.py mit dem Zusatz `publish` schreibt die Blender-Quelle mit relativen Pfaden und erzeugt FBX und Importdaten im Unterordner Runner03 der Arbeitskopie. Diese beiden Dateien in den Exportordner und Runner03High.blend neben Runner03.blend übernehmen. Die kombinierte Bildtafel und die Einzelansichten entstehen mit proofs03.py und demselben Arbeitsordner. Der Zusatz `maps` erzeugt die Ausschnitte der Karten.

Um nur den kleineren Satz zu erzeugen, die drei vorhandenen PNG mit dem Präfix `Runner_Plate_` in den Arbeitsordner kopieren und den folgenden Aufruf verwenden.

```sh
nice -n 16 env OPENBLAS_NUM_THREADS=1 python art-source/enemies/bake03.py /tmp/mire/RunnerStudy compact
```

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
