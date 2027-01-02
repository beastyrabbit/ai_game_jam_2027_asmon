# Übergabe Programmierung (`jam/spiel`)

Stand: **2. Januar 2027**, Branch `origin/jam/spiel`, Commit **`95bc667`** (sechster gemeinsamer Stand; `gitleaks`: 0 Funde; **157** eindeutige Automation-Tests).

Dieser Stand hat die statische Gegenprüfung (GPT Astra + eigene Audits) ohne sicheren Kompilierfehler bestanden, ist aber **seit `ca63b4d` / `8d7fb00` nicht mehr auf dem Bau-PC kompiliert oder im Editor/Shipping gelaufen**. Ein neuer Thread kann mit diesem Dokument ohne Rückgriff auf den Alt-Thread weiterarbeiten.

---

## 1. Aufbau von `game/Source/Outpost`

Insgesamt 118 C++-Dateien: 42 Laufzeit-Module (41 `.h`/`.cpp`-Paare, `Outpost.cpp`, `OutpostEnemyRules.h`) und 34 Testdateien unter `Tests/`.

### 1.1 Zusammenspiel & Autoritätsmodell (Kurzüberblick)

- **Server entscheidet über Gameplay-Zustand:** Schaden, Trefferprüfung, Feuerrate/Waffenwechsel-Sperre, Munition/Nachladen, Inventar-Transaktionen, Beute, Gegner-KI/Bosse, Quests/Dialog-Zustand, Sperren/Türen, Aufzug, Leitern, Rettung/Serum, Speichern/Anmeldung, Fahrpläne (Drohnen & Lkw).
- **Client entscheidet über Darstellung & Eingabe:** Kamera, Ziel-Zoom, Slate-HUD/Menüs/Karte/Dialog-UI/Inventar-UI/Schlussbildschirm, prozedurale Figuren-/Gegner-Animation, Raumklang, reale Welt-/Wald-/Himmel-/Lkw-Meshes und Partikel.
- **Gemeinsame Zeit statt pro-Frame-Replikation:** Bewegte Ereignisse (`OutpostEvents`), Aufzug (`OutpostLift`), Kulissenflug (`OutpostAmbientDrones`) und Kolonnen-Lkw (`OutpostTraffic`) replizieren nur Startzeit, Zustand oder Fahrplan; Positionen berechnen Server und Clients deterministisch aus `AGameStateBase::GetServerWorldTimeSeconds()`.
- **Keine Assets fest im C++ ohne Rückfall:** Alle importierten Meshes/Animationen werden optional geladen (`FPackageName::DoesPackageExist` / `TryLoadOptionalAsset`); fehlt ein Asset, bleibt der jeweilige Platzhalter bzw. die graue Kollisionswelt aktiv.
- **Dedicated Server zahlt keine Optik:** Auf `NM_DedicatedServer` werden keine Figuren-/Gegner-/Waffen-SkeletalMeshes getickt, keine Wald-Pflanzen (`kern.json`, `Baumgruppen`, `Kernflecken`, `verge`, `shrubs`, `Nebel`), keine Kulissen-Drohnen-Visuals und keine UI-Widgets erzeugt.

### 1.2 Laufzeit-Module (`game/Source/Outpost/*.h`, `*.cpp`)

