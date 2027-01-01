# Post Relief · Drei Besuche im selben Hof

| Überwucherte Ruine | Vorposten |
| --- | --- |
| ![Ruine](pruefbilder/hoch-ruine.webp) | ![Vorposten](pruefbilder/hoch-vorposten.webp) |
| **Sicherer Hof** | **Blick auf Karte und Küche** |
| ![Hof](pruefbilder/hoch-fertig.webp) | ![Quartier](pruefbilder/hoch-quartier.webp) |

Die drei Zustände verwenden dieselbe Architektur, Kamera und Tagesbeleuchtung. Das vierte Bild zeigt die Einrichtung von weiter innen. Beim Wechsel genau eine vollständige Liste unter [zustaende](../../art-source/export/world/zustaende/) anstelle von hof.json laden. Die Spielzeit der Maschine beibehalten und Spieler außerhalb der neuen Einrichtung platzieren.

## Ruine und Stellung

Die [Ruine](../../art-source/export/world/zustaende/ruine.json) verwendet die vier Baumstandorte aus den grauen Räumen. Drei Schutthaufen weichen der späteren Südroute. Zwischen den Segelstauden wachsen Moos und Kriecher. Ranken hängen über Galerie, Treppenwangen und beiden Ringen.

- Pflanzenstand jam/pflanzen 8f360c2 mit SM_Schirmbaum_1200, SM_Segelstaude_300 und SM_Segelstaude_540 als ganzen Modellen. SM_P_Moos, SM_P_Kriecher und SM_P_UferRanke kommen aus `art-source/export/plants/parts/`. Sie teilen sich T_Wetland.png mit den Bäumen.
- `scale` wirkt vor der Drehung in lokalen Achsen, sonst gilt [1, 1, 1]. Die 76 bewegten Pflanzenteile haben einen `parentIndex` ab null in `instances`. Vor dem Drehen mit erhaltener Weltposition, Ausrichtung und Größe am angegebenen Ringsegment befestigen. Die tiefste Ecke der umschließenden Kästen bleibt über eine volle Umdrehung mindestens 6,36 m über dem Boden.
- Im [Vorposten](../../art-source/export/world/zustaende/vorposten.json) nach [Bild 07](../concept-art-welt/07-zentrale-stellung.webp) liegen zwei Zugänge zwischen den Panzerplatten an der Nord- und Südseite. Energieblock und Kabel stehen innen. Der Geschützsockel bleibt frei. Die Kamera blickt etwas höher auf die Stellung als im Entwurf. Die Liste ist gegenüber der ersten Fassung unverändert.

## Sicherer Hof

| Küche mit Feldherd und Kessel | Lazarett mit zwei Liegen |
| --- | --- |
| ![Küche](pruefbilder/nah-kueche.webp) | ![Lazarett](pruefbilder/nah-lazarett.webp) |
| **Werkbank und Kran** | **Funk auf der Galerie** |
| ![Werkstatt](pruefbilder/nah-werkstatt.webp) | ![Funk](pruefbilder/nah-funk.webp) |
| **Schrein mit freier Platte** | **Unterstand** |
| ![Kerzen](pruefbilder/nah-schrein.webp) | ![Unterstand](pruefbilder/nah-station.webp) |

Im [fertigen Hof](../../art-source/export/world/zustaende/fertig.json) stehen der Kartentisch mit Reliefkarte, das angeschlossene Aggregat und die Bänke in der Mitte. An der Küche gibt es zwei gedeckte Tische. Fässer, Säcke, Schubkarren, Rollen, verschnürte Bündel und drei neue Behältergrößen verteilen sich auf die Arbeitsplätze und Lager. 21 Galeriefelder tragen Gerüste mit Wäsche oder Netzen. An 18 Abschnitten der Brüstung hängen Stoffe und Kabel.

Gegenüber [Bild 10](../concept-art-welt/10-dichter-hof.webp) bleiben mehr freie Flächen für die vier Wege und den Umgang. Der Kran steht zwischen Küche und Lager. Der Schrein im Südosten und der Funkstand sind in der Gesamtansicht kaum sichtbar. Das Zeichen am Schrein bleibt offen. Figuren, Waffen und angrenzende Räume fehlen in dieser Probe. Die Verteidigung steht außerhalb an Ost- und Südtor. Der östliche Sockel steht auf der Geschützplattform. `mountsCm` enthält die Aufnahmen in Weltzentimetern jeweils 122 cm über dem Sockelursprung.

### Plätze für Figuren

`workplaces` enthält sieben Standpunkte mit Blickrichtung `yaw` in Grad und den Zielen `standCm`, `leftHandCm` und `rightHandCm` in Unreal-Weltzentimetern. Die Hände sind Zielpunkte für die späteren Bewegungen. Die Prüfung umfasst Reichweite und Zugang. Der Griff am tatsächlichen Figurenmodell steht aus.

