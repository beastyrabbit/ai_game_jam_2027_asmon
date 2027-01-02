# Übergabe Auftrag D1: Eigene Drohnen (`jam/drohnen-code`)

Stand: **2. Januar 2027**, Branch `jam/drohnen-code` (eingearbeiteter Stand `origin/jam/spiel` `b4131087`). Statisch geprüft (Klammer-Lexer, Enums/Typen, JSON, Includes, Clang/UE-5.8-Fallenprüfung, Kameramathematik für alle 40 Blickwinkel-/Abstandsfälle, `gitleaks`: 0 Funde), **noch nicht auf dem Bau-PC kompiliert oder im Editor/Spiel gelaufen**.

---

## 1. Wiederverwendete Teile & neue Dateien

### Mitbenutzte bestehende Systeme (nur kleine Anschlüsse)
- **`OutpostItems.h` / `OutpostInventory.*` / `items.json`:** 30 neue `Device`-Gegenstände (`drone_d01_mote` bis `drone_d30_night_ferry`, `visualId` 321–350), optionales `DroneBuildCode`-Feld an `FOutpostItemInstance`, replizierte `UnlockedDroneBlueprints` (`COND_OwnerOnly`, im Snapshot gespeichert), serverautoritativer Bau `RequestCraftDrone` / `ServerCraftDrone`, sowie `ServerClaimPersonalLootByDrone` für Gleaner.
- **`OutpostEnemy.h/.cpp`:** Reine Leseabfrage `HasDamageContributionFrom(const AOutpostCharacter*)` für Watchbills Zielregel (keine Änderung an KI/Schaden).
- **`OutpostRescue.*`:** Unverändert genutzt für `IsDowned()` / Tod & Aufstehen; Begleiterdrohne bleibt strikt getrennt von `AOutpostRescueDrone` und trägt `OutpostEnemyRules::RescueDroneTag`.
- **`OutpostAmbientDrones.*`:** Unverändert (Kulissenverkehr bleibt getrennt; `drones.json` referenziert dieselben `/Game/Drones/...`-Pfade aus `import_manifest.json`).
- **`OutpostHud.h/.cpp`:** Kleiner Anschluss im bestehenden Geräteplatz (`G`) von „Linie“ (`gadget_drone`-Vektoricon, Weiterleitung von `TriggerDevice()` an `UOutpostCompanionDroneSubsystem`).
- **`OutpostMenu.h/.cpp`, `OutpostInputRouter.h/.cpp`, `OutpostQuestController.h/.cpp`, `OutpostDeathUi.cpp`, `OutpostConversationUi.cpp`, `OutpostEndingUi.cpp`:** Fokus-Schicht `EOutpostUiLayer::DroneBench` (Esc-Kette, Eingabesperre/Reset, Subsystem-Abhängigkeit `InitializeDependency<UOutpostDroneBenchSubsystem>()`), serverseitig priorisierter `E`-Zugriff bei Bodkin (`ClientOpenDroneWorkbench` erst nach Leiter, Gespräch, Questziel und Boss-Munitionskiste — identisch allein und im Koop), sowie automatisches Schließen der Werkbank bei Tod, Gespräch und Ende (in `OutpostConversationUi.cpp` und `OutpostEndingUi.cpp` nur der minimale Schließaufruf).
- **`OutpostQuest.cpp` & `OutpostEnemy.cpp`:** Garantierte Freischaltung von `D14` (Gleaner) beim Tod von The Porter sowie Nachzügler-/Fortschritts-Sync in `SyncCharacterQuestBuffs()` (`D01` Mote ab Start, `D14` Gleaner ab Porter/`Vorposten`, `D12` Watchbill ab Großer Welle `H7`/`Fertig`, jeweils streng einmalig je Spieler).
- **`OutpostCharacterAnim.*`, `OutpostTraffic.*`, Waffenlogik in `OutpostCharacter.*`, `OutpostScene.*`:** **Unberührt.**

