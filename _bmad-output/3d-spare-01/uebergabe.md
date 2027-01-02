# Spare · Rüstung 01 Mittel · Übergabe (Phase 2 · Ungebackenes Hochmodell Rev. 1 · Pflicht-Halt vor UV/Backen)

2. Januar 2027 · **PFLICHT-HALT VOR UV/BACKEN:** Nach Abnahme von Blockmodell Rev. 5 (`f84a6ef3`) durch 3D-Leitung und Main steht das **komplette ungebackene Hochmodell Rev. 1** für alle 4 freigegebenen Rüstungs-Slots (`Helmet`, `Chest`, `Legs`, `Boots`) inklusive aller 3 frühen Formauflagen von Main. **Es wurden noch KEIN UV-Unwrap, KEIN Backen und KEINE Spiel-LODs gestartet** — zuerst warten genau die **2 geforderten Prüfbilder** auf Mains Go. **Keine Änderungen an `art-source/export/spare/` oder `Shoulder_R`.**

**MetaHuman-Update (`12c2a4a`):** Gesicht und Haut liegen außerhalb der Rüstungs-Slots; **Handschuhe (`Gloves`) warten nicht mehr auf Ovids Hand**, sondern richten sich später nach dem vorhandenen Körpermaß (im aktuellen 4-Slot-Hochmodell ausgespart).

## Stand Phase 2 · Ungebackenes Hochmodell Rev. 1 (4 Slots, 114.960 Dreiecke)

- **Alle 3 frühen Formauflagen von Main + 3D-Leitung-Hinweise direkt im Hochmodell umgesetzt:**
  1. **Kragen (symmetrisch, kein sichtbarer Hals, `7a702c77` 100 % frei):** Zwei breite, flache helle Panzerplatten auf beiden Seiten steigen schräg nach außen zu den Schultern an (`Z 151,4 → 162,8 cm`) und rahmen eine dunkle V-Kehlkerbe samt kräftiger gerippter Hals-Manschette (`Z 153,5–165,5 cm`) ohne sichtbaren Hals ein. Das rechte Schaftfenster (`UE Y ∈ [6; 12] / Z ∈ [156; 166] cm`, Variante B `(12 / 6 / 162)`) ist als bündige, ebene Cordura-Auflage bei **`X = 12,43…12,47 cm`** (Normale `2,3° ≤ 10°`, **`0` Kragen-Hindernisse**, `clavicle ≥ 18,41 cm`) vollständig frei.
  2. **Dicke, runde, weit herausragende Helm-Trommelgehäuse:** **Links** das große runde Kiefer-Trommelgehäuse (`|Y| = 15,79 cm`, **`2,61 cm ≥ 2,0 cm` Reserve** zur Schulter) mit metallischem Außenring und dunklem Kern plus rundem oberem Ohrgehäuse (`Z 176,4 cm`) und seitlichem Kabel mit 2 Metallklemmen. **Rechts** nur das runde obere Ohrgehäuse (`Z ≥ 174 cm`, oberhalb des Schaftkontakts); die untere rechte Anschlagwange bleibt schlank (`|Y| = 11,40 cm`) und trägt klare Plattenfugen, eine bündige Ohrmulde und 2 Sechskantschrauben.
  3. **Kompaktere/bulligere Masse & scharfkantige Hard-Surface-Flächen:** Breitere, kürzere und schräg an der Hüfte anliegende Oberschenkelplatten mit breitem **oxidrotem Abschluss** und enger Trennfuge, große **rechte Hüfttasche** (`|Y| = 30,75 cm`), **verschieden große 3D-Gürteltaschen** mit Klappen/MOLLE/Schnallen, 5-facettierter **Knieblock** (`X = 18,8 cm`), **messerscharfer Schienbein-Mittelkiel** mit zwei spitzen Hörnern (`Z = 55,0 cm`) und oxidroten Flanken, wuchtigere **Stiefel** mit geteilter Kappe, Schnürdetails und **dicker heller Sohlenkante** (`Z = 0,0000 cm`), kräftige 3/4-Unterarm-Platzhalter. Alle Hartflächen mit echten 2-Seg-Fasen, scharfen Kanten (`> 34°`) und `WeightedNormal` (`weight=100`, 0 Shading-Flecken), dazu 3D-Stofffalten, Sechskantschrauben und echte CC0-Materialtrennung (Poly Haven Scans + 2K HDRI, s. [KI und Quellen](ki-und-assets.md)).
