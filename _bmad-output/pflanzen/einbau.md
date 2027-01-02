# Hohlstamm in Unreal 5.9

Für Bau und Spieltest gilt jetzt der [Waldtest mit fünf Familien](hain.md) sowie für die aktuelle Spielkarten-Probe die [Nordzufahrt am offenen Tor](nordtor.md) (siehe Abschnitt **Nordzufahrt 05: Material-Verdrahtung** weiter unten).

[Platzierungen](../../art-source/export/plants/benchmark/wald.json) · [Materialien](../../art-source/export/plants/benchmark/material.json) · [FBX-Messungen](wald.json) · [Stamm und Wurzeln](nahmodelle.json)

---

## Nordzufahrt 05 · Unreal-Materialverdrahtung (`Col` & `Falte_Unten`)

Für die überarbeiteten Bauteile der Nordzufahrt (`SM_Nord_Stelzast_B0..B2`, `SM_Nord_Stelzschirm_B0..B2`, `SM_Nord_Faltsegel_B0..B2`, `SM_Nord_Kannen_B0..B2`) sind **keine zusätzlichen Texturkarten** nötig. Beim FBX-Import zwingend **Vertex Colors übernehmen (`Import Vertex Colors = Replace`)**, Normalen übernehmen und `Color` als sRGB sowie `NormalDX` (DirectX) und `ACTR` (AO / Curvature / Thickness / Roughness) linear importieren.

### 1. `Stelze` · Rindenritzen-Moos mit Relief über Vertex Color `Col`
- **Eingang:** FBX-Vertex-Color-Attribut `Col` (sRGB/Byte, Corner-Domain). `VertexColor.R` trägt die weiche Rindenritzen- und Schattenseiten-Maske. (`VertexColor.G` ist als Reservekanal vorhanden und bleibt im Standard-Shader aus, damit keine glatten Flechtenflecken auf den unteren Wurzeln entstehen.)
- **Moosmaske (weich in den Furchen, trockene Grate bleiben frei):**
  - `CreviceTerm = 0,22 + 1,55 * (1 - T_Borke_ACTR.R)`
  - `Detail13 = Detail.png` bei `TexCoord0 * 13` (`Detail34 = Detail.png` bei `TexCoord0 * 34`)
  - `MossRaw = VertexColor.R * CreviceTerm * MapRange(Detail13.G, 0..1 -> 0,72..1,25)`
  - `MossMask = MapRangeClamped(MossRaw, 0,16..0,64 -> 0,0..0,78)`
- **Gedeckte, mehrfarbige Moosfarbe (BaseColor, linear):**
  - `MossDarkMid = Lerp((0,028, 0,044, 0,016), (0,056, 0,076, 0,024), Detail13.R)`
  - `TipMask = MapRangeClamped(Detail34.R, 0,56..0,92 -> 0,0..0,65)`
  - `MossColor = Lerp(MossDarkMid, (0,098, 0,112, 0,036), TipMask)`
  - `BaseColor = Lerp(BarkBaseColor, MossColor, MossMask)`
- **Rauheit & Glanzfreiheit:** `Roughness = Lerp(Max(0,91, T_Borke_ACTR.A), 0,98, MossMask)`, `Specular = 0,085`.
- **Normale & samtiges Moos-Relief:** `T_Borke_NormalDX` + `Detail13.R` Fein-Bump + zusätzlicher Mikro-Relief-Bump aus `Detail34.R` mit Stärke `0,82 * MossMask` (Höhe `0,0048 m`), damit dickere Moospolster auch aus 50 cm echte Oberflächentiefe zeigen.

### 2. `Falte_Unten` · Rotbraune Unterseite von `Faltsegel` (ohne Zusatztextur)
- **Zweck:** `Faltsegel_B0` nutzt eine geschlossene 3D-Blattschale mit Materialslot `Falte` (grüne Oberseite) und `Falte_Unten` (rotbraune Unterseite) auf derselben `Atlas_*`-Karte. Für einseitige Fernstufen (`B1`/`B2`) trennt `TwoSidedSign` (`> 0` → `Falte`, `<= 0` → `Falte_Unten`).
- **BaseColor (linear):**
  - Luminanz aus `Atlas_Color`: `L = Dot(Atlas_Color.RGB, (0,2126, 0,7152, 0,0722))`
  - `LNorm = MapRangeClamped(L, 0,025..0,24 -> 0,0..1,0)`
  - `RustCol = Lerp((0,24, 0,052, 0,024), (0,56, 0,175, 0,068), LNorm)` (warmes Rotbraun in der Spreite, helleres Rost-Terrakotta auf Adern und Mittelrippe)
  - `BaseColor = RustCol * Lerp(1,0, Atlas_ACTR.R, 0,50)`
