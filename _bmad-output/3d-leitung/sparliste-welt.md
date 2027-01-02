# Sparliste Welt · 2. Januar 2027

**Nur vorbereitet, nichts umgesetzt.** Ausgang sind 124,75 MB bei einem Ziel von 90 MB. Es fehlen 34,75 MB. Die Posten 1 bis 6 ergeben rechnerisch 34,98 MB und damit 89,77 MB, ohne Wand und Boden zu teilen. Die Reserve von 0,23 MB ist praktisch null.

Grundlage ist die [Größenrechnung auf `jam/welt`](https://github.com/beastyrabbit/ai_game_jam_2027_asmon/blob/97ea5243/_bmad-output/welt-modelle/weltgroesse.md) mit Texturen in BC1, BC3 und BC5 und Deflate. Was Unreal daraus macht, ist nicht gemessen. 1 MB ist eine Million Byte. „Was man sieht“ ist eine Einschätzung, bis ein Bildvergleich vorliegt.

## Posten, von unsichtbar bis nah sichtbar

| Nr. | Maßnahme | MB | Danach | Was man sieht |
| --- | --- | ---: | ---: | --- |
| 1 | Den Schrein nur einmal rechnen. Die Rechnung setzt ihn in allen neun Bereichen an | 10,22 | 114,53 | nichts, solange kein weiterer Bereich ein ähnlich großes Einzelstück braucht |
| 2 | Steuerkarte von Öltuch und Stoff zusammenlegen. Drei Kanäle sind gleich, nur die Dicke weicht ab | 0,32 | 114,21 | voraussichtlich nichts, Durchlicht am Tuch prüfen |
| 3 | Dem Deckungsfels am Landedeck die eigene Holzkarte `Bohle` nehmen und eine vorhandene Karte geben | 1,17 | 113,04 | kaum etwas. Entfällt, falls das Nest dieselbe Karte braucht |
| 4 | Stahl, Lack und Beton außen aus den Karten der Innenräume nehmen | 3,47 | 109,57 | leicht anderer Farbton und Maßstab, aus 2 m prüfen |
| 5 | Vier statt acht zusätzliche Kartenpaare, Unterschiede über Masken und Farbe | 13,04 | 96,53 | aus 2 m wenig, aus 50 cm können sich Flecken wiederholen |
| 6 | Schutzwand am Landedeck: Farbe und Normalen aus den Innenkarten, eigene Maske bleibt | 6,77 | 89,77 | eigene Dellen und Schriftspuren gehen verloren, wenn sie nicht als Form oder Aufkleber zurückkommen. Man steht direkt davor |
| 7 | Reserve: Wand- und Bodenmodule in allen neun Bereichen teilen | 12,32 | 77,45 | dieselben Brüche kehren wieder, das fällt am stärksten auf. Nur mit gezielt gesetzten Einzelschäden |

## Antworten auf die drei Fragen

- **Zusatzkarten, 26,08 MB.** Sie sind ein Ansatz für acht weitere Bereiche und noch nicht gebaut. Doppelt oder leer können sie deshalb nicht sein. Ob vier reichen, zeigt erst der zweite Raum.
- **Landedeck, Ankunft und A1-Räumer, 24,85 MB.** Der größte Einzelposten ist die Schutzwand mit 7,39 MB für Farbe, Normalen und Maske. Mit den Posten 3, 4 und 6 werden 11,41 MB frei.
- **Innenformen, jetzt 36,88 MB.** An Wand und Boden gibt es keine Rückseiten oder Unterseiten zu entfernen, sie fehlen schon. Bei Schrein, Bank und Kleinteilen zeigen höchstens rund 9 Prozent der Dreiecke gerade nach unten. Dort ist wenig zu holen.

## Woher die 8,17 MB von Probe 02 zu 03 kommen

| Teil | Änderung in neun Bereichen | Was man dafür sieht |
| --- | ---: | --- |
| Boden | +3,88 MB | tieferer Riss mit mehr Dreiecken. **Sieht aus 50 cm schlechter aus als vorher**, die Bruchwand ist klotzig |
| Wand | +3,44 MB | feinere Bruchkante, aus der Nähe weiter mit Sägezähnen |
| Schrein | +1,69 MB | Flammen, Wachs, Gesuche und geteilte Marke |
| Werkzeug | +0,64 MB | Klingen und Spitzen an den Schraubendrehern |
| Bank | +0,37 MB | Kanne, Tuch und Späne |
| Schraubstock | +0,14 MB | runder Guss, deutlich besser |
| Bögen und Sockel | −2,05 MB | weniger Dreiecke, Bildvergleich mit 02 steht aus |
| Karten und Daten | +0,05 MB | eigene Oberfläche für gefrästes Metall |

Boden und Wand brauchen nicht mehr Dreiecke, sondern eine eigene Bruchwand mit gebackenen Details. Der Mehrbedarf dieser beiden Teile kann dadurch wieder sinken. Das zeigt die nächste Probe.
