# Flugfähige Modelle

[Werkbank](../spieldetails/drohnen.md) · [Watchbill als Vorlage](watchbill.md) · [Antriebe](antriebe.md)

Die Spalte Gesamt zählt alle bisherigen Drohnen dieser Reihe in der Reihenfolge ihrer Lieferung. Alle Größen sind FBX-Bytes vor dem Packen. Geteilte Dateien zählen einmal. Die vorhandenen Texturen, Protokolle, Studienbilder und JSON-Dateien gehören nicht zur FBX-Summe. Ob die gesamte Reihe unter 25 MB gepackt bleibt, ist erst in Unreal messbar.

| Bauplan und Teileliste | L × B × H in cm | Dreiecke nah / mittel / weit | Himmel | FBX-Bytes neu | Gesamt |
|---|---|---|---|---:|---:|
| [D12 Watchbill](../../art-source/export/drones/Watchbill/Watchbill.json) | 151,5 × 186 × 113,4 | 34.728 / 13.158 / 1.320 | 380 | 4.567.680 | 4.567.680 |
| [D07 Sextant](../../art-source/export/drones/Sextant/Sextant.json) | 115,5 × 128,9 × 81,8 | 25.900 / 9.836 / 936 | 464 | 2.621.160 | 7.188.840 |
| [D10 Skim](../../art-source/export/drones/Skim/Skim.json) | 299,6 × 381,7 × 99,0 | 19.540 / 7.415 / 772 | 460 | 2.760.332 | 9.949.172 |
| [D15 Towline](../../art-source/export/drones/Towline/Towline.json) | 314,0 × 343,0 × 265,2 | 34.292 / 13.026 / 948 | 612 / 480 | 3.308.396 | 13.257.568 |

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