- **Rauheit & Durchlicht:** `Roughness = Max(0,76, Atlas_ACTR.A)`, `Specular = 0,11`, Shading Model `TwoSidedFoliage`, `SubsurfaceColor = Lerp(BaseColor, (0,55, 0,14, 0,045), 0,50)`, Durchlichtstärke `0,42 * (1 - Atlas_ACTR.B)`.

### 3. `Kanne` · Dünnes, durchscheinendes Gewebe (Atlas Q3)
- Shading Model `TwoSidedFoliage`, `TintLinear = (0,94, 0,92, 0,84)`, `Roughness = Max(0,54, Atlas_ACTR.A)`, `Specular = 0,16`, Durchlichtstärke `0,663 * (1 - Atlas_ACTR.B)` (hohe Gegenlicht-Transparenz am dünnen Kannenbauch, dichtere Lippe durch höheren `ACTR.B`-Wert).

---

[Von unten, links die dichte Krone und rechts die Waldkrone](bilder/Wald-Unten.webp) · [Stufen 0 bis 3 und Fernbild von links nach rechts](bilder/Wald-Stufen.webp)

## Gleiche Ausgangslage für beide Tests

Die Pfade in der Platzierungsliste gelten ab [benchmark](../../art-source/export/plants/benchmark/). Den benachbarten Ordner [detail](../../art-source/export/plants/detail/) mitnehmen. Der zusätzliche Ordner benchmark belegt 14.101.850 Byte vor dem Import. Die alten Nahmodelle mit fest eingebauter Krone würden das Laub doppelt zeichnen.

1. Eine ebene Fläche von 100 × 100 m mit Mittelpunkt [0, 0, 0] anlegen. Die 200 Einträge unter `instances` verwenden. Der kleinste zulässige Abstand der Stammachsen ist 4,70 m. Wurzeln und Kronen können einander überdecken und über die Grenze ragen. Der Wald ist eine Belastungsprobe außerhalb der Spielkarte.
2. Zentimeter, Z oben, X nach Osten und −Y nach Norden. Die Y-Achse ist in den Listen schon gespiegelt. Erst gleichmäßig mit `scale` skalieren, um `yaw` Grad um Z drehen und dann nach `cm` verschieben. Indizes beginnen bei null. Alle neun Paarungen kommen vor.
3. Je Standort einmal `trunk` und einmal `roots[root]` am gleichen Ursprung einsetzen. Nur die 24 UCX-Hüllen des Stamms und die 21 der Wurzel aktivieren. Bei jedem Wechsel die Kollision behalten. Pilze, Farne und zusätzliche Uferobjekte sind in beiden Messungen weggelassen.
4. FBX mit Maßstab 1 importieren, Normalen und Vertexfarben übernehmen. Für Holz die Materialzuordnung am Stamm und an den Wurzeln mit `woodOverride` ersetzen. Die Rinde liegt auf TexCoord 1. Diese UV-Schicht vor dem automatischen Erzeugen von Lichtkarten schützen. Farbe in sRGB, Normalen in DirectX-Richtung, Relief linear. Weitere Angaben stehen in der [Uferprobe](ufer.md). Die Zweige verwenden die Stammrinde im ersten Streifen von T_Krone. Die regelmäßige Querstreifung der Blätter wurde entfernt.

## A · Klassische Detailstufen

Nanite deaktivieren, FBX-Detailgruppen übernehmen und die automatische Vereinfachung abschalten. Genau eine Krone aus `crowns[crown]` am Stammursprung hinzufügen. Pro Baum die Stufe von Krone, Stamm und Wurzel gemeinsam wechseln. Gleiche Modell- und Materialkombinationen als Instanzen bündeln.

