# Tender Ovid · Standprobe für Unreal 5.9

Die [Vorlage](../../art-source/soldiers/ovid/Ovid_Study.blend) aus `72dcd7f` bleibt unverändert. Die Testdatei bildet die gesamte sichtbare Standpose mit Hut, Platzhalterkopf, beiden Händen, Gewand, Schuhen, Kette, Kännchen und Werkzeug ab. Der einzige Export ist ein statisches Modell ohne Skelett. Die alte Spielfigur bleibt abgelehnt. Die Entscheidung über das Aussehen steht aus.

## Nahprobe mit gemeinsamen Detailkarten

**Meine Wahl für 80 MB sind Ovid mit 1024 Pixeln und drei vollständige Rüstungen, die Spare und die fünf Truppmitglieder untereinander teilen.** Mit acht Kernwaffen schätze ich den Umfang auf 71,94 MB. Die übrigen 8,06 MB würde ich für den endgültigen Kopf von Ovid, fehlende Bewegungen, Skelettdaten und Abweichungen beim Packen freihalten. Das ist eine Rechnung mit komprimierten Quelldateien. Wie groß das fertige Spielpaket wird, muss Unreal 5.9 zeigen.

[Schulter und Brust aus 50 cm](bilder/spare-ovid-detail-shoulder.webp) · [Hand und Manschette aus 50 cm](bilder/spare-ovid-detail-hand.webp)

| Position im Bild | Links | Rechts |
| --- | --- | --- |
| Oben | Hochauflösende Vorlage | Bisheriger Rückimport mit 2048 Pixeln aus `259c523` |
| Unten | 2048 mit Detailkarten und Nahtstreifen | 1024 mit denselben Details |

Je Feld 1800 × 1800 Pixel aus derselben Kamera mit gleichem Licht und Fokus. An der hellen Manschette sind wieder einzelne Stiche zu erkennen. Die Drehung der goldenen Kordeln an der Schulter bleibt auch bei 1024 sichtbar. Das Webmuster kommt zurück, bleibt aber dezenter als in der Vorlage. Bei 1024 verlieren die Ränder der Borte und die Gebrauchsspuren am Metall etwas Zeichnung. Die größte Schwäche bleibt die Hand. Die Haut über den Knöcheln wirkt in beiden neuen Fassungen glatter als in der Vorlage. Die Probe ändert weder den Schnitt noch die Körperform.

### Was lokal getestet wurde

- Sechs wiederholbare Reliefbilder mit je 512 × 512 Pixeln für Seide, grobes Leinen, Hautporen, Leder, gebürstetes Metall und Lack. Der Werkstoff bestimmt das Muster. Eine Graumaske mit 256 × 256 Pixeln pro Modell steuert die Stärke. Die vier Grundkarten tragen die großflächige Zeichnung. Auch der Hautglanz wurde angepasst.
- Ein Streifen mit 512 × 128 Pixeln enthält getrennte Bahnen für Rückstich und gedrehte Kordel. 29 einfache Fadenläufe und 15 Fadenpaare bilden 44 schmale Bänder mit eigenen, absichtlich wiederholten Texturkoordinaten. Damit bleiben Stichlänge und Fadendrehung unabhängig von der Auflösung der Grundkarten.
- Die sieben bisherigen Kordeln mit 8.000 Dreiecken entfallen. Hauptform und Bänder ergeben 190.514 + 5.538 = **196.052 Dreiecke** auf zwei Objekten mit zwölf bisherigen und drei zusätzlichen Materialplätzen. Beim erneuten Einlesen der FBX stimmen Positionen und Texturkoordinaten beider Objekte. Die Hauptform hat keine flachen oder überlappenden UV-Dreiecke und eine maximale Streckung unter 2. Die UV-Dreiecke der Bänder haben alle Fläche.
- Geprüft wurde die Standpose in Blender. Die sechs Muster werden aus drei Richtungen auf das Modell gelegt. Bei Bewegung könnten sie auf Haut und Ärmeln verrutschen. Dann brauchen sie feste Koordinaten aus der Ruhepose oder eigene UVs. Materialkosten, entfernte Bildstufen und Speicherbedarf in Unreal sind offen. Die Testdateien bleiben lokal. Das veröffentlichte Modell ist unverändert.

### Aufteilung für den Kern

Hier entspricht 1 MB einer Million Byte. Die Werte beruhen auf Deflate mit Stufe 9 je Datei und einem Ansatz für die ZIP-Einträge. Gleiche Dateien zählen einmal. Die Summen sind vor dem Runden berechnet. Vergleichsbilder und Hochmodelle gehören nicht ins Spielpaket.

| Anteil | MB | Grundlage |
| --- | ---: | --- |
| Ovid, 1024 | 12,77 | Lokale FBX mit 7,40 MB, vier Grundkarten, Maske und bisherige Materialdatei als Größenansatz |
| Gemeinsame Oberflächen | 1,45 | Sechs gemessene Reliefbilder und ein Nahtstreifen für Figuren und Waffen |
| Spare und fünf Truppmitglieder | 7,81 | Zwei vorhandene Grundkörper, Holster, Taschen, gemeinsame Oberflächen und Beschreibungen |
| Köpfe und Haare | 4,27 | Zwei vorhandene verformbare Grundköpfe samt Frisuren für sechs Personen. Unterschiede durch Form und Haarwahl |
| Weitere Modellmasken | 0,26 | Sechsmal die gemessenen 43.538 Byte von Ovid |
| Bewegungen | 0,38 | Vorhandene Bewegungsdateien von Spare und Ovid als Größenansatz. Der Satz ist unvollständig |
| Acht Kernwaffen | 19,01 | Fünf Langwaffen und drei Pistolen inklusive Masken. Gemeinsame Bildersätze Field und Stock jeweils einmal |
| Drei austauschbare Rüstungen | 26,00 | Schätzung für je 120.000 Dreiecke pro Körperform, beide Passformen je Satz eingerechnet |
| **Gesamt** | **71,94** | **8,06 MB Reserve bis 80 MB** |

