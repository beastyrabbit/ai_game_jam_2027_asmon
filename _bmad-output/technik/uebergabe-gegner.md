# Übergabe Auftrag 4: Spucker, Hirte und Schütze

**Status (Teil 1 + Teil 2 vollständig):** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — enthält alle Zusammenführungen mit `origin/jam/quests` (Stand `cf782f4`) und `origin/jam/spiel` (Stand `3680ad6`): effektive Bosswerte (`GetEffectiveScale`, `GetEffectiveSpeed`, `GetEffectiveAttackDamage`, `GetEffectiveAttackRange`), Wellenziel-Hängererkennung, `QuestDamageContributors` + `GetSoulValue()`, pro-Waffe-Abschussseele (`DamageByPlayerAndWeapon` / `NotifyEnemyKilledWithWeapon`), Kampfsperre (`NotifyCombatActivity`), persönliche Beute, `OutpostShapes::ReducedEffects()`, `FOutpostSightDef`/`Sights` und `AOutpostCharacter::NoticeRadius()`.

---

## Teil 1 (Commit `380270f`): Angriffe als Daten, Spucker & 5. datengetriebene Form

- **`game/Content/Data/attacks.json`** (neu): alle vier Grundformen rein aus Daten:
  - `spitter_acid_pool` (**Kreis**, Bodenwarnung `1.15 s`, Radius `230 cm`, Schaden `16`)
  - `shooter_rifle_shot` (**Linie**, Ankündigung `1.05 s`, Länge `2600 cm`, Halbbreite `65 cm`, `requireLineOfSight: true`, Schaden `20`)
  - `shepherd_staff_wave` (**Kegel**, Bodenwarnung `1.05 s`, Radius `650 cm`, Halbwinkel `32°`, Schaden `14`)
  - `caustic_ring_burst` (**Ring**, Bodenwarnung `1.25 s`, sicherer Innenradius `310 cm`, Außenradius `680 cm`, Schaden `20`)
  - `caustic_cone_spray` (**Kegel**, Bodenwarnung `1.10 s`, Radius `740 cm`, Halbwinkel `35°`, Schaden `18`)
- **`game/Source/Outpost/OutpostAttack.h` / `OutpostAttack.cpp`** (neu):
  - `OutpostAttackRules`: Geometrie für Kreis, Kegel, Linie, Ring (inkl. vertikaler Ebenentrennung), Warnzeit-Untergrenze `>= 1.0 s` für Bodenangriffe, Client-Trefferentscheidung (kein Treffer bei sichtbarem Ausweichen oder aktiver Ausweichrolle `IsDodging()`) und grobe Server-Prüfung (Zeitfenster für 150 ms+ Latenz, Duplikatschutz, max. Drift `550 cm`, optionale Sichtlinie).
  - `AOutpostAttackRelay` (einzelner immer relevanter Welt-Relay-Actor mit `ImpactServerTime` über `AGameStateBase::GetServerWorldTimeSeconds()`), `AOutpostAttackClientProxy` (nur-Eigentümer-Proxy per `FGameModeEvents::OnGameModePostLoginEvent`, ohne `OutpostCharacter.*` anzufassen), `AOutpostAttackTelegraphVisual` (lokaler Visual-Pool aus BasicShapes, abgeschaltet auf `NM_DedicatedServer`), `UOutpostAttackSubsystem` (`UTickableWorldSubsystem`).
- **`game/Source/Outpost/OutpostData.h` / `OutpostData.cpp`**: lädt `attacks.json`, erweitert `FOutpostEnemyDef` strikt 1:1 zu `enemies.json`, `FOutpostSightDef`/`Sights` erhalten.
- **`game/Content/Data/enemies.json`**: Werte von `runner` (`speed: 616`) und `runner_old` (`speed: 473`) unverändert belassen; `spitter`, `shepherd`, `shooter` und als **5. Form rein aus Daten ohne C++** `spitter_caustic` („Ätzspucker“ mit `visualStyle: "beetle_spores"`, zerstörbaren Sporenpods als Schwachstelle sowie Ring- und Kegel-Angriff) vollständig gepflegt.
- **`game/Source/Outpost/Tests/OutpostAttackTests.cpp`**:
  - `Outpost.Attack.DataAndShapes`
  - `Outpost.Attack.Lag150msDodgeAndValidation`
  - `Outpost.Attack.SpitterAndDataOnlyFifthForm`

