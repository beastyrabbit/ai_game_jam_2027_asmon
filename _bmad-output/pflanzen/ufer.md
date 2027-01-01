# Uferprobe auf 10 × 10 Metern

[Ufer mit neuer Rinde](bilder/Ufer-Rinde.webp) · [Stamm und Wurzeln](bilder/Rinde-Nah.webp) · [Baumpilze](bilder/Pilz-Nah.webp) · [Blender-Szene](../../art-source/plants/shore/Ufer.blend)

## Holz und Pilze aus der Nähe

Die Oberfläche des Stamms ist entlang der Wuchsrichtung verformt. In den Furchen wird die Rinde dunkler. Die trockenen Stellen streuen Licht stärker als die nassen Wurzeln. Der Übergang rechts zwischen Wurzel und Stamm ist aus einzelnen Blickwinkeln noch sichtbar. Alle Hauptwurzeln erreichen die berechnete Bodenhöhe, auch außerhalb der gespeicherten Fläche. Die geringste Tiefe beträgt bei Bogen 24 cm, bei Flut 27 cm und bei Geflecht 17 cm. Einige feine Spitzen hängen frei unter Wasser.

Die Pilze haben gewellte Ränder und flache Rippen auf der Unterseite. Zwei eigene Bilder mit je 768 × 384 Pixeln geben ihnen Wachstumsringe, Poren und unterschiedlich matte Stellen. Die Probe enthält sechs Kappen. Die beiden Nahaufnahmen verwenden dasselbe Tageslicht wie die Uferansicht.

## Austauschbare Teile

Der Hohlstamm steht auf einem von drei Wurzelstöcken. Bogen lässt viel Platz zwischen den Wurzeln, Flut wächst flach am Ufer entlang und Geflecht teilt sich in viele dünne Ausläufer. Die Bilder zeigen denselben Stamm und dieselbe Kamera. Die Farbe der feuchten Rinde ändert sich mit der Höhe über dem Wasser. Das grüne Moos auf der Rinde ist schwächer. Die abstehenden hellbraunen Rindensplitter entfallen am Hohlstamm. Die kleinen Farne sind einzeln beweglich und folgen ihrem Stamm oder Wurzelstock.

Für das 16-m-Nahmodell aus dem [Exportordner](../../art-source/export/plants/detail/) immer SM_Nah_Hohlstamm_1600 und genau eine SM_Nah_Wurzel am selben Ursprung mit gleicher Drehung und Größe platzieren. Die drei Wurzelstöcke sind jeweils ein eigenes Modell mit Kollision an den dicken Wurzeln. Der Stamm allein endet oberhalb des Bodens. Der Windwert Rot bleibt an Wurzeln und Pilzen null. Der Pflanzenbestand der Spielkarte bleibt unverändert.

SM_Nah_Baumpilz hat seinen Ursprung am Ansatz und wächst in Blender entlang der lokalen X-Achse nach außen. Der Pilz hat keine Kollision. [fungi.py](../../art-source/plants/shore/fungi.py) sucht für jede Kappe einen Punkt auf dem Holz und setzt sie fünf Zentimeter in die Oberfläche. Die Kappen sind einzeln beweglich und folgen dem Stamm. Das Material M_Baumpilz verwendet eigene Bilder im Exportordner. Die automatische Platzierung läuft bisher nur in Blender.

Beim [Neuaufbau](../../art-source/plants/shore/build.py) sind die Argumente für Wurzeln und Pilze unabhängig. Die gespeicherte Probe verwendet `Geflecht spores=27`. Die beiden anderen Varianten der älteren Tafel verwenden `Bogen spores=0` und `Flut spores=91`. Null lässt alle Pilze weg. Andere ganze Zahlen bestimmen die Verteilung. Mit `test only Ufer crop` entsteht der Bildausschnitt. Die entfernten Bäume sind eine Kulisse mit derselben Wurzelform und ohne Pilze.

## Automatische Platzierung in Unreal

[Hohlstamm.json](../../art-source/export/plants/detail/Hohlstamm.json) enthält 16 Gruppen mit insgesamt 47 Ansätzen in lokalen Unreal-Zentimetern. Das Feld cm enthält X, Y, Z. Die Winkel yaw, pitch und roll sind in Grad angegeben. scale gilt vor der Drehung. Die Gruppen sind Alternativen. [anchors.py](../../art-source/plants/anchors.py) prüft den Kontakt jeder Kappe mit dem Stamm in allen vier Detailstufen.

