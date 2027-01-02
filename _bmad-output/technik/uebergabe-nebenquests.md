# Übergabe Auftrag NQ1: Die ersten fünf Nebenquests (`jam/nebenquests`)

**Status:** Geschrieben, nach Gegenprüfung von `451d20f` vollständig nachgebessert, statisch geprüft, bereit für erneute Prüfung und Probebau (kein UE-5.9-Zugriff auf diesem Rechner).  
**Branch:** `jam/nebenquests` (Basis: `origin/jam/spiel` `b413108` eingearbeitet inkl. aller sechs Absturzkorrekturen aus dem ersten echten Testlauf).  
**Tabu-Dateien (unverändert):** `OutpostCharacter.*`, `OutpostCharacterAnim.*`, `OutpostTraffic.*` wurden nicht angefasst.

---

## 1. Wiederverwendbare Erweiterungen am Questsystem

| Erweiterung | Dateien | Nutzen für NQ1 und die übrigen 45 Nebenquests |
| --- | --- | --- |
| Zieltyp `branch_choice` (`EOutpostObjectiveType::BranchChoice`) | `OutpostQuest.h/.cpp` | Entscheidungen rein durch Handeln (`interact` oder `reach_location`), nie wertend, nie festhaltend; zeigt alle Zweige als Kartenziele und speichert `BranchChoice:<Quest>:<Obj>:<Branch>`. Direkt wiederverwendbar für **N2, N23, N26, N31, N33, N34**. |
| Zieltyp `shooting_range` (`EOutpostObjectiveType::ShootingRange`) + `range_target` | `OutpostQuest.h/.cpp`, `OutpostEnemy.h/.cpp`, `enemies.json` | Zeit- & Zielprüfung mit frei konfigurierbaren Schwierigkeitsstufen, Bestpunktzahl-Speicherung (`RangeBest:`), Erstabschluss-Schutz je Stufe und echten Schüssen über die unveränderte `OutpostCharacter`-Trefferprüfung (0 Soul, 0 Loot, kein Combat-Lock). Wiederverwendbar für Schießstand/Zeitprüfungen (**N17** u. a.). |
| Blickfeld-Filter `viewCone` auf `defeat_enemies` | `OutpostQuest.h/.cpp` | Prüft 2D-Kegel + Reichweite (`OutpostQuestRules::IsPointInsideViewCone`) auch bei getaggten Gegnern. Nutzbar für **N16** und künftige Sicht-/Sektor-Quests (z. B. **N32**). |
| Effekt `grant_weapon_soul` (`EOutpostEffectType::GrantWeaponSoul`) | `OutpostQuest.h/.cpp` | Vergibt server-autoritativ Seelenkraft über `UOutpostInventoryComponent::AddSoul` auf die aktive Waffe, einmalig geschützt via `GrantedItemKeys` + Nachholen über `PendingItemGrants`. |
| Dialog-Auswahl `followUpTrigger` („Nachfragen“) | `OutpostDialog.h/.cpp` | Eine Auswahl vom Typ `ask` spielt eine Nachfragen-Zeile **nur**, wenn der Spieler sie anklickt (**N4**, später **N1, N3, N18**). |
| Elite-Traits & Anti-Exploit-Schutz | `OutpostEnemy.h/.cpp`, `OutpostQuest.h/.cpp`, `make_sounds.py`, `sounds.json` | Datengetriebene Elite-Merkmale (`eliteBackShield`, `eliteHighPitchTelegraph` mit eigenem Klang `enemy_choirboy_telegraph`, `eliteReviveSeconds`/`Cooldown`, `eliteMaxFleeCount`) + `bSuppressLootAndSoul` bei wiederholten Durchläufen (`RepeatSuppressed:` / `QuestDoneCount:` / `GrantedItemKeys`). |
| **`requiredAssets`-Shipping-Schutz (nie Platzhalter)** | `OutpostQuest.h/.cpp`, `quests.json` | Jede Nebenquest listet in `requiredAssets` alle Modelle und Figuren, ohne die sie nicht funktioniert (`ValidateQuestFile` erzwingt nicht-leere Pfade unter `/Game/` oder `Content/`). Fehlt ein Asset in **Shipping** (`UE_BUILD_SHIPPING`), wird die Quest komplett unterdrückt: kein Angebot, kein Questbuch-Eintrag, kein Hinweis, kein Spawn körperloser Figuren/Eliten. Außerhalb von Shipping bleibt sie mit einer klaren `Warning` spielbar. |
| Angebote, Sichtungs-Start & Hauptquest-Vorrang | `OutpostQuest.h/.cpp` | `offer` (Giver/Funk/Aushang), `autoOfferOnSighting` (Sichtung bei **N39**), `ActiveQuest:`-Persistenz für nicht-autostartende Nebenquests, strikter Vorrang von Hauptquests in `PrimaryQuestId`, `ResolveSafeRespawnTransform` und `CompleteCurrentObjectiveForPlayer`, sowie Unterdrückung (`IsSideQuestContextSuppressedForPlayer`) während Großer Welle, im Nest (`Z < -150`) und im Bosskampf. |
| Questbuch-Trennung Haupt-/Nebenquests | `OutpostQuestUi.h/.cpp` | `OutpostQuestUiRules::PartitionEntriesByCategory` + Abschnittsüberschriften `SectionMain` / `SectionSide` im Questbuch (beide Reiter Aktiv/Abgeschlossen). |
| Spiel-Bot-Zusatz (abschaltbar) | `OutpostPlaytestBot.h/.cpp` | `bIncludeSideQuests` standardmäßig **AUS** (`-BotSideQuests` / `outpost.Bot.SideQuests 1` schaltet zu). `SideQuestPlaytimeSeconds` wird getrennt erfasst und von `NetPlaytimeSeconds` abgezogen, sodass die Hauptquest-Zeitmessung (15-Minuten-Regel) vergleichbar bleibt. |

