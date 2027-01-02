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

- **Automation-Tests in `Tests/OutpostCharacterAnimTests.cpp`:** **9** Tests (5 bestehende unverändert erhalten + **4 neue**):
  1. `Outpost.CharacterAnim.AimingPostureAllWeaponsStancesAndAngles` (420 Kombinationen: 4 Waffen × 3 Haltungen × Pitch −60..+60 × Yaw −55..+55)
  2. `Outpost.CharacterAnim.AimingTransitionsTriggerFingerBodyMetricsAndFarTier` (20-stufige Übergänge, Zeigefinger + JSON-Override, M190/F155/Brusttaschen-Probe, `DetailTier::Far`)
  3. `Outpost.CharacterAnim.AimingPosturePythonReferenceParity` (7 feste Vergleichsfälle aus `_bmad-output/technik/zielhaltung-referenz.json`, Toleranz < 0,05 cm)
  4. `Outpost.CharacterAnim.AimingPitchLutAccuracyAndThreadSafety` (72 Zwischenwinkel außerhalb des 5°-Rasters < 0,2 cm gegen volle 14×8-Rechnung, bewegter Vorderschaft & Rückstoß ohne Cache-Miss, 64-Worker-`ParallelFor`-Thread-Safety)
- **Gesamtzahl eindeutiger Automation-Tests im Modul `Outpost`:** **172** (nach Merge von `origin/jam/spiel` `827ac65`, 0 Duplikate).
- **Statisch geprüft:** Klammerbilanz (118 Dateien, 0 Fehler, 0 Konfliktmarker), Enums/JSONs/Testnamen (0 Fehler), Clang-`-Werror`-Audit (0 Funde), Python-Selbstprüfung (`420 + 18 + 21` Fälle grün), unabhängiger `g++ -std=c++20 -O2 -Wall -Wextra`-float32-Paritätstest gegen Python (< 0,001 cm Abweichung), `gitleaks` über alle neuen Commits (0 Funde).

---

## 7. Was erst der echte Bau & Blender zeigen können

1. **UE-5.9-Kompilierung (MSVC/UBT/UHT)** und Ausführung aller 172 Automation-Tests im Headless-Lauf (auf diesem Rechner ist keine Engine installiert).
2. **Flächen- und Kollisionsmessung in Blender** durch Thread Sturmgewehr mit `_bmad-output/technik/zielhaltung-referenz.json`:
   - Schaftkante an der echten A01-Brust-/Schulterplatte (insbesondere bei `clavicle_r`-Rückführung und nach Entscheidung, ob `Shoulder_R` weiter nach innen in Richtung Brusttasche wandern darf),
   - Helm-Freigang gegen die rechte Schulterplatte (`head_clearance`) bei 25° Kopfneigung,
   - Hände an Griff / Vordergriff und echte Winkel für `index_01_r..index_03_r` am Abzug des Sturmgewehrs.
3. **Sicht- und Bewegungsprobe im gebauten Spiel** (Bilder von vorn, von der Seite und schräg hinten): weicher Übergang Hüfte ↔ Zielen, Nachladen aus der Zielhaltung, Schuss-Rückstoß, Pumpen der Schrotflinte und Bodenabstand der Arme/Waffe im Liegen bei −60° Blickwinkel.

---

## 8. Runde 2: `827ac65`-Merge, Höhenwinkel-LUT & `Shoulder_R`-Empfindlichkeit

### 8.1 Einarbeitung `origin/jam/spiel` (`827ac65`)

- `origin/jam/spiel` (`827ac65`) konfliktfrei in `jam/zielhaltung` gemergt (enthält die 5 Probebau-Korrekturen inkl. Clang/LinuxServer-`-Werror`-Absicherung).

### 8.2 Kosten senken: Threadsicherer Höhenwinkel-LUT-Cache

- `FCharAnimAimPitchLut` speichert 25 Stützstellen über den Höhenwinkel (`−60° .. +60°`, Schritt `5°`) je `(statische Waffen-Sockets, Körpermaße, Haltungs-Grundneigung, Hand-Referenzsockets)`.
- `FCharAnimAimLutCache` ist threadsicher für Animations-Worker (`FCriticalSection` + `TSharedPtr<const FCharAnimAimPitchLut, ESPMode::ThreadSafe>`, maximal 128 Tabellen); der Tabellenbau erfolgt außerhalb des Locks, das Auslesen im Spiel sperrt nur für eine Zeigerkopie.
- **Bewegter Vorderschaft** (`ActivePumpOffsetCm` / `LiveForegripBoneDeltaCm`, z. B. Schrotflinte −3,35 cm) und **Rückstoß** (`RecoilKick`) bleiben vollständig außerhalb des LUT-Schlüssels und werden nach dem Lookup angewendet (0 zusätzliche Cache-Misses).
- **Rechnungen je zielender Figur und Bild (vorher vs. nachher):**

| Kennzahl je zielender Figur & Bild | Vorher (`db652b6`) | Nachher (LUT-Treffer im Spiel) |
| --- | --- | --- |
| Iterative `EvalObjective`-Auswertungen | **481–510** (Sturmgewehr 502–505, Schrotflinte 505–510, Patience 481–482) | **0** (einmalig ~481–510 beim ersten Aufruf je Waffe/Körper/Haltung) |
| Operationen im Spielbetrieb | 14 Durchgänge × 8 Achsen (~4.800 Vektor-/Quaternion-Ops) | **1 Cache-Lookup + 8 skalare `Lerp`s** |
| Max. Abweichung gegen volle 14×8-Rechnung (72 Zwischenwinkel + Pump/Rückstoß) | — | **0,0000 cm** (Vorgabe: < 0,2 cm, geprüft in `AimingPitchLutAccuracyAndThreadSafety`) |

### 8.3 Empfindlichkeit von `Shoulder_R` für die 3D-Leitung (A01 Mittel, 190 cm, Stehend, 0°/0°)

Geprüfter Suchraum: `X = 2..18 cm`, `Y = 6..20 cm`, `Z = 155..168 cm` (1-cm-Raster in Y/Z; `X = 2..8` im 1-cm-Raster, `X = 9..18` im 2-cm-Raster). Reproduzierbar mit `python3 game/tools/export_aim_pose.py --sensitivity --x-step 1`.

Bedingungen je Punkt: Auge → Visier **≤ 1,5 cm seitlich und ≤ 1,5 cm in der Höhe**, `Stock → Shoulder_R < 0,05 cm`, Hände `< 0,05 cm`, Armreserve links & rechts `≥ 4 %`, Kopfneigung `≤ 25°`, Hals+Kopf-Drehung `≤ 50°`, Auge hinter dem Visier (`X < 0`).

| `X` (cm) | Sturmgewehr (`Y` / `Z`, Punkte) | Schrotflinte (`Y` / `Z`, Punkte) | Patience (`Y` / `Z`, Punkte) | **Alle 3 gemeinsam (`Y` / `Z`, Punkte)** |
| ---: | --- | --- | --- | --- |
| **2** | `Y = 6..20`, `Z = 159..168` (121) | `Y = 6..18`, `Z = 155..164` (103) | `Y = 6..17`, `Z = 159..167` (88) | **`Y = 6..17`, `Z = 159..164` (42)** |
| **3** | `Y = 6..19`, `Z = 159..168` (98) | `Y = 6..16`, `Z = 155..164` (77) | `Y = 6..15`, `Z = 159..166` (59) | **`Y = 8..15`, `Z = 160..164` (25)** |
| **4** | `Y = 6..16`, `Z = 160..167` (71) | `Y = 6..13`, `Z = 156..163` (50) | `Y = 6..13`, `Z = 160..166` (37) | **`Y = 6..13`, `Z = 161..163` (13)** |
| **5** | `Y = 6..14`, `Z = 160..166` (48) | `Y = 6..10`, `Z = 156..162` (27) | `Y = 6..10`, `Z = 160..165` (22) | **`Y = 6..10`, `Z = 161..162` (4)** |
| **6** | `Y = 6..11`, `Z = 161..166` (29) | `Y = 6..8`, `Z = 157..161` (13) | `Y = 6..8`, `Z = 161..164` (10) | **`Y = 7`, `Z = 161` (1)** |
| **7** | `Y = 6..9`, `Z = 161..165` (17) | `Y = 6..7`, `Z = 158..161` (6) | `Y = 6..7`, `Z = 162..164` (4) | — (kein gemeinsames `Z`) |
| **8** | `Y = 6..7`, `Z = 162..165` (7) | — | — | — |
| **9–18** | — | — | — | — |

