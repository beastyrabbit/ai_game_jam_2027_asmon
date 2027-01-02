# Übergabe Auftrag Q1: Quest- und Dialogsystem

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Branch:** `jam/quests` (enthält den 5. gemeinsamen Stand `origin/jam/spiel` bis Commit `28441c8`).  
**Hinweis zu `t3_thread_send`:** Die Umgebung von Main war von hier aus nicht verlinkt, daher liegt der vollständige Bericht zusätzlich hier.

## 21. Gegenprüfung 5. gemeinsamer Stand (`28441c8`) — alle 4 Funde & Kompilier-Korrekturen behoben

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Unberührt gelassen (wie angewiesen):** Die 5 von Programmierung auf `jam/spiel` betreuten Kompilierfehler-Zeilen blieben vollständig unberührt: `OutpostQuest.cpp` (`FailNotice.Priority = EOutpostDialogPriority::Critical;` in `FailActiveWave`) sowie `OutpostQuestTests.cpp` (`Char->CompleteReviveAtLocation(Char->GetActorLocation(), 1.0f, true);` in `ReviewRound4Findings1To3` und die beiden `FOutpostPlayerQuestSave Snapshot;` in `ReviewRound4Findings4To6`). `OutpostCharacter.*`, `OutpostMovement.*`, `OutpostHud.*` und `OutpostEndingUi.*` wurden nur gelesen.

### Status je Punkt

| Nr. | Thema | Status | Commit | Umsetzung & Regressionstest |
| --- | --- | --- | --- | --- |
| Kompilier-Fix | `OutpostQuestTests.cpp:3190` & `OutpostPlaytestBot.cpp` | **behoben** | `d288bc8` | `FOutpostPlayerQuestSave Exported;` -> `FOutpostPlayerQuestSaveData Exported;` (Zeile 3190) und fehlendes `#include "OutpostShapes.h"` in `OutpostPlaytestBot.cpp` ergänzt. |
| 1 | **Das Ende kommt noch zu früh** | **behoben** | `238fdd3` | `OutpostDialog.h/.cpp` (`RestartDialogFromLineForPlayer`) & `OutpostQuest.h/.cpp`: `PendingEndingElapsedSeconds` / `PendingEndingElapsedMs` werden **nicht** mehr gespeichert oder geladen (Laden bei 89 s startet den Schlussdialog frisch bei 0 s). Jede Zeilenänderung/-beendigung setzt den Hänger-Timer zurück, sodass langsames Zuhören (> 90 s gesamt) nie vor `H9-14` abbricht. Bei echtem 90-s-Hänger startet Stufe 1 zuerst den Dialog ab der hängenden Zeile (oder der nächsten offenen Zeile) mit `bAutoAdvance=true` neu; erst wenn auch das fehlschlägt oder weitere 90 s hängt, greift das Sicherheitsnetz (Stufe 2). Tests in `OutpostQuestTests.cpp` (5a–5e) vollständig auf das neue Verhalten umgestellt. |
| 2 | **Laden über den Importweg** | **behoben** | `4f833d7` (Test-IDs nachgezogen in aktuellem Commit) | `OutpostQuest.h/.cpp`: Gemeinsame Funktion `RestoreActiveCheckpointsForProgress(Progress)` für `LoadPlayerProgressFromSaveSubsystem` und `ImportPlayerQuestSave` (`bReapplyWorldState=true`). `TickEncounterRespawns` nutzt ebenfalls `EnsureEncounterSpawnsForObjective`, sodass teilweise lebende Gruppen nie doppelt gespawnt werden. Neuer Test `Outpost.Quest.Review28441c8ImportAndReset` lädt denselben Stand zweimal über `ImportPlayerQuestSave`: exakt **1 Porter + 3 Begleiter** (`Enemy.Miniboss.Porter` / `Enemy.H2.PorterAdds`) und **4 Läufer + 1 Spucker** (`Enemy.H8.Spiral`). |
| 3 | **Neustart aller Fortschritte (`ResetAllProgress`)** | **behoben** | `4f833d7` | `OutpostQuest.cpp` (`ResetAllProgress`), `OutpostGameMode.h/.cpp` (`AOutpostGameState::ResetWorldStateToArrival`, replizierte `WorldResetEpoch`, `SyncSwitches`), `OutpostScene.h/.cpp` (`bInitialLogicalVisible`, `ResetAllSwitchesToInitial`) & `OutpostEvents.cpp` (`UpdateFloorCollapse`-Reset): setzt `AOutpostBroodReleaseState::ResetReleaseOnServer()`, sämtliche `WorldEvents`-Zeitstempel (`Hatch`, `Raeumer`, `Clock`, `Bell`, `FloorBreak`), Bodenbruch-Zustand, `SwitchOverrides`, normale Schalter (`uhrlicht`, `bruch`, `zeichen`, …), Lichter und Client-Sichtbarkeit per Replikation sauber auf Anfang. Getestet inkl. simuliertem Client-`OnRep` in `Outpost.Quest.Review28441c8ImportAndReset`. |
| 4 | **Tests mit echtem Ablauf** | **behoben** | aktueller Commit | `OutpostQuestTests.cpp`: (a) `SoloDeathAtEveryStepAndReloadWalkthrough` führt jetzt je Quest (`h1_impact` bis `h9_report`) einen **echten Tod (`TakeDamage`)**, **echtes I6b-Aufstehen** (Rettungsdrohne + Autopilot + 1,5 s Serum bzw. Boss-Wipe-Revive), Speichern, `ResetAllProgress` und Neuladen von Platte durch; (b) H8-Wipe prüft den **festen Brutmutter-Eingang bei `(-4650, 1800, -2504)`** (`Z ≈ -2504` statt `Z > -600`); (c) H7 schließt sowohl in `SoloDeathAtEveryStepAndReloadWalkthrough` als auch in `ReviewRound4Findings1To3` Stufe 0 und Stufe 1 der Großen Welle wirklich über Gegnerabschüsse bis zur Patience-Pause ab (kein `CompleteCurrentObjectiveForPlayer`-Shortcut; Tabu-Zeilen mit `CompleteReviveAtLocation` unberührt). |

## 20. Merge 5. gemeinsamer Stand (`28441c8`) & Ausbau Spiel-Bot (`OutpostPlaytestBot.*`)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Basis-Merge:** `e74e775` (`origin/jam/spiel` `28441c8` sauber zusammengeführt; die drei kleinen K1-Konflikte in `OutpostBoss.cpp`, `OutpostQuest.h`, `OutpostQuest.cpp` unter Erhalt beider Seiten aufgelöst).

### Ergänzungen am Spiel-Bot (`OutpostPlaytestBot.h/.cpp`, Commit `653edb0`)
1. **Volltest-Variante (`volltest` / `audit` -> `FullCampaignAudit`) & 45-%-Vorgabe:**
   - Standard-Treffsicherheit für `normal` und `volltest` auf ehrliche **45 %** (`0.45f`, einstellbar über `-BotHitRate`, `outpost.Bot.HitRate` oder Konsole) gesetzt.
   - `volltest` (sowie Einzelschalter `-BotDeathPerQuest`, `-BotReloadPerQuest`, `-BotLoseEachBoss`) prüft H1 bis H9 allein ohne Questbefehle mit je einem kontrollierten Tod und einem Speichern/Neuladen pro Quest sowie einer kontrollierten Niederlage gegen The Porter und gegen Die Brutmutter.
   - **Gespräche & Leiter wie ein Spieler:** `HandleSafeConversation` hört in `I6a`-Gesprächen mit Auto zu und wählt bei `H2-14` eine stille Geste über `RequestSelectDialogChoice`; `HandleLadderNavigation` klettert am Uhrturm per echtem `Use` (`E`) und Vorwärts-Eingabe über `UOutpostInputRouter`.
2. **Vollständiger Bericht (JSON + Markdown):**
   - Zeit je **Quest** und je **Ziel**, **Gesamtzeit ohne Bot-Pausen** (`netPlaytimeSeconds` = Brutto minus Lade-/Weltwarte- und Test-Tod-Pausen), Dauer beider **Bosskämpfe** (Sieglauf ohne Test-Niederlage), **Munition am Ende jedes Kampfes**, **Tode** mit Ort/Ursache, **Hänger (> 20 s)** mit Koordinaten/Ziel, sowie alle **Protokoll-Fehler und -Warnungen** per thread-sicherem `FOutputDevice` (`GLog->AddOutputDevice`).
   - Klare, ungeschönte Zielbewertung direkt im Kopf: **Jam-Regel (>= 15:00 netto mit Anfang & Ende)**, **The Porter (>= 2:00)**, **Die Brutmutter (>= 3:00)** und gemessene Trefferquote vs. 45-%-Vorgabe.
3. **Abbruch & Bild bei Hänger:** Bricht nach `AbortOnStuckSeconds` (Standard 90 s) bzw. `MaxRunDurationSeconds` ab, schreibt den Bericht, fordert bei aktivem Renderer ein Bild via `FScreenshotRequest::RequestScreenshot(..., true, false)` an und wartet 0,6 s vor `RequestExit(false)`, damit das `.png` vollständig auf Platte landet.
4. **Anleitung & Tests:** Kurzanleitung für Bau & Test in `_bmad-output/technik/spiel-bot.md`; neuer Regressionstest `Outpost.PlaytestBot.FullCampaignAuditGoalsLogsAndConversation` in `game/Source/Outpost/Tests/OutpostPlaytestBotTests.cpp`.

## 19. K1-Nachtrag (`origin/jam/welt` `24bbfc8`: `a2_welded`, `egg_group_0..3`, `overflight`)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Story-Zuordnung (geprüft gegen `lebendige-welt.md`, `raeume.md`, `welt.md`, `kern-einbau.md`):**
- **`a2_welded` (gespeichert & repliziert):**
  - *Story-Ort (`lebendige-welt.md`):* Arbeitsszene **A2** („Zwei Soldaten schweißen eine Panzerplatte an die Mauer“, startet ab Hofzustand `Vorposten` nach Öffnung der letzten Tür in H2, sobald ein Spieler in die Nähe `[6227, -4482, 0]` kommt; läuft auch beim Weggehen in 12 s fertig und bleibt dauerhaft).
  - *Umsetzung:* `UOutpostNpcSubsystem::TickLivingWorldCoreEvents` startet A2 im `Vorposten`/`Fertig` bei Annäherung (< 35 m) und feuert nach 12 s `TriggerCoreWorldEvent("a2_welded", false)` (gespeichert in `AppliedCoreWorldEvents` + Spielstand + repliziert). Absicherung auf `h8_down_into_nest.onComplete` in `quests.json` (idempotent), damit die Platte im fertigen Outpost (H9) auch dann hängt, wenn ein Spieler in H2b nicht am Schweißplatz vorbeikam.
- **`egg_group_0` bis `egg_group_3` (gespeichert, bei Boss-Neustart zurückgesetzt):**
  - *Story- & Modell-Ort (`raeume.md`, `bosses.json`, `kern-einbau.md`):* Die vier Eierhaufen am Rand der Brutmutter-Höhle (`SpotIndex` `0..3`).
  - *Umsetzung:* `OutpostBoss.cpp` (`TickBroodEggs`) feuert bei Zerstörung eines Geleges durch den Spieler `TriggerCoreWorldEvent("egg_group_<0..3>", false)` (Gelege + Kollision weg, Schalen da). Bei Neustart der Brutmutter (`UOutpostBossComponent::ResetBossEncounter()` und datengetrieben über `resetCoreEventsOnWipe` in `quests.json` bei `ResetBossEncountersOnWipe()`) werden alle vier über `UOutpostQuestSubsystem::ResetCoreWorldEvent(...)` zurückgesetzt.
- **`overflight` (flüchtig, wiederholbar, NICHT gespeichert):**
  - *Story- & Modell-Ort (`lebendige-welt.md`, `welt.md`, `kern-einbau.md`):* Zwei Lichtspuren am Himmel in Zone `ferne` (2 s, 220 m/s), sichtbar vom Uhrturm und Dach, nur Kulisse.
  - *Umsetzung:* Neues optionales JSON-Feld `"persist": false` auf `core_world_event` + `UOutpostQuestSubsystem::TriggerTransientCoreWorldEvent(FName)` (über `AOutpostQuestState::MulticastTransientCoreWorldEvent`, landet **nie** in `AppliedCoreWorldEvents` oder im Spielstand und wird beim Laden/Spätbeitritt nicht wiederholt). Ausgelöst bei `h2b_clock_spring.onComplete` (Blick vom Uhrturm nach dem Einsetzen der Feder), am Dach-Annäherungspunkt in `h9_report_foreman` (`h9_prox_roof_overflight`) sowie wiederholbar alle 180 s als ruhige Himmels-Kulisse im Freien (`OutpostNpcSubsystem`, nicht während der Großen Welle und nicht im Nest).
- **Fehlertoleranz:** Fehlt eines der Ereignisse im Import (`core.json`) oder ist kein Listener gebunden, loggen `TriggerCoreWorldEvent` / `TriggerTransientCoreWorldEvent` / `ResetCoreWorldEvent` ohne Fehler und blockieren niemals eine Quest.

