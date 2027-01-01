# Übergabe Auftrag 4: Spucker, Hirte und Schütze

**Status Teil 1:** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` (enthält Merge von `origin/jam/quests` Stand `6d45e0e` und `origin/jam/spiel` Stand `dae7ff9` inkl. `678be57` mit effektiven Bosswerten, Wellenziel-Hängererkennung, `spitter`/`shepherd`, Kampfsperre, Abschussseele, Beute, `ReducedEffects` und `Sights`).

## Teil 1 (abgeschlossen und gepusht): Angriffe als Daten, Spucker & 5. datengetriebene Form

### 1. Neue und geänderte Dateien

- **`game/Content/Data/attacks.json`** (neu): Rein datengetriebene Angriffsdefinitionen für alle vier Grundformen:
  - `spitter_acid_pool` (**Kreis**, Bodenwarnung `1.15 s`, Radius `230 cm`, Schaden `16`)
  - `shooter_rifle_shot` (**Linie**, Ankündigung `1.05 s`, Länge `2600 cm`, Halbbreite `65 cm`, `requireLineOfSight: true`, Schaden `20`)
  - `shepherd_staff_wave` (**Kegel**, Bodenwarnung `1.05 s`, Radius `650 cm`, Halbwinkel `32°`, Schaden `14`)
  - `caustic_ring_burst` (**Ring**, Bodenwarnung `1.25 s`, Innenradius `310 cm` sicher, Außenradius `680 cm`, Schaden `20`)
  - `caustic_cone_spray` (**Kegel**, Bodenwarnung `1.10 s`, Radius `740 cm`, Halbwinkel `35°`, Schaden `18`)
- **`game/Source/Outpost/OutpostAttack.h` / `OutpostAttack.cpp`** (neu):
  - `EOutpostAttackShape` (`Circle`, `Cone`, `Line`, `Ring`), `FOutpostAttackDef`, `FOutpostAttackFile`, `FOutpostAttackAnnouncement`.
  - `OutpostAttackRules`: reine, direkt testbare Geometrie- (inkl. vertikaler Ebenen-Trennung für Galerie/Hof), Warnzeit- (`>= 1.0 s` für Bodenangriffe), Client-Trefferentscheidungs- (kein Treffer bei sichtbarem Ausweichen oder aktiver Ausweichrolle `IsDodging()`) und grobe Server-Plausibilitätsregeln (Zeitfenster für 150 ms+ Verzögerung, Duplikat-Schutz, max. Drift `550 cm`, optionale Sichtlinie).
  - `AOutpostAttackRelay`: einzelner immer relevanter Welt-Relay-Actor für zuverlässige Multicast-Ankündigungen mit `ImpactServerTime` (`AGameStateBase::GetServerWorldTimeSeconds()`), ohne Actor-Kanal pro Angriff.
  - `AOutpostAttackClientProxy`: nur-Eigentümer-Proxy je `APlayerController` (über `FGameModeEvents::OnGameModePostLoginEvent` gespawnt, ohne `OutpostCharacter.*` oder `OutpostGameMode.*` anzufassen) für `ServerReportAttackHit`.
  - `AOutpostAttackTelegraphVisual`: lokaler, nicht replizierter Visual-Pool aus vorhandenen `/Engine/BasicShapes/*` (ohne neue Assets, komplett abgeschaltet auf `NM_DedicatedServer`), zeigt Füllfortschritt bis zum Einschlag.
  - `UOutpostAttackSubsystem` (`UTickableWorldSubsystem`): verwaltet Ankündigung, Client-Auswertung zum exakten `ImpactServerTime`, grobe Serverprüfung und Schadensweitergabe (`TakeDamage` + Übergangsbrücke zu `ServerBitten`).
- **`game/Source/Outpost/OutpostData.h` / `OutpostData.cpp`**: lädt zusätzlich `attacks.json`, bietet `FindAttack(Id)` und `FindEnemyIndex(Id)`, erweitert `FOutpostEnemyDef` um strikt JSON-gemappte Verhaltens- und Umrissfelder (`Role`, `VisualStyle`, `AccentColor`, `Attacks`, `PreferredMinRange`, `PreferredMaxRange`, `UsesCover`, `ShotsBeforeReposition`, `CanRevive`, `ReviveRange`, `ReviveSeconds`, `ReviveCooldown`, `HasWeakspotAccessory`, `AccessoryHealth`, `FlankWeight`, `DismemberDamage`). `FOutpostSightDef`/`Sights` aus `jam/spiel` vollständig erhalten.
- **`game/Content/Data/enemies.json`**: bestehende Werte von `runner` (`speed: 616`) und `runner_old` (`speed: 473`) unverändert belassen; `spitter` (Spucker), `shepherd` (Hirte), `shooter` (Schütze) und als **5. Form rein aus Daten ohne C++** `spitter_caustic` („Ätzspucker“ mit `visualStyle: "beetle_spores"`, zerstörbaren Sporenpods als Schwachstelle sowie Ring- und Kegel-Angriff) vollständig gepflegt.
- **`game/Source/Outpost/OutpostEnemyRules.h`**: reine Abstands- (`EvaluateStandoffMove`) und datengetriebene Angriffs-Auswahlregeln (`CanUseDataAttack`).
- **`game/Source/Outpost/OutpostEnemy.h` / `OutpostEnemy.cpp`**: minimal und gekapselt in eigenen Funktionen (`ConfigureVisualSilhouette`, `SelectReadyDataAttack`, `TriggerDataAttack`, `ThinkDataDrivenRanged`); 2 optionale Zusatzteile (`AccessoryPart = 9` als Schwachstelle, `GearPart = 10` für Stab/Gewehr) ohne `PartCount >= 16` zu sprengen. Alle Quest- und Inventar-Hooks (`GetEffective*`, Wellenziel-Hängererkennung, `InventoryDamageContributors`, Kampfsperre `NotifyCombatActivity()`, Abschussseele, persönliche Beute, `OutpostShapes::ReducedEffects()`) erhalten.
- **`game/Source/Outpost/Tests/OutpostAttackTests.cpp`** (neu):
  - `Outpost.Attack.DataAndShapes` (strikte JSON-Prüfung `attacks.json`, alle 4 Grundformen, Warnzeit >= 1,0 s, Geometrie inkl. Ring-Innenkern und vertikaler Trennung, Querverweis `enemies.json` -> `attacks.json`).
  - `Outpost.Attack.Lag150msDodgeAndValidation` (sichtbar ausgewichen bei 150 ms trifft nicht, Ausweichrolle trifft nicht, gültiger 150-ms-Treffer wird angenommen, Duplikate/Spoofs/Drift/Zeitfenster abgelehnt, Sichtlinie bei Linie).
  - `Outpost.Attack.SpitterAndDataOnlyFifthForm` (Spucker-Abstandsverhalten + Kreis-Bodenangriff >= 1 s + realer Spielerschaden; Nachweis der 5. Form `spitter_caustic` rein aus Daten ohne C++-Sonderbehandlung).

### 2. Bordmittel-Entscheidung (UE 5.9.0-release geprüft)

Vollständig in `_bmad-output/technik/auftraege.md` (Abschnitt 4) dokumentiert:
- **Genutzt:** `NavigationSystem` (`ARecastNavMesh`), `UTickableWorldSubsystem`/`UGameInstanceSubsystem`, `AGameStateBase::GetServerWorldTimeSeconds()`, `FGameModeEvents`, `AActor::TakeDamage`/`FDamageEvent`, `FJsonObjectConverter`. Keine neuen Plugins (`Outpost.uproject` unverändert), keine neuen Module (`Outpost.Build.cs` unverändert).
- **Verworfen:** StateTree (Plugin, 3 Folge-Plugins, Binär-Assets), Smart Objects (Plugin, 5 Folge-Plugins inkl. GAS, statische Map-Assets), EQS (`AIModule`, verlangt `UEnvQuery`/`AAIController`, globales `0.003 s`-Budget staut bei 300 Gegnern), Gameplay Tasks (UObject/GC-Overhead je aktivem Task bei 300 Gegnern).

### 3. Einzeln auf `github.com/UnrealEngine/UnrealEngine` (Tag `5.9.0-release`) geprüfte Dateien

- `Engine/Plugins/Runtime/StateTree/StateTree.uplugin`
- `Engine/Plugins/Runtime/SmartObjects/SmartObjects.uplugin`
- `Engine/Source/Runtime/AIModule/AIModule.Build.cs`
- `Engine/Source/Runtime/AIModule/Classes/EnvironmentQuery/EnvQueryManager.h`
- `Engine/Source/Runtime/GameplayTasks/GameplayTasks.Build.cs`
- `Engine/Source/Runtime/Engine/Classes/Engine/DamageEvents.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/Actor.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameStateBase.h`
- `Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h`
- `Engine/Source/Runtime/Engine/Public/Subsystems/WorldSubsystem.h`
- `Engine/Source/Runtime/Engine/Classes/Engine/NetSerialization.h`
- `Engine/Source/Runtime/JsonUtilities/Public/JsonObjectConverter.h`
- `Engine/Source/Runtime/JsonUtilities/Private/JsonObjectConverter.cpp`

### 4. Offene Wünsche für nicht angefasste Dateien (`OutpostCharacter.*`)

`OutpostCharacter.*` wurde gemäß Vorgabe nicht geändert. Für den Vollausbau werden dort zwei kleine Anschlüsse gewünscht (die Übergangsbrücke über `ServerBitten` funktioniert für lebende Angreifer mit Sichtlinie bereits heute):

1. **`AOutpostCharacter::TakeDamage` überschreiben:** Schaden aus `UOutpostAttackSubsystem` direkt von `Health` abziehen, `HurtTime` setzen, `ClientHurt()` auslösen und bei `Health <= 0` `Respawn` planen — damit auch Bodenangriffe eines bereits gestorbenen Spuckers oder Angriffe mit abweichendem Einzelangriffsschaden ohne `ServerBitten`-Brücke wirken.
2. **Schüsse auf liegende Gefallene (`OutpostCharacter.cpp::ServerShoot_Implementation`):** für Teil 2 (Hirte/Zerlegen) bei `!Enemy->IsAlive() && Enemy->CanBeDismembered()` den Treffer an `Enemy->ApplyCorpseDamage(...)` weiterreichen, damit Spieler Gefallene aktiv am Boden zerlegen können (zusätzlich zur automatischen Zerlegung durch Overkill/Teilschaden).

---

## Teil 2 (folgt als nächster Push): Hirte, Schütze und Gruppenverhalten

- Hirte: Stab, goldener Wiederbelebungsstrahl, Bernsteinkapsel über der Schulter als Schwachstelle, Wiederbelebung nicht-zerlegter Gefallener, Abbruch/Dauersperre bei zerstörter Kapsel, Zerlegte stehen nie auf.
- Schütze: Deckung suchen/nutzen (`UOutpostGrayboxData` + Weltgeometrie), Stellungswechsel nach Schussserie, klar angekündigte Linien-Schüsse.
- Gruppenverhalten: Angreifer-Obergrenze über alle Rollen, Flankieren/Umgehen statt Einreihen, Schleichen & Schussverrat.
- Vollständige Tests für alle Abnahmekriterien.
