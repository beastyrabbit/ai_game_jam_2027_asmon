# Auftrag W3: Jede Lampe gibt echtes Licht

Wunsch des Users vom 2027-01-01: Alles, was in der Welt leuchtet, soll auch wirklich seine Umgebung beleuchten. Das gilt für Kerzen, Treppenlichter und jede verbaute Lampe.

Im Spiel ist die indirekte Beleuchtung ausgeschaltet (`r.DynamicGlobalIlluminationMethod=0`). Ein selbstleuchtendes Material ist dort also nur selbst hell und wirft kein Licht. Jede sichtbare Lampe braucht deshalb eine eigene Lichtquelle.

## Aufteilung

| Teil | Wer | Dateien |
| --- | --- | --- |
| Lichtquellen setzen, Liste mit Nachweis | 3D-Welt | Weltdateien auf `jam/welt` |
| Einlesen, Darstellen, Messen | Bau und Test | `game/Source/Outpost/OutpostScene.cpp` und `.h` auf `jam/bau` |

## Neue Felder unter `lights`

| Feld | Bedeutung |
| --- | --- |
| `kind: "point"` mit `intensityCd` > 0 | echtes Punktlicht, Stärke in Candela, Abfall invers-quadratisch |
| `diameterCm` | `SourceRadius` ist die Hälfte davon |
| `rangeCm` | exakte Reichweite, auch unter 100 cm |
| `maxDrawCm` | ab dieser Entfernung ausgeblendet, mit weichem Übergang |
| `ownerIndex` | Modell, zu dem das Licht gehört, nullbasiert in `instances` |
| `source` | Art der Quelle, zum Beispiel `Kerze` |
| `switch` | optional, schaltbares Licht. Die Uhrenlampen sind am Anfang aus |
| `hidden` | vom Modell übernommen. Ist das Modell verborgen, ist auch das Licht aus |

Einträge ohne `kind: "point"` laufen weiter über den bisherigen Weg.

## Was im Code zu ändern ist

1. `OutpostScene.cpp:588–605` liest nur Ort, Ziel, Farbe, Watt, Reichweite und Durchmesser. Die neuen Felder dazunehmen. Fehlende Felder dürfen die Datei nicht ungültig machen.
2. `OutpostScene.cpp:1645–1663` macht aus jeder Reichweite bis 100 cm 20 m und hebt jede Stärke auf mindestens 2. Für die neuen Punktlichter gilt beides nicht.
3. Gehört das Licht zu einem beweglichen Modell, hängt es an diesem Modell. Das betrifft vor allem den Räumer. Modelle aus Sammelinstanzen haben keine eigene Komponente, dort gilt der feste Ort.
4. Verborgene und geschaltete Lichter folgen ihrem Modell und ihrem Schalter.
5. Kerzen werfen keine Echtzeitschatten. Schatten nur für wenige wichtige Lampen je Raum, nach Messung.
6. Die automatische Belichtung ist aus, und die Sonne steht auf 7. Falls die Candela-Werte nicht dazu passen, einen einzigen gemeinsamen Faktor für alle Punktlichter verwenden und nennen. Keine Einzelwerte verbiegen.
7. Die Lichter der grauen Räume (`OutpostGraybox.cpp:518–530`) müssen aus sein, sobald die echte Welt sichtbar ist. Sonst sind die Räume weiter überstrahlt. Das gehört zu dem schon erteilten Auftrag Relief und Licht.

Kerzen sollen leicht und unabhängig voneinander flackern. Das ist der letzte Schritt und darf kein Netzwerk und keine Spiellogik berühren.

## Abnahme

- Automatischer Test: Ein Punktlicht mit 60 cm Reichweite behält 60 cm und seine Candela. Ein alter Eintrag verhält sich wie vorher. Schalter aus heißt Licht aus. Ein Licht am Räumer bewegt sich mit.
- Bilder aus dem Spiel: Treppe, Werkstatt, Schrein, Quartier und Nest, jeweils vorher und nachher mit gleicher Kamera.
- Kosten: Bildzeit auf CPU und GPU im Hof und am Schrein mit und ohne die neuen Lichter bei 1920 × 1080, dazu die Zahl der gleichzeitig sichtbaren Lichter. Ziel bleiben 60 Bilder pro Sekunde.
- Reicht die Leistung nicht, zuerst Schatten, dann `maxDrawCm` kürzen, dann die 466 kurzen Wandfugen weglassen, erst danach mehrere Kerzen zu einem Licht zusammenfassen.

## Lieferung

`jam/welt` 69a7811 mit 1.277 neuen Punktlichtern, Erklärung in `_bmad-output/welt-modelle/lichtquellen.md`, Orte der stärksten Überlappung in `messwerte-licht.json`. **Die neuen Listen nur zusammen mit diesem Auftrag laden.** Der alte Leser würde jeder Kerze 20 m Reichweite geben.
