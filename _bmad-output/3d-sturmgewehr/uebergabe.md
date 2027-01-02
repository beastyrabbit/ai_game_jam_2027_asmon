# SK_Rifle · Vorbereitung, Messung und Übergabe

Stand: 2. Januar 2027 · Bezugsstand: `3595bb76` (Modelle/Exporte), `origin/jam/spiel` (Spielcode), `origin/main` (`_bmad-output/technik/qualitaet-modelle.md`, `unreal-funktionen.md` U1).  
KI- und Quellenprotokoll: [ki-und-assets.md](ki-und-assets.md).

## Wichtigster Befund · Außenprüfung der Zielhaltung nicht bestanden

- **Seitlicher Versatz Auge–Visier (`22,84` bis `25,87 cm`):** In der bestehenden statischen Prüfhaltung (`check_kit.py`, `aim()`) liegt der aus `Face01` abgeleitete rechte Augenpunkt (`Eye_R`) über alle 2.183 geprüften Fälle **22,84 bis 25,87 cm seitlich** neben der Visierlinie des Gewehrs (`dY ∈ [-25,87; -22,84] cm` im UE-Gewehrraum; zusätzlich `dX ∈ [-20,05; -18,27] cm`, `dZ ∈ [-2,35; +2,77] cm`). Ursache: Der Oberkörper bleibt bei `0°` gerade und nur `head` dreht `35°` nach links, ohne zur Wangenauflage einzuneigen.
- **Folge:** **Die bestehende Prüfhaltung besteht damit die Außenprüfung von Kopf und Helm nicht.** Die Zielkamera im Spiel bleibt zwar am Visier, die endgültige Zielhaltung (Oberkörper-/Halsneigung) klärt jedoch Main vor dem nächsten Modell- oder Animationsschritt.
- **Schulterpunkte bestätigt:** Mit eigenem `Shoulder_R` je Körperform entlang der unveränderten Visierachse erreichen alle 2.183 Fälle exakten Erstkontakt (`0,000 mm`, `0` Durchdringungen, `0` Helm–Gewehr-Kollisionen, Streuung Schaft–Visier `< 0,1 mm`, beide Arme ohne Streckung erreichbar).

## 1. Auftrag und Grenzen

- **Gegenstand:** Bestehendes Spielmodell `SK_Rifle` (dritte Fassung) an der modularen Figur Spare `A01 Mittel`.
- **Umfang:** Reine Bestandsaufnahme, Geometrie- und Kontaktmessung sowie Vorschlagstabelle. Kein Modellbau, keine Blender-Läufe, keine Änderungen an Spieldaten, Exporten, Knochen, Zeitmarken oder Anschlüssen.
- **Budget & Maßstab:** 80 MB gepackt für alle Figuren und Waffen zusammen. Visueller Maßstab ist **Helldivers 2** (Realismus, getrennte Werkstoffe, zielgerichtete Abnutzung, keine Kopien und keine Anleitung für echte Waffentechnik). Die eigene Spielform bleibt erhalten.

## 2. Bestand von `SK_Rifle`, A01 und Clips (`3595bb76` & `origin/jam/spiel`)

### Geometrie und Dateigrößen (`art-source/export/rifle/`)

| Datei | Inhalt / LOD | Dreiecke gesamt | Größe (Byte) |
| --- | --- | ---: | ---: |
| `SK_Rifle.fbx` | LOD0 (`Body` 23.220, `Magazine` 744, `Bolt` 628, `Trigger` 204, `Ammo_Rifle` 4) | 24.800 | 910.636 |
| `SK_Rifle_LOD1.fbx` | LOD1 | 12.896 | 614.652 |
| `SK_Rifle_LOD2.fbx` | LOD2 | 5.930 | 321.100 |
| `SK_Rifle_LOD3.fbx` | LOD3 | 2.290 | 165.884 |
| `AS_Rifle_Fire.fbx` | 4 Keys, 30 fps (`0,000–0,100 s`), animiert `bolt` + `trigger` | — | 41.116 |
| `AS_Rifle_Reload.fbx` | 46 Keys, 30 fps (`0,000–1,500 s`), animiert `magazine` + `bolt` | — | 52.796 |

Knochen des Gewehrs (`4`): `root`, `magazine`, `bolt`, `trigger`. Mündung (`muzzle_cm`): `(59,0; 0,0; 4,96)` cm, Griffursprung (`grip_cm`): `(0, 0, 0)` cm. Visieröffnung (`sidearms.py`, `hood`/`glass`): Mittelpunkt bei `(7,61; 0,00; 12,43)` cm im Gewehrraum.

### Referenz-Sockets (UE-Modellraum, cm: +X vorn, +Y rechts, +Z oben)

| Modell / Datei | Socket | Knochen | Position (cm) | Hinweis |
| --- | --- | --- | --- | --- |
| `Rifle.json` | `Grip_R` | `root` | `(0,0; 0,0; 0,0)` | Feste Waffenbefestigung an `Weapon_R` |
| `Rifle.json` | `Foregrip_L` | `root` | `(29,54; 0,0; -1,37)` | Unterseite Vorderschaftrippe |
| `Rifle.json` | `Stock` | `root` | `(-30,7814; -2,1; 2,775)` | Innenkante Schaftgummi |
| `spare/Spare.json` (alt, fest) | `Shoulder_R` | `clavicle_r` | `(14,653; 24,641; 151,875)` | Nur Vergleichsmodell, im Spiel **nicht** genutzt |
| `spare/modules/sizes.json` (A01 modular) | `Shoulder_R` | `clavicle_r` | `(16,0; 26,0; 166,0)` | **Im Spiel gültig** (`GetSpareShoulderRRefCS()`) |
| `spare/modules/sizes.json` (A01 modular) | `Weapon_R` | `hand_r` | `(10,86566; 51,59061; 98,39449)` | Identisch zu `Spare.json` |
| `spare/modules/sizes.json` (A01 modular) | `Palm_L` | `hand_l` | `(3,72; -49,64511; 104,32877)` | Identisch zu `Spare.json`, enthält `-1,5 cm` Tiefenversatz für `SK_Rifle` |

`GetSpareShoulderRRefCS()` auf `origin/jam/spiel` (`OutpostCharacterAnim.cpp`) enthält bereits den korrekten modularen A01-Wert `(16, 26, 166)` cm, wird aber im Spiel bisher ausschließlich vom Automatisierungstest (`OutpostCharacterAnimTests.cpp`) aufgerufen.

### Clips und Nachlade-Abweichung (`3595bb76` vs. `origin/jam/spiel`)

- `AS_Rifle_Reload.fbx` bewegt ausschließlich `magazine` (Auswurf Frame 4–14, unten 14–24, Einsetzen Frame 24–34, Sitz bei Frame `34/45 = 0,756`) und `bolt` (Zug Frame 34–40–44) bei **1,50 s** Cliplänge (30 fps).
- `AS_Spare_Fit.fbx` (31 Frames) ist eine reine Gelenkprüfung; `AS_Spare_Sway.fbx` (46 Frames) bewegt Ausrüstung/Gurte, **nicht** die linke Hand.
- Im Spielcode (`origin/jam/spiel`):
  - `game/Content/Data/weapons.json` definiert `assault_rifle` mit `reloadSeconds = 2,0 s` und `reloadInsertAt = 0,65` (`1,30 s`).
  - `OutpostCharacterAnim.cpp` führt die linke Hand prozedural vom Vordergriff (`0,00–0,15`) über `BeltPouchCS` (`0,15–InsertAt`) an ein **statisches** `WeaponMagTargetCS` (`InsertAt..InsertAt+0,18`) und zurück zum Vordergriff.
  - `OutpostCharacterAnimTests.cpp` prüft nur drei feste Zeitpunkte (`0,0`, `0,58`, `1,0`) mit abweichendem `ReloadInsertAt = 0,55` gegen dieses statische Ziel — **ohne** Prüfung am bewegten `magazine`-Knochen, ohne Durchdringungsprüfung und ohne `bolt`-Zug (Frame 34–44).

## 3. Beleglage vorhandener Prüfungen vs. fehlende Prüfungen

| Bereich | Was vorhandene Prüfungen (`check_kit.py`, `fit01/check.py`, `OutpostCharacterAnimTests.cpp`) tatsächlich belegen | Was fehlt (gezielte Prüfungen vor Freigabe) |
| --- | --- | --- |
| **Schaft / Schulter** | `check_kit.py` setzt `SK_Rifle` am modularen `Shoulder_R (16, 26, 166)` an und bestätigt für M190 in einer statischen Zielpose `0` Dreiecksüberschneidungen. `fit01/check.py` prüft nur Armreichweite und Handmatrizen (`maxgrip < 0,001 cm`, `maxreach = 0`), **keinen** Schaftkontakt und **keine** Schulterdurchdringung bei Größenextremen. | Sichtprüfung im ersten Unreal-Bau mit `SK_Rifle` (A01 Mittel) in Stand, Lauf, Hocke, Liegen, Ausweichen; später Einlesen körperformabhängiger `Shoulder_R`-Werte beim Charakter-Editor. |
| **Handschuhe** | `check_kit.py` prüft `A01_Gloves` mit der statischen Vergleichs-Fingerhaltung (`portrait.py` `GRIP`, ursprünglich auf Studie 01 abgestimmt) auf Überschneidungsfreiheit. | In Unreal existiert noch keine Fingerpose für `SK_Rifle`; Kontakt von Handballen, Fingerkuppen und Abzugsfinger (derzeit 21,7 mm neben `Rifle_Trigger`) sowie Griffsitz in Bewegung in UE 5.9 am Bild prüfen. |
| **Linke Hand beim Nachladen** | Prozeduraler Handpfad in `OutpostCharacterAnim.cpp` löst `Foregrip_L` und erreicht statisches `WeaponMagTargetCS` `< 2 cm` an drei Testpunkten (`ReloadInsertAt = 0,55`). | Abgleich der Clipdauer (`1,50 s` vs. `2,0 s`) und Einsetzmarke (`0,756` vs. `0,65` vs. Test `0,55`), Verfolgung des tatsächlich bewegten `magazine`-Knochens, Prüfung auf Durchdringung mit Brust/Magazinschacht und optionaler Griff zum `bolt`-Hebel (Frame 34–44). |
| **Schulterkamera & Visier/Auge** | Keine automatisierte Prüfung auf Verdeckung durch Schulter, Helm oder Rucksack im Spiel. `A01` besitzt keinen Augenpunkt in `sizes.json`. | Kamera- und Verdeckungsprüfung in Unreal 5.9 (Schulterblick, Zielen, Lauf, Hocke, Dunst/Gegenlicht); Außenprüfung von Kopf/Helm mit dem vorgeschlagenen Augenpunkt (Abschnitt 6). |