| Datei(en) | Autorität | Aufgabe und Einbindung |
| --- | --- | --- |
| `Outpost.cpp` | Beide | Modul-Registrierung (`IMPLEMENT_PRIMARY_GAME_MODULE`) für das Spielmodul `Outpost`. |
| `OutpostAmbientDrones.h/.cpp` | Server (Plan) / Client (Optik) | Deterministischer Kulissenflug-Fahrplan per CRC32 über `AOutpostAmbientDroneRelay`; Clients laden Fernformen aus `Data/himmel.json` (`M_DCH_Sky`, `offset_cm` + `lights_cm`, `D15_Towline` `cargo_ore_pod`/`empty`, `D23_Loom`, Platzhalter-Rückfall, 0 Kollision/Schatten). |
| `OutpostArena.h/.cpp` | Server (Kollision) / Beide | Baut die Spielwelt (Schießraum oder `graybox.json`), spawnt `AOutpostScene`, `AOutpostEvents`, `AOutpostLift`, `AOutpostGate`, `AOutpostLadder` und registriert die Arena im `GameState`. |
| `OutpostAttack.h/.cpp` | Server (Validierung/Schaden) / Client (Optik/Quittung) | Datengetriebene Gegner- und Boss-Angriffe aus `attacks.json` mit Telegraphing, Client-Trefferquittung, Server-Plausibilitätsprüfung, Bodenflächen und räumlichem Schussklang (`UOutpostAudio::PlayWeaponShot`). |
| `OutpostAudio.h/.cpp` | Client (lokal) | Prozedurale und WAV-basierte Audiowiedergabe (`Data/sounds.json`, `Content/Sounds/T1/`), Stimmen-Obergrenzen, Raumklang für Schüsse (U9: eigene Waffe direkt 2D, andere Spieler/Begleiter/Gegner 3D mit Entfernung, Wanddämpfung, Innen/Außen/Höhle, Cap 8) und visuelle Klanghinweise. |
| `OutpostBoss.h/.cpp` | Server (Zustand/Schaden) / Client (Effekte) | Bosskämpfe „The Porter“ und „Brutmutter“ (`bosses.json`), 3D-Arenaprüfung (`IsPointInsideBossArena`), Rüstungszonen, Sturz-Ereignis (`h8_brood_release`), Munitionskisten mit replizierter Sperrzeit und sauberer Encounter-Reset. |
| `OutpostCharacter.h/.cpp` | Server (HP, Schuss, Munition, Wechsel, Tod) / Client (Kamera, Optik, Eingabe) | Spielfigur Spare: abgenommenes Schießgefühl `7f5a804`, Waffenwechsel-Sequenz/Sperre/Puffer, Z2-Visierkamera, datengetriebene Waffenmodelle (`SK_Rifle`, `SK_Pistol`, `SK_Patience` mit `M_Patience_Eighth`, `SK_Schleuse` mit `bolt` & `Muzzle_L`/`Muzzle_R`), modulare Rüstungs-Folgeteile und Rückstoß/Streuung. |
| `OutpostCharacterAnim.h/.cpp` | Client (Optik) | Prozedurale 2-Bone-IK für Beine/Arme auf `SK_Spare` (exakte `stand.md`-Formel für `Foregrip_L`), `ParseWeaponExportJson` (inkl. `story_switch`, `pump_travel_cm`, `Muzzle_L`/`Muzzle_R`), Pump-Kurve für Door Opener, URO-Konfiguration und Clip-Slots für künftige Animationen. |
| `OutpostConversationUi.h/.cpp` | Client (UI) / Server (Entscheidung über Quest) | Slate-Dialogfenster für Gespräche (`I6a`), Auswahl-Navigation (Maus/Tastatur/Gamepad), Auto-Modus, Skip, Gesprächslog und Sprecher-Kamera-Hilfsregeln. |
| `OutpostData.h/.cpp` | Beide (Read-only) | `UGameInstanceSubsystem`, das `weapons.json`, `enemies.json`, `attacks.json`, `bosses.json` (inkl. `FOutpostWeaponModelDef`) einmalig aus `Content/Data/` parst und als einzige Datenquelle bereitstellt. |
| `OutpostDeathUi.h/.cpp` | Client (UI) | Slate-Anzeige für den Niedergeschlagen-Zustand (`I6b`): Schadenstreffer-Historie, Drohnenstatus, Serum-Haltefortschritt, Warten am Boss-Eingang und Auslöser für Drohne/Autopilot. |
| `OutpostDialog.h/.cpp` | Server (Auswahl/Broadcast) / Client (Anzeige) | Datenlader (`dialog.json`), Prioritäten (`OutpostDialogRules::PriorityCritical` etc.), Lokalisierung DE/EN, Untertitel-Verwaltung und Gesprächslog. |
| `OutpostEndingUi.h/.cpp` | Client (UI/Kamera) / Server (Zustand über Quest) | Schlussbildschirm und Dach-Finale (`H9`) inklusive Horizont-Leuchtfeuern, Textumbruch und spielerbezogener Abschlussanzeige. |
| `OutpostEnemy.h/.cpp` | Server (KI, NavMesh, HP, Loot) / Client (Modelle, Trümmer) | Gegner (Läufer, Spucker, Hirte, Schütze, Brutling, Eierhaufen): NavMesh-Verfolgung, Angreifer-Slots, Schleich-Wahrnehmung (`NoticeRadius`), Körperteil-Trefferzonen, abbrechende Client-Trümmer, Belebung durch Hirte und Übergabe an Inventar-Beute/Waffenseele. |
| `OutpostEnemyAnim.h/.cpp` | Client (Optik) | Prozedurale Bein-/Bodenanpassung, Clip-Steuerung und Varianten (Runner02, Spitter02, Shepherd02, Shooter02, Porter02, BroodMother, Hatchling02) sowie Client-Trümmer-Cap mit Ausblenden. |
| `OutpostEnemyRules.h` | Beide (Header-only) | Reine Entscheidungsregeln für Gegner: Zielwahl, `NoticeRadius`, Angreifer-Cap, Steh-/Liegend-Tags (`DownedPlayerTag`, `RescueDroneTag`, `SerumProtectedTag`), Fortschrittsmessung und Nav-Stuck-Logik. |
| `OutpostEvents.h/.cpp` | Server (Startzeit) / Client (Interpolation) | Bewegte Weltabläufe (`W2`) über gemeinsame Serverzeit: `luke_oeffnen` (39 Keys, Server-Räumung vor Kollision), `raeumer_schieben` (Bulldozer + sichere Spielerräumung auch bei `Progress == 1`), `uhr_starten`/`glocke_schlagen`, `boden_brechen` (NavMesh-Rebuild). |
| `OutpostGameMode.h/.cpp` | Server (Autorität) / Beide (`GameState`) | Spielstart, Raumwechsel, Spieler-Anmeldung per gehashtem Schlüssel (`AuthenticatedPlayersByController`), Server-Tick-Messung, Spawning, `AOutpostGameState` (Hofzustand, Welt-Schalter, Spielmodus) und Verknüpfung von Profil/Inventar/Quests. |
| `OutpostGate.h/.cpp` | Server (Öffnen/Sperren/Teleport) / Client (Optik) | Datengetriebene Sperren/Türen aus `graybox.json`, sicheres Wegsetzen blockierender Spieler (`FindTeleportSpot`, niemals `bNoCheck=true` in belegte Räume) und Abgleich mit `OutpostScene`. |
| `OutpostGraybox.h/.cpp` | Beide | Lädt `Data/graybox.json`, erzeugt graue Kollisions-/Referenzklötze, Zonen-Tags an Komponenten (für automatische Karten-Ebenenwahl und Raumklang) und Licht-Platzhalter. |
| `OutpostHud.h/.cpp` | Client (UI) | Kampf-HUD „Linie“ (`I1`) in reinem Slate (`hud.json`), Fadenkreuz/Treffer/Schwachstelle/Tod, Schadensrichtung vom Server, Munition/Haltung/Waffensätze, Minimap & große Karte (`I2`), Quest-/Wellen-/Boss-Anzeige, Z2-Visierbilder und `E`-Eingabehinweis (Leiter vor Interaktion). |
| `OutpostInputRouter.h/.cpp` | Client (Eingabe) | Zentrale Tastatur-/Maus-/Gamepad-Bindung, Tap/Hold/Chord-Erkennung, UI-Fokus-Stapel, `OnResetGameplayInput` (löscht Dauerfeuer/gehaltene Tasten bei Menüwechsel) und Anbindung an `OutpostSettings`. |
| `OutpostInventory.h/.cpp` | Server (Transaktionen/Speichern) / Client (FastArray-Replikation) | Server-autoritative 10-Spalten-Rastertasche mit 5 Boxen, Ausrüstungsplätzen (5 Rüstungen, 2 Waffensätze inkl. Patience-Platz, Anbauten), Anti-Duplikat-Sequenzen, Quarantäne defekter Einträge, Munitions-Persistenz je `InstanceId`, Waffenseele und Beute. |
| `OutpostInventoryUi.h/.cpp` | Client (UI) | Slate-Fenster für Figur, Tasche, Drag-&-Drop im Raster, Gegenstandsvorschau, Anbauten und Waffenseele. |
| `OutpostItems.h/.cpp` | Beide | Lädt `items.json`, definiert `FOutpostItemDef`, `FOutpostItemInstance`, `FOutpostAttachedPart`, Raster-Regeln (`OutpostGridRules`) und Gewichtsberechnung. |
| `OutpostLadder.h/.cpp` | Server (Bewegung/Abwurf) / Client (Vorhersage/Eingabe) | Klettern an Leitern (`2b`, Uhrturm) über eigene `MOVE_Custom`-Bewegungsart (`OutpostMovement`), neutraler Einstieg oben, Zwei-Spieler-Breite unten, Abspringen jederzeit, Schießverbot auf der Leiter und Abwurf bei Schaden. |
| `OutpostLift.h/.cpp` | Server (Zustand/Startzeit) / Client (Kabinenlage) | Gemeinsamer Nest-Aufzug (`9`) mit stabilem Default-Subobject-Kabinenboden, synchroner Fahrtzeit, Türsperre während der Fahrt, sicherem Absetzen von Spielern/Begleitern bei Ankunft und Stockwerk-Meldung an die Karte. |
| `OutpostMap.h/.cpp` | Client (UI/Logik) | Karte und Minimap (`I2`, `Data/Map/ebenen.json`), stufenloser Zoom Planet → Minimap, automatischer Ebenenwechsel aus Bodenkontakt-Zone, gefilterte Anzeige von Mitspielern, Ziel und nahen wachen Gegnern derselben Ebene. |
| `OutpostMenu.h/.cpp` | Client (UI/Pause im Solo) | Hauptmenü, Escape-Menü, Einstellungen, Tastenbelegung, Verbindungs-Overlay, Unstuck-Komponente und Solo-Weltpause (hält im Alleinspiel die Simulation im Hauptmenü an, auf Servern nie). |
| `OutpostMovement.h/.cpp` | Server & Client (UE-Vorhersage) | `UCharacterMovementComponent`-Erweiterung: exakte `7f5a804`-Bewegungswerte, Ausweichen/Rolle, Rutschen, Hocken, Liegen, Zielen, Sprinten (alle 4 `FLAG_Custom_*` belegt), Leiter-Klettern über `FOutpostNetworkMoveData` und Waffen-Temposkalierung (`MoveSpeedScale`). |
| `OutpostNpc.h/.cpp` | Server (Patrouille/Kampf) / Client (Optik/Klang) | Bewohner und Begleiter: Weltzustands-Filter, Patrouillen, Begleiter-Kampf mit 3D-Raumklang, Arbeitsplatz-Handziele und modulare `SK_Spare`-Darstellung ohne Doppelkörper. |
| `OutpostPlaytestBot.h/.cpp` | Client/Test (`!UE_BUILD_SHIPPING`) | Automatischer Spiel-Bot für die komplette Kampagne H1–H9 mit Seed, Ziel-Navigation, Kampf, Boss-Zielen, Log-Aufzeichnung, Hänger-Erkennung und Bericht. |
| `OutpostQuality.h/.cpp` | Client (Grafik) | Grafikstufen (Low/Medium/High), Auto-Skalierung bei schlechter Bildrate und Kopplung an Wald-Degradation, Drohnen-Budget und visuelle Dichte. |
| `OutpostQuest.h/.cpp` | Server (Fortschritt/Welle/Speichern) / Client (Replizierte Zusammenfassung) | Haupt- und Nebenquests (`quests.json`), Große Welle H7 (inkl. H2b-Lautsprecher-Nachladebonus `1,25×` **nur** während aktiver Wellenmusik), K1-Welt-Ereignisse (`a2_welded`, `egg_group_0..3`, `h8_brood_release`), Vorratskisten und Spielstand-Export/-Import. |
| `OutpostQuestController.h/.cpp` | Server & Client | Bindet Interaktion (`E`, Leiter hat Vorrang vor Boden-Interaktion), Gesprächs-Auswahl und Munitionskisten-Nutzung im Bosskampf. |
| `OutpostQuestUi.h/.cpp` | Client (UI) | Slate-Questbuch, Quest-Verfolgung im HUD und Fortschrittsanzeigen (DE/EN). |
| `OutpostRescue.h/.cpp` | Server (Rettung/Boss-Wipe) / Client (Drohnen-Optik) | Niedergeschlagen-Ablauf (`I6b`), persönliche Rettungsdrohne (`SK_Rescue`), Serum-Halten, Team-/Begleiter-Wiederbelebung und aufgeschobener Boss-Arena-Wipe mit strikter Arena-Filterung (`DoesRescueRecordBelongToBossArena`). |
| `OutpostSave.h/.cpp` | Server (Online je Hash) / Client (Offline) | Atomares Speichern mit Versionsnummer, Prüfsumme, `.bak`-Rückfall, getrennten Online-/Offline-Profilen, Server-Profil je Identitäts-Hash (Schlüssel nie im Dateinamen/Log) und zentraler Datensammlung vor jedem Speichern. |
| `OutpostScene.h/.cpp` | Server (Kollision/Schalter/Nav) / Client (HISM/Wald/Lichter/Nebel) | Lädt reale Welt-Kits (`szene.json`, Hofzustände, `hoehle.json`, `raeumer.json`, `core.json`), dynamischen Kernwald (`Baumgruppen.json`, `Kernflecken.json`, `Wege.json` inkl. `verge`/`vergeLodM` & `shrubs`/`shrubLodM`, `Nebel.json`, `Wahrzeichen`) bzw. festes `kern.json` ohne Duplikate, `h8_brood_release`-Tracks und Graubox-Umschalter. |
| `OutpostSession.h/.cpp` | Client (Verbindung) / Server (Auth) | Spielen ohne Server (`8`): 4-s-Serversuche mit nahtlosem Offline-Rückfall, 30-s-Wiederverbindung nach Abbruch (Echtzeit über `FPlatformTime::Seconds()`), Abbruch laufender PendingNetGames/TravelURLs, externe Serveradresse (nie im Repo) und konto-freier Schlüssel. |
| `OutpostSettings.h/.cpp` | Client (Lokal) | Persistente Benutzereinstellungen (Grafik, Ton, Sprache, Empfindlichkeit, Kamerawackeln über `IConsoleManager`, Tastenbelegung mit Konfliktprüfung). |
| `OutpostShapes.h/.cpp` | Client (Optik) / Beide (Konstanten) | Platzhalter-Geometrie (Kugeln/Quader/Tracer/Splashes) und gemeinsame Kanal-Makros (`OUTPOST_WEAPON_TRACE`). |
| `OutpostTraffic.h/.cpp` | Server (Fahrplan/Relay) / Client (Lkw-Optik) | S1-Militärstraße & 6×6-Kolonnen-Lkw (`Data/traffic.json`, `Zufahrt.json` `route.samples`), Einspur-Regel (max. 1 Fahrzeug, kein Gegenverkehr), 5-Zug-Wende, Raddrehung, Scheinwerfer und Late-Join-Sync. |