- **Skript & Sicherung:** [`art-source/soldiers/a01_v2/hochmodell.py`](../../art-source/soldiers/a01_v2/hochmodell.py) sichert das ungebackene Hochmodell als reine 4 A-Pose-Slots **ohne** Platzhalter (`A01_Hochmodell_Rev1.blend`, `hochmodell-rev1-pruefung.json` lokal außerhalb des Repos unter `down-comes-heaven/spare01-high/`) und rendert über `/tmp/jam-blender-run.sh fast` exakt die 2 Pflicht-Prüfbilder in Cycles-HDRI.
- **Die 2 Pflicht-Prüfbilder vor dem Backen (volle Auflösung lokal als PNG, WebP im Repo):**
  1. [Ungebackenes Hochmodell Rev. 1 in 3/4-Ansicht direkt neben `trupp-06.png` (mit reinen Render-Platzhaltern für Unterarme/Handschuhe/Gewehr)](bilder/a01-high-vgl-34.webp)
  2. [Helm + Kragen + Schulter aus 50 cm (rechts-vorn & links-vorn in A-Pose)](bilder/a01-high-detail-helm-kragen.webp)

| Slot | Punkte | Flächen | Dreiecke | Nahtring-Abweichung | Geprüfte Sonderwerte (Hochmodell Rev. 1) |
| --- | ---: | ---: | ---: | ---: | --- |
| `Helmet` | 2.554 | 2.127 | 4.890 | `neck`: 0,0000 cm | Facetten-Dom ohne Kamm (`Z ≤ 190,5 cm`), straffes Stirn-Vordach, breites Visier, gestuftes Kinn mit Gitter; dicke runde Trommel-Kapseln: links groß + oben + Kabel (`\|Y\| 15,79 cm`), rechts nur obere runde Kapsel & schlanke Anschlagwange (`11,40 cm`) |
| `Chest` | 9.102 | 7.864 | 17.728 | `neck` / `waist` / `elbow_l,r`: 0,0000 cm | Symmetrischer breiter Schrägkragen (`Z 151,4…162,8 cm`) + gerippter Cordura-Träger (`X = 12,43…12,47 cm`, `2,3°`, `0` Kragen-Hindernisse in `Y 6…12 / Z 156…166`); kompakte Schultern (`\|Y\| 18,41…35,90 cm`, `Z ≤ 160,56 cm`, **`2,61 cm` Reserve** zum Helm); scharfe V-Brust + Oxidrot; `M_Health` exakt (`X −25,58`, `Z 127…143`) |
| `Legs` | 31.564 | 31.417 | 62.490 | `waist` / `knee_l,r`: 0,0000 cm | 3D-Faltenhose, breitere/kürzere schräg anliegende Oberschenkelplatten mit breitem rotem Abschluss, große rechte Hüfttasche (`\|Y\| 30,75 cm`), verschieden große 3D-Gürteltaschen, 5-facettierter Knieblock (`X 18,8 cm`) mit Sechskantschrauben |
| `Boots` | 15.300 | 14.258 | 29.892 | `knee_l,r`: 0,0000 cm | Messerscharfer Schienbein-Mittelkiel mit 2 spitzen Hörnern (`Z 55,0 cm`) & roten Flanken, volle Waden mit 3D-Falten/Platten, wuchtige Stiefel mit geteilter Kappe, Schnürdetails, dicker heller Sohlenkante & 23 Vibram-Stollen (`Z = 0,0000 cm`) |
| **Gesamt (4 Slots)** | **58.520** | **55.666** | **114.960** | **alle 6 Ringe 0,0000 cm** | **alle Hüllgrenzen (`envelopes.json`), `clearance ≥ 2,0 cm` (`2,61 cm`) & `7a702c77`-Prüfungen bestanden** |

### Vergleichstabelle nach Qualitätsmaßstab (Ungebackenes Hochmodell Rev. 1 vs. `trupp-06.png`)