**Kernaussagen für die 3D-Leitung:**
- **Gesamt-Schnittmenge aller drei Langwaffen:** `X = 2..6 cm`, `Y = 6..17 cm`, `Z = 159..164 cm` (sicherste Kernzone: **`X = 2..4 cm`, `Y = 8..13 cm`, `Z = 161..163 cm`**, z. B. `(4 / 10 / 162)` mit Puffer auf allen Achsen).
- **`X` ist empfindlicher als `Y`:** Durch Oberkörperdrehung (`48°`) plus `clavicle_r`-Rückzug (`20°`) schwenkt jeder zusätzliche Zentimeter in `+X` den Schulterpunkt um `sin(68°) ≈ 0,93 cm` weiter nach rechts und verlängert zugleich den Weg zum Vordergriff. Ab `X ≥ 9 cm` liegt keine der drei Langwaffen mehr innerhalb von 1,5 cm.
- **Höhenfenster:** Schrotflinte braucht wegen des tiefer sitzenden Schafts (`Sight_Z − Stock_Z = 14,17 cm`) niedrigere Werte (`Z = 155..164`), Sturmgewehr und Patience höhere (`Z = 159..168`). Das gemeinsame Höhenband liegt bei **`Z = 159..164 cm`** (am weitesten offen bei `Z = 161..163 cm`).

Sobald der neue `Shoulder_R`-Punkt der 3D-Leitung vorliegt, wird er als Vorgabe in `GetDefaultAimBodyMetrics()` eingetragen und die Langwaffen-Tests in `OutpostCharacterAnimTests.cpp` werden auf die finale Abnahmegrenze umgestellt.

---

## 9. Dritte Runde: Vorderschaft-Rückzug (bis 10 cm), Mehrstart-Suche & Oberflächentabelle (`X = 12..20 cm`)

### 9.1 Änderungen am Löser & Laufzeitkosten

- **9. Variable (`ForegripSlideX ∈ [-10,0 .. 0,0] cm`):** Die linke Hand darf entlang des Vorderschafts (Waffen-`-X`) bis zu 10 cm nach hinten rücken (`OutpostCharacterAnimRules::MaxAimForegripSlideRearCm = 10.0f`, ausgegeben in `FOutpostSolvedCharacterPose::ActiveForegripSlideXCm`). Der Versatz wird über `AimSmooth` weich eingeblendet und nach dem LUT-Lookup auf `ForegripOnWeapon` angewendet; der bewegte Vorderschaft der Schrotflinte (`ActivePumpTravelOffsetCm`) und der Rückstoß bleiben weiterhin außerhalb der Tabelle.
- **Mehrstart-Suche ab `ChestYaw = 0°`:** `ChestYaw ∈ [0° .. 48°]` (statt `20° .. 48°`) und `ClavicleRYaw ∈ [-20° .. +20°]` (Vorziehen und Zurückziehen der rechten Schulter). Der Löser startet deterministisch aus 5 verschiedenen Ausgangshaltungen (fast gerader Oberkörper `ChestYaw = 4°` bis klassisch seitlich `46°`) und wählt global das beste Minimum (`SoftArmLimit = 0,955 · ArmTotal` für sicher `≥ 4 %` Reserve).
- **Keine Haltungssprünge über den Höhenwinkel:** Im Ziel-Koordinatensystem (`AimQuat`) ist die optimierte Haltung über `AimPitch ∈ [-60° .. +60°]` konstant, sodass zwischen benachbarten LUT-Stützstellen **0,000°** Sprung auftreten (explizit per Test in `AimingPitchLutAccuracyAndThreadSafety` und `export_aim_pose.py --check` abgesichert).
- **Kosten:** Bei einem einmaligen Cache-Miss (je Waffe × Körper × Haltung) laufen `~2.810–2.870` Zielauswertungen (5 Startpunkte × 9 Variablen × 14 Durchgänge); danach im Spiel weiterhin **0 Zielauswertungen** (1 Lock-Lookup + 9 `Lerp`s).

### 9.2 Empfindlichkeitstabelle auf der möglichen Oberfläche (`X = 12..20`, `Y = 6..20`, `Z = 155..168 cm`)

Reproduzierbar über `python3 game/tools/export_aim_pose.py --sensitivity` (1-cm-Raster, 1.890 Punkte je Waffe). Bedingungen je Punkt: Auge → Visier **≤ 4,0 cm seitlich und ≤ 1,5 cm in der Höhe**, `Stock → Shoulder_R < 0,05 cm`, Hände `< 0,05 cm`, Armreserve links & rechts `≥ 4 %`, Kopfneigung `≤ 25°`, Hals+Kopf-Drehung `≤ 50°`, Auge hinter dem Visier (`X < 0`), `ForegripSlideX ∈ [-10 .. 0] cm`.

| `X` (cm) | Sturmgewehr (`Y` / `Z`, Punkte) | Schrotflinte (`Y` / `Z`, Punkte) | Patience (`Y` / `Z`, Punkte) | **Alle 3 gemeinsam (`Y` / `Z`, Punkte)** |
| ---: | --- | --- | --- | --- |
| **12** | `Y = 6..12`, `Z = 160..168` (46) | `Y = 6..10`, `Z = 156..164` (35) | `Y = 6..10`, `Z = 160..167` (33) | **`Y = 6..10`, `Z = 160..164` (13)** |
| **13** | `Y = 6..11`, `Z = 160..168` (40) | `Y = 6..10`, `Z = 156..163` (33) | `Y = 6..10`, `Z = 160..167` (28) | **`Y = 6..10`, `Z = 160..163` (11)** |
| **14** | `Y = 6..11`, `Z = 160..168` (38) | `Y = 6..9`, `Z = 156..163` (26) | `Y = 6..9`, `Z = 160..166` (22) | **`Y = 6..9`, `Z = 161..163` (8)** |
| **15** | `Y = 6..10`, `Z = 160..167` (29) | `Y = 6..9`, `Z = 156..162` (22) | `Y = 6..9`, `Z = 160..165` (18) | **`Y = 6..8`, `Z = 161..162` (5)** |
| **16** | `Y = 6..10`, `Z = 160..166` (24) | `Y = 6..8`, `Z = 156..162` (19) | `Y = 6..8`, `Z = 160..165` (14) | **`Y = 6..8`, `Z = 161..162` (4)** |
| **17** | `Y = 6..9`, `Z = 160..166` (19) | `Y = 6..7`, `Z = 156..160` (8) | `Y = 6..7`, `Z = 160..164` (8) | — |
| **18** | `Y = 6..8`, `Z = 161..165` (12) | `Y = 6`, `Z = 156..158` (3) | `Y = 6`, `Z = 160..162` (3) | — |
| **19** | `Y = 6..7`, `Z = 160..163` (6) | — | — | — |
| **20** | `Y = 6`, `Z = 161..162` (2) | — | — | — |

Gesamt gültige Punkte auf `X = 12..20`: Sturmgewehr **216**, Schrotflinte **146**, Patience **126**, **alle drei gemeinsam: 41 Punkte** (`X = 12..16`, `Y = 6..10`, `Z = 160..164`).

### 9.3 Die drei besten Punkte je Waffe (mit allen 9 gelösten Winkeln/Werten)

Abkürzungen: `cy` = `ChestYaw`, `cr` = `ChestRoll`, `clavR = (Pitch, Yaw, Roll)`, `np` = `NeckPitch`, `hr` = `HeadRoll`, `cly` = `ClavicleLYaw` (alle in Grad), `slide` = `ForegripSlideX` (cm). `BaseChestPitch = -2,0°` (stehend).

