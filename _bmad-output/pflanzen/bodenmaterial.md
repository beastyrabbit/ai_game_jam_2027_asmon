# Boden für das Weltmaterial

![Blender links, hohe Stufe in der Mitte, niedrige Stufe rechts](bilder/Bodenmaterial.webp)

Die Bilder zeigen dieselben 16 × 10 m am südlichen Weg von oben, jeweils als unbeleuchtete Grundfarbe. Links steht der Blender-Shader, in der Mitte und rechts die CPU-Nachrechnung der beiden Fassungen. Die Weltmasken und die Farbwerte stimmen im Ansatz überein. Das vereinfachte Rauschen verschiebt die Ränder der Moos- und Steinflächen. Die niedrige Stufe hat weniger Steinzeichnung. Unreal-Mipwahl und Beleuchtung sind im Vergleich offen.

## Anschließen

[**Boden.hlsl**](../../art-source/export/plants/hain/Boden.hlsl) in einen Custom-Knoten mit Ausgabe Float4 kopieren. RGB an Base Color und A an Roughness anschließen. Specular bei 0,09 lassen. Bestehende Normalen und das Ufermaterial beibehalten. Bei separater Nassschicht den Maskenwert Bank mit 0,18 multiplizieren und als Coat Weight verwenden.

| Eingang | Typ und Quelle |
|---|---|
| WorldCm | Float3 aus Absolute World Position ohne Materialversatz in UE-Zentimetern. X zeigt nach Osten, Y nach Süden. |
| Mud, Cover, Litter, Path, Bank | Fünf lineare Skalare von 0 bis 1. Vorhandene Geländewerte mud, moss, litter, path und bank pro Vertex interpolieren. Die H_Terrain-Karten enthalten keine sRGB-Farben. |
| FloorRGB | Lineares RGB der vorhandenen Waldbodenprobe mit WorldCm.xy / 164. |
| FloorTex | Texture Object der gleichen forest_floor_diff.jpg mit sRGB und Wrap. |
| MossTex | Texture Object für moss_diff.jpg aus Ufer.blend mit sRGB und Wrap. Die Karte ist flächendeckend. Die ähnlich benannte moss_01_diff gehört zum ausgeschnittenen Pflanzenteil. |
| StoneTex | Texture Object für T_Wegstein.png aus dem Pflanzenimport mit sRGB und Wrap. |
| Low | Statische 0 oder 1 pro Materialvariante. Für die kleine Fassung 1 als Konstante kompilieren, damit die ungenutzten Zugriffe entfallen. |

Die Texturen werden beim Lesen in lineare Farben gewandelt. Keine zweite Gammakorrektur durchführen. Verschiedene Maßstäbe und ein versetzter Zugriff im Weltraum brechen die Kachelung auf. Die großflächige Mischung arbeitet mit 840 und 172 cm. Im Wegsaum blendet ein weicher Verlauf von Path 0,42 bis 0,96 stufenlos zur Waldbodenprobe unter den abgesenkten Wegkanten über. Die Daten gelten auch bei getrennten Terrainkacheln. Es werden keine Mesh-UVs gebraucht.

[Im Fragmenttest](../../art-source/plants/hain/check_ground.py) mit glslangValidator und konstantem Low enthalten die SPIR-V-Ausgaben drei beziehungsweise einen zusätzlichen Texturzugriff. Die bereits vorhandene Waldbodenprobe und die fünf interpolierten Masken sind Voraussetzungen. Die Anzahl ist im Unreal-Materialeditor gegenzuprüfen.

## Vergleich neu erzeugen

[ground_view.py](../../art-source/plants/hain/ground_view.py) in Blender mit dem gleichen Ausgabeordner wie für die Feldprobe starten. Es schreibt ground.png und die beiden Farbkarten aus dem gepackten Ufermodell. Dann [ground_compare.py](../../art-source/plants/hain/ground_compare.py) mit demselben Ordner unter Python ausführen. Die Nachrechnung verwendet dieselben Höhenraster-Dreiecke und eine angenäherte Texturfilterung.