---

## 2. Stand je Nebenquest

| Quest | Status | Umsetzung (Texte & Ablauf exakt nach `story/nebenquests.md`) |
| --- | --- | --- |
| **N2 · One Short** (`n2_one_short`) | **fertig (Code + Daten + Asset-Gate + Test)** | Ab nach H2; Angebot über Tullys Funk (`N2-01`). Schritt 1: Ennis finden (`N2-02`). Schritt 2 (`branch_choice`): am Feldfunk melden (`report_ennis` → Garrity `N2-03`, `Side.N2.Reported`, `n2_ennis_reported`) **oder** weggehen (`walk_away` → Tully `N2-04`, `Side.N2.Spared`, `n2_ennis_spared`). Gleiche Belohnung in beiden Fällen (`1× munition` + `1× verband`), keine Wertung; Liegenlassen hält den Spieler nie fest und löst keine Folge aus. |
| **N4 · Tags** (`n4_tags`) | **fertig (Code + Daten + Asset-Gate + Test)** | Ab nach H2; Angebot bei Tender Ovid (`N4-01`) mit optionaler Auswahl „Nachfragen“ (`N4-02`, erscheint nur auf Klick). 8 Gewehre & Marken in der Ruine (`n4_rifle_0`..`7`, `collect_and_install`) sammeln, bei Ovid abgeben (`N4-03`, `n4_tags_wall_display`), einmalig `+100` Seelenkraft auf die aktive Waffe (`grant_weapon_soul`). |
| **N16 · Hold That Pose** (`n16_hold_that_pose`) | **fertig (Code + Daten + Asset-Gate + Test)** | Ab nach H2; Angebot bei Bildoffizier Lyle (`N16-01`). 10 Gegner **im Blickfeld von Lyles Kamera** (`viewCone`, Kills außerhalb zählen nicht) besiegen, danach Rückmeldung bei Lyle (`N16-02`), setzt `Side.N16.PosterHung` und `n16_poster_hung`. Kein Gegenstand; das Plakat ist die Belohnung. |
| **N17 · Top of the Board** (`n17_top_of_the_board`) | **fertig (Code + Daten + Asset-Gate + Test)** | Ab nach H2; Angebot bei Dunmore (`N17-01`). `shooting_range`: 30 Ziele, 60 Sekunden, **3 Schwierigkeiten** (`standard 15`, `veteran 22`, `expert 27`), beliebig oft wiederholbar (`N17-02`, `n17_leaderboard_updated`). Echte `range_target`-Ziele ohne Loot/Soul/Combat-Lock; Erstabschluss-Belohnung je Schwierigkeit genau einmal (`1× munition`, kein Farm-Exploit). Bricht sauber bei Tod, Weggehen (> 25 m), Neuladen oder Start der Großen Welle ab. |
| **N39 · Known Offenders** (`n39_known_offenders`) | **fertig (Code + Daten + Audio + Asset-Gate + Test)** | Ab nach H2; Angebot am Aushang (`N39-01`) **oder** automatisch beim Sichten eines der vier (`autoOfferOnSighting`). Alle 4 Eliten parallel mit eigenen Merkmalen: **Old Tin** (Rückenschild), **The Choirboy** (eigener hoher Ton `enemy_choirboy_telegraph_01..03.wav`), **Mother's Help** (schnelles Wiederbeleben `1,0 s`), **Nine Lives** (flieht 3× vor dem Tod). Abgabe am Aushang (`N39-02`, `n39_board_crossed_out`), beliebig oft wiederholbar ohne Ausnutzbarkeit (Erstabschluss `1× munition` + `1× verband` einmalig; wiederholte Elite-Spawns unterdrücken Loot & Seelenkraft). |

