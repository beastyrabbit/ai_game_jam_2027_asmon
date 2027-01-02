# Probebau auf macOS (UE 5.8)

Stand: 2027-01-02  
Basis-Zweig: `origin/jam/spiel` (`0b494ba`), Ziel-Zweig: `origin/jam/probebau` (Code-Stand `b340006`)  
Umgebung: macOS arm64, Unreal Engine 5.8.2 (Projekt benötigt 5.9), Apple Clang 21 / Xcode SDK 27.3.  
Alle 5.8- und Mac-Anpassungen erfolgten ausschließlich in einer externen Arbeitskopie außerhalb des Repos.

> Hinweis: Ein Probebau mit UE 5.8 ersetzt den Zielbau mit UE 5.9 auf dem Bau-PC nicht.

## 1. Build-Status je Ziel (`b340006`)

| Ziel | Modus | Kompiliert | Gelinkt | Hinweis |
| --- | --- | --- | --- | --- |
| `OutpostEditor Mac Development` | Unity (`-DisableAdaptiveUnity`) | Ja | Ja | `Result: Succeeded` |
| `OutpostEditor Mac Development` | No-Unity (`-DisableUnity`) | Ja | Ja | `Result: Succeeded` (80 Aktionen) |
| `Outpost Mac Shipping` | No-Unity (`-DisableUnity`) | Ja | Ja | Alle C++-Einheiten kompiliert und gelinkt (`Outpost-Mac-Shipping`, 156 MB); nur Mac-Post-Build (`ApplePostBuildSync` / `.app`-Finalisierung unter Xcode 27.3) schlägt fehl |

## 2. Echte Fehler im Projektcode (auf `origin/jam/probebau` behoben)

### 2.1 Compiler-, Linker- und Clang/LinuxServer-Fehler (`5e51ae8`–`827ac65`)

| Commit | Datei & Zeile | Ursache & Korrektur |
| --- | --- | --- |
| `5e51ae8` | `game/Source/Outpost/OutpostCharacter.h`, `OutpostCharacter.cpp` | Inline-`*_Implementation`-RPC-Test-Wrapper im Header unterdrückten UHT-Deklarationen in `.generated.h`; Definitionen in `.cpp` verlagert |
| `71f377a` | `game/Source/Outpost/OutpostAttack.cpp:704,920` | Ungültiges `TObjectPtr::IsValid()` durch `::IsValid(Ptr.Get())` ersetzt |
| `82323b0` | `game/Source/Outpost/OutpostPlaytestBot.cpp:1898` | `void`-Rückgabe von `GetConversationSnapshotForPlayer` negiert; stattdessen `!Snap.bInConversation` geprüft |
| `9af9c86` | `game/Source/Outpost/Tests/OutpostAudioTests.cpp`, `OutpostCharacterAnimTests.cpp` | Fehlendes `bIsShotVoice`-Feld in `FOutpostVoiceDescriptor`-Aggregat-Initialisierern ergänzt; nicht existierendes `#include "OutpostPlayerState.h"` entfernt |
| `827ac65` | `OutpostQuality.cpp:734`, `OutpostScene.h:37,545`, `OutpostEvents.cpp:1162`, `OutpostQuest.cpp:1545`, `OutpostScene.cpp:5432` | Windows-only `GDynamicRHIFailedToInitializeAdvancedPlatform` mit `#if PLATFORM_WINDOWS` geschützt; `/*.json` in Blockkommentar (`-Wcomment`) bereinigt; Einmal-`for (TActorIterator...)` mit direktem `return` (`-Wunreachable-code-loop-increment`) durch `if` ersetzt |

### 2.2 Laufzeit-Abstürze (`2d68006`–`b413108`)

| Commit | Datei & Zeile | Ursache & Korrektur |
| --- | --- | --- |
| `2d68006` | `game/Source/Outpost/OutpostEnemy.cpp` | `CreateDefaultSubobject<UPointLightComponent>` aus `BuildParts()` (`BeginPlay`) in den Konstruktor verschoben (Absturz bei jedem Gegner-Spawn) |
| `dfb17b1` | `game/Source/Outpost/OutpostBoss.cpp:1031` | `RefreshAmmoSupplyCrates()` direkt in `ConfigureForBoss()` aufgerufen (wurde bei leerem `PartMeshes` übersprungen) |
| `3170a32` | `game/Source/Outpost/OutpostMenu.cpp:4397` | `GIsAutomationTesting` in `ShouldAutoOpenMainMenu()` berücksichtigt |
| `0be21e6` | `game/Source/Outpost/OutpostQuest.cpp:7770` | `PlayersByKey.Find(PlayerKey)` statt `PlayersByKey[PlayerKey]` (`FindChecked`-Absturz) in `JumpToQuest()` |
| `6d64b2d` | `game/Source/Outpost/OutpostQuality.cpp:796` | Vor `RegisterConsoleCommand` prüfen, ob Befehl bereits existiert (verhinderte Double-Free/SIGBUS bei zwei `UGameInstance`-Instanzen) |
| `b413108` | `game/Source/Outpost/OutpostEnemy.cpp:4135` | `Parts.Num() <= AccessoryPart` in `AOutpostEnemy::Tick()` abgesichert (OOB-Absturz vor `BeginPlay`) |

