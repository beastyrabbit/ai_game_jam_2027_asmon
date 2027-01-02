# Übergabe Auftrag KO1: Zusammen spielen auf dem Server (`jam/fix-koop`)

**Status:** geschrieben, statisch geprüft, nicht kompiliert (keine UE 5.9 auf diesem Rechner).  
**Branch:** `jam/fix-koop` (Basis `origin/jam/spiel` inkl. Merge `24dcb29f`).  
**Tabu beachtet:** Schießgefühl `7f5a804` unberührt, `quests.json` unberührt, keine neuen Bilder, keine fremden Modelle/Agenten, kein Server gestartet/angesprochen.

---

## Teil 1: Ursprünglicher Auftrag KO1 (`df6db3c6`, alle 8 Funde bestätigt & behoben)

Aufzug (KO1-3), Hinweise „E“ bei Mitspielern (KO1-6), Patience `OnRep` (KO1-7) und Gastgeber im eigenen Spiel (KO1-8) wurden in der Gegenprüfung als in Ordnung abgenommen.

| Nr. | Thema | Ergebnis |
| --- | --- | --- |
| **1** | **Gruppen (2–5 Spieler)** | Umgesetzt, nachgebessert in Teil 2 (Punkte 4, 5, 8, 9). |
| **2** | **Server speichert Questfortschritt** | Umgesetzt, nachgebessert in Teil 2 (Punkte 2, 7, 10). |
| **3** | **Verbindungsabbruch im Aufzug** | **Abgenommen** (`ResolveSafeSavedWorldPlace` für Solo & Server + Logout-Schutz). |
| **4** | **Gespräche und Ende** | Umgesetzt, nachgebessert in Teil 2 (Punkte 1, 3, 11). |
| **5** | **Ende H9 auf dem Dach** | Umgesetzt, nachgebessert in Teil 2 (Punkt 3). |
| **6** | **Hinweise „E“ bei Mitspielern** | **Abgenommen** (`ActionableInteractTargets`). |
| **7** | **Patience `bPatienceUnlocked` `OnRep`** | **Abgenommen** (`OnRep_PatienceUnlocked`). |
| **8** | **Gastgeber im eigenen Spiel** | **Abgenommen** (`AOutpostSessionAuthProxy::BeginPlay`). |

---

## Teil 2: Nachbesserung nach der Gegenprüfung von `df6db3c` (alle 12 Punkte + Phasen-Analyse)

`origin/jam/spiel` (`24dcb29f`) wurde vorab sauber eingearbeitet (`c87cb533`). Alle 12 Punkte wurden am Code nachgeprüft und bestätigt.

