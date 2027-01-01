# Drohnen · erste Auswahl

[Auswahltafel](auswahl.webp) · [Baupläne und Flugverkehr](../spieldetails/drohnen.md)

Die oberen Ansichten sind einzeln vergrößert. Die untere Reihe zeigt alle im selben Maßstab neben Spare mit Helm (192,1 cm). Jeweils die längere Seite zeigt zum Betrachter. Die Maße umfassen Schutzringe, Waffen und Last in der abgebildeten Stellung.

| Tafel | Plan | Name | Rotoren | Länge × Breite × Höhe in cm |
|---|---|---|---|---|
| 01 | D01 | Mote | 4 | 18,2 × 24,0 × 11,8 |
| 02 | D02 | Telltale | 3 | 76,0 × 74,6 × 17,9 |
| 03 | D14 | Gleaner | 4 | 74,0 × 108,0 × 57,0 |
| 04 | D07 | Sextant | 6 | 121,0 × 134,0 × 46,6 |
| 05 | D09 | Longhand | 4 | 240,0 × 105,5 × 28,4 |
| 06 | D12 | Watchbill | 8 | 176,0 × 156,3 × 57,4 |
| 07 | D25 | Broadside | 8 | 270,3 × 430,0 × 129,9 |
| 08 | D23 | Loom | 12 | 308,0 × 201,3 × 56,0 |
| 09 | D15 | Towline | 6 | 343,6 × 360,0 × 253,1 |
| 10 | D10 | Skim | Flügel | 233,7 × 320,0 × 51,1 |

## Stand der Formen

Die Tafel dient zur Wahl der Umrisse. Die Rotoren sind einzelne Objekte mit Ursprung an der jeweiligen Nabe. Geprüft sind die Anzahl, der Abstand der Schutzringe zueinander, der radiale Freiraum aller Rotorblätter zur Innenwand sowie die Maße. Feste Bauteile sind grob ineinandergesteckt. Die Endfassung braucht saubere Anschlüsse, Oberflächen mit Abnutzung, Bewegungs- und Kontaktprüfung, Detailstufen und FBX-Rückimport. Keine der Studien kommt so ins Spiel. Das Paketbudget ist noch offen.

## Erneut erzeugen

Vom Projektstamm aus mit Blender, Python, Pillow und den lokal verfügbaren DejaVu-Schriften. Der erste Lauf rendert zwei orthografische Ansichten je Modell und schreibt die Messwerte in den gewählten Arbeitsordner. Der optionale Zusatz `quick` am Ende des Blender-Aufrufs erzeugt kleine Prüfbilder. Die Tafel verwendet den normalen Lauf.

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/studies.py -- _bmad-output/drohnen/tmp
```

```sh
nice -n 15 python art-source/drones/board.py _bmad-output/drohnen/tmp _bmad-output/drohnen/auswahl.webp
```