### Neue eigene Dateien
- `game/Content/Data/drones.json` — alle 30 Baupläne (`D01`–`D30`), alle 100 modularen Teile (`F01`–`T10`, inkl. propellerloser Antriebe `R01`–`R10` aus `antriebe.md`), Originalzutaten, vorläufige Materialkosten, Modell-/Animations-/Socket-Pfade.
- `game/Content/Data/drone_bench_ui.json` — Layout, Farben (aus dem freigegebenen Waffenumbau `inventory_ui.json`), DE/EN-Texte, Bühne `Data/Inventory/buehne.jpg` (keine gesperrten Testbilder).
- `game/Source/Outpost/OutpostDroneData.h/.cpp` — `UOutpostDroneDatabase` (`UGameInstanceSubsystem`) und `OutpostDroneRules` (Build-Code, vollständige Kombinations-/Masse-/Hub-80%-/Schwerpunkt-/Flügel-/Bauch-/Größenklassen-/Modell-Prüfung mit DE/EN-Sperrgründen).
- `game/Source/Outpost/OutpostCompanionDrone.h/.cpp` — replizierter `AOutpostCompanionDrone`, `UOutpostCompanionDroneSubsystem` (`UTickableWorldSubsystem`) und `OutpostCompanionDroneRules` (Schulterflug außerhalb Visier/Kamera, 0 Kollision/Kugelfang, Parken bei Tod/Wiederaufstehen, Mote/Gleaner/Watchbill, max. 1 echtes Licht je Drohne, anhaltende Pause beim Gerätewechsel).
- `game/Source/Outpost/OutpostDroneBench.h/.cpp` — `UOutpostDroneBenchSubsystem`, `AOutpostDronePreviewStageActor` (On-Demand-3D-Vorschau, 0 GPU-Kosten im geschlossenen Zustand), `SOutpostDroneBenchWidget` (reines Slate, ZOrder 37, Konsole `outpost.DroneBench` + `E` bei Bodkin).
- `game/Source/Outpost/Tests/OutpostDroneTests.cpp` — 12 neue Automation-Tests (`Outpost.Drones.*`), plus Eintrag von `drones.json` und `drone_bench_ui.json` im No-„Demo“-Test (`OutpostQuestUiTests.cpp`).

---

## 2. Stand je Teil

| Teil | Status | Details |
| --- | --- | --- |
| **Daten (`drones.json` + `OutpostDroneData.*`)** | **fertig (statisch geprüft)** | Alle 30 Baupläne (`D01`–`D30`) und 100 Teile (`F01`–`T10`, neue Antriebe `R01` `vector` bis `R10` `prism`). Alle 278 erlaubten Kombinationen aus `baukasten.md` bestehen Größenklasse, ≤ 80 % Masse/Hubkraft und Schwerpunktprüfung. Unpassende Kombinationen werden mit konkretem DE/EN-Grund gesperrt. |
| **D01 Mote** | **fertig (statisch geprüft)** | Genau **1** echtes warm-bernsteinfarbenes `UPointLightComponent` (nie rot), Leuchtweite/Intensität über Tauschteile (`F01`/`F03`/`F09`) moduliert, umschaltbar per `G`, schaltet beim Parken (Tod) ab und beim Aufstehen wieder ein. |
| **D14 Gleaner** | **fertig (statisch geprüft)** | Sammelt serverseitig periodisch **ausschließlich eigene** nahe `FOutpostPersonalLootDrop`-Einträge (`Drop.OwnerPlayerId == OwnerPlayerId`) über `ServerClaimPersonalLootByDrone`, niemals fremde Beute und nie im besiegten Zustand. 0 echte Lichter. |
| **D12 Watchbill** | **fertig (statisch geprüft)** | Greift serverseitig **ausschließlich** lebende, wache, verwundbare Gegner an, denen der Besitzer selbst bereits Schaden zugefügt hat (`Enemy->HasDamageContributionFrom(OwnerChar)`) und bei freier Sichtlinie (`ECC_Visibility`). Spielt 3D-Begleiter-Schussklang (`EOutpostShotSourceKind::Companion`) + Tracer; 0 echte Lichter. |
| **Gemeinsame Regeln** | **fertig (statisch geprüft)** | Genau 1 aktiver Begleiter im `EOutpostEquipSlot::Device`-Platz, Server entscheidet, Schulterflug außerhalb Kamera/Visier (`ComputeShoulderHoverLocation` + `IsOutsideAimSightline`), 0 Kollision/Kugelfang, Parken bei Tod getrennt von `AOutpostRescueDrone`, Pause gilt über Gerätewechsel weiter, Speichern/Laden über `UOutpostInventoryComponent`-Snapshot (`drone` + `dronePlans`). |
| **Werkbank-Fenster (`OutpostDroneBench.*`)** | **fertig (statisch geprüft)** | Im Stil des freigegebenen Waffenumbaus: Im fertigen Spiel erscheinen **ausschließlich** Baupläne und Tauschteile mit vorhandenem 3D-Modell (kein `"NO 3D"`, kein `"LOCK"`, kein `"All (30)"`, keine Hinweise auf fehlende Modelle). Nicht freigeschaltete Pläne mit Modell zeigen ihren Fundort (`unlockHintEn`/`De`). Fehlt jedes Modell, erscheint die Werkbank gar nicht. Vollständige 30er-Liste nur außerhalb von Shipping (`outpost.DroneBenchShowAll 1`). |

