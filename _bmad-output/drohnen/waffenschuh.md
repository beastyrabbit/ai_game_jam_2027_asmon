# Watchbill · Anschluss für Patience

Für das Waffenmodell gilt die [Teileliste von Watchbill](../../art-source/export/drones/Watchbill/Watchbill.json) mit der angepassten Aufnahme für Patience bei ce823c74. Die Maße beschreiben das Spielmodell in cm, in der Ruhepose mit +X nach vorne, +Z nach oben und Maßstab 1.

| Bezug | Mittelpunkt im gelandeten Modell | Maß |
|---|---|---|
| Schwenkarm swivel | (0, 0, 63) | Drehung um Z |
| Schuh shoe | (2, 0, 50) | Neigung um Y |
| Anschluss payload | (1, 0, 44) | Versatz vom Schuh (−1, 0, −6) in Modellachsen |
| Anschlussplatte | (1 / 0 / 47,69) | 16 × 10 × 4,1 |

Die Spielwaffe bleibt unverändert. Ihr Anschluss (1, 0, 14) liegt auf payload, der Waffenursprung auf (0, 0, 30) im gelandeten Modell. Die Platte sitzt 1,94 cm höher als bei der Studie. Der rückwärtige Abschluss entfällt, die Leitungen enden jetzt oberhalb des Schafts. X von −7 bis +9 und Y von −5 bis +5 bleiben gleich.

**Einbau.** Den Platz Weapon in den ersten beiden Stufen durch das eigene Skelett der Spielwaffe am Anschluss ersetzen. Für die Nahansicht die Drohne auf LOD0 und die Waffe auf LOD1 wählen, insgesamt 37.998 Dreiecke. Auf mittlere Distanz LOD1 und LOD2 kombinieren, insgesamt 13.888. In der letzten Stufe genügt die mitgelieferte Waffenform. Die beiden Waffen dürfen nie gleichzeitig sichtbar sein.

**Nachladen nur im ruhigen Schwebeflug mit freiem Platz darunter.** Der Kasten hat in Ruhe 11,86 cm Bodenfreiheit. Beim Wechsel reicht er in der gelandeten Stellung bis 14,14 cm unter den Boden. Bei 34 cm Hub und waagerechtem Rumpf bleiben mindestens 19,86 cm frei. Den Wechsel vor dem Landen abschließen.

Der [Passungstest](../../art-source/export/drones/Watchbill/PatienceFit.json) hat alle neun Paarungen der drei Detailstufen beider Modelle geprüft. Je Paarung wurden Grundstellung, sieben Zeitpunkte von Fire und 175 von Reload gegen die ruhende Drohne sowie die eingezogenen Beine und Klappen der ersten Schwebepose geprüft. Keine Oberflächenüberschneidung in den 1.647 Proben bei gerade gerichteter Aufnahme. Freies Zielen und der Einbau in Unreal sind offen. Der folgende Aufruf benötigt die unveränderten fünf FBX und Patience.json aus dem Modellstand ce823c74 im zweiten Ordner.

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/fit_service.py -- art-source/export/drones/Watchbill art-source/export/patience
```
