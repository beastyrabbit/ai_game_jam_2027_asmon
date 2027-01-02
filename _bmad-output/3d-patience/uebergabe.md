# Patience · Übergabe Phase 2 Rev 2 (Korrekturrunde komplett, `2K + 512 Detail`, LOD0–LOD2 & Rückimport)

Stand: 2. Januar 2027 · Branch: `jam/3d-patience` · Prüfstelle: **Jam: 3D-Leitung**.  
Vorbereitung & Materialplan: [vorbereitung.md](vorbereitung.md) · KI-, Foto-, Tutorial- & CC0-Protokoll: [ki-und-assets.md](ki-und-assets.md).

## 1. Status & Umsetzung aller 5 Korrekturpunkte aus Sichtprüfung Phase 2 (`948973b1`)

Alle fünf Punkte aus der Rückmeldung der 3D-Leitung (sowie Mains Ergänzung zur Zielhaltung mit `>= 8 cm` Rückzug vor dem Munitionskasten) wurden umgesetzt, neu gebacken (`HIGH = 674.796` Dreiecke), in leerer Szene rückimportiert und in allen 9 Vollauflösungsbildern (1920 × 1080, gerendert mit den echten gebackenen `2K + 512 Detail`-Karten!) geprüft:

1. **Echter 11-Jahre-Relikt- & Helldivers-2-Gebrauch (`patience-v2-hero`, `-50cm-links`, `-50cm-vorn`, `-rechts`):**
   - Echtes Hochmodell (`674.796` Dreiecke) mit sauberem SubD-Backen (`DirectX -Y` Normalen, `ORM`) auf `55,91 %` UV-Atlas-Belegung (`12,4×` höher als vor dem UV-Pack-Fix).
   - Alle 11 PBR-Werkstoffe (plus `M_Ammo_Patience`) klar getrennt und ohne Riffelblech-Artefakte: kühler phosphatierter Waffenstahl mit blanken Kanten und dunklen Ölschlieren um Verschluss/Zuführung, warmes mattes Elfenbein-Keramik am Laufmantel mit abgeplatzten dunklen Stahlkanten und schwarzem Rauchruß um die 3 Kühlfenster, kräftig karmesinrote Panzerplatte, stark verrußte achteckige Mündungsbremse mit Hitzeanlassfarben, getrenntes Messing & Kupfer am M9-Gurt, tief patiniertes Cult-Siegel (dunkle Rillen, helle Reliefgrate) und tiefmattes Anthrazit-Gummi.
2. **Große rote Panzerplatte, feiner Kintsugi-Goldriss & dezenter `Ammo_Patience`-Indikator (`patience-v2-50cm-links`, `-vergleich-2k-4k`):**
   - Die lange, schräge rote Panzerplatte (`X = 14,2..47,5 cm`) läuft jetzt unzerschnitten über die Flanke und dominiert wie in `relikt.webp`.
   - Das Pflicht-Mesh `Ammo_Patience` (`4` Dreiecke auf `root`, `UV0.x = Fill`) sitzt schmal (`0,36 cm` hoch) und gedämpft (`Emission 1,35`) in einem dunklen Schutzrahmen am oberen Rand (rechts nur winziger Status-Streifen).
   - Der Kintsugi-Goldriss ist deutlich feiner, scharf gezackt und bündig (`+0,24 mm`) in die gebrochene Keramik-/Rot-Fuge eingelassen, samt 3 dunklen abgeplatzten Keramik-Mikrosplittern direkt an der Risskante.