### 1.3 Testdateien (`game/Source/Outpost/Tests/*.cpp`, 34 Dateien, 157 Tests)

Alle Tests sind `IMPLEMENT_SIMPLE_AUTOMATION_TEST` / `IMPLEMENT_COMPLEX_AUTOMATION_TEST`, eindeutig benannt (0 Duplikate):

- `OutpostAmbientDronesTests.cpp`: Fahrplan-Determinismus, Verbote (Nest/Welle/Boss), `himmel.json`, `D15_Towline` (`cargo_ore_pod`/`empty`), `D23_Loom`, `offset_cm`/`lights_cm`.
- `OutpostAttackTests.cpp`: Datengetriebene Angriffe, Client-Quittung, Server-Validierung und Zeitfenster.
- `OutpostAudioTests.cpp`: Sound-Katalog, Voice-Cap, U9-Raumklang (2D eigen, 3D fremd/Begleiter/Gegner, Dämpfung, Cap 8).
- `OutpostBossTests.cpp`: Porter & Brutmutter, Rüstungszonen, Sturz-Ereignis (`h8_brood_release`), Munitionskisten, Boss-Reset & Late-Join.
- `OutpostCharacterAnimTests.cpp`: Linke-Hand-IK (`stand.md`), Fuß-Bodenkontakt, 150-ms-Waffenwechsel ohne Doppelschuss + Inventarwechsel-Sperre, `Patience.json` (`M_Patience_Eighth`/`story_switch`), `Schleuse.json` (`bolt` 3,35 cm, `Muzzle_L`/`Muzzle_R`), URO.
- `OutpostConversationUiTests.cpp`: Gesprächs-Zustandsautomat, Auswahl-Verzögerung, Navigation, Skip/Log.
- `OutpostDataTests.cpp`: Validierung von `weapons.json`, `enemies.json`, `attacks.json`, `bosses.json`.
- `OutpostDeathUiTests.cpp`: Niedergeschlagen-HUD-Zustände, Schadenshistorie, Serum-Phasen.
- `OutpostDemoHudTests.cpp`: Wort-Prüfung (kein „Demo“ in Spielertexten) und HUD-Sichtbarkeit.
- `OutpostEndingUiTests.cpp`: Dach-Finale, Textumbruch, Abschlussanzeige je Spieler.
- `OutpostEnemyCombatTests.cpp`: Gegner-Kampf, Gruppenverhalten, Schleich-Wahrnehmung, Belebungsgrenzen.
- `OutpostEnemyModelTests.cpp`: Echte Gegner-Modelle (Runner02, Spitter02, Shepherd02, Shooter02, Hatchling02, BroodEgg02), Trefferzonen, Client-Trümmer-Cap.
- `OutpostEventsTests.cpp`: Luke (inkl. Räumung vor Kollision), Bulldozer (inkl. Räumung bei `Progress == 1`), Uhr/Glocke, Bodenbruch.
- `OutpostGrayboxTests.cpp`: `graybox.json`-Laden, Klotz-/Sperren-/Marker-Zahlen (inkl. `yaw`).
- `OutpostHudTests.cpp`: HUD „Linie“, Auflösungen, Lokalisierung, `E`-Prompt-Priorität.
- `OutpostInputRouterTests.cpp`: Chords, Tap/Hold, Sticks, `ResetAllGameplayInputs`, Fokus-Stapel.
- `OutpostInventoryTests.cpp`: Raster, 5 Boxen, Ausrüstung, Anti-Duplikate, Quarantäne, 2-Spieler-Trennung, Munitions-Persistenz.
- `OutpostInventoryUiTests.cpp`: Inventar-UI-Interaktionen, Raster-Vorschau, Anbauten.
- `OutpostLadderTests.cpp`: Auf-/Abstieg, neutraler Einstieg oben, Zwei-Spieler-Breite unten, Abwurf bei Schaden.
- `OutpostLiftTests.cpp`: Lage zu festen Zeiten, geschlossene Türen während Fahrt, Nachzügler, Begleiter-Absetzen, Stockwerk-Meldung.
- `OutpostMapTests.cpp`: Ebenen-Prüffall (`X=-200, Y=1500`, `+2400/0/-2600`), Zoom, Gegner-Filter.
- `OutpostMenuTests.cpp`: Hauptmenü/Pause im Solo, Einstellungen, Konflikte, Pendel, Text-Audit, Bilder/Schriften.
- `OutpostNavigationTests.cpp`: NavMesh-Pfade vom Landedeck bis ins Nest, Wurzelschacht-Aufstieg, Hof-Kollision.
- `OutpostNpcTests.cpp`: NPC-Lebenszyklen, Patrouillen, Begleiter-Kampf, modulare Darstellung.
- `OutpostPatienceSaveTests.cpp`: Gespeicherte Patience-Munition (kein 30-Schuss-Clamp vor Entsperren) und verzögertes Menü-Laden.
- `OutpostPlaytestBotTests.cpp`: Bot-Konfiguration, Seed, H1–H9-Durchlauf, Mid-Run-Reload, Bericht.
- `OutpostQualityTests.cpp`: Qualitätsstufen, Auto-Scale, CVar-Sync.
- `OutpostQuestTests.cpp`: Quests H1–H9, Kooperation, Welle, Speichern/Neuladen je Schritt, Patience & H2b-Bonus (`1,0×` außerhalb Welle, `1,25×` bei Wellenmusik), K1-Props (`a2_welded`, Eier, Überflug), Review-Regressionen.
- `OutpostQuestUiTests.cpp`: Quest-UI-Konfiguration, Assets, LFS-Schutz, Textregeln.
- `OutpostRescueTests.cpp`: Drohne, Serum, Team-/Begleiter-Revive, Boss-Wipe-Eingänge, **Arena-Isolation bei zwei gleichzeitigen Bosskämpfen**, Nest-Speicherpunkt.
- `OutpostSaveSessionTests.cpp`: Atomares Speichern, `.bak`-Wiederherstellung, Schlüssel-Redaktion, Offline-Rückfall, Fristen.
- `OutpostSceneTests.cpp`: Welt-Lader, Hofzustände, Lichter, K1-Events, `h8_brood_release` inkl. Reset, Kernwald-Evaluation, `verge`/`shrubs` + Single-LOD-Klemmung.
- `OutpostTrafficTests.cpp`: S1-Konvoi, `Zufahrt.json`, Einspur-Regel, Late-Join, Sicherheits-/Kampf-Stopps.
- `OutpostWeaponTests.cpp`: Abgenommenes `7f5a804`-Schießgefühl (Streuung, Handlage `Z = -15`), Feuerrate, Nachladen, Z2-Visierkamera.

