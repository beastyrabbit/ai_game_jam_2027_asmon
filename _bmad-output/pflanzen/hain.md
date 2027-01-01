# Kernwald · fünf Familien und neun Wuchsformen

[Neuer Kernwald mit Unterholz, Sichtweiten und Gelände](kernwald.md)

[Neue Karte](../../art-source/export/plants/kern-hain.json) · [Formen](../../art-source/export/plants/hain/Formen.json) · [Importauswahl](../../art-source/export/plants/hain/Import.json) · [Waldtest](../../art-source/export/plants/hain/Waldtest.json) · [Messwerte](hain.json)

Diese Fassung ersetzt für Bau und Test die Hohlstamm-Probe aus 59ee1a3. Das alte Verzeichnis benchmark liefert weiter Einzelteile. Die [alte Karte](../../art-source/export/plants/kern.json) bleibt als Vergleich erhalten. Nur eine der beiden Karten zur Landung laden.

![Zwischen den Bäumen, Augenhöhe 1,65 m](bilder/Hain-Wald.webp)

![Südblick vom Dach auf das Wahrzeichen](bilder/Hain-Dach.webp)

Die Blender-Bilder verwenden alle 572 Einträge der neuen Karte und die Kameras wald und dach_sued. Der Standort des Wahrzeichens ist separat geladen. Das Gelände folgt den Wegpunkthöhen, mit abgeflachten Standflächen, angedeutetem See und prozeduralen Bergen. Die Brustwehr und der Bodenbewuchs im Vordergrund dienen der Ansicht. Die Landung und das Gebäude sind nicht mitgerendert. Die Bilder verwenden bis in die Ferne Geometrie. Sie zeigen keine Unreal-Laufzeitmessung.

## Karte und Freiraum

| Baum | Erste Form | Zweite Form |
|---|---:|---:|
| Netzbogen | 49 | 48 |
| Schirmbaum | 42 | 42 |
| Hohlstamm | 40 | 39 |
| Windtreppe | 39 | 38 |
| Schleierbaum | 17 | – |

Die 354 Bäume behalten ihre Anker. Die übrigen 218 Einträge sind unverändert. Die zweite Form nutzt denselben Wurzelstock. Die Biegung beginnt oberhalb der höchsten gemeinsamen Kante aller vier Stufen. Die zweite Krone am Hohlstamm nutzt eine andere Astverteilung, die anderen Varianten wechseln die Kronenmodule. Die Datei enthält pro Standort eine Drehung, die Skalierung mit möglicher Spiegelung entlang X und eine Auswahl der geprüften Bewuchspunkte.

[Freiraummessung](../../art-source/export/plants/hain/Freiraum.json) mit den [bestehenden Prüfungen](../../art-source/plants/core.py) gegen 480 Sperrflächen und 1.541 Platzierungen der Landung. Alle fünf Wege mit ihren jeweiligen Randabständen und alle zehn Sichtachsen bleiben frei. Dazu gehören die beiden Dachachsen zu Wahrzeichen und See. Die kleinste Distanz von einer Wegachse bis zum umschließenden Baumkreis beträgt 4,982 m. Die unteren Baumkreise haben mindestens 1,85 m Abstand voneinander. Sie umfassen Holz, Kollisionspunkte, Krone und Aufsitzer bis 550 cm lokaler Höhe, auch beim kleinsten Maßstab mehr als zwei Meter über dem Fuß. Die Prüfung umfasst die zusätzlichen Bäume auf dem Höhenprofil. Nach dem Aufsetzen auf das endgültige Gelände die tatsächliche Kollision und Sicht in Unreal prüfen.

## Material

![Gleicher Ausschnittmaßstab an allen zehn Stämmen](bilder/Hain-Rinde.webp)

Oben Schirmbaum, Hohlstamm, Wickelbaum, Zwillingskrone, Schleierbaum. Unten Stelzknolle, Stufenstamm, Windtreppe, Netzbogen, Segelbaum. [Gesamtansicht ohne Kronen](bilder/Waldholz-Staemme.webp) und [mit Kronen](bilder/Waldholz-Baumgarten.webp).