3. **Wirklich flacher, breiter Militär-Munitionskasten dicht unter der Waffe (`patience-v2-hero`, `-50cm-links`, `-passprobe`):**
   - Zwischensockel entfernt; Kasten bündig direkt unter Gehäuse und Zuführschacht gezogen (`X = 8,85..23,60 cm` → **`14,75 cm` lang**, `Y = -7,65..+7,65 cm` → **`15,30 cm` breit**, `Z = -8,85..-0,25 cm` → **`8,60 cm` hoch**; Seitenverhältnis **`1,72 : 1`**, Frontverhältnis **`1,78 : 1`**).
   - Verwitterter dunkler Stahlrahmen mit gepressten Rippen, gealterter Knochen-Khaki-Panzerung (`M_Patience_BoxArmor`) und einem verwitterten karmesinroten Mittelfeld wie in `relikt.webp` (kein Verbandskasten-Streifenlook).
   - **Live-BVH-Prüfung gegen reales `SK_Spare_A01_Gloves.fbx`:** **`0` Überschneidungen bei `Foregrip_L` nominal**, **`0` Überschneidungen bei `Foregrip_L - 8 cm`** (`+0,53 cm` realer Luftspalt; kollisionsfrei bis **`-8,4 cm`**!), **`0` Überschneidungen an `Grip_R`** (`4,49 cm` Luft).
   - **Watchbill-Bodenfreiheit:** **`21,15 cm`** (`30,00 - 8,85 cm`, `+9,29 cm` über dem `11,86 cm`-Minimum; Visier-Luftspalt oben unverändert **`+0,22 cm`**).
   - **Hinweis `MagTarget`:** Durch den flachen Kasten liegt der unveränderte Socket `MagTarget (19,42; 0; -18,14)` jetzt `9,29 cm` unter der Kastenunterkante (kollisionsfrei; für Reload-Handhöhe vormerken).
4. **Gefaster Vorderschaft-Handstopp, feiner Pistolengriff, exakt `0` flache UVs & vollfarbige Passprobe (`patience-v2-50cm-vorn`, `-passprobe`):**
   - Der klotzige Rechteck-Block vorn wurde durch einen schlank gefasten Handstopp mit Riemenöse ersetzt; der Pistolengriff trägt 14 feine, flach eingelassene Ergonomie-Rippen.
   - **Exakt `0` flache UV-Dreiecke** in `Patience_Brake` und allen anderen Meshes (`0 / 58.144` auf `LOD0`, `0 / 24.992` auf `LOD1`, `0 / 8.893` auf `LOD2`), ohne UV-Überlappungen.
   - `patience-v2-passprobe.webp` wurde vollfarbig mit den gebackenen `2K + 512 Detail`-Karten neu gerendert.
5. **Budget-Karten (`2K + 512er Detailkarten`), 50-cm-Direktvergleich vs. `4K` & Watchbill-LODs (`patience-v2-vergleich-2k-4k`):**
   - `2K (2048 px)` + 3 wiederverwendbare `512×512`-Detailkartenpaare (`T_Detail_{Metal,Ceramic,Rubber}_512_{N,R}.png`, DirectX `-Y` Normalen, 16-Bit-Metallrauheit sauber auf 8-Bit skaliert) gebacken und im 50-cm-Direktvergleich gegen `4K pur` gerendert: **~3,5× kleiner in Unreal (`~12,2 MB` vs. `~42,7 MB` BC1/BC5 + Mips)** bei praktisch identischer 50-cm-Schärfe!
   - Watchbill-LODs `LOD1` (`24.992` Dreiecke) und `LOD2` (`8.893` Dreiecke) abgeleitet und komplett mit allen 8 Knochen und 9 Meshes (inkl. `Ammo_Patience = 4`) rückimportiert.

**Bestehende Exporte unter `art-source/export/patience/` blieben vollständig unverändert.**

## 2. Gemessene Technik-, Budget- & Rückimportwerte (Rev 2)

