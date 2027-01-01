# Pflanzen für Down Comes Heaven

## Waldtest und Kerngebiet

[Neuer Einbau für fünf Familien](hain.md) · [Wald](bilder/Hain-Wald.webp) · [Südblick vom Dach](bilder/Hain-Dach.webp) · [Rinden aller zehn Familien](bilder/Hain-Rinde.webp)

## Stämme und Wurzeln

[Spielversionen · alle zehn Baumfamilien](waldholz.md)

[Schirmbaum · Nahstudie mit zwei Wurzelstöcken und Vergleich zum Hohlstamm](schirm.md)

[Ansichten und Einbau](holz.md)

## Baumkronen

[Zehn Familien](bilder/Baumkronen.webp) · [Blick von unten](bilder/Blattwerk.webp) · [Bauteile und Einbau](baumkronen.md)

## Pilze, Aufsitzer und neue Rinde

[Sechs Arten am Hohlstamm](bilder/Aufsitzer.webp) · [Rinde](bilder/Borke.webp) · [Die zehn Baumfamilien](bilder/Baumgarten.webp) · [Blender-Dateien und Einbau](aufsitzer.md)

## Alter Waldtest am Hohlstamm

[Einbau und Messwerte](einbau.md) · [Dichte und vereinfachte Krone von unten](bilder/Wald-Unten.webp) · [Vier Stufen und Fernbild](bilder/Wald-Stufen.webp)

Der Hohlstamm steht als Vergleich für 200 Standorte bereit. Die dichteste Fassung behält alle einzelnen Blätter. Die vereinfachte Fassung bleibt mit der größten Wurzel bei 119.878 Dreiecken pro Baum. Die beiden Fassungen nutzen dieselbe Platzierungsliste.

Blender 5.3.1 erzeugt die Modelle aus [Arten](../../art-source/plants/species.json). Alle Höhen gelten ab Boden. Die Füße greifen etwas in den Boden. Gemeinsamer Nullpunkt in der Mitte unter dem Stamm. Der [Messbericht](models.json) enthält Bytes je FBX und Dreiecke ohne Kollision. Bei Einzelteilen bezeichnet height_cm den höchsten Punkt relativ zum Ansatz. Die [Artenmessung](species.json) zählt Teile und Dreiecke nach Stufe.

## Detailprobe vom 1. Januar

| Familie | Zeichnung und Nahaufnahme | Kamera auf 1,63 m | Formen |
|---|---|---|---|
| 01 Goldener Schirmbaum | [Fächer und Harz](bilder/01-Vergleich.webp), [Rinde](bilder/01-Rinde.webp) | [18 m](bilder/01-Spiel.webp) | [12, 18, 26 m](bilder/01-Schirmbaum.webp) |
| 05 Schleierbaum | [Hängende Blätter](bilder/05-Vergleich.webp) | [16 m](bilder/05-Spiel.webp) | [Ufer, Steil, Gabel, Bruch](bilder/05-Schleierbaum.webp) |
| 11 Rote Segelstaude | [Rippen und Adern](bilder/11-Vergleich.webp) | [5,4 m](bilder/11-Spiel.webp) | [3, 5,4, 7 m](bilder/11-Segelstaude.webp) |

Der Schirmbaum hat jetzt verzweigte Rippen, unregelmäßige Rindenplatten, ausgefranste Ränder und Harz mit einer gerippten Hülle. Die breiteren Rindenplatten und die hochgezogenen Brettwurzeln lassen die beiden großen Durchgänge frei. Die Nebenadern laufen versetzt aus. Beim Schleierbaum tragen verschiedene Astverläufe den langen linken Vorhang, die hohe rechte Krone, zwei ungleiche Arme oder den Seitentrieb am Bruch. Die langen Blätter liegen im Gegenlicht teils dicht übereinander. Die Segelstaude hat geformte Seitenadern und dünne Blattkanten mit 84 Abschnitten in der Nahstufe. Die kleinere hintere Spitze ist aus manchen Winkeln verdeckt. Für diese drei Formen ist eine weitere Arbeit in Blender sinnvoll. Die malerischen Oberflächen und die kleinen Verzweigungen der Vorlage sind noch nicht vollständig erreicht.

