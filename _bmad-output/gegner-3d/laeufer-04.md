# Läufer 04

## Fünf Beobachtungen vor dem Umbau

Bei Google Bilder habe ich Nahansichten von Brood Commander und Charger Behemoth aus Helldivers 2 mit Läufer 03 verglichen. Die Bilder zeigen die Wirkung im Licht. Wie die Modelle intern aufgebaut sind, lässt sich daraus nicht ablesen.

1. Beim Charger wechseln die großen Schalen deutlich die Neigung. Beim Läufer laufen lange Flächen mit fast gleicher Neigung durch.
2. Unter den ungleich dicken Rändern sieht man breite Schatten und offene Zwischenräume. Unsere dünnen, parallelen Säume verschwinden schon auf kurze Entfernung.
3. Größere Brüche unterbrechen dort die Außenkontur. Beim Läufer verspricht die dunkle Linie im Licht oft einen Spalt, den es in der Form kaum gibt.
4. Dort wechseln ruhige matte Flächen und blanke Spitzen. Unser kontrastreiches Fleckenmuster überdeckt die Rundung des Panzers.
5. In den Lücken sieht man gegliederte Gelenke und nachgiebiges Gewebe. Beim Läufer wirken die Ansätze wie glatte Rohre. Die gleichmäßig verteilten Moospolster verdecken weitere Übergänge.

## Der neue Läufer im Vergleich

[Vorher und nachher am Kopf](laeufer-04-vergleich-kopf.webp) · [Kopf ohne Texturen](laeufer-04-grau-kopf.webp) · [Ganzes Tier](laeufer-04-vergleich.webp) · [Ganzes Tier ohne Texturen](laeufer-04-grau.webp)

Links steht 03, rechts 04. Beide Ansichten verwenden dieselbe Kamera, Pose und Beleuchtung. Für die grauen Bilder ersetzt ein einziges neutrales Material sämtliche Oberflächen des Tiers. Am deutlichsten ist der Unterschied direkt über dem großen Auge. In 04 geht eine Kerbe vom äußeren Rand bis tief in den Schild. Die gebrochene Lippe, die Seitenwände und der Grund bleiben im Graubild sichtbar.

[Waldlicht](laeufer-04.webp) · [Tageslicht](laeufer-04-tag.webp) · [Zwei Meter](laeufer-04-2m.webp) · [Kopf](laeufer-04-kopf.webp) · [Rücken](laeufer-04-panzer.webp) · [Netz](laeufer-04-netz.webp)

- Die Schalen haben getrennte Außen- und Innenseiten mit gemeinsamen Rändern. Zusätzliche Reihen laufen an den gebrochenen Kanten entlang. Der aufgestellte Grat am Rücken lässt eine schattige Lücke frei. Haut und Gelenke haben zusätzliche Falten.
- Das lokale Hochmodell hat 7.893.608 Dreiecke vor dem Bewuchs. Die großen Brüche liegen direkt im Spielnetz. Die feinen Sprünge stecken in der gebackenen Normale, Höhe und Abschattung. Bei einer Gegenprobe an fünf Platten blieben die Farbpixel bei umgekehrter Abschattung und Bruchmaske identisch.
- Kalk sitzt auf der Schale, die Ränder sind glatter. Die Oberseite ist staubiger. Vertiefungen glänzen feucht. Das vorige aufgemalte Rissmuster und die Multiplikation der Farbe mit der Abschattung entfallen. Haut und Sehnen behalten ihre Lichtstreuung.
- Die Nahbilder zeigen noch weiche Stellen auf breiten Flächen und gestreckte Details am Rückengrat. Die eckigen Enden der einzelnen Moospolster sind aus nächster Nähe erkennbar. Ein zweiter Versuch mit gröberer Detailnormale wirkte stellenweise wellig und wurde verworfen.

## Bewuchs pro Tier

[Kein Moos, wenig Moos und voller Bewuchs](laeufer-04-moos.webp) · [Auswahl und Parameter](../../art-source/export/enemies/Runner04/spawn.json)

Acht einzeln schaltbare Gruppen, vier auf jeder Seite, tragen zusammen 576 Polster und 3.456 kleine Blätter. Die Gruppen sitzen an festen Punkten. Die Auswahl wechselt pro Tier. Im Bild sind die Startwerte 0, 1 und 7 zu sehen. Bei gleichmäßig verteilten Startwerten bleiben zwei von 16 Tieren kahl. Ein Tier behält sein Aussehen über seine ganze Lebensdauer.

