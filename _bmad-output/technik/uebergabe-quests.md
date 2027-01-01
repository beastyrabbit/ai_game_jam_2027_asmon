# Übergabe Auftrag Q1: Quest- und Dialogsystem

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Branch:** `jam/quests` (enthält Stand von `origin/jam/spiel` bis Commit `7ca93e4`: `OutpostScene`, `OutpostGate`, `OutpostEvents`, `OutpostSave`, `OutpostSession`).  
**Hinweis zu `t3_thread_send`:** Die Umgebung von Main war von hier aus nicht verlinkt, daher liegt der vollständige Bericht zusätzlich hier.

## 5. Anbindung an `OutpostSave.*` (Commit `7ca93e4`) & Waffenseele

- **Vollständig angeschlossen über `UOutpostSaveSubsystem::Find(WorldContext)`:**
  - `SaveQuestProgress(FOutpostQuestProgressSave)` + `SaveWorldPlace(PositionCm, YawDegrees, Zone)` werden **nach jedem erfüllten Ziel** (`CompleteObjective` / `TryCompleteQuest`) ausgelöst — **nicht** bei einzelnen Abschüssen.
  - `GetQuestProgress()` + `GetWorldPlace()` stellen beim Spielstart (und explizit per `LoadPlayerProgressFromSaveSubsystem`) Quests, parallele H2b-Fortschritte, Teile, Zähler, Tags sowie **Sperren (`AOutpostGate`), Hofzustand (`AOutpostScene`), Szenen-Schalter (`zeichen`, `bolzen`, `uhrlicht`, `glocke`, `bruch`, `uhrfeder`, `luke`) und bewegte Abläufe (`AOutpostEvents`: Luke, Räumer, Uhr, Bodenbruch)** passend zum Fortschritt wieder her.
  - `SetFlag` / `HasFlag` sichern einmalige Welt-Ereignisse (`Event:luke_oeffnen`, `Event:raeumer_schieben`, `Event:uhr_starten`, `Event:boden_brechen`) gegen doppeltes Auslösen.
  - `AddWeaponSoul(WeaponId, Delta, false)` zählt die Waffenseele bei Abschüssen hoch (Standard `1`, `The Porter` `25`, `Brutmutter` `100` aus `quests.json`), **ohne** bei jedem Kill auf Platte zu schreiben und **ohne** automatischen Aufstieg (der Spieler löst den Aufstieg per Knopf selbst aus).
- **Reicht `FOutpostQuestProgressSave`?**
  - **Ja, für den gesamten Kern inklusive paralleler H2b-Quests, eingesammelter Teile und einmaliger Ereignisse reicht die bestehende Struktur ohne Änderung an `OutpostSave.h` aus** (über `CompletedQuests`, `ActiveQuestId`/`ActiveStageIndex`, `CourtyardState`, `Flags` mit Präfixen `Event:`, `WorldTag:`, `PlayerTag:`, `ObjDone:`, `Part:`, `Prox:` und `Counters` mit `ObjCount:`).
  - Optionaler Komfort-Wunsch für später (falls `OutpostSave.h` ohnehin erweitert wird): `TArray<FName> ActiveQuestIds` statt einzelner `ActiveQuestId`, um spätere manuell angenommene Nebenquests unabhängig von `autoStart` direkt als Liste zu tragen.
- **Neuer Test:** `Outpost.Quest.SaveAndWorldRestore` in `OutpostQuestTests.cpp` prüft kein Speichern bei Teil-Abschüssen, Waffenseelen-Zählung ohne Aufstieg, einmalige `HasFlag`/`SetFlag`-Ereignisse, vollständige Wiederherstellung von Sperren/Hofzustand/Uhr/Bodenbruch/Weltort sowie Offline-/Online-Trennung.

## 1. Neue Dateien

