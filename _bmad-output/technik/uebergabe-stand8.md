# Übergabe: Achter gemeinsamer Stand (`jam/stand8`)

- **Basis:** `origin/jam/spiel` `b293a54`
- **KI-Nutzung:** Zusammenführen, Konfliktlösung, statische Prüfungen und Compilerfehler-Behebung mit **Gemini Neon** (Google Antigravity).
- **Schießgefühl `7f5a804`:** Unberührt (in `OutpostCharacter.*` nur das freigegebene `OnRep_PatienceUnlocked` aus `jam/fix-koop`; `OutpostMovement.*` unverändert; in `weapons.json` nur die freigegebenen Zielhaltungs-Werte aus `jam/zielhaltung`).

---

## 1. Übernommene Zweige (in Reihenfolge, jeweils eigener Merge-Commit)

1. **`jam/fix-hauptweg` (`96c4c83`)** → Merge `4fee85e` (keine Git-Konflikte)
2. **`jam/fix-koop` (`2c1be8c`)** → Merge `f69145d` (3 Konfliktdateien)
3. **`jam/nebenquests` (`f99eef9`)** → Merge `52760e0` (2 Konfliktdateien)
4. **Compiler-Korrekturen nach erstem Probebau von `f69145d`** → 6 kleine Commits (`10cfaa1` bis `03184f6`)
5. **`jam/drohnen-code` (`976be58`)** → Merge `4069782` (5 Konfliktdateien) + 1 Compiler-Korrektur in `OutpostDroneTests.cpp`
6. **`jam/zielhaltung` (`bbc0b49`)** → Merge `44eacdd` (keine Konflikte)
7. **`jam/probebau` Testkorrekturen (`e68ec4c`, `3cd9c14`)** → Merge `5adce5a` (keine Konflikte)

---

## 2. Konflikte und Lösung (je Konflikt ein Satz)

### Merge `jam/fix-koop` (`f69145d`)
- **`OutpostGameMode.cpp` (`RegisterAuthenticatedPlayer` & `GrayboxSpawnTransform`):** Hauptweg wollte alte Spielstände hinter der geschlossenen `sperre_untere_ebene` vor das Nordtor setzen, Koop wollte Solo und Server einheitlich über `ResolveSafeSavedWorldPlace` (inkl. Schacht-, Boss- und Fortschrittsprüfung) auflösen — gelöst, indem die Sperrenprüfung direkt in `ResolveSafeSavedWorldPlace` liegt und beide Wege sie dadurch gemeinsam nutzen.
- **`OutpostHud.h`:** Hauptweg ergänzte Test-/Leistungs-Helfer für die Kisten- und Gegnerprüfung, Koop ergänzte `GetReadyPartyInviteTarget()` — gelöst, indem beide Deklarationen nebeneinander erhalten blieben.
- **`OutpostQuest.cpp` (`Tick`):** Hauptweg rief `TickDeferredObjectiveStarts()` für den verzögerten H1-Start auf, Koop prüfte ablaufende Gruppeneinladungen und den HUD-Aktualisierungs-Takt — gelöst, indem beide Blöcke nacheinander im selben `Tick` laufen.
- **`OutpostQuest.cpp` (`BuildPlayerSummary`):** Hauptweg übertrug `ClaimedSupplyCrateIds` für Kisten-Hinweise auf Clients, Koop übertrug `EndingHorizon` je Spieler für H9-Nachzügler — gelöst, indem beide Felder im Summary befüllt (und in `AreReplicatedSummariesEqual` verglichen) werden.