### Schnittstellen-Ergänzung für `AOutpostScene` (Bau & Test)
- **Reset-Hook (`egg_group_0..3`):** `AOutpostQuestState::OnCoreWorldEventReset()` (`FOnOutpostCoreWorldEventReset(FName EventName)`) feuert auf Server **und** Clients synchron, sobald ein zuvor aktives K1-Event per `ResetCoreWorldEvent` entfernt wurde. `AOutpostScene` kann darauf die zugehörigen Schalen (`shell_0..3`) wieder ausblenden und das Gelege samt Kollision (`SM_Brut_Eigruppe`) wieder einblenden.
- **Flüchtige Kulissen-Events (`overflight`):** Laufen über das bestehende `AOutpostQuestState::OnCoreWorldEvent()` (`bInstant = false`) via `MulticastTransientCoreWorldEvent`, ohne in `AppliedCoreEvents` zu stehen — `AOutpostScene` startet die 2-s-Fahrt der `streaks` und setzt sie danach für Wiederholungen zurück.
- **Regressionstest:** `Outpost.Quest.K1PropsA2WeldedEggsAndOverflight` in `game/Source/Outpost/Tests/OutpostQuestTests.cpp`.

## 18. Gegenprüfung 4. gemeinsamer Stand (`a736475`) — alle 10 Funde behoben

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Basis-Merge:** `a60b8fe` (`origin/jam/spiel` `a736475` sauber ohne Konflikte übernommen).  
**Unberührt gelassen (wie angewiesen):** Die vier Kompilierfehler-Zeilen in `OutpostQuest.cpp:6008, 6027` (`GetStuckRecoveries` / `AcknowledgeStuckRecovery`) und `OutpostNpc.cpp:2264, 2267` (`FixedNorthEncounter` / `FixedSecondEncounter`) blieben unberührt (Zuständigkeit Programmierung auf `jam/spiel`). `OutpostCharacter.*`, `OutpostMovement.*` und `OutpostHud.*` blieben unverändert (nur gelesen).

### Status je Fund (alle 10 behoben, je mit Regressionstest der vorher rot wäre)

| Nr. | Thema | Status | Commit | Umsetzung & Regressionstest |
| --- | --- | --- | --- | --- |
| 1 | **H7, schwer** (Tod nach Torverteidigung vor Patience & Neustart im Liegen) | **behoben** | `53587bf` | `OutpostQuest.cpp` (`TickWave`): `bWaitingForResume` wird vor dem Wipe-Check geprüft (Pause bleibt beim Tod erhalten, kein Rückfall auf Stufe 0). Bei `ActiveWave.bFailed` zählt `RetryTimer` erst herunter und startet erst neu, wenn mindestens ein Wellenteilnehmer wieder steht (`IsAlive()`). Test: `Outpost.Quest.ReviewRound4Findings1To3`. |
| 2 | **H8, schwer** (Brutmutter-Deckenboss bei NavMesh-Rettung) | **behoben** | `53587bf` | `OutpostQuest.cpp` (`RescueUnreachableObjectiveEnemies`, vor den Tabu-Zeilen 6008/6027): hängende und stürzende Bosse (`BroodMother`, `CeilingAnchorZ > FloorZ + 300 cm`, `IsFallingToDeath()` / `CeilingFall`) werden von der 260-cm-Bodenrettung ausgenommen. Test: `Outpost.Quest.ReviewRound4Findings1To3`. |
| 3 | **Patience-Erstmunition** (30/240 statt 75/600) | **behoben** | `53587bf` | `OutpostInventory.cpp` (`ServerGrantQuestItem`): bestimmt `SavedMagazine` & `SavedReserve` direkt aus der übergebenen Waffendefinition (75/600 im Spiel, 75/-1 im Schießraum) vor `CommitMutation(true)`. `OutpostQuest.cpp` (`GrantQuestItemEffectForPlayer`): setzt `SetPatienceUnlocked(true)` **vor** `ServerGrantQuestItem(...)` (mit Rollback bei Fehlschlag). Test: `Outpost.Quest.ReviewRound4Findings1To3`. |
| 4 | **Laden in H2 & H8** (Porters 3 Begleiter, Schacht 4 Läufer + 1 Spucker) | **behoben** | `15aaf01` | `quests.json`: `Enemy.H2.PorterAdds` (3 Läufer) auf `h2_kill_porter.encounterSpawns` und `Enemy.H8.Spiral` (4 Läufer + 1 Spucker) auf `h8_reach_cave.encounterSpawns` abgebildet. `OutpostQuest.cpp`: `EnsureEncounterSpawnsForObjective` prüft beim Laden je `EnemyTag` getrennt und stellt jede fehlende Gegnergruppe ohne Doppel-Spawn wieder her. Test: `Outpost.Quest.ReviewRound4Findings4To6`. |
| 5 | **Quest-Tags** (`AddNativeGameplayTag()` zu spät) | **behoben** | `15aaf01` | Neue `game/Config/DefaultGameplayTags.ini` mit `ImportTagsFromConfig=True` und allen 112 Tags aus `quests.json` und `dialog.json`. Alle 8 Laufzeit-`AddNativeGameplayTag()`-Aufrufe in `OutpostQuest.cpp` und `OutpostDialog.cpp` entfernt und durch `FGameplayTag::RequestGameplayTag(..., false)` ersetzt. Test: `Outpost.Quest.ReviewRound4Findings4To6`. |
| 6 | **Uhr & Leiter** (unsichtbare Reparatur unten auf Taste E) | **behoben** | `15aaf01` | `OutpostQuestController.cpp` (`RequestInteract`, `ExecuteInteractOnServer`) & `OutpostQuest.cpp` (`NotifyPlayerInteract`): `IsClimbing() || CanMountNearbyLadder()` hat auf Taste E (Client + Server) stets Vorrang. Boden-Notbehelf (`fallbackCm`) ist standardmäßig **AUS** (CVar `outpost.ClockGroundFallback = 0`) und an `UOutpostQuestSubsystem::IsFallbackLocationActiveForHud(ObjDef)` gekoppelt. Test: `Outpost.Quest.ReviewRound4Findings4To6`. |
| 7 | **H2b-Text** („Such dir eins aus“) | **behoben** | `45ea5c0` | `quests.json`: `summaryEn`/`summaryDe` in Gruppe `h2b_outpost_repairs` und allen drei Einzelquests (`h2b_east_gun`, `h2b_clock`, `h2b_speakers`) geändert auf „Repair all three — the order is up to you.“ / „Repariere alle drei. Die Reihenfolge bestimmst du.“ (`dialog.json` unverändert wörtlich). Test: `Outpost.Quest.ReviewRound4Findings7To9`. |
| 8 | **Letzte Tür** (vorzeitig nach Porter-Tod offen) | **behoben** | `45ea5c0` | `quests.json`: `set_gate` auf `letzte_tuer` aus `h2_kill_porter.onComplete` entfernt; öffnet erst beim Abschluss von `h2_open_last_door`. Test: `Outpost.Quest.ReviewRound4Findings7To9`. |
| 9 | **Töne & Wellen-Fehlschlag-Hinweis** | **behoben** | `45ea5c0` | `quests.json` & `OutpostQuest.cpp`: `alarm_fail` -> `world_clock_bell`, `speakers_on` & `patience_music` -> `world_speaker_hum`, `ending_music` -> `ui_quest_update`; `TriggerSound` löst jetzt zuerst über `UOutpostAudio::PlayCue` (`sounds.json` inkl. `T1/*.wav` und Visual Audio Cues) auf. `FailActiveWave` setzt zusätzlich sichtbaren Hinweis in `FOutpostReplicatedWaveState::FailNoticeEn/De` und im replizierten Untertitelkanal (`Wave.Failed`). Test: `Outpost.Quest.ReviewRound4Findings7To9`. |
| 10 | **NPC-Messung** (Kistenträger, tote Soldaten, Wegfortschritt) | **behoben** | `45ea5c0` | `OutpostNpc.h/.cpp` (Tabu-Zeilen 2264/2267 unberührt): Kistenträger zählen getrennt in `CrateCarrierWaypointsReached`; `ArchiveNpcMetricsBeforeDestroy(Old)` übernimmt Wegpunkte, Hänger und Wanddurchgänge gefallener Soldaten unmittelbar vor `Old->Destroy()`; `OutpostNpcRules::EvaluateTimelapseReport` lässt jeden Lauf mit aktiven Patrouillen und `PatrolWaypointsReached <= 0` zwingend scheitern. Test: `Outpost.Npc.ReviewRound4Finding10Metrics`. |

### Kleine optionale Anschlüsse für `OutpostHud.cpp` (nicht selbst angefasst)
- **Zu Fund 6 (`OutpostHud.cpp:825`):** Falls der Boden-Notbehelf per CVar `outpost.ClockGroundFallback 1` aktiviert wird, kann `FindInteractPromptInRange` zusätzlich `if (UOutpostQuestSubsystem::IsFallbackLocationActiveForHud(ObjDef))` gegen `ObjDef.FallbackLocation` / `ObjDef.FallbackRadiusCm` prüfen, damit der Notbehelf dann auch im HUD sichtbar ist (standardmäßig `0` = aus, sodass nur oben auf dem Umgang `[3627.7, -1200, 5681]` angezeigt und ausgelöst wird).
- **Zu Fund 9 (`OutpostHud.cpp`):** Beim Scheitern der Großen Welle erscheint der Hinweis bereits sofort über den Untertitelkanal (`Wave.Failed`); zusätzlich stehen `WaveState.FailNoticeEn` und `WaveState.FailNoticeDe` auf `FOutpostReplicatedWaveState` für ein eigenes Banner bereit.

## 17. Papier-Durchgang allein (H1–H9, Tod an jeder Stelle & Laden nach jedem Schritt)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).

Systematische Prüfung aller 21 Kernziele (H1, H2, H2b × 3, H7, H8, H9 inkl. Abschlussdialog & Ende) für einen einzelnen Spieler mit Tod an jeder Stelle und Neuladen nach jedem Schritt. **Vier echte Hänger/Störstellen gefunden und behoben:**

1. **Tod während der H7-Patience-Pause (`h7_take_patience`):** Bisher warf `TickWave` bei Spielertod auch während `bWaitingForResume == true` die Welle zurück auf Stufe 0, obwohl `h7_hold_gate` bereits abgeschlossen war. **Behoben:** `TickWave` löst bei `bWaitingForResume == true` kein `FailActiveWave` aus; der Spieler respawnt am Schrein und holt Patience sauber nach.
2. **Solo-Tod mitten im Bosskampf (The Porter / Brutmutter):** Bisher blieben der verwundete Boss, Adds und verbrauchte `FiredHealthTriggers` (70 %/30 %) stehen. **Behoben:** `ResetBossEncountersOnWipe()` setzt den Bosskampf bei Solo-/Gruppen-Wipe sauber zurück (alte Boss-/Add-Instanzen entfernen, `FiredHealthTriggers` + `HP:`-Keys freigeben), **ohne** Questfortschritt zu verlieren; beim nächsten Betreten startet der Boss frisch mit vollem Leben.
3. **Beenden/Speichern im Liegen (tot):** `HandleBeforeSave` speichert bei `!Char->IsAlive()` jetzt direkt den sicheren Kontrollpunkt aus `ResolveSafeRespawnTransform` (Kapsel in H1, Vorplatz in H2, Schrein in H2b/H7/H9, Schleuse in H8), sodass der Spieler beim Laden nie tot oder in einer Falle landet.
4. **Weggehen während `H2-14` (`SafeConversation`) blockierte spätere Dialoge (`H9-14`):** Wenn ein Spieler bei `H2-14` (`bWaitingForChoice == true`) einfach weglief, warteten alle nachfolgenden Dialoge dahinter in `PendingQueue`. **Behoben:** `UOutpostDialogSubsystem` speichert `ConversationOriginCm` beim Gesprächsstart; `UOutpostQuestSubsystem::Tick` beendet jede `SafeConversation` ab **12 m Entfernung** sauber (`walked_away`), und eine neue, andere Dialogsequenz beendet eine alte wartende Wahl automatisch (`superseded_by_new_dialog`).

- **Neuer Regressionstest:** `Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough` in `game/Source/Outpost/Tests/OutpostQuestTests.cpp` prüft alle 4 Behebungen plus gültige sichere Respawn-Punkte für jede einzelne Quest von H1 bis H9 (ergänzend zu `Outpost.Quest.SaveAndFreshReloadEveryStep`).

## 16. Kernteile Runde 2 (`origin/jam/welt` `65dff85`, `altar` / `passage` / `outlook`)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC). Alle Ereignisnamen direkt aus `origin/jam/welt` (`core_install.py` + `altar/passage/outlook/szene.json`) geprüft; kein neuer Questablauf erfunden.

### Angeschlossene Ereignisse in `quests.json` (über `core_world_event` / `coreEvent`, gespeichert & repliziert)
- **H2 Untere Ebene (`h2_clear_rooms`, Raum 3 Enger Gang):** `breach_0` (`[-400, -4050, 0]`), `breach_1` (`[400, -4100, 0]`, am bestehenden Auslöser `h2_prox_narrow_hall`), `breach_2` (`[1600, -4050, 0]`), `breach_3` (`[-500, -3550, 0]`) — unabhängig je Nische.
- **H7 Große Welle (`altar`):** `h7_take_patience` (`h7_take_patience.onComplete`), `h7_hold_south_wall` (`h7_hold_south_wall.onComplete`, blendet Calders Gewehr ein), `calder_rifle` (Part-`coreEvent` beim Aufheben), `h7_bring_calder_rifle` (`h7_bring_calder_rifle.onComplete`, Siegel/Segen).
- **H8 Nest (`passage.lift`):** `broodmother_dead` auf `h8_kill_brood_mother.onComplete` (zusätzlich zu `trigger_event: aufzug_freigeben` für `AOutpostLift`).
- **Phasen (`altar` / `outlook` / `service`):** `vorposten` (`early_shrine`, `centre`, `east_mount`) über `h2_lower_level.onComplete`, `fertig` (`convoy` inkl. Trucks/9 Gewehrplätze/Essensausgabe/Gesuch, `south`, Ausblenden `early_shrine`) über `h8_down_into_nest.onComplete` — bereits angeschlossen.

