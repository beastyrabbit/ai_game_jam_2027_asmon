# Bruchstelle · Messprobe für Unreal

[Export](../../art-source/export/plants/breach_ue/) aus der [Revision 02](bruchstelle.md) von 5d5b00fd. Das Paket steht separat. Keine Änderung an Welt, Lader, Spielwald oder Materialbibliothek des Spiels. Die Quelldateien sind für einen Import mit Git LFS bestimmt. Es gibt noch keinen Unreal-Cook und keine Messung auf der Zielhardware.

![Links die Vorlage, in der Mitte A, rechts B in der Nahstufe](bilder/UE-Probe-Auge.webp)

[Gesamtfläche](bilder/UE-Probe-Ganz.webp) · [Zwei Meter](bilder/UE-Probe-ZweiMeter.webp) · [Betonbruch](bilder/UE-Probe-Bruch.webp) · [Blatt](bilder/UE-Probe-Blatt.webp) · [Kapsel](bilder/UE-Probe-Kapsel.webp)

Links steht jeweils das Tagesbild der Vorlage. Für die anderen beiden Spalten löscht das Vergleichsskript die Geometrie der Blender-Datei und baut die Szene aus den erneut eingelesenen FBX-Daten, Platzierungen und Karten auf. Beleuchtung, Sensor, Blickwinkel und Auflösung bleiben gleich. Die Bilder zeigen die Geometrie **vor** der Nanite-Aufbereitung und vor der Unreal-Texturkompression. Die Shader in Cycles nähern die vorgesehenen Unreal-Materialien an.

A erhält die Bruchflächen und die Rippung des Stahls besser. In B wirken die Stäbe bei 50 cm Abstand eckiger und die Rippen unterbrochen. Aus Augenhöhe ist der Abstand kleiner. In beiden Exporten fallen die helleren Blätter, die veränderten Pflanzen im Hintergrund und das gröbere Material am Plattenrand auf. Dünne Flächen haben zwei sichtbare Seiten und Durchlicht. Die zusätzlichen Innenflächen der Hüllen und Blattkanten aus der Blender-Vorlage entfallen. Für später vorgemerkt sind die tuchartige Sandform, undeutliche Profilränder und die flache Abendkulisse.

## Übergabe an Bau und Test

1. Zwei isolierte Testkarten mit identischen Licht- und Kamerawerten anlegen. Je Schlüssel in [Instances.json](../../art-source/export/plants/breach_ue/Instances.json) die gleichnamige JSON öffnen. Für A das Mesh unter `A.file` importieren, Nanite entsprechend `nanite` einschalten. Für B `B[0].file` als normales Static Mesh importieren und alle weiteren Einträge der Reihe nach als externe LODs desselben Assets laden. Getrennte Zielordner verwenden, da beide Fassungen zum Teil dieselbe Eingabedatei referenzieren. Die Pfütze bleibt in beiden Varianten ein eigenes konventionelles Mesh. Keine automatischen Kollisionen für diese Kameraprobe.
2. FBX mit Z nach oben, Y vorwärts und UnitScaleFactor 100, also Meter. Szeneneinheiten konvertieren und mit dem Bodenmaß 800 × 800 cm kontrollieren. Die Platzierungsmatrizen sind drei Zeilen zu vier Werten in Blender-Koordinaten. Für Spaltenvektoren gilt `p' = M[:3,:3] @ p + M[:,3]`. Bei FBX-Import mit Y-Spiegelung lautet die Unreal-Transformation mit `D = diag(1,-1,1)` entsprechend `D @ M[:3,:3] @ D` und `100 * D @ M[:,3]` in Zentimetern. Drehung und nicht einheitliche Skalierung erhalten. Ein ISM pro Modell, je Matrix eine Instanz. Auch die Identitätsmatrizen der Einzelstücke laden.
3. Materialien anhand der geordneten Liste `slots` und der FBX-Namen `M_<Schlüssel>` zuweisen. Die vollständigen Werte pro Platz stehen in `materials` und identisch im [Materialverzeichnis](../../art-source/export/plants/breach_ue/Materials.json). Keine Bildpfade im FBX. Farbkarte sRGB, Multiplikator `0.945 × tint` in linearer Farbe. NormalDX als Normalmap mit Stärke 0,82 ohne zusätzliche Grünumkehr. ACTR linear mit Alpha importieren. R liefert AO, G Krümmung, B relative Dicke und A die effektive Rauheit. `roughness` ist der Grundwert, Metall und Specular sind Skalare. Für TwoSidedFoliage die Grundfarbe mit `subsurface × (1 − B)` für das Durchlicht gewichten. Regen verwendet SingleLayerWater. Die Werte für Transmission, IOR und Klarlack beschreiben das Aussehen der Cycles-Vorlage und müssen im Wassermaterial abgeglichen werden.
4. Die sechs Kameras stehen am Ende von [compare.py](../../art-source/plants/breach_ue/compare.py) in Metern mit Ziel und Brennweite für 36 mm Sensorbreite. Pro Standpunkt bei 1440 × 900 nach dem Streaming dieselbe Kamerafahrt aufzeichnen. Für A und B getrennt Cook-Größe, Texturpool, Nanite-Seiten, GPU-Zeit, Render- und Game-Thread sowie Bildzeitverteilung vergleichen. Bei B die Übergänge aller LODs und bei A die Silhouette im Gegenlicht prüfen. Der existierende Pflanzenlader setzt diese Messprobe nicht automatisch auf.

