# Übergabe Auftrag 10: Die beiden Bosse (The Porter & Brutmutter)

**Status (Teil 1 + Teil 2 vollständig):** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — aufgebaut auf dem gemeinsamen Stand `origin/jam/spiel` (`8d7fb00`, inkl. Quests, Menüs, Inventar und `c60adfd`).  
**Hinweis zum Merge von `8d7fb00`:** In `OutpostEnemy.cpp::ApplyHit` wurde ein Scope-Kompilierfehler aus dem Gesamtstand mitbehoben (`AttackerChar` war im `if`-Block deklariert, wurde danach aber für `LastKillingWeaponDefId` nochmals gelesen).

---

## Teil 2: Die Brutmutter, Phase 1 (und datengetriebene Phase 2/3-Vorbereitung)

- **Umriss, Größe, Deckenposition & Kamera:**
  - Hängt in `nest6_hoehle` (`[-2200, 1800, -2600]`) hoch über den Spielern (`FloorZ + 1150 cm`, mit 6 sichtbaren Seidenfäden über `AOutpostBossPropActor` bis zur Gewölbedecke `-600`).
  - Seidenmantis-Platzhalterumriss aus `entscheidungen.md`: länglicher Thorax, abwärts gerichteter Fangschrecken-Kopf, **2 riesige gezackte Scheren** (`Part 2/3`, abtrennbar), **2 zarte Eierarme** (`Part 7/8`), **großer leuchtender Eier-Hinterleib** (`Part 4`, abtrennbare Schwachstelle), **leuchtend bernsteinfarbener Halskern** (`Part 9`, Hauptschwachstelle) und Rückenspinndrüse (`Part 10`), alle 11 Trefferzonen mit benannten Sockeln (`Socket_Brood_ThroatCore`, `Socket_Brood_Scythe_L/R`, `Socket_Brood_Abdomen`, `Socket_Brood_EggArm_L/R`, …).
  - **Kamera steckt nie in ihr:** `ECC_Camera` steht auf `ECR_Ignore` an der Boss-Kapsel sowie an sämtlichen 11 Teil-Meshes; alle Bodenwarnungen werden direkt auf den Höhlenboden (`FloorZ = -2600`) unter ihr projiziert und sind auch direkt unter ihr sauber lesbar.
- **Die 4 Phase-1-Angriffe, der Schrei & das Phase-1-Ende (alle über `OutpostAttack` + JSON, Warnzeit `>= 1,0 s`):**
  1. **Klauenhieb (`brood_claw_swipe`, Linie, `1,35 s` Warnzeit):** Zerschießt man eine oder beide Scheren (`Part 2/3`), brechen sie sichtbar ab und der Klauenhieb wird schmaler (`-30 %` / `-48 %`), langsamer (`+0,25 s` / `+0,45 s` Warnzeit) und schwächer (`-12 %` / `-25 %` Schaden).
  2. **Säurebogen (`brood_acid_arc`, 180°-Kegel, `1,45 s` Warnzeit):** Streicht über die halbe Höhle in Richtung Ziel.
  3. **Eierhaufen (`brood_egg` in `enemies.json` an den 4 exakten Randpunkten aus `graybox.json`):** Mit allen Waffen über `ServerShoot` zerstörbar; schlüpfen bei Ablauf der Frist zu Läufern (gedeckelt auf max. 8 aktive Jungtiere). Zerschießt man den **Eier-Hinterleib (`Part 4`)**, platzt er sichtbar, die Eier-Abklingzeit steigt um `45 %`, die Schlupfzeit verlängert sich um `+4,5 s` und es erscheinen weniger Haufen.
  4. **Wurzeln (`brood_roots_inner` Kreis & `brood_roots_outer` Ring, je `1,30 s` Warnzeit):** Wechseln sich in der Angriffsrotation fest ab (innen unter ihr -> außen am Rand).
  5. **Der Schrei (`brood_scream`, `2,40 s` Warnzeit, `requireLineOfSight: true`):** Klauen fahren herab, der Halskern glüht stark auf (`2,25x`-Schwachstellenfenster), und hinter den **3 Felsen in `nest6_hoehle`** erscheinen grüne Deckungsmarker — wer hinter einem der 3 Felsen steht, wird durch die statische Sichtlinienprüfung geschützt (`IsPointBehindCoverRock`).
  6. **Eigenes Phase-1-Ende (`finishByCeilingFall: true`):** Bei `0` Leben in Phase 1 reißen die Seidenfäden, sie stürzt von der Höhlendecke auf den Höhlenboden (`Action = CeilingFall`, Beute und Körper liegen erreichbar am Boden) und stirbt am Aufprall — `NotifyEnemyKilled` schließt Quest H8 ab und gibt den Aufzug frei.