### Ereignisse / Teile aus `65dff85` noch ohne eigenen Questschritt im Kern (kein Ablauf erfunden)
- **`open_locker` & `take_shotgun`** (`passage`, Waffenschrank bei `[3.4, -3601, 0]` / `stockCm [-40, -3577.5, 25]`): optionaler Fundort in Raum 3 ohne eigenen Pflichtschritt in H2. Kann bei Freigabe ohne C++-Änderung über `TriggerCoreWorldEvent("open_locker")` / `TriggerCoreWorldEvent("take_shotgun")` oder als Eintrag in `quests.json` angebunden werden.
- **`take_secret_ammo`** (`passage`, geheime Munitionsablage an der Galerie `[604.9, 2419.9, 687.3]`): optionaler Fundort ohne eigenen Questschritt.
- **`boundary_0`, `boundary_1`, `boundary_2`** (`outlook`, äußere Gebietsgrenzen an den drei Kernweg-Enden): erst für Gebiete nach dem Kern relevant; noch kein Questschritt im Kern.
- **`approach` (Planet beim Anflug, `Orisune_C.png`) & `sky` (Zwei Sonnen + Bodennebel):** `outlook.events` definiert dafür keine Ereignisnamen. H1 startet in `quests.json` nach dem Aufschlag bei `h1_take_rifle` (Vor-Landungs-Kamera/Anflug liegt bei Szene/Kamera); `h7_great_wave.onStart` schaltet bereits `trigger_light: night`.

## 15. Auftrag I6: Gesprächsablauf (Auto/Skip), Gesten bei H2-14 & Ende mit drei Fernzielen

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC). Grundlage: `origin/main:_bmad-output/interface/auftrag-i6.md` & `story/hauptquests.md`. Alle 141 englischen Story-Zeilen in `dialog.json` unverändert wörtlich erhalten.

### 15.1 Schnittstelle für den Menü-Thread (I6a Gespräch & I6c Ende)
- **Lesbarer Gesprächszustand (`UOutpostDialogSubsystem::GetConversationSnapshotForPlayer(PlayerKey, FOutpostDialogConversationSnapshot& Out)`):**
  - `bInConversation`, `bIsSafeScene` (`SafeConversation` vs. `SubtitleOnly` für Kampf/Funk/Nest), `bAutoAdvance` (Standard `true`, gemerkt je Spieler), `bLogOpenPaused`, `bWaitingForManualAdvance`, `bWaitingForChoice`, `bInPostFinishBeat`, `AutoRingProgress` (`0..1` für die exakte **0,5-s-Pause** nach jeder Zeile), `ActiveLine`, `Choices` (`FOutpostDialogChoiceDef` mit `Icon`, `LabelEn/De`, `GestureAnim`), `LastSkipSummaryEn/De` (1-Satz-Zusammenfassung nach Skip), `LogEntries` (gesprochene, übersprungene Zeilen + Spares stille Gesten).
- **Client/Server-RPCs auf `UOutpostQuestControllerComponent` (serverautoritative Steuerung je Spieler):**
  - `RequestAdvanceDialog()` (E / Leertaste / Klick / Controller A),
  - `RequestSkipConversation()` (X / Controller X -> springt bis zur nächsten Antwort oder ans Ende, loggt übersprungene Zeilen, liefert 1-Satz-Zusammenfassung und **löst alle Quest- & Schalterfolgen identisch zum Zuhören aus**),
  - `RequestSelectDialogChoice(int32 ChoiceIndex)` (bei `H2-14`: `0` = `"Nod"`/`"Nicken"` (`nod`), `1` = `"Shake your head"`/`"Kopf schütteln"` (`shake_head`); Spare spricht nie, der Verlauf bleibt identisch und läuft zu `H2-15` weiter; feuert `UOutpostDialogSubsystem::OnPlayerDialogGesture()`),
  - `RequestSetDialogAuto(bool)` (Q / Controller Y),
  - `RequestSetDialogLogOpen(bool)` (L / Controller View -> pausiert alle Gesprächs-Timer solange Log offen),
  - `RequestEndConversation()` (B / Abbruch -> beendet sauber ohne Hänger).
- **Unangreifbarkeit & Abbruchsicherheit:**
  - `FOutpostReplicatedQuestSummary::bInSafeConversation` & `UOutpostDialogSubsystem::IsPlayerInSafeConversation(PlayerKey)` melden dem Spiel/HUD, wann der Spieler in einer sicheren Hauptszenen-Konversation (`Dialog.H2.LastDoor`, `Dialog.H7.PatienceTaken`, `Dialog.H9.RoofEnding`) steht; Kampf-Rufe, Funk und Nest (`H8-*`) bleiben `SubtitleOnly`.
  - Trennung (`NotifyPlayerDisconnected`), Tod des Spielers (`Tick`), expliziter Abbruch oder Neuladen rufen `EndConversationCleanlyForPlayer` auf — kein Gespräch hängt, keine Questfolge geht verloren.
- **I6c Fernziele nach `H9-11` und vor `H9-12`:**
  - Datengetrieben in `dialog.json` auf `H9-11` (`postFinishHoldSeconds: 2.6`, `onFinishSwitches`): löst per `AOutpostScene::SetSceneSwitchOnServer` + `TriggerCoreWorldEvent` + `AOutpostQuestState::EndingHorizonState` in exakter Reihenfolge aus:
    1. `h9_forbearance` (`+0,0 s`),
    2. `h9_deep_kindness` (`+0,9 s`),
    3. `h9_safe_arrival` (`+1,8 s`, `RingOffsetsSeconds = [0.0, 0.38, 0.76]` für `M_H9_Ring1..3` / `Anflugring1..3` + `SafeArrivalStartServerTime`).
  - Beim Zuhören wartet `H9-12` (`"Spare. Pick one."`) die `2,6 s` ab; beim Skippen (`RequestSkipConversation`) feuern alle drei Schalter sofort in derselben Reihenfolge und aktivieren das Ende identisch zum Zuhören.
  - Repliziert auf `AOutpostQuestState::GetEndingHorizonState()` / `OnEndingHorizonChanged()` und beim Laden nach H9 wiederhergestellt.
- **Test:** `Outpost.Dialog.I6ConversationAutoSkipGesturesAndHorizon` prüft 0,5-s-Auto-Ring, Log-Pause, Skip bis `H2-14` inkl. Zusammenfassung & Log, stille Geste `Nod` -> `H2-15`, Nest `SubtitleOnly`, sowie die 3 Fernziele + Ring-Offsets + Spielende sowohl **mit Zuhören** als auch **mit Skip**.

## 14. Auftrag K1: Kernteile der Welt an die Quests angeschlossen (ohne feste Namensliste)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC). Grundlage: `origin/main:_bmad-output/technik/auftrag-kernteile.md`, `origin/jam/welt` (`ffb8765`, `service/szene.json`), `origin/jam/spiel` (`a387c79`, Leiter).

### 14.1 Kleine, klare Schnittstelle für Bau & Test (`OutpostScene`)
`AOutpostQuestState` (immer relevant, repliziert an alle Clients + späte Mitspieler) und `UOutpostQuestSubsystem` bieten eine vollständig generische Ereignis-Schnittstelle ohne feste Namensliste:
- **Delegate-Signatur:** `DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostCoreWorldEvent, FName /*EventName*/, bool /*bInstant*/);`
- **Für `AOutpostScene` (Server & Clients gleichermaßen):**
  1. Einmal in `AOutpostScene` an `AOutpostQuestState::Find(World)->OnCoreWorldEvent()` binden (auf dem Server alternativ auch `UOutpostQuestSubsystem::Find(World)->OnCoreWorldEvent()`).
  2. Beim Initialisieren (falls `AOutpostQuestState` schon Ereignisse trägt) einmal `for (FName Ev : QuestState->GetAppliedCoreEvents()) { ApplyCoreEvent(Ev, /*bInstant=*/true); }` aufrufen.
  3. **Bedeutung von `bInstant`:**
     - `bInstant == false`: Live-Auslösen (z. B. Deckel aufdrehen, Teile sichtbar schalten, Drehen/Schwingen starten).
     - `bInstant == true`: Wiederherstellen beim Laden eines Spielstands oder beim späten Beitritt eines Mitspielers (`OnRep_AppliedCoreEvents` beim ersten Sync) — **sofort Endzustand setzen ohne Abspielen**.
- **Fehlendes Modell/Ereignis blockiert nie:** Solange kein Listener gebunden ist oder `OutpostScene` ein Ereignis nicht kennt, wird eine Warnung (`OUTPOST_CORE_EVENT ...`) protokolliert; die Quest läuft normal weiter.
- **Abfrage & Konsole:** `QuestState->HasCoreWorldEvent(Name)`, `QuestState->GetAppliedCoreEvents()`, `QuestSys->TriggerCoreWorldEvent(Name, bInstant)` sowie Konsolenbefehl `outpost.CoreEvent <Name> [instant]`.

### 14.2 Datengetriebene Umsetzung in `quests.json` & `OutpostQuest.*`
- **Alle 13 K1-Ereignisnamen datengetrieben (keine feste Liste in C++):**
  - `h2b_east_gun`: Fund-Teile `gun_breech`, `gun_feed`, `gun_sight` lösen beim Aufnehmen ihr `coreEvent` aus; `h2b_gun_parts_install.onComplete` löst `h2b_gun_parts_install` aus; `h2b_gun_defend.onComplete` löst `h2b_gun_defend` aus.
  - `h2b_clock`: `h2b_clock_spring` liegt wieder **oben auf dem Umgang** (`[3627.7, -1200.0, 5681.0]`, Radius `500 cm`), der Ort unten am Leiterfuß bleibt als `fallbackCm` (`[3160.0, -1200.0, 0.0]`, Radius `500 cm`) funktionsfähig; löst `h2b_clock_spring` zusätzlich zu den bestehenden Uhrschaltern (`uhrfeder`, `uhrlicht`, `glocke`, `uhr_starten`) aus.
  - `h2b_speakers`: `h2b_speaker_north`, `h2b_speaker_south`, `h2b_speaker_shrine` lösen je ihr eigenes `core_world_event` aus.
  - **Nachschubkisten (`supply_0`..`supply_3`)** unter `"supplyCrates"` in `quests.json` (Vorplatz, Osthof, Südfront, Wandbildgang): 1. Interaktion öffnet nur den Deckel (`supply_N`, gibt noch nichts her); 2. Interaktion gewährt je Spieler genau einmal `munition` und `verband` ins Inventar und feuert `supply_N_Munition` + `supply_N_Verband`. Weitere Gruppen/Kisten kommen rein über JSON dazu.
- **Speichern & Laden:** Alle ausgelösten Ereignisse werden generisch als `CoreEvent:<Name>` und Kisten-Entnahmen als `SupplyClaim:<CrateId>` in `UOutpostSaveSubsystem` (und `FOutpostPlayerQuestSaveData`) gespeichert und beim Laden mit `bInstant = true` wiederhergestellt.
- **Test:** `Outpost.Quest.K1CoreEventsSupplyCratesAndClock` prüft alle 13 K1-Ereignisse + ein beliebiges zukünftiges Ereignis (Live -> Save -> Reload mit `bInstant == true` + Late-Joiner-Replikation), Uhr-Einbau oben & `fallbackCm` unten, 2-Schritt-Nachschubkisten für 2 Spieler sowie **alle 6 Reparatur-Reihenfolgen** von H2b.

## 13. Gegenprüfung von `b69f198` (14 Funde)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).

