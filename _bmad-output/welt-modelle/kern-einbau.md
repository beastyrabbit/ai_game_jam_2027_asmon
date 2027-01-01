# Ergänzungen zum Kern

## Einbau und Kontrolle

[core_install.py](../../art-source/world/core_install.py) erzeugt aus den Weltquellen einen neuen Data-Ordner, einschließlich der Änderungen von [terrain_install.py](../../art-source/world/terrain_install.py). Das Ziel darf noch nicht existieren. Die generierten Listen ersetzen nur die gleichnamigen Kopien. Die neuen Modelle beim Weltimport in kits aufnehmen, die vorhandenen Texturen aus beschlaege weiter nutzen. Jede Szene nur einmal laden. Die neuen Teile werden an die Bastionsliste angehängt. Positionen und Winkel gelten in Weltkoordinaten, parentIndex mit Erhalt der Weltlage anhängen. Die Indexverschiebungen für Körper, Lichter und Drehpunkte sind eingerechnet. Die graue Kollision bleibt erhalten. Nur useUCX ergänzt sie.

Die erzeugte World/core.json enthält die zusätzlichen Ereignisse. Bei events die Schalter unter hide ausschalten und unter show einschalten. Gleiches gilt für phases beim Wechsel des Hofs. Die Änderung an Modell und zugehörigem Licht gemeinsam anwenden. Beim Laden eines Spielstands die erreichten Zustände wiederherstellen. Die Zuordnung der Spielereignisse, das Bewegen und die Prüfung in Unreal sind offen. [check_core.py](../../art-source/world/check_core.py) prüft Aufbau und Wechsel an einer temporären Kopie.

## Reparatur und Vorräte

Die neue Oberfläche benötigt service auch in textureDirs. Mill_C ist die Farbkarte in sRGB. H_Mill ist linear mit Höhe, Rauheit und Metallanteil in Rot, Grün und Blau. Die 16 Bereiche teilen ein Material Ref_Mill. Das Raster wird pro Bauteil auf dessen Ränder gelegt. Die beiden Karten sind je 1024 × 1024 Pixel groß. Mit Python und mill.py vor dem Modellbau erzeugen. Für Boden und Gebäude in den Bildproben den Ordner der Pflanzenexporte als letztes Argument nach dem Zielbild angeben.

[Aufstellung](../../art-source/export/world/service/szene.json) · [Maße in cm, Dreiecke und Bytes](messwerte-service.json) · [Geschütz](pruefbilder/hoch-east-field.webp) · [Nordhorn](pruefbilder/hoch-horn-field.webp) · [Vorräte](pruefbilder/hoch-box-field.webp)

- service erst ab Vorposten verwenden. Der Ostunterbau steht bereits in bastion. Der Sockel wechselt bei fertig zur vorhandenen Instanz. Die mittlere Stellung weicht dann dem Kartentisch, die südliche übernimmt. Drehkranz auf dem 1,22 m hohen Lager um Z schwenken. Die Wiege kippt an ihren beiden seitlichen Zapfen. Achsen und Grenzen unter articulation.
- gun_breech, gun_feed, gun_sight entfernen die Funde. h2b_gun_parts_install setzt dieselben Modelle ein. Erst h2b_gun_defend gibt die Bewegung frei, schaltet die Kontrollleuchte und zeigt das Siegel. Die Schrauben, Kühllamellen und Kabel bleiben Teil der jeweiligen Baugruppe.
- Die Feder aus der vorhandenen Werkzeugkiste wird oben im Federhaus auf dem westlichen Umgang eingesetzt. Die untere Questmarke bleibt als fallbackCm, ohne zweites Gerät. Bei h2b_clock_spring die Feder unten ausblenden, oben zeigen und die bisherigen Uhrschalter weiter auslösen.
- Nord, Süd und Schrein haben separate Ereignisse h2b_speaker_north, h2b_speaker_south und h2b_speaker_shrine. Je ein durchhängender Trichter und offenes Kabel weichen der gerichteten Fassung mit umgelegtem Hebel, zwei Fahnen und zwei echten Lampen. Schwingen erst während der Musik um die lokale Längsachse, Ausschlag unter oscillateRollDeg. Der Einbau entfernt die drei früheren Einzelhörner.
- Vier Kisten am Vorplatz, im Osthof, an der Südfront und im Wandbildgang. supply_0 bis supply_3 drehen den Deckel am Scharnier auf. Erst dann Entnahme erlauben. Die Endungen _Munition und _Verband schalten den Inhalt unabhängig. Dieselben Modelle dienen als Beute. Handgerät mit Griff und Lautsprecher unter attachments.

Nachbau mit dem gemeinsamen Blender-Start. Für eine Bildprobe zusätzlich east, horn oder box und ein Zielbild angeben.

```sh
art-source/world/reference/run.sh corekit service
```

## Schrein und Übergabe

[Aufstellung](../../art-source/export/world/altar/szene.json) · [Maße](messwerte-altar.json) · [Vorposten](pruefbilder/hoch-shrine-field.webp) · [Siegel und Flammen](pruefbilder/hoch-gifts-field.webp) · [Südmauer](pruefbilder/hoch-stone-field.webp)

- Die Stütze vor dem alten Standort verdeckte die Wiege. Jetzt steht der Schrein bei (1532, 1268, 0) in Spielzentimetern. Das Einbauskript versetzt die sieben Einträge im Endhof samt Licht über relocate. Die 28 Flammen und der Standort stimmen in beiden Zuständen überein. Questmarke und Lautsprecher bleiben an ihren bisherigen Orten.
- Zusammen mit service beim Wechsel auf vorposten verwenden. early_shrine zieht Schrein und vier Kerzenbretter vor. Die 28 Flammen und die Tafelleuchte sind einzeln gesetzt. Im Endhof early_shrine samt Lichtern und Kollision ausblenden. Dort stehen die ursprünglichen Instanzen. Das Ersatzhorn bleibt auf seinem Mast neben dem Schrein. Die drei übrigen Galeriehörner bleiben erhalten.
- Auf der Platte stehen ein Ölgefäß, eine Schale mit gebrauchten Sicherungen, Zettel und ein Wachstablett. Zwei Riegel halten Patience in der Bettung. Bei h7_take_patience klappen sie um ihre Achsen aus dem Weg. Die Waffe selbst am Mittelpunkt unter attachments.patience quer über beide Auflagen setzen. Die Bilder zeigen die Weltteile ohne Waffen. Die Innenaufnahmen verwenden zusätzliches Licht von der Kuppel und der Galerie.
- Erst nach dem letzten Ansturm das Gewehr am Stock-Punkt gegen die Steine lehnen. calder_rifle entfernt es beim Aufheben. Bei der Übergabe verschwindet das lose Siegel auf dem Tablett. Dasselbe Modell mit seiner Rückseite am Kolben anlegen. Beim Waffenmodell von sieben auf acht Kerben umschalten. Waffen, Hände, Gespräch und Zeitpunkte liegen außerhalb der Weltmodelle.

```sh
art-source/world/reference/run.sh corekit altar
```
