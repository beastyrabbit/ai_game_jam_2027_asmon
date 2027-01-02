# Übergabe Auftrag D1: Eigene Drohnen (`jam/drohnen-code`)

Stand: **2. Januar 2027**, Branch `jam/drohnen-code` (eingearbeiteter Stand `origin/jam/spiel` `827ac658`). Statisch geprüft (Klammer-Lexer, Enums/Typen, JSON, Includes, Clang/UE-5.8-Fallenprüfung, `gitleaks`: 0 Funde), **noch nicht auf dem Bau-PC kompiliert oder im Editor/Spiel gelaufen**.

---

## 1. Wiederverwendete Teile & neue Dateien

### Mitbenutzte bestehende Systeme (nur kleine Anschlüsse)
- **`OutpostItems.h` / `OutpostInventory.*` / `items.json`:** 30 neue `Device`-Gegenstände (`drone_d01_mote` bis `drone_d30_night_ferry`, `visualId` 321–350), optionales `DroneBuildCode`-Feld an `FOutpostItemInstance`, replizierte `UnlockedDroneBlueprints` (`COND_OwnerOnly`, im Snapshot gespeichert), serverautoritativer Bau `RequestCraftDrone` / `ServerCraftDrone`, sowie `ServerClaimPersonalLootByDrone` für Gleaner.
- **`OutpostEnemy.h/.cpp`:** Reine Leseabfrage `HasDamageContributionFrom(const AOutpostCharacter*)` für Watchbills Zielregel (keine Änderung an KI/Schaden).
- **`OutpostRescue.*`:** Unverändert genutzt für `IsDowned()` / Tod & Aufstehen; Begleiterdrohne bleibt strikt getrennt von `AOutpostRescueDrone` und trägt `OutpostEnemyRules::RescueDroneTag`.
- **`OutpostAmbientDrones.*`:** Unverändert (Kulissenverkehr bleibt getrennt; `drones.json` referenziert dieselben `/Game/Drones/...`-Pfade aus `import_manifest.json`).
- **`OutpostHud.h/.cpp`:** Kleiner Anschluss im bestehenden Geräteplatz (`G`) von „Linie“ (`gadget_drone`-Vektoricon, Weiterleitung von `TriggerDevice()` an `UOutpostCompanionDroneSubsystem`).
- **`OutpostMenu.h/.cpp`, `OutpostInputRouter.h/.cpp`, `OutpostQuestController.h/.cpp`:** Fokus-Schicht `EOutpostUiLayer::DroneBench` (Esc-Kette, Eingabesperre/Reset) und serverseitig priorisierter `E`-Zugriff bei Bodkin (`ClientOpenDroneWorkbench` erst nach Leiter, Gespräch, Questziel und Boss-Munitionskiste — identisch allein und im Koop).
- **`OutpostQuest.cpp` & `OutpostEnemy.cpp`:** Garantierte Freischaltung von `D14` (Gleaner) beim Tod von The Porter sowie Nachzügler-/Fortschritts-Sync in `SyncCharacterQuestBuffs()` (`D01` Mote ab Start, `D14` Gleaner ab Porter/`Vorposten`, `D12` Watchbill ab Großer Welle `H7`/`Fertig`, jeweils streng einmalig je Spieler).
- **`OutpostCharacterAnim.*`, `OutpostTraffic.*`, Waffenlogik in `OutpostCharacter.*`, `OutpostScene.*`:** **Unberührt.**