---

## 2. Angenommenes Schießgefühl `7f5a804` (UNANTASTBAR)

Der User hat das Schießgefühl von Commit `7f5a804` abgenommen („ist gut denke ich“). **Keiner der folgenden Werte und Formeln darf nebenbei verändert werden** (außer auf ausdrückliche User-Entscheidung):

### 2.1 Exakte Formeln und Fundstellen

1. **Streuung (`OutpostCharacter.cpp:2659–2668`, `AOutpostCharacter::CurrentSpread`):**
   ```cpp
   const float CurrentFov = Camera ? Camera->FieldOfView : HipFov;
   const float Aimed = FMath::GetRangePct(HipFov, AimFov, CurrentFov);
   const float Moving = 1.f + 0.5f * FMath::Min(1.f, GetVelocity().Size2D() / 572.f) * (1.f - Aimed);
   return FMath::Lerp(Def.SpreadHipDegrees, Def.SpreadAimDegrees, FMath::Clamp(Aimed, 0.f, 1.f)) * Moving * StanceSteadiness();
   ```
   - **Kritische Falle:** `Aimed` ist in `Moving` bewusst **ungeklemmt** und wird **nur** in `FMath::Lerp` geklemmt (bei 100° First-Person-FOV und 572 cm/s ergibt `Aimed = -0.35714`, `Moving = 1.6786` statt `1.500`!).
   - **`StanceSteadiness()` (`OutpostCharacter.cpp:2238–2241`):** liegend `0.5f`, hockend `0.72f`, stehend `1.f`.