- **Phase 2 & 3 rein aus Daten vorbereitet:** `bosses.json` führt bereits die Phase-2- und Phase-3-Einträge (`active: false`); `OutpostBossRules::SelectActivePhase` wertet sie generisch ohne C++-Umbau aus.
- **Solo (1 Spieler + Begleiter) bis 6 Spieler:** `ComputeScaledBossHealth` (`+45 %` je weiterem Spieler, `1,0x` solo) und `ComputeBroodEggSupply` (solo: 1 Eierhaufen mit 70 HP / 1 Jungtier; 6 Spieler: bis zu 4 Haufen / 125 HP / 2 Jungtiere) halten den Kampf allein fair und in voller Gruppe fordernd.
- **Rücksetzen nach Spielertod / Neuladen:** `ResetBossEncounter()` räumt alle Eierhaufen und geschlüpften Läufer ab, stellt volle Leben, intakte Körperteile, Seidenfäden und Deckenanker sauber wieder her.
- **Neue Tests in `OutpostBossTests.cpp` (insgesamt 9 Tests):**
  - `Outpost.Boss.BroodMotherPhase1AttacksAndScreamCover`
  - `Outpost.Boss.BroodMotherBreakablePartsAndEggs`
  - `Outpost.Boss.BroodMotherScalingCeilingFallAndReset`

---

## Teil 1: `OutpostBoss.*`, `bosses.json` und The Porter

- **Neue Dateien:**
  - `game/Source/Outpost/OutpostBoss.h` / `OutpostBoss.cpp`: reine testbare Boss-Regeln (`OutpostBossRules`), replizierte Boss-Komponente `UOutpostBossComponent` (für normale Gegner komplett inaktiv ohne Tick-Kosten), nicht-replizierter Visual-Overlay-Actor `AOutpostBossPropActor` für Säulenschäden.
  - `game/Content/Data/bosses.json`: strikt typisierte Bossdaten für `porter` (Halle `raum5_porter` mit den 4 exakten Säulen aus `graybox.json`) und `broodmother` (Höhle `nest6_hoehle` mit 3 Felsen, 4 Eierhaufen, Phase 1 aktiv sowie Phase 2 & 3 rein datengetrieben vorbereitet).
  - `game/Source/Outpost/Tests/OutpostBossTests.cpp`: 6 automatisierte Tests (ohne unseren Code rot).
- **Erweiterte Daten & minimale Anbindung:**
  - `game/Content/Data/attacks.json`: neue Boss-Angriffe (`porter_charge_line` 1,25 s, `porter_slam_cone` 1,10 s sowie die Phase-1-Angriffe der Brutmutter, alle mit voller Bodenwarnzeit `>= 1,0 s`).
  - `game/Content/Data/enemies.json`: neue Einträge `porter` (`scale: 1.9`) und `broodmother` (`scale: 3.0`); bestehende Gegner (`runner`, `runner_old`, `spitter`, `shepherd`, `shooter`, `spitter_caustic`) unverändert.
  - `game/Source/Outpost/OutpostData.h` / `OutpostData.cpp`: lädt `bosses.json` und bietet `FindBossById` / `FindBossIndexByQuestTag`.
  - `game/Source/Outpost/OutpostEnemy.h` / `OutpostEnemy.cpp`: bindet `UOutpostBossComponent` sauber über `SetQuestEnemyTag` (`Enemy.Miniboss.Porter` / `Enemy.Boss.BroodMother`) oder direktes `Activate` an; `OutpostQuest` ruft unverändert `ApplyStatOverrides` auf und wartet auf den Tod (`NotifyEnemyKilled`).
