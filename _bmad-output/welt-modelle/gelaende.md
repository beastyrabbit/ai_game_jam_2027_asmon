# Kerngebiet von The Lenience

[Höhenabfrage](../../art-source/world/terrain.py) und [sieben Karten](../../art-source/export/world/terrain/) zusammen übernehmen. Die PNG-Dateien über Git LFS laden. Die Abfrage läuft mit reinem Python auch in Blender. Eingabe in Metern nach Osten und Norden. Die Grenzen sind −220 bis +220 und −520 bis +320, jeweils einschließlich. Außerhalb meldet die Abfrage einen Fehler.

```python
import terrain

east, north = row["cm"][0] / 100, -row["cm"][1] / 100
z, weights = terrain.sample(east, north)
row["cm"][2] = round(z * 100, 3)
```

`terrain.height(east, north)` liefert nur die Höhe. Die Gewichte `mud`, `moss`, `litter`, `path`, `bank` stehen für Schlamm, Moos, Laub, Weg und Ufer. Zusammen ergeben sie 1. Die Höhe folgt der Dreiecksfläche unter dem Fuß, auch unter Wasser. Auf den reservierten Grundflächen von Hof, Torvorbauten, Deck und Zufahrt gilt das Bezugsniveau. Dort weiterhin die vorhandenen Böden, Treppen, Öffnungen und Kollisionen nutzen.

Die [Höhenkarte](../../art-source/export/world/terrain/H_Terrain_height.png) hat 221 × 421 Messpunkte im Abstand von 2 m. Erste Zeile im Norden, erste Spalte im Westen. Millimeter = vorzeichenloser 16-Bit-Wert − 24.000. Die fünf Masken sind linear mit 8 Bit abgelegt. Das Skript liest die unveränderten PNGs mit Zeilenfilter 0. Der [Erzeuger](../../art-source/world/ground_map.py) erwartet als einziges Argument den Pfad zu art-source/export/plants/kern-hain.json aus jam/pflanzen 026aeb8.

Die langen Wege enden für diesen Ausschnitt wie in der Waldprobe bei (−171, 253), (85, −460) und (152, −28). Am Nordtor beginnt die bereits gebaute durchgehende Rampe mit 8 m Anstieg auf 102 m. Bei Nord 136 liegt sie auf 3,765 m statt der im Plan angenommenen 3 m. Das Gelände übernimmt diese Höhe. Der Westabzweig bleibt Teil dieser Rampe bis zu ihrem Außenrand. Die Querfahrt des Aufzugs und die Uhr bleiben im vorhandenen Hof.

## Hohlwege und Dämme

[Auf Augenhöhe am zweiten Knick](pruefbilder/hoch-cut.webp) · [Derselbe Dachblick vor dem Umbau](pruefbilder/hoch-earlier.webp)

Die 18 Geländerücken und Einschnitte folgen unregelmäßig versetzten Linien. Der Weg südlich vom Tor liegt bei (−24, −105,6) acht Meter unter der westlichen Kuppe. An der Biegung bei (−51,9, −256,7) steht die Westseite 7,8 m höher, die Ostseite fällt 4,1 m ab. Die Vergleichspunkte liegen jeweils 15 m quer zur Wegachse. Am See bleibt die Sichtachse von der Terrasse offen. Die Schichten am Horizont stehen im Modell SM_Horizon_Ridge. Beim Austausch auch dieses Modell aus horizon übernehmen.

Die 3.676 Dreiecke am Weg mit einem Schwerpunkt bis 1,5 m über den Wegrand hinaus stimmen in allen drei Geländestufen mit der Kollision überein. Das schließt die separat gebaute Zufahrt aus. Die sichtbaren Straßen und Bohlen, der neue Wald und seine Nebelbänder kommen aus jam/pflanzen. Die Aufnahmen zeigen den Untergrund vor ihrem Einbau.

## Blick vom Dach

[Zwei Sonnen](pruefbilder/hoch-gelaende-abend.webp) · [Nacht mit den drei Fernzielen](pruefbilder/hoch-gelaende-nacht.webp)

Beide Blender-Aufnahmen zeigen das Gelände aus den FBX-Dateien, die südlichen 380 Einträge von kern-hain.json mit neuen Fußhöhen, den toten Baum, die Dachbrüstung und die neuen, unterschiedlich hohen Bergrücken. Für die Standprobe bleiben Spares Rüstungen auf den Gesprächsmarken. Das Bodenmaterial stammt aus der gemeinsamen Sumpfprobe f44feaf2 mit der abgestimmten Überarbeitung von silt.py (Git-Objekt d8215457d692dd678db5f2ae35166791018f674d). Deren dichtes Unterholz gehört nur zum 40-m-Versuch und ist hier nicht verteilt. Die Aufnahmen zeigen das Gelände von der Terrasse, ohne die restlichen Gebäude des Postens. Dunst und Abendhimmel dienen der Bildprobe.

