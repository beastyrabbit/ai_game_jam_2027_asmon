# Übergabe Teil B (Auftrag F2): Schüsse nach Waffenwechsel und Trucks

**Stand:** 2. Januar 2027, auf Basis von `origin/jam/spiel` (`13e6d1bd`, ergänzt um Nachtrag N1/N2 und Hänger-Ratentest).
**Bau-Status:** Statisch und zeilenweise gegen UE-5.9-Header/Signaturen sowie alle Prüfskripte aus `_bmad-output/technik/uebergabe-programmierung.md` (Abschnitt 3.4) geprüft, **noch nicht kompiliert oder im Editor/Spiel gelaufen** (Bau-PC belegt).

---

## 1. Was geändert wurde und warum

### B1 — Server-Zeitguthaben beim Waffenwechsel & Reihenfolge gepufferter Schüsse
- **Dateien:** `game/Source/Outpost/OutpostCharacter.h`, `game/Source/Outpost/OutpostCharacter.cpp`, `game/Source/Outpost/Tests/OutpostWeaponTests.cpp`
- **Ursache:** Bei einem echten Waffenwechsel blieben `ServerCreditTime`, `ServerLastShot` und `ServerLastRequiredInterval` von der vorherigen Waffe stehen:
  - **Pistole (200 ms) → Gewehr (100 ms):** Nach 120 ms Wechselzeit lagen 50 ms + 120 ms = 170 ms Guthaben vor, der Server verlangte aber noch 200 ms der Pistole → ehrlicher erster Gewehrschuss wurde verworfen.
  - **Gewehr (100 ms) → Pistole (200 ms):** Nach 140 ms + 120 ms = 260 ms lagen 45 ms + 260 ms = 305 ms Guthaben vor; der erste Schuss zahlte 100 ms (altes Gewehr), sodass 205 ms übrig blieben und ein zweiter Pistolenschuss im selben Tick durchging.
- **Lösung:**
  - `bServerWeaponSwapCreditPending` wird in `ApplyAuthoritativeWeaponSwap()` gesetzt (und bei `Respawn()` geleert) und `ServerCreditTime = Now` nachgezogen.
  - `ServerSelectWeapon_Implementation()` ignoriert reines Neuwählen desselben Slots (`Index == WeaponIndex`), damit nur echte Wechsel das Flag setzen.
  - `ConsumeServerShotCredit(..., bool* InOutAfterWeaponSwap = nullptr)` nimmt beim ersten gültigen Schuss nach einem echten Wechsel genau diesen einen Schuss an und setzt `InOutCredit` (`<= min(0.05, FirstInterval * 0.45)`), `InOutCreditTime = ServerNow`, `InOutLastShot = ServerNow`, `InOutLastInterval = ComputeEffectiveShotInterval(Def, 0)` und `InOutBurstShots = 1` gemeinsam auf die neue Waffe, während `*InOutAfterWeaponSwap` sofort auf `false` zurückgestellt wird.
  - **Gepufferte Schüsse der Reihe nach:** `ServerShoot_Implementation()` flusht einen fälligen gepufferten Schuss (`bHasPendingSwapShot && Now + 0.005 >= ServerWeaponSwapReadyTime`) vor `EvaluateServerShotSwapGuard`, sodass der gepufferte Schuss immer zuerst auf seiner Fälligkeitszeit (`FMath::Min(Now, FMath::Max(ServerWeaponSwapReadyTime, Now - 0.15))`) ausgeführt wird und ein unmittelbar überlappender zweiter Schuss am frisch gesetzten Ratenlimit scheitert, während ein ehrlich im Folgeintervall eingetroffener zweiter Schuss als Zweiter durchläuft.