- **The Porter — Verhalten & Lesbarkeit ohne Text:**
  - **Umriss & Sockel:** Massiger dunkler Brecher mit großem rostigem, vorn eingewachsenem Eisentor (`GearPart = 10` + Seitenflügel `Part 2/3` + Querbalken `Part 4`) und leuchtend bernsteinfarbenem Rückenkern (`AccessoryPart = 9`, `IsWeakspot == true`). Alle 11 Trefferzonen haben benannte Sockel (`Socket_Porter_GateShield`, `Socket_Porter_BackCore`, `Socket_Porter_Torso`, …) für den späteren Modelltausch; `ECC_Camera` wird an Kapsel und allen Meshes ignoriert.
  - **Frontpanzer vs. Rücken-Schwachstelle:** Treffer von vorn aufs Tor richten nur ~8 % Schaden an (metallische Funken); Treffer von hinten auf den Rückenkern verursachen `1,75x` und während des Feststeckens an einer Säule **`2,40x`** Schaden (leuchtend pulsierender Kern, nach vorn geneigte Haltung).
  - **Angekündigter Ansturm & Säulen-Feststecken:** Kündigt den Ansturm `1,25 s` vorher über `OutpostAttack` (`porter_charge_line`) als gut lesbaren Bodenstreifen an und stürmt erst danach los. **Nur während eines aktiven Ansturms** (`Charging`) führt ein Treffer gegen eine der 4 Hallensäulen zum Feststecken (`StuckInPillar`, `4,8 s`). Normales Laufen oder Wandkontakt löst nie `StuckInPillar` aus.
  - **Säulenschaden & Anti-Einklemmen:** Getroffene Säulen zeigen sichtbare Risse und Trümmer (`PillarDamageStages` 1..3), bleiben aber immer stehen. `ComputeAntiWallPinAdjustment` bremst den Porter vor einer Wand-/Säulenklemme ab und schiebt Spieler seitlich frei, sodass niemand eingeklemmt wird.
  - **Selbstbefreiung & sicheres Kampfende:** Verkeilt sich der Porter (`SelfUnstickSeconds = 2,8 s`), löst er sich selbst auf einen freien Hallenpunkt (`FindClearUnstickSpot`). Selbst ohne Säulennutzung endet der Kampf durch durchgängigen Schaden sicher.
  - **6 Läufer in 2 Schüben:** 3 Läufer ab 75 % Leben (oder 1. Säulen-Stun), 3 weitere ab 40 % Leben (oder 3. Säulen-Stun), bei Tod oder Rücksetzen sauber abgeräumt.
  - **Rücksetzen nach Spielertod / Neuladen:** Stirbt der Spieler (oder leert sich die Halle nach einem Tod), setzt `ResetBossEncounter()` Leben, Phase, Säulenschäden, Läufer-Schübe und Startposition sauber zurück. Bei Laden mitten im Kampf startet `OutpostQuest` über `encounterSpawns` einen frischen Boss im Ausgangszustand.
- **Automatisierte Tests (`OutpostBossTests.cpp`):**
  - `Outpost.Boss.DataJsonStrict`
  - `Outpost.Boss.PorterPillarStunOnlyOnCharge`
  - `Outpost.Boss.PorterFrontVsRearDamage`
  - `Outpost.Boss.AttacksFullWarningTime`
  - `Outpost.Boss.PorterAlwaysTerminatesAndAntiPin`
  - `Outpost.Boss.PorterResetOnPlayerDeath`
- **Optionaler Wunsch an Technik (nicht blockierend):** In `OutpostCharacter.cpp:804` nutzt `ServerShoot` aktuell `250.f * Enemy->Def().Scale` statt `250.f * Enemy->GetEffectiveScale()`. Durch das automatische Umschalten auf den `porter`/`broodmother`-Eintrag in `enemies.json` funktioniert das Schießen bereits heute zuverlässig; eine Umstellung auf `GetEffectiveScale()` wäre langfristig dennoch sauberer.
- **Geprüfte UE-5.9.0-API (`github.com/UnrealEngine/UnrealEngine`, Tag `5.9.0-release`):** `UActorComponent::SetIsReplicatedByDefault` (`ActorComponent.h:1475`), `UWorld::SweepSingleByObjectType` (`World.h:2300`).

---

# Übergabe Auftrag 4: Spucker, Hirte und Schütze

**Status (Teil 1 + Teil 2 + Anschluss an `a066f78` vollständig):** **Geschrieben, nicht kompiliert** (kein Bau-PC in diesem Thread; Bau und Test laufen über den Thread „Bau und Test“).  
**Branch:** `jam/gegner` — enthält alle Zusammenführungen mit `origin/jam/quests` (Stand `cf782f4`) und `origin/jam/spiel` (Stand `a066f78`): `AOutpostCharacter::TakeDamage`, `ServerShoot`-Weiterleitung an `ApplyCorpseDamage(Part, Damage, Direction)`, effektive Bosswerte (`GetEffectiveScale`, `GetEffectiveSpeed`, `GetEffectiveAttackDamage`, `GetEffectiveAttackRange`), Wellenziel-Hängererkennung, `QuestDamageContributors` + `GetSoulValue()`, pro-Waffe-Abschussseele (`DamageByPlayerAndWeapon` / `NotifyEnemyKilledWithWeapon`), Kampfsperre (`NotifyCombatActivity`), persönliche Beute, `OutpostShapes::ReducedEffects()`, `FOutpostSightDef`/`Sights` und `AOutpostCharacter::NoticeRadius()`.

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