| Körperteil / Werkstoff | Was `trupp-06.png` (links) & Fotos zeigen | Was Hochmodell Rev. 1 zeigt | Was nach Mains Go im Back-/Spielschritt folgt |
| --- | --- | --- | --- |
| Helm & Visier (`Ceramic`, `Visor`, `Rubber`, `Metal`) | Facetten-Dom mit Platten, Fugen & seitlichem Kabel, kurzes Stirn-Vordach, breites Visier, gestuftes Kinn mit dunkler Kerbe, dicke runde Trommel-Kapseln | Scharfkantiger Facetten-Dom ohne Kamm, straffes Vordach, breites Polycarbonat-Visier vor Gummidichtung, gestuftes Kinn mit Metall-Lamellen, dicke runde Trommel-Kapseln links (groß + oben + Kabel, `15,79 cm`), rechts nur obere runde Kapsel & schlanke Anschlagwange (`11,40 cm`) mit Fugen & Schrauben | Finale Kantenabplatzer/Mikrokratzer, SLIM-UV `≥ 60 %`, Backen (DirectX `-Y`, `solo`), Spielnetz & 50-cm-/2-m-Rückimportvergleich |
| Hals, Kragen, Brust, Schultern & Rücken (`Ceramic`, `Accent`, `Cordura`, `Metal`, `M_Health`) | Breite flache schräg ansteigende Kragenplatten, verdeckter Hals, plastische V-Brust mit roter Lage, gewölbte Schultern mit roter Kante, dunkler Bauch; dazu `7a702c77` `(12/6/162)` | Symmetrischer breiter Schrägkragen (`0` sichtbarer Hals in 3/4), bündige flache Cordura-Schaftauflage (`X = 12,43…12,47 cm`, `2,3°`, `0` Hindernisse), scharfkantige V-Brust + Oxidrot, kompakte Schultern (`2,61 cm` Reserve zum Helm), bündiger Rücken mit `M_Health` | Evtl. 1–1,5 cm weiter vorgezogene weiche Kehl-Manschette nach Mains Feedback, dann SLIM-UV, `solo`-Backen & Spielnetz |
| Hüfte, Oberschenkel & Knie (`Ceramic`, `Accent`, `Suit`, `Cordura`, `Pouch`) | Verschieden große Taschen, große rechte Hüfttasche, breite/kürzere schräg anliegende Oberschenkelplatten mit rotem Abschluss, dicker facettierter Knieblock | 3D-Faltenhose, verschieden große 3D-Cordura-Taschen, große rechte Hüfttasche, breite/kürzere schräg gewölbte Oberschenkelplatten mit breitem Oxidrot-Abschluss, scharfer 5-Facetten-Knieblock mit Sechskantschrauben & 3-teiligen Klemmschnallen | Finale Kanten-/Knie-Verwitterung, SLIM-UV, getrennte Bake-Gruppen + Käfig (`0` Schmierer), Spielnetz & mm-Formverlustmessung |
| Schienbeine, Waden & Stiefel (`Ceramic`, `Accent`, `Leather`, `Rubber`, `SoleRim`) | Messerscharfer Schienbein-Mittelkiel mit 2 Hörnern & roten Flanken, volle Waden, wuchtige Stiefel mit geteilter Kappe & dicker heller Sohlenkante | Scharfer Mittelkiel mit 2 spitzen Hörnern (`Z 55,0 cm`) & roten Flanken, 3D-Faltenwaden, wuchtige Stiefel mit geteilter Kappe, Schnürösen/-senkeln, dicker heller Sohlenkante & 23 Vibram-Stollen (`Z = 0,0000 cm`) | Finaler Sohlen-/Schienbein-Abrieb, SLIM-UV, `solo`-Backen, Spielnetz & BC1/BC3/BC5+Mips-Größenrechnung |

### Offen genannte Restschwächen am ungebackenen Hochmodell Rev. 1 (3 Punkte)

1. **Kragen-Innenseite in steiler 50-cm-A-Pose (`a01-high-detail-helm-kragen.webp`):** In der 3/4-Ansicht (`a01-high-vgl-34.webp`) ist der Hals vollständig verdeckt; bei der steilen 50-cm-A-Pose-Aufnahme schaut man noch leicht in den dunklen Schacht hinter dem vorderen Kragenband (dort liegt die ebene `7a702c77`-Schaftauflage bei `X = 12,45 cm`). Falls gewünscht, ziehen wir die weiche dunkle Kehl-Manschette vor dem Backen noch 1–1,5 cm bündig vor.
2. **Finale Kanten-Verwitterung vor dem Backen:** Alle Hartflächen sind bewusst sauber, scharfkantig und fleckenfrei aufgebaut (echte Fasen + `WeightedNormal`); gezielter stärkerer Kantenabrieb, feine Kratzer und Bodenschmutz an Knie/Schienbein/Stiefeln werden nach Mains Form-Go direkt vor dem `solo`-Backen (Maßstab `06f`) auf volle 2K-Schärfe hochgezogen.
3. **3/4-Platzhalter & ausstehende `Gloves`:** Unterarme, Handschuhe und Gewehr im 3/4-Vergleich sind reine Render-Platzhalter (nicht in `A01_Hochmodell_Rev1.blend`); die echten `Gloves` folgen separat nach vorhandenem Körpermaß (`12c2a4a`).

### Nächster Schritt (WARTEND AUF MAINS GO)

- **Kein UV-Unwrap und kein Backen vor Mains Freigabe dieser 2 Bilder.**
- Nach Mains Go: sofortige Erstellung der Spiel-Topologie + SLIM-UV (`≥ 60 %`, `0` Überlappungen, `0` flache UVs), getrenntes Backen über `/tmp/jam-blender-run.sh solo` (`<= ~10 Min.` je Lauf, getrennte Bake-Gruppen + Käfig, `0` Schmierer, DirectX `-Y`, gemeinsame `512er`-Detailkarten ohne separate `CT`), BC1/BC3/BC5+Mips-Größenrechnung, mm-Formverlustmessung (`p50/p95/max`) und Rückimport-Vergleich (50 cm, 2 m, Grau ohne Normalenkarte, Draht).