### B2 — Trucks versetzen niemanden, überstrichenes Volumen & sicheres Erscheinen
- **Dateien:** `game/Source/Outpost/OutpostTraffic.h`, `game/Source/Outpost/OutpostTraffic.cpp`, `game/Source/Outpost/Tests/OutpostTrafficTests.cpp`
- **Ursache:** `AOutpostTrafficTruck::KeepPlayersSafeDuringMotion()` teleportierte Spieler per `SetActorLocation(..., ETeleportType::TeleportPhysics)` und prüfte dabei nur `LocalNew.Z < ChassisHeightCm` ohne untere Grenze (versetzte also sogar Spieler unter einer erhöhten Rampe). Außerdem bewegte `ApplyTrafficSample` den Truck mit `ETeleportType::None` (kinematischer Schub) ohne serverseitige Volumenprüfung, `ImportedBodyMesh` blockierte zusätzlich `ECC_Pawn`, und beim Freischalten in einem laufenden Takt-Slot konnte ein Truck mitten auf der Strecke neben/auf Spielern erscheinen.
- **Lösung:**
  - `KeepPlayersSafeDuringMotion` vollständig entfernt (Truck ruft niemals `SetActorLocation` auf Spielern auf).
  - `ApplyTrafficSample` setzt die Pose mit `ETeleportType::TeleportPhysics`; `ImportedBodyMesh` ignoriert `ECC_Pawn` (Kollision für Spieler nur sauber über `ChassisCollider` und begehbaren `CargoBedCollider`).
  - Neue deterministische Regeln in `OutpostTrafficRules`: `IsActorInTruckVolume`, `IsActorInSweptTruckVolume` (abtastend entlang Weg & Drehung mit expliziter unterer und oberer Z-Grenze über Kapsel-Halbhöhe `[Local.Z - HalfH, Local.Z + HalfH]` gegen `[-10, ChassisHeight + 10]`) und `IsActorNearMidRouteSpawn` (ebenfalls mit Z-Grenzen).
  - Vor jedem Erscheinen prüft `IsSpawnBlockedForSample` das komplette Spawn-Volumen (`bIgnoreCargoBedRiders = false`), den Anfahrkorridor und bei Strecken-Position `> 10 cm` den Umgebungsradius (`MidRouteSpawnPlayerExclusionRadiusCm = 2500 cm`), sodass nie ein Truck mitten auf der Strecke neben Spielern auftaucht. Ist Startpunkt Sample 0 belegt, wartet der Truck (`PendingOriginSpawnSlotIndex`) und startet erst nach Freigabe sauber bei `Distance == 0`.
  - Vor jeder Bewegung (auch vor einem abschließenden Segment und vor Wiederanfahrt/Rückwärtsfahrt) prüft `UpdateServerPlan` das überstrichene Volumen von der letzten gesicherten Pose (`LastCommittedPoseByTruckId`) zur Zielpose und hält den Truck bei Belegung exakt an der letzten sicheren Pose an.

### B3 — Kleinere Lücken bei Trucks
- **Seitliche Überlappung beim Anhalten:** `OutpostTrafficRules::IsActorInObstacleCorridor` prüft jetzt die gesamte Fahrzeuglänge `[-HalfLen - Radius - 25, +HalfLen + Radius + 25]` seitlich bis `max(CorridorHalfWidth, HalfWidth + Radius + 40)` mit unterer/oberer Z-Grenze (weiterhin ohne Fehlstopp für Mitfahrer auf der Ladefläche). Dadurch stoppt ein Truck auch bei seitlichem Kontakt und weicht nicht rückwärts in eine flankierende Figur aus.
- **`outpost.Traffic.ForceFertig` nur außerhalb von Shipping:** Definition und Abfrage in `#if !UE_BUILD_SHIPPING` gekapselt.
- **Höhe und Neigung nur aus der Strecke:** `AOutpostTrafficTruck::EvaluateGroundPose` und die 4 lokalen `ECC_WorldStatic`-Bodentraces entfernt; Server und alle Clients verwenden identisch `Sample.LocationCm` und `Sample.Rotation` aus den kompilierten Streckenpunkten.
- **Kein Platzhalter bei fehlender Strecke, Fahrzeug oder Modell:**
  - `LoadConfigFromFile` schlägt mit Warnung fehl, sobald ein konfiguriertes `zufahrtFile`/`roadFile` oder `coreVehicleFile`/`vehicleFile` fehlt oder ungültig ist (kein stiller Rückfall auf eingebettete `route`/`vehicle`-Blöcke).
  - `OutpostTrafficRules::HasRequiredVehicleModels` prüft über `FPackageName::DoesPackageExist` + `FSoftObjectPath::TryLoad()`, dass sowohl Rumpf- als auch Rad-`UStaticMesh` real vorhanden sind.
  - `BuildPlaceholderChassis` und die Zylinder-Platzhalterräder in `BuildWheels` wurden vollständig entfernt; fehlen Modelle, liefert `LoadTrafficConfig`/`ConfigureTruck` `false` mit Warnung und der Verkehr bleibt aus (0 Trucks, 0 Platzhalter).

