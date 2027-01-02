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

---

## Offene Punkte (in Arbeit)
- Punkt 2: Zweite Brutmutter während des Sturzes
- Punkt 3: Gespeicherte Position beim ersten Start allein
- Punkt 4: Bewegte Schalter vor Wiederherstellen zurücksetzen
- Punkt 5: Ende ohne bestätigtes H9-14 erst nach zwei gescheiterten Dialog-Wiederaufnahmen
- Punkt 6: `jam/quests` `68cb4ff` übernehmen
- Punkt 7: `CollisionShape.h`-Includes in `OutpostQuest.cpp` und `Tests/OutpostNavigationTests.cpp`

## Offene Annahmen / Erst im echten Bau prüfbar
- Alle Änderungen wurden ohne Compiler gegen die vorhandenen Header und UE-5.9-Signaturen geprüft; vollständige Kompilierung, Linken und Ausführung aller Automation-Tests stehen bis zum freien Bau-PC aus.