| Wurzel | Bis 15 m | Bis 33 m | Bis 65 m | Bis 95 m | Dahinter |
|---|---:|---:|---:|---:|---:|
| Bogen und Flut, je Baum | 116.322 | 37.812 | 11.046 | 2.882 | 2 |
| Geflecht, je Baum | 119.878 | 38.484 | 11.186 | 2.980 | 2 |
| Davon Krone | 37.876 | 17.836 | 5.172 | 168 | im Bild |

Die Zahlen zählen sichtbare Geometrie ohne Kollision und ohne gleichzeitige Darstellung zweier Stufen. Die Entfernungen sind Startwerte. Die Kameradistanz zum Stammfuß durch den Maßstab teilen. Um jede Grenze aus `lodDistanceCm` eine Zone der Gesamtbreite `fadeCm` zentrieren. Innerhalb der Zone den Anteil der neuen Stufe mit SmoothStep von 0 auf 1 erhöhen. Für beide Formen dasselbe zeitlich versetzte Bildschirmmuster mit komplementären Schwellen nutzen. Beim ersten Test Wind ausschalten, dann mit identischer Weltphase und Tagesbeleuchtung prüfen.

In Stufe 0 sind die sechs tiefsten Büschel vollständig modelliert. Für die übrigen 134 Büschel liegen drei sich kreuzende Flächen pro Gruppe vor. In Stufe 1 tragen 18 Büschel vereinfachte Einzelblätter, in Stufe 2 noch sechs. In Stufe 3 teilen sich jeweils zehn Büschel die drei Ansichten eines Astes. Die dünnen Wurzelausläufer bleiben auch dort sichtbar.

- M_Krone deckend und M_Bueschel mit Alpha ab 0,5 sichtbar. Beide beidseitig mit Two Sided Foliage, RGB in sRGB, Alpha linear. Beim Erzeugen der kleineren Texturstufen die sichtbare Alpha-Fläche erhalten.
- Rot steuert Wind, Grün Durchlicht. Die Blattgruppen gemeinsam um wenige Zentimeter bewegen, die dicken Zweige bleiben fest. Die gekreuzten Gruppen können bei flachen Winkeln oder kräftigem Wind auffallen.

### Fernbild

Die drei sichtbaren Teile gemeinsam durch SM_Wald_Bild ersetzen. Das beidseitige Rechteck besteht aus zwei Dreiecken und steht in der lokalen XZ-Ebene. Es reicht von −10 bis +10 m in X und von −2 bis +18 m in Z. Den Fußpunkt beibehalten, nur um die Hochachse drehen. Die lokale +Y-Achse soll waagerecht zur Kamera zeigen. Die Materialauswahl benötigt weiterhin die ursprüngliche Baumdrehung.

[T_Wald](../../art-source/export/plants/benchmark/T_Wald.png) enthält 12 × 12 Felder mit je 160 × 160 Pixeln, zeilenweise von links oben. Pro Kombination folgen 16 Richtungen in Schritten von 22,5 Grad. Bild null blickt von lokal +Y zum Stamm, Bild vier von +X. Die Textur enthält Grundfarben und Deckkraft. Sie ist für bodennahe Kameras gedacht. Bei einer Draufsicht Stufe 3 behalten.

[WaldBild.hlsl](../../art-source/export/plants/benchmark/WaldBild.hlsl) in einen Custom-Knoten mit Ausgabe Float4 einsetzen. `Atlas` ist ein TextureObject für T_Wald, `UV` ist TexCoord 0, `Pair` ist 3 × root + crown. Für `EyeXY` die Differenz von Kameraposition und Fußpunkt mit der inversen ursprünglichen Baumdrehung in den lokalen Raum bringen und XY nehmen. `Threshold` ist ein gleichverteilter Bildschirmwert zwischen 0 und 1 für den Übergang zwischen den benachbarten Blickrichtungen. RGB an die Grundfarbe und Alpha an die Deckkraftmaske legen. Atlas begrenzen und sehr kleine Mip-Stufen mit vermischten Feldern vermeiden.

## B · Nanite

Die Felder unter `nanite` verweisen auf die dichten Ausgangsmodelle. Für den zweiten Durchlauf separate Nanite-Assets aus Stufe 0 des Stamms, der drei Wurzeln sowie der sechs Ast- und Blattmodelle erstellen. Unter `placements` die Liste mit Index `crown` wählen. Jedes Feld `mesh` bezeichnet eine FBX gleichen Namens unter `meshDirectory`. Die 154 lokalen Transformationen sind relativ zum Stamm. Die Baumtransformation auf jede einzelne anwenden. Alle gleichen Teile instanzieren. M_Krone deckend belassen. Keine Waldkronen oder Fernbilder aus A zusätzlich einsetzen.

