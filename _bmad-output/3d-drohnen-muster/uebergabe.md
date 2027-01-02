# Drohnen-Muster · Übergabe Phase 2 (Oberflächen- & Flotten-Decal-Runde): Musterstück D12 Watchbill (2. Januar 2027)

**Status:** Gezielte Oberflächen- und Flotten-Decal-Runde vor User-Vorlage für das **einzelne Musterstück `D12 Watchbill`** abgeschlossen (Form & 28-Knochen-Skelett unverändert; **`Body 1024 px` + gemeinsame 512er CC0-Detailkarten + neuer gemeinsamer `1024er` Flotten-Decal-/Trim-Atlas** umgesetzt, neu gebacken, modular exportiert, per Rückimport & BVH gegen unveränderte `Patience` geprüft und mit 10 Vollauflösungsbildern inkl. 4× 50-cm-Nahaufnahmen belegt). **Keine Serie** für Mote, Telltale, Sextant, Towline oder Skim begonnen; zweite Gruppe (inkl. `D14 Gleaner`) bleibt gesperrt; `art-source/export/drones/` unverändert. Warte auf Abnahme durch **Jam: 3D-Leitung** und Vorlage beim User.

## 1. Umsetzung aller 4 Oberflächen-Auflagen (Main + 3D-Leitung)

| Auflage | Konkrete Umsetzung am Musterstück `D12 Watchbill` | Sichtbar in |
|---|---|---|
| **1. Scharfe Schablonen-Lackkanten statt Sprühdosen-Rand** | Alle weichen prozeduralen Lackstreifen und Bänder aus den `1024er` Grundkarten (`T_WB_Body_*`, `T_WB_Drive_*`) entfernt. Sämtliche roten Kennstreifen, dunklen Nadelstreifen, Warnbänder und Beschriftungen liegen nun auf dem neuen gemeinsamen **`1024 × 1024` Flotten-Decal-/Trim-Atlas** (`T_DroneDecal_*`) mit gestochen scharfen Schablonenkanten und punktuellen Lackabplatzern nur an Blechstößen, Schrauben und Ecken. | [wb-hdri-50cm-haube-dach.webp](bilder/watchbill_v2/wb-hdri-50cm-haube-dach.webp) · [wb-hdri-gesamt.webp](bilder/watchbill_v2/wb-hdri-gesamt.webp) |
| **2. Leere große Flächen beleben + weichere Panzerkanten** | Haupt-Keramikschalen an Bug, Rumpfdach, Düsenhauben und Heckflossen mit weicheren, abgerundeten Fasen (`0,34–0,48 cm`, `segs = 4` im Hochmodell / `2` im LOD0) geglättet. Große Flächen durch konforme Mesh-Decals belebt: vertiefte Blechstöße mit versenkten Stahl-/Messing-Schraubenreihen, geschraubte Wartungsklappen (`SRV // 04`, `TORQ 18 NM`), Lamellen-Lüftungsklappen, `NO STEP / LIFT PT`, `EXHAUST / JET BLAST`, runde Dzus-Diagnoseports (`PORT // 02`) und `CALIB +X / AUX-01` – **100 % eigene Zeichen, keinerlei fremde Logos/Marken**. | [wb-hdri-50cm-haube-dach.webp](bilder/watchbill_v2/wb-hdri-50cm-haube-dach.webp) · [wb-hdri-50cm-heck-flosse.webp](bilder/watchbill_v2/wb-hdri-50cm-heck-flosse.webp) · [wb-hdri-heck-2m.webp](bilder/watchbill_v2/wb-hdri-heck-2m.webp) |
| **3. Alle 50-cm-Back-Schmierer & Flicken-Ecke beseitigt** | T-Stöße am vorderen Sensorkasten (Wange vs. Unterkinn) und an den vorderen Keramik-Haubenecken über der Blendschutzlippe sauber geometrisch getrennt; Back-Cage auf `1,4 mm` (`cage_extrusion = 0,14 cm`, `margin = 3 px`) gestrafft. Ergebnis: **0 Back-Schmierer** unten am Sensorkasten und an den Haubenecken aus 50 cm! Die geschraubte Stahl-Reparaturplatte auf der grauen Ersatzhaube `Drive_-1_1` sitzt ohne Eck-Überlappung sauber auf. | [wb-hdri-50cm-optik-duese.webp](bilder/watchbill_v2/wb-hdri-50cm-optik-duese.webp) · [wb-hdri-50cm-heck-flosse.webp](bilder/watchbill_v2/wb-hdri-50cm-heck-flosse.webp) |
| **4. Gemeinsamer Flotten-Decal-/Trim-Atlas als Mesh-Decals (`<= 4 MB`-Nachweis)** | Neuer gemeinsamer Atlas unter `art-source/export/drones_v2/shared_decals/` (`T_DroneDecal_{BaseColor,Normal,ORM}.png`, DirectX `-Y`, `1024 px`, universell für alle 6 Drohnen entworfen). Aufgebracht über BVH-projizierte konforme Mesh-Decals (`M_WB_Decal`, `2,2 mm` Normalen-Offset, `CastShadow = False`, `BlendMode = Masked`, `1.602` Dreiecke auf `LOD0`, auf Fernstufe `LOD2` sauber entfernt) – gestochen scharf auf `1024 px` Grundkarte, **0 Z-Fighting**, starr am jeweiligen Knochen geriggt und im FBX-Rückimport + `Watchbill_materials.json` dokumentiert. | [Watchbill_materials.json](../../art-source/export/drones_v2/Watchbill/Watchbill_materials.json) · [checks.json](../../art-source/export/drones_v2/Watchbill/checks.json) · [drone_decals.py](../../art-source/drones_v2/drone_decals.py) |