Die Waffenrechnung verwendet die Exporte von Gewehr, Dienstpistole, Schleuse und Patience. Für die vier fehlenden Waffen stehen zweimal die größte gemessene Langwaffe und zweimal die Dienstpistole. Aufwendigere Modelle können mehr Platz beanspruchen.

Pro Rüstung ergeben sich geschätzt 8,67 MB. Beide vorhandenen A01-Passformen mit je 18.882 Dreiecken belegen zusammen 2,56 MB. Die Differenz zwischen Grundhelm und detaillierter Helmprobe ergibt rund 19,71 gepackte Byte je zusätzlichem Dreieck und Passform. Dazu kommen sechs Bildpaare für Relief und Maske mit je 512 × 512 Pixeln zu 0,347 MB pro Paar sowie eine kleine Maske je Satz. Die drei Rüstungen und die fünf individuellen Zusammenstellungen sind Rechenannahmen. Gebaut wurde nur die lokale Ovid-Probe.

| Alternative bei sonst gleicher Aufteilung | Gesamt in MB |
| --- | ---: |
| Vierte Rüstung mit je 120.000 Dreiecken | 80,61 |
| Ovid mit 2048 und drei Rüstungen | 81,24 |
| Ovid mit 2048 und zwei Rüstungen | 72,57 |
| Zwei Rüstungen mit je 196.052 Dreiecken pro Passform | 69,27 |
| Fünf zusätzliche eigene Kopfmodelle und drei Rüstungen | 79,53 |
| Fünf zusätzliche eigene Kopfmodelle und zwei Rüstungen | 70,86 |
| Zehn Waffen einschließlich der beiden weiteren Entwürfe | 76,14 |

Wenn fünf eigene Kopfmodelle nötig sind, würde ich zwei Rüstungssätze einplanen. Bei drei blieben nur 0,47 MB übrig. Ganz ohne gemeinsame Teile würden bereits Ovid und fünf weitere Figuren im bisherigen 2048er Umfang etwa 128 MB beanspruchen, bevor Spare oder Waffen hinzukommen.

**Werkzeuge und Quellen.** OpenAI Codex (gpt-6.3-astra), Python, NumPy und Blender 5.2.1 / Cycles für die lokale Detailprobe, den Rückimport, die Vergleiche und die Größenrechnung. FFmpeg und cwebp für die Bildtafeln. Wiederverwendet wurden das eigene Jacquardmuster, die Werkstatt sowie das [bereits ausgewiesene CC0-Leder und Studiolicht](ki-und-assets.md). Keine neuen fremden Assets oder Bildanfragen.

## Ursprüngliches Testpaket aus `259c523`

Die folgenden Angaben und der Befehl zum Neubau betreffen die veröffentlichten Standmodelldaten vor der lokalen Detailprobe. Die damalige Hochrechnung zählt vollständige Einzelmodelle ohne gemeinsame Rüstungsteile.

### Vergleich

Links steht die Vorlage mit 4.988.808 Dreiecken, in der Mitte der Rückimport mit 4096 und rechts mit 2048 Pixeln. Alle Ansichten sind 1800 × 1800 Pixel je Spalte. Dieselbe Werkstatt, Beleuchtung, Belichtung, Kamera und Schärfeebene je Reihe. Die beiden rechten Bilder zeigen ausschließlich die neu eingelesene FBX mit der jeweiligen Materialzuordnung. Die Werkstatt kommt separat hinzu. Alle Bilder stammen aus Blender 5.2.1 / Cycles. Unreal 5.9 wurde noch nicht getestet.

- [Oberkörper aus 2 m](bilder/ovid-still-strip-body.webp)
- [Hand und Manschette aus 50 cm](bilder/ovid-still-strip-hand.webp)
- [Schulter und Brust aus 50 cm](bilder/ovid-still-strip-shoulder.webp)

Die Schließe, die Stola und die Kordeln behalten ihren Umriss. Einzelne Stiche, das Webmuster und die Hautstruktur verlieren in der Nahaufnahme schon bei 4096 Zeichnung. Bei 2048 verlaufen die Stiche an der Manschette stärker ineinander. Die Schulterkordeln und ihre sichtbaren Kanten bestehen aus sieben zusätzlichen Strängen mit 8.000 Dreiecken. Die feineren Wicklungen und Stiche sind aus den ursprünglichen Fadenverläufen in Farbe, Normalen und Materialwerte übertragen. Die feinsten Webfäden wurden vor der Übertragung gemittelt, weil sie sonst breite Wellenmuster erzeugen. Die Finger verwenden die Oberflächennormalen der hochaufgelösten Hand und einen Rauheitsausgleich gegen übermäßigen Glanz.

**Später am Original prüfen.** Die Falten am Bauch sind noch zu regelmäßig und sollten stärker zum Gürtel ziehen. Linke Hand und Teile der linken Schulter sind noch alt. Der Kopf bleibt ein Platzhalter. Keine neue Modellserie oder Animation aus dieser Probe.

### Einbau und Kontrolle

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

### Platzbedarf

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

### Neubau

[Erzeugung und Prüfung](../../art-source/soldiers/ovid/StillTest/make.sh) laufen nacheinander. Das Ziel muss leer sein. Die Importdateien landen dort in `Ovid`, die Bilder daneben.

```sh
bash art-source/soldiers/ovid/StillTest/make.sh /tmp/ovid-standtest
```