## Vorlagen und offene Entscheidungen

- [Runde 6](../concept-art-figuren/trupp-06.png), ganz links, ist die bestätigte Basis. [01 Mittel](../concept-art-figuren/varianten/vergleich-v3-1.webp), erste Spalte, mittlere Reihe, zeigt die vorläufig akzeptierte Front mit freien Armen. Cremeweiß, Oxidrot, dunkle Gelenke, breites geschlossenes Visier, geteilte Brustkeile und spitz zum Knöchel laufende Schienen erhalten. In [Entscheidungen](../concept-art-figuren/entscheidungen.md) und [Rüstungsregeln](../spieldetails/ruestungen.md) sind Auswahl und Wechsel erklärt.
- [Spare-Einzelbild](../concept-art-figuren/3d/spare/vorlage.webp) ist trotz des Auftrags in der benachbarten `prompt.txt` nur die bewaffnete Front. [Weiterer Ausschnitt](../concept-art-figuren/sets-spare.webp) liefert keine zusätzliche Richtung. Es fehlen eine verbindliche Seite, Rücken- und Draufsicht, Unterseite des Kragens, Plattenhalter, Handinnenflächen und Sohlen. Seiten und Rücken darf die 3D-Abteilung später aus der Front ableiten. Zusatzbogen nur bei ungeklärter Form. Das verdeckende Gewehr im Bild ist keine Maßvorlage für den Griff.
- Die Nahprobe `d31269f` wartet auf das optische Urteil des Users. Deckel noch glätten, Filter kompakter prüfen. Rote 01, Messingringe, Markierungen und Gitter sind Vorschläge. Kein Ja zum fertigen A01-Muster oder zur Serie belegt. Aussehen des Körpers und Editors ebenfalls offen. Frühere Kopfprobe Face01 ist ein technischer Versuch.
- [118 reale Fotos und zwei Anleitungen](ki-und-assets.md) belegen Last, Kontakt, Plattenhalter, Kragenunterseite, Rücken-Wirbelsäulenträger und Stollenprofile an Weste, Helm, starren Schalen, Handschuhen und Stiefeln. Alle offenen Ansichten (Seite, Rücken, Draufsicht, Kragenunterseite, Schultertasche, Sohle) sind im [Aufbauplan](aufbauplan.md) festgehalten. Nur angesehen, keine Fremdformen oder Zeichen übernommen.

## Quellenstand

Projektunterlagen dieses Zweigs bei `57af2248`. Alle folgenden technischen Pfade beziehen sich auf `jam/modelle` bei `3595bb76`. Der Stand ist lokal ohne Wechsel des Arbeitsverzeichnisses lesbar.

```sh
git show 3595bb76:_bmad-output/modelle/stand.md
```

| Quelle bei diesem Stand | Verbindlicher Bezug |
| --- | --- |
| `art-source/export/spare/modules/sizes.json` | Wechselteile, Skelett, Nähte, Hüllen, Zubehör und **modulare** Sockets |
| `art-source/export/spare/Spare.json` | Festes Vergleichsmodell, Prüfclip Fit, ältere rechte Schulter |
| `art-source/export/fit01/{Fit01,checks}.json` | Körperprobe `4923077`, sechs Presets, alte Messwerte |
| `art-source/export/rifle/Rifle.json` | Spielgewehr `SK_Rifle`, dritte Fassung, eigene vier Knochen |
| `art-source/export/spare/helmet01-close/Close01.json` | Getrennte Nahprobe, sieben FBX. Die gleichnamige Helmschale im Modulordner bleibt unangetastet |
| `art-source/soldiers/` | `spare.py` Skelett, `kit.py` Einsätze und Schulterstütze, `clearance.py` Profile, `check_kit.py` Haltungen und Überschneidungen, `fit01/{build,proportions,check}.py` Körper und Prüffälle |
| `_bmad-output/modelle/bilder/` | Frühere Vergleiche `spare-fit01-{line,poses}.webp` und `spare-close01-{before,hero,body,under,rear}.webp`. Git enthält dafür LFS-Verweise |

## Körper, Teile und Maße

Zentimeter, Ursprung am Boden, A-Pose, Maßstab 1. `root` und alle 70 Knochen mit Hierarchie, Namen, Drehknochen, Fingern und Grundstellung unverändert lassen. +X vor, +Z auf. **In den folgenden Körpermaßen ist +Y links** wie in Blender. Rechts Y bei Zentrum und Achse spiegeln und `_l` durch `_r` ersetzen. Die Socket-Tabelle weiter unten ist bereits in Unreal-Achsen.

