# Tender Ovid · Standprobe für Unreal 5.9

Die [Vorlage](../../art-source/soldiers/ovid/Ovid_Study.blend) aus `72dcd7f` bleibt unverändert. Die Testdatei bildet die gesamte sichtbare Standpose mit Hut, Platzhalterkopf, beiden Händen, Gewand, Schuhen, Kette, Kännchen und Werkzeug ab. Der einzige Export ist ein statisches Modell ohne Skelett. Die alte Spielfigur bleibt abgelehnt. Die Entscheidung über das Aussehen steht aus.

## Vergleich

Links steht die Vorlage mit 4.988.808 Dreiecken, in der Mitte der Rückimport mit 4096 und rechts mit 2048 Pixeln. Alle Ansichten sind 1800 × 1800 Pixel je Spalte. Dieselbe Werkstatt, Beleuchtung, Belichtung, Kamera und Schärfeebene je Reihe. Die beiden rechten Bilder zeigen ausschließlich die neu eingelesene FBX mit der jeweiligen Materialzuordnung. Die Werkstatt kommt separat hinzu. Alle Bilder stammen aus Blender 5.2.1 / Cycles. Unreal 5.9 wurde noch nicht getestet.

- [Oberkörper aus 2 m](bilder/ovid-still-strip-body.webp)
- [Hand und Manschette aus 50 cm](bilder/ovid-still-strip-hand.webp)
- [Schulter und Brust aus 50 cm](bilder/ovid-still-strip-shoulder.webp)

Die Schließe, die Stola und die Kordeln behalten ihren Umriss. Einzelne Stiche, das Webmuster und die Hautstruktur verlieren in der Nahaufnahme schon bei 4096 Zeichnung. Bei 2048 verlaufen die Stiche an der Manschette stärker ineinander. Die Schulterkordeln und ihre sichtbaren Kanten bestehen aus sieben zusätzlichen Strängen mit 8.000 Dreiecken. Die feineren Wicklungen und Stiche sind aus den ursprünglichen Fadenverläufen in Farbe, Normalen und Materialwerte übertragen. Die feinsten Webfäden wurden vor der Übertragung gemittelt, weil sie sonst breite Wellenmuster erzeugen. Die Finger verwenden die Oberflächennormalen der hochaufgelösten Hand und einen Rauheitsausgleich gegen übermäßigen Glanz.

**Später am Original prüfen.** Die Falten am Bauch sind noch zu regelmäßig und sollten stärker zum Gürtel ziehen. Linke Hand und Teile der linken Schulter sind noch alt. Der Kopf bleibt ein Platzhalter. Keine neue Modellserie oder Animation aus dieser Probe.

## Einbau und Kontrolle

[Gemeinsame FBX](../../art-source/export/ovid-still/SM_Ovid_Study.fbx) · [Materialien 4096](../../art-source/export/ovid-still/4096/Materials.json) · [Materialien 2048](../../art-source/export/ovid-still/2048/Materials.json) · [Messwerte](../../art-source/export/ovid-still/Checks.json)

Ein Modell mit 198.514 Dreiecken, zwölf Materialplätzen, Abmessungen von rund 72,2 × 96,1 × 224,5 cm inklusive Hut. In Unreal als statisches Modell in Zentimetern importieren, Normalen übernehmen, Tangenten mit MikkTSpace berechnen. Die FBX enthält keine Bildverweise. Für den Vergleich pro Auflösung einen eigenen Materialordner verwenden, da die Dateien gleich heißen. Die JSON ordnet die Karten je Platz zu. Jeder Teil hat einen eigenen, überschneidungsfreien Bereich auf denselben vier Karten pro Auflösung. Pro Modell jede Karte nur einmal laden.

| Karte | Einstellung und Nutzung |
| --- | --- |
| Base | sRGB, Grundfarbe |
| Normal | Linear, Tangentenraum +Y. In Unreal den grünen Kanal einmal umkehren |
| ORM | Linear, Rot für Umgebungsabschattung, Grün für Rauheit, Blau für Metall |
| CT | Linear, Rot für Krümmung mit Neutralwert 0,5. Grün mal 4 ergibt die Dicke in cm. Blau bleibt frei |