## Alter Sumpfwald

[Vorher und nachher](bilder/Sumpf-Vorher-Nachher.webp) · [Vergleich mit der Malvorlage](bilder/Sumpf-Vergleich.webp)

| Familie | Höhen | Wuchs |
|---|---|---|
| [08 Windtreppe](bilder/08-Windtreppe.webp) | 7, 10 und 12 m | Breite, ineinandergreifende Kronen mit Hängemoos und goldenem Blattsaum |
| [02 Hohlstamm](bilder/02-Hohlstamm.webp) | 16, 20 und 24 m | Zwei verwachsene Stammhälften mit einer Öffnung über dem Boden und seitlichen Pilzen |
| [09 Netzbogen](bilder/09-Netzbogen.webp) | 6, 8 und 10 m | Tragender und äußerer Wurzelbogen mit bewachsenen Verbindungen |

Die drei Familien teilen Stelzwurzeln und bewachsene Kronenäste. Der Baustein SM_P_Mantel trägt verzweigte Äste, Blattbüschel und hängende Fäden. Rot steuert den Wind bis 0,39 an Blattspitzen und 0,63 an den Fäden. Die drei Größen je Familie unterscheiden sich auch in Breite, Neigung und Verteilung der Äste. Die Fernform je Familie bildet die mittlere Variante ab. Prüfen, wann ihre Umrisse beim Umschalten auffallen. Die Nahstufe des Hohlstamms hat 153.758 Dreiecke, die Windtreppe 114.878 und der Netzbogen 56.684. In der Landschaftsprobe werden im Hintergrund die mittleren Stufen verwendet. Laufzeit und Schaltabstände in Unreal stehen noch aus.

Die drei Segel der Staude 11 wachsen steiler. Die Krümmung sitzt jetzt hauptsächlich an der Spitze. Die beiden seitlichen Segel können einander aus einzelnen Richtungen überdecken.

## Speicherbedarf

Ohne das Wahrzeichen belegen die 79 FBX, das gemeinsame Farbbild, die vier JSON-Dateien und der komprimierte Zusatzkatalog zusammen 19.984.918 Byte vor dem Import. Darin stecken 8.127.624 Byte für sechs Fertigmodelle, die auch als Bauanleitung vorliegen. Falls der Importtest die Teile bestätigt und der Platz knapp wird, diese sechs Vergleichsmodelle beim Packen auslassen. Dann bleiben 11.857.294 Byte Quelldaten. Erst die Messung im gepackten Spiel zeigt die tatsächliche Größe.

## Test für die Technik

Aus [plants](../../art-source/export/plants/) nur die genannten Dateien verwenden. Variante A ist SM_Schirmbaum_1800.fbx mit vier Stufen. Variante B ist der Eintrag SM_Schirmbaum_1800 in plants.json mit 28 Platzierungen von vier FBX aus parts (Stelze, Wulst, Faecher, Harz). Stufen 0 bis 2 gemeinsam wechseln. Ab Stufe 3 die ganze Liste durch far/SM_F_Schirmbaum.fbx ersetzen, einheitlich auf 18 skalieren. Beide Wege nutzen T_Wetland.png. Für denselben Blick 30 Exemplare je Weg getrennt messen. Anzahl der Zeichenaufrufe, Bildzeit, Ladezeit und Größe im gepackten Spiel vergleichen. Unreal und die Zielhardware stehen für den Test auf dem Windows-PC der Technik bereit, sobald die Engine gebaut ist.

Wie bei den grauen Räumen gilt Unreal in cm, Z oben, cm als Position XYZ, yaw, pitch und roll in Grad als FRotator, scale lokal XYZ vor der Drehung. Import mit Maßstab 1, LOD-Gruppen und Punktfarben übernehmen, keine automatischen Kollisionen. UCX gehört jeweils zum LOD0. Die dünnen Stelzen der Stauden bleiben frei. Die dicken Wurzeln tragen je drei konvexe Körper. Keine Kollision an Blättern oder Früchten. Die Fernform ist 100 cm hoch und erhält den Faktor height_cm / 100. Beim Tausch nur die sichtbare Form wechseln, die Kollision erhalten.

