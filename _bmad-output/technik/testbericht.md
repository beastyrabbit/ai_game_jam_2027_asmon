# Testbericht – Bau und Test (`jam/bau`)

Messumgebung: Windows-Bau-PC, `UnrealEditor-Cmd.exe` mit `-nullrhi -nosound -unattended -nop4 -nosplash -SavedDirSuffix=...`, Priorität `BelowNormal`, Bau mit `-MaxParallelActions=14`. Alle Dateipfade relativ zum Repository bzw. Engine-Verzeichnis.

---

## Stand `origin/jam/spiel` `74fdce4` (auf `jam/bau`: `37a2652`)

- **OutpostEditor Win64 Development:** grün (14,9 s nach 7 kleinen Korrekturen in `37a2652`: `class UOutpostInventoryComponent;` in `OutpostCharacter.h`, `FVector2D::Dist` -> `Distance` in `OutpostBoss.h:640`, `GetPlayerProgressForTests` -> `FindPlayerTags` in `OutpostLift.cpp:745,1163`, `OwnerSubsystem` -> `OwnerPtr` in `OutpostMenu.cpp:2257`, `RaeumerStartTime` -> `RaeumerPushStartTime` in `OutpostEvents.cpp:701`, `Floor->GetStaticMesh()` Zwischenvariable in `OutpostLiftTests.cpp:391`, `UOutpostItemDatabase` in `OutpostWeaponTests.cpp:206`).
- **Outpost Win64 Shipping:** grün (27,62 s Buildzeit, gesamt 32,0 s, Engine-Teile aus Cache).
- **Automatisierte Tests (89 Tests gesamt, 0 Abstürze):**
  - `Outpost.Save` getrennt gestartet (`-SavedDirSuffix=TestAuto74Save`): **kein Absturz mehr** (`OutpostSave.cpp:562` behoben!), scheiterte nur am `sounds.json`-LogError (`SpatialCompareFiles`).
  - 88 übrige Tests (`-SavedDirSuffix=TestAuto74`): **36 grün, 52 rot**.
  - **Aufschlüsselung der 53 roten Tests (inkl. `Outpost.Save`):**
    - **36 Tests** scheiterten **ausschließlich** an dem bekannten `sounds.json`-Fehler beim Welt-/Subsystem-Start (`LogJson: JsonObjectToUStruct - Missing JSON value named SpatialCompareFiles` / `OutpostSoundCueConfig property Cues`), alle eigenen Prüfungen liefen sauber durch.
    - **1 Test** (`Outpost.Audio.CatalogFilesAndBudget`) prüft `sounds.json` direkt und schlug an derselben Ursache fehl.
    - **16 weitere Tests** hatten eigene fachliche Fehler (davon 1 `Ensure` aus unserer eigenen Test-Korrektur in `OutpostWeaponTests.cpp:206`, das wir direkt im nächsten Commit beheben).

### Alle Testergebnisse (`74fdce4` / `37a2652`)

Legende: `grün` = bestanden, `rot (nur sounds.json)` = eigene Assertions bestanden, nur `LogJson` aus `sounds.json`, `**rot**` = eigener Fehler (Details unten).

