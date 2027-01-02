# Übergabe: Code · Hauptweg (Auftrag HW1)

- **Branch:** `jam/fix-hauptweg` (eingearbeitet: `origin/jam/spiel` `24dcb29` via Merge `03a7a3e`)
- **Basis-Auftrag:** `origin/main:_bmad-output/technik/auftrag-hauptweg.md` (alle 11 Punkte am Stand vor Änderung verifiziert — alle 11 waren echte Fehler im Code/in den Daten)
- **Grenzen eingehalten:**
  - Schießgefühl `7f5a804` (`OutpostCharacter.*`, `OutpostMovement.*`, `weapons.json`) vollständig unberührt.
  - `jam/fix-koop`-Dateien (`OutpostConversationUi.*`, `OutpostEndingUi.*`, `OutpostDialog.*`, `OutpostSession.*`) vollständig unberührt.
  - `OutpostSave.*` nur minimal für Punkt 5 erweitert (`ArchiveProfileForNewGame`, nicht-destruktive Sicherung).
  - Änderungen in `OutpostQuest.cpp` klein und örtlich gehalten, nichts umsortiert.

---

## 1. Ergebnis je Punkt (1–11)

| Nr. | Punkt | Commit | Befund & Umsetzung | Neuer Test |
| --- | --- | --- | --- | --- |
| 1 | H2 Untere Ebene (Innenhof & Durchgang zu The Porter) | `3530300` | Bestätigt: `h2_clear_rooms` endete schon nach 12 Kills in Raum 1–2. Neues Tag `Enemy.H2.Courtyard`, `RequiredTriggers` & `RequiredZeroLivingTag` für Proximity-Trigger, `RequiredClearEnemyTag` & `RequiredProximityTriggers` für `DefeatEnemies`. Alle H2-Trigger geometrisch wandsicher gegen `graybox.json` platziert; 13 Innenhof-Gegner in Raum 4; `h2_clear_rooms` (und damit `Dialog.H2.PorterStart` + Spawn von The Porter) schließt erst ab, wenn der Innenhof frei ist **und** der Spieler am Durchgang `Hof zum Porter` ankommt. | `Outpost.Quest.HW1P1_H2LowerLevelCourtyardAndPorterPassage` |
| 2 | Aufzug besitzt alle 4 Schachttüren | `163cff0` | Bestätigt: `h8_down_into_nest.onComplete` öffnete `porter_sperre` direkt per `set_gate`. Alle `set_gate`-Effekte für `nest_sperre`, `nest_einstieg`, `porter_sperre`, `nest_ausstieg` entfernt + serverseitige Sperre in `OutpostQuest.cpp` (`EOutpostEffectType::SetGate`), sodass nur noch `AOutpostLift` die 4 Türen steuert. | `Outpost.Quest.HW1P2_LiftOwnsAllFourElevatorDoors` |
| 3 | The Porter: 6 Helfer nur aus `bosses.json` | `81a3c0b` | Bestätigt: `quests.json` spawnte 6 zusätzliche `Enemy.H2.PorterAdds` zusätzlich zu den 2×3 Helfern aus `bosses.json`. Alle `Enemy.H2.PorterAdds`-Spawns aus `h2_kill_porter` entfernt; 2 ältere Test-Assertions an 0 Quest-Helfer angepasst. | `Outpost.Quest.HW1P3_PorterAddsOnlyFromBossesJson` |
| 4 | Boss-Arena vor Wiederbelebung zurücksetzen | `bba9cb2` | Bestätigt: `UOutpostRescueSubsystem::FlushPendingBossResets()` setzte nur `UOutpostBossComponent` zurück, nicht aber die Quest-Seite (Eier, Helfer, `FiredHealthTriggers`, `HP:...`-Schlüssel, K1-Events). Neue Methode `UOutpostQuestSubsystem::ResetBossEncounterForArena(...)` (inkl. Fix des alten `HealthTriggers.IsEmpty()`-Skips für Porter, Respekt vor `CeilingFall`-Siegsperre) wird strikt **vor** `CompleteReviveOnServer(...)` aufgerufen. | `Outpost.Quest.HW1P4_BossWipeResetsQuestBeforeRevive` |
| 5 | Hauptmenü: „Fortsetzen“ + „Neues Spiel“ mit Rückfrage & Sicherung | `18d36fe` | Bestätigt: Hauptmenü hatte nur „Spielen“ ohne „Neues Spiel“. `OutpostMenuRules::BuildMainMenuActions` liefert bei bestehendem Spielstand „Fortsetzen“ (`Play`) und darunter „Neues Spiel“ (`NewGame`) mit Inline-Rückfrage (`EMenuConfirmKind::NewGame`). `UOutpostSaveSubsystem::ArchiveProfileForNewGame` sichert den alten Stand nicht-destruktiv als `.before_new_game.<timestamp>.bak`; danach sauberer Neustart ab H1 (auch nach Ende H9). | `Outpost.Menu.HW1P5_MainMenuContinueNewGameAndBackup` |
| 6 | HUD-Hinweis an Nachschubkisten | `164c071` | Bestätigt: Hinweis zeigte „nehmen“ bei geschlossener und „öffnen“ bei offener Kiste. `ClaimedSupplyCrateIds` in `FOutpostReplicatedQuestSummary` ergänzt; `OutpostHudLayout::FindSupplyCratePromptInRange` zeigt jetzt geschlossen → „öffnen“ / „Open“, offen & noch nicht genommen → „nehmen“ / „Take“, danach keinen Hinweis mehr (Authority + replizierter Client). | `Outpost.Hud.HW1P6_SupplyCrateOpenTakeAndHidePrompt` |
| 7 | H1-Anfang: Waffen-Hinweise einzeln, H1-09..14 vor Kampf, Garrity erst am Nordtor, Untere Ebene bis H2 zu | `5acd63a` | Bestätigt: Alle 3 Waffen-Trigger überlappten den Startpunkt, `h1_first_monster` spawnte schon während H1-09..14, Garrity stand sofort am Nordtor, der Weg zur unteren Ebene war offen. Trigger auf 3 getrennte Punkte (`r=90`) getrennt; `DeferStartUntilDialogLineId = "H1-14"` + `TickDeferredObjectiveStarts()` verzögert Luke & ersten Gegner bis nach H1-14; `ObjectiveIds` an `FOutpostNpcQuestPositionDef` platziert Garrity erst ab `h1_clear_forecourt`; neue Sperre `sperre_untere_ebene` in `graybox.json` öffnet erst nach `h2_talk_garrity`. | `Outpost.Quest.HW1P7_H1WeaponsDialogGarrityAndLowerLevelGate` |
| 8 | H7-Reihenfolge & ruhiges Gespräch an der Südmauer | `11e2def` | Bestätigt: `Dialog.H7.Stage3` (Calders Tod H7-10..13) feuerte schon als Stage-2-Warnung vor der ersten Patience-Salve, H7-15..27 liefen ohne `conversation`-Modus und Abgabe lag im Hof statt an der Südmauer. `FirstKillFollowUpDialogTrigger = "Dialog.H7.Stage3"` auf `h7_hold_south_wall` legt H7-10..13 strikt hinter Patience-Salve + H7-09; H7-15..27 auf `"sceneMode": "conversation"` mit Skip-Texten gesetzt; `h7_bring_calder_rifle` + Ovid/Garrity an die Südmauer (`markerName: "Calder"`) verlegt. | `Outpost.Quest.HW1P8_H7CalderDeathAfterPatienceSalvoAndSafeAftermath` |
| 9 | H8: Warnruf H8-12 beim ersten Schrei der Brutmutter | `6657ac4` | Bestätigt: `Dialog.H8.BossScream` (`H8-12`) hatte keinen Aufrufer im Code. `bBroodFirstScreamCalloutFired` in `UOutpostBossComponent` (Reset in `ConfigureForBoss` & `ResetBossEncounter`) löst beim ersten `brood_scream` pro Versuch `Dialog.H8.BossScream` für lebende Arena-Spieler aus. Phasen 2 & 3 bleiben gemäß `game-design.md` inaktiv. | `Outpost.Boss.HW1P9_BroodFirstScreamTriggersH812` |
| 10 | Rufe R-01, R-02, R-04, R-05 mit Abstand | `ca3f7ae` | Bestätigt: Alle 4 Rufe waren in `dialog.json` vorhanden, aber nirgends angeschlossen. R-01 in `OutpostRescue.cpp` (`CompleteReviveOnServer`), R-02 in `OutpostNpc.cpp` (`ApplyEnemyDamage` bei Ausfall von `dunmore`, NPC-Eintrag in `npcs.json` ergänzt), R-04 & R-05 in `OutpostInventory.cpp` (`TryTriggerWeaponSoulCallout` bei Seelen-Stufenaufstieg & Wahlstufe 1/2). Alle nutzen die 60-s-Callout-Abstandsregel und unterbrechen keine Quest-Dialoge. | `Outpost.Dialog.HW1P10_CalloutsR01R02R04R05AndCooldown` |
| 11 | Leistung: Boss-Liste, ≤ 4 Hz Scans, 1 HUD-Gegnerdurchlauf | `4cea091` | Bestätigt: `OutpostAmbientDrones` und `OutpostTraffic` liefen per `TActorIterator<AActor>` über alle Welt-Objekte; Patrouillen-Zielsuche, Tor-Kampf und Boss-Neustart liefen in jedem Tick; `OutpostHud` lief zweimal über `AOutpostEnemy`. Kleine statische Boss-Registry in `UOutpostBossComponent` (`HasAnyEngagedBoss`, `GetActiveBosses`, `GetRegisteredBossCount`), `StepPatrolSoldier` / `UOutpostTrafficSubsystem::Tick` / `UOutpostQuestSubsystem::Tick` auf max. 4×/s (`0.25 s`) gedrosselt, beide `AOutpostEnemy`-Schleifen in `AOutpostHUD::UpdateSnapshot` zu einem Durchlauf zusammengelegt. | `Outpost.Perf.HW1P11_BossListThrottledScansAndSingleHudPass` |