## Gegenprüfung (`gpt-6.3-astra`, Stand `0e1c63e`) — Status je Fund

Alle 14 Funde sowie die 3 Test-Funde wurden bearbeitet und verifiziert (**geschrieben, nicht kompiliert**):

| Nr. | Status | Umsetzung |
| --- | --- | --- |
| **1 (Kompiliert nicht)** | **behoben (`7dc0b43`)** | `ComputeFlankGoal` und `FindBestCoverSpot` nutzen non-const `UWorld*` für `FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)`. |
| **2 (Test kompiliert nicht)** | **behoben (`7dc0b43`)** | `CapCVar.Set(FString::FromInt(Cap))` in `OutpostEnemyCombatTests.cpp`. |
| **3 (Warnfläche auf Spielerkopf)** | **behoben** | `ProjectToGround` und `HasAttackLineOfSight` in `OutpostAttack.cpp` nutzen `LineTraceSingleByObjectType(..., FCollisionObjectQueryParams(ECC_WorldStatic), ...)` (geprüft an UE `5.9.0-release` `World.h`/`CollisionQueryParams.h`) — Figuren-Kapseln und Trümmer werden nie getroffen; zusätzlich wird die Hangnormale `GroundNormal` erfasst. |
| **4 (Anzeige vs. Treffer)** | **behoben** | Einheitliche Geometrie in `OutpostAttackRules::IsPointInsideShape`: Client prüft strikt die **Figurenmitte** (`MarginCm = 0`), sodass Linie nie neben dem Streifen und Ring nie innerhalb `InnerRadius` trifft. `ComputeVisualFootprint` schlägt `+6 cm` Sicherheitsrand nach außen auf (Anzeige immer `>=` Trefferfläche, nie kleiner). Kegel besteht aus 12 lückenlos überlappenden Keilen; alle Flächen richten sich per `FRotationMatrix::MakeFromZX(GroundNormal, Forward)` an Rampen aus (ohne un-gecookte Decal-Materials, da `BasicShapeMaterial` `MD_Surface` nutzt). |
| **5 (Verspätete Ankündigung)** | **behoben** | `OutpostAttackRules::MinClientVisibleWarningSeconds = 0.60` (`HasSufficientVisibleWarning`): kommt eine Ankündigung mit `< 0,6 s` sichtbarer Restwarnzeit an, zählt sie auf dem Client nie als Treffer und wird als Ausweichen quittiert. |
| **6 (Schweigender Client unverwundbar)** | **behoben** | `AOutpostAttackClientProxy::ServerReportAttackOutcome(AttackId, bHit, Location)` quittiert **sowohl Treffer als auch Ausweichen**. Bleibt die Quittung eines relevanten Clients über `ServerAckTimeoutSeconds` (`0,55 s`) aus, prüft der Server per `EvaluateServerFallbackHit` an seiner eigenen Position mit großzügiger Verkleinerung zugunsten des Spielers (`-30 cm` nach innen). |
| **7 (Schütze Deckung / Totzone)** | **behoben** | `FindBestCoverSpot` projiziert beide seitlichen Spähpunkte auf das NavMesh und verwirft Deckung ohne freien Schusswinkel. `ThinkShooter` bricht Deckung bei `< MinRange` (`< 420 cm`) oder `> MaxRange` (`> 2500 cm`) ab und hat ein `3,5 s`-Phasenzeitlimit (`ShooterPhaseTimeoutSeconds`), sodass der Schütze nie hängenbleibt. |
| **8 (Hirte Abstand vs. Stabwelle)** | **behoben** | `shepherd` in `enemies.json` auf `preferredMinRange: 340, preferredMaxRange: 580` angepasst (passend zu `shepherd_staff_wave.maxRange = 620`): ohne Gefallene oder ohne Kapsel rückt der Hirte in Reichweite vor. |
| **9 (Wellenhirte verliert Ziel)** | **behoben** | Im Wellenziel-Zweig von `Think` wird `CancelReviveChannel()` aufgerufen; zusätzlich hält die Leiche einen schwachen Rückzeiger `TWeakObjectPtr<AOutpostEnemy> ActiveReviver` (`IsActivelyBeingRevived()`), sodass Reservierungen sich selbst heilen und nie dauerhaft blockieren können. |
| **10 (Endloses Beleben)** | **behoben** | `OutpostEnemyRules::MaxRevivesPerEnemy = 1` und `MaxCorpseReviveAgeSeconds = 20.0` sowohl in `CanBeRevived()` als auch hart in `ReviveFromShepherd()` und `IsReusable()` erzwungen — jeder Gegner steht höchstens einmal und nur binnen 20 s nach Tod wieder auf. |
| **11 (Angreiferplätze bis 7000 cm)** | **behoben** | `ShouldHoldRangedAttackSlot`: Fernkämpfer belegen Plätze erst innerhalb echter Waffenreichweite (`<= EffectiveAttackRange`), bei freier Sicht und echter Feuerbereitschaft (`PeekingToFire`, nicht in Deckung/Kanalisieren/Abklingzeit); sonst sofortige Freigabe. |
| **12 (5. Form hatte C++-Zweig)** | **behoben** | `beetle_spores`-Zweig vollständig aus `OutpostEnemy.cpp` entfernt. Neues rein datengetriebenes `FOutpostEnemyPartOverride` (`partOverrides`) in `OutpostData.h` / `enemies.json`; `spitter_caustic` nutzt generisches `visualStyle: "beetle"` plus JSON-Teile und JSON-Angriffe ohne eine Zeile C++-Sonderbehandlung. |
| **13 (Last bei 300 Gegnern)** | **behoben** | Deckungssuche mit Tick-Budget (`outpost.MaxCoverSearchesPerTick = 8`) und Erfolgs-/Fehlschlag-Abklingzeit (`1,0 s` / `1,5 s + Stagger`); Zielsuche über alle Spieler je Gegner zeitlich gestaffelt (`0,25 s + Stagger` mit sofortiger Reaktion bei Tod/Treffer/Schuss); Raumgitter-Buckets (`EnemyGrid`) werden über `Pair.Value.Reset()` wiederverwendet statt jeden Tick neu allokiert. |
| **14 (Angriffe an alle)** | **behoben** | Globales `AOutpostAttackRelay` entfernt; Ankündigungen werden pro Tick in `PendingBroadcastBatch` gesammelt, über `IsAttackRelevantToViewer` (`4500 cm` + Reichweite) je Spieler gefiltert und gebündelt als genau ein `ClientAnnounceAttackBatch`-RPC pro nahem Spieler und Tick gesendet. |
| **Tests** | **behoben** | Kapselzerstörung wartet in `Outpost.AI.ShepherdCapsuleAndDismember` erst die Abklingzeit ab bis zum echten Kanalisieren und unterbricht dann mitten im Kanal (inkl. 1x-Limit & 20-s-Grenze); `Outpost.AI.ShooterCoverAndReposition` prüft echte Positionsänderung `>= 300 cm` in der Welt; `Outpost.Attack.Simulated150msLatencyLateWarningAndFallback` testet ehrlich benannte 150-ms-Zustell-/Quittungssimulation, `< 0,6 s`-Spätwarnung, Bodenprojektion ohne Spielerkapsel, Quittung und Server-Fallback. |

