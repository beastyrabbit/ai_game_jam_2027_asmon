# Übergabe Teil A (Auftrag F2, Stand 7): Spielstand, Questende und Brutmutter

**Status:** Geschrieben, nicht kompiliert (Bau-Rechner belegt; Prüfung zeilenweise wie ein Compiler gegen UE-5.9-Header und Projektcode).  
**Basis:** `origin/jam/spiel` (`95bc667`), Zielbranch `jam/spiel`.  
**Tabu-Dateien (Teil B, unverändert):** `OutpostCharacter.*`, `OutpostMovement.cpp`, `OutpostRescue.cpp`, `OutpostTraffic.*`.

---

## Erledigte Punkte

### 1. Kritisch: Beenden im Hauptmenü überschreibt keinen Spielstand mehr
- **Ursache:** Nach Review `28441c8` lädt `UOutpostSaveSubsystem::Initialize()` im Hauptmenü bewusst kein Profil (`bHasLoadedAnyProfile == false`). `QuitGameRequested()` -> `UOutpostSessionSubsystem::QuitGame()` rief jedoch `Save->SaveActiveProfile(true)` auf, welches über `EnsureActiveSaveObject()` ein leeres `UOutpostSaveGame` anlegte, `OnBeforeSave()` auslöste und den bestehenden Spielstand auf Platte überschrieb (beim zweiten Mal auch `.bak`).
- **Änderung:**
  - `game/Source/Outpost/OutpostSave.cpp`: Am Anfang von `UOutpostSaveSubsystem::SaveActiveProfile()` vor `EnsureActiveSaveObject()` und vor `BeforeSaveEvent.Broadcast(this)` ein frühes `if (!bHasLoadedAnyProfile) { return false; }` ergänzt. Da `LoadProfile()` (aufgerufen über `SetActiveProfile()` in `StartLocalOfflineSession()` / `NotifyOnlineConnected()`) `bHasLoadedAnyProfile = true` setzt, bevor geprüft wird, ob bereits eine Datei existiert, speichert ein wirklich neues Spiel danach normal.
  - `game/Source/Outpost/OutpostGameMode.cpp`: In `InitializeStandalonePlayerLoadoutIfReady()` (greift nur, wenn **kein** Solo-Hauptmenü die Simulation anhält, z. B. direkter Start ohne Menü / PlaytestBot) wird bei `!Save->HasLoadedAnyProfile()` das Offline-Profil über `SetActiveProfile(EOutpostProfileMode::Offline)` geladen.
  - Bestehende Tests mit isoliertem Testverzeichnis (`Tests/OutpostQuestTests.cpp` 4 Stellen, `Tests/OutpostPlaytestBotTests.cpp` 2 Stellen): `SetActiveProfile(EOutpostProfileMode::Offline)` vor `DeleteProfile(...)` ergänzt (analog zu den übrigen Speicher-Tests in `OutpostQuestTests.cpp`), weil `SetStorageDirectoryOverrideForTests()` `bHasLoadedAnyProfile` auf `false` zurücksetzt.
- **Verworfen:** `bHasLoadedAnyProfile = true` in `DeleteProfile()` zu setzen wurde verworfen, damit ein explizites Löschen vor Spielauswahl keinen ungeladenen Zustand als geladen tarnt.
- **Neuer Test (vorher rot):** `Outpost.Save.QuitInMainMenuPreservesSaveAndNewGameSaves` in `game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp` — legt echten Spielstand + `.bak` an, startet zweimal kalt ins Hauptmenü und ruft `SaveActiveProfile(true)` + `Menu->QuitGameRequested()` auf (beide Dateien bytegenau unverändert, `OnBeforeSave` läuft nicht), prüft anschließendes Laden sowie Speichern & Neuladen eines komplett neuen Spiels nach `PlayOffline()`.