---

## 2. Automatisierte Tests & Statische Prüfungen

- **Gesamtzahl registrierter Automation-Tests:** **179** (eindeutige Namen, +11 neue HW1-Tests gegenüber 168 auf `jam/spiel` `24dcb29`).
- **Abschnitt-3.4-Prüfskripte:**
  - Klammerbilanz & Konfliktmarker: `118` Dateien, `0` Fehler, `0` Konflikte.
  - Enums, JSONs & Test-Duplikate: `0` ungültige `EOutpost*`-Enums, alle JSONs valide, `179` eindeutige Tests.
  - `python3 game/tools/check_graybox_data.py`: `772 Klötze (749 fest, 23 in 18 Sperren), 4 Startplätze, 42 Gegner, 15 Lichter` — OK.
  - `gitleaks git --log-opts="origin/jam/spiel..HEAD" --no-banner`: `0` Funde.
  - Compiler-Fallen-Check auf dem Diff: keine `*_Implementation`-Aufrufe im Header, kein `TObjectPtr::IsValid()`, `CreateDefaultSubobject` nur im Konstruktor, keine verschachtelten `/*` in Blockkommentaren.

---

## 3. Beobachtete Ursachen zu `auftrag-testfehler.md` (nur Diagnose, nicht geändert)

Im Rahmen der Arbeit am Hauptweg wurden die drei in unseren Bereich fallenden Testfehler aus `origin/main:_bmad-output/technik/auftrag-testfehler.md` (Stand `24dcb29`, Bearbeitung liegt bei `jam/probebau`) ursächlich eingegrenzt:

