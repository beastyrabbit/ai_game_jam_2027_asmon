# Ausbau der Weltmodelle

Die Vergleichsbilder zeigen links die matte Fassung aus 4d97a50 und rechts die neue Konstruktion. Alle Kameras bleiben pro Paar gleich. Bei der Übertragung liest Blender jedes FBX zurück und prüft die drei Detailstufen, UV-Koordinaten, Normalen, Einheiten und alle Punkte der bisherigen Kollisionshüllen. Größen in Bytes für die jeweils bearbeiteten FBX. Die gepackten Größen sind Schätzungen für die gesamte Welt ohne Pflanzen.

## Quartier

[Esstisch und Gang](pruefbilder/hoch-esstisch.webp) · [Betten und Spinde](pruefbilder/hoch-betten.webp)

24 FBX mit 3.583.408 Bytes. Der Tisch hat 20.448 / 6.768 / 1.416 Dreiecke und belegt 653.772 Bytes. Die Bänke haben 3.104 / 760 / 140 Dreiecke. Das Tischgestell hält fünf verschraubte Bohlen. Die sechs Plätze haben tiefe Teller mit abgesetztem Rand, offene Becher mit Henkeln, Stoffservietten und Löffel. Die Decken fallen über die Bettkante. Kissen, Matratzen und Vorhänge haben eigene Säume. Die Halter und Lüftungsschlitze an den Spinden sind modelliert. Das Bodenmaterial liegt nur auf den 24 ausgewählten Feldern. Die bisherigen Möbelpositionen bleiben erhalten. Gesamtstand 42,2–81,4 MB einschließlich der gemeinsamen Materialien.

### Zweiter Durchgang

[Tisch und Wäsche](pruefbilder/hoch-stoff-neu.webp) · [Vorhänge und Betten](pruefbilder/hoch-tuch-neu.webp)

Links steht hier die erste Überarbeitung 720320e. Die fünf neuen FBX haben zusammen 2.100.172 Bytes. Der Tisch hat jetzt 23.072 / 6.540 / 1.416 Dreiecke bei 729.148 Bytes. Die Henkel laufen rund aus. Kleine Schadstellen am Geschirr, Krümel und Standringe verteilen sich ungleichmäßig. Die Tücher hängen an Schlaufen, die Form zwischen den Aufhängungen und am Saum wird berechnet. Decken haben Mulden und einen Umschlag. Alle fünf bisherigen Hüllen sind unverändert. Gesamtstand 42,6–82,2 MB.

### Stofffall im Quartier

[Beide Stoffproben](pruefbilder/hoch-fall-neu.webp) · [Schlafplätze im Raum](pruefbilder/hoch-probebett-neu.webp)

Blender hat genau zwei Stoffstücke berechnet, die Bettdecke und den Vorhang. Links ist bei den Proben der bisherige Stand c8045c6 und im Raum der ältere Stand 720320e zu sehen. Die festgehaltenen Falten werden an Bett, Matratze, Trage, Vorhänge, Wäsche, Leitungen, Planenrand und Unterstand angepasst. Das gespannte Dach behält seine Form. Im Spiel braucht der Stoff keine Simulation. Acht FBX mit 4.118.112 Bytes, unveränderte Hüllen. Gesamtstand 71,1–129,7 MB.

## Landedeck und Nordtor

[Landedeck und Wand](pruefbilder/hoch-landung-neu.webp) · [Nordtor und Zeichen](pruefbilder/hoch-nordtor-neu.webp)

55 FBX mit 16.198.868 Bytes. Die 43 gemeinsam genutzten Karten unter `beschlaege` belegen 28.831.933 Bytes. Gesamtstand 70,3–127,8 MB. Der Deckvergleich zeigt die tatsächlichen Positionen beim Start und lädt die neuen Beschläge aus den FBX. Die große Wand behält Farbe und Relief in 2048². Kleinere Beschläge, Geländer und Steuerkarten verwenden weniger Bildpunkte. Das Nordtor trägt genietete Emailleeinlagen. Die Zahlen 07 und 09 ersetzen zwei bisher gleiche Wandfelder an ihren alten Positionen. 08 behält den bisherigen Dateinamen. Die neuen Aufsätze, Sockel, Leuchten und fünf Geröllgruppen haben keine eigene Spielkollision. Die Wege vom Start und die drei Angriffsrouten am Tor wurden erneut geprüft.