| Test | Ergebnis |
|---|---|
| `Outpost.AI.GroupCapFlankingAndStealth` | rot (nur `sounds.json`) |
| `Outpost.AI.NavMeshPathsInGraybox` | **rot** |
| `Outpost.AI.RulesSleepLeashSlotsStuck` | grün |
| `Outpost.AI.ShepherdCapsuleAndDismember` | rot (nur `sounds.json`) |
| `Outpost.AI.ShooterCoverAndReposition` | rot (nur `sounds.json`) |
| `Outpost.Attack.DataAndShapes` | grün |
| `Outpost.Attack.Simulated150msLatencyLateWarningAndFallback` | rot (nur `sounds.json`) |
| `Outpost.Attack.SpitterAndDataOnlyFifthForm` | rot (nur `sounds.json`) |
| `Outpost.Audio.AmbientZonesEnemyCuesAndDirections` | grün |
| `Outpost.Audio.CatalogFilesAndBudget` | **rot** (`sounds.json`) |
| `Outpost.Audio.VoiceLimitingOcclusionAndSettings` | grün |
| `Outpost.Boss.AttacksFullWarningTime` | rot (nur `sounds.json`) |
| `Outpost.Boss.BroodMotherBreakablePartsAndEggs` | rot (nur `sounds.json`) |
| `Outpost.Boss.BroodMotherPhase1AttacksAndScreamCover` | rot (nur `sounds.json`) |
| `Outpost.Boss.BroodMotherScalingCeilingFallAndReset` | **rot** |
| `Outpost.Boss.DataJsonStrict` | grün |
| `Outpost.Boss.PorterAlwaysTerminatesAndAntiPin` | rot (nur `sounds.json`) |
| `Outpost.Boss.PorterFrontVsRearDamage` | rot (nur `sounds.json`) |
| `Outpost.Boss.PorterPillarStunOnlyOnCharge` | rot (nur `sounds.json`) |
| `Outpost.Boss.PorterResetOnPlayerDeath` | rot (nur `sounds.json`) |
| `Outpost.Character.MoveForwardFollowsView` | grün |
| `Outpost.Data.GrayboxJson` | grün |
| `Outpost.Data.WeaponsAndEnemiesJson` | grün |
| `Outpost.DemoHud.ConfigAndFormatting` | grün |
| `Outpost.DemoHud.InteractPromptAndBindings` | rot (nur `sounds.json`) |
| `Outpost.DemoHud.PerPlayerEndingAndSubtitles` | grün |
| `Outpost.Dialog.RulesAndSubtitles` | **rot** |
| `Outpost.Events.BodenBrechen` | rot (nur `sounds.json`) |
| `Outpost.Events.HatchClearsCharacterBeforeCollision` | rot (nur `sounds.json`) |
| `Outpost.Events.LukeOeffnen` | grün |
| `Outpost.Events.RaeumerDoesNotTrapBetweenWallAndBlade` | rot (nur `sounds.json`) |
| `Outpost.Events.RaeumerSchieben` | grün |
| `Outpost.Events.UhrUndGlocke` | grün |
| `Outpost.Graybox.GateTrappedCharacter` | rot (nur `sounds.json`) |
| `Outpost.Graybox.StartupMatchesFile` | rot (nur `sounds.json`) |
| `Outpost.Hud.ConfigAndLocalization` | grün |
| `Outpost.Hud.LayoutResolutions` | grün |
| `Outpost.Hud.RulesAmmoGhost` | grün |
| `Outpost.InputRouter.ChordsTapHoldSticksAndReset` | grün |
| `Outpost.InputRouter.ControllerSprintCrouchAndReverseChord` | grün |
| `Outpost.Inventory.DatabaseAndWeightRules` | rot (nur `sounds.json`) |
| `Outpost.Inventory.GridBoxesEquipAndMods` | rot (nur `sounds.json`) |
| `Outpost.Inventory.SoulLootShredAndAntiCheat` | rot (nur `sounds.json`) |
| `Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` | rot (nur `sounds.json`) |
| `Outpost.InventoryUi.ConfigAssetsAndBudget` | grün |
| `Outpost.InventoryUi.ControllerGridAndServerRequests` | rot (nur `sounds.json`) |
| `Outpost.InventoryUi.LayoutCenterClearAndPersistence` | grün |
| `Outpost.JamRules.NoForbiddenDemoWording` | grün |
| `Outpost.Lift.PathDoorInvariantsAndFloorZone` | rot (nur `sounds.json`) |
| `Outpost.Lift.RealWorldRideShaftRecoveryEvictAndPerPlayer` | **rot** |
| `Outpost.Lift.SoloStragglersCompanionsAndRecovery` | **rot** |
| `Outpost.Lift.TwoGroupsConcurrentIsolation` | rot (nur `sounds.json`) |
| `Outpost.Map.ConfigAndCoords` | grün |
| `Outpost.Map.GrayboxFloorTransitions` | rot (nur `sounds.json`) |
| `Outpost.Menu.ConfigAssetsAndLocalization` | grün |
| `Outpost.Menu.LayoutResolutions` | grün |
| `Outpost.Menu.PendulumAndReducedMotion` | grün |
| `Outpost.Menu.SessionOverlayAndNewControls` | rot (nur `sounds.json`) |
| `Outpost.Menu.SettingsPersistenceAndConflicts` | grün |
| `Outpost.Menu.UnstuckServerValidation` | grün |
| `Outpost.Npc.CourtyardStatesAndAntiSteal` | **rot** |
| `Outpost.Npc.DataAndRules` | rot (nur `sounds.json`) |
| `Outpost.Npc.Timelapse30Minutes` | **rot** |
| `Outpost.PlaytestBot.DeterministicConfigAndCliParsing` | **rot** |
| `Outpost.PlaytestBot.HeadlessWorldRealInputSmoke` | rot (nur `sounds.json`) |
| `Outpost.PlaytestBot.InputRouterGenuineControls` | grün |
| `Outpost.PlaytestBot.MidRunSaveReloadFlow` | **rot** |
| `Outpost.PlaytestBot.ReportSerializationAndFiles` | grün |
| `Outpost.Quest.CoreEndToEnd` | **rot** |
| `Outpost.Quest.DataValidation` | rot (nur `sounds.json`) |
| `Outpost.Quest.MultiplayerAndPersistence` | rot (nur `sounds.json`) |
| `Outpost.Quest.QuestbookAndTracking` | **rot** |
| `Outpost.Quest.ReviewRegressions` | **rot** |
| `Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns` | **rot** |
| `Outpost.Quest.SaveAndFreshReloadEveryStep` | rot (nur `sounds.json`) |
| `Outpost.Quest.SaveAndWorldRestore` | **rot** |
| `Outpost.QuestUi.ConfigAndAssets` | grün |
| `Outpost.QuestUi.GadgetsVisibilityRules` | grün |
| `Outpost.QuestUi.RegionBannerAndMapTargets` | **rot** |
| `Outpost.QuestUi.TrackReplaceAndControllerViewSplit` | grün |
| `Outpost.Save.ProfilesBackupAndRedaction` | rot (nur `sounds.json`, kein Absturz mehr) |
| `Outpost.Scene.CountsAndModels` | grün |
| `Outpost.Scene.RulesLodDoorsAndFallback` | rot (nur `sounds.json`) |
| `Outpost.Session.OfflineFallbackAndReconnect` | rot (nur `sounds.json`) |
| `Outpost.Session.ServerAuthGateAndDuplicateReject` | rot (nur `sounds.json`) |
| `Outpost.Weapons.FireRateFrameRateIndependent` | grün |
| `Outpost.Weapons.InventoryEquippedWeaponResolution` | grün |
| `Outpost.Weapons.ReloadValidationPistolMagAimSensAndMeleeBite` | **rot** (Ensure in Test-Fix `37a2652`) |
| `Outpost.Weapons.TimeToKill` | grün |

