# Pflanzen für Down Comes Heaven

Blender 5.3.1 erzeugt die Modelle aus [Arten](../../art-source/plants/species.json). Alle Höhen gelten ab Boden. Die Füße greifen etwas in den Boden. Gemeinsamer Nullpunkt in der Mitte unter dem Stamm. Der [Messbericht](models.json) enthält Bytes je FBX und Dreiecke ohne Kollision. Bei Einzelteilen bezeichnet height_cm den höchsten Punkt relativ zum Ansatz. Die [Artenmessung](species.json) zählt Teile und Dreiecke nach Stufe.

## Test für die Technik

Aus [plants](../../art-source/export/plants/) nur die genannten Dateien verwenden. Variante A ist SM_Schirmbaum_1800.fbx mit vier Stufen. Variante B ist der Eintrag SM_Schirmbaum_1800 in plants.json mit 28 Platzierungen von vier FBX aus parts (Stelze, Wulst, Faecher, Harz). Stufen 0 bis 2 gemeinsam wechseln. Ab Stufe 3 die ganze Liste durch far/SM_F_Schirmbaum.fbx ersetzen, einheitlich auf 18 skalieren. Beide Wege nutzen T_Wetland.png. Für denselben Blick 30 Exemplare je Weg getrennt messen. Anzahl der Zeichenaufrufe, Bildzeit, Ladezeit und Größe im gepackten Spiel vergleichen. Unreal und die Zielhardware stehen für den Test auf dem Windows-PC der Technik bereit, sobald die Engine gebaut ist.

Wie bei den grauen Räumen gilt Unreal in cm, Z oben, cm als Position XYZ, yaw, pitch und roll in Grad als FRotator, scale lokal XYZ vor der Drehung. Import mit Maßstab 1, LOD-Gruppen und Punktfarben übernehmen, keine automatischen Kollisionen. UCX gehört jeweils zum LOD0. Die dünnen Stelzen der Stauden bleiben frei. Die dicken Wurzeln tragen je drei konvexe Körper. Keine Kollision an Blättern oder Früchten. Die Fernform ist 100 cm hoch und erhält den Faktor height_cm / 100. Beim Tausch nur die sichtbare Form wechseln, die Kollision erhalten.

Ein Material M_Wetland, beidseitiges Laub, deckend, ein gemeinsames Farbbild 1024 × 1024 in sRGB. Alpha enthält Relief für die Adern, keine Deckkraft. Punktfarben linear übernehmen. Rot ist die Windstärke von 0 am Stamm bis 1 an den Spitzen. Kapsel und Faden nutzen gemeinsam 0,48 als Näherung für ihre Ansatzpunkte. Grün markiert die Blattfläche für durchfallendes Licht (32 %), Blau die Leuchtfarbe der Kapsel (Faktor 0,85), Alpha ist am Faden 0 am Ansatz und 1 am unteren Ende sowie auf der Kapsel. Auf allen übrigen Teilen bleibt Alpha 1. Das Knotennetz in der Blender-Datei dient als Vorlage, das Unreal-Material wird einmal zentral benötigt. Das FBX enthält den Materialplatz. Die Bildrate von 60 und das Ziel von 20 MB sind erst im gepackten Spiel prüfbar.

## Erzeugen

Vom Projektstamm aus mit niedriger Priorität und maximal sechs verfügbaren CPU-Kernen ausführen. Die gemeinsame Sperre gilt für alle Renderläufe auf diesem Rechner.

```sh
nice -n 15 python art-source/plants/atlas.py
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- render
```

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/check.py
```

Die Kontrolle lädt die gespeicherte Blender-Datei, liest alle FBX erneut ein und vergleicht jeden Punkt der drei nahen Stufen der fertigen Modelle mit den aus JSON zusammengesetzten Teilen. Toleranz 0,002 cm. Die Kontrolle ersetzt den Importtest in Unreal nicht.

## Stand der 25 Familien

[Übersicht im Abendlicht](bilder/Arten.webp) · [Messwerte](messwerte.md). Nummern wie auf dem [Artenblatt](../concept-art-welt/3d/arten/README.md). Je Bild ist die Figur 1,80 m hoch. Die Ausschnitte unterscheiden sich im Maßstab. 21 bis 25 werden nach größter Ausdehnung bemessen. In plants.json steht auch dort die wirkliche Höhe ab Boden für die Fernform.

- 01 und 11 haben je drei Formen. Die Fächer sind gerippt, mit eingerissenen Rändern, unterschiedlich langen Fäden und leuchtendem Harz. Die auslaufenden Wurzeln und Äste unter dem Schirm sind schlichter als in der Zeichnung. Schmale Segel erscheinen aus manchen Blickwinkeln fast nur als Linie.
- 02 bis 10 und 12 bis 25 sind erste räumliche Entwürfe. Die Doppelkrone trägt offene Körbe, der Schleier hängt von mehreren Armen und die Windtreppe wächst einseitig. Der Hohlstamm wirkt noch wie ein Tor, beim Lochstein und den Moospolstern fehlen feinere Brüche und Fasern. Über die Optik entscheidet der User.
- Die Blattgewichte sind vorbereitet. Wind, Pendeln, Berührung und schwebende Hüllen laufen noch nicht im Spiel. Die Fäden brauchen bei der Bewegung einen gemeinsamen Ansatz mit der jeweiligen Rippe. Die Punktfarbe Alpha ermöglicht einen zunehmenden Ausschlag nach unten.
- Für den Größenvergleich auf 01 und 11 ersetzt die Figur die Spielfigur. Sie ist kein Spielasset. Die Berge, das Wasser und das Licht sind eigens für die Bildprobe gebaut. Die Probe prüft weder Spielbeleuchtung noch Leistung.

Die Bildläufe lesen nur die gespeicherte Blender-Datei. Jeweils im Projektstamm ausführen. Für die Familien 02 bis 10 und 12 bis 25 entfällt das letzte Wort nach evening.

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
nice -n 15 python art-source/plants/report.py
```

Die [Sumpfprobe](bilder/Sumpf.webp) setzt 30 Bäume und 50 Stauden, dazu Bodenpflanzen und Steine. Im Vergleich zum gemalten Sumpf fehlen dem Vordergrund feine Verästelungen, Schichten von Bodendeckern und die dichte Maserung auf der Rinde. Der zweite Durchgang trennt die Baumreihen mit Dunst. Das Gelände ist eine Testkulisse.