---

## 3. Preise und Freischaltungen (von Main abgenommen)

Die Originalzutaten aus `spieldetails/drohnen.md` sind vollständig in `drones.json` unter `originalIngredients` hinterlegt. Die vorläufigen Kosten (`provisionalCost`) aus bestehenden Schrott-/Vorratsteilen wurden von Main abgenommen; die Freischaltungen der drei Start-Begleiter sind fest umgesetzt:

| Bauplan | Vorläufiger Preis (`provisionalCost`) | Freischaltung (umgesetzt inkl. Nachzügler-Sync) |
| --- | --- | --- |
| **D01 Mote** | 2× `eisen`, 2× `kupfer` | Von Anfang an bei Bodkin freigeschaltet (`defaultUnlockedBlueprints: ["D01"]`) |
| **D14 Gleaner** | 4× `eisen`, 4× `kupfer` | Garantierter Drop von **The Porter** (`OutpostEnemy.cpp`) + automatischer einmaliger Nachzügler-Abgleich in `OutpostQuest.cpp` (ab Porter/`Vorposten`) |
| **D12 Watchbill** | 6× `eisen`, 5× `kupfer`, 2× `munition` | Freigeschaltet nach der **Großen Welle (H7)** + automatischer einmaliger Nachzügler-Abgleich in `OutpostQuest.cpp` (`World.H7.WaveDefeated` / `h7_great_wave` / `Fertig`) |
| **Übrige D02–D30** | Gestaffelt 2–14× `eisen`, 2–12× `kupfer` (+ 1–2× `verband`/`munition` bei Versorgern) | Erst im fertigen Spiel sichtbar und baubar, sobald Modell + Freischaltung vorliegen |

---

## 4. Fehlende 3D-Modelle und Anschlüsse

Im fertigen Spiel gilt strikt: **ohne importiertes 3D-Modell-Paket unter `/Game/Drones/...` ist die Drohne nicht baubar** und es werden niemals Platzhalter-Klötze erzeugt.