2. **Ballistische Mündung & Erste-Person-Handlage (`OutpostCharacter.cpp:1367–1372`, `:2670–2673`, `:3405–3424`):**
   - `Muzzle()` (`OutpostCharacter.cpp:2670`):
     `Hand->GetComponentTransform().TransformPosition(FVector(WeaponIndex == 0 ? 92.f : 44.f, 0, 7))`
   - `ComputeAcceptedFirstPersonHandHold` (`OutpostCharacter.cpp:1367`):
     ```cpp
     const float Aimed = FMath::Clamp(FMath::GetRangePct(FirstPersonFov, AimFov, CameraFov), 0.f, 1.f);
     return FMath::Lerp(FVector(42, 20, -20), FVector(40, 0, -15), Aimed) + FVector(-InKick * 7.f, 0, -InReload * 14.f - InLandDip * 5.f);
     ```
   - **Kritische Falle:** `Hand` muss für Gewehr und Pistole exakt auf `Z = -15` mit FOV-getriebenem `Aimed` (ohne separates `AimBlend`) bleiben. Optische Höhenkorrekturen für sichtbare Modelle (`WeaponModels[i]` / `RealWeaponMeshes[i]`) gehören **getrennt** auf die sichtbare Mesh-Komponente, niemals auf `Hand`.

3. **Rückstoß & Rückkehr (`OutpostCharacter.cpp:2850–2853`, `:3298–3313`, `UpdateRecoil`):**
   - Pro Schuss: `RecoilPending += FVector2D(Pitch, Yaw) * (bAim ? 0.75f : 1.f) * StanceSteadiness();`
   - Anstieg: `DeltaSeconds * 30.f`; Rückkehr nach `0.12 s` Pause mit `DeltaSeconds * 9.f` und `Weapon().RecoilRecovery`.
   - Schüsse folgen immer `Controller->GetControlRotation().Vector()`; Kamerawackeln (`Jolt`, `LandDip`, `outpost.CameraShake`) bewegt nur das Bild.

4. **Kamera- & FOV-Konstanten (`OutpostCharacter.cpp:53–58`, `UpdateCamera` `:3433–3473`):**
   - `HipFov = 90.f`, `AimFov = 62.f`, `FirstPersonFov = 100.f`, `HipArm = 310.f`, `AimArm = 165.f`, `RollSeconds = 0.42f`.
   - FOV-Interpolation `20.f`, Arm-Interpolation `18.f`.

5. **Bewegung (`OutpostMovement.cpp:11–15`, `:173–185`, `:217–238`):**
   - `MaxWalkSpeed = 572.f`, `MaxAcceleration = 6000.f`, `BrakingDecelerationWalking = 5000.f`, `GroundFriction = 10.f`, `JumpZVelocity = 560.f`, `GravityScale = 1.5f`, `AirControl = 0.45f`, `MaxWalkSpeedCrouched = 264.f`, `CrouchedHalfHeight = 60.f`.
   - Faktoren: `Aim * 0.62f`, `Sprint * 1.45f`, liegend `110.f` (`* 0.8f` beim Zielen), `Dodge`: `0.42 s` / `1280 cm/s` / Cooldown `0.75 s`, `Slide`: `0.8 s` / `1180 cm/s`.
   - Schwere Waffen (Patience) skalieren über `weapons.json`: `moveSpeedScale = 0.82`, `turnSpeedScale = 0.78`; bei allen normalen Waffen stehen beide auf `1.0`.

6. **Waffenwerte in `game/Content/Data/weapons.json`:**
   - `assault_rifle`: Schaden 25, 600 RPM, 30 Magazin, 2,0 s Reload (`0.65`), `spreadHip 0.9`, `spreadAim 0.12`, `recoilPitch`/`recoilYaw`/`recoilRecovery 0.6` unverändert.
   - `service_pistol`: Schaden 30, 300 RPM, 12 Magazin, 1,3 s Reload (`0.6`), `spreadHip 0.7`, `spreadAim 0.1`, `recoilPitch [0.75]`, `recoilRecovery 0.85` unverändert.
   - Reserve im Schießraum bleibt unbegrenzt (`-1`), in den echten Räumen über `ResolveWeaponReserve` (Karabiner 240, Patience 600).
   - **Nachladebonus H2b:** **Kein** dauerhafter `1,10×`-Bonus nach H2b! Nur während laufender Großer Welle mit reparierten Lautsprechern + Musik (`Outpost.Repair.Speakers` + `Outpost.Buff.SpeakersMusic`) gilt `1,25×`, sonst exakt `1,0×`.

---

## 3. Entscheidungen, Fehlversuche, Merge-Fallen & Prüfskripte

### 3.1 Architekturentscheidungen (mit Begründung)