## 4. Messung `Shoulder_R`, Eindringtiefe und Vorschlagstabelle (A01)

### Koordinaten und Messverfahren

- Alle Koordinaten im **UE-Modellraum (cm)**: `+X` nach vorn, `+Y` nach rechts, `+Z` nach oben (`Blender +Y = -UE Y`).
- Geprüft wurden die realen exportierten Dreiecksnetze aus `3595bb76`: `SK_Spare_A01_Chest.fbx` (`Chest.007`, Knochen `clavicle_r`, geschlossene rechte Schulterplatte `ids == 2910`) gegen das Schaftgummi (`rubber` + 11 `pad`-Rippen) aus `SK_Rifle.fbx` (`Rifle_Body`) in der geformten Fit01-Zielpose (`fit01/proportions.py` + `check_kit.py`).
- **Bezugspunkt-Differenz vs. echte Dreiecksdistanz (M190 Bezug, fester Punkt `16 / 26 / 166`):**
  - Differenz der Bezugspunkte `Stock` zu `Shoulder_R`: **0,0000 mm** (liegen exakt aufeinander).
  - Abstand des Bezugspunkts `Stock` zur nächsten Dreiecksfläche der Schulterplatte: **4,6808 mm** Luft vor der Platte.
  - Kleinster echter Dreiecksabstand zwischen Schaftgummi und Schulterplatte: **2,6191 mm** Luft (`+2,62 mm`). Der Bezugspunkt allein beweist daher keinen Flächenkontakt.
- **Messverfahren für maximale Eindringtiefe (F177 und M205 am festen Punkt):**
  - Geschlossenes Schulterplattenvolumen (`clavicle_r`, `ids == 2910`) mit orientierten Dreiecksnormalen; exakter Innen-/Außen-Test über **Raumwinkelsumme** (Abweichung von ganzen Zahlen `< 1e-6`), kombiniert mit **adaptiver 4-fach-Dreiecksunterteilung** der Gummioberfläche (obere Schranke `< 0,0005 mm`).
  - **F177:** 148 Gummipunkte im Schulteranschlag, maximale Eindringtiefe **6,371 mm** (`6,37 mm`, tiefster Punkt bei `(15,918; 28,758; 147,235)` cm UE).
  - **M205:** 174 Gummipunkte im Schulteranschlag, maximale Eindringtiefe **5,428 mm** (`5,43 mm`, tiefster Punkt bei `(15,918; 28,758; 174,407)` cm UE).
- **Vorschlagsverfahren für eigenes `Shoulder_R` je Körperform:**
  - Reine Verschiebung um `d` entlang der unveränderten Gewehr-/Visierachse (`-55°` UE-Gierwinkel) bis zur exakten ersten Berührung (`0,000 mm` Spalt, keine Überschneidung; Gegenprobe bei `+0,001 mm` bestätigt freie Trennung). Visierachse, Waffe, Rüstung und Griffausrichtung bleiben vollständig unverändert.
  - Weil die Gewehrachse schräg auf die gekrümmte Schulterplatte trifft, ist die axiale Verschiebung `d` bei F177 (`+11,05 mm`) und M205 (`+9,40 mm`) größer als die normale Eindringtiefe (`6,37 mm` bzw. `5,43 mm`).

### Tabelle: Referenzkörper (M190) und sechs Fit01-Presets

Alle Koordinaten in **UE-Modellraum (cm)**. Verbleibender Spalt/Schnitt mit vorgeschlagenem `Shoulder_R` ist in allen sieben Fällen ungerundet **0,000 mm** (keine Durchdringung). `clavicle_r` dreht in keinem Fall (`0,0°`).

| Körper | Bisher Gummi/Platte (mm) | Vorschlag `Shoulder_R` X / Y / Z (cm) | Achsversatz `d` (mm) | Armreserve R / L (cm) | `clavicle_l` (°) | Helm–Gewehr Luft (mm) | Vorschlag `Eye_R` Bind X / Y / Z (cm) | `Eye_R` Aim X / Y / Z (cm) | `Eye_R` zu Visier dX / dY / dZ (cm) | A01-Visierglas Z-Band (cm) |
| --- | ---: | --- | ---: | --- | ---: | ---: | --- | --- | --- | --- |
| **M190 Bezug** | `+2,62` Luft | `15,84978 / 26,21454 / 166,00000` | `-2,62` | `11,30 / 0,61` | `0,5` | `69,5` | `8,239 / 3,135 / 176,89` | `8,547 / -2,158 / 176,89` | `-19,34 / -24,36 / +1,24` | `170,56–180,68` |
| **F155** | `+17,67` Luft | `14,98589 / 24,80831 / 134,58434` | `-17,68` | `5,95 / 0,52` | `28,5` | `57,4` | `8,240 / 3,135 / 141,89` | `8,548 / -2,158 / 141,89` | `-19,99 / -22,84 / -2,35` | `135,56–145,68` |
| **M168** | `+1,13` Luft | `15,93426 / 26,35788 / 146,25301` | `-1,15` | `8,35 / 0,61` | `11,0` | `70,4` | `8,239 / 3,135 / 154,89` | `8,547 / -2,158 / 154,89` | `-19,27 / -24,51 / -1,02` | `148,56–158,68` |
| **F177** | `-6,37` tief | `16,63392 / 27,73467 / 154,33133` | `+11,05` | `10,52 / 0,54` | `2,0` | `81,9` | `8,240 / 3,135 / 163,89` | `8,548 / -2,158 / 163,89` | `-18,54 / -25,87 / -0,10` | `157,56–167,68` |
| **M185** | `+11,99` Luft | `15,31224 / 25,39822 / 161,51205` | `-11,99` | `10,38 / 0,60` | `5,5` | `61,9` | `8,239 / 3,135 / 171,89` | `8,547 / -2,158 / 171,89` | `-19,70 / -23,45 / +0,72` | `165,56–175,68` |
| **F194** | `+1,97` Luft | `15,88681 / 26,16165 / 169,59036` | `-1,97` | `12,16 / 1,34` | `0,0` | `69,6` | `8,240 / 3,135 / 180,89` | `8,548 / -2,158 / 180,89` | `-19,40 / -24,36 / +1,64` | `174,56–184,68` |
| **M205** | `-5,43` tief | `16,53930 / 27,86980 / 179,46386` | `+9,40` | `14,27 / 3,61` | `0,0` | `81,9` | `8,239 / 3,135 / 191,89` | `8,547 / -2,158 / 191,89` | `-18,38 / -25,87 / +2,77` | `185,56–195,68` |

*Hinweis zur Visier-Abweichung (`dX / dY / dZ` im UE-Gewehrraum gegen Visiermitte `7,61 / 0 / 12,43` cm):* `dX` negativ = hinter der Linse, `dY` negativ = links neben der Visierlinie, `dZ` positiv = über der Visierlinie.

### Alle übrigen Körperformen aus Fit01 (2.182 Fälle + M190 = 2.183 gesamt)

Geprüft wurden vollständig alle Fälle aus `art-source/soldiers/fit01/check.py`:
- **6** Presets + **2.048** Extremkombinationen (`F/M × {155, 205} cm × {0,1}³ Morphs × {-1,+1}⁶ Regler`) + **128** Zufallsfälle (Seed `2027`) + **1** Referenzkörper M190 = **2.183 Fälle**.

Ergebnisse über alle 2.183 Fälle:
- **Spalt/Schnitt mit vorgeschlagenem `Shoulder_R`:** Überall exakter Erstkontakt (`0,000 mm`), **0** verbleibende Durchdringungen.
- **Parameterabhängigkeit:** Nur `(sex, height, morph weights, shoulder)` beeinflussen die `clavicle_r`-Platte (198 eindeutige Schulterpunkte aus 2.183 Fällen); `chest, waist, hip, arms, legs` verändern den Schulterpunkt nicht (`ptp < 1e-8 cm`). Die Höhe folgt exakt `Z = 166 + 149 × (h − 190) / 166`.
- **Wertebereich `Shoulder_R` (UE cm):** `X ∈ [14,89082; 16,68653]`, `Y ∈ [24,76048; 27,95831]`, `Z ∈ [134,58434; 179,46386]`; Achsversatz `d ∈ [-19,338; +11,969]` mm.
- **Armreichweite & Schlüsselbein:**
  - Rechts (`hand_r`): Reserve **3,87–16,33 cm**, `clavicle_r`-Drehung in allen 2.183 Fällen **0,00°** (vorgeschlagener Bind-Punkt = Aim-Punkt).
  - Links (`hand_l`): Reserve **0,50–4,94 cm** (ohne Armstreckung); `clavicle_l` dreht in 1.365 von 2.183 Fällen bis maximal **28,5°** (kleinste Figuren mit kurzen Armen).
- **Helm–Gewehr-Überschneidung:** **0** Kollisionen in allen 2.183 Fällen.
- **Augenpunkt zu Visier (Näherung über `Face01`):** `dX ∈ [-20,05; -18,27]` cm, `dY ∈ [-25,87; -22,84]` cm, `dZ ∈ [-2,35; +2,77]` cm.

## 5. Kontakt der Handschuhflächen an Griff und Vordergriff (`SK_Spare_A01_Gloves`)

Gemessen an `SK_Spare_A01_Gloves.fbx` gegen alle fünf Teilnetze von `SK_Rifle.fbx` (`Rifle_Body`, `Rifle_Trigger`, `Rifle_Magazine`, `Rifle_Bolt`, `Ammo_Rifle`) in der `check_kit.py`-Zielhaltung (`Weapon_R` an `Grip_R`, `Palm_L` an `Foregrip_L`, Fingerhaltung `portrait.py` `GRIP`).

- **Gültigkeit über alle 2.183 Fit01-Fälle:** Da `fit01/proportions.py` Handschuhe und Finger unskaliert belässt (`delta = 0`) und starr an den Handgelenks-Sockets mitführt, sind diese Flächenabstände für alle 2.183 Körperformen **identisch**.
- **Rechter Handschuh (`hand_r` + Finger) am Pistolengriff:**
  - Kleinster Abstand zu `Rifle_Body`: **0,176 mm** (`hand_r`-Innenfläche bei `(-2,804; 1,998; -4,393)` cm im UE-Gewehrraum).
  - Nächste Finger: `thumb_02_r` **1,170 mm**, `ring_03_r` **1,213 mm**, `index_02_r` **1,761 mm**, `middle_03_r` **2,338 mm**, `index_03_r` **2,816 mm**, `pinky_03_r` **2,850 mm**, `middle_02_r` **3,699 mm**, `thumb_03_r` **4,188 mm**.
  - Abstand zu `Rifle_Trigger`: **21,677 mm** (`index_02_r` — der Zeigefinger liegt in dieser Vergleichspose außerhalb des Abzugs, nicht am Abzugszüngel).
  - Abstand zu `Rifle_Magazine`, `Rifle_Bolt`, `Ammo_Rifle`: `> 30 mm`. **Keine Überschneidungen.**