- `game/Content/Data/quests.json`: Rein datengetriebene Definition des gesamten Kerns (`h1_impact`, `h2_lower_level`, `h2b_east_gun`, `h2b_clock`, `h2b_speakers`, `h7_great_wave`, `h8_down_into_nest`, `h9_report`) und der Großen Welle (`great_wave`). Alle 6 Zielarten (`reach_location`, `interact`, `defeat_enemies`, `collect_and_install`, `survive_time`, `talk_to`), alle Folgen (`set_gate`, `set_courtyard_state`, `set_scene_switch`, `trigger_event`, `spawn_enemies`, `trigger_dialog`, `trigger_light`, `trigger_sound`, `start_wave`, `resume_wave`, `add_world_tag`, `add_player_tag`, `start_quest`, `show_ending`). Keine Quest wird im C++-Code beim Namen genannt; H3–H6 und Nebenquests kommen ohne C++-Änderung in `quests.json` dazu.
- `game/Content/Data/dialog.json`: Alle 141 Zeilen aus `sprechzeilen.md` (107 Kern, 6 H2b, 28 Ausbau) im Englischen wörtlich übernommen (per Skript 1:1 verifiziert). Schlichte deutsche Übersetzungen je Figur, durchgehend mit `"deStatus": "ungeprüft"` markiert. Enthält Auslöser-Tags, Reihenfolge, Vorrang, 60-Sekunden-Mindestabstand für Kurze Rufe (`R-01`..`R-06`, nie während Questzeilen), Funk-Flag und optionalen WAV-Pfad (`Dialog/<id>`).
- `game/Source/Outpost/OutpostDialog.h`, `game/Source/Outpost/OutpostDialog.cpp`: `UOutpostDialogData` (lädt `dialog.json`, registriert `GameplayTags` und EN/DE-Einträge im `FTextLocalizationManager` unter `Outpost.Dialog`), `UOutpostDialogSubsystem` (nicht-blockierende Warteschlange, Priorität/Verdrängung, Cooldowns, Überspringen via `outpost.DialogSkip`, automatische WAV-Wiedergabe wenn `Content/Sounds/Dialog/<id>.wav` existiert, sonst Wortlängen-Dauer ohne Fehlerlog).
- `game/Source/Outpost/OutpostQuest.h`, `game/Source/Outpost/OutpostQuest.cpp`:
  - `UOutpostQuestData`: lädt `quests.json`, registriert `GameplayTags`, löst `graybox.json`-Marker auf, prüft DAG-Zyklenfreiheit und Querverweise.
  - `AOutpostQuestState`: immer relevanter replizierter Welt-Actor (`bAlwaysRelevant = true`) für Welt-Tags, Wellenzustand, Lichtzustand, Ende/Abspann, laufenden Dialog-Broadcast und kompakte Spieler-Questzusammenfassungen für Late-Joiner und HUD.
  - `UOutpostQuestSubsystem`: serverautoritativer Quest- und Wellen-Controller. Fortschritt je Spieler (persistiert über Tod und Neuverbinden per `PlayerKey`), gemeinsame Fortschritte/Abschüsse in der Gruppe (`PartyId`), keine gegenseitige Blockade.
  - Welt-Schnittstellen direkt angebunden: `AOutpostScene::SetCourtyardStateOnServer`, `AOutpostScene::SetSceneSwitchOnServer`, `AOutpostGate::SetGateOpenByName` / `ApplyQuestH2` / `ApplyBossDead` / `ResetGatesToArrival`, `AOutpostEvents::luke_oeffnen`, `raeumer_schieben`, `uhr_starten`, `glocke_schlagen` (1..3), `boden_brechen`.
  - Große Welle (`great_wave`): 3 Fronten (Nordtor, Ostmauer, Südmauer), 3 Stufen mit Patience-Übergabe zwischen Stufe 2 und 3, Skalierung nach Spielerzahl, Ostgeschütz-/Uhr-/Lautsprecher-Wirkung über Welt-Tags, Scheitern (Durchbruch an `bodenplatte_porter` oder Wipe) mit sauberer Wiederholung ohne Verlust früherer Quests.
  - Platzhalter-Gegner: `The Porter` (1200 HP, Skalierung 1,9) und `Brutmutter` (2400 HP, Skalierung 2,6, HP-Schwellen-Rufe bei 70 % und 30 %) als zähe Ersatzgegner per `ApplyStatOverrides`.
  - Vorbereitet für `OutpostSave.*`: flache, zeigerfreie `USTRUCT` `FOutpostPlayerQuestSaveData` mit `ExportPlayerQuestSave` / `ImportPlayerQuestSave` (direkt mit `FJsonObjectConverter` serialisierbar).
  - Konsolenbefehle: `outpost.QuestStatus`, `outpost.QuestJump <list|QuestId> [notp]`, `outpost.QuestComplete`, `outpost.QuestReset`, `outpost.Interact [Tag]`, `outpost.WaveFail`, `outpost.Party <PartyId>`, `outpost.Dialog <Trigger|Id>`, `outpost.DialogSkip`, `outpost.DialogList`, CVar `outpost.DialogLang`.
