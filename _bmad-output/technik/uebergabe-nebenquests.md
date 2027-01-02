# Übergabe Auftrag NQ1: Die ersten fünf Nebenquests (`jam/nebenquests`)

**Status:** Geschrieben, statisch geprüft, noch nicht auf dem Bau-PC kompiliert (kein UE-5.9-Zugriff auf diesem Rechner).  
**Branch:** `jam/nebenquests` (Basis: `origin/jam/spiel` `0b494ba`, tagesaktuell eingearbeitet).  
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
| Elite-Traits & Anti-Exploit-Schutz | `OutpostEnemy.h/.cpp`, `OutpostQuest.h/.cpp` | Datengetriebene Elite-Merkmale (`eliteBackShield`, `eliteHighPitchTelegraph`, `eliteReviveSeconds`/`Cooldown`, `eliteMaxFleeCount`) + `bSuppressLootAndSoul` bei wiederholten Durchläufen (`RepeatSuppressed:` / `QuestDoneCount:` / `GrantedItemKeys`). |
| Angebote, Sichtungs-Start & Hauptquest-Vorrang | `OutpostQuest.h/.cpp` | `offer` (Giver/Funk/Aushang), `autoOfferOnSighting` (Sichtung bei **N39**), `ActiveQuest:`-Persistenz für nicht-autostartende Nebenquests, strikter Vorrang von Hauptquests in `PrimaryQuestId`, `ResolveSafeRespawnTransform` und `CompleteCurrentObjectiveForPlayer`, sowie Unterdrückung (`IsSideQuestContextSuppressedForPlayer`) während Großer Welle, im Nest (`Z < -150`) und im Bosskampf. |
| Questbuch-Trennung Haupt-/Nebenquests | `OutpostQuestUi.h/.cpp` | `OutpostQuestUiRules::PartitionEntriesByCategory` + Abschnittsüberschriften `SectionMain` / `SectionSide` im Questbuch (beide Reiter Aktiv/Abgeschlossen). |
| Spiel-Bot-Zusatz (abschaltbar) | `OutpostPlaytestBot.h/.cpp` | `bIncludeSideQuests` standardmäßig **AUS** (`-BotSideQuests` / `outpost.Bot.SideQuests 1` schaltet zu). `SideQuestPlaytimeSeconds` wird getrennt erfasst und von `NetPlaytimeSeconds` abgezogen, sodass die Hauptquest-Zeitmessung (15-Minuten-Regel) vergleichbar bleibt. |

---

## 2. Stand je Nebenquest

