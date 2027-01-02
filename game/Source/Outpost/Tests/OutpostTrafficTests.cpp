#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostEnemyRules.h"
#include "OutpostNpc.h"
#include "OutpostShapes.h"
#include "OutpostTraffic.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficConfigAndRulesTest,
	"Outpost.Traffic.ConfigZufahrtOutlookVehicleAndRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficConfigAndRulesTest::RunTest(const FString&)
{
	// 1. Load real Content/Data/traffic.json & verify Zufahrt.json route + outlook.vehicle schemas
	FOutpostTrafficConfig Cfg;
	FString Warn;
	const FString TrafficPath = FPaths::ProjectContentDir() / TEXT("Data/traffic.json");
	if (!TestTrue(TEXT("traffic.json loads cleanly"), OutpostTrafficRules::LoadConfigFromFile(TrafficPath, Cfg, &Warn)))
	{
		AddError(Warn);
		return false;
	}
	TestEqual(TEXT("Single-lane route enforces max 1 concurrent truck"), Cfg.Schedule.MaxConcurrentTrucks, 1);
	TestTrue(TEXT("Departure cadence is 240 s"), FMath::IsNearlyEqual(Cfg.Schedule.CadenceSeconds, 240.0, 0.1));
	TestEqual(TEXT("Body mesh is SM_Outlook_Lastwagen"), Cfg.Vehicle.BodyMeshName, FString(TEXT("SM_Outlook_Lastwagen")));
	TestEqual(TEXT("Wheel mesh is SM_Outlook_Rad"), Cfg.Vehicle.WheelMeshName, FString(TEXT("SM_Outlook_Rad")));
	TestEqual(TEXT("Exactly 6 wheels defined"), Cfg.Vehicle.Wheels.Num(), 6);
	TestTrue(TEXT("Wheel radius is 74.3 cm"), FMath::IsNearlyEqual(Cfg.Vehicle.Wheels[0].RadiusCm, 74.3f, 0.05f));
	TestTrue(TEXT("Front maxSteerDeg is 35 deg"), FMath::IsNearlyEqual(Cfg.Vehicle.MaxSteerDeg, 35.f, 0.05f));
	TestTrue(TEXT("Driver seat parsed"), Cfg.Vehicle.DriverSeat.bValid);
	TestTrue(TEXT("Passenger seat parsed"), Cfg.Vehicle.PassengerSeat.bValid);
	TestEqual(TEXT("Preview-only indices list contains 7 static preview entries"), Cfg.Route.PreviewOnlyIndices.Num(), 7);
	TestTrue(TEXT("ShouldSkipPreviewInstance skips ownerIndex 77"), OutpostTrafficRules::ShouldSkipPreviewInstance(Cfg.Route, 77));
	TestTrue(TEXT("ShouldSkipPreviewLightByOwner skips preview truck lights"), OutpostTrafficRules::ShouldSkipPreviewLightByOwner(Cfg.Route, 77));
	TestFalse(TEXT("ShouldSkipPreviewInstance keeps real road mast index 30"), OutpostTrafficRules::ShouldSkipPreviewInstance(Cfg.Route, 30));

	int32 HeadCount = 0, TailCount = 0;
	for (const FOutpostTrafficLightDef& L : Cfg.Vehicle.Lights)
	{
		if (L.Role == FName(TEXT("head"))) { ++HeadCount; }
		else if (L.Role == FName(TEXT("tail"))) { ++TailCount; }
	}
	TestEqual(TEXT("Exactly 2 headlights (role: head)"), HeadCount, 2);
	TestEqual(TEXT("Exactly 2 taillights (role: tail)"), TailCount, 2);

	// 2. Verify Zufahrt.json (with lights + previewOnlyIndices) and World/core.json -> outlook.vehicle readers
	const FString TempZufahrtPath = FPaths::ProjectSavedDir() / TEXT("OutpostTrafficTest_Zufahrt.json");
	const FString TempZufahrtJson = TEXT(R"({
		"lights": [
			{ "ownerIndex": 30, "kind": "point" },
			{ "ownerIndex": 77, "kind": "point" },
			{ "ownerIndex": 77, "kind": "point" }
		],
		"route": {
			"ownerIndex": 77,
			"widthCm": 400,
			"truckCm": [905, 304, 361],
			"switch": "convoy",
			"spawnIntervalS": 240,
			"direction": "gate-deck-gate",
			"turn": { "cm": [-3800, -19750, 800], "radiusCm": 740, "steeringDeg": 34.55 },
			"previewOnlyIndices": [77, 78, 79, 80, 81, 82, 83],
			"stops": [{ "index": 0, "seconds": 3 }, { "index": 2, "seconds": 1.5 }],
			"samples": [
				{ "cm": [-4000, -10200, 114.3], "yaw": -90.0, "pitch": 4.48, "gear": 1, "holdS": 3 },
				{ "cm": [-4000, -15000, 480.0], "yaw": -90.0, "pitch": 4.48, "gear": 1, "holdS": 0 },
				{ "cm": [-3728, -20364, 801.4], "yaw": -54.0, "pitch": 0.0,  "gear": 1, "holdS": 1.5 },
				{ "cm": [-4018, -19984, 801.4], "yaw": -18.0, "pitch": 0.0,  "gear": -1, "holdS": 1.5 },
				{ "cm": [-4000, -10200, 114.3], "yaw":  90.0, "pitch": -4.48, "gear": 1, "holdS": 3 }
			]
		}
	})");
	FFileHelper::SaveStringToFile(TempZufahrtJson, *TempZufahrtPath);
	FOutpostTrafficRouteDef ParsedZufahrt;
	TestTrue(TEXT("LoadZufahrtRouteFromFile reads Zufahrt.json cleanly"),
		OutpostTrafficRules::LoadZufahrtRouteFromFile(TempZufahrtPath, ParsedZufahrt, nullptr, &Warn));
	TestEqual(TEXT("Parsed 5 route samples"), ParsedZufahrt.Samples.Num(), 5);
	TestEqual(TEXT("Matched exactly 2 preview-only light indices"), ParsedZufahrt.PreviewOnlyLightIndices.Num(), 2);
	IFileManager::Get().Delete(*TempZufahrtPath);

	// 3. Compile route path and check holdS pauses, reverse gear negative wheel travel & completion
	FOutpostTrafficCompiledPath Path;
	if (!TestTrue(TEXT("BuildCompiledPath succeeds"), OutpostTrafficRules::BuildCompiledPath(Cfg.Route, Cfg.Schedule, Path, &Warn)))
	{
		AddError(Warn);
		return false;
	}
	TestTrue(TEXT("Compiled single-lane route has full round-trip length"), Path.TotalLengthCm > 18000.f);
	TestTrue(TEXT("Hold window exists at sample 0 (3 s)"), Path.DepartTimeAtSample[0] >= 2.9);

	float Dist = 0.f, Speed = 0.f;
	bool bAtHold = false, bFinished = false;
	OutpostTrafficRules::EvaluateUndisturbedSchedule(Path, Cfg.Schedule, 1.0, Dist, Speed, bAtHold, bFinished);
	TestTrue(TEXT("Truck holds stationary during sample 0 holdS"), bAtHold && FMath::IsNearlyZero(Speed));

	// Check reverse gear segment in 5-point turn decrements CumulativeSignedTravelCm!
	bool bFoundReverseSegment = false;
	for (int32 i = 1; i < Path.Samples.Num(); ++i)
	{
		if (Path.Samples[i].Gear < 0)
		{
			bFoundReverseSegment = true;
			TestTrue(TEXT("Reverse gear (-1) counts signed wheel travel NEGATIVE per zufahrt.md"),
				Path.CumulativeSignedTravelCm[i] < Path.CumulativeSignedTravelCm[i - 1]);
			break;
		}
	}
	TestTrue(TEXT("Route contains 5-point turn reverse gear segment"), bFoundReverseSegment);

	OutpostTrafficRules::EvaluateUndisturbedSchedule(Path, Cfg.Schedule, Path.TotalTripDurationSeconds + 1.0, Dist, Speed, bAtHold, bFinished);
	TestTrue(TEXT("Truck finishes cleanly after full trip"), bFinished);

	// 4. Exact kern-einbau.md wheel pitch, curve arc scale, Ackermann steering & shadow LOD rules
	TestTrue(TEXT("Right wheel (spinSign +1) rolls +180 deg after pi*R travel"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(74.3f * PI, 74.3f, 1.f), 180.f, 0.05f));
	TestTrue(TEXT("Left wheel (spinSign -1) rolls -180 deg after pi*R travel"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(74.3f * PI, 74.3f, -1.f), -180.f, 0.05f));
	TestTrue(TEXT("Reverse travel (-pi*R) flips wheel pitch sign cleanly"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(-74.3f * PI, 74.3f, 1.f), -180.f, 0.05f));
	TestTrue(TEXT("Steer angle clamps to <= 35 deg on tight curves"),
		FMath::Abs(OutpostTrafficRules::ComputeWheelSteerAngleDegrees(0.01f, 509.5f, 117.7f, 35.f)) <= 35.01f);
	TestTrue(TEXT("Curve inner wheel travels shorter arc than outer wheel"),
		OutpostTrafficRules::ComputeWheelCurveArcScale(0.001f, 117.7f) < OutpostTrafficRules::ComputeWheelCurveArcScale(0.001f, -117.7f));
	TestTrue(TEXT("Headlight shadows enabled near on High quality"), OutpostTrafficRules::ShouldCastHeadlightShadows(1200.f, 3200.f, 2));
	TestFalse(TEXT("Headlight shadows disabled in distance"), OutpostTrafficRules::ShouldCastHeadlightShadows(4500.f, 3200.f, 2));
	TestFalse(TEXT("Headlight shadows disabled on Low quality"), OutpostTrafficRules::ShouldCastHeadlightShadows(500.f, 3200.f, 0));

	// 5. Missing/invalid files fail gracefully with warnings
	FOutpostTrafficConfig BadCfg;
	FString BadWarn;
	TestFalse(TEXT("Missing traffic.json returns false"),
		OutpostTrafficRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/does_not_exist_traffic.json"), BadCfg, &BadWarn));
	TestFalse(TEXT("Missing file reports diagnostic warning"), BadWarn.IsEmpty());

	FOutpostTrafficRouteDef EmptyRoute;
	FOutpostTrafficCompiledPath BadPath;
	BadWarn.Empty();
	TestFalse(TEXT("Empty route samples rejected cleanly"),
		OutpostTrafficRules::BuildCompiledPath(EmptyRoute, Cfg.Schedule, BadPath, &BadWarn));
	TestFalse(TEXT("Empty route reports diagnostic warning"), BadWarn.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficSyncLateJoinAndPhaseGateTest,
	"Outpost.Traffic.TwoClientsSyncLateJoinAndPhaseGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficSyncLateJoinAndPhaseGateTest::RunTest(const FString&)
{
	FTestWorldWrapper ServerWorldWrap;
	FTestWorldWrapper ClientAWrap;
	FTestWorldWrapper ClientBWrap;
	FTestWorldWrapper LateJoinWrap;
	if (!TestTrue(TEXT("Create Server world"), ServerWorldWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Client A world"), ClientAWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Client B world"), ClientBWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Late-Join world"), LateJoinWrap.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	ServerWorldWrap.BeginPlayInTestWorld();
	ClientAWrap.BeginPlayInTestWorld();
	ClientBWrap.BeginPlayInTestWorld();
	LateJoinWrap.BeginPlayInTestWorld();

	UOutpostTrafficSubsystem* ServerSys = UOutpostTrafficSubsystem::Find(ServerWorldWrap.GetTestWorld());
	UOutpostTrafficSubsystem* ClientASys = UOutpostTrafficSubsystem::Find(ClientAWrap.GetTestWorld());
	UOutpostTrafficSubsystem* ClientBSys = UOutpostTrafficSubsystem::Find(ClientBWrap.GetTestWorld());
	UOutpostTrafficSubsystem* LateJoinSys = UOutpostTrafficSubsystem::Find(LateJoinWrap.GetTestWorld());
	if (!TestNotNull(TEXT("Server TrafficSubsystem"), ServerSys)
		|| !TestNotNull(TEXT("ClientA TrafficSubsystem"), ClientASys)
		|| !TestNotNull(TEXT("ClientB TrafficSubsystem"), ClientBSys)
		|| !TestNotNull(TEXT("LateJoin TrafficSubsystem"), LateJoinSys))
	{
		return false;
	}

	// 1. No traffic before phase "Fertig" (Ruine / Vorposten)
	ServerSys->StepTrafficForTest(12.0, /*bExplicitFertigUnlocked=*/false, false);
	TestEqual(TEXT("Zero trucks before phase Fertig"), ServerSys->GetActiveTruckCount(), 0);
	TestEqual(TEXT("Zero trucks in server plan before Fertig"), ServerSys->GetCurrentPlanSnapshot().ActiveTrucks.Num(), 0);

	// 2. Unlock in phase "Fertig" -> single truck spawns on single-lane road, Relay actor created
	ServerSys->StepTrafficForTest(15.0, /*bExplicitFertigUnlocked=*/true, false);
	TestEqual(TEXT("Exactly one truck spawns on single-lane road in Fertig"), ServerSys->GetActiveTruckCount(), 1);
	TestNotNull(TEXT("AOutpostTrafficRelay spawned on server"), AOutpostTrafficRelay::Find(ServerWorldWrap.GetTestWorld()));

	const FOutpostTrafficPlanSnapshot Snapshot = ServerSys->GetCurrentPlanSnapshot();
	TestEqual(TEXT("Single-lane snapshot carries strictly <= 1 truck"), Snapshot.ActiveTrucks.Num(), 1);

	// 3. Same server time on two independent clients -> IDENTICAL location, rotation & wheel angles
	ClientASys->SyncClientFromSnapshotForTest(20.0, Snapshot, 2);
	ClientBSys->SyncClientFromSnapshotForTest(20.0, Snapshot, 2);

	TArray<AOutpostTrafficTruck*> TrucksA, TrucksB;
	ClientASys->GetActiveTrucks(TrucksA);
	ClientBSys->GetActiveTrucks(TrucksB);
	if (TestEqual(TEXT("Client A has 1 truck"), TrucksA.Num(), 1)
		&& TestEqual(TEXT("Client B has 1 truck"), TrucksB.Num(), 1))
	{
		AOutpostTrafficTruck* TA = TrucksA[0];
		AOutpostTrafficTruck* TB = TrucksB[0];
		TestEqual(TEXT("Both clients show identical TruckId"), TA->GetTruckId(), TB->GetTruckId());
		TestTrue(TEXT("Client A and Client B have identical world position at same server time"),
			FVector::Dist(TA->GetActorLocation(), TB->GetActorLocation()) < 0.05f);
		TestTrue(TEXT("Client A and Client B have identical rotation at same server time"),
			TA->GetActorRotation().Equals(TB->GetActorRotation(), 0.05f));

		// 4. Physical, combat & lighting invariants
		TestEqual(TEXT("Truck has 6 separate wheel nodes"), TA->GetWheelCount(), 6);
		TestEqual(TEXT("Truck has 2 real headlights (<= 2)"), TA->GetHeadlightCount(), 2);
		TestEqual(TEXT("Truck has 2 near-only taillights"), TA->GetTaillightCount(), 2);
		TestFalse(TEXT("Truck cannot be damaged"), TA->CanBeDamaged());
		FDamageEvent Dmg;
		TestEqual(TEXT("Truck TakeDamage returns 0"), TA->TakeDamage(80.f, Dmg, nullptr, nullptr), 0.f);
		TestTrue(TEXT("Truck carries RescueDroneTag so enemies ignore it"), TA->Tags.Contains(OutpostEnemyRules::RescueDroneTag));
		TestFalse(TEXT("Enemies ignore truck as combat target"), OutpostEnemyRules::IsStandingCombatTarget(true, TA->Tags));

		TArray<UPrimitiveComponent*> Prims;
		TA->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* P : Prims)
		{
			TestFalse(TEXT("No primitive simulates physics"), P->IsSimulatingPhysics());
		}
		if (TestNotNull(TEXT("ChassisCollider present"), TA->GetChassisCollider()))
		{
			TestEqual(TEXT("Bullets bounce off ChassisCollider"),
				TA->GetChassisCollider()->GetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE), ECR_Block);
		}
		if (TestNotNull(TEXT("CargoBedCollider present"), TA->GetCargoBedCollider()))
		{
			TestEqual(TEXT("Bullets bounce off CargoBedCollider"),
				TA->GetCargoBedCollider()->GetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE), ECR_Block);
			TestEqual(TEXT("Cargo bed supports player step-up"), TA->GetCargoBedCollider()->CanCharacterStepUpOn, TEnumAsByte<ECanBeCharacterBase>(ECB_Yes));
		}

		// Left vs right wheels spin with opposite local pitch signs per kern-einbau.md (spinSign -1 vs +1)
		const FRotator LeftFront = TA->GetWheelRelativeRotation(4);
		const FRotator RightFront = TA->GetWheelRelativeRotation(5);
		TestTrue(TEXT("Left and right front wheels have opposite local pitch signs"),
			LeftFront.Pitch * RightFront.Pitch < 0.f);

		// Headlight shadows & taillights disable cleanly in the distance
		const FOutpostTrafficTruckSample Sample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Snapshot.ActiveTrucks[0], ClientASys->GetCompiledPath(), ClientASys->GetConfig().Schedule, ClientASys->GetConfig().Vehicle, 20.0);
		TA->ApplyTrafficSample(Sample, 0.05f, ClientASys->GetConfig().Schedule, 5000.f, 2);
		TestFalse(TEXT("Headlights disable shadows in the distance"), TA->AreHeadlightShadowsEnabled());
		TestFalse(TEXT("Taillights hide in the distance (near-only)"), TA->AreTaillightsVisible());
		TA->ApplyTrafficSample(Sample, 0.05f, ClientASys->GetConfig().Schedule, 800.f, 2);
		TestTrue(TEXT("Headlights enable shadows when near on High"), TA->AreHeadlightShadowsEnabled());
		TestTrue(TEXT("Taillights visible when near"), TA->AreTaillightsVisible());
	}

	// 5. Late joiner at t = 35.0 s immediately lands at exact same spot as Client A
	ClientASys->SyncClientFromSnapshotForTest(35.0, Snapshot, 2);
	LateJoinSys->SyncClientFromSnapshotForTest(35.0, Snapshot, 2);
	TArray<AOutpostTrafficTruck*> LateTrucks;
	ClientASys->GetActiveTrucks(TrucksA);
	LateJoinSys->GetActiveTrucks(LateTrucks);
	if (TestEqual(TEXT("Late joiner spawns active truck"), LateTrucks.Num(), 1) && TrucksA.Num() == 1)
	{
		TestTrue(TEXT("Late joiner truck matches existing client position exactly"),
			FVector::Dist(TrucksA[0]->GetActorLocation(), LateTrucks[0]->GetActorLocation()) < 0.05f);
	}

	ServerWorldWrap.DestroyTestWorld(true);
	ClientAWrap.DestroyTestWorld(true);
	ClientBWrap.DestroyTestWorld(true);
	LateJoinWrap.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficSafetyCombatAndMissingFilesTest,
	"Outpost.Traffic.ObstacleStopHornReverseGateCombatAndMissingFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficSafetyCombatAndMissingFilesTest::RunTest(const FString&)
{
	// Part A: Player standing ~6 m ahead -> stop, honk once, 0 damage, after 20 s reverse (or wait if behind blocked)
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create obstacle test world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)) { return false; }

		Traffic->StepTrafficForTest(10.0, true, false);
		TArray<AOutpostTrafficTruck*> Trucks;
		Traffic->GetActiveTrucks(Trucks);
		if (!TestEqual(TEXT("Truck active at t=10s"), Trucks.Num(), 1)) { return false; }

		AOutpostTrafficTruck* Truck = Trucks[0];
		const FVector TruckLoc = Truck->GetActorLocation();
		const FVector TruckFwd = Truck->GetActorForwardVector();

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float HalfLen = Traffic->GetConfig().Vehicle.ChassisLengthCm * 0.5f;
		const FVector BlockerPos = TruckLoc + TruckFwd * (HalfLen + 380.f) + FVector(0.f, 0.f, 92.f);
		AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), BlockerPos, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("Spawned blocking player"), Player)) { return false; }
		const float InitialHealth = Player->GetHealth();

		Traffic->StepTrafficForTest(10.5, true, false);
		const FOutpostTrafficPlanSnapshot SnapStop1 = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Truck stops for player ~6 m ahead"),
			SnapStop1.ActiveTrucks.Num() == 1 && SnapStop1.ActiveTrucks[0].bStoppedForObstacle);
		TestEqual(TEXT("Truck honks once on obstacle stop"), SnapStop1.ActiveTrucks[0].HornEventCount, 1);
		TestEqual(TEXT("Subsystem recorded 1 horn cue"), Traffic->GetTotalHornsPlayed(), 1);
		const float StoppedDist = SnapStop1.ActiveTrucks[0].StoppedAtDistanceCm;

		Traffic->StepTrafficForTest(20.5, true, false);
		const FOutpostTrafficPlanSnapshot SnapStop2 = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Truck holds safely while player remains in front"), SnapStop2.ActiveTrucks[0].bStoppedForObstacle);
		TestEqual(TEXT("Truck does not spam horn while waiting"), SnapStop2.ActiveTrucks[0].HornEventCount, 1);
		TestTrue(TEXT("Truck did not move forward into player"),
			FMath::IsNearlyEqual(SnapStop2.ActiveTrucks[0].StoppedAtDistanceCm, StoppedDist, 1.f));
		TestEqual(TEXT("Blocking player took zero damage"), Player->GetHealth(), InitialHealth);

		// Spawn NPC behind the truck at t=31.5 s (> 20 s blocked): behind is ALSO blocked -> keeps waiting safely!
		const FVector RearBlockerPos = TruckLoc - TruckFwd * (HalfLen + 350.f) + FVector(0.f, 0.f, 92.f);
		AOutpostNpc* RearNpc = World->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), RearBlockerPos, FRotator::ZeroRotator, Params);
		TestNotNull(TEXT("Spawned rear blocking NPC"), RearNpc);
		Traffic->StepTrafficForTest(31.5, true, false);
		TestFalse(TEXT("Truck keeps waiting safely instead of reversing into rear NPC"),
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0].bReversingOut);

		// Clear rear NPC -> after >= 20 s blocked with clear rear, truck reverses slowly back along the single lane!
		RearNpc->Destroy();
		Traffic->StepTrafficForTest(32.0, true, false);
		TestTrue(TEXT("Truck begins slow reverse after >= 20 s blocked once rear is clear"),
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0].bReversingOut);
		Traffic->StepTrafficForTest(36.0, true, false);
		const FOutpostTrafficTruckSample RevSample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0],
			Traffic->GetCompiledPath(), Traffic->GetConfig().Schedule, Traffic->GetConfig().Vehicle, 36.0);
		TestTrue(TEXT("Reversing truck moves smoothly backwards"), RevSample.PathDistanceCm < StoppedDist - 100.f);

		TestFalse(TEXT("Player riding on cargo bed does not trigger obstacle stop"),
			OutpostTrafficRules::IsActorInObstacleCorridor(
				TruckLoc, Truck->GetActorRotation(),
				TruckLoc + Truck->GetActorRotation().RotateVector(Traffic->GetConfig().Vehicle.CargoBedCenterCm + FVector(0.f, 0.f, 95.f)),
				false, 600.f, 220.f, HalfLen, Traffic->GetConfig().Vehicle));

		WorldWrap.DestroyTestWorld(true);
	}

	// Part B: Gate combat -> no new truck spawns; returning truck stops outside gate combat zone and retreats back up ramp
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create gate combat test world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)) { return false; }

		// No new truck spawns if gate combat is already active
		Traffic->StepTrafficForTest(5.0, true, /*bExplicitGateCombat=*/true);
		TestEqual(TEXT("No new truck spawns during gate combat"), Traffic->GetActiveTruckCount(), 0);

		// Start truck calmly in slot 1 (t = 245 s), let it complete turnaround and return toward North Gate while gate combat erupts
		Traffic->StepTrafficForTest(245.0, true, false);
		TestEqual(TEXT("Truck spawned when gate is calm"), Traffic->GetActiveTruckCount(), 1);

		const float ReturnGateHoldDist = FMath::Max(
			Traffic->GetCompiledPath().ReturnLegStartDistanceCm,
			Traffic->GetCompiledPath().TotalLengthCm - Traffic->GetConfig().Schedule.GateCombatHoldOffsetCm);

		bool bSawAbort = false;
		const double MaxTrip = Traffic->GetCompiledPath().TotalTripDurationSeconds;
		for (double T = 246.0; T <= 240.0 + MaxTrip + 5.0; T += 1.0)
		{
			Traffic->StepTrafficForTest(T, true, /*bExplicitGateCombat=*/true);
			const FOutpostTrafficPlanSnapshot Snap = Traffic->GetCurrentPlanSnapshot();
			if (!Snap.ActiveTrucks.IsEmpty() && Snap.ActiveTrucks[0].bAbortingForGateCombat)
			{
				bSawAbort = true;
				TestTrue(TEXT("Returning truck stopped outside gate combat zone before reaching North Gate"),
					Snap.ActiveTrucks[0].AbortStartDistanceCm <= ReturnGateHoldDist + 650.f);
				break;
			}
		}
		TestTrue(TEXT("Returning truck stops outside gate combat zone and retreats back up ramp"), bSawAbort);

		// Missing config file disables traffic gracefully with warning and 0 crashes
		TestFalse(TEXT("Loading missing traffic file fails gracefully"),
			Traffic->LoadTrafficConfig(FPaths::ProjectContentDir() / TEXT("Data/missing_road_file.json")));
		TestFalse(TEXT("Traffic disabled when data file missing"), Traffic->IsTrafficEnabled());
		TestFalse(TEXT("Missing data warning recorded"), Traffic->GetLastMissingDataWarning().IsEmpty());
		Traffic->StepTrafficForTest(300.0, true, false);
		TestEqual(TEXT("Zero trucks spawned when data file missing"), Traffic->GetActiveTruckCount(), 0);

		WorldWrap.DestroyTestWorld(true);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
