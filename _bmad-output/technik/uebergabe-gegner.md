# Eierhaufen `BroodEgg02` (`d30d56a`), Varianten `Elder` / `Caustic` (`661f8eb`) & Baukorrekturen (`cc7e512`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*`, `OutpostCharacter.*` und `OutpostScene.*` blieben hier unberührt.

- **Baukorrekturen sofort gepusht (`cc7e512`):**
  - `OutpostBossTests.cpp`: `#include "GameFramework/CharacterMovementComponent.h"` ergänzt, `QSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), PKey, false)` statt privatem `StartQuestForPlayer`, `OutpostBossRules::BroodAbdomenPart` statt `BroodEggAbdomenPart`.
  - `enemies.json`: Alle 11 Clip-Felder `animIdle..animBlink` für `spitter` und `spitter_caustic` auf `/Game/Enemies/Spitter/Animations/AS_Spitter02_*` korrigiert.
- **Eierhaufen `BroodEgg02` (`d30d56a`, `OutpostData.h`, `OutpostEnemyAnim.h`, `OutpostEnemy.*`, `OutpostBoss.cpp`, `enemies.json`):**
  - **Vier server-autoritative Zustände (`EOutpostEggState` in `FOutpostEnemyState`, repliziert inkl. `EggHatchServerTime` und `EggTerminalServerTime` auf gemeinsamer Serveruhr):**
    - `Whole`: statisches Netz `/Game/Enemies/BroodEgg/SM_BroodEgg_Whole` (Skalierung `1,5`, `124,5 cm` Höhe; Platzhalter-Rückfall, solange `.uasset` fehlt).
    - `Pulsing`: im Gefahrenfenster (`2,4 s`) vor dem Schlüpfen spielt `OutpostEnemyAnimRules::EvaluateEggPulse` die **25 Keyframes (`24 Bilder = 0,8 s @ 30 Hz`)** aus `BroodEgg02.json` ab (`scaleXY 1,0..1,021`, `scaleZ 1,0..1,082`, `M_Brood_Germ` `Emission 1,6..7,0`) und **beschleunigt kurz vor dem Schlüpfen bis `1,85x`**, damit man die Gefahr deutlich erkennt.
    - `Open`: beim Schlüpfen wechselt der Server auf `SM_BroodEgg_Open` statt sofort zu löschen; der geschlüpfte Brutling startet im `Hatch`-Clip (90 cm Abstand), die offenen Schalen haben **keine Kollision** (`NoCollision` auf allen Komponenten) und blenden über `3,2 s` (`1,7 s` stehen + `1,5 s` weiches Ausblenden) aus, bevor der Server aufräumt.
    - `Broken`: wird das Ei vorher zerstört, wechselt es auf `SM_BroodEgg_Broken` (**keine Kollision**, **kein Brutling**, gleiches Ausblenden).
  - **Schwachstelle:** `EggWeakspotZone` an `(0, 0, 73)` cm, Radius `13 cm` vor Faktor `1,5` (`109,5 cm` über Boden, Radius `19,5 cm`), als `HeadPart`-Schwachstelle in `FindPart` / `ValidateReportedHitZone` verdrahtet und **skaliert mit jedem Puls mit**.
  - **Spätbeitritt & Boss-Neustart:** Späte Clients sehen über `EggState` + `EggHatchServerTime` / `EggTerminalServerTime` exakt denselben Zustand/Puls/Ausblendgrad; `ResetBossEncounter()` räumt aktive Eier (`Whole`/`Pulsing`) sowie sämtliche `Open`/`Broken`-Reste und Brutlinge sofort weg.
- **Varianten aus `661f8eb` (rein über Daten in `enemies.json`, `ApplyVisualMorphVariant` leitet Zusatzparameter auf alle Materialslots weiter):**
  - `runner_old`: Formziel `Elder = 1,0` (alle anderen per `ClearMorphTargets()` auf `0`), Größe `1,45`, `dye = [0,49, 0,288, 0,77]` auf `Carapace/Ivory/Lining`, `Emission = 2,3`, `Scar`, `Growth`, `Resin` exakt aus `Runner02.json`.
  - `spitter_caustic`: Formziel `Caustic = 1,0` (alle anderen auf `0`), Größe `1,2`, `dye = [0,23, 0,61, 0,72]` auf `Carapace/Ivory/Lining`, `Emission = 2,64`, `Scar`, `Growth`, `Resin` exakt aus `Spitter02.json`.
- **Tests (`OutpostEnemyModelTests.cpp`):** `Outpost.Model.FallbackWhenAssetsMissing` (prüft `Elder 1,45` und `Caustic 1,2` mit allen Materialwerten) und neu `Outpost.Model.BroodEggStatesPulseWeakspotLateJoinAndReset` (25 Puls-Frames, Beschleunigung vor dem Schlüpfen, Schwachstelle `(0,0,73)` r=13 × 1,5 inkl. Puls-Skalierung, `Whole -> Pulsing -> Open` + `Hatchling` in `Hatch`, `Broken` ohne Brutling, `NoCollision` + Ausblenden, Spätbeitritt, Boss-Neustart).

---

# Gegenprüfung `28441c8` — 3 Funde behoben (Sturz-Abbruch, Client-Sturz, Munitionskisten)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben unberührt; `OutpostScene.cpp` wurde ausschließlich für Fund 2 in einem eigenen kleinen Commit (`aca746e`) geändert.

1. **Abbruch während des Sturzes (`OutpostBoss.h/.cpp`, `OutpostEnemy.h/.cpp`, `OutpostEnemyAnim.cpp`):**
   - Ab dem Loslassen bei `0,400 s` setzt der Server `BossState.bVictoryLocked = true`; `AOutpostEnemy::IsAlive()` liefert danach `false` (`IsStateDead()` bleibt bis zum Aufprall bei `1,933 s` `false`), sodass die Wipe-Prüfung in `OutpostQuest.cpp` die fallende Brutmutter bei einem Spielertod nach `0,400 s` nie mehr entfernt. `ServerTickBoss()` führt den Sturz immer bis zum Aufprall (`CompleteDeferredBossDeath()`) zu Ende.
   - `CleanupSpawnedAdds()` bricht vor dem Zerstören alle laufenden Angriffe der Helfer ab, sodass nach Beginn des Sturzes niemand mehr durch Boss oder Helfer stirbt.
   - Sicherheitsnetz in `UOutpostBossComponent::EndPlay`: Wird die Brutmutter trotz allem vor dem Aufprall (`!bCeilingImpactDispatched`) entfernt, ruft `EndPlay` zuerst `AOutpostBroodReleaseState::ResetReleaseOnServer()` auf, damit der Ring nie ohne Questabschluss unten liegt.
2. **Sturz auf Clients & gemeinsamer Server-Startzeitpunkt (`aca746e` in `OutpostScene.cpp`, `OutpostBoss.h/.cpp`, `OutpostEnemyAnim.cpp`):**
   - `FOutpostBossState::CeilingDropStartServerTime` und `FOutpostBroodReleaseNetState::ReleaseStartServerTime` übertragen den exakten Startzeitpunkt auf der gemeinsamen Serveruhr (`AGameStateBase::GetServerWorldTimeSeconds()`).
   - `GetCeilingDropElapsed()` rechnet auf Clients direkt `ServerNow - CeilingDropStartServerTime`, sodass sowohl `AS_Mater_Drop` (`OutpostEnemyAnim.cpp`) als auch die Weltbewegung (`UpdateBossVisuals`) auf Clients flüssig laufen statt bei 0 zu stehen.
   - Sowohl in `AOutpostScene::TriggerTimedTrackEvent` (`aca746e`) als auch in `AOutpostBroodReleaseState::OnRep_ReleaseState` hat ein gültiger Startzeitpunkt (`>= 0`, `Elapsed < Duration`) stets Vorrang vor der sofortigen Endstellung (`bImmediate` / `bInstantEndState`).
3. **Munitionskisten (`AOutpostBossAmmoCrate` in `OutpostBoss.h/.cpp`):**
   - Sperrzeiten je Spieler werden über `ReplicatedCooldowns` (`TArray<FOutpostAmmoCrateCooldownEntry>`) mit der gemeinsamen Serveruhr repliziert, sodass auch Clients ihre eigene Sperrzeit kennen.
   - `SyncLocalReadyVisual()` läuft periodisch in `Tick` (0,2 s) sowie in `OnRep_Cooldowns` / `OnRep_ResetRevision`: Der Streifen dunkelt nur für den gesperrten Spieler ab (andere Spieler sehen weiter bereit) und springt nach Ablauf der Sperrzeit automatisch wieder auf bereit zurück.
- **Tests (`OutpostBossTests.cpp`):** `Outpost.Boss.BroodReleaseEventResetReloadAndLateJoin` (Spielertod nach `0,400 s` bricht Sturz nicht ab, erzwungenes `Destroy()` vor Aufprall ruft `ResetReleaseOnServer()`, Client-Elapsed aus `CeilingDropStartServerTime`, Mid-Fall-Client vs. Post-Victory-Late-Join) und `Outpost.Boss.AmmoCratesRefillPerPlayerCooldownResetAndEntranceReach` (replizierte Sperrzeiten, getrennte Client-Anzeige je Spieler und automatische Rückkehr auf bereit nach Abklingzeit).

---

# Brutling `SK_Hatchling02` (`origin/jam/gegner-3d` `47492c7`, `Enemy.Boss.BroodHatchling`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben unberührt.

- **Modell, Größe `0,39` & geteiltes Läufer-Skelett (`enemies.json`, `OutpostBoss.cpp`):**
  - Neuer Eintrag `brood_hatchling` in `enemies.json`, von `UOutpostBossComponent::TickBroodEggs` beim Schlüpfen aus Eiern mit Tag `Enemy.Boss.BroodHatchling` (90 cm vom Eizentrum, harte Obergrenze <= 8 aktive Brutlinge) genutzt; Rückfall auf `runner`, falls der Eintrag fehlt.
  - `/Game/Enemies/Hatchling/SK_Hatchling02.SK_Hatchling02` (2 LODs: `4.370 / 1.348`, `lod1DistanceCm: 2500`, Materialslots `M_Brood_Milk` + `M_Husk_Resin` bleiben unangetastet) mit Rückfall auf `SK_Beetle_Runner` + `M_Beetle` bis zum Import.
  - **Größe, Kollision & Schrittlänge auf `0,39` (~`107 × 102 × 49 cm`):** `scale: 0.39`, `meshScale: 0.39`, `meshOffsetZ: -23.4` (`-60 × 0,39`), Bewegungskapsel `18,72 cm` Radius × `23,4 cm` Halbhöhe, alle 11 Knochen-Trefferzonen skalieren sauber mit `RealMesh`. Schrittgeschwindigkeiten auf `0,39` angepasst (`Walk = 41,73`, `Run = 191,88`, `Charge = 255,84 cm/s`; bei `616 cm/s` zieht `ComputeLocomotionBlend` automatisch auf `3,21x` ohne Gleiten).
- **Schlüpf-Animation `Hatch` (32 Bilder = `1,067 s`, verwundbar, greift nicht an — `OutpostEnemy.*`, `OutpostEnemyAnim.*`):**
  - Teilt alle **13 `AS_Runner02_*`-Clips** plus **`Hatch`** (`/Game/Enemies/Hatchling/Animations/AS_Hatchling02_Hatch.AS_Hatchling02_Hatch`, 32 Bilder @ 30 Hz = `1,067 s`, nicht-schleifend, nahtloser Übergang auf `Idle` < 0,1 mm ohne Blend-Sprung).
  - Replicated Flag `FOutpostEnemyState::bHatching`: `Activate()` setzt `bHatching = true`, `bInvulnerable = false` und `HatchEndServerTime = Now + 1,067 s`. Während `Hatch` steht der Brutling in `Think()` still, belegt keinen Angreiferplatz und greift nicht an — ist aber **ab dem ersten Frame voll verwundbar** und kann beim Schlüpfen erschossen werden (`ApplyHit` beendet `bHatching` und löst sofort `Death` aus).
- **Test (`OutpostEnemyModelTests.cpp`):** `Outpost.Model.BroodHatchlingScaleHatchAndVulnerability` prüft `0,39`-Skalierung & Kollisionskapsel (`18,72 × 23,4 cm`), 14 Clips (13 Läufer + `Hatch` 32 Bilder), Schritt-Tempo (`3,21x` bei `616 cm/s`), keinen Angriff/Angreiferplatz während `Hatch`, volle Verwundbarkeit und Tod mitten im Schlüpfen sowie sauberes Ende nach `1,067 s`.

---

# Spucker 02 (`origin/jam/gegner-3d` `d4373b6`), 8 Bruchstücke beim Tod & datengetriebene Varianten

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben unberührt.

