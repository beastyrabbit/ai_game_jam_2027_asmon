# Post Relief · Die erste Hofecke

![Treppe, Galerie, Maschine und Durchgang](pruefbilder/hoch-hof.webp)

[Bewegungsprobe in Blender, 12 Sekunden ohne Ton](pruefbilder/hoch-maschine.mp4). Die Kamera bleibt stehen, damit sich der Gegenlauf der Ringöffnungen und die langsame Drehung der Glasspitze erkennen lassen. Die [Vorlage](../concept-art-welt/03-innenhof.webp) bestimmt Silhouette, Farben und Licht. Die 36 sichtbaren Stufen liegen auf neun glatten Rampenteilen. Zwölf Keramikstützen fächern sich unter der Galerie auf. Risse, Rostspuren, gebrochene Bodenplatten, abgestürzte Schalen und Harzfäden zeigen die lange Fremdnutzung.

Der Raumplan hat Vorrang. Die Spitze bleibt auf 4,6 m, die Galerie auf 6 m. Vom Kamerapunkt aus erscheint die Spitze höher als im Bild. Die Galerie bleibt begehbar, auch rechts. Der helle Durchgang rechts führt in der Testansicht zum Gang. Die Kamera blickt vom Südrand in den Hof. Die Öffnung ins Freie, Lichtflächen und Staub gehören zur Lichtprobe. Die durchbrochene Dachschale besteht aus schmalen Segmenten. Über dem neuen Dachzugang bleibt sie offen. Pflanzen und Einrichtung folgen gesondert. Die Architekturprobe ersetzt die grauen Räume noch nicht.

## Dateien

- [Blender-Szene](../../art-source/world/hochkultur.blend) mit Kamera und Licht. Neu erzeugen mit `art-source/world/run.sh build_kit.py`. Bild mit `art-source/world/run.sh preview_kit.py /gewünschte/Ausgabe.png 1440 32`. Der Film verwendet `movie.py` mit einem eigenen Bildordner und den Werten 1280, 32, 288 für Breite, Abtastungen und Bildzahl. Die Filmkamera blickt etwas höher. 24 Bilder pro Sekunde, H.264, 1280 × 720.
- [Bauteile](../../art-source/export/world/hochkultur/). Pro Form ein FBX, drei Detailstufen in einer LodGroup und einfache konvexe Kollisionskörper. Sehr kleine Teile behalten teils dieselbe Form. Maßstab 1, Zentimeter, Z oben. Die Flächen liegen auf einem 4-m-Raster, Rundteile auf 15° bzw. 22,5°. Bei ihnen liegt der Drehpunkt in der Hofmitte. Die Treppe beginnt bei 187,5° in Blender.
- [material.json](../../art-source/export/world/hochkultur/material.json) enthält die linearen Farben, Metallanteile und Leuchtstärken. Die selbst berechneten, kachelbaren PNGs als Daten ohne sRGB lesen. Rot moduliert die Grundfarbe (Faktor Rot / 0,64), Grün ist Rauheit und Blau die Höhe für feine Unebenheiten. Leuchtfarbe mit dem Leuchtwert multiplizieren. Vier Meter pro Wiederholung. Keramik und Stein je 1024², die übrigen 256². Das Harz ist die erste kleine Nestoberfläche. Blender berechnet die Maserung und die Risse räumlich. Die Spieltexturen nähern die Maserung an.
- [Messwerte](messwerte-hochkultur.json). 24 FBX mit 2.178.336 Bytes, sieben Texturen mit 3.597.340 Bytes. 295 gesetzte Teile mit 203.430, 117.582 oder 60.780 Dreiecken je nach Entfernung. Das sind Quelldaten, keine Messung des gepackten Spiels.

## Licht und Bewegung

[hof.json](../../art-source/export/world/hochkultur/hof.json) enthält jetzt ein Objekt. Die bisherige Liste steht unter `instances`. Positionen sind in Unreal-Zentimetern, Winkel in Grad.

- Unter `lights` stehen die Lichtquellen mit Art, Position, Ziel, linearer Farbe, Leistung in Blender-Watt, Reichweite und Durchmesser. `daylight` ist die gerichtete Sonne. Drei Stützen tragen noch je eine aktive Fuge. Die anderen neun sind dunkel. Stufen und Geländer haben keine eigene Lichtquelle. Das Licht auf ihnen kommt von der nächsten Fuge, der Kuppel und den Toren. Für den Lichtwurf der Maschine dienen je Ring drei feste Flächenlichter und eines unter der Spitze. Die wandernden Fugen selbst leuchten im Material. Die Lichtwerte müssen in Unreal an die Belichtung angepasst werden.
- Unter `motion` stehen pro Modell Drehpunkt, lokale Achse, Umlaufzeit und vorzeichenbehaftete Grad pro Sekunde. Je 14 Segmente teilen dieselbe geneigte Achse und denselben Drehpunkt. Vom Startwinkel aus um die lokale Z-Achse drehen, Winkel gleich Spielzeit mal Grad pro Sekunde. Den Umlauf aus der gemeinsamen Spielzeit ableiten. Innen 90 Sekunden, außen 140 Sekunden gegenläufig. Der Kern dreht sich in 720 Sekunden einmal. Keine Höhenänderung.
- Der Schutt am Rand bleibt außerhalb der Hauptwege. Die Trümmergruppen sind austauschbar. Die H9-Tür liegt auf der Galerie bei 315°.

## Prüfung

Alle FBX erneut gelesen und Maßstab, Höhenachse, Gruppierung, UVs und Namen der Kollisionskörper geprüft. Die 1,84 m große Prüffigur läuft gegen diese Kollisionsformen über die Galerie zur Treppe, hinunter und bis ans Westtor. Stichproben an beiden Eingängen und am Westtor prüfen einen freien Querschnitt von 4 × 4 m. Die gespeicherte Blender-Szene wurde neu geöffnet. Alle 29 beweglichen Teile wurden bei 3, 6 und 12 Sekunden mit ihrer Sollstellung verglichen. Auch bei voller Umdrehung bleibt der Außenring innerhalb von 10 m Radius. Die Treppe beginnt bei 12 m, die Galerie bei 17 m. Die Kabine fährt unterhalb der Hofebene und abseits der Maschine. Unreal-Import, Materialzuordnung, Kamera im Spiel und Bildrate sind offen.
