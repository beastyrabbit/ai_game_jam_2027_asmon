# Kernwald in Unreal prüfen

Der [Installer](../../art-source/plants/plant_install.py) erzeugt eine feste Ansicht für den vorhandenen Lader und getrennte Daten für die bewegliche Kamera. Alle Befehle starten im integrierten Projekt mit geladenen LFS-Dateien. Blender 5.3.1 benötigt die Pflanzenquellen sowie terrain.py und die sechs Geländekarten aus jam/welt. Bei getrennten Arbeitsordnern hinter dem doppelten Bindestrich zusätzlich `--world` mit dem Pfad zu art-source/world angeben.

## Trockenlauf und Import

Der Trockenlauf legt alles temporär an. Er liest die FBX zurück, prüft Dreiecke, Mesh- und Texturverweise, gespiegelte Transformationen, Dichten, Sichtweiten und Nebelbänder.

```sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/plant_install.py -- --dry-run
```

Der folgende Lauf schreibt in einen neuen Ordner. Alternativ sind `--camera wald` und `--tier 0` oder `--tier 1` möglich. Vorgabe ist wald auf Stufe 1.

```sh
blender -b --factory-startup --disable-autoexec -t 6 --python-exit-code 1 -P art-source/plants/plant_install.py -- --camera dach_sued --tier 2 ../Kernwald
```

```sh
python game/tools/import_models.py --manifest ../Kernwald/manifest.json --staging ../Kernwald/staging --report ../Kernwald/report.md --dry-run
```

1. Im Unreal-Editor den Bau-Importer game/tools/import_models.py ausführen. Die Umgebungsvariablen OUTPOST_IMPORT_MANIFEST, OUTPOST_IMPORT_STAGING und OUTPOST_IMPORT_REPORT auf die absoluten Pfade der drei obigen Argumente setzen. Ohne erneutes Staging aus Git arbeiten. Die 136 FBX und 14 Texturen liegen bereits vor.
2. Danach die Kopie von [plant_materials.py](../../art-source/plants/plant_materials.py) im Ausgabeordner im Editor ausführen. Sie erstellt die Basismaterialien unter /Game/World/Plants/KernMaterials und weist sie den importierten Meshes zu. Bei Wiederholung werden diese Graphen neu aufgebaut. Die gemeinsamen Teile SM_P_Ast und SM_P_Harz erhalten ebenfalls das Wetland-Material. Die Basis deckt Farb- und Alphakarten, Rindenfarbe, Normalen und Rauheit ab. Wind, prozedurale Rindenschichten und die Blickrichtung im Baum-Fernatlas sind noch separat umzusetzen.
3. Den Inhalt von Kernwald/Content/Data/Plants nach game/Content/Data/Plants übernehmen. Die übrigen Kataloge beibehalten. Vor dem Laden der Szene im Client `outpost.LoadKernPlants 1` setzen. Die Referenz verwendet feste Gruppen und Mindest-LODs für die gewählte Kamera. Beim Umhergehen bleiben diese Auswahl und die Sichtweiten der Referenz eingefroren.

## Offene Änderungen in game/Source/Outpost/OutpostScene.cpp

Zeilen beziehen sich auf jam/bau 37a26524.

- **29–32 und 1074–1097** laden optional einmal kern.json und das Wahrzeichen auf dem Client. Im dynamischen Modus Baumgruppen.json und Kernflecken.json **anstelle** der festen kern.json laden. Das Wahrzeichen einmal behalten.
- **429–456 und 486–510** lesen Einzelinstanzen und LOD-Distanzen. Die Vorlagen auflösen wie in [stage_scene.py](../../art-source/plants/hain/stage_scene.py). Lokale Ost- und Südoffsets in cm um yawDeg drehen. Höhe je Mitglied ist groundCm plus memberDeltaCm am gleichen Index. Maßstab durch 1.000 teilen. Für Bäume die Form, Spiegelung, Kronenauswahl und Aufsitzer je Stufe berücksichtigen.
- **1200–1215, 1248 ff., 1376–1379 und 1494–1506** brauchen den Gruppenwechsel bei Kamera- oder Qualitätsänderung. Bis rangeM alle Mitglieder mit minTier ≤ Stufe anzeigen, darüber bis farM nur farMesh, danach nichts. Beide Tabellen verwenden Meter und den horizontalen Abstand zur Gruppenmitte. Der bisherige HISM-Pfad übernimmt minLOD, setzt hier aber keine Ausblenddistanzen. Die vorhandene Umschaltung für modulare Pflanzen greift bei diesen Meshes nicht.
- **1074–1097** lesen noch kein Nebel.json. Die Welt kann die 21 Bänder zentral übernehmen. Je Band ein weicher Verlauf mit Zentrum cm, Halbachsen radiusCm, linearer Farbe colorLinear und Spitzenwert peakOpacity. Die Blender-Dichte im Spiel visuell abgleichen und Doppelbelegung vermeiden.

Die [Sichtweitenprüfung](kernwald.md) zählt Baumstandorte jeweils einmal. Die feste Ansicht enthält dagegen einzelne Äste, Kronenteile und Aufsitzer. Die Rohdateigröße vor dem Import ist kein Cook-Messwert. Materialkompilierung, Bildgleichheit und Laufzeitkosten in Unreal sind offen.