Ein Material M_Wetland, beidseitiges Laub, deckend, ein gemeinsames Farbbild 2048 × 2048 in sRGB. Alpha enthält Relief für die Adern, keine Deckkraft. Punktfarben linear übernehmen. Rot ist die Windstärke von 0 am Stamm bis 1 an den Spitzen. Kapsel und Faden nutzen gemeinsam 0,48 am Aufhängepunkt. Grün markiert die Blattfläche für durchfallendes Licht (32 %), Blau die Leuchtstärke (Faktor 1,38 bei voller Stärke, beim Blasenbusch reicht der Kanal an den Adern bis 0,38), Alpha ist am Faden 0 am Ansatz und 1 am unteren Ende sowie auf der Kapsel. Auf allen übrigen Teilen bleibt Alpha 0. Bei der Harzkapsel sinkt die Rauheit von 0,63 auf 0,17. Das Knotennetz in der Blender-Datei dient als Vorlage, das Unreal-Material wird einmal zentral benötigt. Das FBX enthält den Materialplatz. Die Bildrate von 60 und das Ziel von 20 MB sind erst im gepackten Spiel prüfbar.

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

Die Kontrolle lädt die gespeicherte Blender-Datei, liest alle FBX erneut ein und vergleicht jeden Punkt der drei nahen Stufen der fertigen Modelle mit den aus JSON zusammengesetzten Teilen. Bei den 32 Formen ohne Fertigmodell vergleicht sie die drei nahen Stufen mit den gespeicherten Blender-Modellen. Zusammen sind das 114 Vergleiche für 38 Formen. Toleranz 0,002 cm. Die größte Abweichung lag unter 0,00055 cm. Die Kontrolle ersetzt den Importtest in Unreal nicht.

## Stand der 25 Familien

[Übersicht im Abendlicht](bilder/Arten.webp) · [Messwerte](messwerte.md). Nummern wie auf dem [Artenblatt](../concept-art-welt/3d/arten/README.md). Je Bild ist die Figur 1,80 m hoch. Die Ausschnitte unterscheiden sich im Maßstab. 21 bis 25 werden nach größter Ausdehnung bemessen. In plants.json steht auch dort die wirkliche Höhe ab Boden für die Fernform.

- 01 und 11 haben je drei Formen. Die Fächer sind gerippt, mit eingerissenen Rändern, unterschiedlich langen Fäden und leuchtendem Harz. Schmale Segel erscheinen aus manchen Blickwinkeln fast nur als Linie.
- [03, 04, 06 und 07](bilder/Gruppe-1.webp) zeigen vier Stammformen. Bei 04 wachsen zwei offene Rippenkörbe um hängende Harzkapseln.
- [10, 12, 13 und 14](bilder/Gruppe-2.webp) zeigen Segelbaum, Schlingenbusch, Hängekelch und Röhrenhorst.
- [15 bis 18](bilder/Gruppe-3.webp) zeigen die gerippten Blasen, den gezackten Sägefächer, überlappende Schuppen und die Türkisgabel.
- [20, 22 und 24](bilder/Gruppe-4.webp) zeigen Nahaufnahmen ohne Figur. Die Rostkonsole teilt die Pilzkappen mit dem Hohlstamm. Der Schwimmteller besteht aus 13 Blattsegmenten. Sechs Öffnungen führen durch den Lochstein. Die Optik ist noch zur Beurteilung offen.
- Die Blattgewichte sind vorbereitet. Wind, Pendeln, Berührung und schwebende Hüllen laufen noch nicht im Spiel. Die Fäden brauchen bei der Bewegung einen gemeinsamen Ansatz mit der jeweiligen Rippe. Die Punktfarbe Alpha ermöglicht einen zunehmenden Ausschlag nach unten.
- Für den Größenvergleich auf 01 und 11 ersetzt die Figur die Spielfigur. Sie ist kein Spielasset. Die Berge, das Wasser und das Licht sind eigens für die Bildprobe gebaut. Die Probe prüft weder Spielbeleuchtung noch Leistung.

