# Läufer 03 für den Unreal-Test

[Importordner](../../art-source/export/enemies/RunnerUE03/) · [Netze und Bewegungen](../../art-source/export/enemies/RunnerUE03/RunnerUE03.json) · [Materialplätze](../../art-source/export/enemies/RunnerUE03/materials.json) · [Vier Stufen](laeufer-ue-stufen.webp) · [Sichtbare Wechsel](laeufer-ue-wechsel.webp)

**39,68 MB** für vier FBX und 17 PNG. Mit allen Prüfberichten und Importdaten sind es 39.708.746 Byte. Die 37,36 MB aus dem [Mustervergleich](laeufer-03.md) beziehen sich allein auf die Nahstufe mit denselben Texturen. Das Aussehen des Musters bleibt zur Beurteilung beim User. Der Test betrifft die Grundform. Die Formziele und Bruchstücke der Lieferung 02 bleiben dort.

## Einbau

1. [SK_RunnerUE03.fbx](../../art-source/export/enemies/RunnerUE03/SK_RunnerUE03.fbx) als Skeletal Mesh mit dem vorhandenen Läuferskelett importieren. 51 Knochen, Zentimeter, X nach vorne, Z nach oben, Ursprung am Boden. Die Dateinamen mit LOD1 bis LOD3 als weitere Stufen dieses Netzes zuweisen. Das Grundnetz entspricht bytegenau dem aus Runner03. Nur einen Satz importieren.
2. Die [13 vorhandenen Bewegungen](../../art-source/export/enemies/Runner02/AS_Runner02.fbx) einmal für das gemeinsame Skelett verwenden. Im Testordner liegt keine Kopie. Keines der vier Netze enthält Animationen.
3. Die 13 Plätze anhand von `slots` in materials.json belegen. Die Reihenfolge bleibt auf allen Stufen gleich. `used_slots` nennt die jeweils belegten Indizes. FBX enthält die Materialnamen. Bilder aus dem Testordner zuweisen, besonders bei gleichnamigen Karten der 4096er-Vorlage.
4. UV0 heißt Stock. Color als sRGB, alle übrigen Bilder linear. Normal und Detail haben positives Y. Für die DirectX-Konvention je einmal Grün umkehren. ARCT mit Alpha importieren. Die Kanäle sind Abschattung, Rauheit, Krümmung und Dicke bis 16 cm. Alle Flächen haben Metallwert null.
5. Hautstreuung und Durchlicht beim Bernstein folgen den in der JSON hinterlegten Faktoren. Den genannten Kanal mit `multiply` multiplizieren, `add` addieren und auf 0 bis 1 begrenzen. Lichtstreuung in Zentimetern. Eigenleuchten nimmt die Grundfarbe und die angegebene Stärke. Die Chitin-Detailnormale nutzt UV0 × 16. Beim Whiteout-Verfahren beide Normalen dekodieren, XY addieren, Z multiplizieren und normieren. Die sieben Reliefbilder sind lineare Höhenwerte. Haut, Bernstein und Moos im Spiel mit der Blender-Ansicht vergleichen.

## Wechsel und Prüfung

| Stufe | Dreiecke | FBX in Byte | Belegte Plätze | Testabstand für den Wechsel |
| --- | ---: | ---: | ---: | ---: |
| Nah | 98.346 | 2.830.556 | 13 | bis 6 m |
| LOD1 | 45.940 | 1.448.460 | 13 | 6 m |
| LOD2 | 15.290 | 599.180 | 10 | 14 m |
| LOD3 | 4.220 | 274.364 | 8 | 30 m |

Die Abstände sind Vorschläge für den Test. Für alle vier [Ansichten](laeufer-ue-stufen.webp) stehen Kamera und Tier am selben Ort, bei 6 m Abstand und zwei Sonnen. Die stärkste Vereinfachung ist an Füßen, Augen und Kanten der Fernstufe sichtbar. Ab LOD2 entfallen unter anderem Moos und Einschlüsse. Ab LOD3 fehlen auch die einzelnen Zähne, Hornhaut und Zehenplatten. Die unteren Platten am Rücken bleiben erhalten.

Die [Umrissprüfung](../../art-source/export/enemies/RunnerUE03/transitions.json) vergleicht die zurückgelesenen Dreiecke paarweise aus drei Blickrichtungen in Idle, ChargeRun und Death. Die [Bildtafel](laeufer-ue-wechsel.webp) zeigt die schräge Ansicht in Ruhe. Referenz sind 1920 × 1080 Pixel bei 80 Grad horizontal. Die Messung erfolgt in doppelter Rasterauflösung und zählt auch die Innenkonturen zwischen Körperteilen. Sie prüft die Geometrie ohne Materialeffekte.

| Wechsel | Größte abweichende Fläche relativ zur Vereinigung | Höchster Abstand für 95 % der Kantenpixel | Größter Abstand eines abweichenden Pixels zur anderen Fläche |
| --- | ---: | ---: | ---: |
| Nah zu LOD1 | 1,51 % | 1,6 px | 5,3 px |
| LOD1 zu LOD2 | 3,21 % | 1,1 px | 2,5 px |
| LOD2 zu LOD3 | 6,90 % | 1,1 px | 2,0 px |

Die Werte sind jeweils das Maximum der neun Ansichten pro Wechsel. Bei verschwindenden Lücken kann der nächste Rand viel weiter entfernt liegen als die nächste bedeckte Fläche. Das größte einzelne Randmaß liegt bei 58,02 Pixeln im Sturz von vorn. Ein sichtbarer Wechsel bei Bewegung bleibt möglich.

