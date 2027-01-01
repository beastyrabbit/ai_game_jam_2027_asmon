# Importtest-Bericht (Auftrag 6a)

Modus: **Unreal 5.9 Headless Import**

| Eintrag | Quelle | Typ | Geaenderte Assets | Status |
| --- | --- | --- | ---: | --- |
| `beetle_runner` | `origin/jam/modelle@fce1c47` | `skeletal_character` | 0 | **OK** |
| `world_assets` | `origin/jam/welt@3a31fdb` | `world_bundle` | 0 | **MISMATCH** |
| `world_plants` | `origin/jam/pflanzen@3cf786c` | `plant_library` | 0 | **OK** |
| `schirmbaum_1800_whole` | `origin/jam/pflanzen@3cf786c` | `static_mesh` | 0 | **OK** |
| `schirmbaum_1800_kit` | `origin/jam/pflanzen@3cf786c` | `modular_kit` | 0 | **OK** |

## Laeufer (Beetle Runner) (`beetle_runner`)

### Skelett-Modell und Detailstufen

| Pruefpunkt | Soll (aus JSON) | Ist (Unreal) |
| --- | --- | --- |
| Knochen | 51 | 51 |
| Wurzelknochen | `root` | `root` |
| Masse cm (X x Y x Z) | siehe stand.md | [273.2, 261.1, 170.7] (min Z: 0.27) |
| LOD0 Dreiecke | 26436 | 26436 |
| LOD1 Dreiecke | 10999 | 10999 |
| LOD2 Dreiecke | 4500 | 4500 |
| LOD3 Dreiecke | 1358 | 1358 |

### Bewegungen

| Clip | Frames Soll | Frames Ist | FPS Soll / Ist | Tempo cm/s (Soll) | Additiv-Maske | Status |
| --- | ---: | ---: | --- | ---: | --- | --- |
| `Idle` | 144 | 144 | 30 / 30.0 | 0 | - | OK |
| `Walk` | 28 | 28 | 30 / 30.0 | 107 | - | OK |
| `Run` | 14 | 14 | 30 / 30.0 | 492 | - | OK |
| `ChargeRun` | 12 | 12 | 30 / 30.0 | 656 | - | OK |
| `ChargeWarn` | 24 | 24 | 30 / 30.0 | 0 | - | OK |
| `AttackLunge` | 26 | 26 | 30 / 30.0 | 0 | - | OK |
| `HitFront` | 12 | 12 | 30 / 30.0 | 0 | - | OK |
| `HitLeft` | 12 | 12 | 30 / 30.0 | 0 | - | OK |
| `HitRight` | 12 | 12 | 30 / 30.0 | 0 | - | OK |
| `Stagger` | 30 | 30 | 30 / 30.0 | 0 | - | OK |
| `Death` | 45 | 45 | 30 / 30.0 | 0 | - | OK |
| `Snap` | 26 | 26 | 30 / 30.0 | 0 | tusk_l, tusk_r, jaw | OK |
| `Blink` | 9 | 9 | 30 / 30.0 | 0 | lid_l, lid_r | OK |

### Abgebrochene Teile

| Teil | Dreiecke Soll | Dreiecke Ist | Drehpunkt cm (Soll) | Status |
| --- | ---: | ---: | --- | --- |
| `front_leg_l` | 1300 | 1300 | [35.0, 44.0, 44.0] | OK |
| `front_leg_r` | 1300 | 1300 | [35.0, -44.0, 44.0] | OK |
| `mid_leg_l` | 1300 | 1300 | [-10.0, 32.0, 46.0] | OK |
| `mid_leg_r` | 1300 | 1300 | [-10.0, -32.0, 46.0] | OK |
| `rear_leg_l` | 1300 | 1300 | [-55.0, 27.0, 49.0] | OK |
| `rear_leg_r` | 1300 | 1300 | [-55.0, -27.0, 49.0] | OK |
| `vane_l` | 1748 | 1748 | [34.0, 20.0, 58.0] | OK |
| `vane_r` | 1748 | 1748 | [34.0, -20.0, 58.0] | OK |

### Texturen

| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |
| --- | --- | --- | --- | --- | --- |
| `T_Beetle_D` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `T_Beetle_N` | `normal` | False / False | False / False | [32, 32] | OK |
| `T_Beetle_ORE` | `mask_linear` | False / False | False / False | [32, 32] | OK |

## Echte Welt (160 Spiel-FBX, 42 gemeinsame Materialien, 18 Texturen) (`world_assets`)