### Merge `jam/nebenquests` (`52760e0`)
- **`OutpostPlaytestBot.cpp`:** Hauptweg berücksichtigte `RequiredClearEnemyTag` bei der Gegnerwahl im Innenhof, Nebenquests schlossen Zielscheiben als Bedrohung aus und nahmen sie nur im Schießstand-Ziel an — gelöst, indem `bMatchesTag` alle drei Fälle prüft und `bImmediateThreat` Zielscheiben ausnimmt.
- **`OutpostQuest.cpp` (Log-Zeilen in `TryCompleteQuest` & `ProcessPendingItemGrants`):** Koop schwärzte Spielerkennungen mit `RedactPlayerKeyForLog`, Nebenquests ergänzten den Abschlusszähler bzw. die neutralere Formulierung `reward` — gelöst, indem beide Log-Zeilen `RedactPlayerKeyForLog` mit den neuen Infos nutzen (plus 4 weitere Nebenquest-Logs ebenfalls geschwärzt).
- **`OutpostQuest.cpp` (`NotifyPlayerInteractByKey`):** Koop brauchte den Dach-Check für das H9-Finale samt Funkhinweis an Nachzügler und geteilte Gruppen-Interaktionen, Nebenquests brauchten den Zwei-Pass-Vorrang (Hauptquests vor Nebenquests, Sperre bei Welle/Nest/Boss) sowie Zweig-Entscheidungen und Schießstand — gelöst, indem beide Pässe laufen, der H9-Dach-Check im Hauptquest-Pass bleibt und pro Gruppenmitglied nach dem ersten Treffer abgebrochen wird (bei gruppenweiter Zweig-Entscheidung sofort für die ganze Gruppe).
- **`OutpostQuest.cpp` (`TickPlayersProximityAndTimers`):** Koop begrenzte `CollectPartyMembers` auf die Gruppen-Reichweite, Nebenquests prüften `IsSideQuestContextSuppressedForPlayer` — gelöst, indem beide Zeilen zusammen ausgeführt werden.
- **`OutpostQuest.cpp` (`BuildPlayerSummary`):** Koop baute Gruppenmitglieder, Einladungen und `ActionableInteractTargets`, Nebenquests trennten Haupt- und Nebenquest-Zähler im Abspann — gelöst, indem beides erhalten blieb und `ActionableInteractTargets` zusätzlich Haupt- vor Nebenquests ordnet, gesperrte Quests auslässt sowie N2-Feldfunk und N17-Schießstand einschließt.
- **`OutpostQuest.cpp` (`ResetAllProgress`):** Koop setzte Gruppen- und Einladungslisten zurück, Nebenquests leerten die Asset- und Sichtungs-Caches — gelöst, indem beide Reset-Blöcke ausgeführt werden.

### Merge `jam/drohnen-code` (`4069782`)
- **`OutpostHud.cpp` (Includes):** Koop brauchte `OutpostConversationUi.h`, Drohnen brauchten `OutpostCompanionDrone.h` — gelöst, indem beide Includes eingebunden wurden.
- **`OutpostInputRouter.cpp` (Includes & `IsGameplayInputBlocked`):** Koop blockierte Spieleingaben bei aktivem Gespräch, Drohnen bei offener Werkbank — gelöst, indem beide Includes und beide Sperrprüfungen aktiv sind.
- **`OutpostMenu.cpp` (Includes):** Hauptweg brauchte `OutpostDialog.h`, Drohnen brauchten `OutpostDroneBench.h` — gelöst, indem beide Includes eingebunden wurden.
- **`OutpostQuestController.h` & `OutpostQuestController.cpp` (Includes, RPCs & `ExecuteInteractOnServer`):** Koop brachte die 4 Gruppen-/Einladungs-RPCs und `OutpostHud.h`, Drohnen brachten `ClientOpenDroneWorkbench`, die Drohnen-Includes und den Werkbank-Fallback nach Quests und Boss-Munitionskiste — gelöst, indem alle RPCs, Includes und die vollständige `E`-Reihenfolge (Leiter → Gespräch → Hauptquest → Nebenquest → Angebot → Nachschubkiste → Boss-Munitionskiste → Drohnen-Werkbank) erhalten blieben.

---

## 3. Stille Wechselwirkungen geprüft und angepasst