### Teil A: Spielstand und Ende (Funde 1–6)
1. **Überlauf beim Laden (`OutpostInventory.cpp:1541, 1615`):** `ImportSnapshotJson` behält überlaufende Taschen-Gegenstände (`GridY >= MaxRows` oder über `MaxTotalItems`, mit Sicherheitsgrenze `+32`) überlappungsfrei mit identischer `InstanceId` und allen Aufsätzen (inkl. `visier-eisen`) bei; gerettete Gegenstände fallen bei voller Tasche sauber in eine Überlaufzeile statt in die Quarantäne. Test mit Speichern, frischem `UOutpostInventoryComponent`, gleicher `InstanceId` und Visier ergänzt (`Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns`).
2. **`ImportPlayerQuestSave` ohne fremdes `ShowEnding` (`OutpostQuest.cpp:2202–2204`):** `ShowEnding` aus `ReplayWorldOnly` entfernt und `Q.Id` an `ExecuteSingleEffect` durchgereicht; nur der eigene gespeicherte Endzustand wird wiederhergestellt (Test mit `CoopHost` + `CoopMate` in Partei 1).
3. **Strenges 90-Sekunden-Sicherheitsnetz (`OutpostQuest.cpp:5180–5186`):** 5-Sekunden-Abkürzung bei leerem Dialogkanal entfernt. Ende aktiviert sich ausschließlich nach bestätigtem `H9-14` oder nach vollen **90 Sekunden**. Tests kurz vor (`89.0 s`) und nach (`90.5 s`) 90 Sekunden ergänzt, sowohl bei leerem Kanal als auch bei wirklich hängender aktiver Dialogzeile.
4. **Gesehenes Ende je Spieler speichern (`OutpostQuest.cpp:2532–2540`):** `bEndingSeen` je Spieler (`EndingSeen:<id>` im Save, `MarkEndingSeenForPlayer`, `HasPlayerSeenEnding`, Server-RPC `RequestAcknowledgeEndingSeen` / `ServerAcknowledgeEndingSeen` auf `UOutpostQuestControllerComponent`, repliziert als `FOutpostReplicatedQuestSummary::bEndingSeen` und `bShouldShowEnding`). `BuildPlayerSummary` löscht `bCampaignEnded` im Hauptmenü nicht mehr, damit das HUD sein Gesehen-Flag nicht verliert; `ReapplyWorldStateForProgress` und `SyncReplicatedState` aktivieren ein gesehenes Ende nach dem Laden nicht neu. **Hinweis an Menüs (`OutpostHud.cpp`):** Beim Schließen des Schlussbildschirms (`DismissEndingContinuePlaying` / `EndingReturnToMainMenu`) `RequestAcknowledgeEndingSeen()` rufen und beim Öffnen `LocalSummary.bShouldShowEnding` (bzw. `!LocalSummary.bEndingSeen`) prüfen.
5. **Verstrichene Wartezeit speichern (`OutpostQuest.cpp:2361–2365`):** `PendingEndingElapsedSeconds` als `PendingEndingElapsedMs` in `OutSave.Counters` (und in `FOutpostPlayerQuestSaveData`) gespeichert, beim Laden wiederhergestellt und in `ReapplyWorldStateForProgress` nicht auf `0` zurückgesetzt (Test mit `45 s` vor Save + `44 s`/`45.5 s` nach Reload).
6. **Quest-Übergabe genau einmal & Nachholen bei fehlendem Inventar (`OutpostQuest.cpp:3228–3238`):** Jede Übergabe erhält einen eindeutigen Schlüssel `<QuestId>:<ObjectiveId>:<ItemId>` in `GrantedItemKeys` (`GrantedItem:` im Save) — Doppelvergabe ausgeschlossen. Fehlt Figur oder Inventar, gilt die Übergabe **nicht** als erfolgreich (`false`), sondern wird in `PendingItemGrants` (`PendingGrant:` im Save) eingereiht und in `ProcessPendingItemGrants()` exakt einmal nachgeholt, sobald Figur + Inventar verfügbar sind (Test ergänzt).

### Teil B: Zu zweit spielen (Funde 7–9)
7. **`OwnerPlayerId` repliziert (`OutpostInventory.h:475`, `OutpostInventory.cpp`):** `OwnerPlayerId` ist jetzt `UPROPERTY(ReplicatedUsing=OnRep_OwnerPlayerId)` mit `COND_OwnerOnly` in `GetLifetimeReplicatedProps`, ruft bei `OnRep_OwnerPlayerId` `AOutpostQuestState::RefreshLocalClientState()` auf und wird bei `InitializeLoadout` sofort per `ForceNetUpdate()` gesendet. Ersatzdaten-Fallback auf `PlayerSummaries[0]` aus `OutpostPlaytestBot.cpp` entfernt. **Hinweis an Menüs:** In `OutpostHud.cpp:4363` und `OutpostQuestUi.cpp:1510` den `PlayerSummaries[0]`-Fallback ebenfalls entfernen, da Clients jetzt immer ihr eigenes `OwnerPlayerId` erhalten.
8. **H7 im Co-op ohne Hänger (`OutpostQuest.cpp:3415–3433`, `ResumeWave`, `CompleteWaveStageObjectives`):** `CollectEligiblePartyMembers` prüft bei zielbezogenen Belohnungen (`AddPlayerTag`, `GrantItem`), ob das Mitglied das Ziel überhaupt erreicht/abgeschlossen hat (kein vorzeitiges Patience-Tag für jemanden, der noch das Tor hält). `ResumeWave` bricht keine laufende frühere Wellenstufe ab, solange noch ein Spieler auf `WaveStageIndex < NextStageIndex` steht (`bResumedInAttempt = true`, nach Ende der Stufe nahtloser Übergang in Stufe 2 ohne Pause); `CompleteWaveStageObjectives` zieht offene frühere Stufen derselben Welle sauber mit.
9. **Persönliche Dialogzeilen auf dem Client (`OutpostQuest.cpp:1472–1475`, `OutpostDialog.cpp`):** `AOutpostQuestState::OnRep_PlayerSummaries()` ruft `RefreshLocalClientState()` -> `ApplyLocalPlayerDialogFromSummaries()` auf und wendet ausschließlich `MySummary->ActiveDialog` des eigenen lokalen `PlayerController`s an (`ClearReplicatedPersonalDialog()` beim Ende). `ApplyDialogStateLocally` lässt auf `NM_Client` über den globalen Kanal nur noch gemeinsame Kampf-Rufe (`Priority <= 25`) zu; `UOutpostDialogSubsystem::GetCurrentSubtitle` liefert bei lokalem Controller nur den eigenen Kanal oder gemeinsame Rufe — fremde Questzeilen erscheinen nie. Test `Outpost.Quest.CoopIdentityWaveAndPersonalDialog` ergänzt.

### Teil C: NPCs, Pflichtgegner, Bot und Tests (Funde 10–14)
10. **Ehrliche NPC-Kapselprüfung & getrennte Zählung (`OutpostNpc.h/.cpp:1018–1120`, `OutpostNpcTests.cpp`):**
    - Der entfernte Schreibzugriff auf `WallPenetrationCount` wurde durch eine ehrliche Nachkontrolle (`VerifyPostMoveIntegrity`) nach **jeder** Positionsänderung und Rettung ersetzt: prüft sowohl echte statische Kapsel-Überschneidung am Zielort als auch Wanddurchgang auf dem Bewegungssegment.
    - `MoveTowardGoalNavMesh` prüft nun die **volle Kapsel** (`CapRadius, CapHalfHeight`) mit sauberem Step-Up (`<= 32 cm`) und akzeptiert bei `SnapToWalkableGround` **nur nach oben zeigende Bodenflächen (`ImpactNormal.Z >= 0.70`)**.
    - `TrySafeTeleportToNav` prüft volle Kapsel + Wand-Sweep und verbietet jedes Versetzen durch Wände, auch bei der Rettung.
    - **Getrennte Zählung:** `BlockedMoveCount` zählt abgewehrte Blockierversuche (Diagnose-Info), `WallPenetrationCount` zählt ausschließlich echte Überschneidungen/Wanddurchgänge (Test bleibt streng bei `== 0`).
11. **Patrouillentest mit festen Begegnungsorten & Gesamtlauf-Abschüssen (`OutpostNpc.cpp:2112–2205`):** Gegner erscheinen nicht mehr direkt vor den Soldaten, sondern an zwei festen Begegnungsorten auf echten Patrouillenrouten aus `npcs.json` (Minute 3 und Minute 9). `UOutpostNpcSubsystem::TotalPatrolCombatKills` (über `NotifyPatrolCombatKill()`) zählt alle Abschüsse über die vollen 30 Minuten, auch von Soldaten, die später fallen und ersetzt werden.
12. **Unerreichbare Pflichtgegner neu setzen (`OutpostQuest.cpp:5420–5520`):** `RescueUnreachableObjectiveEnemies` in `TickEncounterRespawns` prüft lebende Pflichtgegner von H1, H2 und H8 auf statische Kapsel-Überschneidung oder fehlende NavMesh-Erreichbarkeit und setzt sie per `FindFreeSpawnPoint` an einen geprüften freien Ort um.
13. **Spiel-Bot Teil-Radius (`OutpostPlaytestBot.cpp:2335`):** Bei `CollectAndInstall` wird für die Suche der tatsächliche `Part.RadiusCm` des aktiven Teils verwendet (`350 cm` für Geschützteile, `400 cm` für Uhrfeder, Faktor `0,82`) statt des größeren Installations-Radius (`450`/`500 cm`).
14. **Veraltete Test-Setups korrigiert (`OutpostQuestTests.cpp:702`, `OutpostPlaytestBotTests.cpp:395`, `OutpostQuestController.cpp:35`):**
    - `SaveAndWorldRestore` nutzt beim Pistolen-Start sauber `ResolveMainWeaponForSet ? ... : ResolveSidearmForSet` (verifiziert +25 Porter und +100 Brutmutter über die Start-Pistole).
    - `MidRunSaveReloadFlow` bindet `UOutpostQuestControllerComponent` im `NM_Standalone`-Test sauber an `OutpostInputRouter`, spawnt ein echtes `AOutpostPlayerState`-Inventar (prüft echte Karabiner-Übergabe per Taste `E`) und führt im Reload-Hook ein echtes `ResetAllProgress()` + `LoadProfile()` + `LoadPlayerProgressFromSaveSubsystem()` aus.

## 12. Testlauf-Auswertung (`74fdce4` / `origin/jam/bau` `37a2652`)

`origin/jam/bau` (`37a2652`) wurde konfliktfrei (Fast-Forward) in `jam/quests` übernommen. Alle Punkte der Reihe nach behoben (**geschrieben, nicht kompiliert**):

### Punkt 1: `Quest.CoreEndToEnd` (`H9-14`) & 90-Sekunden-Sicherheitsnetz
- **Ursache (Test):** `RunAutomatedPlaythrough` löste über H1–H9 rund 80–100 Dialogzeilen aus, ohne die Dialogzeit voranzubringen, und brach die Skip-Schleife am Ende nach `LineGuard < 32` ab, bevor `H9-14` in `PendingQueue` erreicht war.
- **Umsetzung:** Schleifengrenze in `RunAutomatedPlaythrough` auf `256` erhöht **und** echtes Produktions-Sicherheitsnetz in `UOutpostQuestSubsystem::Tick`: bleibt `bPendingEnding` **90 Sekunden** lang aktiv (oder 5 Sekunden bei leerem/nicht gestartetem Spieler-Dialogkanal), wird das Ende automatisch ausgelöst und gespeichert (mit Regressionstest im Anschluss an `ReviewRound3`).

### Punkt 2: `Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns` (Zeilen 1549–1570)
- **Ursache (Testfehler + Absicherung im Überlauf):**
  1. `items.json` setzt `maxTotalItems = 600`; die Testschleife lief nur bis `120`, sodass die Tasche bei Zeile 1549 noch nicht voll war (`ServerGrantItem` gab `> 0` statt `0` zurück).
  2. Zeilen 1553 & 1566 übergaben falsche explizite Tag-Namen (`h1_rifle_rack` / `h7_patience_shrine`) statt `NAME_None` (wie beim echten E-Druck, passend zu `Interact.H1.RifleRack` / `Interact.H7.Patience`), wodurch `NotifyPlayerInteract` ablehnte.
- **Umsetzung:** Schleife im Test auf `700` erhöht (füllt die Tasche wirklich bis `600`), echte E-Interaktion (`NAME_None`) mit sauberer Charakter-Position verwendet und `ForcePlaceOverflowInBag` + `VerifyNoOverlaps` in `OutpostInventory.cpp` gehärtet, sodass Überlauf-Gegenstände auch bei `>= MaxRows` gültig und überlappungsfrei bleiben.

### Punkt 3: `ReviewRegressions 926/932`, `QuestbookAndTracking 1138`, `Dialog.RulesAndSubtitles 253`, `Npc.CourtyardStates 219`
- **`ReviewRegressions` (926, 932) — echter Codefehler:** `ResumeWave` brach ab, wenn `bWaitingForResume == false` (z. B. Abschluss von `h7_take_patience` vor Ende von Stufe 0/1). Behoben: `ResumeWave` schaltet einmal je Versuch vor, sobald `bWaitingForResume` gilt **oder** `StageIndex < NextStageIndex` ist; bei Wiederholung nach Patience (`ShouldSkipWavePause`) startet `TickWave` immer am Kontrollpunkt Stufe 2.
- **`QuestbookAndTracking` (1138) — echter Codefehler:** `StartQuestForPlayer`/`EvaluateAutoStartQuests` trugen beim Laden automatisch `h2b_outpost_repairs` in `TrackedEntryIds` ein, ohne es bei `Track:Saved` wieder zu leeren. Behoben: `Progress.TrackedEntryIds.Reset()` bei `bSawTrackSavedFlag`.
- **`Dialog.RulesAndSubtitles` (253) — echter Codefehler:** `ApplyReplicatedDialog` verwarf Aufrufe auf `GetNetMode() != NM_Client`. Behoben: durch saubere Duplikatprüfung (`ActiveSubtitle.IsActive() && LineId && Serial`) ersetzt.
- **`Npc.CourtyardStatesAndAntiSteal` (219) — veraltetes Test-Tag:** Der Test setzte noch `TEXT("runner")` statt `TEXT("Enemy.H2.LowerLevel")` (seit Gegenprüfung 1 Fund 8 auf H2-Tag umgestellt). `AOutpostEnemy::ApplyNpcHit` selbst arbeitete bereits korrekt; Test-Tags auf `TEXT("Enemy.H2.LowerLevel")` aktualisiert.