1. **`Outpost.Quest.K1CoreEventsSupplyCratesAndClock`** (`Install clock spring at ground fallbackCm`):
   - Review `a736475` (Finding 6) hat den Boden-Fallback per Default deaktiviert (`outpost.ClockGroundFallback = 0`). Der Test in `OutpostQuestTests.cpp` ruft `TestClockInstallAt(FVector(3160.f, -1200.f, 0.f), TEXT("ground fallbackCm"))` jedoch auf, ohne den CVar vorher zu aktivieren (oder die neue Default-Ablehnung zu prüfen).
2. **`Outpost.Quest.K1PropsA2WeldedEggsAndOverflight`** (`Exported save persists a2_welded`):
   - Schritt 1 des Tests löst `a2_welded` erfolgreich aus (`HasCoreWorldEvent("a2_welded") == true`). Direkt danach ruft Schritt 2 `QuestSys->JumpToQuest(TEXT("h2b_clock"), Key, false)` auf, was intern `AppliedCoreWorldEvents` zurücksetzt und damit `a2_welded` löscht, bevor Zeile 3483 den Export prüft.
3. **`Outpost.Quest.SaveAndFreshReloadEveryStep`** (`Cycle 10: objective 'h2b_east_gun.h2b_gun_defend' completed cleanly after cold reload`):
   - Im `SurviveTime`-Zweig (`OutpostQuestTests.cpp:1384–1404`) tickt der Test 35 s lang die volle Welt (`WorldWrapper.TickTestWorld(0.25f)`), während die gespawnten Verteidiger (`encounterSpawns`) den stillstehenden Spieler ohne Gegenwehr angreifen und zu Boden bringen (`!Char->IsAlive()`). Sobald der Spieler liegt, zählt `TickPlayersProximityAndTimers` `ObjProg.ElapsedSeconds` nicht mehr weiter (im Gegensatz zu `RunAutomatedPlaythrough`, das nur `QuestSys->Tick(0.25f)` ohne Enemy-AI-Ticks ausführt).