### Eigene Fehler im Detail (`74fdce4` / `37a2652`)

1. **`Outpost.Audio.CatalogFilesAndBudget` (+ 36 Folgefehler in weltbasierten Tests)**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostAudioTests.cpp:44, 49, 102–105, 108`
   - Meldung: `LogJson: JsonObjectToUStruct - Missing JSON value named SpatialCompareFiles` / `Unable to import Array element 2 for property Cues` (wird laut Main bereits auf `jam/menue` behoben).

2. **`Outpost.AI.NavMeshPathsInGraybox`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNavigationTests.cpp:362`, `:380`
   - Meldungen:
     - `Expected 'Galerie: all 10 active runners descended ramps to the player' to be 10, but it was 5.` / `worst stall 34.75s <= 5.0s`
     - `Expected 'Wurzelschacht: all 10 active runners climbed spiral to Schleuse' to be 10, but it was 7.` / `worst stall 37.50s <= 5.0s`
   - Hinweis: Hof-Teil war diesmal grün; Galerie und Wurzelschacht liefen gegen die lokalen importierten Welt-Kollisionskörper.

3. **`Outpost.Boss.BroodMotherScalingCeilingFallAndReset`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostBossTests.cpp:863`
   - Meldung: `Expected 'Data-enabled Phase 2 activates automatically at 45% HP' to be true.`

4. **`Outpost.Dialog.RulesAndSubtitles`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:253`
   - Meldung: `Expected 'Non-expired replicated dialog shown to late joiner' to be true.`

5. **`Outpost.Lift.RealWorldRideShaftRecoveryEvictAndPerPlayer`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostLiftTests.cpp:467`
   - Meldung: `Expected 'Rider rode upward with moving cabin (StartZ=-2500 MidRiderZ=-2500 MidCabinZ=-764)' to be true.`

6. **`Outpost.Lift.SoloStragglersCompanionsAndRecovery`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostLiftTests.cpp:238`
   - Meldung: `Expected 'Companion was automatically boarded into cabin before departure' to be true.`

7. **`Outpost.Npc.CourtyardStatesAndAntiSteal`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNpcTests.cpp:219`
   - Meldung: `Expected 'Shared player+NPC kill counts fully for player' to be 1, but it was 0.`

8. **`Outpost.Npc.Timelapse30Minutes`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNpcTests.cpp:258`, `:261`, `:266`
   - Meldungen: `10085 wall penetration(s) detected` (`Zero wall penetrations in 30 minutes`), `Expected 'Patrols fought and killed injected enemies' to be true.`

9. **`Outpost.PlaytestBot.DeterministicConfigAndCliParsing`**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostPlaytestBotTests.cpp:58`
   - Meldung: `CLI variant alias schlecht -> PoorPlayer: The two values are not equal.`

10. **`Outpost.PlaytestBot.MidRunSaveReloadFlow`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostPlaytestBotTests.cpp:416`, `:425`
    - Meldungen: `Expected 'Mid-run save/reload triggered after genuine objective completion' to be true.`, `Expected 'One mid-run reload record captured' to be 1, but it was 0.`

11. **`Outpost.Quest.CoreEndToEnd`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:303`
    - Meldung: `Expected 'Core automated playthrough completed cleanly (stuck=None/None reason=Pending ending never activated (waiting for dialog 'H9-14'))' to be true.`

12. **`Outpost.Quest.QuestbookAndTracking`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:1138`
    - Meldung: `Expected 'Intentionally empty tracking list stayed empty after reload (Finding 13)' to be 0, but it was 1.`

13. **`Outpost.Quest.ReviewRegressions`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:926`, `:932`
    - Meldungen: `Active wave is in Stage 2 before forced failure` (war 0), `Retry resumed at Stage 2 checkpoint without re-waiting on Patience` (war 0).

14. **`Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:1549, 1554, 1557, 1567, 1570, 1571, 1584`
    - Meldungen: `Normal grant rejected when bag is full` (war 135 statt 0), `H1 weapon rack interact succeeds even with full bag`, `H1 rifle rack granted AND equipped karabiner`, `H7 Patience handover succeeds even with full bag`, `H7 shrine granted AND equipped patience`, `Patience unlocked flag set on character`, `Displaced karabiner preserved in bag overflow (never lost)`.

15. **`Outpost.Quest.SaveAndWorldRestore`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:702`
    - Meldung: `Expected 'Active main weapon exists in inventory' to be not null.` (Folge des neuen Pistolen-Starts ohne Hauptwaffe).

