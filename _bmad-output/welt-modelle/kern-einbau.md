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

## Wege durch die Ruine und das Nest

[Schrank](pruefbilder/hoch-locker.webp) · [Offen](pruefbilder/hoch-open.webp) · [Weggabelung](pruefbilder/hoch-fork.webp) · [Ausbruch](pruefbilder/hoch-cutwall.webp) · [Lichtpodest](pruefbilder/hoch-lamp.webp) · [Galerienische](pruefbilder/hoch-relic.webp) · [Wandbild](pruefbilder/hoch-mural.webp) · [Kabine](pruefbilder/hoch-cabin.webp) · [Dachweg](pruefbilder/hoch-climb.webp)

Für diese Gruppe passage bei kits und textureDirs ergänzen. Das Wandbild nutzt die eigene Karte Orisune_C.png als Farbe. Die Küste verwendet die acht Grundformen der internen Planetenkarte mit abgerundeten Buchten und hellem Saum an der Anflugküste. Die Schrift ist ein eigenes Modell. Die untere Ebene und die Rampen verwenden weiterhin die begehbaren Flächen der grauen Räume. Die sichtbaren Felder folgen auch der Drehung und Neigung der Rampen. Der südliche Abschnitt der Brüstung bleibt in landing.

- Beim Ausbruch in jeder der vier Nischen unabhängig breach_0 bis breach_3 auslösen. Erst die intakte Platte mit ihrer Kollision entfernen, dann die Bruchränder zeigen. Drei Nischen liegen im Norden von West nach Ost, die vierte gegenüber im Süden.
- Beim Öffnen des Schranks das vorhandene Blatt um den Punkt pivotCm aus attachments.shotgun drehen. openYawDelta gilt in Unreal-Grad. open_locker schaltet zwischen Start und Ende um, beispielsweise beim Laden eines Spielstands. Die Schrotflinte am Punkt stockCm bis take_shotgun halten. Die kleine Ablage an der Galerie nutzt take_secret_ammo getrennt davon.
- Im Raum mit dem Licht ist nur die Standleuchte am Podest eingeschaltet. Die Aufnahmen der geschlossenen Räume verwenden die tatsächlich gesetzten Lampen und die Helligkeitsanpassung der Kamera. Auf der Galerie kommt Licht aus der Kuppel hinzu.
- In passage.lift stehen die Indizes in der eingebauten Bastionsliste. instanceIndices und lightIndices mit demselben Versatz gegenüber path[0] bewegen. Bei angehängten Lichtern den Versatz nur am übergeordneten Modell anwenden. controlCm markiert den Knopf am unteren Halt. fixedIndices bleibt unten. Beim Einsteigen nest_sperre und nest_einstieg öffnen, zur Fahrt schließen. Am oberen Halt nest_ausstieg und die vorhandene porter_sperre öffnen. Die zugehörigen Leuchten und die Kollision mit den Türblättern schalten. Die Fahrsteuerung bleibt beim Spiel.

Die Standproben zeigen keine Schrotflinte und keine Gegner. Die zusätzliche Sichtprüfung der bewegten Teile, die Betätigung und die Beleuchtung in Unreal sind offen.

```sh
python art-source/world/reference/orisune.py
```

```sh
art-source/world/reference/run.sh corekit passage
```

## Fertiger Hof und Planet

[Truckbucht](pruefbilder/hoch-park.webp) · [Ladefläche](pruefbilder/hoch-load.webp) · [Halter](pruefbilder/hoch-rack.webp) · [Essenausgabe](pruefbilder/hoch-mess.webp) · [Gesuch](pruefbilder/hoch-desk.webp) · [Anflug](pruefbilder/hoch-orbit.webp)

