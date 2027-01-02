# Schrotflinte („04 Schleuse“ / „Door Opener“) · Übergabe Phase 2 · Korrekturrunde 1

Stand: 2. Januar 2027 · Branch: `jam/3d-schrotflinte`  
Prüfstelle: **Jam: 3D-Leitung** · Zugehörige Unterlagen: [vorbereitung.md](vorbereitung.md) · [ki-und-assets.md](ki-und-assets.md) · [schleuse_v2_materialien.json](schleuse_v2_materialien.json) · [schleuse_v2_rueckimport.json](schleuse_v2_rueckimport.json)  
Skripte: [geometrie.py](../../art-source/weapons/schleuse_v2/geometrie.py) · [bauen_und_backen.py](../../art-source/weapons/schleuse_v2/bauen_und_backen.py)

## 1. Status & Ergebnis Korrekturrunde 1

- **Stand:** Alle **4 Pflichtpunkte der 3D-Leitung** aus der Sichtprüfung von `89c52cf4` sind vollständig behoben, zusätzlich sind **`LOD1` (`24.388` Tris)** und **`LOD2` (`11.123` Tris)** direkt miterzeugt und im Leer-Szenen-FBX-Rückimport geprüft. Alle **9 Prüfbilder in voller Auflösung (1920 × 1080)** wurden einzeln pixelgenau (insbesondere 50 cm links/rechts auf 0 Back-Schmierer und 0 UV-Rand-Überlauf) gesichtet.
- **Unverändert gelassen:** `art-source/export/schleuse/` blieb wie vorgegeben komplett unangetastet. Silhouette, Zwillingsläufe mit Breacher-Kronen, reines Quad-Hitzeschild, geschlossener Magazinschacht mit Ladeklappe, Verschluss-Innenleben, gerundeter Kolben/Griff, 8 Knochen / 9 Meshes / 13 Sockets, Zeitmarken (`Fire` 19 / `Reload` 73 Bilder, `pump_travel_cm = 3,35 cm`), Handschuh-Passprobe (`SK_Spare_A01_Gloves.fbx`) und der **gespaltene Pfeil im Messing-Kult-Medaillon** blieben exakt erhalten.
- **Lokale Sicherung außerhalb des Repos:** Hochmodell/Spielnetz/LOD1/LOD2 (`.blend`), 2K-Hauptkarten (`T_Schleuse_C/N/ORM.png`), 3 gemeinsame `512 px`-Detailkarten (`T_Detail_{Metal,Ceramic,Polymer}_NR.png`), Test-FBXs (`SK_Schleuse_v2.fbx`, `_LOD1`, `_LOD2`, `AS_Schleuse_Fire/Reload.fbx`) und unkomprimierte 1920×1080-PNG-Originale liegen unter `~/.local/share/down-comes-heaven/schrotflinte-v2/`. Die frühere `CT`-Karte wurde entfernt.

## 2. Abhakliste der 4 Pflichtpunkte aus Korrekturrunde 1

