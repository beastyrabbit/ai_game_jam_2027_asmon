# Kompakte Holzformen

Für Bau und Spieltest gilt jetzt der [Waldtest mit fünf Familien](hain.md).

[Zusammenbau](../../art-source/export/plants/waldholz/Baum-Rezepte.json) · [FBX-Auswahl für das Kerngebiet](../../art-source/export/plants/waldholz/Kern-FBX.json)

Oben von links nach rechts Schirmbaum, Hohlstamm, Wickelbaum, Zwillingskrone und Schleierbaum. Unten folgen Stelzknolle, Stufenstamm, Windtreppe, Netzbogen und Segelbaum. Jede Ansicht hat ihren eigenen Maßstab. Die Übersicht zeigt alle Aufsitzer zur Sichtprüfung.

![Zehn Referenzbäume mit Bewuchs](bilder/Waldholz-Baumgarten.webp)
![Dieselben Formen ohne Kronen und Aufsitzer](bilder/Waldholz-Staemme.webp)

## Auswahl für das Kerngebiet

Die fünf Baumfamilien in [kern.json](../../art-source/export/plants/kern.json) belegen 354 Standorte. Ihre 31 unterschiedlichen FBX einschließlich Kronen, Ästen, Pilzen und Aufsitzern belegen 18.962.276 Byte. Texturen, andere Pflanzen und das gepackte Unreal-Spiel sind darin nicht enthalten. Ob alle Pflanzen zusammen im Spiel unter der vorläufigen Grenze von 40 MB bleiben, ist offen.

| Familie | Standorte | Holz-FBX in Byte | Ansatzpunkte |
|---|---:|---:|---:|
| Netzbogen | 97 | 2.112.808 | 4 |
| Schirmbaum | 84 | 3.221.000 | 5 |
| Hohlstamm | 79 | 3.425.624 | 7 |
| Windtreppe | 77 | 1.721.672 | 4 |
| Schleierbaum | 17 | 1.661.208 | 7 |
| Wickelbaum | 0 | 3.221.304 | 5 |
| Zwillingskrone | 0 | 1.101.032 | 7 |
| Stelzknolle | 0 | 967.864 | 3 |
| Stufenstamm | 0 | 1.057.624 | 6 |
| Segelbaum | 0 | 1.022.808 | 3 |

Die zehn Stämme und neun Wurzelstöcke belegen zusammen 18.603.844 Byte. Der Wickelbaum übernimmt den Wurzelstock des Schirmbaums. Skalierung und Drehung immer auf die gesamte Gruppe anwenden. Jede Familie hat eine Referenzform. Andere Größen lassen sich gleichmäßig skalieren. Die Rezepte ersetzen keine bereits platzierten Bäume automatisch.

Bei jeder Krone die in closest_lod genannte feinste Stufe je Teil beachten. Der Hohlstamm verwendet die [Waldkrone 0](einbau.md). Für den Bewuchs die Ansätze von nah nach fern durchgehen. Die vorgegebene Dreiecksgrenze triangle_limit gilt für den gesamten Bewuchs eines Baumes. Wenn ein Teil zu teuer ist, die nächste passende Stufe wählen oder es ausblenden. So bleibt die Summe aus Holz, Krone und Aufsitzern bei höchstens 120.000 Dreiecken je Referenzbaum. Die Blender-Übersicht zeigt die volle Geometrie unabhängig von der Distanzwahl.

## Bildvergleich

Links die neue Fassung, rechts die [Nahstudie](schirm.md) aus 835747a bzw. der ursprüngliche Hohlstamm am Ufer. Gleiche Kamera und Beleuchtung je Paar. Abstand zur getroffenen Oberfläche 3 m am Fuß und 50 cm an der Rinde.

## Schirmbaum, 12 m

![Schirmbaum am Boden](bilder/Waldholz-Schirm-Fuss.webp)
![Schirmbaum im Detail](bilder/Waldholz-Schirm-Haut.webp)

Ein Stamm und ein Wurzelstock belegen 3.221.000 Byte. Die vier Spielstufen enthalten zusammen je 55.998, 14.200, 4.400 und 1.100 Dreiecke für das Holz. Kronenansatz und Fächer wie in der Nahstudie. Die unteren Ausläufer biegen vor ihrem Ende unter den Boden. In gestauchten Falten wechselt die Rinde weich zur räumlichen Projektion.

## Hohlstamm, 16 m

![Hohlstamm am Boden](bilder/Waldholz-Hohl-Fuss.webp)
![Hohlstamm im Detail](bilder/Waldholz-Hohl-Haut.webp)

Die beiden Stammhälften und zehn verzweigte Stelzwurzeln werden vor der Reduktion gemeinsam verschmolzen. 3.425.624 Byte, 56.000, 14.200, 4.400 und 1.100 Dreiecke. Die oberen Äste behalten die Form der 16-m-Vorlage für [deren Krone](../../art-source/export/plants/detail/Krone.json).

## Einbau und Prüfung

Aus [waldholz](../../art-source/export/plants/waldholz/) jeweils die beiden in der Liste wood genannten Teile mit gleichem Ursprung und synchronen Stufen einlesen. Nur die kompakte Fassung eines Namens importieren. Die Nahstudie liegt getrennt und verwendet teils dieselben Namen. Alpha der Vertexfarbe mischt von gemeinsamer räumlicher Projektion zur zweiten UV-Karte Grain. Die [gemeinsame Normalenkarte](../../art-source/export/plants/detail/T_Rinde_NormalDX.png) liefert feine Risse. Die Bilder zeigen das Blender-Relief. Die Umsetzung des Materials und der Laufzeittest in Unreal stehen aus. Die Größenangaben zählen die Holz-FBX einschließlich Kollision, ohne Texturen, Kronen und Bewuchs.

Die Dateien mit der Endung -Auflage.json enthalten die am neuen Holz geprüften Ansätze. [Distanzwahl](../../art-source/plants/schirm/distance.py) in lokalen Zentimetern, einzeln je Aufsitzer. Nur der nächste innerhalb von 90 cm darf Stufe 0 zeigen. Bis 340 cm gilt sonst Stufe 1, bis 900 cm Stufe 2. Die letzte Holzstufe blendet alle aus. Diese Werte sind Startwerte für den Spieltest.

Erzeugung aus art-source/plants mit Blender 5.3.1. Für NAME die Schlüssel aus Baum-Rezepte.json einsetzen. Schirm vor Wickelbaum erzeugen. Zuerst plants.py mit den Argumenten sunshade compact NAME CACHE ausführen. Danach plants.py mit sunsites compact, allen Familiennamen und CACHE. In Python schirm/recipes.py und schirm/distance.py ausführen. Abschließend in Blender check.py mit waldholz ausführen. CACHE ist ein gemeinsames Arbeitsverzeichnis. Für die Vergleichsbilder von Schirm und Hohl schirm/compare.py mit compact NAME only NAME CACHE ausführen. Die Referenzen aus 835747a als AltFuss.png, AltHaut.png, BisherFuss.png und BisherHaut.png im selben Verzeichnis ablegen. Dann schirm/slim_panels.py mit CACHE in Python ausführen.

Für die Übersichten schirm/gallery.py mit den Namen und CACHE ausführen. Mit complete vor der Namensliste kommen Krone und Bewuchs hinzu. schirm/sheets.py setzt beide Tafeln mit Pillow aus den Einzelbildern in CACHE zusammen.