- outlook bei kits ergänzen. Beim Wechsel zum fertigen Hof convoy einblenden. Die beiden Trucks stehen seitlich der Fahrspuren. Jeder hat drei Achsen, sechs Räder, eine Plane über gesonderten Spriegeln, einen Ladeboden und vier getrennte Lichtquellen. Die 13 Leuchten der Gruppe folgen convoy. Neun Gewehre passen an die Stockpunkte in attachments.rifles. Die Siegel und die drei Arbeitsleuchten gehören zum Gestell. Die Bilder zeigen die Plätze vor dem Auflegen der Waffen.
- Die beiden zusätzlichen Ausgaben stehen bei der alten Feldküche. Als Garritys Arbeitsplatz ist der zentrale Kartentisch angenommen. Das Gesuch liegt am Nordwestrand neben der Karte. Die drei Sperren sind separat über boundary_0 bis boundary_2 an den Enden der Kernwege schaltbar. Kollision beim Freigeben entfernen.
- Die Kugel mit einem Meter Radius ist nur im Abschnitt approach angegeben. Sie gehört an die Anflugkamera. Norden ist oben. Den Durchmesser passend zum Bildausschnitt skalieren. Für den Planeten und die Wand genau dieselbe Farbe Orisune_C.png verwenden. Der Anflug ist eine Standprobe mit eigenem Licht für die Kamera. Bewegung und Übergang zur Kapsel bleiben beim Spiel.

```sh
art-source/world/reference/run.sh corekit outlook
```

## Zwei Sonnen und Bodennebel

[Dach am Abend](pruefbilder/hoch-suns.webp) mit dem Wald und den Nebelfeldern aus dem Pflanzenpaket.

Das Spiel liest World/core.json → sky. Für jede Sonne ein gerichtetes Licht anlegen. rayUE zeigt in Strahlrichtung. pitch, yaw und roll in Grad beschreiben dieselbe Drehung. bearingDeg läuft ab Nord über Ost. Die goldene Sonne steht bei 156° und 4° Höhe mit 2,76° Durchmesser, die rosafarbene bei 163° und 7° mit 1,62°. strengthBlender gibt die Vergleichswerte aus Blender an. Helligkeit und Belichtung in Unreal im Verhältnis 13 zu 3,8 abstimmen. Vor H7 sind beide untergegangen.

sky.fog verweist auf die 21 Felder in plants/hain/Nebel.json. Genau einmal laden. Die Orte und Halbachsen stehen in Zentimetern, peakOpacity ist die Dichte vor dem Rauschen. Die Datei bleibt im Pflanzenpaket. daylight.py prüft die Felder und schreibt horizon/sun.json. Als Argument erwartet es den gemeinsamen Exportordner mit plants darunter.

## Zweiter Durchgang von Werkstatt bis Dach

[Schrank](pruefbilder/hoch-locker.webp) · [Innenlicht](pruefbilder/hoch-open.webp) · [Aufzug](pruefbilder/hoch-cabin.webp) · [Aufstieg](pruefbilder/hoch-climb.webp) · [Fuge und Flicken](pruefbilder/hoch-splice.webp) · [Posten](pruefbilder/hoch-ledge.webp) · [Küste](pruefbilder/hoch-mural.webp) · [Anflug](pruefbilder/hoch-orbit.webp)

passage vollständig ersetzen. Die Leuchten im Gang und an der Tafel strahlen kühl. Das warme Schrankvisier bleibt auch bei geschlossener Tür an. Nur das Innenlicht schaltet mit locker_open. Die Nummer und die Prüfkarte liegen zusammen mit dem lackierten Blech auf Locker_C.png. Die alten Lichtschlitze und ihre Punkte fallen mit den ausgetauschten Wandfeldern weg. Orisune_C.png beim Planeten und beim Wandbild neu einlesen. Die Anflugküste ist die helle Bucht neben dem zentralen Meer.

Auf der langen Dachrampe liegen fünf aufgebrochene Platten mit Bruchkern, sechs Flicken und zwei befestigte Kabel am Rand. Die Pfützen liegen auf den ebenen Absätzen. Die Kisten, die Funkstation mit zwei Antennen und das Feldlicht ergänzen die obere Stellung. Die Höhendaten und die Kollision bleiben gleich. Die Bilder zeigen die unmittelbare Umgebung ohne die Fernlandschaft.