### B4 — Fehlende Includes
- `game/Source/Outpost/OutpostCharacter.h`: `#include "Components/SceneComponent.h"` (für inline `Hand->GetRelativeLocation()`).
- `game/Source/Outpost/OutpostMovement.cpp`: `#include "CollisionShape.h"` (für `FCollisionShape::MakeCapsule`).
- `game/Source/Outpost/OutpostRescue.cpp`: `#include "CollisionShape.h"` (für `FCollisionShape::MakeCapsule` / `MakeSphere`).
- `game/Source/Outpost/OutpostTraffic.cpp`: `#include "Components/CapsuleComponent.h"`, `#include "GameFramework/Character.h"`, `#include "Misc/PackageName.h"`, `#include "UObject/SoftObjectPath.h"` ergänzt; nicht mehr verwendete `#include "CollisionQueryParams.h"` und `#include "GameFramework/CharacterMovementComponent.h"` entfernt.

---

## 2. Abgleich Schießgefühl gegen `7f5a804`

Alle Formeln für Gewehr (`assault_rifle`) und Pistole (`service_pistol`) in `game/Source/Outpost/OutpostCharacter.cpp` wurden direkt gegen `git show 7f5a804:game/Source/Outpost/OutpostCharacter.cpp` verglichen — **0 Abweichungen**:
- **Streuung:** `CurrentSpread()` (`Aimed = GetRangePct(HipFov, AimFov, CurrentFov)` ungeklemmt in `Moving`, nur in `Lerp` geklemmt; `572.f`) und `StanceSteadiness()` (`0.5f / 0.72f / 1.f`) identisch.
- **Rückstoß:** `RecoilPending += FVector2D(Pitch, Yaw) * (bAim ? 0.75f : 1.f) * StanceSteadiness()`, `UpdateRecoil` (`* 30.f`, Rückkehr nach `> 0.12`, `* 9.f`, `RecoilRecovery`, `ClampAngle(-80..80)`) und Maus-Gegenziehen identisch.
- **Handlage:** `ComputeAcceptedFirstPersonHandHold` (`Lerp((42,20,-20), (40,0,-15), Clamp(GetRangePct(100,62,Fov))) + (-Kick*7, 0, -Reload*14 - LandDip*5)`) und 3P-Hand (`(bFlat?62:30)-Kick*9, bFlat?26:42, HandHeight-Half-Reload*10`) sowie Rotation identisch.
- **Mündung:** `Muzzle()` (`Hand->GetComponentTransform().TransformPosition(FVector(WeaponIndex == 0 ? 92.f : 44.f, 0, 7))`) identisch.
- **Kamera:** Konstanten (`HipFov=90`, `AimFov=62`, `FirstPersonFov=100`, `HipArm=310`, `AimArm=165`, `ShoulderOffset=(0,88,14)`), Interpolationsraten (`20.f` / `18.f`) und `LandDip`/`Jolt`-Wackeln identisch (Z2-Visiervergrößerung greift erst bei `bSightUp && Magnification > 1.f`).
- **Feuerrate & Wechselzeit:** `ComputeDueShots` + `ComputeEffectiveShotInterval` entsprechen für Gewehr (600 RPM / 0,10 s) und Pistole (300 RPM / 0,20 s) exakt `7f5a804`; `WeaponSwapCooldownSeconds = 0.12`, `StartFire()` und `SelectWeapon()` unverändert.

---