| Waffe | Rang & Punkt `(X/Y/Z)` cm | Auge seitl. / Höhe (cm) | Reserve L / R | `cy` | `cr` | `clavR (P / Y / R)` | `np` | `hr` | `cly` | `slide` (cm) |
| --- | --- | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| **Sturmgewehr** | 1. `(12 / 6 / 164)` | `-0,01` / `+0,01` | `9,9 %` / `25,3 %` | `35,7°` | `+5,6°` | `4,7° / -20,0° / -3,4°` | `-5,8°` | `25,0°` | `21,8°` | `-9,9` |
| **Sturmgewehr** | 2. `(13 / 6 / 163)` | `-0,00` / `+0,02` | `9,0 %` / `24,9 %` | `35,7°` | `+4,2°` | `8,9° / -20,0° / -3,3°` | `-5,9°` | `25,0°` | `21,8°` | `-9,9` |
| **Sturmgewehr** | 3. `(12 / 6 / 165)` | `-0,03` / `-0,00` | `7,5 %` / `23,5 %` | `34,8°` | `+7,1°` | `0,0° / -20,0° / -4,5°` | `-5,7°` | `25,0°` | `21,8°` | `-9,9` |
| **Schrotflinte** | 1. `(12 / 6 / 159)` | `-0,06` / `+0,01` | `7,1 %` / `18,9 %` | `35,3°` | `+5,0°` | `7,0° / -20,0° / -3,7°` | `-5,9°` | `25,0°` | `21,8°` | `-9,9` |
| **Schrotflinte** | 2. `(12 / 6 / 160)` | `-0,07` / `+0,00` | `5,8 %` / `17,8 %` | `34,7°` | `+6,5°` | `2,2° / -20,0° / -4,1°` | `-5,7°` | `25,0°` | `21,8°` | `-9,9` |
| **Schrotflinte** | 3. `(13 / 6 / 159)` | `-0,16` / `+0,01` | `4,5 %` / `17,2 %` | `34,4°` | `+5,9°` | `6,5° / -20,0° / -4,4°` | `-5,8°` | `25,0°` | `21,9°` | `-9,9` |
| **Patience** | 1. `(12 / 6 / 163)` | `-0,12` / `+0,01` | `5,5 %` / `43,5 %` | `32,6°` | `+3,7°` | `5,8° / -20,0° / -6,7°` | `-5,8°` | `25,0°` | `21,8°` | `-9,9` |
| **Patience** | 2. `(12 / 6 / 162)` | `-0,10` / `+0,09` | `6,6 %` / `44,2 %` | `33,3°` | `+0,4°` | `10,0° / -20,0° / -5,2°` | `-6,5°` | `25,0°` | `21,8°` | `-9,9` |
| **Patience** | 3. `(12 / 6 / 164)` | `-0,20` / `-0,01` | `4,5 %` / `42,0 %` | `32,5°` | `+6,1°` | `1,2° / -20,0° / -7,8°` | `-5,6°` | `25,0°` | `21,9°` | `-10,0` |

### 9.4 Beste gemeinsame Punkte für alle drei Langwaffen (mit allen Winkeln)

1. **Bester gemeinsamer Punkt insgesamt (`X = 12..20`): `(12 / 6 / 161) cm`** (`max |lat| = 0,72 cm`, `max |vert| = 1,16 cm` — sogar unter der strengen 1,5-cm-Grenze; Alternative `(12 / 6 / 162)` liegt bei `max |lat| = 1,26 cm`, `max |vert| = 0,41 cm`):

| Waffe | Auge seitl. / Höhe (cm) | Reserve L / R | `cy` | `cr` | `clavR (P / Y / R)` | `np` | `hr` | `cly` | `slide` (cm) |
| --- | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| **Sturmgewehr** | `-0,72` / `+1,16` | `4,5 %` / `23,3 %` | `30,9°` | `-6,0°` | `10,0° / -10,7° / +1,8°` | `-18,4°` | `25,0°` | `21,9°` | `-9,9` |
| **Schrotflinte** | `-0,41` / `-0,07` | `4,5 %` / `17,7 %` | `33,2°` | `+8,8°` | `0,0° / -20,0° / -5,8°` | `-5,2°` | `22,4°` | `21,9°` | `-10,0` |
| **Patience** | `-0,59` / `+0,74` | `4,5 %` / `42,4 %` | `33,1°` | `-6,0°` | `10,0° / -18,4° / -0,8°` | `-11,4°` | `25,0°` | `21,9°` | `-9,9` |

2. **Bester gemeinsamer Punkt ab `X ≥ 14 cm` (Brustplatten-Vorderfläche): `(14 / 6 / 161) cm`** (`max |lat| = 1,65 cm`, `max |vert| = 1,14 cm`):

| Waffe | Auge seitl. / Höhe (cm) | Reserve L / R | `cy` | `cr` | `clavR (P / Y / R)` | `np` | `hr` | `cly` | `slide` (cm) |
| --- | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| **Sturmgewehr** | `-0,48` / `+1,14` | `4,5 %` / `19,5 %` | `35,3°` | `-6,0°` | `10,0° / -16,9° / -0,6°` | `-15,9°` | `25,0°` | `22,0°` | `-10,0` |
| **Schrotflinte** | `-1,65` / `-0,29` | `4,5 %` / `12,3 %` | `37,2°` | `+7,0°` | `2,5° / -20,0° / -10,0°` | `-4,1°` | `19,6°` | `22,0°` | `-10,0` |
| **Patience** | `-0,76` / `+0,82` | `4,5 %` / `40,1 %` | `34,3°` | `+3,9°` | `10,0° / -20,0° / -7,7°` | `-11,1°` | `25,0°` | `22,0°` | `-10,0` |

3. **Bester gemeinsamer Punkt außerhalb des A01-Halskragens (`X ≥ 14`, `Y ≥ 8`): `(14 / 8 / 161) cm`** (`max |lat| = 2,59 cm`, `max |vert| = 1,08 cm`; auch `(15 / 8 / 161)` bleibt mit `max |lat| = 3,25 cm`, `max |vert| = 1,03 cm` klar innerhalb 4,0 / 1,5 cm):

| Waffe | Auge seitl. / Höhe (cm) | Reserve L / R | `cy` | `cr` | `clavR (P / Y / R)` | `np` | `hr` | `cly` | `slide` (cm) |
| --- | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| **Sturmgewehr** | `-0,62` / `+1,08` | `4,5 %` / `21,9 %` | `34,1°` | `-1,7°` | `10,0° / -20,0° / -10,0°` | `-15,0°` | `25,0°` | `22,0°` | `-10,0` |
| **Schrotflinte** | `-2,59` / `-0,39` | `4,5 %` / `13,5 %` | `37,9°` | `+12,0°` | `0,0° / -20,0° / -10,0°` | `-4,1°` | `24,7°` | `22,0°` | `-10,0` |
| **Patience** | `-2,44` / `+0,67` | `4,5 %` / `40,9 %` | `34,7°` | `+4,2°` | `10,0° / -20,0° / -10,0°` | `-10,6°` | `25,0°` | `22,0°` | `-10,0` |

**Hinweis für Sturmgewehr (Blender-Nachmessung an A01):** `_bmad-output/technik/zielhaltung-referenz.json` enthält zusätzlich zu den Standardfällen jetzt auch die Oberflächen-Fälle inklusive `active_foregrip_slide_x_cm` und `solved_aim_params`.

---

## 10. Vierte Runde: Schrotflinte max 6 cm, natürlichere Haltung & Merge `24dcb29`

### 10.1 Einarbeitung & Code-Änderungen