`design="01"`, `weight="medium"`, dazu jeweiliger `slot`. Arme und Beine je 0° zusätzliche Spreizung. `11111` ist die lokale Auswahl in dieser Reihenfolge. Die fünf Exportnamen folgen `SK_Spare_A01_<slot>.fbx`.

| Slot | Ausblenden laut hides | Umfang |
| --- | --- | --- |
| Helmet | Head | Kopf und Gesicht, offene Haare separat ausblenden |
| Chest | Torso | Kragen, Brust, Schultern, Oberarme und Rückenanzeige |
| Gloves | Hands | Unterarme, Hände und Finger |
| Legs | Hips | Hüfte, Oberschenkel und Knie |
| Boots | Feet | Unterschenkel und menschliche Füße |

Jede Naht hat 20 Punkte, auf beiden Seiten deckungsgleiche Kanten und 100 % Gewicht am genannten Knochen. Achse normieren. Tiefe gibt den Weg vom Ring für das erste Teil entgegen der Achse und für das zweite entlang der Achse an. Umfang ist die Summe der 20 Kanten.

| Naht und Teilfolge | Knochen | Zentrum | Achse | Radien | Umfang | Tiefe |
| --- | --- | --- | --- | --- | ---: | --- |
| Hals Chest / Helmet | neck_02 | 0, 0, 165 | 0, 0, 1 | 7,2 × 7,2 | 45,0531 | 8 / 4 |
| Taille Legs / Chest | pelvis | 0, 0, 106 | 0, 0, 1 | 12 × 16 | 88,0508 | 6 / 7 |
| Ellenbogen Chest / Gloves | lowerarm_l | −2, 40, 130 | 4, 11, −18 | 6,2 × 6,2 | 38,7957 | 5 / 5 |
| Handgelenk innerhalb Gloves | hand_l | 2, 51, 112 | 4, 11, −18 | 4 × 4 | 25,0295 | 4 / 4 |
| Unter Knie Legs / Boots | calf_l | 2,4 / 17,8 / 50 | −3, 4, −44 | 7,7 × 7,7 | 48,1818 | 8 / 7 |

- **Helm und Kragen.** `spine_05 → neck_01 → neck_02 → head` auf der Mittelachse bei Z 147 / 158 / 162 / 166. Nacken tiefer halten. Überdeckung nur mit weichem Halseinsatz bis Radius 8,5 im Raum von `neck_02`. Harte Schale ab Z 164. Profilwerte unten linear interpolieren, auch an Kanten zwischen Eckpunkten. Mindestens 2 cm seitliche Profilreserve in Ruhe, keine pauschale Bewegungsfreigabe.
- **Nahhelm.** 3,2 mm Scheibe. `SM_H01_Visor` bei (1,74 / 0 / 176,1), `SM_H01_Chin` bei (18,52 / 0 / 168,61), `SM_H01_Pivot_L/R` bei (1,74 / ±11,6 / 176,1), `SM_H01_Filter_L/R` bei (6,65 / ±12,22 / 169,69). Alle sechs über `relative_to_head` an `head`. ±0,58 rad um lokales Y prüften den Mitlauf am Kopf. Das sagt nichts über die Kollision mit dem bewegten Kragen aus.
- **Seitliche Gelenke links.** Schlüsselbein (0 / 6 / 153), Schulter (0 / 22 / 149), Hüfte (0 / 12 / 97), Knie (3 / 17 / 59), Knöchel (0 / 21 / 15), Ballen (14 / 21 / 6). Kniegelenk liegt 9 cm über dem Stiefelanschluss.

| Z in Ruhe | 139 | 154 | 162 | 164 | 170 | 174 | 190 | 196 | 210 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Helm max. Abstand von Mitte | – | – | – | 18 | 18 | 18 | 26 | 26 | 26 |
| Schulter min. Abstand von Mitte | 15 | 15 | 17 | 20 | 22 | 24 | 31 | 31 | – |

Hüllgrenzen je dominantem Knochen in der Referenzpose. X / Betrag Y / Z in cm. Die Boxen begrenzen den Raum, den die Teile nutzen dürfen. Für verformte Körper die tatsächlichen Kontakte zusätzlich messen.

| Gruppe | X | Betrag Y | Z |
| --- | --- | --- | --- |
| Helm am Kopf | −16…23 | 0…26 | 161…210 |
| Brust am Hals | −9…9 | 0…9 | 150…166 |
| Schulter | −20…19 | 15…62 | 139…196 |
| Oberarm | −14…14 | 12…48 | 122…159 |
| Handschuh am Unterarm | −13…13 | 29…59 | 108…137 |
| Handschuh an der Hand | −5…13 | 44…62 | 92…119 |
| Beinschutz am Knie | −11…19 | 5…31 | 44…69 |
| Stiefel am Unterschenkel | −16…19 | 4…36 | 10…59 |
| Stiefel am Fuß | −14…27 | 7…35 | 0…23 |

