# Kernwald in Unreal prüfen

> **Hinweis Nordzufahrt 05:** Die neue Unreal-Materialverdrahtung für Rindenritzen-Moos (`Col` Vertex Color auf `Stelze`), die rotbraune Blattunterseite (`Falte_Unten` auf `Atlas_*`) und durchscheinende Kannenpflanzen (`Kanne`) steht im Abschnitt **Nordzufahrt 05** der [Einbauanleitung](einbau.md#nordzufahrt-05--unreal-materialverdrahtung-col--falte_unten).

Der [Installer](../../art-source/plants/plant_install.py) erzeugt eine feste Ansicht für den vorhandenen Lader und getrennte Daten für die bewegliche Kamera. Alle Befehle starten im integrierten Projekt mit geladenen LFS-Dateien. Blender 5.3.1 benötigt die Pflanzenquellen sowie terrain.py und die sieben Geländekarten sowie outlook/szene.json aus jam/welt 668e8f31. Bei getrennten Arbeitsordnern hinter dem doppelten Bindestrich zusätzlich `--world` mit dem Pfad zu art-source/world angeben.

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

1. Im Unreal-Editor den Bau-Importer game/tools/import_models.py ausführen. Die Umgebungsvariablen OUTPOST_IMPORT_MANIFEST, OUTPOST_IMPORT_STAGING und OUTPOST_IMPORT_REPORT auf die absoluten Pfade der drei obigen Argumente setzen. Ohne erneutes Staging aus Git arbeiten. Die 213 FBX und 22 Texturen liegen bereits vor. Der Testexport enthält 117,42 MB Rohdaten. Davon entfallen 22,94 MB und 496.080 Dreiecke auf die 26 Dschungelabschnitte. Zusammen mit den Modulen der befestigten Straßen liegen die Wegmodelle bei 25,10 MB. Ein Trockenlauf von import_models.py für die mittlere Waldansicht mit 43.210 Einträgen in kern.json ergab keine Abweichungen.
2. Danach die Kopie von [plant_materials.py](../../art-source/plants/plant_materials.py) im Ausgabeordner im Editor ausführen. Sie erstellt die Basismaterialien unter /Game/World/Plants/KernMaterials und weist sie den importierten Meshes zu. Bei Wiederholung werden diese Graphen neu aufgebaut. Die gemeinsamen Teile SM_P_Ast und SM_P_Harz erhalten ebenfalls das Wetland-Material. Die Basis deckt Farb- und Alphakarten, Rindenfarbe, Normalen und Rauheit ab. Wind, prozedurale Rindenschichten und die Blickrichtung im Baum-Fernatlas sind noch separat umzusetzen.
3. Für die Standprobe nur kern.json und Wahrzeichen/Standort.json von Kernwald/Content/Data/Plants nach game/Content/Data/Plants übernehmen. Die 26 Dschungelabschnitte sind in kern.json enthalten. Für die beiden befestigten Straßen [Zufahrt.json zusätzlich laden](zufahrt.md). Die übrigen Kataloge beibehalten. Vor dem Laden der Szene im Client `outpost.LoadKernPlants 1` setzen. Die Referenz verwendet feste Gruppen und Mindest-LODs für die gewählte Kamera. Beim Umhergehen bleiben diese Auswahl und die Sichtweiten der Referenz eingefroren.

Die dynamische Wege.json im Ausgabeordner enthält fertige Instanzen. Die gleichnamige Datei im Pflanzenexport enthält die fünf Linien für den Generator. Beim Import der Wegteile die Vertexfarben und UV0 behalten. Die befestigten Straßen und der Tierpfad verwenden [eigene Materialien](zufahrt.md). Die Bohlen nutzen die Rindenkarte, die alten Steinplatten die kachelbare Steinkarte und die Lehmstraße die Bodenkarte. Pfützen bekommen ein eigenes Material. Die Liste verge enthält die Grasbüschel am Weg (wegsaum) und auf den Hügeln (grasinsel). Beide Gruppen nutzen dieselben vier Modelle und Entfernungen. Je nach Qualitätsstufe die drei Entfernungen aus vergeLodM mit dem horizontalen Abstand in Metern vergleichen. Hinter der letzten Grenze von 32, 48 oder 72 m ausblenden. Bei den Bäumen sind die neuen Standorte und Größen schon eingerechnet. Die beiden SM_Faden-Modelle gehören wie die übrigen Kronenteile zur jeweiligen Stufe.

## Offene Änderungen in game/Source/Outpost/OutpostScene.cpp

Zeilen beziehen sich auf jam/bau 37a26524.

- **29–32 und 1074–1097** laden optional einmal kern.json und das Wahrzeichen auf dem Client. Im dynamischen Modus Baumgruppen.json, Wege.json und Kernflecken.json **anstelle** der festen kern.json laden. Das Wahrzeichen einmal behalten.
- **429–456 und 486–510** lesen Einzelinstanzen und LOD-Distanzen. Die Vorlagen auflösen wie in [stage_scene.py](../../art-source/plants/hain/stage_scene.py). Lokale Ost- und Südoffsets in cm um yawDeg drehen. Höhe je Mitglied ist groundCm plus memberDeltaCm am gleichen Index. Maßstab durch 1.000 teilen. Für Bäume die Form, Spiegelung, Kronenauswahl und Aufsitzer je Stufe berücksichtigen.
- **1200–1215, 1248 ff., 1376–1379 und 1494–1506** brauchen den Gruppenwechsel bei Kamera- oder Qualitätsänderung. Bis rangeM alle Mitglieder mit minTier ≤ Stufe anzeigen, darüber bis farM nur farMesh, danach nichts. Beide Tabellen verwenden Meter und den horizontalen Abstand zur Gruppenmitte. Der bisherige HISM-Pfad übernimmt minLOD, setzt hier aber keine Ausblenddistanzen. Die vorhandene Umschaltung für modulare Pflanzen greift bei diesen Meshes nicht.
- **1074–1097** lesen noch kein Nebel.json. Die Welt kann die 21 Bänder zentral übernehmen. Je Band ein weicher Verlauf mit Zentrum cm, Halbachsen radiusCm, linearer Farbe colorLinear und Spitzenwert peakOpacity. Die Blender-Dichte im Spiel visuell abgleichen und Doppelbelegung vermeiden.

Die [Sichtweitenprüfung](kernwald.md) zählt Baumstandorte jeweils einmal. Die feste Ansicht enthält dagegen einzelne Äste, Kronenteile und Aufsitzer. Die Rohdateigröße vor dem Import ist kein Cook-Messwert. Materialkompilierung, Bildgleichheit und Laufzeitkosten in Unreal sind offen.