- **`origin/jam/spiel` `24dcb29` eingearbeitet:** Konfliktfreier Merge mit den 7 Korrekturen aus `jam/spiel` (`OutpostEnemy`, `OutpostBoss`, `OutpostMenu`, `OutpostQuality`, `OutpostQuest`, `OutpostBossTests`, `OutpostEnemyModelTests`).
- **Vorderschaft-Rückzug je Waffe (`FOutpostWeaponPoseParams::MaxForegripSlideRearCm`):**
  - Sturmgewehr & Patience: **`10,0 cm`** (`OutpostCharacterAnimRules::MaxAimForegripSlideRearCm`).
  - Schrotflinte (`schrotflinte` / `PumpTravelCm > 0`): **`6,0 cm`** (`OutpostCharacterAnimRules::ShotgunMaxAimForegripSlideRearCm`), automatisch gesetzt über `GetDefaultMaxForegripSlideRearCm()` in `BuildWeaponPoseParamsFromWeaponDef()` und `ParseWeaponExportJson()` (optional per JSON-Feld `max_foregrip_slide_rear_cm` überschreibbar).
  - `MaxForegripSlideRearCm` und `bUseSoftJointLimitPenalty` sind Teil von `FCharAnimAimLutKey` (37 Wörter), sodass jede Kombination sauber getrennt im threadsicheren LUT gecacht wird.
- **Weiche Strafe nah am Gelenkanschlag (`bUseSoftJointLimitPenalty = true`, Standard):**
  - Seitlich `0,25 · dy² + 1,0 · soft(dy, ±1,5 cm)` (nimmt bis ca. 1,5–2 cm seitlichen Versatz in Kauf, statt Kopf und linkes Schlüsselbein an den Anschlag zu zwingen).
  - Höhe `2,0 · dz² + 80,0 · soft(dz, ±1,15 cm)` (hält den Höhenfehler überall zuverlässig unter `1,5 cm`, selbst bei Default A01 M190 max `1,28 cm`).
  - Quadratische Komfortbarrieren: `HeadRoll ≤ 14°` (hart `25°`), `ClavicleLYaw ≤ 12°` (hart `22°`), `ClavicleRYaw ∈ [-14°, +14°]` (hart `±20°`), `ChestRoll ∈ [-4°, +7°]`, `ClavicleRPitch ≤ 7°`, `ClavicleRRoll ∈ [-7°, +5°]`, `NeckPitch ∈ [-14°, +8°]`.
  - Laufzeitkosten unverändert: **0 Zielauswertungen / Bild** bei LUT-Treffer (`9 Lerps`), kein Haltungssprung über `-60°..+60°`.

### 10.2 Vergleich: Variante A (ohne Anschlag-Strafe) vs. Variante B (weiche Anschlag-Strafe, Standard)

Beide Varianten rechnen mit **Schrotflinte max `6 cm`**, Sturmgewehr & Patience max `10 cm`, `Stock < 0,05 cm`, Hände `< 0,05 cm`, Armreserve `≥ 4 %`.

| Punkt `(X/Y/Z)` & Waffe | **A (ohne Strafe):** lat / vert (cm) | **A:** `hr` / `cly` / `cy` / `slide` | **B (weiche Strafe):** lat / vert (cm) | **B:** `hr` / `cly` / `cy` / `slide` |
| --- | ---: | --- | ---: | --- |
| `(12 / 6 / 161)` **Sturmgewehr** | `-0,99` / `+1,20` | `25,0°` / `15,9°` / `34,5°` / `-9,9` | **`-1,39` / `+1,17`** | `25,0°` / **`13,5°`** / `35,8°` / `-10,0` |
| `(12 / 6 / 161)` **Schrotflinte (6 cm)** | `-2,25` / `-0,43` | `17,9°` / `16,5°` / `41,9°` / `-6,0` | **`-2,52` / `-0,56`** | **`16,5°`** / **`15,9°`** / `42,1°` / `-6,0` |
| `(12 / 6 / 161)` **Patience** | `-0,46` / `+0,91` | `25,0°` / `16,1°` / `34,6°` / `-10,0` | **`-1,41` / `+1,20`** | **`23,4°`** / **`14,9°`** / `34,7°` / `-10,0` |
| `(12 / 6 / 162)` **Sturmgewehr** | `-0,27` / `+0,44` | `25,0°` / `15,8°` / `35,7°` / `-9,9` | **`-0,97` / `+1,19`** | **`21,1°`** / **`12,7°`** / `35,5°` / `-10,0` |
| `(12 / 6 / 162)` **Schrotflinte (6 cm)** | `-3,64` / `-0,88` | `12,6°` / `15,9°` / `42,0°` / `-6,0` | **`-2,77` / `-1,15`** | **`15,8°`** / **`16,3°`** / `42,1°` / `-6,0` |
| `(12 / 6 / 162)` **Patience** | `-0,15` / `+0,11` | `25,0°` / `15,9°` / `33,9°` / `-9,9` | **`-1,72` / `+1,16`** | **`19,0°`** / **`13,4°`** / `34,3°` / `-10,0` |
| `(14 / 6 / 161)` **Sturmgewehr** | `-0,28` / `+1,26` | `25,0°` / `16,2°` / `37,3°` / `-10,0` | **`-0,33` / `+1,30`** | `25,0°` / **`13,4°`** / `37,8°` / `-10,0` |
| `(14 / 6 / 161)` **Schrotflinte (6 cm)** | `-4,24` / `-1,00` *(> 4 cm)* | `13,1°` / `22,0°` / `42,2°` / `-6,0` | **`-3,81` / `-1,20`** | **`14,8°`** / `21,7°` / `42,4°` / `-6,0` |
| `(14 / 6 / 161)` **Patience** | `-1,12` / `+0,81` | `25,0°` / `16,0°` / `38,0°` / `-10,0` | **`-1,97` / `+1,18`** | **`22,2°`** / **`15,4°`** / `38,9°` / `-10,0` |

**Wichtige Beobachtung zu `Z = 161` vs. `Z = 162`:**
- Bei `Z = 161` zwingt allein die Visierhöhe des Sturmgewehrs den Kopf nahe an `25°` (weil das Auge durch die Neigung ~1 cm tiefer kommt), während `ClavicleLYaw` bereits von `21,9°` auf `13,5°` entspannt.
- Nur 1 cm höher bei **`(12 / 6 / 162)`** lösen sich **alle drei Langwaffen deutlich von beiden Anschlägen** (`HeadRoll` **`21,1° / 15,8° / 19,0°`** statt `25°`, `ClavicleLYaw` **`12,7° / 16,3° / 13,4°`** statt `22°`) — und `Schrotflinte` verbessert sich seitlich sogar von `-3,64 cm` (A) auf **`-2,77 cm`** (B).

### 10.3 Gültige Oberflächenpunkte (`X = 12..20`, `Y = 6..20`, `Z = 155..168 cm`, Schrotflinte max 6 cm)

| Variante | Sturmgewehr | Schrotflinte (6 cm) | Patience | **Alle 3 gemeinsam** |
| --- | ---: | ---: | ---: | --- |
| **A (ohne Anschlag-Strafe)** | 186 | 62 | 102 | **4 Punkte:** `(12,6,161)`, `(12,6,162)`, `(12,7,161)`, `(13,6,161)` (`X = 12..13`) |
| **B (weiche Anschlag-Strafe, Standard)** | 164 | 55 | 82 | **9 Punkte:** `X = 12..14`, `Y = 6..8`, `Z = 161..163` — u. a. `(12,6,161)`, `(12,6,162)`, `(12,8,161)`, `(13,6,161)`, **`(14,6,161)`** |

Reproduzierbar per:
- Variante B (Standard): `python3 game/tools/export_aim_pose.py --sensitivity`
- Variante A (Rohsuche): `python3 game/tools/export_aim_pose.py --sensitivity --raw`

### 10.4 Blender-Referenz (`zielhaltung-referenz.json`)

`_bmad-output/technik/zielhaltung-referenz.json` wurde neu erzeugt (**34 Posen**, per `python3 game/tools/export_aim_pose.py --check` verifiziert) und enthält für die Nachmessung an A01:
- Alle drei Langwaffen am gemeinsamen Punkt **`(12 / 6 / 161)`** (`*_idle_aim_surface_12_6_161` in Variante B + `*_raw` in Variante A zum direkten Bildvergleich),
- Alle drei Langwaffen an **`(12 / 6 / 162)`** (`*_idle_aim_surface_12_6_162` + `*_raw`) als natürlichere Alternative ohne 25°-Kopfneigung,
- Alle drei Langwaffen an **`(14 / 6 / 161)`** (`*_idle_aim_surface_14_6_161`) auf der Brustplatten-Vorderfläche.