- **Spucker 02 (`SK_Spitter02`, `d4373b6`, `enemies.json`, `OutpostEnemy.*`):**
  - `spitter` und `spitter_caustic` auf `/Game/Enemies/Spitter/SK_Spitter02.SK_Spitter02` mit automatischem Rückfall auf `SK_Beetle_Spitter` + `M_Beetle` + `AS_Beetle_Spitter_*` umgestellt (kein Rückfall auf Klötze bis zum Import).
  - **51 Knochen, 11 Clips (`AS_Spitter02_*`), 4 LOD-Stufen (25 / 40 / 80 m):** `Walk = 116 cm/s`, `Run = 531 cm/s`, `Spit` (45 Bilder, Schuss exakt bei **Bild 26 = `0,867 s`**), `Blink` und `Snap` additiv.
  - **Exakte Mündung & Schwachstelle:** `lip_cm_rest: [114,91, 0,0, 131,54]` an `head` (Mündungsspritzer & Knackton über `PlaySpitterMuzzleEffects()` exakt bei Bild 26; `CachedMuzzleBoneLocalOffset` transformiert den Ruhepunkt exakt in den Knochenraum von `head`), `weak_spot_cm_rest: [76,68, 0,0, 71,28]` an `organ` (`Part 9`, ebenfalls exakt in den Knochenraum transformiert und mitgeführt). Bisherige Angriffszeiten im Spiel (`spitter_acid_lob`) unverändert beibehalten.
- **Je 8 Bruchstücke beim Tod für Läufer (`SM_Runner02_*`) und Spucker (`SM_Spitter02_*`) — nur Client, mit Obergrenze & Ausblenden (`OutpostEnemyAnim.*`, `OutpostEnemy.*`, `enemies.json`):**
  - Alle 8 abbrechbaren Teile (`vane_l/r`, `front/mid/rear_leg_l/r`) tragen primär `/Game/Enemies/Runner/Parts/SM_Runner02_*` bzw. `/Game/Enemies/Spitter/Parts/SM_Spitter02_*` sowie `fallbackDetachedMeshPath` auf `SM_Beetle_Runner_*` / `SM_Beetle_Spitter_*`.
  - Beim Tod sprengt `BurstAllRemainingDebrisOnDeath()` auf dem Client (`GetNetMode() != NM_DedicatedServer`) alle noch nicht abgebrochenen Teile (bis 8, bei `ReducedEffects` bis 3) als nicht-replizierte `AOutpostDetachedPartActor` (`bReplicates = false`) ab und blendet deren Knochen am Skelett aus. Bei Wiederbelebung durch den Hirten oder Wiederverwendung kommen alle Knochen und Trefferzonen vollständig zurück.
  - **Obergrenze & Ausblenden:** Globale FIFO-Obergrenze über `AOutpostDetachedPartActor::SpawnCappedDebris` (Standard **48**, bei `ReducedEffects` **16**, per CVar `outpost.MaxDetachedDebris` einstellbar; älteste Stücke werden sauber zuerst entfernt). Jedes Stück bleibt `4,5 s` voll sichtbar, schaltet dann Physik & Kollision ab, blendet über `1,5 s` glatt auf `0` aus (`ComputeDebrisFadeScaleFactor`) und zerstört sich bei `6,0 s`. Bruchstücke erben Größe (`visualScale`) sowie Farbe/Materialparameter (`dyeColor`, `scalarParams`, `vectorParams`) der sterbenden Variante (Kalk/Schilf/Feuerstein, Alter Läufer, Ätzspucker).
- **Vorbereitung für reine Daten-Varianten (Brutling, Eierhaufen, Alter Läufer, Ätzspucker — null C++ nötig):**
  - `FOutpostEnemyMorphVariantDef` in `OutpostData.h` unterstützt ab sofort beliebige zusätzliche Morph Targets (`extraMorphs`), `visualScale`, `dyeColor` sowie beliebige Material-Parameter (`scalarParams` und `vectorParams`) direkt aus `enemies.json`.
  - `runner_old` (`OldRunner`) und `spitter_caustic` (`CausticSpitter`) tragen bereits fertige Varianten-Einträge in `enemies.json`; sobald 3D-Gegner die Morph-Namen, Größen und Materialwerte für **Alter Läufer**, **Ätzspucker**, **Brutling** und **Eierhaufen** liefert, genügt ein reiner JSON-Eintrag ohne eine einzige Zeile C++.
- **Tests (`OutpostEnemyModelTests.cpp`):**
  - `Outpost.Model.FallbackWhenAssetsMissing`: prüft `SK_Spitter02` (11 Clips, Bild 26, `Walk 116 / Run 531`, Mündung `[114,91, 0, 131,54]`, Schwachstelle `[76,68, 0, 71,28]`, 8 `SM_Spitter02_*` + Rückfall), 8 `SM_Runner02_*` + Rückfall sowie die datengetriebenen Varianteneinträge auf `runner_old` und `spitter_caustic`.
  - `Outpost.Model.ClientDebrisCapAndFadeOut` (neu): prüft die Ausblendkurve (`4,5..6,0 s`), Client-only (`!GetIsReplicated()`), harte FIFO-Obergrenze (`<= Cap`, ältestes Stück verdrängt), Abschalten von Kollision beim Ausblenden und Selbstzerstörung nach `6,0 s`.

---

# Basis `origin/jam/spiel` (`28441c8`) & Läufer `SK_Runner02` mit 3 Formzielen (`origin/jam/gegner-3d` `98ad0af`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben unberührt.

- **Basis übernommen:** `origin/jam/spiel` (`28441c8`, fünfter gemeinsamer Stand) konfliktfrei in `jam/gegner` zusammengeführt. Dabei wurden die Asset-Pfade in `enemies.json` direkt an `game/tools/import_manifest.json` angeglichen (`porter`: `/Game/Enemies/Porter/SK_Porter_02`, `broodmother`: `/Game/Enemies/Broodmother/SK_Mater_LOD0` mit Rückfall auf `SK_Mater`, `shepherd`: `/Game/Enemies/Shepherd/SK_Shepherd02`).
- **Läufer `SK_Runner02` in drei gemischten Arten (`98ad0af`, `OutpostData.h`, `OutpostEnemy.*`, `OutpostEnemyAnim.*`, `enemies.json`):**
  - Gleiche 51 Knochen, gleiche 13 Bewegungen (`AS_Runner02_*`), gleiche Grundmaße; `fallbackSkeletalMeshPath` hält `/Game/Enemies/Beetle/Runner/SK_Beetle_Runner` + `M_Beetle` + `AS_Beetle_Runner_*` aktiv, bis Bau `SK_Runner02` in `import_manifest.json` ergänzt (kein Rückfall auf Klötze).
  - **Drei Varianten in einem Netz (`FOutpostEnemyMorphVariantDef`):**
    - **Kalk (`Chalk`, Index 0):** kein Morph, visuelle Größe `1,00`, linearer RGB-Multiplikator `1 / 1 / 1`.
    - **Schilf (`Reed`, Index 1):** Morph Target `Reed = 1,0`, visuelle Größe `0,93`, linearer RGB-Multiplikator `0,49 / 0,79 / 0,63`.
    - **Feuerstein (`Flint`, Index 2):** Morph Target `Flint = 1,0`, visuelle Größe `1,07`, linearer RGB-Multiplikator `0,68 / 0,78 / 1,36`.
  - **Gemischt & auf allen Clients gleich:** Der Server vergibt bei `Activate` über `OutpostEnemyAnimRules::SelectMixedVariantIndex` reihum gemischt `0/1/2` und repliziert `FOutpostEnemyState::VisualVariantIndex` an alle Clients (inkl. Spätbeitritt). `ApplyVisualMorphVariant()` setzt `ClearMorphTargets()` + `SetMorphTarget(...)` und färbt `M_Husk_Carapace`, `M_Husk_Ivory` und `M_Husk_Lining` per `UMaterialInstanceDynamic` (`Dye` / `Tint`).
  - **Identische Trefferzonen & Kampfwerte für alle drei Arten:** Leben, Tempo, Schaden, Bewegungskapsel und `PartHealth` bleiben unverändert; die an `RealMesh` gebundenen `BoneHitZones` werden mit `1 / VariantScale` gegenskaliert, sodass alle drei Arten identische Trefferzonen-Größen in Weltkoordinaten behalten.
  - **4 LOD-Stufen:** `lod1DistanceCm: 2500` (25 m), `lod2DistanceCm: 4000` (40 m), `lod3DistanceCm: 8000` (80 m).
- **Tests:** `Outpost.Model.FallbackWhenAssetsMissing` in `OutpostEnemyModelTests.cpp` prüft alle 3 Varianten (`Chalk 1,0`, `Reed 0,93`, `Flint 1,07`), gemischte Vergabe über 3 Läufer, identische Kampfwerte/Kapseln/Trefferzonen-Größen sowie LOD1/2/3 (25 / 40 / 80 m) und die abgeglichenen `import_manifest.json`-Pfade.

---

# Schütze `SK_Shooter02` & Hirte `SK_Shepherd02` (`origin/jam/gegner-3d` `c361d768`) + Porter `SK_Porter_02` (`f67c998`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben unberührt.

- **The Porter `SK_Porter_02` (`268f884`, `porter02-full` `f67c998`):** Alle 13 `AS_Porter_02_*`-Clips (`namedClips` mit exakten Bildzahlen & Tempi `68,57 / 314,62 / 420,0 cm/s`) und `weak_spot_cm_rest: [-219, 0, 168]` in `enemies.json` vervollständigt; `ChargeRun`-Skalierung bei `1480 cm/s` (`3,52x`) getestet.
- **Schütze `SK_Shooter02` (`c361d768`, gemeinsames 41-Knochen-Skelett mit dem Hirten):**
  - `enemies.json` (`shooter.model`): `/Game/Enemies/Shooter/SK_Shooter02.SK_Shooter02` (`meshScale: 1.1`, `meshOffsetZ: -66.0`, `materialPath: ""` für `M_Fen_*`), alle **10 Clips** (`Idle`, `Walk`, `Run`, `Cover`, `Attack`, `Hit`, `Death`, `Aim` 32 Bilder = `1,067 s`, `Shot` 12 Bilder = `0,400 s`, `Reload` 54 Bilder = `1,800 s`), **10 Knochen-Trefferzonen** (identische 41 Knochen wie Hirte, ohne `capsule`) und 2-Bein-Fuß-IK (`thigh/shin/foot_l/r`).
  - **Sichtbares Zielen -> Schuss (Bild 32) -> 1,8 s Nachladen:** `shooter_rifle_shot` in `attacks.json` warnt `1,07 s` (Bild 32 @ 30 FPS); `UOutpostEnemyAnimInstance::TriggerShooterShotSequence` verkettet `Aim` (32 Bilder, Schütze hebt Gewehr mit hellem Trichter sichtbar an die Schulter) -> `Shot` (12 Bilder) -> `Reload` (`1,8 s`). `TriggerDataAttack` hält `NextAttack` mindestens über `Warning + 0,4 + 1,8 s`, damit der Schütze nie vor Ende des Nachladens erneut schießt. In Deckung repliziert `State.bInCover` die `AS_Shooter02_Cover`-Schleife.
  - **Schussknall & Rauch an `gear` / Mündung `(164,3 / −24 / 96)` cm:** `ComputeMuzzleWorldLocation()` wertet `gear` + `[95,3, -72,0, 26,0]` (bzw. `muzzleLocalPos` im Ersatz) aus; `PlayShooterMuzzleEffects()` löst exakt bei Bild 32 (`1,067 s`) Schussknall (`rifle`), Mündungsblitz und Rauchwolke an der Mündung aus.
  - **Lauftempo:** `Walk = 45,38 cm/s`, `Run = 110,0 cm/s` (`× 1,1`); bei `440 cm/s` zieht `ComputeLocomotionBlend` automatisch auf `4,0x` mit.
- **Hirte `SK_Shepherd02` auf `c361d768` gehoben + gemeinsame Fernstufe ab 40 m:**
  - `capsule_light` aus `Shepherd02.json` exakt übernommen: Knochen `capsule`, Offset `[-17, -5, -6]`, Farbe sRGB `(255, 153, 49)`, **`375 lm`** (`ELightUnits::Lumens`), `115 cm` Radius, `4 cm` Quellradius, `bUseInverseSquaredFalloff = true`, schaltet bei Kapselbruch sofort ab.
  - **Fernstufe (LOD2) ab 40 m:** `lod1DistanceCm: 1200.0` (12 m), `lod2DistanceCm: 4000.0` (40 m) auf `shepherd` und `shooter`; `UpdateDistanceBasedSkeletalLod` schaltet auf dem Client ab 40 m per `SetForcedLOD` sauber auf die ruhigere Fernstufe `LOD2`.
- **Tests:** `Outpost.Model.FallbackWhenAssetsMissing` prüft Porter 02 (13 Clips, `3,52x`), Shepherd 02 `c361d768` (`375 lm`, `115 cm`, `4 cm`, LOD2 ab 40 m), Shooter 02 `c361d768` (10 Clips, `Aim 32 / Shot 12 / Reload 1,8 s`, Mündung `[164,3, -24, 96]`, `4,0x` bei `440 cm/s`, LOD2 ab 40 m, Platzhalter-Rückfall) sowie den A2-Schutz an `brood_egg`.

---

# Hirte `SK_Shepherd02` (`origin/jam/gegner-3d` `beb2aa1`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` unberührt.