---

## 3. Entschiedene Werte & offene Weltkoordinaten

### Durch Main entschieden (aktiv im Code & in `quests.json`)

- **N2:** Belohnung `1× munition` + `1× verband` (identisch für beide Ausgänge).
- **N4:** Belohnung `+100` Seelenkraft auf die aktive Waffe.
- **N16:** Kein Gegenstand — das Plakat (`n16_poster_hung`) ist die Belohnung.
- **N17:** Erstabschluss-Belohnung `1× munition` je Schwierigkeit; Zielpunktzahlen **`15 / 22 / 27`** von 30 gelten bis zum Spieltest.
- **N39:** Erstabschluss-Belohnung `1× munition` + `1× verband`; **The Choirboy** nutzt eigenen hohen Ton `enemy_choirboy_telegraph` (`game/Content/Sounds/T1/enemy_choirboy_telegraph_01..03.wav`, erzeugt über `game/tools/make_sounds.py`, im Protokoll `_bmad-output/technik/ki-und-assets.md` eingetragen).

### Noch im Spieltest / Weltbau abzustimmende Koordinaten

- **N2:** Wassertank `[1950, 3200, 0]`, Feldfunk `[2850, 2900, 0]`, Weg hinaus `[750, 2100, 0]` (Südhof).
- **N4:** Angebot & Abgabe deutlich neben den Schrein auf `[2150, 950, 200]` (`radiusCm 360`, 875 cm Abstand zu Patience & Schrein-Lautsprecher bei `[1400, 1400, 200]`); 8 begehbare Ruinenpunkte in Raum 1–4 + Galerie (`[-3800,-4900,0]` bis `[1600,-800,600]`).
- **N16:** Lyle bei `[-3600, -5600, 0]`, Kamera blickt nach Raum 1 (`yaw 90°`, `±55°`, `24 m`).
- **N17:** Schießstand Osthof `[4200, 2000, 0]` mit 6 Zielbahnen `[5100..5600, 1500..2500, 0]`.
- **N39:** Aushang `[240, -320, 0]` nahe Hofkarte; feste Elite-Standorte: Old Tin Nordzufahrt `[-3800, -10400, 120]`, Choirboy Ostflanke `[5200, -2800, 0]`, Mother's Help Südmauer `[-1600, 5200, 0]`, Nine Lives Ruine `[-1800, -4000, 0]`.

---

## 4. Fehlende Modelle sortiert nach Spielbarkeit in Shipping (wenigste neue Modelle zuerst)

Bestand auf `origin/jam/welt`, `origin/jam/modelle`, `origin/jam/gegner-3d` und in `game/tools/import_manifest.json` wurde geprüft und überall dort mitbenutzt, wo er passt. Im fertigen Spiel (Shipping) bleibt jede Quest mit fehlendem `requiredAssets`-Eintrag vollständig ausgeblendet — nie ein Platzhalter, nie eine Figur ohne Körper.

