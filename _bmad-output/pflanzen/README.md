# Pflanzen für Down Comes Heaven

Blender 5.3.1 erzeugt die Modelle aus [Arten](../../art-source/plants/species.json). Alle Höhen gelten ab Boden. Die Füße greifen etwas in den Boden. Gemeinsamer Nullpunkt in der Mitte unter dem Stamm. Der [Messbericht](models.json) enthält Bytes je FBX und Dreiecke ohne Kollision. Bei Einzelteilen bezeichnet height_cm den höchsten Punkt relativ zum Ansatz. Die [Artenmessung](species.json) zählt Teile und Dreiecke nach Stufe.

## Detailprobe vom 1. Januar

| Familie | Zeichnung und Nahaufnahme | Kamera auf 1,63 m | Formen |
|---|---|---|---|
| 01 Goldener Schirmbaum | [Fächer und Harz](bilder/01-Vergleich.webp), [Rinde](bilder/01-Rinde.webp) | [18 m](bilder/01-Spiel.webp) | [12, 18, 26 m](bilder/01-Schirmbaum.webp) |
| 05 Schleierbaum | [Hängende Blätter](bilder/05-Vergleich.webp) | [16 m](bilder/05-Spiel.webp) | [Ufer, Steil, Gabel, Bruch](bilder/05-Schleierbaum.webp) |
| 11 Rote Segelstaude | [Rippen und Adern](bilder/11-Vergleich.webp) | [5,4 m](bilder/11-Spiel.webp) | [3, 5,4, 7 m](bilder/11-Segelstaude.webp) |

Der Schirmbaum hat jetzt verzweigte Rippen, unregelmäßige Rindenplatten, ausgefranste Ränder und Harz mit einer gerippten Hülle. Sein Stamm ist etwas schlanker als in der Malvorlage. Beim Schleierbaum tragen verschiedene Astverläufe den langen linken Vorhang, die hohe rechte Krone, zwei ungleiche Arme oder den Seitentrieb am Bruch. Die langen Blätter liegen im Gegenlicht teils dicht übereinander. Die Segelstaude hat geformte Seitenadern und dünne Blattkanten. Die kleinere hintere Spitze ist aus manchen Winkeln verdeckt. Für diese drei Formen ist eine weitere Arbeit in Blender sinnvoll. Die malerischen Oberflächen und die kleinen Verzweigungen der Vorlage sind noch nicht vollständig erreicht.

Die Übersicht der anderen 22 Familien zeigt weiterhin die ersten Entwürfe. 02 mit weiteren Öffnungen und der Ausbau auf zusätzliche Arten warten auf die künstlerische Beurteilung dieser drei Familien.

## Test für die Technik

Aus [plants](../../art-source/export/plants/) nur die genannten Dateien verwenden. Variante A ist SM_Schirmbaum_1800.fbx mit vier Stufen. Variante B ist der Eintrag SM_Schirmbaum_1800 in plants.json mit 28 Platzierungen von vier FBX aus parts (Stelze, Wulst, Faecher, Harz). Stufen 0 bis 2 gemeinsam wechseln. Ab Stufe 3 die ganze Liste durch far/SM_F_Schirmbaum.fbx ersetzen, einheitlich auf 18 skalieren. Beide Wege nutzen T_Wetland.png. Für denselben Blick 30 Exemplare je Weg getrennt messen. Anzahl der Zeichenaufrufe, Bildzeit, Ladezeit und Größe im gepackten Spiel vergleichen. Unreal und die Zielhardware stehen für den Test auf dem Windows-PC der Technik bereit, sobald die Engine gebaut ist.

Wie bei den grauen Räumen gilt Unreal in cm, Z oben, cm als Position XYZ, yaw, pitch und roll in Grad als FRotator, scale lokal XYZ vor der Drehung. Import mit Maßstab 1, LOD-Gruppen und Punktfarben übernehmen, keine automatischen Kollisionen. UCX gehört jeweils zum LOD0. Die dünnen Stelzen der Stauden bleiben frei. Die dicken Wurzeln tragen je drei konvexe Körper. Keine Kollision an Blättern oder Früchten. Die Fernform ist 100 cm hoch und erhält den Faktor height_cm / 100. Beim Tausch nur die sichtbare Form wechseln, die Kollision erhalten.

Ein Material M_Wetland, beidseitiges Laub, deckend, ein gemeinsames Farbbild 2048 × 2048 in sRGB. Alpha enthält Relief für die Adern, keine Deckkraft. Punktfarben linear übernehmen. Rot ist die Windstärke von 0 am Stamm bis 1 an den Spitzen. Kapsel und Faden nutzen gemeinsam 0,48 am Aufhängepunkt. Grün markiert die Blattfläche für durchfallendes Licht (32 %), Blau die Leuchtfarbe der Kapsel (Faktor 1,38), Alpha ist am Faden 0 am Ansatz und 1 am unteren Ende sowie auf der Kapsel. Auf allen übrigen Teilen bleibt Alpha 0. Bei der Harzkapsel sinkt die Rauheit von 0,63 auf 0,17. Das Knotennetz in der Blender-Datei dient als Vorlage, das Unreal-Material wird einmal zentral benötigt. Das FBX enthält den Materialplatz. Die Bildrate von 60 und das Ziel von 20 MB sind erst im gepackten Spiel prüfbar.

### Bewegung und Kollision