| Gruppe | Stand auf `origin/jam/drohnen` & `import_manifest.json` | Was noch fehlt |
| --- | --- | --- |
| **D01 Mote** | Grundmodell vorhanden (`SK_MT_Frame_LOD0` + `Face`/`Antenna`/`Drive`/`Tool` + 5 `AS_MT_*`-Clips) | Austauschbare Tausch-Varianten als eigene SkeletalMesh-Module auf demselben 6-Knochen-Skelett: `F03`, `F09` (`mask`), `A03`, `A06` (`receiver`), `B01`/`B04` (Landegestell-Steckplatz fehlt noch in `Mote.json`!). Außerdem Import auf Bau-PC nach `/Game/Drones/Mote/...`. |
| **D12 Watchbill** | Grundmodell vorhanden (`SK_WB_Frame_LOD0` + `Face`/`Antenna`/`Drive`/`Mount` + 5 `AS_WB_*`-Clips + echte `SK_Patience` an `payload`) | Tausch-Varianten auf dem 28-Knochen-Skelett: `F07` (`brow`), `A07` (`antenna_*`), `R06` (`Drive_*`), `W01`/`W05` (`payload`-Waffenmodelle). Außerdem Import auf Bau-PC nach `/Game/Drones/Watchbill/...`. |
| **D14 Gleaner** | **Fehlt komplett** (kein Export auf `jam/drohnen`) | Komplettes Begleiter-Set im `Watchbill.json`/`Mote.json`-Format: `Frame` (4R, 108 cm, `K03` mit Korb & Greifzange), `Face` (`F03`/`F09`), `Antenna` (`A03`/`A07`), `Drive` (`R07` `bellows`, 4 Stationen), `Side/Cargo` (`L01`/`L08`), 5 Clips (`Hover`/`Bank`/`Brake`/`Takeoff`/`Land`), `SM_GL_Sky`. Solange das fehlt, sperrt das Spiel den Bau von D14 sauber (`DroneModelMissing`). |
| **D02 Telltale, D07 Sextant, D10 Skim, D15 Towline** | Grundmodelle auf `jam/drohnen` vorhanden (`drones.json` bereits verdrahtet) | Tausch-Varianten je Bauplan (und bei D02 die 5 Flugclips `AS_TT_*`), sowie eigenes Begleiter-Verhalten erst nach Berufen/Ausbau. |
| **Übrige 23 Baupläne (D03–D06, D08–D09, D11, D13, D16–D30)** | **Fehlen komplett** (nur Fernformen für D03, D04, D09, D23 in `Sky/`) | Vollständige modulare FBX-Sets + `*.json` + `import_manifest.json`-Einträge (Ziel-Assetpfad: `/Game/Drones/<Name>/SK_<Kurz>_Frame_LOD0`). |

**Anschlussvertrag für kommende Varianten-Meshes:** Sobald ein Tauschteil (z. B. `F03` für Mote) exportiert ist, einfach dessen importierten Pfad in `drones.json` unter `parts[].meshAssetPath` (bzw. bauplanspezifisch unter `model.partMeshPaths`) eintragen — das Spiel lädt es dann automatisch per `SetLeaderPoseComponent(LeaderFrameMesh)`.

---

## 5. Automatisierte Tests

**12 neue Automation-Tests** in `game/Source/Outpost/Tests/OutpostDroneTests.cpp` (Gesamtzahl eindeutiger Automation-Tests im Projekt: **180**):