## 3. Verworfenes / Abwägungen

- **Rückdatieren des gepufferten Schusses ohne Obergrenze (`EffectiveShotTime = ServerWeaponSwapReadyTime` unbegrenzt):** Verworfen, weil ein langer Server-Hänger (> 300 ms) danach mehrere Schüsse in einem Tick hätte zulassen können. Stattdessen Begrenzung auf `FMath::Min(Now, FMath::Max(ServerWeaponSwapReadyTime, Now - 0.15))`.
- **Beibehalten von `FString::Printf(TEXT(R"(...)"), ...)` in `OutpostTrafficTests.cpp`:** Verworfen zugunsten von `FString::ReplaceInline`, um jedes Risiko mit `UE_CHECK_FORMAT_STRING` / MSVC-Makroexpansion bei langen Raw-Strings auszuschließen.
- **Entfernen von `ECC_Pawn = ECR_Block` an `ChassisCollider`:** Verworfen, damit Spieler im Stand nicht durch das Führerhaus laufen können; da der Server vor Erscheinen und vor jeder Bewegung das gesamte überstrichene Volumen prüft und `ApplyTrafficSample` mit `ETeleportType::TeleportPhysics` arbeitet, schiebt der Truck niemanden.
- **Erlauben des Inline-Fallbacks in `traffic.json` für Tests:** Verworfen; `OutpostTrafficTests.cpp` nutzt stattdessen eine eigene RAII-Test-Fixture (`FOutpostTrafficTestFixture`) mit temporärer `Zufahrt.json`, `core.json` (mit stets vorhandenen Engine-Meshes `/Engine/BasicShapes/Cube.Cube` und `/Engine/BasicShapes/Cylinder.Cylinder`) und `traffic.json`, sodass der echte Produktcode fehlende Dateien und fehlende 3D-Modelle ohne Ausnahme ablehnt.

---

## 4. Offene Annahmen (erst durch echten UE-5.9-Bau und Testlauf verifizierbar)

1. **Kompilierung & UHT:** Die Änderungen wurden nicht mit MSVC/UBT/UHT gebaut. Insbesondere die neuen privaten/public Signaturen in `OutpostCharacter.*` und `OutpostTraffic.*` sowie `#include "CollisionShape.h"` müssen im ersten echten Bau (Unity & Non-Unity) bestätigt werden.
2. **Headless-Automation-Tests (`-nullrhi`):**
   - Ob `FPackageName::DoesPackageExist(TEXT("/Engine/BasicShapes/Cube"))` und `FSoftObjectPath::TryLoad()` im headless Test-Harness auf dem Bau-PC exakt wie erwartet `UStaticMesh*` liefern.
   - Ob `AOutpostCharacter::SetActorTickEnabled(false)` im neuen Pre-Tick-Flush-Test (`Outpost.Weapons.SwapCreditResetNoLostOrDoubleShots`) in `FTestWorldWrapper::TickTestWorld` den Actor-Tick zuverlässig überspringt, während `World->GetTimeSeconds()` weiterläuft.
3. **Mitfahren auf der Ladefläche unter `ETeleportType::TeleportPhysics`:** Im echten Spiel/PIE auf dem Bau-PC prüfen, ob `UCharacterMovementComponent::UpdateBasedMovement` einen auf `CargoBedCollider` stehenden Spieler sauber mitnimmt, ohne bei Kurven/Steigungen abzuwerfen.
4. **Schießraum-Probe:** Abschließende subjektive Bestätigung des Schießgefühls (`7f5a804`) und des Waffenwechsels (Pistole ↔ Gewehr) bei 150 ms Latenz im Schießraum.
5. **Echter Verkehr nach Import:** Solange `Content/Data/Plants/Zufahrt.json`, `Content/Data/World/core.json` und `SM_Outlook_Lastwagen`/`SM_Outlook_Rad` noch nicht per `plant_install.py`/`core_install.py`/`import.ps1` installiert sind, bleibt der reale Verkehr absichtlich mit Warnung deaktiviert (0 Platzhalter).

---

