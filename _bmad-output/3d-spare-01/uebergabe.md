# Spare · Rüstung 01 Mittel · Übergabe (Phase 1 Rev. 2: Korrigiertes Blockmodell)

2. Januar 2027 · **Phase 1 Korrekturrunde (Rev. 2) abgeschlossen, wartet auf erneutes Urteil der 3D-Leitung.** Vorbereitung, 118 Fotolinks, [Aufbauplan](aufbauplan.md), 20-Punkte-Nahtringe, Hüllgrenzen und `M_Health`-Position sind von der 3D-Leitung abgenommen. Alle fünf Nachbesserungspunkte der Sichtprüfung an [blockmodell.py](../../art-source/soldiers/a01_v2/blockmodell.py) wurden umgesetzt und mit weichem Shading + scharfen 38°-Kanten (`EdgeSplit`) neu gerendert. **Noch KEIN Hochmodell, kein 4K-Backen, keine Änderungen an `art-source/export/spare/` oder `Shoulder_R`.**

**Abhängigkeit von Ovid, durch Main bestätigt.** Gesicht, bloße Hände und Haut für Spare kommen aus Ovids Grundlage, sobald sie steht. Keine parallelen Köpfe, Hände oder Hautmaterialien bauen. Auch die endgültigen Handschuhe (`Gloves`) samt Innenpassung, Fingergewichten, Handgelenkring und Griffpose warten auf Ovid und sind im Blockmodell bewusst ausgespart. Die alten Fit01-Körper dienen weiter als technische Vergleichsbasis.

## Stand Phase 1 Rev. 2 · Korrigiertes Blockmodell, Messwerte und Prüfbilder

- **Umgesetzte 5 Korrekturen (Rev. 2 nach Sichtprüfung der 3D-Leitung):**
  1. **Massiver, geschlossener Rumpf & Schulteranschluss:** Breitere, gekrümmte Brustkeile mit klar abgesetzter oxidroter Unterlage; zwei gestaffelte, gewölbte Bauch-Panzersegmente + schräge Rippen-Traumaplatten + Kummerbund mit Koppeltaschen schließen das frühere Bauchloch bis zum Gürtel; Schulterkappen sitzen eng über gepolsterten Deltoid-Trägern ohne hohlen Dreiecksspalt (freier Achselkeil bleibt erhalten).
  2. **Anatomische Links-/Rechts-Stiefelsohle & durchblitzfreie Zehenkappe:** Rechteckige Sohlenbox durch 24-Punkte-Links-/Rechts-Fußform ersetzt (gerundete Ferse, tailliertes mediales Fußgewölbe, asymmetrische Großzeh-/Kleinzeh-Rundung, 23 abgeschrägte Vibram-Stollen entlang der Kontur exakt auf `Z = 0,0000 cm`); Leisten unter der gewölbten Zehenkappe sauber zurückgenommen (0 Durchblitz), Fersenkappe eng anliegend.
  3. **Massive gewölbte Kniekappe, pinch-freier Schienbeinkeil & engere Oberschenkel:** Kniekappe deutlich vergrößert und kraftvoll gewölbt (5×9-Quad-Schale auf breitem Cordura-Polster mit unterer Spitze); oberes V des Schienbeinkeils als glattes 8×9-Quad-Netz ohne Pinch-Facetten neu aufgebaut; Oberschenkelplatten eng an das muskulösere Bein angeschmiegt.
  4. **Geschlossene taktische Helmschale & kompakter Hals:** Oberkuppel, Seitenflanken, Hinterkopf und durchgehende Unterkieferschale ohne dunkle Trennlücken als zusammenhängende Form mit integriertem Mittelkamm, Nackenbogen-Freigang und vollerem Halseinsatz aufgebaut.
  5. **Freie rechte Schultertasche (`UE Y = 6–20 / Z = 155–168 cm`) & weiches Shading mit 38°-Kanten:** Rechter vorderer Kragenflügel sauber bei `|Y| = 5,8 cm` zurückgeschnitten; flache, gerippte Schaftauflage im Bereich `|Y| = 6,2–19,2 cm / Z = 150,0–161,7 cm` (automatisch geprüft: 0 starre Keramik-/Metall-Hindernisse im Zielbereich `UE Y = 6,5–19,5 / Z = 154,5–168,0 cm`); alle Grau-Prüfbilder mit `use_smooth = True` + 38°-`EdgeSplit`.