16. **`Outpost.QuestUi.RegionBannerAndMapTargets`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestUiTests.cpp:141`
    - Meldung: `Expected 'Banner alpha is positive when visible' to be true.`

17. **`Outpost.Weapons.ReloadValidationPistolMagAimSensAndMeleeBite`**
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostWeaponTests.cpp:206`
    - Meldung: `Ensure condition failed: Object None of class /Script/Outpost.OutpostItemDatabase with ClassWithin of /Script/Engine.GameInstance was created in invalid Outer /Script/CoreUObject.Package!` (Folge unseres schnellen Kompilier-Fixes in `37a2652` ohne `UGameInstance`-Outer; wird direkt auf `jam/bau` korrigiert).

---

## Stand `origin/jam/spiel` `8d7fb00` (auf `jam/bau`: `f30e152`)

- **OutpostEditor Win64 Development:** grün (12,7 s nach 5 kleinen Korrekturen in `f30e152`: `#include "OutpostPlayerState.h"` entfernt in `OutpostHud.cpp:39` und `OutpostQuestUi.cpp:29`, `FindItem` -> `FindItemById` und Scope von `AttackerChar` in `OutpostEnemy.cpp:778–810`, ungenutztes `bEndingVisible`/`EndingButtonChoice` entfernt und `mutable SelectedEntryId` in `OutpostQuestUi.cpp:625,1083`).
- **Outpost Win64 Shipping:** grün (27,81 s Buildzeit, gesamt ~33 s, Engine-Teile aus Cache).
- **Automatisierte Tests (67 Tests gesamt):**
  - 66 Tests außerhalb `Outpost.Save` ausgeführt (`-SavedDirSuffix=TestAuto8d`, 55,7 s): **52 grün, 14 rot**.
  - `Outpost.Save` getrennt gestartet (`-SavedDirSuffix=TestAuto8dSave`): **Absturz (Exit 3)** in `Outpost.Save.ProfilesBackupAndRedaction` (weiterhin `OutpostSave.cpp:562`).
- **Selbstlauf Kernkarte, Quest H1 per Konsole und 10 Spielbilder:** folgen im nächsten Schritt (Bericht vorab gepusht).

### Alle Testergebnisse (`8d7fb00` / `f30e152`)

| Test | Ergebnis |
|---|---|
| `Outpost.AI.GroupCapFlankingAndStealth` | grün |
| `Outpost.AI.NavMeshPathsInGraybox` | **rot** |
| `Outpost.AI.RulesSleepLeashSlotsStuck` | grün |
| `Outpost.AI.ShepherdCapsuleAndDismember` | grün |
| `Outpost.AI.ShooterCoverAndReposition` | grün |
| `Outpost.Attack.DataAndShapes` | grün |
| `Outpost.Attack.Simulated150msLatencyLateWarningAndFallback` | grün |
| `Outpost.Attack.SpitterAndDataOnlyFifthForm` | grün |
| `Outpost.Character.MoveForwardFollowsView` | grün |
| `Outpost.Data.GrayboxJson` | grün |
| `Outpost.Data.WeaponsAndEnemiesJson` | grün |
| `Outpost.DemoHud.ConfigAndFormatting` | grün |
| `Outpost.DemoHud.InteractPromptAndBindings` | grün |
| `Outpost.DemoHud.PerPlayerEndingAndSubtitles` | grün |
| `Outpost.Dialog.RulesAndSubtitles` | **rot** |
| `Outpost.Events.BodenBrechen` | grün |
| `Outpost.Events.HatchClearsCharacterBeforeCollision` | grün |
| `Outpost.Events.LukeOeffnen` | grün |
| `Outpost.Events.RaeumerDoesNotTrapBetweenWallAndBlade` | grün |
| `Outpost.Events.RaeumerSchieben` | grün |
| `Outpost.Events.UhrUndGlocke` | grün |
| `Outpost.Graybox.GateTrappedCharacter` | grün |
| `Outpost.Graybox.StartupMatchesFile` | grün |
| `Outpost.Hud.ConfigAndLocalization` | grün |
| `Outpost.Hud.LayoutResolutions` | grün |
| `Outpost.Hud.RulesAmmoGhost` | grün |
| `Outpost.InputRouter.ChordsTapHoldSticksAndReset` | **rot** |
| `Outpost.Inventory.DatabaseAndWeightRules` | grün |
| `Outpost.Inventory.GridBoxesEquipAndMods` | grün |
| `Outpost.Inventory.SoulLootShredAndAntiCheat` | grün |
| `Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` | **rot** |
| `Outpost.InventoryUi.ConfigAssetsAndBudget` | **rot** |
| `Outpost.InventoryUi.ControllerGridAndServerRequests` | **rot** |
| `Outpost.InventoryUi.LayoutCenterClearAndPersistence` | grün |
| `Outpost.JamRules.NoForbiddenDemoWording` | grün |
| `Outpost.Lift.PathDoorInvariantsAndFloorZone` | grün |
| `Outpost.Lift.SoloStragglersCompanionsAndRecovery` | **rot** |
| `Outpost.Lift.TwoGroupsConcurrentIsolation` | grün |
| `Outpost.Map.ConfigAndCoords` | grün |
| `Outpost.Map.GrayboxFloorTransitions` | grün |
| `Outpost.Menu.ConfigAssetsAndLocalization` | **rot** |
| `Outpost.Menu.LayoutResolutions` | grün |
| `Outpost.Menu.PendulumAndReducedMotion` | grün |
| `Outpost.Menu.SessionOverlayAndNewControls` | grün |
| `Outpost.Menu.SettingsPersistenceAndConflicts` | grün |
| `Outpost.Menu.UnstuckServerValidation` | grün |
| `Outpost.Npc.CourtyardStatesAndAntiSteal` | **rot** |
| `Outpost.Npc.DataAndRules` | grün |
| `Outpost.Npc.Timelapse30Minutes` | **rot** |
| `Outpost.Quest.CoreEndToEnd` | **rot** |
| `Outpost.Quest.DataValidation` | grün |
| `Outpost.Quest.MultiplayerAndPersistence` | grün |
| `Outpost.Quest.QuestbookAndTracking` | **rot** |
| `Outpost.Quest.ReviewRegressions` | **rot** |
| `Outpost.Quest.SaveAndFreshReloadEveryStep` | grün |
| `Outpost.Quest.SaveAndWorldRestore` | grün |
| `Outpost.QuestUi.ConfigAndAssets` | grün |
| `Outpost.QuestUi.GadgetsVisibilityRules` | grün |
| `Outpost.QuestUi.RegionBannerAndMapTargets` | **rot** |
| `Outpost.QuestUi.TrackReplaceAndControllerViewSplit` | grün |
| `Outpost.Save.ProfilesBackupAndRedaction` | **Absturz (Exit 3)** |
| `Outpost.Scene.CountsAndModels` | grün |
| `Outpost.Scene.RulesLodDoorsAndFallback` | grün |
| `Outpost.Session.OfflineFallbackAndReconnect` | grün |
| `Outpost.Session.ServerAuthGateAndDuplicateReject` | grün |
| `Outpost.Weapons.FireRateFrameRateIndependent` | grün |
| `Outpost.Weapons.TimeToKill` | grün |