Für einen ersten Versuch im [PCG-Werkzeug von Unreal](https://dev.epicgames.com/documentation/unreal-engine/procedural-content-generation-framework-node-reference-in-unreal-engine) einmal die Standorte auf dem Gelände bestimmen. Dieselben Punkte mit derselben Drehung und Größe an zwei Static Mesh Spawner geben. Der erste setzt den Stamm, der zweite wählt genau einen der drei Wurzelstöcke. Für einen Teil der Standorte mit dem Zufallswert des Punktes eine Pilzgruppe wählen und deren lokale Positionen mit der Baumposition, Drehung und Größe umrechnen. Die Liste muss dafür im Projekt eingelesen werden. Es gibt hier weder einen fertigen Unreal-Graphen noch eine Messung im Spiel.

## Oberflächen für den Import

Im [Exportordner](../../art-source/export/plants/detail/) liegen fünf Bilder mit insgesamt 6.404.313 Byte. T_Pilz_Farbe und T_Rinde_Farbe als sRGB laden. Bei beiden Relief-Bildern sRGB ausschalten. Rot enthält Höhe, Grün Rauheit und Blau eine aus der Höhe abgeleitete Schattierung. T_Rinde_NormalDX als Normalenkarte verwenden. Grün ist bereits für DirectX umgekehrt. Der Metallanteil beträgt null.

Für das Holz die drei Rindenbilder mit 1024 × 1024 Pixeln über die drei Raumachsen projizieren. In der Uferprobe wiederholt sich die grobe Rinde alle 198 cm, das feine Relief alle 43 cm. Beim Stamm nur den Holzbereich der ursprünglichen Farbkarte ersetzen, links oben in den Blender-UVs. Die Wurzeln bestehen vollständig aus Holz. Die Pilze nutzen die gesamte eigene Bildfläche. Die Spielbilder sind kompaktere Ableitungen der 2K-Rinde in Blender. Die zusätzlichen Furchen und die Feuchte aus dem Blender-Material werden nicht automatisch nach Unreal übertragen.

## Ältere Vergleiche

[Wurzelformen vor der Materialänderung](bilder/Wurzelformen.webp) · [Ufer aus 18983dc](bilder/Ufer-Geflecht.webp)


[Stand bb7f09b mit breitem Fuß](bilder/Hohlstamm-Ufer.webp) · [Erste Korrektur](bilder/Hohlstamm-Vergleich.webp)

Die beiden älteren Tafeln zeigen den Stand ff36fed.

[Augenhöhe](bilder/Ufer-Studie.webp) · [Nahaufnahme](bilder/Wurzel-Studie.webp) · [Blender-Szene](../../art-source/plants/shore/Ufer.blend) · [Quellen und Rechte](ki-und-assets.md)

## Was der Vergleich zeigt

In der Mitte verläuft ein flacher Wasserlauf. Links steht der Schirmbaum, rechts der Hohlstamm. Für die kleine Fläche sind sie als jüngere Bäume mit rund 8,8 und 9,9 Metern Höhe gesetzt. Außerhalb der Probe wurde nur das separate 16-m-Nahmodell des Hohlstamms geändert. Die erste Kamera steht 167 cm über dem Wasserspiegel, die zweite 105 cm darüber. Das Gelände misst 10 × 10 Meter. Kronen können über den Rand reichen. Die Bäume hinter der Fläche werden erst beim Rendern als Kulisse ergänzt und sind nicht in der Datei gespeichert.

Auf den älteren Tafeln zeigt das kleine Farbbild rechts die bisherigen Nahmodelle aus 92c30bd mit der früheren Uferbepflanzung auf demselben Gelände. Diese Ansicht wurde für den Vergleich neu aufgebaut. Sonnenstand, Himmel, Dunst, Blickwinkel und Belichtung sind gleich. Das graue Bild zeigt die neue Form mit mattem Material ohne Farbtexturen und Relief. Der Ausschnitt der Blätter bleibt erhalten. Der Wasserstand ist dort eine ebene Fläche. Das Bild ist zur Beurteilung der Geometrie in Graustufen gesetzt.

Cycles berechnet den Himmel mit Mehrfachstreuung und den Dunst als räumliches Volumen. AgX verwendet die neutrale Einstellung ohne zusätzlichen Kontrast. Die großen Ansichten haben 1440 × 1152 Pixel bei bis zu 22 Lichtproben pro Pixel, die kleinen 800 × 640 bei bis zu 10 Proben. Die Tafeln zeigen die kleinen Bilder verkleinert. Feindetails sind deshalb nur in der großen Fassung gut zu beurteilen.

## Aufbau und Aufwand

Die Rinde verwendet Farbe und Normalen mit 2048 × 2048 Pixeln. Höhen und Rauheit sind separat gespeichert. Zwei Größen des Reliefs geben dem Stamm grobe Furchen und kleine Risse. Die goldenen Fächer erhalten eine eigene Höhen-, Normalen-, Farb-, Rauheits- und Lichtdurchlasskarte. Kleine Fehlstellen folgen unterschiedlichen Alterszonen. Moos und Feuchte richten sich nach Neigung, Höhe über Wasser und örtlichen Unebenheiten. Der gescannte Farn und die Moospolster nutzen ausgeschnittene Blätter. Das kann bei vielfacher Überlagerung teuer werden.

| Messung in der gespeicherten Szene | Wert |
|---|---:|
| Unkomprimierte Blender-Datei mit eingebetteten Bildern | 39.659.756 Byte |
| Davon 41 eingebettete Bilder | 14.695.791 Byte |
| Einmal gespeicherte Formen ohne Dunstvolumen | 24 |
| Dreiecke dieser Formen | 276.943 |
| Platzierungen einschließlich Gelände und Wasser | 3.038 |
| Dreiecke aller Platzierungen vor Sichtprüfung | 1.695.911 |
| Schirmbaum und Hohlstamm ohne aufgesetzten Bewuchs | 99.350 und 62.369 |
| Geflecht und sechs Baumpilze | 26.568 und 35.712 |

Die 40-MB-Grenze bezieht sich auf die gespeicherte Szene einschließlich aller benötigten Bilddaten. Die Rohscans für den Neuaufbau und die Vergleichsbilder gehören nicht zu den Spieldaten. Die Szene ist ein separater Versuch. Die bisherige Platzierungsdatei lädt ihn nicht.

Ein Hektar mit derselben Dichte entspräche 100 solcher Flächen, also 303.800 Platzierungen und 169.591.100 Dreiecken vor der Sichtprüfung. Die 24 Formen und ihre Bilder ließen sich gemeinsam nutzen. Allein für 100 Kopien der Platzierungsliste mit je zwölf 32-Bit-Zahlen pro Objekt wären rechnerisch rund 14,6 MB nötig. Die Rechnung enthält weder Verwaltungsdaten noch Kollisionen. Eine wiederverwendete Gesamtgruppe bräuchte weniger Platz für Positionen, würde aber die Wiederholung im Wald sichtbar machen.

Für die Übertragung zuerst die Sichtweite der kleinen Pflanzen begrenzen. Allein die 418 Farne ergeben 751.496 Dreiecke auf der Probefläche. Rindenstücke, Farne und Moos außerhalb der direkten Umgebung des Spielers vereinfachen oder ausblenden. Die Darstellung in Unreal, das Umschalten zwischen den Stufen, die Größe im Spiel und die Bildrate wurden nicht gemessen.

## Wiederholung

Die fertige Blender-Datei kann ohne Downloads geöffnet werden. Für den Neuaufbau liegen die Python-Dateien im [Quellordner](../../art-source/plants/shore/).

1. [prepare.py](../../art-source/plants/shore/prepare.py) in einem leeren Arbeitsordner mit Python, NumPy, Pillow und curl ausführen. Die Datei lädt die dokumentierten freien Quellen, prüft die Originale und erzeugt die Oberflächen.
2. [bark_maps.py](../../art-source/plants/shore/bark_maps.py) im selben Arbeitsordner und [bracket_maps.py](../../art-source/plants/bracket_maps.py) mit Python starten. Dann mit Blender 5.3.1 plants.py mit dem Argument `detail` und anschließend anchors.py starten.
3. In Blender 5.3.1 [build.py](../../art-source/plants/shore/build.py) mit dem Arbeitsordner als erstem Argument nach dem doppelten Bindestrich starten. Die Option `write` speichert Shore.blend im Arbeitsordner. Die veröffentlichte Kopie heißt Ufer.blend. Die Option `test` rendert beide Ansichten. Mit `test macro` entstehen die beiden Nahaufnahmen für Geflecht und spores=27. Für die historischen Vergleichsbilder den jeweiligen alten Stand verwenden. Für neue Vergleichsbilder zwei weitere Durchläufe mit `test before` und `test clay` starten. Diese Durchläufe ohne `write` ausführen.
4. [verify.py](../../art-source/plants/shore/verify.py) in der neu geöffneten Datei prüft die eingebetteten Bilder, Geometrie und Größe. [panels.py](../../art-source/plants/shore/panels.py) erhält den Arbeitsordner als Argument und setzt die beiden Tafeln zusammen.
