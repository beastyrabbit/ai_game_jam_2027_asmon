# Übergabe der Nordzufahrt

## Ziel und Grenzen

Die nördliche Zufahrt im verwitterten Anfangszustand zeigt zwei Baumfamilien, vier Unterholzarten und die gealterte Militärstraße auf dem bestehenden Gelände. Maßstab für die Wirkung aus Augenhöhe sind die Dschungelplaneten von Helldivers 2. Der [Bildbericht mit Vergleich und Fotoquellen](nordtor.md) dokumentiert den Ausschnitt. Weder der übrige Wald noch der geräumte Zustand gehören zu dieser Probe.

## Auszüge aus den Nutzerurteilen im Wortlaut

- „Vorher war das deutlich besser verteilt und dichter und so weiter.“
- „Die kleinen Holzwege sind cool, die haben wir vielleicht noch so. Wir brauchen aber auch wirklich große Straßen, mit Lampen und sowas, für den großen Eingangsweg.“
- „Ich sehe nicht so wirklich den Unterschied. Das heißt, wahrscheinlich ist es gut.“ Das bezog sich auf die Auflösung.
- „Ich sehe schon wieder, dass es teilweise nicht richtig funktioniert, weil der Baum auch so einen ganz komischen Glanz hat, den kein Baum jemals, jemals irgendwann gehabt hätte.“
- „Okay ich glaube, das ist für den Moment in Ordnung. Wie gesagt benutz bitte auch diese Ideen, dass du dir Vorlagen holst und mit diesen Vorlagen arbeitest, um dann irgendwas zu generieren, für alle anderen Themen auch“ Das bezog sich auf die vierte Bruchstellenprobe.

Für die Nordzufahrt selbst liegt bisher kein Nutzerurteil vor.

## Versuche und Sicherungen

1. Die [8-m-Probe](bruchstelle.md) diente als Material- und Formtest. Für den [Vergleich der Exportvarianten](bruchstelle-unreal.md) entstanden eine dichte und eine abgestufte Fassung. Die [Mischauflösung](bruchstelle-budget.md) hält Boden und Rinde bei 2048 Pixeln und nutzt 1024 pro Blattfeld und Betonplatte.
2. [Revision 03](bruchstelle-03.md) zeigte zu polsterartige Sandsäcke, eine übertriebene Wasserspiegelung und glänzende Borke. [Revision 04](bruchstelle-04.md) ersetzte die Sackhüllen, reduzierte den Glanz und setzte die Umleitung vor die Gefahrenstelle. Das Waldpanorama gehörte nur zur Einzelprobe.
3. Die erste Nordzufahrt übernahm Tor, Rinnen, Höhen, Mastpositionen und den projekteigenen Himmel. Die wiederkehrenden Kronen, flachen Pilze, das gleichmäßige Blattlicht und die rhythmischen Straßenschäden waren auffällig.
4. Die zweite Probe ergänzt eine zweite Wuchsform pro Familie, Luftwurzeln, eigene Pilzmaterialien und Unterseiten, Blattdicken, Reisig, örtliche Fugenschäden und atmosphärische Tiefe. Die erste Nebeldichte verschluckte das Tor. Ein Ausbruch in der Radspur wurde nach der Höhenprüfung zum Rand verschoben.

5. Die dritte Probe ergänzt den Geländeanschluss, eine neutrale Lichtkontrolle, versetzte kleinere Bäume, breite Astansätze, nach Alter gestaffelte Blätter sowie einzelne Kolonien an Rindenverletzungen. Die Platten zeigen ausgebrochene Fugen und Abrieb. Laub sammelt sich auf einzelnen Rostabschnitten.
6. Die vierte Probe korrigiert die Stufen am Astansatz, die keilförmigen Wiederholungen an den Querfugen und die scharfen Ränder der Laubinseln. Eine schräge Grauaufnahme zeigt den Übergang in die Stützen. Die 3D-Leitung prüfte alle elf Originalbilder von Probe 04 und gab die Fernwirkung, Straße/Blickachse, Licht und die Brettwurzel-Rinde frei, lehnte die Nahansichten jedoch mit einer siebenstufigen Mängelliste ab.
7. Die [Einzelprobe zu Punkt 1 und 2](nordtor-p12.md) überarbeitet nach zwei Korrekturrunden gezielt die Großblattpflanze (`Faltsegel`) und den Stützwurzelbaum (`Stelzast`): geschlossene 3D-Blattschale mit sieben plastischen, glatten Segelfalten, gebogenen Seitenadern, warmer rotbrauner Unterseite (`Falte_Unten`) und tiefem Bodenansatz mit Scheiden, Erde und welken Resten sowie OpenVDB-Voxel-verschmolzener Stamm mit straffen Astkragen, rindengrat-gewichtetem Dezimieren, wuchsrichtungs-treuen UVs (max. `7,50`), weichem Vertex-Color/AO-Rindenritzen-Moos und Flechten sowie beblätterten Lianen. Stand 04 blieb unverändert erhalten. Die 3D-Leitung nahm Punkt 1 und 2 ab (Budget-Probe 112,95 MB, alle 6 FBX bestanden).

### Unreal-Materialverdrahtung für Punkt 1 und 2 (ohne Zusatztexturen)