### 2. Zweite Brutmutter während des Sturzes (`0,400..1,933 s`) verhindert & Siegessperre erhalten
- **Ursache:** Ab `0,400 s` setzt die fallende Brutmutter `bVictoryLocked = true` und `AOutpostEnemy::IsAlive()` liefert `false`, während `IsStateDead()` bis zum Aufprall bei `1,933 s` `false` bleibt. Dadurch meldeten `CountLivingEnemiesForObjective()` und `CountLivingEnemiesWithTag()` während des Sturzes `0` und `TickEncounterRespawns()` spawnte eine zweite Brutmutter; außerdem brachen die `IsAlive()`-Fallschleifen in `RunAutomatedPlaythrough()` und `OutpostQuestTests.cpp:1003` bei `0,400 s` vor dem Aufprall ab.
- **Änderung:**
  - `game/Source/Outpost/OutpostQuest.cpp`:
    - `CountLivingEnemiesForObjective()` und `CountLivingEnemiesWithTag()` prüfen `!It->IsStateDead()` statt `It->IsAlive()` („ist der Gegner da?“).
    - `ResetBossEncountersOnWipe()` prüft explizit `BossComp->IsCeilingFallVictoryLocked()` für aktive Boss-Instanzen mit `BossTag` und überspringt den Reset, damit die Siegessperre auch mit dem korrigierten `CountLivingEnemiesForObjective()` unverändert hält.
    - `TickCleanupDeadQuestEnemies()` prüft `Enemy->IsStateDead() && Enemy->IsReusable()`.
    - `RunAutomatedPlaythrough()` (`FindMatchingEnemies` und die Fallschleife) nutzt `!IsStateDead()`, sodass der Sturz komplett bis `1,933 s` durchläuft.
  - `game/Source/Outpost/Tests/OutpostQuestTests.cpp`: Fallschleife in `Outpost.Quest.ReviewRegressions` ebenfalls auf `!BroodMother->IsStateDead()` umgestellt.
- **Neuer Test (vorher rot):** `Outpost.Boss.NoDuplicateDuringCeilingFallAndVictoryLock` in `game/Source/Outpost/Tests/OutpostBossTests.cpp` — treibt Brutmutter über `0,400 s` hinaus in die Sturzphase, tickt `TickEncounterRespawns` zweimal `> 1,0 s` bei lebendem Spieler (genau 1 Brutmutter, kein Duplikat), tötet danach den Spieler im Sturz (Siegessperre schützt sie vor `ResetBossEncountersOnWipe`) und führt den Sturz über `!IsStateDead()` sauber bis zum H8-Abschluss zu Ende.

### 3. Gespeicherte Position beim ersten Alleinstart nach Hauptmenü-Auswahl wiederherstellen
- **Ursache:** Durch das verzögerte Profilladen im Solo-Hauptmenü läuft `AOutpostGameMode::RestartPlayer()` noch mit leerem `WorldPlace`, sodass der Spieler am Standard-Startpunkt erscheint. Sobald der Spieler auf Spielen/Offline klickt, lud `StartLocalOfflineSession()` zwar das Offline-Profil, setzte den bereits vorhandenen Spieler-Pawn aber nicht über `TeleportPlayerToSafeSpawn(PC, 0)` an die gespeicherte Position (und `LoadPlayerProgressFromSaveSubsystem` in `OutpostQuest.cpp:2270` lief mit `bRestoreWorldPlace = false`).
- **Änderung:**
  - `game/Source/Outpost/OutpostGameMode.h`: `TeleportPlayerToSafeSpawn(APlayerController* PC, int32 Slot) const` öffentlich gemacht.
  - `game/Source/Outpost/OutpostSession.cpp`: `StartLocalOfflineSession()` merkt sich vor `SetActiveProfile(Offline)` `bHadLoadedProfileBefore`; im lokalen Standalone-Start (`!bWasNetworkActive && !bHadLoadedProfileBefore`) ruft es einmalig `GM->TeleportPlayerToSafeSpawn(PC, 0)` auf, wodurch sämtliche bestehenden Aufzug-, Nach-Boss- und Hindernis-Sicherheitsprüfungen aus `GrayboxSpawnTransform` / `FindSafeSpawnTransform` greifen.
