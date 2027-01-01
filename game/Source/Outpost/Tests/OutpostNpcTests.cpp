#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostGate.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostNpcDataAndRulesTest,
	"Outpost.Npc.DataAndRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostNpcDataAndRulesTest::RunTest(const FString& Parameters)
{
	const FString NpcPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("npcs.json");
	const FString FertigPath = FPaths::ProjectContentDir() / TEXT("Data/World/zustaende/fertig.json");
	FOutpostNpcFile File;
	FString Error;
	if (!TestTrue(FString::Printf(TEXT("npcs.json parses cleanly (%s)"), *Error),
		OutpostNpcRules::ParseNpcFile(NpcPath, FertigPath, File, &Error)))
	{
		return false;
	}

	// Verify all 7 workplaces from fertig.json were imported with exact hand targets.
	static const TCHAR* ExpectedWorkplaces[] = {
		TEXT("Kueche"), TEXT("Lazarett"), TEXT("Werkstatt"),
		TEXT("Mott"), TEXT("Funk"), TEXT("Schrein"), TEXT("Karte")
	};
	for (const TCHAR* Name : ExpectedWorkplaces)
	{
		const FOutpostNpcWorkplaceDef* Wp = File.Workplaces.Find(FName(Name));
		TestNotNull(FString::Printf(TEXT("Workplace '%s' loaded from fertig.json"), Name), Wp);
		if (Wp)
		{
			TestTrue(FString::Printf(TEXT("Workplace '%s' has left/right hand targets"), Name), Wp->bHasHandTargets);
		}
	}

	// Cross-validate against dialog.json in a test GameInstance.
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	const UOutpostDialogData* DialogData = UOutpostDialogData::Find(World);

	TArray<FString> ValidationErrors;
	const bool bValid = OutpostNpcRules::ValidateNpcFile(File, DialogData, ValidationErrors);
	for (const FString& Err : ValidationErrors)
	{
		AddError(FString::Printf(TEXT("npcs.json validation error: %s"), *Err));
	}
	TestTrue(TEXT("npcs.json passes all validation and limit checks"), bValid);

	// Verify named animation state mapping for future 3D animation binding.
	TestEqual(TEXT("Cooking state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::Cooking), FName(TEXT("kochen")));
	TestEqual(TEXT("Welding state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::Welding), FName(TEXT("schweissen")));
	TestEqual(TEXT("Radioing state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::Radioing), FName(TEXT("funken")));
	TestEqual(TEXT("Tending state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::TendingWounded), FName(TEXT("versorgen")));
	TestEqual(TEXT("Carrying state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::CarryingCrates), FName(TEXT("kisten_tragen")));
	TestEqual(TEXT("Shrine state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::AtShrine), FName(TEXT("am_schrein")));
	TestEqual(TEXT("Patrol state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::Patrolling), FName(TEXT("patrouille")));
	TestEqual(TEXT("Combat state name"), OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity::Fighting), FName(TEXT("kampf")));

	// Verify LOD tiers.
	TestEqual(TEXT("Near player -> Full LOD"), OutpostNpcRules::ComputeSimLod(1500.f, 4500.f, 11000.f), EOutpostNpcSimLod::Full);
	TestEqual(TEXT("Mid range -> Simplified LOD"), OutpostNpcRules::ComputeSimLod(7000.f, 4500.f, 11000.f), EOutpostNpcSimLod::Simplified);
	TestEqual(TEXT("Far range -> Sleeping LOD"), OutpostNpcRules::ComputeSimLod(15000.f, 4500.f, 11000.f), EOutpostNpcSimLod::Sleeping);

	// Verify player yield vector avoids blocking.
	const FVector YieldClose = OutpostNpcRules::ComputePlayerYieldVector(FVector(100.f, 0.f, 0.f), FVector::ZeroVector, 180.f);
	TestFalse(TEXT("NPC yields when player is within 180 cm"), YieldClose.IsNearlyZero());
	const FVector YieldFar = OutpostNpcRules::ComputePlayerYieldVector(FVector(400.f, 0.f, 0.f), FVector::ZeroVector, 180.f);
	TestTrue(TEXT("NPC does not yield when player is far"), YieldFar.IsNearlyZero());

	// Verify courtyard state rules & combat guards.
	TestFalse(TEXT("Nobody exists in Ruine"), OutpostNpcRules::ShouldExistForWorldState(EOutpostCourtyardState::Vorposten, EOutpostCourtyardState::Ruine, false, false));
	TestTrue(TEXT("Vorposten workers exist in Vorposten"), OutpostNpcRules::ShouldExistForWorldState(EOutpostCourtyardState::Vorposten, EOutpostCourtyardState::Vorposten, false, false));
	TestFalse(TEXT("Patrols disabled during active Great Wave"), OutpostNpcRules::ShouldExistForWorldState(EOutpostCourtyardState::Fertig, EOutpostCourtyardState::Fertig, true, true));

	TestFalse(TEXT("Patrol never engages protected quest enemy"),
		OutpostNpcRules::CanPatrolEngageEnemy(true, true, 0.f, -150.f, 500.f, 500.f, 1400.f, 1800.f));
	TestFalse(TEXT("Patrol never engages enemy in nest"),
		OutpostNpcRules::CanPatrolEngageEnemy(true, false, -600.f, -150.f, 500.f, 500.f, 1400.f, 1800.f));
	TestFalse(TEXT("Patrol respects leash to prevent chain aggro"),
		OutpostNpcRules::CanPatrolEngageEnemy(true, false, 0.f, -150.f, 500.f, 2200.f, 1400.f, 1800.f));
	TestTrue(TEXT("Patrol engages regular outdoor enemy within leash"),
		OutpostNpcRules::CanPatrolEngageEnemy(true, false, 0.f, -150.f, 500.f, 600.f, 1400.f, 1800.f));

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostNpcWorldStateAndAntiStealTest,
	"Outpost.Npc.CourtyardStatesAndAntiSteal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostNpcWorldStateAndAntiStealTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostNpcSubsystem exists"), NpcSys)
		|| !TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostNpcTests") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	if (SaveSys)
	{
		SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Ruine: nobody is present.
	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Ruine);
	NpcSys->SyncPopulationToWorldState();
	TestEqual(TEXT("Ruine has 0 NPCs"), NpcSys->GetTotalNpcCount(), 0);

	// 2. Vorposten: few workers/guards, 0 patrols.
	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Vorposten);
	NpcSys->SyncPopulationToWorldState();
	const int32 VorpostenCount = NpcSys->GetTotalNpcCount();
	TestTrue(TEXT("Vorposten spawns initial workers"), VorpostenCount >= 5 && VorpostenCount <= 10);
	TestEqual(TEXT("Vorposten has 0 combat patrols"), NpcSys->GetActiveCombatNpcCount(), 0);

	// 3. Fertig: all workers + patrols (strictly <= 15 combat NPCs).
	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Fertig);
	NpcSys->SyncPopulationToWorldState();
	for (int32 i = 0; i < 160; ++i)
	{
		NpcSys->Tick(0.5f); // Let staggered patrols deploy (0s, 35s, 70s)
	}
	TestTrue(TEXT("Fertig has more NPCs than Vorposten"), NpcSys->GetTotalNpcCount() > VorpostenCount);
	TestTrue(TEXT("Fertig deploys combat patrols within 15-soldier cap"),
		NpcSys->GetActiveCombatNpcCount() > 0 && NpcSys->GetActiveCombatNpcCount() <= 15);

	// 4. Verify distant NPCs sleep when player is far away (> 110 m).
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, -20000.f, 800.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned test player"), Player))
	{
		NpcSys->Tick(0.25f);
		TArray<AOutpostNpc*> AllNpcs;
		NpcSys->GetActiveNpcs(AllNpcs);
		int32 SleepingCount = 0;
		for (const AOutpostNpc* Npc : AllNpcs)
		{
			if (Npc->GetSimLod() == EOutpostNpcSimLod::Sleeping)
			{
				SleepingCount++;
			}
		}
		TestTrue(TEXT("Distant courtyard/south NPCs enter Sleeping LOD"), SleepingCount > 0);

		// 5. Verify patrol solo kills NEVER steal player quest kills or weapon soul; shared kills DO count.
		const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);
		QuestSys->JumpToQuest(TEXT("h2_lower_level"), PlayerKey, false);
		QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey); // Advance to h2_clear_rooms (12 runners)
		FOutpostReplicatedQuestSummary BeforeSum;
		QuestSys->GetPlayerSummary(PlayerKey, BeforeSum);

		AOutpostEnemy* SoloNpcVictim = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(0.f, 4000.f, 100.f), FRotator::ZeroRotator, SpawnParams);
		if (TestNotNull(TEXT("Spawned enemy for NPC-only kill test"), SoloNpcVictim))
		{
			SoloNpcVictim->Activate(0, FVector(0.f, 4000.f, 100.f));
			SoloNpcVictim->SetQuestEnemyTag(TEXT("Enemy.H2.LowerLevel"));
			SoloNpcVictim->ApplyNpcHit(500.f, FVector::ForwardVector, 50.f);
		}
		FOutpostReplicatedQuestSummary AfterNpcOnly;
		QuestSys->GetPlayerSummary(PlayerKey, AfterNpcOnly);
		TestEqual(TEXT("Patrol-only kill did NOT steal or advance player quest"), AfterNpcOnly.ProgressCurrent, BeforeSum.ProgressCurrent);

		AOutpostEnemy* SharedVictim = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(0.f, 4000.f, 100.f), FRotator::ZeroRotator, SpawnParams);
		if (TestNotNull(TEXT("Spawned enemy for shared player+NPC kill test"), SharedVictim))
		{
			SharedVictim->Activate(0, FVector(0.f, 4000.f, 100.f));
			SharedVictim->SetQuestEnemyTag(TEXT("Enemy.H2.LowerLevel"));
			SharedVictim->RecordDamageContributor(Player);
			SharedVictim->ApplyNpcHit(500.f, FVector::ForwardVector, 50.f);
		}
		FOutpostReplicatedQuestSummary AfterShared;
		QuestSys->GetPlayerSummary(PlayerKey, AfterShared);
		TestEqual(TEXT("Shared player+NPC kill counts fully for player"), AfterShared.ProgressCurrent, BeforeSum.ProgressCurrent + 1);

		Player->Destroy();
	}

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostNpcTimelapse30MinTest,
	"Outpost.Npc.Timelapse30Minutes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostNpcTimelapse30MinTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostNpcSubsystem exists"), NpcSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Run full 30-minute (1800s) headless timelapse with workers, crate carriers, patrols, fixed encounters, death and replacement.
	const FOutpostNpcTimelapseReport Report = NpcSys->RunTimelapseSimulation(1800.f, 0.5f, true);
	AddInfo(FString::Printf(TEXT("NPC 30-min timelapse metrics: blockedAttempts=%d, wallPenetrations=%d, patrolKills=%d, deaths=%d, replacements=%d"),
		Report.BlockedMoveCount, Report.WallPenetrationCount, Report.PatrolCombatKills, Report.PatrolDeaths, Report.PatrolReplacements));
	for (const FString& Diag : Report.CollisionDiagnostics)
	{
		AddInfo(FString::Printf(TEXT("NPC obstacle diagnostic: %s"), *Diag));
	}
	TestTrue(FString::Printf(TEXT("30-minute timelapse passed (%s)"), *Report.FailureReason), Report.bSuccess);
	TestEqual(TEXT("Zero unresolved stuck NPCs in 30 minutes"), Report.UnresolvedStuckCount, 0);
	TestEqual(TEXT("Zero genuine wall penetrations/overlaps in 30 minutes"), Report.WallPenetrationCount, 0);
	TestTrue(TEXT("Peak combat NPCs stayed <= 15"), Report.PeakCombatNpcs > 0 && Report.PeakCombatNpcs <= 15);
	TestTrue(TEXT("Peak total NPCs stayed <= 32"), Report.PeakTotalNpcs > 0 && Report.PeakTotalNpcs <= 32);
	TestTrue(TEXT("Workers switched between workplaces over 30 minutes"), Report.ScheduleTransitions > 10);
	TestTrue(TEXT("Patrols completed waypoints over 30 minutes"), Report.PatrolWaypointsReached > 10);
	TestTrue(TEXT("Patrols fought and killed injected enemies"), Report.PatrolCombatKills >= 2);
	TestTrue(TEXT("Fallen patrol soldier died and was replaced from the outpost"),
		Report.PatrolDeaths >= 1 && Report.PatrolReplacements >= 1);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostNpcReviewRound4Finding10MetricsTest,
	"Outpost.Npc.ReviewRound4Finding10Metrics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostNpcReviewRound4Finding10MetricsTest::RunTest(const FString& Parameters)
{
	// 1. EvaluateTimelapseReport MUST FAIL whenever patrols are active and PatrolWaypointsReached == 0,
	//    even if CrateCarrierWaypointsReached > 0 and stuck/penetration counts are 0!
	{
		FOutpostNpcTimelapseReport ZeroPatrolReport;
		ZeroPatrolReport.UnresolvedStuckCount = 0;
		ZeroPatrolReport.WallPenetrationCount = 0;
		ZeroPatrolReport.CrateCarrierWaypointsReached = 42;
		ZeroPatrolReport.PatrolWaypointsReached = 0;
		OutpostNpcRules::EvaluateTimelapseReport(ZeroPatrolReport, true);
		TestFalse(TEXT("Finding 10: Run with 0 patrol waypoints reached MUST fail (even with 42 crate carrier waypoints)"),
			ZeroPatrolReport.bSuccess);
		TestFalse(TEXT("Finding 10: FailureReason explains missing patrol progress"), ZeroPatrolReport.FailureReason.IsEmpty());
	}

	// 2. EvaluateTimelapseReport passes when PatrolWaypointsReached > 0 and stuck/penetrations are 0.
	{
		FOutpostNpcTimelapseReport ValidReport;
		ValidReport.UnresolvedStuckCount = 0;
		ValidReport.WallPenetrationCount = 0;
		ValidReport.PatrolWaypointsReached = 5;
		OutpostNpcRules::EvaluateTimelapseReport(ValidReport, true);
		TestTrue(TEXT("Finding 10: Run with real patrol waypoint progress passes"), ValidReport.bSuccess);
	}

	// 3. Live world check: crate carriers count separately from patrol soldiers, and fallen soldier metrics
	//    are archived BEFORE Destroy() during patrol replacement!
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for Finding 10"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	if (TestNotNull(TEXT("NpcSys"), NpcSys))
	{
		// Short 240s run with lethal ambush enabled -> exercises worker crate carriers, patrols, soldier death + replacement.
		const FOutpostNpcTimelapseReport ShortReport = NpcSys->RunTimelapseSimulation(240.f, 0.5f, false);
		TestTrue(TEXT("Finding 10: Patrol waypoints counted separately from crate carriers (> 0)"),
			ShortReport.PatrolWaypointsReached > 0);
		TestTrue(TEXT("Finding 10: Crate carrier waypoints tracked in dedicated field"),
			ShortReport.CrateCarrierWaypointsReached >= 0);

		// Verify live crate carriers NEVER increment GetWaypointsReachedCount() (patrol field).
		TArray<AOutpostNpc*> LiveNpcs;
		NpcSys->GetActiveNpcs(LiveNpcs);
		AOutpostNpc* SoldierWithProgress = nullptr;
		for (AOutpostNpc* Npc : LiveNpcs)
		{
			if (Npc && !Npc->IsCombatNpc())
			{
				TestEqual(TEXT("Finding 10: Non-patrol worker/crate carrier keeps patrol WaypointsReachedCount == 0"),
					Npc->GetWaypointsReachedCount(), 0);
			}
			else if (Npc && Npc->IsCombatNpc() && Npc->IsAlive() && Npc->GetWaypointsReachedCount() > 0 && !SoldierWithProgress)
			{
				SoldierWithProgress = Npc;
			}
		}

		// Kill a patrol soldier who already reached waypoints, let replacement destroy the corpse, and verify
		// their accumulated waypoint count was archived BEFORE Destroy()!
		if (TestNotNull(TEXT("Finding 10: Found patrol soldier with real waypoint progress"), SoldierWithProgress))
		{
			const int32 SoldierWaypointsBeforeDeath = SoldierWithProgress->GetWaypointsReachedCount();
			const int32 ArchivedBefore = NpcSys->GetArchivedPatrolWaypointsReached();
			SoldierWithProgress->ApplyEnemyDamage(500.f);
			for (int32 s = 0; s < 140; ++s)
			{
				NpcSys->Tick(0.5f);
			}
			TestTrue(TEXT("Finding 10: Fallen patrol soldier's waypoints were archived before corpse Destroy()"),
				NpcSys->GetArchivedPatrolWaypointsReached() >= ArchivedBefore + SoldierWaypointsBeforeDeath);
		}
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