| # | Pflichtpunkt (3D-Leitung) | Umsetzung (`geometrie.py` / `bauen_und_backen.py`) | Nachweis |
| --- | --- | --- | --- |
| 1 | **Back-/Cage-Schmierer & Doppelbilder restlos beseitigen** | Face-Area Weighted Normals (`weight=50, keep_sharp=True`) gegen schräge Flächennormalen; **21 strikt isolierte Bake-Gruppen (`bake_grp`)** trennen Schutzplatten, Torx-Schrauben/Passstifte, Kult-Medaillon/Displayrahmen, Abzugsbügel, Pistolengriff, Schweißnähte, Hitzeschild, Verschluss und Auszieherkralle mit engem konstantem Käfig (`0,022 cm`); `24`-Sample-Self-AO ohne Käfig-Versatz; Backen mit `margin=0` + kollisionsfreier Alpha-0-Hintergrund-Dilatation (0 Cross-Island-Bleed). **Ergebnis: 0 Geisterabdrücke, 0 Schmierer, 0 Zackennaht am Abzugsbügel.** | [detail-50cm-links-hdri](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp), [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp), [pump-hinten-hdri](bilder/schrotflinte-v2-pump-hinten-hdri.webp) |
| 2 | **Linke Gehäuseplatte aufräumen & Wangenauflage entspiegeln** | Schwarzes Dummy-Rechteck (`seal_pad`) und leere Tasche über dem linken 6-Schuss-Display entfernt; ersetzt durch ruhige, flächige Serviceplatte mit feiner horizontaler Wartungsnut + zwei bündigen Passstiften (`Seal`-Socket weiter `0,00 cm` bündig), sodass Munitionsbalken und gespaltener Messing-Pfeil im Kult-Medaillon klar führen. Wangenauflage (`bake_grp=21`) als extra matte Keramik (`R ≈ 0,85`, `M = 0`, `Specular = 0,24`) komplett entspiegelt — brennt im Streiflicht nicht mehr aus. | [detail-50cm-links-hdri](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp), [links-hdri](bilder/schrotflinte-v2-links-hdri.webp), [gesamt-hdri](bilder/schrotflinte-v2-gesamt-hdri.webp) |
| 3 | **Echter Helldivers-2-Gebrauch & scharfer Pumpgriff** | Pumpgriff auf 6-Stationen-Rippenprofil mit klarer Fase und weichem Auslauf geschärft + live kachelnde `512 px`-Polymer-Detailkarte (`T_Detail_Polymer_NR.png`) + Handabrieb auf Rippenkämmen (`X = 20..30,5 cm`) gegen staubige Täler (kein Knete-/Schaumstoff-Look mehr). Feines Metallkorn (`T_Detail_Metal_NR.png`), trockener Kantenabrieb, Schmauch/Ruß an Breacher-Mündungen **und** vorderen Hitzeschild-Schlitzen, dunkles Waffenöl an Verschluss/Action Bars/Ladeschacht, gebürstetes gealtertes Messing ohne Spiegelglanz (`R = 0,563`) und saubere matte Medaillon-Mulde ohne Rauschpunkte. | [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp), [detail-50cm-links-hdri](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp), [gesamt-hdri](bilder/schrotflinte-v2-gesamt-hdri.webp) |
| 4 | **UV-Belegung `>= 60 %`, `2048 px` + `512 px`-Detailkarten (ohne CT), Budget `<= 6–8 MB` + `LOD1`/`LOD2`** | SLIM (`MINIMUM_STRETCH`) mit Fasen-/Material-Nähten + Hero-Texel-Priorität (Pumpgriff `+115 %`, Seitenplatten `+38 %`) + `CONCAVE`-Packen → **`63,06 %` UV-Belegung**, **`0` Überlappungen**, **`0` flache UV-Dreiecke**, **`0` OOB-UVs**. `CT`-Karte entfernt; Umstellung auf `2048 px` (`C`, `N`, `ORM`) + 3 gemeinsame kachelnde `512 px`-Detailkarten (live in den 50-cm-HDRI-Bildern nachgewiesen). Geschätztes gepacktes UE-5.9-Gesamtbudget inkl. LODs & Detailkarten: **`~7,05 MB`**. `LOD1` (`24.388` Tris) & `LOD2` (`11.123` Tris) komplett rückimportgeprüft. | [schleuse_v2_materialien.json](schleuse_v2_materialien.json), [schleuse_v2_rueckimport.json](schleuse_v2_rueckimport.json), [detail-50cm-rechts-hdri](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp) |

## 3. Prüfbilder (volle Auflösung 1920 × 1080, WebP ohne Metadaten)

- **HDRI-Gesamt & Spielabstand (2048 px + live 512 px Detailkarten):**
  - [Gesamt schräg rechts (HDRI)](bilder/schrotflinte-v2-gesamt-hdri.webp)
  - [Gesamt schräg links (HDRI: aufgeräumte Platte, Kult-Siegel, 12ga-Patronen, Breacher)](bilder/schrotflinte-v2-links-hdri.webp)
  - [2-m-Spielabstand (HDRI)](bilder/schrotflinte-v2-2m-hdri.webp)
- **HDRI-Nahaufnahmen (50 cm) & Mechanik (Nachweis 0 Schmierer & 2K+512-Schärfe):**
  - [50-cm-Detail rechts (HDRI: scharfer Pumpgriff, Verschluss, Auszieher, geschlossener Schacht, Abzugsbügel)](bilder/schrotflinte-v2-detail-50cm-rechts-hdri.webp)
  - [50-cm-Detail links (HDRI: saubere Torx-Schrauben, aufgeräumte Serviceplatte, gebürstetes Kult-Medaillon, Display)](bilder/schrotflinte-v2-detail-50cm-links-hdri.webp)
  - [Pumpstellung ganz hinten `-3,35 cm` (HDRI: geöffneter Verschluss, Patronenkammer, Action Bars)](bilder/schrotflinte-v2-pump-hinten-hdri.webp)