| Nr. | Thema | Nachprüfung | Umsetzung |
| --- | --- | --- | --- |
| **1** | **Gesprächsprotokoll schließt nicht mehr** | **Bestätigt** (`OutpostConversationUi.cpp:1842–1850`): `HandleBackOrLeave` setzte `Machine.bLogOpen = false` nur lokal; `SyncBoundConversationFromServer` überschrieb es sofort wieder mit `Snap.bLogOpenPaused == true` — auch beim Spielen allein. | **`OutpostConversationUi.h/.cpp`:** Gemeinsamer Helfer `NotifyServerDialogLogOpen(bool bOpen)` für `HandleToggleLog()`, `HandleBackOrLeave()` (Escape / Controller B) und `FinishConversationInternal()`. Bei Escape/B mit offenem Protokoll wird `bLogOpenPaused = false` sofort auch auf dem Server/Kanal gesetzt; bei frühem Gesprächsabbruch wird sauber `EndConversationCleanlyForPlayer` / `RequestEndConversation` ausgelöst. |
| **2** | **Spielstände vergiften die Welt** | **Bestätigt** (`OutpostQuest.cpp:3137, 3186–3204, 3428–3490, 3813–3823`): Per-Spieler-Server-Spielstände schrieben globale `CourtyardState`, `WorldTag:*`, `Event:*` und `CoreEvent:*` mit. | **`OutpostQuest.cpp`:** `BuildOutpostQuestProgressSave` speichert im Server-Modus (`!bIncludeSoloForeignFlags`) ausschließlich den eigenen Fortschritt (`CourtyardState = 0`, keine globalen `WorldTag:*`/`Event:*`/`CoreEvent:*`). `ApplySavedQuestProgressStruct` und `ReapplyWorldStateForProgress` ignorieren fremde globale Flags im Server-Modus und leiten Hof, Tore, Ereignisse und Weltmarken rein aus dem eigenen Quest-/Ziel-/Teile-Fortschritt des Spielers ab. |
| **3** | **Ende H9 für Nachzügler** | **Bestätigt** (`OutpostEndingUi.cpp:1748–1759`, `OutpostQuest.cpp:5703–5749`): `EndingHorizonState` war global auf `AOutpostQuestState`; Nachzügler auf H9-07 bekamen fremde Horizontlichter und lösten `NotifyH911Completed()` zu früh aus. | **`OutpostQuest.h/.cpp`, `OutpostDialog.h/.cpp`, `OutpostEndingUi.cpp`:** Eigenes `FOutpostEndingHorizonState EndingHorizon` je Spieler auf `FPlayerProgress` und `FOutpostReplicatedQuestSummary`. `ExecuteSwitchCueNow(PlayerKey, ...)` ruft `NotifyHorizonBeaconTriggeredForPlayer(PlayerKey, ...)` auf und schaltet globale Scene-Switches/Core-Events nur noch im Solo-Spiel (`NM_Standalone`). `OutpostEndingUi::SyncLiveDialogAndQuest` liest `LocalSummary->EndingHorizon` und schaltet bei aktiver H9-07..H9-11-Zeile niemals vorzeitig auf `bH911Passed`. |
| **4** | **Einladungen** | **Bestätigt** (`OutpostQuest.cpp:2498–2609`): Vorhandene Einladung wurde überschrieben, Antwort hatte keine Einladungs-ID, keine Sperrfrist nach Ablehnen, kein Pawn-/Lebend-/Sichtlinienzwang, keine Ablehnen-Option. | **`OutpostQuest.h/.cpp`, `OutpostQuestController.h/.cpp`, `OutpostSettings.h/.cpp`, `OutpostMenu.cpp`, `menu.json`:** (a) Bestehende offene Einladung wird nie überschrieben (`target_has_pending_invite`). (b) Eindeutige `uint32 InviteId` je Einladung (`PendingInviteId` im Summary, `RespondToPartyInvite(TargetKey, InviteId, bAccept)`, `ServerRespondToPartyInvite(uint32, bool)`). (c) 60 s Pause (`PartyInviteDeclineCooldownSeconds = 60.f`) nach Ablehnen für dasselbe Paar `(Absender → Ziel)`. (d) Serverseitig Pflicht: beide haben lebende Figur (`no_pawn` / `not_alive`), `≤ 8 m` (`too_far`) und freie Sichtlinie (`ECC_Visibility`, `no_line_of_sight`). (e) Persistente Einstellung **„Einladungen ablehnen“ / „Decline party invites“** (`bDeclinePartyInvites` im Tab Interface, per `ServerSetDeclinePartyInvites` auf den Server gespiegelt). |
| **5** | **Bedienung (eigene Aktion statt E)** | **Bestätigt**: Einladen hing als Fallback an `E`, HUD nutzte direktes `WasInputKeyJustPressed(EKeys::J/K/H)` ohne Router, ohne Controller-Belegung und ohne Halbe-Sekunde-Ansehen. | **`menu.json`, `OutpostSettings.h/.cpp`, `OutpostInputRouter.cpp`, `OutpostQuestController.h/.cpp`, `OutpostHud.h/.cpp`:** (a) Einladen vollständig von `E` (`Use`) entfernt (weder in `ExecuteInteractOnServer` noch auf `InteractPrompt`). (b) Drei eigene, umbelegbare, konfliktfreie Aktionen im Router: `PartyInvite` (`P` / `LB + D-Pad Hoch`), `PartyAccept` (`J` / `LB + D-Pad Rechts`), `PartyDecline` (`K` / `LB + D-Pad Links`). (c) 0,5 s Anseh-Timer + Sichtlinie im HUD (`OutpostHud.cpp`) vor Anzeige des eigenen „Linie“-Einladungshinweises mit Live-Tastenbeschriftung (`FormatActionBindingLabel`). (d) Alle drei Aktionen laufen ausschließlich über `UOutpostInputRouter` und werden blockiert, sobald Menü, Inventar, Questbuch, Karte, Todes-/Endbildschirm oder ein Gespräch (`UOutpostConversationSubsystem::IsConversationActive()`) offen ist. |
| **6** | **Große Welle** | **Bestätigt** (`OutpostQuest.cpp:6513–6604`): `CountWaveParticipants` und `TickWave` zählten Unbeteiligte (ODER-Verknüpfung); `CompleteWaveStageObjectives` vergab Fortschritt auch an Getrennte/Entfernte. | **`OutpostQuest.cpp`:** Gemeinsamer Helfer `IsPlayerParticipatingInWave` (striktes **UND**: `bConnected` + aktives Wellenziel für `WaveId` + Figur innerhalb `WaveAreaRadiusCm`). Durchgehend genutzt in `CountWaveParticipants`, `TickWave` (Wipe-/Retry-Prüfung) und `CompleteWaveStageObjectives`. |
| **7** | **Später dazukommen** | **Bestätigt** (`OutpostQuest.cpp:3336–3355`): `SetCourtyardState` prüfte `E.StringValue` statt `E.Target`; `TriggerLight` konnte laufende Nacht wieder auf Tag setzen. | **`OutpostQuest.cpp`:** Hofzustand liest `!E.Target.IsEmpty() ? E.Target : E.StringValue` über `OutpostSceneRules::ParseCourtyardState`. `TriggerLight` überschreibt auf Mehrspieler-Servern weder beim additiven Nachladen (`!bResetWorldFirst`) noch beim Live-Start (`ExecuteSingleEffect`) eine laufende `night` (`ActiveWave.bActive` oder `PresetName == "night"`) mit Tag-/Standardlicht. |
| **8** | **Netzlast** | **Bestätigt** (`7590–7598, 8103–8264`): Blindes `bStateDirty = true` alle 0,25 s + unbedingtes `ForceNetUpdate()` + Broadcast aller `PlayerSummaries` an alle Clients. | **`OutpostQuest.h/.cpp`, `OutpostQuestController.h/.cpp`, `OutpostHud.cpp`, `OutpostQuestUi.cpp`:** (a) Persönliche Daten (Ziele, Tracked, ActionableInteractTargets, persönlicher Dialog, `EndingHorizon`, Gruppe, Einladungen) replizieren über `COND_OwnerOnly` auf `UOutpostQuestControllerComponent::PersonalQuestSummary`. (b) Auf Mehrspieler-Servern bleibt das globale `AOutpostQuestState::PlayerSummaries`-Array leer — kein Spieler erhält Daten anderer Spieler. (c) `CheckPartyOrInviteVisualChanged()` und `AreReplicatedSummariesEqual()` + Änderungsprüfungen in allen `AOutpostQuestState`-Settern verhindern Netzwerk-Updates ohne echte Änderung. |
| **9** | **Kennungen & Namensfilter** | **Bestätigt**: `PlayerKey` lag im Broadcast-`PlayerSummaries` und in 22 `UE_LOG`-Zeilen (`OutpostQuest.cpp`, `OutpostDialog.cpp`); HUD las `BestOtherPS->GetPlayerName()` ungefiltert. | **`OutpostQuest.h/.cpp`, `OutpostQuestController.cpp`, `OutpostDialog.cpp`, `OutpostHud.cpp`:** `PlayerKey` wird auf der `COND_OwnerOnly`-Leitung geleert und nie an andere Clients geschickt; alle `UE_LOG`-Ausgaben nutzen `RedactPlayerKeyForLog` (`local` / `slot#NNNN`, niemals Rohschlüssel/Hash); alle HUD-Spielernamen laufen durch `UOutpostQuestSubsystem::SanitizePlayerDisplayName`. |
| **10** | **Quarantäne `.bak` & Ort+Quest-Speichern** | **Bestätigt**: `QuarantineCorruptFile` ließ kaputte `.bak` liegen; `SavePlayerProgressToSaveSubsystem` sicherte auf dem Server nur die Questdatei ohne den Ort. | **`OutpostSave.cpp`, `OutpostQuest.cpp`:** `QuarantineCorruptFile` verschiebt Hauptdatei **und** begleitende `.bak` nach `*.corrupt.<Stamp>`. `SavePlayerProgressToSaveSubsystem` speichert im Server-Modus zusätzlich den sicheren Weltort (`SaveServerPlayerWorldPlace`, inkl. Am-Boden-Sicherheitsort und Schacht-Oben-Prüfung). |
| **11** | **Untertitel H9-12 bis H9-14** | **Bestätigt** (`OutpostEndingUi.cpp:1712`, `OutpostDialog.h/.cpp`): Beim Eintritt in die 0,5-s-Auto-Pause oder das manuelle Weiter-Warten fiel `RemainingSeconds` auf `0` und `ServerEndTimeSeconds` lief ab → Untertitel verschwanden zu früh. | **`OutpostDialog.h/.cpp`, `OutpostQuest.cpp`, `OutpostEndingUi.cpp`:** Neues Flag `bHoldUntilAdvance` auf `FOutpostDialogActiveSubtitle` (hält `IsActive()` während Auto-Nachlaufpause und manuellem Warten aktiv), `ServerEndTimeSeconds = 0.0` für `SafeConversation`-Zeilen und `bIsSafeConversation`-Prüfung in `OutpostEndingUi::SyncLiveDialogAndQuest` → H9-12 bis H9-14 bleiben stehen, bis der Server weiterschaltet oder beendet. |
| **12** | **Tests mit Server und zwei Clients** | **Geprüft & dokumentiert** (siehe Abschnitt unten). | **4 neue Regressionstests** in `OutpostCoopTests.cpp` (gesamt jetzt **10 Koop-Tests**, **178 eindeutige Automation-Tests** im Projekt) + klare technische Begründung zu UE-5.9-Headless-Grenzen + fester Handtest-Ablauf unten. |
| **Analyse** | **Gemischter Fortschritt (H1 neben H9)** | **Nur Analyse (nichts gebaut)** | Dokumentiert in [`_bmad-output/technik/phasen-analyse.md`](phasen-analyse.md) mit Orts-/Quest-Konfliktliste und 2 konkreten Architektur-Vorschlägen inkl. Aufwand & Risiko. |