1. `Outpost.Drones.DataAndCombinationRules` — 30 Baupläne, 100 Teile (inkl. `R01`–`R10`-Antriebe), alle 30 Standardkombinationen valid, Build-Code Roundtrip, alle Sperrgründe (fester Rumpf `K`, Flügel auf Rotorplan, Schubdüse auf Flügelplan, Größenklasse, falsche Reihe, unzulässiges Teil, leerer Pflichtplatz, fehlendes 3D-Modell sperrt `RequestCraftDrone`).
2. `Outpost.Drones.DeviceSlotCraftingAndSaveLoad` — genau 1 Geräteplatz (`EOutpostEquipSlot::Device`), Materialverbrauch, automatisches Anlegen, Wechsel Mote → Gleaner → Laterne, anhaltende Abklingzeit beim Wechsel, Speichern & Neuladen (`SaveToProfile` / `LoadFromProfile` erhält Baupläne + `DroneBuildCode`), HUD-Anzeige (`gadget_drone`).
3. `Outpost.Drones.PeerVisibilityLightSightlineAndDeathParking` — Mitspieler-Replikation (`ApplyReplicatedStateForPeerTest`), max. 1 echtes Licht (Mote = 1, Watchbill = 0), Schulterflug links mit echten `OutpostCharacter`-Kamerawerten (Hüfte & Zielen, klein & groß), Tod -> Parken & Licht aus, Rettungsdrohne bleibt getrennt, Aufstehen -> Weiterflug & Licht an.
4. `Outpost.Drones.GleanerPersonalLootOwnership` — Gleaner sammelt nur eigene nahe Beute, lässt ferne eigene Beute und **fremde Beute** eines Mitspielers unangetastet (auch direkter Fremdzugriff wird mit `LootNotOwnedByPlayer` abgewiesen).
5. `Outpost.Drones.WatchbillEngagedTargetOnly` — Watchbill feuert 0 Schüsse auf unbeteiligte Gegner und 0 Schüsse auf Gegner, die nur ein anderer Spieler bekämpft; feuert erst und ausschließlich auf den vom Besitzer bereits bekämpften Gegner und stoppt sofort beim Tod des Besitzers.
6. `Outpost.Drones.WorkbenchUiConfigAndReadiness` — striktes Laden von `drone_bench_ui.json` (0 unbekannte Felder, 0 Nullwerte, kein LFS-Zeiger, keine gesperrten Bilder, kein `"All (30)"`/`"NO 3D"`/`"3D-Modell"`), 0 Modelle -> Werkbank erscheint gar nicht, Teilbestand -> nur Pläne & Tauschteile mit Modell sichtbar/wählbar/baubar, gesperrte Pläne mit Modell zeigen Fundort.
7. `Outpost.Drones.InteractPriorityQuestsAndCoop` — serverautoritative `E`-Priorität bei Bodkin (allein & im Koop identisch): aktives Questziel gewinnt vor Werkbank; erst ohne Quest/Gespräch öffnet `ClientOpenDroneWorkbench`; bei 0 Modellen öffnet sie gar nicht.
8. `Outpost.Drones.StoryUnlocksPorterH7AndLateJoin` — Mote ab Start, Gleaner garantiert einmalig bei Porter-Tod, Watchbill nach Großer Welle H7 (`Fertig`), sowie einmaliger Nachzügler-Abgleich ohne Duplikate.
9. `Outpost.Drones.CameraClearanceRealOutpostCamera` — prüft Mote (24 cm) & Watchbill (186 cm) gegen die echten `OutpostCharacter`-Kamerakonstanten (`ShoulderOffset=(0,+88,+14)`, `HipArm=310`, `AimArm=165`, `HipFov=90`, `AimFov=62`, `FirstPersonFov=100`, `EyeZOffset=62`): 3rd-Person Hüfte & Zielen, 1st-Person Hüfte & Zielen, steiler Blick `+70°`/`-70°`, enger Raum (`Arm=75 cm`) — stets links und beim Zielen/1P/Steilblick/Engraum vollständig hinter der Kameraebene.
10. `Outpost.Drones.WatchbillWeaponSoulAndScanThrottle` — Spieler trifft Gegner mit echter Waffe (`WeaponId > 0`, 25 Schaden), Watchbill (`WeaponId == 0`) erledigt den Rest und tötet den Gegner -> die Spielerwaffe erhält die Kill-Seele; zusätzlich Prüfung von Watchbills `0,15 s`-Scan-Drossel und `DoesAssetPackageExistCached`.
11. `Outpost.Drones.CraftSecurityLegacySaveAndReconnectDedup` — Bauen weit weg von Bodkin (`NotAtWorkbench`), Bauen am Boden (`PlayerDead`), zu langer Build-Code (> 256 Zeichen), kanonische Normalisierung unsortierter Slots, Laden eines alten Spielstands ohne `"drone"`/`"dronePlans"` (ohne Fallback, `D01` frei), sowie Reconnect/Respawn derselben `PlayerKey` mit streng genau 1 Drohne (keine Doppelgänger).
12. `Outpost.Drones.PlayableFilterUiAutoCloseAndSwappedParts` — `D02 Telltale` (`bImplementedCompanion == false`) bleibt selbst mit simuliertem Modell in Werkbank verborgen und am Server unbaubar; Tod/Gespräch/Ende schließen Werkbank sofort; geschlossene/überdeckte Werkbank lehnt Tasten- und Stick-Eingaben ab; getauschte Teile (`F03` an Mote, `W05` an Watchbill) ändern die aufgelösten Meshes in Werkbank-Vorschau UND bei replizierten Mitspieler-Drohnen.