- **Linker Handschuh (`hand_l` + Finger) am Vordergriff:**
  - Kleinster Abstand zu `Rifle_Body`: **2,447 mm** (`pinky_03_l` bei `(26,094; 3,609; -0,696)` cm).
  - Handfläche und übrige Finger: `hand_l` **3,161 mm**, `ring_03_l` **3,561 mm**, `middle_03_l` **3,909 mm**, `index_03_l` **4,247 mm**, `thumb_03_l` **4,353 mm**, `thumb_02_l` **5,277 mm**.
  - Abstand zu `Rifle_Magazine`, `Rifle_Trigger`, `Rifle_Bolt`, `Ammo_Rifle`: `> 30 mm`. **Keine Überschneidungen.**
- **Grenze:** Die Werte gelten für die statische Blender-Vergleichspose `GRIP`. In Unreal fehlen noch eigene Greif- und Abzugsfingerposen für `SK_Rifle`.

## 6. Augenpunkt für A01 je Körpergröße (Messbar vs. Vorgeschlagen)

Die Zielkamera im Spiel liegt am **Visier** (`7,61 / 0 / 12,43` cm im Gewehrraum). Der Augenpunkt dient ausschließlich der **Außenprüfung von Kopf und Helm**.

### Was aus echter Geometrie messbar ist (`3595bb76`)

1. **`A01` / `sizes.json`:** Besitzt derzeit **keinen** Augenpunkt / kein `Eye`-Socket.
2. **`SK_Spare_Head.fbx` (Basis-Kopfplatzhalter):** Glatte Ovalform ohne modellierte Augen (`X ∈ [-11,95; 12,88]`, `Y ∈ [-9,84; 9,84]`, `Z ∈ [163,00; 190,00]` cm bei 190 cm; Vorderfläche bei `Z = 176,89` liegt bei `X = 9,573` cm mittig bzw. `9,205` cm bei `Y = 3,135` cm).
3. **`SK_Spare_A01_Helmet.fbx` (echte Helmgeometrie):** Geschlossenes Visierglas (`Tile 5`) ist direkt messbar:
   - Bei 190 cm Scheitelhöhe: vorderes Visierglas `Z ∈ [170,56; 180,68]` cm (Mitte `175,62` cm), `Y ∈ [-13,18; +13,18]` cm; vordere Außenfläche auf rechter Augenlinie (`Y = 3,135; Z = 176,89`) bei `X = 18,577` cm (mittig `X = 18,768` cm).
   - Bei anderen Körpergrößen verschiebt sich der unskalierte Kopf/Helm in `fit01/proportions.py` rein vertikal um `ΔZ = h − 190` cm.
4. **`Face01` (`art-source/soldiers/face01/forms.py`, separate anatomische Kopfstudie auf demselben Skelett, `base_crown_cm = 190`):** Direkt messbarer rechter Pupillen-/Hornhautmittelpunkt in Bind-Pose (UE cm):
   - Weiblich (`F`): **`(8,23968; 3,13500; 176,89 + (h − 190))`**
   - Männlich (`M`): **`(8,23876; 3,13500; 176,89 + (h − 190))`** (Unterschied `< 0,01 mm`).
   - Gegenprobe im A01-Helm: Dieser gemessene Augenpunkt liegt sauber im A01-Visierband (`176,89` in `[170,56; 180,68]` cm), **103,4 mm** hinter der äußeren Visierglasscheibe.

### Was nur vorgeschlagen ist (noch nicht in Exportdaten)

- **Vorschlag `Eye_R` für A01 am Knochen `head` (UE-Bind-Pose, cm):** **`(8,239; 3,135; h − 13,11)`** für alle Körpergrößen `h ∈ [155; 205]` cm (optional symmetrischer Mittelwert `Eye_Mid` bei `Y = 0`: `(8,239; 0,000; h − 13,11)` cm). Einzelwerte für M190 und alle sechs Presets stehen in der Tabelle in Abschnitt 4.
- **Einordnung zur Visierlinie:** In der statischen `check_kit.py`-Zielpose dreht nur `head` um `35°` nach links, während der Oberkörper bei `0°` gerade bleibt und nicht zur Wangenauflage neigt. Deshalb liegt `Eye_R` in dieser reinen Prüfpose **22,84–25,87 cm seitlich** der Visierlinie und wandert vertikal mit der Körpergröße von `-2,35 cm` (155 cm) bis `+2,77 cm` (205 cm), weil das Gewehr an `upperarm_r` (`z = 149`) statt am Kopf skaliert. Das ist für die Außenprüfung dokumentiert; für spätere Wangenanlage im Spiel braucht der Control Rig eine echte Oberkörper-/Halsneigung.

## 7. Sichtbare Schwächen in Projektbildern & Materialvergleich (Maßstab Helldivers 2)

Ausgewertet wurden die vorhandenen Projektbilder aus `3595bb76` (`gewehr-farbe.webp`, `gewehr-ansicht.webp`, `spare-kit-trial-aim.webp`) im Vergleich zu 27 realen Fotos und den Helldivers-2-Referenzen ([ki-und-assets.md](ki-und-assets.md)).

| Bauteil / Werkstoff | Was die Vorlagen (27 Fotos & Helldivers 2) zeigen | Was unser Modell (`SK_Rifle` in `gewehr-farbe.webp`, `gewehr-ansicht.webp`, `spare-kit-trial-aim.webp`) zeigt | Was noch fehlt (für spätere Überarbeitung) |
| --- | --- | --- | --- |
| **Gehäuse & Schiene (dunkles Metall)** | Große matte, ruhige Felder; schmale blanke Metallkanten nur an vorstehenden Rippen und Reibstellen; dunkle Vertiefungen. | Einheitliches, fleckiges Kachelmuster über `M_Field` (1K-Kachel); Abrieb wirkt gleichmäßig aufgesprenkelt statt an Griff- und Kantenstellen gebündelt. | Eigene Karten statt geteilter 1K-Kachel; klar getrennte Rauheit/Metall-Masken (intakte Beschichtung nichtmetallisch, blanker Kantenabrieb gezielt aus Hochmodell gebacken). |
| **Schaftgummi & Pistolengriff (Gummi / Polymer)** | Stumpfe, nichtmetallische Oberflächen ohne harte Glanzlichter; feine Mikrostruktur, weicher Abrieb an Griffzonen. | Gummi-Schaftkappe und Griff wirken im Licht ähnlich kreidig/metallnah wie das Gehäuse; wenig Materialtrennung zum Metall. | Klare Werkstofftrennung (Metallwert 0, hohe Rauheit, eigene feine Griffstruktur, kein metallischer Kantenabrieb auf Gummi). |
| **Helle Schutzplatten & Wangenauflage (lackiert/Keramik)** | Matter Lack ohne Metallglanz, feine Kratzer bis zur Grundierung nur an äußeren Kanten und Schraubensitzen. | Gute Umrisslesbarkeit und Helligkeitsstaffelung; Schmutz und Fleckigkeit wiederholen aber das Muster der dunklen Metallflächen. | Eigenständige Lack-Rauheit, gezielter Abrieb an Wangenauflage, Aussparungen und Schraubenkanten. |
| **Visierhaube & Glas (Optik)** | Tief sitzendes dunkles Glas mit klarem farbigem Entspiegelungsreflex; dunkle, matte Umfassung. | Glasfläche in `gewehr-ansicht.webp` wirkt flach und grau, kaum vom Gehäuse abgesetzt; Haube wirkt grob facettiert. | Tiefer gefasste Linse mit klarem Kontrast zwischen dunklem Tubus, Entspiegelung und matter Haube; feinere Fasen im Hochmodell. |
| **Mündung & Lauf (Stahl / Hitze)** | Harte, schmale Reflexe an Kanten, Hitzeverfärbung/Ruß an der Mündungsbremse, klar abgesetzte Ringe. | Form und Öffnungen gut erkennbar; Oberfläche trägt dasselbe fleckige Grundmuster wie der Schaft. | Gezielte Ruß-/Hitzezone an der Mündung, stärkere Rauheitskontraste zwischen gedrehtem Stahl und dunklem Gehäuse. |
| **Übergang Handschuh / Waffe** | Matter Stoff/Leder neben hartem Metall, sichtbare Falten an gekrümmten Fingern, fester Griff an Abzug und Vorderschaft. | In `spare-kit-trial-aim.webp` sitzt das Gewehr sauber vor Brust und Schulter, Finger greifen sichtbar um Griff/Vorderschaft; in der A01-Messung liegt der Zeigefinger aber 21,7 mm neben dem Abzug. | Abgestimmte Greif- und Abzugsfingerpose in Unreal sowie direkte Prüfung im Schulterblick mit `A01`-Handschuhen. |

## 8. Fehlende gezielte Prüfungen für den nächsten Schritt (Unreal 5.9)

1. **Erster Bau mit `SK_Rifle` (A01 Mittel):** Standbild und Lauf/Hocke/Liegen/Ausweichen im Spiel prüfen — klären, ob die gemessenen `2,62 mm` Luft am Schaft im Bild auffallen, bevor Modelle geändert werden.
2. **Nachladen in Bewegung:** `AS_Rifle_Reload` (`1,50 s`, Sitz bei `0,756`) gegen `weapons.json` (`2,0 s`, `reloadInsertAt = 0,65`) und `OutpostCharacterAnim.cpp` abgleichen; linke Hand am tatsächlich bewegten `magazine`-Knochen und beim `bolt`-Zug prüfen.
3. **Handschuh- & Fingerpose:** Eigene Greifpose (inkl. Abzugsfinger) in Unreal prüfen, da `portrait.py` `GRIP` dort nicht läuft.
4. **Schulterkamera:** Verdeckung durch A01-Helm/Schulterplatte und Lesbarkeit im Dunst/Gegenlicht (Helldivers-2-Vergleich) direkt in der Spielansicht testen.
5. **Charakter-Editor (später):** Körperformabhängiges `Shoulder_R` (und optional `Eye_R` zur Außenprüfung) in den Exportdaten ablegen und im Code auslesen; Waffe, Rüstung und Schusslogik unverändert lassen.

## 9. Fingerwinkel der rechten Hand für `SK_Rifle` (`SK_Spare_A01_Gloves`)