| Quest | Status | Umsetzung (Texte & Ablauf exakt nach `story/nebenquests.md`) |
| --- | --- | --- |
| **N2 · One Short** (`n2_one_short`) | **fertig (Code + Daten + Test)** | Ab nach H2; Angebot über Tullys Funk (`N2-01`). Schritt 1: Ennis finden (`N2-02`). Schritt 2 (`branch_choice`): am Feldfunk melden (`report_ennis` → Garrity `N2-03`, `Side.N2.Reported`, `n2_ennis_reported`) **oder** weggehen (`walk_away` → Tully `N2-04`, `Side.N2.Spared`, `n2_ennis_spared`). Gleiche Belohnung in beiden Fällen, keine Wertung; Liegenlassen hält den Spieler nie fest und löst keine Folge aus. |
| **N4 · Tags** (`n4_tags`) | **fertig (Code + Daten + Test)** | Ab nach H2; Angebot bei Tender Ovid (`N4-01`) mit optionaler Auswahl „Nachfragen“ (`N4-02`, erscheint nur auf Klick). 8 Gewehre & Marken in der Ruine (`n4_rifle_0`..`7`, `collect_and_install`) sammeln, bei Ovid abgeben (`N4-03`, `n4_tags_wall_display`), einmalig Seelenkraft auf die aktive Waffe (`grant_weapon_soul`). |
| **N16 · Hold That Pose** (`n16_hold_that_pose`) | **fertig (Code + Daten + Test)** | Ab nach H2; Angebot bei Bildoffizier Lyle (`N16-01`). 10 Gegner **im Blickfeld von Lyles Kamera** (`viewCone`, Kills außerhalb zählen nicht) besiegen, danach Rückmeldung bei Lyle (`N16-02`), setzt `Side.N16.PosterHung` und `n16_poster_hung`. |
| **N17 · Top of the Board** (`n17_top_of_the_board`) | **fertig (Code + Daten + Test)** | Ab nach H2; Angebot bei Dunmore (`N17-01`). `shooting_range`: 30 Ziele, 60 Sekunden, **3 Schwierigkeiten** (`standard`, `veteran`, `expert`), beliebig oft wiederholbar (`N17-02`, `n17_leaderboard_updated`). Echte `range_target`-Ziele ohne Loot/Soul/Combat-Lock; Erstabschluss-Belohnung je Schwierigkeit genau einmal (kein Farm-Exploit). Bricht sauber bei Tod, Weggehen (> 25 m), Neuladen oder Start der Großen Welle ab. |
| **N39 · Known Offenders** (`n39_known_offenders`) | **fertig (Code + Daten + Test)** | Ab nach H2; Angebot am Aushang (`N39-01`) **oder** automatisch beim Sichten eines der vier (`autoOfferOnSighting`, auch beim Ausschalten aus der Ferne). Alle 4 Eliten parallel mit eigenen Merkmalen: **Old Tin** (Rückenschild), **The Choirboy** (hoher Telegraph-Ton), **Mother's Help** (schnelles Wiederbeleben `1,0 s`), **Nine Lives** (flieht 3× vor dem Tod). Abgabe am Aushang (`N39-02`, `n39_board_crossed_out`), beliebig oft wiederholbar ohne Ausnutzbarkeit (Erstabschluss-Vorrat einmalig; wiederholte Elite-Spawns unterdrücken Loot & Seelenkraft). |

---

## 3. Offene Vorschläge & eingesetzte Platzhalterwerte

Da `story/nebenquests.md` einzelne Zahlenwerte und konkrete Weltkoordinaten offen lässt, laufen folgende klar markierte Platzhalter mit diesem Vorschlag zur Freigabe:

| Quest | Offener Punkt | Eingesetzter Platzhalter / Vorschlag |
| --- | --- | --- |
| **N2** | Konkrete Belohnung („in beiden Fällen gleich“, kein Item genannt) | Vorschlag: `1× munition` + `1× verband` (identisch für beide Ausgänge). |
| **N2** | Ort des leeren Wassertanks, des Feldfunks (20 Schritte entfernt) und des Ausgangs | Vorschlag: Wassertank `[1950, 3200, 0]`, Feldfunk `[2850, 2900, 0]`, Weg hinaus `[750, 2100, 0]` (Südhof). |
| **N4** | Exakte Höhe der „Seelenkraft für eine Waffe“ | Vorschlag: `+100` Seelenkraft (entspricht exakt Stufe 0→1 Gray→Common laut `items.json`). |
| **N4** | Exakte 8 Fundorte der gefallenen Gewehre/Marken | Vorschlag: 8 begehbare Ruinenpunkte in Raum 1–4 + Galerie (`[-3800,-4900,0]` bis `[1600,-800,600]`). |
| **N16** | Standort von Lyle + Kamera-Blickrichtung; optionale Item-Belohnung | Vorschlag: Lyle bei `[-3600, -5600, 0]`, Kamera blickt nach Raum 1 (`yaw 90°`, `±55°`, `24 m`); aktuell keine erfundene Item-Belohnung (nur Plakat-Folge `n16_poster_hung`; optional z. B. `1× haken-rekrut` oder `1× verband` vorschlagen). |
| **N17** | Dunmores Zielpunktzahlen für die 3 Schwierigkeiten, Erstabschluss-Belohnung & Schießstand-Ort | Vorschlag: Zielscores `15 / 22 / 27` von 30 in 60 s (`targetScale 0,90 / 0,78 / 0,66`), je `1× munition` nur beim Erstabschluss je Stufe; Schießstand-Standort Osthof `[4200, 2000, 0]` mit 6 Zielbahnen `[5100..5600, 1500..2500, 0]`. |
| **N39** | Konkrete Erstabschluss-Belohnung & 4 feste Elite-Standorte im Stufe-1-Gebiet + Aushang-Ort | Vorschlag: Aushang `[240, -320, 0]` nahe Hofkarte; Erstabschluss `1× munition` + `1× verband` (einmalig); Standorte: Old Tin Nordzufahrt `[-3800, -10400, 120]`, Choirboy Ostflanke `[5200, -2800, 0]`, Mother's Help Südmauer `[-1600, 5200, 0]`, Nine Lives Ruine `[-1800, -4000, 0]`. |