In plants.json geben pivot_cm und cm bei Faecher, Harz, Schleier und Segel den Ansatz in lokalen Unreal-Zentimetern an. Bei jeder der 15 Kapseln gibt suspension_cm die Länge vom Ansatz bis zum Kapselkopf in Zentimetern an. anchor_weight enthält das Windgewicht am Fächer. Im Baukasten den Faden um diesen mitbewegten Ansatz schwenken. Die Kapsel am Fadenende mitnehmen. Beim Fertigmodell die Aufhängungen aus derselben Liste zuordnen. Eine Zuordnung über die Reihenfolge der Punkte nach dem Unreal-Import ist unsicher. Bei den Schleiern beschreibt pivot_cm den gemeinsamen Triebansatz je Bündel. Die Spitzen tragen volle Windgewichte, die Ansätze null. Kontakt, Rückschwingen, Windstille, Phasenversatz, abgelöste Hüllen und Sporen sind Aufgaben für die Laufzeit. Hinweise im [Bewegungsblatt](../concept-art-welt/3d/arten/bewegung.md).

Die Prüfung tastet für eine 1,80 m hohe Kapsel mit angenommenen 34 cm Radius gerade Wege durch den Wurzelbereich ab. Sie testet die 18 konvexen Kollisionskörper pro Baum in 3-Grad-Schritten mit bis zu 96 cm seitlichem Versatz. Beim 12-m-Baum wurde kein freier Weg gefunden. Beim 18-m-Baum waren 39 von 60 Richtungen frei, beim 26-m-Baum 59. Die Prüfung umfasst weder das Gelände noch die Bewegung eines Unreal-Charakters.

Die nahe Geometrie liegt für 05 in der Bauanleitung und in Blender. Je Wuchsform sind 97 bis 141 Platzierungen nötig. Für eine große Anzahl sichtbarer Schleierbäume die Teile je Art bündeln oder die wiederholten Teile als Instanzen zeichnen. Die gemeinsame Fernform folgt dem Uferbaum. Bei den drei abweichenden Kronen können sichtbare Sprünge auftreten. In Unreal Übergang, Bildzeit und benötigte Reichweite prüfen. Ein Nanite-Test steht aus.

## Erzeugen

Vom Projektstamm aus mit niedriger Priorität und maximal sechs verfügbaren CPU-Kernen ausführen. Die gemeinsame Sperre gilt für alle Renderläufe auf diesem Rechner.

```sh
nice -n 15 python art-source/plants/atlas.py
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py
```

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/check.py
```

Die Kontrolle lädt die gespeicherte Blender-Datei, liest alle FBX erneut ein und vergleicht jeden Punkt der drei nahen Stufen der fertigen Modelle mit den aus JSON zusammengesetzten Teilen. Für Bauanleitungen ohne Fertigmodell prüft sie die erste Stufe gegen das gespeicherte Blender-Modell. Toleranz 0,002 cm. Die größte Abweichung lag unter 0,00055 cm. Die Kontrolle ersetzt den Importtest in Unreal nicht.

## Stand der 25 Familien

[Übersicht im Abendlicht](bilder/Arten.webp) · [Messwerte](messwerte.md). Nummern wie auf dem [Artenblatt](../concept-art-welt/3d/arten/README.md). Je Bild ist die Figur 1,80 m hoch. Die Ausschnitte unterscheiden sich im Maßstab. 21 bis 25 werden nach größter Ausdehnung bemessen. In plants.json steht auch dort die wirkliche Höhe ab Boden für die Fernform.

- 01 und 11 haben je drei Formen. Die Fächer sind gerippt, mit eingerissenen Rändern, unterschiedlich langen Fäden und leuchtendem Harz. Schmale Segel erscheinen aus manchen Blickwinkeln fast nur als Linie.
- 02 bis 04, 06 bis 10 und 12 bis 25 sind erste räumliche Entwürfe. Die Doppelkrone trägt offene Körbe, der Schleier hängt von mehreren Armen und die Windtreppe wächst einseitig. Der Hohlstamm wirkt noch wie ein Tor, beim Lochstein und den Moospolstern fehlen feinere Brüche und Fasern. Über die Optik entscheidet der User.
- Die Blattgewichte sind vorbereitet. Wind, Pendeln, Berührung und schwebende Hüllen laufen noch nicht im Spiel. Die Fäden brauchen bei der Bewegung einen gemeinsamen Ansatz mit der jeweiligen Rippe. Die Punktfarbe Alpha ermöglicht einen zunehmenden Ausschlag nach unten.
- Für den Größenvergleich auf 01 und 11 ersetzt die Figur die Spielfigur. Sie ist kein Spielasset. Die Berge, das Wasser und das Licht sind eigens für die Bildprobe gebaut. Die Probe prüft weder Spielbeleuchtung noch Leistung.

Die Bildläufe lesen nur die gespeicherte Blender-Datei. Jeweils im Projektstamm ausführen. Für die Familien 02 bis 04, 06 bis 10 und 12 bis 25 entfällt das letzte Wort nach evening.

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- evening tree
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- evening sail
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- land
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- evening study
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- evening veil
```

```sh
nice -n 15 python art-source/plants/report.py
```

Die [Sumpfprobe](bilder/Sumpf.webp) setzt 30 Bäume und 50 Stauden, dazu Bodenpflanzen und Steine. Im Vergleich zum gemalten Sumpf fehlen dem Vordergrund feine Verästelungen, Schichten von Bodendeckern und die dichte Maserung auf der Rinde. Der zweite Durchgang trennt die Baumreihen mit Dunst. Die aktuelle Probe verwendet die neuen Nahstufen. Das Gelände ist eine Testkulisse.