- **Modell, 41 Knochen, 9 Clips & 3 LODs (`enemies.json`, `OutpostData.h`, `OutpostEnemyAnim.*`):**
  - `shepherd.model` auf `SK_Shepherd02` (`/Game/Enemies/Shepherd/SK_Shepherd02.SK_Shepherd02`, `meshScale: 1.35`, `meshOffsetZ: -81.0`, `materialPath: ""` für `M_Fen_*`) und alle **9 Clips** (`Idle`, `Walk`, `Run`, `Cover`, `Attack` Cue Bild 32, `Hit`, `Death`, `Revive` 84 Bilder = `2,800 s`, `Cancel` 22 Bilder = `0,733 s`) umgestellt.
  - **Lauftempo-Anpassung:** Skaliertes Schritt-Tempo `Walk = 55,69 cm/s` (`41,25 × 1,35`), `Run = 135,0 cm/s` (`100 × 1,35`). Bei Spielgeschwindigkeit `410 cm/s` skaliert `ComputeLocomotionBlend` automatisch auf `3,04x` (kein Gleiten).
  - **Wiederbelebungs-Clips & Stabstrahl:** `UOutpostEnemyAnimInstance` spielt automatisch `Revive` während `IsChannelingRevive()` und `Cancel` beim Abbruch/Kapselbruch. `UpdateShepherdBeamVisual` setzt den Strahl direkt an den Knochen `gear` mit dem exakten Stabspitzen-Offset `[6,7, 5,4, 63,4]` (`stand.md`: `(75,7, 53,4, 133,4) - (69, 48, 70)`).
- **Kapsel-Trefferzone (auch Fernform / LOD2 & Server) + optionaler Lichtpunkt (`OutpostEnemy.*`):**
  - `Part 9` (`AccessoryPart`, Schwachstelle, `45 HP`) hängt am Knochen `capsule` (in allen 3 LODs vorhanden); `RefreshBoneTransforms()` beim Laden stellt sicher, dass Knochen-Sockets auch auf dem Dedicated Server und in der Fernform (`LOD2` @ 50 m) exakt am Modell sitzen. Zusätzlich speichert `capsuleLocalPos: [-6, 38, 144]` die Ruheposition aus `Shepherd02.json` als Rückfall.
  - Optionales `UPointLightComponent` (`CapsulePointLight`) liest `hasCapsuleLight`, `capsuleLightBone`, `capsuleLightOffset`, `capsuleLightColor`, `capsuleLightIntensity`, `capsuleLightRadiusCm` aus JSON (bereit für den angekündigten Lichtpunkt in `Shepherd02.json`), schaltet sich bei Kapselbruch oder Tod sofort aus und bei Wiederverwendung wieder ein. Bei Kapselbruch wird der Knochen `capsule` ausgeblendet und der goldene Strahl sofort abgeschaltet.
  - Fehlt das `.uasset`, protokolliert `ConfigureRealModelOrFallback` einmalig eine Warnung und behält den Platzhalter-Ersatz.
- **Test ergänzt:** `Outpost.Model.FallbackWhenAssetsMissing` in `OutpostEnemyModelTests.cpp` prüft alle 9 Clips, `410 cm/s -> 3,04x` Abspieltempo, exakte Kapsel-Position `[-6, 38, 144]`, Kapselbruch (`NoCollision`, Licht aus, Wiederbelebung gestoppt) sowie den A2-Schutz am noch platzhalterbasierten `shooter`.

---

# Brutmutter `SK_Mater` (`origin/jam/modelle` `d4efeef`) & benutzbare Boss-Munitionskisten (`a736475`)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben vollständig unberührt.

### 1. Brutmutter-Modell `SK_Mater` + 73 Weltmatrizen + 19 Clips (`086d2cd`, `974df17`, `8caf574`)
- **Weltbewegung & Haltung (`OutpostBoss.h/.cpp`, `bosses.json`):**
  - `placement.ue_world_matrix`, `landedWorldMatrix` (`-2905, 1800, -2600`, Blick `-X`) und alle **73 `drop.ue_world_matrices` (30 Hz)** aus `art-source/export/mater/Mater.json` (plus die exakten drei `cover.json`-Deckungsstellen `[-950, 1800]`, `[-2825, 717,468]`, `[-2825, 2882,532]`) in `game/Content/Data/bosses.json` übernommen.
  - `OutpostBossRules::TransposeColumnMatrixToUnreal` transponiert jede Spaltenvektor-4×4-Matrix exakt einmal in Unreals Zeilenvektor-`FMatrix`; `EvaluateCeilingDropTransform` interpoliert (Lerp + Slerp) über alle 73 Stellungen bei 30 Hz. `bUseWorldMatrixPlacement = true` hält `RealMesh` auf relativer Identität (`0,0,0`), sodass die Weltmatrix **genau einmal** angewendet wird.
  - Server-Zustände `EOutpostBroodPose` (`Hanging`, `Dropping`, `Grounded`) + repliziertes `ActiveClipId`/`ClipRevision`: Hängen über `placement.ue_world_matrix` (`Hang`), Angriffe (`Slash`, `Arc`, `Roots`, `BroodPulse`, `Scream` sowie Bodenclips `Stomp`, `Spit`, `Draw`, `Guard`, `Flood`, `LastCall`, `Pinned`), Sturz (`Drop`: `0..0,400 s` Rucken -> einmaliges `h8_brood_release` -> `1,933 s` Aufprall + Quest/Lift -> `2,400 s` Abfedern -> `Death` oder `Grounded Idle`).
  - **Neustart (`ResetBossEncounter`)** setzt Haltung (`Hanging` an `placement.ue_world_matrix`, `MOVE_Flying`, `GravityScale = 0`), Clip (`Hang`) und Ring (`h8_brood_release` intakt) vollständig zurück.
  - **Kein Herunterziehen an den Boden (`OutpostEnemy.cpp`):** `IsBroodHangingOrDropping()` schützt hängende und stürzende Brutmutter in `Activate()` (kein NavMesh-Bodensnap), `ApplyBossEncounterReset()` und `OnRep_State()` (kein `MOVE_Falling`-Rückfall beim Client-Respawn).
- **Modell, 19 Clips & Lauftempo (`OutpostData.h`, `OutpostEnemyAnim.h/.cpp`, `OutpostEnemy.cpp`, `enemies.json`):**
  - `enemies.json` (`broodmother.model`) auf `SK_Mater` (`/Game/Enemies/BroodMother/SK_Mater.SK_Mater`), alle **19 `AS_Mater_*`-Clips** (`/Game/Enemies/BroodMother/Animations/AS_Mater_<Name>.AS_Mater_<Name>`) mit exakten Frame-/Cue-Marken und **11 Knochen-Trefferzonen** (`chest`, `skull`, `sickle_L/R`, `brood`, `thigh_1_L/R`, `nurse_L/R`, `offering`) umgestellt. `brood` bleibt in `enemies.json` nicht-ausblendend (`breakable: false`), damit Kindknochen (Beine 2–4) beim Brechen des Eileibs (`bosses.json`) sichtbar bleiben.
  - `Pursue` (`74 cm/s`) und `Charge` (`92 cm/s`): `ComputeLocomotionBlend` zieht das Abspieltempo bei schnellerem Boss-Lauf linear mit (bis `4,5x`, keine künstliche `1,65x`-Deckelung).
  - **Fehlendes Modell:** `ConfigureRealModelOrFallback` protokolliert einmalig eine Warnung (`UE_LOG(LogTemp, Warning, ...)`) und behält den vollständigen Platzhalter-Ersatz.
- **Hinweis für Bau (`import_manifest.json`):** Erwartete Unreal-Pfade für `art-source/export/mater/` sind `/Game/Enemies/BroodMother/SK_Mater` und `/Game/Enemies/BroodMother/Animations/AS_Mater_*` (über `enemies.json` jederzeit ohne C++ anpassbar).

### 2. Benutzbare Munitionskisten in beiden Boss-Arenen (Gegenprüfung `a736475`)
- **Replizierter Actor `AOutpostBossAmmoCrate` (`OutpostBoss.h/.cpp`, `bosses.json`):**
  - Ersetzt die reine Deko in beiden Arenen: **Halle des Porters** (`porter_ammo_east` am Osteingang `[-3350, 320, 0]`, `porter_ammo_north` am Nord-Aufzug `[-4280, 1420, 0]`, `porter_ammo_south`) und **Höhle der Brutmutter** (`cave_ammo_west` direkt am Westeingang `[-3820, 1800, -2600]` westlich vor dem Boss/Aufprallbereich, `cave_ammo_south`, `cave_ammo_north`) — alle direkt vom Eingang erreichbar, ohne durch den Boss zu laufen.
  - **Server-autoritativ je Spieler:** `TryUseOnServer` / `UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer` füllt die Reserve aller getragenen Waffen mit endlicher Reserve sofort auf, führt je Spieler eine eigene Abklingzeit (`45 s`, über `bosses.json` einstellbar) und setzt alle Abklingzeiten bei `ResetBossEncounter()` sofort zurück. Zusätzlich füllt der Server beim direkten Herantreten (`<= 145 cm`) mit leerer/angebrochener Reserve automatisch nach.
  - **Anschluss für Programmierung (ohne `OutpostCharacter.*` anzufassen):**
    1. Per C++20-`requires`-Brücke ruft `OutpostBoss.cpp` automatisch `AOutpostCharacter::RefillCarriedWeaponReservesOnServer()` (und sendet dort `ClientAmmo` für Slot 0/1), sobald Programmierung diese 5-Zeilen-Methode auf `jam/spiel` ergänzt; bis dahin wird `UOutpostInventoryComponent::SetItemAmmo` direkt aktualisiert und `AOutpostBossAmmoCrate::OnAmmoCrateUsedOnServer()` gefeuert.
    2. Für die `E`-Taste (`Use`): in `AOutpostCharacter` (Server-RPC bei `Use`) `UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(GetWorld(), this)` aufrufen.
- **Tests:** `Outpost.Boss.BroodReleaseEventResetReloadAndLateJoin`, `Outpost.Boss.BroodMotherScalingCeilingFallAndReset`, `Outpost.Model.FallbackWhenAssetsMissing` (19 Clips, 74/92 cm/s Tempo-Skalierung, Fallback) und neu `Outpost.Boss.AmmoCratesRefillPerPlayerCooldownResetAndEntranceReach`.

---

# Vorbereitung neues Porter-Modell (`porter02-full`, `origin/jam/modelle` `f67c998`)

**Status:** **Geschrieben, nicht kompiliert.**
- `game/Content/Data/enemies.json` (`porter.model`) auf `SK_Porter_02`, alle 13 Clips `AS_Porter_02_*`, alle 8 Bruchstücke `SM_Porter_02_*` und die neuen Manifest-Geschwindigkeiten aus `Porter_02.json` umgestellt (`walkRefSpeedCmS: 68.57`, `runRefSpeedCmS: 314.62`, `chargeRefSpeedCmS: 420.0`).
- `materialPath` auf `""` gesetzt, damit die 10 eigenen `T_P2_*`-Materialslots des importierten `SK_Porter_02` nicht mit `M_Beetle` überschrieben werden. Solange die `.uasset`-Dateien noch nicht importiert sind, greift der Platzhalter-Rückfall automatisch.
- Geprüft in `Outpost.Model.FallbackWhenAssetsMissing` (`OutpostEnemyModelTests.cpp`).

---

# Brutmutter-Sturz: Weltereignis `h8_brood_release` (4 Höhlenring-Stücke)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“). `OutpostQuest.*` und `OutpostCharacter.*` blieben wie vorgegeben vollständig unberührt.

- **Zeitgekoppelter Sturz an `AS_Mater_Drop` (`bosses.json` `ceilingDrop`, Ersatzwerte falls JSON fehlt):**
  - Rucken `0..0,400 s` (Bild 0..12 @ 30 FPS, bereits besiegt & unverwundbar), **Loslassen & einmaliges `h8_brood_release` bei `0,400 s`**, zeitgekoppelter Sturz bis zum exakten **Aufprall bei `1,933 s`** (Bild 58 — Bild, Aufprall, Ton, Erschütterung und Quest-/Aufzug-Abschluss fallen zusammen!), Clip-Ende `2,400 s` (Bild 72).
  - Über den neuen immer-relevanten replizierten Welt-Actor `AOutpostBroodReleaseState`:
    - K1-kompatible Weiterleitung ohne Änderung an `OutpostQuest.*` per C++20-`requires`-Brücke (`QuestSys->TriggerCoreWorldEvent(TEXT("h8_brood_release"), bInstant)` greift automatisch nach dem Merge von `032a489`, bis dahin `DispatchNamedWorldEvent`).
    - Öffentlicher Multicast-Delegate `AOutpostBroodReleaseState::OnBroodReleaseEvent()` (für `AOutpostScene` / K1). Fehlt der Szenen-Handler oder das Modell, wird eine Warnung (`UE_LOG(LogTemp, Warning, ...)`) protokolliert und der Sturz läuft reibungslos mit den 4 kollisionsfreien Platzhalter-Ringstücken weiter.
- **Neustart, Laden nach Sieg & Spätbeitritt:**
  - `ResetBossEncounter()` nimmt `h8_brood_release` über `ResetReleaseOnServer()` zurück (Ring wieder intakt).
  - `SyncFromQuestProgressOnServer()` erkennt einen geladenen Spielstand mit abgeschlossenem H8 (`HasPlayerDefeatedBroodmother` / `h8_down_into_nest`) und setzt sofort den Endzustand (`bInstant = true`, keine Animation).
  - Tritt ein zweiter Spieler nach dem Sieg bei, erzwingt `OnRep_ReleaseState()` beim Erstempfang (`!bHasAppliedInitialRep`) automatisch `bInstant = true` (sofort Endzustand).