## Spielanschlüsse

**Unreal, +Y rechts.** Koordinaten im Modellraum der Grundhaltung, in cm mit Dezimalpunkt. Jeweils `rotation_xyzw` aus demselben Eintrag in `ue_reference_sockets` übernehmen. Keine zweite Spiegelung. In Unreal `SocketRef.GetRelativeTransform(BoneRef)` am importierten Knochen bilden. Sockets werden durch die JSON allein nicht angelegt.

| Spare am Knochen | Position | SK_Rifle an root | Position |
| --- | --- | --- | --- |
| Weapon_R · hand_r | (10.86566, 51.59061, 98.39449) | Grip_R | (0, 0, 0) |
| Palm_L · hand_l | (3.72, −49.64511, 104.32877) | Foregrip_L | (29.54, 0, −1.37) |
| Shoulder_R · clavicle_r | **(16, 26, 166)** | Stock | (−30.7814, −2.1, 2.775) |

Die feste Figur in `Spare.json` hat (14.653, 24.641, 151.875). Das modulare Schulterziel liegt **14,125 cm höher**. `build_kit.py` setzt dafür `kit.PAD` ein. Die Waffe in Originalgröße ausschließlich rechts befestigen. Links `PalmLocal.Inverse() * ForegripInSpare` aus der endgültigen Waffenlage bilden. Der Versatz von −1,5 cm für den linken Handschuh steckt bereits im Bezug. Beim Nachladen linke Hand lösen. `Stock` an der erhöhten rechten Auflage nur als Kontaktziel führen. Mündung (59, 0, 4.96), `M_Ammo_Rifle` und `Fill` erhalten.

**Zusatzmessung für kurze und lange Körper.** Fit01 verschiebt beim Zielen das Gewehr um die Verschiebung von `upperarm_r`. Die Schulterstütze folgt `clavicle_r`. Vor einer Schlüsselbeindrehung ist bei neutralen Reglern für den Referenzpunkt die Höhendifferenz Schaft minus Schulter gleich `(149 − 166) × (Körperhöhe − 190) / 166`. Das ergibt bei 155 cm **+3,58 cm**, bei 205 cm **−1,54 cm**. Das ist eine Rechnung aus `proportions.py`, kein gemessener Luftspalt. Nach Verformung und Armkorrektur den Vektor Stock minus Shoulder_R und den tatsächlichen kleinsten Abstand zwischen Schaftgummi und Auflage separat protokollieren. Beide Handziele können stimmen, während der Schaft absteht.

**Weitere Anschlüsse.** `Mount_Tags` (21.6, 0, 151) und `Mount_Badge` (20.6, −10, 145) an `spine_05`, `Mount_NightVision` (19, 0, 184) an `head`. `Mount_Pouches` (−17.5, 0, 105) an `pelvis`, `Mount_Holster` (0, 27, 86) an `thigh_r`. Taschen und Holster folgen schon den Gewichten. `M_Health` am Rücken folgt `spine_04`, X −25,58, Z 127…143, halbe Breite bis 6,4. Füllung von unten nach oben mit UV0.U = (Z − 127) / 16 in der Ausgangsform. `M_Spare` und `FinishMask` für den Bestandsvergleich erhalten.

**Bestehende Zeitmarken.** 30 Bilder/s, relative Indizes ab 0 aus `build_spare.py`, `sizes.json` und `art-source/weapons/build_weapons.py`. Keine neuen Ereignisse festlegen.

| Clip | Vergleichsstellen |
| --- | --- |
| AS_Spare_Fit | 0…30, Maximum bei 15, neutrale Enden. Gelenkprobe. Boden in 61 Schritten einschließlich Halbbildern prüfen, Untergrenze −2 cm |
| AS_Spare_Sway | 0…45, beide Enden neutral, einmal additiv bei Antritt. Nur strap_l/r, cloth_top, cloth_hem, pouch_l/r. 91 Stellen einschließlich Halbbildern |
| AS_Rifle_Fire | 0…3, Abzug und Verschluss bei 1 maximal, bei 3 zurück |
| AS_Rifle_Reload | 0…45, Magazin bis 4 in Ruhe, 14…24 außen, bei 34 zurück, Verschluss bei 40 hinten und 44 zurück. Genaue Handwechsel fehlen im Waffenclip |

## Reproduzierbare Prüfung nach Freigabe

