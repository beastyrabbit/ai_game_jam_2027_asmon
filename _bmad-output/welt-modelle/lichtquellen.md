# Lichtquellen der Welt

**Mit der Spieländerung W3 einbauen.** Die indirekte Beleuchtung ist im Spiel aus. Der leuchtende Werkstoff zeigt die Flamme oder die Linse. Ein zusätzliches Licht an derselben Stelle beleuchtet die Umgebung. Der alte Import würde kurze Reichweiten bis 100 cm auf 20 m und geringe Stärken auf mindestens 2 anheben. Die neuen Listen damit nicht laden.

[Treppe, Werkstatt und Schrein](pruefbilder/hoch-lichtquellen-neu.webp) · [Kerzenprobe](pruefbilder/hoch-kerzenlicht.webp) · [Messwerte und Orte der höchsten Überlappung](messwerte-licht.json)

## Einlesen

- In `lights` gilt für `kind: "point"` die Stärke `intensityCd` in Candela mit quadratischem Abfall, die lineare Farbe `colorLinear` und der Radius der Lichtquelle `diameterCm / 2`. Die Wirkung endet bei `rangeCm`. Bis `maxDrawCm` weich ausblenden. Bei fester Belichtung und Sonne 7 bei Bedarf einen gemeinsamen Faktor für alle Candela-Werte bestimmen.
- `ownerIndex` zählt ab null in der jeweiligen Liste `instances`. `cm` enthält die fertig gedrehte und skalierte Position im Koordinatensystem der Liste. Beim Räumer den Fahrzeugursprung genau einmal anwenden. Beim Anhängen an bewegliche Teile die aktuelle Weltposition erhalten. `hidden` und `switch` wie beim zugehörigen Modell anwenden. Alle acht Lampen am Zifferblatt beginnen ausgeschaltet. Die Glocke behält ihr eigenes Licht.
- `source` bezeichnet die Art der Lampe. Jede Kerze hat 1,15 cd und 2,4 cm Durchmesser. Die Reichweite beträgt 35 cm am Schrein und 60 cm im Quartier. Für unabhängiges Flackern auch die Position verwenden, da sich sieben Kerzen denselben Halter teilen. Keine Echtzeitschatten an Kerzen, Wandfugen oder Anzeigen.
- Die übrigen Einträge behalten den bisherigen Weg über `powerW` und `aimCm`. Fehlende Reichweiten wurden auf das 1,24-Fache des Zielabstands begrenzt, mindestens 125 cm. Himmelslicht nur einmal verwenden, graue Testbeleuchtung beim Wechsel abschalten. Immer nur einen Hofzustand laden. Die Vergleichsaufstellung `hochkultur/hof.json` bleibt außerhalb des Spiels.
- Als erste Schattenprobe das Kranlicht, im Quartier eine Hängelampe und auf dem Deck höchstens zwei Flutlichtköpfe einschalten. Durchscheinen im Spiel an dünnen Wänden, am Kapselrand und unter der Galerie von der Rückseite kontrollieren. Die kurze Reichweite allein schließt es nicht aus. Die Wandfugen reichen höchstens 36 cm und blenden bis 6,5 m aus.

## Entfernte Flächenlichter

| Ort | Entfernt | Ersatz |
| --- | --- | --- |
| Fertiger Hof | 39 × 175 W und 5 × 209 W | 39 Feldlampen, Kranlicht, Tafellicht und einzelne Kerzen |
| Halle und Schleuse | 8 × 322 W und 2 × 264 W | Leuchten an Bögen, Pfeilern und Rippen |
| Quartier | 3 × 491 W, 1 × 52 W und 3 × 48 W | Drei Hängelampen und 28 Flammen |
| Landung | 2 × 6.900 W und 1 × 475 W | Zwei Strahlerköpfe je Mast mit je sechs Linsen, 14 Kabinenstreifen und fünf Lukenlichter |

Die bisherigen Quellen an Lichtrippen, schwebender Maschine und Deckenkranz bleiben erhalten. Im [Nest](nest.md) beleuchten jetzt auch die Eier und das frische Harz ihre Umgebung. Die Tabelle erfasst die Grundaufstellung. Die zusätzlich schaltbaren Gruppen für den [Spielkern](kern-einbau.md) werden getrennt gezählt.

