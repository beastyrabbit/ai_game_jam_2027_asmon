#if WITH_DEV_AUTOMATION_TESTS

#include "AI/NavigationSystemBase.h"
#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "OutpostCharacter.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "Tests/AutomationCommon.h"

namespace
{
	void EnsureAllNavDataBuilt(UNavigationSystemV1* NavSys)
	{
		if (!NavSys)
		{
			return;
		}
		for (ANavigationData* NavData : NavSys->NavDataSet)
		{
			if (NavData)
			{
				NavData->EnsureBuildCompletion();
			}
		}
	}

	struct FRunnerAcceptanceResult
	{
		int32 Arrived = 0;
		double WorstStallSeconds = 0.0;
		TArray<FString> Diagnostics;
	};

	FRunnerAcceptanceResult RunTenRunnersScenario(
		FTestWorldWrapper& WorldWrapper,
		UWorld* World,
		const TArray<FVector>& StartPoints,
		const FVector& TargetFloorPoint,
		float MaxSimSeconds = 35.f)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AOutpostCharacter* Target = World->SpawnActor<AOutpostCharacter>(
			TargetFloorPoint + FVector(0.f, 0.f, 100.f),
			FRotator::ZeroRotator,
			SpawnParams);
		if (Target)
		{
			// Keep the stationary pathing target alive so early-arriving runners do not kill it and halt remaining runners.
			Target->SetCanBeDamaged(false);
		}