| Prüfung | Ergebnis Phase 2 Rev 2 (`patience_v2`) | Vorgabe / Grenze |
| --- | --- | --- |
| **Hochmodell (lokal)** | **`674.796` Dreiecke** | lokal unter `~/.local/share/down-comes-heaven/patience-v2/` |
| **Spielnetz `LOD0`** | **`58.144` Dreiecke** (`Magazine 29.868`, `Body 14.620`, `Jacket 9.020`, `Stock 2.392`, `Brake 1.132`, `Sight 596`, `Bolt 340`, `Trigger 172`, `Ammo_Patience 4`) | `50.000–80.000` (eingehalten) |
| **Watchbill `LOD1` / `LOD2`** | **`LOD1 = 24.992`** · **`LOD2 = 8.893`** Dreiecke (alle 8 Knochen, 9 Meshes, `Ammo_Patience = 4`) | ~25k / ~9k (eingehalten) |
| **UV0-Qualität & Packdichte** | **`0` flache UV-Dreiecke** auf `LOD0`, `LOD1` & `LOD2` · **`55,91 %`** Atlas-Belegung (`CONCAVE`-Packung) | exakt `0` flache UVs |
| **UE-Außenhülle (cm)** | `min [-22,44; -8,149; -11,35]`, `max [77,24; 7,95; 15,42]` (`99,68 × 16,10 × 26,77` cm) | `within_ref_bounds = true` |
| **Watchbill (`ce823c74`)** | Visier-Luftspalt **`+0,22 cm` (`2,2 mm`)**, Bodenfreiheit **`21,15 cm`** | `> 0` oben, `>= 11,86 cm` unten |
| **`SK_Spare_A01_Gloves.fbx` Live-BVH** | Nominal **`0`**, **`Foregrip_L - 8 cm`: `0`** (`+0,53 cm` Luft; frei bis **`-8,4 cm`**), `Grip_R`: **`0`** (`4,49 cm` Luft) | `0` Schnitt mind. bis `-8 cm` |
| **Budgetziel `2K + 512 Detail`** | `2K C/N/ORM`: `13,39 MB` PNG (`10,67 MB` UE BC1/BC5+Mips) + `3× 512 Detail N/R`: `1,51 MB` PNG (`~1,50 MB` UE BC) · **Gesamt `14,90 MB` PNG / `~12,17 MB` UE** | **Empfohlene Übergabe** (Detailkarten waffenübergreifend teilbar!) |
| **Vergleichssatz `4K pur` (lokal)** | `4K C/N/ORM`: `43,73 MB` PNG / `~42,67 MB` UE BC1/BC5+Mips | Nur Vergleich (sprengt 80-MB-Budget) |
| **FBX-Rückimport (leere Szene)** | **`LOD0`, `LOD1`, `LOD2` alle verifiziert:** `8` Knochen exakt, `9` Meshes, `Ammo_Patience = 4`, **`0` flache UVs**, **`0` fehlende Materialplätze**, `12` Materialien, **`AS_Patience_Fire` = 4 Bilder**, **`AS_Patience_Reload` = 88 Bilder** | 100 % bestanden |
| **FBX-Größe (alle 3 LODs + 2 Clips)** | Roh `3,76 MB` (`LOD0 1,77 MB`, `LOD1 1,23 MB`, `LOD2 0,61 MB`, Clips `0,16 MB`), Deflate **`3,13 MB`** | Schlank im Budget |

## 3. Prüfbilder Phase 2 Rev 2 (1920 × 1080 WebP, echte gebackene `2K + 512 Detail`-Karten, HDRI `derelict_airfield_02_2k.hdr`)

| Ansicht | Bild im Repo | Prüfschwerpunkt |
| --- | --- | --- |
| **Gesamt schräg links (2K+Detail)** | [patience-v2-hero.webp](bilder/patience-v2-hero.webp) | 11-Jahre-Relikt-Gebrauch, lange rote Platte + feiner Goldriss, flacher breiter Kasten dicht unterm Gehäuse, achteckige Bremse, Cult-Siegel |
| **Gesamt schräg rechts (2K+Detail)** | [patience-v2-rechts.webp](bilder/patience-v2-rechts.webp) | Belebte rechte Gehäuseseite (Trennfuge, 2 Frästaschen, Passstifte, WIG-Schweißnaht, Auswurf, Verschluss), kein großes rechtes Leuchtfeld |
| **2 m Spielabstand (2K+Detail)** | [patience-v2-2m.webp](bilder/patience-v2-2m.webp) | Realistische Third-Person-Lesbarkeit, Kontrast & Silhouette im Helldivers-2-Maßstab |
| **50 cm Detail links (2K+Detail)** | [patience-v2-50cm-links.webp](bilder/patience-v2-50cm-links.webp) | Volles Cult-Siegel mit dunkler Patina, Ölschlieren am Zuführschacht, Messing+Kupfer-M9-Gurt, flacher Kasten, lange rote Platte + feiner Kintsugi-Goldriss, dezentes `Ammo_Patience`, feine Griffrippen |
| **50 cm Detail vorn (2K+Detail)** | [patience-v2-50cm-vorn.webp](bilder/patience-v2-50cm-vorn.webp) | Achteckige Mündungsbremse + Pulverruß (0 UV-Fehler), Kühlfenster-Ruß, Kintsugi-Keramik-Splitter, schlanker gefaster Handstopp + Riemenöse |
| **Direktvergleich `2K+512 Detail` vs. `4K` (50 cm)** | [patience-v2-vergleich-2k-4k.webp](bilder/patience-v2-vergleich-2k-4k.webp) | Identischer 50-cm-Ausschnitt auf Kintsugi, roter Platte, Keramik, Ammo-Leiste & Kasten: links `2K+Detail (~12,2 MB UE)`, rechts `4K pur (~42,7 MB UE)` |
| **Reines Graubild ohne Normalen** | [patience-v2-grau.webp](bilder/patience-v2-grau.webp) | Echte Geometrietiefe aller Fugen, Siegelrelief, Kintsugi-Bruch, Schweißnaht, Handstopp & Griffrippen ohne Normalenkarte |
| **Gitternetz schräg links** | [patience-v2-draht.webp](bilder/patience-v2-draht.webp) | Reine Quad-Topologie auf `Patience_Jacket` (0 Boolean-Dreiecksfächer um die 3 Kühlfenster) |
| **Vollfarbige Passprobe `SK_Spare_A01_Gloves` + Watchbill** | [patience-v2-passprobe.webp](bilder/patience-v2-passprobe.webp) | Echte geposte Panzerhandschuhe an `Grip_R`, `Foregrip_L` (orange) & `Foregrip_L - 8 cm` (türkis, `0` Schnitt, `+5,3 mm` Luft) + Watchbill-Schuh (`+2,2 mm`) & `21,15 cm` Bodenfreiheit |