Die JSON enthält Flaum, Rauheit, Metallanteil und Lichtstreuung je Werkstoff. Bei der Haut wurde die Dicke entlang der inneren Normalen abgetastet, mit Ersatzwert für offene Stellen. Für Stoff und Beschläge gilt die nominelle Materialdicke. In der Vorschau liefern Cycles und das Werkstattlicht die Verschattung. ORM-Rot und CT werden eingelesen und geprüft, aber nicht zusätzlich in die Beleuchtung eingerechnet. Den Stoff beidseitig anzeigen und für die Haut das Streuprofil in Unreal abgleichen.

Nach Rückimport stimmen alle 595.542 Dreiecksecken in Position und Texturkoordinaten überein. Alle Materialplätze und deren Reihenfolge sind erhalten. Keine flachen Dreiecke in Raum oder UV, keine UV-Überschneidungen innerhalb oder zwischen Materialien. Höchste Streckung 1,699, in jedem Material liegen 95 Prozent bei höchstens 1,47. Alle acht Karten in beiden Vergleichen geladen. Die Prüfung umfasst die Standpose, kein Verhalten in Bewegung.

## Platzbedarf

Eine Fassung besteht aus der gemeinsamen FBX mit 7.107.548 Byte, vier PNG und einer Materialdatei. Prüfdaten, Quelldateien und Vergleichsbilder gehören nicht zu den Importgrößen.

| Fassung | Import in Byte | Import in MiB | ZIP der Quelldaten in MiB | Texturen im Grafikspeicher in MiB, geschätzt |
| --- | ---: | ---: | ---: | ---: |
| 2048 | 21.983.704 | 20,97 | 20,36 | 18,67 |
| 4096 | 42.367.957 | 40,41 | 39,31 | 74,67 |

Für die Hochrechnung zählen Ovid einmal, Spare mit drei vollständigen Rüstungen dreimal und fünf weitere Figuren einzeln. Damit ergeben sich neun gleich große Ovid-Varianten. Ein zusätzlicher Unteranzug ist nicht eingerechnet. Die drei Rüstungen enthalten den Körper jeweils schon. Gemeinsame Teile können die Zahlen senken. Zusätzliche Köpfe, Waffen, Bewegungen und weitere Detailstufen kommen gegebenenfalls hinzu.

| Verteilung | Import in MiB | ZIP der Quelldaten in MiB | Alle Texturen gleichzeitig in MiB |
| --- | ---: | ---: | ---: |
| Alle 2048 | 188,69 | 183,21 | 168 |
| Nur Ovid 4096 | 208,13 | 202,16 | 224 |
| Ovid und drei Rüstungen 4096 | 266,45 | 259,03 | 392 |
| Alle 4096 | 363,65 | 353,82 | 672 |

Das ZIP verwendet Deflate für die Importdateien. Der Grafikspeicher ist ein Rechenmodell mit BC7 für Farbe, BC5 für Normalen, BC1 für ORM und BC5 für CT einschließlich aller kleineren Bildstufen. Es setzt voraus, dass alle Varianten gleichzeitig vollständig geladen sind. Beide Größen lassen keine sichere Aussage über das fertige Windows-Paket zu. In Unreal 5.9 Größe nach dem Packen, Materialwirkung, Bildwechsel bei Entfernung und Speicherbedarf mit tatsächlich geladenen Rüstungen messen.

## Neubau

[Erzeugung und Prüfung](../../art-source/soldiers/ovid/StillTest/make.sh) laufen nacheinander. Das Ziel muss leer sein. Die Importdateien landen dort in `Ovid`, die Bilder daneben.

```sh
bash art-source/soldiers/ovid/StillTest/make.sh /tmp/ovid-standtest
```