Zusätzlich scannen `Outpost.JamRules.NoForbiddenDemoWording` jetzt auch `Data/drones.json` und `Data/drone_bench_ui.json`.

---

## 6. Nachbesserung (über `origin/jam/spiel` `b4131087`)

### Runde 1 (über `827ac658`)
- `origin/jam/spiel` `827ac658` eingearbeitet und eigenen Code auf Clang/UE-5.8-Fallen geprüft.
- Koop-Interaktionsfehler in `OutpostQuestController.cpp` behoben; Shipping-/Live-Filterung und Story-Freischaltungen umgesetzt.

### Runde 2 (nach Gegenprüfung von `a0be117`, über `b4131087`)
Alle 9 Funde im Code nachgeprüft, bestätigt und behoben:
1. **Kamera & Sichtfeld (`OutpostCompanionDrone.h/.cpp`):** Echte `OutpostCharacter`-Kamerakonstanten (`ComputeCharacterCameraPose`) übernommen; Drohne schwebt jetzt auf der **linken** Schulterseite (`-YawRight`, entgegen der rechten Schulterkamera `+88 cm`), weicht beim Zielen, in der Ego-Sicht, bei steilem Blick (`|Pitch| > 22°`) und im engen Raum (`ProbeClampedCameraArmLengthCm < 210 cm`) mit vollem Kugelradius hinter die Kameraebene zurück (große Drohnen wie Watchbill weiter hinten und höher).
2. **Nur an der Werkbank bauen (`OutpostInventory.h/.cpp`, `OutpostDroneData.h/.cpp`):** `RequestCraftDrone` prüft serverseitig lebend/stehend (`PlayerDead`), Nähe zu Bodkins Werkbank (`NotAtWorkbench`), Längenbegrenzung (`<= 256` Zeichen) und speichert ausschließlich den aus validierten `CanonicalSelections` erzeugten Build-Code.
3. **Waffenseele bei Watchbill-Kills (`OutpostEnemy.cpp`):** Beide Kill-Seelen-Schleifen (`CompleteDeferredBossDeath` und `ApplyHit`) priorisieren Spielerwaffen (`WeaponId > 0`) strikt vor Begleiterschaden (`WeaponId == 0`).
4. **Last & asynchrones Laden (`OutpostCompanionDrone.*`, `OutpostDroneBench.*`, `OutpostDroneData.*`):** Watchbill scannt höchstens alle `0,15 s` und prüft Sichtlinie erst nach günstigen Vorabchecks (`IsAlive`, `!IsInvulnerable`, `IsAwake`, `HasDamageContributionFrom`, Reichweite); `DoesAssetPackageExistCached` cacht Paketprüfungen; alle Drohnen- und Vorschau-Meshes laden asynchron per `UAssetManager::GetStreamableManager().RequestAsyncLoad` (0 synchrones `LoadObject`).
5. **Nur fertige Drohnen anbieten (`OutpostDroneData.*`, `OutpostDroneBench.*`):** `IsBlueprintPlayableInGame` verlangt im Spiel sowohl installiertes 3D-Modell als auch `bImplementedCompanion == true` (z. B. `D02 Telltale` bleibt verborgen und unbaubar).
6. **Werkbank sauber schließen & Eingaben schützen (`OutpostDroneBench.*`, `OutpostInputRouter.cpp`, `OutpostDeathUi.cpp`, `OutpostConversationUi.cpp`, `OutpostEndingUi.cpp`):** `InitializeDependency<UOutpostDroneBenchSubsystem>()` ergänzt; Tod, Gespräch und Ende schließen die Werkbank sofort (+ Sicherheitsprüfung in `Tick`); `CanBenchReceiveInput()` blockt alle Tasten-, Analog- und Mauseingaben bei geschlossener oder überdeckter Werkbank.
7. **Getauschte Teile sichtbar (`OutpostDroneData.*`, `OutpostDroneBench.*`, `OutpostCompanionDrone.*`):** Gemeinsamer `ResolvePartMeshPathsForConfiguration`-Resolver in Werkbank-Vorschau (`AOutpostDronePreviewStageActor`, neu geladen bei Build-Code-Wechsel) und in replizierten Begleiterdrohnen für alle Mitspieler (`AOutpostCompanionDrone`).
8. **Sauberkeit für den Bau (`OutpostDroneBench.h`, `OutpostCompanionDrone.h/.cpp`):** Test-Felder in `OutpostDroneBench.h` unter `#if !UE_BUILD_SHIPPING`; `UPROPERTY() TMap<TWeakObjectPtr<...>>` durch `UPROPERTY() TArray<TObjectPtr<AOutpostCompanionDrone>> ActiveDrones` + `OwnerPlayerKey`-Bereinigung ersetzt; `SetNetCullDistanceSquared(...)` statt direktem Feldzugriff.
9. **Tests (12 Drohnen-Tests, 180 gesamt):** Alle neuen Anforderungen (echte Kamera, Watchbill-Seele, alter Spielstand, Bauen entfernt/am Boden, Reconnect ohne Doppelgänger, Scan-Drossel/Cache, `D02`-Sperre, Auto-Close/Eingabeschutz, getauschte Teil-Meshes) abgedeckt.