Alle 4.620 Blätter pro Baum bestehen aus Geometrie. Die Krone enthält 706.804 Dreiecke vor der Nanite-Auswahl. Mit Stamm und Wurzeln sind es 785.250 oder 788.806. Die tatsächlich gezeichnete Menge und der Aufwand für die Instanzen müssen im Spiel gemessen werden.

## Prüfung und Grenzen

Die Blender-Aufnahmen von unten nutzen die gleiche Kamera und Beleuchtung. Rechts wurde die exportierte Waldkrone aus dem FBX zurückgelesen. In der Mitte bleiben die Gabeln und der freie Himmel zu sehen. Der linke Rand wirkt mit den Blattgruppen heller und dichter. Ob das beim Laufen auffällt, ist offen.

Der [Stufenvergleich](bilder/Wald-Stufen.webp) zeigt drei Kombinationen ohne Beleuchtung. Für jede der neun Kombinationen wurden alle 16 Blickrichtungen mit derselben orthografischen Kamera berechnet. Die Messung vergleicht jeweils 128 × 128 Pixel. Die Umrissabweichung ist eins minus Schnittfläche geteilt durch Vereinigungsfläche der Deckungsmasken. Die Fläche misst die Änderung der gesamten Bedeckung. Helligkeit und Farbkanal beziehen sich auf die deckungsgewichteten mittleren RGB-Werte auf einer Skala von 0 bis 255. Die Helligkeit verwendet die Gewichte 0,2126, 0,7152 und 0,0722.

| Wechsel | Größte Umrissabweichung | Größte Flächenänderung | Helligkeit | Größter Farbkanalunterschied |
|---|---:|---:|---:|---:|
| 0 → 1 | 2,66 % | 1,91 % | 0,59 | 0,71 |
| 1 → 2 | 3,16 % | 1,35 % | 0,72 | 0,79 |
| 2 → 3 | 8,83 % | 2,48 % | 2,82 | 3,13 |
| 3 → Bild | 5,53 % | 0,94 % | 1,11 | 1,23 |

Besonders den Wechsel bei 65 m zwischen den Ästen prüfen. Die Messung erfasst weder Schatten noch Mip-Stufen, Wind oder die Bewegung zwischen zwei Blickrichtungen. Das HLSL-Beispiel wurde mit einer HLSL-Testhülle kompiliert. Der Materialgraph in Unreal, die Überblendung und die Laufzeit sind noch offen. Für beide Varianten dieselbe Strecke vom südlichen Rand zur Mitte und zurück verwenden, dabei unter einer Krone hochsehen. Bei gleicher Auflösung Bildzeit auf CPU und GPU, Zeichenaufrufe, Grafikspeicher, Ladezeit und Größe im gepackten Spiel vergleichen.

## Wiederholung

1. [crown_map.py](../../art-source/plants/crown_map.py) nach den Rindenbildern ausführen. Die Nahmodelle wie in der Uferprobe erzeugen. Einen leeren Arbeitsordner als CACHE wählen.
2. In Blender 5.3.1 [source.py](../../art-source/plants/benchmark/source.py) mit CACHE nach dem doppelten Bindestrich starten. Es aktualisiert die eingebettete Kronenfarbe und schreibt die Geometrie in den Arbeitsordner.
3. [raster.c](../../art-source/plants/benchmark/raster.c) unter Linux mit GCC und den Optionen `-O3 -fPIC -shared` sowie `-lm` als raster.so in CACHE bauen. [bake.py](../../art-source/plants/benchmark/bake.py) mit NumPy, Pillow und CACHE als Argument ausführen.
4. [plants.py](../../art-source/plants/plants.py) in Blender mit `benchmark CACHE` und danach [check.py](../../art-source/plants/check.py) je einmal mit `benchmark` und `detail` aufrufen. [proof.py](../../art-source/plants/benchmark/proof.py) mit CACHE schreibt Dicht.png und Wald.png für den Vergleich nebeneinander.
