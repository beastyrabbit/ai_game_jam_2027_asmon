# Schulterpunkte für A01 Mittel

Gemessen vom Thread Sturmgewehr an den Exportdateien, statische Zielhaltung, Modellraum von Unreal in cm. Der Vorschlag setzt den Schaft auf erste Berührung entlang der unveränderten Visierachse. Keine Exportdaten geändert, kein Test im Spiel. Negativ heißt, der Schaft steckt in der Platte.

| Körper | X | Y | Z | Abstand mit dem festen Punkt in mm |
| --- | ---: | ---: | ---: | ---: |
| F155 | 14,98589 | 24,80831 | 134,58434 | 17,67 |
| M168 | 15,93426 | 26,35788 | 146,25301 | 1,13 |
| F177 | 16,63392 | 27,73467 | 154,33133 | −6,37 |
| M185 | 15,31224 | 25,39822 | 161,51205 | 11,99 |
| M190, Bezug | 15,84978 | 26,21454 | 166 | 2,62 |
| F194 | 15,88681 | 26,16165 | 169,59036 | 1,97 |
| M205 | 16,53930 | 27,86980 | 179,46386 | −5,43 |

Laut Thread berührt der Schaft mit dem jeweiligen Vorschlag in allen 2.183 geprüften Fällen die Platte ohne Schnitt. Die Höhe folgt `Z = 166 + 149 × (h − 190) / 166`. Der Punkt hängt nur von Geschlecht, Größe, Körperform und Schulterregler ab.

**Gegenprüfung der Leitung:** Der Bezugskörper wurde selbst nachgemessen, 2,6191 mm. Bei allen sieben Größen ergeben Schulterpunkt, Augenpunkt und Visierversatz denselben festen Abstand zwischen Schaft und Visier, Streuung unter 0,1 mm. Die Tabelle ist in sich stimmig. Die übrigen Fälle hat nur der Thread gerechnet.

## Hände

Keine Überschneidung. Kleinster Abstand rechts am Griff 0,176 mm, links am Vordergriff 2,447 mm. Der Zeigefinger liegt 21,7 mm neben dem Abzug. Zum Schießen fehlt eine eigene Fingerhaltung. Der linke Arm hat bei den meisten der sieben Größen nur rund 0,5 bis 0,6 cm Reserve und ist damit fast gestreckt. Das am Bild prüfen.

## Augenpunkt

Vorschlag am Knochen `head`, Grundhaltung, in cm: `(8,239 / 3,135 / h − 13,11)`. A01 selbst hat keine Augen. Der Wert kommt aus der Kopfstudie und liegt im Sichtfenster des Helms.

**Die Zielhaltung besteht die Prüfung nicht.** In der Höhe passt das Auge auf 2,8 cm genau. Seitlich liegt es je nach Größe 22,8 bis 25,9 cm neben der Visierlinie. In der Prüfhaltung dreht nur der Kopf, Oberkörper und Hals bleiben gerade. Von außen zielt die Figur am Visier vorbei. Der Schulterpunkt behebt das nicht, dafür braucht es eine Zielhaltung mit gedrehtem Oberkörper und geneigtem Hals. Danach Schaft, Hände und Helm erneut prüfen.

**Entscheidung von Main:** Die Zielhaltung entsteht im C++-Code. Dort sind Becken und Oberkörper schon um 18 und 22 Grad gedreht, der Versatz im Spiel ist deshalb voraussichtlich kleiner, aber noch nicht gemessen. Bis zur Nachmessung bleiben die Werte hier nur ein Vorschlag.

## Befund aus dem C++-Code (`db652b6` auf `jam/zielhaltung`)

Die obige Tabelle bei `Y ≈ 26 cm` ist **überholt**: Der alte `Shoulder_R`-Punkt liegt zu weit außen auf der Schulterplatte. In der neuen C++-Zielhaltung stimmen Höhe und Hände, das Auge liegt dadurch aber weiter 16,5 cm (Sturmgewehr) bis 19,6 cm (Patience) neben dem Visier. Mit einem Punkt in der Schultertasche zwischen Brustplatte und Schulter bei etwa `(6 / 10 / 164)` cm sinkt der Versatz auf 1,2 cm.

**Weiterer Ablauf (`jam/zielhaltung` `7d6d171`):** Die Zielhaltung ist für alle drei Langwaffen gemeinsam lösbar bei einem Schulterpunkt in **`X = 12–16`, `Y = 6–10`, `Z = 160–164 cm`**, am besten **`(12 / 6 / 161)` cm**. Die linke Hand greift dafür fast 10 cm weiter hinten (bei der Schrotflinte laut Main max. **6 cm** wegen des Kassetten-Schuhs beim Pumpen). `Jam: 3D · Sturmgewehr` prüft nach den Fingerwinkeln die echte Oberfläche von A01 in diesem Bereich (plus Raster `Y 6–20, Z 155–168 cm`), stellt `zielhaltung-referenz.json` in Blender (vorn, Seite, schräg hinten) und bewertet die 25°-Kopfneigung (wirkt sie verkrampft, ist ein seitlicher Fehler von 2 cm besser). `Spare 01 Mittel` legt die flache Schultertaschen-Auflage genau in diesen Zielbereich.
