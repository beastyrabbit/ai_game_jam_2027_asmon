# Spare · Rüstung 01 Mittel · Übergabe (Phase 1 Rev. 5: Oberkörper-Runde + Unterkörper-Hochmodell freigegeben)

2. Januar 2027 · **Geteilte Freigabe durch Main (`af42382d`):** Der **Unterkörper** (`Legs` & `Boots`: Beine, Knie, Schienbeine, Stiefel, Hüfte & Gürtel) ist **sofort fürs Hochmodell freigegeben** (`wissen/backen.md`, Maßstab `06f`). Für **Helm, Hals, Kragen, Schultern & Brust** ist die geforderte kurze Blockmodell-Runde **Rev. 5** (max. 3 Bilder über `/tmp/jam-blender-run.sh fast`) abgeschlossen und wartet auf Freigabe der 3D-Leitung. **Noch keine Änderungen an `art-source/export/spare/` oder `Shoulder_R`.**

**MetaHuman-Update (`12c2a4a`):** Gesicht und Haut liegen außerhalb der Rüstungs-Slots; **Handschuhe (`Gloves`) warten nicht mehr auf Ovids Hand**, sondern richten sich später nach unserem vorhandenen Körpermaß (im aktuellen 4-Slot-Blockmodell `Helmet`, `Chest`, `Legs`, `Boots` weiter ausgespart).

## Stand Phase 1 Rev. 5 · 6 Oberkörper-Korrekturen + 4 Unterkörper-Ergänzungen

- **Umgesetzte 6 Oberkörper-Punkte (Rev. 5 nach Mains Gegenprüfung):**
  1. **Helm-Dom aus großen Facetten (kein Bauhelm, kein Kamm):** 12-Segment-Achteck-Dom (oben flacher `Z ≤ 190,4 cm`, hinten tief heruntergezogen bis `Z = 164,6 cm`) mit abgesetzten Dom-Panzerplatten, sichtbaren Fugen und einem **seitlichen Kabel links**; Stirnkante als **kurzes, kantiges Vordach** (`±42°`, `X ≤ 18,93 cm`, kein umlaufender Ring).
  2. **Seitliche Kapseln:** Auf der **linken Seite** die große kantige Kieferkapsel (`|Y| = 15,94 cm`, `2,10 cm ≥ 2,0 cm` Reserve zur Schulter) und die kleinere Ohrkapsel klar sichtbar darüber (`Z 173,4–178,6 cm`); auf der **rechten Seite** klein & schlank (`|Y| = 12,16 cm`) für den freien Anschlag (`7a702c77`).
  3. **Gestufter Kinnschutz:** Nach vorn gezogen, mit abgeschrägter Oberlippe unter dem schmaleren Visier, seitlichen Kinn-Backen und tiefer dunkler Atemkerbe ganz unten.
  4. **Hals bullig verdeckt + gerippte Cordura-Träger (`7a702c77`):** Hohe schräge helle Kragenplatten innen bis `Z = 162,4 cm` direkt unter das Kinn + gerippte dunkle Hals-Manschette + plastisch gerippte Cordura-Schulterpolster bis `Z = 162,7 cm` an den Helm (statt glatter Quader). Vorn bleibt die ebene Schaftauflage bei **`X = 12,54 cm`** (Normale `2,3° ≤ 10°` zu `+X`) mit **`0` Kragen-Hindernissen** in `UE Y ∈ [6; 12] / Z ∈ [156; 166] cm` und `clavicle ≥ 18,04 cm`.
  5. **Kleinere, stärker gewölbte Schultern:** Kompakter und näher am Arm heruntergewölbt (`|Y|` bis `35,16 cm` statt `40,5 cm`, `Z ≤ 160,28 cm`, klarer Abstand zu Warhammer).
  6. **Kürzere, plastisch geknickte Brust:** Kompaktere Höhe (`Z 133,6–152,4 cm`, reicht nicht mehr bis zum Bauch) mit abgeschrägter Oberkante, kräftigem horizontalem Brust-Knickgrat, V-Spitze und dicker oxidroter Lage darunter (`Z 128,8–150,6 cm`).
