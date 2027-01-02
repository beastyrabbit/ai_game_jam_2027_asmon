# Patience · Übergabe Phase 2 (Hochmodell, Spielnetz, 4K-Bake & HDRI-Prüfbilder)

Stand: 2. Januar 2027 · Branch: `jam/3d-patience` · Prüfstelle: **Jam: 3D-Leitung**.  
Vorbereitung & Materialplan: [vorbereitung.md](vorbereitung.md) · KI-, Foto-, Tutorial- & CC0-Protokoll: [ki-und-assets.md](ki-und-assets.md).

## 1. Status & Umsetzung aller Auflagen aus Phase 1

Phase 1 (`038be23`) wurde von 3D-Leitung und Main abgenommen. Alle **5 Pflichtpunkte der 3D-Leitung** sowie alle **3 Ergänzungen von Main** (inkl. Zielhaltung `(12 / 6 / 162)` cm mit ≥ `8 cm` Vorderschaft-Rückzug) sind im Phase-2-Modell umgesetzt:

1. **Cult-of-the-First-Engine-Emblem im Goldsiegel (kein `+`-Kreuz):** Vollständig ersetzt durch das geprägte Kult-Emblem aus `_bmad-output/concept-art-titel/zeichen-11.png` (gotischer Spitzbogen, zwei schützende Hände, asymmetrische steigende Flamme, 16-strahliger Sonnenkranz + diagonale Reparaturkerbe am Fassungsrand, 4 versenkte Sechskantschrauben). Keine Ähnlichkeit zu christlichen oder Rotkreuz-Zeichen.
2. **Geschlossener Gurt-Zuführschacht, kräftiger Abzugsbügel & ergonomischer Griff:** Die Ecklücke am linken Zuführschacht ist als durchgehender Gussrahmen mit gefaster Deckelklinke und Zuführkralle geschlossen. Der Abzugsbügel ist als kräftige, rund gefaste Schleife geformt (`SK_Spare_A01_Gloves` Zeigefinger sitzt sauber innen), der Pistolengriff als 8-Stationen-Ergonomie-Loft mit Handballen-Wölbung, Fingermulden und bündigen Gummirippen.
3. **Flacher, breiter Munitionskasten dicht unter der Waffe (Main #1) + `0` Kollisionen bis `Foregrip_L - 10 cm`:**
   - Kastenmaße: **`13,0 cm` lang** (`X = 8,85..21,95 cm`), **`15,3 cm` breit** (`Y = -7,65..+7,65 cm`), **`11,75 cm` hoch** (`Z = -14,20..-2,45 cm`), Deckel dicht unter dem Gehäuse (~2,05 L Innenvolumen für 75 Schuss in gestaffelten Lagen).
   - **Watchbill-Bodenfreiheit:** **`15,80 cm`** (`30,00 - 14,20 cm` — erfüllt und übertrifft die `11,86 cm`-Mindestfreiheit um `+3,94 cm`).
   - **Live-BVH-Messung gegen reales `SK_Spare_A01_Gloves.fbx`:** `0` Überschneidungen bei `Foregrip_L` nominal, **`0` Überschneidungen bei `Foregrip_L - 10 cm`** (`+0,36 cm` realer Luftspalt bei `-10 cm`, **`+2,36 cm`** bei `-8 cm`!), `0` Überschneidungen an der rechten Hand (`4,49 cm` Luft).
   - **Hinweis an 3D-Leitung:** Durch den flacheren Kasten liegt der unveränderte Socket `MagTarget (19,42; 0; -18,14)` jetzt `3,94 cm` unter der Kastenunterkante (kollisionsfrei; bei Bedarf für die Reload-Handhöhe vormerken).
4. **Achteckige, dickwandige Mündungsbremse (Main #2):** Regelmäßiges kräftiges Achteck (`9,9 × 9,5 cm`, breite 45°-Fasen `ch = 2,72 cm`), dicke vordere Mündungswand (`~1,9 cm`), tief eingeschnittene runde Bohrung (`r = 1,72 cm`) mit gestufter Krone und matter schwarzer Pulverruß in den 3 vertikalen Prallkammern.
5. **Große, lange, schräge rote Panzerplatte mit tiefem Goldriss (Main #3) & reine Quad-Topologie am Laufmantel (3D-Leitung #4):**
   - `Patience_Jacket` wurde **komplett ohne Booleans** als reines parametrisches Quad-Gitter gebaut – im Drahtbild ([patience-v2-draht.webp](bilder/patience-v2-draht.webp)) verlaufen saubere Quad-Schleifen ohne spitze Dreiecksfächer um alle drei scharf gefasten schrägen Trapez-Kühlfenster.
   - Die große, lange, schräge rote Panzerplatte (`X = 14,2..47,5 cm`) ist links entlang des gezackten Kintsugi-Bruchs physisch in zwei versetzte Panzer-Scherben geteilt; das gehämmerte Goldlot sitzt tief in der eingekerbten Bruchfuge (`dy_crack = -0,46 cm`, `dome_out = 0,015–0,032 cm`) samt 2 feinen Nebenrissen.
6. **Belebte rechte Gehäuseseite, Kolben-Schaftkappe & Kasten-/Gurtmechanik (3D-Leitung #3 & #5):**
   - Rechte Flanke mit funktionaler horizontaler Trennfuge, 2 gefrästen CNC-Taschen, 5 Passstiften, 6 Sechskantschrauben, Verschlussfanghebel, Hülsenabweiser hinter `Eject`, Staubschutz-Scharnier und physischer WIG-Schweißnaht an der vorderen Gehäusenaht.
   - Konkave, ergonomisch geschwungene Gummi-Schaftkappe am Kolben (`X_min = -22,44 cm`) mit bündigen Haftwülsten + `7 + 8` Story-Kerben (Messing + blanker Stahl).
   - 9 Flaschenhals-Patronen mit echter Auszieherrille und zweigeteilten M9-Federstahl-Zerfallgliedern, 5-fach Klavierscharnier hinten, 2 seitliche Kniehebel-Spannverschlüsse, vorderer Deckelriegel und 4 gepresste Versteifungsrippen am Kasten.

**Bestehende Exporte unter `art-source/export/patience/` blieben vollständig unverändert.**

## 2. Gemessene Technik-, Bake- & Rückimportwerte

| Prüfung | Ergebnis Phase 2 (`patience_v2`) | Vorgabe / Grenze |
| --- | --- | --- |
| **Dreiecke Spielnetz (LOD0)** | **63.516** (`Magazine 35.628`, `Body 14.328`, `Jacket 8.924`, `Stock 2.392`, `Brake 1.132`, `Sight 596`, `Bolt 340`, `Trigger 172`, `Ammo_Patience 4`) | `50.000–80.000` (eingehalten) |
| **Dreiecke Hochmodell (lokal)** | `79.752` (vor weiterem Detail-Sculpting, siehe Schwäche 2) | lokal gesichert |
| **UE-Außenhülle (cm)** | `min [-22,44; -8,199; -14,20]`, `max [77,24; 7,9627; 15,42]` (`99,68 × 16,16 × 29,62` cm) | `within_ref_bounds = true` |
| **Watchbill (`ce823c74`)** | Visier-Luftspalt **`+0,22 cm` (`2,2 mm`)**, Bodenfreiheit **`15,80 cm`** | `> 0` oben, `>= 11,86 cm` unten |
| **`SK_Spare_A01_Gloves.fbx` Live-Check** | Nominal **`0`**, **`Foregrip_L - 10 cm`: `0`** (`+0,36 cm` Luft; `+2,36 cm` bei `-8 cm`), `Grip_R`: **`0`** (`4,49 cm` Luft) | `0` Überschneidungen |
| **4K-PBR-Bake (lokal)** | `T_Patience_C_4096.png` (`5,23 MB`, sRGB), `T_Patience_N_4096.png` (`9,14 MB`, linear **DirectX `-Y`**), `T_Patience_ORM_4096.png` (`7,49 MB`, linear R=AO/G=Rauheit/B=Metall) · Gesamt PNG `21,86 MB` | 4096 lokal gesichert; 2K+Detailkarten optional |
| **FBX-Rückimport (leere Szene)** | **8 Knochen** exakt, **9 Meshes**, `63.516` Dreiecke, **0 fehlende Materialplätze**, alle **10 Materialien** (`9` PBR + `M_Ammo_Patience`), **`AS_Patience_Fire` = 4 Bilder**, **`AS_Patience_Reload` = 88 Bilder** | `1` flaches UV-Dreieck an `Brake` (siehe Schwäche 1) |
| **FBX-Größe (Testexport lokal)** | Roh `2,20 MB` (`SK_Patience.fbx 2,03 MB` + 2 Clips `0,17 MB`), Deflate **`1,80 MB`** | Im Figuren/Waffen-Budget (80 MB) |

## 3. Prüfbilder Phase 2 (1920 × 1080 WebP, HDRI `derelict_airfield_02_2k.hdr`)

| Ansicht | Bild im Repo | Prüfschwerpunkt |
| --- | --- | --- |
| **Gesamt schräg links (HDRI)** | [patience-v2-hero.webp](bilder/patience-v2-hero.webp) | 9 getrennte PBR-Werkstoffe, große rote Platte + Goldriss, flacher breiter Kasten, achteckige Bremse, Cult-Siegel |
| **Gesamt schräg rechts (HDRI)** | [patience-v2-rechts.webp](bilder/patience-v2-rechts.webp) | Belebte rechte Gehäuseseite (Trennfuge, 2 Frästaschen, Passstifte, WIG-Schweißnaht, Hülsenabweiser, Auswurf, Verschluss) |
| **2 m Spielabstand (HDRI)** | [patience-v2-2m.webp](bilder/patience-v2-2m.webp) | Lesbarkeit, Kontrast & Silhouette im echten Third-Person-Abstand (Helldivers-2-Vergleich) |
| **50 cm Detail links (HDRI)** | [patience-v2-50cm-links.webp](bilder/patience-v2-50cm-links.webp) | Cult-of-the-First-Engine-Emblem, geschlossener Zuführschacht + Kralle, M9-Gurtglieder, flacher Kasten, Kintsugi-Fuge |
| **50 cm Detail vorn (HDRI)** | [patience-v2-50cm-vorn.webp](bilder/patience-v2-50cm-vorn.webp) | Achteckige dickwandige Mündungsbremse + Pulverruß, scharfe Quad-Trapez-Kühlfenster, eingelassene Goldnaht |
| **Reines Graubild ohne Normalen** | [patience-v2-grau.webp](bilder/patience-v2-grau.webp) | Echte Geometrietiefe aller Fugen, Siegelrelief, Kintsugi-Bruch, Schweißnaht und Frästaschen ohne Normalenkarte |
| **Gitternetz schräg links** | [patience-v2-draht.webp](bilder/patience-v2-draht.webp) | Reine Quad-Topologie auf `Patience_Jacket` (0 spitze Boolean-Dreiecksfächer um die 3 Kühlfenster) |
| **Live-Passprobe `SK_Spare_A01_Gloves` + Watchbill** | [patience-v2-passprobe.webp](bilder/patience-v2-passprobe.webp) | Echte geposte Panzerhandschuhe an `Grip_R`, `Foregrip_L` (orange) & `Foregrip_L - 10 cm` (türkis, `0` Schnitt) + Watchbill-Schuh & `15,80 cm` Bodenfreiheit |

- **Skripte:** [geometry.py](../../art-source/weapons/patience_v2/geometry.py) · [materials.py](../../art-source/weapons/patience_v2/materials.py) · [build_phase2.py](../../art-source/weapons/patience_v2/build_phase2.py)
- **Lokale Sicherungen (nicht im Repo):** `~/.local/share/down-comes-heaven/patience-v2/` (`patience_phase2.blend`, `phase2_report.json`, `textures/T_Patience_{C,N,ORM}_4096.png`, `export_test/*.fbx`, `renders/*.png`, `cc0/`).

```sh
flock /tmp/jam-blender-render.lock nice -n 19 ionice -c 3 blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/weapons/patience_v2/build_phase2.py -- --webp-dir _bmad-output/3d-patience/bilder --bake-res 4096 --samples 48
```

## 4. Material- & Bauteilvergleich (Vorlagen vs. Phase-2-Modell vs. offen)

| Bauteil / Werkstoff | Vorlagen (`relikt.webp`, 26 Fotos, Helldivers 2) | Unser Phase-2-Modell (`patience_v2`) | Was noch fehlt / Schwäche |
| --- | --- | --- | --- |
| **Dunkler Waffenstahl** (Gehäuse, Gurtglieder, Kastenrahmen) | Matt phosphatierter Stahl, blanke Kanten nur an exponierten Graten, Öl am Verschluss, Staub in Schrauben | Getrenntes `M_Patience_Steel` (`M 0,86`, `R 0,44–0,60`), Dual-Bevel-Kantenabrieb, AO-Fugenstaub, belebte rechte Flanke + WIG-Schweißnaht | Im 50-cm-Nahbild noch etwas zu gleichmäßig sauber; lokal stärkere Ölspuren um Verschluss/Auswurf ergänzen |
| **Helle Keramik & große rote Panzerplatte** | Matte, kantenabgeplatzte helle Verbundschale (`M 0`), große schräge rote Platte mit tief gebrochener Goldnaht | `M_Patience_Ceramic` (`M 0`, `R 0,64–0,78`) & `M_Patience_Crimson` (`M 0`, `R 0,56–0,70`), reine Quad-Schale mit 3 scharfen Trapez-Kühlfenstern, physisch geteilte rote Scherben + eingelassenes Goldlot | Feine asymmetrische Feld-Kratzer, kleine abgesplitterte Keramik-Ausbrüche direkt an der Bruchfuge und Rauchfahnen an den Kühlfenstern |
| **Achteckige Mündungsbremse & Lauf** | Dickwandiges Achteck mit runder Bohrung, Hitzeanlassfarben und mattem schwarzem Pulverruß innen | Echtes Achteck (`ch 2,72 cm`), dicke Mündungswand, runde Krone, `M_Patience_BrakeSteel` mit Hitzezone und Ruß (`M 0`, `R 0,92`) in den 3 Kammern | 1 flaches UV-Dreieck im Bohrungs-Boolean bereinigen (auf 0 bringen) |
| **Goldsiegel & Kintsugi-Gold** | Geprägtes Kult-Siegel in dunkler Fassung, gehämmertes warmes Goldlot im Keramikbruch | Echtes Cult-of-the-First-Engine-Emblem (`zeichen-11.png`: Spitzbogen, Hände, Flamme, 16 Strahlen) in `M_Patience_SealGold`, organischer Goldmeniskus in `M_Patience_KintsugiGold` | Feinst-Hämmerung und stärkere dunkle Patina in den tiefsten Siegel-Rillen für das endgültige Hochmodell |
| **Flacher Kasten, M9-Gurt, Gummi-Griffe & Optik** | Flacher breiter Kasten mit Rippen/Verschlüssen, enger Messinggurt, matte Gummigriffe, tiefes entspiegeltes Visier | Flacher breiter Kasten (`15,3 × 11,75 cm`, `15,80 cm` Bodenfreiheit), `0` Schnitt mit `SK_Spare_A01_Gloves` bis `-10 cm`, M9-Glieder + Auszieherrillen, konkave Gummi-Schaftkappe, grüne AR-Optiklinse | Unterschiedliche Kupfer- vs. Messing-Tönung entlang der Geschossspitzen im Material noch schärfer trennen |

## 5. Offen benannte Restschwächen (vor finalem Export beheben)

1. **`1` flaches UV-Dreieck an `Patience_Brake` (`total_flat_uv_tris = 1` von `63.516`):** Ein einzelner winziger Boolean-Splitter in der Bremsenbohrung hat nach dem Rückimport UV-Fläche `< 1e-10`. Muss vor dem Spiel-Export auf exakt `0` gebracht werden.
2. **Hochpoly-Dichte (`79.752` Dreiecke) & Feingebrauch:** Das Hochmodell liefert zwar saubere 4K-Normalen und AO, sollte aber vor dem finalen Unreal-Export lokal noch stärker hochaufgelöst werden (abgesplitterte Keramik-Bruchkanten an der Kintsugi-Naht, asymmetrische Gebrauchskratzer, Ölspuren am Verschluss, Rauchfahnen um die Kühlfenster).
3. **`MagTarget`-Höhenversatz (`+3,94 cm`):** Durch den flachen, breiten Kasten (`Z_min = -14,20 cm`, `15,80 cm` Watchbill-Bodenfreiheit) sitzt der unveränderte Socket `MagTarget (19,42; 0; -18,14)` jetzt `3,94 cm` unter der Kastenunterkante.
4. **Materialslot-Darstellung in `patience-v2-passprobe.webp`:** Weil `override_mats` im Render-Durchlauf nach den Grau-/Drahtbildern `.clear()` nutzte, zeigt nur das Passprobe-Bild Slot-0-Farben auf den Baugruppen (in `build_phase2.py` bereits gefixt; alle anderen HDRI-Bilder und das rückimportierte `SK_Patience.fbx` enthalten alle 10 Materialplätze vollständig).
5. **Kartenauflösung & Watchbill-LODs noch zu entscheiden:** Die 4K-PNGs belegen roh `21,86 MB`. Vor dem Einbau nach `art-source/export/patience/` klären, ob Patience 4K oder 2K + gemeinsame 512er Detailkarten bekommt, und LOD1 (~25k) sowie LOD2 (~9k) für Watchbill ableiten.

## 6. Nächster Schritt

Prüfung und Abnahme durch **Jam: 3D-Leitung** (und ggf. User-Sichtprüfung der HDRI-Bilder). Erst nach Freigabe: Restpunkte 1–2 schließen, LOD1/LOD2 + finale Texturauflösung (4K vs. 2K+Detailkarten) backen und kontrolliert nach `art-source/export/patience/` übergeben.