## Trockene Kuppen und Ufer

[soil.py](../../art-source/world/soil.py) erzeugt H_Terrain_cover.png aus den Höhen und den bisherigen Masken. Rot misst die Nässe an Ufern und in flachen Senken im Schlamm. Außerhalb der Ufer bleiben Kuppen und Gefälle ab 18 % trocken. Grün steuert bemoosten Stein an den Hängen, Blau die Grasfarbe. Die Grasflächen sind Teil des Materials. Die Geometrie bleibt gleich.

[cover.hlsl](../../art-source/export/world/terrain/cover.hlsl) als Custom Node hinter die Bodenmischung setzen. Soil ist die lineare Farbe von silt(True), Cover die neue Karte auf UV0. Stone kommt aus Stone_C, Moss aus dem Pflanzenpaket. Bank ist die Ufermaske. Grain und Blade sind Rauschwerte mit 340 und 39 cm Abstand. Rückgabe ist die Grundfarbe. Die drei zusätzlichen Ausgänge Roughness, Specular und Coat direkt verbinden. Die Rauheit steigt von 0,54 im Nassen auf 0,93 im Trockenen, die Deckschicht beträgt höchstens 0,18 am Ufer. Die Ausgänge ersetzen die Werte von silt. Als Fragmentfunktion mit glslangValidator geprüft. Die Bilder stammen aus der entsprechenden Blender-Mischung.

## Einbau neben dem Außenbau

- [31 Modelle und Positionen](../../art-source/export/world/terrain/szene.json) mit dem Weltimport laden. Im Eintrag world_assets den Ordner terrain bei kits und textureDirs aufnehmen. Einheiten, Achsen und Detailgruppen wie bei landing. Alle sieben PNGs tragen jetzt den Vorsatz H_Terrain_, damit der Lader sie linear liest. Für den Wechsel von der ersten Höhenabfrage auch terrain.py aktualisieren.
- [terrain_install.py](../../art-source/world/terrain_install.py) erzeugt mit dem ersten Argument ein neues Ausgabeverzeichnis. Als zweites Argument kann ein unveränderter Data-Ordner aus dem Spiel dienen. Ohne zweites Argument verwendet es die Quelldaten auf jam/welt. Die drei erzeugten Listen graybox.json, World/landing/szene.json und World/bastion/szene.json ersetzen gemeinsam die bisherigen Laufzeitkopien. Die Geländeinstanzen sind dann schon in landing enthalten. Die ursprünglichen Quelldateien bleiben unverändert.
- Dabei entfallen die beiden quer stehenden und zwei seitliche Geländer am Ost- und Südausgang. Das westliche Geländer der Zufahrt endet jetzt nördlich von A1 bei Nord 130. Die neue Weggabelung ersetzt dort 219 alte Teile einschließlich Graben und Bäumen. Sie ruht auf der bestehenden Rampenkollision. Die Schalter der Tore, die Zeiger und die Zuordnung der Leuchten bleiben erhalten.
- **Kollision vor dem Spieltest aktivieren.** Im Unreal-Editor nach dem Import die Funktion enable_collision aus terrain_install.py ausführen. Für die 28 festen Bodenstücke dient das Dreiecksnetz der ersten Stufe als Kollision, auch wenn eine einfachere Stufe sichtbar ist. Die Importprüfung zählt deshalb null zusätzliche konvexe Hüllen. useUCX aktiviert im vorhandenen Szenenlader die Modellkollision. Für die Weggabelung, das Wasser und die Fernberge bleibt sie aus. Die alten Böden des Außenbaus bleiben aktiv. Der freie Schacht im Hof bleibt frei.
- [Bodenmischung](../../art-source/export/world/terrain/masks.json) mit UV0, linearer Abtastung und begrenzten Rändern verwenden. Die Karte H_Terrain_height ist nur für die Höhenabfrage erforderlich. Die Texturen forest_floor und moss samt Mischfunktion silt(True) liegen im Pflanzenpaket. Der automatische Weltimport kennt als Grundfarbe nur den Ersatzwert in material.json. Die endgültige Mischung muss in Unreal noch verbunden werden.
- [Wasser](../../art-source/export/world/terrain/water.json) ist bereits als ein eigenes Modell platziert. Jeder Eintrag enthält die Wasserspiegelhöhe levelCm und eine oder mehrere geschlossene Uferlinien ringsCm in Unreal-X/Y-Zentimetern. Das letzte Segment führt zurück zum ersten Punkt. Der See und fünf flache Gewässer bedecken zusammen 8.125 m², rund 2,2 Prozent des Ausschnitts. Der Weg zum Baum bleibt trocken. Die kurze Brückenroute hat einen begehbaren Untergrund. Eine Holzbrücke gehört zum späteren Ausbau.