- **Direkt mitgenommene 4 Unterkörper-Hinweise (für ehrlichen 3/4-Vergleich & als Ausgangsbasis fürs Hochmodell):** Breitere, stärker um das Bein gewölbte Oberschenkelplatten; große schräge **Hüfttasche rechts** (`|Y|` bis `30,47 cm`); **Gürteltaschen in verschiedenen Größen**; noch wuchtigere Stiefel mit **dicker heller Sohlenkante** (`Z = 0,0000 cm`).
- **Skript & Sicherung:** [`art-source/soldiers/a01_v2/blockmodell.py`](../../art-source/soldiers/a01_v2/blockmodell.py) sichert die sauberen 4 A-Pose-Slots (`A01_Blockmodell_Rev5.blend`, `blockmodell-rev5-pruefung.json` lokal außerhalb des Repos unter `down-comes-heaven/spare01-block/`) und erzeugt die 3 geforderten Rev.-5-Prüfbilder.
- **Rev.-5-Prüfbilder (kurze Oberkörper-Runde, 3 Bilder):**
  - [3/4-Ansicht neben `trupp-06.png` (mit reinen Render-Platzhaltern)](bilder/a01-rev5-vgl-34.webp)
  - [Schwarzer 3/4-Umrissvergleich `trupp-06.png` vs. Rev. 5](bilder/a01-rev5-umriss-34.webp)
  - [50-cm-Nahansicht Helm/Kragen/Schulter/Brust (rechts-vorn & links-vorn)](bilder/a01-rev5-detail-helm-kragen.webp)
- **Weiter gültige A-Pose-Technik- & Unterkörper-Tafeln (aus Rev. 4, Unterkörper freigegeben):**
  - [A-Pose Vorn · Seite · Hinten](bilder/a01-rev4-apose-technik.webp) · [Quad-Gitternetz](bilder/a01-rev4-draht.webp) · [Knie, Schienbein-Hörner & Stiefel](bilder/a01-rev4-detail-knie-stiefel.webp) · [Seitenprofil Bein/Wade](bilder/a01-rev4-detail-seite-bein.webp) · [Anatomische Vibram-Sohle](bilder/a01-rev4-detail-sohle.webp)

| Slot | Punkte | Flächen | Dreiecke | Nahtring-Abweichung | Geprüfte Sonderwerte (Rev. 5) |
| --- | ---: | ---: | ---: | ---: | --- |
| `Helmet` | 1.066 | 967 | 1.970 | `neck`: 0,0000 cm | Facetten-Dom ohne Kamm (`Z ≤ 190,4 cm`), kurzes Stirn-Vordach (`X 18,93 cm`), links große+kleine Kapsel + Kabel (`\|Y\| 15,94 cm`), rechts schlank (`12,16 cm`) |
| `Chest` | 2.594 | 2.102 | 4.796 | `neck` / `waist` / `elbow_l,r`: 0,0000 cm | Hoher Kragen (`Z 162,4 cm` innen) + gerippter Cordura-Träger (`X = 12,54 cm`, `2,3°`, `0` Kragen-Hindernisse in `Y 6…12 / Z 156…166`); kompakte Schultern (`\|Y\| 18,04…35,16 cm`, `Z ≤ 160,28 cm`, `2,10 cm` Reserve zum Helm); kurze geknickte Brust; `M_Health` exakt |
| `Legs` | 3.248 | 2.997 | 6.106 | `waist` / `knee_l,r`: 0,0000 cm | Breitere gewölbte Oberschenkelplatten, große rechte Hüfttasche (`\|Y\| 30,47 cm`), Gürteltaschen in verschiedenen Größen, dicker Knieblock (`X 18,8 cm`) |
| `Boots` | 3.552 | 3.278 | 6.604 | `knee_l,r`: 0,0000 cm | Schienbein-Hörner (`Z 54,6 cm`), volle Waden (`X −14,22 cm`), noch wuchtigere Stiefel mit dicker heller Sohlenkante (`Z 0,0000 cm`) |
| **Gesamt (4 Slots)** | **10.460** | **9.344** | **19.476** | **alle 6 Ringe 0,0000 cm** | **alle Hüllgrenzen (`envelopes.json`) & `7a702c77`-Prüfungen bestanden** |

### Vergleichstabelle nach Qualitätsmaßstab (Blockmodell Rev. 5 vs. `trupp-06.png`)