---

## Teil 3: Zweite Nachbesserung nach der Gegenprüfung von `fa7afde` (alle 8 Punkte)

| Nr. | Thema | Ergebnis |
| --- | --- | --- |
| **1** | **Kompilierfehler `UOutpostSaveSubsystem::Get`** | Behoben (`OutpostCoopTests.cpp:1026, 1087` → `UOutpostSaveSubsystem::Find`, zusätzlich verwaistes `E.StringValue` in `OutpostQuest.cpp:3666` entfernt) und sofort vorab gepusht (`760238c6`). |
| **2** | **Quest & Gruppe nach Anmeldung** | `AOutpostGameMode::GetAuthenticatedPlayerKey` ergänzt; `ResolvePlayerKey` und `ResolvePlayerKeyForCharacter` fragen zuerst die GameMode-Anmeldung ab; `RegisterAuthenticatedPlayer` ruft danach `QuestSys->SyncReplicatedStateNow()` auf (Reihenfolge „Quest vor Inventar“ unverändert). |
| **3** | **„Einladungen ablehnen“ nach Beitritt / Reconnect** | `UOutpostQuestControllerComponent::OnRep_PersonalQuestSummary` (und lokales `SetPersonalQuestSummaryOnServer`) sendet die Einstellung nach dem ersten Empfang des persönlichen Stands erneut (inkl. Server-Puffer `PendingDeclinePartyInvitesByKey`). |
| **4** | **Lichtwechsel nach H7 (`night` → `breach` → `outpost_finished`)** | Rangprüfung (`day=0 < night=1 < breach=2 < outpost_finished=3`) verhindert Rückschritt bei aktiver Welle oder aus früheren Quests, erlaubt aber normalen Fortschritt H7 → H8 → H9; `ActiveWave.bActive = false` wird vor `CompleteWaveStageObjectives` beim Wellensieg gesetzt. |
| **5** | **Spielerkennung im Log (`OutpostQuest.cpp:3912`)** | Auf `RedactPlayerKeyForLog` umgestellt; Gesamtsuche über alle `*.cpp` zeigt 0 ungeschwärzte `PlayerKey`-Ausgaben in `UE_LOG`. |
| **6** | **H1-Neuling schaltet Weltschalter nicht aus** | `SetSceneSwitch` (Live & additives Nachladen) schaltet auf Mehrspieler-Servern bereits aktive Schalter `bruch`, `luke`, `zeichen`, `bolzen` nicht wieder auf `false`. |
| **7** | **Dialoge der großen Welle (geprüft & bestätigt)** | Bestätigt in `OutpostQuest.cpp:6910, 6967, 7127, 7244, 7262` (`GetPrimaryPlayerKeyInWorld`). `ExecuteWaveEffects` liefert `TriggerDialog`-Effekte nun an alle Wellenteilnehmer (inkl. Snapshot vor `CompleteWaveStageObjectives` für `OnWinEffects`); H7-09..H7-13 unberührt. |
| **8** | **Tests über den echten Weg** | Neuer Test `Outpost.Coop.RealAuthLoginDeclineSettingLightProgressionAndWaveDialogs` (Anmeldung & Reconnect über `RegisterAuthenticatedPlayer`, Ablehnen über `UOutpostSettings` + `OnRep_PersonalQuestSummary`, Licht H7→H8→H9, H1-Schalter, Wellendialoge für alle Teilnehmer), LOS-Wandtest in `InviteHardeningAndDedicatedRouterBindings`, Client-Patience-`OnRep` per `FBoolProperty` ohne vorheriges `SetPatienceUnlocked`. |