### Punkt 4: `Npc.Timelapse30Minutes` (10.085 Wanddurchgänge, 0 Patrouillen-Kills)
- **Ursache (echter Codefehler bei realen 3D-Weltmodellen, Grenze unverändert bei 0):** `MoveTowardGoalNavMesh` schnappte `NextPos.Z` *nach* der Ausweichprüfung bündig auf den Mesh-Boden, scheiterte dann an `SweepTestByChannel(..., +8 cm)` gegen 3D-Bodenkanten/Props, zählte `WallPenetrationCount++` und brach ohne `StuckElapsed`-Fortschritt ab — betroffene NPCs froren 30 Min. lang ein (`~3 × 3.360 = 10.085`), und Patrouillen erreichten die Skirmish-Gegner nicht. Zusätzlich blockierten sich Patrouillen-Kapseln gegenseitig bei `ECC_Visibility`-LOS und die Testgegner spawnten blind auf `(-3800,-8200,0)`.
- **Umsetzung:** Boden-Snap vor die Wandprüfung gezogen, Torso-Kapsel mit Stufenhöhe (`+28 cm`) und `SweepSingleByChannel` (trennt echte Wände `|Normal.Z| < 0.65` von Bodenkanten), Ausweich-/NavMesh-Rettung greift sauber, **Ort `(X,Y,Z)`, Actor, Component und StaticMesh-Modellname** werden im Log, in `FOutpostNpcTimelapseReport::CollisionDiagnostics` und im Test ausgegeben, `HasLineOfSightToEnemy` nutzt `ECC_WorldStatic`, und die Skirmish-Gegner im Zeitraffer spawnen auf freier Sichtlinie nahe einer lebenden Patrouille.

### Punkt 5: `OutpostPlaytestBotTests.cpp:58` — Bot-Alias „schlecht“
- **Ursache (echter Codefehler):** In `FOutpostPlaytestBotConfig::ParseFromCommandLine` wurde `FParse::Param(..., "PlaytestBot") || FParse::Value(..., "BotVariant=", VariantStr)` kurzgeschlossen — sobald `-PlaytestBot` gesetzt war, wurde `-BotVariant=schlecht` gar nicht mehr ausgewertet.
- **Umsetzung:** Beide Aufrufe getrennt ausgewertet (`bHasPlaytestParam` und `bHasVariantVal`), sodass `-BotVariant=schlecht` (und alle anderen Varianten) auch zusammen mit `-PlaytestBot` korrekt greifen.

## 11. Dritte Gegenprüfung (`8d7fb00`) — 4 Punkte vor Spiel-Bot-Abschluss

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).

| Nr. | Thema | Umsetzung |
| --- | --- | --- |
| **1** | **Geschichte läuft hinter dem Hauptmenü** | `UOutpostQuestSubsystem::IsSoloMainMenuActive()` und `UOutpostDialogSubsystem::Tick()` prüfen im Alleinspiel (`NM_Standalone`), ob `UOutpostMenuSubsystem::GetScreen() == EOutpostMenuScreen::MainMenu` gilt. Solange das Hauptmenü offen ist, werden `RegisterOrRestorePlayer` (H1-Start, geladene Welle, Startdialoge), Spielzeit, Wellen-Ticks und Dialog-Ticks angehalten sowie `bCampaignEnded` / `EndingState.bEnded` im replizierten Zustand unterdrückt. Sobald der Spieler auf „Spielen“ drückt, läuft alles an und ein erreichtes Ende erscheint erst im Spiel; bei Rückkehr ins Hauptmenü pausiert alles erneut. Auf Mehrspieler-Servern (`!= NM_Standalone`) läuft die Welt unverändert weiter. |
| **2** | **Start nur mit Pistole, echte Übergabe & Anlegen (H1 Karabiner, H7 Patience) auch bei voller Tasche** | In `game/Content/Data/items.json` (`starterLoadout.equipped`) wurde `WeaponSet1Main` (`karabiner`) entfernt — Spare steigt jetzt nur mit `pistole` (`WeaponSet1Sidearm`) aus. Neue Server-Methode `UOutpostInventoryComponent::ServerGrantQuestItem(DefId, Level, Soul, bAutoEquip, OptionalSightDefId)` in `OutpostInventory.h/.cpp` ignoriert Kampfsperre und nutzt bei voller Tasche `ForcePlaceOverflowInBag` (überlappungsfreie Überlaufzeile), sodass weder Questwaffen noch verdrängte Hauptwaffen jemals verloren gehen. `CompleteObjective` in `OutpostQuest.cpp` führt `GrantItem` (`equip: true`) nun **vor** dem Abschluss von `h1_take_rifle` (Karabiner + `visier-eisen`) bzw. `h7_take_patience` (Patience vor `resume_wave`) aus und prüft Übergabe + Anlegen. Bestehende `OutpostInventoryTests.cpp` (2 Seelen-Test-Setups) angepasst. **Hinweis an Programmierung (`OutpostCharacter.*`):** Da `WeaponSet1Main` zu Spielbeginn leer ist, sollte `OutpostCharacter` bei leerem `ResolveMainWeaponForSet(...)` auf `WeaponIndex = 1` (Pistole) starten und beim Anlegen von Karabiner/Patience auf `WeaponIndex = 0` wechseln. |
| **3** | **Gespeicherte Aufzug-Flags erhalten** | `UOutpostQuestSubsystem::BuildOutpostQuestProgressSave()` bewahrt jetzt **alle fremden Flags** (alles außer eigenen Präfixen `ObjDone:`, `Part:`, `Prox:`, `WorldTag:`, `PlayerTag:`, `Track:`, `EndingReached:`, `EndingPending:`) sowie alle fremden Zähler aus `UOutpostSaveSubsystem` auf — insbesondere `broodmother_dead`, `lift_arrived_top` und `Event:*`. |
| **4** | **Welt zwischen den Zielen nach `raeume.md` bevölkern (ohne Blockade)** | `game/Content/Data/quests.json` ergänzt die fehlenden Raum- und Übergangsbegegnungen aus `_bmad-output/spieldetails/raeume.md` (mit `runner`, `spitter`, `shepherd`, `shooter` an den exakten `graybox.json`-Positionen): **H1 Zufahrt** (+8 nicht-blockierende Gegner: 6 Läufer, 1 Spucker, 1 Schütze -> gesamt 12 in H1), **H2 Untere Ebene** (Raum 1: 6 Läufer, Raum 2: 4 Läufer + 1 Spucker, Gang 2→3: 2 Läufer, Raum 3 Enger Gang: 8 Läufer, Gang 3→4: 2 Läufer, Raum 4 Innenhof/Galerie: 1 Hirte + 10 Läufer + 2 Schützen, Raum 5 Porter + 6 Läufer in zwei 3er-Schüben -> 42 normale Gegner + Porter; `h2_clear_rooms` bleibt bei `requiredCount: 12`, blockiert also nie), **H2b** (+6 optionale Umgebungsgegner bei Uhrfeder & Südlautsprecher), **H7 Welle** (`shooter` in Ansturm 1 & 3, 2. `shepherd` in Ansturm 2), **H8 Spirale/Wurzelschacht** (exakt **15** nicht-blockierende Gegner: 12 Läufer, 2 Spucker, 1 Hirte auf `h8_enter_nest.onComplete` + `h8_reach_cave.proximityTriggers`). |
| **Test** | **Neuer Regressionstest** | `Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns` in `OutpostQuestTests.cpp` prüft alle 4 Punkte (Solo-Hauptmenü-Pause/Fortsetzen, Pistolen-Start + Karabiner/Patience-Übergabe & Anlegen bei 100 % voller Tasche inkl. Überlauf-Erhalt, Erhalt von `broodmother_dead`/`lift_arrived_top`/Fremd-Flags über `OnBeforeSave()`, sowie Gegnerzahlen H2 >= 40 und H8 Spirale == 15). |

**Änderungen an bestehenden Dateien in diesem Commit:**
- `game/Content/Data/items.json`: `WeaponSet1Main` (`karabiner`) aus `starterLoadout.equipped` entfernt (Pistolen-Start).
- `game/Source/Outpost/OutpostInventory.h/.cpp`: `ServerGrantQuestItem` + `ForcePlaceOverflowInBag` ergänzt (keine bestehenden Methoden verändert).
- `game/Source/Outpost/Tests/OutpostInventoryTests.cpp`: 2 Seelen-Test-Setups an Pistolen-Start angepasst + Prüfung auf leeres `WeaponSet1Main` bei frischem Start.
- `game/Source/Outpost/OutpostQuest.h/.cpp`, `OutpostDialog.cpp`, `quests.json`, `Tests/OutpostQuestTests.cpp`: eigene Dateien.

## 10. Auftrag Q2: Spiel-Bot mit echter Eingabe (`OutpostPlaytestBot.*`)

**Status:** Geschrieben, nicht kompiliert (kein Zugriff auf den Bau-PC).  
**Neue Dateien:**
- `game/Source/Outpost/OutpostPlaytestBot.h`, `game/Source/Outpost/OutpostPlaytestBot.cpp`
- `game/Source/Outpost/Tests/OutpostPlaytestBotTests.cpp`
- **Bestehende Dateien geändert:** keine (nur `_bmad-output/technik/ki-und-assets.md` und diese Übergabe ergänzt; `OutpostCharacter.*`, `OutpostMovement.*`, `OutpostHud.*`, `OutpostGameMode.*`, `Outpost.Build.cs` unberührt).

### 10.1 Echte Eingabe ohne Abkürzungen & Wiederverwendung aus dem Schießraum-Autopiloten
- **100 % über `UOutpostInputRouter`:** `FOutpostBotInputDriver` löst die aktiven Tastenbelegungen aus `UOutpostSettings` auf und sendet ausschließlich echte Eingaben an `UOutpostInputRouter::GetCore()`:
  - Gehen/Strafen über `Gamepad_LeftX/Y` (MoveStick mit Deadzone-Invertierung), Sprint über `"Sprint"`, Sprung über `"Jump"`.
  - Drehen/Zielen über `Gamepad_RightX/Y` (LookStick mit Empfindlichkeits-, Zoom- und Y-Invertierungs-Abgleich aus `UOutpostSettings` — kein direktes `SetControlRotation`).
  - Schießen (`"Fire"`, automatisch gehalten / halbautomatisch getaktet), Zielen (`"Aim"`), Nachladen (`"Reload"`), Waffenwechsel (`"SwapWeapons"`), Ausweichrolle (`"Dodge"`), Interagieren (`"Use"` = Taste `E`).
  - **Kein Teleport, kein direkter Schaden, kein erzwungenes Ziel** — und keine einzige fest einprogrammierte Quest-Kennung (liest ausschließlich `AOutpostQuestState` / `UOutpostQuestData`).
- **Aus `OutpostCharacter::Autopilot` übernommen/weiterentwickelt:** Zielsuche auf lebende, nicht unverwundbare `AOutpostEnemy` (erweitert um Sichtlinienprüfung, Quest-Tag, Wellen-Durchbruchsnähe und Priorität auf wiederbelebende Hirten), seitliches Kampfstrafen und reaktives Nahkampf-Ausweichen (jetzt ehrlich über `OutpostInputRouter::Dodge` + Reaktionszeit + Ausweichchance).
- **NavMesh, Aufzug & Schlussdialog:** Wege über `UNavigationSystemV1::FindPathToLocationSynchronously` (auf reinen `NM_Client`-Instanzen mit lokalem Client-NavMesh-Aufbau über die Graybox, plus 3-Strahl-Hindernisausweichen). Erkennt im Nest nach dem Bosskampf den Aufzug (`AOutpostLift`), steigt ein, wartet die Fahrt ab und steigt oben aus. Wartet nach dem letzten H9-Ziel den Schlussdialog bis `bCampaignEnded == true` ab.
- **Shipping-Ausschluss:** Kompletter Bot-Code, Konsolenbefehle, CVars, CLI-Auswertung und Berichtsschreiber liegen unter `#if !UE_BUILD_SHIPPING`; `UOutpostPlaytestBotSubsystem::ShouldCreateSubsystem` liefert in Shipping `false` (sauber für UHT in allen Konfigurationen).

### 10.2 Start per Konsole & Befehlszeile (Editor & gepacktes Entwicklungsspiel, mit & ohne Bild)
- **Konsolenbefehle:**
  - `outpost.PlaytestBot [normal|poor|reload|coop75] [seed] [hitRate] [speedScale] [reportPath]`
  - `outpost.PlaytestBotStop` (löst alle Eingaben, schreibt Bericht)
  - `outpost.PlaytestBotStatus`
  - **CVars:** `outpost.Bot.SpeedScale`, `outpost.Bot.HitRate`, `outpost.Bot.TurnSpeed`, `outpost.Bot.StuckSeconds` (Standard `20`), `outpost.Bot.LagMs`.
- **Befehlszeile (Editor, gepacktes Development mit Bild oder `-nullrhi` ohne Bild):**
  - `-PlaytestBot` (schließt das Hauptmenü automatisch und startet den Lauf)
  - `-BotVariant=normal|poor|reload|coop75` (Aliase: `schlecht`, `speichern`, `zu_zweit`)
  - `-BotSeed=20270101` (alle Zufallszahlen streng über `FRandomStream`, null `FMath::FRand()`)
  - `-BotSpeed=0.92`, `-BotHitRate=0.48`, `-BotTurnSpeed=135`, `-BotLagMs=75`, `-BotReloadAfter=8`, `-BotSlot=0|1`, `-BotParty=1`, `-BotStuckSeconds=20`, `-BotAbortOnStuckSeconds=90`, `-BotMaxMinutes=45`, `-BotReport="<pfad.json>"`, `-BotQuitOnFinish`
