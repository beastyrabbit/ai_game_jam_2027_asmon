# Letzter Blick von Post Relief

[Schulterblick](pruefbilder/hoch-dach-gespraech.webp) · [Schlussbild mit allen drei Zielen](pruefbilder/hoch-dach-nacht.webp) · [Kamera, Positionen, Schalter und Licht](../../art-source/export/world/horizon/ende.json) · [Materialien](../../art-source/export/world/horizon/material.json) · [Sternenhimmel](../../art-source/export/world/horizon/Night_C.png)

## Im Spiel

Die Szene benutzt das vorhandene Dach auf +24 m. Die vier Schutzkorbleuchten in `landing/szene.json` bleiben an. Weder Brüstung noch Leuchten ein zweites Mal laden. Das graue Geländer bleibt als unsichtbare Kollision bestehen. Die Außenkamera braucht freie Sicht bis mindestens 8,5 km. Die vier neuen FBX haben jeweils eine feste Fernstufe. Die vierte Instanz `SM_Horizon_Ridge` bildet den ruhenden Horizont aus drei Geländerücken und bleibt während der Szene sichtbar. Ohne Kollision, automatische Hülle, Navigation und Schatten importieren. Die Weltkoordinaten in der Liste sind bereits Unreal-Zentimeter.

Die drei Modelle und ihre fünf Lichtquellen beginnen unsichtbar. Jede Gruppe reagiert auf ihren eigenen Schalter. Nach H9-11, „Four hundred and eleven.“, vor H9-12 die drei Schalter in `order` auslösen. Bereits gezeigte Ziele eingeschaltet lassen. Für die spätere Rückkehr aufs Dach den erreichten Zustand wiederherstellen.

| Reihenfolge | Schalter | Richtung, Entfernung ab Brüstung | Bild |
| --- | --- | --- | --- |
| [1](pruefbilder/hoch-dach-stadt.webp) | `h9_forbearance` | 200,3°, 3,18 km | Ein Fenster im 310 m hohen, gebogenen Turm. Ein einzelnes Stadtlicht |
| [2](pruefbilder/hoch-dach-mine.webp) | `h9_deep_kindness` | 220,6°, 7,15 km | Glut hinter den Grubenrändern, dunkle Förderbrücken und Schornsteine |
| [3](pruefbilder/hoch-dach-ringe.webp) | `h9_safe_arrival` | 145,7°, 4,70 km | Drei offene, in Höhe und Tiefe gestaffelte Anflugringe |

Die Punktlichter verwenden W3. Die drei Ringmaterialien `M_H9_Ring1` bis `M_H9_Ring3` vor dem Einblenden auf Emission 0 stellen. Im Abstand von je 0,38 s den zugehörigen Materialwert und das gleich nummerierte Licht `Anflugring1` bis `Anflugring3` hochfahren. Der Schalter bleibt für alle drei gemeinsam. Bei reduzierter Bewegung direkt auf den letzten Blick wechseln. Aus der Ferne geben die selbstleuchtenden Flächen die Form wieder. Der Lichtschein in der Umgebung stammt aus den zugeordneten Lichtern. Einen aggressiven Entfernungsfilter für diese drei Modelle vermeiden.

## Kamerafahrt und Aufstellung

`cast` gibt die Fußpunkte von Spare, Garrity, Ovid, Wick, Tully und Hobday an. Bei einer Figur mit Ursprung in der Kapselmitte die halbe Kapselhöhe addieren. `yaw` gilt für das Gespräch, `endYaw` für den Blick nach Süden. Bei H9-07 über Spares Schulter beginnen. Zum Ende von H9-11 auf dem freien Mittelgang über die drei Punkte in `cameraPathCm` fahren. Beim Richtungswechsel weich ein- und auslaufen. Die Kamera an der Brüstung stehen lassen und zu den drei Blickpunkten schwenken.

Die Einträge in `camera` geben Auge, Blickpunkt und waagerechten Öffnungswinkel in Grad für 16:9 an. Die Blickrichtung aus `aimCm - eyeCm` bilden. Der Blick `rail` zeigt den Sumpf und den toten Baum, `wide` alle Ziele zusammen. Die Einzelansichten halten die Orte auch bei 720p erkennbar. Für das Gespräch die tatsächliche Ausrüstung und die im Spiel gesetzten Figuren beibehalten.