---

## 4. Fehlende 3D-Modelle, Props, Portraits & Orte (für Welt / Modelle / Menüs)

Alle fehlenden Modelle nutzen saubere Platzhalter oder K1-`core_world_event`-Hooks und blockieren keine Quest:

- **Figuren-Modelle & NPC-Einträge (`npcs.json` / 3D):** **Ennis** (N2, hockend am Wassertank + optionaler Auftritt an der Südmauer in der Großen Welle bei `n2_ennis_spared`), **Bildoffizier Lyle** mit gesiegelter Kamera (N16), **Dunmore** am Schießstand (N17).
- **Questbuch-Portraits (`quest_ui.json`):** `ovid`, `lyle`, `notice_board` (derzeit existieren nur `garrity`, `tully`, `dunmore`).
- **Welt-Props & Core-Events (`OutpostScene` / Welt-Kit):**
  - **N2:** leerer Wassertank, Feldfunk-Gerät, Event `n2_ennis_reported` (Ennis weg + Gewehr mit Kerze am Schrein), Event `n2_ennis_spared` (Ennis an der Südmauer während H7).
  - **N4:** 8 aufnehmbare Gewehre/Marken (`n4_rifle_0`..`7`), Event `n4_tags_wall_display` (8 Gewehre mit Kerzen an der Wand + Blechkiste `SCRAP, TIN`).
  - **N16:** Lyles Stativ-Kamera, Event `n16_poster_hung` (Plakat „Why wait for Heaven? Enlist today.“ mit Spielerwaffe & hellem Gesichtsfleck).
  - **N17:** Schießstand-Kulisse + Zielscheiben-Mesh (`range_target` nutzt aktuell Quader-/Zielscheiben-Platzhalter) + Event `n17_leaderboard_updated` (Bestenliste mit durchgestrichenen Namen über Dunmore).
  - **N39:** Aushang-Tafel (`Interact.Side.N39.NoticeBoard`, Event `n39_board_crossed_out`), Kirchenschild-Mesh auf dem Rücken von **Old Tin** (aktuell goldfarbene Platzhalter-Rückenplatte) und eigener hoher Klang-Cue für **The Choirboy** (nutzt aktuell `ui_quest_update` als Platzhalter-Cue).

---

## 5. Tests & statische Prüfungen