- **Skript & Sicherung:** [`art-source/soldiers/a01_v2/blockmodell.py`](../../art-source/soldiers/a01_v2/blockmodell.py) baut `Helmet`, `Chest`, `Legs` und `Boots` prozedural in Blender und prüft automatisch Hüllgrenzen, Nahtringe, Kopf-/Schulter-Freigang, Bodenkontakt, `M_Health` und freie rechte Schultertasche. Originale (`.blend`, PNGs, Prüf-JSON) liegen lokal außerhalb des Repos im Nutzer-Datenordner (`down-comes-heaven/spare01-block/`).
- **Aktualisierte Prüfbilder in voller Auflösung (Grau mit Auto-Smooth/38° ohne Normalenkarte + Quad-Drahtgitter):**
  - Ganzkörper: [Vorn](bilder/a01-block-vorn.webp) · [Seite](bilder/a01-block-seite.webp) · [Hinten](bilder/a01-block-hinten.webp) · [Oben](bilder/a01-block-oben.webp) · [Gitternetz](bilder/a01-block-draht.webp)
  - 50-cm-Details: [Kragen, freie Schultertasche & Deltoid](bilder/a01-block-detail-kragen-schulter.webp) · [Knie, Schienbeinkeil & Zehenkappe](bilder/a01-block-detail-knie-stiefel.webp) · [Anatomische Profilsohle von unten](bilder/a01-block-detail-sohle.webp)

| Slot | Punkte | Flächen | Dreiecke | Nahtring-Abweichung | Geprüfte Sonderwerte |
| --- | ---: | ---: | ---: | ---: | --- |
| `Helmet` | 1.326 | 1.181 | 2.546 | `neck`: 0,0000 cm | `head` \|Y\| max 15,11 cm (Grenze 18), Z ≥ 164,4 cm |
| `Chest` | 3.672 | 3.342 | 6.960 | `neck` / `waist` / `elbow_l,r`: 0,0000 cm | `clavicle` \|Y\| min 18,06 cm (Abstand zum Helm 2,95 cm ≥ 2 cm), `M_Health` X −25,58 / Z 127…143, rechte Schultertasche 0 starre Hindernisse |
| `Legs` | 3.066 | 2.785 | 5.882 | `waist` / `knee_l,r`: 0,0000 cm | Massive gewölbte Knieschale, freie Kniekehle, enge Oberschenkelplatten |
| `Boots` | 3.148 | 2.786 | 5.924 | `knee_l,r`: 0,0000 cm | Anatomische Links-/Rechts-Sohle, Ferse 0,0000 cm & Ballen 0,0000 cm, 0 Zehenkappen-Durchblitz |
| **Gesamt (4 Slots)** | **11.212** | **10.094** | **21.312** | **alle 6 Ringe 0,0000 cm** | **alle Hüllgrenzen (`envelopes.json`) bestanden** |

### Vergleichstabelle nach Qualitätsmaßstab (Blockmodell Rev. 2)