Sobald das Sturmgewehr den endgültigen `Shoulder_R`-Punkt an der echten A01-Brustplatte vermessen hat, tragen wir ihn als Vorgabe in `GetDefaultAimBodyMetrics()` ein.

---

## 11. Fünfte Runde: Fester Schulterpunkt `(12 / 6 / 162)`, reale Magazin-Grenzen & echte Fingerwinkel

### 11.1 Beschlossener Schulterpunkt & datengetriebene Grenzen in `weapons.json`

- **Fester Standard-Schulterpunkt:** `FOutpostCharacterBodyMetrics::ShoulderRRefCS = (12,0 / 6,0 / 162,0) cm` (`GetDefaultAimBodyMetrics()` in `OutpostCharacterAnim.cpp` und `DEFAULT_BODY_METRICS` in `export_aim_pose.py`).
- **Datengetriebene Rückzugsgrenzen & Fingerwinkel (`OutpostData.h` + `game/Content/Data/weapons.json`):**
  Neue kompakte Felder unter `weapons[].model` (über `FJsonObjectConverter` automatisch geladen; künftige Modelle mit mehr Platz am Vorderschaft ändern nur noch `weapons.json`, kein C++):
  - `maxForegripSlideRearCm`: Sturmgewehr **`6,0 cm`**, Schrotflinte **`6,0 cm`**, Patience **`2,5 cm`**, Pistole **`0,0 cm`**.
  - `indexReadyRxDeg` / `indexReadyRyDeg`, `indexFireRxDeg` / `indexFireRyDeg`, optional `pinkyGripRxDeg`: nur die kompakten gemessenen Winkel aus `origin/jam/3d-sturmgewehr@7a702c7` (`fingerwinkel-*.json`), keine großen Tabellen im Spiel.
- **Echte Fingerwinkel auf allen 15 rechten Fingerknochen:**
  - `CharAnim_BuildRightHandFingerQuats` erzeugt alle 15 `delta_rest_hand_ue`-Quaternionen (`thumb_01..03_r`, `index_01..03_r`, `middle_01..03_r`, `ring_01..03_r`, `pinky_01..03_r`) bitgenau zu den 4 `fingerwinkel-*.json` (Abweichung `≤ 5e-7` über alle `4 × 2 × 15 = 120` Quaternionen geprüft!).
  - Übergang zwischen `ready_finger_off` (Hüfte/Nachladen) und `fire_finger_on` (Zielen/Schießen) per Quaternion-SLERP; bei aktivem Schuss leichter negativer Beuge-Impuls (`-1,5° / -2,5° / -1,5°`).
  - `ApplySolvedPoseToCompactPose` wendet die knochenroll-unabhängige Kette `Q_cum(B) = Q_cum(Parent) · delta_rest_hand_ue(B)`, `R_CS(B) = HandDeltaCS · Q_cum(B) · R_ref_CS(B)` an (funktioniert damit auch für den 90°-Roll auf `pinky_03_r` und öffnet `pinky_02/03_r` bei der Pistole um `4°/6°` für den ausgestellten Magazinboden).
- **Schießgefühl 7f5a804:** Vollständig unberührt (`Hand`, `Muzzle()`, Streuung, Rückstoß, Kamera, Schadens-/Feuerraten-Felder in `weapons.json`).

### 11.2 Ergebnisse an `(12 / 6 / 162) cm` mit realen Grenzen (`6,0 / 6,0 / 2,5 / 0,0 cm`)

Abnahme: seitlich `≤ 4,0 cm`, Höhe `≤ 1,5 cm`, Kopfneigung `≤ 25°`, Hals+Kopf `≤ 50°`, Armreserve `≥ 4 %`, `Stock < 0,05 cm`, Hände `< 0,05 cm`. **Alle vier Waffen erfüllen alle Abnahmegrenzen in allen drei Körperhaltungen (`Idle`, `CrouchIdle`, `Prone`) und über den vollen Blickwinkelbereich (`-60..+60°` Pitch, `-55..+55°` Yaw):**

| Waffe (Rückzugsgrenze) | Haltung | Auge seitl. / Höhe (cm) | Kopfneigung (`hr`) | Oberkörper (`cy`) / `cly` | Reserve L / R | Rückzug (`slide`) |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| **Sturmgewehr** (`6,0 cm`) | Stehend (`Idle`) | **`-0,97` / `+1,20`** | **`22,7°`** | `41,4°` / `13,4°` | `4,5 %` / `23,0 %` | `-6,0 cm` |
| **Sturmgewehr** (`6,0 cm`) | Hockend (`CrouchIdle`) | **`-0,79` / `+1,15`** | `25,0°` | `41,9°` / `13,9°` | `4,5 %` / `21,9 %` | `-6,0 cm` |
| **Sturmgewehr** (`6,0 cm`) | Liegend (`Prone`) | **`-0,15` / `+1,47`** | `25,0°` | `42,2°` / `13,3°` | `4,5 %` / `22,7 %` | `-6,0 cm` |
| **Schrotflinte** (`6,0 cm`) | Stehend (`Idle`) | **`-2,77` / `-1,15`** | **`15,8°`** | `42,1°` / `16,3°` | `4,5 %` / `16,1 %` | `-6,0 cm` |
| **Schrotflinte** (`6,0 cm`) | Hockend (`CrouchIdle`) | **`-2,89` / `-1,16`** | **`15,6°`** | `42,0°` / `16,0°` | `4,5 %` / `16,1 %` | `-6,0 cm` |
| **Schrotflinte** (`6,0 cm`) | Liegend (`Prone`) | **`-2,99` / `-1,17`** | **`15,1°`** | `42,0°` / `16,3°` | `4,5 %` / `16,0 %` | `-6,0 cm` |
| **Patience** (`2,5 cm`) | Stehend (`Idle`) | **`-2,57` / `+1,11`** | **`20,5°`** | `44,1°` / `22,0°` | `4,5 %` / `42,4 %` | `-2,5 cm` |
| **Patience** (`2,5 cm`) | Hockend (`CrouchIdle`) | **`-2,45` / `+1,17`** | **`22,1°`** | `44,8°` / `22,0°` | `4,5 %` / `41,4 %` | `-2,5 cm` |
| **Patience** (`2,5 cm`) | Liegend (`Prone`) | **`-2,08` / `+1,19`** | **`23,9°`** | `45,6°` / `22,0°` | `4,5 %` / `40,2 %` | `-2,5 cm` |
| **Pistole** (`0,0 cm`) | Stehend / Hockend / Liegend | **`0,00` / `0,00`** | **`0,0°`** | `12,0°` / `8,0°` | `12,7 %` / `12,7 %` | `0,0 cm` |

**Offen / ehrlich gemeldet (keine Grenze still gelockert):**
- **Patience (`2,5 cm`):** Alle Abnahmegrenzen sind eingehalten (`-2,57 / +1,11 cm`, Kopfneigung entspannt bei `20,5°`), aber wegen des langen Vordergriffs (`39,47 cm`) bei nur `2,5 cm` zulässigem Rückzug vor dem Munitionskasten steht das linke Schlüsselbein (`clavicle_l`) am Anschlag (`22,0°`) und die linke Armreserve an der Untergrenze (`4,5 %`). Sobald das neue Patience-Modell mehr Greifplatz vor dem Kasten bekommt, reicht eine Erhöhung von `maxForegripSlideRearCm` in `weapons.json`.
- **Sturmgewehr im Hocken / Liegen:** Stehend liegt die Kopfneigung bei `22,7°`, im Hocken und Liegen erreicht sie wegen der steiler vorgebeugten Basis-Brustneigung (`-4°` / `-6°`) wieder das 25°-Limit (Liegen Höhe `+1,47 cm` knapp unter `1,50 cm`).