- **Neue Testdatei:** `game/Source/Outpost/Tests/OutpostSideQuestTests.cpp` (**6 neue Tests**, Gesamtstand im Repo: **174 eindeutige Automation-Tests**):
  1. `Outpost.SideQuest.N2OneShortBothOutcomesLeaveAndReload` (Verfügbarkeit erst nach H2, Liegenlassen ohne Folge, Tod & Neuladen je Stufe, beide Ausgänge inkl. gleicher Belohnung).
  2. `Outpost.SideQuest.N4TagsAskCollectSoulDeathAndReload` (Nachfragen nur auf Klick, 8/8 Teile mit Tod & Neuladen, `+100` Seelenkraft genau einmal ohne Duplikat nach Neuladen).
  3. `Outpost.SideQuest.N16HoldThatPoseCameraConeDeathAndReload` (Kills außerhalb Kamerakegel = 0, 10/10 im Kegel mit Tod & Neuladen, Abgabe bei Lyle & Plakat-Event).
  4. `Outpost.SideQuest.N17TopOfTheBoardRepeatDifficultiesNoExploitAndReload` (30-Ziele-Schießstand, 0 Loot/Soul/Combat-Lock, Tod & Neuladen, alle 3 Schwierigkeiten, Wiederholung ohne Belohnungs-Exploit, Bestpunktzahlen nach Neuladen).
  5. `Outpost.SideQuest.N39KnownOffendersSightingTraitsRepeatNoExploitAndReload` (Sichtungs-Auslöser, alle 4 Elite-Verhalten inkl. Rückenschild, hohem Telegraph-Ton, 1,0-s-Belebung und 3× Flucht, Tod & Neuladen, Wiederholung ohne Loot-/Soul-/Item-Exploit).
  6. `Outpost.SideQuest.IsolationCoopLateJoinQuestbookAndPlaytestBot` (Hauptquest-Vorrang, Sperre in Welle/Nest/Bosskampf, Party & Spätbeitritt, Questbuch-Trennung Haupt/Neben, Playtest-Bot-Zusatz `-BotSideQuests` mit getrennter Zeitmessung).
- **Angepasste Bestands-Prüfungen (`OutpostQuestTests.cpp`):** `Outpost.Quest.DataValidation` prüft die 141 `core`-Dialogzeilen explizit getrennt von den neuen `side`-Zeilen; `CoreEndToEnd` und `SaveAndFreshReloadEveryStep` prüfen `QuestData->CountMainQuests()` statt `Quests().Num()`, damit Nebenquests die Hauptkampagne nie aufhalten.
- **Statische Prüfskripte (Abschnitt 3.4):** Klammerbilanz (`0` Fehler in 119 Dateien, `0` Konfliktmarker), Enum-/JSON-/Cross-Reference-Check (`0` Fehler, alle 43 neuen Tags in `DefaultGameplayTags.ini`), `check_graybox_data.py` (`OK`), `gitleaks` (`0` Funde).

---

## 6. Was erst der echte Bau & Testlauf zeigen kann

1. **MSVC/UBT/UHT-Kompilierung & Linking** der neuen Typen/Methoden (`OutpostDialog.*`, `OutpostEnemy.*`, `OutpostQuest.*`, `OutpostQuestUi.*`, `OutpostPlaytestBot.*`, `OutpostSideQuestTests.cpp`) inkl. Non-Unity/IWYU-Header-Prüfung.
2. **Headless-Lauf aller 174 Automation-Tests** (`-nullrhi`): insbesondere `Outpost.Data.WeaponsAndEnemiesJson` (strikter JSON-Parser gegen `range_target`), `Outpost.Quest.DataValidation`, `Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough` (durchläuft jetzt alle 13 Quests inkl. der 5 Nebenquests) und alle 6 neuen `Outpost.SideQuest.*`-Tests.
3. **Echte Weltkollision & NavMesh** an den vorgeschlagenen Platzhalter-Koordinaten (Wassertank/Feldfunk N2, 8 Ruinen-Fundorte N4, Lyles Kamerakegel in Raum 1 N16, Osthof-Schießbahn N17 mit freier Schusslinie auf `range_target`, sowie Sichtlinie der 4 N39-Eliten für `autoOfferOnSighting`).
4. **Echter Schuss-Test am Schießstand (N17)** mit `OutpostCharacter::Shoot()` / `ServerShoot()` auf `range_target` (Trefferzonen-Größe der Zielscheibe auf 10–15 m Entfernung und visuelle Lesbarkeit).
5. **Echter Spiel-Bot-Durchlauf** einmal ohne `-BotSideQuests` (Vergleichswert H1–H9) und einmal mit `-BotSideQuests` zur Prüfung von Laufzeit und NavMesh-Führung.
