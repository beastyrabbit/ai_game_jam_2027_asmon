# Testbericht – Bau und Test (`jam/bau`)

Messumgebung: Windows-Bau-PC, `UnrealEditor-Cmd.exe` mit `-nullrhi -nosound -unattended -nop4 -nosplash -SavedDirSuffix=...`, Priorität `BelowNormal`, Bau mit `-MaxParallelActions=14`. Alle Dateipfade relativ zum Repository bzw. Engine-Verzeichnis.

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
