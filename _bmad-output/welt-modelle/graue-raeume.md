# Graue Räume

Stand 2027-01-01. Spielbarer Grundriss aus einfachen Klötzen, erzeugt aus [graybox_layout.py](../../art-source/world/graybox_layout.py). Noch nicht in Unreal geöffnet.

![Untere Ebene von oben](pruefbilder/grau-plan-oben.webp)

![Nest von oben](pruefbilder/grau-plan-nest.webp)

Rot sind Personen in Spielergröße und herausnehmbare Teile, Gelb sind Rampen.

## In Unreal übernehmen

Es gibt zwei gleichwertige Wege:

1. **Textliste** `art-source/export/world/graybox/graybox.json`: 771 Klötze mit Mitte, Größe und Drehung in Unreal-Zentimetern. Passt direkt auf `AOutpostArena::Block`. Dazu Startplätze, Gegner, Lichter und sichere Flächen als `markers`.
2. **Modelle** `art-source/export/world/graybox/*.fbx`: je Raum eine Datei. Alle an die Stelle (0, 0, 0) setzen, dann passt alles zusammen. Maßstab 1, keine Drehung, Kollision liegt als `UCX_` bei.

- Norden ist in Unreal -Y. Der Ursprung liegt in der Mitte des Innenhofs am Boden.
- Decken sind eigene Dateien mit `_decke`.
- Herausnehmbar: `sperre_osttor`, `sperre_suedtor`, `bodenplatte_porter`, `letzte_tuer`, `tuer_rueckweg`, `schleusentor_oben`, `schleusentor_unten`. Das Spiel öffnet oder entfernt sie. `wandbild` bleibt stehen.
- `tuer_rueckweg` geht nur von innen auf, sonst überspringt man die ganze Ebene.

## Außenbereich ab Soft Landing

Vorläufige Aufteilung nach Kernkarte 8728ea6. [exterior.py](../../art-source/world/exterior.py) führt die Maße in Metern. Die Bilder oben zeigen den älteren Innenraumstand. Die neuen Klötze stecken in derselben JSON-Liste. Für FBX den Innenhof ersetzen und alle neuen Teile ergänzen.

- Start bei (−38, 212, 8) vor der Kapsel. Das Deck ist 72 × 40 m groß. Die 8 m breite Spur fällt auf 102 m um 8 m ab. Die Seitenflächen sind einstweilen eben geneigt. Die A1-Positionen sind als Marker erfasst. Der [Räumer](raeumer.md) steht östlich des Baums und schiebt ihn nach Westen. Mit `build_graybox.py --markers` nur die JSON-Liste aus der Quelle neu aufbauen.
- Der Abschnitt `outside` nennt die herausnehmbaren Sperren. Zur Ankunft `tor_nord` öffnen. `sperre_vorplatz` hält die beiden Flanken bis H2 zu. Danach diese Sperre und die beiden inneren Tore entfernen. Die äußeren Tore bleiben getrennt steuerbar. Hinter Ost- und Südtor liegen vorläufige Auslaufstücke.
- Die Mauer reicht von −90 bis +66 m und von −66 bis +88 m. 8 m Höhe sind eine Annahme aus zwei Reihen Mauerfeldern. Der Aufzug bekommt freie Fahrt durch einen ausgesparten, ummauerten Schacht.
- Uhrturm bei (42, 12), Spitze 68 m. Der Umgang liegt auf 56 m. Die Leiter hat zwei Anschlusspunkte in `outside.ladder`. Klettern muss das Spiel übernehmen. Die drei Fronten sind von unterschiedlichen Stellen des Umgangs sichtbar. Für den steilen Blick zum oberen Rand des Osttors gibt es einen Tritt und ein Sichtfenster in der Brüstung.
- Nach dem Boss zusätzlich `sperre_dach` öffnen. Ein neuer Ausgang bei 315° führt von der Galerie über zwei Rampen zum Podest (12 × 6 m, +24 m). Der Aufgang erreicht das Podest von hinten, damit die Sicht nach Süden frei bleibt. Den Sumpf vertritt ein Prüfpunkt. Die graue Kuppel bleibt über dem Zugang offen.

**Laufprobe** bei 5,2 m/s mit offenen Toren. Von der Kapsel zum Nordtor 23,9 Sekunden. Von dort außen über die Ostflanke zur Südmauer 39,4 Sekunden. Von der Galerie zum Dach 15 Sekunden. Die Leiter selbst, das Schalten der Tore und die Sperren vor H2 sind noch nicht im Spiel getestet.

## Rückfahrt nach dem Boss

Die letzten drei Eier bleiben vor dem Aufzug und sind als Gruppe `nest_letzte_eier` entfernbar. Hinter ihnen wartet eine geschlossene Kabine mit 5 × 5 m Innenfläche. Die Skizzen oben zeigen den Stand vor dem Aufzug.

