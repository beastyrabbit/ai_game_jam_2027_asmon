# Under Relief · die Höhle

[Eigruppe aus der Nähe](pruefbilder/nah-eigruppe.webp) · [Höhle](pruefbilder/nah-hoehle.webp) · [Raumvorlage](../concept-art-welt/14-nest.webp)

Die [Blender-Szene](../../art-source/world/brut.blend) zeigt die Umgebung ohne Figuren, Brutmutter und Schrei-Effekt. Die Mitte bleibt frei. Die drei Deckungsfelsen stehen 9,75 m vom Zentrum entfernt. Dahinter liegen die Schutzpunkte bei 12,5 m. Vier Gelege sitzen bei Radius 16,75 m. Drei einzelne Eier schließen die Nische vor dem Aufzug. Die äußeren Wandwülste sind festgewachsen. Die 12 unterbrochenen Galeriestücke sind unerreichbar. Die Decke ist im Zentrum 20 m hoch, der Raum 40 m breit.

| Vorlage 14 | Zweite Fassung in Blender |
| --- | --- |
| ![Nestvorlage](../concept-art-welt/14-nest.webp) | ![Höhle](pruefbilder/nah-hoehle.webp) |

Die Kamera steht niedrig hinter dem linken Trümmerstück. Die drei Schutzpositionen bestimmen die Perspektive. Im Vergleich zur Zeichnung steht die hintere Deckung etwas weiter links und der Ring bricht auf der gegenüberliegenden Seite. Die sechs Wurzelformen laufen in 73 unterschiedlich gedrehten und gestreckten Exemplaren über Gewölbe und Galerie. Der alte Wandzopf entfällt. Unter den beschädigten Deckplatten wächst der dunkle Kern mit dem Boden zusammen. An den Abbrüchen hängen Harzhäute mit lang gezogenen Tropfen. Auf dem nassen Boden sitzen niedrige Faserpolster, einzelne Blattpilze und 19 Gruppen trüber Blasen. In der zweiten Fassung erhielt die Mitte kaltes Licht von oben und die Eier warmes Licht. Der leichte Dunst dient der Vorschau. Die Staubwelle entsteht im Spiel.

## Dritte Fassung aus Spielerhöhe

Die folgenden Paare verwenden identische Kameras auf 1,67 m Höhe, dieselbe Belichtung und die gleichen 442 Platzierungen. Die Vergleichsbilder zeigen den bisherigen Spielexport und die neue Fassung in Blender. Die Vorschau stellt die drei alten Schachtstrahler näherungsweise als Flächenlichter dar. In beiden Bildern von der Tür hängt dieselbe Brutmutter aus 3ef47a3.

| Blick | Vorher | Jetzt |
| --- | --- | --- |
| Eingang | [Brutmutter](pruefbilder/hoch-nest3-before-arch.webp) | [Brutmutter im Schachtlicht](pruefbilder/hoch-nest3-after-arch.webp) |
| Galerie | [Wand](pruefbilder/hoch-nest3-before-wall.webp) | [Rippen und Rinde](pruefbilder/hoch-nest3-after-wall.webp) |
| Beim Gelege | [Wurzelfuß](pruefbilder/hoch-nest3-before-foot.webp) | [Wurzeln zwischen den Platten](pruefbilder/hoch-nest3-after-foot.webp) |

[Borke](../../art-source/world/reference/cambium.py) liefert zwei wiederholbare Bilder mit je 512 × 512 Pixeln. [Die Wurzelfasern](../../art-source/world/cortex.py) folgen der Länge jedes Strangs. Eine gemeinsame Karte steuert Relief und örtliche Feuchte. Die Verzweigungen treten unter die Bodenplatten. Sechs gerichtete Flächenlichter geben der Brutmutter Kontur. Die übrigen 80 Lichtpunkte verteilen sich auf 36 Rippenlichter, 24 Ringlichter, neun Harzfäden, acht Quellen an vier Gelegen und drei einzelne Eier. Beim Entfernen eines Eis oder Geleges alle zugehörigen Lichter über `ownerIndex` ausschalten. Beim Ringbruch die 24 Einträge in `caveLightIndices` gemeinsam mit den alten Bögen abschalten. Die vorherigen Indizes sind überholt.

Die alte Blender-Datei mit den Griffstellen war älter als die letzte exportierte Decke. Die erste Gegenprobe fand Durchdringungen an Brust, Hinterleib und Beinen. Die tragenden Abschnitte haben wieder das Profil der Kontaktvorlage. Die zusätzlichen Deckenwurzeln liegen oben an der Schale. Alle Platzierungen, die Kollisionskörper, die drei Deckungsfelsen, die Fallbahnen und die Landefläche bleiben erhalten.

## Einbau