- **Reines Slate statt UMG (`I1`/`I2`/`I4`/`I5`/`I6`):** Das Projekt verzichtet auf binäre `.uasset`-Blueprints im Git; Layout in C++ und Farben/Größen/Positionen in JSON (`hud.json`, `menu.json`, `ebenen.json`) sind diffbar, deterministisch und headless testbar.
- **NavMesh ja, State Tree vorerst nein (`Auftrag 3`):** UE-RecastNavMesh übernimmt Wegfindung über Rampen und Wurzelschacht (mit explizit eingetragenen `SupportedAgents` in `DefaultEngine.ini`); Gegner-Zustände bleiben ein kompakter C++-Automat ohne StateTree-Binärassets.
- **Leiter über eigene Bewegungsart (`MOVE_Custom` + `FOutpostNetworkMoveData`):** Alle vier `FSavedMove_Character::FLAG_Custom_0..3` sind durch Dodge, Sprint, Aim und Prone belegt; Klettern darf keine Flags doppelt belegen.
- **Eigener atomarer JSON-Speicher statt `USaveGame`:** Volle Kontrolle über Schema-Version, Prüfsumme, `.tmp` → Rename + `.bak`-Rückfall, Trennung von Online-Hash-Profilen und Offline-Profil sowie Redaktion sensibler Daten.
- **Modulare Figur ohne Doppelkörper (`OutpostCharacter.cpp`):** `SK_Spare` enthält bereits eine vollständige Rüstung; sobald modulare Teile aktiv sind, bleibt der Leader unsichtbar (`SetRenderInMainPass(false)`, `AlwaysTickPoseAndRefreshBones`) und treibt nur die `SetLeaderPoseComponent`-Folgeteile.
- **`M_Patience_Eighth` als Masked-MID (`a81f9be`):** Das Material steuert die 8. Kerbe über `StoryMarks > 7.5`. Es darf bei 7 Kerben **nicht** durch ein opakes Basis-Material ersetzt werden; das MID bleibt aktiv und startet sofort mit `StoryMarks = 7.0`.

### 3.2 Fehlversuche & gelernte Lektionen

1. **Dauerhafter H2b-Bonus `1,10×`:** Wurde versehentlich erfunden und brach das abgenommene Schießgefühl nach H2b → in `30c9472` entfernt. Immer gegen `spieldetails/game-design.md` prüfen.
2. **`AimBlend` & `Z = -19/-16` an `Hand`:** Verschob die ballistische `Muzzle()`-Position gegenüber `7f5a804` → in `26c604c` zurückgestellt und sichtbare Modelle getrennt auf `WeaponModels[i]`/`RealWeaponMeshes[i]` ausgerichtet.
3. **Gepufferter Schuss nach Waffenwechsel:** Wenn ein 2. Schuss direkt nach Ablauf von `SwapReadyTime`, aber vor dem Tick-Flush des gepufferten Schusses ankam, liefen beide → in `26c604c` sperrt `EvaluateServerShotSwapGuard` bei `bAlreadyHasPendingShot == true` immer, und Inventarwechsel erneuern Sequenz (`COND_OwnerOnly` repliziert), Sperre und Puffer gemeinsam.
4. **Boss-Wipe über Arenen hinweg:** `EvaluateBossEncounterWipe` und `FlushPendingBossResets` prüften nur `bInsideActiveBossArena` ohne Arena-Filter, sodass ein Wipe bei der Brutmutter Gefallene aus der Porter-Arena holte → in `26c604c` über `DoesRescueRecordBelongToBossArena` gefiltert.
5. **Fehlende `}` für `namespace OutpostSceneRules` (`OutpostScene.cpp:1765`):** Öffnete später ein zweites `namespace OutpostSceneRules` innerhalb des ersten und zog den gesamten Rest der Datei inkl. `AOutpostScene::` in den Namespace → in `5d43d2e` geschlossen; ab sofort immer Lexer-Klammertiefe prüfen.
6. **Zu schmaler Symbol-Scanner:** Frühere Suchläufe prüften nur Funktionsnamen und übersahen falsche Struct-Felder (`CompletedQuests` vs. `CompletedQuestIds`, `EventName`/`Location`), unbekannte Typen (`FOutpostWeaponAttachment` vs. `FOutpostAttachedPart`), falsche Parameterzahlen (`CompleteReviveAtLocation`, `AreChoicesVisible`), private Zugriffe (`IsSoloMainMenuActive`), fremde `CVar*` (`CVarOutpostCameraShake`) und fehlende Funktionsnamen in Tests (`SolveCharacterPose` → `SolveProceduralPose`).
7. **Unbeabsichtigte Mehrfach-Ersetzung bei `edit_file`:** Kurze Targets wie `const double Now = GetWorld()->GetTimeSeconds();` treffen mehrere Stellen in einer Datei → immer genügend Kontextzeilen angeben und Replacement-Zahl prüfen.
8. **Drohnenkennungen:** `D14` ist Gleaner (Towline = `D15_Towline`), `D24` ist Warden (zwölf Spulen = `D23_Loom`).

### 3.3 Fallen beim Zusammenführen (für künftige Merges)

- **`OutpostScene.cpp`:** Nach jedem Merge mit `jam/bau` oder `jam/quests` prüfen, dass `} // namespace OutpostSceneRules` genau **einmal** vor `FOutpostKernPatchSpatialGrid::Reset()` steht, Klammertiefe = `0` und `AOutpostScene::` global auf Tiefe `0` liegt.
- **`OutpostCharacter.cpp`:** Beim Patience-Munitionsabgleich müssen beide Absichten zusammen bleiben: `bLockedPatienceEquipped` (kein 30-Schuss-Clamp vor Entsperren) **und** `AdvanceWeaponSwapStateForInventory` (Sequenz/Sperre/Puffer bei Inventarwechsel).
- **`Tests/OutpostQuestTests.cpp`:** End-Testklassen von `spiel` und `quests` liegen am Dateiende direkt nebeneinander — immer **alle** behalten (`FOutpostPatienceAndH2bRepairBonusTest`, `FOutpostQuestK1PropsA2EggsAndOverflightTest`, `FOutpostQuestReview28441c8ImportAndResetTest`).
- **`OutpostAmbientDrones.cpp`:** Kennung `D23_Loom` (nicht `D24_TwelveRotor`) und `D15_Towline` (nicht `D14_Towline`) sowie `himmel.json`-Lader behalten.
- **`game/tools/import_manifest.json`:** `jam/bau` pflegt das vollständige Manifest (`materialProfile`, `gaugeSlot`, alle Kacheln, `drone_sky_catalog`); keine Duplikat-IDs, niemals neuere Commits durch ältere überschreiben.
- **`Config/DefaultGameplayTags.ini`:** Keine Laufzeit-`AddNativeGameplayTag`-Aufrufe; alle Quest-/Boss-/Dialog-Tags gehören in die INI.

### 3.4 Prüfskripte samt Aufruf

Vor jedem Commit / Push aus dem Repo-Stamm ausführen (alle drei müssen sauber mit Exit-Code `0` durchlaufen):

1. **Klammerbilanz (exakter C++-Lexer) + `AOutpostScene::`-Tiefe + Konfliktmarker:**