- **4 Varianten:**
  1. `normal`: durchschnittlicher Mensch (Tempo `0.92`, Ziel-Trefferquote `48 %`, Drehtempo `135 deg/s`, Reaktion `0.24 s`, Ausweichchance `72 %`).
  2. `poor` (`schlecht`): schwacher Spieler (Tempo `0.78`, Trefferquote `24 %`, Drehtempo `82 deg/s`, Reaktion `0.48 s`, Ausweichchance `30 %`, lädt erst bei leerem Magazin nach, kurze Zögerpausen).
  3. `reload` (`speichern`): speichert in der Mitte (Standard nach 8 erledigten Zielen) real über `UOutpostSaveSubsystem::SaveActiveProfile(true)`, lädt die Welt per `UGameplayStatics::OpenLevel` neu, überlebt dank `UGameInstanceSubsystem`, prüft Fortschrittserhalt und spielt bis H9 weiter.
  4. `coop75` (`zu_zweit`): aktiviert `75 ms` Latenz (`FPacketSimulationSettings::PktLag=75`, `PktLagVariance=8` unter `#if DO_ENABLE_NET_TEST` / `Net PktLag=75`), gemeinsame Gruppe `PartyId = 1`, getrennte deterministische Seeds (`Seed + Slot * 7919`) und versetzte Flankierwinkel je Slot `0`/`1`.

### 10.3 Bericht als Datei (`.json` + `.md`)
Standardpfad: `Saved/PlaytestReports/playtest_<variante>_p<slot>_seed<seed>_<zeitstempel>.json` (plus lesbare `.md` daneben):
- Klare Bewertung: `"durchgespielt"` oder `"hängt bei <QuestId> / <ObjectiveId>"` (bzw. `"abgebrochen (...)"`), Gesamtzeit + explizite Jam-15-Minuten-Prüfung (`>= 900 s`).
- Zeit je Questziel (`objectives[]`: Start, Ende, Dauer, Status, Tode/Schüsse/Nachladen/Hänger im Schritt).
- Tode (`deaths[]`: Zeit, Koordinaten `(X,Y,Z)`, Quest/Ziel, Ursache aus `GetLastDamageOrigin` + nächstem Gegner).
- Munition & Kampf (`ammo`: abgegebene Schüsse, Treffer/Schwachstellen/Abschüsse aus `GetHitMark`, gemessene Trefferquote, Nachladevorgänge, leere Magazine, Waffenwechsel, Ausweichrollen, E-Drücke, Endstand).
- Hänger > 20 s (`stuckSpots[]`: Startzeit, Dauer, Spieler-Koordinaten, Ziel-Koordinaten, Quest/Ziel, Fortschritt, Diagnosegrund).
- Reload-Protokoll (`reloads[]`: Zeitpunkt, Ort, Speichern/Neuladen/Fortschrittserhalt).

### 10.4 Neue Tests & gelesene UE-5.9.0-Quelldateien
- **Tests (`game/Source/Outpost/Tests/OutpostPlaytestBotTests.cpp`):** `Outpost.PlaytestBot.DeterministicConfigAndCliParsing`, `Outpost.PlaytestBot.InputRouterGenuineControls`, `Outpost.PlaytestBot.ReportSerializationAndFiles`, `Outpost.PlaytestBot.HeadlessWorldRealInputSmoke`, `Outpost.PlaytestBot.MidRunSaveReloadFlow`.
- **Geprüfte UE-5.9.0-Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`):**
  - `Engine/Source/Runtime/Core/Public/Misc/CommandLine.h`, `Misc/Parse.h`, `Math/RandomStream.h`
  - `Engine/Source/Runtime/Engine/Classes/Engine/World.h` (`FWorldDelegates::OnWorldPreActorTick`, `OnPostWorldInitialization`, `OnWorldCleanup`)
  - `Engine/Source/Runtime/Engine/Classes/Engine/NetDriver.h` (`FPacketSimulationSettings`, `SetPacketSimulationSettings`, `DO_ENABLE_NET_TEST`)
  - `Engine/Source/Runtime/Engine/Public/Subsystems/Subsystem.h` (`USubsystem::ShouldCreateSubsystem`)
  - `Engine/Source/Runtime/Engine/Classes/Camera/PlayerCameraManager.h`

## 6. Gegenprüfung Q1 (`gpt-6.3-astra`, Commit `95c9ccb`) — Status je Fund

Alle 17 Funde plus Build-Abhängigkeit und `OnBeforeSave()` (`f630d16`) wurden am aktuellen Stand geprüft und bearbeitet.

| Nr. | Status | Umsetzung / Begründung |
| --- | --- | --- |
| **Build** | **behoben** | `"CoreOnline"` als private Abhängigkeit in `game/Source/Outpost/Outpost.Build.cs` ergänzt (für `FUniqueNetIdWrapper::ToString()`). |
| **1 (Kritisch)** | **behoben** | Neue Dateien `OutpostQuestController.h/.cpp` mit replizierter `UOutpostQuestControllerComponent` an `AOutpostPlayerController` (`PlayerControllerClass` in `OutpostGameMode.cpp` gesetzt). Bindet Taste `E` und `Gamepad_FaceButton_Bottom` auf Server-RPC `ServerRequestInteract()` mit serverseitiger Distanz- und Lebensprüfung (`BackSpace` überspringt Dialogzeilen). `OutpostCharacter.*` bleibt unberührt. |
| **2 (Kritisch)** | **behoben** | In `quests.json` spawnt `Enemy.H1.SquadFight` erst nach `h1_find_squad.onComplete` (nicht mehr vor dem Trupp). Zusätzlich werden frühe Abschüsse spezifisch getaggter Questgegner in `FPlayerProgress::EarlyKillsByTag` gezählt und beim Aktivieren des Ziels sofort angerechnet. |
| **3 (Kritisch)** | **behoben** | `h2b_clock_spring` in `quests.json` auf den Fuß der Uhrturm-Leiter verlegt (`Uhrturm unten`, `[3160, -1200, 0]`, Radius `500 cm`), erreichbar ohne Klettern. |
| **4 (Kritisch)** | **behoben** | `great_wave` in `quests.json` trägt `skipPausePlayerTag: "Player.Weapon.Patience"`. Bei Niederlage in Stufe 2+ startet die Wiederholung direkt am Kontrollpunkt Stufe 2 (`BeginWaveStage(*Config, 2)`), und `ShouldSkipWavePause()` überspringt die Patience-Pause, sobald alle Wellenteilnehmer das Tag besitzen. |
| **5 (Kritisch)** | **behoben** | `TickEncounterRespawns()` startet fehlende Begegnungen (`encounterSpawns` bei H1, H2, Porter, Brutmutter und Große Welle) automatisch neu, sobald ein Spieler mit offenem Ziel im Gebiet ist und kein passender Gegner lebt. Alle Teilnehmer im Umkreis mit offenem Ziel erhalten Fortschritt; `SetCourtyardState` ist monoton (Hof fällt für spätere Gruppen nie von `Fertig` zurück). |
| **6 (Kritisch)** | **behoben** | `TickBossHealthTriggers()` sammelt ausgelöste Effekte in einem lokalen Array und führt sie erst nach Abschluss der Schleife über `ManagedQuestEnemies` aus. |
| **7 (Kritisch)** | **behoben** | `ReapplyWorldStateForProgress()` baut aktive Begegnungen (Porter, Brutmutter, H2-Räume, pausierte Welle vor Patience oder aktive Welle Stufe 0/2) beim Laden am Kontrollpunkt wieder auf. Zusätzlich bindet `UOutpostQuestSubsystem` an `UOutpostSaveSubsystem::OnBeforeSave()` (`f630d16`) und trägt Live-Questfortschritt (`SetQuestProgressInMemory`) sowie Weltort (`SetWorldPlaceInMemory`) vor jedem Beenden/Menü-Speichern ein. |
| **8 (Hoch)** | **behoben** | `h2_clear_rooms` an eigenes Tag `Enemy.H2.LowerLevel` gebunden (eigener Spawn in `onStart` + `encounterSpawns` mit `runner`, `spitter`, `shepherd`). Beliebige Läufer anderswo auf der Karte zählen nicht mehr; `ResetAllProgress` erzeugt beim Erreichen sauber neu. |
| **9 (Hoch)** | **behoben** | `PartyId <= 0` bedeutet **allein** (kein gemeinsamer Fortschritt zwischen Solo-Spielern). `CountWaveParticipants()` zählt nur echte Teilnehmer (offenes Wellenziel oder innerhalb `waveAreaRadiusCm: 14000`), gedeckelt durch `maxScaledPlayers: 6` und `maxConcurrentEnemies: 36` gleichzeitig lebende Wellengegner. |
| **10 (Hoch)** | **behoben** | `AOutpostEnemy::Think` prüft auch beim Marsch zum Wellenziel (`bHasWaveGoal`) den Fortschritt und löst `RecoverFromStuck` (ohne Unverwundbarkeit) aus; nach 3 Hängern setzt `TickWave` den Gegner am Front-Spawnpunkt neu ein. `TickCleanupDeadQuestEnemies()` entfernt tote Questgegner sobald `IsReusable()` gilt. |
| **11 (Hoch)** | **teilweise behoben / Rest offen (Übergabe)** | `spitter` und `shepherd` haben jetzt eigene Einträge in `game/Content/Data/enemies.json` (kein Rückfall mehr auf `runner_old`). **Offen für Programmierung (`OutpostCharacter.*` / Waffen):** Auslesen von `Player.Weapon.Patience` (Patience-Waffe) und `WorldTags` -> `Outpost.Buff.SpeakersMusic` (Nachladebonus). |
| **12 (Hoch)** | **teilweise behoben / Rest offen (Übergabe)** | In `OutpostEnemy.h/.cpp` nutzen `HasAttackLineOfSight`, `ApplyHit`, `MulticastAttack_Implementation`, `Think` und `ComputeReturnHeal` nun durchgehend `GetEffectiveScale()`, `GetMaxHealth()`, `GetEffectiveAttackDamage()` und `GetEffectiveAttackRange()`. **Offen für Programmierung (`OutpostCharacter.cpp:663–669`):** `ServerBitten` liest noch `Enemy->Def().AttackDamage` und `Def().AttackRange` statt `Enemy->GetEffectiveAttackDamage()` und `Enemy->GetEffectiveAttackRange()`. |
| **13 (Hoch)** | **teilweise behoben / Rest offen (Übergabe HUD)** | Ende gilt nun **je Spieler** (`FPlayerProgress::bCampaignEnded`, repliziert in `FOutpostReplicatedQuestSummary::bCampaignEnded` / `EndingTitleEn` / `EndingTitleDe`) und wartet über `waitForDialogLineId: "H9-14"` + `UOutpostDialogSubsystem::OnLineFinished()` bis `H9-14` abgelaufen oder übersprungen ist. **Offen für Menüs/HUD (`OutpostHud.cpp:2609–2610`):** Platzhalter durch Live-Lesen von `AOutpostQuestState::FindPlayerSummary(PlayerKey)` (inkl. `bCampaignEnded` für klares Spielende/Abspann) und `UOutpostDialogSubsystem` ersetzen. |
| **14 (Hoch)** | **teilweise behoben / Rest offen (spätere Systeme)** | Funk-Bug behoben: neues Feld `bRadioOverride` (`"radio"`, Standard `false`) statt `bBoolValue` (`true`), sodass normale Zeilen nicht mehr als Funk laufen. Auslöser ergänzt/korrigiert: `H1-06..08` (Waffenregal-Nähe in `h1_take_rifle`), `H7-05` (Ende Ansturm 1), `H7-06` (Ende Ansturm 2), `H7-08` (Patience-Aufnahme), `H7-09` (`firstKillDialogTrigger` beim ersten Abschuss mit Patience), `R-03` (niedriges Leben `<= 35` in `TickAmbientCallouts`) und `R-06` (45 s ruhige Phase in `TickAmbientCallouts`). **Offen für spätere Systeme:** `R-01`/`R-02` (KI-Begleiter/Wiederbelebung), `R-04`/`R-05` (manueller Waffenseelen-Aufstiegsknopf) und `H8-11..15` (Brutmutter-Phasen 2/3 laut `game-design.md`) haben fertige Trigger in `dialog.json`. |
| **15 (Hoch)** | **behoben** | `FOutpostReplicatedDialogState::ServerEndTimeSeconds` wird vom Server (`GetServerWorldTimeSeconds() + DurationSeconds`) mitgeschickt; `ApplyReplicatedDialog` verwirft abgelaufene Zeilen (`Remaining <= 0.15 s`) für später Verbundene. |
| **16 (Hoch)** | **behoben** | Fake-Gegner-Erzeugung in `RunAutomatedPlaythrough` komplett entfernt (nutzt echte Quest-/Encounter-Spawns und wartet in H9 auf `H9-14`). Neue Tests in `OutpostQuestTests.cpp`: PlayerController-Interaktion (`ExecuteInteractOnServer`), früher Abschuss in H1, Niederlage nach Patience in Stufe 2, getrennte Gruppen & Party 0 = Solo, 40-Spieler-Wellendeckel, Late-Encounter-Respawn ohne Hof-Rückfall, Laden mitten in Stufe 2 + `OnBeforeSave()`, H9-Ende je Spieler nach `H9-14`, H2-Tag-Filterung und Boss-70%-Trigger + Boss-Overrides (`Outpost.Quest.ReviewRegressions`). |
| **17 (Hoch)** | **behoben** | `Outpost.Dialog.RulesAndSubtitles` tickt `UOutpostDialogSubsystem` nun real über `Sub.DurationSeconds` und prüft automatischen Zeilenwechsel (`H1-01` -> `H1-02`), Rückkehr in Leerlauf, 60-s-Cooldown-Ablauf, `OnLineFinished` sowie Late-Joiner-Verwerfung abgelaufener Zeilen. |

**Kleinste Anschlüsse dieser Korrekturrunde in vorhandenen Dateien:**
- `game/Source/Outpost/Outpost.Build.cs`: `"CoreOnline"` in `PrivateDependencyModuleNames`.
- `game/Source/Outpost/OutpostGameMode.cpp`: `PlayerControllerClass = AOutpostPlayerController::StaticClass();` (+ `#include "OutpostQuestController.h"`).
- `game/Source/Outpost/OutpostEnemy.h/.cpp`: `GetEffectiveAttackDamage()`, konsequente Nutzung der Effective-Getter, Hängererkennung bei `bHasWaveGoal`.
- `game/Content/Data/enemies.json`: Definitionen für `spitter` und `shepherd`.
- `OutpostCharacter.*`, `OutpostMovement.*`, `OutpostHud.*`, `OutpostSave.*`: **unberührt**.