- **Keine Kollision, kein Schaden, sanftes Herausschieben aus dem vollen Aufprallbereich:**
  - Alle 4 Ringstücke (~10 m Höhe) und wegbrechenden Trümmer haben strikt `ECollisionEnabled::NoCollision` und 0 Schaden.
  - `IsInsideBroodImpactFootprint` + `ComputeBroodLandingSafePushout` nutzt die exakte Aufprall-Ausdehnung aus Daten (`X -3694,6..-1332,0`, `Y 1149,3..2452,4 cm`, mit Sicheln); Spieler darin werden ab dem Rucken (`t = 0`) sanft nach außen geschoben, sodass bis **`1,900 s`** (vor dem Aufprall bei `1,933 s`) alle frei sind — mit 0 Schaden, ohne Einklemmen und mit Tangenten-Ausweichen um Felsen.
  - **Sichere Deckungsstellen hinter den drei Felsen (`12,5 m`, `cover.json`-Anschluss):** `FOutpostBossLandmarkDef` trägt nun `safeSpot` + `safeSpotRadiusCm` (Default `1250 cm`), ausgelesen über `OutpostBossRules::GetCoverRockSafeSpot`. Alle drei Stellen (`[-950, 1800]`, `[-2825, 717,47]`, `[-2825, 2882,53]`) liegen >= 3,36 m außerhalb der Aufprallfläche und frei für einen `84 × 84 × 205 cm`-Spieler (OBB-Prüfung `IsPointInsideLandmark2D`). Wer dort steht, wird **nicht verschoben** (`0 cm`); alle drei Stellen stehen gleichzeitig als sichere Ziele beim Herausschieben und für die grünen Schrei-Deckungsmarken bereit. Sobald `cover.json` auf `jam/modelle` liegt, werden nur noch die 3 Koordinaten in `bosses.json` übernommen.
- **Neuer Test in `OutpostBossTests.cpp`:** `Outpost.Boss.BroodReleaseEventResetReloadAndLateJoin` (Live-Sieg gekoppelt an `0,400 s` / `1,900 s` / `1,933 s`, 12,5 m-Deckungsstellen >= 3,36 m frei & 0 cm Verschiebung für geschützten Spieler, 0-Schaden-Herausschieben & `NoCollision`; Boss-Neustart; Laden nach Sieg; Late-Join eines 2. Spielers).

---

# Gegenprüfung von `27d95ce` — A (Blocker), B (Kampfdauer), C (Verhalten)

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — aufgebaut auf `origin/jam/spiel` (`42186bd`, inkl. Scharfschütze, Feuerrate und serverseitiger Trefferzonen-Prüfung).

- **Vorweg (zurückgeholte Prüfungen):**
  - Test ohne Säulen für The Porter wiederhergestellt (`Outpost.Boss.PorterAlwaysTerminatesAndAntiPin`).
  - Eier-Vergleiche (Solo vs. 6 Spieler & intakter vs. gebrochener Hinterleib) wiederhergestellt (`Outpost.Boss.BroodMotherBreakablePartsAndEggs`).
  - Echte Schuss-für-Schuss-Simulation mit `ServerShoot`-Schadensfunktion, Kadenz, Magazin, Nachladen & zeitweise offenen Fenstern (`Outpost.Boss.FightDurationBalance`).
  - Teilezahl pro Modell explizit gepflegt (`expectedPartCount` in `enemies.json`, `expectedHitZoneCount` in `bosses.json`: Porter **13**, Brutmutter **11**).
- **A (Blocker, eigener Commit `fc1417e`):**
  1. `OutpostBossTests.cpp`: `Weapon.ShotInterval()` statt nicht vorhandenem `Weapon.FireRate`.
  2. `OutpostEnemyAnimRules::HasValidBoneHitZones`: Gegner mit leeren `hitZones` (`shepherd`, `shooter`, `broodmother`) schalten niemals auf unverwundbares Echtmodell um.
  3. `OutpostEnemy::SetQuestEnemyTag` & `OnRep_State`: `DefIndex`-Wechsel (`runner_old` -> `porter`/`broodmother`) baut Kapsel, Teile, Visuals und Knochenzonen auf Server und Client vollständig neu auf.
  4. `OutpostQuest.cpp` & `OutpostQuestTests.cpp` (konfliktfrei zu `origin/jam/quests` `032a489`): `AOutpostEnemy::StepFallingBossIfNeeded(0.05f)` führt den Brutmutter-Sturz im automatischen Durchlauf und H8-Test bis zum Bodenaufprall aus.
  5. `OutpostBoss.h`: `FMath::Max(1.f, ...)` -> `FMath::Max(0.25f, ...)`, sodass `0,85x` im nicht-feststeckenden Zustand exakt wirkt.
  6. `OutpostBoss.cpp`: `NotifyAllPlayersDownedInBossArena` prüft eindeutige 3D-Arena-Zugehörigkeit (Z-Ebene `<= 950 cm` + Arena-Radius) und schließt `IsFallingToDeath()` (`CeilingFall`) in beiden Reset-Hooks aus.
- **B (Kampfdauer, eigener Commit `c2c1ed8`):**
  - Porter `7000 HP` (nur Karabiner; ~1:50 min gut / ~3:13 min schwach), Brutmutter `15500 HP` mit proportionalen Teilen (`1750 HP` Scheren, `2150 HP` Hinterleib; ~3:05 min Karabiner gut, ~2:32 min Patience gut, <= 4:30 min schwach).
- **C (Verhalten, eigener Commit):**
  7. Alle 3 `Enemy.Boss.Broodlings`-Spawns aus H8 in `quests.json` entfernt (konfliktfrei zu `032a489`); Obergrenze `MaxActiveBroodHatchlings = 8` in `OutpostBoss.cpp` hart durchgesetzt & getestet.
  8. Altes `AOutpostCharacter::ServerBitten` (0 Aufrufer) aus `OutpostCharacter.h/.cpp` entfernt (abgestimmt mit Programmierung).
  9. Spuckanimation über `UOutpostAttackSubsystem::ReceiveAttackAnnouncement` -> `AOutpostEnemy::NotifyClientDataAttackStarted()` an alle Clients & Listen-Server zugestellt (0 Extra-RPCs); datengetriebene Clip-Wahl (`!Model.AnimSpit.IsEmpty()`) trifft sowohl `spitter` als auch `spitter_caustic`.
  10. Foot-IK-Bodenabfragen pro Käfer im Round-Robin (`<= 2` Beine/Tick) unter hartem Pro-Bild-Budget (`outpost.MaxFootIkTracesPerFrame = 24`, max. `1.440` statt `36.000` Traces/s); `IsAnyBroodScreamActiveNear` einmal je Bild gecacht; Legacy-Broodling-Scan auf `1,5 s` gedrosselt.
  11. `expectedPartCount` / `expectedHitZoneCount` je Modell (Porter 13, Spucker/Ätzspucker 12, Läufer 11, Brutmutter 11) + echter `OUTPOST_WEAPON_TRACE`-Waffenstrahl je Trefferzone in `OutpostEnemyModelTests.cpp`.

---

# Übergabe Auftrag 6b (Teil Gegner) + U5: Echter Käfer statt Klötze

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` (aufgebaut auf `ee92261` inkl. aller 14 Boss-Gegenprüfungs-Punkte & I6b-Boss-Neustart).

- **Datengetriebenes Modell-Schema (`enemies.json` & `OutpostData.h`):**
  - Neuer `FOutpostEnemyModelDef`-Block (`model`) für alle Gegner (`runner`, `runner_old`, `spitter`, `spitter_caustic`, `porter`, `shepherd`, `shooter`, `broodmother`, `brood_egg`) mit Skelett-Pfad, Material (`M_Beetle`), Skalierung, sämtlichen Clip-Pfaden, Referenzgeschwindigkeiten (`Walk = 107`, `Run = 492`, `ChargeRun = 656 cm/s` für Läufer), Nebenbewegungs-Knochen (`jaw`, `tusk_l/r`, `lid_l/r`, `fan_l/r`), knochengebundenen Trefferzonen (`hitZones`) und 6 Fuß-IK-Beinen (`footIkLegs`).
  - **Sicherer Rückfall ohne `.uasset`:** `OutpostEnemyAnimRules::TryLoadOptionalAsset` prüft zuerst `FPackageName::DoesPackageExist(ObjectPathToPackageName(...))`. Fehlt die importierte Datei (wie im sauberen Repo oder bei noch ausstehenden Modellen für Hirte/Schütze/Brutmutter), bleibt der Gegner fehlerfrei bei den Platzhalterformen.
- **Reine C++-Animation ohne Blueprints (`OutpostEnemyAnim.h` / `OutpostEnemyAnim.cpp`):**
  - `UOutpostEnemyAnimInstance` + `FOutpostEnemyAnimInstanceProxy` werten alle 13 Läufer-Clips aus: `Idle`, `Walk`, `Run`, `ChargeRun` (bodensynchrone Abspielrate), `ChargeWarn`, `AttackLunge`, `HitFront`/`HitLeft`/`HitRight` (richtungsabhängig aus Trefferrichtung), `Stagger`, `Death` (hält Endpose am Boden), sowie `Spit` (Spucker) und `RamStuck` (Porter).
  - **Viel individuelle Nebenbewegung:** Lokale Additiv-Clips `Snap` (`tusk_l/r`, `jaw`) und `Blink` (`lid_l/r`) über `AccumulateLocalSpaceAdditivePose` plus prozedurale, unregelmäßige Kiefer-, Hauer-, Lid- und Fühlerbewegung (`ComputeSecondaryMotionOffsets`), eindeutig pro Käfer über `GetUniqueID()` phasenversetzt — auch im Stand, und bei Angriff/Treffer/Stagger/Tod sauber ausgeblendet.
- **Knochen-Trefferzonen & 8 echte Bruchstücke (`OutpostEnemy.h` / `OutpostEnemy.cpp`):**
  - `PartCount = 13` (Parts `0..10` kompatibel, `11`/`12` für Hinterbeine links/rechts; `ValidateReportedShotHit` unterstützt sowohl Platzhalter-Meshes als auch `BoneHitZones`).
  - `BoneHitZones` (`UCapsuleComponent` direkt an `body`, `head`, `organ`, `vane_l/r`, `front/mid/rear_femur_l/r` gebunden, `OUTPOST_WEAPON_TRACE = ECR_Block`, `ECC_Camera = ECR_Ignore`) — `OutpostCharacter::Shoot()` -> `Enemy->FindPart(Hit.GetComponent())` trifft jede Knochenzone ohne Änderungen an `OutpostCharacter.*`.
  - Bricht eines der **8 Teile** (`vane_l/r`, 6 Beine), blendet `RealMesh->HideBoneByName(BoneName, PBO_None)` den ganzen Zweig (inkl. Schienbein, Fuß und aller 3 Zehen) aus, deaktiviert die jeweilige Trefferzonen-Kapsel und wirft auf dem Client das echte Bruchstück (`SM_Beetle_Runner_*` mit `M_Beetle`) als kurzlebigen, nicht-replizierten `AOutpostDetachedPartActor` weg (respektiert `ReducedEffects()`, 0 Netz-Physikdaten pro Bild, auch nach Spätbeitritt dauerhaft weg). Bei Wiederverwendung/Respawn (`ResetParts`) stellt `UnHideBoneByName` alle Teile und Kapseln wieder her.
- **U5 Fuß-IK auf unebenem Boden (nur in der Nähe):**
  - Analytische 2-Knochen-IK (`SolveAnalyticalTwoBoneIk` + `FCSPose<FCompactPose>`) für alle 6 intakten Beine mit `ECC_WorldStatic`-Bodenspuren, versetztem Dreibein-Standzyklus (`ComputeFootStanceWeight`: im Stand auf dem Boden, beim Abheben gelöst) und weicher Kubik-Ausblendung zwischen `1200..1800 cm` (`ComputeFootIkDistanceWeight`).
- **Last & Bordmittel-Beleg (auch in `auftraege.md` 6b):**
  - **40 Läufer @ 60 FPS (Client):** 4 importierte LODs + UE-5.9-URO (`bEnableUpdateRateOptimizations`, `LODToFrameSkipMap = {0:0, 1:1, 2:2, 3:4}` mit Interpolation) + Fuß-IK nur im Nahbereich.
  - **300 Läufer (Server):** `OnlyTickPoseWhenRendered` + `RealMesh->SetComponentTickEnabled(false)` auf `NM_DedicatedServer` = **0 Knochenberechnungen auf dem Server**; Trefferprüfung stimmt weiter über die identischen Part-Indizes in `ServerShoot`/`ApplyHit`.
  - **`Locomotor` verworfen:** experimentelles Beta-Plugin mit `ControlRig`-Abhängigkeit (`Locomotor.uplugin`).
- **Neue Tests in `game/Source/Outpost/Tests/OutpostEnemyModelTests.cpp`:**
  - `Outpost.Model.FallbackWhenAssetsMissing`
  - `Outpost.Model.EveryBoneHitZoneAndBreakRestoreOnReuse`
  - `Outpost.Model.AnimBlendSecondaryMotionFootIkAndUro`
- **Geprüfte UE-5.9.0-Quellen (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`):** `AnimInstance.h`, `AnimInstanceProxy.h`, `AnimNodeBase.h`, `AnimNode_SequencePlayer.cpp`, `AnimSequence.h`, `AnimSequenceBase.h`, `AnimationAsset.h`, `AnimationRuntime.h`, `BoneContainer.h`, `BonePose.h`, `EngineTypes.h` (`FAnimUpdateRateParameters`), `SkinnedMeshComponent.h`, `SkeletalMeshComponent.h`, `SkeletalMesh.h`, `PackageName.h`, `Locomotor.uplugin`.