### 2.3 Spiel-, KI-, Replikations- und Datenfehler aus den Tests (`2105ad7`–`b1f12a4`)

| Commit | Datei & Zeile | Ursache & Korrektur |
| --- | --- | --- |
| `2105ad7` | `game/Source/Outpost/OutpostCharacter.cpp:355` | `bHadEquippedMainWeapon = HasEquippedMainWeapon()` in `BeginPlay()` vor `SyncAmmoWithInventory()` gesetzt (verhinderte falschen Waffenwechsel + 120 ms Sperre beim Spawn) |
| `07b8cd8` | `game/Content/Data/quality.json` | Veraltete UE-5.7+-CVar `r.TranslucencyLightingVolumeDim` auf `r.TranslucencyLightingVolume.Dim` aktualisiert (behob Handled-Ensure in `ConsoleManager`) |
| `1ede074` | `game/Source/Outpost/OutpostEnemy.cpp:2991,3108` | Im selben Frame gefallene/zerstörte Spieler beim Iterieren über `Cache.LivingPlayers` in `Think()` ausgefiltert |
| `8f38e77` | `game/Source/Outpost/OutpostQuest.cpp:7775` | `JumpToQuest()` leert den durch `RegisterOrRestorePlayer()` gestarteten `h1_impact`-Introdialog (`H1-01..03`) vor dem Sprung zur Zielquest |
| `ef414ac` | `game/Source/Outpost/OutpostQuest.cpp:7688` | `ResetAllProgress()` ruft `GS->ResetWorldStateToArrival()` nach der Spieler-Neuregistrierung auf, damit `h1_impact.onStart` keine `false`-Einträge in `SwitchOverrides` zurückschreibt |
| `cb34484` | `game/Source/Outpost/OutpostEnemy.cpp:594,846,916` | Synthetische Bone-HitZones beim Reuse erhalten und `CapsulePointLight` im synthetischen Modus an `BoneHitZones[AccessoryPart]` statt ans versteckte Platzhalter-Mesh hängen |
| `aa6e54c`, `29eb988` | `game/Source/Outpost/OutpostTraffic.cpp:686,699,742,754` | Relativen Pfad zu `RoadFile`/`ZufahrtFile`/`VehicleFile`/`CoreVehicleFile` nur dann mit `ProjectContentDir()` kombinieren, wenn die Datei nicht bereits am angegebenen Pfad existiert |
| `f3687e4` | `game/Source/Outpost/OutpostAmbientDrones.cpp:605` | `himmel.json`-Feldname `"mesh"` (mit Fallback `"file"`) lesen |
| `bde55a4` | `game/Source/Outpost/OutpostInventory.h:492`, `OutpostInventory.cpp:470-515` | Doppelten `InventoryChangedEvent`-Broadcast bei `OnRep_OwnerPlayerId()` im selben Replikations-Bunch wie `OnRep_TransactionSeq()` verhindern |
| `4461455`, `8b40492` | `game/Source/Outpost/OutpostMovement.h:119`, `OutpostMovement.cpp:355,391,704` | Leiter-Einstieg von oben wartet immer auf neutralen `W`-Input und löscht `bWaitForNeutralClimbInput` nicht im Einstiegs-Tick bevor `ClimbInput` synchronisiert ist |
| `76972d4` | `game/Source/Outpost/OutpostMenu.cpp:4627` | `SyncTopmostUiFocus()` nutzt im `NM_Standalone`-Modus `World->GetFirstPlayerController()` als Fallback (analog zu `SyncSoloMainMenuSimulationPause`) |
| `4e9b53b`, `624a704` | `game/Source/Outpost/OutpostDialog.cpp:1574-1582` | `ResetDialogState()` leert replizierte persönliche und globale Dialoge in `UOutpostQuestSubsystem` (`BroadcastDialogLineForPlayer` / `BroadcastDialogLine`) |
| `0886240` | `game/Content/Data/quests.json:1508` | `h2b_clock_spring` von Leiter-Marker `"Uhrturm oben"` (`[3350,-1200,5600]`, dort blockiert `CanMountNearbyLadder()` die `E`-Taste) auf Quest-Marker `"Uhr reparieren"` (`[3600,-1200,5600]`) umgestellt |
| `b1f12a4` | `game/Source/Outpost/OutpostEnemy.cpp:3311-3321` | `ComputeFlankGoal()` prüft per `ECC_WorldStatic`-Liniensicht, dass ein projizierter Flankierungspunkt nicht hinter einer Wand im Außenbereich (`aussen_hof`) liegt (behob hängenden `runner[5]` im Hof bei `(2568, -575, 69)`) |