[Rinde.json](../../art-source/export/plants/hain/Rinde.json) gilt für alle zehn Familien. Stamm und Fuß verwenden jeweils dieselbe Materialinstanz und dieselben lokalen Zentimeterkoordinaten. Die vorhandenen Karten für Farbe, Normalen und Rauheit stehen in [material.json](../../art-source/export/plants/benchmark/material.json) unter woodOverride. Die zweite UV-Schicht Grain erhalten. Alpha der Vertexfarbe mischt zwischen räumlicher Projektion und Grain.

[Rinde.hlsl](../../art-source/export/plants/hain/Rinde.hlsl) ist eine Annäherung an das Blender-Material für einen Custom-Knoten mit Float4-Ausgabe. LocalCm in lokalen Zentimetern, Albedo als lineare Rindenfarbe, Tint, PlateCm, Angle in Grad, Moss und Cover aus der jeweiligen Zeile. Grain erhält das lineare Relief, WetNoise ein räumliches Rauschsignal mit rund 32 cm horizontaler und 56 cm vertikaler Größe. RGB ergibt die Grundfarbe, Alpha den feinen Höhenanteil für die Normalenmischung. Der Farbton des Stufenstamms ist wieder grün. Beide HLSL-Ausdrücke wurden mit Testhüllen kompiliert. Die Materialgraphen in Unreal stehen aus.

## Zusammenbau

1. Pfade in Import.json gelten ab [plants](../../art-source/export/plants/). Die Einträge der Karte mit original verweisen über mesh auf einen Schlüssel in Formen.json. Übrige Einträge wie bisher aus plants.json laden. Alle Maße sind in Zentimetern. Z zeigt nach oben, Y ist bereits für Unreal gespiegelt.
2. Pro Baum zuerst die lokalen Transformationen der Teile anwenden, dann scale, yaw und cm des Standorts. Für negative X-Skalierung die gespiegelten Instanzen getrennt bündeln und die Flächenausrichtung prüfen. Auf beiden Holzteilen die gleichen Transformationen und Stufen verwenden. Die UCX-Hüllen des Holzes bleiben bei jedem Wechsel aktiv.
3. Für klassische Geometrie beide Teile aus wood und die Einträge aus canopy verwenden. levels gibt je Stufe die LOD pro Kronenmodul an. Bei −1 oder einem in omit aufgeführten Listenindex den Eintrag auslassen. Indizes beginnen bei null. Die Stufenbudgets einschließlich Bewuchs sind 120.000, 40.000, 12.000 und 3.000 Dreiecke pro Baum ohne Kollision und Überblendung.
4. Die Standortliste sockets indiziert growth.sockets. Diese Auswahl vor der [Distanzwahl](../../art-source/plants/schirm/distance.py) einsetzen und triangle_limit auf das jeweilige attachmentBudget setzen. Kameraposition durch die inverse Baumtransformation in den lokalen Raum bringen. Nur der nächste Aufsitzer unter 90 cm darf LOD0 erhalten. In der letzten Stufe alle ausblenden.
5. Für Nanite die Teile aus [Nanite.json](../../art-source/export/plants/hain/Nanite.json) mit sourceLOD 0 separat importieren und instanzieren. Die Hohlstammkronen verwenden je 154 voll modellierte Teile. Die übrigen Familien verwenden die höchste Geometriestufe ihrer Einzelteile. Keine zusätzliche klassische Krone und kein Fernbild im Nanite-Durchgang. Die Quelldaten liegen in den referenzierten FBX. Die Nanite-Erstellung und die Messung der tatsächlich gezeichneten Geometrie erfolgen beim Import und Test in Unreal.

## Fernansichten und Vergleich

![Vier Geometriestufen und rechts das jeweilige Fernbild](bilder/Hain-Stufen.webp)