- `game/Source/Outpost/Tests/OutpostQuestTests.cpp`: Headless-Automation-Tests (`Outpost.Quest.DataValidation`, `Outpost.Dialog.RulesAndSubtitles`, `Outpost.Quest.CoreEndToEnd` mit komplettem Durchlauf inkl. Hänger-Diagnose, alternativer H2b-Reihenfolge und Wellenscheitern+Wiederholung, sowie `Outpost.Quest.MultiplayerAndPersistence` inkl. Save/Load-JSON-Roundtrip).

## 2. Kleinste Anschlüsse in vorhandenen Dateien

1. `game/Source/Outpost/Outpost.Build.cs` (Zeile 9): Kernmodul `"GameplayTags"` zu `PublicDependencyModuleNames` ergänzt (kein Engine-Plugin, `Outpost.uproject` unverändert).
2. `game/Source/Outpost/OutpostEnemy.h` & `game/Source/Outpost/OutpostEnemy.cpp`:
   - `FOutpostEnemyState::ScaleOverride` (replizierter Größenfaktor für Platzhalter-Miniboss/Boss).
   - `SetQuestEnemyTag` / `GetQuestEnemyTag`, `ApplyStatOverrides`, `GetHealth` / `GetMaxHealth` / `GetHealthFraction`, `SetWaveGoal` (Wellengegner ziehen Richtung Porterhalle ohne 100m-Schlaf/Leash).
   - `RecordDamageContributor` in `MulticastHit_Implementation` (auf Authority, greift den vorhandenen `Shooter` aus `OutpostCharacter::ServerShoot` ab, ohne `OutpostCharacter.*` zu ändern) und `UOutpostQuestSubsystem::NotifyEnemyKilled` bei Tod in `ApplyHit`.
3. `game/Source/Outpost/OutpostGameMode.cpp` (`ActivateEnemyAtMarker`): 1 Zeile `Enemy->SetQuestEnemyTag(FName(*Marker.Name));`, damit Graybox-Gegner direkt für Quests zählen.
4. `_bmad-output/technik/ki-und-assets.md`: Eintrag für Auftrag Q1 ergänzt.

## 3. Gewünschte Anschlüsse für nicht angefasste Dateien

`OutpostCharacter.*`, `OutpostMovement.*` und `OutpostHud.*` wurden nur gelesen. Gewünschte Anschlüsse:

- **`OutpostCharacter.*`**:
  1. Interaktionstaste (z. B. `E` oder konfigurierbare Taste) -> Server-RPC `ServerInteract()`, der `UOutpostQuestSubsystem::Find(this)->NotifyPlayerInteract(this)` aufruft.
  2. Optionaler Auslöser für Kurze Rufe: bei niedrigem Leben (`Health <= 35`) `Dialog.Callout.LowHealth`, nach Wiederbelebung `Dialog.Callout.Revived`, nach Waffen-Seelenaufstieg `Dialog.Callout.WeaponSoul1`/`2`.
  3. Optionaler Waffen-Ausbau: Abfrage von `UOutpostQuestSubsystem::FindPlayerTags(Key)` auf `Player.Weapon.Patience` (schaltet zweiten Waffensatz / Patience frei) und `WorldTags` auf `Outpost.Buff.SpeakersMusic` (Nachladebonus während der Großen Welle).
  4. Optional: in `AOutpostCharacter::Respawn()` auf aktuellen sicheren Spawn statt hart `FVector(0, 0, 100)` zurücksetzen (Questfortschritt bleibt dabei bereits erhalten).