1. **Referenz sichern.** `SK_Body_F` zu `SK_A01_F` und `SK_Body_M` zu `SK_A01_M` aus `fit01/` jeweils mit dem Skelett von `SK_Spare` vergleichen. A01 ist hier ein zusammengefügter Prüfkörper aus fünf Modulen. Er ersetzt im geschlossenen Zustand alle fünf Körperbereiche. Keine zweite sichtbare Hand oder Haut darunter. Im Spiel die gemeinsame Hauptfigur auch unsichtbar weiter auswerten, bei Leader Pose alle Teile und Formziele einzeln kontrollieren.
2. **Fälle festlegen.** F und M zuerst bei 190 cm ohne Helm, alle Regler null, in allen vier Haltungen als zusätzliche Referenz. Danach unverändert die sechs Einträge `Fit01.json → presets` in Reihenfolge F155, M168, F177, M185, F194, M205. Jeweils Körper, Höhe, `Thin, Heavy, Muscle` (0…1), dann `shoulder, chest, waist, hip, arms, legs` (−1…+1). Die sechs `SK_A01_Fixed_1` bis `_6` enthalten Körper und Formziele. Größe und Knochenregler weiterhin anwenden.
3. **Vollvergleich.** `fit01/check.py → cases()` ohne quick entspricht den sechs Beispielen plus F/M × 155/205 × 8 Formextremen × 64 Reglerextremen und 128 Mischungen mit NumPy `default_rng(2027)`. 2.182 Fälle × vier Haltungen = 8.728. Erst Formziele mischen, dann `rest(h, c, 190)`, `moved(rest, name)` und Gewichte auswerten. `root` bleibt identisch. Die Testkapsel an root mit Radius 42, halber Höhe 96, Mitte (0 / 0 / 96) bleibt unabhängig. Endgültige Spielkapsel und Hocke sind offen.
4. **Jeden Fall protokollieren.** Körper, Höhe, Form- und Reglerwerte, Haltung, Seite, Detailstufe, Clip und Bild, betroffene Teile und Knochen, maximaler Nahtspalt, kleinster Oberflächenabstand, Zahl und Ort der Durchdringungen, Z von Ferse und Ballen, Hand- und Schaftabweichung. Unbelegte Waffenlagen als offen markieren. Bei einem Fehler den ersten betroffenen Fall mit denselben Werten wiederholen.

### Vier Haltungen je F und M

Quelle `check_kit.py → samples()`, Winkel in Grad im Blender-System, Drehungen über die Elternkette. Links/rechts in dieser Reihenfolge. Die beschriebenen Prüfungen sind noch auszuführen.

| Haltung und Referenz | Helm, Kragen und Schulter | Ellenbogen, Handschuh und Gewehr | Beine und Stiefel |
| --- | --- | --- | --- |
| `stand` · unveränderte Grundpose | Halsring, Futter und Nackenausschnitt prüfen. Zusätzlich Kopf um Z von −35 bis +35 in 5°-Schritten drehen und Filter gegen Kragen und Schulter messen | Manschetten gegen Oberarm und Hüfttaschen, beide Handgelenkringe und freie Finger prüfen. Waffenfreie Grundstellung als Nullmessung | Knie unter Schale frei, Sohlen links/rechts an Ferse und Ballen zu Z 0 messen |
| `run` · Y von spine_01 +9, thigh +23/−40, calf +34/+55, upperarm −37/+30, lowerarm −43/−48 | Schalenunterseite gegen schwingenden Oberarm und Achsel prüfen. Zwischen Helm, Trägern und hochgezogener Schulter messen | Linke Stulpe gegen Brust, rechte gegen Taschen und Holster. Bewaffneten Lauf später mit tatsächlicher Tragepose prüfen | Rechte Kniekehle und hintere Schaftkante, linke Fußspitze und Abstand beider Schienen prüfen. Stand- und Schwungfuß erst im Laufclip bewerten |
| `crouch` · Y von spine_01 +22, head −20, thigh −62 mit X +10/−10, calf +91, foot −29, upperarm −57, lowerarm −37 | Hinterhelm gegen abgesenkten Nackenrand, Kinn gegen Brustspitzen, Achselraum prüfen | Stulpen innen gegen Oberarm, Knöchel gegen Knie und Bauchplatten. Bei späterer Waffenpose Magazin gegen Oberschenkel prüfen | Kniekehle, Gleiten der Knieschale über den Schienbeinkeil, Spannfalte und Absatz prüfen. Taille gegen Hüftschutz und Taschen mitprüfen |
| `aim` · Kopf Z +35, `aim()` mit `kit.PAD @ mounts.BUTT.inverted()`, anschließend `moved` | Filter und Kragen gegen Schulter und Schaft, Wange gegen Visierlinie. Auflage und freie Sicht beider Schulterkameras prüfen | Rechts Griff und Abzugsbügel, links Handballen unter Vorderschaft, Daumen und Finger einzeln gegen Gehäuse prüfen. Beide Handziele, Schaft und Armstreckung getrennt messen | Vergleich zum Stand, kein Wandern der Füße durch Armkorrektur. Schienen und Knie beidseits wieder prüfen |

**Grenzen der vorhandenen Tests**