Die Bildläufe lesen nur die gespeicherte Blender-Datei. Für die drei Waldgruppen hinter evening jeweils forest 08, forest 02 oder forest 09 angeben. Das Vergleichsblatt mit dem früheren Stand setzt den lokal verfügbaren Commit 5eee28e samt LFS-Bildern voraus. Jeweils im Projektstamm ausführen. Für die Familien 02 bis 04, 06 bis 10, 12 bis 18, 20, 22 und 24 entfällt das letzte Wort nach evening.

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

Nach den Einzelbildern und den Nahaufnahmen mit evening detail erzeugt dieser Aufruf die vier Gruppenblätter.

```sh
nice -n 15 python art-source/plants/groups.py
```

## Ufer und Bodenschicht

[Detailblatt der Bodenformen](bilder/Bodenschicht.webp). Die vier Nahansichten entstehen mit der Option evening detail. Für den direkten Größenvergleich mit einem Menschen die einzelnen Familienbilder öffnen.

[Direkter Vergleich mit der Vorlage](bilder/Sumpf-Vergleich.webp) · [Augenhöhe](bilder/Sumpf.webp) · [Dach](bilder/Sumpf-Dach.webp) · [Ufer](bilder/Ufer.webp)

Die beiden Standorte zeigen dieselbe 40 × 40 m große Fläche. Die Kamera am Bach steht 1,63 m über dem Ufer, die Dachkamera 12,13 m über dem Wasser. Das Dach ist eine einfache Maßkulisse. Die geschwungene Wasserrinne, der feuchte Schlammsaum, die Böschungen und der niedrige Nebel entstehen in land.py mit Startwert 513. Der Aufruf mit land erzeugt alle drei Bilder. Mit dem Zusatz draft entsteht eine schnelle Vorschau.

Von 228 Bäumen und 50 Stauden stehen 15 Bäume und 4 Stauden im Quadrat. In der gesamten Probe sind 57 Bäume Goldschirme, davon sechs im Quadrat. Der sichtbare Anteil hängt vom Blickwinkel ab. Der Rest bildet mit weiteren Büschen den Hintergrund. Im Quadrat liegen 12.074 Platzierungen. Die Rosetten sind von 429 auf 19 zurückgegangen, die Blasenbüsche von 57 auf 15 und die Röhrenhorste von 63 auf 24. Die alten Kamerapositionen, der Himmel und die Nebeleinstellungen bleiben unverändert. Auf 1.541 von 1.600 Quadratmeterfeldern sitzt mindestens ein Ursprung. Die Zahl misst weder Blattfläche noch Laufzeit. Für die Spielwelt sind die vielen kleinen Teile zu Gruppen zusammenzufassen und in der Ferne auszublenden.

- [19 Rosette](bilder/19-Rosette.webp) trägt gefaltete Blätter mit einzeln geformten Rippen.
- [21 Kriechwurzel](bilder/21-Kriechwurzel.webp) trägt Seitentriebe und eine Uferranke. Der Ansatz liegt am Anfang des Wurzelstrangs.
- [23 Funkenmoos](bilder/23-Funkenmoos.webp) kombiniert kurze Blätter auf Polstern mit leuchtenden Sporen.
- [25 Schieferbruch](bilder/25-Schieferbruch.webp) nutzt gestaffelte Schichten und eingekerbte Kanten.
- Ried und UferRanke liegen zusätzlich als lose Bausteine mit drei Stufen vor. Sie verschwinden in der Ferne.

Der Vordergrund zeigt jetzt dichten Bewuchs und Lichtspiegelungen im Wasser. Die Kronen wiederholen sich im Hintergrund deutlicher als in der Malvorlage. Stadt, toter Riesenbaum und Spielfigur fehlen in dieser Pflanzenprobe.

