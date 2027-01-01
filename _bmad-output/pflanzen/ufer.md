# Uferprobe auf 10 × 10 Metern

[Ganzer Baum aus 20 m](bilder/Krone-20m.webp) · [Blätter aus 3 m](bilder/Krone-3m.webp) · [Blick von unten](bilder/Krone-Unten.webp) · [Blender-Szene](../../art-source/plants/shore/Ufer.blend)

## Bewuchs und Rinde

Die gespeicherte Probe trägt am Hohlstamm und am Schirmbaum jeweils sechs [Pilze und Pflanzen](aufsitzer.md). Eine zusätzliche Schicht zeichnet feine Rindenplatten und Spalten. [Nahaufnahme](bilder/Borke.webp).

## Wechselbare Krone des Hohlstamms

Der Stamm endet jetzt an den großen Astgabeln in 14,63 m Höhe. Für einen vollständigen Baum eine der drei Listen aus [Krone.json](../../art-source/export/plants/detail/Krone.json) hinzufügen. Die fertigen Bäume messen in der Nahstufe 16,02 m, 16,25 m und 15,98 m. Die Uferprobe zeigt die erste Variante mit dem Faktor 0,62. Der Abstand von 20 m bezieht sich auf die Stammachse, die 3 m auf einen Blattpunkt im rechten Teil der Krone.

Jede Liste enthält 14 Äste mit je zehn Blattbüscheln. Auf einen Ast folgen jeweils seine zehn Büschel. **Alle Positionen gelten relativ zum Stamm**, auch die der Büschel. In Unreal die Position cm in Zentimetern, yaw in Grad um Z und scale gleichmäßig auf alle Achsen anwenden. Alle Teile gemeinsam mit dem Stamm drehen und skalieren. Für weitere Varianten erzeugt layout in [crown.py](../../art-source/plants/crown.py) mit einer anderen Startzahl neue Kombinationen. Wenn sich die Form eines Astes ändert, müssen seine zehn Ansatzpunkte mitwandern.

Die drei Astformen und drei Büschel liegen einzeln als SM_Nah_Ast0 bis 2 und SM_Nah_Laub0 bis 2 vor. Die sechs FBX belegen zusammen 850.728 Byte. Dazu kommen 790.989 Byte für das Farbbild und 77.137 Byte für die drei Listen. Die Krone hat keine Kollision. [check.py](../../art-source/plants/check.py) prüft in allen vier Stufen den Kontakt jedes Astes mit dem Stamm und jedes Büschels mit seinem Ast.

| Detailstufe | Dreiecke je Ast | Je Büschel | Ganze Krone |
|---|---:|---:|---:|
| 0 | 506 | 4.998 | 706.804 |
| 1 | 296 | 720 | 104.944 |
| 2 | 186 | 294 | 43.764 |
| 3 | 166 | 138 | 21.644 |

Die feinste Stufe ist für den Blick direkt ins Laub gedacht. In Unreal die sechs Formen je Stufe als Instanzen bündeln und die gesamte Krone gemeinsam umschalten. Vor einem Einsatz im Wald die 154 Platzierungen je Baum und die Fernstufe im Spiel messen. Die drei Ansichten stammen aus Blender.

Für M_Krone das Bild T_Krone auf TexCoord 0 als sRGB laden. Die vier Streifen enthalten Zweigrinde sowie altes, mittleres und junges Laub. Drei Blattformen haben gewölbte Flächen, eine Mittelrippe und unterschiedlich stark eingerollte Ränder. Einzelne Löcher sind in der Nahstufe ausgespart. Die Blätter sind beidseitig und deckend. Für durchscheinendes Licht in Unreal Two Sided Foliage mit Grün als Maske verwenden. Die Punktfarben linear übernehmen. Rot steigt vom festen Blattansatz zur Spitze auf 0,63, 0,63, 0,39 und 0,34 je Stufe. Die Zweige bleiben fest.

## Holz aus dem Vergleichsstand 804bb69

[20 Meter](bilder/Holz-20m.webp) · [3 Meter](bilder/Holz-3m.webp) · [50 Zentimeter](bilder/Holz-50cm.webp)