- `fit01/check.py` verlangt genau 160 Nahtpaare (acht Ringe), je Punkt zwei Treffer am zugehörigen Knochen im Suchradius 0,003 cm. Größter Spalt < 0,003 cm, Fehler der Standhöhe < 0,01 cm, Abweichung zur fest eingerechneten Form < 0,002 cm, maximale absolute Matrixdifferenz der Handziele < 0,001, keine Armverlängerung, keine markierte Haut in A01. Der alte Bericht nennt Spalt 0 und Griffwert 0,0000090041. Die Matrixprüfung misst keine Fingeroberflächen.
- `check_kit.py → overlaps()` getrennt auf die verformten Teile anwenden. Alle Schnittlinien außerhalb erlaubter Zonen melden. Prüfradien um `spine_01` 23 cm, `lowerarm_l/r` 12 cm, `calf_l/r` 16 cm für die jeweiligen Nachbarpaare. Hals siehe oben. Innerhalb der Zonen jede starre Plattenkollision gesondert ansehen. Auch Kontakte innerhalb eines Slots prüfen, die der alte Paarvergleich überspringt. Gegenproben aus dem Bestand sind ein um 2 mm versetzter Ring und ein in die Hüfte verschobener Stiefel.
- Die alte Pose liefert nur bei `aim` ein Gewehr. Für Stand, Lauf und Hocke fehlen verbindliche bewaffnete Posen und Übergänge, für Fire und Reload die Handanimationen. Bei deren Eingang dieselben drei Kontakte und die Waffenfreiheit je Bild und Zwischenbild prüfen, jeweils nur bei aktivem Kontaktziel. Keine neue Zeitmarke aus den Magazinpositionen ableiten. Die alte Bildtafel setzt die tiefste Stelle jeder Figur auf den Boden. Für die Messung diese Verschiebung weglassen.
- Nach dem Rückimport in Unreal je erzeugter Detailstufe Skelett, Nahtgewichte, sichtbare Haut, Sockets, Rückenanzeige und Zielkamera wiederholen. Die Kombination aus Nahhelm, beiden verformten Körpern und neuer Ovid-Grundlage ist bisher ungeprüft.

## Sichtprüfung und Budget für die spätere Freigabe

| Bereich | Reale Referenz | Bestand und verbleibende Prüfung |
| --- | --- | --- |
| Helm, Glas, Gummi, Futter | Scheibe vor Dichtung, Wangenpolster stehen innen vor | Nahprobe trennt diese Lagen. Silhouette und Filter am gedrehten Kopf sowie Innenraum mit Ovid-Basis offen |
| Schultern, Brust, Träger | Breite Gurte tragen Last, Stoff staut sich in der Achsel | Erhöhte Schaftstütze vorhanden. Sichtbaren dunklen Stoff beim Anwinkeln auf gewollte Falten oder Lücke prüfen. Befestigung und Abrieb unter Last belegen |
| Handschuhe, Leder und Polster | Getrennte Knöchelauflagen, dünne Griffseite, Abrieb am Ballen | Alte Fingerpose nur Vergleich. Griffdicke, Falten und Kontakt mit Ovid-Hand offen |
| Knie, Schaft und Gummisohle | Weicher Spann, getrennter Absatz und Vorfuß, Staub unten | Keilform festgelegt. Beweglichkeit unter der Schale, Profil und reale Aufstandsfläche offen |

[Qualitätsvorgabe](../technik/qualitaet-modelle.md) vor älteren Einzelgrenzen anwenden. Nach Freigabe zuerst Hochmodell. Tiefe aus Geometrie, feine Struktur daraus backen, eigene Werkstoffe und begründeter Abrieb. Graubild ohne Normalenkarte, Gitternetz, ganze Figur, 2 m und 50 cm in realistischem Licht neben Fotos und aktuellem Spiel prüfen. Helldivers 2 ist der Maßstab für Realismus. Eigene Formen und Symbole. Berichte, Probleme, Quellen und spätere eigene Bilder in voller Auflösung zuerst an die 3D-Leitung.

**80 MB gepackt für alle Figuren und Waffen zusammen.** `_bmad-output/modelle/ovid-standtest.md` schätzt 71,94 MB mit drei geteilten Rüstungen, rechnerisch 8,67 MB je Rüstung für beide Passformen. Kein zugesagtes Einzelbudget. Fit01 hat je A01 18.882 Dreiecke und für beide Rüstungs-FBX zusammen 3.059.384 Byte ungepackt. Die separate Nahhelmprobe allein hat 63.176 Dreiecke. Diese Bestände nicht additiv als Spielumfang ansetzen. Packmessung in Unreal und Auswahl durch Main fehlen. Der nächste erlaubte Schritt hängt vom Auftrag der 3D-Leitung und der gemeinsamen Ovid-Grundlage ab.