Von oben nach unten stehen die Paare Netzbogen, Schirmbaum, Hohlstamm und Windtreppe, zuletzt der Schleierbaum. Die Tafel zeigt unbeleuchtete Farben ohne Aufsitzer. [T_Hain](../../art-source/export/plants/hain/T_Hain.png) enthält 144 Bilder, je 16 Richtungen pro Form. [Fern.json](../../art-source/export/plants/hain/Fern.json) liefert pair, Breite, Unterkante und die größte Umrissabweichung je Stufenwechsel über alle Blickrichtungen. Gemessen wird eins minus Schnittfläche geteilt durch Vereinigungsfläche der Deckungsmasken. Beim Wechsel von Stufe 2 zu 3 erreicht die Windtreppe 22,91 % und der Schleierbaum 21,94 %. Diese Wechsel bei Bewegung besonders prüfen.

Das bestehende SM_Wald_Bild reicht lokal von −1.000 bis +1.000 cm in X und von −200 bis +1.800 cm in Z. Lokal mit widthCm / 2.000 skalieren und danach um bottomCm + widthCm / 10 in Z verschieben. Zur Kamera drehen und den Baummaßstab anwenden. Für [WaldBild.hlsl](../../art-source/export/plants/benchmark/WaldBild.hlsl) die Nummer pair aus Fern.json verwenden. EyeXY ist die Kameradifferenz in der ursprünglichen lokalen Baumtransformation einschließlich Spiegelung. Bei gespiegelt angeordneten Bäumen auch die horizontale Bildkoordinate umkehren. Die erste Ansicht blickt von lokal +Y zum Stamm. Die Textur hat zwölf Spalten und zwölf Zeilen, Alpha-Grenze 0,5. Bei steiler Draufsicht Geometrie behalten.

## Test in Unreal

Waldtest.json legt dieselben 200 Standorte wie die frühere 100 × 100 m große Testfläche zugrunde. Der kleinste Achsabstand beträgt 4,70 m. Dieser Belastungstest ist von der begehbaren Karte getrennt. Er enthält alle neun Formen ohne Aufsitzer. Beide Durchgänge mit identischer Beleuchtung, Auflösung und Kamerafahrt von Süden durch die Mitte und zurück testen. Zunächst ohne Wind, danach mit Wind und Blick unter die Krone. Die klassischen Wechsel beginnen bei 15, 33, 65 und 95 m lokaler Entfernung. Die Breiten der Überblendungen stehen in fadeCm. CPU- und GPU-Bildzeit, Zeichenaufrufe, Speicher, Ladezeit und Paketgröße vergleichen.

Die klassische Auswahl belegt 28.940.140 Byte für 37 FBX, die Nanite-Auswahl 25.657.696 Byte für 40 FBX. Beide Listen enthalten auch die optionalen Aufsitzer. Das sind alternative Quellpakete für Bäume. Texturen und andere Pflanzen kommen hinzu. Die vorläufigen 40 MB für alle Pflanzen gelten für das gepackte Spiel und müssen nach dem Cook gemessen werden.

## Wiederholung

Aus [art-source/plants](../../art-source/plants/) mit Blender 5.3.1, Python, Pillow, NumPy und einem gemeinsamen beschreibbaren CACHE. Die vorhandenen Holz- und Kronen-FBX sind Eingaben. Blender-Skripte im Hintergrund mit den Argumenten nach dem doppelten Bindestrich starten.

1. hain/variants.py mit CACHE, plants.py mit grovepack CACHE, check.py mit hain und core.py mit hain CACHE. Die beiden historischen Weltstände aus core.py müssen lokal in Git vorhanden sein.
2. hain/views.py mit CACHE. Den vorhandenen benchmark/raster.c als raster.so in CACHE bauen wie im [ursprünglichen Waldtest](einbau.md). Danach in Python hain/atlas.py mit CACHE und hain/benchmark.py ohne Argumente ausführen.
3. hain/scene.py jeweils mit eye CACHE und roof CACHE, danach hain/swatch.py mit CACHE ausführen. In Python hain/panels.py mit CACHE verwenden. Für die beiden Zehnertafeln die [Holzstudien](waldholz.md) samt schirm/gallery.py und schirm/sheets.py verwenden.