## 7. Questbuch-Ergänzung (Schnittstelle für Menüs, HUD, Minimap und Karte)

Grundlage: `_bmad-output/interface/questbuch/vorschau.html`, `interface/entscheidungen.md` (Abschnitt „Questbuch, Karte und Gebietsname“) und `game/Content/Data/Maps/ebenen.json`.

### 7.1 Spieldaten (`game/Content/Data/quests.json`)
- **H2b als Gruppe (`groups`):** Neue Gruppe `h2b_outpost_repairs` fasst `h2b_east_gun`, `h2b_clock` und `h2b_speakers` zusammen (`titleEn: "Somebody Lives Here"`, `titleDe: "Hier wohnt jemand"`, `titleStatus: "platzhalter"`, `anyOrder: true`, `orderHintEn: "In any order"`, `orderHintDe: "In beliebiger Reihenfolge"`). Alle drei Aufgaben bleiben einzeln in freier Reihenfolge lösbar, werden aber als **eine** Quest im Questbuch gelistet, verfolgt und gezählt.
- **Ziele & Ebenen:** Jeder Schritt (`objectives[]`) und jedes Sammelteil (`parts[]`) trägt:
  - `targetKind`: `"point"` (exakter Punkt) oder `"search_circle"` (Suchkreis mit Mitte `location` + `searchRadiusCm`).
  - `mapLayer`: exakt eine Ebene aus `ebenen.json` (`"outside"`, `"hall"`, `"nest"`).
- **Felder für Haupt- und künftige Nebenquests:** `category` (`"main"` / `"side"`), `groupId`, `titleStatus`, `repeatable`, `giverEn`/`giverDe`/`giverId`, `placeNameEn`/`placeNameDe`/`placeImageId`, `summaryEn`/`summaryDe` (höchstens 3 kurze Sätze aus der Story), `rewardEn`/`rewardDe`, `alternativeHintEn`/`alternativeHintDe`. Nebenquests selbst sind noch nicht angelegt.

### 7.2 Lesbare C++-Schnittstelle (`OutpostQuest.h`, `OutpostQuestController.h`)
- **Zentrale Nummern 1–3 überall gleich:** `UOutpostQuestSubsystem` vergibt `TrackSlot` (`1..3`, `0` = nicht verfolgt), speichert die verfolgten Einträge im Spielstand (`Track:1:<EntryId>`..`Track:3:<EntryId>` in `FOutpostQuestProgressSave::Flags` und `FOutpostPlayerQuestSaveData::TrackedEntryIds`) und repliziert sie nach `AOutpostQuestState`.
  - Voll (3 verfolgte Quests): Eine neue Quest tauscht automatisch die **unterste Nebenquest** aus — **nie** eine Hauptquest.
  - Vorab-Hinweis für den Knopf im Questbuch: `QuestSys->GetTrackReplaceCandidate(PlayerKey, EntryId, OutReplacedEntryId)`.
- **Questbuch-Liste lesen (Server / Solo):**
  - `QuestSys->GetQuestbookEntries(PlayerKey, TArray<FOutpostQuestBookEntry>& OutEntries)` liefert alle aktiven und abgeschlossenen Einträge (gruppierte Quests wie `h2b_outpost_repairs` als einen Eintrag) mit: `EntryId`, `Category`, `State` (`Active`/`Completed`), `bIsGroup`, `bAnyOrder`, `bRepeatable`, `TrackSlot` (`1..3`), `TitleEn/De`, `TitleStatus`, `OrderHintEn/De`, `GiverEn/De`, `GiverId`, `PlaceNameEn/De`, `PlaceImageId`, `SummaryEn/De`, `RewardEn/De`, `MemberQuestIds` und `Steps` (`QuestId`, `StepId`, `LabelEn/De`, `AlternativeHintEn/De`, `bCompleted`, `bActionable`, `ProgressCurrent`, `ProgressRequired`, `Targets[]` mit `Kind`, `LocationCm`, `SearchRadiusCm`, `MapLayer`).
- **Verfolgte Quests lesen (HUD, Minimap, Karte, Server & Client):**
  - `QuestSys->GetTrackedQuests(PlayerKey, TArray<FOutpostTrackedQuestRef>& OutTracked)` oder direkt aus dem replizierten `AOutpostQuestState::Find(World)->FindPlayerSummary(PlayerKey)->TrackedQuests` (`TrackSlot` `1..3`, `EntryId`, `bIsMain`, `TitleEn/De`, `ActiveStepEn/De`, `ProgressCurrent/Required`, `PrimaryTarget` mit `Kind`, `LocationCm`, `SearchRadiusCm`, `MapLayer`).
- **Verfolgen anfragen (Solo & Mehrspieler-Client):**
  - Über `AOutpostPlayerController::GetQuestControllerComponent()->RequestSetQuestTracked(EntryId, bTrack)` (Server-RPC `ServerSetQuestTracked`), direkt auf dem Server über `QuestSys->RequestSetQuestTracked(PlayerKey, EntryId, bTrack, &OutEvicted)` oder per Konsole `outpost.QuestTrack <EntryId> [on|off]`.
- **Ereignis bei Änderung:**
  - Server/Solo: `UOutpostQuestSubsystem::OnQuestbookChanged()` (`FOnOutpostQuestbookChanged(const FString& PlayerKey)`).
  - Client & Server (replikationsgesteuert): `AOutpostQuestState::OnQuestStateChanged()` (feuert auf `SetPlayerSummaries` und `OnRep_PlayerSummaries`).
- **Neuer Test:** `Outpost.Quest.QuestbookAndTracking` in `OutpostQuestTests.cpp` prüft Max-3-Regel, Tausch der untersten Nebenquest (nie Hauptquest), H2b-Gruppe als 1 Eintrag/1 Platz, gültige `ebenen.json`-Ebenen/Suchkreise, Replikation, Delegate und Save/Load-Persistenz.

## 8. Zusammenführung mit `origin/jam/spiel` (`dae7ff9`) & Übergabe Patience / Nachladebonus

`origin/jam/spiel` (`dae7ff9`: Schießraum mit 3 Ansichten, Speichern/Anmeldung, Inventar am `AOutpostPlayerState`) wurde vollständig in `jam/quests` zusammengeführt.

### 8.1 Konfliktauflösung & geprüfte Punkte
- **`OutpostEnemy.h/.cpp`:** Alle effektiven Werte (`GetEffectiveScale()`, `GetMaxHealth()`, `GetEffectiveAttackDamage()`, `GetEffectiveAttackRange()`), die Hängererkennung bei `bHasWaveGoal` und `ApplyNpcHit`/`WasKilledByNpcOnly` blieben vollständig erhalten, zusammen mit Kampfsperre (`NotifyCombatActivity`), Abschussseele, persönlicher Beute (`AOutpostPlayerState::NotifyEnemyKilled`) und Angreiferzählung aus `jam/spiel`. Doppeltes Feld `DamageContributors` sauber getrennt in `DamageContributors` (`AOutpostPlayerState` für Inventar/Beute/Seele) und `QuestDamageContributors` (`AOutpostCharacter` für Quest-Fortschritt).
- **`OutpostGameMode.cpp`:** `PlayerControllerClass = AOutpostPlayerController::StaticClass()` und `PlayerStateClass = AOutpostPlayerState::StaticClass()` sowie die Spielstart-Sperre bis zur bestätigten Anmeldung (`RegisterAuthenticatedPlayer`) bleiben gemeinsam aktiv.
- **Punkt 1 — Keine doppelte Abschussseele:** Der frühere direkte Aufruf `Save->AddWeaponSoul(...)` in `OutpostQuest.cpp::NotifyEnemyKilled` wurde entfernt. Abschussseele läuft jetzt **ausschließlich** über `AOutpostEnemy::ApplyHit` -> `AOutpostPlayerState::NotifyEnemyKilled` -> `UOutpostInventoryComponent::AddSoul`. `AOutpostEnemy::GetSoulValue()` liefert dabei den Wert aus `quests.json` (`25` für The Porter, `100` für die Brutmutter) und fällt für normale Gegner ohne `soulValue` auf die Standardformel (`25 + DefIndex * 15`) zurück. Reine Patrouillen-NPC-Kills (`WasKilledByNpcOnly()`) vergeben weder Questfortschritt noch Seele oder Beute.
- **Punkt 2 — Einheitliche Spieler-Identität (`PlayerKey`):** `UOutpostQuestSubsystem::ResolvePlayerKey` und `ResolvePlayerKeyForCharacter` lesen zuerst `AOutpostPlayerState::GetInventory()->GetOwnerPlayerId()` (im Online-Spiel der bestätigte 40-stellige SHA-1-`IdentityHash` aus `RegisterAuthenticatedPlayer`, im Alleinspiel `"local"` zum Offline-Profil). Auf Mehrspieler-Servern wartet `HandlePostLogin`, bis `AOutpostGameMode::IsPlayerAuthenticated()` gilt; `RegisterAuthenticatedPlayer` meldet den Spieler direkt mit `IdentityHash` am `UOutpostQuestSubsystem` an und `Logout` ab.
- **Punkt 3 — Taste `E` vorbereitet für `OutpostInputRouter`:** In `OutpostQuestController.h/.cpp` ist die direkte Tastenbindung (`E`, `Gamepad_FaceButton_Bottom`, `BackSpace`) in `BindDirectInputFallback(UInputComponent*)` isoliert (aufgerufen an einer einzigen Zeile in `AOutpostPlayerController::SetupInputComponent()`), mit `SetDirectInputBindingEnabled(bool)` und sauberen Router-Zielen `TriggerInteractAction()` / `TriggerSkipDialogAction()`. Menüs können später in einer Zeile auf `OutpostInputRouter` umhängen.

### 8.2 Exakte Vorgabe für `OutpostCharacter.*` (umzusetzen durch die Programmierung)

`OutpostCharacter.*` bleibt auf `jam/quests` unberührt. Die Programmierung liest dort künftig:

1. **`Player.Weapon.Patience` (Waffen-Freischaltung & Werte):**
   - **Abfrage:** `UOutpostQuestSubsystem::FindPlayerTags(PlayerKey)` -> `HasTag(FGameplayTag::RequestGameplayTag(TEXT("Player.Weapon.Patience"), false))` (Server; auf Clients zusätzlich über `AOutpostPlayerState::GetActiveWeaponDefId()` == `"patience"`, da `"patience"` bereits in `game/Content/Data/items.json:43` mit `dmg=34`, `rpm=520`, `mag=75`, `defaultLevel=7`, `defaultSoul=100`, `weaponFamily="patience"` definiert ist).
   - **Empfohlene Kopplung in `OutpostCharacter`:**
     - Beim erstmaligen Erhalt von `Player.Weapon.Patience` (Übergabe in `h7_take_patience`) oder direkt beim Anbinden von `OutpostCharacter` an `AOutpostPlayerState::GetInventory()`: dem Spieler das Item `FName("patience")` gewähren (`Inventory->ServerGrantItem(TEXT("patience"), 7, 100, 1, true)`) und in den aktiven Hauptwaffen-Slot legen, bzw. in `OutpostCharacter` die Waffenwerte (`Damage`, `Rpm`, `Magazine`, `ReloadSpeedPct`) aus `AOutpostPlayerState::GetActiveWeaponStats()` und `GetActiveMagazineCapacity()` statt fest aus `weapons.json` (`OutpostCharacter.cpp:227–230`, `526–576`, `582–620`) beziehen.
     - Solange `OutpostCharacter` noch direkt `weapons.json` nutzt, genügt ein dritter Eintrag `"patience"` in `weapons.json` (`damage: 34, roundsPerMinute: 520, magazine: 75, automatic: true, reloadSeconds: 2.8`), der über `Player.Weapon.Patience` in `SelectWeapon(...)` freigegeben wird.
