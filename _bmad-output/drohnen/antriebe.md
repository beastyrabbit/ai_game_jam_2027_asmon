# Antriebe · vierte Auswahl

[06 Watchbill und 04 Sextant](duesen-und-trommeln.webp) · [10 Skim und 09 Towline](segel-und-kolben.webp) · [Vorherige Modelle mit Waffenprobe](hangar.md) · [Werkbank und Verkehr](../spieldetails/drohnen.md)

Am 2. Januar 2027 gefiel dem User die neue Richtung der Rümpfe. Der Antrieb sah ihm weiterhin zu sehr nach heutigen Drohnen aus. Die vier neuen Vorschläge behalten die Gesichter, Werkstoffe, Aufgaben und Waffenaufnahme. Sie tragen keine Propeller. Die rechte Ansicht zeigt jeweils ein vom Rumpf gelöstes Modul im eigenen Maßstab. Die Rettungsdrohne bleibt unverändert.

| Nr. | Anordnung und Vorschlag für die Bewegung | Länge × Breite × Höhe in cm | Dreiecke am ganzen Modell | Davon je gezeigtem Modul |
|---|---|---:|---:|---:|
| 06 Watchbill | Je vier gepanzerte Vektordüsen auf zwei kurzen Flanken. Beim Bremsen öffnen die vorderen Schubklappen, die Luft flimmert. | 151,5 × 180,9 × 101,5 | 39.012 mit Patience | 1.820 |
| 04 Sextant | Sechs Gebetstrommeln in einem Kranz. Die schwarzen Walzen drehen sich im Käfig. Die Messingzeichen wandern im Licht nach hinten. | 115,5 × 128,9 × 77,8 | 25.828 | 2.176 |
| 10 Skim | Zwei Feldsegel mit je drei gekrümmten Lamellen. Im Kurvenflug fächert sich das äußere Segel auf. Die Kanten zeichnen eine kurze kühle Spur. | 299,6 × 379,3 × 86,3 | 19.132 | 5.700 |
| 09 Towline | Drei Hubkammern an jeder Seite der Winde. Beim Anheben der Last arbeiten die Kettenkolben paarweise. Dampf entweicht nach außen. | 314,0 × 343,0 × 264,7 | 33.476 mit Fracht | 3.012 |

**An der Werkbank** bleibt die Anzahl der Plätze erkennbar. Drei, vier, sechs, acht oder zwölf Module können in einem Kranz, an den Flanken oder unter dem Rumpf sitzen. Die Zahl der Module und die Zahl der Lamellen eines Segels sind verschiedene Angaben. Das Maß von Skim gilt mit geöffneten Segeln. Für die Durchflugprüfung sind damit rund 60 cm mehr Breite als in der dritten Auswahl nötig.

**Weitere Formen für den gemeinsamen Vorrat von zehn Antrieben** sind zunächst Vorschläge. Eine Schwebespule hat offene, gegeneinander versetzte Bögen über einer Staubmulde. Bei uralten Geräten schweben drei Steinbruchstücke frei um einen schmalen Lichtkern. Ein Faltenbalg unter dem Kiel zieht sich beim Aufstieg zusammen. Ein Paar langer Magnetschienen gleitet beim Bremsen nach vorn. Eine hängende Glocke richtet ihren breiten Lichtkegel zum Boden. Ein gespaltenes Prisma schließt sich im schnellen Flug zu einer Spitze. Die alte Rotorreihe dient nur noch dem Rückblick.

## Prüfung und Grenzen

- Blender prüft die Zahl der Module und die Abwesenheit der alten Rotorgruppen. Alle 22 Antriebsmodule haben eigene Ursprünge. Ihre Oberflächen schneiden in der gezeigten Stellung keine benachbarten Antriebsmodule. Der Kontakttest der dritten Auswahl prüft die festen Aufbauten und zusätzlich die vier isolierten Beispielmodule. Die Detailansichten stammen direkt aus der Geometrie der jeweiligen Drohne.
- Die sechs eigenen Waffenstudien wurden erneut an Watchbill eingesetzt. Die vollständigen Modelle reichen von 29.216 Dreiecken mit Linie bis 39.012 mit Patience. Die Waffen bleiben Vorschläge. Es gibt keine Änderung an Rezepten oder Spielcode.
- Die Bilder sind statische 3D-Studien. Die oben beschriebenen Bewegungen und Umgebungseffekte sind noch offen. Einzelgelenke, Freigang über die gesamte Bewegung, Schwerpunkt, Fernformen, Erkennbarkeit im Spiel, FBX und Paketgröße sind vor dem Einbau zu prüfen. Das Ziel bleibt unter 25 MB gepackt bei vorläufig höchstens 40 MB für die Familie.

## Nachbauen

Vom Projektstamm mit denselben Quellen wie bei der [dritten Auswahl](hangar.md). Ohne das Argument `thrust` lässt sich die frühere Fassung weiter erzeugen.

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v4 thrust
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v4/detail thrust detail
```

```sh
nice -n 15 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/hangar.py -- _bmad-output/drohnen/tmp/v4 thrust fit check
```

```sh
OPENBLAS_NUM_THREADS=1 nice -n 15 python art-source/drones/plates.py _bmad-output/drohnen/tmp/v4 _bmad-output/drohnen thrust
```