### Neue eigene Dateien
- `game/Content/Data/drones.json` — alle 30 Baupläne (`D01`–`D30`), alle 100 modularen Teile (`F01`–`T10`, inkl. propellerloser Antriebe `R01`–`R10` aus `antriebe.md`), Originalzutaten, vorläufige Materialkosten, Modell-/Animations-/Socket-Pfade.
- `game/Content/Data/drone_bench_ui.json` — Layout, Farben (aus dem freigegebenen Waffenumbau `inventory_ui.json`), DE/EN-Texte, Bühne `Data/Inventory/buehne.jpg` (keine gesperrten Testbilder).
- `game/Source/Outpost/OutpostDroneData.h/.cpp` — `UOutpostDroneDatabase` (`UGameInstanceSubsystem`) und `OutpostDroneRules` (Build-Code, vollständige Kombinations-/Masse-/Hub-80%-/Schwerpunkt-/Flügel-/Bauch-/Größenklassen-/Modell-Prüfung mit DE/EN-Sperrgründen).
- `game/Source/Outpost/OutpostCompanionDrone.h/.cpp` — replizierter `AOutpostCompanionDrone`, `UOutpostCompanionDroneSubsystem` (`UTickableWorldSubsystem`) und `OutpostCompanionDroneRules` (Schulterflug außerhalb Visier/Kamera, 0 Kollision/Kugelfang, Parken bei Tod/Wiederaufstehen, Mote/Gleaner/Watchbill, max. 1 echtes Licht je Drohne, anhaltende Pause beim Gerätewechsel).
- `game/Source/Outpost/OutpostDroneBench.h/.cpp` — `UOutpostDroneBenchSubsystem`, `AOutpostDronePreviewStageActor` (On-Demand-3D-Vorschau, 0 GPU-Kosten im geschlossenen Zustand), `SOutpostDroneBenchWidget` (reines Slate, ZOrder 37, Konsole `outpost.DroneBench` + `E` bei Bodkin).
- `game/Source/Outpost/Tests/OutpostDroneTests.cpp` — 6 neue Automation-Tests (`Outpost.Drones.*`), plus Eintrag von `drones.json` und `drone_bench_ui.json` im No-„Demo“-Test (`OutpostQuestUiTests.cpp`).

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

**8 neue Automation-Tests** in `game/Source/Outpost/Tests/OutpostDroneTests.cpp` (Gesamtzahl eindeutiger Automation-Tests im Projekt: **176**):

1. `Outpost.Drones.DataAndCombinationRules` — 30 Baupläne, 100 Teile (inkl. `R01`–`R10`-Antriebe), alle 30 Standardkombinationen valid, Build-Code Roundtrip, alle Sperrgründe (fester Rumpf `K`, Flügel auf Rotorplan, Schubdüse auf Flügelplan, Größenklasse, falsche Reihe, unzulässiges Teil, leerer Pflichtplatz, fehlendes 3D-Modell sperrt `RequestCraftDrone`).
2. `Outpost.Drones.DeviceSlotCraftingAndSaveLoad` — genau 1 Geräteplatz (`EOutpostEquipSlot::Device`), Materialverbrauch, automatisches Anlegen, Wechsel Mote → Gleaner → Laterne, anhaltende Abklingzeit beim Wechsel, Speichern & Neuladen (`SaveToProfile` / `LoadFromProfile` erhält Baupläne + `DroneBuildCode`), HUD-Anzeige (`gadget_drone`).
3. `Outpost.Drones.PeerVisibilityLightSightlineAndDeathParking` — Mitspieler-Replikation (`ApplyReplicatedStateForPeerTest`), max. 1 echtes Licht (Mote = 1, Watchbill = 0), Schulterflug außerhalb Kamera/Visier (Hüfte & Zielen, klein & groß), Tod -> Parken & Licht aus, Rettungsdrohne bleibt getrennt, Aufstehen -> Weiterflug & Licht an.
4. `Outpost.Drones.GleanerPersonalLootOwnership` — Gleaner sammelt nur eigene nahe Beute, lässt ferne eigene Beute und **fremde Beute** eines Mitspielers unangetastet (auch direkter Fremdzugriff wird mit `LootNotOwnedByPlayer` abgewiesen).
5. `Outpost.Drones.WatchbillEngagedTargetOnly` — Watchbill feuert 0 Schüsse auf unbeteiligte Gegner und 0 Schüsse auf Gegner, die nur ein anderer Spieler bekämpft; feuert erst und ausschließlich auf den vom Besitzer bereits bekämpften Gegner und stoppt sofort beim Tod des Besitzers.
6. `Outpost.Drones.WorkbenchUiConfigAndReadiness` — striktes Laden von `drone_bench_ui.json` (0 unbekannte Felder, 0 Nullwerte, kein LFS-Zeiger, keine gesperrten Bilder, kein `"All (30)"`/`"NO 3D"`/`"3D-Modell"`), 0 Modelle -> Werkbank erscheint gar nicht, Teilbestand -> nur Pläne & Tauschteile mit Modell sichtbar/wählbar/baubar, gesperrte Pläne mit Modell zeigen Fundort.
7. `Outpost.Drones.InteractPriorityQuestsAndCoop` — serverautoritative `E`-Priorität bei Bodkin (allein & im Koop identisch): aktives Questziel gewinnt vor Werkbank; erst ohne Quest/Gespräch öffnet `ClientOpenDroneWorkbench`; bei 0 Modellen öffnet sie gar nicht.
8. `Outpost.Drones.StoryUnlocksPorterH7AndLateJoin` — Mote ab Start, Gleaner garantiert einmalig bei Porter-Tod, Watchbill nach Großer Welle H7 (`Fertig`), sowie einmaliger Nachzügler-Abgleich ohne Duplikate.

