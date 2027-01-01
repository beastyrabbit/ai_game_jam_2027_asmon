# Kompakte Holzformen

Links die neue Fassung, rechts die [Nahstudie](schirm.md) aus 835747a bzw. der ursprüngliche Hohlstamm am Ufer. Gleiche Kamera und Beleuchtung je Paar. Abstand zur getroffenen Oberfläche 3 m am Fuß und 50 cm an der Rinde.

## Schirmbaum, 12 m

![Schirmbaum am Boden](bilder/Waldholz-Schirm-Fuss.webp)
![Schirmbaum im Detail](bilder/Waldholz-Schirm-Haut.webp)

Ein Stamm und ein Wurzelstock belegen 3.221.000 Byte. Die vier Spielstufen enthalten zusammen je 55.998, 14.200, 4.400 und 1.100 Dreiecke für das Holz. Kronenansatz und Fächer wie in der Nahstudie. Die unteren Ausläufer biegen vor ihrem Ende unter den Boden. In gestauchten Falten wechselt die Rinde weich zur räumlichen Projektion.

## Hohlstamm, 16 m

![Hohlstamm am Boden](bilder/Waldholz-Hohl-Fuss.webp)
![Hohlstamm im Detail](bilder/Waldholz-Hohl-Haut.webp)

Die beiden Stammhälften und zehn verzweigte Stelzwurzeln werden vor der Reduktion gemeinsam verschmolzen. 3.433.528 Byte, 56.000, 14.200, 4.400 und 1.100 Dreiecke. Die oberen Äste behalten die Form der 16-m-Vorlage für [deren Krone](../../art-source/export/plants/detail/Krone.json).

## Einbau und Prüfung

Aus [waldholz](../../art-source/export/plants/waldholz/) jeweils Stamm und Wurzel desselben Namens mit gleichem Ursprung und synchronen Stufen einlesen. Nur die kompakte Fassung eines Namens importieren. Die Nahstudie liegt getrennt und verwendet teils dieselben Namen. Alpha der Vertexfarbe mischt von gemeinsamer räumlicher Projektion zur zweiten UV-Karte Grain. Die [gemeinsame Normalenkarte](../../art-source/export/plants/detail/T_Rinde_NormalDX.png) liefert feine Risse. Die Bilder zeigen das Blender-Relief. Die Umsetzung des Materials und der Laufzeittest in Unreal stehen aus. Die Größenangaben zählen die Holz-FBX einschließlich Kollision, ohne Texturen, Kronen und Bewuchs.

Die Dateien mit der Endung -Auflage.json enthalten die am neuen Holz geprüften Ansätze. [Distanzwahl](../../art-source/plants/schirm/distance.py) in lokalen Zentimetern, einzeln je Aufsitzer. Nur der nächste innerhalb von 90 cm darf Stufe 0 zeigen. Bis 340 cm gilt sonst Stufe 1, bis 900 cm Stufe 2. Die letzte Holzstufe blendet alle aus. Diese Werte sind Startwerte für den Spieltest.

Erzeugung aus art-source/plants mit Blender 5.3.1. Für NAME jeweils Schirm oder Hohl einsetzen. Zuerst plants.py mit den Argumenten sunshade compact NAME CACHE ausführen. Danach plants.py mit sunsites compact Schirm Hohl CACHE und check.py mit waldholz. CACHE ist ein gemeinsames Arbeitsverzeichnis. Für die Vergleichsbilder schirm/compare.py mit compact NAME only NAME CACHE ausführen. Die Referenzen aus 835747a als AltFuss.png, AltHaut.png, BisherFuss.png und BisherHaut.png im selben Verzeichnis ablegen. Dann schirm/slim_panels.py mit CACHE in Python ausführen.