## A1 · Baumsturz

[Gesamtbild](bilder/A1-Baumsturz.webp) · [Bruchstelle](bilder/A1-Bruch.webp) · [Blender](../../art-source/plants/Baumsturz.blend) · [Platzierungen](../../art-source/export/plants/A1/A1.json)

Der Stamm verläuft entlang X von −900 bis +900 cm. Sein eigener Drehpunkt sitzt mittig am Boden. Das dicke Ende hat rund 2 m Durchmesser mit unregelmäßiger Rinde. Die Krone liegt zerdrückt am dünnen Ende. Der hochgekippte Wurzelteller am Stamm ist 5 m breit. Vier lose Äste nutzen dasselbe 3 m lange Modell. Die Maße gelten für die einzelnen Teile. Der gesamte Aufbau braucht zusätzlich Platz für Teller, Krone und Äste.

Die fünf FBX in A1 nutzen M_Wetland und vier Stufen. Die Platzierungsliste enthält acht Einträge in Unreal-Zentimetern mit Drehung um Z in Grad. Den Stamm als bewegliches Einzelteil anlegen. Den Teller beim Schieben mitnehmen. Die vier Äste und die Krone sind unabhängig. Grube und Krone haben keine eigene Kollision. Die Grube bleibt stehen. In der Bodenfläche an ihrer Mitte einen Ausschnitt mit 220 cm Radius vorsehen, den Untergrund entsprechend absenken. Der Kontakt zum Schubschild und die Bewegung müssen noch in Unreal eingerichtet und geprüft werden.

Erzeugen und alle drei Ansichten berechnen, nach dem Erzeugen des gemeinsamen Farbbilds und vor der Prüfung mit check.py.

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- fall render evening
```

[Grube und Teller](bilder/A1-Grube.webp). Der Teller sitzt bei lokal −913 cm, die Grube bei −1020 cm entlang X. Bei 90° Drehung und Nord 113 m bleibt der Rand innerhalb der Bucht bis Nord 126 m. Der Stamm ist weich gebogen. Die Bruchflächen tragen lange Fasern, die Krone reicht weiter über den Boden.

## Leben in der Luft

[Standbild](bilder/Luft.webp) · [Bewegungswerte](../../art-source/export/plants/Luft/Bewegung.json) · [Messwerte](Luft.json)

Von links nach rechts stehen die goldene Hülle von 01 (156 Dreiecke), der dunkle Kern mit zwei Bändern von 05 (58) und die matten Sporen von 23 (6 je Korn). Nur im Bild ist die Sporengruppe auf das 2,6-Fache vergrößert. Die drei Modelle verwenden M_Wetland ohne Leuchten und ohne eigene Kollisionskörper. Eine Stufe je Modell, nur bis 23 m Entfernung einsetzen.

Die Drehpunkte liegen im Modellursprung. Bei 01 faltet sich die Hülle um die Mitte, bei 05 zeigt der Kern nach +X, bei 23 dreht sich das Korn um seine Mitte. Rot steuert die Faltung bzw. den Nachlauf bis zur Bandspitze. Grün lässt Licht durch. Das Material bleibt deckend. Die Werte für Sekunden, Zentimeter und Grad sind Startwerte für Niagara. Das System soll höchstens drei Quellen zugleich aktivieren und Gegner, Ziele sowie Angriffswarnungen freihalten. Bei Kontakt mit Wasser oder Wurzeln die Hülle kurz absetzen. Im Windschatten die Bänder verzögert auslaufen lassen, bei Berührung seitlich anheben. Moos nur kurz beim Streifen auslösen. Die Bewegung entsteht erst in Unreal.

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- air
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Luft.blend --python-exit-code 1 -P art-source/plants/still.py -- air
```

## Wahrzeichen im Süden

[Fernform aus 447 m mit engerem Bildausschnitt](bilder/Baum-Fern.webp) · [Nahform](bilder/Baum.webp) · [Weg unter den Wurzeln](bilder/Baum-Tunnel.webp)

