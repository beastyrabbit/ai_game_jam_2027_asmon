# Flugfähige Modelle

[Werkbank](../spieldetails/drohnen.md) · [Watchbill als Vorlage](watchbill.md) · [Antriebe](antriebe.md)

Die Spalte Gesamt zählt alle bisherigen Drohnen dieser Reihe in der Reihenfolge ihrer Lieferung. Alle Größen sind FBX-Bytes vor dem Packen. Geteilte Dateien zählen einmal. Die vorhandenen Texturen, Protokolle, Studienbilder und JSON-Dateien gehören nicht zur FBX-Summe. Ob die gesamte Reihe unter 25 MB gepackt bleibt, ist erst in Unreal messbar.

| Bauplan und Teileliste | L × B × H in cm | Dreiecke nah / mittel / weit | Himmel | FBX-Bytes neu | Gesamt |
|---|---|---|---|---:|---:|
| [D12 Watchbill](../../art-source/export/drones/Watchbill/Watchbill.json) | 151,5 × 186 × 113,4 | 34.080 / 12.624 / 1.320 | 380 | 4.525.168 | 4.525.168 |
| [D07 Sextant](../../art-source/export/drones/Sextant/Sextant.json) | 115,5 × 128,9 × 81,8 | 25.900 / 9.836 / 936 | 464 | 2.621.160 | 7.146.328 |
| [D10 Skim](../../art-source/export/drones/Skim/Skim.json) | 299,6 × 381,7 × 99,0 | 19.540 / 7.415 / 772 | 460 | 2.760.332 | 9.906.660 |
| [D15 Towline](../../art-source/export/drones/Towline/Towline.json) | 314,0 × 343,0 × 265,2 | 34.292 / 13.026 / 948 | 588 / 480 | 3.307.980 | 13.214.640 |
| Sechs zusätzliche Verkehrsmodelle | bis 32 m | nur Fernformen | 132 bis 528 | 117.608 | 13.332.248 |
| [D01 Mote](../../art-source/export/drones/Mote/Mote.json) | 17,4 × 24,1 × 16,4 | 14.584 / 5.537 / 728 | 228 | 1.546.876 | 14.879.124 |
| [D02 Telltale](../../art-source/export/drones/Telltale/Telltale.json) | 75,5 × 63,9 × 24,0 | 8.692 / 3.300 / 636 | 232 | 899.136 | 15.778.260 |

Watchbill ist mit der mitgelieferten Waffenprobe gezählt. Mit der [separat geladenen Patience](waffenschuh.md) gelten 37.998 und 13.888 Dreiecke für die ersten beiden Stufen. Die bereits im Waffenpaket enthaltene Patience zählt dort einmal.

## Gemeinsamer Aufbau

Wie bei Watchbill führt Frame die Teile aus attachments. Pro Familie gibt es einen Satz Bewegungen für alle Bauteile und Detailstufen. Jedes Bauteil trägt beim FBX-Import die vollständige Referenzpose. Pro Familie nur ein Skelett in Unreal anlegen. Die fünf Clips heißen Takeoff, Hover, Bank, Brake und Land. Die Flugbahn liegt beim Actor. Alle Maße und Versätze stehen in Modellachsen mit +X nach vorn, +Z nach oben. Jede Fernform verwendet M_DCH_Sky und SkyColor. Die übrigen Werkstoffe sind dieselben wie bei Watchbill, ergänzt um DCH_Ion für eisblaues Licht und DCH_Ochre für die getönte Keramik aus hangar.py.

Blender liest jede FBX zurück. Die Prüfung umfasst Maße, Materialplätze, Gewichte, Gelenke, die fünf Bewegungen mit ihren Übergängen, Bodenfreiheit und die beweglichen Teile gegen alle übrigen Oberflächen. Pro Drohne sind das 569 Zeitpunkte je beweglicher Stufe einschließlich Zwischenbildern. Feste Fügeflächen, Schwerpunkt, Spielphysik und Unreal-Import sind separat zu prüfen. Die Boxen sind für Abfragen vorgesehen, der Himmelsverkehr bleibt kollisionsfrei. Die Messwerte liegen jeweils in checks.json neben der Teileliste.

Für die folgenden Modelle den Modellnamen als letztes Argument verwenden und pro Modell einen eigenen leeren Ordner wählen. Für Watchbill gilt die [ursprüngliche Anleitung](watchbill.md).

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/Sextant Sextant
```

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/verify_set.py -- _bmad-output/drohnen/tmp/Sextant Sextant
```

## Sextant

Vier Teile mit 16 Knochen und neun Abfrageboxen. Die sechs innenliegenden Walzen laufen abwechselnd links- und rechtsherum in festen Käfigen. Die Krone bleibt über dem Sensor stehen. Drei Füße halten die Spitzen und die Bänder vom Boden fern. Die Schwebepose hebt den Rumpf um 26 cm an. [Studie mit Detailansicht](duesen-und-trommeln.webp)

## Skim