### 11.3 Blender-Referenz & Prüfstand

- **Referenz-JSON:** `_bmad-output/technik/zielhaltung-referenz.json` (**24 Posen** an `(12 / 6 / 162)` inkl. aller 4 Waffen × 3 Haltungen, Hüft-Posen `ready_finger_off` aller 4 Waffen, Blickwinkel `±60° / ±55°`, `*_raw`-Vergleich und aller 15 Fingerknochen je Pose mit `delta_rest_hand_ue_xyzw`).
- **Nachprüfung:** `python3 game/tools/export_aim_pose.py --check` bestanden (420 Zielwinkel an `(12/6/162)` + 18 Althaltungen + 21 Übergänge + Pitch-Stetigkeit + `weapons.json`-Sync), 120 Finger-Quaternionen gegen `origin/jam/3d-sturmgewehr@7a702c7` auf `≤ 5e-7` geprüft, C++-Float32-Parität auf allen 11 Golden-Fällen verifiziert (`< 0,25 cm`), **172** eindeutige Tests im Modul (9 in `OutpostCharacterAnimTests.cpp`). Echter UE-5.9-Bau steht mangels lokaler Engine weiter aus.

---

## 12. Sechste Runde: Flaches Liegen mit Bodenkontakt (Ellbogen, Becken, Füße) & linke Stulpe

### 12.1 Vermessung der bestehenden Spielhöhen im Liegen (unverändert, Vorschlag an Main)

Aus `OutpostMovement.h` / `OutpostMovement.cpp` und `OutpostCharacter.cpp` gemessen (nichts geändert, Schießgefühl `7f5a804` unberührt):

| Größe im Spiel (`Prone`) | Aktueller Spielwert (über Boden `Z = 0`) | Echte liegende A01-Figur (mit Ellbogen am Boden) | Differenz & Befund |
| --- | ---: | ---: | --- |
| **Kollisionskapsel** (`OutpostMovement.h:58-60`, `OutpostMovement.cpp:184`) | `HalfHeight = 60 cm` → **Gesamthöhe `120 cm`** (teilt Hocken-Kapsel, Radius `36 cm`) | ca. `48–52 cm` (Helm-Oberkante ca. `58–62 cm`) | **~60–70 cm zu hoch:** Treffer- und Deckungshöhe im Liegen entspricht noch Hocken. |
| **Kamera 1P** (`OutpostCharacter.cpp:3434, 3670`) | `EyeHeight = 62,0 cm` | Auge visuell bei **`47–49 cm`** | **~13–15 cm zu hoch** gegenüber der realen liegenden Figur. |
| **Kamera 3P-Pivot** (`OutpostCharacter.cpp:3524`, `ShoulderOffset.Z = +14`) | `62,0 + 14,0 = 76,0 cm` | — | Hoch über der liegenden Silhouette, für 3P-Übersicht aber funktional. |
| **Ballistische Mündung 3P** (`OutpostCharacter.cpp:2749, 3489`) | `HandHeight = 30,0 cm` + `Muzzle().Z = +7 cm` → **`37,0 cm`** | Visuelle Lauf-/Visierhöhe ca. `36–41 cm` | **Passt bereits sehr gut** zur liegenden Figur! |
| **Ballistische Mündung 1P** (`OutpostCharacter.cpp:3485`) | `Camera 62,0` + `Hold.Z (-15,0)` + `Muzzle().Z (+7,0)` → **`54,0 cm`** | Visuelle Laufhöhe ca. `36–41 cm` | **~13–17 cm zu hoch** (folgt direkt der 1P-Kamerahöhe `62 cm`). |

**Vorschlag an Main (für einen eigenen Bewegungs-/Kamera-Auftrag, nicht in diesem Branch):**
1. **1P-Augenhöhe im Liegen** von `62 cm` auf ca. **`47–49 cm`** absenken (damit sinkt die 1P-Mündung automatisch von `54 cm` auf `~39–41 cm` in den Bereich der 3P-Mündung `37 cm`).
2. **3P-`HandHeight = 30 cm` (`Muzzle() = 37 cm`)** unverändert lassen — sie trifft bereits die reale liegende Gewehrhöhe.
3. **Kollisionskapsel im Liegen:** eigene `ProneHalfHeight` von ca. **`30–34 cm`** (Gesamthöhe `60–68 cm`, ggf. kleinerer Radius oder Kapsel-Prüfung beim Aufstehen) statt der 120-cm-Hocken-Kapsel einführen, damit Deckung und Beschuss im Liegen zur liegenden Figur passen.

### 12.2 Umbau Liegen (`Prone`) — vorher vs. nachher

Ursache des bisherigen „Liegestützes“: `PelvisZ = 22 cm`, `PelvisPitch = -76°` und lineare SLERP auf `ChestPitch = -6°` hoben `spine_05` auf `54,3 cm`, das Auge auf `81 cm` und beide Ellbogen auf `40–50 cm` in die Luft; die Füße standen auf den Zehenspitzen.

**Neuer Aufbau (gilt einheitlich für Zielen, Hüfte, Kriechen, Pistole und `DetailTier::Far`):**
- **Becken, Bauch, Oberschenkel am Boden:** `PelvisZ = 14,0 cm`, `PelvisPitch = -88°`, niedriger Lendenbogen `ProneSpineAlphas = { 0,01, 0,03, 0,08, 0,22, 1,00 }` → `spine_01..03` liegen flach bei `14,3–15,6 cm`, die obere Brust (`spine_05`) hebt sich leicht auf `19,8–20,7 cm`.
- **Beide Ellbogen am Boden (`CharAnim_SolveProneElbowOnFloorIk`):** Exakte analytische 2-Knochen-IK wählt den Ellbogenwinkel auf dem Schulter-Hand-Kreis gezielt auf Bodenhöhe `TargetElbowZ = 10,0 cm` (A01-Ellbogenschützer-Radius `~9,5–10,5 cm` laut `sizes.json`), bei `0,000 cm` Hand-zu-Griff-Fehler und exakten Knochenlängen.
- **Dedizierter Prone-Zielsucher im selben threadsicheren LUT-Cache (`FCharAnimAimLutCache`):** 13 anatomische Parameter mit Bodenkontakt-Priorität und der freigegebenen 4-cm-Höhentoleranz für Auge und Schaft (`ProneAimVerticalToleranceCm = 4,0 cm`, `ProneStockVerticalToleranceCm = 4,0 cm`), **0 Iterationen je Bild bei Cache-Treffer**, `< 0,2 cm` LUT-Abweichung.
- **Beine leicht gespreizt, Füße flach nach außen (`FootDeltaQuat[2]`, `bHasExplicitFootRotation`):** Oberschenkel/Knie flach am Boden (`Knee.Z = 11,6 cm`), Beine leicht gespreizt (`Knie-Abstand > 35 cm`, `Fuß-Abstand > 45 cm`), beim Kriechen horizontaler Frosch-Beinzug entlang `Z = 0` ohne Hochstechen der Knie. `CharAnim_MakeProneFootDeltaQuat` dreht `foot_l`/`foot_r` knochenroll-unabhängig flach nach außen (Zehen horizontal nach außen, Stiefel-Innenkante auf `Z = 0`, `Foot.Z = 9,5 cm`).
- **`DetailTier::Far` im Liegen:** Überspringt weiterhin die iterative Zielsuche (0 Suchschritte), wendet aber im Liegen den flachen Rumpf + die billige analytische Bein-/Arm-IK an, damit auch weit entfernte liegende Figuren flach auf Bauch und beiden Ellbogen mit gespreizten Füßen liegen.

