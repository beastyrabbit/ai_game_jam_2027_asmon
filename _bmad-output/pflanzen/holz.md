# Stämme und Wurzeln

Die [neuen Holzformen](../../art-source/plants/timber/wood.py) folgen den ursprünglichen Biegungen. Schirmbäume tragen unregelmäßige Rindenwülste. Die Stützwurzeln teilen sich vor dem Boden in kleinere Seitenwurzeln auf. Die Bilder zeigen jeweils einen Baum der Familie und seinen Fuß. Das Gelände ist eine ebene Fläche zum Prüfen des Bodenkontakts.

Für jede Variante die Liste aus der Tabelle öffnen. Unter `trees` den Modellnamen auswählen. Die Reihenfolge in `meshes` entspricht exakt der ursprünglichen Teileliste in plants.json beziehungsweise variants.json.gz. Position, Drehung und Maßstab übernehmen. Für jede Entfernung die passende Stufe aus `lod` wählen. Der Wert −1 blendet die Harztropfen aus. Bei einem Baum mit vielen Teilen kann die erste Stufe bereits einzelne vereinfachte Teile verwenden.

Die [Holzdateien](../../art-source/export/plants/timber/Holz.json) haben starre Punktfarben und eigene Kollisionshüllen an Stämmen und dicken Wurzeln. Dünne Äste und die [Kronen](baumkronen.md) bleiben ohne Kollision. Die Rinde wie im [Baumgarten](aufsitzer.md) auf den Holzbereich von TexCoord 0 legen. Die Materialinstanz pro Familie zuweisen. Die FBX enthalten die Form und die Koordinaten. Die Shader werden im Editor eingerichtet.

Für die Erzeugung in Blender 5.3.1 plants.py mit `timber study`, vorhandenem Bildordner und Familiennummer starten. Mit check.py und `timber` die Holzdateien prüfen. cards.py erhält denselben Bildordner und den Familiennamen. Bei einem erneuten Export vorhandener Module den Bauteilnamen vor der Nummer ergänzen. Gemeinsame Änderungen erfordern den Neuaufbau aller betroffenen Listen.

Die vier rechten Spalten geben je Stufe die größte Dreieckszahl eines ganzen Baums aus Stamm, Ästen, Wurzeln, Harztropfen und Krone an. Die separat zuschaltbaren Aufsitzer sind ausgenommen. Byte zählt jede verwendete FBX je Familie einmal. Die Familien teilen sich viele Dateien. Die Werte vor dem Import erlauben keine Aussage über die Größe im Spiel oder die Bildrate.

| Ansicht | Einbau | Bäume | Byte | Nah | Mittel | Weit | Letzte Geometrie |
|---|---|---:|---:|---:|---:|---:|---:|
| [Schirmbaum](bilder/Holz-Schirmbaum.webp) | [Liste](../../art-source/export/plants/timber/Schirmbaum.json) | 10 | 695928 | 77446 | 31232 | 6978 | 2322 |
| [Netzbogen](bilder/Holz-Netzbogen.webp) | [Liste](../../art-source/export/plants/timber/Netzbogen.json) | 9 | 615212 | 107208 | 33432 | 11448 | 4032 |
| [Windtreppe](bilder/Holz-Windtreppe.webp) | [Liste](../../art-source/export/plants/timber/Windtreppe.json) | 9 | 785724 | 88166 | 32092 | 10474 | 3132 |
| [Schleierbaum](bilder/Holz-Schleierbaum.webp) | [Liste](../../art-source/export/plants/timber/Schleierbaum.json) | 13 | 511716 | 106150 | 24796 | 7038 | 1848 |