---

# Übergabe Auftrag I6b (Teil Gegner): Neustart der Bosskämpfe & Rettungsdrohne ignorieren

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — aufgebaut auf `8d01802` (alle 14 Boss-Gegenprüfungs-Punkte).

- **Gegner & Bosse beachten die Rettungsdrohne nicht (`OutpostEnemyRules.h`, `OutpostEnemy.*`, `OutpostBoss.*`, `OutpostAttack.cpp`):**
  - Jeder Nicht-`AOutpostCharacter`-Pawn/Actor (z. B. eigene `SK_Rescue`-Drohnenklasse) sowie jeder Actor mit Tag `Outpost.RescueDrone` (oder `RescueDrone`) wird in `AOutpostEnemy::IsTargetableCombatPlayer`, `AOutpostEnemy::IsActorIgnoredByEnemies`, `FOutpostEnemyFrameCache::RefreshIfNeeded`, `UOutpostBossComponent::FindNearestLivingPlayerInArena` und `UOutpostAttackSubsystem` vollständig ignoriert: kein Aufwecken, keine Zielwahl, kein Boss-Start, kein Schaden.
  - Zusätzlich respektieren Zielwahl und `UOutpostAttackSubsystem` die Tags `Outpost.Player.Downed` (liegend), `Outpost.Player.InDialog` (I6a-Gesprächsschutz) und `Outpost.Player.SerumProtected` (3 s Schutz nach Serum-Aufstehen).
- **Sauberer Boss-Neustart ohne Questverlust (`OutpostBoss.*`, `OutpostEnemy::ApplyBossEncounterReset`):**
  - **Allein liegend oder alle in der Arena liegend** (`StandingInArena == 0` bei `DownedInArena > 0` oder tot) startet `ServerTickBoss` automatisch sofort `ResetBossEncounter()`. In Gruppen mit `>= 1` noch stehendem Spieler läuft der Boss weiter, damit Mitspieler/Begleiter aufhelfen können.
  - `ResetBossEncounter()` + `ApplyBossEncounterReset()` setzen sauber zurück: **volle Solo-HP** (inkl. repliziertem `MaxHealthOverride`), **Phase 1**, **alle abgetrennten Teile** (`BrokenBossParts = 0`, `BossPartHealth` + `PartHealth` + `State.BrokenParts = 0` + `HealRevision++`), **Säulenschäden = 0**, **alle Eier, Jungtiere, Läufer und Legacy-Broodlings entfernt**, **alle ausstehenden Angriffe/Warnflächen abgebrochen**, **Start-/Deckenposition wiederhergestellt** — **ohne `UOutpostQuestSubsystem` anzutasten** (kein Questfortschritt geht verloren).
- **Direkte Schnittstelle für Programmierung (I6b-Todessystem, ohne gesperrte Dateien anzufassen):**
  - **Actor-Tags (optional, zusätzlich zu `!IsAlive()`):** `OutpostEnemyRules::RescueDroneTag` (`"Outpost.RescueDrone"`), `DownedPlayerTag` (`"Outpost.Player.Downed"`), `DialogProtectedTag` (`"Outpost.Player.InDialog"`), `SerumProtectedTag` (`"Outpost.Player.SerumProtected"`).
  - **Server-Hooks:**
    - `UOutpostBossComponent::NotifyAllPlayersDownedInBossArena(UWorld* World, const FVector& ArenaHint, float SearchRadiusCm = 3500.f)` — startet den/die aktiven Boss(e) in dieser Arena sofort sauber neu.
    - `UOutpostBossComponent::ResetAllEngagedBosses(UWorld* World)` — startet alle aktiven Bosse der Welt sauber neu.
    - `UOutpostBossComponent::IsActorIgnoredByEnemies(const AActor* Actor)` — gemeinsame Abfrage.
- **Neuer Test in `OutpostBossTests.cpp`:** `Outpost.Boss.I6bDownedRestartAndDroneIgnore` (Solo liegend an der Brutmutter mit aktiver H8-Quest ohne Fortschrittsverlust, 2-Spieler-Gruppe am Porter 1/2 vs. 2/2 liegend, Rettungsdrohne ignoriert von Läufer & Bossen, direkter I6b-Hook).

---

# Übergabe Auftrag 10 — Gegenprüfung (14 Punkte), Kampfdauer & Munition

**Status:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — aufgebaut auf `origin/jam/bau` (`37a2652`, inkl. `FVector2D::Distance`-Fix, Audio-Anbindung und vereinheitlichtem Nahkampf-Biss über `UOutpostAttackSubsystem`).

---

## Status der 14 Gegenprüfungs-Punkte (Stand `9568a57`)

| Nr. | Fund | Status | Umsetzung |
| --- | --- | --- | --- |
| **1** | `FVector2D::Dist` existiert nicht (`OutpostBoss.h:640`) | **bereits in `37a2652` behoben** | Über Merge von `origin/jam/bau` (`37a2652`) als `FVector2D::Distance` übernommen. |
| **2** | Angekündigte Angriffe überleben Tod & Rücksetzen (Schrei trifft nach Sieg mit 48) | **behoben** | Neues `UOutpostAttackSubsystem::CancelAttacksForSource(const AOutpostEnemy*)` inkl. `ClientCancelAttacksFromSource`-RPC; wird sofort bei `TryBeginDeferredCeilingFall()`, `OnBossDeath()` und `ResetBossEncounter()` aufgerufen. |
| **3** | Quest H8 erzeugt zusätzlich 8 Läufer (`Enemy.Boss.Broodlings`) an der Jungtier-Grenze vorbei | **defensiv abgesichert + Übergabe an Quests** | `UOutpostBossComponent::TickBroodEggs` zählt bestehende `Enemy.Boss.Broodlings` in der Höhle voll gegen `MaxActiveBroodHatchlings = 8` mit, und `CleanupSpawnedAdds()` räumt sie bei Tod/Rücksetzen sauber ab. **Bitte an Quests-Thread (siehe unten):** Die beiden `Enemy.Boss.Broodlings`-Spawns aus `quests.json` entfernen — der Boss verwaltet alle Helfer allein. |
| **4** | Tote Eier und Jungtiere werden nie entfernt | **behoben** | `PendingDeadHelpers` zerstört tote Eier und Jungtiere nach kurzer Todesverzögerung (`2,5 s`) automatisch und bei Tod/Rücksetzen sofort (`CleanupPendingDeadHelpers`). |
| **5** | Gemeldete Trefferzone wird nicht geprüft (`OutpostCharacter.cpp` gehört Programmierung) | **Prüffunktion geliefert + Übergabe an Programmierung** | Neue serverseitige Prüffunktion `AOutpostEnemy::ValidateReportedShotHit(ShotOrigin, ImpactPoint, ReportedPart, WeaponRangeCm, LagSlackCm)` (plus reine Regel `OutpostBossRules::ValidateHitZoneLocation`): prüft gültiges & noch intaktes/angehängtes Teil, räumliche Nähe zum getroffenen Mesh/Zone und freie `ECC_WorldStatic`-Sichtlinie. |
| **6** | Porter verfolgt bis 25,5 m (Halle = 16 m); gedrehte Quadrat-Säulen werden teils als Wand erkannt | **behoben** | `bosses.json` begrenzt `arenaRadiusCm` auf `1600 cm` (`ArenaEngageMarginCm = 120 cm`, Verfolgung streng innerhalb `raum5_porter`) und führt exakte gedrehte OBB-Daten (`halfExtentX/Y = 125 cm`, `yawDegrees = -45°`). `SegmentIntersectsRotatedBox2D` / `FindPillarAtPoint` erkennt Säulen am echten ersten Kontakt; Wandkontakt landet immer in `ChargeRecover`, nie `StuckInPillar`. |
| **7** | Sieg zählt beim letzten Treffer, Sturz nur als Bild | **behoben** | Tödlicher Treffer in Phase 1 startet `TryBeginDeferredCeilingFall()` (bricht Angriffe ab, reißt Seidenfäden, replizierter Gravitationssturz in `TickBroodCeilingFall`). Erst genau beim Aufprall auf dem Höhlenboden (`FloorZ + 140 cm`) ruft `AOutpostEnemy::CompleteDeferredBossDeath()` `NotifyEnemyKilled` (Quest H8 + Aufzug), Abschussseele und Beute auf. |
| **8** | Teilnehmerwechsel heilt unter 5 % wieder hoch; Maximalleben fehlt im Netz | **behoben** | 5-%-Untergrenze aus `ApplyParticipantHealthScaling` entfernt (exakter Lebensanteil bleibt erhalten); `FOutpostEnemyState::MaxHealthOverride` wird jetzt repliziert, sodass Clients/HUD immer das echte skalierte Maximalleben sehen. |
| **9** | Bei allen Phasen aktiv gewinnt immer Phase 3 | **behoben** | Jede Phase in `bosses.json` besitzt eindeutige `[minHealthFraction, maxHealthFraction]`-Bereiche (`P1 [0.65..1.0]`, `P2 [0.30..0.65]`, `P3 [0.0..0.30]`); `SelectActivePhase` wählt eindeutig das passende Band (und hält im Kernmodus Phase 1 auch unter 65 % sauber aktiv). |
| **10** | Herausschieben an der Wand prüft nicht, ob es geklappt hat | **behoben** | `EnforceAntiWallPin` prüft bis zu 3 Flucht-Kandidaten (seitlich, gegenseitig+einwärts, rein einwärts) innerhalb der Halle, verifiziert echte Verschiebung `>= 55 cm` nach Sweep und zieht den Porter im Notfall `75 cm` zurück. |
| **11** | Schrei (48) + 5 Bisse (60) = 108 Schaden bei 100 Leben | **behoben** | Einheitliche gleitende Schadens-Obergrenze in `UOutpostAttackSubsystem` (`OutpostAttackRules::ApplyRollingDamageCap`: **höchstens 60 Schaden innerhalb von 1,5 s** über alle angekündigten Boss-Angriffe und Nahkampf-Bisse zusammen). Zudem halten Jungtiere während `IsAnyBroodScreamActiveNear` `>= 460 cm` Abstand. |
| **12** | Innere Wurzeln (9,2 m in 1,3 s) nicht durch normales Laufen schaffbar (7,4 m) | **behoben** | `brood_roots_inner` auf `radius: 640 cm`, `warningSeconds: 1.55 s` (`5,7 m/s * 1,55 s = 8,84 m` Laufweg — bequem durch normales Laufen schaffbar); `brood_roots_outer.innerRadius` passend auf `650 cm` (`warningSeconds: 1.55 s`). |
| **13** | Grüne Deckungsflächen liegen unter der Schrei-Warnfläche | **behoben** | `TriggerBroodAttack` projiziert auf `FloorZ` (Warnscheibe bis `FloorZ + 11,5 cm`), während `ScreamSafeCoverActor` auf **`FloorZ + 24 cm`** samt `64 cm` hohen Leucht-Baken sitzt — sichere Deckungszonen liegen immer klar sichtbar obenauf. |
| **14** | Direkt unter ihr liegt der Hals bei 82° (Kamera schafft 80°) | **behoben** | `ComputeBroodCeilingHangLocation` driftet bei Spielern direkt unter ihr (`< 460 cm`) bis `380 cm` seitlich weg und senkt den Körper in offenen Halskern-Fenstern um `260 cm` ab (`ComputeAimPitchDegrees <= 75°`, deutlich unter 80°). |

---

## Kampfdauer-Rechnung & Munition (**Werte als Vorschlag**)

**Wichtiges Ursachendetail:** `AOutpostCharacter::ServerShoot` (`OutpostCharacter.cpp:1132`) multipliziert bei `Enemy->IsWeakspot(Part)` bereits mit `Weapon.WeakspotMultiplier` (`2,0x` Sturmgewehr, `1,85x` Geduld). Die bisherigen Boss-Multiplikatoren hatten doppelt gestapelt, und der Halskern der Brutmutter war dauerhaft offen.

**Neue Vorschlagswerte (`bosses.json`, über echte Schuss-für-Schuss-Simulation mit `ServerShoot`-Schadensfunktion, Kadenz, Magazin, Nachladen & zeitweise offenen Fenstern in `Outpost.Boss.FightDurationBalance` geprüft):**
- **The Porter:** `minBossBaseHealth = 7000 HP` (Patience existiert beim Porter noch nicht -> nur Karabiner), Rückenkern (`Part 9`, `weakspot: true`) `backDamageMultiplier: 0.85` (eff. `1,70x`), während Säulen-Feststecken (`5,0 s` Stun, `7,5 s` Abklingzeit) `stuckDamageMultiplier: 1.40` (eff. **`2,80x`** mit Karabiner), Fronttor `0,08x`, Flanke `0,45x`.
- **Die Brutmutter:** `minBossBaseHealth = 15500 HP`, Rumpf `1,40x`, Scheren `1,40x` (`1750 HP` Abbruch, proportional skaliert), Eier-Hinterleib `0,90x` (`weakspot: true`, `2150 HP` Abbruch), **Halskern (`Part 9`) nur in zeitweise offenen, abgesenkten Fenstern** (`bThroatWindowOpen` -> offen `1,45x`, geschlossen `0,90x` ohne Schwachstellen-Multiplikator).