- **Geometrie- & Topologie-Nachweis (OHNE Normalenkarte):**
  - [Graubild rechts ohne Normalenkarte](bilder/schrotflinte-v2-grau-ohne-normalen.webp)
  - [Graubild links ohne Normalenkarte](bilder/schrotflinte-v2-grau-links-ohne-normalen.webp)
  - [Gitternetz Spielmodell (inkl. Quad-Hitzeschild & geschärfte Pumprippen)](bilder/schrotflinte-v2-draht.webp)

## 4. Messwerte, LOD-Kette & FBX-Rückimportprüfung (`schleuse_v2_rueckimport.json`)

| Prüfung | Messwert | Vorgabe | Urteil |
| --- | --- | --- | --- |
| Hochmodell / `LOD0` (Quelle / FBX) | `113.164` / `53.071` / **`53.054`** Dreiecke | `50.000–80.000` Dreiecke | OK |
| `LOD1` / `LOD2` (FBX-Rückimport) | **`24.388`** Tris (`940 KB` FBX) / **`11.123`** Tris (`576 KB` FBX), je `8` Knochen, `9` Meshes, `0` flache UVs | Saubere LOD-Kette ohne UV-/Skinning-Bruch | OK |
| UV-Audit (`SLIM` + `CONCAVE`) | **`63,06 %` Belegung**, **`0` Überlappungen**, **`0` flache UV-Dreiecke**, **`0` OOB-UVs** | `>= 60 %`, `0` Überlappungen, `0` flach | OK |
| Außenmaße UE (`ue_bounds_cm`) | `min [-33,64; -5,145; -11,12]`, `max [51,00; 4,779; 11,04]` (`84,64 × 9,92 × 22,16 cm`) | innerhalb `pickup_collision` | OK (`true`) |
| Repetierweg (`bolt`, 25 Stellungen `0..-3,35 cm`) | **`0` Überschneidungen**, Vorderschaft hinten `15,40 → 12,05 cm` (`+0,33 cm` zur Kassette) | 0 Überschneidungen | OK |
| Panzerhandschuh-Abzugsbügel (`SK_Spare_A01_Gloves.fbx`) | Innen `6,80 × 4,97 cm` (`3,20 cm` vor Abzug) → `+1,307 cm` über `index_02_r`, `+0,300..+1,161 cm` vor `index_03_r` | Freigängig mit Panzerhandschuh | OK (`true`) |
| FBX-Rückimport (leere Blender-Szene) | `SK_Schleuse_v2.fbx` `2,04 MB`, `8` Knochen, `9` Meshes, `8` Materialplätze, **`0` eingebettete Bildpfade** | Sauberer Rückimport ohne Pfade | OK |
| Animations-Rückimport (`Fire` / `Reload`) | `Fire`: `19` Bilder (`-3,3349 cm`, `77 KB`); `Reload`: `73` Bilder (`-3,3201 cm`, `99 KB`) | Exakte Zeitmarken & Hub | OK |
| Speicherbudget (`2048 px` C/N/ORM + `3× 512 px` Detail, ohne CT) | Geschätzt **`~7,05 MB`** gepackt in UE 5.9 (`5,5 MB` 2K-Oodle-BC + `0,45 MB` gemeinsame Detailkarten + `1,1 MB` LOD0–2) | `<= 6–8 MB` gepackt | OK |

## 5. Werkstoff-Messwerte (`schleuse_v2_materialien.json`, 2048 px + 512 px Detailkarten)