## 5. Tests (gesamt 168 eindeutige Automation-Tests, +5 neue Tests durch Teil B + Nachtrag)

- **Neu (`OutpostWeaponTests.cpp`):** `Outpost.Weapons.SwapCreditResetNoLostOrDoubleShots`
  - Beide Rechenbeispiele aus Auftrag F2 B1 (Pistole→Gewehr 170 ms vs. 200 ms; Gewehr→Pistole 305 ms Doppelschuss), Patience-Spin-up nach Wechsel, Real-World-Test mit `ServerSelectWeaponForTest` / `ServerShootForTest` (inkl. Fake-Same-Slot-Wechsel und Pre-Tick-Flush-Reihenfolge gepufferter Schüsse).
- **Neu (`OutpostTrafficTests.cpp`):** `Outpost.Traffic.SweptVolumeLateralOverlapNoDisplaceAndSpawnSafety`
  - Reine Regeln & echte Welt-Tests: überstrichenes Volumen mit unterer/oberer Z-Grenze (Spieler unter erhöhter Rampe bleibt unberührt, kein Falschstopp), großer Tick-Sprung hält vor Spieler an, seitliche Überlappung hält an und verhindert Rückwärtsfahrt, Spawn-Warten an Sample 0 + sauberer Start bei `Distance == 0`, kein Erscheinen mitten auf der Strecke neben Spielern, `outpost.Traffic.ForceFertig` je nach `UE_BUILD_SHIPPING`.
- **Erweitert (`OutpostTrafficTests.cpp`):**
  - `Outpost.Traffic.ConfigZufahrtOutlookVehicleAndRules`: prüft zusätzlich strikte Ablehnung bei fehlender `Zufahrt.json`, fehlender `core.json` und fehlenden 3D-Modellen (`HasRequiredVehicleModels`).
  - `Outpost.Traffic.TwoClientsSyncLateJoinAndPhaseGate`: prüft zusätzlich, dass ein lokaler `ECC_WorldStatic`-Klotz unter Client A die Höhe/Neigung aus der Strecke nicht verfälscht.
  - `Outpost.Traffic.ObstacleStopHornReverseGateCombatAndMissingFiles`: prüft zusätzlich, dass fehlende 3D-Modelle 0 Trucks und 0 Platzhalter spawnen.

---

## 6. Nachtrag nach Gegenprüfung von `13e6d1b` (N1, N2 & Hänger-Ratentest)

### N1 — Direktstart ohne Hauptmenü stellt gespeicherte Position wieder her
- **Dateien:** `game/Source/Outpost/OutpostGameMode.cpp`, `game/Source/Outpost/Tests/OutpostSaveSessionTests.cpp`
- **Ursache:** Bei `outpost.StartInMenu 0` oder Autopilot spawnt `RestartPlayer` die Figur noch vor dem Laden des Offline-Profils am Standard-Startpunkt; `InitializeStandalonePlayerLoadoutIfReady` lud danach zwar das Profil, setzte die Figur aber nicht an die gespeicherte Position.
- **Lösung:** `InitializeStandalonePlayerLoadoutIfReady` merkt sich `bJustLoadedProfile` (nur beim tatsächlichen Erstladen `!Save->HasLoadedAnyProfile()`) und ruft danach einmalig `TeleportPlayerToSafeSpawn(NewPlayer, 0)` auf — aber nur, wenn `bUseGraybox && !bDistributedSpawns && ActivePlayerSpawnIndex == INDEX_NONE && NewPlayer->GetPawn()`. Ein ausdrücklich gewählter `Spawn`, der Schießraum (`range`) oder verteilte Bots behalten Vorrang.
- **Neuer Test (`OutpostSaveSessionTests.cpp`):** `Outpost.Session.DirectStartWithoutMenuRestoresSavedPosition` — prüft Direktstart (`outpost.StartInMenu 0`) in Graybox (stellt Position + Yaw wieder her), mit ausdrücklichem `SetActiveSpawnPoint("0")` (bleibt am gewählten Spawn) und im Schießraum (`SetRoomMode(false)`, bleibt im Schießraum).