## 2. Lieferumfang, Prüfbilder und Exporte (`jam/3d-drohnen-muster`)

- **Export-Ordner (lässt `art-source/export/drones/` unberührt):**
  - `art-source/export/drones_v2/Watchbill/` — [Watchbill.json](../../art-source/export/drones_v2/Watchbill/Watchbill.json) (28 Knochen, unveränderte `hinges_cm` & 5 Clips bei 30 fps) · [Watchbill_materials.json](../../art-source/export/drones_v2/Watchbill/Watchbill_materials.json) (8 Grundwerkstoffe + `M_WB_Decal`) · [checks.json](../../art-source/export/drones_v2/Watchbill/checks.json) · 18 modulare Mesh-FBX (`LOD0–LOD2`) + 5 Clip-FBX ohne eingebettete Bildpfade · 6 gebackene `1024er` Spieltexturen (`T_WB_Body_*`, `T_WB_Drive_*`, ohne `CT`).
  - `art-source/export/drones_v2/shared_details/` — gemeinsame `512er` CC0-Detailkarten (`Ceramic`, `Steel`, `WearRust`, einmalig für alle 6 Drohnen).
  - `art-source/export/drones_v2/shared_decals/` — neuer gemeinsamer `1024er` Flotten-Decal-/Trim-Atlas (`T_DroneDecal_{BaseColor,Normal,ORM}.png` + `DroneDecal_atlas.json`, einmalig für alle 6 Drohnen).
- **Skripte:** [drone_decals.py](../../art-source/drones_v2/drone_decals.py) · [watchbill_geo.py](../../art-source/drones_v2/watchbill_geo.py) · [watchbill_pbr.py](../../art-source/drones_v2/watchbill_pbr.py) · [watchbill_bake_and_export.py](../../art-source/drones_v2/watchbill_bake_and_export.py) · [watchbill_render.py](../../art-source/drones_v2/watchbill_render.py)
- **Alle 10 aktuellen Prüfbilder in voller Auflösung (`1920 × 1200`, WebP; verlustfreie PNG-Originale & Hochmodell-`.blend` lokal außerhalb des Repos):**
  1. HDRI-Tageslicht Gesamt (mit unveränderter `Patience` `ce823c74`): [wb-hdri-gesamt.webp](bilder/watchbill_v2/wb-hdri-gesamt.webp)
  2. HDRI 2 m Seite (VTOL-Kufen, graue Ersatzhaube, `11,86 cm` Patience-Bodenfreiheit): [wb-hdri-seite-2m.webp](bilder/watchbill_v2/wb-hdri-seite-2m.webp)
  3. HDRI 2 m Heck (Abluftbucht, Flügel-Leitungen, Heckflossen, Düsen-Abwechslung, Ruß/Titan): [wb-hdri-heck-2m.webp](bilder/watchbill_v2/wb-hdri-heck-2m.webp)
  4. **HDRI 50 cm Front-Optik & Sensorkasten (Nachweis 0 Back-Schmierer, AR-Optikglas, `CALIB +X`):** [wb-hdri-50cm-optik-duese.webp](bilder/watchbill_v2/wb-hdri-50cm-optik-duese.webp)
  5. **HDRI 50 cm Haube, Dach & Düsen (scharfe Schablonen-Lackkanten, `SRV // 04`-Klappen, Blechstöße & Schraubenreihen):** [wb-hdri-50cm-haube-dach.webp](bilder/watchbill_v2/wb-hdri-50cm-haube-dach.webp)
  6. **HDRI 50 cm Heckflossen, Schulterklappen & reparierte Ersatzhaube `Drive_-1_1`:** [wb-hdri-50cm-heck-flosse.webp](bilder/watchbill_v2/wb-hdri-50cm-heck-flosse.webp)
  7. HDRI 50 cm Waffenschuh & Fahrwerk (Klemmbacken an `Patience`, konzentrischer Schienbeinkragen ohne Schnitt, Panzerschlauch): [wb-hdri-50cm-waffenschuh.webp](bilder/watchbill_v2/wb-hdri-50cm-waffenschuh.webp)
  8. HDRI Schwebepose (eng eingefahrene Beine `88,2°`, fest sitzende `Patience` ohne Spalt): [wb-hdri-schweben.webp](bilder/watchbill_v2/wb-hdri-schweben.webp)
  9. Reines Mattgrau ohne Normalenkarte (Grundgeometrie mit weicheren Fasen, ohne Decal-Flächen): [wb-grau-ohne-normal.webp](bilder/watchbill_v2/wb-grau-ohne-normal.webp)
  10. LOD0-Gitternetz (Grundgeometrie): [wb-draht.webp](bilder/watchbill_v2/wb-draht.webp)