[Standort](../../art-source/export/plants/Wahrzeichen/Standort.json) in Unreal-Zentimetern. Fuß bei Ost 85 m, Nord −460 m, Höhe −12 m. Lokale Höhe 108 m, Spitze auf +96 m. Die Drehung um 180° lässt den Stamm vom Dach aus nach rechts wachsen. Acht Strebenwurzeln auf rund 54 m Durchmesser, 19 niedrige Außenwurzeln bis rund 53 m vom Mittelpunkt, zwölf Gabeln und 26 abstehende Rindenplatten. Die vier Stufen haben 53.599, 22.091, 7.041 und 1.894 Dreiecke. 104 einfache Körper decken Stamm und Wurzeln ab. Fernbild und Wurzelprobe stehen auf neutralem Boden.

Die drei Wegmitten sind lokal in Unreal-Zentimetern angegeben. Beim ersten und zweiten Weg in Y-Richtung gehen, beim dritten in X-Richtung. check.py prüft an jedem Weg einen 11 m langen freien Bereich von 5 × 5 m gegen die Nahform und Kollisionskörper. Die Spielwelt muss den Boden in diesen Bereichen entsprechend freihalten. Terrainanpassung und Laufprobe in Unreal stehen aus. Das Wahrzeichen belegt separat 2.809.183 Byte einschließlich Standort.

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- giant
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Wahrzeichen.blend --python-exit-code 1 -P art-source/plants/still.py -- giant
```

## Schwebesaat

[Zehn Sekunden über dem Sumpf](bilder/Schwebesaat.mp4) · [Dreiecke und Dateigrößen](Saat.json)

Eine harmlose, losgelöste Pflanze mit neun goldenen Fächern, aufgerichteten Trieben und frei nachlaufenden Bändern. 3,39 m hoch in Ruhe, sieben Knochen. Die drei SK_Schwebesaat-Dateien in Luft verwenden dasselbe Skelett. Zuerst LOD0 als Skelettmodell übernehmen, danach LOD1 und LOD2 als weitere Stufen. Kein Ziel, keine Kollision. M_Wetland beidseitig verwenden. Im Gegenlicht lässt die Membran Licht durch. Das Häutchen von 01 ist jetzt offen gewellt. Nur im Film mischt es zusätzlich 40 % klare Durchsicht bei.

Die Blender-Datei enthält drei animierte Pflanzen. Die FBX liefern die gewichteten Modelle in Ruhe. Für die spätere Bewegung in Unreal die Fächer alle 2,34 s um ungefähr 12° anheben und absenken. Den Bändern über vier Gelenke je rund 0,3 s Verzögerung geben. In der Probe steigt die vordere Pflanze bei Annäherung etwa 62 cm auf und weicht rund 1,18 m zur Seite und 1,45 m nach hinten aus. Die Reaktion ist für den Film zeitlich vorgegeben. Die Nähe eines Spielers wird noch nicht im Spiel ermittelt.

Die Nahaufnahme kombiniert bewegte 3D-Modelle mit dem bereits gerenderten Sumpfbild. Der leichte Kameraausschnitt folgt der Annäherung. Der Hintergrund bleibt ein Standbild. Häutchen, Fäden und kurze Sporenschübe sind für diese Probe in Blender animiert. 240 Bilder ohne Ton. Die Standbildansicht der Kleinteile weiterhin mit air erzeugen. Danach im Projektstamm ausführen.

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- drift
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Schwebesaat.blend --python-exit-code 1 -P art-source/plants/flight.py -- /tmp/dch-flight
```

```sh
nice -n 15 python art-source/plants/movie.py /tmp/dch-flight
```

## Zweite Fassung des Wahrzeichens

[Abendblick vom Dach](bilder/Wahrzeichen-Dach.webp). Der Bildausschnitt folgt der Sumpfvorlage mit zwei Sonnen und freier Sicht auf den Baum. Die Probe nutzt die Höhe und Entfernung der Karte. Die Fernlandschaft bleibt eine Kulisse. Der Stamm trägt ausgebleichte, eingerissene Rinde und kurze abgebrochene Stümpfe. An der rechten Gabel hängen ausgefranste Fasern. Über die Form der abstehenden Platten und Vertiefungen entscheidet die Nahansicht.