Die Spielmodelle stammen aus den Python-Skripten und den ausgelieferten FBX. Ältere Blender-Dateien zeigen frühere Entwürfe. Keinen kompletten Baukasten mit dem alten Einzelexport über diese Lieferung schreiben.

## Innenhof und zweiter Durchgang am Nordtor

[Innenhof und Schrein](pruefbilder/hoch-licht-neu.webp) · [Küche und Werkstatt](pruefbilder/hoch-hof-neu.webp) · [Zeichen gegenüber 907be41](pruefbilder/hoch-email-neu.webp)

48 FBX mit 12.483.584 Bytes einschließlich der gemeinsam genutzten Ausrüstung und des Zeichens. Gesamtstand 70,5–128,1 MB. Für die helle Keramik wiederholt sich das Steinbild jetzt alle 94 cm vor der Skalierung des Bauteils. Die Rauheit steigt von 0,74 auf 0,83. Am Zeichen sitzen angeschlagene Streifen aus altem Emailleblech, Unterlegscheiben und Rostspuren auf einer runden Grundplatte. Kran, Kessel, Schraubstock, Türbeschläge und Wandprofile haben zusätzliche Bauteile. Die Plane braucht aus mittlerer Entfernung 17.716 statt 31.736 Dreiecke.

Die fünf Arbeitsleuchten im fertigen Hof strahlen breiter und heller, mit weniger Orange. Die Blender-Vorschau verwendet außerdem weniger Staub und mehr Himmelslicht. Diesen Anteil des Lichts in Unreal an die Belichtung anpassen. Die Schaltpunkte und Standorte sind unverändert. Die Bildkarten von Stein, Glas und Metall werden weiterverwendet.

## Halle des Porters

[Halle des Porters](pruefbilder/hoch-halle-neu.webp)

9 FBX mit 1.612.780 Bytes. Gesamtstand 70,6–128,5 MB geschätzt. Die Bruchstellen an den Stützen sind mit einzelnen Messingklammern eingefasst. Drei Linien folgen den Torbögen, Glaseinsätze und helle Wandfelder heben die Durchgänge hervor. Die spiegelnden Stellen auf dem Boden sind Wasser. Bruchstücke, Rampe und Schalter sind an ihren bisherigen Orten geblieben.

## Schleuse und Wurzelschacht

[Schleuse und Wurzelschacht](pruefbilder/hoch-unten-neu.webp)

3 FBX mit 367.412 Bytes. Gesamtstand 70,7–128,8 MB geschätzt. Zwölf schmale Wandrippen mit Luftschlitzen und eingefasstem Führungslicht sitzen vor den alten Wänden. Ihre Einträge stehen am Ende der Liste. Sie erhalten keine neue Spielkollision. Im Schacht folgen zwei Kanäle mit Haltern der Steigung. Die Wegeprüfung, die Durchgangshöhe und die Sicht durch den Schacht bestehen weiterhin.

## Nest und Höhle

[Farbfassung in der Höhle und am Gelege](pruefbilder/hoch-bernstein-neu.webp)

Die älteren Aufnahmen von Nest und Schacht sind farblich überholt. Eier, Fäden, Blasen und Kapseln verwenden jetzt eine neutrale Grundkarte mit Goldtönen. Bodenpolster und Fasern sind wieder türkis und violett. Die Änderung betrifft acht Materialrezepte und alle vier Materiallisten, in denen sie vorkommen. Geometrie und Karten bleiben gleich.

[Nest und Höhle](pruefbilder/hoch-nest-neu.webp)

26 FBX mit 7.115.800 Bytes. Gesamtstand 70,8–129,0 MB geschätzt. Wurzelholz, Rinde und Eihüllen haben unterschiedliche Oberflächen. Auf trockenen Wurzeln streut das Licht breiter. Feuchte organische Häute und Harz behalten gezielte Reflexe. Die neuen Wurzelstreben sitzen hinter der 20-m-Grenze der Kammer. Der Test prüft die Sicht zur Decke und die beiden Durchgänge anhand der sichtbaren Wurzeln.

## Räumer

[Räumer](pruefbilder/hoch-raeumer-neu.webp)

8 FBX mit 3.588.304 Bytes. Gesamtstand 71,1–129,7 MB geschätzt. Die abgenutzten hellen Bleche verwenden wieder das alte Emaillebild, der Gebetszettel hat ein eigenes Faserpapier. Radnaben, Schildnieten und Abdeckungen sind nachgearbeitet. Bei der Bewegungsprüfung liegen die Außenmaße weiterhin bei rund 10 × 7 × 5 m.