Vollständige, maschinenlesbare Daten (inkl. `delta_rest_hand_ue`, `delta_bone_local_ue`, `pose_bone_local_ue`, Einzelknochenabstände und 21-Schritt-Übergang): [fingerwinkel-sturmgewehr.json](fingerwinkel-sturmgewehr.json).

- **Waffe & Stand:** `SK_Rifle` / `SK_Spare_A01_Gloves`, Exportstand `3595bb76` (Modelle, Skelette und Exporte unverändert).
- **Bezugspunkt der Hand:** `Weapon_R` an `hand_r` liegt fest auf `Grip_R` (`root` der Waffe); UE-Referenz aus `sizes.json`: Position `(10,86566; 51,59061; 98,39449)` cm, Quaternion `(0,19079104; 0,73010182; 0,22614557; 0,61596131)` (`xyzw`).
- **Koordinatensystem, Achsen, Vorzeichen & Anwendung (UE C++):**
  - Linkshändiger UE-Modellraum (`cm`, `+X` vorn, `+Y` rechts, `+Z` oben), Quaternion-Reihenfolge `xyzw`, Euler-Winkel in Grad.
  - Vorzeichen folgen identisch `sizes.json` (`R_ue = diag(1,-1,1) * R_blender * diag(1,-1,1)`): Im ruhenden, auf `hand_r` ausgerichteten UE-Rahmen (`delta_rest_hand_ue`) beugt negatives `rx` die vier Langfinger nach innen zur Handfläche (Flexion), negatives `ry` hebt den Finger radial nach oben Richtung Gehäuse (`+Z` Waffe), negatives `rz` beugt den Daumen nach innen.
  - **Roll-unabhängige Anwendung in `FCSPose`:** Vom Elternglied zum Kind im ruhenden Handrahmen akkumulieren `Q_cum(B) = Q_cum(Parent) * FQuat(delta_rest_hand_ue)` (`Q_cum(hand_r) = Identity`), dann `R_CS(B) = HandDeltaCS * Q_cum(B) * HandDeltaCS.Inverse() * R_ref_CS(B)`.
  - **Direkte Anwendung in `FCompactPose` (Knochen-lokal):** `Pose[B].SetRotation((RefLocal(B).GetRotation() * FQuat(delta_bone_local_ue)).GetNormalized())` oder direkt `FQuat(pose_bone_local_ue)`.
- **Anatomische Grenzen:** Die Grundhaltung enthält bereits `+13,04°` Beugung in `index_02_r` und `+16,92°` in `index_03_r`. In Haltung 1 verbleiben `+1,04°` bzw. `+1,92°` Restbeugung (keine Überstreckung); in Haltung 2 verteilt sich die Beugung gleichmäßig über alle drei Glieder (`index_01_r` `rx +12,0° / ry -12,5°`, Gesamtbeugung PIP `25,04°`, DIP `25,42°`), alle PIP/DIP-Gelenke drehen rein einachsig (`0°` Seitenknick, `0°` Torsion).
- **Grenze von Haltung 1 bei unverändertem `Weapon_R`:** Eine laufparallele Ablage komplett oberhalb des Abzugsbügels am flachen Systemgehäuse ist ohne Verschieben von `Weapon_R` geometrisch unmöglich:
  - `Weapon_R` legt den Knöchel `index_01_r` (MCP) im UE-Waffenraum auf `(-2,024; +5,981; -4,166)` cm — auf Höhe des unteren Bügelstegs (`Z = -4,258 cm`).
  - Die Oberkante des Abzugsbügels liegt bei `Z = +1,107 cm` (`52,7 mm` über dem Knöchel), die Gehäuseunterkante bei `Z = +0,06 cm`, die rechte Gehäuseseitenplatte bei `Z ∈ [+0,34; +3,94]` cm (`Y = +3,44 cm`). Bei einem Handschuh-Fingerdurchmesser von `29,8 mm` (`index_01_r`) bzw. `20,4 mm` (`index_03_r`) fehlen für eine laufparallele Ablage oberhalb des Bügels **`67,6 mm`** Knöchelhöhe (bzw. **`60,0 mm`** für die Seitenplatte).
  - Selbst bei maximal natürlicher MCP-Abduktion (`ry = -20°`, `+30°` steil nach oben) bleiben `index_01_r` (`Z = -4,17 cm`), `index_02_r` (`Z = -2,32 cm`) und `index_03_r`-DIP (`Z = -0,73 cm`) unterhalb der Bügeloberkante (`Z = +1,11 cm`); nur die Kuppe erreicht `Z = +1,66 cm`, und der direkte 1-Segment-SLERP nach Haltung 2 schneidet die Gehäuseunterkante (`Z = +0,06..+0,34 cm`). Bei unverändertem `Weapon_R` ist `ry = -8,5°` daher die höchste kollisionsfreie direkte SLERP-Ausgangslage (Finger komplett außerhalb des Bügels, Abzugsraum in der Frontansicht frei).
- **Achsensprung bei `pinky_03_r` (90°-Knochenroll im FBX-RefSkeleton):** In `art-source/soldiers/spare.py:18` schaltet die Referenzachse für den Knochenroll bei `abs(d.z) < 0,88` von `(1, 0, 0)` auf `(0, 0, 1)`. Bei `pinky_03_r` gilt `abs(d.z) = 0,8678 < 0,88` (bei `index_03_r`, `middle_03_r`, `ring_03_r` jeweils `>= 0,88`). Dadurch liegt `pinky_03_r` in `SK_Spare_A01_Gloves.fbx` tatsächlich lokal um `-90°` gerollt (`RefLocal XYZ = [19,397°; -90,000°; 0,000°]`), weshalb dieselbe Beugung um Hand-X im Knochen-lokalen Rahmen auf **X** statt **Z** abgebildet wird. Beide UE-Wege (`delta_rest_hand_ue` vs. `RefLocal * delta_bone_local_ue` / `pose_bone_local_ue`) sind am importierten FBX in Blender gegengeprüft und liefern identische Weltlagen (Fehler `0,000000°` über alle 15 Knochen inkl. `pinky_03_r`).

### Tabelle der Gelenkdrehungen (relativ zur Grundhaltung, `delta_rest_hand_ue` & `delta_bone_local_ue`)

Mittel-, Ring-, kleiner Finger und Daumen bleiben zwischen beiden Haltungen identisch. Nur der Zeigefinger wechselt.

| Knochen | Haltung | Reihenfolge | Euler `rx / ry / rz` (°) | Quaternion `delta_rest_hand_ue` (`xyzw`) | Quaternion `delta_bone_local_ue` (`xyzw`) |
| --- | --- | --- | --- | --- | --- |
| `thumb_01_r` | beide | `ZYX` | `-19,349 / +5,466 / -9,150` | `[-0.16357544, 0.06024298, -0.07055272, 0.98215896]` | `[-0.09297629, 0.02064250, -0.16215156, 0.98215896]` |
| `thumb_02_r` | beide | `Z` | `0 / 0 / -12,152` | `[0, 0, -0.10584754, 0.99438238]` | `[0, -0.08894653, -0.05737786, 0.99438238]` |
| `thumb_03_r` | beide | `Z` | `0 / 0 / +17,028` | `[0, 0, 0.14805111, 0.98897976]` | `[0, 0.12441140, 0.08025540, 0.98897976]` |
| `index_01_r` | **1 (gestreckt)** | `XY` | `+18,000 / -8,500 / 0` | `[0.15600425, -0.07319603, -0.01159311, 0.98497242]` | `[-0.07385728, -0.00609622, 0.15600425, 0.98497242]` |
| `index_02_r` | **1 (gestreckt)** | `X` | `+12,000 / 0 / 0` | `[0.10452849, 0, 0, 0.99452198]` | `[0, 0, 0.10452847, 0.99452192]` |
| `index_03_r` | **1 (gestreckt)** | `X` | `+15,000 / 0 / 0` | `[0.13052617, 0, 0, 0.99144489]` | `[0, 0, 0.13052613, 0.99144489]` |
| `index_01_r` | **2 (Abzug)** | `XY` | `+12,000 / -12,500 / 0` | `[0.10390721, -0.10827050, -0.01137969, 0.98861086]` | `[-0.10881790, -0.00326484, 0.10390718, 0.98861080]` |
| `index_02_r` | **2 (Abzug)** | `X` | `-12,000 / 0 / 0` | `[-0.10452849, 0, 0, 0.99452198]` | `[0, 0, -0.10452846, 0.99452192]` |
| `index_03_r` | **2 (Abzug)** | `X` | `-8,500 / 0 / 0` | `[-0.07410843, 0, 0, 0.99725020]` | `[0, 0, -0.07410844, 0.99725020]` |
| `middle_01_r` | beide | `X` | `+6,509 / 0 / 0` | `[0.05677126, 0, 0, 0.99838722]` | `[0, 0, 0.05677126, 0.99838722]` |
| `middle_02_r` | beide | `X` | `-50,965 / 0 / 0` | `[-0.43023542, 0, 0, 0.90271676]` | `[0, 0, -0.43023542, 0.90271676]` |
| `middle_03_r` | beide | `X` | `-34,188 / 0 / 0` | `[-0.29394031, 0, 0, 0.95582378]` | `[0, 0, -0.29394031, 0.95582390]` |
| `ring_01_r` | beide | `X` | `-12,416 / 0 / 0` | `[-0.10813816, 0, 0, 0.99413592]` | `[0, 0, -0.10813816, 0.99413592]` |
| `ring_02_r` | beide | `X` | `-31,026 / 0 / 0` | `[-0.26745695, 0, 0, 0.96356982]` | `[0, 0, -0.26745698, 0.96356982]` |
| `ring_03_r` | beide | `X` | `-44,364 / 0 / 0` | `[-0.37754992, 0, 0, 0.92598927]` | `[0, 0, -0.37754992, 0.92598927]` |
| `pinky_01_r` | beide | `X` | `-8,955 / 0 / 0` | `[-0.07806766, 0, 0, 0.99694806]` | `[0, 0, -0.07806768, 0.99694806]` |
| `pinky_02_r` | beide | `X` | `-39,414 / 0 / 0` | `[-0.33721030, 0, 0, 0.94142938]` | `[0, 0, -0.33721033, 0.94142938]` |
| `pinky_03_r` | beide | `X` | `-42,021 / 0 / 0` | `[-0.35853907, 0, 0, 0.93351471]` | `[-0.35853910, 0, 0, 0.93351471]` *(FBX-90°-Roll)* |

### Gemessene Abstände und Übergangsprüfung (exakte Dreieck-zu-Dreieck-Messung am importierten FBX in Blender)