| Körperteil / Werkstoff | Was Vorlagen & Fotos zeigen | Was das Blockmodell Rev. 2 zeigt | Was noch fehlt (ab Hochmodell) |
| --- | --- | --- | --- |
| Helm & Visier (`Ceramic`, `Visor`, `Rubber`) | Geschlossene taktische Schale, Mittelkamm, breites Visier vor Dichtung, markante Wangenfilter, Nackenfreigang | Zusammenhängende glatte Helmschale ohne Trennlücken, Mittelkamm, NVG-Boss, Visier vor Gummidichtung, Nackenbogen | Stärker herausgearbeitete Wangen-Filterpods und kantigere Kinnbügel-Fasen (wie `trupp-06.png` / `d31269f`), eigene Werkstoffe und Lackabrieb |
| Kragen, Brustkeile, Schultern & Rücken (`Ceramic`, `Accent`, `Strap`, `Metal`, `M_Health`) | Breite geteilte Brustkeile mit roter Unterlage, geschlossener Bauch-/Taschenaufbau, enge Schulterkappen, freie rechte Schultertasche, zentrale Rückenstrebe | Vollständiger, massiver Rumpf ohne Bauchloch, gestaffelte Bauch-/Flankenpanzerung, gepolsterter Deltoid-Anschluss, sauber zurückgeschnittener rechter Kragenflügel + flache Schultertasche, saubere `M_Health`-Rückeneinheit | Feinmaße der Schultertasche nach A01-Flächentabelle von `Jam: 3D · Sturmgewehr`, echte Stoff-Falten im Achselraum, Hochmodell-Fasen und Abnutzung |
| Hüfte, Oberschenkel & Knie (`Ceramic`, `Accent`, `Suit`, `Strap`) | Einsatzgürtel, Tiefschutz, eng anliegende Oberschenkelplatten mit roter Kante, massive gewölbte Kniekappen, freie Kniekehle | Enge Oberschenkelplatten mit 2 Rückengurten, massive gewölbte Kniekappen mit unterer Spitze und 4 Nieten, freie Kniekehle | Natürlicher Hosen-Faltenwurf, Taschennähte, Schnallendetails, Bewegungsprobe in Hocke/Lauf |
| Schienbeinkeile & Stiefel (`Ceramic`, `Accent`, `Rubber`, `Leather`) | Pinch-freie spitz zulaufende V-Schienbeinkeile, rote Flanken, flexibler Spann, anatomische Vibram-Profilsohle | Glatt gewölbter pinch-freier Schienbeinkeil, durchblitzfreie anatomische Zehenkappe, eng anliegende Fersenkappe, anatomische Links-/Rechts-Sohle mit 23 abgeschrägten Stollen auf Z = 0,0 cm | Feine Leder-/Gummikanten, Schnür-/Zungendetails, Staub-/Schlamm-Abrieb |

### Selbst erkannte verbleibende Schwächen am Blockmodell Rev. 2 (3 Punkte)

1. **Kinnfront und Wangen-Filterpods im 50-cm-Detail noch zu weich/rund (`a01-block-detail-kragen-schulter.webp`):** Die geschlossene Kieferschale fließt jetzt ohne Lücken zusammen, wirkt am Unterkiefer aber noch etwas rund; die seitlichen Wangen-Filterpods und das vordere Atemgitter sollten im Hochmodell wieder markanter und kantiger abgesetzt werden (näher an `trupp-06.png` und der Nahprobe `d31269f`).
2. **Hüllgrenzen-Deckel der rechten Schultertasche bei `Z = 163 cm`:** Das Schaftfenster `UE Y = 6,5–19,5 cm / Z = 154,5–168,0 cm` ist komplett frei von starren Kanten, die feste Gummiauflagefläche im Blockmodell endet jedoch bei `Z = 161,7 cm` wegen `Chest.core Z ≤ 163 cm` in `envelopes.json`. Endgültige Flächenmaße und Neigung folgen nach Eingang der A01-Flächentabelle von `Jam: 3D · Sturmgewehr`.
3. **Unteranzug, Taschen und Gurte noch Blockout-Niveau & statische A-Pose:** Ärmel, Kniekehlen und Gurte tragen noch keine organischen Stoff-Falten, Nähte oder Material-Mikrostruktur; bewegte F/M-Passproben (`stand`, `run`, `crouch`, `aim`, 155–205 cm) und der `Gloves`-Slot warten weiter auf Ovids Körper-/Handgrundlage.

### Nächster Schritt

Warten auf das erneute Urteil der **3D-Leitung** zu Blockmodell Rev. 2, auf die A01-Flächentabelle der rechten Schultertasche von **Jam: 3D · Sturmgewehr** sowie auf **Ovids Körper- und Handgrundlage**. Kein Hochmodell-Start vor ausdrücklicher Freigabe.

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