## Nachbau und Kontrolle

Im Projektstamm beginnen. `REF` ist der externe Ordner mit den geprüften Eingaben und Karten aus [Deckprobe](referenz-deck.md), einschließlich `material.json` aus dem Schritt `scene` mit `export`. `WORK` ist ein eigener leerer Arbeitsordner außerhalb des Projekts. `PLANTS` enthält Pflanzenbibliothek, Bildatlas, `models.json` und `species.json` aus 3cf786c. Alle drei Verzeichnisse als absolute Pfade angeben. Blender läuft mit gemeinsamer Sperre, niedriger Priorität und halber Kernzahl.

Die vorhandenen Fotos übernehmen, eigene Farbkarten und Steuerkarten neu erzeugen und die Laufspuren berechnen.

```sh
art-source/world/reference/run.sh prepare "$WORK"
```

Die Materiallisten und die Auswahl der 24 Bodenfelder für das Quartier erzeugen.

```sh
art-source/world/reference/run.sh rooms "$WORK/after" "$PLANTS" gedeck quartier
```

Die beiden gespeicherten Raster in `art-source/world/folds/` reichen zum Nachbau. Zum Ändern den Stoff erneut fallen lassen und die beiden JSON-Dateien aus dem Arbeitsordner nach Prüfung dorthin übernehmen.

```sh
art-source/world/reference/run.sh drape "$WORK/studies"
```

```sh
art-source/world/reference/run.sh study "$PWD/art-source/world" "$WORK/studies/after"
```

Für `GROUP` nacheinander `innen`, `landung`, `hof`, `halle`, `unten`, `nest`, `rest`, `stoff`, `halle2`, `hof2`, `unten2` und `krone` einsetzen. Vor `nest` und `krone` die Lichtliste aus der Nestprüfung übernehmen und vor `halle2` die Feuchtemaske erzeugen. Die zugehörigen Befehle stehen unten bei den Räumen. Teile, die mehrere Räume verwenden, stehen in der späteren Gruppe noch einmal. Jede Gruppe im Arbeitsordner exportieren und zurücklesen.

```sh
art-source/world/reference/run.sh rebuild "$WORK/ready" "$GROUP" "$REF"
```

Der nächste Schritt übernimmt die Gruppe in den Spielbestand und erneuert die Messwerte. Die Pfade der Texturen gehören in die Materialliste. Beim FBX-Export bleiben nur die benannten Materialplätze erhalten.

```sh
nice -n 19 python3 art-source/world/reference/deliver.py "$WORK/ready" "$GROUP" "$PLANTS"
```

Alle Materialplätze in den tatsächlichen FBX und die Bilddateien prüfen. Die Anzeige ungenutzter Bilder bezieht sich auf den jeweiligen Lieferstand.

```sh
art-source/world/reference/run.sh audit
```

Bilder in Spielersicht entstehen mit `proof` für `deck`, `bastion`, `landing`, `hof`, `licht`, `handwerk`, `descent`, `halle`, `unten`, `nest` und `rest`. Die Stoffproben entstehen mit `study`. Die Vorherbilder verwenden den damaligen Quellstand und seinen zugehörigen Exportordner als Eingang. Für den Hof bleiben Blickpunkt und Brennweite gleich. Die Beleuchtung ist Teil der Überarbeitung.

```sh
art-source/world/reference/run.sh proof "$PWD/art-source/world" "$PLANTS" "$WORK/after" hof
```

Die Platzierungslisten, Spielschalter, Hofzustände, Dateigrößen und Dreiecke unabhängig prüfen.

```sh
python3 art-source/world/check_install.py "$PLANTS"
```

```sh
python3 art-source/world/check_states.py "$PLANTS/models.json"
```

## Halle des Porters, zweiter Durchgang

[Halle aus Augenhöhe und Bruchstelle an der Stütze](pruefbilder/hoch-bruch-neu.webp)

Links steht e8f1689. Rechts tragen die vier Seiten unterschiedlich beschädigte Schalen mit offenem Kern und verformten Streben. Unter den Beschlägen ziehen sich Oxidspuren nach unten. Die meisten Splitter bleiben am Fuß. Vor den Wänden sitzen jetzt tiefe, gerahmte Glasfelder, Konsolen, gestaffelte Bögen und Einkleidungen. Zwei zusätzliche Lichtquellen am Eingang machen auch die vorderen Bruchstellen lesbar. Alle Standorte, Schalter und Hüllen bleiben erhalten. Die 15 Laufpunkte und der Schacht bestehen die Wegprüfung.

