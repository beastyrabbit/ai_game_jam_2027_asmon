# Übergabe Zielhaltung (`jam/zielhaltung`)

Stand: **2. Januar 2027**, Branch `jam/zielhaltung`, Auftrag `_bmad-output/technik/auftrag-zielhaltung.md` (Quelle `origin/main`).

## 1. Umfang & berührte Dateien

Streng auf den zugewiesenen Bereich beschränkt (Schießgefühl `7f5a804`, `OutpostCharacter.*`, `OutpostData.*` und `weapons.json` blieben unangetastet):

- `game/Source/Outpost/OutpostCharacterAnim.h`
- `game/Source/Outpost/OutpostCharacterAnim.cpp`
- `game/Source/Outpost/Tests/OutpostCharacterAnimTests.cpp`
- `game/tools/export_aim_pose.py`
- `_bmad-output/technik/zielhaltung-referenz.json`
- `_bmad-output/technik/uebergabe-zielhaltung.md`

---

## 2. Messwerte vorher (Schritt 1) vs. nachher (A01 Mittel, 190 cm, Blick 0° / 0°, Zielen)

Bezugspunkte: `Shoulder_R = (15,84978 / 26,21454 / 166,0) cm` und Augenpunkt `(8,239 / 3,135 / 176,89) cm` aus `origin/jam/3d-leitung:_bmad-output/3d-leitung/schulterpunkte.md` (M190, Bezug). Visierpunkte aus `origin/jam/modelle`: Sturmgewehr `(7,61 / 0 / 12,43)`, Schrotflinte/Schleuse `(2,65 / 0 / 9,92)`, Patience `(0,50 / 0 / 13,89)`, Pistole `(-4,63 / 0 / 7,73)`.

### 2.1 Vorher (alter Stand `13e6d1b`, vorhandene Formeln in `OutpostCharacterAnim.cpp`)

| Haltung | Waffe | Auge → Visier seitlich | Auge → Visier Höhe | Auge entlang +X | Stock → `Shoulder_R` | Linke Armreserve (real) | Kopf-Yaw-Abweichung |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stehend (`Idle`) | Sturmgewehr | −4,96 cm | +17,96 cm | −5,90 cm | 34,54 cm | +36,3 % | +25,7° |
| Stehend (`Idle`) | Schrotflinte | −4,96 cm | +20,47 cm | −0,94 cm | 40,21 cm | +35,5 % | +25,7° |
| Stehend (`Idle`) | Patience | −3,53 cm | +16,50 cm | +9,92 cm | 36,14 cm | +43,3 % | +25,7° |
| Stehend (`Idle`) | Pistole | −7,34 cm | +26,16 cm | −13,91 cm | — | +25,8 % | +14,2° |
| Hockend (`CrouchIdle`) | Sturmgewehr | +1,75 cm | +15,30 cm | −3,64 cm | 37,73 cm | +44,7 % | +25,4° |
| Hockend (`CrouchIdle`) | Schrotflinte | +1,75 cm | +17,81 cm | +1,32 cm | 42,41 cm | +44,5 % | +25,4° |
| Hockend (`CrouchIdle`) | Patience | +3,17 cm | +13,84 cm | +12,18 cm | 39,69 cm | +51,0 % | +25,4° |
| Hockend (`CrouchIdle`) | Pistole | −3,42 cm | +24,28 cm | −9,82 cm | — | +33,0 % | +14,0° |
| Liegend (`Prone`) | Sturmgewehr | +36,75 cm | −13,18 cm | +8,42 cm | 73,62 cm | +65,9 % | +6,8° |
| Liegend (`Prone`) | Schrotflinte | +36,75 cm | −10,67 cm | +13,38 cm | 73,37 cm | +74,3 % | +6,8° |
| Liegend (`Prone`) | Patience | +38,17 cm | −14,64 cm | +24,24 cm | 76,15 cm | +56,3 % | +6,8° |
| Liegend (`Prone`) | Pistole | +14,55 cm | −3,26 cm | +14,15 cm | — | +75,9 % | +3,9° |

Ursachen des Altstands: `Stock` und `Shoulder_R` wurden nicht verwendet (Waffe hing ~16–24 cm zu tief und ~35–42 cm von der Schulter weg), der Kopf neigte nicht und blickte +25,7° nach rechts am Ziel vorbei, und `ApplySolvedPoseToCompactPose` wendete `SpineStep` im Komponentenraum an statt entlang der echten Knochenkette (starke Verdrehung im Liegen).