## 3. Technische Messwerte, FBX-Rückimport, Patience-Passung & `<= 4 MB`-Nachweis

- **Geometrie:** Hochmodell `171.716` Dreiecke; Spielnetz `LOD0 = 65.210` inkl. `1.602` konformer Mesh-Decal-Dreiecke (`Frame 23.268`, `Face 6.100`, `Antenna 856`, `Drive 31.004`, `Mount 3.924`, `Weapon-Fallback 212`; Grundgeometrie `63.608` durch weichere 2-Seg-Panzerfasen), `LOD1 = 22.144`, `LOD2 = 7.037` (ohne Fern-Decals).
- **FBX-Rückimport (`checks.json`, alle 18 Mesh-FBX in leerer Szene neu geladen):**
  - Knochenabweichung über alle 28 Gelenke: **`0,0000 cm`**
  - Flache/entartete UV-Dreiecke (`Stock`): **`0`** über sämtliche Stufen, Steckplätze und Mesh-Decals
  - Gewichtsfehler (`bad_weight_verts`): **`0`**
  - Keine Bildpfade in den FBX eingebettet (`embed_textures=False`)
- **Echter BVH-Passungstest gegen unveränderte `Patience` (`ce823c74`, `SK_Patience_LOD1` + `Fire` + `Reload`):**
  - `Rest` (1 Probe): `11,860 cm` Bodenfreiheit (`45,860 cm` schwebend)
  - `Fire` (4 Proben): `11,860 cm` Bodenfreiheit (`45,860 cm` schwebend)
  - `Reload` (88 Proben): `-14,139 cm` am Boden -> Nachladen nur schwebend (`19,861 cm` frei)
  - Überschneidungen gegen gelandete und schwebend eingefahrene Watchbill-LOD0: **`0`**
- **Budget-Nachweis (`<= 4 MB` Watchbill / `<= 12 MB` Gesamtflotte inkl. geteilter Karten):**
  - **Watchbill Eigenanteil (FBX `5,74 MB` roh + `Body 1024 px` + `Drive 1024 px`, Unreal BC1/BC5 + Mips + Deflate):** **`3,96 MB`** (**`<= 4,0 MB` eingehalten!**)
  - **Gemeinsame Flottenkarten (einmalig für alle 6 Drohnen zusammen):**
    - Gemeinsame `512er` CC0-Detailkarten (`shared_details`): `0,66 MB`
    - Gemeinsamer `1024er` Flotten-Decal-/Trim-Atlas (`shared_decals`, BC3 RGBA + BC5 N + BC1 ORM): `0,91 MB`
    - **Summe gemeinsame Flottenkarten:** **`1,57 MB`** (einmalig für die ganze 6-Drohnen-Flotte -> verbleiben `6,47 MB` für die übrigen 5 kleineren/einfacheren Drohnen innerhalb des `12 MB`-Gesamtlimits!)

## 4. Ehrliche verbleibende Restpunkte (3 Kleinigkeiten)

1. **Stufen-Kante an den Düsen-Deckeln (`wb-hdri-50cm-haube-dach.webp`, `wb-hdri-heck-2m.webp`):** Wo der rote Kennstreifen über den 2-cm-Absatz zwischen oberer Keramik-Kappe und unterer Schulterschale läuft, trennt der Normalen-Klippenfilter das Decal bewusst an der echten Fuge, sodass auf der unteren Schulter ein eigenes kleines lackiertes Segment steht (kein gezerrter Brücken-Streifen).
2. **`EXHAUST`-Warnzeichen auf dem abgeschrägten hinteren Düsenrücken (`wb-hdri-seite-2m.webp`):** Aus erhöhter Schräg- und Draufsicht gut lesbar, aus ganz flacher 2-m-Seitenperspektive leicht verkürzt.
3. **Kufen-Überstand hinter den Buchten im Schwebeflug (`wb-hdri-schweben.webp`):** Unverändert Folge des festgeschriebenen 28-Knochen-Einknick-Skeletts (`88,2°`, `0` Überschneidungen mit `Patience`).

## 5. Nächster Schritt

Warte auf Sichtprüfung und Abnahme durch **Jam: 3D-Leitung** sowie Vorlage bei **Main** und dem **User**. **Keine Serie vor User-Freigabe; Gruppe 2 (inkl. `D14 Gleaner`) bleibt gesperrt.**