### 2.4 Reine Testaufbau- und Harness-Korrekturen (ohne Erwartungen zu lockern)

- `24dcb29`: `WS->NotifyBeginPlay()` in `FBossTestWorld` und `FModelTestWorld` (`OutpostBossTests.cpp`, `OutpostEnemyModelTests.cpp`).
- `caf3c20`: Starter-`karabiner` in `OutpostCharacterAnimTests.cpp` vor Slot-0-Wechseltest ausrüsten.
- `12b0e6b`: Minimal-`GameModeBase` in `FBossTestWorld` und `FLadderTestRig` (`OutpostBossTests.cpp`, `OutpostLadderTests.cpp`), damit `APawn::ShouldTakeDamage` Schaden zulässt.
- `a04fec4`: `ULocalPlayer` mit Outer `GEngine` statt `GameInstance` in `OutpostLadderTests.cpp` und `OutpostWeaponTests.cpp`.
- `656b9fc`: `OutpostBossTests.cpp` Sense-Setup-Schaden (`1200 -> 1500` für `1750` HP) und H8-Vorstufen vor Brutmutter-Kill.
- `ae1965b`: `OutpostRescueTests.cpp` `ULocalPlayer`-Outer, `BlockerActor`-Weltposition und `Player2`-Positionierung nach dem 350-cm-AoE-Downing.
- `b89183b`: `MOVE_Walking` in `OutpostQuestTests.cpp:3307` vor `GetMaxSpeed()`-Vergleich.
- `c7f86ee`: `LoadWorld->BeginPlay()` + `OwningGameInstance` in `OutpostPatienceSaveTests.cpp`.
- `6c2dcd1`: `ExpectedSaveBytes`/`ExpectedBakBytes` in `OutpostSaveSessionTests.cpp` erst nach `SeedGI->Shutdown()` lesen.
- `77beeba`, `b340006`: `SaveAndFreshReloadEveryStep` wehrt `Enemy.H2b.GunDefense` während `SurviveTime` ab und wartet den ~5-s-Deckensturz der Brutmutter in Zyklus 21 ab.
- `110b251`: `SetGroundFallbackInteractEnabled(true)` nur für den expliziten `fallbackCm`-Untertest in `K1CoreEventsSupplyCratesAndClock` (danach zurückgestellt).
- `9dd5221`: `K1PropsA2WeldedEggsAndOverflight` prüft `JumpToQuest("h2b_clock")` vor `a2_welded`, damit `ResetAllProgress()` `a2_welded` nicht vor dem Export löscht.
- `0a5f8d3`: `DialogSys->ResetDialogState()` nach `RegisterOrRestorePlayer()` in `CoopIdentityWaveAndPersonalDialog`.
- `acd4e7e`: Exakte `360`-Tick-Schleifen (`90.0 s`) statt doppeltem `+0.5 s`-Überlauf und `GLog->FlushThreadedLogs()` vor `Capture.HasContaining` in `OutpostQuestTests.cpp`.
- `691e81b`: `OutpostMenuTests.cpp` (`JamRules`) akzeptiert gültige JSON-Array-Dateien (`A1.json`) via `FJsonValue`.
- `095c9d6`: `WC.OwningGameInstance = GI` in `SoloMainMenuHaltsSimulationAndDefersLoad`.
- `8795ad4`: `TearDownWorld->BeginTearingDown()` vor `DestroyWorld(false)` in `OutpostDeathUiTests.cpp`.
- `ea4908f`: `6 x 0.25 s`-Ticks für geklemmten Onboarding-Hint-Cooldown in `OutpostHudTests.cpp`.
- `ddf1ffb` (bereinigt in `76972d4`): `OwningGameInstance` in `OutpostMapTests.cpp`.
- `113a381`: `Dialog.H9.CourtyardWalk` (`H9-01..02`) in `ReviewRound3` vor `h9_report_foreman` leeren.
- `b76170c`: `Target->SetCanBeDamaged(false)` in `OutpostNavigationTests.cpp` (`NavMeshPathsInGraybox`), damit die ersten ankommenden Läufer das unbewegliche Ziel nicht vor den übrigen Läufern töten.
- `81f75ba`: `ULocalPlayer` für `RiderPC` in `OutpostLiftTests.cpp`, damit `CharacterMovementComponent` (`UpdateBasedMovement`, `Jump`) aktiv tickt.

