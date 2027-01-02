# Größe der Gegner in drei Fällen · 2. Januar 2027

**Kein Fall erreicht das Ziel von 100 MB.** Mit den neuen Köpfen liegt Fall 3 bei 157,02 MB. Der größte Posten sind die Karten der beiden Bosse mit 84,14 MB.

Quelldatenprobe, keine Messung in Unreal. Karten in BC1, BC3 und BC5 mit allen Verkleinerungen, Netze als kompakte Puffer, beides mit Deflate. Bewegungen sind noch gepackte FBX. [Messung](rechnung/gegner.py) · [Rechnung](rechnung/faelle.py) · [Rohwerte](rechnung/gegner.json)

| MB | Karten | Netze und Bewegungen | Summe | Summe mit drei neuen Köpfen |
| --- | ---: | ---: | ---: | ---: |
| Bisherige Rechnung, Netze als FBX | 155,70 | 43,98 | 199,68 | nicht gerechnet |
| 1. Wie jetzt, kompakte Netze | 155,70 | 27,48 | 183,18 | 212,03 |
| 2. Varianten ohne eigene Karten, Detailkarten geteilt | 143,95 | 27,48 | 171,43 | 200,29 |
| 3. Wie 2, Körper normaler Gegner in 1024, Köpfe und Bosse voll | 100,68 | 27,48 | 128,16 | **157,02** |

## Annahmen

- **Neue Köpfe.** Kopf 06 hat einen eigenen Kartensatz in 2048. Er fehlte in der alten Rechnung. Angesetzt sind drei Köpfe zu je 8,46 MB Karten und 1,04 MB Netz für Läufer, Spucker und das Krötenvolk. Hirte und Schütze teilen sich einen. Der alte Kopf ist nicht abgezogen, der Wert liegt deshalb eher zu hoch. Die Spalte ohne Köpfe ist für Fall 3 keine gültige Lösung, weil dort auch der Kopf auf 1024 sinken würde.
- **Fall 2.** Der Schütze trägt die Rüstungskarten des Hirten mit anderen Masken. Ätzspucker und Läufervarianten ändern nur Farbe und Abnutzung. Der Spucker behält eigene Karten, weil seine Form anders ist. Alle teilen sich einen Satz Detailkarten.
- **Fall 3.** Panzer und Körper von Läufer, Spucker und Hirte in 1024, die Brut in 512. Bosse bleiben bei einem Satz in 4096 und einem in 2048.
- Boss- und Körperkarten sind stellvertretend mit den Karten des Läufers gemessen. Die 4,16 MB für Zusatzformen stammen ungepackt aus der alten Rechnung.

## Der Hebel liegt bei den Bossen

Je Boss ein Satz in 2048 statt 4096 für die Schalen würde 49,61 MB sparen. Fall 3 läge dann bei 107,41 MB. Die Vorgabe lautet, Bosse voll zu lassen, deshalb ist das nur ein Hinweis. Eine Zwischenlösung ist 4096 nur für Kopf und Maul des Bosses und 2048 mit geteilten Detailkarten für den Rest. Entscheiden lässt sich das am Bildvergleich und nach der Packmessung.

Das Bildpaar am Läufer, Fall 1 gegen Fall 3 aus 50 cm und 2 m, folgt nach bestandener Kopfform.