| Fall (`Prone`, `Pitch = 0°, Yaw = 0°`) | Becken / `spine_05` Z (cm) | Ellbogen L / R Z (cm) | Knie / Fuß Z (cm) | Auge seitl. / Höhe (cm) | Schaft-Abstand (cm) | Reserve L | Kopf / Hals-Yaw |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **Vorher (`bbc0b49`, Sturmgewehr Zielen)** | `22,0` / `54,3` | `~44` / `~41` *(Luft)* | `~21` / `15,0` *(Spitzen)* | `-0,15` / `+1,47` | `0,00` | `4,5 %` | `25,0°` / `42,3°` |
| **Sturmgewehr · Liegen Zielen** | **`14,0` / `20,5`** | **`10,3` / `10,0`** | **`11,6` / `9,5`** | **`-1,33` / `+1,42`** | **`2,58`** | `16,5 %` | `25,0°` / `48,0°` |
| **Schrotflinte · Liegen Zielen** | **`14,0` / `20,7`** | **`12,4` / `10,5`** | **`11,6` / `9,5`** | **`-3,60` / `-0,15`** | **`3,80`** | `21,3 %` | `25,0°` / `48,2°` |
| **Patience · Liegen Zielen** | **`14,0` / `20,7`** | **`12,0` / `10,0`** | **`11,6` / `9,5`** | **`-3,56` / `+2,91`** | **`3,80`** | `14,7 %` | `25,0°` / `48,2°` |
| **Pistole · Liegen Zielen** | **`14,0` / `19,8`** | **`10,0` / `10,0`** | **`11,6` / `9,5`** | **`0,00` / `+3,60`** | `—` | `28,2 %` | `0,0°` / `19,1°` |
| **Sturmgewehr · Liegen Hüfte / Kriechen / Far** | **`14,0` / `19,9–20,1`** | **`10,0` / `10,0`** | **`11,6` / `9,5`** | *(Hüfte/Far)* | — | `16,9–20,0 %` | `0,0°` / `29°` |
| **Pistole · Liegen Hüfte / Kriechen / Far** | **`14,0` / `19,8–20,0`** | **`10,0` / `10,0`** | **`11,6` / `9,5`** | *(Hüfte/Far)* | — | `34,9–45,1 %` | `0,0°` / `15°` |

**Ehrliche Grenzen im Liegen:**
- Bei **Schrotflinte** (`ElbL.Z = 12,4 cm`) und **Patience** (`ElbL.Z = 12,0 cm`) liegt der linke Ellbogen-Knochen wegen des hohen/langen Vordergriffs `2,0–2,4 cm` höher als der rechte (`10,0–10,5 cm`); mit dem ~`10 cm`-A01-Ellbogenschutz liegt er damit noch sehr bodennah (~`1–2 cm` Restluft am linken Schützer), während alle Ziel-, Schaft- (`≤ 3,8 cm`) und Winkelgrenzen eingehalten bleiben.
- Bei **Stehen und Hocken** blieben alle abgenommenen Werte aus `bbc0b49` (Auge, Schaft, Kopfneigung, Finger, Armreserve) bitgenau unverändert.

### 12.3 Linke Stulpe am Magazin (Stehen & Hocken, Langwaffen)

`LeftElbowHint` wurde für Langwaffen (Stehen & Hocken) von `(-0,70, -0,62, -0,35)` auf **`(-0,94, -0,22, -0,25)`** nach außen gedreht — **`hand_l` (Position und Drehung) bleibt zu 100 % unverändert**:
- Der linke Ellbogen schwingt um **`2,0 cm`** weiter nach außen (`Elb_wep_Y`: Sturmgewehr `-18,05 → -20,25 cm`, Patience `-19,82 → -21,81 cm`, Höhe bleibt natürlich unter Schulterniveau).
- **Unterarm-/Stulpenabstand zum Magazin:**
  - **Sturmgewehr (`Rifle_Magazine`):** `+4,1 mm` mehr Luft bei 4 cm hinter dem Handgelenk (`5,38 → 5,79 cm`), `+7,3 mm` bei 8 cm (`8,03 → 8,76 cm`).
  - **Patience (`Patience_Magazine`):** `+3,8 mm` mehr Luft bei 4 cm (`2,58 → 2,96 cm`), `+7,4 mm` bei 8 cm (`4,51 → 5,25 cm`).
- **Ehrlicher Hinweis:** Ein direkter lokaler Kontakt am starren Handgelenk/Handballen selbst (`hand_l` bei `t = 1,0`, Abstand `3,06 cm` zur Magazinbox am Sturmgewehr) hängt allein an der festen `Hand_L`-Position (`"Die Hand bleibt, wo sie ist"`) und lässt sich durch Ellbogendrehung nicht weiter vergrößern — wie vorgegeben belassen für die neuen Waffenmodelle.

### 12.4 Blender-Referenz & Prüfstand (Runde 6)

- **Referenz-JSON:** `_bmad-output/technik/zielhaltung-referenz.json` (**30 Posen**, neu erzeugt über `python3 game/tools/export_aim_pose.py --check`), jetzt zusätzlich mit:
  - allen 4 Waffen im neuen flachen Liegen (`*_prone_aim_p0_y0`),
  - Prone-Hüfte (`assault_rifle_prone_hip_p0_y0`, `service_pistol_prone_hip_p0_y0`),
  - Prone-Kriechen (`assault_rifle_prone_crawl_p0_y0`, `service_pistol_prone_crawl_p0_y0`),
  - Prone-Distanz (`assault_rifle_prone_far_p0_y0`, `service_pistol_prone_far_p0_y0`),
  - `delta_rotation_xyzw` nun auch auf `thigh_l/r`, `calf_l/r` und (im Liegen) auf `foot_l/r` für die flach nach außen gedrehten Stiefel.
- **Tests:** **173** eindeutige Automation-Tests im Modul (**10** in `OutpostCharacterAnimTests.cpp`, neu: `Outpost.CharacterAnim.ProneGroundContactElbowsFeetCrawlAndFar`).
- **Nachprüfung ohne lokale UE 5.9:** `export_aim_pose.py --check` (420 Zielwinkel + 12 Prone-Hüft/Kriech/Far-Fälle + 18 Althaltungen + 21 Übergänge + Pitch-Stetigkeit), C++-Float32-Parität gegen Python via `g++ -std=c++20 -O2` (`max 0,22 cm` Ort / `0,17 cm` `lat`), statische C++-Prüfskripte und `gitleaks` über neue Commits bestanden. Erst der echte UE-5.9-Bau und die Blender-Nachstellung können die visuelle Bodensilhouette der A01-Stiefel, -Ellbogenschützer und der Brustplatte im Liegen endgültig bestätigen.

---

## 13. Runde 7 (Abschluss): Rüstungsdicke je Körper & Ellbogen-Bodenkontakt 8,5 cm (`origin/main@1b2ab65`)

Auftrag: `origin/main@1b2ab65:_bmad-output/technik/auftrag-zielhaltung.md` (Abschnitt „Siebte Runde, letzte, nach der Nachmessung von f6a4f5f“), Messgrundlage `origin/jam/3d-sturmgewehr@b92e7e3:_bmad-output/3d-sturmgewehr/zielhaltung-f6a4f5f-messung.json`.

**Unverändert:** Stehen und Hocken sind über alle 20 nicht-liegenden Referenzposen in `zielhaltung-referenz.json` **100 % bitgenau unverändert** gegenüber `f6a4f5f` (inkl. Stulpe am Magazin, Kopfneigung, Schaft, Finger). Kamera, `Hand`, `Muzzle()`, Kollisionskapsel, Streuung, Rückstoß und Ich-Perspektive (`7f5a804`) blieben unberührt.

### 13.1 Rüstungsdicken als Datenwerte je Körper (`FOutpostCharacterBodyMetrics`)

In `OutpostCharacterAnim.h` (`FOutpostCharacterBodyMetrics`), `OutpostCharacterAnim.cpp` (`GetDefaultAimBodyMetrics()`, `FCharAnimAimLutKey` mit jetzt `41` Wörtern) und `game/tools/export_aim_pose.py` (`DEFAULT_BODY_METRICS` + JSON-Export unter `body_metrics` / `default_body_metrics`) liegen die fünf Rüstungsdicken im Liegen als Daten je Figur — zukünftige Rüstungen und Körpergrößen greifen direkt ohne Codeänderung:

