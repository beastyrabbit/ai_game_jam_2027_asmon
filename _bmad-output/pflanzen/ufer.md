# Uferprobe auf 10 × 10 Metern

[Hohlstamm vorher und nachher](bilder/Hohlstamm-Vergleich.webp) · [Aktuelles Ufer](bilder/Hohlstamm-Ufer.webp)

Der rechte Baum hat jetzt einen durchgehenden Fuß. Acht breite Wurzeln laufen in den Boden. Erst darüber teilt sich der Stamm und wächst unter der Krone wieder zusammen. Die waagerechten Vorsprünge sind Baumpilze. Der Baum sitzt 28 cm tiefer im Ufer. Einzelne Farne, Moospolster und Gräser stehen durch die neue Verteilung etwas anders. Die Kamera und das Licht sind gleich geblieben.

Die beiden älteren Tafeln zeigen den Stand ff36fed vor dieser Korrektur.

[Augenhöhe](bilder/Ufer-Studie.webp) · [Nahaufnahme](bilder/Wurzel-Studie.webp) · [Blender-Szene](../../art-source/plants/shore/Ufer.blend) · [Quellen und Rechte](ki-und-assets.md)

## Was der Vergleich zeigt

In der Mitte verläuft ein flacher Wasserlauf. Links steht der Schirmbaum, rechts der Hohlstamm. Für die kleine Fläche sind sie als jüngere Bäume mit rund 8,8 und 9,9 Metern Höhe gesetzt. Außerhalb der Probe wurde nur das separate 16-m-Nahmodell des Hohlstamms geändert. Die erste Kamera steht 167 cm über dem Wasserspiegel, die zweite 105 cm darüber. Das Gelände misst 10 × 10 Meter. Kronen können über den Rand reichen. Die Bäume hinter der Fläche werden erst beim Rendern als Kulisse ergänzt und sind nicht in der Datei gespeichert.

Auf den älteren Tafeln zeigt das kleine Farbbild rechts die bisherigen Nahmodelle aus 92c30bd mit der früheren Uferbepflanzung auf demselben Gelände. Diese Ansicht wurde für den Vergleich neu aufgebaut. Sonnenstand, Himmel, Dunst, Blickwinkel und Belichtung sind gleich. Das graue Bild zeigt die neue Form mit mattem Material ohne Farbtexturen und Relief. Der Ausschnitt der Blätter bleibt erhalten. Der Wasserstand ist dort eine ebene Fläche. Das Bild ist zur Beurteilung der Geometrie in Graustufen gesetzt.

Cycles berechnet den Himmel mit Mehrfachstreuung und den Dunst als räumliches Volumen. AgX verwendet die neutrale Einstellung ohne zusätzlichen Kontrast. Die großen Ansichten haben 1440 × 1152 Pixel bei bis zu 22 Lichtproben pro Pixel, die kleinen 800 × 640 bei bis zu 10 Proben. Die Tafeln zeigen die kleinen Bilder verkleinert. Feindetails sind deshalb nur in der großen Fassung gut zu beurteilen.

## Aufbau und Aufwand

Die Rinde verwendet Farbe und Normalen mit 2048 × 2048 Pixeln. Höhen und Rauheit sind separat gespeichert. Zwei Größen des Reliefs geben dem Stamm grobe Furchen und kleine Risse. Die goldenen Fächer erhalten eine eigene Höhen-, Normalen-, Farb-, Rauheits- und Lichtdurchlasskarte. Kleine Fehlstellen folgen unterschiedlichen Alterszonen. Moos und Feuchte richten sich nach Neigung, Höhe über Wasser und örtlichen Unebenheiten. Der gescannte Farn und die Moospolster nutzen ausgeschnittene Blätter. Das kann bei vielfacher Überlagerung teuer werden.

| Messung in der gespeicherten Szene | Wert |
|---|---:|
| Unkomprimierte Blender-Datei mit eingebetteten Bildern | 37.837.677 Byte |
| Davon 39 eingebettete Bilder | 13.548.791 Byte |
| Einmal gespeicherte Formen ohne Dunstvolumen | 22 |
| Dreiecke dieser Formen | 266.578 |
| Platzierungen einschließlich Gelände und Wasser | 3.109 |
| Dreiecke aller Platzierungen vor Sichtprüfung | 1.700.160 |
| Schirmbaum und Hohlstamm ohne aufgesetzten Bewuchs | 99.350 und 84.524 |

Die 40-MB-Grenze bezieht sich auf die gespeicherte Szene einschließlich aller benötigten Bilddaten. Die Rohscans für den Neuaufbau und die Vergleichsbilder gehören nicht zu den Spieldaten. Die Szene ist ein separater Versuch. Die bisherige Platzierungsdatei lädt ihn nicht.

Ein Hektar mit derselben Dichte entspräche 100 solcher Flächen, also 310.900 Platzierungen und 170.016.000 Dreiecken vor der Sichtprüfung. Die 22 Formen und ihre Bilder ließen sich gemeinsam nutzen. Allein für 100 Kopien der Platzierungsliste mit je zwölf 32-Bit-Zahlen pro Objekt wären rechnerisch rund 14,9 MB nötig. Die Rechnung enthält weder Verwaltungsdaten noch Kollisionen. Eine wiederverwendete Gesamtgruppe bräuchte weniger Platz für Positionen, würde aber die Wiederholung im Wald sichtbar machen.

Für die Übertragung zuerst die Sichtweite der kleinen Pflanzen begrenzen. Allein die 408 Farne ergeben 731.944 Dreiecke auf der Probefläche. Rindenstücke, Farne und Moos außerhalb der direkten Umgebung des Spielers vereinfachen oder ausblenden. Die Darstellung in Unreal, das Umschalten zwischen den Stufen, die Größe im Spiel und die Bildrate wurden nicht gemessen.

## Wiederholung

Die fertige Blender-Datei kann ohne Downloads geöffnet werden. Für den Neuaufbau liegen die Python-Dateien im [Quellordner](../../art-source/plants/shore/).

1. [prepare.py](../../art-source/plants/shore/prepare.py) in einem leeren Arbeitsordner mit Python, NumPy, Pillow und curl ausführen. Die Datei lädt die dokumentierten freien Quellen, prüft die Originale und erzeugt die Oberflächen.
2. In Blender 5.3.1 [build.py](../../art-source/plants/shore/build.py) mit dem Arbeitsordner als erstem Argument nach dem doppelten Bindestrich starten. Die Option `write` speichert Shore.blend im Arbeitsordner. Die veröffentlichte Kopie heißt Ufer.blend. Die Option `test` rendert beide Ansichten. Für die Vergleichsbilder zwei weitere Durchläufe mit `test before` und `test clay` starten. Diese Durchläufe ohne `write` ausführen.
3. [verify.py](../../art-source/plants/shore/verify.py) in der neu geöffneten Datei prüft die eingebetteten Bilder, Geometrie und Größe. [panels.py](../../art-source/plants/shore/panels.py) erhält den Arbeitsordner als Argument und setzt die beiden Tafeln zusammen.