[hoehle.json](../../art-source/export/world/brut/hoehle.json) enthält bereits alle Platzierungen aus teile.json. Nur einmal setzen. Der Ursprung der Höhle liegt in Unreal bei (−2200, 1800, −2600) cm. Den grauen Raum nest6_hoehle ersetzen, die Aufzugtüren und den Gang behalten. Die drei SM_Brut_Ei vor der Tür gemeinsam mit nest_letzte_eier entfernen. Alle Einträge unter nonBlocking ohne Spielkollision setzen. Bei den Strängen den optionalen lokalen Maßstab scale in der Reihenfolge XYZ verwenden, sonst (1, 1, 1). Die groben Körper bleiben im FBX zum Auswählen. Die [Oberflächen](../../art-source/export/world/brut/material.json) nutzen die Fotokanäle aus [Cult](cult.md) plus Lichtdurchlass, Glanzschicht und Eigenlicht. Für die Eier die gefärbte Grundfarbe mit emission multiplizieren.

Die Bewegung wirkt um den lokalen Ansatz des jeweiligen Teils. pivotCm bezeichnet dessen Weltposition. Auf scaleAxis gilt 1 + amplitude × sin(2π × Spielsekunden / periodSeconds + phaseRad). Die anderen beiden Achsen behalten Maßstab 1. Der Ansatz der Harzfäden bleibt oben, der untere Tropfen zieht sich in die Länge. Abreißende Partikel sind nicht enthalten. Die Mischung aus schmutziger Eihaut, trüben Blasen, abgestreiften Häuten und violetten Fasern ist aus einem festen Startwert erzeugt. Der einzelne Blattpilz und die kleinen Faserpolster werden mehrfach gesetzt. Die Bogenfolge ist regelmäßiger als in der Zeichnung.

## Prüfung und Größe

Die beiden Karten mit `python3 art-source/world/reference/cambium.py` erzeugen. Danach die Höhle mit `art-source/world/reference/run.sh ../build_set brut` bauen. Bei geänderten Lichtlisten die Ringzuordnung mit `art-source/world/reference/run.sh corekit ringfall layout` erneuern. Für das Bild Ausgabedatei, Breite und Abtastungen ergänzen. Für das Gelege `closeups.py Ausgabeordner 1440 24 Eigruppe` verwenden. Der Bau prüft die Deckung auf Augenhöhe vom Zentrum aus, den freien Raum dahinter, den Blick zur Decke und die Wege nach Öffnen der Nische. Die Wurzeln bleiben unterhalb von 4 m Höhe außerhalb des 16-m-Radius. Beide Öffnungen werden zusätzlich an den sichtbaren Wurzeln auf 4 × 4 m getestet. Die Mitte wurde bis 5,5 m Radius abgetastet. Alle fünf Bewegungen werden nach erneutem Öffnen an drei Zeitpunkten geprüft. Die Schutzwirkung gegen den Schrei selbst hängt von der Spielregel ab.

[Messung](messwerte-brut.json) für 26 FBX mit zusammen 7.233.272 Bytes. 442 Platzierungen ergeben 1.714.916, 424.158 oder 130.212 Dreiecke bei jeweils einheitlicher Detailstufe. [Einbau](messwerte-einbau.json) mit 7.408.187 Bytes in brut. Die beiden gemeinsamen Borkenkarten in fotos ergänzen 783.122 Bytes. Die Bildrate und der tatsächliche Speicherbedarf müssen in Unreal gemessen werden.

Die Kontaktprüfung verwendet die Werkzeuge aus d4efeef1. Zunächst mit chamber.py die sichtbaren Dreiecke der neuen brut.blend auslesen. Dann verify.py mit contacts.py auf einer Arbeitskopie von export/mater ausführen. Die Prüfung schreibt die Messwerte in diese Kopie. 19 Bewegungen mit 1.109 Zeitpunkten je Körperstufe, alle acht Griffstellen und vier Kontaktfenster am starren Ring. Die Prüfung von Körperteilen untereinander läuft für vier Stufen, die gegen die sichtbare Höhle für die höchste. [check_drop.py](../../art-source/world/reference/check_drop.py) prüft zusätzlich die exportierten Wurzeln und die bewegten Ringteile. Die acht Zielpunkte liegen jeweils weniger als 0,005 mm von der exportierten Wurzeloberfläche entfernt. Alle 62 Kollisionskörper sind in ihren Punkten und Flächen unverändert. Die [Fallprobe](kern-einbau.md) bleibt in 1.452 Kombinationen aus Zeitpunkt und Detailstufe bei 60 Abtastungen pro Sekunde frei von Treffern.

Für die Vergleichsbilder enthält MATER_PROBE zusätzlich Mater.blend und MaterBudget.blend mit ihren Texturen und Materialdaten aus 3ef47a3. BILDER ist ein Ordner außerhalb des Projekts.

```sh
art-source/world/reference/run.sh nest_view "$MATER_PROBE" "$BILDER" 1280 12 foot wall arch
```