### 2.2 Nachher (neuer Stand auf `jam/zielhaltung`)

| Haltung | Waffe | Auge → Visier seitlich | Auge → Visier Höhe | Auge entlang +X | Stock → `Shoulder_R` | Hände R / L | Linke Armreserve | Kopfneigung | Hals+Kopf vs. Torso | Blickfehler |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Stehend (`Idle`) | Sturmgewehr | −16,54 cm | **−0,43 cm** | −11,74 cm | **0,00 cm** | 0,00 / 0,00 cm | **+19,1 %** | 25,0° | 47,6° | 0,00° |
| Stehend (`Idle`) | Schrotflinte | −17,83 cm | **−0,32 cm** | −7,70 cm | **0,00 cm** | 0,00 / 0,00 cm | **+14,5 %** | 25,0° | 47,6° | 0,00° |
| Stehend (`Idle`) | Patience | −19,56 cm | **−1,07 cm** | −0,68 cm | **0,00 cm** | 0,00 / 0,00 cm | **+14,1 %** | 25,0° | 47,6° | 0,00° |
| Stehend (`Idle`) | Pistole | **0,00 cm** | **0,00 cm** | −26,46 cm | — | 0,00 / 0,00 cm | **+12,7 %** | 0,0° | 12,0° | 0,00° |
| Hockend (`CrouchIdle`) | Sturmgewehr | −16,67 cm | **−0,40 cm** | −11,99 cm | **0,00 cm** | 0,00 / 0,00 cm | **+18,2 %** | 25,0° | 47,8° | 0,00° |
| Hockend (`CrouchIdle`) | Schrotflinte | −17,86 cm | **−0,28 cm** | −7,80 cm | **0,00 cm** | 0,00 / 0,00 cm | **+14,0 %** | 25,0° | 47,8° | 0,00° |
| Hockend (`CrouchIdle`) | Patience | −19,49 cm | **−1,06 cm** | −0,68 cm | **0,00 cm** | 0,00 / 0,00 cm | **+13,8 %** | 25,0° | 47,8° | 0,00° |
| Hockend (`CrouchIdle`) | Pistole | **0,00 cm** | **0,00 cm** | −26,10 cm | — | 0,00 / 0,00 cm | **+12,7 %** | 0,0° | 12,0° | 0,00° |
| Liegend (`Prone`) | Sturmgewehr | −16,80 cm | **−0,37 cm** | −12,25 cm | **0,00 cm** | 0,00 / 0,00 cm | **+17,3 %** | 25,0° | 48,1° | 0,00° |
| Liegend (`Prone`) | Schrotflinte | −17,89 cm | **−0,24 cm** | −7,91 cm | **0,00 cm** | 0,00 / 0,00 cm | **+13,4 %** | 25,0° | 48,1° | 0,00° |
| Liegend (`Prone`) | Patience | −19,42 cm | **−1,05 cm** | −0,69 cm | **0,00 cm** | 0,00 / 0,00 cm | **+13,6 %** | 25,0° | 48,1° | 0,00° |
| Liegend (`Prone`) | Pistole | **0,00 cm** | **0,00 cm** | −25,75 cm | — | 0,00 / 0,00 cm | **+12,7 %** | 0,0° | 12,1° | 0,00° |

Über alle **420 geprüften Kombinationen** (4 Waffen × 3 Haltungen × Pitch −60°..+60° × Yaw −55°..+55°):
- `Stock → Shoulder_R` (Langwaffen): **max. 0,000 cm**
- Rechte Hand → `Grip_R` & linke Handfläche → `Foregrip_L`: **max. 0,000 cm**
- Linke Armreserve: **min. +12,7 %** (Vorgabe: ≥ 4,0 %)
- Kopfneigung: **max. 25,0°** (Vorgabe: ≤ 25°), Hals+Kopf-Drehung gegen Oberkörper: **max. 48,1°** (Vorgabe: ≤ 50°), Blickfehler: **0,00°**
- Auge → Visier in der Höhe: **max. 1,07 cm** (Vorgabe: ≤ 1,5 cm — auf allen 4 Waffen und allen 420 Winkeln erreicht!)
- Füße am Boden (Standbein): **max. 0,00 cm** (Vorgabe: ≤ 2,0 cm)