		auto MeasureRemaining = [World](AOutpostEnemy* Enemy, const FVector& GoalPos) -> float
		{
			UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Enemy->GetActorLocation(), GoalPos, Enemy);
			if (Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2)
			{
				return static_cast<float>(Path->GetPathLength());
			}
			return FVector::Dist(Enemy->GetActorLocation(), GoalPos);
		};

		TArray<AOutpostEnemy*> Runners;
		TArray<bool> Arrived;
		TArray<float> BestRemDist;
		TArray<double> LastProgressTime;
		TArray<double> MaxStall;

		const double StartTime = World->GetTimeSeconds();
		const FVector InitialGoal = Target ? Target->GetActorLocation() : TargetFloorPoint;
		for (const FVector& Start : StartPoints)
		{
			AOutpostEnemy* Enemy = World->SpawnActor<AOutpostEnemy>(Start + FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator, SpawnParams);
			if (Enemy)
			{
				Enemy->Activate(0, Start);
				Runners.Add(Enemy);
				Arrived.Add(false);
				BestRemDist.Add(MeasureRemaining(Enemy, InitialGoal));
				LastProgressTime.Add(StartTime);
				MaxStall.Add(0.0);
			}
		}

		constexpr float StepSeconds = 0.05f;
		constexpr float ArrivalRadiusCm = 460.f;
		const int32 MaxSteps = FMath::CeilToInt(MaxSimSeconds / StepSeconds);

		for (int32 Step = 0; Step < MaxSteps; ++Step)
		{
			WorldWrapper.TickTestWorld(StepSeconds);
			const double Now = World->GetTimeSeconds();
			int32 ArrivedCount = 0;
			const FVector GoalPos = Target ? Target->GetActorLocation() : TargetFloorPoint;
			const bool bSamplePath = (Step % 5) == 0; // every 0.25 s

			for (int32 i = 0; i < Runners.Num(); ++i)
			{
				if (Arrived[i] || !Runners[i])
				{
					ArrivedCount += Arrived[i] ? 1 : 0;
					continue;
				}
				const float DirectDist = FVector::Dist(Runners[i]->GetActorLocation(), GoalPos);
				if (DirectDist <= ArrivalRadiusCm || Runners[i]->GetBrainState() == EOutpostEnemyBrainState::Attacking)
				{
					Arrived[i] = true;
					ArrivedCount++;
					continue;
				}
				if (bSamplePath)
				{
					const float RemDist = MeasureRemaining(Runners[i], GoalPos);
					if (RemDist <= BestRemDist[i] - OutpostEnemyRules::StuckMinMoveCm)
					{
						BestRemDist[i] = RemDist;
						LastProgressTime[i] = Now;
					}
					else
					{
						MaxStall[i] = FMath::Max(MaxStall[i], Now - LastProgressTime[i]);
					}
				}
			}

			if (ArrivedCount == Runners.Num())
			{
				break;
			}
		}

		FRunnerAcceptanceResult Result;
		for (int32 i = 0; i < Runners.Num(); ++i)
		{
			if (Arrived[i])
			{
				Result.Arrived++;
			}
			else if (Runners[i])
			{
				// Diagnose stuck location and blocking mesh/component (e.g. real world props missing nav cutout).
				const FVector StuckLoc = Runners[i]->GetActorLocation();
				FString BlockerDesc = TEXT("none");
				TArray<FOverlapResult> Overlaps;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostNavDiag), false, Runners[i]);
				if (World->OverlapMultiByChannel(Overlaps, StuckLoc, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(120.f), Query))
				{
					for (const FOverlapResult& Ov : Overlaps)
					{
						if (const UStaticMeshComponent* Smc = Cast<UStaticMeshComponent>(Ov.GetComponent()))
						{
							const FString MeshName = Smc->GetStaticMesh() ? Smc->GetStaticMesh()->GetName() : TEXT("NullMesh");
							BlockerDesc = FString::Printf(TEXT("%s (Comp=%s Actor=%s Nav=%d)"),
								*MeshName, *Smc->GetName(), *GetNameSafe(Smc->GetOwner()), Smc->CanEverAffectNavigation() ? 1 : 0);
							break;
						}
					}
				}
				Result.Diagnostics.Add(FString::Printf(
					TEXT("runner[%d] start=(%.0f,%.0f,%.0f) stuck=(%.0f,%.0f,%.0f) stall=%.2fs blocker=%s"),
					i,
					StartPoints[i].X, StartPoints[i].Y, StartPoints[i].Z,
					StuckLoc.X, StuckLoc.Y, StuckLoc.Z,
					MaxStall[i], *BlockerDesc));
			}
			Result.WorstStallSeconds = FMath::Max(Result.WorstStallSeconds, MaxStall[i]);
			if (Runners[i])
			{
				Runners[i]->Destroy();
			}
		}
		if (Target)
		{
			Target->Destroy();
		}
		WorldWrapper.TickTestWorld(0.05f);
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEnemyRulesTest,
	"Outpost.AI.RulesSleepLeashSlotsStuck",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostEnemyRulesTest::RunTest(const FString& Parameters)
{
	// 1. Sleep rule: sleep without any player within 100 m (10000 cm), wake at <= 100 m.
	TestTrue(TEXT("Sleeps when no living player exists"), OutpostEnemyRules::ShouldSleep(false, 0.f));
	TestTrue(TEXT("Sleeps when nearest player is > 100 m away"), OutpostEnemyRules::ShouldSleep(true, OutpostEnemyRules::SleepDistanceCm + 1.f));
	TestFalse(TEXT("Awake when nearest player is exactly 100 m away"), OutpostEnemyRules::ShouldSleep(true, OutpostEnemyRules::SleepDistanceCm));
	TestFalse(TEXT("Awake when nearest player is 25 m away"), OutpostEnemyRules::ShouldSleep(true, 2500.f));

	// 2. Leash, heal, return timeout and home-arrival rules.
	const FVector Home(1000.f, -500.f, 0.f);
	TestFalse(TEXT("Does not leash within leash radius"), OutpostEnemyRules::ShouldLeash(Home + FVector(OutpostEnemyRules::LeashDistanceCm - 10.f, 0.f, 0.f), Home));
	TestTrue(TEXT("Leashes when lured past leash radius"), OutpostEnemyRules::ShouldLeash(Home + FVector(OutpostEnemyRules::LeashDistanceCm + 10.f, 0.f, 0.f), Home));
	TestTrue(TEXT("Arrives home inside home radius"), OutpostEnemyRules::HasReachedHome(Home + FVector(100.f, 0.f, 0.f), Home));
	TestFalse(TEXT("Not home outside home radius"), OutpostEnemyRules::HasReachedHome(Home + FVector(OutpostEnemyRules::HomeArrivalRadiusCm + 50.f, 0.f, 0.f), Home));
	TestFalse(TEXT("Return has not timed out before absolute limit"), OutpostEnemyRules::HasReturnTimedOut(20.0, 10.0));
	TestTrue(TEXT("Return times out at absolute limit"), OutpostEnemyRules::HasReturnTimedOut(10.0 + OutpostEnemyRules::MaxReturnDurationSeconds, 10.0));

	const float HealedOnce = OutpostEnemyRules::ComputeReturnHeal(20.f, 100.f, 1.f);
	TestTrue(TEXT("Return heal increases health"), HealedOnce > 20.f && HealedOnce < 100.f);
	const float HealedClamped = OutpostEnemyRules::ComputeReturnHeal(90.f, 100.f, 5.f);
	TestEqual(TEXT("Return heal clamps at MaxHealth"), HealedClamped, 100.f, 0.001f);

	// 3. Attacker slot limit, LOS requirement and proximity gating.
	const int32 Cap = OutpostEnemyRules::DefaultMaxAttackersPerPlayer;
	TestTrue(TEXT("Allows attacker below cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap - 1, Cap, false));
	TestFalse(TEXT("Blocks additional attacker at cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap, Cap, false));
	TestTrue(TEXT("Existing slot holder keeps slot at cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap, Cap, true));
	TestFalse(TEXT("Cannot hold attack slot without line of sight"), OutpostEnemyRules::ShouldHoldAttackSlot(150.f, 190.f, false, true, false));
	TestFalse(TEXT("Cannot hold attack slot from far away"), OutpostEnemyRules::ShouldHoldAttackSlot(2000.f, 190.f, true, true, false));
	TestTrue(TEXT("Can hold attack slot when close with clear LOS"), OutpostEnemyRules::ShouldHoldAttackSlot(300.f, 190.f, true, true, false));

	// 4. Path-progress stuck detection: catches 80 cm oscillation and stays below 5 s limit.
	TestTrue(TEXT("Stuck timeout is strictly below 5 seconds"), OutpostEnemyRules::StuckTimeoutSeconds < 5.0);
	const FVector Goal(1000.f, 0.f, 0.f);
	FVector TrackedGoal = FVector::ZeroVector;
	float BestRemaining = TNumericLimits<float>::Max();
	double LastProgress = -1.0;

	TestFalse(TEXT("Initializes progress tracker"), OutpostEnemyRules::UpdateProgressTracker(Goal, 1000.f, 10.0, TrackedGoal, BestRemaining, LastProgress));
	// Oscillating back and forth by 80 cm around 1000 cm must NOT reset the stuck timer.
	TestFalse(TEXT("Oscillation step 1 (away)"), OutpostEnemyRules::UpdateProgressTracker(Goal, 1080.f, 11.0, TrackedGoal, BestRemaining, LastProgress));
	TestFalse(TEXT("Oscillation step 2 (back)"), OutpostEnemyRules::UpdateProgressTracker(Goal, 990.f, 12.0, TrackedGoal, BestRemaining, LastProgress));
	TestTrue(TEXT("Oscillating by 80 cm triggers stuck at timeout"), OutpostEnemyRules::UpdateProgressTracker(Goal, 1070.f, 10.0 + OutpostEnemyRules::StuckTimeoutSeconds + 0.05, TrackedGoal, BestRemaining, LastProgress));
	// True reduction by >= 80 cm along the path resets the stuck timer.
	TestFalse(TEXT("Real progress >= 80 cm closer resets stuck timer"), OutpostEnemyRules::UpdateProgressTracker(Goal, 900.f, 14.0, TrackedGoal, BestRemaining, LastProgress));
	TestEqual(TEXT("BestRemaining updated after progress"), BestRemaining, 900.f, 0.001f);

	// 5. Failed path cooldown backoff.
	const double FirstRetry = OutpostEnemyRules::ComputePathFailureCooldown(1, 0.0);
	const double LaterRetry = OutpostEnemyRules::ComputePathFailureCooldown(4, 0.0);
	TestTrue(TEXT("Failed path has positive cooldown"), FirstRetry >= OutpostEnemyRules::PathFailureBaseCooldownSeconds);
	TestTrue(TEXT("Repeated failures back off up to cap"), LaterRetry >= FirstRetry && LaterRetry <= OutpostEnemyRules::PathFailureMaxCooldownSeconds);

	// 6. Sneaking / NoticeRadius integration.
	TestTrue(TEXT("Notices standing player within 70 m"), OutpostEnemyRules::CanNoticePlayer(3000.f, 7000.f, false));
	TestFalse(TEXT("Misses crouched player past 11 m when unalerted"), OutpostEnemyRules::CanNoticePlayer(1500.f, 1100.f, false));
	TestTrue(TEXT("Notices crouched player at 15 m once alerted (3x)"), OutpostEnemyRules::CanNoticePlayer(1500.f, 1100.f, true));
	TestFalse(TEXT("Misses prone player past 5 m when unalerted"), OutpostEnemyRules::CanNoticePlayer(700.f, 500.f, false));
	TestFalse(TEXT("Loses alerted prone player past 15 m"), OutpostEnemyRules::CanNoticePlayer(1600.f, 500.f, true));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostGrayboxNavMeshTest,
	"Outpost.AI.NavMeshPathsInGraybox",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostGrayboxNavMeshTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in test Game world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}

	UWorld* World = WorldWrapper.GetTestWorld();
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!TestNotNull(TEXT("NavigationSystemV1 initialized for graybox"), NavSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Verify both SupportedAgents (Runner 48/120 and RunnerOld 69.6/174) are registered with matching RecastNavMeshes.
	AOutpostGate::SetAllGatesOpen(World, true);
	WorldWrapper.TickTestWorld(0.05f);
	NavSys->Build();
	EnsureAllNavDataBuilt(NavSys);

	const ANavigationData* RunnerNav = NavSys->GetNavDataForProps(FNavAgentProperties(48.f, 120.f));
	const ANavigationData* OldRunnerNav = NavSys->GetNavDataForProps(FNavAgentProperties(69.6f, 174.f));
	TestNotNull(TEXT("NavData exists for Runner (48/120)"), RunnerNav);
	TestNotNull(TEXT("NavData exists for RunnerOld (69.6/174)"), OldRunnerNav);
	if (const ARecastNavMesh* RunnerMesh = Cast<ARecastNavMesh>(RunnerNav))
	{
		TestEqual(TEXT("Runner NavMesh AgentRadius"), RunnerMesh->AgentRadius, 48.f, 1.f);
		TestEqual(TEXT("Runner NavMesh AgentHeight"), RunnerMesh->AgentHeight, 120.f, 1.f);
	}
	if (const ARecastNavMesh* OldMesh = Cast<ARecastNavMesh>(OldRunnerNav))
	{
		TestEqual(TEXT("RunnerOld NavMesh AgentRadius"), OldMesh->AgentRadius, 69.6f, 1.f);
		TestEqual(TEXT("RunnerOld NavMesh AgentHeight"), OldMesh->AgentHeight, 174.f, 1.f);
	}

	// Acceptance 0: Continuous traversability from Soft Landing deck all the way down into the Nest cave.
	struct FRouteLeg { const TCHAR* Name; FVector Start; FVector End; };
	const FRouteLeg FullJourney[] = {
		{ TEXT("Landedeck -> Vorplatz"),        FVector(-3800.f, -21200.f, 800.f), FVector(-3800.f, -8400.f, 0.f) },
		{ TEXT("Vorplatz -> Innenhof"),         FVector(-3800.f, -8400.f, 0.f),    FVector(1100.f, -1700.f, 0.f) },
		{ TEXT("Innenhof -> Galerie (+6m)"),    FVector(1100.f, -1700.f, 0.f),     FVector(1950.f, 0.f, 600.f) },
		{ TEXT("Innenhof -> Vor dem Nest"),     FVector(1100.f, -1700.f, 0.f),     FVector(-3200.f, 0.f, 0.f) },
		{ TEXT("Vor dem Nest -> Schleuse"),     FVector(-3200.f, 0.f, 0.f),        FVector(-6000.f, 0.f, -600.f) },
		{ TEXT("Schleuse -> Schacht -> Hoehle"),FVector(-6000.f, 0.f, -600.f),     FVector(-4000.f, 1800.f, -2600.f) },
	};
	for (const FRouteLeg& Leg : FullJourney)
	{
		UNavigationPath* LegPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, Leg.Start, Leg.End);
		const bool bOk = LegPath && LegPath->IsValid() && !LegPath->IsPartial() && LegPath->PathPoints.Num() >= 2;
		AddInfo(FString::Printf(TEXT("Route %s: ok=%d len=%.0f cm pts=%d"),
			Leg.Name, bOk ? 1 : 0, LegPath ? LegPath->GetPathLength() : 0.0, LegPath ? LegPath->PathPoints.Num() : 0));
		TestTrue(FString::Printf(TEXT("Complete path for %s"), Leg.Name), bOk);
	}

	// Acceptance 1: 10 real runners in Hof reaching courtyard target without > 5 s stall.
	// Includes (400, -200, 0) where SM_Hoch_Bruch sits in ruine.json to verify NavOctree carving & safe spawn avoidance.
	const TArray<FVector> HofStarts = {
		FVector(-1000.f, -800.f, 0.f), FVector(-1000.f, -500.f, 0.f),
		FVector(-1000.f, 200.f, 0.f),  FVector(-600.f, 200.f, 0.f),
		FVector(300.f, 600.f, 0.f),    FVector(900.f, 500.f, 0.f),
		FVector(700.f, -500.f, 0.f),   FVector(0.f, -400.f, 0.f),
		FVector(-400.f, -700.f, 0.f),  FVector(400.f, -200.f, 0.f),
	};
	const FRunnerAcceptanceResult HofRes = RunTenRunnersScenario(WorldWrapper, World, HofStarts, FVector(1100.f, -1700.f, 0.f));
	for (const FString& Diag : HofRes.Diagnostics)
	{
		AddInfo(FString::Printf(TEXT("Hof stall diag: %s"), *Diag));
	}
	TestEqual(TEXT("Hof: all 10 active runners reached the player"), HofRes.Arrived, 10);
	TestTrue(FString::Printf(TEXT("Hof: worst stall %.2fs <= 5.0s"), HofRes.WorstStallSeconds), HofRes.WorstStallSeconds <= 5.0);

	// Acceptance 2: 10 real runners on Galerie (+6 m, ring centerline R=1950 cm, clear of inner rail at R=1710 cm)
	// descending the gallery ramp to Hof floor.
	const TArray<FVector> GalerieStarts = {
		FVector(1950.f, 0.f, 600.f),
		FVector(1883.f, -505.f, 600.f),
		FVector(1689.f, -975.f, 600.f),
		FVector(1379.f, -1379.f, 600.f),
		FVector(975.f, -1689.f, 600.f),
		FVector(0.f, -1950.f, 600.f),
		FVector(-975.f, -1689.f, 600.f),
		FVector(-1379.f, -1379.f, 600.f),
		FVector(-1689.f, -975.f, 600.f),
		FVector(-1883.f, -505.f, 600.f),
	};
	const FRunnerAcceptanceResult GalerieRes = RunTenRunnersScenario(WorldWrapper, World, GalerieStarts, FVector(0.f, -400.f, 0.f), 45.f);
	AddInfo(FString::Printf(TEXT("Hof arrived=%d/10 worstStall=%.2fs | Galerie arrived=%d/10 worstStall=%.2fs"),
		HofRes.Arrived, HofRes.WorstStallSeconds, GalerieRes.Arrived, GalerieRes.WorstStallSeconds));
	TestEqual(TEXT("Galerie: all 10 active runners descended ramps to the player"), GalerieRes.Arrived, 10);
	TestTrue(FString::Printf(TEXT("Galerie: worst stall %.2fs <= 5.0s"), GalerieRes.WorstStallSeconds), GalerieRes.WorstStallSeconds <= 5.0);

	// Acceptance 3: 10 real runners in Wurzelschacht spiral ascending to Schleuse.
	const TArray<FVector> SchachtStarts = {
		FVector(-7779.42f, 450.0f, -822.22f),
		FVector(-7883.46f, 1071.73f, -974.07f),
		FVector(-7554.10f, 1609.21f, -1125.93f),
		FVector(-6952.90f, 1798.77f, -1277.78f),
		FVector(-6374.81f, 1547.41f, -1429.63f),
		FVector(-6103.42f, 978.44f, -1581.48f),
		FVector(-6271.88f, 370.99f, -1733.33f),
		FVector(-6797.54f, 23.07f, -1885.19f),
		FVector(-7422.52f, 105.35f, -2037.04f),
		FVector(-7840.22f, 577.47f, -2188.89f),
	};
	const FRunnerAcceptanceResult SchachtRes = RunTenRunnersScenario(WorldWrapper, World, SchachtStarts, FVector(-6000.f, 0.f, -600.f), 45.f);
	AddInfo(FString::Printf(TEXT("Wurzelschacht arrived=%d/10 worstStall=%.2fs"), SchachtRes.Arrived, SchachtRes.WorstStallSeconds));
	TestEqual(TEXT("Wurzelschacht: all 10 active runners climbed spiral to Schleuse"), SchachtRes.Arrived, 10);
	TestTrue(FString::Printf(TEXT("Wurzelschacht: worst stall %.2fs <= 5.0s"), SchachtRes.WorstStallSeconds), SchachtRes.WorstStallSeconds <= 5.0);

	// Acceptance 4: Dynamic gate open -> closed -> reopened on the exact same route with an active runner.
	const FVector GateRouteStart(-7779.42f, 450.0f, -822.22f);
	const FVector GateRouteGoal(-6000.f, 0.f, -600.f);

	// 4a. Gate open: complete path exists.
	TestTrue(TEXT("Open schleusentor_unten"), AOutpostGate::SetGateOpenByName(World, TEXT("schleusentor_unten"), true));
	WorldWrapper.TickTestWorld(0.05f);
	EnsureAllNavDataBuilt(NavSys);
	UNavigationPath* OpenPathBefore = UNavigationSystemV1::FindPathToLocationSynchronously(World, GateRouteStart, GateRouteGoal);
	TestTrue(TEXT("Route open before close: complete NavMesh path"),
		OpenPathBefore && OpenPathBefore->IsValid() && !OpenPathBefore->IsPartial());

	// 4b. Gate closed: path is blocked and an active runner cannot tunnel through the closed door.
	TestTrue(TEXT("Close schleusentor_unten"), AOutpostGate::SetGateOpenByName(World, TEXT("schleusentor_unten"), false));
	WorldWrapper.TickTestWorld(0.05f);
	EnsureAllNavDataBuilt(NavSys);
	UNavigationPath* BlockedPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, GateRouteStart, GateRouteGoal);
	TestTrue(TEXT("Closed schleusentor_unten blocks NavMesh path"),
		!BlockedPath || !BlockedPath->IsValid() || BlockedPath->IsPartial());

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostCharacter* GateTarget = World->SpawnActor<AOutpostCharacter>(GateRouteGoal + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostEnemy* GateRunner = World->SpawnActor<AOutpostEnemy>(GateRouteStart + FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned active runner for gate test"), GateRunner) && TestNotNull(TEXT("Spawned target for gate test"), GateTarget))
	{
		GateRunner->Activate(0, GateRouteStart);
		for (int32 Step = 0; Step < 80; ++Step) // 4.0 s — long enough to trigger stuck recovery if stuck at the closed gate
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		const float DistWhileClosed = FVector::Dist(GateRunner->GetActorLocation(), GateTarget->GetActorLocation());
		TestTrue(FString::Printf(TEXT("Runner did not tunnel through closed gate (dist=%.0f cm)"), DistWhileClosed),
			DistWhileClosed > 500.f);

		// 4c. Gate reopened: path on the same route is complete again and the same runner reaches the goal.
		TestTrue(TEXT("Reopen schleusentor_unten"), AOutpostGate::SetGateOpenByName(World, TEXT("schleusentor_unten"), true));
		WorldWrapper.TickTestWorld(0.05f);
		EnsureAllNavDataBuilt(NavSys);
		UNavigationPath* OpenPathAfter = UNavigationSystemV1::FindPathToLocationSynchronously(World, GateRouteStart, GateRouteGoal);
		TestTrue(TEXT("Route open after reopen: complete NavMesh path"),
			OpenPathAfter && OpenPathAfter->IsValid() && !OpenPathAfter->IsPartial());

		bool bReachedAfterReopen = false;
		for (int32 Step = 0; Step < 400; ++Step) // up to 20 s
		{
			WorldWrapper.TickTestWorld(0.05f);
			if (FVector::Dist(GateRunner->GetActorLocation(), GateTarget->GetActorLocation()) <= 460.f
				|| GateRunner->GetBrainState() == EOutpostEnemyBrainState::Attacking)
			{
				bReachedAfterReopen = true;
				break;
			}
		}
		TestTrue(TEXT("Runner reached target on the same route after gate reopened"), bReachedAfterReopen);

		GateRunner->Destroy();
		GateTarget->Destroy();
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