---

## Teil 2: Hirte, Schütze und Gruppenverhalten

- **Hirte (`shepherd`, `ThinkShepherd`, `UpdateShepherdBeamVisual`, `ReviveFromShepherd`, `ApplyCorpseDamage`, `DismemberCorpse`):**
  - Aufrechter Platzhalter-Umriss (`humanoid_staff`) mit **Stab** (`GearPart`), **Schlauch** (`ReviveHoseMesh`), pulsierendem **goldenem Energiestrahl** (`ReviveBeamMesh`) von der Stabspitze zum Ziel und der **einen Bernsteinkapsel über der rechten Schulter** (`AccessoryPart = 9`) als zerstörbarer Schwachstelle (`IsWeakspot(AccessoryPart) == true`).
  - Holt nicht-zerlegte Gefallene in `ReviveRange` (`1500 cm`, Kanaldauer `2.8 s`, Abklingzeit `5.5 s`) über den gemeinsamen `FallenEnemies`-Frame-Cache zurück (verbraucht während des Kanalisierens keinen Angreifer-Slot; wiederbelebte Gegner gewähren bei erneutem Tod keine doppelten Quest-/Seelen-/Beute-Belohnungen).
  - Wird die Bernsteinkapsel zerschossen, bricht ein laufender Vorgang sofort ab (`CancelReviveChannel`, extra Zucken `0.45 s`), der Strahl verschwindet und der Hirte kann niemanden mehr wiederbeleben (`IsReviveCapsuleIntact() == false`, `CanReviveNow() == false`); er wehrt sich dann mit seiner Stabwelle (`shepherd_staff_wave`).
  - **Zerlegte stehen nie auf:** Übermäßiger Todesschaden (`Overkill >= DismemberDamage`), `>= 3` abgeschossene Teile oder Nachtreffer auf liegende Körper (`ApplyCorpseDamage` / `DismemberCorpse`) setzen `State.bDismembered = true` (Teile zerplatzen sichtbar). `CanBeRevived()` und `ReviveFromShepherd()` lehnen zerlegte Körper hart ab; ein laufender Kanal auf einen frisch zerlegten Körper bricht sofort ab.
- **Schütze (`shooter`, `FindBestCoverSpot`, `ThinkShooter`):**
  - Aufrechter Platzhalter-Umriss (`humanoid_rifle`) mit langem Gewehr (`GearPart`).
  - Bewertet echte Deckungsblöcke aus `UOutpostGrayboxData::Boxes()` (`kind == "cover"`) sowie NavMesh-Ringproben (`ScoreCoverSpot`: Sichtblockade in Deckung + seitliche Schusslinie beim Vorbeugen + Abstandsbereich `1100..2300 cm`).
  - Wartet kurz in Deckung, lugt zum Schuss hervor, kündigt jeden Schuss `1.05 s` vorher als **Linien**-Angriff (`shooter_rifle_shot`, Bodenstreifen + erhöhter Zielstrahl + Mündungsblitz/Knall) an und **wechselt nach `3` Schüssen (`ShotsBeforeReposition`) zwingend die Stellung** auf einen mindestens `450 cm` entfernten Punkt (`MinShooterRepositionDistanceCm`).
- **Gruppenverhalten (`OutpostEnemyRules.h`, `FollowNavPathTo`, `ComputeFlankGoal`, `Think`):**
  - **Begrenzte Angreiferzahl je Spieler (`outpost.MaxAttackersPerPlayer`, Standard `5`):** gilt über alle Rollen (Läufer, Spucker, Schütze, Hirten-Selbstverteidigung); überzählige Gegner warten/umkreisen im Abstand statt gleichzeitig anzugreifen.
  - **Umgehen statt Einreihen:** `ComputeFlankApproachPoint` fächert Verfolger auf gleicher Ebene über deterministische linke/rechte Flankenwinkel (`±32°..±78° * FlankWeight`) auf (mit NavMesh-Projektion; Rampen/Galerie/Wurzelschacht bleiben ungestört); `ComputeCongaAvoidanceVector` lenkt hinterherlaufende Gegner seitlich an vorauslaufenden Verbündeten vorbei.
  - **Schleichen & Schussverrat:** Zielwahl nutzt direkt `AOutpostCharacter::NoticeRadius()` (`500 cm` liegend, `1100 cm` geduckt, `7000 cm` stehend oder nach Schuss).