- **Neuer Test (vorher rot):** `Outpost.Session.SoloFirstStartRestoresSavedPositionAndLiftSafety` in `game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp` — prüft sowohl die Wiederherstellung einer regulär gespeicherten Position + Blickrichtung (`Yaw`) als auch die Aufzugs-Sicherheitsumleitung (`MidShaftLiftSafety` bei `Z = -600` -> oberer Ausgang `raum5_porter`) beim ersten `PlayOffline()` nach verzögertem Hauptmenü-Start.

### 4. Bewegte Schalter überleben den Neustart nicht mehr
- **Ursache:** `AOutpostScene::ResetAllSwitchesToInitial()` setzte `SwitchVisibilityState`, `AppliedCoreEvents` und `TimedTrackStates` zurück, ließ aber `MovingSwitchStates` unverändert aktiv, sodass bewegte Schalter (wie `streaks` bei `overflight`) nach einem Reset auf verschobener Position blieben und im nächsten `UpdateMovingSwitchEffects()`-Tick weiterflogen.
- **Änderung:**
  - `game/Source/Outpost/OutpostScene.cpp`: Am Anfang von `ResetAllSwitchesToInitial()` vor dem Wiederherstellen der Komponenten/Lichter alle Schlüssel aus `MovingSwitchStates` gesammelt und mit `ResetMovingSwitchEffect(Key, false)` zurückgesetzt (`bActive = false`, `ElapsedSec = 0`, Meshes & Lichter auf `BaseLocation`).
- **Neuer Test (vorher rot):** `Outpost.Scene.ResetAllSwitchesStopsMovingSwitchEffects` in `game/Source/Outpost/Tests/OutpostSceneTests.cpp` — startet `overflight` (`streaks`), schiebt 0,5 s vorwärts (`+11000 cm`), ruft `ResetAllSwitchesToInitial()` auf und prüft sofortige Deaktivierung, Rückstellung von Mesh und Licht an den Ursprung sowie Stillstand bei Folgeticks.

### 5. Ende ohne bestätigtes H9-14 nur noch als letzte Rettung nach 2 gescheiterten Dialog-Wiederaufnahmen
- **Ursache:**
  1. In `ReapplyWorldStateForProgress()` (`OutpostQuest.cpp:3034`) löste `!bRestartedDialog` beim Neuladen sofort `ActivateEndingForPlayer()` aus, ohne Wiederaufnahme-Versuche und ohne Warnung.
  2. In `UOutpostQuestSubsystem::Tick()` gab es nur einen booleschen Versuch (`bPendingEndingRecoveryAttempted`): Bei fehlgeschlagenem `RestartDialogFromLineForPlayer()` sprang der Fallback bereits beim 1. Fehlversuch an, bei erneutem Hängen nach genau 1 Wiederaufnahme.
- **Änderung:**
  - `game/Source/Outpost/OutpostQuest.h`: `bool bPendingEndingRecoveryAttempted` durch `int32 PendingEndingRecoveryAttempts = 0` ersetzt.
  - `game/Source/Outpost/OutpostQuest.cpp`:
    - `ReapplyWorldStateForProgress()`: Bei gesetzter `WaitForDialogLineId` und `!bRestartedDialog` wird das Ende **nicht** sofort aktiviert, sondern mit Warnung (`UE_LOG(LogTemp, Warning, ...)`) im Status `bPendingEnding = true` belassen, damit die regulären Wiederaufnahmen greifen.
    - `UOutpostQuestSubsystem::Tick()`: `MaxClosingDialogRecoveryAttempts = 2`. Sowohl beim sofortigen Fehlschlag von `RestartDialogFromLineForPlayer()` als auch bei erneutem 90-s-Stillstand nach Wiederaufnahme wird erst nach **zwei** gescheiterten Wiederaufnahmen der letzte Rettungs-Fallback ausgelöst — jeweils mit expliziter Warnung im Protokoll (`UE_LOG(LogTemp, Warning, ...)`).