---

## 7. Was erst der echte Bau auf dem Bau-PC zeigen kann

1. **UBT / UHT / MSVC-Kompilierung (Unity & Non-Unity):** Erstes echtes Übersetzen der neuen USTRUCT/UCLASS/RPC-Deklarationen (`OutpostDroneData.*`, `OutpostCompanionDrone.*`, `OutpostDroneBench.*`, `ServerCraftDrone`, `AOutpostCompanionDrone`) und Durchlauf von `Automation RunTests Outpost.Drones`.
2. **Importierte Drohnen-Meshes & Leader-Pose:** Echter Sichtabgleich von `SK_MT_Frame_LOD0` + 4 Folgeteilen (`Mote`) und `SK_WB_Frame_LOD0` + 4 Folgeteilen + echter `SK_Patience` am `payload`-Socket (`Watchbill`) inkl. Animationen `AS_*_Hover`/`Land`, Maßstab und `M_I6`-Materialien.
3. **Sicht- und Lichtprobe im Spiel:** Überprüfung im dunklen Nest und im Wald, dass Mote mit seinem einen echten Licht (`CachedMoteIntensity` / `CachedMoteRadiusCm`) angenehm ausleuchtet, im Zielen (Z2-Visier & Erste-Person-Sicht) wirklich nie im Bild steht und das Lichtbudget stabil bleibt.
4. **On-Demand-3D-Bühne im Werkbank-Fenster:** Live-Prüfung von `AOutpostDronePreviewStageActor` (`USceneCaptureComponent2D`, Kameradistanz `Radius * 3.1f`, Beleuchtung, Drehen/Zoomen per Maus und Controller) mit echten importierten SkeletalMeshes.
5. **Echter Mehrspieler-Test (2 Clients + Dedicated Server):** Sichtbarkeit desselben Begleiters, seiner Tauschteile und des Parkens/Feuerns über echte Netzwerk-Replikation sowie `gitleaks`-freie Integration nach `jam/spiel`.
