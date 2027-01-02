#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostArena.h"
#include "OutpostCharacter.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostLift.h"
#include "OutpostMap.h"
#include "OutpostQuest.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "Tests/AutomationCommon.h"

namespace
{
	struct FLiftTestRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		UOutpostSaveSubsystem* Save = nullptr;
		FString TempDir;

		bool Setup(const TCHAR* WorldName)
		{
			TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostLiftTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
			IFileManager::Get().MakeDirectory(*TempDir, true);

			GI = NewObject<UGameInstance>(GEngine);
			GI->AddToRoot();
			GI->Init();

			World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
			if (!World)
			{
				Teardown();
				return false;
			}
			World->SetGameInstance(GI);
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
			if (Save)
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
			}
			return true;
		}

		void Teardown()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
				World = nullptr;
			}
			if (GI)
			{
				GI->Shutdown();
				GI->RemoveFromRoot();
				GI = nullptr;
			}
			if (!TempDir.IsEmpty())
			{
				IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLiftPathDoorInvariantsAndFloorZoneTest,
	"Outpost.Lift.PathDoorInvariantsAndFloorZone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLiftPathDoorInvariantsAndFloorZoneTest::RunTest(const FString&)
{
	FLiftTestRig Rig;
	if (!TestTrue(TEXT("Setup lift test rig"), Rig.Setup(TEXT("OutpostLiftPathWorld"))))
	{
		return false;
	}

	// 1. Verify graybox.json lift path matches karte.md exact waypoints (in cm).
	const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(Rig.World);
	if (TestNotNull(TEXT("Graybox data exists"), Graybox) && TestTrue(TEXT("Graybox data loaded"), Graybox->IsLoaded()))
	{
		const TArray<FVector>& Path = Graybox->Lift().Path;
		TestEqual(TEXT("Lift path has 4 waypoints (3 straight segments)"), Path.Num(), 4);
		if (Path.Num() == 4)
		{
			TestTrue(TEXT("Waypoint 0 matches bottom nest station (800, 1800, -2600)"), Path[0].Equals(FVector(800.f, 1800.f, -2600.f), 1.f));
			TestTrue(TEXT("Waypoint 1 matches lower elbow (800, 3500, -600)"), Path[1].Equals(FVector(800.f, 3500.f, -600.f), 1.f));
			TestTrue(TEXT("Waypoint 2 matches west elbow (-4600, 3500, -600)"), Path[2].Equals(FVector(-4600.f, 3500.f, -600.f), 1.f));
			TestTrue(TEXT("Waypoint 3 matches Porter hall station (-4600, 2000, 0)"), Path[3].Equals(FVector(-4600.f, 2000.f, 0.f), 1.f));

			// Deterministic positions at fixed times (0s, 8s mid-trip, 16s arrival, and reverse return).
			const FVector AtStart = OutpostLiftRules::EvaluatePathPosition(Path, 0.0, 16.f, false);
			const FVector AtMid = OutpostLiftRules::EvaluatePathPosition(Path, 8.0, 16.f, false);
			const FVector AtEnd = OutpostLiftRules::EvaluatePathPosition(Path, 16.0, 16.f, false);
			const FVector ReturnStart = OutpostLiftRules::EvaluatePathPosition(Path, 0.0, 16.f, true);
			const FVector ReturnEnd = OutpostLiftRules::EvaluatePathPosition(Path, 16.0, 16.f, true);

			TestTrue(TEXT("t=0s is exact bottom station"), AtStart.Equals(Path[0], 0.5f));
			TestTrue(TEXT("t=8s lies strictly along middle shaft between bottom and top"), AtMid.Z > -2500.f && AtMid.Z < 0.f && AtMid.X < Path[0].X && AtMid.X > Path[3].X);
			TestTrue(TEXT("t=16s is exact top station"), AtEnd.Equals(Path[3], 0.5f));
			TestTrue(TEXT("reverse t=0s starts at top station"), ReturnStart.Equals(Path[3], 0.5f));
			TestTrue(TEXT("reverse t=16s returns to bottom station"), ReturnEnd.Equals(Path[0], 0.5f));
		}
	}

	// 2. Door safety invariant: NEVER open during MovingUp or ReturningDown!
	bool bBottom = true, bTop = true;
	OutpostLiftRules::ResolveDoorStates(EOutpostLiftPhase::Locked, bBottom, bTop);
	TestFalse(TEXT("Locked: bottom closed"), bBottom);
	TestFalse(TEXT("Locked: top closed"), bTop);

	OutpostLiftRules::ResolveDoorStates(EOutpostLiftPhase::WaitingAtBottom, bBottom, bTop);
	TestTrue(TEXT("WaitingAtBottom: bottom open"), bBottom);
	TestFalse(TEXT("WaitingAtBottom: top closed"), bTop);

	OutpostLiftRules::ResolveDoorStates(EOutpostLiftPhase::MovingUp, bBottom, bTop);
	TestFalse(TEXT("MovingUp: bottom strictly closed"), bBottom);
	TestFalse(TEXT("MovingUp: top strictly closed"), bTop);

	OutpostLiftRules::ResolveDoorStates(EOutpostLiftPhase::ArrivedAtTop, bBottom, bTop);
	TestFalse(TEXT("ArrivedAtTop: bottom closed"), bBottom);
	TestTrue(TEXT("ArrivedAtTop: top open"), bTop);

	OutpostLiftRules::ResolveDoorStates(EOutpostLiftPhase::ReturningDown, bBottom, bTop);
	TestFalse(TEXT("ReturningDown: bottom strictly closed"), bBottom);
	TestFalse(TEXT("ReturningDown: top strictly closed"), bTop);

	// 3. Floor zone handoff (clemency.md:68): Moving/Bottom reports nest_aufzug (Nest), ArrivedAtTop reports raum5_porter (Hall)!
	TestEqual(TEXT("Bottom/moving floor zone is nest_aufzug"),
		OutpostLiftRules::ResolveFloorZoneForPhase(EOutpostLiftPhase::MovingUp), FName(TEXT("nest_aufzug")));
	TestEqual(TEXT("ArrivedAtTop floor zone hands off to raum5_porter"),
		OutpostLiftRules::ResolveFloorZoneForPhase(EOutpostLiftPhase::ArrivedAtTop), FName(TEXT("raum5_porter")));

	FOutpostMapConfig MapCfg;
	FString MapErr;
	if (TestTrue(TEXT("Map config loaded"), MapCfg.LoadFromFile(FPaths::ProjectContentDir() / TEXT("Data/Maps/ebenen.json"), &MapErr)))
	{
		EOutpostMapLayer Layer = EOutpostMapLayer::Outside;
		TestTrue(TEXT("nest_aufzug maps to Nest layer"), MapCfg.ResolveZoneToLayer(TEXT("nest_aufzug"), Layer));
		TestEqual(TEXT("nest_aufzug -> Nest"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Nest));

		TestTrue(TEXT("raum5_porter maps to Hall layer"), MapCfg.ResolveZoneToLayer(TEXT("raum5_porter"), Layer));
		TestEqual(TEXT("raum5_porter -> Hall"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Hall));
	}

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLiftSoloStragglersCompanionsAndRecoveryTest,
	"Outpost.Lift.SoloStragglersCompanionsAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLiftSoloStragglersCompanionsAndRecoveryTest::RunTest(const FString&)
{
	FLiftTestRig Rig;
	if (!TestTrue(TEXT("Setup lift gameplay rig"), Rig.Setup(TEXT("OutpostLiftGameplayWorld"))))
	{
		return false;
	}

	AOutpostGate::SpawnAllGates(Rig.World);
	AOutpostLift* Lift = AOutpostLift::SpawnGroupLift(Rig.World, 0);
	if (!TestNotNull(TEXT("Spawned Group 0 lift"), Lift))
	{
		Rig.Teardown();
		return false;
	}
	TestNotNull(TEXT("Lift floor is a named default subobject"), Lift->GetFloorComponent());
	if (UStaticMeshComponent* Floor = Lift->GetFloorComponent())
	{
		TestTrue(TEXT("Lift floor has stable network identity for FBasedMovementInfo"), Floor->IsNameStableForNetworking());
	}

	const FVector BottomPos = Lift->GetPath()[0];
	const FVector TopPos = Lift->GetPath().Last();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* Player1 = Rig.World->SpawnActor<ACharacter>(BottomPos + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	ACharacter* Straggler2 = Rig.World->SpawnActor<ACharacter>(BottomPos + FVector(0.f, -900.f, 100.f), FRotator::ZeroRotator, Params);
	ACharacter* Companion = Rig.World->SpawnActor<ACharacter>(BottomPos + FVector(0.f, -600.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Player1 spawned"), Player1) || !TestNotNull(TEXT("Straggler2 spawned"), Straggler2) || !TestNotNull(TEXT("Companion spawned"), Companion))
	{
		Rig.Teardown();
		return false;
	}

	Lift->RegisterGroupMember(Player1);
	Lift->RegisterGroupMember(Straggler2);
	Lift->RegisterGroupCompanion(Companion);

	FName ArrivedZone = NAME_None;
	Lift->OnArrivedAtFloor().AddLambda([&ArrivedZone](int32, FName Zone) { ArrivedZone = Zone; });

	// 1. Activate after broodmother_dead -> bottom doors open, top closed.
	double T = 10.0;
	Lift->ActivateAfterBossDead(T);
	TestEqual(TEXT("After boss dead: WaitingAtBottom"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::WaitingAtBottom));
	TestTrue(TEXT("Bottom doors open"), Lift->AreBottomDoorsOpen());
	TestFalse(TEXT("Top doors closed"), Lift->AreTopDoorsOpen());

	// 2. Player1 is inside, Straggler2 stays outside -> lift waits up to DefaultBoardingTimeoutSeconds (10s), then departs!
	//    Companion outside MUST be automatically boarded into the cabin on departure and stay inside mid-trip!
	for (int32 s = 0; s < 11 && Lift->GetPhase() == EOutpostLiftPhase::WaitingAtBottom; ++s)
	{
		T += 1.0;
		Lift->StepLift(T, 1.0f);
	}
	TestEqual(TEXT("Lift departed after boarding timeout despite straggler"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));
	TestFalse(TEXT("Doors strictly closed during MovingUp (bottom)"), Lift->AreBottomDoorsOpen());
	TestFalse(TEXT("Doors strictly closed during MovingUp (top)"), Lift->AreTopDoorsOpen());
	TestTrue(TEXT("Companion was automatically boarded into cabin before departure"),
		OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), Companion->GetActorLocation()));

	// 3. Advance mid-trip (8s): verify doors STAY closed and boarded companion rides along inside the moving cabin!
	T += 8.0;
	Lift->StepLift(T, 8.0f);
	TestEqual(TEXT("Still MovingUp mid-trip"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));
	TestFalse(TEXT("Bottom doors remain closed mid-trip"), Lift->AreBottomDoorsOpen());
	TestFalse(TEXT("Top doors remain closed mid-trip"), Lift->AreTopDoorsOpen());
	TestTrue(TEXT("Boarded companion stays inside cabin mid-trip"),
		OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), Companion->GetActorLocation()));

	// 4. Arrive at top (remaining 8.5s): top doors open, floor zone switches to raum5_porter!
	T += 8.5;
	Lift->StepLift(T, 8.5f);
	TestEqual(TEXT("ArrivedAtTop"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ArrivedAtTop));
	TestTrue(TEXT("Top doors open on arrival"), Lift->AreTopDoorsOpen());
	TestFalse(TEXT("Bottom doors closed on arrival"), Lift->AreBottomDoorsOpen());
	TestEqual(TEXT("Floor zone switched to raum5_porter (Hall)"), Lift->GetCurrentFloorZone(), FName(TEXT("raum5_porter")));
	TestEqual(TEXT("OnArrivedAtFloor reported raum5_porter"), ArrivedZone, FName(TEXT("raum5_porter")));
	TestFalse(TEXT("Companion disembarked safely out of cabin upon top arrival"),
		OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), Companion->GetActorLocation()));
	TestFalse(TEXT("Disembarked companion is safely outside lower nest"),
		OutpostLiftRules::IsPointInLowerNest(Companion->GetActorLocation()));

	// 5. Player1 exits cabin into Porter hall -> empty cabin sees Straggler2 still in lower nest -> automatically returns down!
	Player1->SetActorLocation(OutpostLiftRules::ResolveSafeTopExitPosition(TopPos));
	for (int32 s = 0; s < 3; ++s)
	{
		T += 1.0;
		Lift->StepLift(T, 1.0f);
	}
	TestEqual(TEXT("Empty cabin automatically enters ReturningDown for straggler"),
		static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ReturningDown));
	TestFalse(TEXT("Bottom doors closed during ReturningDown"), Lift->AreBottomDoorsOpen());
	TestFalse(TEXT("Top doors closed during ReturningDown"), Lift->AreTopDoorsOpen());

	// Finish return trip down -> opens at bottom for Straggler2 while Companion STAYS safely up in Porter hall!
	T += 16.5;
	Lift->StepLift(T, 16.5f);
	TestEqual(TEXT("Returned to WaitingAtBottom for straggler"),
		static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::WaitingAtBottom));
	TestTrue(TEXT("Bottom doors open again for straggler"), Lift->AreBottomDoorsOpen());
	TestFalse(TEXT("Companion stayed up in Porter hall and did NOT ride back down to lower nest"),
		OutpostLiftRules::IsPointInLowerNest(Companion->GetActorLocation()));

	// 6. Post-boss death/reload recovery: ResolvePostBossSafeSpawn places player safely in raum5_porter (outside lower nest)!
	FTransform SafePostBoss;
	TestTrue(TEXT("Post-boss safe spawn resolves cleanly"), AOutpostLift::ResolvePostBossSafeSpawn(Rig.World, SafePostBoss, 0));
	TestFalse(TEXT("Safe post-boss spawn is NOT trapped in lower nest"), OutpostLiftRules::IsPointInLowerNest(SafePostBoss.GetLocation()));
	TestTrue(TEXT("Safe post-boss spawn is near Porter hall exit"), FVector::Dist2D(SafePostBoss.GetLocation(), TopPos) < 900.f);

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLiftTwoGroupsConcurrentIsolationTest,
	"Outpost.Lift.TwoGroupsConcurrentIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLiftTwoGroupsConcurrentIsolationTest::RunTest(const FString&)
{
	FLiftTestRig Rig;
	if (!TestTrue(TEXT("Setup concurrent group lifts rig"), Rig.Setup(TEXT("OutpostLiftTwoGroupsWorld"))))
	{
		return false;
	}

	// Group isolation predicate
	TestTrue(TEXT("Group 1 cabin blocks Group 1 players"), OutpostLiftRules::ShouldCabinBlockGroup(1, 1));
	TestFalse(TEXT("Group 1 cabin NEVER blocks Group 2 players"), OutpostLiftRules::ShouldCabinBlockGroup(1, 2));
	TestFalse(TEXT("Group 2 cabin NEVER blocks Group 1 players"), OutpostLiftRules::ShouldCabinBlockGroup(2, 1));

	AOutpostLift* Lift1 = AOutpostLift::SpawnGroupLift(Rig.World, 1);
	AOutpostLift* Lift2 = AOutpostLift::SpawnGroupLift(Rig.World, 2);
	if (!TestNotNull(TEXT("Lift 1 spawned"), Lift1) || !TestNotNull(TEXT("Lift 2 spawned"), Lift2))
	{
		Rig.Teardown();
		return false;
	}
	TestNotEqual(TEXT("Two groups get two distinct lift actors"), static_cast<void*>(Lift1), static_cast<void*>(Lift2));

	// Start Group 1 at t=0, Group 2 at t=6 -> both travel simultaneously at independent positions along the shaft!
	Lift1->ActivateAfterBossDead(0.0);
	Lift2->ActivateAfterBossDead(0.0);
	TestTrue(TEXT("Group 1 departs at t=0"), Lift1->StartTripUp(0.0));
	TestTrue(TEXT("Group 2 departs at t=6"), Lift2->StartTripUp(6.0));

	Lift1->StepLift(10.0, 1.0f);
	Lift2->StepLift(10.0, 1.0f);
	TestEqual(TEXT("Group 1 is MovingUp at t=10"), static_cast<uint8>(Lift1->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));
	TestEqual(TEXT("Group 2 is MovingUp at t=10"), static_cast<uint8>(Lift2->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));
	TestTrue(TEXT("Concurrent cabins are at distinct independent positions at t=10"),
		FVector::Dist(Lift1->GetActorLocation(), Lift2->GetActorLocation()) > 500.f);

	// Group 1 arrives at top at t=16.5 while Group 2 is still moving up!
	Lift1->StepLift(16.5, 1.0f);
	Lift2->StepLift(16.5, 1.0f);
	TestEqual(TEXT("Group 1 arrived at top at t=16.5"), static_cast<uint8>(Lift1->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ArrivedAtTop));
	TestEqual(TEXT("Group 2 still moving up cleanly at t=16.5"), static_cast<uint8>(Lift2->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));

	// Group 2 arrives at top at t=22.5 without interfering with Group 1!
	Lift2->StepLift(22.5, 1.0f);
	TestEqual(TEXT("Group 2 arrived at top at t=22.5"), static_cast<uint8>(Lift2->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ArrivedAtTop));

	// ApplyGroupCollisionFilter guarantees Lift2's moving floor ignores Group 1's player actor in the Porter hall.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* PlayerGroup1 = Rig.World->SpawnActor<ACharacter>(Lift1->GetPath().Last(), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Group 1 player spawned"), PlayerGroup1))
	{
		Lift2->ApplyGroupCollisionFilter(PlayerGroup1, 1);
		UStaticMeshComponent* Floor2 = Lift2->GetFloorComponent();
		TestNotNull(TEXT("Group 2 cabin floor component exists"), Floor2);
		if (Floor2)
		{
			TestTrue(TEXT("Group 2 cabin floor ignores Group 1 player actor in Porter hall"),
				Floor2->GetMoveIgnoreActors().Contains(PlayerGroup1));
		}
	}

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLiftRealWorldRideShaftRecoveryEvictAndPerPlayerTest,
	"Outpost.Lift.RealWorldRideShaftRecoveryEvictAndPerPlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostLiftRealWorldRideShaftRecoveryEvictAndPerPlayerTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	// Real game-world startup sequence (AOutpostGameMode -> AOutpostArena -> AOutpostLift -> SpawnAllGates -> ReapplyDoorAndGateStates).
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create real game test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in real game test world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	AOutpostLift* Lift = AOutpostLift::FindLift(World, 0);
	if (!TestNotNull(TEXT("Shared lift spawned by AOutpostArena"), Lift))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Mandatory floor checks: named default subobject, mesh assigned, net-stable for FBasedMovementInfo.
	UStaticMeshComponent* Floor = Lift->GetFloorComponent();
	TestNotNull(TEXT("LiftFloor component exists"), Floor);
	if (Floor)
	{
		UStaticMesh* FloorMesh = Floor->GetStaticMesh();
		TestNotNull(TEXT("LiftFloor has StaticMesh assigned"), FloorMesh);
		TestTrue(TEXT("LiftFloor is name-stable for networking"), Floor->IsNameStableForNetworking());
		TestEqual(TEXT("LiftFloor is Movable"), static_cast<uint8>(Floor->Mobility.GetValue()), static_cast<uint8>(EComponentMobility::Movable));
	}

	// Verify mid-shaft save position (Z = -600, previously missed by Z < -1200!) is detected as inside shaft -> safe top exit!
	const TArray<FVector>& Path = Lift->GetPath();
	TestTrue(TEXT("Mid-shaft Z=-600 detected as in shaft/nest"),
		OutpostLiftRules::IsPointInLiftShaftOrNest(Path, FVector(800.f, 3500.f, -600.f)));
	TestTrue(TEXT("Horizontal shaft Z=-600 detected as in shaft/nest"),
		OutpostLiftRules::IsPointInLiftShaftOrNest(Path, FVector(-2000.f, 3500.f, -600.f)));
	TestFalse(TEXT("Porter hall north of porter_sperre is safely outside shaft"),
		OutpostLiftRules::IsPointInLiftShaftOrNest(Path, OutpostLiftRules::ResolveSafeTopExitPosition(Path.Last())));

	// Verify courtyard state transitions (H2 Vorposten, H8 Fertig) NEVER re-enable static nest_aufzug collision in the shaft!
	if (AOutpostScene* Scene = AOutpostScene::FindScene(World))
	{
		for (const EOutpostCourtyardState CourtyardState : { EOutpostCourtyardState::Vorposten, EOutpostCourtyardState::Fertig })
		{
			Scene->SetCourtyardState(CourtyardState);
			WorldWrapper.TickTestWorld(0.05f);
			for (TActorIterator<AOutpostArena> It(World); It; ++It)
			{
				TArray<UStaticMeshComponent*> ArenaMeshes;
				It->GetComponents<UStaticMeshComponent>(ArenaMeshes);
				for (UStaticMeshComponent* Comp : ArenaMeshes)
				{
					if (!Comp)
					{
						continue;
					}
					const FName Zone = OutpostGraybox::FindComponentZone(Comp);
					if (Zone == TEXT("nest_aufzug") || Zone == TEXT("nest_einstieg") || Zone == TEXT("nest_ausstieg"))
					{
						TestEqual(TEXT("Static lift clone keeps NoCollision after courtyard switch"),
							static_cast<uint8>(Comp->GetCollisionEnabled()), static_cast<uint8>(ECollisionEnabled::NoCollision));
						TestFalse(TEXT("Static lift clone stays hidden after courtyard switch"), Comp->IsVisible());
					}
				}
			}
		}
	}

	// Activate lift after boss dead -> bottom doors & nest_sperre open, static nest_einstieg suppressed!
	Lift->ActivateAfterBossDead(World->GetTimeSeconds());
	WorldWrapper.TickTestWorld(0.05f);
	TestTrue(TEXT("Bottom doors open after activation"), Lift->AreBottomDoorsOpen());
	if (const AOutpostGate* NestSperre = AOutpostGate::FindGate(World, TEXT("nest_sperre")))
	{
		TestTrue(TEXT("nest_sperre gate opened"), NestSperre->IsOpen());
	}

	// Real ride test: possess an AOutpostCharacter with a real PlayerController (so UE's UpdateBasedMovement runs!)
	// AND place an unpossessed companion inside the cabin so both native based riding and unbased fallback are verified!
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector BottomPos = Path[0];
	APlayerController* RiderPC = World->SpawnActor<APlayerController>(BottomPos, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Rider = World->SpawnActor<AOutpostCharacter>(BottomPos + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	ACharacter* UncontrolledCompanion = World->SpawnActor<ACharacter>(BottomPos + FVector(-90.f, 90.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Rider PlayerController spawned"), RiderPC) && TestNotNull(TEXT("Rider AOutpostCharacter spawned"), Rider))
	{
		ULocalPlayer* RiderLP = NewObject<ULocalPlayer>(GEngine);
		RiderPC->SetPlayer(RiderLP);
		RiderPC->Possess(Rider);
		// Settle character onto LiftFloor with real physics ticks.
		for (int32 i = 0; i < 8; ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		TestEqual(TEXT("Possessed rider is based on LiftFloor before departure"),
			Rider->GetCharacterMovement()->GetMovementBase(), static_cast<UPrimitiveComponent*>(Lift->GetFloorComponent()));
		const float StartRiderZ = static_cast<float>(Rider->GetActorLocation().Z);
		TestTrue(TEXT("StartTripUp succeeds with clear doorway"), Lift->StartTripUp(World->GetTimeSeconds()));
		TestEqual(TEXT("Lift entered MovingUp"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::MovingUp));

		// Tick 4 seconds of real world simulation (cabin climbs upward along segment 0->1).
		for (int32 i = 0; i < 80; ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		const float MidRiderZ = static_cast<float>(Rider->GetActorLocation().Z);
		const float MidCabinZ = static_cast<float>(Lift->GetActorLocation().Z);
		TestTrue(
			FString::Printf(TEXT("Rider rode upward with moving cabin (StartZ=%.0f MidRiderZ=%.0f MidCabinZ=%.0f)"), StartRiderZ, MidRiderZ, MidCabinZ),
			MidRiderZ > StartRiderZ + 300.f && MidRiderZ >= MidCabinZ - 40.f);
		if (UncontrolledCompanion)
		{
			const float MidCompZ = static_cast<float>(UncontrolledCompanion->GetActorLocation().Z);
			TestTrue(
				FString::Printf(TEXT("Unpossessed companion also rode upward without falling through floor (MidCompZ=%.0f MidCabinZ=%.0f)"), MidCompZ, MidCabinZ),
				MidCompZ >= MidCabinZ - 40.f);
		}

		// Advance into the horizontal traverse segment (Path[1] -> Path[2], X moving west from +800 to -4600)
		// and jump mid-traverse: UE's bImpartBaseVelocityX/Y/Z imparts horizontal cabin speed, so
		// CarryUnbasedCabinPawns must NOT double-apply Delta.X/Y/Z and throw the rider into the front wall!
		bool bReachedHorizontalSegment = false;
		for (int32 i = 0; i < 120 && Lift->GetPhase() == EOutpostLiftPhase::MovingUp; ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
			if (Path.Num() >= 3
				&& Lift->GetActorLocation().X < Path[1].X - 150.f
				&& Lift->GetActorLocation().X > Path[2].X + 1200.f)
			{
				bReachedHorizontalSegment = true;
				break;
			}
		}
		if (TestTrue(TEXT("Lift reached horizontal traverse segment (Path[1]->Path[2])"), bReachedHorizontalSegment))
		{
			TestTrue(TEXT("C15: LiftFloor reports true horizontal ComponentVelocity during traverse"),
				Lift->GetFloorComponent() && FMath::Abs(Lift->GetFloorComponent()->GetComponentVelocity().X) > 200.f);
			const float PreJumpOffsetX = static_cast<float>(Rider->GetActorLocation().X - Lift->GetActorLocation().X);
			Rider->Jump();
			bool bObservedFalling = false;
			float MaxJumpDriftX = 0.f;
			for (int32 i = 0; i < 18; ++i) // 0.9 s full jump arc during horizontal traverse
			{
				WorldWrapper.TickTestWorld(0.05f);
				if (Rider->GetCharacterMovement()->IsFalling())
				{
					bObservedFalling = true;
				}
				const float CurOffsetX = static_cast<float>(Rider->GetActorLocation().X - Lift->GetActorLocation().X);
				MaxJumpDriftX = FMath::Max(MaxJumpDriftX, FMath::Abs(CurOffsetX - PreJumpOffsetX));
			}
			const float PostJumpOffsetX = static_cast<float>(Rider->GetActorLocation().X - Lift->GetActorLocation().X);
			TestTrue(TEXT("Rider jumped during horizontal cabin traverse"), bObservedFalling);
			TestTrue(
				FString::Printf(TEXT("C15: Max jump drift X stayed tight throughout entire arc (MaxDriftX=%.1f cm, Pre=%.1f, Post=%.1f)"),
					MaxJumpDriftX, PreJumpOffsetX, PostJumpOffsetX),
				MaxJumpDriftX < 80.f);
			TestTrue(TEXT("Rider stayed cleanly inside cabin after horizontal-traverse jump"),
				OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), Rider->GetActorLocation()));
		}

		// Finish trip to top and verify 8-second AFK idle eviction + automatic return down!
		for (int32 i = 0; i < 260 && Lift->GetPhase() == EOutpostLiftPhase::MovingUp; ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		TestEqual(TEXT("Lift reached ArrivedAtTop via real ticks"), static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ArrivedAtTop));

		// Keep Rider standing inside cabin for > 8 s -> must be gently evicted into Porter hall, then cabin returns down automatically!
		Lift->RegisterGroupMember(Rider);
		for (int32 i = 0; i < 190; ++i) // 9.5 s
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		TestFalse(TEXT("Idle rider evicted out of cabin after 8 s"),
			OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), Rider->GetActorLocation()));

		for (int32 i = 0; i < 60 && Lift->GetPhase() == EOutpostLiftPhase::ArrivedAtTop; ++i) // up to 3 s grace
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		TestEqual(TEXT("Empty cabin automatically returned down even with no explicit straggler"),
			static_cast<uint8>(Lift->GetPhase()), static_cast<uint8>(EOutpostLiftPhase::ReturningDown));
	}

	// Per-player boss progress check: Player B without h8_down_into_nest MUST NOT get post-boss teleport even when lift is unlocked!
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->RegisterOrRestorePlayer(TEXT("player_no_boss"));
		FTransform UnusedTransform;
		TestFalse(TEXT("Player without Brood Mother kill does NOT get post-boss teleport"),
			AOutpostLift::ResolvePostBossSafeSpawnForPlayerKey(World, TEXT("player_no_boss"), UnusedTransform, 0));
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