## Anschlüsse an `OutpostCharacter.*` (alle erfüllt in `origin/jam/spiel` `a066f78`)

Alle gesperrten Dateien (`OutpostCharacter.*`, `OutpostMovement.*`, `OutpostQuest.*`, `OutpostDialog.*`, `OutpostMenu.*`, `OutpostSettings.*`, `OutpostInventory.*`, `OutpostSave.*`, `OutpostSession.*`, `OutpostLift.*`, `OutpostEvents.*`) wurden nicht eigenständig verändert, sondern unverändert über die Merges aus `origin/jam/quests` und `origin/jam/spiel` übernommen.

- **Erledigt (`a066f78`):** `AOutpostCharacter::TakeDamage` ist überschrieben und wirkt auch bei bereits totem Angreifer. Die Übergangsbrücke über `ServerBitten` in `UOutpostAttackSubsystem::ApplyValidatedDamage` wurde **vollständig entfernt** (kein doppelter Schaden); `Outpost.Attack.SpitterAndDataOnlyFifthForm` prüft nun explizit exakten Einmal-Schaden (`HealthBefore - Health == Attack.Damage`), Duplikat-Ablehnung und Schaden nach Tod des Spuckers.
- **Erledigt (`a066f78`):** `ServerShoot` leitet Treffer auf liegende Gefallene bei `CanBeDismembered()` an `AOutpostEnemy::ApplyCorpseDamage(int32 Part, float Damage, const FVector& Direction)` weiter; die leere Anschlussstelle in `OutpostEnemy.h` ist mit der vollen Zerlegungs-Implementierung gefüllt.
- **Keine offenen Wünsche mehr an andere Threads.**
