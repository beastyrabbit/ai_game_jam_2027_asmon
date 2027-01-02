# Vom Absturz aufs Dach

Die größten Brüche gegenüber [Nest 3](nest.md) lagen am Abzweig in Raum 3 und im Aufzug. Beide Stellen sind überarbeitet. Bei den übrigen drei Befunden bleibt die Szene unverändert.

## Die fünf schwächsten Stellen vor der Überarbeitung

### 1 · Abzweig zum Aufgang

Die glatten Wandtafeln lassen den Abzweig austauschbar wirken und die im [Raumplan](../spieldetails/raeume.md) vorgesehenen Ranken fehlen.

![Blick aus Raum 3 zur Rampe](pruefbilder/hoch-gang-before-fork.webp)

### 2 · Aufzug

Die weißen Streifen erinnern an Klaviertasten und zwischen Schalter und Wand bleibt ein Spalt.

![Tür und Taster in der Kabine](pruefbilder/hoch-gang-before-cabin.webp)

### 3 · Raum mit Licht, spätere Werkstatt

Der makellose Sockel und die sauberen Wände widersprechen dem Verfall rund um die einzige noch brennende Lampe.

![Die absichtlich kabellose Lampe in Raum 2](pruefbilder/hoch-gang-before-lamp.webp)

### 4 · Rampe zum Dach

Die langen Reihen gleicher heller Felder lassen den Anstieg bis zur Kuppe leer wirken.

![Dachrampe in der Teilansicht ohne vollständige Landschaft](pruefbilder/hoch-gang-before-climb.webp)

### 5 · Esstisch im Quartier

An der vorderen Tischkante verschwinden die Umrisse der Becher und des Bestecks im Schatten.

![Blick auf die Gedecke](pruefbilder/hoch-gang-before-gedeck.webp)

## Die beiden Änderungen

### Raum 3 mit Aufgang und Durchgang

Helle Kalkfelder sitzen zwischen geschwungenen dunklen Streben. Aus drei feuchten Fugen wachsen verzweigte Ranken. Rostspuren laufen von den Fugen abwärts. Die Schieferplatten am Boden haben matte, abgenutzte Kanten. Die Rampe behält ihre Neigung. Schrank, Durchbrüche und die glatte Wand mit ORISUNE bleiben frei.

![Abzweig nach der Überarbeitung, 1,65 m Augenhöhe](pruefbilder/hoch-gang-after-fork.webp)

### Aufzug mit gefasstem Schalter

Die Tür trägt geschwungene Kalkrippen und schmale Messinglinien auf dunkler Keramik. Ihre Mitte umfasst den bisherigen Lichtschlitz. Das Gehäuse hinter dem Taster reicht bis in die Wand. Die vordere Druckfläche und die Lichtquelle sitzen am alten Ort. Die beiden beweglichen Türen und die feste Sperre unten nutzen dasselbe Modell wie bisher mit neuer Oberfläche und Form.

![Aufzug nach der Überarbeitung, 1,64 m Augenhöhe](pruefbilder/hoch-gang-after-cabin.webp)

## Kontrolle

[25 Blickpunkte](../../art-source/world/reference/walk.py) in Blender 5.3.1 von der Landung über Zufahrt, Hof, Licht, Gang, Porter, Quartiere, Bruch, Schleuse, Schacht, Wandbild und Kabine bis zum Dach. Dazu die vorhandenen Ansichten von Hofzuständen, Brutmutter und Schluss. Die sieben Bilder hier haben 1440 × 810 Pixel und 14 Abtastungen je Pixel. Die Vergleichspaare nutzen gleiche Kamera, Belichtung und Lichtdaten. Der Ausgangsstand war `25a721f6`. Es sind Teilansichten ohne vollständige Landschaft und laufende Kämpfe. Der leere Hintergrund der Dachprobe ist deshalb kein Urteil über den Horizont im Spiel.

| Rohdaten | Vorher | Jetzt |
| --- | ---: | ---: |
| [Welt gesamt](messwerte-einbau.json) | 133.513.632 B | 136.127.598 B |
| [Passage](messwerte-passage.json) | 3.119.589 B | 5.733.555 B |
| Modelle der Passage | 2.217.180 B | 3.466.664 B |
| Bilder für Oberflächen | 747.249 B | 2.110.784 B |
| Szenen- und Materialdaten | 155.160 B | 156.107 B |
| Dreiecke nah / mittel / fern, jedes Modell einmal | 53.784 / 24.436 / 5.088 | 86.564 / 38.976 / 8.184 |

Zuwachs 2.613.966 B. Von den erlaubten 3.000.000 B bleiben 386.034 B. Die sieben Prüfbilder mit 746.278 B liegen außerhalb des Spielexports. Die Paketgröße und 60 Bilder pro Sekunde sind erst in Unreal prüfbar.

- [Oberflächen](../../art-source/world/reference/patina.py) zweimal erzeugt und bytegleich verglichen. Farbe und Steuerung für Kalk und Schiefer je 512 × 512 Pixel, Feuchtigkeit 256 × 256 mit der Steuerung des Kalks. Rot steuert Höhe und Grün Rauheit. Blau bleibt für Metall reserviert. [Importformat](../../art-source/export/world/passage/material.json) unverändert.
- [Formen](../../art-source/world/reference/vault.py) und [Platzierung](../../art-source/world/reference/passage.py) in drei Detailstufen geprüft. Nur bei 154 Einträgen wechselt der Modellname. 53 Wangen, acht Schäfte, 38 Kronen und drei Ranken ersetzen Dunkel. 52 Laufsteine ersetzen Feld. Nach Rückübersetzung der Namen ist die gesamte [Szene](../../art-source/export/world/passage/szene.json) mit 612 Plätzen und 63 Lichtquellen identisch. Blatt und Taster behalten ihre Namen.
- Alle 15 weiteren bisherigen Modelle einschließlich der vier Kollisionskörper von Schrank und Nische sind bytegleich. Keine neuen Räume oder Kollisionen. [Spielprüfung](../../art-source/world/check_core.py) für Fahrweg, Knopf, Schrank, Durchbrüche und Schaltzustände bestanden. Die Wegprüfungen für Landung, Hof, Abstieg, Schleuse und Schacht bestanden ebenfalls.
- 1.744 Lichtpositionen an 47 Modelltypen am zurückgelesenen Export geprüft. Der Importtest ohne Unreal erfasste 160 Modelle, 42 Materialien und 18 Texturen ohne Abweichung. Er prüft die Eingaben. Die Beleuchtung, das Umschalten der Tür und das Material unter Spielkompression bleiben im gemeinsamen Bau zu prüfen.
