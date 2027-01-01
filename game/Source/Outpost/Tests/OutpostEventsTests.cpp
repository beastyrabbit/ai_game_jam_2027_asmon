#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostEvents.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostScene.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsLukeTest,
	"Outpost.Events.LukeOeffnen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsLukeTest::RunTest(const FString&)
{
	const FString LandingPath = FPaths::ProjectContentDir() / TEXT("Data/World/landing/szene.json");
	TArray<FOutpostHatchKey> Keys;
	TArray<FOutpostLandingEffectAnchor> Effects;
	FVector A1Push = FVector::ZeroVector;
	FString Err;
	if (!TestTrue(FString::Printf(TEXT("landing event data parsed (%s)"), *Err),
		OutpostEventRules::ParseLandingEventData(LandingPath, Keys, Effects, A1Push, &Err)))
	{
		return false;
	}

	TestEqual(TEXT("hatch has all 39 keyframes"), Keys.Num(), 39);
	TestTrue(TEXT("landing effects include steam and soot anchors"), Effects.Num() == 14);
	TestTrue(TEXT("a1PushCm pushes 350 cm west"), A1Push.Equals(FVector(-350.f, 0.f, 0.f), 0.1f));

	// Before impact: starts at keys[0] with collision disabled.
	FVector Pos;
	float Roll = -1.f;
	bool bCol = true;
	OutpostEventRules::EvaluateHatchPose(Keys, false, 0.0, Pos, Roll, bCol);
	TestTrue(TEXT("initial pose matches key[0]"), Pos.Equals(Keys[0].PosCm, 0.01f) && FMath::IsNearlyEqual(Roll, 0.f, 0.01f));
	TestFalse(TEXT("collision disabled before hatch opens"), bCol);

	// Mid-flight: interpolated pose, collision still disabled.
	OutpostEventRules::EvaluateHatchPose(Keys, true, 0.30, Pos, Roll, bCol);
	TestTrue(TEXT("mid-flight roll strictly between 0 and 90"), Roll > 1.f && Roll < 89.f);
	TestFalse(TEXT("collision still disabled mid-flight"), bCol);

	// Final rest pose (and late joiners long after trigger): matches last keyframe, collision active.
	OutpostEventRules::EvaluateHatchPose(Keys, true, 120.0, Pos, Roll, bCol);
	TestTrue(TEXT("final pose matches last keyframe (roll 90)"), Pos.Equals(Keys.Last().PosCm, 0.01f) && FMath::IsNearlyEqual(Roll, 90.f, 0.01f));
	TestTrue(TEXT("collision enabled only in final rest pose"), bCol);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsRaeumerTest,
	"Outpost.Events.RaeumerSchieben",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsRaeumerTest::RunTest(const FString&)
{
	const FString RaeumerPath = FPaths::ProjectContentDir() / TEXT("Data/World/raeumer/raeumer.json");
	FOutpostRaeumerTrackConfig Track;
	FOutpostRaeumerLiftConfig Lift;
	FOutpostRaeumerPaperConfig Paper;
	FString Err;
	if (!TestTrue(FString::Printf(TEXT("raeumer event data parsed (%s)"), *Err),
		OutpostEventRules::ParseRaeumerEventData(RaeumerPath, Track, Lift, Paper, &Err)))
	{
		return false;
	}

	TestEqual(TEXT("44 track links per side"), Track.LinksPerSide, 44);

	// Track loop poses: top straight, front semicircle midpoint, bottom straight, rear semicircle midpoint.
	const float Straight = Track.FrontXCm - Track.RearXCm;
	const float Arc = PI * Track.RadiusCm;
	float X = 0.f, Z = 0.f, Pitch = 0.f;

	OutpostEventRules::EvaluateTrackLinkPose(Track, 0.f, 100.f, X, Z, Pitch);
	TestTrue(TEXT("top straight X=rear+100, Z=center+R, pitch=0"),
		FMath::IsNearlyEqual(X, Track.RearXCm + 100.f, 0.1f)
		&& FMath::IsNearlyEqual(Z, Track.CenterZCm + Track.RadiusCm, 0.1f)
		&& FMath::IsNearlyEqual(Pitch, 0.f, 0.1f));

	OutpostEventRules::EvaluateTrackLinkPose(Track, 0.f, Straight + Arc * 0.5f, X, Z, Pitch);
	TestTrue(TEXT("front semicircle midpoint X=front+R, Z=center, pitch=-90"),
		FMath::IsNearlyEqual(X, Track.FrontXCm + Track.RadiusCm, 0.2f)
		&& FMath::IsNearlyEqual(Z, Track.CenterZCm, 0.2f)
		&& FMath::IsNearlyEqual(Pitch, -90.f, 0.2f));

	OutpostEventRules::EvaluateTrackLinkPose(Track, 0.f, Straight + Arc + 100.f, X, Z, Pitch);
	TestTrue(TEXT("bottom straight Z=center-R, pitch=-180"),
		FMath::IsNearlyEqual(Z, Track.CenterZCm - Track.RadiusCm, 0.2f)
		&& FMath::IsNearlyEqual(Pitch, -180.f, 0.2f));

	// Lift arms & upright blade: 0 rad vs maxRad (0.208 rad -> ~77 cm rise).
	float ArmPitch0 = 0.f, BladeX0 = 0.f, BladeZ0 = 0.f;
	float ArmPitchMax = 0.f, BladeXMax = 0.f, BladeZMax = 0.f;
	OutpostEventRules::EvaluateRaeumerLiftPose(Lift, 0.f, ArmPitch0, BladeX0, BladeZ0);
	OutpostEventRules::EvaluateRaeumerLiftPose(Lift, Lift.MaxRad, ArmPitchMax, BladeXMax, BladeZMax);
	TestTrue(TEXT("blade lift height ~76.6 cm"), FMath::IsNearlyEqual(BladeZMax - BladeZ0, 76.6f, 2.f));
	TestTrue(TEXT("arm pitch positive in degrees"), ArmPitchMax > 11.f && ArmPitchMax < 12.5f);

	// Prayer strips oscillate smoothly around -biasRad.
	const float P0 = OutpostEventRules::EvaluatePrayerStripPitchDeg(Paper, 0.0, 0.f);
	const float P1 = OutpostEventRules::EvaluatePrayerStripPitchDeg(Paper, Paper.PeriodSeconds * 0.25, 0.f);
	TestTrue(TEXT("prayer strips swing negatively with pitch"), P0 < 0.f && P1 < P0);

	// Push progress: 0 before trigger, smooth (0..1) mid-push, exactly 1 for late joiners.
	TestEqual(TEXT("progress 0 before trigger"), OutpostEventRules::EvaluateRaeumerPushProgress(false, 2.0), 0.f);
	const float Mid = OutpostEventRules::EvaluateRaeumerPushProgress(true, OutpostEventRules::RaeumerPushDurationSeconds * 0.5f);
	TestTrue(TEXT("progress ~0.5 mid-push"), FMath::IsNearlyEqual(Mid, 0.5f, 0.05f));
	TestEqual(TEXT("progress 1 after push (late joiner)"), OutpostEventRules::EvaluateRaeumerPushProgress(true, 600.0), 1.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsClockAndBellTest,
	"Outpost.Events.UhrUndGlocke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsClockAndBellTest::RunTest(const FString&)
{
	const FString BastionPath = FPaths::ProjectContentDir() / TEXT("Data/World/bastion/szene.json");
	FOutpostClockConfig Clock;
	FString Err;
	if (!TestTrue(FString::Printf(TEXT("clock event data parsed (%s)"), *Err),
		OutpostEventRules::ParseClockEventData(BastionPath, Clock, &Err)))
	{
		return false;
	}

	TestTrue(TEXT("minute rate is 0.1 deg/s"), FMath::IsNearlyEqual(Clock.MinuteDegPerSec, 0.1f, 1e-4f));
	TestTrue(TEXT("hour rate is 0.008333 deg/s"), FMath::IsNearlyEqual(Clock.HourDegPerSec, 0.0083333333f, 1e-5f));
	TestTrue(TEXT("clapper amplitude 24 deg, cycle 1.68 s"),
		FMath::IsNearlyEqual(Clock.ClapperAmplitudeDeg, 24.f, 0.01f) && FMath::IsNearlyEqual(Clock.ClapperCycleSeconds, 1.68f, 0.01f));

	// Before repair: hands stay fixed at 04:10 (delta 0).
	TestEqual(TEXT("minute hand stopped before uhr_starten"), OutpostEventRules::EvaluateClockHandDeltaDeg(false, 60.0, Clock.MinuteDegPerSec), 0.f);
	// After 60 seconds: minute moves +6 deg, hour moves +0.5 deg.
	TestTrue(TEXT("minute hand moves +6 deg in 60s"), FMath::IsNearlyEqual(OutpostEventRules::EvaluateClockHandDeltaDeg(true, 60.0, Clock.MinuteDegPerSec), 6.f, 0.01f));
	TestTrue(TEXT("hour hand moves +0.5 deg in 60s"), FMath::IsNearlyEqual(OutpostEventRules::EvaluateClockHandDeltaDeg(true, 60.0, Clock.HourDegPerSec), 0.5f, 0.01f));

	// Bell clapper for 1, 2 and 3 strikes: swings up to ~24 deg during active strikes and returns to 0 afterward.
	for (int32 Strikes = 1; Strikes <= 3; ++Strikes)
	{
		const float PeakAngle = OutpostEventRules::EvaluateClapperAngleDeg(Clock.ClapperCycleSeconds * 0.25, Strikes, Clock.ClapperAmplitudeDeg, Clock.ClapperCycleSeconds);
		TestTrue(FString::Printf(TEXT("%d strikes swings near +24 deg"), Strikes), PeakAngle > 20.f && PeakAngle <= 24.1f);
		const float LateAngle = OutpostEventRules::EvaluateClapperAngleDeg(Clock.ClapperCycleSeconds * (Strikes + 2), Strikes, Clock.ClapperAmplitudeDeg, Clock.ClapperCycleSeconds);
		TestEqual(FString::Printf(TEXT("%d strikes settles at 0 deg after ringing"), Strikes), LateAngle, 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsBodenBrechenTest,
	"Outpost.Events.BodenBrechen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsBodenBrechenTest::RunTest(const FString&)
{
	const FString DescentPath = FPaths::ProjectContentDir() / TEXT("Data/World/descent/szene.json");
	FOutpostCollapseConfig Collapse;
	FString Err;
	if (!TestTrue(FString::Printf(TEXT("descent collapse data parsed (%s)"), *Err),
		OutpostEventRules::ParseCollapseEventData(DescentPath, Collapse, &Err)))
	{
		return false;
	}

	TestTrue(TEXT("collapse hides bodenplatte_porter"), Collapse.HideZones.Contains(TEXT("bodenplatte_porter")));
	TestTrue(TEXT("collapse disables collision on bodenplatte_porter"), Collapse.DisableCollisionZones.Contains(TEXT("bodenplatte_porter")));
	TestTrue(TEXT("collapse shows bruch"), Collapse.ShowSwitches.Contains(TEXT("bruch")));

	// Cosmetic debris falls briefly during [0..1.8 s] and hides cleanly for late joiners.
	FVector Offset;
	FRotator Rot;
	TestTrue(TEXT("cosmetic debris visible at 0.5 s"), OutpostEventRules::EvaluateCosmeticDebris(0.5, 0, Offset, Rot));
	TestTrue(TEXT("cosmetic debris drops downward (Z < 0)"), Offset.Z < -50.f);
	TestFalse(TEXT("cosmetic debris hidden after fall completes (late joiner)"), OutpostEventRules::EvaluateCosmeticDebris(10.0, 0, Offset, Rot));

	// Integration check in a live test world: AOutpostEvents + AOutpostGate + AOutpostScene.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostEventsCollapseWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create events test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	AOutpostGate::SpawnAllGates(TestWorld);
	AOutpostGate* PlateGate = AOutpostGate::FindGate(TestWorld, TEXT("bodenplatte_porter"));
	TestNotNull(TEXT("bodenplatte_porter gate spawned"), PlateGate);
	if (PlateGate)
	{
		TestFalse(TEXT("bodenplatte_porter starts closed (blocking)"), PlateGate->IsOpen());
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostEvents* Events = TestWorld->SpawnActor<AOutpostEvents>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Scene && Events)
	{
		Scene->InitializeScene(nullptr, EOutpostCourtyardState::Ruine);
		Events->InitializeEvents(Scene);
		TestEqual(TEXT("landing effect anchors built"), Events->GetEffectAnchorCount(), 14);
		TestFalse(TEXT("floor not collapsed initially"), Events->IsFloorCollapsed());

		FOutpostWorldEventsState Triggered;
		Triggered.FloorBreakStartTime = 0.0;
		Events->SyncFromReplicatedState(Triggered);
		TestTrue(TEXT("floor collapse applied"), Events->IsFloorCollapsed());
		if (PlateGate)
		{
			TestTrue(TEXT("bodenplatte_porter gate opened (collision disabled)"), PlateGate->IsOpen());
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsRaeumerWallAndFinalStepSafetyTest,
	"Outpost.Events.RaeumerDoesNotTrapBetweenWallAndBlade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsRaeumerWallAndFinalStepSafetyTest::RunTest(const FString&)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostEventsRaeumerTrapWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create raeumer safety test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostEvents* Events = TestWorld->SpawnActor<AOutpostEvents>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Scene spawned"), Scene) && TestNotNull(TEXT("Events spawned"), Events))
	{
		Scene->InitializeScene(nullptr, EOutpostCourtyardState::Ruine);
		Events->InitializeEvents(Scene);

		const FVector BaseMarkerPos = Scene->GetRaeumerMarkerTransform().GetLocation();
		const FVector FinalOffset = Events->GetA1PushCm();
		const FBox FinalHazard = OutpostEventRules::ComputeRaeumerHazardBox(BaseMarkerPos, FinalOffset);
		const FVector TrapPos = BaseMarkerPos + FinalOffset + FVector(-200.f, 50.f, 100.f);

		// Part 1: Without walkable ground, bulldozer MUST pause for safety instead of forcing an unverified teleport into void!
		ACharacter* TrappedChar = TestWorld->SpawnActor<ACharacter>(TrapPos, FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Character spawned in blade path"), TrappedChar))
		{
			TestTrue(TEXT("Character starts inside bulldozer final hazard box"), FinalHazard.IsInside(TrappedChar->GetActorLocation()));

			// Trigger at StartTime = 0.0 (non-negative = actually triggered!) and evaluate at ServerTime = 100.0 (Progress == 1.0).
			FOutpostWorldEventsState Triggered;
			Triggered.RaeumerPushStartTime = 0.0;
			Events->SyncFromReplicatedState(Triggered);
			Events->EvaluateAtServerTimeForTests(100.0);

			TestTrue(TEXT("Without valid ground under escape spots, bulldozer pauses instead of forcing unsafe teleport"),
				Events->IsRaeumerPausedForSafety());
			TestEqual(TEXT("Paused bulldozer holds progress at 0"), Events->GetRaeumerAppliedProgress(), 0.f);

			// Part 2: Add real static ground floor + a blocking wall on preferred +Y side (between wall and blade).
			AActor* FloorActor = TestWorld->SpawnActor<AActor>(BaseMarkerPos + FVector(-200.f, 0.f, -20.f), FRotator::ZeroRotator, Params);
			if (FloorActor)
			{
				UBoxComponent* FloorBox = NewObject<UBoxComponent>(FloorActor, TEXT("RoadFloor"));
				FloorBox->SetBoxExtent(FVector(3000.f, 3000.f, 20.f));
				FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
				FloorBox->SetWorldLocation(BaseMarkerPos + FVector(-200.f, 0.f, -20.f));
				FloorActor->SetRootComponent(FloorBox);
				FloorBox->RegisterComponent();
			}
			AActor* BlockingWall = TestWorld->SpawnActor<AActor>(TrapPos + FVector(0.f, 140.f, 0.f), FRotator::ZeroRotator, Params);
			if (BlockingWall)
			{
				UBoxComponent* WallBox = NewObject<UBoxComponent>(BlockingWall, TEXT("WallCollider"));
				WallBox->SetBoxExtent(FVector(500.f, 110.f, 300.f));
				WallBox->SetCollisionProfileName(TEXT("BlockAll"));
				WallBox->SetWorldLocation(TrapPos + FVector(0.f, 140.f, 0.f));
				BlockingWall->SetRootComponent(WallBox);
				WallBox->RegisterComponent();
			}

			// Re-evaluate at ServerTime = 100.0 (Progress == 1.0): must evacuate to opposite/rear walkable spot and resume to 1.0!
			Events->EvaluateAtServerTimeForTests(100.0);
			const FVector AfterPos = TrappedChar->GetActorLocation();
			TestFalse(TEXT("Bulldozer resumes once safe ground escape spot exists"), Events->IsRaeumerPausedForSafety());
			TestEqual(TEXT("Bulldozer reaches full progress 1.0 after safe evacuation"), Events->GetRaeumerAppliedProgress(), 1.f);
			TestFalse(TEXT("Character evacuated completely outside bulldozer hazard box even when wall blocks near side"),
				FinalHazard.IsInside(AfterPos));
			TestTrue(TEXT("Character was relocated away from pinned trap position"),
				FVector::Dist(TrapPos, AfterPos) > 100.f);
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEventsHatchRestCollisionEvacuationTest,
	"Outpost.Events.HatchClearsCharacterBeforeCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEventsHatchRestCollisionEvacuationTest::RunTest(const FString&)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostEventsHatchClearWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create hatch safety test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostEvents* Events = TestWorld->SpawnActor<AOutpostEvents>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Scene spawned"), Scene) && TestNotNull(TEXT("Events spawned"), Events))
	{
		Scene->InitializeScene(nullptr, EOutpostCourtyardState::Ruine);
		Events->InitializeEvents(Scene);
		TestTrue(TEXT("Hatch keys loaded"), !Events->GetHatchKeys().IsEmpty());

		const FVector HatchRestPos = Events->GetHatchKeys().Last().PosCm;
		const FBox HatchHazard = OutpostEventRules::ComputeHatchRestHazardBox(HatchRestPos);

		// Spawn character directly inside the hatch final rest volume before collision turns on.
		ACharacter* StandingChar = TestWorld->SpawnActor<ACharacter>(HatchRestPos, FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Character spawned in hatch rest pose"), StandingChar))
		{
			TestTrue(TEXT("Character starts inside hatch rest volume"), HatchHazard.IsInside(StandingChar->GetActorLocation()));
			TestFalse(TEXT("Hatch collision is initially off"), Events->IsHatchAtRestCollision());

			// Part 1: Without walkable ground, hatch collision MUST WAIT instead of forcing an unsafe teleport!
			FOutpostWorldEventsState Triggered;
			Triggered.HatchOpenStartTime = 0.0; // non-negative = actually triggered!
			Events->SyncFromReplicatedState(Triggered);
			Events->EvaluateAtServerTimeForTests(100.0);
			TestFalse(TEXT("Hatch holds collision OFF when no verified safe exit ground exists"), Events->IsHatchAtRestCollision());

			// Part 2: Add real static deck floor beneath the hatch -> character evacuates safely BEFORE collision turns on!
			AActor* DeckFloor = TestWorld->SpawnActor<AActor>(HatchRestPos + FVector(0.f, 0.f, -80.f), FRotator::ZeroRotator, Params);
			if (DeckFloor)
			{
				UBoxComponent* FloorBox = NewObject<UBoxComponent>(DeckFloor, TEXT("DeckFloor"));
				FloorBox->SetBoxExtent(FVector(2000.f, 2000.f, 20.f));
				FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
				FloorBox->SetWorldLocation(HatchRestPos + FVector(0.f, 0.f, -80.f));
				DeckFloor->SetRootComponent(FloorBox);
				FloorBox->RegisterComponent();
			}

			Events->EvaluateAtServerTimeForTests(100.0);
			TestTrue(TEXT("Hatch enabled rest collision once character safely evacuated"), Events->IsHatchAtRestCollision());
			TestFalse(TEXT("Character was moved safely outside hatch rest volume before collision enabled"),
				HatchHazard.IsInside(StandingChar->GetActorLocation()));
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

#endif