### N2 — Monotone Waffenwechsel-Sequenz auf Server & Client (zyklisch 1..65535)
- **Dateien:** `game/Source/Outpost/OutpostCharacter.h`, `game/Source/Outpost/OutpostCharacter.cpp`, `game/Source/Outpost/Tests/OutpostWeaponTests.cpp`
- **Ursache:** Bei zwei oder drei schnellen Wechseln unter 150 ms Laufzeit überschrieb `OnRep_ServerWeaponSwapSeq` die neuere lokale `ClientWeaponSwapSeq` mit der verspäteten Antwort eines früheren Wechsels, sodass ehrliche Schüsse abgelehnt wurden. Umgekehrt konnte `ApplyAuthoritativeWeaponSwap` auf dem Server bei gleichzeitigem Inventarwechsel auf eine ältere Client-`SwapSeq` zurückspringen, was zusammen mit einer reinen „nur neuere“-Prüfung am Client dauerhaft gesperrt hätte.
- **Lösung (beide Seiten gemeinsam):**
  - Zyklische Arithmetik auf `1..65535` (Überlauf `65535 -> 1`): `AdvanceWeaponSwapSeq`, `IsWeaponSwapSeqNewer` (Vorwärtsdistanz `1..32767` mod 65535).
  - **Server (`ResolveNextServerWeaponSwapSeq`):** `ServerWeaponSwapSeq` geht niemals rückwärts — ist `RequestedSwapSeq` echt neuer als `CurrentServerSeq`, wird sie übernommen, sonst streng `+1` vorgerückt (auch wenn ein Inventarwechsel gleichzeitig hochgezählt hat).
  - **Client (`ResolveClientWeaponSwapSeqOnRep`):** `OnRep_ServerWeaponSwapSeq` rückt `ClientWeaponSwapSeq` nur noch vorwärts; verspätete Antworten früherer Wechsel setzen sie nie zurück.
  - **Abgelehnte Renn-Wechsel (`ClientSyncWeaponSwapSeq` / `ResolveClientWeaponSwapSeqOnRejection`):** Wird ein `ServerSelectWeapon`-RPC abgelehnt (z. B. weil der Server Slot 0 gleichzeitig per Inventar geleert hat), verändert der Server `ServerWeaponSwapSeq` und Schussguthaben nicht, sendet aber `ClientSyncWeaponSwapSeq(ServerWeaponSwapSeq, SwapSeq)`. Der Client gleicht sich genau dann auf `AuthoritativeSeq` ab, wenn er inzwischen keinen noch neueren Wechsel gesendet hat — so ist dauerhafte Sperre ausgeschlossen.
- **Neuer Test (`OutpostWeaponTests.cpp`):** `Outpost.Weapons.RapidSwapSeqLagInventoryAndWrapAround` — prüft 2 und 3 schnelle Wechsel mit verspäteter Antwort, gleichzeitigen Client- + doppelten Server-Inventarwechsel, abgelehnten Renn-Wechsel und Überlauf `65535 -> 1 -> 2` (sowohl als reine Funktions- als auch als echte Welt-Tests).

### Rückdatierung beim gepufferten Schuss (`OutpostCharacter.cpp:2969`, unverändert)
- Die 0,15-s-Klammerung (`FMath::Min(Now, FMath::Max(ServerWeaponSwapReadyTime, Now - 0.15))`) blieb wie vorgegeben **unverändert**.
- **Neuer Test (`OutpostWeaponTests.cpp`):** `Outpost.Weapons.BufferedSwapBackdateRateBoundWithHitches` — prüft über längere Folgen mit wiederholten Server-Hängern (150 ms, 250 ms, 380 ms) für Pistole und Gewehr (rein und im echten Welt-Test), dass zu jedem Zeitpunkt nie mehr Schüsse akzeptiert werden als `floor((ZeitSeitBereitschaft + 0,050) / Intervall) + 1`.
- **7f5a804-Abgleich:** Streuung, Rückstoß, Handlage, Mündung, Kamera, Feuerrate und 0,12-s-Wechselzeit für Gewehr und Pistole unverändert.
