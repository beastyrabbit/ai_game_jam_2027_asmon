# Graue Räume

Stand 2027-01-01. Spielbarer Grundriss aus einfachen Klötzen, erzeugt aus [graybox_layout.py](../../art-source/world/graybox_layout.py). Noch nicht in Unreal geöffnet.

![Untere Ebene von oben](pruefbilder/grau-plan-oben.webp)

![Nest von oben](pruefbilder/grau-plan-nest.webp)

Rot sind Personen in Spielergröße und herausnehmbare Teile, Gelb sind Rampen.

## In Unreal übernehmen

Es gibt zwei gleichwertige Wege:

1. **Textliste** `art-source/export/world/graybox/graybox.json`: 619 Klötze mit Mitte, Größe und Drehung in Unreal-Zentimetern. Passt direkt auf `AOutpostArena::Block`. Dazu Startplätze, Gegner, Lichter und sichere Flächen als `markers`.
2. **Modelle** `art-source/export/world/graybox/*.fbx`: je Raum eine Datei. Alle an die Stelle (0, 0, 0) setzen, dann passt alles zusammen. Maßstab 1, keine Drehung, Kollision liegt als `UCX_` bei.

- Norden ist in Unreal -Y. Der Ursprung liegt in der Mitte des Innenhofs am Boden.
- Decken sind eigene Dateien mit `_decke`.
- Herausnehmbar: `sperre_osttor`, `sperre_suedtor`, `bodenplatte_porter`, `letzte_tuer`, `tuer_rueckweg`, `schleusentor_oben`, `schleusentor_unten`. Das Spiel öffnet oder entfernt sie. `wandbild` bleibt stehen.
- `tuer_rueckweg` geht nur von innen auf, sonst überspringt man die ganze Ebene.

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
- 7.428 Dreiecke, 619 Kollisionsformen, 35 Modelldateien mit 1,9 MB.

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

- Rückweg aus der Höhle nach dem Boss: Im Raumplan steht keiner. Bis zur Klärung führt nur der Schacht zurück.
- Ob 44 m für elf Gegner zu weit sind, zeigt erst das Probespielen. Der Durchmesser steht als eine Zahl im Skript.