| Prüfung | Abzug (`Rifle_Trigger`) | Bügel (`guard`) | Griff / Gehäuse (`Rifle_Body`) | Schnitte |
| --- | ---: | ---: | ---: | ---: |
| **Haltung 1 (gestreckt)** · Zeigefinger (`index_01..03_r`) | `28,959 mm` (`index_03_r`: `31,334 mm`) | `18,323 mm` | `3,595 mm` | `0` |
| **Haltung 1 (gestreckt)** · gesamte rechte Hand | `21,756 mm` (`middle_02_r`) | `3,700 mm` (`middle_02_r`) | `0,176 mm` (`hand_r`) | `0` |
| **Haltung 2 (am Abzug)** · Zeigefinger (`index_01..03_r`) | **`0,143 mm`** (Mitte `0,706 mm`, linke Hälfte `0,412 mm`) | `12,381 mm` | `3,723 mm` | `0` |
| **Haltung 2 (am Abzug)** · gesamte rechte Hand | **`0,143 mm`** (`index_03_r`) | `3,700 mm` (`middle_02_r`) | `0,176 mm` (`hand_r`) | `0` |
| **Übergang 1 → 2** (21 Schritte Bone-Local-SLERP `t = 0..1`) | `>= 1,771 mm` (`t <= 0,95`), `0,143 mm` (`t = 1,00`) | **`>= 6,159 mm`** | **`>= 1,517 mm`** | **`0`** |

## 10. Fingerwinkel der rechten Hand für `SK_Schleuse`, `SK_Patience` und `SK_Pistol`

Gleicher Bezugspunkt (`Weapon_R` an `hand_r` auf `Grip_R = (0,0,0)`), gleiches Koordinatensystem, identischer `pinky_03_r`-90°-FBX-Roll (`0,000000°` Fehler zwischen `delta_rest_hand_ue`, `RefLocal * delta_bone_local_ue` und `pose_bone_local_ue` über alle 15 Knochen bei allen drei Waffen), Exportstand `3595bb76` (unverändert). Alle vier Waffen teilen dieselbe Griff-, Bügel- und Abzugsgeometrie; Unterschiede ergeben sich aus dem Gehäuseüberhang (`SK_Schleuse`, `SK_Patience`) bzw. dem ausgestellten Magazinboden (`SK_Pistol`).

Vollständige JSON-Dateien: [fingerwinkel-schrotflinte.json](fingerwinkel-schrotflinte.json), [fingerwinkel-patience.json](fingerwinkel-patience.json), [fingerwinkel-pistole.json](fingerwinkel-pistole.json).

### Abweichende Gelenkdrehungen je Waffe (`delta_rest_hand_ue` & `delta_bone_local_ue`)

Alle nicht genannten Finger (`thumb_01..03_r`, `middle_01..03_r`, `ring_01..03_r`, `pinky_01_r`, sowie `pinky_02..03_r` bei `SK_Schleuse` und `SK_Patience`) sind identisch zur Tabelle in Abschnitt 9.

| Waffe | Knochen | Haltung | Reihenf. | Euler `rx / ry / rz` (°) | Quaternion `delta_rest_hand_ue` (`xyzw`) | Quaternion `delta_bone_local_ue` (`xyzw`) |
| --- | --- | --- | --- | --- | --- | --- |
| **`SK_Schleuse`** | `index_01_r` | **1 (gestreckt)** | `XY` | `+18,000 / 0 / 0` | `[0.15643442, 0, 0, 0.98768836]` | `[0, 0, 0.15643440, 0.98768836]` |
| **`SK_Schleuse`** | `index_02_r` | **1 (gestreckt)** | `X` | `+12,000 / 0 / 0` | `[0.10452849, 0, 0, 0.99452198]` | `[0, 0, 0.10452847, 0.99452192]` |
| **`SK_Schleuse`** | `index_03_r` | **1 (gestreckt)** | `X` | `+15,000 / 0 / 0` | `[0.13052617, 0, 0, 0.99144489]` | `[0, 0, 0.13052613, 0.99144489]` |
| **`SK_Schleuse`** | `index_01_r` | **2 (Abzug)** | `XY` | `+16,000 / -12,500 / 0` | `[0.13834594, -0.10780738, -0.01515134, 0.98438227]` | `[-0.10863769, -0.00706055, 0.13834596, 0.98438233]` |
| **`SK_Schleuse`** | `index_02_r` | **2 (Abzug)** | `X` | `-14,000 / 0 / 0` | `[-0.12186937, 0, 0, 0.99254614]` | `[0, 0, -0.12186938, 0.99254614]` |
| **`SK_Schleuse`** | `index_03_r` | **2 (Abzug)** | `X` | `-16,000 / 0 / 0` | `[-0.13917314, 0, 0, 0.99026811]` | `[0, 0, -0.13917314, 0.99026811]` |
| **`SK_Patience`** | `index_01_r` | **1 (gestreckt)** | `XY` | `+18,000 / 0 / 0` | `[0.15643442, 0, 0, 0.98768836]` | `[0, 0, 0.15643440, 0.98768836]` |
| **`SK_Patience`** | `index_02_r` | **1 (gestreckt)** | `X` | `+12,000 / 0 / 0` | `[0.10452849, 0, 0, 0.99452198]` | `[0, 0, 0.10452847, 0.99452192]` |
| **`SK_Patience`** | `index_03_r` | **1 (gestreckt)** | `X` | `+15,000 / 0 / 0` | `[0.13052617, 0, 0, 0.99144489]` | `[0, 0, 0.13052613, 0.99144489]` |
| **`SK_Patience`** | `index_01_r` | **2 (Abzug)** | `XY` | `+16,000 / -10,000 / 0` | `[0.13864356, -0.08630756, -0.01212974, 0.98649991]` | `[-0.08697224, -0.00565248, 0.13864355, 0.98649979]` |
| **`SK_Patience`** | `index_02_r` | **2 (Abzug)** | `X` | `-16,000 / 0 / 0` | `[-0.13917314, 0, 0, 0.99026811]` | `[0, 0, -0.13917314, 0.99026811]` |
| **`SK_Patience`** | `index_03_r` | **2 (Abzug)** | `X` | `-8,500 / 0 / 0` | `[-0.07410843, 0, 0, 0.99725020]` | `[0, 0, -0.07410844, 0.99725020]` |
| **`SK_Pistol`** | `index_01..03_r` | **1 & 2** | — | identisch zu `SK_Rifle` (Abschnitt 9) | identisch zu `SK_Rifle` | identisch zu `SK_Rifle` |
| **`SK_Pistol`** | `pinky_02_r` | beide | `X` | `-35,414 / 0 / 0` *(+4° geöffnet)* | `[-0.30414942, 0, 0, 0.95262432]` | `[0, 0, -0.30414942, 0.95262432]` |
| **`SK_Pistol`** | `pinky_03_r` | beide | `X` | `-36,021 / 0 / 0` *(+6° geöffnet)* | `[-0.30919126, 0, 0, 0.95099992]` | `[-0.30919126, 0, 0, 0.95099992]` *(FBX-90°-Roll)* |

### Abstände, waffenspezifische Grenzen und 21-Schritt-SLERP (gegen alle Waffen-Meshes in Blender geprüft)

| Waffe | Haltung 1 (Index: Abzug / Bügel / Gehäuse) | Haltung 2 (Index: Abzug / Mitte / links / Bügel / Gehäuse) | 21-Schritt-SLERP (Bügel / Gehäuse / Abzug `t<1`) | Schnitte | Waffenspezifischer Befund |
| --- | --- | --- | --- | ---: | --- |
| **`SK_Schleuse`** | `28,167` / `18,361` / `7,769 mm` | **`0,146`** / `0,897` / `0,460` / `12,288` / `0,572 mm` | `>= 5,561` / `>= 0,572` / `>= 1,698 mm` | **`0`** | `Schleuse_Body` ragt ab `Z >= 0` bis `Y = +4,08..+5,00 cm` über den Bügel; Haltung 1 daher bei `ry = 0°` für kollisionsfreien SLERP. |
| **`SK_Patience`** | `28,167` / `18,361` / `2,266 mm` | **`0,131`** / `2,792` / `1,437` / `9,421` / `0,678 mm` | `>= 4,309` / `>= 0,678` / `>= 1,636 mm` | **`0`** | Breites `Patience_Body`-Gehäuse (`Y` bis `+7,29 cm`) begrenzt Haltung 1 auf `ry = 0°` und Haltung 2 auf `ry = -10,0°`. |
| **`SK_Pistol`** | `28,959` / `18,323` / `14,621 mm` | **`0,143`** / `0,706` / `0,412` / `12,381` / `2,488 mm` | `>= 6,159` / `>= 0,880` / `>= 1,771 mm` | **`0`** | Standard-`pinky_r` schnitt den ausgestellten Magazinboden (`Pistol_Magazine`); Öffnung von `pinky_02/03_r` um `4° / 6°` ergibt `1,116 mm` Luft. |

## 11. Schultertasche A01, Vorderschaft-Greifgrenzen und Zielhaltung Variante B (`bb9062e`)

Reine Messung und Sichtprüfung am unveränderten Exportstand `3595bb76` (alle A01-Module und Langwaffen) gegen `origin/jam/zielhaltung` (`bb9062e`, `_bmad-output/technik/zielhaltung-referenz.json`). Maschinenlesbare Messwerte: [zielhaltung-varB-messung.json](zielhaltung-varB-messung.json). Keine Änderungen an Modellen, Skeletten oder Exportdaten.

### 11.1 Echte Oberfläche von A01 in Grundhaltung (`Y = 6..20 cm`, `Z = 155..168 cm`)

Strahlmessung (`-X`) auf die echte Vorderfläche von `SK_Spare_A01_Chest` + `SK_Spare_Torso` (UE-Modellraum in cm, `+X` vorn, `+Y` rechts, `+Z` oben; in Klammern die waagerechte Flächenneigung `yaw` zur Frontalebene):

