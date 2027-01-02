# Brut der Brutmutter in H8

## Brutling

[Probe neben der Brutmutter](brutling-02-probe.webp) · [Schlüpfen](brutling-02.webp) · [Quelle](../../art-source/enemies/Hatchling02.blend) · [Import](../../art-source/export/enemies/Hatchling02/Hatchling02.json) · [Prüfung](../../art-source/export/enemies/Hatchling02/checks.json)

Links steht der Läufer, in der Mitte der Brutling, rechts die Brutmutter. Alle drei sind unter demselben Licht für den Vergleich auf ähnliche Bildgröße gebracht. Der Brutling hat einen keilförmigen Kopf, halb bedeckte milchige Augen und durchgehende Haut über den Gelenken. Am dünnen Rückenpanzer hängen in der Nähe Fäden. Unter dem bernsteinfarbenen Hinterleib zeichnet sich ein dunkler Körper ab. Milk nutzt Wear.a für die Rauheit und beide Materialien verwenden Resin. Für den Tag `Enemy.Boss.BroodHatchling` die beiden Netze auf das vorhandene Skelett von Runner02 legen. Modellfaktor 0,39 als Vorschlag einmal am Netz setzen. Rund 97 × 95 × 44 cm. Spiellogik und Kollisionsgröße unverändert. Die dreizehn Läuferbewegungen bleiben geteilt. Die Schritte an die kleinere Figur anpassen.

`Hatch` einmal beim Erscheinen am Boden spielen. 32 Bilder bei 30 Hz. Geschlossene Lider, zwei Anläufe, Aufrichten und Absetzen der sechs Beine in Folge. Das Ende entspricht dem Anfang von Idle. Für die zwei Materialplätze ausschließlich Resin aus husk02 verwenden. Genaue Werte im Importbericht. Die neue Bewegung braucht keine Eierschale am Skelett. Der Boss entfernt das Ei und setzt je nach Teilnehmerzahl ein oder zwei Tiere in 90 cm Abstand vom Zentrum.

4.339 und 1.323 Dreiecke pro Tier ergeben für zehn gleichzeitig 43.390 und 13.230 Dreiecke und je 20 Materialabschnitte. Aktuell begrenzt das Spiel die Zahl auf acht. Keine Messung der Bildrate. 665.908 Byte zusätzliche FBX. Mit den vier zuvor gelieferten Figuren ergeben sich 25.124.549 Byte für FBX und PNG. Das überschreitet die ursprüngliche Vorgabe für vier Figuren um 124.549 Byte.

1.732 Messungen nach FBX-Import mit halben Bildschritten, alle vierzehn Bewegungen auf beiden Stufen. Keine Schnitte zwischen den sechs Beingruppen, dem Kopf und den beiden Platten. Beim Schlüpfen nach Skalierung 1,41 bis 2,65 mm über Boden. Durch die kürzeren Zehen kann die Figur beim Sterben bis zu 2,62 cm über dem Boden stehen. Für Run, ChargeRun und Death enthält der Prüfbericht pro Stufe die visuelle Korrektur mesh_z_cm_60hz in cm bei Faktor 0,39. Auf das Netz anwenden, ohne den Ursprung der Spielfigur zu verschieben. Übergang von Hatch auf Idle mit weniger als 0,1 mm Abweichung vor Skalierung. Rumpfanschlüsse, Innenflächen, Kontakt mit der Umgebung und freie Übergänge im Spiel sind nicht erfasst.

Für die Probe beim ersten Aufruf hinten `probe` ergänzen.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/hatch02.py -- /tmp/mire/Hatchling02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify_swarm02.py -- /tmp/mire/Hatchling02
```

## Eierhaufen

[Höhle und Probe](eier-02-probe.webp) · [Vier Zustände](eier-02.webp) · [Quelle](../../art-source/enemies/BroodEgg02.blend) · [Import und Puls](../../art-source/export/enemies/BroodEgg02/BroodEgg02.json)

Für `brood_egg` ein statisches Netz mit Ursprung am Boden und dem vorhandenen Faktor 1,5 verwenden. Die Höhe beträgt dann 124,5 cm in Ruhe. Vier kleinere Eier hängen mit Harzfäden am großen Ei. Die vier äußeren Eier sind durch Wurzelfasern mit dem Boden verbunden. Die Haut bleibt undurchsichtig. Ein dunkler, eingerollter Körper und ein heller Dotter sind in die Scheitelfarben eingerechnet. Alle vier Materialien verwenden Resin aus husk02. Die Werte für Silk, Lining, Membrane und Germ stehen im Importbericht. Die helle gelbgrüne Kappe markiert die Schwachstelle. Vorschlag für die Trefferzone vor Skalierung bei (0, 0, 73) mit Radius 13 cm. Das Spiel hat hier bisher keine gesonderte Trefferzone.

- Whole ist ganz und hat 8.408 / 2.144 Dreiecke. Für die letzten 1,6 Sekunden vor Ablauf zwei Pulse auf demselben Netz abspielen. Die 25 Zeilen in `pulse` sind Bildnummer, Faktor XY, Faktor Z und Leuchtstärke von Germ. 30 Hz, Bild 24 entspricht Bild 0. Auch den Trefferpunkt mitskalieren. Der Puls ist in Blender animiert und als Wertefolge für das Spiel abgelegt.
- Open hat 8.096 / 2.128 Dreiecke. Als kurzlebige, kollisionsfreie Schalen nach dem Schlüpfen anzeigen. Die aktuelle Bosslogik entfernt das Ei unmittelbar. Beim Einbau Überschneidungen mit den in 90 cm Abstand erscheinenden Brutlingen vermeiden, beispielsweise die leeren Schalen beim Erscheinen der Tiere ausblenden.
- Broken hat 3.840 / 1.216 Dreiecke. Nur nach Zerstörung durch den Spieler zeigen. Die eingedrückten Reste tragen weder Leuchtkappe noch Fäden.

Insgesamt 1.179.544 Byte FBX, zwei Stufen pro Zustand und kein weiteres Skelett. Alle sechs Dateien wurden erneut importiert. Dreiecke ohne gemeinsamen Eckpunkt zeigten keine Schnitte. Der tiefste Punkt liegt jeweils auf dem Boden. Der Puls skaliert das gesamte Netz mit positiven Werten um den Bodenpunkt. Geprüft sind die lokalen Modelle, nicht das Zusammenspiel mit den Figuren in Unreal.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/egg02.py -- /tmp/mire/BroodEgg02
```