- **Skripte:** [geometry.py](../../art-source/weapons/patience_v2/geometry.py) · [materials.py](../../art-source/weapons/patience_v2/materials.py) · [build_phase2.py](../../art-source/weapons/patience_v2/build_phase2.py)
- **Lokale Sicherungen (nicht im Repo):** `~/.local/share/down-comes-heaven/patience-v2/` (`patience_phase2.blend`, `phase2_report.json`, `textures/T_Patience_{C,N,ORM}_{2048,4096}.png`, `textures/detail/T_Detail_{Metal,Ceramic,Rubber}_512_{N,R}.png`, `export_test/SK_Patience{,_LOD1,_LOD2}.fbx`, `export_test/AS_Patience_{Fire,Reload}.fbx`, `renders/*.png`, `cc0/`).

```sh
/tmp/jam-blender-run.sh heavy -- blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/weapons/patience_v2/build_phase2.py -- --webp-dir _bmad-output/3d-patience/bilder --stage bake
```

```sh
/tmp/jam-blender-run.sh heavy -- blender -b --factory-startup --threads 6 --python-exit-code 1 -P art-source/weapons/patience_v2/build_phase2.py -- --webp-dir _bmad-output/3d-patience/bilder --stage render --samples 48
```

## 4. Offen benannte Restbeobachtungen

1. **Rote Panzerplatte – Kratzermuster bei 50 cm (`patience-v2-50cm-links`, `-vergleich-2k-4k`):** Die gestreckten hellroten Abrieb-Streifen in der Plattenmitte wirken im 2-m- und Hero-Abstand stimmig als Lackabrieb, im 50-cm-Ausschnitt aber etwas grafisch-flächig (falls gewünscht beim Final-Export mit feinerer Kratzermaske weiter beruhigbar).
2. **`story_marks = [7, 8]` am Kolben (`patience-v2-hero`):** Geometrisch sauber als `7 + 8` Kerben vorhanden; im AO-Bake verdunkelt der schmale Zwischenraum um die 15 Feinschlitze optisch etwas stark.
3. **`MagTarget`-Höhenversatz (`+9,29 cm`):** Durch den flachen, eng anliegenden Munitionskasten (`Z_min = -8,85 cm`, `21,15 cm` Watchbill-Bodenfreiheit) liegt der unveränderte Referenz-Socket `MagTarget (19,42; 0; -18,14)` entsprechend `9,29 cm` unterhalb der Kastenunterkante (kollisionsfrei; bei der späteren Einbindung von Reload-Greifzielen beachten).

## 5. Nächster Schritt

Abnahme dieser Korrekturrunde (`Rev 2`) durch **Jam: 3D-Leitung** und Vorlage bei **Main**. Erst nach ausdrücklicher Freigabe: finaler Export (`SK_Patience.fbx`, `LOD1`, `LOD2`, `AS_Patience_Fire.fbx`, `AS_Patience_Reload.fbx`, `2K`-Karten + gemeinsame `512er` Detailkarten, aktualisierte `Patience.json` mit unveränderten 8 Knochen / 11 Sockets / Zeitmarken) nach `art-source/export/patience/`.