| Rang | Quest | Neue Modelle nötig | Mitbenutzter Bestand (`jam/welt`, `jam/modelle`, `jam/gegner-3d`) | Noch fehlende neue Modelle (`requiredAssets`-Blocker) | Optionale Verfeinerungen / UI-Porträts |
| ---: | --- | ---: | --- | --- | --- |
| **1** | **N39 · Known Offenders** | **0** *(sofort Shipping-fähig)* | `SM_Outlook_Gesuch` (Steckbrief-Aushang, auch `SM_Descent_Gesuche`), `SK_Runner02` (Old Tin), `SK_Spitter02` (The Choirboy + eigener hoher Ton `enemy_choirboy_telegraph`), `SK_Shepherd02` (Mother's Help), `SK_Shooter02` (Nine Lives) | **keine** — alle 5 `requiredAssets` sind bereits im `import_manifest.json` | Optional: Kirchenschild-Aufsatz für Old Tin (z. B. `SM_Cult_Panzerplatte` mitbenutzen); Questbuch-Porträt `notice_board` |
| **2** | **N17 · Top of the Board** | **1** | `SK_Spare` (Dunmore-Körper + Porträt `k-dunmore.jpg` vorhanden), `SM_Outlook_Gesuch` (Bestenliste), `SM_Bastion_Deckung`, `SM_Service_Munition`, `SK_Rifle`/`SK_Pistol` | **1 Prop:** `/Game/World/SideQuests/SM_Side_RangeTarget` (Schießstand-Klappscheibe, sonst wäre `range_target` ein Platzhalter-Klotz) | Dunmore als stehenden NPC in `npcs.json` ergänzen (nutzt `SK_Spare`); optional eigene Kreidetafel `SM_Side_RangeBoard` |
| **3** | **N4 · Tags** | **1** | `SK_Spare` (Ovid bereits in `npcs.json`; Export `SK_Ovid.fbx` liegt bereits auf `jam/modelle`), `SK_Rifle` (8 gefallene Gewehre), `SM_Cult_Schrein` (Schrein/Gedenkstelle), `SM_Descent_Stiefel` (Fundort-Dekor), `marken.png` (Inventar-Icon) | **1 Prop:** `/Game/World/SideQuests/SM_Side_DogTags` (lose Erkennungsmarken an den 7 Fundstellen & an der Gedenkwand neben dem Schrein) | `SK_Ovid` ins `import_manifest.json` aufnehmen; Questbuch-Porträt `ovid`; Blechkiste `SCRAP, TIN` (notfalls `SM_Cult_Kiste`) |
| **4** | **N2 · One Short** | **1** | `SK_Spare` (Tully & Garrity bereits in `npcs.json` + Porträts `k-tully.jpg`, `k-garrity.jpg`), `SM_Service_Handfunk` (Feldfunkgerät!), `SM_Quartier_Bettrolle` (Ennis' Versteck), `SM_Quartier_Vorrat`, `SM_Quartier_Funk`, `SK_Rifle` | **1 Figur:** `/Game/Characters/SideQuests/SK_Npc_Ennis` (Ennis im Versteck — ggf. schnell aus `SK_Spare`-Unteranzug + `SK_Face_M` aus `jam/modelle/art-source/export/face01` zusammenbaubar) | Leerer Wassertank (falls als eigene Landmarke gewünscht, sonst Nische/Deckung an der Südmauer); K1-Events `n2_ennis_reported` / `n2_ennis_spared` in `OutpostScene` |
| **5** | **N16 · Hold That Pose** | **3** | `SM_Bastion_Mauer` (Hofwand fürs Plakat), `SK_Runner02`/`SK_Spitter02`, `SK_Spare` (Spieler), Concept Art `plakat-a.webp` / `plakat-b.webp` | **1 Figur + 2 Props:** `/Game/Characters/SideQuests/SK_Npc_Lyle` (Bildoffizier Lyle), `/Game/World/SideQuests/SM_Side_CameraTripod` (Kamera + Stativ), `/Game/World/SideQuests/SM_Side_RecruitPoster` (Propaganda-Plakat an der Hofwand — Belohnung!) | Questbuch-Porträt `lyle`; K1-Event `n16_poster_hung` in `OutpostScene` |

---

## 5. Nachbesserung nach der Gegenprüfung von `451d20f` (alle 11 Funde)

Alle 11 Funde aus dem Prüfbericht wurden am Code nachgeprüft, bestätigt und mit minimalen, örtlichen Änderungen behoben (ohne Umsortierung in `OutpostQuest.cpp` / `OutpostHud.cpp` wegen paralleler Arbeit in `jam/fix-hauptweg` und `jam/fix-koop`):

1. **Vorrang der Hauptquests & Sperre laufender Nebenquests (`OutpostQuest.cpp`, `quests.json`):** `NotifyPlayerInteractByKey` prüft in Durchgang 0 zuerst alle Hauptquests, nur ohne Treffer die Nebenquests (bei Welle/Nest/Boss komplett übersprungen) und bricht nach dem ersten Treffer sofort ab. `TickPlayersProximityAndTimers` pausiert auch bereits laufende Nebenquests während Welle, Nest und Bosskampf (N2 entscheidet sich nie von selbst). N4 Angebot & Abgabe wurden auf `[2150, 950, 200]` (`radiusCm 360`, ohne `markerName: "Schrein"`) neben den Schrein gelegt — Patience (H7) und Schrein-Lautsprecher (H2b) bleiben frei.
2. **Dauersuche begrenzt (`OutpostQuest.cpp`, `OutpostQuest.h`):** `TickSideQuestSightingOffers` läuft höchstens 2× pro Sekunde (`SightingCheckTimer = 0,5 s`), vorhandene Modelle werden einmalig in `CachedRequiredAssetExists` gemerkt, und die Sichtungsprüfung durchläuft `ManagedQuestEnemies` statt aller Gegner in der Welt.
3. **Hinweise „E“ im HUD (`OutpostHud.cpp`, `OutpostQuest.cpp`):** Minimaler Anschluss in `OutpostHudLayout::TryCheckObjectiveInteractRange` und `FindInteractPromptInRange` für Nebenquest-Angebote (`FindNearbySideQuestOfferPrompt`, in Shipping bei fehlendem Asset ausgeblendet), N2-Feldfunk (`BranchChoice` interact) und N17-Schießstand (`ShootingRange`), weiterhin mit striktem Hauptquest-Vorrang.
4. **N17 (`dialog.json`, `OutpostQuest.cpp`, `OutpostEnemy.*`, `OutpostData.h`, `enemies.json`):** Alle 3 Schwierigkeiten (`Standard 15`, `Veteran 22`, `Experte 27`) sind bei Dunmore jederzeit über Dialog-Auswahl (`N17-01` → `HandlePlayerDialogGesture`) oder explizite `.Diff0/.Diff1/.Diff2`-Tags frei wählbar, auch nach dem ersten Sieg. `NotifyPlayerDisconnected` bricht einen laufenden Durchgang sofort ohne Wertung ab. `PendingGrantKeys` / `PendingGrant:`-Wiederherstellung prüft jetzt auch `RangeDifficulties[].FirstClearRewards` (Speicher- & Datei-Reload). `range_target` lädt `/Game/World/SideQuests/SM_Side_RangeTarget` auf eigener `RangeTargetStaticMesh`, und `ShowHit` gibt `false` zurück (kein Abschuss-Zähler, kein Totenkopf/Monster-Todeston).
5. **N39 nach Erstabschluss (`OutpostQuest.cpp`):** `TickSideQuestSightingOffers` überspringt Spieler mit `QuestCompletionCounts > 0` oder `CompletedQuests.Contains(Def.Id)` — Wiederholungen starten nur noch am Aushang.
6. **N16 Nachspawns ohne Farm-Exploit (`quests.json`, `OutpostQuest.h/.cpp`):** Neues Feld `"suppressLootAndSoul": true` auf N16 `encounterSpawns` unterdrückt Seelenkraft und Beute für nachkommende Gegner.
7. **The Choirboy & Elite-Replikation (`OutpostEnemy.h/.cpp`):** `MulticastPlayTelegraphCue` spielt `enemy_choirboy_telegraph` bei allen Spielern. `State.EliteFlags` repliziert die vier Elite-Merkmale; `ShowHit` auf Clients berücksichtigt Old Tins Rückenschild (Funken, geringer Flinch, 25 % Schaden).
8. **Nine Lives NavMesh-Flucht (`OutpostEnemy.h/.cpp`):** `PickReachableFleeGoal` wählt einen festen erreichbaren NavMesh-Punkt weg vom Angreifer; `Think` nutzt `FollowNavPathTo` plus Fortschrittsprüfung und `RecoverFromStuck` (kein Drehen auf der Stelle, kein Feststecken).
9. **Abspann-Zählung (`OutpostQuest.h/.cpp`, `OutpostHud.h/.cpp`, `OutpostEndingUi.h/.cpp`):** `CompletedQuestCount` / `TotalQuestCount` zählen nur Hauptquests. `CompletedSideQuestCount` / `TotalSideQuestCount` stehen getrennt und zählen nur im fertigen Spiel vorhandene Nebenquests (bei `0` in Shipping komplett ausgeblendet).
10. **Schleifenabbruch & Laden (`OutpostQuest.cpp`):** Nach `CompleteBranchChoiceForParty` werden auch alle äußeren Schleifen (`ObjIdx`, `qIdx`, `Party`, `Pass`) sauber verlassen. `ImportPlayerQuestSave` überspringt in Shipping gesperrte Quests.
11. **Tests mit echtem Spielverhalten (`OutpostSideQuestTests.cpp`):** Neuer Test #8 (`Outpost.SideQuest.RealGameplayPriorityHudElitesRangeAndEnding`) prüft echten Linien-Schuss auf die Zielscheibe (`ShowHit == false`), HUD-„E“-Hinweise, echten Angriff von The Choirboy, echte Wiederbelebung durch Mother's Help, N4 + Patience gleichzeitig am Schrein + N2-Ruhe in der Welle, N17-Schwierigkeiten/Disconnect/PendingGrant-Reload, Nine-Lives-Fluchtziel, N39-Sichtungssperre nach Erstabschluss und getrennte Abspann-Zählung.

---

## 6. Tests & statische Prüfungen

- **Neue Testdatei:** `game/Source/Outpost/Tests/OutpostSideQuestTests.cpp` (**8 neue Tests**, Gesamtstand im Repo: **176 eindeutige Automation-Tests**):
  1. `Outpost.SideQuest.N2OneShortBothOutcomesLeaveAndReload` (Verfügbarkeit erst nach H2, Liegenlassen ohne Folge, Tod & Neuladen je Stufe, beide Ausgänge inkl. gleicher Belohnung).
  2. `Outpost.SideQuest.N4TagsAskCollectSoulDeathAndReload` (Nachfragen nur auf Klick, 8/8 Teile mit Tod & Neuladen, `+100` Seelenkraft genau einmal ohne Duplikat nach Neuladen).
  3. `Outpost.SideQuest.N16HoldThatPoseCameraConeDeathAndReload` (Kills außerhalb Kamerakegel = 0, 10/10 im Kegel mit Tod & Neuladen, Abgabe bei Lyle & Plakat-Event).
  4. `Outpost.SideQuest.N17TopOfTheBoardRepeatDifficultiesNoExploitAndReload` (30-Ziele-Schießstand, 0 Loot/Soul/Combat-Lock, Tod & Neuladen, alle 3 Schwierigkeiten, Wiederholung ohne Belohnungs-Exploit, Bestpunktzahlen nach Neuladen).
  5. `Outpost.SideQuest.N39KnownOffendersSightingTraitsRepeatNoExploitAndReload` (Sichtungs-Auslöser, alle 4 Elite-Verhalten inkl. Rückenschild, hohem Telegraph-Ton, 1,0-s-Belebung und 3× Flucht, Tod & Neuladen, Wiederholung ohne Loot-/Soul-/Item-Exploit).
  6. `Outpost.SideQuest.IsolationCoopLateJoinQuestbookAndPlaytestBot` (Hauptquest-Vorrang, Sperre in Welle/Nest/Bosskampf, Party & Spätbeitritt, Questbuch-Trennung Haupt/Neben, Playtest-Bot-Zusatz `-BotSideQuests` mit getrennter Zeitmessung).
  7. `Outpost.SideQuest.ShippingAssetGateHidesMissingAndDevWarns` (alle 5 Nebenquests deklarieren `requiredAssets`; im simulierten Shipping werden Quests mit fehlenden Modellen komplett unterdrückt — kein Angebot, kein Questbuch, kein Schießstand, kein Sichtungs-Spawn — während vorhandene Quests wie N39 normal laufen; außerhalb von Shipping bleibt alles spielbar und schreibt eine klare `Warning`).
  8. `Outpost.SideQuest.RealGameplayPriorityHudElitesRangeAndEnding` (Echtverhalten-Prüfung zu allen 11 Funden der Gegenprüfung).
- **Aktualisierte Bestands-Prüfungen:**
  - `OutpostQuestTests.cpp`: `Outpost.Quest.DataValidation` prüft die 141 `core`-Dialogzeilen getrennt von den `side`-Zeilen; `CoreEndToEnd` und `SaveAndFreshReloadEveryStep` prüfen `QuestData->CountMainQuests()`.
  - `OutpostAudioTests.cpp`: prüft jetzt alle **65** Cue-Einträge inkl. `enemy_choirboy_telegraph` (3 gültige PCM-WAV-Varianten + `danger`-Tonzeichen + Gesamtgröße `3,63 MiB <= 12 MiB`).
- **Statische Prüfskripte (Abschnitt 3.4):** Klammerbilanz (`0` Fehler, `0` Konfliktmarker), Enum-/JSON-/Cross-Reference-Check (`0` Fehler), UE-5.8-/Clang-Fallen-Check (keine `*_Implementation` im Header, kein `TObjectPtr::IsValid()`, kein `OutpostPlayerState.h`, keine ungenutzten `++It`), `check_graybox_data.py` (`OK`), `gitleaks` (`0` Funde).

---

## 7. Was erst der echte Bau & Testlauf zeigen kann

1. **MSVC/Clang-UBT/UHT-Kompilierung & Linking** der geänderten Dateien (`OutpostData.h`, `OutpostDialog.*`, `OutpostEnemy.*`, `OutpostEndingUi.*`, `OutpostHud.*`, `OutpostQuest.*`, `OutpostQuestUi.*`, `OutpostPlaytestBot.*`, `OutpostSideQuestTests.cpp`, `OutpostAudioTests.cpp`).
2. **Headless-Lauf aller 176 Automation-Tests** (`-nullrhi`): insbesondere `Outpost.Data.WeaponsAndEnemiesJson`, `Outpost.Audio.CatalogFilesAndBudget` (65 Cues inkl. Choirboy), `Outpost.Quest.DataValidation`, `Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough` und alle 8 `Outpost.SideQuest.*`-Tests.
3. **Echte Weltkollision & NavMesh** an den vorgeschlagenen Koordinaten (N2 Wassertank/Feldfunk, N4 8 Ruinen-Fundorte, N16 Lyles Kamerakegel, N17 Osthof-Schießbahn mit freier Schusslinie auf `range_target`, N39 Sichtlinie der 4 Eliten).
4. **Echter Schuss-Test am Schießstand (N17)** mit `OutpostCharacter::Shoot()` / `ServerShoot()` auf `range_target` (Zielgröße auf 10–15 m, Punktzahlen `15 / 22 / 27` abgleichen).
5. **Echter Spiel-Bot-Durchlauf** einmal ohne `-BotSideQuests` (Vergleichswert H1–H9) und einmal mit `-BotSideQuests`.
6. **Hörprobe** für `enemy_choirboy_telegraph_01..03.wav` im Gefecht (Deutlichkeit gegen Schüsse und Umgebungsklang).
