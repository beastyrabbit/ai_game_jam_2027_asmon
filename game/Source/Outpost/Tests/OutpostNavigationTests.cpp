#if WITH_DEV_AUTOMATION_TESTS

#include "AI/NavigationSystemBase.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "OutpostEnemyRules.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "Tests/AutomationCommon.h"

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

	// 2. Leash, heal and home-arrival rules.
	const FVector Home(1000.f, -500.f, 0.f);
	TestFalse(TEXT("Does not leash within leash radius"), OutpostEnemyRules::ShouldLeash(Home + FVector(OutpostEnemyRules::LeashDistanceCm - 10.f, 0.f, 0.f), Home));
	TestTrue(TEXT("Leashes when lured past leash radius"), OutpostEnemyRules::ShouldLeash(Home + FVector(OutpostEnemyRules::LeashDistanceCm + 10.f, 0.f, 0.f), Home));
	TestTrue(TEXT("Arrives home inside home radius"), OutpostEnemyRules::HasReachedHome(Home + FVector(100.f, 0.f, 0.f), Home));
	TestFalse(TEXT("Not home outside home radius"), OutpostEnemyRules::HasReachedHome(Home + FVector(OutpostEnemyRules::HomeArrivalRadiusCm + 50.f, 0.f, 0.f), Home));

	const float HealedOnce = OutpostEnemyRules::ComputeReturnHeal(20.f, 100.f, 1.f);
	TestTrue(TEXT("Return heal increases health"), HealedOnce > 20.f && HealedOnce < 100.f);
	const float HealedClamped = OutpostEnemyRules::ComputeReturnHeal(90.f, 100.f, 5.f);
	TestEqual(TEXT("Return heal clamps at MaxHealth"), HealedClamped, 100.f, 0.001f);

	// 3. Attacker slot limit per player.
	const int32 Cap = OutpostEnemyRules::DefaultMaxAttackersPerPlayer;
	TestTrue(TEXT("Allows attacker below cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap - 1, Cap, false));
	TestFalse(TEXT("Blocks additional attacker at cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap, Cap, false));
	TestTrue(TEXT("Existing slot holder keeps slot at cap"), OutpostEnemyRules::CanClaimAttackSlot(Cap, Cap, true));
	TestTrue(TEXT("Freed slot lets next attacker engage"), OutpostEnemyRules::CanClaimAttackSlot(Cap - 1, Cap, false));

	// 4. Stuck detection triggers strictly below the 5 s acceptance limit.
	TestTrue(TEXT("Stuck timeout is strictly below 5 seconds"), OutpostEnemyRules::StuckTimeoutSeconds < 5.0);
	FVector Anchor = FVector::ZeroVector;
	double SinceTime = -1.0;
	TestFalse(TEXT("Initial stuck check sets anchor"), OutpostEnemyRules::UpdateStuckTracker(FVector(0.f, 0.f, 0.f), 10.0, Anchor, SinceTime));
	TestFalse(TEXT("Not stuck before timeout"), OutpostEnemyRules::UpdateStuckTracker(FVector(20.f, 0.f, 0.f), 10.0 + OutpostEnemyRules::StuckTimeoutSeconds - 0.1, Anchor, SinceTime));
	TestTrue(TEXT("Detected stuck at timeout"), OutpostEnemyRules::UpdateStuckTracker(FVector(20.f, 0.f, 0.f), 10.0 + OutpostEnemyRules::StuckTimeoutSeconds + 0.05, Anchor, SinceTime));
	TestFalse(TEXT("Moving >= StuckMinMoveCm resets stuck timer"), OutpostEnemyRules::UpdateStuckTracker(FVector(OutpostEnemyRules::StuckMinMoveCm + 10.f, 0.f, 0.f), 15.0, Anchor, SinceTime));
	TestEqual(TEXT("Stuck anchor updated after movement"), SinceTime, 15.0, 0.001);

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

	// Open all gates so Hof, Galerie, Porter, Schleuse, Wurzelschacht and Hoehle are connected.
	AOutpostGate::SetAllGatesOpen(World, true);
	WorldWrapper.TickTestWorld(0.05f);
	NavSys->Build();

	ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
	if (!TestNotNull(TEXT("Default RecastNavMesh instance exists"), NavData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	NavData->EnsureBuildCompletion();

	auto CheckPath = [this, World](const TCHAR* Label, const FVector& Start, const FVector& End)
	{
		UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Start, End);
		const bool bValidComplete = Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
		TestTrue(
			FString::Printf(TEXT("Complete NavMesh path exists for %s (points=%d, partial=%d)"),
				Label, Path ? Path->PathPoints.Num() : 0, Path && Path->IsPartial() ? 1 : 0),
			bValidComplete);
	};

	// Acceptance routes: Hof, Galerie (+6 m -> 0 m), and Wurzelschacht (-23.4 m -> Schleuse / Hoehle).
	CheckPath(TEXT("Hof runner to courtyard spawn"), FVector(-1000.f, -800.f, 0.f), FVector(1100.f, -1700.f, 0.f));
	CheckPath(TEXT("Galerie (+6m) down ramp to Hof floor"), FVector(1700.f, -900.f, 600.f), FVector(0.f, -400.f, 0.f));
	CheckPath(TEXT("Wurzelschacht spiral up to Schleuse"), FVector(-7845.f, 1207.f, -2340.f), FVector(-6000.f, 0.f, -600.f));
	CheckPath(TEXT("Wurzelschacht spiral down to Hoehle"), FVector(-7779.f, 450.f, -822.f), FVector(-4000.f, 1800.f, -2600.f));

	// Dynamic NavMesh update check: closing schleusentor_unten must block the path between Schleuse and Schacht.
	TestTrue(TEXT("Close schleusentor_unten"), AOutpostGate::SetGateOpenByName(World, TEXT("schleusentor_unten"), false));
	WorldWrapper.TickTestWorld(0.05f);
	NavData->EnsureBuildCompletion();
	UNavigationPath* BlockedPath = UNavigationSystemV1::FindPathToLocationSynchronously(
		World, FVector(-6000.f, 0.f, -600.f), FVector(-7779.f, 450.f, -822.f));
	const bool bBlocked = !BlockedPath || !BlockedPath->IsValid() || BlockedPath->IsPartial();
	TestTrue(TEXT("Closed schleusentor_unten blocks NavMesh path into Wurzelschacht"), bBlocked);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