Das Spiel liest `lift` aus der JSON-Datei. Beim Tod der Brutmutter (`broodmother_dead`) automatisch einschalten und die beiden Türen aus `openAtBottom` öffnen. Nach dem Einsteigen beide schließen. Die drei Teile aus `movingZones` samt Insassen gemeinsam verschieben, ohne Drehung. `path` enthält die Bodenmitte in Weltkoordinaten. Für die Modelle am Weltursprung jeweils die Differenz zum ersten Punkt verwenden. Den geraden Teilstrecken folgen. Oben nur `openAtTop` öffnen. Die beiden festen Sperren bleiben an ihren Haltestellen. Die Spiellogik für Auslösung, Mitfahrt und Nachzügler liegt bei der Technik.

Der südliche Umweg hält die Kabine vom Gewölbe frei. Die Prüfung umfasst das gesamte Volumen auf allen drei Teilstrecken sowie Fußwege nach Entfernen der Eier und bei geöffneter Zieltür. Beide Türen haben 5 × 4,6 m frei. Das spätere Gelände muss den Fahrweg berücksichtigen.

## Maße

| Ort | Maß |
| --- | --- |
| Eingangshalle | 10 × 30 m, 18 m hoch, Loch im Dach |
| Raum mit Licht | 16 × 16 m, 7 m hoch |
| Gang | 5 m breit, 4,5 m hoch, 35 m lang, vier Nischen für Ausbrüche |
| Innenhof | 44 m Durchmesser, Galerie auf 6 m, 5 m breit. Treppe 5 m breit |
| Halle des Porters | 32 m Durchmesser, 9 m hoch, vier Säulen |
| Quartier | 14 × 22 m, 5 m hoch |
| Schleuse | 18 m lang, 6 m breit, zwei Tore mit 4,5 m |
| Wurzelschacht | 6 m breit, 5 m hoch, anderthalb Umdrehungen, 20 m abwärts |
| Gang mit Wandbild | 6 m breit, 6 m hoch, 28 m lang |
| Höhle | 40 m Durchmesser, 20 m hoch, Nische hinten |

## Geprüft

[check_graybox.py](../../art-source/world/check_graybox.py) läuft mit einer Figur von 1,84 m Höhe und 0,72 m Breite durch alle Räume, wie im Code des Technik-Threads. Ergebnis: [pruefung-graybox.json](pruefung-graybox.json).

- Alle Wege sind begehbar, auch der obere Weg über Galerie und Treppe und der ganze Weg ins Nest.
- Alle Durchgänge sind mindestens 4 m breit und hoch. Die engsten sind die Schleusentore mit 4,5 m und der Gang mit 4,5 m Höhe.
- Von jedem geprüften Eingang sieht man den nächsten Ausgang. Im Hof sieht man vom unteren Eingang Ausgang und Treppenfuß, in der Höhle von der Schwelle die Deckenmitte.
- Keine offenen Stellen in Wänden und Böden an 36 Prüfpunkten.
- Reine Laufzeit bei 5,2 m/s: untere Ebene unten herum 42 Sekunden ab Vorplatz, Rückweg 10 Sekunden, von der Halle des Porters bis zur Höhle 26 Sekunden.
- 9.252 Dreiecke, 771 Kollisionsformen, 57 Modelldateien mit 2.541.180 Bytes.

Nicht geprüft: Kampf, Kamera im Spiel, Import in Unreal.

## Abweichungen zwischen Bild, Raumplan und Bau

| Thema | Bild | Raumplan | Gebaut |
| --- | --- | --- | --- |
| Größe des Hofs | wirkt sehr groß | keine Zahl | 44 m, in 8 Sekunden zu durchqueren |
| Dach des Hofs | dunkle Kuppel mit Löchern | "Offen", Bäume durch zwei Stockwerke | oben offen. Die Kuppel kommt als Form dazu, sie ändert am Kampf nichts |
| Ausgänge des Hofs | drei Tore ins Freie | ein Weg hinein, einer hinaus | Nordosten hinein, Westen hinaus. Tore im Osten und Süden sind gebaut, aber gesperrt, bis der Posten steht |
| Lage der Halle des Porters | nicht zu sehen | unter dem Hof gezeichnet | im Westen des Hofs. So entsteht eine Schleife, und der Rückweg bleibt kurz |
| Mitte des Hofs | schwebende Maschine | Uhrturm "in der Mitte" des Outposts | Maschine in der Hofmitte. Der Uhrturm braucht einen Platz im Gelände, das klärt die Karte |
| Treppen | Stufen | keine Angabe | Rampen. Im Baukasten bekommen sie Stufen, laufen wird man weiter auf der Rampe |
| Felsen in der Höhle | groß und breit | drei dicke Felsen | 4 m breit, 3,5 m hoch. Breiter verdecken sie zwei Eiergruppen |
| Galerie in der Höhle | rundum, mit Eiern | nicht genannt | fehlt im Grundriss, kommt als Form ohne Begehung |

## Offen

- Ob 44 m für elf Gegner zu weit sind, zeigt erst das Probespielen. Der Durchmesser steht als eine Zahl im Skript.