| Werkstoff | Gemessene 2K-Werte (Rauheit / Metall / AO) | Detailkarte (512 px, Tile) | Visueller Befund in 50 cm & 2 m |
| --- | --- | --- | --- |
| `M_Schleuse_SteelDark` | `R = 0,555` · `M = 0,750` · `AO = 0,351` | `T_Detail_Metal_NR` (`18×`) | Gebrauchter parkerisierter Waffenstahl mit feinem Korn, trockenem Kantenabrieb und Schmauch/Ruß an Breacher-Kronen & vorderen Hitzeschild-Schlitzen; saubere tiefmatte Medaillon-Mulde. |
| `M_Schleuse_SteelRaw` | `R = 0,320` · `M = 0,808` · `AO = 0,260` | `T_Detail_Metal_NR` (`22×`) | Längsgebürsteter Funktionsstahl mit dunklem Waffenöl-Kontrast an Verschluss, Action Bars, Kammer und Ladeklappe. |
| `M_Schleuse_PlateIvory` | `R = 0,763` · `M = 0,037` · `AO = 0,622` | `T_Detail_Ceramic_NR` (`16×`) | Ruhige matte Keramikplatten im Spare-A01-Stil ohne Geisterbilder/Schmierer; Wangenauflage extra matt (`R ≈ 0,85`, `M = 0`) ohne Ausbrennen. |
| `M_Schleuse_Polymer` | `R = 0,804` · `M = 0,000` · `AO = 0,555` | `T_Detail_Polymer_NR` (`24×`) | Scharfe genarbte Polymer-Oberfläche am Pumpgriff und Kolben mit abgeriebenen Rippenkämmen gegen staubige Täler. |
| `M_Schleuse_Rubber` | `R = 0,901` · `M = 0,000` · `AO = 0,490` | `T_Detail_Polymer_NR` (`28×`) | Sehr stumpfes körniges Tiefschwarz-Gummi an Schaftkappe und Griff-Einlagen. |
| `M_Schleuse_Brass` | `R = 0,563` · `M = 0,761` · `AO = 0,381` | `T_Detail_Metal_NR` (`20×`) | Gebürstetes gealtertes Messing ohne Spiegelglanz am gespaltenen Pfeil-Medaillon, Laufspannringen und Patronenböden. |
| `M_Schleuse_ShellRed` | `R = 0,656` · `M = 0,000` · `AO = 0,250` | `T_Detail_Polymer_NR` (`18×`) | Matte gerippte 12ga-Hülsen mit leichtem Gebrauch, strikt nichtmetallisch. |
| `M_Ammo_Schleuse` | `Fill = 5/6` (`UV0.x < Fill`), emissiv | — | 6 klar getrennte Segmente hinter tiefem Rahmen beidseitig ablesbar. |

## 6. Offen benannte Restpunkte (ehrlicher Befund)

1. **Hauchfeine Diagonal-Kante oben rechts neben dem Medaillon (`detail-50cm-links`):** Rechts oberhalb des Messing-Medaillons (auf dem Weg zur oberen hinteren Torx-Schraube) zeigt das 50-cm-Nahbild eine sehr feine, ~2 px schmale helle Diagonal-Linie an der Übergangskante zweier Dreiecke rund um die runde Medaillon-Aussparung; bei normalem Abstand unsichtbar, in 50 cm Nahaufnahme bei genauem Hinsehen erkennbar.
2. **Echte Engine-Packgröße & Detailkarten-Bewegungstest in Unreal 5.9 stehen noch aus:** Die gepackte Größe (`~7,05 MB`) ist aus den realen 2K-BC1/BC5- und FBX-Größen berechnet; nach Freigabe und Engine-Import müssen echte `.uasset`/`.ubulk`-Pak-Größe sowie Flimmerfreiheit der 512-px-Detailkarten zwischen 50 cm und 2 m in Unreal 5.9 geprüft werden.
3. **Dynamische Zielhaltung mit Panzerhandschuh live im Spiel:** Abzugsbügel (`fits_armored_glove: true`) und `-6 cm`-Greifzone sind statisch gegen `SK_Spare_A01_Gloves.fbx` verifiziert (durch die geschärften Pumprippen `0,33 cm` an `Foregrip_L` bzw. `0,41 cm` bei `-6 cm`); die finale Finger-/Handlage in Bewegung folgt nach Freigabe zusammen mit der C++-Zielhaltung.

## 7. Nächster Schritt

Warten auf Sichtprüfung und Freigabe durch **Jam: 3D-Leitung** (und anschließende Vorlage bei Main). Erst nach ausdrücklicher Freigabe: Export nach `art-source/export/schleuse/` (`SK_Schleuse.fbx`, optional `LOD1`/`LOD2`, `AS_Schleuse_Fire.fbx`, `AS_Schleuse_Reload.fbx`, `2048 px`-Karten + gemeinsame `512 px`-Detailkarten).
