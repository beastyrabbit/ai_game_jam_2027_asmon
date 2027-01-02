# Brut der Brutmutter in H8

## Brutling

[Probe neben der Brutmutter](brutling-02-probe.webp) · [Schlüpfen](brutling-02.webp) · [Quelle](../../art-source/enemies/Hatchling02.blend) · [Import](../../art-source/export/enemies/Hatchling02/Hatchling02.json) · [Prüfung](../../art-source/export/enemies/Hatchling02/checks.json)

Kurze helle Rückenplatten lassen den weichen Bernsteinkern frei. Die Mandibeln sind stumpfer als beim Läufer. Für den Tag `Enemy.Boss.BroodHatchling` die beiden Netze auf das vorhandene Skelett von Runner02 legen. Modellfaktor 0,39 als Vorschlag einmal am Netz setzen. Rund 107 × 102 × 49 cm. Spiellogik und Kollisionsgröße unverändert. Die dreizehn Läuferbewegungen bleiben geteilt. Die Schritte an die kleinere Figur anpassen.

`Hatch` einmal beim Erscheinen am Boden spielen. 32 Bilder bei 30 Hz. Geschlossene Lider, zwei Anläufe, Aufrichten und Absetzen der sechs Beine in Folge. Das Ende entspricht dem Anfang von Idle. Für die zwei Materialplätze Ivory mit feuchter Glanzschicht und Resin aus husk02 verwenden. Genaue Werte im Importbericht. Die neue Bewegung braucht keine Eierschale am Skelett. Der Boss entfernt das Ei und setzt je nach Teilnehmerzahl ein oder zwei Tiere in 90 cm Abstand vom Zentrum.

4.370 und 1.348 Dreiecke pro Tier ergeben für zehn gleichzeitig 43.700 und 13.480 Dreiecke und je 20 Materialabschnitte. Aktuell begrenzt das Spiel die Zahl auf acht. Keine Messung der Bildrate. 719.268 Byte zusätzliche FBX. Mit den vier zuvor gelieferten Figuren ergeben sich 25.310.773 Byte für FBX und PNG. Das überschreitet die ursprüngliche Vorgabe für vier Figuren um 310.773 Byte.

1.732 Messungen nach FBX-Import mit halben Bildschritten, alle vierzehn Bewegungen auf beiden Stufen. Keine Schnitte zwischen den sechs Beingruppen, dem Kopf und den beiden Platten. Beim Schlüpfen nach Skalierung 1,69 bis 3,09 mm über Boden. Übergang von Hatch auf Idle mit weniger als 0,1 mm Abweichung vor Skalierung. Rumpfanschlüsse, Innenflächen, Kontakt mit der Umgebung und freie Übergänge im Spiel sind nicht erfasst.

Für die Probe beim ersten Aufruf hinten `probe` ergänzen.

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/hatch02.py -- /tmp/mire/Hatchling02
```

```sh
nice -n 16 blender -b --factory-startup -t 5 --python-exit-code 1 -P art-source/enemies/verify_swarm02.py -- /tmp/mire/Hatchling02
```