---

## Tests (Stand: 179 eindeutige Automation-Tests, davon 11 in `OutpostCoopTests.cpp`)

### Neue Tests aus Nachbesserung 1 & 2 (`game/Source/Outpost/Tests/OutpostCoopTests.cpp`)
7. `Outpost.Coop.LogEscapePerPlayerHorizonAndH9SubtitleHold` (Nachbesserung 1: Punkte 1, 3, 11)
8. `Outpost.Coop.ServerSaveIsolationNightGuardAndBakQuarantine` (Nachbesserung 1: Punkte 2, 7, 10)
9. `Outpost.Coop.InviteHardeningAndDedicatedRouterBindings` (Nachbesserung 1: Punkte 4, 5 + Nachbesserung 2: Punkt 8 LOS-Wand)
10. `Outpost.Coop.WaveParticipantsOwnerOnlyReplicationAndPrivacy` (Nachbesserung 1: Punkte 6, 8, 9)
11. `Outpost.Coop.RealAuthLoginDeclineSettingLightProgressionAndWaveDialogs` (Nachbesserung 2: Punkte 2, 3, 4, 6, 7, 8)

### Warum echte Server+2-Client-Netztests im UE-5.9-Headless-Automationslauf nicht voll laufen

In Unreal Engine 5.9 lassen sich im fensterlosen Automationsmodus (`-nullrhi -unattended -ExecCmds="Automation RunTests Outpost.Coop"`) **keine** echten `UIpNetDriver`-Loopback-Verbindungen aus einem `NM_DedicatedServer` und zwei getrennten `NM_Client`-Instanzen innerhalb von `IMPLEMENT_SIMPLE_AUTOMATION_TEST` zuverlässig ausführen:

1. **Synchroner Ein-Tick-Lauf:** `IMPLEMENT_SIMPLE_AUTOMATION_TEST::RunTest()` läuft synchron innerhalb eines einzelnen Engine-Ticks. Ein echter Netz-Handshake (`NMT_Hello` → `NMT_Login` → `NMT_Join` → `PostLogin` → `InitialBunch` → `COND_OwnerOnly`-Delta-Replikation) braucht einen laufenden mehrtaktigen `FEngineLoop` / `UNetDriver::TickDispatch`+`TickFlush`-Kreislauf über getrennte `UGameInstance`/`FWorldContext`-Kontexte.
2. **PIE-Abhängigkeit & UDP-Ports:** Unreals Multi-Client-Welt-Duplizierung (PIE Server + 2 Clients in einem Prozess) steht nur im Editor-PIE mit Fenster/Editor-Subsystem zur Verfügung, nicht im gekochten oder `-nullrhi`-Commandlet. Reale Loopback-Sockets (`UIpNetDriver`) erfordern freie OS-UDP-Ports und schlagen in parallelen/eingeschränkten Testumgebungen fehl.
3. **Was unsere 10 Tests stattdessen sicher abdecken:** Alle serverautoritativen Zustandsübergänge mit mehreren `AOutpostPlayerController`/`AOutpostPlayerState`/`AOutpostCharacter`-Akteuren, `SetForcePerPlayerServerStorageForTests(true)`, leerem Broadcast-`PlayerSummaries`-Array, `COND_OwnerOnly`-`PersonalQuestSummary` ohne `PlayerKey`, Router-Aktionen/Chords, Quarantäne inkl. `.bak` und Neustarts über getrennte `FTestWorldWrapper`-Welten.