---

## 3. Was nicht erreichbar war (und warum)

**Seitlicher Abstand ≤ 1,5 cm bei den drei Langwaffen mit dem aktuellen A01-M190-`Shoulder_R`:**
- `Shoulder_R = (15,85 / 26,21 / 166,0) cm` sitzt an `clavicle_r` (Kind von `spine_05` bei `(0 / 0 / 147)`) mit einem radialen Abstand von **30,63 cm** von der Wirbelsäule außen auf der A01-Schulterplatte.
- Bei maximal zulässiger Oberkörperdrehung (`48°`, unter dem 50°-Limit für Hals+Kopf) wandert der vordere Brust-/Schulterpunkt auf `+29 cm` rechts der Wirbelsäule; die Waffensockel `Stock` liegen ihrerseits bei `Y = −2,10` bis `−3,38 cm` (linke Schaftkante), sodass die Visierlinie bei `Y ≈ +31` bis `+35 cm` liegt.
- Das rechte Auge (`(8,24 / 3,14 / 176,89)` an `head`) erreicht bei voller menschlicher Neigung von `25°` über `neck_01`/`neck_02`/`head` maximal `Y ≈ +10,8 cm` relativ zu `neck_01`. Mit natürlicher `clavicle_r`-Rückführung (`≤ 20°`) und leichter Oberkörperneigung bleiben **16,54 cm** (`Sturmgewehr`), **17,83 cm** (`Schrotflinte`) bzw. **19,56 cm** (`Patience`) seitlicher Rest (gegenüber −24,36 cm in der statischen Blender-Prüfung).
- Wie im Auftrag verlangt, verdreht der Solver Hals und Kopf **nicht** über die menschlichen Grenzen hinaus und meldet den Rest explizit über `AimEyeLateralErrorCm`, `AimEyeVerticalErrorCm` und `bAimEyeTargetReached = false`.
- **Gegenprobe (Brusttasche):** Liegt `Shoulder_R` anatomisch näher an der Brust-/Schlüsselbeintasche (z. B. `(6,0 / 10,0 / 164,0) cm`), erreicht derselbe Solver ohne Änderung der Grenzen **`−1,16 cm` seitlich und `−0,07 cm` in der Höhe** (`bAimEyeTargetReached = true`, `Stock = 0,00 cm`, linke Armreserve `+19,8 %`). Für die **Pistole** (ohne Schaft) werden `0,00 cm` seitlich und `0,00 cm` in der Höhe in allen Haltungen und Blickwinkeln erreicht.

**Optionaler Anschluss in fremden Dateien (hier bewusst nicht geändert):**
- `FOutpostWeaponModelDef` in `OutpostData.h` und `game/Content/Data/weapons.json` könnten später `sightPosCm` und `triggerFinger` aufnehmen. Bis dahin löst `BuildWeaponPoseParamsFromWeaponDef` die gemessenen Visierpunkte über die Waffen-ID auf und `ParseWeaponExportJson` liest sowohl `ue_reference_sockets.Sight` als auch optionales `trigger_finger` direkt aus den Export-JSONs.

---

## 4. Umsetzung in Kürze

- **Exakte Vorwärtskinematik & Knochenkette:** `SolveProceduralPose` und `ApplySolvedPoseToCompactPose` nutzen dieselbe inkrementelle Quaternion-Kette (`pelvis → spine_01..05 → clavicle_l/r & neck_01 → neck_02 → head`), unabhängig vom importierten FBX-Bone-Roll.
- **Deterministischer Zielhaltungs-Solver:** 14 Schritte gedämpftes Diagonal-Newton-Koordinatenverfahren auf 8 anatomisch begrenzten Gelenkgrößen (zustandslos, glatt, kein Zittern). Auf `DetailTier::Far` wird der Solver übersprungen (`bUsedSimplifiedFarPose = true`).
- **Weiche Übergänge Hüfte ↔ Zielen:** `AimBlend01` auf `FOutpostCharacterAnimSnapshot` (mit Rückfall auf `bAiming ? 1 : 0` für Direktaufrufe); `UOutpostCharacterAnimInstance` glättet `SmoothedAimBlend01` (`FInterpTo`, 12/s) und `SmoothedTriggerFingerBlend01` (16/s) ohne Sprung.
- **Zeigefinger-Schnittstelle:** `FOutpostTriggerFingerPoseConfig` mit klaren Platzhalterwerten für gestreckt neben dem Abzug vs. am Abzug beim Zielen/Schießen + Abzugszug beim Schuss; `ApplySolvedPoseToCompactPose` treibt `index_01_r..index_03_r`.
- **Körpergrößen vorbereitet:** `FOutpostCharacterBodyMetrics` (`HeightCm`, `ShoulderRRefCS`, `EyeRefCS`, Vorgabe A01 Mittel 190 cm) im Snapshot; künftige Charakter-Editor-Tabellen übergeben nur diese Struktur.

