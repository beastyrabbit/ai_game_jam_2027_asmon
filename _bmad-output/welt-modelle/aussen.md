# Post Relief von außen

[Bolzen](pruefbilder/nah-bolzen.webp) · [Alte Schrift](pruefbilder/nah-schrift.webp) · [Nordtor](pruefbilder/hoch-nordtor.webp) · [Eingang](pruefbilder/hoch-eingang.webp) · [Turm](pruefbilder/hoch-turm.webp) · [Uhr](pruefbilder/nah-uhr.webp) · [Glocke](pruefbilder/nah-glocke.webp) · [Luke](pruefbilder/hoch-ankunft.webp)

[Aufstellung](../../art-source/export/world/bastion/szene.json) einmal zusätzlich zur [Ankunft](ankunft.md) laden. Das helle 6 × 8 m große Tor und die beiden ursprünglich 36 m hohen Spitzen gehören bereits zur Ankunft. Die Vorschau zeigt beide Pakete zusammen. Die Spielflächen und Sperren kommen aus der grauen Szene.

## Von der Luke zur Schrift

- Das äußere Nordtor bei (−38, 88) bleibt 12 m breit und zeigt wie auf der Karte keinen Querbalken. Die bisherige unsichtbare Begrenzung ab 5 m bleibt bestehen. Beide Flügel von `tor_nord` sind anfangs ausgeblendet. Zum Schließen von `openCm` nach `cm` fahren.
- Die alte Leiste mit sieben einzeln gebauten Buchstaben sitzt rechts am hellen Halleneingang bei Nord 62. Dort findet das Ritual statt. Erst `zeichen`, zuletzt `bolzen` einblenden. Die Aufstellung enthält Standpunkt und Handziel. Der alte Name bleibt außen teilweise sichtbar.
- Die 8 m hohe Mauer braucht zwei Reihen und angepasste Enden. Deshalb 296 Felder statt der grob veranschlagten 145. Dazu 24 Gerüste am Nordtor, 30 Klappplatten auf 60 Füßen und 32 Bäume am Rand. Die weiteren Flügel schließen die anderen Sperren.

## Die stehende Uhr

17 Rahmen tragen vier Zifferblätter. Ihre Mitte liegt auf +63 m statt +61,5 m, damit die Zeiger über dem Umgang laufen. Die 14 Leiterstücke sitzen passend zum Einstieg der grauen Szene im Westen. Die Karte nennt Süden. Die Leiter endet auf +56 m.

In `clock.faces` steht je Richtung der Index ab null für Blatt, Minuten- und Stundenzeiger. Die Aufstellung enthält die Anfangsdrehungen für 04:10 Uhr. Nach der Reparatur die Drehung pro Sekunde lokal um Z addieren und `uhrlicht` einschalten. Der Klöppel hängt am eigenen Drehpunkt. Ein, zwei oder drei Schläge sind als Daten hinterlegt. Bewegung, Ton und Aufgabenablauf übernimmt das Spiel.

## Prüfung und Größe

[Erzeuger](../../art-source/world/bastion.py) mit `art-source/world/run.sh journey.py bastion export` neu bauen. Für die Prüfung `art-source/world/run.sh journey.py bastion check . 0 -` mit der Pflanzenbibliothek im Projekt ausführen. Für Bilder statt `check` den Modus `preview`, ein Ausgabeverzeichnis und 12 Stichproben wählen.

Geprüft sind Rückimport, Weg zum Ritual und durch die Halle am Eingang, Zugang zur Leiter, Weg auf dem Umgang, Sichtlinien am Nordtor und Zeiger aller vier Uhren. [18 FBX](messwerte-bastion.json) belegen 1.545.048 Bytes. [1.958 Platzierungen](szene-bastion.json) ergeben mit den vorgesehenen Pflanzenstufen 4.087.054 / 2.031.068 / 564.608 Dreiecke. Nach Entfernung vor dem Nordtor 385.586 allein für diesen Abschnitt, ohne Sichtfilter. Schätzung aller Weltpakete ohne Pflanzen 34,7–70,5 MB. Paketgröße, Bildrate und Bewegungen in Unreal bleiben offen.

## Überarbeitete Außenflächen

[Deckung](pruefbilder/nah-fugen.webp) · [Osthof](pruefbilder/hoch-osthof.webp) · [Schlamm](pruefbilder/nah-schlamm.webp) · [Westhof](pruefbilder/hoch-westhof.webp) · [Delle](pruefbilder/nah-delle.webp) · [Gerüst](pruefbilder/hoch-geruest.webp) · [Wetterseite](pruefbilder/nah-wetter.webp) · [Eingang](pruefbilder/hoch-spitzen.webp) · [Süden](pruefbilder/hoch-suedhof.webp) · [Zur Uhr](pruefbilder/hoch-marsch.webp)

[Verwitterung und Bodenspuren](../../art-source/world/weather.py) ergänzen 149 Bruchfelder, 71 weitere Bodenfelder, 58 Stücke Fahrspur, 138 Pfützengruppen und Gras in den Fugen. Kabel und zurückgelassene Geräte stehen an den Deckungen. Nur die 20 niedrigen Deckungen zusätzlich mit ihrer eigenen Kollision setzen. Die Mauer hat 173 Grundfelder, 42 geflickte, 80 aus Wellblech und ein eingedrücktes Feld. Sechs weitere Gerüstteile mit Plane und Aggregat stehen östlich der Uhr. Dunkle Abläufe, Moos, freigelegter Kern, abgebrochene Spitze und Wurzeln ergänzen die helle Front. Die Aufstellung ersetzt die frühere Fassung beider Außenpakete. Die früheren Ansichten von Nordtor, Eingang und Turm oben dienen dem Vergleich.

Die Probe tastet die weiße Route und die geraden Angriffswege aus Süden und Osten mit 501 Punkten je Abschnitt ab. Die Wege zur Leiter, zur Reparaturstelle, zum Ostgeschütz und zu Calder wurden mit allen 20 Deckungen geprüft. Die Abstände zum Gegner, Deckungswirkung und Pflanzen im Spiel bleiben Gegenstand des Importtests.