## 3. Was nur an UE 5.8 oder am Mac lag (nicht im Repo)

1. **`FJsonImportDiagnostic` / `EJsonObjectImportFlags` (UE 5.9 API):** Existiert in UE 5.8 nicht. In der externen Arbeitskopie wurden 6 Testdateien auf `JsonObjectToUStruct(..., bStrictMode)` umgebogen. Folge in UE 5.8: `bStrictMode=true` verlangt auch optionale Standard-Felder (`DropFps`, `MoveSpeedScale`) explizit im JSON — siehe die 2 roten Strict-JSON-Tests unten.
2. **Mac-Post-Build `Outpost Mac Shipping` (Xcode 27.3):** Die Shipping-Binärdatei kompiliert und linkt komplett; nur der abschließende `xcodebuild`-Schritt (`ApplePostBuildSync` / `.app`-Bundle) scheitert an einer lokalen Xcode-27.3-Plugin-Inkompatibilität (`DVTCoreDeviceCore`).
3. **macOS-Locale unter `-nullrhi`:** `FSlateMacMenu::LanguageChanged()` stürzt unter `-nullrhi` ab, wenn von macOS-`de` auf `en` umgeschaltet wird; Start mit `-culture=en` umgeht dies ohne Code-Änderung.
4. **Harmlose UE-5.8-Warnungen:** `GetMovementBase()` deprecated in `OutpostLift.cpp:576` und `OutpostLiftTests.cpp:474`; `Cast<AOutpostRescueDrone>(Drone)` auf nicht verwandten Typen in `OutpostAmbientDronesTests.cpp:182`.

## 4. Testergebnisse (`UnrealEditor-Cmd -nullrhi -nosound -unattended -SavedDirSuffix=Probebau58 -culture=en`)

- **Gesamt:** 168 Tests — **164 grün**, **4 rot**, **0 nicht gelaufen**, **0 Abstürze**.
- `Outpost.AI.NavMeshPathsInGraybox`: **grün** (Hof 10/10, Galerie 10/10, Wurzelschacht 10/10, max. Stall 0,05 s).

### Verbleibende 4 rote Tests (bewusst unangetastet)

1. **`Outpost.Boss.DataJsonStrict`** — *Nur UE 5.8 gegen 5.9*  
   `LogJson: JsonObjectToUStruct - Missing JSON value named DropFps` (UE-5.8-`bStrictMode=true` verlangt optionale Standardfelder im JSON).
2. **`Outpost.Data.WeaponsAndEnemiesJson`** — *Nur UE 5.8 gegen 5.9*  
   `LogJson: JsonObjectToUStruct - Missing JSON value named MoveSpeedScale` (selbe UE-5.8-Strict-JSON-Abweichung).
3. **`Outpost.Weapons.RealWorldTicksFullMagAndReloadViaInput`** — *Widerspruch zu Schießgefühl `7f5a804` (nicht angefasst)*  
   `Expected '7f5a804 Hand at mid-aim FOV (80 deg) == (41, 10, -17.5)' to be true.`  
   Ursache: `FirstPersonFov = 100.f` und `AimFov = 62.f` haben ihre exakte Mitte bei `81.f`, nicht `80.f`.
4. **`Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns`** — *Veralteter Test gegen neueres Patience-Design (`WeaponSet2Main`)*  
   `Expected 'H7 shrine granted AND equipped patience' to be true.` (und 7 Folgeprüfungen auf verdrängten `karabiner` im Bag-Overflow).  
   Ursache: Das neuere Patience-Design (getestet und grün in `Outpost.Weapons.PatienceSlotMovementSoulAndH2bRepairBonus`) legt Patience in den eigenen Slot `WeaponSet2Main`, sodass `karabiner` in `WeaponSet1Main` bleibt. Teil 5b (`H9-05`-Stall-Recovery) ist grün.