Für Unreal den Startwert einmal beim Erzeugen auf dem Server wählen und an alle Clients übertragen. Die unteren vier Bits wählen dieselbe Tabellenzeile auf allen Rechnern. Die Zeile enthält die Moosmaske, die Färbung, den Schmutzanteil und die beiden Formziele ChipL und ChipR für verkürzte Rückenspitzen. Die Gruppenkennung kommt aus der Zeile des Moosatlas. Stock.v zählt in der FBX-Datei von unten. Bei von oben gezähltem V im Material vor der Berechnung 1 − V einsetzen. Jede Moosfläche liegt vollständig in einer Zeile. Für Moos die Sichtbarkeit über die Deckkraftmaske steuern und beide Blattseiten zeichnen. In Blender blendet die Vorschau dieselben Flächen aus. Die Auswahl im laufenden Spiel und der Netzwerkabgleich sind noch offen.

## Import und Prüfung

[Importordner](../../art-source/export/enemies/Runner04/) · [Daten](../../art-source/export/enemies/Runner04/Runner04.json) · [Materialien](../../art-source/export/enemies/Runner04/materials.json) · [Vier Stufen](laeufer-04-stufen.webp) · [Umrisswechsel](laeufer-04-wechsel.webp)

Vier FBX mit zusammen 9.656.256 Byte und 18 PNG mit 34.942.665 Byte ergeben **44,60 MB** vor dem Packen. Das Paket nutzt die bisherigen [13 Bewegungen](../../art-source/export/enemies/Runner02/AS_Runner02.fbx) und 51 Knochen. Animationen nur einmal importieren. Stufen und Formziele beim Import mitnehmen. Die 13 Materialplätze folgen der [Zuordnung von 03](laeufer-ue.md). Körper und Panzer haben je 2048 Pixel Kantenlänge. Die lineare Höhenkarte ergänzt die Chitinnormale für die Materialarbeit. In der Vorschau ist die feine Höhe bereits in die Normale eingerechnet. Die Koordinaten der Inseln im Prüfbericht beziehen sich beim Panzer auf das 4096er Arbeitsraster.

| Stufe | Dreiecke | Davon Moos | Testabstand |
| --- | ---: | ---: | ---: |
| Nah | 238.896 | 22.464 | bis 6 m |
| LOD1 | 48.652 | 2.304 | ab 6 m |
| LOD2 | 15.874 | 0 | ab 14 m |
| LOD3 | 4.220 | 0 | ab 30 m |

- [UV-Prüfung](../../art-source/export/enemies/Runner04/uv-check.json) nach FBX-Import ohne flache UV-Dreiecke. Auf 95 Prozent der Fläche liegt die Streckung bis 4,60 an der Augenplatte und bis 10,24 am oberen Rückengrat. Dort bleibt die Abwicklung verbesserungsbedürftig.
- [Boden und Kontakte](../../art-source/export/enemies/Runner04/checks.json) an 801 Zeitpunkten je Stufe und Form bei 60 Hz. Die Grundform prüft neun bewegliche Gruppen gegeneinander. Bei den beiden gekürzten Spitzen wurden die Paare mit Rückenplatten erneut geprüft. Bei Stagger in Bild 7 berührte die rechte Platte zunächst das mittlere Bein. Nach der Korrektur kein Schnitt in den geprüften Paaren und kein Punkt unter dem Boden. Im Stand etwa 4,4 mm Bodenabstand, beim Ansturm kurz bis 3,18 cm.
- Die [Zusatzprüfung am Kopf und Rücken](../../art-source/export/enemies/Runner04/face-check-LOD0.json) deckt 16 Paare ab, in der letzten Stufe die vier verbliebenen. Keine Treffer. Verdeckte Ansätze, Überblendungen, Zeitpunkte zwischen Messungen und die Befestigung jedes einzelnen Blatts sind damit nicht vollständig geprüft.
- [Umrisse](../../art-source/export/enemies/Runner04/transitions.json) aus drei Blickrichtungen in Ruhe, Ansturm und Tod. Die größte abweichende Fläche beträgt je Wechsel 2,25 %, 3,33 % und 6,75 %. Auf 95 Prozent der Kanten liegen die Unterschiede bei höchstens 2,1, 1,4 und 1,1 Pixeln. Sichtbare Wechsel bleiben möglich. Unreal-Laufzeit und Paketgröße sind offen.

## Nachbau

Die eigenen Werkzeuge liegen in art-source/enemies. Im lokalen Arbeitsordner die bisherige Embree-Bibliothek aus probe03.cpp bereitstellen. sculpt04.py erzeugt dort die Schalen und das Hochmodell. bake03.py mit der Option 04 berechnet die Karten. runner03.py in Blender mit 04 baut die Nahstufe und mit 04 unreal das Testpaket. Die Option 04 high sichert das Hochmodell lokal. field03.py verwendet 04, 2048 und seed7 für die neue Ansicht. grey schaltet auf das neutrale Material um. Die früheren Exporte bleiben erhalten.