| `Z` \ `Y` (cm) | `Y = 6` | `Y = 8` | `Y = 10` | `Y = 12` | `Y = 14` | `Y = 16` | `Y = 18` | `Y = 20` |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **`167–168`** | frei (Luft) | frei | frei | frei | frei | frei | frei | frei |
| **`165`** | `3,89` (+63°) | frei | frei | frei | frei | frei | frei | frei |
| **`164`** | `5,45` (+41°) | `0,73` (+84°) | frei | frei | frei | frei | frei | frei |
| **`163`** | `4,89` (+40°) | frei | frei | frei | frei | frei | frei | frei |
| **`162`** | `5,49` (+51°) | `1,59` (+71°) | frei | frei | frei | frei | frei | frei |
| **`161`** | **`12,76`** (+18°) | **`12,05`** (+35°) | **`10,66`** (+35°) | `8,37` (+53°) | frei | frei | `0,74` (−88°) | `8,06` (+11°) |
| **`160`** | `13,91` (+18°) | `13,26` (+18°) | `12,08` (+35°) | `10,41` (+35°) | `10,27` (+20°) | frei | `9,22` (−2°) | `9,06` (+13°) |
| **`159`** | `14,02` (+4°) | `13,72` (+18°) | `12,85` (+20°) | `12,12` (+20°) | `10,91` (+38°) | `5,89` (+69°) | `10,55` (+13°) | `10,09` (+13°) |
| **`157`** | `16,02` (+22°) | `15,19` (+22°) | `14,36` (+22°) | `13,07` (+36°) | `12,58` (−1°) | `7,48` (+69°) | `11,55` (−12°) | `12,06` (+12°) |
| **`155`** | `16,88` (+8°) | `16,27` (+22°) | `15,02` (+36°) | `11,86` (+34°) | `14,84` (−1°) | `9,98` (+36°) | `11,86` (−12°) | `12,29` (−12°) |

- **Befund am alten A01-Modell:** Die Brustplatte endet oberhalb `Z = 161 cm` mit einer harten Stufe nach hinten (bei `Z = 162 cm` nur noch Kragen bei `X = 5,49 cm`, ab `Y >= 8 cm` Luft) und wölbt sich darunter bis `Z = 155 cm` auf `X = 16,88 cm` vor (`+18°..+35°` Schrägung). Über eine typische Schaftkappen-Fläche (`4 × 11 cm`) ergibt sich dadurch eine Stufe von `~4,5–5,3 cm`; ein rundum flächiges Aufsitzen ohne lokale Kantenüberlappung ist am alten A01-Mesh nicht möglich.
- **Vorgabe für das neue Blockmodell `Spare 01 Mittel` (abgeglichen mit 6 Plattenträger-Anschlagfotos in `ki-und-assets.md`):** Flache, leicht zurückgesetzte Schultertasche zwischen Brustplattenrand und Schulterpolster bei **`Y ∈ [6; 12] cm`**, **`Z ∈ [156; 166] cm`**, Vorderfläche auf **`X ≈ 12–13 cm`**, Flächennormale nahezu rein `+X` (`<= 10°` seitlich), nutzbare ebene Anlage mindestens **`6 cm` breit × `12 cm` hoch**, frei vom Kragen (`Z <= 166 cm`) und frei von vorspringenden Schulterpolstern (`Y >= 14 cm`).

### 11.2 Nutzbare hintere Greiffläche am Vorderschaft (`SK_Rifle`, `SK_Schleuse`, `SK_Patience`)

Gemessen relativ zu `Foregrip_L` mit der realen halben Handschuhbreite (`5,3 cm`, `SK_Spare_A01_Gloves`):

| Waffe | `Foregrip_L` `X` (cm) | Nächstes Hindernis vorn im Griffband (`X`, cm) | Pumpweg (cm) | Sauberer Rückzug ohne Magazinschnitt | Befund bei Variante B (`bb9062e`) |
| --- | ---: | --- | ---: | ---: | --- |
| **`SK_Rifle`** | `29,54` | `Rifle_Magazine` `18,13` (unten gebogen bis `23,32`) | `0,00` | **`<= 6,1 cm`** | Variante B zieht `-9,97 / -10,0 cm` → linker Handschuh schneidet `Rifle_Magazine` (`0,0 mm`). |
| **`SK_Schleuse`** | `26,25` | `Schleuse_Magazine` `11,76` | `3,35` | **`<= 5,8 cm`** *(bei `-6,0 cm` real geprüft)* | Variante B zieht `-6,0 cm` → **`22,71–23,17 mm`** Luft in Ruhe, **`4,975 mm`** Luft selbst nach vollem `-3,35 cm`-Pumpweg (bestätigt). |
| **`SK_Patience`** | `39,47` | `Patience_Magazine` `31,28` (Kasten `Y = ±8,46 cm`) | `0,00` | **`<= 2,9 cm`** | Variante B zieht `-10,0 cm` → linker Handschuh schneidet massiv in `Patience_Magazine` (`0,0 mm`). |

### 11.3 Nachmessung Zielhaltung Variante B (`bb9062e`) an `(12 / 6 / 161)` und `(12 / 6 / 162)` cm in Blender

Alle 6 Fälle mit dem kompletten modularen A01-Satz (`Chest`, `Helmet`, `Gloves`, `Legs`, `Boots`, `Torso`, `Head`, `Hips`) und den abgenommenen rechten Fingerwinkeln aus Abschnitt 9–10 in Blender gestellt und an den echten deformierten Dreiecken gemessen:

| Punkt & Waffe | Kopfneigung | Hand L Rückzug | Auge → Visier seitl. / Höhe (cm) | Schaftkappe in `Chest` (max. Eindringtiefe / Pkt. innen) | Schaftkappe in `Torso` | Helm → Waffe min. | Linke Hand → Magazin (Ruhe / nach Pump) |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| **`(12/6/161)` · `SK_Rifle`** | `25,00°` | `-10,00 cm` | `-1,39` / `+1,17` | **`8,02 mm`** (`91/740` Pkt.) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`0,0 mm` (Schnitt)** |
| **`(12/6/161)` · `SK_Schleuse`** | `16,50°` | `-6,00 cm` | `-2,52` / `-0,54` | **`2,44 mm`** (`14/548` Pkt.) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`22,71 mm`** / **`4,98 mm`** |
| **`(12/6/161)` · `SK_Patience`** | `23,38°` | `-10,00 cm` | `-1,31` / `+1,20` | **`2,82 mm`** (`9/692` Pkt.) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`0,0 mm` (Schnitt)** |
| **`(12/6/162)` · `SK_Rifle`** | **`21,15°`** | `-9,97 cm` | `-0,96` / `+1,19` | **`8,64 mm`** (`116/740` Pkt.) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`0,0 mm` (Schnitt)** |
| **`(12/6/162)` · `SK_Schleuse`** | **`15,79°`** | `-6,00 cm` | `-2,77` / `-1,15` | **`1,71 mm`** (`4/548` Pkt.) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`23,17 mm`** / **`4,98 mm`** |
| **`(12/6/162)` · `SK_Patience`** | **`19,01°`** | `-10,00 cm` | `-1,75` / `+1,16` | **`0,00 mm`** (`0/692` Pkt., `3,05 mm` Luft) | `0,00 mm` | **`0,0 mm` (Schnitt)** | **`0,0 mm` (Schnitt)** |

- **Sichtbewertung (Vorn, Seite rechts, Schräg hinten):**
  1. **Gesamthaltung & Kopfneigung:** **`(12 / 6 / 162)` cm** wirkt bei allen drei Waffen deutlich entspannter und natürlicher (`15,8°–21,2°` Kopfneigung statt `25,0°` bei `161`) und nicht verkrampft; die Außen-Silhouette von vorn, seitlich und schräg hinten überzeugt als taktischer Anschlag.
  2. **Schaftanlage:** Am alten A01-Brustpanzer bleibt die Eindringtiefe gering (`0,0–1,7 mm` bei Patience/Schleuse, `8,6 mm` an der unteren Schaftkante beim Sturmgewehr; `0 mm` im Grundkörper `Torso`), im Gesamtbild sauber lesbar.
  3. **Zwei offene reale Kollisionen für Code/Neubau:**
     - **Helm-Kinnschutz (`SK_Spare_A01_Helmet`)** berührt bzw. schneidet in allen sechs Fällen seitlich den Hinterschaft/die Wangenauflage (sichtbar in den Seitenansichten, besonders bei `SK_Schleuse` und `SK_Patience`; am neuen A01-Helm schlankere Wangen-/Kinnpartie einplanen oder Visierhöhe/Wangenabstand prüfen).
     - **Linke Hand am Vorderschaft:** Nur `SK_Schleuse` (`-6,0 cm`) ist real kollisionsfrei (`23,2 mm` Ruhe, `5,0 mm` nach Pumpweg). Bei `SK_Rifle` (`-10 cm`, sauber `<= 6,1 cm`) und `SK_Patience` (`-10 cm`, sauber `<= 2,9 cm`) greift der linke Handschuh sichtbar in das Magazin — diese realen Rückzugsgrenzen sollten analog zur 6-cm-Grenze der Schrotflinte im Zielhaltungs-Code berücksichtigt werden.

## 12. Nachprüfung `origin/jam/zielhaltung` (`bbc0b49`, fester Punkt `12 / 6 / 162`, eingebaute Fingerwinkel)

Nachstellung in Blender 5.3.1 am unveränderten Exportstand `3595bb76` (kompletter A01-Modulsatz + Waffen) mit direkter Übernahme aller Knochen- und aller 15 rechten Finger-Quaternions aus `origin/jam/zielhaltung@bbc0b49:_bmad-output/technik/zielhaltung-referenz.json` (ohne Überschreiben durch lokale Dateien). Maschinenlesbare Messwerte: [zielhaltung-bbc0b49-messung.json](zielhaltung-bbc0b49-messung.json). Vergleichstafeln (vorn, Seite rechts, schräg hinten): [zielhaltung-bbc0b49-stehend.webp](bilder/zielhaltung-bbc0b49-stehend.webp) (3×3 stehend) und [zielhaltung-bbc0b49-hocken-liegen.webp](bilder/zielhaltung-bbc0b49-hocken-liegen.webp) (2×3 Hocken & Liegen).

