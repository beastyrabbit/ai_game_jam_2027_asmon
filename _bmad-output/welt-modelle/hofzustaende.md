# Post Relief · Drei Besuche im selben Hof

| Unterstand im Detail | Überwucherte Ruine |
| --- | --- |
| ![Unterstand](pruefbilder/nah-station.webp) | ![Ruine](pruefbilder/hoch-ruine.webp) |
| **Vorposten** | **Sicherer Hof** |
| ![Vorposten](pruefbilder/hoch-vorposten.webp) | ![Lager](pruefbilder/hoch-fertig.webp) |

## Einbau

Genau eine vollständige Liste unter [zustaende](../../art-source/export/world/zustaende/) laden. Sie ersetzt die Plätze aus hof.json. Beim Wechsel die Spielzeit beibehalten, damit die Maschine weiterdreht. Gleiche Teile zusammenfassen. Die drei Bilder haben dieselbe Kamera und dasselbe Tageslicht. Figuren, Waffen und Sicht durch die angrenzenden Räume fehlen in der Probe.

- [Ruine](../../art-source/export/world/zustaende/ruine.json) mit Schutt, Harz, Faserpolstern und Pflanzenteilen aus jam/pflanzen, Stand 59df25d. SM_Schirmbaum_1200, SM_Segelstaude_300 und SM_Segelstaude_540 als vollständige Modelle verwenden. Die vier Baumstandorte folgen den grauen Räumen. Drei Schutthaufen weichen der späteren Südroute. Alle elf Gegnerplätze gegen die Kollisionen einschließlich der Baumwurzeln geprüft.
- [Vorposten](../../art-source/export/world/zustaende/vorposten.json) nach [Bild 07](../concept-art-welt/07-zentrale-stellung.webp). Zwei Zugänge zwischen den Panzerplatten an der Nord- und Südseite. Energieblock und Kabel liegen in der Stellung. Der Sockel bleibt für das separate Geschütz frei. Die Kamera blickt etwas höher auf die Stellung als im Entwurf.
- [Sicherer Hof](../../art-source/export/world/zustaende/fertig.json) nach [Bild 10](../concept-art-welt/10-dichter-hof.webp). Die Verteidigung ist an Ost- und Südtor verlegt. Der östliche Sockel steht auf der vorhandenen Geschützplattform. Beide stehen außerhalb des Kamerabilds. mountsCm enthält die Aufnahmen in Weltzentimetern, jeweils 122 cm über dem Sockelursprung. Der Tisch trägt eine Reliefkarte mit Markern. Energieblock daneben, Küche und Essplätze links, Tragen rechts, Werkbänke und Vorräte am Rand, Schrein im Südosten und Funk auf der Galerie. Das Zeichen am Schrein bleibt offen. Der breite Rundweg und die offenen Zugänge ergeben mehr freie Fläche als im Bild.

Die gelben Striche markieren den Umgang. Teile in nonBlocking ohne Spielkollision setzen. Die fünf Meter breiten Tore behalten ihre eigenen Türen und Sperren aus dem Spiel. Die vier Zuführungen bis vor die Türen und der Umgang wurden in 4 m Breite und Höhe abgetastet. Treppe, obere Galerie und Weg zwischen den beiden offenen Toren wurden mit der Spielerkapsel geprüft. Die Spieler müssen beim Wechsel außerhalb der neuen Einrichtung stehen.

## Kosten und Nachbau

| Zustand | Platzierungen | Alle nah | Alle mittel | Alle fern |
| --- | ---: | ---: | ---: | ---: |
| Ruine | 437 | 1.443.800 | 282.584 | 104.660 |
| Vorposten | 332 | 675.980 | 240.144 | 78.292 |
| Sicherer Hof | 533 | 3.150.140 | 1.179.580 | 242.870 |

Dreiecke einschließlich der Aufbauten vor den Toren. Die Ruine zählt für die Pflanzen die ersten drei Stufen. Die vierte Fernstufe ist zusätzlich verfügbar. Die [sieben neuen Teile](../../art-source/export/world/lager/) belegen [964.356 Bytes](messwerte-lager.json) in FBX und teilen sich die Fotokarten von Cult. Beim Einbau Kisten früh auf die grobe Stufe schalten. Die 35 Feldlichter sind Richtwerte der Lichtprobe. In Unreal die Leuchtflächen beibehalten und nur nahe Lampen mit Lichtwurf versehen. Bildrate und gepackte Größe sind dort zu messen.

[states.py](../../art-source/world/states.py) verwendet die vorhandenen Modellquellen. Mit run.sh und den Argumenten `states.py export` entstehen die sieben Teile. `states.py nah Ausgabe.png` zeigt den Unterstand. `states.py Ausgabeordner 1440 20 -` baut die drei Listen und Bilder im zusammengeführten Projekt. Alternativ anstelle des Minuszeichens den Ordner mit Pflanzen.blend und T_Wetland.png angeben. Einzelne Zustände können als weitere Argumente folgen. Bei 0 statt 20 bleiben die Bilder aus. Keine Kopie der Pflanzendateien oder der drei ganzen Szenen erforderlich.
