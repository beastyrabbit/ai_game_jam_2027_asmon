# Zweite Gruppe zur Auswahl

[Sechs Entwürfe im Vergleich](zweite-gruppe.webp) · [Die ersten sechs Modelle](flotte.md) · [Baupläne](../spieldetails/drohnen.md)

Die Kürzel sind die Bauplannummern. Jede Ansicht ist einzeln eingepasst. Das Maß bezeichnet die größte Ausdehnung am gezeigten Modell. Für diese Auswahl gibt es nur die Tafel und ihre Blender-Quelle. Vorhandene vereinfachte Verkehrsformen im [Himmelskatalog](../../art-source/export/drones/himmel.json) bleiben unverändert.

| Plan | Umriss und Antrieb | Gesicht und Antenne |
|---|---|---|
| D03 Lamplighter | Weglaterne zwischen drei Schwebeglocken | Bernsteinfarbener Winkel unter einem leuchtenden Tragring |
| D14 Gleaner | Offener Sammelkorb mit Greifzange und vier Faltenbälgen | Sieben Leuchtbalken und eine seitlich versetzte Schüssel |
| D09 Longhand | Schmaler Messbalken mit hängendem Lot und vier liegenden Doppelspulen | Schräge Markierung an der Spitze und ein Kamm auf dem Rücken |
| D23 Loom | Offener Webrahmen mit zwölf kleinen Schwebespulen | Fünf Fenster vorn, gestaffelte Empfangsstifte am Heck |
| D24 Warden | Hoher, gefalteter Schild mit acht seitlichen Prismen | Schmaler Sehschlitz und vier Baken über der Stirn |
| D30 Night Ferry | Sichelflügel mit drei Lichtschächten | Dunkle Glashaube mit schrägen Lichtleisten und zwei gebogenen Antennen |

Die hellen Fäden von Loom zeigen den vorgesehenen Netzbereich. Die Tafel entscheidet über die Form. Freigang, Schwerpunkt, Steckpunkte, Bewegungen und Fernstufen folgen erst für ausgewählte Modelle.

## Nachbauen

```sh
nice -n 16 blender -b --factory-startup -t 4 --python-exit-code 1 -P art-source/drones/second.py -- _bmad-output/drohnen/tmp/zweite
```

```sh
OPENBLAS_NUM_THREADS=1 nice -n 16 python art-source/drones/plates.py _bmad-output/drohnen/tmp/zweite _bmad-output/drohnen/tmp second
```