| Modell | LODs Soll / Ist | Dreiecke Soll | Dreiecke Ist | Kollision Soll / Ist | Hoehe cm Soll / Ist | Status |
| --- | --- | --- | --- | --- | --- | --- |
| `SM_Bastion_Bolzen` | 3 / 3 | [272, 272, 56] | [272, 272, 56] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Deckung` | 3 / 3 | [1376, 704, 144] | [1376, 704, 144] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Delle` | 3 / 3 | [1084, 556, 292] | [1084, 556, 292] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Fahrspur` | 3 / 3 | [5496, 3336, 312] | [5496, 3336, 312] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Flicken` | 3 / 3 | [3196, 1084, 252] | [3196, 1084, 252] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Fluegel` | 3 / 3 | [2656, 832, 240] | [2656, 832, 240] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Glocke` | 3 / 3 | [2854, 1558, 910] | [2854, 1558, 910] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Gras` | 3 / 3 | [742, 322, 98] | [742, 322, 98] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Kloeppel` | 3 / 3 | [188, 116, 80] | [188, 116, 80] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Laufspur` | 3 / 3 | [3400, 832, 168] | [3400, 832, 168] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Leiter` | 3 / 3 | [980, 548, 420] | [980, 548, 420] | 2 / 2 | 0 / n/a | OK |
| `SM_Bastion_Mauer` | 3 / 3 | [1276, 156, 156] | [1276, 156, 156] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Pfuetze` | 3 / 3 | [1416, 696, 112] | [1416, 696, 112] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Schrift` | 3 / 3 | [668, 572, 492] | [668, 572, 492] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Tragwerk` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Turm` | 3 / 3 | [1200, 1200, 336] | [1200, 1200, 336] | 4 / 4 | 0 / n/a | OK |
| `SM_Bastion_Wellblech` | 3 / 3 | [420, 420, 420] | [420, 420, 420] | 1 / 1 | 0 / n/a | OK |
| `SM_Bastion_Zeichen` | 3 / 3 | [3184, 2092, 1484] | [3184, 2092, 1484] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Befall` | 3 / 3 | [1248, 384, 132] | [1248, 384, 132] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Blasen` | 3 / 3 | [1000, 320, 144] | [1000, 320, 144] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Blattpilz` | 3 / 3 | [904, 232, 136] | [904, 232, 136] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Bruchsaum` | 3 / 3 | [844, 428, 236] | [844, 428, 236] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Brutbelag` | 3 / 3 | [1622, 646, 180] | [1622, 646, 180] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Deckenkappe` | 3 / 3 | [580, 292, 148] | [580, 292, 148] | 18 / 18 | 0 / n/a | OK |
| `SM_Brut_Deckungsfels` | 3 / 3 | [23140, 7508, 3668] | [23140, 7508, 3668] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Durchlass` | 3 / 3 | [224, 128, 80] | [224, 128, 80] | 4 / 4 | 0 / n/a | OK |
| `SM_Brut_Ei` | 3 / 3 | [7944, 1818, 584] | [7944, 1818, 584] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Eigruppe` | 3 / 3 | [56920, 13340, 4132] | [56920, 13340, 4132] | 6 / 6 | 0 / n/a | OK |
| `SM_Brut_Gewoelberippe` | 3 / 3 | [2412, 1260, 684] | [2412, 1260, 684] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Harzfaeden` | 3 / 3 | [2548, 892, 476] | [2548, 892, 476] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Haut` | 3 / 3 | [1532, 376, 152] | [1532, 376, 152] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Hoehlenwand` | 3 / 3 | [200, 104, 56] | [200, 104, 56] | 2 / 2 | 0 / n/a | OK |
| `SM_Brut_Nestboden` | 3 / 3 | [4716, 1020, 292] | [4716, 1020, 292] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Nestgalerie` | 3 / 3 | [300, 156, 84] | [300, 156, 84] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Nische` | 3 / 3 | [48, 48, 48] | [48, 48, 48] | 4 / 4 | 0 / n/a | OK |
| `SM_Brut_Ringbruch` | 3 / 3 | [4984, 2184, 1340] | [4984, 2184, 1340] | 6 / 6 | 0 / n/a | OK |
| `SM_Brut_Strang1` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Strang2` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Strang3` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Strang4` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Strang5` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Strang6` | 3 / 3 | [2542, 558, 116] | [2542, 558, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Wandwulst` | 3 / 3 | [4204, 1380, 396] | [4204, 1380, 396] | 1 / 1 | 0 / n/a | OK |
| `SM_Brut_Wurzelbogen` | 3 / 3 | [4404, 1488, 600] | [4404, 1488, 600] | 3 / 3 | 0 / n/a | OK |
| `SM_Cult_Bank` | 3 / 3 | [564, 276, 36] | [564, 276, 36] | 3 / 3 | 0 / n/a | OK |
| `SM_Cult_Energieblock` | 3 / 3 | [15952, 5612, 1052] | [15824, 5612, 1052] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Cult_Gelenkfuss` | 3 / 3 | [1340, 668, 108] | [1340, 668, 108] | 2 / 2 | 0 / n/a | OK |
| `SM_Cult_Geruest` | 3 / 3 | [3120, 1320, 96] | [3120, 1320, 96] | 3 / 3 | 0 / n/a | OK |
| `SM_Cult_Geschuetzsockel` | 3 / 3 | [56682, 17874, 2940] | [56682, 17874, 2940] | 7 / 7 | 0 / n/a | OK |
| `SM_Cult_Horn` | 3 / 3 | [2792, 560, 220] | [2792, 560, 220] | 1 / 1 | 0 / n/a | OK |
| `SM_Cult_Kabel` | 3 / 3 | [3308, 1076, 328] | [3308, 1076, 328] | 2 / 2 | 0 / n/a | OK |
| `SM_Cult_Kartentisch` | 3 / 3 | [7920, 3024, 592] | [7920, 3024, 592] | 1 / 1 | 0 / n/a | OK |
| `SM_Cult_Kerzenbrett` | 3 / 3 | [1896, 960, 152] | [1840, 960, 152] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Cult_Kiste` | 3 / 3 | [15952, 5612, 1052] | [15824, 5612, 1052] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Cult_Minute` | 3 / 3 | [728, 320, 84] | [720, 320, 84] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Cult_Panzerplatte` | 3 / 3 | [3752, 1376, 240] | [3752, 1376, 240] | 1 / 1 | 0 / n/a | OK |
| `SM_Cult_Plane` | 3 / 3 | [64616, 31736, 3016] | [64616, 31736, 3016] | 4 / 4 | 0 / n/a | OK |
| `SM_Cult_Schrein` | 3 / 3 | [2640, 1104, 288] | [2640, 1104, 288] | 3 / 3 | 0 / n/a | OK |
| `SM_Cult_Stunde` | 3 / 3 | [728, 320, 84] | [720, 320, 84] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Cult_Zifferblatt` | 3 / 3 | [32142, 13458, 2628] | [32142, 13458, 2628] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Bett` | 3 / 3 | [892, 508, 252] | [892, 508, 252] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Bodenplatte` | 3 / 3 | [4796, 2492, 956] | [4796, 2492, 956] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Briefstapel` | 3 / 3 | [168, 96, 60] | [168, 96, 60] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Bruchlippe` | 3 / 3 | [510, 354, 244] | [510, 354, 244] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Bruchrand` | 3 / 3 | [610, 358, 168] | [610, 358, 168] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Bruchsteg` | 3 / 3 | [986, 542, 192] | [986, 542, 192] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Deckenkranz` | 3 / 3 | [3860, 1940, 980] | [3860, 1940, 980] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Feuchte` | 3 / 3 | [752, 368, 176] | [752, 368, 176] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Gesuche` | 3 / 3 | [13140, 4068, 2556] | [13140, 4068, 2556] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Hallenbogen` | 3 / 3 | [4572, 1740, 340] | [4572, 1740, 340] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Matratze` | 3 / 3 | [588, 300, 60] | [588, 300, 60] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Rammstuetze` | 3 / 3 | [10016, 5136, 1736] | [10016, 5136, 1736] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Schacht` | 3 / 3 | [2024, 1064, 584] | [2024, 1064, 584] | 4 / 4 | 0 / n/a | OK |
| `SM_Descent_Schrammen` | 3 / 3 | [1400, 416, 112] | [1400, 416, 112] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Spind` | 3 / 3 | [1160, 776, 456] | [1160, 776, 456] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Stiefel` | 3 / 3 | [1180, 676, 296] | [1180, 676, 296] | 1 / 1 | 0 / n/a | OK |
| `SM_Descent_Torbogen` | 3 / 3 | [4608, 1776, 376] | [4608, 1776, 376] | 3 / 3 | 0 / n/a | OK |
| `SM_Hoch_Absatz` | 3 / 3 | [914, 446, 284] | [914, 446, 284] | 5 / 5 | 0 / n/a | OK |
| `SM_Hoch_Absturz` | 3 / 3 | [9692, 4164, 1256] | [9692, 4164, 1256] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Boden` | 3 / 3 | [268, 268, 92] | [268, 268, 92] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Bogenwand` | 3 / 3 | [644, 404, 188] | [644, 404, 188] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Bruch` | 3 / 3 | [9256, 2624, 352] | [9256, 2624, 352] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Bruchboden` | 3 / 3 | [652, 396, 396] | [652, 396, 396] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Dachschale` | 3 / 3 | [200, 104, 56] | [200, 104, 56] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Galerie` | 3 / 3 | [854, 386, 224] | [854, 386, 224] | 4 / 4 | 0 / n/a | OK |
| `SM_Hoch_GalerieOffen` | 3 / 3 | [630, 258, 144] | [630, 258, 144] | 3 / 3 | 0 / n/a | OK |
| `SM_Hoch_Gewoelbe` | 3 / 3 | [828, 444, 252] | [828, 444, 252] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Harz` | 3 / 3 | [1244, 584, 232] | [1244, 584, 232] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Leuchte` | 3 / 3 | [1252, 676, 388] | [1252, 676, 388] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Lichtrippe` | 3 / 3 | [9256, 808, 320] | [9256, 808, 320] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Ring` | 3 / 3 | [584, 392, 116] | [584, 392, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_RingAussen` | 3 / 3 | [584, 392, 116] | [584, 392, 116] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Rippe` | 3 / 3 | [9256, 808, 320] | [9256, 808, 320] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Schale` | 3 / 3 | [9760, 2712, 388] | [9760, 2712, 388] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Spindel` | 3 / 3 | [9796, 3964, 2228] | [9796, 3964, 2228] | 3 / 3 | 0 / n/a | OK |
| `SM_Hoch_Sturz` | 3 / 3 | [224, 128, 80] | [224, 128, 80] | 3 / 3 | 0 / n/a | OK |
| `SM_Hoch_SturzOben` | 3 / 3 | [324, 180, 108] | [324, 180, 108] | 4 / 4 | 0 / n/a | OK |
| `SM_Hoch_Torhaelfte` | 3 / 3 | [112, 112, 112] | [112, 112, 112] | 2 / 2 | 0 / n/a | OK |
| `SM_Hoch_Treppe` | 3 / 3 | [16180, 3076, 1564] | [16180, 3076, 1564] | 27 / 27 | 0 / n/a | OK |
| `SM_Hoch_Tuer` | 3 / 3 | [228, 228, 84] | [228, 228, 84] | 1 / 1 | 0 / n/a | OK |
| `SM_Hoch_Wand` | 3 / 3 | [72, 72, 72] | [72, 72, 72] | 1 / 1 | 0 / n/a | OK |
| `SM_Lager_Feldherd` | 3 / 3 | [5560, 2872, 824] | [5560, 2872, 824] | 1 / 1 | 0 / n/a | OK |
| `SM_Lager_Feldlicht` | 3 / 3 | [1284, 564, 196] | [1284, 564, 196] | 1 / 1 | 0 / n/a | OK |
| `SM_Lager_Karte` | 3 / 3 | [4822, 2614, 774] | [4470, 2614, 774] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Lager_Leitungen` | 3 / 3 | [4006, 1438, 522] | [4006, 1438, 522] | 2 / 2 | 0 / n/a | OK |
| `SM_Lager_Spur` | 3 / 3 | [400, 208, 112] | [400, 208, 112] | 1 / 1 | 0 / n/a | OK |
| `SM_Lager_Trage` | 3 / 3 | [1232, 752, 352] | [1232, 752, 352] | 1 / 1 | 0 / n/a | OK |
| `SM_Lager_Werkbank` | 3 / 3 | [4752, 2448, 992] | [4752, 2448, 992] | 3 / 3 | 0 / n/a | OK |
| `SM_Landing_Band` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Blech` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Bodenlicht` | 3 / 3 | [60, 60, 60] | [60, 60, 60] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Bruchspitze` | 3 / 3 | [462, 462, 462] | [462, 462, 462] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Deck` | 3 / 3 | [476, 60, 60] | [476, 60, 60] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Delle` | 3 / 3 | [636, 444, 348] | [636, 444, 348] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Feder` | 3 / 3 | [2932, 1492, 772] | [2932, 1492, 772] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Flicken` | 3 / 3 | [1504, 344, 72] | [1504, 344, 72] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Gitter` | 3 / 3 | [456, 312, 240] | [456, 312, 240] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Grubenrand` | 3 / 3 | [2320, 1168, 592] | [2320, 1168, 592] | 4 / 4 | 0 / n/a | OK |
| `SM_Landing_Halter` | 3 / 3 | [1888, 784, 96] | [1888, 784, 96] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Kante` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Kapsel` | 3 / 3 | [44624, 22724, 9752] | [44624, 22724, 9752] | 18 / 18 | 0 / n/a | OK |
| `SM_Landing_Laub` | 3 / 3 | [952, 420, 112] | [952, 420, 112] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Luke` | 3 / 3 | [5920, 2344, 408] | [5920, 2344, 408] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Mast` | 3 / 3 | [3304, 1960, 840] | [3304, 1960, 840] | 2 / 2 | 0 / n/a | OK |
| `SM_Landing_Oelkanne` | 3 / 3 | [162, 114, 90] | [162, 114, 90] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Rauchfass` | 3 / 3 | [1192, 832, 652] | [1192, 832, 652] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Rinne` | 3 / 3 | [420, 180, 180] | [420, 180, 180] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Schale` | 3 / 3 | [180, 108, 108] | [180, 108, 108] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Schutzwand` | 3 / 3 | [3704, 248, 168] | [3704, 248, 168] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Spitze` | 3 / 3 | [132, 132, 132] | [132, 132, 132] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Strasse` | 3 / 3 | [468, 468, 108] | [468, 468, 108] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Ufer` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Unterstand` | 3 / 3 | [1968, 996, 700] | [1968, 996, 700] | 5 / 5 | 0 / n/a | OK |
| `SM_Landing_Wasser` | 3 / 3 | [12, 12, 12] | [12, 12, 12] | 1 / 1 | 0 / n/a | OK |
| `SM_Landing_Werkzeugkasten` | 3 / 3 | [1752, 888, 168] | [1752, 888, 168] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Aggregat` | 3 / 3 | [1544, 900, 804] | [1544, 900, 804] | 3 / 3 | 0 / n/a | OK |
| `SM_Quartier_Bettrolle` | 3 / 3 | [1084, 196, 148] | [1084, 196, 148] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Buendel` | 3 / 3 | [268, 172, 172] | [268, 172, 172] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Depot` | 3 / 3 | [308, 184, 184] | [308, 184, 184] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Esstisch` | 3 / 3 | [1004, 684, 540] | [1004, 684, 540] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Fass` | 3 / 3 | [732, 396, 228] | [732, 396, 228] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Funk` | 3 / 3 | [2208, 688, 304] | [2208, 688, 304] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Kerzen` | 3 / 3 | [2120, 1184, 376] | [2064, 1184, 376] | 1 / 1 | 0 / n/a | MISMATCH |
| `SM_Quartier_Kessel` | 3 / 3 | [1056, 720, 552] | [1056, 720, 552] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Koffer` | 3 / 3 | [308, 184, 184] | [308, 184, 184] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Kran` | 3 / 3 | [878, 590, 590] | [878, 590, 590] | 4 / 4 | 0 / n/a | OK |
| `SM_Quartier_Netz` | 3 / 3 | [1714, 1714, 1714] | [1714, 1714, 1714] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Sack` | 3 / 3 | [220, 148, 112] | [220, 148, 112] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Schubkarre` | 3 / 3 | [436, 388, 364] | [436, 388, 364] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Vorhang` | 3 / 3 | [4744, 1528, 568] | [4744, 1528, 568] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Vorrat` | 3 / 3 | [308, 184, 184] | [308, 184, 184] | 1 / 1 | 0 / n/a | OK |
| `SM_Quartier_Waesche` | 3 / 3 | [2626, 1126, 586] | [2626, 1126, 586] | 1 / 1 | 0 / n/a | OK |
| `SM_Raeumer_Gebet` | 3 / 3 | [1620, 1176, 184] | [1620, 1176, 184] | 1 / 1 | 0 / n/a | OK |
| `SM_Raeumer_Hubarm` | 3 / 3 | [3604, 2212, 1284] | [3604, 2212, 1284] | 1 / 1 | 0 / n/a | OK |
| `SM_Raeumer_Kabine` | 3 / 3 | [12388, 4540, 1388] | [12388, 4540, 1388] | 3 / 3 | 0 / n/a | OK |
| `SM_Raeumer_Kettenglied` | 3 / 3 | [400, 224, 144] | [400, 224, 144] | 1 / 1 | 0 / n/a | OK |
| `SM_Raeumer_Laufwerk` | 3 / 3 | [15148, 7372, 2300] | [15148, 7372, 2300] | 5 / 3 | 0 / n/a | MISMATCH |
| `SM_Raeumer_Motor` | 3 / 3 | [27836, 13588, 3376] | [27836, 13588, 3376] | 3 / 3 | 0 / n/a | OK |
| `SM_Raeumer_Rahmen` | 3 / 3 | [17684, 6732, 1436] | [17684, 6732, 1436] | 6 / 6 | 0 / n/a | OK |
| `SM_Raeumer_Schild` | 3 / 3 | [25316, 6828, 1876] | [25316, 6828, 1876] | 21 / 21 | 0 / n/a | OK |

### Texturen

| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |
| --- | --- | --- | --- | --- | --- |
| `C_Beton` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `C_Email` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `C_Erde` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `C_Lack` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `C_Stahl` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `C_Stoff` | `diffuse` | True / True | False / False | [32, 32] | OK |
| `H_Beton` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `H_Email` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `H_Erde` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `H_Lack` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `H_Stahl` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `H_Stoff` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `T_Glas` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `T_Harz` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `T_Kante` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `T_Licht` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `T_Rille` | `mask_linear` | False / False | False / False | [32, 32] | OK |
| `Weg` | `diffuse` | True / True | False / False | [32, 32] | OK |

### Abweichungen

- SM_Cult_Energieblock: LOD0 Dreiecke Soll=15952 Ist=15824
- SM_Cult_Kerzenbrett: LOD0 Dreiecke Soll=1896 Ist=1840
- SM_Cult_Kiste: LOD0 Dreiecke Soll=15952 Ist=15824
- SM_Cult_Minute: LOD0 Dreiecke Soll=728 Ist=720
- SM_Cult_Stunde: LOD0 Dreiecke Soll=728 Ist=720
- SM_Lager_Karte: LOD0 Dreiecke Soll=4822 Ist=4470
- SM_Quartier_Kerzen: LOD0 Dreiecke Soll=2120 Ist=2064
- SM_Raeumer_Laufwerk: Kollision Soll=5 Ist=3

## Pflanzen-Bibliothek (Bausteine, Fernformen, A1, Wahrzeichen, Species-Meshes, T_Wetland) (`world_plants`)

| Modell | LODs Soll / Ist | Dreiecke Soll | Dreiecke Ist | Kollision Soll / Ist | Hoehe cm Soll / Ist | Status |
| --- | --- | --- | --- | --- | --- | --- |
| `SM_P_Ast` | 3 / 3 | [32, 20, 14] | [32, 20, 14] | 0 / 0 | 103 / 102.97 | OK |
| `SM_P_Bart` | 3 / 3 | [60, 24, 12] | [60, 24, 12] | 0 / 0 | 0 / 0.0 | OK |
| `SM_P_Blase` | 3 / 3 | [1724, 460, 80] | [1724, 460, 80] | 0 / 0 | 95 / 94.77 | OK |
| `SM_P_Bogen` | 3 / 3 | [302, 128, 60] | [302, 128, 60] | 8 / 8 | 102 / 102.08 | OK |
| `SM_P_Brett` | 3 / 3 | [104, 32, 20] | [104, 32, 20] | 0 / 0 | 23 / 22.92 | OK |
| `SM_P_Faecher` | 3 / 3 | [2890, 220, 72] | [2890, 220, 72] | 0 / 0 | 16 / 16.25 | OK |
| `SM_P_Feder` | 3 / 3 | [532, 56, 28] | [532, 56, 28] | 0 / 0 | 83 / 83.38 | OK |
| `SM_P_Funke` | 3 / 3 | [66, 36, 20] | [66, 36, 20] | 0 / 0 | 90 / 89.64 | OK |
| `SM_P_Glatt` | 3 / 3 | [2560, 110, 20] | [2560, 110, 20] | 1 / 1 | 103 / 102.91 | OK |
| `SM_P_Haken` | 3 / 3 | [590, 176, 60] | [590, 176, 60] | 0 / 0 | 102 / 102.21 | OK |
| `SM_P_Harz` | 3 / 3 | [636, 54, 36] | [636, 54, 36] | 0 / 0 | 0 / 0.0 | OK |
| `SM_P_Kelch` | 3 / 3 | [152, 36, 20] | [152, 36, 20] | 0 / 0 | 64 / 63.93 | OK |
| `SM_P_Knolle` | 3 / 3 | [1112, 284, 76] | [1112, 284, 76] | 1 / 1 | 89 / 89.0 | OK |
| `SM_P_Knospe` | 3 / 3 | [66, 36, 20] | [66, 36, 20] | 0 / 0 | 90 / 89.64 | OK |
| `SM_P_Kriecher` | 3 / 3 | [950, 356, 108] | [950, 356, 108] | 0 / 0 | 24 / 23.53 | OK |
| `SM_P_Lanze` | 3 / 3 | [104, 24, 16] | [104, 24, 16] | 0 / 0 | 64 / 63.73 | OK |
| `SM_P_Loch` | 3 / 3 | [1780, 1068, 328] | [1780, 1068, 328] | 0 / 0 | 82 / 81.7 | OK |
| `SM_P_Mantel` | 3 / 3 | [4266, 742, 190] | [4266, 742, 190] | 0 / 0 | 18 / 18.44 | OK |
| `SM_P_Moos` | 3 / 3 | [2820, 338, 80] | [2820, 338, 80] | 0 / 0 | 62 / 62.44 | OK |
| `SM_P_Pilz` | 3 / 3 | [2368, 688, 86] | [2368, 688, 86] | 0 / 0 | 108 / 108.27 | OK |
| `SM_P_Polster` | 3 / 3 | [66, 36, 20] | [66, 36, 20] | 0 / 0 | 90 / 89.64 | OK |
| `SM_P_Ranke` | 3 / 3 | [1538, 188, 68] | [1538, 188, 68] | 6 / 6 | 102 / 101.94 | OK |
| `SM_P_Ried` | 3 / 3 | [1672, 216, 48] | [1672, 216, 48] | 0 / 0 | 76 / 76.34 | OK |
| `SM_P_Rohr` | 3 / 3 | [873, 229, 75] | [873, 229, 75] | 0 / 0 | 102 / 102.4 | OK |
| `SM_P_Saum` | 3 / 3 | [270, 80, 24] | [270, 80, 24] | 0 / 0 | 26 / 26.42 | OK |
| `SM_P_Schleier` | 3 / 3 | [2508, 360, 60] | [2508, 360, 60] | 0 / 0 | 3 / 2.55 | OK |
| `SM_P_Schlinge` | 3 / 3 | [662, 188, 68] | [662, 188, 68] | 0 / 0 | 95 / 95.47 | OK |
| `SM_P_Schuppe` | 3 / 3 | [500, 64, 16] | [500, 64, 16] | 0 / 0 | 63 / 63.49 | OK |
| `SM_P_Segel` | 3 / 3 | [8520, 428, 130] | [8520, 428, 130] | 0 / 0 | 99 / 98.52 | OK |
| `SM_P_Spinne` | 3 / 3 | [1032, 46, 28] | [1032, 46, 28] | 0 / 0 | 20 / 20.38 | OK |
| `SM_P_Stein` | 3 / 3 | [194, 106, 32] | [194, 106, 32] | 0 / 0 | 128 / 127.76 | OK |
| `SM_P_Stelze` | 3 / 3 | [1776, 110, 64] | [1776, 110, 64] | 3 / 3 | 31 / 30.6 | OK |
| `SM_P_Tellerblatt` | 3 / 3 | [776, 132, 42] | [776, 132, 42] | 0 / 0 | 10 / 10.4 | OK |
| `SM_P_UferRanke` | 3 / 3 | [788, 284, 116] | [788, 284, 116] | 0 / 0 | 31 / 31.49 | OK |
| `SM_P_Welle` | 3 / 3 | [1052, 112, 28] | [1052, 112, 28] | 0 / 0 | 29 / 29.29 | OK |
| `SM_P_Wulst` | 3 / 3 | [4262, 80, 20] | [4262, 80, 20] | 1 / 1 | 103 / 102.91 | OK |
| `SM_P_Zweig` | 3 / 3 | [404, 80, 28] | [404, 80, 28] | 0 / 0 | 105 / 104.59 | OK |
| `SM_F_Blasenbusch` | 1 / 1 | [1106] | [1106] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Funkenmoos` | 1 / 1 | [588] | [588] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Haengekelch` | 1 / 1 | [704] | [704] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Hohlstamm` | 1 / 1 | [1258] | [1258] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Kriechwurzel` | 1 / 1 | [142] | [142] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Lochstein` | 1 / 1 | [344] | [344] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Netzbogen` | 1 / 1 | [632] | [632] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Roehrenhorst` | 1 / 1 | [866] | [866] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Rosette` | 1 / 1 | [144] | [144] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Rostkonsole` | 1 / 1 | [764] | [764] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Saegefaecher` | 1 / 1 | [96] | [96] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schieferbruch` | 1 / 1 | [160] | [160] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schirmbaum` | 1 / 1 | [210] | [210] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schleierbaum` | 1 / 1 | [1132] | [1132] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schlingenbusch` | 1 / 1 | [1326] | [1326] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schuppenbusch` | 1 / 1 | [230] | [230] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Schwimmteller` | 1 / 1 | [322] | [322] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Segelbaum` | 1 / 1 | [326] | [326] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Segelstaude` | 1 / 1 | [150] | [150] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Stelzknolle` | 1 / 1 | [672] | [672] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Stufenstamm` | 1 / 1 | [936] | [936] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Tuerkisgabel` | 1 / 1 | [1134] | [1134] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Wickelbaum` | 1 / 1 | [534] | [534] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Windtreppe` | 1 / 1 | [1112] | [1112] | 0 / 0 | 100 / 100.0 | OK |
| `SM_F_Zwillingskrone` | 1 / 1 | [1272] | [1272] | 0 / 0 | 100 / 100.0 | OK |
| `SM_A1_Ast` | 4 / 4 | [1884, 316, 104, 46] | [1884, 316, 104, 46] | 3 / 3 | 80 / 79.82 | OK |
| `SM_A1_Grube` | 4 / 4 | [322, 196, 106, 70] | [322, 196, 106, 70] | 0 / 0 | 22 / 21.82 | OK |
| `SM_A1_Krone` | 4 / 4 | [2112, 686, 220, 152] | [2112, 686, 220, 152] | 0 / 0 | 115 / 115.0 | OK |
| `SM_A1_Stamm` | 4 / 4 | [12092, 1818, 450, 146] | [12092, 1818, 450, 146] | 7 / 7 | 284 / 283.96 | OK |
| `SM_A1_Teller` | 4 / 4 | [1964, 566, 288, 172] | [1964, 566, 288, 172] | 1 / 1 | 460 / 459.91 | OK |
| `SM_Totholz` | 4 / 4 | [53599, 22091, 7041, 1894] | [53599, 22091, 7041, 1894] | 104 / 104 | 10800 / 10800.0 | OK |
| `SM_Blasenbusch` | 4 / n/a | [] | n/a | 0 / n/a | 145 / n/a | OK |
| `SM_Hohlstamm` | 4 / n/a | [] | n/a | 49 / n/a | 2000 / n/a | OK |
| `SM_Hohlstamm_1600` | 4 / n/a | [] | n/a | 49 / n/a | 1600 / n/a | OK |
| `SM_Kriechwurzel` | 4 / n/a | [] | n/a | 0 / n/a | 36 / n/a | OK |
| `SM_Netzbogen` | 4 / n/a | [] | n/a | 52 / n/a | 800 / n/a | OK |
| `SM_Netzbogen_1000` | 4 / n/a | [] | n/a | 52 / n/a | 1000 / n/a | OK |
| `SM_Netzbogen_600` | 4 / n/a | [] | n/a | 52 / n/a | 600 / n/a | OK |
| `SM_Rosette` | 4 / n/a | [] | n/a | 0 / n/a | 67 / n/a | OK |
| `SM_Schieferbruch` | 4 / n/a | [] | n/a | 0 / n/a | 31 / n/a | OK |
| `SM_Schirmbaum_1200` | 4 / n/a | [] | n/a | 18 / n/a | 1200 / n/a | OK |
| `SM_Schirmbaum_1800` | 4 / n/a | [] | n/a | 18 / n/a | 1800 / n/a | OK |
| `SM_Schirmbaum_2600` | 4 / n/a | [] | n/a | 18 / n/a | 2600 / n/a | OK |
| `SM_Schleierbaum` | 4 / n/a | [] | n/a | 26 / n/a | 1600 / n/a | OK |
| `SM_Schleierbaum_Gabel` | 4 / n/a | [] | n/a | 27 / n/a | 1800 / n/a | OK |
| `SM_Segelstaude_300` | 4 / n/a | [] | n/a | 1 / n/a | 300 / n/a | OK |
| `SM_Segelstaude_540` | 4 / n/a | [] | n/a | 1 / n/a | 540 / n/a | OK |
| `SM_Windtreppe` | 4 / n/a | [] | n/a | 23 / n/a | 1000 / n/a | OK |
| `SM_Windtreppe_1200` | 4 / n/a | [] | n/a | 23 / n/a | 1200 / n/a | OK |
| `SM_Windtreppe_700` | 4 / n/a | [] | n/a | 23 / n/a | 700 / n/a | OK |

### Texturen

| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |
| --- | --- | --- | --- | --- | --- |
| `T_Wetland` | `diffuse` | True / True | False / False | [32, 32] | OK |

## Goldener Schirmbaum 18 m (Fertigmodell-Vergleich, 6a Variante A) (`schirmbaum_1800_whole`)

| Modell | LODs Soll / Ist | Dreiecke Soll | Dreiecke Ist | Kollision Soll / Ist | Hoehe cm Soll / Ist | Status |
| --- | --- | --- | --- | --- | --- | --- |
| `SM_Schirmbaum_1800` | 4 / 4 | [45656, 2700, 1280, 210] | [45656, 2700, 1280, 210] | 18 / 18 | 1800 / 1800.0 | OK |

### Texturen

| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |
| --- | --- | --- | --- | --- | --- |
| `T_Wetland` | `diffuse` | True / True | False / False | [2048, 2048] | OK |

## Goldener Schirmbaum 18 m (Bausteinliste-Vergleich, 6a Variante B) (`schirmbaum_1800_kit`)

Bausteinliste `SM_Schirmbaum_1800`: **28** Platzierungen aus 4 Teilen, Soll-Hoehe 1800 cm.

| Modell | LODs Soll / Ist | Dreiecke Soll | Dreiecke Ist | Kollision Soll / Ist | Hoehe cm Soll / Ist | Status |
| --- | --- | --- | --- | --- | --- | --- |
| `SM_P_Faecher` | 3 / 3 | [2890, 220, 72] | [2890, 220, 72] | 0 / 0 | 16 / 16.25 | OK |
| `SM_P_Harz` | 3 / 3 | [636, 54, 36] | [636, 54, 36] | 0 / 0 | 0 / 0.0 | OK |
| `SM_P_Stelze` | 3 / 3 | [1776, 110, 64] | [1776, 110, 64] | 3 / 3 | 31 / 30.6 | OK |
| `SM_P_Wulst` | 3 / 3 | [4262, 80, 20] | [4262, 80, 20] | 1 / 1 | 103 / 102.91 | OK |
| `SM_F_Schirmbaum` | 1 / 1 | [210] | [210] | 0 / 0 | 100 / 100.0 | OK |

### Texturen

| Datei | Rolle | sRGB Soll / Ist | FlipGreen Soll / Ist | Groesse px | Status |
| --- | --- | --- | --- | --- | --- |
| `T_Wetland` | `diffuse` | True / True | False / False | [2048, 2048] | OK |