- **`OutpostQuest.cpp` (`AreReplicatedSummariesEqual`):** Um `ClaimedSupplyCrateIds`, `CompletedSideQuestCount` und `TotalSideQuestCount` erweitert, damit Kisten-Hinweise und Nebenquest-Zähler auf Clients sofort ohne weitere Zustandsänderung ankommen.
- **`OutpostQuest.cpp` (`TickWave` & `FireWaveStageFirstSalvoDialogs`):** Erste Patience-Salve und H7-09..H7-13 prüfen `IsPlayerParticipatingInWave`, sodass nur echte Wellen-Teilnehmer die Salve auslösen und hören, während alle Wellen-Dialoge (Koop) an alle Teilnehmer gehen und H7-10..H7-13 vor H7-14 garantiert bleiben.
- **`OutpostHud.cpp` (`bNearCrate` Onboarding-Hinweis):** Nutzt wie die Hauptabfrage `bUseAuthorityQuestSub`, damit Client-Simulationen nie auf das leere Client-Questsystem zugreifen.
- **`OutpostQuest.cpp` (Datenschutz-Logs):** Alle 6 neuen Nebenquest-`UE_LOG`-Stellen mit `PlayerKey` auf `RedactPlayerKeyForLog` umgestellt (0 ungeschwärzte Spielerkennungen im Code).
- **Geprüft und verträglich befunden:** Vorgemerkte Abschüsse in H1 (`EarlyKillsByTag` + `TickDeferredObjectiveStarts`), Boss-Reset vor Wiederbelebung inkl. Siegsperre, Licht-Rangfolge nach H7 (`night → breach → outpost_finished`), „Neues Spiel“ rein auf Offline-Profil (Server-Spielstände je Spieler unberührt), Controller-Belegungen in `menu.json` ohne Doppelbelegung, `InitializeLoadout` setzt Drohnen-Baupläne beim Neustart auf Standard zurück.

---

## 4. Behobene Compilerfehler (je Ursache eigener Commit)

1. `OutpostConversationUi.cpp` (`10cfaa1`): `FOutpostConversationChoice::ChoiceTag` statt `Tag` (3 Stellen).
2. `OutpostGameMode.cpp` (`6305a8e`): `UWorld*` statt `const UWorld*` für `AOutpostGate::FindGate`.
3. `Tests/OutpostCoopTests.cpp` (`2a7dcea`): `GetConversationSnapshotForPlayer` (`void`) vor `TestTrue` aufrufen statt als Bedingung.
4. `Tests/OutpostMenuTests.cpp` (`222bdd9`): `Session->ConfigureForTests(TEXT(""), true)` statt nicht vorhandenem `SetSuppressTravelAndExitForTests`.
5. `Tests/OutpostQuestTests.cpp` (`b72bca9`): `RescueSys->ServerTickRescues(0.05f)` statt nicht vorhandenem `Tick`.
6. `OutpostGameMode.h` (`03184f6`): `FindSafeSpawnTransform` öffentlich gemacht für den HW1P7-Test.
7. `Tests/OutpostDroneTests.cpp`: `FOutpostDamageHitEntry::DamageAmount` statt `Damage` (3 Stellen, bei der Deklarationsprüfung vor dem Push gefunden).

---

## 5. Nachbesserung nach der Gegenprüfung von `e5f59c3` (je Ursache ein Commit)

1. **`4d18224` (Punkt 1 — Controller-Einladung & Tasche):** `OutpostInventoryUi` bindet die Controller-Tasche (`Bag`, Steuerkreuz rechts) über `UOutpostInputRouter` statt über den globalen Slate-PreProcessor, sodass `LB + Steuerkreuz rechts` die Gruppeneinladung annimmt. Übrige Fenster-Tasten geprüft (nur Tastatur-Kürzel bzw. offene Fenster, kein weiterer Controller-Konflikt). Test über den echten Weg: `Outpost.Coop.Stand8P1_ControllerPartyAcceptChordNotStolenByBag` (`Tests/OutpostCoopTests.cpp`).
2. **`279fe60` (Punkt 2 — `E`-Hinweis & Reihenfolge bei Nebenquest-Angeboten auf Clients):** `FOutpostReplicatedInteractTarget` trägt `PriorityTier` (`0 = Hauptquest`, `1 = laufende Nebenquest`, `2 = Nebenquest-Angebot`), `BuildPlayerSummary` überträgt auch verfügbare Angebote, und `OutpostHudLayout::FindInteractPromptInRange` sortiert auf Clients exakt wie auf dem Server (`PriorityTier`, erst dann Abstand). Test über den echten Weg: `Outpost.SideQuest.Stand8P2_RemoteClientSeesOffersAndPriorityOrder` (`Tests/OutpostSideQuestTests.cpp`).
3. **`0b2b5f3` (Punkt 3 — `E`-Hinweis an der Drohnen-Werkbank):** Eigener Hinweis `EInteractPromptKind::DroneWorkbench` im HUD, nur wenn die Werkbank verfügbar ist, der Spieler nah genug steht und kein höherer Hinweis (Gespräch, Quest, Kiste) vorgeht. Test über den echten Weg: `Outpost.Drones.Stand8P3_HudInteractPromptAtWorkbenchAndPriority` (`Tests/OutpostDroneTests.cpp`).
4. **`c570f81` (Punkt 4 — N39 startet nach Abschluss nicht von selbst neu):** `NotifyEnemyKilled` in `OutpostQuest.cpp` sperrt den Eliten-Autostart für bereits abgeschlossene Quests (`QuestCompletionCounts` / `CompletedQuests`), sodass N39 danach nur noch am Aushang startet. Test über den echten Weg: `Outpost.SideQuest.Stand8P4_N39DoesNotAutoRestartOnEliteKillAfterCompletion` (`Tests/OutpostSideQuestTests.cpp`).
5. **Punkt 5 — unnötige Arbeit je Bild reduziert (3 kleine Commits):**
   - `929cdc6` (5a): `IsSideQuestContextSuppressedForPlayer` nutzt `UOutpostBossComponent::GetActiveBosses` statt aller Gegner.
   - `436a22e` (5b): Begleitdrohnen-Abgleich auf 4 Hz gedrosselt (`0.25 s`), Schweben läuft nur clientseitig am Modell (`LeaderFrameMesh`) statt auf der replizierten Actor-Position, und `AOutpostHUD` merkt sich die eigene Drohne per `TWeakObjectPtr` + Such-Takt.
   - `2237c84` (5c): `TickShootingRanges` markiert den Zustand nur noch bei voller Sekunde (zusätzlich zu Start, Treffer, Abbruch und Ende).