- **Neue/verschärfte Tests (`game/Source/Outpost/Tests/OutpostQuestTests.cpp`):**
  - `Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns` (Abschnitt 5b) auf 2 Wiederaufnahmen verschärft.
  - `Outpost.Quest.EndingNormalPathRequiresConfirmedH914` (normaler Weg: langsames Durchlaufen H9-03..H9-14 > 110 s bricht nie vorzeitig ab, Ende erst bei bestätigtem H9-14).
  - `Outpost.Quest.EndingFallbackOnlyAfterTwoFailedRecoveries` (Rettungsweg mit `FOutputDevice`-Protokollprüfung: sowohl für 2× hängende Wiederaufnahme als auch für 2× fehlgeschlagenes `RestartDialogFromLineForPlayer` greift der Fallback erst nach dem 2. gescheiterten Versuch samt `Warning`-Eintrag).

### 6. `jam/quests` `68cb4ff` übernommen (strengere Tests mit echtem Tod, Drohnen-Aufstehen, Welle & Laden)
- **Änderung:**
  - `game/Source/Outpost/Tests/OutpostQuestTests.cpp`: Änderungen aus `jam/quests` `68cb4ff` vollständig und konfliktfrei übernommen (inkl. `#include "OutpostRescue.h"`, `StandUpViaRealRescue`, `CompleteH7HoldGateGenuinely`, echter Tod + I6b-Aufstehen + Speichern/Neuladen für jede Quest H1..H9, fester Brutmutter-Eingang `(-4650, 1800, -2504)` statt `Z > -600`, echte H7-Welle Stufe 0+1 statt `CompleteCurrentObjectiveForPlayer`-Abkürzung, korrigierte IDs `h2_lower_level`/`Enemy.Miniboss.Porter`/`h8_down_into_nest` in `Review28441c8ImportAndReset`). Alle End-Testklassen (`FOutpostPatienceAndH2bRepairBonusTest`, `FOutpostQuestK1PropsA2EggsAndOverflightTest`, `FOutpostQuestReview28441c8ImportAndResetTest`, `FOutpostQuestEndingNormalPathTest`, `FOutpostQuestEndingTwoRecoveryFallbackTest`) blieben vollständig erhalten.
  - `_bmad-output/technik/uebergabe-quests.md`: Abschnitt 21 aus `68cb4ff` übernommen.

### 7. Fehlende `CollisionShape.h`-Includes ergänzt
- **Änderung:** `#include "CollisionShape.h"` in `game/Source/Outpost/OutpostQuest.cpp` (für `FCollisionShape::MakeCapsule` in `RescueUnreachableObjectiveEnemies`) und `game/Source/Outpost/Tests/OutpostNavigationTests.cpp` ergänzt.

---

## Testübersicht (Teil A, Gesamtstand 163 eindeutige Automation-Tests, +6 neu)

| Testname | Datei | Deckt ab |
| --- | --- | --- |
| `Outpost.Save.QuitInMainMenuPreservesSaveAndNewGameSaves` | `Tests/OutpostSaveSessionTests.cpp` | Punkt 1: 2× Beenden im Hauptmenü lässt `.sav` und `.bak` bytegenau unverändert, `OnBeforeSave` feuert nicht; neues Spiel nach `PlayOffline()` speichert und lädt sauber. |
| `Outpost.Boss.NoDuplicateDuringCeilingFallAndVictoryLock` | `Tests/OutpostBossTests.cpp` | Punkt 2: Keine zweite Brutmutter bei wiederholtem `TickEncounterRespawns` im Fenster `0,400..1,933 s`; Siegessperre hält bei Spielertod im Sturz; `!IsStateDead()`-Fallschleife führt bis zum H8-Abschluss. |
| `Outpost.Session.SoloFirstStartRestoresSavedPositionAndLiftSafety` | `Tests/OutpostSaveSessionTests.cpp` | Punkt 3: Erster Solo-Start nach Hauptmenü-Auswahl versetzt vorhandenen Spieler an gespeicherte Position + `Yaw` und leitet Schacht-Speicherstand (`Z = -600`) sicher an den oberen Aufzugsausgang um. |
| `Outpost.Scene.ResetAllSwitchesStopsMovingSwitchEffects` | `Tests/OutpostSceneTests.cpp` | Punkt 4: `ResetAllSwitchesToInitial()` stoppt aktive bewegte Schalter (`streaks`), stellt Mesh und Licht an den Ursprung zurück und verhindert Weiterbewegen bei Folgeticks. |
| `Outpost.Quest.EndingNormalPathRequiresConfirmedH914` | `Tests/OutpostQuestTests.cpp` | Punkt 5 (Normalweg): Langsames Durchlaufen H9-03..H9-14 (`> 110 s`, inkl. `2,6 s` Horizont-Beat nach H9-11) aktiviert das Ende nie vorzeitig, sondern erst bei bestätigtem H9-14. |
| `Outpost.Quest.EndingFallbackOnlyAfterTwoFailedRecoveries` | `Tests/OutpostQuestTests.cpp` | Punkt 5 (Rettungsweg): Prüft per `FOutputDevice` sowohl 2× hängende Wiederaufnahme als auch 2× fehlgeschlagenes `RestartDialogFromLineForPlayer` — Fallback erst nach dem 2. gescheiterten Versuch mit `Warning` im Log. |
| `Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough`, `Outpost.Quest.ReviewRound4Findings1To3`, `Outpost.Quest.Review28441c8ImportAndReset` | `Tests/OutpostQuestTests.cpp` | Punkt 6 (`68cb4ff`): Echter Tod + I6b-Drohnen-Aufstehen + Speichern/Laden je Quest H1..H9, fester Brutmutter-Eingang `(-4650, 1800, -2504)`, echte H7-Welle Stufe 0+1, korrigierte IDs. |

