# Die Kronen im Baumgarten

[Zehn Familien](bilder/Baumkronen.webp) · [Fünf Ansichten von unten](bilder/Blattwerk.webp) · [Baumgarten in Blender](../../art-source/plants/Baumgarten.blend)

Die Übersicht folgt der Tabelle von links nach rechts. Die zweite Reihe beginnt mit der Stelzknolle. Die Nahaufnahmen zeigen Schirmbaum, Wickelbaum, Schleierbaum, Windtreppe und Segelbaum. Jede Ansicht hat einen eigenen Bildmaßstab.

Beim Schirmbaum teilen sich die honigfarbenen Fächer nach dem Ansatz der Harzfäden. Der Stufenstamm trägt kleinere Fächer mit weniger Rippen. Die breiten Blätter am Wickelbaum und an der Stelzknolle haben gefaltete Ränder und zwei unterschiedlich tiefe Bögen. Beim Schleierbaum und an der Zwillingskrone drehen sich die langen Blattbänder um ihre eigene Achse. Die grünen Büschel an Hohlstamm, Netzbogen und Windtreppe wachsen auf gegabelten Zweigen. Die karminroten Segel rollen sich an der Spitze ein.

## Umfang

Die 16 [FBX](../../art-source/export/plants/living/) benötigen zusammen 1.757.344 Byte. Mehrere Familien verwenden dieselben Teile. Die Größen in der Tabelle enthalten jede benötigte FBX pro Familie einmal. Die vier letzten Spalten nennen jeweils die höchste Dreieckszahl der neuen Kronenteile an einem einzelnen Baum dieser Familie. Stamm, tragende Äste, Wurzeln, Harztropfen und [Aufsitzer](aufsitzer.md) kommen hinzu.

| Familie | Bäume | Byte | LOD 0 | LOD 1 | LOD 2 | LOD 3 |
|---|---:|---:|---:|---:|---:|---:|
| Schirmbaum | 10 | 421.448 | 83.360 | 24.800 | 10.480 | 2.160 |
| Hohlstamm | 12 | 349.256 | 42.560 | 21.280 | 7.448 | 2.128 |
| Wickelbaum | 5 | 121.496 | 35.802 | 5.538 | 2.028 | 468 |
| Zwillingskrone | 6 | 657.384 | 39.844 | 8.708 | 2.352 | 644 |
| Schleierbaum | 13 | 308.128 | 99.864 | 16.944 | 5.004 | 1.242 |
| Stelzknolle | 5 | 121.496 | 93.636 | 14.484 | 5.304 | 1.224 |
| Stufenstamm | 5 | 331.440 | 89.124 | 20.916 | 6.804 | 2.520 |
| Windtreppe | 9 | 582.136 | 67.120 | 26.960 | 8.920 | 2.660 |
| Netzbogen | 9 | 349.256 | 53.760 | 26.880 | 9.408 | 2.688 |
| Segelbaum | 6 | 520.472 | 28.992 | 2.912 | 976 | 240 |

## Einbau

1. In der Teileliste aus plants.json oder variants.json.gz die Einträge anhand von [Baeume.json](../../art-source/export/plants/living/Baeume.json) ersetzen. Unter `crowns` steht für jeden Baumnamen ein Wörterbuch aus nullbasiertem Index in der ursprünglichen Liste und neuem Mesh. Die Indizes gelten vor dem Entfernen der alten Pilze. Position, Drehung und Maßstab bleiben gleich. Die 2.712 Teile ersetzen das bisherige Laub. Die alten zusammengefassten FBX enthalten noch die frühere Krone.
2. [T_Krone](../../art-source/export/plants/detail/T_Krone.png) als sRGB auf TexCoord 0 verwenden. Das Material ist beidseitig und deckend. Rot der linearen Punktfarben steuert Wind, Grün kennzeichnet Blattgewebe. Auf den Holzflächen die Bildfarbe übernehmen. Auf grünen Blättern dieselbe Farbe verwenden. Für Faecher und Stufenfaecher den linearen Grünkanal des Bildes mit dem Vektor Honig aus `leafTint` multiplizieren, für Segel mit Karmin. Rauheit 0,63. In Blender steuert der Grünkanal des Bildes zusätzlich das Relief. Die Blattflächen mischen 34 Prozent Durchlicht bei. Keine Kollision an den Kronenteilen.
3. Die Stufen gemeinsam je Baum wechseln. Die separate Uferstudie, die Nahmodelle und der [Waldtest](einbau.md) bleiben unverändert. Sichtweiten, Wind und Übergänge im Spiel sind noch zu prüfen.

## Prüfen

Im [Quellordner](../../art-source/plants/) plants.py in Blender 5.3.1 mit `canopies` und danach mit `grove` starten. check.py mit `canopies` liest die vier Stufen je FBX und vergleicht sie mit den [Exportdaten](baumkronen.json). [inspect_canopies.py](../../art-source/plants/living/inspect_canopies.py) öffnet den Baumgarten, vergleicht die Teile mit der Liste und prüft die Harzansätze am Schirmbaum. Als erstes Argument nach dem doppelten Bindestrich einen vorhandenen Bildordner angeben. Anschließend [canopy_panels.py](../../art-source/plants/living/canopy_panels.py) mit demselben Ordner ausführen.
