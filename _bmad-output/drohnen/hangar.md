# Hangar · dritte Auswahl

[Watchbill und Sextant](wache-und-sonde.webp) · [Skim und Towline](fluegel-und-fracht.webp) · [Sechs Waffen an einer Lafette](lafette.webp) · [Baupläne und Verkehr](../spieldetails/drohnen.md)

Der User möchte mehr Zukunftstechnik und die eigenen Waffen unter dem Rumpf. Diese vier Modellstudien vom 2. Januar 2027 erproben die Richtung. Die Nummern entsprechen der [ersten Auswahl](auswahl.md). Die Bilder zeigen jede Ansicht einzeln vergrößert. Maße gelten einschließlich der sichtbaren Anbauten in Flugstellung.

| Nr. | Plan und Ausrüstung | Länge × Breite × Höhe in cm | Dreiecke | Erkennbar an |
|---|---|---:|---:|---|
| 06 | D12 Watchbill mit Patience | 151,6 × 178,1 × 101,5 | 36.860 | Zwei gestaffelte Reihen aus je vier eckigen Panzerringen, Schlitzvisier, Bauchlafette |
| 06 | D12 Watchbill mit Meridian | 148,4 × 178,1 × 97,1 | 30.636 | Gleicher Rumpf, offene Energiespulen unter dem Bug |
| 04 | D07 Sextant | 120,3 × 133,1 × 77,8 | 25.204 | Sechs runde Gitter, schwarze Messkuppel, zwei gekreuzte Messingbögen und Gebetsstreifen |
| 10 | D10 Skim | 240,0 × 318,0 × 68,0 | 8.436 | Tiefe Sensorhaube, Pfeilflügel, schräges Doppelleitwerk und zwei Schubdüsen |
| 09 | D15 Towline mit Erzbehälter | 325,6 × 357,1 × 264,7 | 29.188 | Sechs quadratisch versteifte Hubringe, hohe Windenbrücke, vier Tragseile und auswechselbare Fracht |

Die Rumpfschalen teilen sich dunklen Stahl, abgenutzte Knochenfarbe und kleine rostrote Lackstreifen. Die Bergbauwerkstatt markiert Winde, Hubringe und Erzbehälter mit Ocker. Die Kirche trägt Messing am Instrument. Die Garnison setzt auf versenkte Optik und Nummern. Die Lichter sind bernsteinfarben oder eisblau. Weiß bleibt Ovid vorbehalten. Offene Propeller sind für Bodkins Basteleien vorgesehen.

## Waffe am Steckplatz

Der Bauplan legt wie bisher zwei bis vier Tauschplätze fest. Bei einer bewaffneten Drohne sitzt die Lafette an `belly`. Die Gelenkgruppe `swivel` trägt den Schuh `shoe`. Daran sitzt jeweils eine bearbeitete Kopie des eigenen Waffenentwurfs. Die Schale, die markanten Läufe und die Seitenzeichen bleiben erkennbar. Schaft und Griff entfallen. Die beiden segmentierten Leitungen stellen die Versorgung aus dem Rumpf dar. Die Originaldatei bleibt unverändert. Bei einem neuen Entwurf wird die Passform am Schuh neu geprüft.

Die Nummern dieser Tafel stammen aus dem Waffenentwurf. Die alten W01 bis W10 aus dem [Baukasten](baukasten.md) waren Platzhalter. Die sechs Beispiele zeigen die Form am gleichen Anschluss. Weder die Waffenwahl noch zusätzliche Spielwirkungen sind entschieden. Rezept 23 bleibt bestehen. Eine Drohne im Verkehr hält ihre Waffe verriegelt.

| Waffenstudie | Gesamtzahl der Dreiecke mit Watchbill |
|---|---:|
| 05 Patience | 36.860 |
| 09 Meridian | 30.636 |
| 01 Linie | 27.064 |
| 10 Brennofen | 30.756 |
| 04 Schleuse | 29.500 |
| 03 Fernwacht | 28.052 |

## Stand der Prüfung

- Die Geometrie liegt in Zentimetern vor, +X zeigt nach vorn, +Z nach oben. Jede Nabe hat einen eigenen Drehpunkt. In den vier Hauptansichten liefen 20 Rotoren durch je 72 Stellungen in 5°-Schritten. Bei diesen 1.440 Stichproben schnitt kein Rotor den festen Aufbau. Eine zusätzliche Kontaktprüfung sucht vom Rumpf aus nach losen festen Details mit einer Toleranz von 0,035 cm. Sie lässt die Drehnaben und separat geladenen Waffen aus.
- Alle sechs montierten Waffenstudien bleiben in der gezeigten Stellung mit dem Rumpf unter 40.000 Dreiecken. Zwischen der Oberkante der geladenen Waffengeometrie und der Unterkante der Rotoren liegen vertikal mindestens 31,25 cm. Für eine Animation fehlen die Prüfung des Schwenkbereichs und die Verformung der Leitungen. Feste Schalen greifen im Entwurf ineinander.
- Die Tafeln gehören zur Auswahl. Die übrigen Formen und acht bis zehn Varianten je Teilegruppe folgen nach der Stilentscheidung. Für den Spieleinsatz fehlen noch Gewicht und Schwerpunkt, bewegliche Lasten, Detailstufen, Fernformen, FBX-Rückimport und die Erkennbarkeit vor Himmel und Wald im Spiel. Das Sparziel von 25 MB und der vorläufige Rahmen von 40 MB für die Familie sind erst nach dem Packen messbar. Die [Planrechnung](baukasten.md) setzt gemeinsam genutzte Teile und Werkstoffe voraus.

## Nachbauen

Vom Projektstamm aus mit den vorhandenen LFS-Quellen für Werkstoffe und Waffen. Die ersten drei Aufrufe erzeugen die Einzelbilder. Der vierte prüft alle sechs Kombinationen ohne Rendern. Die Ausgaben liegen im ignorierten Unterordner `tmp`.

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v3
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v3/reverse reverse
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v3/rack rack
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v3 fit check
```

```sh
OPENBLAS_NUM_THREADS=1 nice -n 15 python art-source/drones/plates.py _bmad-output/drohnen/tmp/v3 _bmad-output/drohnen
```