- **Neue Tests in `game/Source/Outpost/Tests/OutpostEnemyCombatTests.cpp`:**
  - `Outpost.AI.ShepherdCapsuleAndDismember` (Hirte belebt intakten Läufer wieder, Hirte ohne Kapsel belebt niemanden, Zerlegte durch Overkill oder `ApplyCorpseDamage` stehen nie auf).
  - `Outpost.AI.ShooterCoverAndReposition` (Deckungsbewertung, Stellungswechsel-Regel, Live-Linien-Ankündigung >= 1 s und Stellungswechsel nach Schussserie).
  - `Outpost.AI.GroupCapFlankingAndStealth` (Flanken-Auffächerung, Anti-Einreihen-Ausweichen, `NoticeRadius()`-Schleichen & Schussverrat, Live-Angreifer-Obergrenze mit 10 gemischten Gegnern).

---

## Bordmittel-Entscheidung (geprüft an UE `5.9.0-release`)

Vollständig mit Beleg in `_bmad-output/technik/auftraege.md` (Abschnitt 4):
- **Genutzt:** `NavigationSystem` (`ARecastNavMesh`), `UTickableWorldSubsystem`/`UGameInstanceSubsystem`, `AGameStateBase::GetServerWorldTimeSeconds()`, `FGameModeEvents`, `AActor::TakeDamage`/`FDamageEvent`, `FJsonObjectConverter`, vorhandene BasicShapes. Keine neuen Plugins (`Outpost.uproject` unverändert), keine neuen Module (`Outpost.Build.cs` unverändert).
- **Verworfen:** StateTree (Plugin, 3 Folge-Plugins, Binär-Assets), Smart Objects (Plugin, 5 Folge-Plugins inkl. GAS, gebackene Map-Assets), EQS (`AIModule`, `UEnvQuery` + `AAIController`, globales `0.003 s`-Budget staut bei 300 Gegnern), Gameplay Tasks (UObject/GC-Last pro aktivem Task bei 300 Gegnern).

### Geprüfte UE-5.9.0-Quelldateien (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`)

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

---

## Offene Wünsche für nicht angefasste Dateien (`OutpostCharacter.*`)

Alle gesperrten Dateien (`OutpostCharacter.*`, `OutpostMovement.*`, `OutpostQuest.*`, `OutpostDialog.*`, `OutpostMenu.*`, `OutpostSettings.*`, `OutpostInventory.*`, `OutpostSave.*`, `OutpostSession.*`, `OutpostLift.*`, `OutpostEvents.*`) blieben unberührt (abgesehen von unveränderten Merge-Inhalten aus `origin/jam/quests` und `origin/jam/spiel`). Gewünschte kleine Anschlüsse für `OutpostCharacter.*` (Thread Technik):

1. **`AOutpostCharacter::TakeDamage` überschreiben:** Schaden aus `UOutpostAttackSubsystem` direkt von `Health` abziehen, `HurtTime` setzen, `ClientHurt()` auslösen und bei `Health <= 0` `Respawn` planen — dann wirken Bodenangriffe auch dann, wenn der Spucker nach dem Abschuss schon gestorben ist oder mehrere Angriffe unterschiedliche Schadenswerte haben (Übergangsbrücke über `ServerBitten` funktioniert bereits heute).
2. **Schüsse auf liegende Gefallene (`OutpostCharacter.cpp::ServerShoot_Implementation`):** Wenn `Enemy && !Enemy->IsAlive() && Enemy->GetGeneration() == EnemyGeneration && Enemy->CanBeDismembered()`, den Schuss nach Plausibilitätsprüfung an `Enemy->ApplyCorpseDamage(Def.Damage, Direction)` weiterleiten, damit Spieler Gefallene gezielt am Boden zerlegen können (zusätzlich zur automatischen Overkill-/Teilschaden-Zerlegung).
3. **`ServerBitten` auf `GetEffectiveAttackDamage()` / `GetEffectiveAttackRange()` umstellen** (bereits aus `uebergabe-quests.md` vorgemerkt).