| Name | Tätigkeit |
| --- | --- |
| Kueche | Am Kessel schöpfen |
| Lazarett | An der Liege behandeln |
| Werkstatt | Unter dem Kran Teile prüfen |
| Mott | Neben der Werkbank segnen |
| Funk | Auf der Galerie die Geräte bedienen |
| Schrein | Kerzen auf dem Brett richten |
| Karte | Am Rand des Kartentischs stehen |

Nach [Berufe](../spieldetails/berufe.md) geht der erste Helm in N46 zu Tender Ovid. Mott kann spätere Stücke an der Werkbank segnen. Bodkins eigene Werkstatt bleibt im Nebenraum. Die Plätze lösen keine neuen Aufträge oder [Arbeitsszenen](../spieldetails/lebendige-welt.md) aus.

### Boden und Wege

`floorPaint` mischt über den roten Kanal von [Weg.png](../../art-source/export/world/quartier/Weg.png) die Grundfarbe des Hofbodens mit linearem Ocker [0.94, 0.468, 0.036]. Maske ohne sRGB lesen. In Hofkoordinaten in Zentimetern gilt `UV = (X / 3200 + 0.5, Y / 3200 + 0.5)`. Außerhalb des Quadrats keine Farbe auftragen. Nur Boden und Bruchboden verwenden. Der Anstrich leuchtet nicht. Das alte Bauteil SM_Lager_Spur kommt nicht mehr zum Einsatz.

Teile in `nonBlocking` ohne Spielkollision setzen. Die fünf Meter breiten Tore behalten ihre eigenen Türen und Sperren. Die vier Zuführungen bis vor die Türen und der Umgang wurden in 4 m Breite und Höhe abgetastet. Treppe, obere Galerie, der Weg zwischen den offenen Toren und alle sieben Arbeitsplätze wurden mit einer 1,84 m hohen Spielfigur mit 36 cm Radius geprüft. Die Handziele sind waagerecht weniger als 78 cm vom Standpunkt entfernt. In der Ruine bleiben alle elf Gegnerplätze einschließlich der Prüfung gegen die Baumwurzeln frei.

## Kosten und Nachbau

| Zustand | Platzierungen | Alle nah | Alle mittel | Alle fern |
| --- | ---: | ---: | ---: | ---: |
| Ruine | 1.097 | 2.800.166 | 511.984 | 173.180 |
| Vorposten | 332 | 675.980 | 240.144 | 78.292 |
| Sicherer Hof | 657 | 1.366.360 | 574.984 | 184.574 |

[Gemessene Dreiecke](messwerte-zustaende.json) einschließlich der Aufbauten vor den Toren. Die Ruine zählt für die Pflanzen die ersten drei Stufen. Der dichte Bewuchs macht sie zum teuersten Zustand bei voller Auflösung. Der fertige Hof verwendet nur noch 11 der ursprünglich 128 schweren Kisten. Gegenüber 3.150.140 Dreiecken sinkt die höchste Stufe um rund 57 Prozent.

Gleiche Teile zusammenfassen. Die Werte in `lodDistanceCm` geben die vorgeschlagenen Entfernungen zum Wechsel auf die nächste einfachere Stufe an. Für Kisten schon bei 3 und 7 m wechseln, für Planen bei 6 und 16 m. Die Ruine hat eigene Werte für den Bewuchs. Die 39 Feldlichter und fünf Arbeitslichter sind Vorgaben für die Lichtprobe. In Unreal die Leuchtflächen beibehalten und nur nahe Lampen mit Lichtwurf versehen.

- Die [sieben Lagerteile](../../art-source/export/world/lager/) belegen [964.356 Bytes](messwerte-lager.json). Die [17 weiteren Teile](../../art-source/export/world/quartier/) belegen [1.444.924 Bytes](messwerte-quartier.json) als FBX. Die Maske mit 1024 × 1024 Pixeln belegt 37.755 Bytes.
- [budget.py](../../art-source/world/budget.py) schätzt für alle sechs Weltbaukästen samt Räumer und ohne separates Pflanzenpaket 30,1 bis 59,1 MB. Die tatsächliche Paketgröße und 60 Bilder pro Sekunde sind in Unreal zu prüfen.
- [states.py](../../art-source/world/states.py) über run.sh mit den Argumenten `states.py export` für Lager und `states.py quartier` für [Ausrüstung](../../art-source/world/quarters.py) starten. [paint.py](../../art-source/world/paint.py) erzeugt die Maske mit Python, NumPy und Pillow.
- `states.py nah Ausgabe.png` zeigt den Unterstand. `states.py Ausgabeordner 1440 18 -` baut die Listen und Bilder im zusammengeführten Projekt. Alternativ anstelle des Minuszeichens den Ordner mit Pflanzen.blend und T_Wetland.png angeben. Einzelne Zustände können als weitere Argumente folgen. Bei 0 statt 18 bleiben die Bilder aus.
- [check_states.py](../../art-source/world/check_states.py) prüft mit Python die Listen gegen die Modelldaten. Bei getrennter Pflanzenbibliothek den Pfad zu deren `_bmad-output/pflanzen/models.json` mitgeben.