### Rote Tests und Absturz im Detail (`8d7fb00` / `f30e152`)

1. **`Outpost.Save.ProfilesBackupAndRedaction` – Absturz (Exit 3)**
   - Datei / Zeile: `game/Source/Outpost/OutpostSave.cpp:562`, aufgerufen aus `game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp:136`
   - Meldung: `Assertion failed: false [Engine/Source/Runtime/Core/Private/UObject/UnrealNames.cpp:3290] FName's 1023 max length exceeded. Got 1599360845 characters excluding null-terminator`
   - Aufrufstapel identisch zu `ca63b4d` / `3680ad6` (`FNameHelper::FindOrStoreString` <- `FName::FName` <- `StaticFindFirstObject` <- `UClass::TryFindTypeSlow` <- `UGameplayStatics::LoadGameFromMemory` <- `UOutpostSaveSubsystem::LoadProfile` <- `FOutpostSaveProfilesBackupAndRedactionTest::RunTest`).

2. **`Outpost.AI.NavMeshPathsInGraybox` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNavigationTests.cpp:306`
   - Meldungen:
     - `Expected 'Hof: all 10 active runners reached the player' to be 10, but it was 9.`
     - `Expected 'Hof: worst stall 34.80s <= 5.0s' to be true.`

3. **`Outpost.Dialog.RulesAndSubtitles` – rot** *(neu)*
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:252`
   - Meldung: `Expected 'Non-expired replicated dialog shown to late joiner' to be true.`

4. **`Outpost.InputRouter.ChordsTapHoldSticksAndReset` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInputRouterTests.cpp:107`
   - Meldung: `Expected 'MoveStick X stays zero' to be true.`

5. **`Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` – rot**
   - Meldung: `LogTemp: outpost inventory: quarantined corrupt server player profile (Save file truncated (smaller than header)) [log]` (LogError im Produktionscode ohne `AddExpectedError` im Test).

6. **`Outpost.InventoryUi.ConfigAssetsAndBudget` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInventoryUiTests.cpp:212`, `:213`
   - Meldungen:
     - `Expected 'DE Character' to be "Figur", but it was "Character".`
     - `Expected 'DE RaiseSoul' to be "Seele erhöhen", but it was "Raise soul".`

7. **`Outpost.InventoryUi.ControllerGridAndServerRequests` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInventoryUiTests.cpp:321`, `:324`, `:326`, `:327`, `:330`
   - Meldungen:
     - `Expected 'initial effective width = 4' to be 4, but it was 2.`
     - `Expected 'initial effective height = 2' to be 2, but it was 4.`
     - `Expected 'rotated flag toggled' to be true.`
     - `Expected 'rotated width = 2' to be 2, but it was 4.`
     - `Expected 'rotated height = 4' to be 4, but it was 2.`

8. **`Outpost.Lift.SoloStragglersCompanionsAndRecovery` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostLiftTests.cpp:231`
   - Meldung: `Expected 'Companion was automatically boarded into cabin before departure' to be true.`