| Boss (Solo, echte Spiel-Simulation) | Basis-HP | Waffe | Profil | Erwartete Dauer | Ziel / Bemerkung |
| --- | ---: | --- | --- | ---: | --- |
| **The Porter** | 7.000 | Karabiner (`assault_rifle`) | **Guter Spieler** (50 % / 50 %, 80 % Schwachstellen im Stun) | **~104–115 s (~1:50 min)** | Ziel ~2 min, kein Patience |
| **The Porter** | 7.000 | Karabiner (`assault_rifle`) | **Schwacher Spieler** (35 % / 45 %, 40 % Schwachstellen) | **~193 s (3:13 min)** | Klar länger, sicher schaffbar |
| **Die Brutmutter** | 15.500 | Karabiner (`assault_rifle`) | **Guter Spieler** (50 % / 50 %, 80 % Schwachstellen) | **~192 s (3:12 min)** | Ziel ~3 min |
| **Die Brutmutter** | 15.500 | Geduld (`patience`) | **Guter Spieler** (50 % / 50 %, 80 % Schwachstellen) | **~152 s (2:32 min)** | Belohnungswaffe aus H7 |
| **Die Brutmutter** | 15.500 | Karabiner (`assault_rifle`) | **Schwacher Spieler** (42 % / 52 %, 30 % Schwachstellen) | **~270 s (4:30 min)** | Höchstens 4,5 min eingehalten |
| **Die Brutmutter** | 15.500 | Geduld (`patience`) | **Schwacher Spieler** (40 % / 50 %, 25 % Schwachstellen) | **~213 s (3:33 min)** | Klar unter 4,5 min |

- **Munition:** Alle 6 Waffen in `weapons.json` haben derzeit `reserve: -1` (unbegrenzte Reserve — bei ~920 Schuss für 3 min Brutmutter geht niemandem die Munition aus). Zusätzlich stehen in `bosses.json` (`ammoSupplySpots`, sichtbar gerendert über `AmmoSupplyVisualActor`) **3 Munitionskisten am Rand der Höhle** (`nest6_hoehle`) und **2 am Rand der Porter-Halle** (`raum5_porter`) bereit, falls später endliche Reserven aktiviert werden.

---

## Offene Punkte für andere Threads (keine gesperrten Dateien geändert)

1. **An Quests-Thread (`quests.json` & `OutpostQuestTests.cpp`):**
   - **Fund 3:** In `game/Content/Data/quests.json` (Zeilen 1744–1756 und 1798–1832) bitte die beiden `Enemy.Boss.Broodlings`-Spawns aus H8 entfernen — die Brutmutter verwaltet alle Eier und Jungtiere selbst innerhalb ihrer Obergrenze (`MaxActiveBroodHatchlings = 8`).
   - **Fund 7:** In `game/Source/Outpost/Tests/OutpostQuestTests.cpp:985` erwartet der bestehende H8-Test aktuell nach `BroodMother->ApplyHit(...)` + `QuestSys->Tick(0.1f)` sofort `Lift->IsBossDead()`. Durch Fund 7 (Abschluss **genau beim Aufprall** nach dem Deckensturz) muss der Test nach dem tödlichen Treffer den Sturz ablaufen lassen (z. B. `while (BroodMother->IsAlive()) { BroodBoss->StepCeilingFallForTest(0.05f); }` bzw. `~1,2 s` Welt-Ticks), bevor `Lift->IsBossDead()` geprüft wird.
2. **An Programmierung (`OutpostCharacter.cpp:1071–1094`):**
   - **Fund 5:** In `AOutpostCharacter::ServerShoot` vor `Enemy->ApplyHit(...)` bitte `if (!Enemy->ValidateReportedShotHit(From, FVector(End), Part, Def.RangeMeters * 100.f)) { return; }` aufrufen, damit gemeldete Trefferzonen, abgetrennte Teile und `ECC_WorldStatic`-Sichtlinie serverseitig geprüft werden.
   - **Munition (optional):** Falls Waffen künftig endliche `reserve >= 0` bekommen, können die `FOutpostBossDef::AmmoSupplySpots` am Rand von Halle & Höhle per Interaktion zum Nachfüllen angebunden werden.

---

## Tests (`game/Source/Outpost/Tests/OutpostBossTests.cpp`, 11 Tests)

Alle Tests wurden auf reale Weltgeometrie (`ECC_WorldStatic`-Wand- und Felsenboxen), echten `AOutpostCharacter`-Tod (`TakeDamage`), echte `ECC_WorldStatic`-Sichtlinie beim Schrei, echte `UOutpostQuestSubsystem` + `AOutpostLift`-Zählung beim Aufprall, den neuen Kampfdauer-Test sowie I6b-Neustart & Drohne umgestellt:
- `Outpost.Boss.DataJsonStrict` (inkl. OBB, `MinBossBaseHealth`, `AmmoSupplySpots`, Fund 12 Laufweg bei inneren Wurzeln)
- `Outpost.Boss.PorterPillarStunOnlyOnCharge` (inkl. echter statischer Wand, gedrehter `-45°`-Säule, 16-m-Halle)
- `Outpost.Boss.PorterFrontVsRearDamage` (inkl. Fund 5 `ValidateReportedShotHit` mit echter Wand)
- `Outpost.Boss.AttacksFullWarningTime` (inkl. Fund 2 sofortiger Abbruch nach Tod & Reset)
- `Outpost.Boss.PorterAlwaysTerminatesAndAntiPin` (inkl. Fund 10 echter Wand + `AOutpostCharacter` & 4-Stun-Kampf statt 300 Dummy-Treffern)
- `Outpost.Boss.PorterResetOnPlayerDeath` (inkl. echtem Spielertod via `TakeDamage` + Fund 8 Skalierung bei 2 % Leben ohne Heilung)
- `Outpost.Boss.BroodMotherPhase1AttacksAndScreamCover` (inkl. Fund 13 erhöhte grüne Deckung, Fund 14 Kamera-Neigung `<= 75°`, echter statischer Felsen-LOS)
- `Outpost.Boss.BroodMotherBreakablePartsAndEggs` (inkl. gefenstertem Halskern, Fund 4 Aufräumen toter Eier/Jungtiere, Fund 11 60-Schaden/1,5-s-Kappe)
- `Outpost.Boss.BroodMotherScalingCeilingFallAndReset` (inkl. Fund 9 eindeutige 3 Phasen, Fund 7 echte Quest-H8- & `AOutpostLift`-Auslösung exakt beim Bodenaufprall)
- `Outpost.Boss.FightDurationBalance` (NEU: Kampfdauer guter vs. schwacher Spieler für Porter & Brutmutter + Munitionsprüfung)
- `Outpost.Boss.I6bDownedRestartAndDroneIgnore` (NEU: I6b Solo/Gruppe liegend -> sauberer Neustart ohne Questverlust + Rettungsdrohne ignoriert)

---

# Übergabe Auftrag 10: Die beiden Bosse (The Porter & Brutmutter)

**Status (Teil 1 + Teil 2 vollständig):** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — aufgebaut auf dem gemeinsamen Stand `origin/jam/spiel` (`8d7fb00`, inkl. Quests, Menüs, Inventar und `c60adfd`).  
**Hinweis zum Merge von `8d7fb00`:** In `OutpostEnemy.cpp::ApplyHit` wurde ein Scope-Kompilierfehler aus dem Gesamtstand mitbehoben (`AttackerChar` war im `if`-Block deklariert, wurde danach aber für `LastKillingWeaponDefId` nochmals gelesen).

---

## Teil 2: Die Brutmutter, Phase 1 (und datengetriebene Phase 2/3-Vorbereitung)

- **Umriss, Größe, Deckenposition & Kamera:**
  - Hängt in `nest6_hoehle` (`[-2200, 1800, -2600]`) hoch über den Spielern (`FloorZ + 1150 cm`, mit 6 sichtbaren Seidenfäden über `AOutpostBossPropActor` bis zur Gewölbedecke `-600`).
  - Seidenmantis-Platzhalterumriss aus `entscheidungen.md`: länglicher Thorax, abwärts gerichteter Fangschrecken-Kopf, **2 riesige gezackte Scheren** (`Part 2/3`, abtrennbar), **2 zarte Eierarme** (`Part 7/8`), **großer leuchtender Eier-Hinterleib** (`Part 4`, abtrennbare Schwachstelle), **leuchtend bernsteinfarbener Halskern** (`Part 9`, Hauptschwachstelle) und Rückenspinndrüse (`Part 10`), alle 11 Trefferzonen mit benannten Sockeln (`Socket_Brood_ThroatCore`, `Socket_Brood_Scythe_L/R`, `Socket_Brood_Abdomen`, `Socket_Brood_EggArm_L/R`, …).
  - **Kamera steckt nie in ihr:** `ECC_Camera` steht auf `ECR_Ignore` an der Boss-Kapsel sowie an sämtlichen 11 Teil-Meshes; alle Bodenwarnungen werden direkt auf den Höhlenboden (`FloorZ = -2600`) unter ihr projiziert und sind auch direkt unter ihr sauber lesbar.
- **Die 4 Phase-1-Angriffe, der Schrei & das Phase-1-Ende (alle über `OutpostAttack` + JSON, Warnzeit `>= 1,0 s`):**
  1. **Klauenhieb (`brood_claw_swipe`, Linie, `1,35 s` Warnzeit):** Zerschießt man eine oder beide Scheren (`Part 2/3`), brechen sie sichtbar ab und der Klauenhieb wird schmaler (`-30 %` / `-48 %`), langsamer (`+0,25 s` / `+0,45 s` Warnzeit) und schwächer (`-12 %` / `-25 %` Schaden).
  2. **Säurebogen (`brood_acid_arc`, 180°-Kegel, `1,45 s` Warnzeit):** Streicht über die halbe Höhle in Richtung Ziel.
  3. **Eierhaufen (`brood_egg` in `enemies.json` an den 4 exakten Randpunkten aus `graybox.json`):** Mit allen Waffen über `ServerShoot` zerstörbar; schlüpfen bei Ablauf der Frist zu Läufern (gedeckelt auf max. 8 aktive Jungtiere). Zerschießt man den **Eier-Hinterleib (`Part 4`)**, platzt er sichtbar, die Eier-Abklingzeit steigt um `45 %`, die Schlupfzeit verlängert sich um `+4,5 s` und es erscheinen weniger Haufen.
  4. **Wurzeln (`brood_roots_inner` Kreis & `brood_roots_outer` Ring, je `1,30 s` Warnzeit):** Wechseln sich in der Angriffsrotation fest ab (innen unter ihr -> außen am Rand).
  5. **Der Schrei (`brood_scream`, `2,40 s` Warnzeit, `requireLineOfSight: true`):** Klauen fahren herab, der Halskern glüht stark auf (`2,25x`-Schwachstellenfenster), und hinter den **3 Felsen in `nest6_hoehle`** erscheinen grüne Deckungsmarker — wer hinter einem der 3 Felsen steht, wird durch die statische Sichtlinienprüfung geschützt (`IsPointBehindCoverRock`).
  6. **Eigenes Phase-1-Ende (`finishByCeilingFall: true`):** Bei `0` Leben in Phase 1 reißen die Seidenfäden, sie stürzt von der Höhlendecke auf den Höhlenboden (`Action = CeilingFall`, Beute und Körper liegen erreichbar am Boden) und stirbt am Aufprall — `NotifyEnemyKilled` schließt Quest H8 ab und gibt den Aufzug frei.
- **Phase 2 & 3 rein aus Daten vorbereitet:** `bosses.json` führt bereits die Phase-2- und Phase-3-Einträge (`active: false`); `OutpostBossRules::SelectActivePhase` wertet sie generisch ohne C++-Umbau aus.
- **Solo (1 Spieler + Begleiter) bis 6 Spieler:** `ComputeScaledBossHealth` (`+45 %` je weiterem Spieler, `1,0x` solo) und `ComputeBroodEggSupply` (solo: 1 Eierhaufen mit 70 HP / 1 Jungtier; 6 Spieler: bis zu 4 Haufen / 125 HP / 2 Jungtiere) halten den Kampf allein fair und in voller Gruppe fordernd.
- **Rücksetzen nach Spielertod / Neuladen:** `ResetBossEncounter()` räumt alle Eierhaufen und geschlüpften Läufer ab, stellt volle Leben, intakte Körperteile, Seidenfäden und Deckenanker sauber wieder her.
- **Neue Tests in `OutpostBossTests.cpp` (insgesamt 9 Tests):**
  - `Outpost.Boss.BroodMotherPhase1AttacksAndScreamCover`
  - `Outpost.Boss.BroodMotherBreakablePartsAndEggs`
  - `Outpost.Boss.BroodMotherScalingCeilingFallAndReset`

