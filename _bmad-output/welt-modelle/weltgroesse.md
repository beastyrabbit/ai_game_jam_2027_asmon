# Größenrechnung der Welt mit Landedeck und Außenanlagen

**Probe 03 ergibt hochgerechnet 124,75 MB, also 34,75 MB über dem Richtwert von 90 MB.** Ein gemeinsamer Baukasten kann rechnerisch auf 89,17 MB kommen. Das würde nur 0,83 MB Reserve lassen. Die Rechnung ist keine Freigabe und enthält keine Kürzung an nahen Teilen.

[Zahlen in Bytes](messwerte-aussen-03.json) · [Berechnung](../../art-source/world/werkstatt/outside.py) · [Messung 02](messwerte-werkstatt-02.json) · [Messung 03](messwerte-werkstatt-03.json)

## Aufteilung

| Posten in MB | Probe 02 | Probe 03 |
|---|---:|---:|
| Gemeinsame Innenkarten, einmal | 34,02 | 34,06 |
| Formen und Zuordnungen für neun Bereiche | 28,75 | 36,88 |
| Acht eigene Paare aus einer 1024er und einer 512er Kartengruppe | 26,08 | 26,08 |
| Sechs Räume einschließlich Hof, ohne Nest | 69,48 | 74,94 |
| **Sechs Räume mit Schleuse, Schacht und Höhle** | **88,85** | **97,01** |
| Dazu Landedeck und Ankunft einschließlich Räumer | 24,85 | 24,85 |
| Dazu Außenanlagen und Fernkulisse | 2,88 | 2,88 |
| **Gesamtschätzung** | **116,58** | **124,75** |
| **Über 90 MB** | **26,58** | **34,75** |

Die ersten drei Zeilen ergeben die Summe mit Nest. Die Zeile ohne Nest dient zum Vergleich. Summen sind vor dem Runden gebildet. 1 MB entspricht einer Million Bytes.

## Was zusätzlich gezählt wurde

Die Materiallisten enthalten auch unbenutzte Einträge. Deshalb liest die Rechnung aus den vorhandenen FBX-Dateien die Namen der gebundenen Materialien, löst deren Bildverweise auf und erfasst jedes Modell und jede Karte nach Inhalt nur einmal. Die Zuordnung beginnt beim Deck. Mehrfach platzierte Objekte wie Mauerfelder, Räder oder Kisten kosten in dieser Probe nur einmal ihre Geometrie. Die Materialdaten der Werkstattprobe sind neu erzeugte Karten. Die Rechnung setzt sie getrennt von den älteren, anders aufbereiteten Außenkarten an.

- **Ankunft.** 51 verschiedene Modelle, darunter Kapsel, Luke, Gitter, Zufahrt, Brüstung, Räumer und die aus anderen Baukästen referenzierten Teile. 699.204 Dreiecke über alle drei Stufen. Die 70 Karten beanspruchen 21,86 MB, davon 12,62 MB für Beschläge, 9,19 MB für die bisherigen Oberflächen und 0,04 MB für Karten der Hochkultur. Dazu rund 3,00 MB Formen.
- **Außenanlagen.** Weitere 48 Modelle für Mauer, Nordtor, Uhrturm, Fahrzeuge, Aussicht, Fernkulisse und Himmel. 332.220 Dreiecke. Sieben zusätzliche Karten mit 1,46 MB einschließlich der Nachtkarte. Dazu rund 1,42 MB Formen. Viele Stahl- und Steinkarten sind schon in der Ankunft erfasst.
- **Abgrenzung.** Die in der Ankunft selbst gebauten Randstücke und die sichtbare entfernte Kulisse einschließlich Fluss sind enthalten. Das eigenständige Gelände, Wald, Vegetationsbibliothek, Nebel, Masken und die zusätzliche Straßenschicht des Pflanzenpakets fallen in das eigene Budget für Wald, Boden und Straßen. Den Ringbruch im Nest deckt der Ansatz für die Höhle ab. Figuren, Gegner, Drohnen, Waffen, Ton und Programm liegen ebenfalls außerhalb dieser Rechnung.

Die Bildgrößen stammen aus einem lokalen Packversuch mit allen Verkleinerungen, BC1 für Farbe, BC5 für Normalen, BC3 für Steuerkarten und Deflate. Die Außenformen sind mit 4,285 Bytes je Dreieck aus dem kompakten Packtest der Probe 02 geschätzt, damit beide Rechnungen dieselbe Außenbasis haben. Probe 01 lag bei 4,381. Bei 8 Bytes je Außendreieck würde der Außenanteil auf 31,57 MB wachsen. Das Spiel kann zusätzliche Normalenkarten erzeugen. Materialinstanzen, Platzierungen, Kollision, Beleuchtung und der tatsächliche Aufwand im Unreal-Paket bleiben offen.

## Die drei größten Unsicherheiten

1. **36,88 MB Innenformen.** Jeder Bereich erhält rechnerisch alle Formen einer Probe. Der Aufwand der Höhle kann abweichen. Wiederverwendbare Teile wie ein 6-m-Bodenfeld werden so als Aufwand für jeweils neu gefertigte Formen angesetzt. Die größere Zahl in Probe 03 folgt vor allem aus der dichteren Abtastung der Brüche.
2. **34,06 MB gemeinsame Innenkarten.** Wand und Boden allein belegen zusammen 19,65 MB. Das setzt voraus, dass andere Abschnitte diese Sätze teilen können. Eigenständige Brutoberflächen können den Ansatz erhöhen.
3. **26,08 MB zusätzliche Detailkarten.** Pro weiterem Bereich steht ein Paar in Größe von Stahlflicken und Öltuch. Anzahl, Auflösung und Komprimierbarkeit der wirklich benötigten Varianten stehen noch aus.

## Variante mit gemeinsam genutzten Bauteilen

An der Nahqualität des Musters bleibt alles erhalten. Aus dem Testarchiv der Probe 03 stammen 664.928 Bytes für den Boden, 874.672 für die Wand und 1.277.811 für den Schrein. Werden diese Wand- und Bodenmodule als identische Teile platziert und wird nur ein eigener Schrein dieser Größe benötigt, entfallen acht weitere Ansätze dieser drei Formen, zusammen 22,54 MB. Werden vier zusätzliche Kartenpaare für mehrere Bereiche genutzt, sinkt der Ansatz um weitere 13,04 MB. Es verbleiben **89,17 MB**.

Die Rechnung ist nur dann tragfähig, wenn pro Bereich die übrigen 1,28 MB für weitere Formen und Zuordnungen ausreichen und das Nest mit den zugerechneten Karten auskommt. Einzigartige Brüche sollten gezielt platziert werden, damit sich dasselbe Schadensbild nicht überall wiederholt. Ein neuer eigener 2048er Satz in Größe des Bodens würde die Reserve bereits überschreiten. Prüfen lässt sich das erst mit den tatsächlich verbauten Modulen und dem gepackten Spiel.