| Körperteil / Werkstoff | Was `trupp-06.png` (links) & Fotos zeigen | Was Blockmodell Rev. 5 zeigt | Was noch fehlt (ab Hochmodell) |
| --- | --- | --- | --- |
| Helm & Visier (`Ceramic`, `Visor`, `Rubber`) | Facetten-Dom mit Platten, Fugen & seitlichem Kabel, kurzes Stirn-Vordach, schmaleres Visier, gestuftes Kinn mit dunkler Kerbe, links große+kleine Kapsel, rechts schlank | 12-Seg-Facetten-Dom ohne Kamm mit Platten/Fugen & Kabel links, kurzes Vordach, schmaleres Visier, gestuftes Kinn mit Kerbe, links große+kleine Kapsel (`15,94 cm`), rechts schlank (`12,16 cm`) | Echte Kantenabplatzer, Filtergitter, Dichtungsprofil, Visier-Entspiegelung und reale Anschlag-Schnittprobe |
| Hals, Kragen, Brust, Schultern & Rücken (`Ceramic`, `Accent`, `Strap`, `Metal`, `M_Health`) | Verdeckter Hals, hohe schräge Kragenplatten, gerippte Schulterpolster, kürzere plastisch geknickte V-Brust mit roter Lage, kleinere gewölbte Schultern, dunkler Bauch; dazu `7a702c77` `(12/6/162)` | Hoher Kragen + gerippte Cordura-Träger bis an den Helm (0 sichtbarer Hals, `X = 12,54 cm`, `2,3°`, `0` Hindernisse), kürzere plastisch geknickte Brust, kleinere gewölbte Schultern (`\|Y\| ≤ 35,16 cm`, `2,10 cm` Reserve), bündiger Rücken mit `M_Health` | Gewebte Cordura-/Steppnähte, abgerundete Kragen-Übergangslasche, echte Stoff-Falten im Achselraum, Hochmodell-Kantenabrieb |
| Hüfte, Oberschenkel & Knie (`Ceramic`, `Accent`, `Suit`, `Strap`) – **Hochmodell frei** | Verschieden große Gürteltaschen, große rechte Hüfttasche, breite gewölbte getrennte Oberschenkelplatten, dicker vorstehender Knieblock | Verschieden große Gürteltaschen, große rechte Hüfttasche, breitere gewölbte Oberschenkelplatten mit Lücke, dicker 3D-Knieblock bündig im Bein | Hochmodell-Fasen, Abplatzer, Faltenwurf am Hosenstoff, Schnallendetails, 2K-Bake nach `backen.md` / `06f` |
| Schienbeine, Waden & Stiefel (`Ceramic`, `Accent`, `Rubber`, `Leather`) – **Hochmodell frei** | Schienbein-Hörner mit scharfem Mittelkiel & roten Flanken, volle Waden, wuchtige Stiefel mit geteilter Kappe & dicker heller Sohlenkante | Schienbein-Hörner (`Z 54,6 cm`), volle Waden mit hinteren Platten, wuchtige Stiefel mit geteilter Kappe & dicker heller Sohlenkante (`Z = 0,0000 cm`) | Hochmodell-Leder-/Gummistruktur, Schnür-/Zungendetails, Staub-/Schlammabrieb, 2K-Bake nach `backen.md` / `06f` |

### Selbst erkannte verbleibende Schwächen am Blockmodell Rev. 5 (3 Punkte)

1. **Stufen-Knick im hellen Kragen bei `|Y| ≈ 5,5 cm` (`a01-rev5-detail-helm-kragen.webp`):** Zwischen dem hohen vorderen Hals-Rahmen (`Z 162,2 cm`) und dem abgesenkten äußeren Kragenflügel (`Z 155,2 cm` für das freie `7a702c77`-Schaftfenster) bildet sich eine steile Kante; im Hochmodell wird sie weich gefast und mit einer dunklen Cordura-Gurtlasche optisch geschlossen.
2. **Grober Facetten-Übergang am Helm-Vordach & Seitenkabel (`a01-rev5-detail-helm-kragen.webp`):** Die 12-Segment-Facetten und das 10-eckige Kabel zeigen die gewünschte kantige Grundform klar, brauchen im Hochmodell aber feinere Fasen, echte Befestigungsklammern am Kabel und tief eingeschnittene Plattenfugen.
3. **3/4-Platzhalter & ausstehende bewegte Passprobe:** Unterarme, Handschuhe und Gewehr im 3/4-Vergleich sind reine Render-Platzhalter (nicht Teil der 4 Export-Slots); echte `Gloves` richten sich nach MetaHuman-Update (`12c2a4a`) künftig nach dem vorhandenen Körpermaß.

### Nächster Schritt

1. Sofortige Freigabe-Prüfung der 3 Rev.-5-Oberkörperbilder durch die **3D-Leitung**.
2. Parallel direkter Start ins **Hochmodell** für den von Main bereits freigegebenen **Unterkörper (`Legs` & `Boots`)** nach `wissen/backen.md` und Maßstab `06f` (sobald die 3D-Leitung Oberkörper/Helm freigibt, nahtlose Erweiterung auf alle 4 Slots).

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