## Himmel und Nachtlicht

[Night_C.png](../../art-source/export/world/horizon/Night_C.png) ist ein selbst erzeugtes, umlaufendes Farbband mit 2.048 × 512 Pixeln. Norden liegt an der Naht, Süden in der Mitte. Beide Sonnen sind untergegangen. Gold und Rosa bleiben am südöstlichen Horizont. Die Sterne und das Staubband entstehen aus einem festen Zufallswert. Das Staubband lenkt die Verteilung vieler schwacher Sterne und weniger heller Spitzen.

Als sRGB-Farbtextur mit waagerechter Wiederholung und senkrechter Begrenzung auf die vorhandene Himmelskuppel legen. Unbeleuchtetes Material, `Is Sky`, keine Kollision und keine Schatten. In Unreal aus der normierten Richtung `D` **vom Auge zum Himmel** die UV-Werte in Radiant berechnen.

```text
U = frac(atan2(D.x, -D.y) / (2 * PI) + 1)
V = saturate((78 - asin(clamp(D.z, -1, 1)) * 180 / PI) / 90)
```

Zwischen Tag und Nacht über einen gemeinsamen Mischwert wechseln. Die Tageslichter zusammen mit den Sonnenscheiben zurücknehmen, den kühlblauen Anteil des Himmelslichts für Gesichter und Rüstung erhalten. Die vier warmen Leuchten an der Brüstung bleiben unverändert. Keine automatische Belichtung. Die Fernfarben im Spiel bei festem Blick mit und ohne Höhennebel prüfen.

## Nachbau und Prüfung

Aus dem Projektstamm den Himmel und dann die Fernmodelle erzeugen.

```sh
OPENBLAS_NUM_THREADS=1 nice -n 19 python3 art-source/world/night_sky.py art-source/export/world/horizon
```

```sh
art-source/world/reference/run.sh ../horizon
```

Für die Blender-Probe bezeichnet `PLANT_ART` den Ordner `art-source` der Pflanzen. `SPARE` enthält eine Arbeitskopie von `spare.blend` und die drei T_Spare-Karten. `OUT` ist der Ausgabeordner. Die Bilder verwenden die 32 vorhandenen Brüstungsteile, vier Korbleuchten, die 380 Pflanzeneinträge aus `wald_sued` und das Wahrzeichen an seinem Standort. Die sechs Kopien des vorhandenen Spare-Modells zeigen die Standplätze. Sie werden ebenso wie die Hilfsflächen für Boden und Wasser sowie der tiefe Nebel nur in der Probe verwendet. Das sind Blender-Aufnahmen. Im Spiel fehlen noch die Prüfung der individuellen Gesichter, der Waffen und der endgültigen Landschaft sowie die Umschaltung.

```sh
art-source/world/reference/run.sh roof "$PLANT_ART" "$SPARE" "$OUT" 1920 16 shoulder wide
```

```sh
art-source/world/reference/run.sh roof "$PLANT_ART" "$SPARE" "$OUT" 1280 10 Forbearance DeepKindness SafeArrival
```

```sh
art-source/world/reference/run.sh compare "$OUT" _bmad-output/welt-modelle/pruefbilder dach
```

Die Standprobe prüft die Fußpunkte gegen die 12 × 6 m große Dachfläche. Die Kamera fährt zwischen den Figuren an 202 Prüfpunkten vorbei. Zusätzliche Sichtstrahlen prüfen den Weg, die Köpfe von Garrity und Tully beim Gespräch sowie das Stadtfenster, die Glut und jeden der drei Ringe vom Ende der Fahrt aus. Für den Umriss der Figuren gilt die Ausgangshaltung der Rüstung. Eine ausladende Waffe kann in einer anderen Haltung weiter ins Bild ragen.

## Größe

[Messwerte](messwerte-horizon.json) für vier Modelle ohne Kollision. Die drei Ziele belegen 155.812 Bytes und 5.324 Dreiecke. Die Hügel brauchen weitere 82.060 Bytes und 1.920 Dreiecke. Zusammen mit Himmel und beiden Listen kommen 648.820 Bytes zum Weltexport hinzu. Die Bilder dienen der Abnahme und gehören nicht ins Spielpaket. Die obere Schätzung der gesamten Welt ohne Pflanzen überschreitet das Ziel von 130 MB um 1,9 MB. Die Paketmessung steht noch aus.