| Feld (`FOutpostCharacterBodyMetrics`) | A01-Vorgabe (cm) | Gemessene A01-Dicke (`b92e7e3`) | Wirkung in der Kinematik |
| --- | ---: | ---: | --- |
| `PronePelvisHeightCm` | **`17,5`** | `17,05 cm` (`-30,5 mm` bei `14,0`) | Setzt `PelvisPos.Z = PronePelvisHeightCm + GroundZ` (+`3,5 cm` gegen `f6a4f5f`) |
| `ProneChestHeightCm` | **`18,3`** | `18,20 cm` (`-33,1..-35,1 mm`) | Leitet `PelvisPitch` (`CharAnim_ComputePronePelvisPitchDeg`) ab, sodass `spine_02` über `ProneChestHeightCm` liegt; bei Pistole `ChestPitch` von `-20°` auf `-12°` gehoben (+`4,5 cm` an der unteren Brustkante) |
| `ProneKneeHeightCm` | **`14,0`** | `13,87 cm` (`-22,5..-23,5 mm`) | Analytische Bein-IK (`CharAnim_SolveProneElbowOnFloorIk`) setzt `calf_l/r.Z` exakt auf `14,00 cm` (auch beim Kriechen) |
| `ProneFootHeightCm` | **`10,7`** | `10,62 cm` (`-11,2 mm` bei `9,5`) | Setzt `foot_l/r.Z` auf `10,70 cm` (Stiefel-Innenkante plan auf `Z = 0`) |
| `ProneElbowHeightCm` | **`8,5`** | `8,45 cm` (`+14,3..+38,7 mm` Luft) | Ellbogen-Ziel für Arm-IK und Prone-Zielsucher (`FCharAnimAimLutKey` berücksichtigt Becken, Brust und Ellbogen) |

### 13.2 Liegen vorher (`f6a4f5f`) vs. nachher (Runde 7) — Knochenhöhen & prognostizierter A01-Bodenabstand

| Fall (`Prone`, `Pitch = 0°, Yaw = 0°`) | Becken / `s2` / `s5` Z (cm) | Knie / Fuß Z (cm) | Ellbogen L / R Z (cm) *(vorher)* | Prognose A01-Fläche `Z_min` (cm): Becken / Brust / Knie / Stiefel / Elb L / Elb R | Auge seitl. / Höhe (cm) | Schaft (cm) | Reserve L |
| --- | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| **Sturmgewehr · Zielen** | `17,5` / `18,3` / `23,0` | `14,0` / `10,7` | **`8,55` / `8,50`** *(10,31 / 10,00)* | **`+0,45` / `-0,43` / `+0,13` / `+0,08` / `+0,10` / `+0,05`** | `-1,70` / `+2,80` | `3,90` | `27,7 %` |
| **Schrotflinte · Zielen** | `17,5` / `18,3` / `22,9` | `14,0` / `10,7` | **`11,27` / `9,46`** *(12,45 / 10,52)* | `+0,45` / `-0,54` / `+0,13` / `+0,08` / **`+2,82`*** / `+1,01` | `-3,79` / `+0,31` | `3,90` | `30,6 %` |
| **Patience · Zielen** | `17,5` / `18,3` / `22,9` | `14,0` / `10,7` | **`10,28` / `8,50`** *(12,04 / 10,00)* | `+0,45` / `-0,48` / `+0,13` / `+0,08` / **`+1,83`*** / `+0,05` | `-3,79` / `+2,50` | `3,90` | `26,0 %` |
| **Pistole · Zielen** | `17,5` / `18,3` / `22,6` | `14,0` / `10,7` | **`9,48` / `8,50`** *(10,00 / 10,00)* | **`+0,45` / `-0,69` / `+0,13` / `+0,08` / `+1,03` / `+0,05`** | `0,00` / `+3,80` | `—` | `34,2 %` |
| **Sturmgewehr · Hüfte / Kriechen / Far** | `17,5` / `18,3` / `22,6` | `14,0` / `10,7` | **`8,50` / `8,50`** *(10,00 / 10,00)* | **`+0,45` / `-0,67` / `+0,13` / `+0,08` / `+0,05` / `+0,05`** | *(Hüfte/Far)* | — | `18,6–29,6 %` |
| **Pistole · Hüfte / Kriechen / Far** | `17,5` / `18,3` / `22,7` | `14,0` / `10,7` | **`8,50` / `8,50`** *(10,00 / 10,00)* | **`+0,45` / `-0,61` / `+0,13` / `+0,08` / `+0,05` / `+0,05`** | *(Hüfte/Far)* | — | `35,3–50,1 %` |

### 13.3 Ehrliche physikalische Grenze am linken Ellbogen (`*`)

Mit dem auf A01-Rüstungsdicke angehobenen Rumpf (`Pelvis = 17,5 cm`, `spine_04 ≈ 20,5 cm`, `spine_05 ≈ 22,9 cm`, damit die `21 cm` tiefe Brustplatte nicht einsinkt) und der festen `SK_Spare`-Unterarmlänge (`21,50 cm`) gilt geometrisch zwingend `Z_Ellbogen >= Z_Hand - 21,50 cm`:
- **Sturmgewehr, Pistole, Kriechen, Hüfte, Far** sowie der **rechte Ellbogen bei Patience** erreichen `8,50–9,48 cm` (`~0,05–1,0 cm` an der A01-Ellbogenkappe).
- Bei **Schrotflinte** (tiefer Schaft `Stock.Z = -4,25 cm` bei hohem Vordergriff `Foregrip.Z = -2,02 cm` → linke Hand liegt `+6,4 cm` höher als beim Sturmgewehr) bleibt am linken Ellbogen rechnerisch **`11,27 cm`** (`~+2,8 cm` Luft, vorher `+3,87 cm`), am rechten `9,46 cm` (`~+1,0 cm`, vorher `+2,21 cm`).
- Bei **Patience** (weit vorn liegender Vordergriff `+36,97 cm`) bleibt am linken Ellbogen rechnerisch **`10,28 cm`** (`~+1,8 cm` Luft, halbiert gegenüber `+3,60 cm` vorher), der rechte liegt plan bei `8,50 cm`.
- Weiteres Absenken wäre nur möglich, indem entweder die Brustplatte wieder > `1 cm` in den Boden sinkt oder Schaft-/Visierabstand die `4,0 cm`-Grenze verletzen — beides wurde bewusst nicht aufgeweicht.

### 13.4 Prüfstand & Referenz-JSON (Runde 7)

- **Referenz-JSON:** `_bmad-output/technik/zielhaltung-referenz.json` (30 Posen, erzeugt mit `python3 game/tools/export_aim_pose.py --check`, enthält jetzt auch die 5 `prone_*_height_cm`-Felder in `body_metrics` / `default_body_metrics`).
- **Tests:** **173** eindeutige Automation-Tests im Modul (**10** in `OutpostCharacterAnimTests.cpp`, inkl. neuem Prüffall in `ProneGroundContactElbowsFeetCrawlAndFar` für leichtere/schwerere Rüstungsdicken in `FOutpostCharacterBodyMetrics` und getrennte LUT-Einträge).
- **Nachprüfung ohne lokale UE 5.9:** `export_aim_pose.py --check` (420 Zielwinkel + 12 Prone-Hüft/Kriech/Far-Fälle + 18 Althaltungen + 21 Übergänge + Pitch-Stetigkeit), bitgenauer Regressionsvergleich Stehen/Hocken gegen `f6a4f5f` (`0` Abweichungen), C++-Float32-Parität via `g++ -std=c++20 -O2` (`max 0,003 cm` Ort / `0,002 cm` Auge), statische C++-Prüfskripte und `gitleaks` bestanden. Die exakten Millimeterwerte an den realen A01-Flächen im Liegen bestätigt die abschließende Blender-Nachstellung im Thread „Jam: 3D · Sturmgewehr“ sowie der echte UE-5.9-Bau (dort auch Prüfung von 1P-Augenhöhe und Liege-Kollisionskapsel als Spieltest-Punkt).