```sh
python3 -c 'import re,pathlib; tok=re.compile(r"R\"([A-Za-z0-9_]*)\(.*?\)\1\"|\"(?:\\.|[^\"\\])*\"|\x27(?:\\.|[^\x27\\])*\x27|/\*.*?\*/|//[^\n]*|[{}]",re.S); fs=sorted(list(pathlib.Path("game/Source/Outpost").rglob("*.h"))+list(pathlib.Path("game/Source/Outpost").rglob("*.cpp"))); bad=[(str(f),sum(1 if m.group(0)=="{" else -1 for m in tok.finditer(f.read_text(errors="ignore")) if m.group(0) in "{}")) for f in fs]; bad=[x for x in bad if x[1]!=0]; conf=[str(f) for f in fs if re.search(r"(?m)^(?:<<<<<<<|>>>>>>>)",f.read_text(errors="ignore"))]; print("FILES:",len(fs),"BRACE_ERR:",bad,"CONFLICTS:",conf); assert not bad and not conf'
```

2. **Enums, Typen, private Zugriffe, fremde `CVar*`, Unity-Duplikate, JSONs & Test-Duplikate:**

```sh
python3 -c 'import re,pathlib,json; root=pathlib.Path("game/Source/Outpost"); hs=sorted(root.rglob("*.h")); cs=sorted(root.rglob("*.cpp")); enums={}; types=set(); [enums.update({m.group(1):{re.match(r"([A-Za-z_]\w*)",x.strip()).group(1) for x in re.sub(r"//.*","",re.sub(r"/\*.*?\*/","",m.group(2),flags=re.S)).split(",") if x.strip() and re.match(r"([A-Za-z_]\w*)",x.strip())}}) for h in hs for m in re.finditer(r"\benum\s+(?:class\s+)?(EOutpost\w+)\b[^{;]*\{([^}]*)\}",h.read_text(errors="ignore"),re.S)]; types.update(enums.keys()); [types.add(m.group(1)) for h in hs for m in re.finditer(r"\b(?:struct|class|namespace)\s+(?:[A-Z0-9_]+_API\s+)?([AUFE]?Outpost\w+)\b",h.read_text(errors="ignore"))]; be,bt=[],[]; [be.append((str(f),m.group(0))) for f in hs+cs for m in re.finditer(r"\b(EOutpost\w+)::([A-Za-z_]\w*)",re.sub(r"\"(?:\\.|[^\"\\])*\"","\"\"",re.sub(r"//.*","",re.sub(r"/\*.*?\*/","",f.read_text(errors="ignore"),flags=re.S)))) if m.group(1) not in enums or m.group(2) not in enums[m.group(1)]]; [json.loads(p.read_text(encoding="utf-8")) for p in list(pathlib.Path("game/Content/Data").rglob("*.json"))+list(pathlib.Path("game/tools").rglob("*.json"))]; all_c="\n".join(p.read_text(errors="ignore") for p in hs+cs); ts=re.findall(r"IMPLEMENT_(?:SIMPLE|COMPLEX)_AUTOMATION_TEST\s*\([^,]+,\s*\"([^\"]+)\"",all_c); assert not be and len(ts)==len(set(ts)); print("OK! 0 bad enums, all JSONs valid,",len(ts),"unique tests")'
```

3. **Secret-Scan vor jedem Push (Pflicht, 0 Funde):**

```sh
gitleaks git --log-opts="origin/jam/spiel..HEAD" --no-banner
```

4. **Graybox-Datenprüfung (nach jeder Änderung an `game/Content/Data/graybox.json`):**

```sh
python3 game/tools/check_graybox_data.py
```

---

## 4. Was noch nie gebaut oder getestet wurde & wahrscheinlichste Fehler beim ersten Bau

### 4.1 Realer Teststand vs. nur statisch geprüft

- **Zuletzt real gebaut & getestet (Bau-PC):** `ca63b4d` (34/42 Tests grün) und `8d7fb00` (52/67 Tests grün, Editor + Shipping gebaut).
- **Noch NIE kompiliert oder im Editor/Spiel gelaufen (alles seit `8d7fb00`, Stand `95bc667`):**
  - Alle neuen Systeme und Erweiterungen aus dem 4., 5. und 6. gemeinsamen Stand: `OutpostCharacterAnim.*` (U1+6b), `OutpostAmbientDrones.*` (inkl. `himmel.json`), `OutpostTraffic.*` (S1-Lkw), `OutpostRescue.*` + `OutpostDeathUi.*` (`I6b`), `OutpostConversationUi.*` + `OutpostEndingUi.*`, Kernwald K2 (`Baumgruppen`, `Kernflecken`, `verge`, `shrubs`, `Nebel`), K1-Events (`h8_brood_release`, `a2_welded`, Eier, Überflug), U9-Raumklang, Patience (`a81f9be`, `M_Patience_Eighth`), Door Opener (`99467b5`), neue Gegner-Modelle (Porter02, Brutmutter, Runner02, Spitter02, Shepherd02, Shooter02, Hatchling02, BroodEgg02) und der erweiterte Spiel-Bot.
  - **90+ neue Automation-Tests** (von 67 auf 157) wurden noch nie von UE 5.9 ausgeführt.
  - Packlauf / Shipping-Größenbericht, 300-wache-Gegner-Lasttest, 100-Bot-Server-Matrix, Unreal-Insights-Ruckler-Messung und kompletter Bot-Durchlauf H1–H9 stehen noch aus.

### 4.2 Was beim ersten MSVC/UBT-Bau und ersten Testlauf am ehesten scheitern wird

