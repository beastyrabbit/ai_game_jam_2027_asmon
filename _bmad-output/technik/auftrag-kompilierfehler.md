# Auftrag F1: Kompilierfehler vor dem sechsten gemeinsamen Stand

Zwei Gegenprüfungen von GPT Astra am 2. Januar 2027, nur gelesen, nicht gebaut. Zeilen gelten für den genannten Commit. Alles hier macht die **Programmierung auf `jam/spiel`**, außer den zwei Abschnitten für Gegner und Quests. Erst danach kommen neue Funktionen.

## jam/spiel, sicher (Stand adb4ac4)

| Datei und Zeile | Fehler | Ersatz |
| --- | --- | --- |
| `OutpostScene.cpp:1765` | Namespace `OutpostSceneRules` aus Zeile 311 wird nie geschlossen | `} // namespace OutpostSceneRules` |
| `OutpostQuest.h:897–898` | Zweiter Getter greift auf `EndingHorizonChangedEvent` zu, das es nur in `AOutpostQuestState` gibt | beide Zeilen entfernen, der Getter in Zeile 725 bleibt |
| `OutpostSettings.cpp:1327` | `CVarOutpostCameraShake` ist nur in `OutpostCharacter.cpp` bekannt | Variable über `IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.CameraShake"))` holen, bei `nullptr` abbrechen, dann `FMath::Clamp(FMath::RoundToInt(ShakeVar->GetFloat() * 100.f), 0, 100)` |
| `OutpostPlaytestBot.cpp:1529` | `OUTPOST_WEAPON_TRACE` ohne Header | `#include "OutpostShapes.h"` |
| `OutpostConversationUi.cpp:522–524` | `AreChoicesVisible()` braucht einen float, `MoveChoiceSelection` gibt es nicht | `SM.AreChoicesVisible(Owner->GetConfig().ChoiceRevealDelaySeconds)` und `Owner->HandleNavigateChoice(Dir)` |
| `OutpostQuest.cpp:5645` | `EOutpostDialogPriority::Critical` und `ServerEndWorldTime` gibt es nicht | `OutpostDialogRules::PriorityCritical`, zweite Zuweisung entfernen |
| `Tests/OutpostCharacterAnimTests.cpp:627, 633` | `SolveCharacterPose` gibt es nicht | `SolveProceduralPose(...)` mit denselben Parametern |
| `Tests/OutpostQuestTests.cpp:1602, 1642` | Typ heißt anders | `const FOutpostAttachedPart& Att` |
| `Tests/OutpostQuestTests.cpp:2629, 2677` | vier Pflichtparameter | `CompleteReviveAtLocation(Char->GetActorLocation(), 1.f, 0.f, true)` |
| `Tests/OutpostQuestTests.cpp:2841, 2881`, `Tests/OutpostBossTests.cpp:1868` | Typ und Feld heißen anders | `FOutpostPlayerQuestSaveData`, `CompletedQuestIds` |
| `Tests/OutpostMenuTests.cpp:850` | Zugriff auf private Methode | über die öffentlichen Beobachtungen in 849, 853 und 854 prüfen |
| `Tests/OutpostSceneTests.cpp:1551–1566` | Felder heißen anders | `Name`, `ResetState`, `ReleaseState`, `AfterState`, `PosCm` |

## jam/spiel, vermutet, trotzdem ändern

- `OutpostGameMode.h:137`: `TMap<TWeakObjectPtr<const APlayerController>, FString>`, weil `OutpostGameMode.cpp:549` mit einem const-Zeiger sucht.
- Includes ergänzen: `GameFramework/CharacterMovementComponent.h` in `Tests/OutpostBossTests.cpp`, `Camera/PlayerCameraManager.h` in `OutpostCharacterAnim.cpp` und `OutpostHud.cpp`, `Algo/Reverse.h` in `OutpostHud.cpp` und `OutpostMap.cpp`, `Algo/StableSort.h` in `OutpostScene.cpp`.

## jam/gegner, sicher (Stand f1a9089), macht Gegner programmieren

- `Tests/OutpostBossTests.cpp:1933`: `StartQuestForPlayer` ist privat. `QSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), PKey, false);`
- `Tests/OutpostBossTests.cpp:1935, 1956`: `BroodEggAbdomenPart` gibt es nicht, `OutpostBossRules::BroodAbdomenPart` verwenden.

## jam/quests, sicher (Stand 238fdd3), macht Quests

- `Tests/OutpostQuestTests.cpp:3190`: `FOutpostPlayerQuestSaveData Exported;`

## Beim Zusammenführen

- `spiel` und `quests` kollidieren in `Tests/OutpostQuestTests.cpp` an fünf Stellen. Die Testklassen `FOutpostPatienceAndH2bRepairBonusTest` und `FOutpostQuestK1PropsA2EggsAndOverflightTest` beide vollständig behalten.
- `spiel` und `menue` kollidieren in `OutpostAmbientDrones.cpp:73`. Es gilt `D23_Loom`.
- Die fehlende Klammer in `OutpostScene.cpp` steckt auch in `jam/bau` (dort Zeile 1804) und bleibt bei einem automatischen Merge bestehen. Nach dem Zusammenführen noch einmal prüfen, dass sie genau einmal gesetzt ist.

Für die Trucks auf `jam/menue` e95ac4b und die Werkzeuge auf `jam/bau` 087bb89 fand die Prüfung keinen sicheren neuen Fehler. Ohne die Engine bleiben Includes, erzeugter Code und der Linker offen.