Beim Bau des Wahrzeichens liegen alle Gabelansätze auf der Mittellinie des tragenden Astes. Die Prüfung der übrigen Bäume vergleicht die Ast-, Glatt- und Wulstteile aller drei nahen Stufen mit den anderen tragenden Teilen anhand der FBX-Dreiecke. Ein vollständig eingebetteter Ansatz zählt ebenfalls als Kontakt. Das erkennt lose Teile, aber keine unschönen sichtbaren Nähte. Beim Schleierbaum und Segelbaum wurden lose Ansätze korrigiert. Die Knolle von 06 ist gerundet, die Hüllen von 15 sind schmaler und zeigen hellere Adern im Gegenlicht.

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/branch_check.py
```

```sh
nice -n 15 flock /tmp/jam-blender-render.lock blender -b --factory-startup -t 5 art-source/plants/Pflanzen.blend --python-exit-code 1 -P art-source/plants/preview.py -- land roof
```

## 140 Formen

[Schwarze Umrisse](bilder/Umrisse.webp) der ersten vereinfachten Stufe. Die linke Zahl bezeichnet die Familie. A zählt ihre bisherigen Formen in der Reihenfolge des Grundkatalogs, V die neuen Formen. Die 80 Bäume und 60 kleineren Formen nutzen dieselben Bauteile und Fernformen. Bei 02 haben V01 und V02 ein großes und ein schmales Loch. V03 wächst offen. Bei 05 wechseln Höhe und Verlauf der tragenden Äste. Auch junge Seitentriebe und Gruppen sind eigene Einträge. Nur der gezeigte Blick wurde auf Ähnlichkeit gemessen. Die geteilte Fernform kann bei abweichenden Kronen sichtbar umspringen.

Die 38 ursprünglichen Einträge bleiben in plants.json. Die 102 neuen stehen im gleichen Format in variants.json.gz. Beide Wörterbücher nach dem Entpacken vereinigen. Der folgende Aufruf liefert die gesamte Liste zum Import. Die gepackte JSON-Datei enthält keine zusätzlichen Modelle. Der PNG-Filter der gemeinsamen Farbtafel wurde verlustfrei geändert. Alle Farb- und Reliefwerte blieben gleich.

```sh
python art-source/plants/catalog.py > /tmp/alle-pflanzen.json
```

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/plants.py -- variety /tmp/pvar
```

```sh
nice -n 15 python art-source/plants/outlines.py /tmp/pvar
```

## Kern und Südblick

[kern.json](../../art-source/export/plants/kern.json) ergänzt die bestehende Landung aus 4d4564a um 572 Platzierungen. Die Einträge nutzen das Format von landing/szene.json und ausschließlich den Grundkatalog. 90 stehen um das Deck, 102 neben der Zufahrt und 380 im Süden. 354 sind Bäume. Die Kamera dach_sued steht 25,65 m hoch. Das Wahrzeichen aus Standort.json einmal separat einsetzen. Den Baumsturz lädt bereits die Landung.

Die Grundflächen aus graybox.json von 15b7825, die Mauern, der Hof und die gesamte schon belegte Landung bleiben frei. core.py prüft die Ausdehnung der drei nahen Stufen, Straßen, Stege, See, den Platz um das Wahrzeichen und die Sicht von Deck und Luke zu den beiden Spitzen, zur Fassadenmitte und zur Uhr. Vom Dach aus bleiben die Sichtachsen zu Baum und See frei. Die Prüfung betrifft nur zusätzliche Pflanzen. Der südliche Boden ist aus den Höhen der Wegpunkte interpoliert. Nach dem Geländebau dort auf den Boden setzen und die Sicht in Unreal prüfen. Der Dachrender ist eine eigene Bildprobe und stammt nicht aus der Platzierungsdatei.

```sh
nice -n 15 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/plants/core.py
```

## Helle Baumkronen im Dachbild