---

## 5. JSON für die Nachmessung in Blender

- **Ablageort:** `_bmad-output/technik/zielhaltung-referenz.json` (19 Referenzposen: alle 4 Waffen × 3 Haltungen bei 0°/0°, Sturmgewehr bei ±60° Pitch / ±55° Yaw, Hüfte & 50-%-Übergang sowie Brusttaschen-Probe).
- **Erzeugung & Selbstprüfung (ohne Fremdpakete, Python 3 Stdlib):**

```sh
python3 game/tools/export_aim_pose.py --check
```

- Mit `--out <pfad>` lässt sich eine andere Ausgabedatei angeben. Die Umrechnung von UE5-Koordinaten (`+X` vorn, `+Y` rechts, `+Z` oben) nach Blender (`+Y` links) steht direkt im JSON-Kopf (`blender_conversion`).

---

## 6. Tests & durchgeführte Prüfungen

- **Automation-Tests in `Tests/OutpostCharacterAnimTests.cpp`:** **8** Tests (5 bestehende unverändert erhalten + **3 neue**):
  1. `Outpost.CharacterAnim.AimingPostureAllWeaponsStancesAndAngles` (420 Kombinationen: 4 Waffen × 3 Haltungen × Pitch −60..+60 × Yaw −55..+55)
  2. `Outpost.CharacterAnim.AimingTransitionsTriggerFingerBodyMetricsAndFarTier` (20-stufige Übergänge, Zeigefinger + JSON-Override, M190/F155/Brusttaschen-Probe, `DetailTier::Far`)
  3. `Outpost.CharacterAnim.AimingPosturePythonReferenceParity` (7 feste Vergleichsfälle aus `_bmad-output/technik/zielhaltung-referenz.json`, Toleranz < 0,05 cm)
- **Gesamtzahl eindeutiger Automation-Tests im Modul `Outpost`:** **168** (0 Duplikate).
- **Statisch geprüft:** Klammerbilanz (118 Dateien, 0 Fehler, 0 Konfliktmarker), Enums/JSONs/Testnamen (0 Fehler), Python-Selbstprüfung (`420 + 18 + 21` Fälle grün), unabhängiger `g++ -std=c++20 -O2 -Wall -Wextra`-float32-Paritätstest gegen Python (< 0,001 cm Abweichung), `gitleaks` über alle neuen Commits (0 Funde).

---

## 7. Was erst der echte Bau & Blender zeigen können

1. **UE-5.9-Kompilierung (MSVC/UBT/UHT)** und Ausführung aller 168 Automation-Tests im Headless-Lauf (auf diesem Rechner ist keine Engine installiert).
2. **Flächen- und Kollisionsmessung in Blender** durch Thread Sturmgewehr mit `_bmad-output/technik/zielhaltung-referenz.json`:
   - Schaftkante an der echten A01-Brust-/Schulterplatte (insbesondere bei `clavicle_r`-Rückführung und nach Entscheidung, ob `Shoulder_R` weiter nach innen in Richtung Brusttasche wandern darf),
   - Helm-Freigang gegen die rechte Schulterplatte (`head_clearance`) bei 25° Kopfneigung,
   - Hände an Griff / Vordergriff und echte Winkel für `index_01_r..index_03_r` am Abzug des Sturmgewehrs.
3. **Sicht- und Bewegungsprobe im gebauten Spiel** (Bilder von vorn, von der Seite und schräg hinten): weicher Übergang Hüfte ↔ Zielen, Nachladen aus der Zielhaltung, Schuss-Rückstoß, Pumpen der Schrotflinte und Bodenabstand der Arme/Waffe im Liegen bei −60° Blickwinkel.