Fünf Teile mit 17 Knochen und sechs Abfrageboxen. Zwei Kufen schützen die eingefalteten Segel. An jeder Flügelspitze öffnen sich drei Feldlamellen beim Start und spreizen sich in der Kurve unterschiedlich. Der Halter sitzt nun weiter vorn, damit die inneren Leuchtkanten in keiner geprüften Stellung am Träger schaben. Die Schwebepose hebt Skim um 74 cm an. [Studie mit Detailansicht](segel-und-kolben.webp)

## Towline

Sechs Teile mit 19 Knochen und 13 Abfrageboxen. Die sechs Kolben arbeiten paarweise, die mittleren gegen die äußeren. Vier verlängerte Stützen tragen die Drohne auch ohne Ladung. Die Kiste hängt im Stand 0,5 cm über dem Boden. Die Schwebepose hebt den Rahmen um 62 cm. Für Leerflüge Cargo und Rigging samt Abfragen weglassen. In der Ferne wechselt das gesamte Modell von sky mit Erzbehälter zu sky_empty ohne Behälter und Seile. Beide verwenden denselben Ursprung. [Studie mit Detailansicht](segel-und-kolben.webp)

## Flugverkehr

[Himmelskatalog](../../art-source/export/drones/himmel.json) mit relativen Pfaden ab dem Ordner der JSON-Datei. D03 Lamplighter, D04 Penny Post, D09 Longhand und D23 Loom sind eigenständige Fernformen. Das Lastportal H01 mit Brückenteil ist 18 m breit und hat 132 Dreiecke. Der 32 m breite Flügel H02 trägt drei Container und hat 136 Dreiecke. Die bereits gelieferten Fernformen der Begleiter werden direkt referenziert. Zwei verdeckte Gurte entfielen an der beladenen Towline, damit sie unter 600 Dreiecken bleibt.

- **Schlüssel** sind id und cargo zusammen. Ausschließlich D15_Towline hat zwei Zustände. Für den Hinflug cargo_ore_pod, für den Rückflug empty laden. Die Kiste ist bereits im beladenen Modell enthalten. Andere Lastvarianten brauchen noch eine eigene Form. Beim Wechsel die Position beibehalten. D14 bleibt Gleaner und D24 Warden.
- **Ausrichtung** wie beim Nahmodell. Mit offset_cm wird die Mitte des Modells auf die Flugbahn gesetzt. size_cm ist die volle Ausdehnung des jeweiligen Fernmodells. Die beiden lights_cm sind relativ zum Mesh-Ursprung. Bei direkter Befestigung am Actor auch dort offset_cm addieren. Die Himmelsmodelle brauchen weder ein Skelett noch Abfragen oder Kollision.
- **Farbe** kommt aus SkyColor. paint_rgb_linear gibt die Grundtönung für den Lack an. light_rgb_linear entspricht dem vorhandenen Bernstein aus der Flugsteuerung. Zwei ruhige Lichtpunkte ohne Schatten je Modell, die vorhandenen Sichtgrenzen bleiben bestehen.

Nach den Modellen die sechs eigenen Verkehrsformen mit dem Argument build erzeugen. Ohne build liest der Aufruf alle vorhandenen Fernformen zurück, prüft Dreiecke, Farbkanal, Material, Ursprung und Lichtpositionen und aktualisiert nur den Katalog.

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/sky.py -- art-source/export/drones build
```

## Mote

Der kleine Leuchtbegleiter trägt vier offene R05-Spulen. Zwei bernsteinfarbene Schlitze im runden Visier ersetzen das kreisrunde Zielmuster der ersten Probe. Eine schwenkbare Arbeitslampe hängt unter dem Gesicht. Fünf Teile, sechs Knochen, sechs Abfrageboxen. Die Bewegungen der kleinen Helfer liegen einmal bei Mote.

## Telltale

Drei R08-Magnetschienenpaare tragen den Y-Rumpf. Unter der schmalen Stirn schwenken zwei Fühler für die Erzsuche. Die vierteilige Basis aus Rumpf, Gesicht, Antenne und Antrieb nimmt wie bei Mote ein fünftes Teil am Werkzeuganschluss auf. Beide teilen sich die identische Ruhepose mit sechs Knochen und die fünf Clips. Telltale verweist über skeleton_from und clips auf Mote. Daher zuerst Mote im gleichnamigen Nachbarordner exportieren und importieren. Die Austauschbarkeit einzelner Kombinationen bleibt separat zu prüfen.

[Neue Ansicht von Mote und Telltale](kleine-helfer.webp). Die beiden Ansichten sind einzeln eingepasst. Die Maßangaben gelten jeweils für das Nahmodell. Mit beiden Helfern enthält der Himmelskatalog 13 Fernformen mit insgesamt 283.756 Bytes. Diese Dateien sind in der Gesamtsumme bereits enthalten.

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/Mote Mote pictures portrait
```

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/export_set.py -- _bmad-output/drohnen/tmp/Telltale Telltale pictures portrait
```

```sh
OPENBLAS_NUM_THREADS=1 nice -n 16 python art-source/drones/plates.py _bmad-output/drohnen/tmp _bmad-output/drohnen/tmp scouts
```