Zusätzlich scannen `Outpost.JamRules.NoForbiddenDemoWording` jetzt auch `Data/drones.json` und `Data/drone_bench_ui.json`.

---

## 6. Nachbesserung (über `origin/jam/spiel` `827ac658`)

- `origin/jam/spiel` `827ac658` (5 Clang/UE-5.8-Probebau-Korrekturen) eingearbeitet und eigenen Code geprüft (`::IsValid(Ptr.Get())` statt `IsValid(TObjectPtr)`, keine `*_Implementation` im Header, kein `OutpostPlayerState.h`, keine verschachtelten `/*` in Blockkommentaren, keine unerreichbaren `++It`-Schleifen).
- Koop-Interaktionsfehler in `OutpostQuestController.cpp` behoben: kein vorgezogenes lokales Werkbank-Öffnen auf dem Client mehr; Server prüft Leiter -> Gespräch -> Quest -> Boss-Munitionskiste -> Werkbank (`ClientOpenDroneWorkbench`).
- Shipping-/Live-Filterung für Baupläne und Tauschteile umgesetzt: nur Inhalte mit vorhandenem 3D-Modell erscheinen; 0 Modelle -> Werkbank bleibt vollständig verborgen; vollständiger 30er-Katalog nur außerhalb von Shipping (`outpost.DroneBenchShowAll 1`).
- Story-Freischaltungen (Mote ab Start, Gleaner von The Porter, Watchbill nach H7) inklusive einmaliger Nachzügler-Vergabe umgesetzt und getestet.

---

## 7. Was erst der echte Bau auf dem Bau-PC zeigen kann

1. **UBT / UHT / MSVC-Kompilierung (Unity & Non-Unity):** Erstes echtes Übersetzen der neuen USTRUCT/UCLASS/RPC-Deklarationen (`OutpostDroneData.*`, `OutpostCompanionDrone.*`, `OutpostDroneBench.*`, `ServerCraftDrone`, `AOutpostCompanionDrone`) und Durchlauf von `Automation RunTests Outpost.Drones`.
2. **Importierte Drohnen-Meshes & Leader-Pose:** Echter Sichtabgleich von `SK_MT_Frame_LOD0` + 4 Folgeteilen (`Mote`) und `SK_WB_Frame_LOD0` + 4 Folgeteilen + echter `SK_Patience` am `payload`-Socket (`Watchbill`) inkl. Animationen `AS_*_Hover`/`Land`, Maßstab und `M_I6`-Materialien.
3. **Sicht- und Lichtprobe im Spiel:** Überprüfung im dunklen Nest und im Wald, dass Mote mit seinem einen echten Licht (`CachedMoteIntensity` / `CachedMoteRadiusCm`) angenehm ausleuchtet, im Zielen (Z2-Visier & Erste-Person-Sicht) wirklich nie im Bild steht und das Lichtbudget stabil bleibt.
4. **On-Demand-3D-Bühne im Werkbank-Fenster:** Live-Prüfung von `AOutpostDronePreviewStageActor` (`USceneCaptureComponent2D`, Kameradistanz `Radius * 3.1f`, Beleuchtung, Drehen/Zoomen per Maus und Controller) mit echten importierten SkeletalMeshes.
5. **Echter Mehrspieler-Test (2 Clients + Dedicated Server):** Sichtbarkeit desselben Begleiters, seiner Tauschteile und des Parkens/Feuerns über echte Netzwerk-Replikation sowie `gitleaks`-freie Integration nach `jam/spiel`.