Nach dem FBX-Import stimmen die UV-Ecken mit den Ausgangsnetzen überein. Kein flaches UV-Dreieck, höchstens vier Knochengewichte pro Punkt, alle 51 Bindepositionen stimmen mit dem bisherigen Skelett überein. [Boden und Hauptgruppen](../../art-source/export/enemies/RunnerUE03/checks.json) wurden pro Stufe an 801 Zeitpunkten geprüft. Keine Unterschreitung der Bodenebene und keine Schnitte zwischen den neun geprüften Gruppen. Im Stand liegt der niedrigste Punkt rund 4,4 bis 4,7 mm über der Ebene, beim Ansturm kurz bis 3,18 cm. Zusätzlich 16 Paare an Kopf und Rücken auf [Nah](../../art-source/export/enemies/RunnerUE03/face-check-LOD0.json), [LOD1](../../art-source/export/enemies/RunnerUE03/face-check-LOD1.json) und [LOD2](../../art-source/export/enemies/RunnerUE03/face-check-LOD2.json), die vier verbleibenden Paare auf [LOD3](../../art-source/export/enemies/RunnerUE03/face-check-LOD3.json), jeweils ohne Treffer. Verdeckte Ansätze, freie Übergänge zwischen Clips und Momente zwischen den Messungen sind offen. Unreal-Import, Schaltschwellen, transparente Schichten, Laufzeit und Paketgröße sind im Spiel zu prüfen.

## Hochrechnung für den Spielkern

**Rund 345 MB Rohdaten** mit geteilten Karten, davon etwa 71 MB Netze und Bewegungen sowie 274 MB PNG. Die [Rechnung in Byte](kernkosten-03.json) verwendet die Dateigrößen dieses Tests und die bisherigen Bewegungen und Bruchstücke. Alle MB sind dezimal. Die Werte sagen noch nichts über die endgültige ZIP-Größe aus.

| Gruppe | FBX und Formziele in MB | Zusätzliche PNG in MB | Summe in MB |
| --- | ---: | ---: | ---: |
| Läufer mit Varianten und altem Läufer | 10,08 | 34,52 | 44,60 |
| Spucker und Ätzspucker | 7,90 | 28,10 | 36,00 |
| Hirte | 7,76 | 34,52 | 42,28 |
| Schütze | 7,65 | 18,77 | 26,42 |
| Brutling und Eierhaufen | 1,85 | 12,28 | 14,13 |
| The Porter | 13,03 | 72,71 | 85,74 |
| Brutmutter | 23,07 | 72,71 | 95,78 |

- Für die vier erwachsenen Grundfiguren rechne ich je mit dem Netzumfang des Testläufers. Bewegungen und Fragmente sind mit den Größen aus 02 angesetzt. Die drei zusätzlichen Läuferformen und der Ätzspucker erhalten je eine Reserve von zwölf Byte Positionsänderung je Punkt auf vier Stufen. Das sind rund 4,16 MB zusammen. Für Brutling und Eizustände bleiben die bisherigen FBX angesetzt. Sie erhalten zusammen einen eigenen 2048er-Satz für die Brut.
- Läufer und Spucker teilen sich bei passender Abwicklung die Grundfarbe der gemeinsamen Haut und des Bernsteins sowie die feinen Strukturen von Haut, Horn und Chitin. Der Säuresack erhält eine eigene Farbkarte mit 1024 Pixeln. Normalen, Abschattung, Krümmung und Dicke hängen von der jeweiligen Form ab. Der Spucker behält dafür eigene Karten und einen ganzen Panzeratlas.
- Hirte und Schütze teilen sich den identischen Grundkörper. Für unterschiedliche Rüstung, Gerät und Waffen ist je ein eigener 2048er-Satz eingeplant. Ein zweiter Satz feiner Materialstrukturen ist für das Krötenvolk vorgesehen.
- Die Bossnetze und Bewegungen stammen für die Rechnung aus den Dateigrößen von `porter02-full` und `mater` auf Stand ce823c74. Je Boss ein eigener 4096er-Satz für die großen Schalen und ein 2048er-Satz für den Körper. Die feinen Käferstrukturen werden gemeinsam genutzt. Für die abweichenden Bossformen sind keine identischen gebackenen Normalen angenommen.
- **Größere Alternative mit rund 470 MB** bei zwei 4096er-Sätzen pro Boss, separaten Körperkarten für Schütze und Spucker sowie vier zusätzlichen Sätzen feiner Strukturen. Die tatsächliche Größe hängt unter anderem von den neuen Abwicklungen, Formzielen und der Kompression ab.

## Wiederherstellung

Ab dem Arbeitsordner des [Musters](laeufer-03.md) mit selbst erzeugtem Zwischenstand und den drei verkleinerten Karten läuft der Export mit dem Zusatz `unreal`. Die frühere 4096er-Fassung bleibt erhalten.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/runner03.py -- /tmp/mire/RunnerStudy unreal
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify_swarm02.py -- art-source/export/enemies/RunnerUE03
```

Die Zusatzprüfung für LOD0, LOD1, LOD2 und LOD3 jeweils mit dem passenden Stufennamen ausführen.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/face03.py -- LOD0
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/lod_view03.py -- /tmp/mire/RunnerStudy
```

```sh
nice -n 16 env OPENBLAS_NUM_THREADS=1 python art-source/enemies/lod_proof03.py /tmp/mire/RunnerStudy
```

Die Hochrechnung benötigt den lokalen Git-Stand ce823c74 mit den Größen der Bossdateien in Git LFS.

```sh
nice -n 16 env OPENBLAS_NUM_THREADS=1 python art-source/enemies/budget03.py
```