- **`OutpostMovement.*`**:
  - Keine zwingenden Änderungen nötig. (Optional später Kletter-Anbindung für die Uhrturm-Leiter aus Auftrag 2b.)
- **`OutpostHud.*`**:
  1. In `AOutpostHUD::UpdateSnapshot`: Live-Questdaten aus `AOutpostQuestState::Find(GetWorld())->FindPlayerSummary(PlayerKey)` lesen und `Snapshot.QuestMain`, `Snapshot.QuestSub` (mit `ProgressCurrent`/`ProgressRequired`), `Snapshot.bHasObjective` und Zielmarker `TargetLocation` befüllen (sofern `!Summary->bHideInHud`).
  2. Untertitelzeile aus `UOutpostDialogSubsystem::Find(GetWorld())->GetCurrentSubtitle(...)` / `GetActiveSubtitleFormatted()` im unteren freien Bereich anzeigen (inkl. `[Radio]`-Kennung, ohne die Bildschirmmitte zu verdecken).
  3. Wellenzustand aus `AOutpostQuestState::GetWaveState()` (Stufe, Glockenschläge/Vorwarnung, Durchbrüche `BreachCount`/`MaxBreaches`, Scheitern/Wiederholung-Countdown) und Ende/Abspann-Overlay aus `AOutpostQuestState::GetEndingState()` anzeigen (mit Button „Weiterspielen“ für den fertigen Outpost).
  4. Interaktionshinweis („[E] Benutzen / Sprechen / Aufnehmen“), sobald der Spieler im Radius eines aktiven `Interact`/`TalkTo`/`CollectAndInstall`-Ziels steht.

## 4. Bordmittel-Entscheidung & gelesene UE-5.9.0-Quelldateien

- **Bordmittel genutzt:** `GameplayTags` (Kern-Runtime-Modul, kein Plugin), `UGameInstanceSubsystem`, `UTickableWorldSubsystem`, `FGameModeEvents`, `FTextLocalizationManager` + `FPolyglotTextData`, `FJsonObjectConverter`, `IMPLEMENT_SIMPLE_AUTOMATION_TEST` + `FTestWorldWrapper`. Keine Binärdateien, keine neuen Plugins in `Outpost.uproject`.
- **Gelesene Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`):**
  - `Engine/Source/Runtime/GameplayTags/GameplayTags.Build.cs`
  - `Engine/Source/Runtime/GameplayTags/Classes/GameplayTagContainer.h`
  - `Engine/Source/Runtime/GameplayTags/Classes/GameplayTagsManager.h`
  - `Engine/Source/Runtime/GameplayTags/Private/GameplayTagsManager.cpp`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/GameStateBase.h`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerState.h`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerController.h`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/Actor.h`
  - `Engine/Source/Runtime/Engine/Classes/GameFramework/OnlineReplStructs.h`
  - `Engine/Source/Runtime/Engine/Classes/Components/ActorComponent.h`
  - `Engine/Source/Runtime/Engine/Classes/Components/LightComponent.h`
  - `Engine/Source/Runtime/Engine/Classes/Components/PointLightComponent.h`
  - `Engine/Source/Runtime/Engine/Public/Subsystems/WorldSubsystem.h`
  - `Engine/Source/Runtime/Engine/Public/Tests/AutomationCommon.h`
  - `Engine/Source/Runtime/Core/Public/Internationalization/PolyglotTextData.h`
  - `Engine/Source/Runtime/Core/Public/Internationalization/Internationalization.h`
  - `Engine/Source/Runtime/Core/Public/Internationalization/Culture.h`
  - `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h`
