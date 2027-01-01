# Einzelaufträge für die Umsetzung

Stand 2027-01-01. Jeder Auftrag ist ein eigener Commit. Auf dem Bau-PC läuft immer nur ein Bau gleichzeitig.

U1 bis U11 stehen in [Einzelaufträge für Unreal-Funktionen](unreal-funktionen.md#einzelaufträge-für-die-programmierung), Anleitungen dazu in [unreal-anleitungen.md](unreal-anleitungen.md). Hier stehen nur Reihenfolge und Abgrenzung.

| Schritt | Aufträge | Wartet auf |
| --- | --- | --- |
| A | 1, 2, 2b, 3, 5, 6a | Engine und Schießraum, beides fertig |
| B | U11, soweit nur lesend. U10 Teil 1: Mass Characters | 6a für U11, 5 für U10 |
| C | 6b für den Läufer, danach U5 | 3 und 6a |
| D | U2, dann 6b für Spare und die Waffen zusammen mit U1 | 6a. Für die Waffen zusätzlich die Freigabe des Schießgefühls |
| E | 4 und U9 | Freigabe des Schießgefühls, 4 zusätzlich auf 3 |
| F | U3, danach U4 | U1 und U2 |
| G | U10 Teil 2: Iris, dann 7, dann 9 | 5 und U10 Teil 1, für 9 auch 2 |
| H | U6, U7, dann U8 | 2, 3 und die gespeicherte Karte, siehe unten. U8 auch auf U2 und U3 |
| I | 8 | Jederzeit nach 5, spätestens wenn der Kern durchspielbar ist |

Die Schritte sind keine strenge Folge. Wer nicht aufeinander wartet und verschiedene Dateien anfasst, kann gleichzeitig geschrieben werden.

### Abgleich mit U1 bis U11

| Thema | Problem | Regel |
| --- | --- | --- |
| 5 und U10 | Beide messen Mass Characters | 5 misst nur die jetzige Übertragung und liefert den Vergleichswert. Mass Characters gehört ganz zu U10 |
| 7 und U10 | Der Filter für Phasen hängt davon ab, ob wir Iris nutzen | U10 wird geteilt. Iris wird **vor** 7 entschieden, die Messung mit 1, 4 und 8 Nestgruppen folgt nach 7 |
| 6b und U5 | U5 braucht den Läufer schon im Spiel, steht dort aber direkt nach 6a | Erst den Läufer aus 6b einbauen, dann U5 |
| 6b und U1, U2 | Alle drei bauen Figur und Waffe um | 6b baut Modelle und Treffer ein, U1 Griff und Bewegung, U2 Material. Ein Thread macht sie nacheinander |
| 3, 4, 6b, 7, U5 und U10 | Alle ändern `OutpostEnemy.*` | Immer nur einer davon in Arbeit |
| 2 und 3 gegen U6 | Gelände und Pflanzen brauchen eine gespeicherte Karte. 2 baut die Räume beim Start aus Text, 3 erzeugt daraus die Laufwege | Vor U6 ein eigener kleiner Schritt: Karte `TheLenience` mit World Partition anlegen, die Räume weiter aus der JSON-Datei laden und prüfen, dass Laufwege über beide Teile gehen |
| 3 und Schleichen | Hocken, Hinlegen und `AOutpostCharacter::NoticeRadius()` entstehen auf `jam/technik` | Die Zielwahl aus 3 übernimmt `NoticeRadius()`. Bis dahin nichts Eigenes zum Schleichen bauen |
| U8 und Schießraum | Dort ist Lumen ausgeschaltet | Gilt nur als Ausgangswert, U8 entscheidet |

In 3 bleiben Tempo, Schaden und Angriffszeiten des Läufers unverändert. Der Lasttest 5 läuft zuerst im Schießraum und wird in den echten Räumen wiederholt, sobald 2 und 3 fertig sind.

## Gilt für alle

- Lies zuerst [projektaufbau.md](projektaufbau.md). Werte stehen in `game/Content/Data/*.json`, Logik in C++ unter `game/Source/Outpost/`. Keine Blueprints mit Logik.
- **Zusatzpakete der Engine sind aus** (`DisableEnginePluginsByDefault` in `game/Outpost.uproject`). Wer eines braucht, trägt es dort einzeln ein und begründet es im Commit. Jedes kostet Bauzeit und Platz im ZIP.
- Der Server entscheidet, der eigene PC zeigt sofort. Muster dafür: `AOutpostCharacter::Shoot` und `ServerShoot`.
- Quelle für Funktionen ist der Code der Engine 5.9 auf dem Bau-PC, nicht das Gedächtnis.
- Kein Epic-Inhalt und kein Engine-Code ins Repo. Jedes KI-Werkzeug und jede Bibliothek in `ki-und-assets.md` eintragen.

`<Engine>` ist der Ordner der Engine auf dem Bau-PC, `<Projekt>` der volle Pfad zu `Outpost.uproject`.

| Zweck | Befehl |
| --- | --- |
| Kompilieren | `<Engine>\Engine\Build\BatchFiles\Build.bat OutpostEditor Win64 Development -Project=<Projekt> -WaitMutex -MaxParallelActions=14` |
| Spielen | `<Engine>\Engine\Binaries\Win64\UnrealEditor.exe <Projekt> -game -windowed -ResX=1920 -ResY=1080` |
| Selbstlauf ohne Spieler | wie Spielen, dazu `-ExecCmds="outpost.Autopilot 1"` |
| Server im Test | `<Engine>\Engine\Binaries\Win64\UnrealEditor.exe <Projekt> -server -log` |
| Mit Server verbinden | `<Engine>\Engine\Binaries\Win64\UnrealEditor.exe <Projekt> 127.0.0.1 -game -windowed` |
| Tests, ab Auftrag 1 | `<Engine>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <Projekt> -ExecCmds="Automation RunTests Outpost; Quit" -unattended -nullrhi -log` |
| ZIP-Fassung packen | `game\tools\build.ps1 -Engine <Engine>` |

Abgenommen ist ein Auftrag erst, wenn kompiliert, getestet und das Protokoll ohne neue Fehler ist. Der Bericht nennt die ausgeführten Befehle und ihre Ergebnisse, auch die schlechten.

## 1. Packen, messen, Grundtests

- **Ziel:** Ein Ordner, der auf einem frischen Windows ohne Installation startet, und die ersten automatischen Tests.
- **Dateien:** `game/tools/build.ps1`, `game/Config/DefaultGame.ini`, neu `game/Source/Outpost/Tests/`
- **Inhalt:** Vereinzelte Ruckler von 80 bis 250 ms aus dem Schießraum mit Unreal Insights aufklären. Development und Shipping packen, ZIP erzeugen, Größe je Bereich gegen das [Budget](empfehlung.md#passt-alles-ins-zip) ausgeben. Tests: JSON-Dateien vollständig und plausibel, Zeit bis zum Tod laut `waffen.md`, Feuerrate unabhängig von der Bildrate.
- **Abnahme:** ZIP unter 250 MB. Start ohne Internet und ohne Visual-C++-Installation. Tests grün. Über 480 MB bricht das Skript mit Fehler ab.

## 2. Graue Räume laden

- **Ziel:** Außengelände, untere Ebene und Nest aus dem Raumplan statt des Schießraums. Der Schießraum bleibt wählbar.
- **Dateien:** `OutpostArena.*`, `OutpostGameMode.*`, neu `game/Content/Data/graybox.json`, kopiert aus `art-source/export/world/graybox/graybox.json` (Branch `jam/welt`, Stand `ec5867a`)
- **Inhalt:** Klötze, Startplätze, Gegner und Lichter aus der Datei lesen. Norden ist -Y, Einheit Zentimeter. Herausnehmbare Teile (`sperre_*`, `bodenplatte_porter`, `letzte_tuer`, `tuer_rueckweg`, `schleusentor_*`, `nest_letzte_eier`, `nest_sperre`, `porter_sperre`, `nest_einstieg`, `nest_ausstieg`) als eigene, vom Server geschaltete Objekte.
- **Sperren außen**, Namen aus `outside`: Zur Ankunft ist `arrivalOpen` offen. Nach Quest H2 öffnen sich alle aus `openAfterH2`. Die Tore aus `outerGates` schaltet das Spiel einzeln. Nach dem Boss öffnet `roofGate`. Bis es die Quests gibt, lösen Konsolenbefehle aus. Wer später dazukommt, sieht sofort den richtigen Zustand.
- **Abnahme:** So viele Klötze wie Einträge in `boxes`, die Zahl kommt aus der Datei. Jede Sperre lässt sich öffnen und schließen, auch für Mitspieler und nachträglich Verbundene, und klemmt niemanden ein. Man läuft von der Kapsel über Nordtor und Vorplatz, dann über beide Hofwege bis in die Höhle, ohne zu fallen, zu klemmen oder zu laden. Auch als Mitspieler auf dem Server. Kamera geht in keiner Wand verloren.

## 2b. Leiter am Uhrturm

Nach Auftrag 2. Kann warten, wenn der Kern sonst stockt.

- **Ziel:** Man klettert am Uhrturm vom Boden zum Umgang und wieder hinunter.
- **Dateien:** `OutpostMovement.*`, `OutpostCharacter.*`, neu `OutpostLadder.*`, Punkte aus `outside.ladder` in `graybox.json`
- **Inhalt:** Klettern als eigene Bewegungsart in der vorhandenen Vorausberechnung, nach dem Muster von Ausweichen und Rennen. Rauf und runter mit Vor und Zurück, Loslassen mit Springen oder Ausweichen. Oben sicher auf dem Umgang absetzen, von oben sicher einsteigen. Beim Klettern wird nicht geschossen und nicht nachgeladen. Gegner klettern nicht.
- **Abnahme:** Beide Richtungen allein und als Mitspieler bei 150 ms Verzögerung ohne Zurückspringen. Zwei Spieler auf der Leiter bleiben nicht aneinander hängen. Die Kamera bleibt außerhalb des Turms. Die Kletterzeit steht im Bericht, der Umgang liegt auf 56 m.
- **Bordmittel-Entscheidung:** Klettern nutzt Unreals eigene Bewegungsart `EMovementMode::MOVE_Custom` (`EOutpostCustomMovement::Ladder`) mit `PhysCustom`, `OnMovementModeChanged` und erweitertem `FCharacterNetworkMoveData`/`FCharacterNetworkMoveDataContainer` über `SetNetworkMoveDataContainer` (`CharacterMovementComponent.h:228-239,1299,2016,2468,2711,2724`, `CharacterMovementReplication.h:96-219`, `CharacterMovementComponent.cpp:1368-1450,1545-1558,3550-3590,6292-6298,9854-9881,9947-10086` auf UE 5.9 `release`), da alle vier `FLAG_Custom_0..3`-Bits bereits belegt sind. Keine Extraprozesse oder separate RPCs für Kletterbewegung; Kletterzeit für 56 m: 16,0 s hoch (350 cm/s), 13,3 s runter (420 cm/s).

## 3. Laufwege für Gegner

- **Ziel:** Gegner finden über Rampen, Galerie und Schacht zum Spieler.
- **Dateien:** `OutpostEnemy.*`, `OutpostArena.*`, `DefaultEngine.ini`, `Outpost.Build.cs`
- **Inhalt:** Navigation nach dem Bau der Räume erzeugen. Die Notlösung in `AOutpostEnemy::Think`, die nur an Wänden entlangschiebt, ersetzen. Schlafen ohne Spieler im Umkreis von 100 m. Umkehren, heilen und unverwundbar sein, wenn zu weit gelockt. Höchstens eine begrenzte Zahl greift denselben Spieler an. Festsitzende zurücksetzen.
- **Abnahme:** Je zehn Läufer erreichen den Spieler aus Hof, Galerie und Schacht. In zehn Minuten Selbstlauf bleibt keiner länger als fünf Sekunden hängen. Die Regeln haben Tests.
- **Bordmittel-Entscheidung:** Dynamisches Recast-NavMesh (`NavigationSystem`, Kernmodul) wird eingesetzt; State Tree vorerst nicht, weil es als Engine-Plugin drei Folge-Plugins und binäre Editor-Assets verlangt und damit `DisableEnginePluginsByDefault`, dem ZIP-Budget und Textlogik in C++ widerspricht.

## 4. Spucker, Hirte und Schütze

- **Ziel:** Die vier Gegner des Kerns. Neue Formen entstehen nur aus Daten.
- **Dateien:** `enemies.json`, `attacks.json`, `OutpostData.*`, `OutpostEnemy.*`, `OutpostEnemyRules.h`, neu `OutpostAttack.*`
- **Inhalt:** Angriffe als Daten mit Grundform (Kreis, Kegel, Linie, Ring), Warnzeit, Fläche und Schaden. Der Server nennt den Einschlagzeitpunkt, der getroffene PC entscheidet, der Server prüft grob. Der Hirte holt Gefallene zurück, solange sie nicht zerlegt sind. Der Schütze nutzt Deckung und wechselt die Stellung.
- **Abnahme:** Innenhof mit Hirte und zehn Läufern spielbar. Bei 150 ms Verzögerung (`NetEmulation.PktLag 150`) trifft nichts, dem man sichtbar ausgewichen ist. Eine fünfte Form entsteht ohne C++.
- **Bordmittel-Entscheidung (geprüft an UE 5.9.0-release):**
  - **Genutzt:** `NavigationSystem` (`UNavigationSystemV1`/`ARecastNavMesh`, bereits verlinkt), `UTickableWorldSubsystem` + `UGameInstanceSubsystem`, `AGameStateBase::GetServerWorldTimeSeconds()` (gemeinsame Server-/Client-Uhr für Einschlagzeitpunkte), `FGameModeEvents::OnGameModePostLoginEvent`, `AActor::TakeDamage`/`FDamageEvent`, `FJsonObjectConverter` und die vorhandenen BasicShapes ohne neue Plugins oder Binärdateien (`Outpost.uproject` und `Outpost.Build.cs` unverändert).
  - **StateTree** (`Engine/Plugins/Runtime/StateTree/StateTree.uplugin`) **nicht genutzt:** `EnabledByDefault: false`, `CanContainContent: true`, zieht 3 Folge-Plugins (`GameplayInsights`, `PropertyAccessEditor`, `PropertyBindingUtils`) und binäre `UStateTree`-Assets nach; widerspricht `DisableEnginePluginsByDefault`, Textlogik in C++/JSON und dem ZIP-Budget.
  - **Smart Objects** (`Engine/Plugins/Runtime/SmartObjects/SmartObjects.uplugin`) **nicht genutzt:** `EnabledByDefault: false`, `CanContainContent: true`, zieht 5 Folge-Plugins (`GameplayAbilities`, `TargetingSystem`, `WorldConditions`, `PropertyAccessEditor`, `PropertyBindingUtils`) nach und setzt vorab gebackene `USmartObjectDefinition`-/`ASmartObjectCollection`-Map-Assets voraus, während unsere Deckung dynamisch aus `graybox.json` entsteht.
  - **EQS** (`Engine/Source/Runtime/AIModule/Classes/EnvironmentQuery/EnvQueryManager.h`) **nicht genutzt:** braucht `UEnvQuery`-Assets bzw. dynamische UObject-Bäume + `AAIController` (unsere 300 Server-Gegner laufen bewusst ohne `AIController`) und drosselt alle Abfragen gemeinsam auf `MaxAllowedTestingTime = 0.003f`, was bei 300 Gegnern zu Stau führt; direkte Deckungsbewertung über `UOutpostGrayboxData::Boxes()` + `ProjectPointToNavigation` + LOS und das vorhandene Raumgitter ist um Größenordnungen schneller und ohne zusätzliches Modul.
  - **Gameplay Tasks** (`Engine/Source/Runtime/GameplayTasks/GameplayTasks.Build.cs`) **nicht genutzt:** erzeugt je aktivem Task ein eigenes `UGameplayTask`-UObject mit GC-Druck bei 300 Gegnern, statt flacher Wert-Structs im `UOutpostAttackSubsystem` und im gepoolten `AOutpostEnemy`.

## 5. Server und Lasttest

- **Ziel:** Wissen, wie viele Spieler und Gegner eine Karte trägt.
- **Dateien:** `OutpostServer.Target.cs`, neu `game/tools/loadtest.ps1`, `OutpostGameMode.*`
- **Inhalt:** Eigenständigen Server bauen. Bots sind Spiele ohne Bild (`-nullrhi -nosound`) mit `outpost.Autopilot 1`. Stufen: 10, 50, 100, 150 Bots mit 200 und 300 wachen Gegnern, verteilt und auf einem Haufen. Je Lauf Schrittzeit (Mittel und 99 %), Daten je Spieler, Speicher und Abbrüche festhalten. Mass Characters gehört zu U10.
- **Abnahme:** Tabelle mit Rohdaten in `_bmad-output/technik/lasttest.md`. Ziel: 100 Bots bei 20 Schritten pro Sekunde und höchstens 150 kbit/s je Spieler. Wird es verfehlt, steht dort, was bremst. Zahlen nicht schönen.

## 6a. Importtest mit dem Läufer

- **Ziel:** Wissen, ob die Modelle aus Blender in Unreal 5.9 stimmen. Noch kein Einbau ins Spiel.
- **Dateien:** neu `game/tools/import.ps1` und `game/tools/import_models.py`, `game/Content/Enemies/Beetle/Runner/`, Quelle `art-source/export/beetle_runner/` (Branch `jam/modelle`, Stand `a55f869`), Hinweise in `_bmad-output/modelle/stand.md`
- **Inhalt:** Modell, drei Detailstufen, elf Bewegungen, acht abgebrochene Teile und drei Bilder mit einem Befehl ohne Bildschirm importieren. `T_Beetle_N` als Normal-Bild, sein Grünkanal ist schon umgedreht. `T_Beetle_ORE` ohne sRGB. Die nötigen Import-Pakete der Engine nur für den Editor einschalten, damit sie nicht ins ZIP kommen.
- **Abnahme:** Bericht mit Soll und Ist: 262 × 242 × 171 cm, Blick nach +X, Nullpunkt am Boden, Skalierung 1, 31 Knochen mit Wurzel `root`, 25.324 Dreiecke, alle elf Bewegungen mit 30 Bildern pro Sekunde, Drehpunkte der Teile am Gelenk. Beim Laufen mit 492 cm/s rutschen die Füße nicht. Ein zweiter Import ändert nichts. Gepackte Größe gemessen. Fehler gehen an den Modell-Thread und werden nicht in Unreal zurechtgebogen.

## 6b. Modelle statt Klötze

- **Ziel:** Läufer, Soldat und Sturmgewehr mit echten Modellen und Animationen.
- **Dateien:** `game/tools/import*`, `game/Content/Enemies/`, `game/Content/Weapons/`, `OutpostEnemy.*`, `OutpostCharacter.*`
- **Inhalt:** Griff und Bewegung gehören zu U1, Material zu U2, Füße und Bodenkontakt zu U5. Import wie in 6a. Schwachstellen und abtrennbare Teile über Namen im Modell. Die Klötze bleiben als Ersatz, wenn ein Modell fehlt.
- **Bordmittel-Entscheidung Teil Gegner (geprüft an Unreal Engine `5.9.0-release`, `github.com/UnrealEngine/UnrealEngine`):**
  - **Genutzt (alles im Kernmodul `Engine`, keine Zusatzpakete in `Outpost.uproject`, keine Blueprints):**
    - `UAnimInstance` + `FAnimInstanceProxy` (`AnimInstance.h`, `AnimInstanceProxy.h`, `AnimationRuntime.h`, `AnimSequence.h`) für reine C++-Auswertung aller 13 importierten Clips (inkl. bodensynchronem Tempo, lokalen Additiven `Snap`/`Blink` via `AccumulateLocalSpaceAdditivePose` und unregelmäßiger individueller Nebenbewegung an `jaw`, `tusk_l/r`, `lid_l/r`, `fan_l/r`).
    - Analytische 2-Knochen-Fuß-IK in Component Space über `FCSPose<FCompactPose>` (`BonePose.h`) + `ConvertComponentPosesToLocalPosesSafe`, entfernungsbegrenzt (`1200..1800 cm` weich ausgeblendet) und auf intakte Standbeine beschränkt (U5).
    - `USkeletalMeshComponent::bEnableUpdateRateOptimizations` + `FAnimUpdateRateParameters` (`EngineTypes.h`, `LODToFrameSkipMap` `{0:0, 1:1, 2:2, 3:4}` mit Interpolation) + 4 importierte Detailstufen (26,4k → 11,0k → 4,5k → 1,36k Dreiecke) für 40 Läufer bei 60 FPS.
    - `EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered` + `SetComponentTickEnabled(false)` auf `NM_DedicatedServer`: **0 Knochen- und Animationsberechnungen bei 300 Gegnern auf dem Server**; Client trifft knochengebundene Kapseln (`BoneHitZones`), Server prüft weiter über die identischen Part-Indizes (`OutpostCharacter::ServerShoot`).
    - `USkinnedMeshComponent::HideBoneByName` / `UnHideBoneByName` + lokaler nicht-replizierter `AOutpostDetachedPartActor` für die 8 echten Bruchstücke (`SM_Beetle_Runner_*`, keine Physikdaten pro Bild über das Netz).
  - **Verworfen:** `Locomotor` (`Engine/Plugins/Experimental/Animation/Locomotor/Locomotor.uplugin` — experimentelles Beta-Plugin, zieht `ControlRig` + RigVM + Binär-Assets nach sich und erzeugt prozedurale Gangarten statt unsere bodengeprüften FBX-Clips sauber abzuspielen); `AnimationBudgetAllocator` / `MassCharacters` (Zusatzpakete, für 40 Client-Läufer / 300 Server-Gegner mit URO + LODs + Server-Tick-Aus nicht nötig).
- **Abnahme:** Treffer, abfallende Teile und Zucken wie bisher. 60 Bilder pro Sekunde in 1080p mit 40 Läufern. Größe im Budget.

## 7. Nest je Gruppe und Phasen

- **Ziel:** Zwei Gruppen sind gleichzeitig im selben Nest und merken nichts voneinander.
- **Dateien:** neu `OutpostPhase.*`, `OutpostEnemy.*`, `OutpostCharacter.*`
- **Inhalt:** Erst beginnen, wenn U10 über Iris entschieden hat. Jede Figur gehört zu einer Phase. Übertragung, Treffer, Zielwahl und Kollision achten darauf. In der Gruppe gilt die Phase des Gruppenleiters, kein Wechsel im Kampf. Vorher prüfen, ob das Paket [ActorPhasing](https://github.com/Paratus/ActorPhasing_UE5) (MIT, für 5.8) unter 5.9 trägt.
- **Abnahme:** Zwei Gruppen im Wurzelschacht sehen, treffen und blockieren sich nicht. Der Gang durch die Schleuse hat keine Ladepause. Messung mit 1, 4 und 8 Gruppen.

## 8. Spielen ohne Server

- **Ziel:** Das Spiel läuft immer, auch für die Prüfer.
- **Dateien:** `OutpostGameMode.*`, neu `OutpostSession.*`, `OutpostSave.*`
- **Inhalt:** Beim Klick auf "Spielen" kurz den Server suchen, sonst allein starten. Bei Abbruch 30 Sekunden neu verbinden, dann offline anbieten. Online- und Offline-Figur getrennt speichern. Anmeldung ohne Konto über einen beim ersten Start erzeugten Schlüssel, der nie im Protokoll erscheint.
- **Abnahme:** Kern ohne Internet von Anfang bis Ende spielbar. Server mitten im Spiel beenden führt zu einer verständlichen Meldung. Die Serveradresse steht nicht im Repo.
- **Bordmittel-Entscheidung:** `USaveGame` (`SaveGameToMemory`/`LoadGameFromMemory`) mit 36-Byte-Hülle (Version + `FSHA1`) und atomarem `.bak`-Wechsel sowie `GEngine->OnNetworkFailure()`/`OnTravelFailure()` werden genutzt; `AOnlineBeaconClient`-Beacons werden nicht eingesetzt, weil ein 4-s-Verbindungsversuch über `ClientTravel` ohne zusätzlichen Beacon-Port auskommt und ohne externe Serveradresse sofort lokal offline startet.

## 9. Aufzug aus dem Nest

Nach 2 und 7, weil jede Gruppe ihren eigenen Aufzug braucht.

- **Ziel:** Nach dem Tod der Brutmutter fährt die Gruppe ohne Ladepause von der Höhle in die Halle des Porters.
- **Dateien:** neu `OutpostLift.*`, `OutpostArena.*`, `OutpostMovement.*`, Daten aus `lift` in `graybox.json`, Beschreibung in `graue-raeume.md`
- **Inhalt:**
  - Start durch `broodmother_dead` auf dem Server. Bis es den Boss gibt, löst ein Konsolenbefehl aus. Türen aus `openAtBottom` öffnen.
  - Abfahrt, wenn alle lebenden Mitglieder der Gruppe in der Kabine sind oder eine Wartezeit abläuft. Türen schließen, niemanden einklemmen.
  - Die Teile aus `movingZones` gemeinsam entlang `path` bewegen, ohne Drehung. Der Server gibt Startzeit und Dauer vor, jeder PC berechnet die Lage daraus selbst. Der Spieler steht auf der Kabine als beweglichem Untergrund und kann darin laufen, springen und schießen.
  - Oben `openAtTop` öffnen. Danach fährt die leere Kabine zurück, solange Nachzügler unten sind. Wer die Verbindung verliert oder stirbt, kommt oben an.
  - Fahrende Kabinen anderer Gruppen dürfen Spieler in der Halle des Porters nicht behindern.
- **Abnahme:** Allein, zu zweit und mit sechs Bots fahren alle mit, niemand fällt durch oder ruckelt sichtbar, auch bei 150 ms Verzögerung und 2 % Paketverlust. Ein Nachzügler und ein neu Verbundener kommen nach oben. Zwei Gruppen fahren gleichzeitig, ohne sich zu stören.
- **Bordmittel-Entscheidung:** Die Kabine nutzt Unreals eingebautes `UCharacterMovementComponent::UpdateBasedMovement` (`MovementBaseUtility::IsDynamicBase` / `UseRelativeLocation`, belegt in `CharacterMovementComponent.cpp:1208,2491,2541,9228,9826,10433` auf UE 5.9 `release`) über `EComponentMobility::Movable`-Bauteile und deterministische Bewegung via `SetActorLocation(..., ETeleportType::None)` aus replizierter Server-Startzeit und Dauer (`FOutpostLiftNetState`). Ergänzend schützt `CarryUnbasedCabinPawns` springende, kurzzeitig unkontrollierte (Disconnect) und controllerlose Begleiter gegen Durchdringung des schnell steigenden Kabinenbodens (`+414 cm/s` Z), ohne auf `LiftFloor` stehende gesteuerte Spieler doppelt zu bewegen.
- **Ursachenanalyse Testlauf `74fdce4` (`OutpostLiftTests.cpp:467` und `:238`):**
  1. `:467` (Kabine bei `-764`, Figur bleibt bei `-2500`): Im Test war `Rider` ohne `Controller` gespawnt; bei `bRunPhysicsWithNoController == false` (UE 5.9 `CharacterMovementComponent.cpp:1761-1767`) führt `UCharacterMovementComponent` weder `PerformMovement` noch `UpdateBasedMovement` aus. Im echten Spiel besteht zusätzlich das Risiko, dass springende Spieler (`MOVE_Falling`), getrennte Spieler oder Begleiter ohne Controller vom steigenden Boden (`bSweep=false`) durchdrungen werden (`CharacterMovementComponent.cpp:2540`: `@todo handle lift moving up and down through encroachment`). Beides behoben: Test besitzt `Rider` per `APlayerController::Possess` (prüft echte `UpdateBasedMovement`-Mitfahrt auf `LiftFloor`), und `CarryUnbasedCabinPawns` führt zusätzlich springende/controllerlose Figuren sicher mit.
  2. `:238` (Begleiter steigt nicht ein): Im Unit-Test lief die Warteschleife 11 Schritte (`s=0..10`) statt bei Abfahrt (`s=9`) abzubrechen; beim 11. Schritt fuhr die Kabine im Test ohne `World->Tick()` bereits 1 s voraus (`Z = -2186`), während der im 10. Schritt korrekt eingestiegene Begleiter bei `Z = -2500` blieb. Behoben durch `CarryUnbasedCabinPawns` im Spiel sowie Abbruchbedingung + zusätzliche Mid-Trip-Prüfung im Test.