1. **IWYU / fehlende Engine-Header & Unity- vs. Non-Unity-Build:** Trotz F1-Includes könnten in neu hinzugekommenen Dateien (`OutpostTraffic.cpp`, `OutpostPatienceSaveTests.cpp`, `OutpostCharacter.cpp` mit `FReferenceSkeleton`/`USkeletalMesh::GetRefSkeleton()`, `OutpostAmbientDrones.cpp`) einzelne Header fehlen oder implizit aus Unity-Blöcken bezogen werden.
2. **`TMap<TWeakObjectPtr<const APlayerController>, FString>` (`OutpostGameMode.h:137`):** Prüfen, ob `Find(PC)`, `Contains(PC)`, `Add(PC, ...)` und `RemoveAndCopyValue(PC, ...)` in `OutpostGameMode.cpp` mit sowohl `const APlayerController*` als auch `APlayerController*` ohne Mehrdeutigkeit auf `TWeakObjectPtr<const APlayerController>` konvertieren.
3. **UHT-Prüfungen auf neuen `UPROPERTY()`/`UFUNCTION()`-Deklarationen:** Insbesondere `OnRep_ServerWeaponSwapSeq()` + `DOREPLIFETIME_CONDITION(AOutpostCharacter, ServerWeaponSwapSeq, COND_OwnerOnly)` (`uint16` ist in UE replizierbar, aber UHT-Regeln für neue `UPROPERTY`-Typen in `OutpostData.h`/`OutpostTraffic.h` wurden noch nicht durch UHT gejagt).
4. **Live-Bone-Abfrage für `bolt`/`magazine` (`OutpostCharacter.cpp:ReadWeaponBoneDeltaCm`):** `Wep->GetBoneTransform(BoneIdx, FTransform::Identity)` und die `RefSkel`-Kette auf einem im selben Frame gespawnten/animierten `USkeletalMeshComponent` müssen im echten Editor geprüft werden (Reihenfolge `RefCS = RefCS * RefPoses[Cur]` gegen echte `SK_Schleuse`-Bone-Hierarchie verifizieren!).
5. **Echte Asset-Pfade & Material-Slots:**
   - `himmel.json` → `/Game/Drones/Sky/...` + `M_DCH_Sky` (`SkyColor`),
   - `M_Patience_Eighth` (`StoryMarks` > 7,5) und `M_Ammo_Patience`/`M_Ammo_Schleuse` (`Fill`),
   - `SK_Schleuse` + `AS_Schleuse_Fire`/`Reload` und `SK_Patience` + `AS_Patience_Fire`/`Reload`,
   - `Wege.json`-`shrubs`-Meshes (`SM_Fleck_*`) gegen `OutpostSceneRules::ResolveMeshAssetPath` (prüfen, ob alle 15 Shrub-Meshes im richtigen `/Game/World/Plants/...`-Ordner liegen!).
6. **Neue Automation-Tests im Headless-Lauf (`-nullrhi`):**
   - `Outpost.Rescue.*` (neuer Arena-Isolationstest mit Porter + Brutmutter gleichzeitig: prüfen, ob `brood_slam` im Test-Harness ohne echte Kollisions-Map innerhalb der Tick-Grenze trifft),
   - `Outpost.Weapons.PatienceSlotMovementSoulAndH2bRepairBonus` (prüfen, ob `h7_hold_gate` + `h7_take_patience` nach Reload direkt `Outpost.Buff.SpeakersMusic` setzt),
   - `Outpost.CharacterAnim.WeaponSwapNoDoubleShot150msLag` (Inventar-Swap im Headless-World-Test).
7. **Laufzeit-Performance beim echten Spielen:** 2.327 `shrubs` + `verge`-Grasbüschel + `Kernflecken` + `Baumgruppen` + `OutpostTraffic` + `OutpostAmbientDrones` zusammen auf dem Bau-PC mit Unreal Insights messen (besonders HISM-Update-Spitzen beim Laufen).

---

## 5. Offene Aufträge und Vorbereitungsstand

| Auftrag / Thema | Bereits vorbereitet im Code (`95bc667`) | Noch offen |
| --- | --- | --- |
| **Z2 · Echtes Visier** | `AOutpostCharacter::UpdateSight` / `ResolveSightForItemDef`, `bLookThrough`/`Zoom` in `items.json`, `OutpostHud.cpp` Visierbilder (Rotpunkt & 4×), Ausblenden der Waffe bei Vergrößerung `> 1,5×`, `7f5a804`-Handlage unberührt, Tests in `OutpostWeaponTests.cpp`. | Echte Sichtprobe im Spiel mit importierten Waffen- und Visier-Meshes; ggf. Feinausrichtung der optischen Modell-Position pro Waffe bei Rotpunkt/4× (ohne `Hand`/`Muzzle()` zu verschieben!). |
| **U2 · Schnittstellen & Materialprobe** | `import_manifest.json` (`materialProfile`, `gaugeSlot`, `T_Service_Wear`, 18 `T_Stock_*`-Kacheln, `T_Wetland`, `Boden.hlsl`, `M_DCH_Sky`), `import_models.py` auf `jam/bau`. | Materialgraphen im Unreal-Editor anlegen, Substrate / Blendable GBuffer und Lichtprobe im Hof auf dem Bau-PC gegen Vorlagen vergleichen. |
| **U3 · Rüstungswechsel & Lastvergleich** | `OutpostCharacterAnim.*`: `FOutpostCharacterAppearanceConfig` mit 5 separaten Rüstungs-Slots (`Helmet`, `Chest`, `Gloves`, `Legs`, `Boots`), Ausblendregel für Basis-Körperteile, `SetLeaderPoseComponent` mit unsichtbarem Leader (`SK_Spare`), URO für Remote-Spieler, A01/A03/A05 im `import_manifest.json`, Inventar-Slots in `OutpostInventory.*`. | Eigenes `OutpostEquipment.*` / `armour.json`, Vergleich `SetLeaderPoseComponent` vs. `FSkeletalMeshMerge` vs. `Mutable`, Abnahme mit 32/100.000 Mischungen und 100 Figuren Lasttest; fehlerhafte Module A07H, A07L, A11H bleiben draußen bis 3D-Modelle sie korrigiert. |
| **Waffenmodelle (weitere Waffen)** | Vollständig datengetriebener Anschluss (`FOutpostWeaponModelDef` in `weapons.json` + `OutpostCharacterAnim.cpp` + `OutpostCharacter.cpp`): `assault_rifle`, `service_pistol`, `patience` (`a81f9be`, `M_Patience_Eighth`), `schrotflinte`/„Door Opener“ (`99467b5`, `bolt` 3,35 cm, `Muzzle_L`/`Muzzle_R`, `Eject` 0,30 s). Neue Waffen brauchen nur einen `model`-Eintrag in `weapons.json` + `import_manifest.json`. | Weitere Waffen (Hush SMG, Long Apology usw.) eintragen, sobald 3D-Modelle exportiert; `pickup_collision`-Query-Box als echte liegende Beute in der Welt spawnen; `removable_bones` + Anbau-Sockets (`Sight`, `Magazine`, `Charm`, `Seal`, `ShellLoop`) optisch für Anbauten ein-/ausblenden. |
| **Charakter-Editor & U4 (Köpfe)** | `ReservedBodyMorphTargets`-Map in `FOutpostCharacterAppearanceConfig` angelegt (bewusst leer bis Freigabe); Basis-Kopf `SK_Spare_Head` getrennt vom Helm-Slot; `face01` (`SK_Face_F`/`M`, `SK_Crop`, `SK_Long`) liegt bereits als Export auf `jam/modelle@9a1d910`. | Kompletter Einbau erst nach User-Freigabe: U4 Garritys Kopf & Hals-Passung, Morph-Targets, Persistenz im Spielstand und Charakter-Editor-UI. |