## Holz und Wurzelansätze

Bei 20 m zählt der Umriss. Drei abgestorbene Astansätze und die verdickten Ränder einer alten Verletzung brechen die glatte Außenlinie. Der Abstand bezieht sich auf die Stammachse. Bei 3 m und 50 cm ist der Bezugspunkt jeweils die angepeilte Holzoberfläche. Zum Vergleich dienten nur beim Betrachten [rote Mangroven](https://www.floridamuseum.ufl.edu/southflorida/habitats/mangroves/species/), [deren Wurzelbögen](https://www.floridamuseum.ufl.edu/southflorida/habitats/mangroves/adaptations/) und [eine Würgefeige](https://www.wildsouthflorida.com/strangler.fig.html). Die genauen Kameraabstände dieser Fotos sind unbekannt.

Die oberen Wurzelbögen sind mit dem Stamm verwachsen. Sieben gemeinsame Anschlussringe mit jeweils 20 Punkten sitzen im 16-m-Modell bei 206 cm. [collar.py](../../art-source/plants/collar.py) erzeugt dieselben Ringe für alle Varianten und Entfernungen. [check.py](../../art-source/plants/check.py) prüft 140 Randpunkte, die verbindenden Kanten und die Übereinstimmung der Rindenkoordinaten an jedem Randpunkt. Stamm und Wurzelstock immer aus derselben Fassung übernehmen. Die älteren Wurzelstöcke passen nicht.

Alle Hauptwurzeln erreichen die berechnete Bodenhöhe, auch außerhalb der gespeicherten Fläche. Die geringste Tiefe beträgt bei Bogen 25 cm, bei Flut 26 cm und bei Geflecht 17 cm. Einige feine Spitzen hängen frei unter Wasser.

Die Pilze haben gewellte Ränder und flache Rippen auf der Unterseite. Zwei eigene Bilder mit je 768 × 384 Pixeln geben ihnen Wachstumsringe, Poren und unterschiedlich matte Stellen. Die frühere Probe enthielt sechs Kappen. Die drei Ansichten verwenden dasselbe Tageslicht. Aus 50 cm sind die längs verlaufenden Furchen zu erkennen. Einzelne Flächen zwischen den Rissen wirken noch weich, besonders links oben im Bild.

## Austauschbare Teile

Der Hohlstamm steht auf einem von drei Wurzelstöcken. Bogen lässt viel Platz zwischen den Wurzeln, Flut wächst flach am Ufer entlang und Geflecht teilt sich in viele dünne Ausläufer. Die folgenden Angaben gelten für die Uferprobe. Die Farbe der feuchten Rinde ändert sich mit der Höhe über dem Wasser. Auf der Wetterseite wachsen mehr Moos und helle Flechten. Die abstehenden hellbraunen Rindensplitter entfallen am Hohlstamm. Die kleinen Farne sind einzeln beweglich und folgen ihrem Stamm oder Wurzelstock.

Für das 16-m-Nahmodell aus dem [Exportordner](../../art-source/export/plants/detail/) immer SM_Nah_Hohlstamm_1600 und genau eine SM_Nah_Wurzel am selben Ursprung mit gleicher Drehung und Größe platzieren. Die drei Wurzelstöcke sind jeweils ein eigenes Modell mit Kollision an den dicken Wurzeln. Der Stamm allein endet oberhalb des Bodens. Der Windwert Rot bleibt an Wurzeln und Pilzen null. Der Pflanzenbestand der Spielkarte bleibt unverändert.

Das frühere Modell SM_Nah_Baumpilz hat seinen Ursprung am Ansatz und wächst in Blender entlang der lokalen X-Achse nach außen. Der Pilz hat keine Kollision. [fungi.py](../../art-source/plants/shore/fungi.py) sucht für jede Kappe einen Punkt auf dem Holz und setzt sie fünf Zentimeter in die Oberfläche. Die Kappen sind einzeln beweglich und folgen dem Stamm. Das Material M_Baumpilz verwendet eigene Bilder im Exportordner. Die automatische Platzierung läuft bisher nur in Blender.

Beim [Neuaufbau](../../art-source/plants/shore/build.py) sind die Argumente für Wurzeln und Pilze unabhängig. Die gespeicherte Probe verwendet `Geflecht` mit der neuen Aufsitzerliste. Mit `legacy` gilt wieder die frühere Pilzverteilung. Die beiden anderen Varianten der älteren Tafel verwenden `Bogen spores=0` und `Flut legacy spores=91`. Mit `spores=0` entfallen alle Aufsitzer. Im Modus `legacy` bestimmen andere ganze Zahlen die Verteilung. Mit `test only Ufer crop` entsteht der Bildausschnitt. Die entfernten Bäume sind eine Kulisse mit derselben Wurzelform und ohne Pilze.

## Frühere Pilzgruppen in Unreal

[Hohlstamm.json](../../art-source/export/plants/detail/Hohlstamm.json) enthält 16 Gruppen mit insgesamt 47 Ansätzen in lokalen Unreal-Zentimetern. Das Feld cm enthält X, Y, Z. Die Winkel yaw, pitch und roll sind in Grad angegeben. scale gilt vor der Drehung. Die Gruppen sind Alternativen. [anchors.py](../../art-source/plants/anchors.py) prüft den Kontakt jeder Kappe mit dem Stamm in allen vier Detailstufen.

Für einen ersten Versuch im [PCG-Werkzeug von Unreal](https://dev.epicgames.com/documentation/unreal-engine/procedural-content-generation-framework-node-reference-in-unreal-engine) einmal die Standorte auf dem Gelände bestimmen. Dieselben Punkte mit derselben Drehung und Größe an zwei Static Mesh Spawner geben. Der erste setzt den Stamm, der zweite wählt genau einen der drei Wurzelstöcke. Für einen Teil der Standorte mit dem Zufallswert des Punktes eine Pilzgruppe wählen und deren lokale Positionen mit der Baumposition, Drehung und Größe umrechnen. Die Liste muss dafür im Projekt eingelesen werden. Es gibt hier weder einen fertigen Unreal-Graphen noch eine Messung im Spiel.

## Empfehlung zum Pflanzeneditor

Den [Procedural Vegetation Editor von Unreal 5.9](https://dev.epicgames.com/documentation/en-us/unreal-engine/procedural-vegetation-editor-in-unreal-engine?application_version=5.9) für eine einzelne Astgabel des Hohlstamms ausprobieren. Mit Extract From Mesh eine Verzweigung übernehmen, das Stammprofil mit Mesh Builder verändern und das Ergebnis statisch exportieren. Der Graft Distributor kann weitere vorgeformte Verzweigungen auf einem Astgerüst verteilen. Trunk Texture Setup ist für die Ausrichtung der Rinde interessant.

Für die geschlossene Gabel und die austauschbaren Wurzeln bleiben die geprüften Modelle die Grundlage. Epic nennt das Werkzeug experimentell. Ein aus einem Modell neu abgeleitetes Astgerüst garantiert weder die geschlossene Öffnung noch deckungsgleiche Anschlussringe, die Windwerte oder die Pilzpositionen. Für die Verteilung der fertigen Bäume genügt PCG. Diese Einschätzung beruht auf der Dokumentation. Der Versuch im Editor ist offen.

## Oberflächen für den Import

Im [Exportordner](../../art-source/export/plants/detail/) liegen sechs Bilder mit insgesamt 6.033.045 Byte. T_Pilz_Farbe und T_Rinde_Farbe als sRGB laden. Bei beiden Relief-Bildern sRGB ausschalten. Rot enthält Höhe, Grün Rauheit und Blau eine aus der Höhe abgeleitete Schattierung. T_Rinde_NormalDX als Normalenkarte verwenden. Grün ist bereits für DirectX umgekehrt. Der Metallanteil beträgt null.

Die Rindenbilder mit 1024 × 1024 Pixeln verwenden den zweiten Satz Texturkoordinaten `Grain` (Unreal TexCoord 1). Die V-Richtung folgt Stamm und Wurzeln. Für das feine Relief beide Koordinaten mit fünf multiplizieren. Die ursprüngliche Farbkarte bleibt auf TexCoord 0. Den Holzbereich dort links oben in den Blender-Koordinaten auswählen. Bei den Wurzeln ist die gesamte Oberfläche Holz. Die Pilze verwenden ihr eigenes Bild auf TexCoord 0. Beim Import die zweite UV-Schicht erhalten und für automatisch erzeugte Lichtkarten ein anderes Ziel wählen. Normalen übernehmen. Die Feuchte, Flechten und Moosverteilung aus Blender müssen in Unreal separat eingerichtet werden.

## Ältere Vergleiche

[Ufer aus 740aa93](bilder/Ufer-Rinde.webp) · [Stamm vor dem Umbau](bilder/Rinde-Nah.webp) · [Baumpilze](bilder/Pilz-Nah.webp)

[Wurzelformen vor der Materialänderung](bilder/Wurzelformen.webp) · [Ufer aus 18983dc](bilder/Ufer-Geflecht.webp)


[Stand bb7f09b mit breitem Fuß](bilder/Hohlstamm-Ufer.webp) · [Erste Korrektur](bilder/Hohlstamm-Vergleich.webp)

Die beiden älteren Tafeln zeigen den Stand ff36fed.

[Augenhöhe](bilder/Ufer-Studie.webp) · [Nahaufnahme](bilder/Wurzel-Studie.webp) · [Blender-Szene](../../art-source/plants/shore/Ufer.blend) · [Quellen und Rechte](ki-und-assets.md)

## Was der Vergleich zeigt

In der Mitte verläuft ein flacher Wasserlauf. Links steht der Schirmbaum, rechts der Hohlstamm. Für die kleine Fläche sind sie als jüngere Bäume mit rund 8,8 und 9,9 Metern Höhe gesetzt. Außerhalb der Probe wurde nur das separate 16-m-Nahmodell des Hohlstamms geändert. Die erste Kamera steht 167 cm über dem Wasserspiegel, die zweite 105 cm darüber. Das Gelände misst 10 × 10 Meter. Kronen können über den Rand reichen. Die Bäume hinter der Fläche werden erst beim Rendern als Kulisse ergänzt und sind nicht in der Datei gespeichert.

Auf den älteren Tafeln zeigt das kleine Farbbild rechts die bisherigen Nahmodelle aus 92c30bd mit der früheren Uferbepflanzung auf demselben Gelände. Diese Ansicht wurde für den Vergleich neu aufgebaut. Sonnenstand, Himmel, Dunst, Blickwinkel und Belichtung sind gleich. Das graue Bild zeigt die neue Form mit mattem Material ohne Farbtexturen und Relief. Der Ausschnitt der Blätter bleibt erhalten. Der Wasserstand ist dort eine ebene Fläche. Das Bild ist zur Beurteilung der Geometrie in Graustufen gesetzt.

Cycles berechnet den Himmel mit Mehrfachstreuung und den Dunst als räumliches Volumen. AgX verwendet die neutrale Einstellung ohne zusätzlichen Kontrast. Die großen Ansichten haben 1440 × 1152 Pixel bei bis zu 22 Lichtproben pro Pixel, die kleinen 800 × 640 bei bis zu 10 Proben. Die Tafeln zeigen die kleinen Bilder verkleinert. Feindetails sind deshalb nur in der großen Fassung gut zu beurteilen.

## Aufbau und Aufwand

Die Rinde des Schirmbaums verwendet Farbe und Normalen mit 2048 × 2048 Pixeln. Höhen und Rauheit sind separat gespeichert. Zwei Größen des Reliefs geben dem Stamm grobe Furchen und kleine Risse. Die goldenen Fächer erhalten eine eigene Höhen-, Normalen-, Farb-, Rauheits- und Lichtdurchlasskarte. Kleine Fehlstellen folgen unterschiedlichen Alterszonen. Moos und Feuchte richten sich nach Neigung, Höhe über Wasser und örtlichen Unebenheiten. Der gescannte Farn und die Moospolster nutzen ausgeschnittene Blätter. Das kann bei vielfacher Überlagerung teuer werden.

| Messung in der gespeicherten Szene | Wert |
|---|---:|
| Unkomprimierte Blender-Datei mit eingebetteten Bildern | 55.208.753 Byte |
| Davon 44 eingebettete Bilder | 21.439.878 Byte |
| Einmal gespeicherte Formen ohne Dunstvolumen | 35 |
| Dreiecke dieser Formen | 368.740 |
| Platzierungen einschließlich Gelände und Wasser | 3.208 |
| Dreiecke aller Platzierungen vor Sichtprüfung | 2.555.962 |
| Schirmbaum und Hohlstamm ohne die modulare Krone | 99.350 und 64.208 |
| Geflecht und zwölf Aufsitzer | 17.794 und 174.294 |

Die 80-MB-Grenze bezieht sich auf die gespeicherte Szene einschließlich aller benötigten Bilddaten. Die Rohscans für den Neuaufbau und die Vergleichsbilder gehören nicht zu den Spieldaten. Die Szene ist ein separater Versuch. Die bisherige Platzierungsdatei lädt ihn nicht.

Ein Hektar mit derselben Dichte entspräche 100 solcher Flächen, also 320.800 Platzierungen und 256.252.800 Dreiecken vor der Sichtprüfung. Die 35 Formen und ihre Bilder ließen sich gemeinsam nutzen. Allein für 100 Kopien der Platzierungsliste mit je zwölf 32-Bit-Zahlen pro Objekt wären rechnerisch rund 15,4 MB nötig. Die Rechnung enthält weder Verwaltungsdaten noch Kollisionen. Eine wiederverwendete Gesamtgruppe bräuchte weniger Platz für Positionen, würde aber die Wiederholung im Wald sichtbar machen.

Für die Übertragung zuerst die Sichtweite der kleinen Pflanzen begrenzen. Allein die 430 Farne ergeben 773.840 Dreiecke auf der Probefläche. Rindenstücke, Farne und Moos außerhalb der direkten Umgebung des Spielers vereinfachen oder ausblenden. Die Darstellung in Unreal, das Umschalten zwischen den Stufen, die Größe im Spiel und die Bildrate wurden nicht gemessen.

## Wiederholung

Die fertige Blender-Datei kann ohne Downloads geöffnet werden. Für den Neuaufbau liegen die Python-Dateien im [Quellordner](../../art-source/plants/shore/).

1. [prepare.py](../../art-source/plants/shore/prepare.py) in einem leeren Arbeitsordner mit Python, NumPy, Pillow und curl ausführen. Die Datei lädt die dokumentierten freien Quellen, prüft die Originale und erzeugt die Oberflächen.
2. [bark_maps.py](../../art-source/plants/shore/bark_maps.py) im selben Arbeitsordner ausführen. Anschließend [crown_map.py](../../art-source/plants/crown_map.py) und [bracket_maps.py](../../art-source/plants/bracket_maps.py) mit Python starten. Dann mit Blender 5.3.1 plants.py mit dem Argument `detail` und anschließend anchors.py starten.
3. Die [Aufsitzer](aufsitzer.md) erzeugen. In Blender 5.3.1 [build.py](../../art-source/plants/shore/build.py) mit dem Arbeitsordner als erstem Argument nach dem doppelten Bindestrich starten. Die Option `write` speichert Shore.blend im Arbeitsordner. Die veröffentlichte Kopie heißt Ufer.blend. Die Option `test` rendert beide Ansichten. Mit `test canopy` entstehen die drei Kronenbilder in 1400 × 1080 Pixeln. Mit `crown=1` oder `crown=2` die beiden anderen Kronen wählen. Mit `test distances` entstehen die drei Ansichten mit 1100 × 890 Pixeln. Mit `legacy test macro` entstehen die beiden Nahaufnahmen für Geflecht und spores=27. Für die historischen Vergleichsbilder den jeweiligen alten Stand verwenden. Für neue Vergleichsbilder zwei weitere Durchläufe mit `test before` und `test clay` starten. Diese Durchläufe ohne `write` ausführen.
4. [verify.py](../../art-source/plants/shore/verify.py) in der neu geöffneten Datei prüft die eingebetteten Bilder, Geometrie und Größe. [panels.py](../../art-source/plants/shore/panels.py) erhält den Arbeitsordner als Argument und setzt die beiden Tafeln zusammen.
