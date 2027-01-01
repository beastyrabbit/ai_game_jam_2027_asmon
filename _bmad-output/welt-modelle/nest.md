# Under Relief · die Höhle

[Eigruppe aus der Nähe](pruefbilder/nah-eigruppe.webp) · [Höhle](pruefbilder/nah-hoehle.webp) · [Raumvorlage](../concept-art-welt/14-nest.webp)

Die [Blender-Szene](../../art-source/world/brut.blend) zeigt die Umgebung ohne Figuren, Brutmutter und Schrei-Effekt. Die Mitte bleibt frei. Die drei Deckungsfelsen stehen 9,75 m vom Zentrum entfernt. Dahinter liegen die Schutzpunkte bei 12,5 m. Vier Gelege sitzen bei Radius 16,75 m. Drei einzelne Eier schließen die Nische vor dem Aufzug. Die äußeren Wandwülste sind festgewachsen. Die 12 unterbrochenen Galeriestücke sind unerreichbar. Die Decke ist im Zentrum 20 m hoch, der Raum 40 m breit.

| Vorlage 14 | Zweite Fassung in Blender |
| --- | --- |
| ![Nestvorlage](../concept-art-welt/14-nest.webp) | ![Höhle](pruefbilder/nah-hoehle.webp) |

Die Kamera steht niedrig hinter dem linken Trümmerstück. Die drei Schutzpositionen bestimmen die Perspektive. Im Vergleich zur Zeichnung steht die hintere Deckung etwas weiter links und der Ring bricht auf der gegenüberliegenden Seite. Die sechs Wurzelformen laufen in 73 unterschiedlich gedrehten und gestreckten Exemplaren über Gewölbe und Galerie. Der alte Wandzopf entfällt. Unter den beschädigten Deckplatten wächst der dunkle Kern mit dem Boden zusammen. An den Abbrüchen hängen Harzhäute mit lang gezogenen Tropfen. Auf dem nassen Boden sitzen niedrige Faserpolster, einzelne Blattpilze und 19 Gruppen trüber Blasen. Die Mitte erhält kaltes Licht von oben, warme Lichtquellen liegen nur an den Eiern. Der leichte Dunst dient der Vorschau. Die Staubwelle entsteht im Spiel.

## Einbau

[hoehle.json](../../art-source/export/world/brut/hoehle.json) enthält bereits alle Platzierungen aus teile.json. Nur einmal setzen. Der Ursprung der Höhle liegt in Unreal bei (−2200, 1800, −2600) cm. Den grauen Raum nest6_hoehle ersetzen, die Aufzugtüren und den Gang behalten. Die drei SM_Brut_Ei vor der Tür gemeinsam mit nest_letzte_eier entfernen. Alle Einträge unter nonBlocking ohne Spielkollision setzen. Bei den Strängen den optionalen lokalen Maßstab scale in der Reihenfolge XYZ verwenden, sonst (1, 1, 1). Die groben Körper bleiben im FBX zum Auswählen. Die [Oberflächen](../../art-source/export/world/brut/material.json) nutzen die Fotokanäle aus [Cult](cult.md) plus Lichtdurchlass, Glanzschicht und Eigenlicht. Für die Eier die gefärbte Grundfarbe mit emission multiplizieren.

Die Bewegung wirkt um den lokalen Ansatz des jeweiligen Teils. pivotCm bezeichnet dessen Weltposition. Auf scaleAxis gilt 1 + amplitude × sin(2π × Spielsekunden / periodSeconds + phaseRad). Die anderen beiden Achsen behalten Maßstab 1. Der Ansatz der Harzfäden bleibt oben, der untere Tropfen zieht sich in die Länge. Abreißende Partikel sind nicht enthalten. Die Mischung aus schmutziger Eihaut, trüben Blasen, abgestreiften Häuten und violetten Fasern ist aus einem festen Startwert erzeugt. Der einzelne Blattpilz und die kleinen Faserpolster werden mehrfach gesetzt. Die Bogenfolge ist regelmäßiger als in der Zeichnung.

## Prüfung und Größe

Neu bauen mit `art-source/world/run.sh build_set.py brut`. Für das Bild Ausgabedatei, Breite und Abtastungen ergänzen. Für das Gelege `closeups.py Ausgabeordner 1440 24 Eigruppe` verwenden. Der Bau prüft die Deckung auf Augenhöhe vom Zentrum aus, den freien Raum dahinter, den Blick zur Decke und die Wege nach Öffnen der Nische. Die Wurzeln bleiben unterhalb von 4 m Höhe außerhalb des 16-m-Radius. Beide Öffnungen werden zusätzlich an den sichtbaren Wurzeln auf 4 × 4 m getestet. Die Mitte wurde bis 5,5 m Radius abgetastet. Alle fünf Bewegungen werden nach erneutem Öffnen an drei Zeitpunkten geprüft. Die Schutzwirkung gegen den Schrei selbst hängt von der Spielregel ab.

[Messung](messwerte-brut.json) für 26 FBX mit zusammen 6.955.208 Bytes. 442 Platzierungen ergeben 1.125.140, 348.170 oder 120.360 Dreiecke, wenn alle dieselbe Stufe zeigen. Die vorhandenen Texturen reichen aus. Keine zusätzlichen Bilddateien im Spiel.

[budget.py](../../art-source/world/budget.py) schätzt für Hof, Cult und Nest gemeinsam 25 bis 48 MB. Die 17 PNGs ergeben mit verkleinerten Stufen rund 13 bis 17 MB im Blockformat. Unten BC1 für Farben und BC7 für Steuerdaten, oben durchgehend BC7. Für 614.794 Dreiecke aller Stufen in den einmaligen Modellen sind 16 bis 36 Bytes je Dreieck angesetzt, dazu 10 bis 20 Prozent für Begleitdaten. Das ist eine Planungsannahme. Zusätzliche Nanite-Daten, Lichtkarten, die Pflanzenbibliothek und andere Weltgebiete fehlen. Die echte Größe und die Bildrate erfordern einen gepackten Unreal-Build.