---

## 4. Was erst der echte UE-5.9-Bau und Spieltest zeigen kann

Da auf diesem Rechner keine Unreal Engine 5.9 installiert ist, konnten Code und Tests nur statisch (Compiler-Audit, Daten-/Geometrie-/Prüfskripte) geprüft werden. Im echten Bau und Spieltest sind insbesondere zu verifizieren:

1. **Kompilierung & alle 179 Automation-Tests** unter UE 5.9 (inkl. der 11 neuen HW1-Tests, insbesondere `AOutpostHUD::RefreshSnapshotForTest` in der Headless-Testwelt und `outpost.Traffic.ForceFertig` in `HW1P11`).
2. **H2-Geometrie & Spielgefühl am Boden:** Ob die neuen wandsicheren Trigger-Radien in Raum 2, Raum 3, im engen Flur, im Innenhof und am Durchgang `Hof zum Porter` im echten 3D-Level ohne blinde Flecken auslösen und ob die neue Sperre `sperre_untere_ebene` den Zugang zur unteren Ebene optisch und kollisionsseitig sauber schließt/öffnet.
3. **H1-Start & H7-Timing live:** Ob die 3 Waffen-Trigger (`r=90`) beim Vorbeigehen angenehm einzeln anspringen, die Luke + der erste Gegner genau nach H1-14 ohne merklichen Sprung erscheinen, Calders Tod H7-10..13 direkt auf die erste Patience-Salve folgt und H7-15..27 an der Südmauer im ruhigen Gesprächsmodus sauber lesbar sind.
4. **Hauptmenü „Neues Spiel“ & HUD-Prompt:** Visuelles Layout der Rückfragezeile im Hauptmenü (Tastatur/Maus & Gamepad), echtes Dateisystem-Backup unter `Saved/SaveGames`, sowie korrekter Wechsel „öffnen“ → „nehmen“ → ausgeblendet an allen 4 Nachschubkisten im Einzelspieler und im Koop-Client.
5. **Boss-Reset & Leistung:** Live-Wipe bei The Porter und Brutmutter (inkl. sauberem Respawn ohne stehengebliebene Eier/Helfer), H8-12 beim ersten Schrei, R-01/R-02/R-04/R-05 mit 60-s-Abstand sowie Frame-Zeit-Gewinn im Profiler durch Boss-Registry, ≤ 4-Hz-Scans und Single-Pass-HUD.
