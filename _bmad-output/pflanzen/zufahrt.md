# Straßen und Tierpfade

[Fahrprobe](bilder/Fahrprobe.mp4) · [Zufahrt vor der Welle](bilder/Weg-Zufahrt.webp) · [Geräumte Zufahrt](bilder/Weg-Kolonne.webp) · [Oststraße](bilder/Weg-Dienst.webp) · [Tierpfad](bilder/Weg-Wild.webp)

Die [Szenendaten](../../art-source/export/plants/hain/Zufahrt.json) liegen zusätzlich als Referenz für den Spieleinbau vor. Die Nordrampe überwindet 8 m auf 102 m. Auf den 17 Abschnitten der vorhandenen Fahrbahn liegen je vier großformatige Waschbetonplatten mit versenkten Hebepunkten, Fahrspuren und Markierungen. Fünf gemeinsame Module decken die Fläche ab. Die rund 3 cm hohe Deckschicht läuft an beiden Enden aus. Die Rinnen der Landung bleiben offen. Die Masten stehen 5,46 m von der Achse entfernt. Die ostwärts führende Straße nutzt zwölf an den Hang angepasste Stücke von insgesamt rund 73 m Länge und 6,52 m Breite.

Auf zwei nordwestlichen Wegabschnitten führt eine meist 60 bis 100 cm breite Spur durch die Pflanzen. Wurzeln, Laub und hufartige Spuren unterbrechen die Oberfläche. Die fünf Teile haben die Zone pfad. Die Vegetation und alle Wegflächen bleiben ohne eigene Kollision. Der vorhandene Boden trägt Spieler und Fahrzeuge. Der freie Durchgang für eine 205 cm hohe Spielfigur muss in Unreal geprüft werden. Der südliche Bohlenweg, die Lehmstraße und der Wurzelpfad bleiben erhalten.

## Daten für den Einbau

Der [Installer](../../art-source/plants/plant_install.py) benötigt neben terrain.py und den Höhenkarten die Fahrzeugbeschreibung aus art-source/export/world/outlook/szene.json von jam/welt 668e8f31. Im integrierten Projekt die Gruppen landing, bastion und outlook einschließlich SM_Outlook_Lastwagen und SM_Outlook_Rad laden. Sie bleiben im Eigentum der Weltgruppe. Die neuen Modelle werden zusammen mit dem Kernwald importiert.

- Aus Content/Data/Plants die Datei Zufahrt.json zusätzlich zu kern.json oder den dynamischen Waldlisten laden. Die Zufahrt ist nur in dieser Zusatzdatei enthalten. Bei angehängten Listen die Indizes ownerIndex, parentIndex und previewOnlyIndices um die Zahl der vorherigen Instanzen verschieben. Die Transformationen der Instanzen sind Weltwerte in UE-Zentimetern. Räder und Lichter unter Erhalt der Weltlage anhängen.
- In phases.start nur strasse_alt zeigen. Am Wrack mit unlitWreck die selbstleuchtenden Materialien deaktivieren. In phases.fertig nach der großen Welle strasse_alt verbergen und convoy einschalten. Modelle und Punktlichter gemeinsam schalten. Zwölf Mastleuchten und zwei Scheinwerfer haben jeweils einen Eigentümer. Die vier Fahrzeuganschlüsse unter vehicle bleiben als Quellenangabe erhalten. Für die Fahrt nur die zwei Scheinwerfer aktivieren.
- Die geräumte Standprobe enthält einen Truck samt Rädern. Für echten Verkehr die sieben Einträge in route.previewOnlyIndices und die beiden zugehörigen Lichtquellen durch das bewegte Fahrzeug ersetzen. Die beiden geparkten Fahrzeuge im Hof gehören weiterhin zur Welt.
- Die Spur in route.samples läuft vom Halt vor dem Tor zum Landedeck und nach dem Wenden auf derselben Spur zurück. Sie ist für abwechselnde Fahrt ausgelegt. Keinen Gegenverkehr gleichzeitig freigeben. cm gibt den Fahrzeugursprung an, yaw und pitch die Orientierung in Grad, gear die Fahrtrichtung relativ zum Aufbau und holdS die Pause am Punkt. Der Vorausabstand zum Tor beträgt am Halt rund 9,5 m bis zur Stoßstange. Das Tor und seine Taschen bleiben frei. Die Abfahrt beginnt im Abstand von 240 Sekunden, sofern die Strecke frei ist.
- Die Wende nutzt fünf Züge um die Mitte der hinteren Achsen. Aus 509,5 cm Radstand und 35° Maximaleinschlag ergibt sich mit Reserve ein Radius von 740 cm. Vor jedem Richtungswechsel vollständig anhalten. Die um 180° gedrehten Räder auf einer Seite benötigen das entgegengesetzte Vorzeichen. Den lokalen Pitch aus dem zurückgelegten Weg geteilt durch radiusCm und multipliziert mit spinSign in Grad bestimmen. Bei Rückwärtsfahrt den Weg negativ zählen.
- [check_convoy.py](../../art-source/plants/hain/check_convoy.py) erwartet das Verzeichnis des fertigen Exports. Die Gegenprobe zählt Lichter, prüft Eltern, Schalter und Lenkwinkel und legt das Fahrzeugrechteck an alle Stützpunkte. Sie ersetzt keine Kollisionsprüfung gegen die Welt oder den Laufzeittest von Ausweichen, Kampfzustand und Mehrspielerbetrieb.