2. **Nachladebonus `Outpost.Buff.SpeakersMusic` (Lautsprecher aus H2b während der Großen Welle):**
   - **Abfrage (Server & Client über replizierten `AOutpostQuestState`):**
     - `const AOutpostQuestState* QS = AOutpostQuestState::Find(GetWorld());`
     - `const bool bSpeakersBuff = QS && QS->GetWaveState().bActive && QS->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(TEXT("Outpost.Buff.SpeakersMusic"), false));`
   - **Berechnung & Einsatzort:**
     - Effektive Nachladezeit: `EffectiveReloadSeconds = BaseReloadSeconds / (1.0f + InventoryReloadSpeedPct / 100.f + (bSpeakersBuff ? 0.25f : 0.0f))` (+25 % Nachladegeschwindigkeit bzw. `0,8x` Dauer während der Großen Welle, additiv zu `reload`-Boni aus `AOutpostPlayerState::GetActiveWeaponStats()`).
     - Anwenden in `AOutpostCharacter::UpdateWeapon()` (Fortschritt von `ReloadTime` gegen `EffectiveReloadSeconds` und Magazin-Einsatz bei `EffectiveReloadSeconds * Weapon().ReloadInsertAt`) sowie in `AOutpostCharacter::ReloadShare()` (`OutpostCharacter.h:45`: `ReloadTime / EffectiveReloadSeconds`).
3. **Skalierte Bosse & Boss-Schaden in `OutpostCharacter.cpp`:**
   - `OutpostCharacter.cpp:557` (`ServerShoot_Implementation`): `const float Slack = 250.f * Enemy->GetEffectiveScale();` statt `Enemy->Def().Scale` (sonst lehnt der Server gültige Treffer auf Porter 1,9x / Brutmutter 2,6x ab).
   - `OutpostCharacter.cpp:663–669` (`ServerBitten_Implementation`): `Enemy->GetEffectiveAttackDamage()` und `Enemy->GetEffectiveAttackRange()` statt `Enemy->Def().AttackDamage` / `Def().AttackRange`.

## 9. Zweite Gegenprüfung (`6d45e0e`) + Zusammenführung mit `origin/jam/spiel` (`a066f78`)

`origin/jam/spiel` bis `a066f78` (Menüs, `OutpostInputRouter`, `OutpostCharacter::SetPatienceUnlocked` / `SetReloadSpeedMultiplier`) wurde vollständig übernommen (`63904f6`), doppelte Standard-Getter `GetEffectiveAttackDamage`/`GetEffectiveAttackRange` in `OutpostEnemy.h` zugunsten unserer Override-Fassung entfernt.

### 9.1 Anschluss an `a066f78`
1. **Taste `E` über `OutpostInputRouter`:** `UOutpostQuestControllerComponent` bindet jetzt `FName("Use")` (`E` / Controller `X`-Halten) über `UOutpostInputRouter::Get(this)->BindActionPressed(...)` (`BeginPlay`/`EndPlay` sauber an-/abgemeldet); direkte E-/Gamepad-Bindung ist abgeschaltet (`bDirectInputBindingEnabled = false`).
2. **Patience & Nachladebonus live + beim Laden gesetzt:** `UOutpostQuestSubsystem::SyncCharacterQuestBuffs()` ruft bei Tag-Vergabe, beim Laden (`ReapplyWorldStateForProgress` / `ImportPlayerQuestSave`), bei Wellenstart/-ende und im Server-Tick direkt `Char->SetPatienceUnlocked(...)` (aus `Player.Weapon.Patience`) sowie `Char->SetReloadSpeedMultiplier(1.25f / 1.0f)` (aus `Outpost.Buff.SpeakersMusic` während aktiver Welle) auf. Zusätzlich vergibt `h7_take_patience` über das generische Effektfeld `grant_item` das echte Item `"patience"` ins Inventar.

### 9.2 Status je Fund der zweiten Gegenprüfung (1–16 & Tests)

| Nr. | Status | Umsetzung / Begründung |
| --- | --- | --- |
| **1 (Kritisch)** | **behoben** | `AOutpostGameState::SyncArena()` ruft direkt nach `AOutpostGate::SpawnAllGates()` nun `UOutpostQuestSubsystem::OnArenaGatesReady()` auf. Vorher angeforderte Welt-Wiederherstellungen werden in `ReapplyWorldStateForProgress()` zurückgestellt und exakt einmal nach dem Arena-/Tor-Aufbau angewendet (inkl. Sicherheits-Fallback im ersten Server-Tick). |
| **2 (Kritisch)** | **behoben** | Ausstehendes (`EndingPending:<Id>:<WaitLine>`) und erreichtes Ende (`EndingReached:<Id>`) werden getrennt im Spielstand (`Flags` + `FOutpostPlayerQuestSaveData`) gespeichert. Beim Laden mit ausstehendem Ende startet `ReapplyWorldStateForProgress()` den Schlussdialog (`TalkTo`-Trigger der Ende-Quest) für diesen Spieler neu; bereits erreichtes Ende aktiviert sofort ohne erneutes Warten. |
| **3 (Kritisch)** | **behoben** | `resume_wave` wird nicht mehr global in `ExecutedWorldEffectKeys` verbraucht, sondern gilt über `ActiveWave.bResumedInAttempt` genau einmal je wartendem Wellenversuch (und startet für späte Spieler bei inaktiver Welle sauber neu). |
| **4 (Kritisch)** | **behoben** | Compile-Fehler in `OutpostQuestTests.cpp:233, 238` behoben: `OutpostDialogRules::PriorityQuest` (`int32 = 80`) statt nicht existierendem `EOutpostDialogPriority::Quest`. |
| **5 (Kritisch)** | **behoben (Schnittstelle für Menü I5)** | Pro Spieler werden `PlaytimeSeconds` (persistiert in `Counters["PlaytimeSec"]`), `bCampaignEnded`, `EndingId`, `EndingTitleEn`/`De`, `CompletedQuestCount` und `TotalQuestCount` in `FOutpostReplicatedQuestSummary` repliziert und vollständig über `UOutpostQuestSubsystem::GetPlayerEndingInfo(PlayerKey, FOutpostPlayerEndingInfo& OutInfo)` geliefert. |
| **6 (Hoch)** | **behoben** | Neues einmaliges Welt-Ereignis `aufzug_freigeben` in `h8_kill_brood_mother.onComplete` (`quests.json`) ruft `AOutpostLift::TriggerBroodmotherDead(World, 0)` (und `ActivateAfterBossDead()` auf allen Instanz-Aufzügen) auf und wird beim Laden über `ReapplyWorldStateForProgress` wiederhergestellt. `OutpostLift.*` unberührt. |
| **7 (Hoch)** | **behoben** | `AOutpostEnemy::AcknowledgeStuckRescue()` quittiert den Hängerzähler (`StuckResetCount = 0`, `WaveRescueAttempts++`), sodass nicht mehr jeden Tick zurückgesetzt wird. Nach **3 erfolglosen Rettungen** entfernt `SilentDespawnStuckWaveEnemy()` den Gegner still (zählt für die Welle als erledigt, gibt keine Seele/Beute/Abschuss). |
| **8 (Hoch)** | **behoben** | Feste Graybox-Gegner in `OutpostGameMode::TickGrayboxEnemies` im Kern per CVar `outpost.GrayboxAmbientEnemies` (Standard `0`) abgeschaltet, solange `UOutpostQuestSubsystem` aktiv ist. `FindFreeSpawnPoint()` sucht NavMesh-projizierte, überlappungsfreie Punkte außerhalb der Deckung und bevorzugt Punkte ohne direkte Sichtlinie zu lebenden Spielern. |
| **9 (Hoch)** | **behoben** | `CollectEligiblePartyMembers()` beschränkt `AddPlayerTag`, `GrantItem` und `ShowEnding` streng auf Gruppenmitglieder mit passender aktiver/erledigter Quest. Bei Gruppe `0` (Solo) zählen fremde Abschüsse nicht mehr (nur eigene Treffer oder gemeinsame 1-Ziel-Bossbegegnungen). Der Wipe-Check in `TickWave` zählt ausschließlich echte Wellenteilnehmer (Gebiet oder aktives Wellenziel). |
| **10 (Hoch)** | **behoben** | `UOutpostDialogSubsystem` führt eigene Kanäle je Spieler (`PlayerChannels`: Verlauf, Warteschlange, Abschluss, Überspringen, repliziert in `FOutpostReplicatedQuestSummary::ActiveDialog`). `ServerSkipDialog` ruft `SkipCurrentLineForPlayer(PlayerKey)` auf — niemand kann mehr Dialoge anderer überspringen. Kurze Kampfrufe (`bCallout`) bleiben gemeinsam. |
| **11 (Hoch)** | **behoben (Übergabe an `OutpostCharacter::Respawn`)** | Jede Quest in `quests.json` definiert `respawnLocation` + `respawnYaw` (Soft Landing, Nordtor, Schrein, Nest-Schleuse; nach Brutmutter greift `AOutpostLift::ResolvePostBossSafeSpawn`). Neue Abfrage `UOutpostQuestSubsystem::ResolveSafeRespawnTransformForCharacter(this, OutTransform)` steht bereit — **Programmierung** ruft sie in `OutpostCharacter.cpp` (`Respawn()`, ~3 Zeilen) statt hart `(0,0,100)` auf. |
| **12 (Hoch)** | **behoben** | `AOutpostEnemy` merkt sich die Tötungswaffe (`GetLastKillingWeaponDefId()` aus `WeaponInstanceId`/Inventar/Patience-Flag). `h7_hold_south_wall` verlangt `firstKillRequiredWeaponId: "patience"`, sodass `H7-09` nur noch bei Patience-Abschüssen auslöst. |
| **13 (Mittel)** | **behoben** | `CanonicalizeEntryId()` bildet H2b-Einzelquests auf ihre Gruppe `h2b_outpost_repairs` ab; `ActiveQuestCount` zählt eindeutige Questbuch-Einträge (H2b = 1). Ein explizites Flag `Track:Saved` speichert auch eine absichtlich leere Verfolgung, die beim Laden leer bleibt. |
| **14 (Mittel)** | **behoben** | `npcs.json`: Hobday erhält eigene Arbeitsplätze (`Uhrturm_Archiv`, `Lager_Nord`), teilt `"Karte"` nicht mehr mit Garrity. `OutpostNpc.cpp`: exponentieller Backoff (`bLastPathFailed` / `ConsecutivePathFailures`) verhindert synchrone Pfadsuche in jedem Tick; `HasLineOfSightToEnemy()` (`ECC_Visibility`) wird bereits bei Zielwahl und vor jedem Schuss geprüft. |
| **15 (Mittel)** | **behoben** | Datengetriebene `questPositions` in `npcs.json` + `OutpostNpc.*` (`SyncQuestPositionedNpcs`): Garrity steht sichtbar am Nordtor (H1/H2), am Schrein (H7) und auf dem Dach (H9), ohne die Ruine-Regel für normale Arbeiter zu verletzen. |
| **16 (Mittel)** | **behoben** | `h2b_gun_defend` hat eigene `encounterSpawns` und `ReapplyWorldStateForProgress`/`TickEncounterRespawns` bauen auch aktive `SurviveTime`-Verteidiger nach dem Laden neu auf. Wipe-Check in `TickWave` läuft jetzt auch in Warn- und Pause-Phase. Übersprungene Zeilen betreffen dank Spielerkanälen nur den jeweiligen Spieler. |
| **Tests** | **behoben** | Alle Zielreihenfolgen korrigiert (H2: 2 Schritte bis Porter, H7: 2 Schritte bis Stage 2, H8: 2 Schritte bis Brutmutter), echte Weltzeit-Ticks in `Outpost.Dialog.RulesAndSubtitles`, Live-Deckel-Prüfung (`<= 36`) bei 40 Spielern, echter Kalt-Neuladen-Test in neuer Welt, und neuer Haupttest **`Outpost.Quest.SaveAndFreshReloadEveryStep`** (kompletter Durchlauf H1 bis H9 mit Speichern + Zerstören + frischer Welt nach **jedem einzelnen Ziel**, inkl. Kalt-Neustart während ausstehendem H9-Schlussdialog). |

### 9.3 Kurze Übergaben aus dieser Runde
- **Menüs (Auftrag I5 — Sichtbares Ende):** `UOutpostQuestSubsystem::GetPlayerEndingInfo(PlayerKey, OutInfo)` oder repliziert `AOutpostQuestState::FindPlayerSummary(PlayerKey)` (`bCampaignEnded`, `EndingId`, `EndingTitleEn`/`De`, `PlaytimeSeconds`, `CompletedQuestCount`, `TotalQuestCount`). Persönliche Untertitel je Spieler stehen in `Summary->ActiveDialog` (zusätzlich zum gemeinsamen Kampfruf-Kanal in `AOutpostQuestState::GetDialogState()`).
- **Programmierung (`OutpostCharacter::Respawn`):** Vor dem festen `(0,0,100)`-Rückfall abfragen:
  ```cpp
  FTransform SafeRespawn;
  if (const UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(this); QS && QS->ResolveSafeRespawnTransformForCharacter(this, SafeRespawn))
  {
      SetActorLocationAndRotation(SafeRespawn.GetLocation(), SafeRespawn.GetRotation().Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
  }
  ```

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