[Nachtrag zum Rundgang](rundgang.md#zweiter-durchgang) · Die gesamte Gruppe passage aktualisieren und die zusammengefügten Listen neu schreiben. Die Pendelleuchte über dem vorderen Tisch gehört zu passage in Raum 6. In descent bleibt die Grundaufstellung erhalten. Tischleuchte und Leuchte am Wimpel jeweils einmal über die zugehörigen Einträge in lights laden. Für die neuen Modelle gilt die vorhandene Raumkollision. Die bisherigen Materialdateien bleiben gleich.

## H8 · Der Ring bricht

[Vorher](pruefbilder/hoch-arc.webp) · [Fall](pruefbilder/hoch-drop.webp) · [Danach](pruefbilder/hoch-after.webp) · [Trümmer](pruefbilder/hoch-ground.webp)

ringfall unter kits ergänzen. Das Ereignis steht nach core_install.py in World/core.json unter events.h8_brood_release. Die Höhle selbst bleibt unverändert. Die Zeitwerte beziehen sich auf das Loslassen bei 0,400 Sekunden im Clip. Der Körper schlägt bei 1,933 Sekunden auf. Die zwölf Teile landen bei 1,942 bis 1,990 Sekunden im Clip. Der Clip endet bei 2,400 Sekunden.

- reset vor dem Loslassen setzt die vier Bogenstücke 133 bis 136 in brut/hoehle.json und die 24 zugehörigen Lichtquellen aus caveLightIndices sichtbar. Reststücke, bewegte Teile und Bodentrümmer ausblenden. Bei Neustart aus jedem Zustand alle laufenden Bewegungen verwerfen.
- release schaltet mit intact auch die Ringlichter und die Kollision der vier alten Teile aus. Die vier Reste an der Wand und alle zwölf Teile einblenden. sourceIndex bezieht sich auf die Höhle. instanceIndex und groundIndex sind bereits auf die zusammengeführte bastion/szene.json umgerechnet. Pro Teil die 17 Schlüssel in Weltkoordinaten, Zentimetern und Grad linear abfahren. Keine Physik, Kollision oder Schadensabfrage. Am jeweiligen Bahnende das Teil durch den Haufen am groundIndex ersetzen.
- after beim Laden oder späten Beitritt direkt anwenden. Reste und Trümmer einblenden. Alte Teile, ihre Lichter und alle fallenden Stücke ausblenden. Für einen Einstieg während der Bewegung bestimmt allein die seit dem Loslassen verstrichene Zeit den Stand. [ring_state.py](../../art-source/world/ring_state.py) berechnet die Pose auch beim Zurückspringen ohne vorherigen Zustand.

Die Haufen messen höchstens 33,1 cm einschließlich der in den Boden eingelassenen Unterseite. Die Prüfung deckt die gemeldete Landefläche von X −3694,6 bis −1332,0 und Y 1149,3 bis 2452,4 cm, die drei Felsen, die vier Gelege und die Ost-West-Passage ab. Die Bilder zeigen die Höhle ohne Gegner. Der gemeinsame Lauf mit dem Clip im Spiel bleibt offen.

```sh
art-source/world/reference/run.sh corekit ringfall
```

Für die [dritte Höhlenfassung](nest.md) brut und ringfall zusammen aktualisieren. Die Indizes der 24 Ringlichter reichen jetzt von 51 bis 74. Die Bewegung ist unverändert. Auf dem [Dachweg](pruefbilder/hoch-climb.webp) haben die Risse eine vertiefte, dunkle Bruchkante.

### Fallprobe mit Brutmutter

[Bewegung in der Höhle](pruefbilder/hoch-ringfall.mp4) · [Prüfung der exportierten Dreiecke](../../art-source/world/reference/check_drop.py) · [Bilderzeugung](../../art-source/world/reference/drop_view.py)

Mit dem Körper aus d4efeef1 streifte das westliche Teil von Bogen 135 in der ersten Fassung das Hinterbein in Bild 34 bis 38. Es fällt jetzt anfangs schneller nach unten. Startpunkt, Drehung und Landestelle bleiben gleich. Die Zeit für den Aufprall ist mit 58/30 Sekunden eingetragen.

Der Test lädt die FBX von Körper, Bewegung, alten Bögen und neuen Teilen erneut. Er prüft anhand von drop.ue_world_matrices zwischen Loslassen und Ende alle 1/60 Sekunden, auch zwischen den Bildern des Clips. Bei den zwölf Kombinationen aus vier Körperstufen und drei Stufen der Teile gab es an je 121 Zeitpunkten keine Überschneidung. Lässt man die alten Bögen stehen, ergeben sich in der höchsten Stufe für 133 bis 136 wieder die Kontakte in Bild 35–47, 32–43, 35–51 und 38–45.

Die nächste Haufenmitte liegt 3,01 m vom Umriss des gelandeten Körpers und 3,12 m vom nächsten Deckungsplatz entfernt. Der Radius jedes Haufens bleibt unter 1,05 m. Die drei Felsen stehen unverändert. Zwischen den Messpunkten und im laufenden Spiel ist der Ablauf noch ungeprüft.

Für die Prüfung den Ordner art-source/export/mater aus d4efeef1 als absoluten Pfad angeben. Für den stummen Blender-Film zusätzlich die teaminterne art-source/beetles/brood/Mater.blend zusammen mit Mater.json und den Texturen in einem eigenen Arbeitsordner bereitstellen. Die Kamera am Eingang folgt der Brutmutter. Für den Film jedes zweite Bild des 30-Hz-Clips mit 15 Bildern pro Sekunde abspielen.

```sh
art-source/world/reference/run.sh check_drop "$MATER_EXPORT"
```

```sh
art-source/world/reference/run.sh drop_view "$MATER_PROBE" "$BILDER"
```

## Schweißplatz, Vorräte, Höhle und Ferne

[Aufstellung](../../art-source/export/world/props/szene.json) · [Maße und Dreiecke](messwerte-props.json) · [Schweißplatz](pruefbilder/hoch-weld.webp) · [Blech danach](pruefbilder/hoch-welded.webp) · [Werkzeug](pruefbilder/hoch-bench.webp) · [Sanität](pruefbilder/hoch-stock.webp) · [Gelege danach](pruefbilder/hoch-shell.webp) · [Brücke](pruefbilder/hoch-span.webp)

props nach ringfall unter kits ergänzen. Die Materialien nutzen die vorhandenen Karten in service, fotos und beschlaege. Die Übergänge stehen in World/core.json unter props. Modell, zugeordnete Lichtquelle und gegebenenfalls Kollision gemeinsam schalten.

- Am Schweißplatz liegen zwei Masken auf dem Wagen. Schlauch, Lampe und Gerät mit a2_gear ausblenden, sobald events.a2_welded die geflickte Platte a2_plate zeigt.
- phases.fertig blendet stores mit Werkzeugbrett, sechs Verbandskästen, zwei Sichtschutzwänden und 17 Bodenleuchten ein. Die Kästen haben eine eigene Lampe. Zwei getrennte Lichtbalken beleuchten Werkzeug und vordere Arbeitsfläche. Für die enge Galerie bleibt es beim Funkplatz mit zwei Antennen. Für die Werkstatt ist ein Brett über der vorderen Bank vorgesehen. Die 17 Bodenlichter sparen die Ausgänge aus.
- Bei Zerstörung eines Geleges muss das Spiel das betreffende SM_Brut_Eigruppe aus brut/hoehle.json ausblenden, die beiden über ownerIndex zugeordneten Gelegelichter abschalten und die Kollision entfernen. events.egg_group_0 bis egg_group_3 zeigen in der Reihenfolge der vier Gruppen fünf, fünf, vier und vier Schalen. Beim Zurücksetzen die Schalen ausblenden und das Gelege mit beiden Lichtern wiederherstellen. Am Rand liegen 28 Panzertier-Fossilien, 54 Polster und 35 Faserbüschel.
- Die Zone ferne bleibt vom Turm aus sichtbar und ist unbegehbar. Fluss, Steilwand, Schluchtrand, der 84 m hohe Pfeiler, zwei Abrisse und zwei Lastwagen in der kleinsten Stufe bilden die Kulisse. Die Brückenprobe zeigt den Blick vom Turm ohne Wald und Gelände. Die Fahrzeuge verwenden minLOD 2 und je vier Lichtquellen.
- Den Rauch zwischen baseCm und topCm aus effects.smoke im Spiel erzeugen. events.overflight zeigt zwei Spuren mit eigenem Licht. Über die in effects.streaks angegebene Dauer von zwei Sekunden mit 220 m/s entlang der jeweiligen lokalen X-Achse bewegen. Dann samt Licht ausblenden und für die Wiederholung zurücksetzen. Die Bilder zeigen nur die ruhenden Teile. Effekte, Spielereignisse und Prüfung in Unreal bleiben offen.

check_core.py prüft für den Einbau alle drei Hofzustände einschließlich der aktiven Leuchten. Die kombinierte Liste aus Bastion und jeweils einem Hof enthält beim reinen Wechsel ohne die zusätzliche Sperre für service und altar vor dem Vorposten 228, 228 und 317 aktive Punktlichter. Keine zwei teilen sich eine Position. Die Zahlen enthalten auch weit entfernte und verdeckte Quellen und berücksichtigen keine Ausblendung nach Entfernung. Sie geben keine Bildrate an.

```sh
art-source/world/reference/run.sh corekit props
```

## Fahrt auf der Zufahrt

[Aufstellung und Fahrzeug](../../art-source/export/world/outlook/szene.json) · [Radprüfung](../../art-source/world/reference/check_truck.py) · [Vorne](pruefbilder/hoch-park.webp) · [Hinten](pruefbilder/hoch-load.webp)

Für einen fahrenden Truck outlook.vehicle aus World/core.json verwenden. Die Daten unter vehicle sind lokal in Unreal-Zentimetern. +X zeigt nach vorn, +Y nach rechts. Der Ursprung liegt auf der Fahrbahn. Die beiden Hoftrucks und die beiden Fernfahrzeuge verwenden dieselben Teile. Zum Übernehmen eines geparkten Fahrzeugs die vorhandenen sechs Kinder und vier Lichtquellen weiterverwenden. Keine zweite Kopie anhängen.

- body ist der Rumpf mit den bisherigen vier Kollisionskörpern. wheel ist ein Rad ohne eigene Kollision. Die sechs Einträge in wheels enthalten die Achsmitten cm und radiusCm 74,3. Vorderachse bei X 288 cm, beide hinteren Achsen bei −134 und −309 cm. Spurweite 235,4 cm. Die Reifenaußenkante der laufenden Fläche bleibt im Stand innerhalb der 3,04 m Gesamtbreite.
- Am Radmittelpunkt um die Hochachse lenken, nur wo steerable gesetzt ist. Die Begrenzung auf 35° gilt pro Rad. Den Montagewinkel yaw addieren, dann um die lokale Y-Achse rollen. Für Unreal Pitch in Grad den vorzeichenbehafteten Radweg durch den Radius teilen, mit 180/π und spinSign multiplizieren. Die linke Seite ist um 180° gedreht. Keine negative Skalierung. Bei Kurven je Rad den eigenen Weg verwenden.
- seats.driver links und seats.passenger rechts markieren die Sitzflächen in Fahrtrichtung. Die Sitzflächen sind eingebaut. Die Scheiben bleiben dunkel und undurchsichtig. Die Figuren, das Lenken und die Fahrt übernimmt das Spiel.
- lights enthält die vier echten Punktquellen am Rumpf. head links und rechts je 465 cd warmweiß, tail je 24 cd rot. role benennt das Paar. Die Linsen teilen sich ein rotes Material ohne Bilddatei. Die Leuchten beim Wechsel ins Fahrzeug lokal am Rumpf mitführen.
- Die Prüfung lädt beide FBX erneut. In drei Detailstufen ergeben sechs Rollwinkel, vier starre Räder und zwei Räder mit je 15 Lenkwinkeln zusammen 612 geprüfte Stellungen. Die Achsstangen greifen absichtlich in die Naben ein und sind von der Prüfung ausgenommen. Die Freigängigkeit bei Federweg und die Fahrprobe im Spiel sind offen.