Sieben FBX mit 3.906.436 Bytes, davon fünf für die Halle. Die Stütze hat 26.774 / 7.820 / 4.908 Dreiecke. Vereinfachte Profile an Zifferblatt und Geschützsockel sparen mehr Dreiecke als die Halle neu braucht. Insgesamt 71,0–129,4 MB geschätzt. Die gemeinsame lineare 256²-Maske Seep.png belegt 99.660 Bytes. Die Blender-Aufnahmen zeigen die beabsichtigte Mischung. Die Übernahme in Unreal ist noch zu prüfen.

Für den Nachbau vor der zusätzlichen Gruppe `halle2` die Maske in den Arbeitsordner schreiben.

```sh
art-source/world/reference/run.sh seep "$WORK/ready"
```

## Nest, zweiter Durchgang

[Höhle und Gelege](pruefbilder/hoch-honig-neu.webp)

Links steht die erste Farbkorrektur e8f1689. Jetzt haben Eier und Kapseln einen dunklen Honigkern und hellere Ränder. Das Streifenmuster auf den Bögen ist durch mineralische Poren ersetzt. Gewundene Wurzeln umgeben den Lichtschacht. Die Bodenpolster greifen ineinander. Die alten Ringsegmente haben Beschläge, unter den Eiern liegen zusätzliche Polster und entlang der Galerie kleine Blasen. Die vier spielbaren Gelege behalten ihre Orte. Es gibt keine zusätzliche Gegnerfigur in der Raumprobe.

26 FBX mit 7.340.552 Bytes. Gesamtstand 71,2–129,7 MB geschätzt. Die drei Deckungen, die Durchgänge, die Sicht zur Decke und die Bewegung an drei Zeitpunkten wurden in Blender geprüft. Die neuen Lichtquellen liegen in der Höhlenliste. Die Szene verwendet die vorhandenen Karten, einschließlich des Holzes und des Betons.

Für den Nachbau vor dem Übernehmen der Gruppe `nest` die Beleuchtung zusammen mit der Sichtprüfung erzeugen und aus dem Prüfverzeichnis übernehmen.

```sh
art-source/world/reference/run.sh proof "$PWD/art-source/world" "$PLANTS" "$WORK/after" nest
```

```sh
cp "$WORK/after/check/hoehle.json" "$WORK/ready/hoehle.json"
```

## Hof, zweiter Durchgang

[Hof und Schrein](pruefbilder/hoch-tafel-neu.webp) · [Treppe und Werkstatt](pruefbilder/hoch-handwerk-neu.webp)

Die Aufnahmen zeigen links den vorherigen Hof. Rechts sitzen unregelmäßige Wachslippen und Tropfen über den Kerzenbrettern. Die Dochte haben gebogene Flammen mit rundem Querschnitt. Die leere Tafel trägt einen größeren Ausschnitt der Emaillekarte, einzelne Rostfahnen hängen unter den Schrauben. Am Kran sitzen verstärkte Träger, Laufschienen, Kabel und abgeschlagene Kanten. Die Wandbögen sind tief gestaffelt. Unter der Galerie sitzen abgestufte Träger und Auflager mit Befestigungen. Über den Toren folgen die Einfassungen der Bogenform. Der Treppenlauf hat durchgehende Handläufe, Halter, Seitenlichter und rutschhemmende Einsätze.

14 FBX mit 6.393.224 Bytes. Gesamtstand 71,2–129,8 MB geschätzt. Die Nahstufe der Landekapsel bleibt gleich. Die beiden entfernteren Stufen verwenden weniger Abschnitte und Kleinteile. Das Zelttuch hat ein dünner abgetastetes Raster. Die Hüllen der Treppe und der übrigen Modelle sind unverändert. Die Laufprüfung mit der Auswahl `wege` von `proof` besteht in allen drei Hofzuständen. Sie umfasst im fertigen Hof den Weg über die Galerie und die Zugänge zu den Arbeitsplätzen.

Zum Nachbau nach der Stoffgruppe zusätzlich `hof2` übernehmen. Für die Vergleichsbilder die Auswahlen `licht` und `handwerk` von `proof` verwenden. Die neuen Materialplätze heißen M_Schreinblech und M_Hubwerk.

## Schleuse und Wurzelschacht, zweiter Durchgang