## Größe und Hochrechnung

[Gemessene Dateigrößen je Modell und Gesamtpaket](bruchstelle-bytes.md). A und B teilen sich die 90 PNGs. Die Probe hat 41 Modellgruppen mit 21.782 Plätzen. Von 30 Werkstoffen haben neun die ursprünglichen Höhenfeldkarten. Fünf weitere nutzen Scans, die übrigen 16 eigene prozedurale Karten. Die zusätzlichen Karten nähern die Struktur und Dicke an. Hier wurde keine vollständige Strahlmessung vom Hochmodell durchgeführt.

[Rechenweg](../../art-source/plants/breach_ue/estimate.py) für acht Pflanzenarten und drei Baumfamilien mit der hohen [Kernwald-Belegung](kernwald.md). Die Werte sind Eingabedaten in MiB. Es werden nur die Modellbibliothek und Plätze hochgerechnet. Gebäude, Straßen, Wasser, Spiellogik, Landschaftsgeometrie und weitere Spielinhalte sind ausgenommen.

| Annahme | A Geometrie | B Geometrie inkl. LODs | A gesamt | B gesamt |
|---|---:|---:|---:|---:|
| Eine Form je Pflanze, Krone und oberer Stamm zusätzlich 50 % des Baumfußes | 324 | 136 | 1.124 | 936 |
| Zwei Formen je Pflanze, Krone und oberer Stamm zusätzlich 150 % des Baumfußes | 568 | 239 | 1.368 | 1.040 |

- Grundlage sind drei unterschiedliche Baumfüße mit Wurzeln, Pilzen und Flechten. Der obere Baum fehlt in der Probe, die beiden Aufschläge sind Szenarien. Eine Pflanze kostet ein Siebtel der gemessenen Nahpflanzen samt Adern, Fruchtständen und vereinfachten Stauden. Falllaub, Gräser, Kies und Reisig werden einmal gespeichert.
- Für 560.364 Einzelpflanzen und 572 Baumstandorte fallen bei 48 Byte pro Transform rund 25,7 MiB an. Das ist eine flache Matrixliste ohne Verwaltungsdaten. Die echte Gruppierung, Fernformen und Kompression ändern den Wert. Die 21.782 Plätze der Probe werden nicht über die gesamte Waldfläche vervielfacht.
- Rund 775 MiB PNGs ergeben sich aus 14 gemeinsamen Werkstoffen einschließlich Boden, drei Borken und elf Blattsätzen für Pflanzen und Kronen. Dabei werden nur identische Werkstoffe wiederverwendet. Vier 4096er und 24 2048er Sätze entsprechen 40 Sätzen zu 2048. Mit BC1 für Farbe, BC5 für Normalen und BC7 für ACTR einschließlich aller Mips sind das rund **533 MiB** Texturdaten vor Streaming und Paketkompression. Das ist weder die residente Menge noch die Größe der Auslieferungsdatei. Wie viel davon in die Spielversion passt, muss ein separater Cook zeigen.

## Prüfung und erneute Ableitung

Blender 5.3.1 und Python mit NumPy und Pillow verwenden. Zuerst gemäß [Quelle](bruchstelle.md) die Revision 02 mit `all pack` erzeugen. Die folgenden Einzelbefehle erwarten den Repository-Stamm, ein vorhandenes Ausgabeverzeichnis und die Quelldatei neben dem Repository.

~~~sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach_ue/surfaces.py -- ../Bruchstelle/Bruchstelle.blend art-source/export/plants/breach_ue
~~~

~~~sh
python art-source/plants/breach_ue/maps.py ../Bruchstelle/assets art-source/export/plants/breach_ue
~~~

~~~sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach_ue/export.py -- ../Bruchstelle/Bruchstelle.blend art-source/export/plants/breach_ue
~~~

~~~sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach_ue/readback.py -- art-source/export/plants/breach_ue
~~~

~~~sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach_ue/compare.py -- ../Bruchstelle/Bruchstelle.blend art-source/export/plants/breach_ue ../Bruchstelle A
~~~

~~~sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/breach_ue/compare.py -- ../Bruchstelle/Bruchstelle.blend art-source/export/plants/breach_ue ../Bruchstelle B
~~~

~~~sh
python art-source/plants/breach_ue/report.py art-source/export/plants/breach_ue ../Bruchstelle
~~~

~~~sh
python art-source/plants/breach_ue/estimate.py art-source/export/plants/breach_ue
~~~
