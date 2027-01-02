# Boden für das Weltmaterial

![Blender links, hohe Stufe in der Mitte, niedrige Stufe rechts](bilder/Bodenmaterial.webp)

![Schräg aus 1,60 m Augenhöhe, gleiche Reihenfolge](bilder/Bodenmaterial-Augenhoehe.webp)

Oben sind 40 × 40 m am südlichen Weg zu sehen, darunter der Blick nach Norden aus 1,60 m Höhe. Links steht jeweils die unbeleuchtete Blender-Vorlage. Die Mitte zeigt die CPU-Nachrechnung der hohen Stufe, rechts folgt die niedrige Stufe. Die Moos- und Steinflächen liegen durch das vereinfachte Rauschen an anderen Stellen. In der niedrigen Stufe liefert entsättigter Waldboden die Steinzeichnung. Unreal-Mipwahl und Beleuchtung sind offen.

## Anschließen

[**Boden.hlsl**](../../art-source/export/plants/hain/Boden.hlsl) in einen Custom-Knoten mit Ausgabe Float4 kopieren. RGB an Base Color und A an Roughness anschließen. Specular bei 0,09 lassen. Bestehende Normalen und das Ufermaterial beibehalten. Bei separater Nassschicht den Maskenwert Bank mit 0,18 multiplizieren und als Coat Weight verwenden.

| Eingang | Typ und Quelle |
|---|---|
| WorldCm | Float3 aus Absolute World Position ohne Materialversatz in UE-Zentimetern. X zeigt nach Osten, Y nach Süden. |
| Mud, Cover, Litter, Path, Bank | Fünf lineare Skalare von 0 bis 1. Vorhandene Geländewerte mud, moss, litter, path und bank pro Vertex interpolieren. Die H_Terrain-Karten enthalten keine sRGB-Farben. |
| FloorTex | Texture Object für forest_floor_diff.jpg aus Ufer.blend mit sRGB und Wrap. |
| MossTex | Texture Object für moss_diff.jpg aus Ufer.blend mit sRGB und Wrap. Die Karte ist flächendeckend. Die ähnlich benannte moss_01_diff gehört zum ausgeschnittenen Pflanzenteil. |
| StoneTex | Texture Object für T_Wegstein.png aus dem Pflanzenimport mit sRGB und Wrap. |
| Low | Statische 0 oder 1 pro Materialvariante. Für die kleine Fassung 1 als Konstante kompilieren, damit die ungenutzten Zugriffe entfallen. |

Die Texturen werden beim Lesen in lineare Farben gewandelt. Keine zweite Gammakorrektur durchführen. Die bisherige externe Waldbodenprobe FloorRGB entfernen. Beide Stufen lesen den Waldboden direkt im Knoten mit 164 cm und mit um rund 37° gedrehten 107 cm. Räumliches Rauschen verschiebt die beiden Abtastungen und das Moos kontinuierlich. Sieben gegeneinander gedrehte Rauschlagen von 840 bis 14 cm formen die Übergänge zwischen Moos, Stein und Laub. Ab 0,8 cm Bodenbreite pro Pixel wird die Mooszeichnung zum mittleren Farbwert der Karte hin abgeschwächt. Der Knoten braucht dafür die Bildschirmableitungen im Pixelshader. Im Wegsaum blendet ein weicher Verlauf von Path 0,42 bis 0,96 stufenlos zur Waldbodenprobe unter den abgesenkten Wegkanten über. Die Daten gelten auch bei getrennten Terrainkacheln. Es werden keine Mesh-UVs gebraucht.

[Im Fragmenttest](../../art-source/plants/hain/check_ground.py) mit glslangValidator und konstantem Low enthalten die SPIR-V-Ausgaben insgesamt vier beziehungsweise drei Texturzugriffe. Gegenüber der Grundprobe kommen auf Hoch drei und auf Niedrig zwei hinzu. Die fünf Masken werden interpoliert. Die Anzahl ist im Unreal-Materialeditor gegenzuprüfen.

## Vergleich neu erzeugen

[ground_view.py](../../art-source/plants/hain/ground_view.py) in Blender mit dem gleichen Ausgabeordner wie für die Feldprobe starten. Es schreibt ground.png, ground-eye.png und die beiden Farbkarten aus dem gepackten Ufermodell. Dann [ground_compare.py](../../art-source/plants/hain/ground_compare.py) mit demselben Ordner unter Python ausführen. Die Nachrechnung verwendet dieselben Höhenraster-Dreiecke und eine angenäherte Texturfilterung.