9. **`Outpost.Menu.ConfigAssetsAndLocalization` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostMenuTests.cpp:208`, `:209`
   - Meldungen:
     - `Expected 'DE Play' to be "Spielen", but it was "Play".`
     - `Expected 'DE Unstuck' to be "Feststecken lösen", but it was "Unstuck".`

10. **`Outpost.Npc.CourtyardStatesAndAntiSteal` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNpcTests.cpp:219`
    - Meldung: `Expected 'Shared player+NPC kill counts fully for player' to be 1, but it was 0.`

11. **`Outpost.Npc.Timelapse30Minutes` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNpcTests.cpp:258`, `:261`, `:266`
    - Meldungen:
      - `Expected '30-minute timelapse passed (10085 wall penetration(s) detected)' to be true.`
      - `Expected 'Zero wall penetrations in 30 minutes' to be 0, but it was 10085.`
      - `Expected 'Patrols fought and killed injected enemies' to be true.`

12. **`Outpost.Quest.CoreEndToEnd` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:302`
    - Meldung: `Expected 'Core automated playthrough completed cleanly (stuck=None/None reason=Pending ending never activated (waiting for dialog 'H9-14'))' to be true.`

13. **`Outpost.Quest.QuestbookAndTracking` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:1137`
    - Meldung: `Expected 'Intentionally empty tracking list stayed empty after reload (Finding 13)' to be 0, but it was 1.`

14. **`Outpost.Quest.ReviewRegressions` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestTests.cpp:925`, `:934`
    - Meldungen:
      - `Expected 'Active wave is in Stage 2 before forced failure' to be 2, but it was 0.`
      - `Expected 'Retry resumed at Stage 2 checkpoint without re-waiting on Patience' to be 2, but it was 0.`

15. **`Outpost.QuestUi.RegionBannerAndMapTargets` – rot** *(neu)*
    - Datei / Zeile: `game/Source/Outpost/Tests/OutpostQuestUiTests.cpp:141`
    - Meldung: `Expected 'Banner alpha is positive when visible' to be true.`

---

## Stand `origin/jam/spiel` `ca63b4d` (auf `jam/bau`: `2aeb47e`)

- **OutpostEditor Win64 Development:** grün (13 s nach 3 kleinen Korrekturen in `2aeb47e`: `OutpostInventoryUi.cpp:429`, `OutpostMenu.cpp:2907`, `OutpostSettings.cpp:453`).
- **Outpost Win64 Shipping:** grün (27,34 s Buildzeit, gesamt 32 s, Engine-Teile aus Cache).
- **Automatisierte Tests:** 41 Tests außerhalb `Outpost.Save` ausgeführt (`-SavedDirSuffix=TestAutoCa`): **34 grün, 7 rot**. `Outpost.Save` getrennt gestartet: **Absturz (Exit 3)** in `Outpost.Save.ProfilesBackupAndRedaction` (identisch zu `3680ad6`).
- **60-s-Selbstlauf Kernkarte (`Spawn 1`, `-SavedDirSuffix=TestAutopilotCa`):** grün, 60 s ohne Absturz, `kills 24`, `enemies 18 of 42 (awake 3)`, `avg tick 2,7–4,1 ms`, `p99 4,5–5,9 ms`, `worst tick 7,2–10,5 ms` (Startphase 49,7 ms). Echte SaveGames vorher 0, nachher 0. Hinweis im Log: `spitter`, `shepherd`, `porter` fehlten in `enemies.json` dieses Stands (Fallback auf `runner_old`).

### Alle Testergebnisse (`ca63b4d` / `2aeb47e`)

| Test | Ergebnis |
|---|---|
| `Outpost.AI.NavMeshPathsInGraybox` | **rot** |
| `Outpost.AI.RulesSleepLeashSlotsStuck` | grün |
| `Outpost.Character.MoveForwardFollowsView` | grün |
| `Outpost.Data.GrayboxJson` | grün |
| `Outpost.Data.WeaponsAndEnemiesJson` | grün |
| `Outpost.Events.BodenBrechen` | grün |
| `Outpost.Events.HatchClearsCharacterBeforeCollision` | grün |
| `Outpost.Events.LukeOeffnen` | grün |
| `Outpost.Events.RaeumerDoesNotTrapBetweenWallAndBlade` | grün |
| `Outpost.Events.RaeumerSchieben` | grün |
| `Outpost.Events.UhrUndGlocke` | grün |
| `Outpost.Graybox.GateTrappedCharacter` | grün |
| `Outpost.Graybox.StartupMatchesFile` | grün |
| `Outpost.Hud.ConfigAndLocalization` | grün |
| `Outpost.Hud.LayoutResolutions` | grün |
| `Outpost.Hud.RulesAmmoGhost` | grün |
| `Outpost.InputRouter.ChordsTapHoldSticksAndReset` | **rot** |
| `Outpost.Inventory.DatabaseAndWeightRules` | grün |
| `Outpost.Inventory.GridBoxesEquipAndMods` | grün |
| `Outpost.Inventory.SoulLootShredAndAntiCheat` | grün |
| `Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` | **rot** |
| `Outpost.InventoryUi.ConfigAssetsAndBudget` | **rot** |
| `Outpost.InventoryUi.ControllerGridAndServerRequests` | **rot** |
| `Outpost.InventoryUi.LayoutCenterClearAndPersistence` | grün |
| `Outpost.Lift.PathDoorInvariantsAndFloorZone` | grün |
| `Outpost.Lift.SoloStragglersCompanionsAndRecovery` | **rot** |
| `Outpost.Lift.TwoGroupsConcurrentIsolation` | grün |
| `Outpost.Map.ConfigAndCoords` | grün |
| `Outpost.Map.GrayboxFloorTransitions` | grün |
| `Outpost.Menu.ConfigAssetsAndLocalization` | **rot** |
| `Outpost.Menu.LayoutResolutions` | grün |
| `Outpost.Menu.PendulumAndReducedMotion` | grün |
| `Outpost.Menu.SessionOverlayAndNewControls` | grün |
| `Outpost.Menu.SettingsPersistenceAndConflicts` | grün |
| `Outpost.Menu.UnstuckServerValidation` | grün |
| `Outpost.Save.ProfilesBackupAndRedaction` | **Absturz (Exit 3)** |
| `Outpost.Scene.CountsAndModels` | grün |
| `Outpost.Scene.RulesLodDoorsAndFallback` | grün |
| `Outpost.Session.OfflineFallbackAndReconnect` | grün |
| `Outpost.Session.ServerAuthGateAndDuplicateReject` | grün |
| `Outpost.Weapons.FireRateFrameRateIndependent` | grün |
| `Outpost.Weapons.TimeToKill` | grün |