Der frühere helle Streifen links verschwand, als nur die Glanzreflexion des starken Gegenlichts abgeschaltet wurde. Die Sonnenscheiben allein aus Reflexionen auszunehmen reichte nicht. Nebel, Kamera und Modellstufen blieben beim entscheidenden Vergleich gleich. Die Dachprobe verwendet bei Pflanzen nur Stufe 0 bis 2. Die eigene Fernform der moosigen Kronen von 02, 08 und 09 verwendet dieselbe Farbfläche 4 wie das Laub. Den Übergang auf Stufe 3 und den Blattglanz bei flachem Licht in Unreal getrennt prüfen.

## Separate Nahmodelle für den Südblick

Die [14 FBX-Dateien](../../art-source/export/plants/detail/) sind Alternativen für nahe Standorte. Die vorhandenen Platzierungslisten bleiben unverändert. Der Hohlstamm benötigt einen der drei Wurzelstöcke am gleichen Ursprung. Pilze sind optional. Die [Messungen](nahmodelle.json) enthalten die Dreiecke pro Stufe, Höhe, Dateigröße und Anzahl der Kollisionskörper. Alle 14 FBX zusammen belegen zusätzlich 18.731.048 Byte vor dem Import. Dazu kommen 6.033.045 Byte für sechs Bilder, 77.137 Byte für die Kronen und 12.319 Byte für die Pilzpositionen. [Materialien und Platzierung](ufer.md). Dieser Versuch gehört nicht zum Größenwert der Grundausstattung.

Die drei Schirmbäume haben aufgelöste Blattkanten, Ranken mit kleinen Blättern, verwachsene Stammstellen und ungleich offene Hüllen an den Kapseln. Beim [16 m hohen Hohlstamm](ufer.md) lassen sich Wurzelstock, einzelne Pilze und Krone unabhängig wählen. Der Stamm enthält nur die tragenden Gabeln. Eine der drei Kronenlisten mit 14 Ästen und 140 Büscheln ergänzen. Das feinere Relief und die ungleichmäßige Färbung in Blender verwenden zusätzlich ein Rauschmuster in lokalen Koordinaten. Diese Materialknoten werden nicht über FBX übertragen.

[Brustwehr.blend](../../art-source/plants/Brustwehr.blend) enthält zwei 86 cm breite Segmente mit je 15.080 Dreiecken und die Leuchte mit 8.280 Dreiecken. Die Teile dienen als Nahentwurf. Für den Einsatz in der Spielwelt sind noch vereinfachte Stufen, Kollision und die Übertragung der Materialien nötig. Die Brüstung der Welt bleibt unverändert.

### Wiederholung in Blender

Das Bauskript [plants.py](../../art-source/plants/plants.py) mit dem Argument `detail` generiert die 14 Teile und [Nahmodelle.blend](../../art-source/plants/Nahmodelle.blend). Mit `bank` erzeugt es die Brüstung. [check.py](../../art-source/plants/check.py) prüft mit `detail` die 14 Exporte sowie die Anschlüsse der Wurzeln, Äste und Büschel, ohne Argument zusätzlich den Gesamtkatalog.

Für die Vergleichsbilder [preview.py](../../art-source/plants/preview.py) mit Pflanzen.blend und den Argumenten `land roof dusk close` verwenden. `canopy` zeigt die Krone, `wall` die Brüstung. Ohne diese beiden Zusätze erscheint der Südblick. `baseline` wählt die alten Modelle bei derselben Kamera und demselben Abendlicht. Nur die neue Brüstung bringt eine eigene Leuchte mit. Die Szene ist eine Blender-Studie, keine Aufnahme aus Unreal.

## 10 × 10 Meter Ufer

Die [Uferstudie mit zwei Vergleichen](ufer.md) zeigt gescannte Wurzeln, Borke, Farn, Moos und Ufersteine an den eigenen Baumformen. Die offene [Blender-Datei](../../art-source/plants/shore/Ufer.blend) enthält alle Bilddaten. Sie ist vom Spielpaket getrennt.