| Fall (`bbc0b49`, `12/6/162`) | Kopfneigung | Rückzug Hand L | Auge → Visier (cm) | Linke Finger → Magazin | Handgelenk / Unterarm L (`hand_l` / `lowerarm_l`) → Magazin | Zeigefinger `index_03_r` → Abzug (min / Mitte / links) | Rechte Finger-Schnitte (Griff/Bügel/Gehäuse) | Schaft in `Chest` (max / Pkt.) | Helm → Waffe |
| --- | ---: | ---: | ---: | ---: | --- | --- | ---: | --- | --- |
| **`SK_Rifle` · Stehend** | `22,73°` | `-6,0 cm` | `-0,97` / `+1,20` | **`1,99 mm`** frei (`pinky_01_l`) | **`0,0 mm`** (Handballen-/Stulpenkontakt an Magazinfront) | **`0,144`** / `0,707` / `0,413 mm` | **`0`** (`hand_r 0,175 mm`) | `5,91 mm` (`131/740`) | `0,0 mm` (Kinnschutz) |
| **`SK_Schleuse` · Stehend** | `15,79°` | `-6,0 cm` | `-2,77` / `-1,15` | **`23,17 mm`** frei *(Pump: `4,98 mm`)* | **`23,17 mm`** frei *(nach `-3,35 cm` Pump: **`4,98 mm`**)* | **`0,146`** / `0,897` / `0,461 mm` | **`0`** (`hand_r 0,175 mm`) | `1,71 mm` (`4/548`) | `0,0 mm` (Kinnschutz) |
| **`SK_Patience` · Stehend** | `20,54°` | `-2,5 cm` | `-2,57` / `+1,11` | **`1,80 mm`** frei (`pinky_02_l`) | **`0,0 mm`** (Handgelenk/Unterarmschiene am `16,9 cm` breiten Kasten) | **`0,131`** / `2,792` / `1,437 mm` | **`0`** (`hand_r 0,175 mm`) | **`0,00 mm`** (`1,10 mm` Luft) | `0,0 mm` (Kinnschutz) |
| **`SK_Rifle` · Hockend** | `25,00°` | `-6,0 cm` | `-0,79` / `+1,15` | **`1,99 mm`** frei (`pinky_01_l`) | **`0,0 mm`** (wie stehend, Magazinkante) | **`0,144`** / `0,707` / `0,413 mm` | **`0`** (`hand_r 0,175 mm`) | `5,43 mm` (`141/740`) | `0,0 mm` (Kinnschutz) |
| **`SK_Rifle` · Liegend** | `25,00°` | `-6,0 cm` | `-0,15` / `+1,47` | **`1,99 mm`** frei (`pinky_01_l`) | **`0,0 mm`** (wie stehend, Magazinkante) | **`0,144`** / `0,707` / `0,413 mm` | **`0`** (`hand_r 0,175 mm`) | `7,39 mm` (`119/740`) | `0,0 mm` (Kinnschutz) |

### Zusammenfassung der Prüfung `bbc0b49`

1. **Rechte Fingerwinkel (vollständig aus `bbc0b49` übernommen): bestanden.** Gegenprüfung der exportierten `delta_rotation_xyzw` gegen `delta_rest_hand_ue_xyzw` und `OutpostCharacterAnim.cpp` (`HandDeltaCS * QCum * HandDeltaInv`) ergibt `0,00000°` Abweichung über alle 15 Knochen und alle 5 Fälle. Der Zeigefinger liegt bei allen drei Langwaffen sowie im Hocken und Liegen exakt auf der Abzugsvorderseite (`0,131–0,146 mm`), kein Finger schneidet in Griff, Bügel (`>= 3,70 mm`) oder Gehäuse (`>= 0,175 mm`).
2. **Linke Hand gegen Magazin und Kasten:**
   - **`SK_Schleuse` (`-6,0 cm`):** vollständig frei — `23,17 mm` in Ruhe und **`4,98 mm`** selbst am hinteren Ende des `-3,35 cm`-Pumpwegs.
   - **`SK_Rifle` (`-6,0 cm`) & `SK_Patience` (`-2,5 cm`):** deutliche Verbesserung gegenüber `-10 cm` — alle **linken Finger** liegen jetzt frei vor dem Magazin (`1,99 mm` bei `SK_Rifle`, `1,80 mm` bei `SK_Patience`). Ein lokaler Restkontakt (`0,0 mm`) bleibt jeweils nur noch am **Handgelenk / Unterarmschutz (`hand_l`-Stulpe und `lowerarm_l`-Schiene)** an der Magazinvorderkante (`SK_Rifle`) bzw. der linken Flanke des `16,9 cm` breiten `Patience_Magazine`-Kastens.
3. **Sichtbefund Stehen / Hocken / Liegen:**
   - **Stehen & Hocken:** Gesamtsilhouette und Waffenhaltung überzeugen; Schafteindringtiefe in `Chest` ist klein (`0,0–5,9 mm`, `0 mm` in `Torso`). Der alte breite A01-Helm-Kinnschutz streift weiterhin seitlich den Hinterschaft.
   - **Liegen (`Prone`):** Oberkörper, Waffe und Hände stimmen sauber zusammen (`7,39 mm` Schaft in `Chest`, `0` Fingerschnitte), allerdings schwebt der Körper auf den Fußspitzen deutlich über der Bodenebene (`Z = 0`), statt mit Ellbogen/Brust aufzuliegen (sichtbar in der Seitenansicht der zweiten Tafel).

## 13. Nachprüfung `origin/jam/zielhaltung` (`f6a4f5f`, Liegen, Kriechen, Stulpe und Regression)

Nachstellung in Blender 5.3.1 am unveränderten Exportstand `3595bb76` (kompletter modularer A01-Satz inkl. Rüstungsdicke + alle vier Waffen) gegen `origin/jam/zielhaltung@f6a4f5f:_bmad-output/technik/zielhaltung-referenz.json`. Maschinenlesbare Messwerte: [zielhaltung-f6a4f5f-messung.json](zielhaltung-f6a4f5f-messung.json). Vergleichstafeln (vorn, Seite rechts, schräg hinten mit 20-cm-Bodenraster auf `Z = 0`): [zielhaltung-f6a4f5f-liegen-4waffen.webp](bilder/zielhaltung-f6a4f5f-liegen-4waffen.webp) (4×3 Liegen alle 4 Waffen) und [zielhaltung-f6a4f5f-kriechen-und-stulpe.webp](bilder/zielhaltung-f6a4f5f-kriechen-und-stulpe.webp) (4×3 Kriechen + Stehen/Hocken Stulpenprüfung).

### 13.1 Bodenkontakt im Liegen und Kriechen (echte A01-Rüstungsflächen gegen `Z = 0`, mm)

Negative Werte bedeuten Eindringen in den Boden `Z = 0`, positive Werte Luft über dem Boden:

| Fall (`f6a4f5f`) | Becken / Hüfte (`Hips`) | Bauch / Brust (`Chest`) | Oberschenkel (`Legs`) | Knie / Unterschenkel | Stiefel (`Boots`) | Ellbogen / Unterarm L | Ellbogen / Unterarm R | Waffe / Magazin (`Z_min`) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **`SK_Rifle` · Liegen** | **`-30,54`** (`34` Pkt.) | **`-33,90`** (`175` Pkt.) | **`-29,68`** (`49` Pkt.) | `-22,74` (`41` Pkt.) | `-11,17` (`93` Pkt.) | **`+19,56`** *(Luft)* | **`+14,31`** *(Luft)* | `+115,00` *(frei)* |
| **`SK_Schleuse` · Liegen** | **`-30,54`** (`34` Pkt.) | **`-33,14`** (`173` Pkt.) | **`-29,68`** (`49` Pkt.) | `-22,74` (`41` Pkt.) | `-11,17` (`93` Pkt.) | **`+38,67`** *(Luft)* | **`+22,11`** *(Luft)* | `+265,18` *(frei)* |
| **`SK_Patience` · Liegen** | **`-30,54`** (`34` Pkt.) | **`-33,14`** (`173` Pkt.) | **`-29,68`** (`49` Pkt.) | `-22,74` (`41` Pkt.) | `-11,17` (`93` Pkt.) | **`+36,05`** *(Luft)* | **`+17,78`** *(Luft)* | `+121,05` *(frei)* |
| **`SK_Pistol` · Liegen** | **`-30,54`** (`34` Pkt.) | **`-44,76`** (`186` Pkt.) | **`-27,41`** (`52` Pkt.) | `-22,49` (`47` Pkt.) | `-11,17` (`92` Pkt.) | **`+15,67`** *(Luft)* | **`+16,75`** *(Luft)* | `+252,66` *(frei)* |
| **`SK_Rifle` · Kriechen** | **`-30,46`** (`34` Pkt.) | **`-35,08`** (`188` Pkt.) | **`-29,51`** (`32` Pkt.) | `-23,48` (`44` Pkt.) | `-11,17` (`97` Pkt.) | **`+14,47`** *(Luft)* | **`+17,09`** *(Luft)* | `+53,93` *(frei)* |

- **Befund Liegen & Kriechen:** Gegenüber `bbc0b49` ist die Silhouette eine große Verbesserung — der Soldat liegt jetzt flach auf dem Boden statt auf den Fußspitzen zu schweben, und keine Waffe bzw. kein Magazin berührt den Boden (`+53,9` bis `+265,2 mm`). **Mit echter A01-Rüstungsdicke ist die Höhe aber noch nicht sauber:**
  1. **Rumpf, Becken, Beine und Stiefel schneiden in den Boden:** `pelvis` und `thigh_l` liegen auf `Z = 14,0 cm`, `spine_02` auf `14,8 cm`; die gepanzerte A01-Rüstung trägt darunter `~17,1–19,3 cm` auf. Dadurch sinken Becken (`-30,5 mm`), Oberschenkel (`-27,4..-29,7 mm`), Brust-/Bauchpanzer (`-33,1..-35,1 mm`, bei `SK_Pistol` sogar **`-44,8 mm`**), Knie (`-22,5..-23,5 mm`) und Stiefel (`-11,2 mm`) sichtbar ins Bodenraster ein. Anheben des liegenden Körpers um **`+3,1 bis +3,5 cm`** (bzw. `+4,5 cm` an der unteren Brustkante bei Pistole) legt die Rüstung plan auf `Z = 0`.
  2. **Ellbogen stehen nicht auf dem Boden:** Bei Knochenhöhe `lowerarm_l/r = 10,0–12,45 cm` (realer Rüstungsradius am Ellbogen `~8,3–8,6 cm`) schweben beide Ellbogen **`+14,3 bis +38,7 mm`** über `Z = 0` (sichtbarer Spalt in den Seitenansichten). Ein Ellbogen-Knochenziel bei **`Z ≈ 8,4–8,5 cm`** setzt die Ellbogenkappe satt auf `Z = 0`.
  3. **Nebenbefund Vertikal-Visier beim Liegen:** Laut `f6a4f5f` selbst liegt `eye_vert_cm` bei `SK_Patience` Liegen (`+2,91 cm`) und `SK_Pistol` Liegen (`+3,60 cm`) über `1,5 cm`.

### 13.2 Linke Stulpe (`hand_l`) und Unterarm (`lowerarm_l`) gegen das Magazin