### Rote Tests und Absturz im Detail (`ca63b4d` / `2aeb47e`)

1. **`Outpost.Save.ProfilesBackupAndRedaction` – Absturz (Exit 3)**
   - Datei / Zeile: `game/Source/Outpost/OutpostSave.cpp:562`, aufgerufen aus `game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp:136`
   - Meldung:
     ```text
     Assertion failed: false [File:Engine/Source/Runtime/Core/Private/UObject/UnrealNames.cpp] [Line: 3290]
     FName's 1023 max length exceeded. Got 1599360845 characters excluding null-terminator
     ```
   - Aufrufstapel:
     ```text
     UnrealEditor-Core.dll!FDebug::CheckVerifyFailedImpl2() [Engine/Source/Runtime/Core/Private/Misc/AssertionMacros.cpp:796]
     UnrealEditor-Core.dll!FNameHelper::FindOrStoreString() [Engine/Source/Runtime/Core/Private/UObject/UnrealNames.cpp:3289]
     UnrealEditor-Core.dll!FNameHelper::MakeWithInternalNumber() [Engine/Source/Runtime/Core/Private/UObject/UnrealNames.cpp:3095]
     UnrealEditor-Core.dll!FName::FName() [Engine/Source/Runtime/Core/Private/UObject/UnrealNames.cpp:3449]
     UnrealEditor-CoreUObject.dll!StaticFindFirstObject() [Engine/Source/Runtime/CoreUObject/Private/UObject/UObjectGlobals.cpp:766]
     UnrealEditor-CoreUObject.dll!UClass::TryFindTypeSlow() [Engine/Source/Runtime/CoreUObject/Private/UObject/Class.cpp:7315]
     UnrealEditor-Engine.dll!UGameplayStatics::LoadGameFromMemory() [Engine/Source/Runtime/Engine/Private/GameplayStatics.cpp:2301]
     UnrealEditor-Outpost.dll!UOutpostSaveSubsystem::LoadProfile() [game/Source/Outpost/OutpostSave.cpp:562]
     UnrealEditor-Outpost.dll!FOutpostSaveProfilesBackupAndRedactionTest::RunTest() [game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp:136]
     UnrealEditor-Core.dll!FAutomationTestFramework::InternalStartTest() [Engine/Source/Runtime/Core/Private/Misc/AutomationTest.cpp:1449]
     UnrealEditor-Core.dll!FAutomationTestFramework::StartTestByName() [Engine/Source/Runtime/Core/Private/Misc/AutomationTest.cpp:659]
     ```
   - Ursache: Beschädigte Nutzdaten in einem SaveGame-Puffer werden direkt an `UGameplayStatics::LoadGameFromMemory()` übergeben; Unreal interpretiert zufällige Bytes als Stringlänge für `SaveGameClassName` und triggert das harte `FName`-Längen-Assert (Prozessabbruch statt Rückgabe `nullptr`).

2. **`Outpost.AI.NavMeshPathsInGraybox` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostNavigationTests.cpp:306`
   - Meldungen:
     - `Expected 'Hof: all 10 active runners reached the player' to be 10, but it was 9.`
     - `Expected 'Hof: worst stall 34.80s <= 5.0s' to be true.`
   - Hinweis: Tritt auf, seit die echten importierten Weltmodelle (inkl. Hof-Kollisionskörper) im lokalen `Content`-Ordner liegen und von `OutpostScene` geladen werden.

3. **`Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` – rot**
   - Meldung:
     - `LogTemp: outpost inventory: quarantined corrupt server player profile (Save file truncated (smaller than header)) [log]`
   - Ursache: Der Test prüft korrektes Quarantänisieren einer abgeschnittenen Datei, aber der Produktionscode loggt dies als `Error` ohne passendes `AddExpectedError` im Test (oder Warnstufe statt Error).

4. **`Outpost.InputRouter.ChordsTapHoldSticksAndReset` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInputRouterTests.cpp:107`
   - Meldung: `Expected 'MoveStick X stays zero' to be true.`