[Schleuse und Pfeiler](pruefbilder/hoch-schleusentor-neu.webp) · [Schacht und Kapsel](pruefbilder/hoch-schachtlicht-neu.webp)

Die vier Pfeiler tragen eigene Blenden mit maßstäblicher Steinstruktur, Metallfassungen und eingelassenem Licht. Rippen und matte Deckenfelder schließen den Gang nach oben ab. Die Leuchten im Schacht sitzen in verschraubten Klemmen. Weniger Licht an den 22 Wandkapseln erhält die Honigfarbe. Das Holz am Wurzelbogen trägt gedrehte Furchen. Die bisherige Kollision bleibt erhalten.

Die Gruppe `unten2` enthält fünf FBX mit zusammen 760.700 Bytes. Die beiden entfernteren Stufen des Deckenkranzes haben weniger Abschnitte. Der Gesamtstand ohne Pflanzen liegt bei geschätzten 71,3–129,9 MB. Die Auswahl `unten` von `proof` erzeugt die vier Aufnahmen und prüft Rückweg, Sperren, Sichtlinien und 15 Gegnerplätze. Die Stichproben auf der Schachtmitte ergeben für die Kollision mindestens 5,97 m Breite und 4,59 m Höhe. Auch die sichtbaren Teile lassen das geprüfte Feld von 4 × 4 m in der Schleuse und auf der Wendel frei. Die vier neuen `SM_Descent_Pfeilerblende` am Ende der Szenenliste erhalten keine Kollision.

## Nest, Wurzeln und Oberlicht

[Gesamtraum und Gelege](pruefbilder/hoch-wurzellicht-neu.webp)

Links steht der Neststand aus 5936a33. Rechts winden sich verzweigte Wurzeln mit wechselndem Querschnitt und aufliegenden Fasern über die Bruchkanten der drei Deckungen. Kleine Harztropfen sitzen an den Gabelungen. Die Fäden spannen sich von Wurzel zu Wurzel. Grünblaues Oberlicht trifft auf die warmen Gelege. Die Honigfarbe der Eier bleibt unverändert. In der Höhlenliste ändern sich acht der 14 Leuchten. Die Blender-Probe hat zusätzlich einen leicht kühleren Hintergrund.

Die Gruppe `krone` erneuert nur `SM_Brut_Deckungsfels` mit 29.620 / 5.244 / 2.844 Dreiecken bei 1.344.652 Bytes und übernimmt die geprüfte Lichtliste wie bei `nest`. Die Hülle bleibt gleich. Das Modell steht auch 24-mal an der Zufahrt. Die Prüfungen `nest` und `landing` bestätigen Laufwege, freie Sicht und Bewegungen. Alle 169 Spiel-FBX haben passende Materialeinträge. Der Gesamtstand bleibt ohne Pflanzen bei geschätzten 71,3–129,9 MB.

## Licht an den Modellen

[Treppe, Werkstatt und Schrein](pruefbilder/hoch-lichtquellen-neu.webp) · [Nur die Kerzen umschalten](pruefbilder/hoch-kerzenlicht.webp) · [Einbau und Zahlen je Raum](lichtquellen.md)

Links steht bei den drei Raumbildern die Fassung 6042985. Rechts leuchten die 14 Treppenlichter nach innen. Eine Arbeitslampe sitzt unter der festen Kranschiene, eine kleine Leuchte unter dem Schreinrahmen. Die Kerzenprobe schaltet ausschließlich die 28 Punktlichter am Schrein um. Die Flammen, die übrigen Lichtquellen und die Kamera bleiben unverändert. Alle Bilder stammen aus Blender Cycles.

Die Gruppe `lampen` erneuert drei FBX mit zusammen 1.448.596 Bytes, 552 zusätzlichen Dreiecken über alle Stufen und unveränderten Kollisionshüllen. Die neun Szenenlisten wachsen um 408.417 Bytes. Die Schätzung für die Welt ohne Pflanzen liegt bei 71,3–130,0 MB. Die wirkliche Paketgröße einschließlich der Listen in Unreal prüfen.

Für den Nachbau nach der Gruppe `krone` die Gruppe `lampen` mit `rebuild` und `deliver` übernehmen. Die beiden Auswahlen `lampen` und `kerzen` von `proof` erzeugen die Aufnahmen. `compare` setzt sie mit der jeweiligen gleichnamigen Auswahl zusammen. Die bisherigen drei Hofbilder liegen unter `before`, alle neuen unter `after`.