## Aufnahmen

Für die Standproben zusätzlich die Weltgruppe art-source/export/world unter arrival im Ausgabeordner der Feldprobe verfügbar machen. Die Argumente nach field trail sind Zufahrt, Kolonne, Dienst oder Wild. Mit Kolonne fahrt entstehen 48 Einzelbilder für vier Sekunden bei 12 Bildern pro Sekunde. Die [Fahrprobe](../../art-source/plants/hain/drive.py) zeigt einen geraden Abschnitt mit drehenden Rädern und angehängten Lampen. Die Blender-Aufnahmen verwenden eine Auswahl der Weltkulisse und eine vereinfachte Materialübersetzung.

## Vegetation im Wegkatalog

[Pfad im Vergleich](bilder/Pfadvergleich-Wild.webp) · [Osthang im Vergleich](bilder/Pfadvergleich-Dienst.webp)

Links steht der erste Ausbau aus c6d927a7, rechts der überarbeitete Wegsaum. In Wege.json enthält shrubs die einzelnen Instanzen für pfadsaum und hang. shrubLodM gibt je Qualitätsstufe die drei horizontalen Distanzen in Metern an. Bis zur ersten Grenze LOD0, dann LOD1, danach LOD2 und außerhalb der dritten Grenze ausblenden. Bei einem Modell mit nur einer Stufe immer LOD0 verwenden. Alle Pflanzen sind schon im Waldkatalog enthalten. Im festen Kameramodus ist die Auswahl in kern.json eingerechnet.

Die Positionen am Tierpfad nutzen den nächsten Punkt der gewundenen Mittellinie in 12-cm-Schritten. Der Radius jeder Pflanze wird durch den verfügbaren Platz begrenzt. Die Wurzeln und der Laubfall im Wegmodell bleiben erhalten.

Der Export enthält 869 Pflanzen am Pfad und 1.458 an den Hängen. Sie nutzen 15 bestehende Modelle. Gegenüber c6d927a7 entfallen 89.828 Dreiecke aus den lokalen Wegteilen und 5.012.304 Byte an FBX-Rohdaten. Die Dreiecke der separat instanzierten Pflanzen und deren Zeichenkosten hängen von den Detailstufen ab.

## Oberflächen und Nahaufnahmen

[Vergleich am Tierpfad](bilder/Materialvergleich-Wild.webp) · [Oststraße](bilder/Materialvergleich-Dienst.webp) · [Kolonne](bilder/Materialvergleich-Kolonne.webp)

Links steht der bisherige Stand, rechts der neue aus derselben Blender-Kamera. Die alte Fahrprobe dokumentiert weiterhin die Fahrbewegung vor der Materialänderung.

[Der Texturgenerator](../../art-source/plants/hain/pigments.py) erzeugt je eine Farbkarte mit linearer Rauheit im Alphakanal und eine DirectX-Normalenkarte für die folgenden Oberflächen. Der Import benötigt UV0 und die Vertexfarben der Straßen. Die sechs Karten zusammen mit den neuen FBX importieren und die Materialzuweisung erneut ausführen. Die Normalkarten haben bereits die für Unreal vorgesehene grüne Achse.

- T_Organe enthält 16 gepolsterte Felder. Blattadern, Röhrenrippen, Kapselhaut, Kelche, Knospen, Rinde und weitere Strukturen haben eigene Bereiche. Verwandte Pflanzenorgane teilen sich einzelne Felder und erhalten ihre jeweilige Tönung über den Materialslot. Streulaub und verwitterter Stahl haben getrennte Felder. Die UVs der Einzelteile bleiben beim Zusammenfügen in den drei Detailstufen erhalten. Frei erzeugte Gruppen verwenden eine lokale Projektion.
- T_Fahrbahn enthält vier Betonplatten mit Abrieb, mineralischen Einschlüssen, Markierungen und unterschiedlichen Schäden. Wartungsdeckel, Reflektoren und verschraubte Dehnfugen sind Geometrie. Auf den durchfahrbaren Flächen gilt weiter die bestehende Kollision.
- T_Wildspur zeigt verdichteten Lehm mit feuchten Vertiefungen. Die Querprofile liegen etwa 14 cm auseinander. Die Blätter folgen der Höhe des Dreiecksnetzes. Die Verteilung der Büsche bleibt von der feineren Unterteilung unabhängig.

Die Blender-Proben zeigen zusätzlich Lichtdurchlässigkeit und Decklack. Im Unreal-Materialskript sind die Farb-, Rauheits-, Normalen- und Leuchtkanäle sowie die Metallwirkung des Stahls angeschlossen. Die Beleuchtung und der endgültige Materialeindruck im Spiel sind offen.