5. **`Outpost.InventoryUi.ConfigAssetsAndBudget` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInventoryUiTests.cpp:212`, `:213`
   - Meldungen:
     - `Expected 'DE Character' to be "Figur", but it was "Character".`
     - `Expected 'DE RaiseSoul' to be "Seele erhöhen", but it was "Raise soul".`

6. **`Outpost.InventoryUi.ControllerGridAndServerRequests` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostInventoryUiTests.cpp:321`, `:324`, `:326`, `:327`, `:330`
   - Meldungen:
     - `Expected 'initial effective width = 4' to be 4, but it was 2.`
     - `Expected 'initial effective height = 2' to be 2, but it was 4.`
     - `Expected 'rotated flag toggled' to be true.`
     - `Expected 'rotated width = 2' to be 2, but it was 4.`
     - `Expected 'rotated height = 4' to be 4, but it was 2.`

7. **`Outpost.Lift.SoloStragglersCompanionsAndRecovery` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostLiftTests.cpp:231`
   - Meldung: `Expected 'Companion was automatically boarded into cabin before departure' to be true.`

8. **`Outpost.Menu.ConfigAssetsAndLocalization` – rot**
   - Datei / Zeile: `game/Source/Outpost/Tests/OutpostMenuTests.cpp:208`, `:209`
   - Meldungen:
     - `Expected 'DE Play' to be "Spielen", but it was "Play".`
     - `Expected 'DE Unstuck' to be "Feststecken lösen", but it was "Unstuck".`

---

## Stand `origin/jam/spiel` `3680ad6` (auf `jam/bau`: `65d0c98`)

- **OutpostEditor Win64 Development:** grün (17 s, ohne Fehler im ersten Anlauf).
- **Outpost Win64 Shipping:** grün (13 min 09 s, erster voller Shipping-Bau inkl. 606 Engine-Objekte).
- **Automatisierte Tests (`RunTests Outpost`, `-SavedDirSuffix=TestAuto`):** 21 Tests abgeschlossen (**19 grün, 2 rot**), danach **Absturz (Exit 3)** bei Test #22 (`Outpost.Save.ProfilesBackupAndRedaction`), sodass die nachfolgenden Tests (`Outpost.Scene.*`, `Outpost.Session.*`, `Outpost.Weapons.*`) in diesem Lauf nicht mehr erreicht wurden.
- **60-s-Selbstlauf Kernkarte (`-SavedDirSuffix=TestAutopilot`):** grün, 60 s ohne Absturz, `avg tick 0,9–1,0 ms`, echte SaveGames vorher 0, nachher 0.

### Alle Testergebnisse (`3680ad6` / `65d0c98`)

| Test | Ergebnis |
|---|---|
| `Outpost.AI.NavMeshPathsInGraybox` | **rot** (`OutpostNavigationTests.cpp:306`: 9 von 10 Läufern, `worst stall 34.80s <= 5.0s`) |
| `Outpost.AI.RulesSleepLeashSlotsStuck` | grün |
| `Outpost.Data.GrayboxJson` | grün |
| `Outpost.Data.WeaponsAndEnemiesJson` | grün |
| `Outpost.Events.BodenBrechen` | grün |
| `Outpost.Events.HatchClearsCharacterBeforeCollision` | grün |
| `Outpost.Events.LukeOeffnen` | grün |
| `Outpost.Events.RaeumerDoesNotTrapBetweenWallAndBlade` | grün |
| `Outpost.Events.RaeumerSchieben` | grün |
| `Outpost.Events.UhrUndGlocke` | grün |
| `Outpost.Graybox.GateTrappedCharacter` | grün |
| `Outpost.Graybox.StartupMatchesFile` | grün |
| `Outpost.Hud.ConfigAndLocalization` | grün |
| `Outpost.Hud.LayoutResolutions` | grün |
| `Outpost.Hud.RulesAmmoGhost` | grün |
| `Outpost.Inventory.DatabaseAndWeightRules` | grün |
| `Outpost.Inventory.GridBoxesEquipAndMods` | grün |
| `Outpost.Inventory.SoulLootShredAndAntiCheat` | grün |
| `Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` | **rot** (`LogTemp: Error: outpost inventory: quarantined corrupt server player profile (Save file truncated (smaller than header))`) |
| `Outpost.Map.ConfigAndCoords` | grün |
| `Outpost.Map.GrayboxFloorTransitions` | grün |
| `Outpost.Save.ProfilesBackupAndRedaction` | **Absturz (Exit 3)** (`OutpostSave.cpp:562` / `OutpostSaveSessionTests.cpp:136`, identischer Aufrufstapel wie oben) |
| `Outpost.Scene.*` / `Outpost.Session.*` / `Outpost.Weapons.*` | wegen Absturz nicht erreicht (im Lauf auf `ca63b4d` alle 6 grün) |