Die [Ergänzungen zum Rundgang](rundgang.md#zweiter-durchgang) enthalten zwei eigene Punktlichter für Pendelleuchte und Wimpel. Beide gehören zur Gruppe passage und sind im Test der Lichtpositionen enthalten. Die folgende Tabelle bleibt bei der Grundaufstellung.

## Anzahl und räumliche Überlappung

Die Tabelle zählt die Lichtlisten einschließlich ausgeschalteter Lampen. Die beiden letzten Spalten zeigen, wie viele Lichtreichweiten an einem einzelnen Ort zusammentreffen können. Die erste davon berücksichtigt nur neue Punktlichter, die zweite auch die bisherigen Quellen. Wände, Blickrichtung und Ausblendung können den Wert senken. Für die ganze Welt steht der Räumer an seiner Startposition. Die Raumzeilen zählen nur die zugeordneten Quellen, die Weltzeilen berücksichtigen auch Überschneidungen zwischen Räumen. Tageslicht ist ausgenommen.

| Bereich | Alle | Davon neu | Max. neu | Max. alle |
| --- | ---: | ---: | ---: | ---: |
| Dach | 4 | 4 | 2 | 2 |
| Deck | 26 | 26 | 4 | 4 |
| Außenhof | 21 | 19 | 4 | 4 |
| Kapsel | 32 | 31 | 5 | 6 |
| Mauer | 11 | 9 | 3 | 3 |
| Spitzen | 2 | 2 | 1 | 1 |
| Uhrturm | 9 | 8 | 2 | 2 |
| Hof fertig | 198 | 184 | 12 | 14 |
| Bosshöhle | 86 | 80 | 8 | 14 |
| Schleuse | 108 | 106 | 5 | 6 |
| Wurzelschacht | 249 | 216 | 2 | 5 |
| Räumer | 10 | 10 | 10 | 10 |
| Eingangshalle | 267 | 262 | 2 | 5 |
| Porter-Halle | 144 | 136 | 4 | 7 |
| Quartier | 131 | 128 | 8 | 9 |
| Rückweg | 80 | 76 | 1 | 3 |
| Hof Ruine | 113 | 99 | 2 | 11 |
| Hof Vorposten | 113 | 99 | 2 | 11 |
| Welt mit Ruine | 1293 | 1212 | 10 | 15 |
| Welt mit Vorposten | 1293 | 1212 | 10 | 15 |
| Welt mit fertigem Hof | 1378 | 1297 | 12 | 15 |

Die separate [Schlusskulisse H9](dach.md) ergänzt bei Aktivierung fünf weitere, weit entfernte Punktlichter. Sie ist in den obigen Zahlen aus dem normalen Spielbetrieb ausgenommen. Das Maximum im fertigen Hof liegt am Schrein. Die Zahlen sagen nichts über die Anzahl sichtbarer Lichter pro Bild oder die Bildrate aus. In Unreal bei 1920 × 1080 im Hof und am Schrein Bildzeiten von Prozessor und Grafikkarte mit und ohne Einzellichter messen. Ziel sind 60 Bilder pro Sekunde.

## Nachweis

Blender liest die höchste Detailstufe aus den FBX zurück. Der Test prüft die Lage an der leuchtenden Fläche und die Umrechnung von 1.746 Positionen auf 49 Modelltypen über alle Listen einschließlich der Vergleichsaufstellung. Die Mehrfachzählung der drei Hofzustände entfällt in den Weltzeilen.

```sh
art-source/world/reference/run.sh sockets
```

Der zweite Test vergleicht die gelieferten Listen mit dem Generator, prüft Schalter, Stärken und Reichweiten und berechnet die Überschneidungen der Lichtkugeln an Mittelpunkten, Schnittkreisen und deren Schnittpunkten.

```sh
OPENBLAS_NUM_THREADS=1 nice -n 19 python3 art-source/world/reference/lights.py
```

Die Blender-Vorschau verwendet für alle neuen Punkte denselben Vorschaufaktor von 0,64 Watt pro Candela und blendet die direkten Strahlen bis zur angegebenen Reichweite aus. Das ist eine visuelle Abstimmung für Cycles. Die Helligkeit im Spiel muss separat geprüft werden.