---

## Fester Ablauf für den Handtest mit 1 Server und 2 gestarteten Spielen

**Voraussetzung:** 1 Dedicated Server + 2 Spielinstanzen (Client A und Client B), beide verbinden sich auf denselben Server (Client B optional zusätzlich mit Controller testen).

1. **Alleinstart & Gesprächsprotokoll (Punkt 1):**
   - Spiel allein starten (Offline/Solo), bis H2-Gespräch spielen (oder `outpost.QuestJump h2_lower_level`), Gesprächsprotokoll mit `H` öffnen, mit `Escape` (und am Controller mit `B`) schließen → Protokoll bleibt dauerhaft zu und öffnet sich nicht erneut. Dasselbe auf dem Server wiederholen.
2. **Kein Auto-Team & Einladen-Ablauf (Punkte 4 & 5):**
   - Client A und B verbinden sich auf den Server → beide sind allein (keine Gruppenanzeige).
   - Client A sieht Client B in < 8 m an: **erst nach > 0,5 s** erscheint der eigene Hinweis `[P] <Name> in Gruppe einladen` (am Controller `[LB + Up]`). `E` löst **keine** Einladung aus.
   - Hinter einer Wand oder > 8 m erscheint der Hinweis nicht; auch wenn Client A ein Menü/Inventar/Gespräch offen hat, reagieren `P`/`J`/`K` (und Controller-Chords) nicht.
   - Client A lädt B ein (`P`). Client B lehnt ab (`K` / `LB + Left`). Client A versucht sofort erneut einzuladen → 60 s Sperre greift (keine neue Einladung).
   - Client B schaltet im Menü unter *Interface* **„Einladungen ablehnen“** ein → nach Ablauf der 60 s wird A's Einladung trotzdem abgelehnt. Client B schaltet die Option wieder aus.
   - Client A lädt B erneut ein, B nimmt an (`J` / `LB + Right`) → oben links erscheint auf beiden Clients im „Linie“-Stil die Gruppenanzeige mit Namen (im Stream-Modus „Spare 1“) und Live-Lebensbalken.