---

## Offene Annahmen / Was erst der echte Bau & Testlauf zeigen kann
- **Kein Compiler / kein Editor-Lauf in diesem Thread:** Alle C++-Signaturen, Header-Includes, Enums, Struct-Felder, Klammerbilanzen (`0` Fehler in 118 Dateien) und JSONs wurden statisch geprüft, aber noch nicht mit MSVC/UBT/UHT kompiliert und gelinkt.
- **Laufzeitverhalten der neuen und verschärften Tests im Headless-Run (`-nullrhi`):**
  - `Outpost.Session.SoloFirstStartRestoresSavedPositionAndLiftSafety`: Prüft `FTestWorldWrapper` + `AOutpostGameMode::TeleportPlayerToSafeSpawn(PC, 0)` gegen reale Graybox-Kollision (`Start im Innenhof` `[1100, -1700, 110]` und Schacht `[800, 3500, -600]`). Erst der echte Lauf bestätigt, dass `FindTeleportSpot` an beiden Stellen exakt ohne unerwartete Überlappung platziert und `GetGameInstance()->GetWorld()` im `FTestWorldWrapper` auf die aktive Testwelt zeigt.
  - `Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough` (`68cb4ff`): Echter I6b-Drohnen-Autopilot + 1,5 s Serum + 3 s Schutzzeit über alle Quests H1..H9 und echte H7-Wellen-Abwehr Stufe 0+1 müssen im realen Testlauf auf Laufzeit/Timeout und genaue Positionierung am Brutmutter-Eingang `(-4650, 1800, -2504)` geprüft werden.
  - `Outpost.Quest.EndingNormalPathRequiresConfirmedH914` & `EndingFallbackOnlyAfterTwoFailedRecoveries`: Prüfen, dass `GLog->AddOutputDevice(&Capture)` unter `UnrealEditor-Cmd.exe` die `LogTemp`-Warnungen ohne Automation-Warnungsabbruch erfasst und `PostFinishHoldRemainingSeconds` nach H9-11 exakt innerhalb der 20 × `0,25 s` Ticks auf H9-12 weiterschaltet.
  - `Outpost.Save.QuitInMainMenuPreservesSaveAndNewGameSaves`: Prüfen, dass `UOutpostMenuSubsystem::QuitGameRequested()` ohne laufende Welt sauber in `UOutpostSessionSubsystem::QuitGame()` (`bSuppressTravelAndExitForTests = true`) landet.
- **Unberührt gelassen (Tabu für Teil B):** `OutpostCharacter.*`, `OutpostMovement.cpp`, `OutpostRescue.cpp`, `OutpostTraffic.*`.