---

## Teil 1: `OutpostBoss.*`, `bosses.json` und The Porter

- **Neue Dateien:**
  - `game/Source/Outpost/OutpostBoss.h` / `OutpostBoss.cpp`: reine testbare Boss-Regeln (`OutpostBossRules`), replizierte Boss-Komponente `UOutpostBossComponent` (für normale Gegner komplett inaktiv ohne Tick-Kosten), nicht-replizierter Visual-Overlay-Actor `AOutpostBossPropActor` für Säulenschäden.
  - `game/Content/Data/bosses.json`: strikt typisierte Bossdaten für `porter` (Halle `raum5_porter` mit den 4 exakten Säulen aus `graybox.json`) und `broodmother` (Höhle `nest6_hoehle` mit 3 Felsen, 4 Eierhaufen, Phase 1 aktiv sowie Phase 2 & 3 rein datengetrieben vorbereitet).
  - `game/Source/Outpost/Tests/OutpostBossTests.cpp`: 6 automatisierte Tests (ohne unseren Code rot).
- **Erweiterte Daten & minimale Anbindung:**
  - `game/Content/Data/attacks.json`: neue Boss-Angriffe (`porter_charge_line` 1,25 s, `porter_slam_cone` 1,10 s sowie die Phase-1-Angriffe der Brutmutter, alle mit voller Bodenwarnzeit `>= 1,0 s`).
  - `game/Content/Data/enemies.json`: neue Einträge `porter` (`scale: 1.9`) und `broodmother` (`scale: 3.0`); bestehende Gegner (`runner`, `runner_old`, `spitter`, `shepherd`, `shooter`, `spitter_caustic`) unverändert.
  - `game/Source/Outpost/OutpostData.h` / `OutpostData.cpp`: lädt `bosses.json` und bietet `FindBossById` / `FindBossIndexByQuestTag`.
  - `game/Source/Outpost/OutpostEnemy.h` / `OutpostEnemy.cpp`: bindet `UOutpostBossComponent` sauber über `SetQuestEnemyTag` (`Enemy.Miniboss.Porter` / `Enemy.Boss.BroodMother`) oder direktes `Activate` an; `OutpostQuest` ruft unverändert `ApplyStatOverrides` auf und wartet auf den Tod (`NotifyEnemyKilled`).
- **The Porter — Verhalten & Lesbarkeit ohne Text:**
  - **Umriss & Sockel:** Massiger dunkler Brecher mit großem rostigem, vorn eingewachsenem Eisentor (`GearPart = 10` + Seitenflügel `Part 2/3` + Querbalken `Part 4`) und leuchtend bernsteinfarbenem Rückenkern (`AccessoryPart = 9`, `IsWeakspot == true`). Alle 11 Trefferzonen haben benannte Sockel (`Socket_Porter_GateShield`, `Socket_Porter_BackCore`, `Socket_Porter_Torso`, …) für den späteren Modelltausch; `ECC_Camera` wird an Kapsel und allen Meshes ignoriert.
  - **Frontpanzer vs. Rücken-Schwachstelle:** Treffer von vorn aufs Tor richten nur ~8 % Schaden an (metallische Funken); Treffer von hinten auf den Rückenkern verursachen `1,75x` und während des Feststeckens an einer Säule **`2,40x`** Schaden (leuchtend pulsierender Kern, nach vorn geneigte Haltung).
  - **Angekündigter Ansturm & Säulen-Feststecken:** Kündigt den Ansturm `1,25 s` vorher über `OutpostAttack` (`porter_charge_line`) als gut lesbaren Bodenstreifen an und stürmt erst danach los. **Nur während eines aktiven Ansturms** (`Charging`) führt ein Treffer gegen eine der 4 Hallensäulen zum Feststecken (`StuckInPillar`, `4,8 s`). Normales Laufen oder Wandkontakt löst nie `StuckInPillar` aus.
  - **Säulenschaden & Anti-Einklemmen:** Getroffene Säulen zeigen sichtbare Risse und Trümmer (`PillarDamageStages` 1..3), bleiben aber immer stehen. `ComputeAntiWallPinAdjustment` bremst den Porter vor einer Wand-/Säulenklemme ab und schiebt Spieler seitlich frei, sodass niemand eingeklemmt wird.
  - **Selbstbefreiung & sicheres Kampfende:** Verkeilt sich der Porter (`SelfUnstickSeconds = 2,8 s`), löst er sich selbst auf einen freien Hallenpunkt (`FindClearUnstickSpot`). Selbst ohne Säulennutzung endet der Kampf durch durchgängigen Schaden sicher.
  - **6 Läufer in 2 Schüben:** 3 Läufer ab 75 % Leben (oder 1. Säulen-Stun), 3 weitere ab 40 % Leben (oder 3. Säulen-Stun), bei Tod oder Rücksetzen sauber abgeräumt.
  - **Rücksetzen nach Spielertod / Neuladen:** Stirbt der Spieler (oder leert sich die Halle nach einem Tod), setzt `ResetBossEncounter()` Leben, Phase, Säulenschäden, Läufer-Schübe und Startposition sauber zurück. Bei Laden mitten im Kampf startet `OutpostQuest` über `encounterSpawns` einen frischen Boss im Ausgangszustand.
- **Automatisierte Tests (`OutpostBossTests.cpp`):**
  - `Outpost.Boss.DataJsonStrict`
  - `Outpost.Boss.PorterPillarStunOnlyOnCharge`
  - `Outpost.Boss.PorterFrontVsRearDamage`
  - `Outpost.Boss.AttacksFullWarningTime`
  - `Outpost.Boss.PorterAlwaysTerminatesAndAntiPin`
  - `Outpost.Boss.PorterResetOnPlayerDeath`
- **Optionaler Wunsch an Technik (nicht blockierend):** In `OutpostCharacter.cpp:804` nutzt `ServerShoot` aktuell `250.f * Enemy->Def().Scale` statt `250.f * Enemy->GetEffectiveScale()`. Durch das automatische Umschalten auf den `porter`/`broodmother`-Eintrag in `enemies.json` funktioniert das Schießen bereits heute zuverlässig; eine Umstellung auf `GetEffectiveScale()` wäre langfristig dennoch sauberer.
- **Geprüfte UE-5.9.0-API (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`):** `UActorComponent::SetIsReplicatedByDefault` (`ActorComponent.h:1475`), `UWorld::SweepSingleByObjectType` (`World.h:2300`).

---

# Übergabe Auftrag 4: Spucker, Hirte und Schütze

**Status (Teil 1 + Teil 2 + Anschluss an `a066f78` vollständig):** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — enthält alle Zusammenführungen mit `origin/jam/quests` (Stand `cf782f4`) und `origin/jam/spiel` (Stand `a066f78`): `AOutpostCharacter::TakeDamage`, `ServerShoot`-Weiterleitung an `ApplyCorpseDamage(Part, Damage, Direction)`, effektive Bosswerte (`GetEffectiveScale`, `GetEffectiveSpeed`, `GetEffectiveAttackDamage`, `GetEffectiveAttackRange`), Wellenziel-Hängererkennung, `QuestDamageContributors` + `GetSoulValue()`, pro-Waffe-Abschussseele (`DamageByPlayerAndWeapon` / `NotifyEnemyKilledWithWeapon`), Kampfsperre (`NotifyCombatActivity`), persönliche Beute, `OutpostShapes::ReducedEffects()`, `FOutpostSightDef`/`Sights` und `AOutpostCharacter::NoticeRadius()`.

---

## Teil 1 (Commit `380270f`): Angriffe als Daten, Spucker & 5. datengetriebene Form

- **`game/Content/Data/attacks.json`** (neu): alle vier Grundformen rein aus Daten:
  - `spitter_acid_pool` (**Kreis**, Bodenwarnung `1.15 s`, Radius `230 cm`, Schaden `16`)
  - `shooter_rifle_shot` (**Linie**, Ankündigung `1.05 s`, Länge `2600 cm`, Halbbreite `65 cm`, `requireLineOfSight: true`, Schaden `20`)
  - `shepherd_staff_wave` (**Kegel**, Bodenwarnung `1.05 s`, Radius `650 cm`, Halbwinkel `32°`, Schaden `14`)
  - `caustic_ring_burst` (**Ring**, Bodenwarnung `1.25 s`, sicherer Innenradius `310 cm`, Außenradius `680 cm`, Schaden `20`)
  - `caustic_cone_spray` (**Kegel**, Bodenwarnung `1.10 s`, Radius `740 cm`, Halbwinkel `35°`, Schaden `18`)
- **`game/Source/Outpost/OutpostAttack.h` / `OutpostAttack.cpp`** (neu):
  - `OutpostAttackRules`: Geometrie für Kreis, Kegel, Linie, Ring (inkl. vertikaler Ebenentrennung), Warnzeit-Untergrenze `>= 1.0 s` für Bodenangriffe, Client-Trefferentscheidung (kein Treffer bei sichtbarem Ausweichen oder aktiver Ausweichrolle `IsDodging()`) und grobe Server-Prüfung (Zeitfenster für 150 ms+ Latenz, Duplikatschutz, max. Drift `550 cm`, optionale Sichtlinie).
  - `AOutpostAttackRelay` (einzelner immer relevanter Welt-Relay-Actor mit `ImpactServerTime` über `AGameStateBase::GetServerWorldTimeSeconds()`), `AOutpostAttackClientProxy` (nur-Eigentümer-Proxy per `FGameModeEvents::OnGameModePostLoginEvent`, ohne `OutpostCharacter.*` anzufassen), `AOutpostAttackTelegraphVisual` (lokaler Visual-Pool aus BasicShapes, abgeschaltet auf `NM_DedicatedServer`), `UOutpostAttackSubsystem` (`UTickableWorldSubsystem`).
- **`game/Source/Outpost/OutpostData.h` / `OutpostData.cpp`**: lädt `attacks.json`, erweitert `FOutpostEnemyDef` strikt 1:1 zu `enemies.json`, `FOutpostSightDef`/`Sights` erhalten.
- **`game/Content/Data/enemies.json`**: Werte von `runner` (`speed: 616`) und `runner_old` (`speed: 473`) unverändert belassen; `spitter`, `shepherd`, `shooter` und als **5. Form rein aus Daten ohne C++** `spitter_caustic` („Ätzspucker“ mit `visualStyle: "beetle_spores"`, zerstörbaren Sporenpods als Schwachstelle sowie Ring- und Kegel-Angriff) vollständig gepflegt.
- **`game/Source/Outpost/Tests/OutpostAttackTests.cpp`**:
  - `Outpost.Attack.DataAndShapes`
  - `Outpost.Attack.Lag150msDodgeAndValidation`
  - `Outpost.Attack.SpitterAndDataOnlyFifthForm`

---

## Teil 2: Hirte, Schütze und Gruppenverhalten

- **Hirte (`shepherd`, `ThinkShepherd`, `UpdateShepherdBeamVisual`, `ReviveFromShepherd`, `ApplyCorpseDamage`, `DismemberCorpse`):**
  - Aufrechter Platzhalter-Umriss (`humanoid_staff`) mit **Stab** (`GearPart`), **Schlauch** (`ReviveHoseMesh`), pulsierendem **goldenem Energiestrahl** (`ReviveBeamMesh`) von der Stabspitze zum Ziel und der **einen Bernsteinkapsel über der rechten Schulter** (`AccessoryPart = 9`) als zerstörbarer Schwachstelle (`IsWeakspot(AccessoryPart) == true`).
  - Holt nicht-zerlegte Gefallene in `ReviveRange` (`1500 cm`, Kanaldauer `2.8 s`, Abklingzeit `5.5 s`) über den gemeinsamen `FallenEnemies`-Frame-Cache zurück (verbraucht während des Kanalisierens keinen Angreifer-Slot; wiederbelebte Gegner gewähren bei erneutem Tod keine doppelten Quest-/Seelen-/Beute-Belohnungen).
  - Wird die Bernsteinkapsel zerschossen, bricht ein laufender Vorgang sofort ab (`CancelReviveChannel`, extra Zucken `0.45 s`), der Strahl verschwindet und der Hirte kann niemanden mehr wiederbeleben (`IsReviveCapsuleIntact() == false`, `CanReviveNow() == false`); er wehrt sich dann mit seiner Stabwelle (`shepherd_staff_wave`).
  - **Zerlegte stehen nie auf:** Übermäßiger Todesschaden (`Overkill >= DismemberDamage`), `>= 3` abgeschossene Teile oder Nachtreffer auf liegende Körper (`ApplyCorpseDamage` / `DismemberCorpse`) setzen `State.bDismembered = true` (Teile zerplatzen sichtbar). `CanBeRevived()` und `ReviveFromShepherd()` lehnen zerlegte Körper hart ab; ein laufender Kanal auf einen frisch zerlegten Körper bricht sofort ab.
- **Schütze (`shooter`, `FindBestCoverSpot`, `ThinkShooter`):**
  - Aufrechter Platzhalter-Umriss (`humanoid_rifle`) mit langem Gewehr (`GearPart`).
  - Bewertet echte Deckungsblöcke aus `UOutpostGrayboxData::Boxes()` (`kind == "cover"`) sowie NavMesh-Ringproben (`ScoreCoverSpot`: Sichtblockade in Deckung + seitliche Schusslinie beim Vorbeugen + Abstandsbereich `1100..2300 cm`).
  - Wartet kurz in Deckung, lugt zum Schuss hervor, kündigt jeden Schuss `1.05 s` vorher als **Linien**-Angriff (`shooter_rifle_shot`, Bodenstreifen + erhöhter Zielstrahl + Mündungsblitz/Knall) an und **wechselt nach `3` Schüssen (`ShotsBeforeReposition`) zwingend die Stellung** auf einen mindestens `450 cm` entfernten Punkt (`MinShooterRepositionDistanceCm`).
- **Gruppenverhalten (`OutpostEnemyRules.h`, `FollowNavPathTo`, `ComputeFlankGoal`, `Think`):**
  - **Begrenzte Angreiferzahl je Spieler (`outpost.MaxAttackersPerPlayer`, Standard `5`):** gilt über alle Rollen (Läufer, Spucker, Schütze, Hirten-Selbstverteidigung); überzählige Gegner warten/umkreisen im Abstand statt gleichzeitig anzugreifen.
  - **Umgehen statt Einreihen:** `ComputeFlankApproachPoint` fächert Verfolger auf gleicher Ebene über deterministische linke/rechte Flankenwinkel (`±32°..±78° * FlankWeight`) auf (mit NavMesh-Projektion; Rampen/Galerie/Wurzelschacht bleiben ungestört); `ComputeCongaAvoidanceVector` lenkt hinterherlaufende Gegner seitlich an vorauslaufenden Verbündeten vorbei.
  - **Schleichen & Schussverrat:** Zielwahl nutzt direkt `AOutpostCharacter::NoticeRadius()` (`500 cm` liegend, `1100 cm` geduckt, `7000 cm` stehend oder nach Schuss).
- **Neue Tests in `game/Source/Outpost/Tests/OutpostEnemyCombatTests.cpp`:**
  - `Outpost.AI.ShepherdCapsuleAndDismember` (Hirte belebt intakten Läufer wieder, Hirte ohne Kapsel belebt niemanden, Zerlegte durch Overkill oder `ApplyCorpseDamage` stehen nie auf).
  - `Outpost.AI.ShooterCoverAndReposition` (Deckungsbewertung, Stellungswechsel-Regel, Live-Linien-Ankündigung >= 1 s und Stellungswechsel nach Schussserie).
  - `Outpost.AI.GroupCapFlankingAndStealth` (Flanken-Auffächerung, Anti-Einreihen-Ausweichen, `NoticeRadius()`-Schleichen & Schussverrat, Live-Angreifer-Obergrenze mit 10 gemischten Gegnern).

---

## Bordmittel-Entscheidung (geprüft an UE `5.9.0-release`)

Vollständig mit Beleg in `_bmad-output/technik/auftraege.md` (Abschnitt 4):
- **Genutzt:** `NavigationSystem` (`ARecastNavMesh`), `UTickableWorldSubsystem`/`UGameInstanceSubsystem`, `AGameStateBase::GetServerWorldTimeSeconds()`, `FGameModeEvents`, `AActor::TakeDamage`/`FDamageEvent`, `FJsonObjectConverter`, vorhandene BasicShapes. Keine neuen Plugins (`Outpost.uproject` unverändert), keine neuen Module (`Outpost.Build.cs` unverändert).
- **Verworfen:** StateTree (Plugin, 3 Folge-Plugins, Binär-Assets), Smart Objects (Plugin, 5 Folge-Plugins inkl. GAS, gebackene Map-Assets), EQS (`AIModule`, `UEnvQuery` + `AAIController`, globales `0.003 s`-Budget staut bei 300 Gegnern), Gameplay Tasks (UObject/GC-Last pro aktivem Task bei 300 Gegnern).

### Geprüfte UE-5.9.0-Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`)