3. **Gemeinsamer Fortschritt, Tod, Trennen & Verlassen (KO1-1 & Punkt 8):**
   - In H2 kämpfen A und B nebeneinander (< 60 m): Abschüsse und Ziele zählen für beide; geht B > 70 m weg, zählen A's Abschüsse nicht für B.
   - B nimmt Schaden / geht zu Boden → Lebensbalken und „AM BODEN“ aktualisieren sich sofort bei A; stehen beide ruhig bei vollem Leben, bleibt die Netzlast ruhig.
   - B trennt die Verbindung und verbindet neu → B ist automatisch wieder in der Gruppe. B verlässt die Gruppe über `Escape → Gruppe verlassen` → Gruppe löst sich bei 1 Restspieler auf.
4. **H2b-Hinweise, Große Welle & Nachtschutz (KO1-6, Punkte 6 & 7):**
   - Client A (in H7) startet die Große Welle (Nacht + `Vorposten`). Client B ist noch in H1 und steht im Hof neben A:
     - Hof bleibt `Vorposten`, Licht bleibt `night` (kein Rücksprung auf `Ruine`/`day` durch B).
     - Geht A in der Welle zu Boden, scheitert die Welle trotz lebendem H1-Spieler B (B zählt nicht als Teilnehmer).
   - In H2b prüft der Remote-Client die `[E]`-Hinweise: eingesammelte Geschützteile zeigen kein `[E]` mehr, offene Nebenziele schon.
5. **Server-Neustart & Aufzug-Abbruch (KO1-2, KO1-3, Punkte 2 & 10):**
   - Client A steht bei H9 (`Fertig`), Client B bei H1 (`Ruine`). Beide speichern / trennen sauber.
   - Server stoppen und neu starten. Zuerst verbindet **nur Client B (H1)** → Welt startet sauber in `Ruine` (nicht von A's H9 vergiftet), B steht an seinem gespeicherten H1-Ort mit H1-Fortschritt.
   - Danach verbindet Client A (H9) → A hat seinen H9-Fortschritt, Aufzug-Test: A fährt im Aufzug, bricht mitten im Schacht ab, verbindet neu → A spawnt sicher oben (`raum5_porter`), fällt nicht in den Schacht.
   - Kontrollstichprobe Server-Logs: Kein einziger `PlayerKey`/Hash steht im Log (nur `slot#NNNN`).
6. **Ende H9, Nachzügler & Untertitel H9-12..H9-14 (KO1-4, KO1-5, Punkte 3 & 11):**
   - Gruppe aus A und B: A auf dem Dach spricht Garrity an, B steht noch unten → nur A startet das Finale, B bekommt den Funkhinweis und kommt danach hoch.
   - A läuft durch H9-11 (genau **eine** 2,6-s-Pause, 3 Horizontlichter leuchten auf) und H9-12..H9-14 → Untertitel H9-12, H9-13, H9-14 bleiben auch in der Nachlaufpause bzw. bei Auto=Aus stehen, bis weitergeschaltet wird; danach erscheint der Titel.
   - B startet erst danach sein eigenes H9-07 auf dem Dach → B sieht noch **keine** vorzeitig brennenden Horizontlichter, erst nach seinem eigenen H9-11 gehen die 3 Lichter für B der Reihe nach an.