6. **`3f50163` (Punkt 6 — Server-Audio & R-02):** Das Rauschen vor H7-27 (`world_speaker_hum`) spielt jeder Client selbst in `UOutpostDialogSubsystem::PlayLineAudioAndComputeDuration` (nicht nur der Server); `R-02` (`Dialog.Callout.DunmoreDown`) geht über `GetActiveWaveParticipantKeys` gezielt an die Teilnehmer der laufenden Welle.
7. **`6098478` (Punkt 7 — Werkbank bei Menü & „Neues Spiel“):** `UOutpostDroneBenchSubsystem` schließt sofort, wenn das Haupt- oder Pausenmenü aufgeht (im Menü-Aufruf und im `Tick`); „Neues Spiel“ räumt über `ResetAllCompanionsAndCooldowns()` auch aktive Begleitdrohnen und deren Wartezeiten ab.
8. **`a77e95d` (Punkt 8 — Patience-Magazin):** Ein beim Beginn der Wellenstufe bereits angebrochenes Magazin wird in `TickWave` nur noch als Ausgangswert gemerkt und zählt nicht als erste Salve.
9. **`70902a3` (Punkt 9 — Gleaner & Watchbill auf dem Server):** `SyncCharacterQuestBuffs` berücksichtigt den Weltzustand (`Courtyard`, `World.H7.WaveDefeated`) nur noch im Einzelspiel (`!UsePerPlayerServerStorage()`); auf dem Server schaltet ausschließlich der eigene Fortschritt `D14` (Porter) und `D12` (H7) frei. Test über den echten Weg: `Outpost.Drones.Stand8P9_ServerBlueprintUnlocksUseOwnProgressNotWorldState` (`Tests/OutpostDroneTests.cpp`).

---

## 6. Statische Prüfungen & was nicht geprüft werden konnte

- **Geprüft:** 40 JSON-Dateien valide und ohne doppelte Schlüssel, 219 eindeutige Automation-Testnamen ohne Doppelungen (214 + 5 neue Tests zu Punkten 1–4 und 9), Klammerbilanz über alle geänderten C++-Dateien sauber, `check_graybox_data.py` bestanden, alle RPCs mit `_Implementation`, alle replizierten `UPROPERTY` in `GetLifetimeReplicatedProps`, Deklarations-/Sichtbarkeits-/Const-/Rückgabetyp-Prüfung über alle geänderten und neuen Dateien, `gitleaks` über den gesamten Bereich ohne Befund.
- **Nicht prüfbar (ohne Unreal Engine auf diesem Rechner):** Echtes UHT-/C++-Kompilieren und Linken unter Unreal Engine, Ausführen der 219 Automation-Tests, Laufzeitverhalten im Spiel (UI-Darstellung, Kamera/Kollision/NavMesh, Netzwerk-Replikation zwischen Server und Clients, Audio-Hörprobe).