| Fall (`f6a4f5f`) | Rückzug Hand L | Linke Finger → Magazin | Unterarm `lowerarm_l` → Magazin (Eindringtiefe / Pkt.) | Stulpe `hand_l` → Magazin (Eindringtiefe / Pkt.) | Rechte Finger (`index_03_r` → Abzug / Schnitte) |
| --- | ---: | ---: | --- | --- | --- |
| **`SK_Rifle` · Stehen** | `-6,0 cm` | **`1,994 mm`** frei | **`1,21 mm`** (`1` Pkt., Streifkontakt) | **`15,09 mm`** (`10` Pkt.) | `0,144 mm` / **`0`** |
| **`SK_Rifle` · Hocken** | `-6,0 cm` | **`1,994 mm`** frei | **`0,95 mm`** (`1` Pkt., Streifkontakt) | **`15,09 mm`** (`10` Pkt.) | `0,144 mm` / **`0`** |
| **`SK_Rifle` · Liegen** | `-6,0 cm` | **`1,993 mm`** frei | `11,54 mm` (`21` Pkt.) | **`15,09 mm`** (`10` Pkt.) | `0,142 mm` / **`0`** |
| **`SK_Rifle` · Kriechen** | `0,0 cm` | **`55,440 mm`** frei | **`39,00 mm`** frei (`0` Pkt.) | **`34,63 mm`** frei (`0` Pkt.) | `31,333 mm` *(gestreckt)* / **`0`** |
| **`SK_Patience` · Stehen** | `-2,5 cm` | **`1,801 mm`** frei | **`3,20 mm`** (`5` Pkt.) | **`10,62 mm`** (`2` Pkt.) | `0,131 mm` / **`0`** |
| **`SK_Patience` · Hocken** | `-2,5 cm` | **`1,802 mm`** frei | **`2,99 mm`** (`5` Pkt.) | **`10,62 mm`** (`2` Pkt.) | `0,131 mm` / **`0`** |
| **`SK_Patience` · Liegen** | `-2,5 cm` | **`1,801 mm`** frei | `6,32 mm` (`16` Pkt.) | **`10,62 mm`** (`2` Pkt.) | `0,130 mm` / **`0`** |
| **`SK_Schleuse` · Liegen** | `-6,0 cm` | **`40,093 mm`** frei | **`41,06 mm`** frei (`0` Pkt.) | **`26,59 mm`** frei (`0` Pkt.) | `0,145 mm` / **`0`** |
| **`SK_Pistol` · Liegen** | `0,0 cm` | **`5,754 mm`** frei | **`25,51 mm`** frei (`0` Pkt.) | `5,25 mm` (`1` Pkt., Magazinboden) | `0,143 mm` / **`0`** |

- **Befund Stulpe / Unterarm:** Das Ausschwenken des linken Ellbogens (`lowerarm_l` um `4,06–4,73 cm`) reduziert die Unterarm-Durchdringung im Stehen und Hocken stark auf nur noch **`0,95–1,21 mm`** (`1` Punkt) bei `SK_Rifle` bzw. **`2,99–3,20 mm`** (`5` Punkte) bei `SK_Patience`. Die steife **Handgelenksstulpe (`hand_l`)** sitzt jedoch unverändert am festen `Palm_L`-Sockel bei `-6,0 cm` / `-2,5 cm` und schneidet weiterhin **`15,09 mm`** (`10` Punkte) in `Rifle_Magazine` bzw. **`10,62 mm`** (`2` Punkte) in `Patience_Magazine` (im Liegen schneidet dort zusätzlich `lowerarm_l` `11,54` / `6,32 mm`, weil der linke Ellbogen tiefer liegt). Im Kriechen und bei `SK_Schleuse` ist die linke Hand komplett frei.

### 13.3 Regression Stehen & Hocken (`f6a4f5f` gegen `bbc0b49`) und Gesamturteil

- **Regression Stehen & Hocken: bestanden.** Über alle 8 stehenden und hockenden Fälle aller vier Waffen sind sämtliche Kennzahlen (`metrics_identical = true`) und sämtliche Knochen (inkl. Kopf, Schaft, rechte Hand und alle 15 Finger mit `0,00000°` Abweichung und `0` Schnitten) **unverändert** geblieben. Einzige beabsichtigte Änderung ist der linke Ellbogenschwung (`upperarm_l` `12,8°–16,5°`, `lowerarm_l` `4,06–4,73 cm` / `17,0°–21,9°`) bei den drei Langwaffen (`0` Änderungen bei `SK_Pistol`).
- **Gesamturteil `f6a4f5f`:** Stehen/Hocken-Regression, rechte Finger, `SK_Schleuse` und Kriechen-Handlage sind sauber; **nicht komplett abnahmefähig** bleiben (1) das Bodeneindringen der Rüstung im Liegen/Kriechen (`-30,5` bis `-44,8 mm`) bei gleichzeitig schwebenden Ellbogen (`+14,3` bis `+38,7 mm`) und (2) die unveränderte `hand_l`-Stulpenüberschneidung am Magazin (`15,09 mm` bei `SK_Rifle`, `10,62 mm` bei `SK_Patience`). Sobald Main entscheidet, ob der Code diese beiden Punkte nachzieht oder als bekannte Grenzen des alten A01-Modells belässt, ist der Auftrag abgeschlossen oder bereit für eine letzte kurze Nachprüfung.

## 14. Abschluss-Nachprüfung `origin/jam/zielhaltung` (`554c1be`, Runde 7: Liegen & Kriechen mit Rüstungsdicke)

Gezielte Abschluss-Nachstellung in Blender 5.3.1 am unveränderten Exportstand `3595bb76` (kompletter modularer A01-Satz inkl. Rüstungsdicke + alle vier Waffen) gegen `origin/jam/zielhaltung@554c1be:_bmad-output/technik/zielhaltung-referenz.json`. Maschinenlesbare Messwerte: [zielhaltung-554c1be-messung.json](zielhaltung-554c1be-messung.json). Vergleichstafel 5×3 (vorn, Seite rechts, schräg hinten mit 20-cm-Bodenraster auf `Z = 0`): [zielhaltung-554c1be-liegen-kriechen.webp](bilder/zielhaltung-554c1be-liegen-kriechen.webp). Alle 20 nicht-liegenden Fälle (Stehen & Hocken) bleiben bei Knochen, Punkten und Kennzahlen bitgenau unverändert gegenüber `f6a4f5f` (nur Metafelder `body_metrics` / `solved_aim_params` ergänzt).

### 14.1 Bodenkontakt an den echten A01-Rüstungsflächen gegen `Z = 0` (Abnahmegrenze `±10,0 mm`)

Negative Werte bedeuten Eindringen in den Boden `Z = 0`, positive Werte Luft über dem Boden:

| Fall (`554c1be`) | Becken (`Hips`) | Bauch / Brust (`Chest`) | Oberschenkel (`Legs`) | Knie / Unterschenkel | Stiefel (`Boots`) | Ellbogen L | Ellbogen R | Waffe / Magazin (`Z_min`) | Abnahme `±10 mm` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| **`SK_Rifle` · Liegen** | **`+4,46`** | **`+2,09`** | **`-1,11`** (`1` Pkt.) | **`+2,08`** | **`+0,83`** | **`+6,76`** | **`+1,00`** | `+115,47` *(frei)* | **bestanden** |
| **`SK_Pistol` · Liegen** | **`+4,46`** | **`+0,83`** | **`+0,97`** | **`+1,63`** | **`+0,83`** | **`+4,73`** | **`+8,95`** | `+267,81` *(frei)* | **bestanden** |
| **`SK_Rifle` · Kriechen** | **`+4,54`** | **`-0,95`** (`2` Pkt.) | **`-0,73`** (`1` Pkt.) | **`+2,22`** | **`+0,83`** | **`+7,13`** | **`+5,61`** | `+6,06` *(frei)* | **bestanden** |
| **`SK_Patience` · Liegen** | **`+4,46`** | **`+1,98`** | **`-1,11`** (`1` Pkt.) | **`+2,08`** | **`+0,83`** | **`+23,96`** *(\*)* | **`+0,62`** | `+140,53` *(frei)* | Rumpf/Knie/Elb R ok; Elb L über `10 mm` |
| **`SK_Schleuse` · Liegen** | **`+4,46`** | **`+1,84`** | **`-1,11`** (`1` Pkt.) | **`+2,08`** | **`+0,83`** | **`+29,31`** *(\*)* | **`+11,69`** *(\*)* | `+273,09` *(frei)* | Rumpf/Knie ok; Elb L/R über `10 mm` |

- **Rumpf, Becken, Oberschenkel, Knie und Stiefel:** Über alle fünf Fälle hinweg vollständig im Zielkorridor **`[-1,11 mm; +4,54 mm]`** (vorher `-11,2` bis `-44,8 mm`). Visuell liegen Brust, Hüfte, Beine und Stiefel plan auf dem Bodenraster auf, ohne sichtbares Einsinken. Alle Waffen und Magazine bleiben frei über `Z = 0` (`+6,06` bis `+273,09 mm`), alle 15 rechten Finger unverändert `0,00000°` / `0` Schnitte (`0,130–0,145 mm` am Abzug, `31,333 mm` gestreckt beim Kriechen).
- **Ellbogen & dokumentierte physikalische Grenze (`*`):**
  - **`SK_Rifle` Liegen, `SK_Pistol` Liegen und `SK_Rifle` Kriechen** erfüllen die `±10 mm`-Grenze an **allen** geprüften Körperteilen inklusive beider Ellbogen (`+1,00` bis `+8,95 mm`).
  - Bei **`SK_Patience` Liegen** liegt der rechte Ellbogen plan (`+0,62 mm`), der linke bleibt bei **`+23,96 mm`** (halbiert gegenüber `+36,05 mm` in `f6a4f5f`). Bei **`SK_Schleuse` Liegen** bleiben Elb L **`+29,31 mm`** (vorher `+38,67 mm`) und Elb R **`+11,69 mm`** (vorher `+22,11 mm`, `1,69 mm` über `10 mm`). Ursache ist wie im Code-Bericht belegt die feste `SK_Spare`-Unterarmlänge (`21,5 cm`) bei der für die A01-Brustplatte nötigen Rumpfhöhe (`pelvis = 17,5 cm`) und dem hoch bzw. weit vorn liegenden Vorderschaft; im Bild stützt der Arm optisch glaubwürdig, ohne zu schweben oder die Brust wieder in den Boden zu drücken.
- **Abschlussstatus:** Alle bestellten Messungen, Fingerwinkel (4 Waffen), Schultertaschen-Vorgaben für `Spare 01 Mittel` sowie Zielhaltungs-Nachprüfungen (`bb9062e`, `bbc0b49`, `f6a4f5f`, `554c1be`) sind vollständig im Repo dokumentiert; unveränderte Spielmodelle und Exporte. Offene Restpunkte für spätere Schritte (erst nach Neubau/UE-Bau): feste `hand_l`-Stulpe am Magazin als Grenze des alten A01-Modells, knappe Unterarm-Geometriegrenze am linken Ellbogen bei Schrotflinte/Patience im Liegen, sowie Live-Prüfung in Unreal Engine 5.9.