## Prüfung und Grenzen

[Messwerte](pruefung-gelaende.json) · [Einzelmodelle](messwerte-terrain.json) · [Gesamter Export](messwerte-einbau.json)

| Weg bei geöffneten Toren | Breite | Größte gemessene Steigung |
| --- | ---: | ---: |
| Deck ab der Luke bis zum Nordtor | 8 m | 7,84 % |
| Straße nach Westen | 8 m | 9,04 % |
| Abkürzung | 6 m | 10,64 % |
| Trockener Rücken und Rettungsweg | 5 m | 16,36 % |
| Ostweg | 6 m | 19,60 % |

[Prüfung](../../art-source/world/check_terrain.py) mit dem Ordner art-source/export/plants als Argument. Alle Wege im Abstand von rund 25 cm über die Breite und Länge gegen Gelände, Baumradien und einfache Raumkörper geprüft. Die 354 Baumkronen wurden mit den neuen Höhen gegen zehn Sichtachsen geprüft. Die beiden Dachachsen führen zur Spitze des toten Baums und zum See. Die übrigen acht führen von zwei Standpunkten auf dem Deck zur Ruine und Uhr. Zusätzlich treffen die Strahlen der Schlusskamera in Blender alle drei Fernziele. Die Probe erfasst keine beweglichen Hindernisse.

28 Kacheln zu 110 × 120 m mit drei Stufen. Die Außenlinien jeder Stufe sind identisch. 966 m gemeinsame Kante zum Außenbau und 2.560 m äußerer Rand. Alle übrigen Kanten sind paarweise geschlossen. Eine durchgehende Böschung erreicht im geprüften inneren Streifen mindestens 53,35° bei angenommener begehbarer Neigung bis 44°. Die Begrenzung besteht aus Gelände. Sprünge, Rückstoß, Wegsuche der Gegner, Kollision und Sicht mit allen Gebäuden sind noch im Spiel zu prüfen.

31 FBX mit zusammen 7.726.964 Bytes. Alle 31 Modelle wieder in Blender eingelesen. Für jede Kachel und Stufe sind die Punkte und Dreiecke mit dem Erzeuger verglichen. 176.204 / 89.538 / 65.582 Dreiecke einschließlich Wasser und Fernbergen. Mit allen Karten und Listen 8.346.070 Bytes vor dem Packen. Das gesamte Verzeichnis export/world liegt damit bei 125.667.657 Bytes. Das ist die Summe der Quellexporte einschließlich der grauen Räume. Die Größe des Spielpakets und die Bildrate sind offen.

Der Test mit import_models.py aus jam/bau 37a26524 und einer auf terrain und horizon beschränkten Kopie des Weltauftrags meldet ohne Unreal null Abweichungen. Die Zusammenstellung der drei Laufzeitlisten ist sowohl mit den Dateien dieses Stands als auch mit den Daten von jam/spiel 87240ba6 geprüft. Die Dateien in game wurden nicht geändert.

## Nachbau

Nach ground_map.py zuerst soil.py mit Python ausführen, dann die Geometrie mit [build_terrain.py](../../art-source/world/build_terrain.py) über den gemeinsamen Start erzeugen. Das Argument materials aktualisiert nur die Materialangaben. Das zusätzliche Argument check prüft nur die vorhandenen FBX. Für die Bilder ist PLANT_ART der absolute art-source-Ordner aus jam/pflanzen f44feaf2 mit der oben genannten silt.py, SPARE der Ordner mit Spare und seinen drei Texturen und OUT ein vorhandenes Bildverzeichnis.

```sh
art-source/world/reference/run.sh ../build_terrain
```

```sh
art-source/world/reference/run.sh roof "$PLANT_ART" "$SPARE" "$OUT" 1440 24 terrain evening
```

```sh
art-source/world/reference/run.sh roof "$PLANT_ART" "$SPARE" "$OUT" 1440 18 terrain wide
```


```sh
art-source/world/reference/run.sh roof "$PLANT_ART" "$SPARE" "$OUT" 1440 18 terrain cut
```

Für neue Bodenproben mit dem Pflanzenstand f7165081 setzt woodland.py den Texturordner auf art-source/export/plants/hain. T_Wegstein.png wird dort gemeinsam mit der aktuellen silt.py genutzt. Die Welt mischt ihre Deckschicht vor beiden Ausgängen für trockenen und feuchten Boden ein. Der Nachbau der älteren Aufnahmen oben behält den damaligen Stand.
