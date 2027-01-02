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

---

## Offene Punkte (in Arbeit)
- Punkt 7: `CollisionShape.h`-Includes in `OutpostQuest.cpp` und `Tests/OutpostNavigationTests.cpp`

## Offene Annahmen / Erst im echten Bau prüfbar
- Alle Änderungen wurden ohne Compiler gegen die vorhandenen Header und UE-5.9-Signaturen geprüft; vollständige Kompilierung, Linken und Ausführung aller Automation-Tests stehen bis zum freien Bau-PC aus.