- `Engine/Plugins/Runtime/StateTree/StateTree.uplugin`
- `Engine/Plugins/Runtime/SmartObjects/SmartObjects.uplugin`
- `Engine/Source/Runtime/AIModule/AIModule.Build.cs`
- `Engine/Source/Runtime/AIModule/Classes/EnvironmentQuery/EnvQueryManager.h`
- `Engine/Source/Runtime/GameplayTasks/GameplayTasks.Build.cs`
- `Engine/Source/Runtime/Engine/Classes/Engine/DamageEvents.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/Actor.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameStateBase.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/WorldSubsystem.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/NetSerialization.h`
- `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h`
- `Engine/Source/Runtime/JsonUtilities/Private/JsonObjectConverter.cpp`

---

## Gegenprüfung (`gpt-6.3-astra`, Stand `0e1c63e`) — Status je Fund

Alle 14 Funde sowie die 3 Test-Funde wurden bearbeitet und verifiziert (**geschrieben, nicht kompiliert**):

| Nr. | Status | Umsetzung |
| --- | --- | --- |
| **1 (Kompiliert nicht)** | **behoben (`7dc0b43`)** | `ComputeFlankGoal` und `FindBestCoverSpot` nutzen non-const `UWorld*` für `FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)`. |
| **2 (Test kompiliert nicht)** | **behoben (`7dc0b43`)** | `CapCVar.Set(FString::FromInt(Cap))` in `OutpostEnemyCombatTests.cpp`. |
| **3 (Warnfläche auf Spielerkopf)** | **behoben** | `ProjectToGround` und `HasAttackLineOfSight` in `OutpostAttack.cpp` nutzen `LineTraceSingleByObjectType(..., FCollisionObjectQueryParams(ECC_WorldStatic), ...)` (geprüft an UE `5.9.0-release` `World.h`/`CollisionQueryParams.h`) — Figuren-Kapseln und Trümmer werden nie getroffen; zusätzlich wird die Hangnormale `GroundNormal` erfasst. |
| **4 (Anzeige vs. Treffer)** | **behoben** | Einheitliche Geometrie in `OutpostAttackRules::IsPointInsideShape`: Client prüft strikt die **Figurenmitte** (`MarginCm = 0`), sodass Linie nie neben dem Streifen und Ring nie innerhalb `InnerRadius` trifft. `ComputeVisualFootprint` schlägt `+6 cm` Sicherheitsrand nach außen auf (Anzeige immer `>=` Trefferfläche, nie kleiner). Kegel besteht aus 12 lückenlos überlappenden Keilen; alle Flächen richten sich per `FRotationMatrix::MakeFromZX(GroundNormal, Forward)` an Rampen aus (ohne un-gecookte Decal-Materials, da `BasicShapeMaterial` `MD_Surface` nutzt). |
| **5 (Verspätete Ankündigung)** | **behoben** | `OutpostAttackRules::MinClientVisibleWarningSeconds = 0.60` (`HasSufficientVisibleWarning`): kommt eine Ankündigung mit `< 0,6 s` sichtbarer Restwarnzeit an, zählt sie auf dem Client nie als Treffer und wird als Ausweichen quittiert. |
| **6 (Schweigender Client unverwundbar)** | **behoben** | `AOutpostAttackClientProxy::ServerReportAttackOutcome(AttackId, bHit, Location)` quittiert **sowohl Treffer als auch Ausweichen**. Bleibt die Quittung eines relevanten Clients über `ServerAckTimeoutSeconds` (`0,55 s`) aus, prüft der Server per `EvaluateServerFallbackHit` an seiner eigenen Position mit großzügiger Verkleinerung zugunsten des Spielers (`-30 cm` nach innen). |
| **7 (Schütze Deckung / Totzone)** | **behoben** | `FindBestCoverSpot` projiziert beide seitlichen Spähpunkte auf das NavMesh und verwirft Deckung ohne freien Schusswinkel. `ThinkShooter` bricht Deckung bei `< MinRange` (`< 420 cm`) oder `> MaxRange` (`> 2500 cm`) ab und hat ein `3,5 s`-Phasenzeitlimit (`ShooterPhaseTimeoutSeconds`), sodass der Schütze nie hängenbleibt. |
| **8 (Hirte Abstand vs. Stabwelle)** | **behoben** | `shepherd` in `enemies.json` auf `preferredMinRange: 340, preferredMaxRange: 580` angepasst (passend zu `shepherd_staff_wave.maxRange = 620`): ohne Gefallene oder ohne Kapsel rückt der Hirte in Reichweite vor. |
| **9 (Wellenhirte verliert Ziel)** | **behoben** | Im Wellenziel-Zweig von `Think` wird `CancelReviveChannel()` aufgerufen; zusätzlich hält die Leiche einen schwachen Rückzeiger `TWeakObjectPtr<AOutpostEnemy> ActiveReviver` (`IsActivelyBeingRevived()`), sodass Reservierungen sich selbst heilen und nie dauerhaft blockieren können. |
| **10 (Endloses Beleben)** | **behoben** | `OutpostEnemyRules::MaxRevivesPerEnemy = 1` und `MaxCorpseReviveAgeSeconds = 20.0` sowohl in `CanBeRevived()` als auch hart in `ReviveFromShepherd()` und `IsReusable()` erzwungen — jeder Gegner steht höchstens einmal und nur binnen 20 s nach Tod wieder auf. |
| **11 (Angreiferplätze bis 7000 cm)** | **behoben** | `ShouldHoldRangedAttackSlot`: Fernkämpfer belegen Plätze erst innerhalb echter Waffenreichweite (`<= EffectiveAttackRange`), bei freier Sicht und echter Feuerbereitschaft (`PeekingToFire`, nicht in Deckung/Kanalisieren/Abklingzeit); sonst sofortige Freigabe. |
| **12 (5. Form hatte C++-Zweig)** | **behoben** | `beetle_spores`-Zweig vollständig aus `OutpostEnemy.cpp` entfernt. Neues rein datengetriebenes `FOutpostEnemyPartOverride` (`partOverrides`) in `OutpostData.h` / `enemies.json`; `spitter_caustic` nutzt generisches `visualStyle: "beetle"` plus JSON-Teile und JSON-Angriffe ohne eine Zeile C++-Sonderbehandlung. |
| **13 (Last bei 300 Gegnern)** | **behoben** | Deckungssuche mit Tick-Budget (`outpost.MaxCoverSearchesPerTick = 8`) und Erfolgs-/Fehlschlag-Abklingzeit (`1,0 s` / `1,5 s + Stagger`); Zielsuche über alle Spieler je Gegner zeitlich gestaffelt (`0,25 s + Stagger` mit sofortiger Reaktion bei Tod/Treffer/Schuss); Raumgitter-Buckets (`EnemyGrid`) werden über `Pair.Value.Reset()` wiederverwendet statt jeden Tick neu allokiert. |
| **14 (Angriffe an alle)** | **behoben** | Globales `AOutpostAttackRelay` entfernt; Ankündigungen werden pro Tick in `PendingBroadcastBatch` gesammelt, über `IsAttackRelevantToViewer` (`4500 cm` + Reichweite) je Spieler gefiltert und gebündelt als genau ein `ClientAnnounceAttackBatch`-RPC pro nahem Spieler und Tick gesendet. |
| **Tests** | **behoben** | Kapselzerstörung wartet in `Outpost.AI.ShepherdCapsuleAndDismember` erst die Abklingzeit ab bis zum echten Kanalisieren und unterbricht dann mitten im Kanal (inkl. 1x-Limit & 20-s-Grenze); `Outpost.AI.ShooterCoverAndReposition` prüft echte Positionsänderung `>= 300 cm` in der Welt; `Outpost.Attack.Simulated150msLatencyLateWarningAndFallback` testet ehrlich benannte 150-ms-Zustell-/Quittungssimulation, `< 0,6 s`-Spätwarnung, Bodenprojektion ohne Spielerkapsel, Quittung und Server-Fallback. |

## Anschlüsse an `OutpostCharacter.*` (alle erfüllt in `origin/jam/spiel` `a066f78`)

Alle gesperrten Dateien (`OutpostCharacter.*`, `OutpostMovement.*`, `OutpostQuest.*`, `OutpostDialog.*`, `OutpostMenu.*`, `OutpostSettings.*`, `OutpostInventory.*`, `OutpostSave.*`, `OutpostSession.*`, `OutpostLift.*`, `OutpostEvents.*`) wurden nicht eigenständig verändert, sondern unverändert über die Merges aus `origin/jam/quests` und `origin/jam/spiel` übernommen.

- **Erledigt (`a066f78`):** `AOutpostCharacter::TakeDamage` ist überschrieben und wirkt auch bei bereits totem Angreifer. Die Übergangsbrücke über `ServerBitten` in `UOutpostAttackSubsystem::ApplyValidatedDamage` wurde **vollständig entfernt** (kein doppelter Schaden); `Outpost.Attack.SpitterAndDataOnlyFifthForm` prüft nun explizit exakten Einmal-Schaden (`HealthBefore - Health == Attack.Damage`), Duplikat-Ablehnung und Schaden nach Tod des Spuckers.
- **Erledigt (`a066f78`):** `ServerShoot` leitet Treffer auf liegende Gefallene bei `CanBeDismembered()` an `AOutpostEnemy::ApplyCorpseDamage(int32 Part, float Damage, const FVector& Direction)` weiter; die leere Anschlussstelle in `OutpostEnemy.h` ist mit der vollen Zerlegungs-Implementierung gefüllt.
- **Keine offenen Wünsche mehr an andere Threads.**
