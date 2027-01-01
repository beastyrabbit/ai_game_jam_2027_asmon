# Post Relief · Die erste Hofecke

![Treppe, Galerie, Maschine und Durchgang](pruefbilder/hoch-hof.webp)

Blender-Ansicht vom 1. Januar. Die [Vorlage](../concept-art-welt/03-innenhof.webp) bestimmt Silhouette, Farben und Licht. Die 36 sichtbaren Stufen liegen auf neun glatten Rampenteilen. Zwölf Keramikstützen fächern sich unter der Galerie auf. Der Kern hängt über der Mitte, mit zwei offenen Ringen aus je 14 Bögen. Die erste Kameraprobe hatte noch geschlossene Ringe. Die Öffnungen folgen dem Grundriss und der Teileliste.

Der Raumplan hat Vorrang. Die Spitze bleibt auf 4,6 m, die Galerie auf 6 m. Vom Kamerapunkt aus erscheint die Spitze höher als im Bild. Die Galerie bleibt begehbar, auch rechts. Der helle Durchgang rechts führt in der Testansicht zum Gang. Die Kamera blickt vom Südrand in den Hof. Die Öffnung ins Freie, Lichtflächen, Staub und die schmalen Hilfsbögen im Hintergrund gehören zur Lichtprobe. Die durchbrochene Dachschale besteht aus 20 schmalen Segmenten statt zehn breiten. Kampfdeckung, Schutt, Harz, Pflanzen und Einrichtung folgen gesondert. Die Architekturprobe ersetzt die grauen Räume noch nicht.

## Dateien

- [Blender-Szene](../../art-source/world/hochkultur.blend) mit Kamera und Licht. Neu erzeugen mit `art-source/world/run.sh build_kit.py`. Bild mit `art-source/world/run.sh preview_kit.py /gewünschte/Ausgabe.png 1440 32`.
- [Bauteile](../../art-source/export/world/hochkultur/). Pro Form ein FBX, drei Detailstufen in einer LodGroup und einfache konvexe Kollisionskörper. Sehr kleine Teile behalten teils dieselbe Form. Maßstab 1, Zentimeter, Z oben. [hof.json](../../art-source/export/world/hochkultur/hof.json) setzt die Instanzen in Unreal-Koordinaten mit Drehwinkeln in Grad. Die Flächen liegen auf einem 4-m-Raster, Rundteile auf 15° bzw. 22,5°. Bei ihnen liegt der Drehpunkt in der Hofmitte. Die Treppe beginnt bei 187,5° in Blender.
- [material.json](../../art-source/export/world/hochkultur/material.json) enthält die linearen Farben, Metallanteile und Leuchtstärken. Die sechs selbst berechneten, kachelbaren PNGs als Daten ohne sRGB lesen. Rot moduliert die Grundfarbe (Faktor Rot / 0,64), Grün ist Rauheit und Blau die Höhe für feine Unebenheiten. Leuchtfarbe mit dem Leuchtwert multiplizieren. Vier Meter pro Wiederholung. Keramik und Stein je 1024², die übrigen 256². Blender berechnet die Maserung räumlich, die Spieltexturen nähern sie an.
- [Messwerte](messwerte-hochkultur.json). 18 FBX mit 1.609.320 Bytes, sechs Texturen mit 3.419.963 Bytes. 266 gesetzte Teile mit 139.742, 90.674 oder 38.688 Dreiecken je nach Entfernung. Das sind Quelldaten, keine Messung des gepackten Spiels.

## Prüfung

Alle FBX erneut gelesen und Maßstab, Höhenachse, Gruppierung, UVs und Namen der Kollisionskörper geprüft. Die 1,84 m große Prüffigur läuft gegen diese Kollisionsformen über die Galerie zur Treppe, hinunter und bis ans Westtor. Stichproben an beiden Eingängen und am Westtor prüfen einen freien Querschnitt von 4 × 4 m. Der erste Lauf fand eine Gewölberippe im oberen Eingang. Sie steht jetzt daneben. Die gespeicherte Blender-Szene wurde neu geöffnet. Unreal-Import, Materialzuordnung, Kamera im Spiel und Bildrate sind offen.