- **`Stelze` (Rindenritzen-Moos & Flechten via Vertex Color `Col`):** Das FBX exportiert das Vertex-Color-Attribut `Col` (sRGB/Byte). Im Unreal-Material wird `VertexColor.R` mit `(0,28 + 1,45 * (1 - T_Borke_ACTR.R))` multipliziert und über `MapRange (0,14..0,62 -> 0..0,88, clamped)` auf ein mattes Moosgrün (`BaseColor` linear `(0,048, 0,095, 0,024)` bis `(0,095, 0,155, 0,038)` über `Detail.png`, `Roughness = 0,97`) geblendet. `VertexColor.G * T_Borke_ACTR.R` über `MapRange (0,24..0,72 -> 0..0,50, clamped)` mischt zarte salbeigrüne Krustenflechten (`(0,16, 0,21, 0,12)` bis `(0,26, 0,30, 0,19)`) auf trockene Rindenplatten.
- **`Falte_Unten` (rotbraune Unterseite auf bestehender `Atlas`-Karte):** Aus `Atlas_Color` wird die Luminanz (`Desaturation`/`Dot` mit `(0,2126, 0,7152, 0,0722)`) über `MapRange (0,025..0,24 -> 0..1, clamped)` auf einen warmen Rotbraun-Verlauf (`(0,24, 0,052, 0,024)` in der Spreite bis `(0,56, 0,175, 0,068)` auf Adern und Mittelrippe) gemappt, mit `50 %` AO (`Atlas_ACTR.R`) abgedunkelt (`Roughness >= 0,76`) und über `TwoSidedFoliage` (`SubsurfaceColor` warm rostrot `(0,55, 0,14, 0,045)`, gesteuert über `1 - Atlas_ACTR.B`) hinterleuchtet. Für einseitige Fernstufen (`B1`/`B2`) trennt `TwoSidedSign` Ober- (`Falte`) und Unterseite (`Falte_Unten`).
- **Mitnahme-Notizen der 3D-Leitung für den Gesamtzusammenbau:** Stiel-zu-Blatt-Ansatz bei `Faltsegel` noch weicher anlegen und die 7 Faltrippen leicht unregelmäßiger fächern; Adern-Stufung auf `Falte_Unten` glätten; im Hintergrund der 50-cm-Astansicht flache Kronen-Blattstreifen etwas natürlicher profilieren und Flechten-Maske noch stärker an raue Rindenstellen binden.

Die Verzeichnisse der beiden Bruchstellenfassungen, der Größenprobe, aller vier Nordzufahrten sowie der separaten Einzelprobe zu Punkt 1 und 2 bleiben als getrennte lokale Sicherungen erhalten. Die hochaufgelöste vierte Quelle heißt `Quelle.blend`, die Einzelprobe `Quelle_P12.blend`. Der Arbeitsbaum enthält die [Importliste](../../art-source/export/plants/nord/Nord.json) (Stand 04, vor dem Ja der 3D-Leitung unverändert) sowie die kompakten Kontroll- und Vergleichsbilder. Die großen Quellen und Testarchive bleiben lokal.

## Werkzeugkette

Die lokale vierte Fassung verwendet `prep.py` für die Karten, `model.py` für Geometrie, Materialgraphen und Instanzen und `render.py` für die Ansichten. `run` startet Blender unter der gemeinsamen Sperre. Die Modi `high`, `export` und `final` erzeugen die dichte Quelle, die Importdateien und die Bilder. Die dichte Quelle und die drei Spielstufen nutzen dieselben parametrischen Formen mit unterschiedlicher Abtastung. `optimize.py` komprimiert die PNG-Dateien verlustfrei. `check.py` liest die FBX-Daten über den vorhandenen [FBX-Prüfer](../../art-source/plants/breach_ue/readback.py) zurück, `route_check.py` misst den Straßenquerschnitt und `budget.py` erstellt das Testarchiv. `deliver.py` kopiert die geprüften Dateien in den Arbeitsbaum. `validate.py` kontrolliert Bildverweise und Dateigleichheit.

## Maße und Prüfstand

- 40 × 42 m von 58 bis 18 m West und 88 bis 130 m Nord. Sieben Module mit 6 m Länge, 8 m breite Fahrbahn, 8 m Anstieg je 102 m, Truckmitte bei 40 m West. Das Nordtor ist zu Beginn offen.
- 3.492 Instanzen, davon 44 Bäume. 17 Bauteile mit je drei Stufen und 19 Materialdefinitionen. Alle 51 FBX-Dateien wurden auf Geometrie, UV-Fläche, Verzerrung, Einheiten und Materialplätze geprüft. Die 25 Karten sind den Bauteilen über die Importliste zugeordnet.
- Der geometrische Freiraumtest prüft Punkte von Bäumen, Stauden und Masten unter 4,8 m Höhe im Fahrbahnkorridor. Die vorgegebene [Route](../../art-source/export/plants/hain/Zufahrt.json) ist unverändert. Die geprüften Radspuren unterschreiten außerhalb der Fugen die Sollhöhe um höchstens 9,2 mm.
- Das Testarchiv für Wald, Boden und Straßen misst 111.312.210 Byte bei 120.000.000 Byte Zielgröße. Das ist eine Schätzung auf Basis einer Auswahl von Modellen mit BC-Karten und Mips. Der Unreal-Cook steht aus.

## Mängel und nächster Schritt

Nach der Sichtprüfung von Probe 04 und der finalen Korrekturrunde liegen der 3D-Leitung nun die aktualisierten 15 Vergleichsbilder zu Punkt 1 (`Faltsegel`) und Punkt 2 (`Stelzast`) aus 50 cm und 2 m in Grau, Neutral-Tag und Netz vor (Budget-Probe 112,95 MB von 120 MB). Nach ihrer Freigabe folgen in fester Reihenfolge Punkt 3 (Baumpilze), Punkt 4 (Kannenpflanzen), Punkt 5 (Boden und Gras), Punkt 6 (Beton) und Punkt 7 (Himmel-Relief im Rückblick) sowie die Übernahme in die Gesamtszene und den Unreal-Test. Die übrige Karte wird erst nach der Freigabe dieser Probe bearbeitet.
