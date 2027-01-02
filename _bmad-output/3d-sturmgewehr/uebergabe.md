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
