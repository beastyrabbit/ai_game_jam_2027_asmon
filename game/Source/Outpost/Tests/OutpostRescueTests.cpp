#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDeathUi.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostInputRouter.h"
#include "OutpostNpc.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostSession.h"
#include "OutpostShapes.h"
#include "Tests/AutomationCommon.h"

namespace OutpostRescueTestHelpers
{
	AOutpostCharacter* SpawnPossessedPlayer(UWorld* World, const FVector& Location, APlayerController*& OutPC, ULocalPlayer*& OutLP)
	{
		OutLP = nullptr;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		OutPC = World->SpawnActor<APlayerController>(Location, FRotator::ZeroRotator, Params);
		AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(Location, FRotator::ZeroRotator, Params);
		if (OutPC && Char)
		{
			OutLP = NewObject<ULocalPlayer>(World->GetGameInstance());
			OutPC->SetPlayer(OutLP);
			OutPC->ResetIgnoreInputFlags();
			OutPC->Possess(Char);
		}
		return Char;
	}

	void CleanupLocalPlayer(APlayerController* PC, ULocalPlayer* LP)
	{
		if (PC)
		{
			PC->UnPossess();
			PC->Player = nullptr;
		}
		if (LP)
		{
			LP->PlayerController = nullptr;
		}
	}

	void ApplyFatalDamageWithHistory(AOutpostCharacter* Char)
	{
		Char->RecordIncomingHit(FName(TEXT("runner")), FName(TEXT("bite")), 18.f);
		Char->RecordIncomingHit(FName(TEXT("spitter")), FName(TEXT("spit")), 22.f);
		Char->RecordIncomingHit(FName(TEXT("runner")), FName(TEXT("bite")), 85.f);
		FDamageEvent Dmg;
		Char->TakeDamage(200.f, Dmg, nullptr, nullptr);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostRescueSoloDroneAutopilotAndSerumTest,
	"Outpost.Rescue.SoloDeathDroneAutopilotAndSerum",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostRescueSoloDroneAutopilotAndSerumTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable InstantCVar(TEXT("outpost.InstantRespawn"));
	InstantCVar.Set(TEXT("0"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create world for I6b solo rescue test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in I6b solo rescue world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(World);
	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(World);
	if (!TestNotNull(TEXT("OutpostRescueSubsystem active"), RescueSub)
		|| !TestNotNull(TEXT("OutpostInputRouter active"), Router)
		|| !TestNotNull(TEXT("OutpostDeathUiSubsystem active"), DeathUi))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Verify Nest safe point resolves to Airlock ("Schleuse").
	const FOutpostSafePointInfo NestSafe = OutpostRescueRules::ResolveSafePointForLocation(World, FVector(-4000.f, 1800.f, -2600.f), TEXT("nest6_hoehle"));
	TestEqual(TEXT("Nest safe point zone is schleuse"), NestSafe.ZoneId, FName(TEXT("schleuse")));
	TestTrue(TEXT("Nest safe point near Airlock"), FVector::Dist(NestSafe.Location, FVector(-6000.f, 0.f, -500.f)) < 50.f);

	// 1. Spawn player near courtyard, record 2 prior hits + fatal hit -> body stays downed (no 2.5s auto-respawn).
	APlayerController* PC = nullptr;
	ULocalPlayer* LP = nullptr;
	AOutpostCharacter* Player = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-3800.f, -8400.f, 110.f), PC, LP);
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(Player);
	TestTrue(TEXT("Player entered Downed state"), Player->IsDowned());
	TestFalse(TEXT("Downed player is not Alive"), Player->IsAlive());
	TestTrue(TEXT("Downed player carries shared OutpostEnemyRules::DownedPlayerTag"), OutpostEnemyRules::HasDownedTag(Player->Tags));
	TestFalse(TEXT("Enemies ignore downed player"), AOutpostEnemy::IsTargetableCombatPlayer(Player));

	// Verify live push into UOutpostDeathUiSubsystem (jam/menue ebb2ad5 contract)!
	TestEqual(TEXT("DeathUi entered Downed phase"), static_cast<uint8>(DeathUi->GetPhase()), static_cast<uint8>(EOutpostDeathUiPhase::Downed));
	TestEqual(TEXT("DeathUi preserves exact fatal AttackerTypeId"), DeathUi->GetState().KillingHit.AttackerTypeId, FName(TEXT("runner")));
	TestEqual(TEXT("DeathUi reports 2 prior hits before fatal hit"), DeathUi->GetState().PriorHits.Num(), 2);

	// 2. Wait > 2.5 s without requesting drone -> legacy instant respawn must NOT fire!
	for (int32 i = 0; i < 60; ++i) // 3.0 s
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Player still downed after 3.0s (2.5s legacy respawn replaced)"), Player->IsDowned());

	// 2b. Player clicks "Send a rescue drone" via OutpostDeathUiSubsystem -> spawns personal drone at safe point!
	DeathUi->RequestSendDrone();
	WorldWrapper.TickTestWorld(0.05f);
	AOutpostRescueDrone* Drone = Player->GetRescueRepState().ActiveDrone.Get();
	if (!TestNotNull(TEXT("Rescue drone spawned after DeathUi::RequestSendDrone"), Drone))
	{
		OutpostRescueTestHelpers::CleanupLocalPlayer(PC, LP);
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	TestFalse(TEXT("Rescue drone has actor collision disabled (never blocks or triggers switches)"), Drone->GetActorEnableCollision());
	TestTrue(TEXT("Rescue drone carries OutpostEnemyRules::RescueDroneTag"), OutpostEnemyRules::HasRescueDroneTag(Drone->Tags));
	TestTrue(TEXT("Enemies/bosses ignore rescue drone"), UOutpostBossComponent::IsActorIgnoredByEnemies(Drone));
	TestEqual(TEXT("DeathUi transitioned to DroneFlight"), static_cast<uint8>(DeathUi->GetPhase()), static_cast<uint8>(EOutpostDeathUiPhase::DroneFlight));

	// 2c. Manual flight via real OutpostInputRouter W key moves drone forward before autopilot takes over!
	const FVector DronePosBeforeManual = Drone->GetActorLocation();
	Router->ResetAllGameplayInputs();
	Router->GetCore().HandleKeyDown(EKeys::W);
	for (int32 i = 0; i < 8; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	Router->GetCore().HandleKeyUp(EKeys::W);
	TestTrue(TEXT("Manual W input via InputRouter flew drone forward"),
		FVector::Dist(Drone->GetActorLocation(), DronePosBeforeManual) > 150.f);

	// 3. Toggle autopilot via DeathUi -> drone flies all the way to the body and reaches serum range!
	DeathUi->RequestToggleAutopilot();
	for (int32 i = 0; i < 240; ++i) // up to 12 s of flight
	{
		WorldWrapper.TickTestWorld(0.05f);
		if (DeathUi->GetState().bDroneInSerumRange)
		{
			break;
		}
	}
	TestTrue(TEXT("Autopilot active on drone & UI"), DeathUi->GetState().bAutopilotActive);
	TestTrue(TEXT("Drone reached serum range of body via autopilot"), DeathUi->GetState().bDroneInSerumRange);

	// 4. Hold serum via DeathUi delegate for 1.5 s -> player stands up with half health (50 HP) + 3 s protection!
	DeathUi->SetSerumHoldInput(true);
	for (int32 i = 0; i < 40 && Player->IsDowned(); ++i) // up to 2.0 s
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	DeathUi->SetSerumHoldInput(false);
	TestFalse(TEXT("Player stood up after 1.5s amber serum hold"), Player->IsDowned());
	TestTrue(TEXT("Player is Alive again"), Player->IsAlive());
	TestFalse(TEXT("DownedPlayerTag removed on stand-up"), OutpostEnemyRules::HasDownedTag(Player->Tags));
	TestTrue(TEXT("SerumProtectedTag active for 3s protection"), OutpostEnemyRules::HasDamageProtectionTag(Player->Tags));
	TestEqual(TEXT("Stood up with half health (50 HP)"), Player->GetHealth(), Player->GetMaxHealth() * 0.5f, 0.5f);
	TestTrue(TEXT("3-second spawn protection active after revive"), Player->IsSpawnProtected());
	TestEqual(TEXT("DeathUi shows RevivedProtection banner"), static_cast<uint8>(DeathUi->GetPhase()), static_cast<uint8>(EOutpostDeathUiPhase::RevivedProtection));
	TestNull(TEXT("Rescue drone destroyed after revive"), Player->GetRescueRepState().ActiveDrone.Get());

	// Damage during 3-second protection must be completely blocked!
	FDamageEvent TestDmg;
	const float Blocked = Player->TakeDamage(40.f, TestDmg, nullptr, nullptr);
	TestEqual(TEXT("Damage blocked during 3s spawn protection"), Blocked, 0.f, 0.01f);
	TestEqual(TEXT("Health unchanged during 3s spawn protection"), Player->GetHealth(), Player->GetMaxHealth() * 0.5f, 0.5f);

	// After 3 seconds, SerumProtectedTag clears cleanly!
	for (int32 i = 0; i < 65; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestFalse(TEXT("3s spawn protection expired"), Player->IsSpawnProtected());
	TestFalse(TEXT("SerumProtectedTag removed after 3s"), OutpostEnemyRules::HasDamageProtectionTag(Player->Tags));

	Router->ResetAllGameplayInputs();
	OutpostRescueTestHelpers::CleanupLocalPlayer(PC, LP);
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostRescueUnreachableBodyAndAllyBossSaveTest,
	"Outpost.Rescue.UnreachableFallbackAllyReviveBossWipeAndSave",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostRescueUnreachableBodyAndAllyBossSaveTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable InstantCVar(TEXT("outpost.InstantRespawn"));
	InstantCVar.Set(TEXT("0"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create world for I6b fallback/ally/boss/save test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in I6b fallback/ally/boss/save world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(World);
	if (!TestNotNull(TEXT("RescueSubsystem present"), RescueSub))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// 1. Unreachable body (embedded inside blocking solid wall): ResolveSafeStandUpLocation MUST find walkable spot within 10 m!
	const FVector ClearFloor(-3800.f, -8400.f, 100.f);
	AActor* BlockerActor = World->SpawnActor<AActor>(ClearFloor, FRotator::ZeroRotator);
	UStaticMeshComponent* BlockerBox = nullptr;
	if (BlockerActor)
	{
		OutpostShapes::RequireAssets();
		USceneComponent* Root = NewObject<USceneComponent>(BlockerActor);
		BlockerActor->SetRootComponent(Root);
		Root->RegisterComponent();
		BlockerBox = OutpostShapes::Add(BlockerActor, Root, OutpostShapes::EShape::Cube, FVector::ZeroVector, FVector(180.f, 180.f, 260.f), FLinearColor::Gray);
		BlockerBox->SetCollisionProfileName(TEXT("BlockAll"));
	}
	FVector FallbackSpot = FVector::ZeroVector;
	bool bUsedFallback = false;
	TestFalse(TEXT("Embedded body spot is NOT directly reachable"), OutpostRescueRules::IsBodySpotDirectlyReachable(World, nullptr, ClearFloor));
	TestTrue(TEXT("Walkable fallback stand-up spot resolved within 10 m"),
		OutpostRescueRules::ResolveSafeStandUpLocation(World, nullptr, ClearFloor, ClearFloor + FVector(300.f, 0.f, 0.f), FallbackSpot, bUsedFallback));
	TestTrue(TEXT("Fallback flag is true"), bUsedFallback);
	TestTrue(TEXT("Fallback spot is within 10 m (1000 cm) of body"), FVector::Dist2D(FallbackSpot, ClearFloor) <= 1025.f);
	if (BlockerActor) { BlockerActor->Destroy(); }

	// 2. Ally/teammate revive WITHOUT serum + companion NPC auto-revive!
	APlayerController* PC1 = nullptr;
	ULocalPlayer* LP1 = nullptr;
	APlayerController* PC2 = nullptr;
	ULocalPlayer* LP2 = nullptr;
	AOutpostCharacter* Player1 = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-3600.f, -8200.f, 110.f), PC1, LP1);
	AOutpostCharacter* Player2 = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-3520.f, -8200.f, 110.f), PC2, LP2);
	if (TestNotNull(TEXT("Player1 spawned"), Player1) && TestNotNull(TEXT("Player2 spawned"), Player2))
	{
		OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(Player1);
		TestTrue(TEXT("Player1 downed"), Player1->IsDowned());
		for (int32 i = 0; i < 45 && Player1->IsDowned(); ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
			RescueSub->ServerTickAllyRevive(Player2, TEXT("Teammate"), Player1);
		}
		TestFalse(TEXT("Teammate revived Player1 without serum using server clock"), Player1->IsDowned());
		TestTrue(TEXT("Player1 alive with half health"), Player1->IsAlive() && FMath::IsNearlyEqual(Player1->GetHealth(), 50.f, 0.5f));

		// Companion NPC auto-revives a downed player without serum via ServerTickRescues!
		Player1->CompleteReviveAtLocation(FVector(-3600.f, -8200.f, 110.f), 1.f, 0.f, false);
		FActorSpawnParameters NpcParams;
		NpcParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostNpc* Companion = World->SpawnActor<AOutpostNpc>(FVector(-3540.f, -8200.f, 110.f), FRotator::ZeroRotator, NpcParams);
		if (TestNotNull(TEXT("Companion NPC spawned"), Companion))
		{
			OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(Player1);
			TestTrue(TEXT("Player1 downed before companion revive"), Player1->IsDowned());
			for (int32 i = 0; i < 50 && Player1->IsDowned(); ++i)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			TestFalse(TEXT("Living companion NPC automatically revived Player1 without serum"), Player1->IsDowned());
			Companion->Destroy();
		}
	}

	// 3. Boss fight: drone waits at entrance while teammate lives; resets boss via UOutpostBossComponent::NotifyAllPlayersDownedInBossArena when all downed!
	FActorSpawnParameters BossParams;
	BossParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Porter = World->SpawnActor<AOutpostEnemy>(FVector(-4600.f, 0.f, 100.f), FRotator::ZeroRotator, BossParams);
	if (TestNotNull(TEXT("Porter boss actor spawned"), Porter))
	{
		Porter->Activate(0, FVector(-4600.f, 0.f, 0.f));
		const int32 PorterBossIndex = UOutpostData::Get(World).FindBossIndexById(TEXT("porter"));
		UOutpostBossComponent* BossComp = Porter->GetBossComponent();
		const bool bConfigured = BossComp && PorterBossIndex != INDEX_NONE && BossComp->ConfigureForBoss(PorterBossIndex);
		if (TestTrue(TEXT("Porter configured as active boss"), bConfigured && BossComp->IsActiveBoss()))
		{
			const FVector ArenaCenter = BossComp->GetBossDef()->GetArenaCenter();
			Player1->CompleteReviveAtLocation(ArenaCenter + FVector(200.f, 0.f, 100.f), 1.f, 0.f, false);
			Player2->CompleteReviveAtLocation(ArenaCenter + FVector(-200.f, 0.f, 100.f), 1.f, 0.f, false);

			// Player1 goes down while Player2 still fights -> drone waits at boss entrance, boss does NOT reset yet!
			OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(Player1);
			TestTrue(TEXT("Player1 downed in boss arena"), Player1->IsDowned());
			FOutpostDeathUiState BossUiState;
			Player1->BuildDeathUiState(BossUiState);
			TestTrue(TEXT("Drone waits at boss entrance while teammate still fights"), BossUiState.bWaitingAtBossEntrance);
			TestEqual(TEXT("Boss NOT reset while Player2 still alive"), BossComp->GetEncounterResetCount(), 0);

			// Now Player2 also goes down -> ALL players in boss arena are downed ->
			// deferred boss reset runs cleanly on next tick (A1), boss resets, and BOTH players stand back up at the safe boss entrance with full control restored (A3)!
			OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(Player2);
			WorldWrapper.TickTestWorld(0.05f);
			TestTrue(TEXT("Boss encounter reset when all players in arena are downed"), BossComp->GetEncounterResetCount() >= 1);
			TestFalse(TEXT("Player1 stood back up after boss reset (never permanently downed)"), Player1->IsDowned());
			TestTrue(TEXT("Player1 regained alive/controllable state at boss entrance"), Player1->IsAlive());
			TestFalse(TEXT("Player2 stood back up after boss reset (never permanently downed)"), Player2->IsDowned());
			TestTrue(TEXT("Player2 regained alive/controllable state at boss entrance"), Player2->IsAlive());
		}
		Porter->Destroy();
	}

	// 4. Quitting / saving while downed in Nest persists Airlock safe point (never the downed body position)!
	APlayerController* NestPC = nullptr;
	ULocalPlayer* NestLP = nullptr;
	AOutpostCharacter* NestPlayer = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-4000.f, 1800.f, -2500.f), NestPC, NestLP);
	if (TestNotNull(TEXT("Nest player spawned"), NestPlayer))
	{
		OutpostRescueTestHelpers::ApplyFatalDamageWithHistory(NestPlayer);
		TestTrue(TEXT("Nest player downed in cave"), NestPlayer->IsDowned());
		FOutpostSafePointInfo SavePt;
		TestTrue(TEXT("ResolveSafeSaveLocationForDownedPlayer succeeds"),
			UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(NestPlayer, SavePt));
		TestEqual(TEXT("Downed Nest save points to Airlock (schleuse)"), SavePt.ZoneId, FName(TEXT("schleuse")));
		TestTrue(TEXT("Downed Nest save location is Airlock, not cave body"),
			FVector::Dist(SavePt.Location, FVector(-6000.f, 0.f, -500.f)) < 50.f);
	}

	OutpostRescueTestHelpers::CleanupLocalPlayer(NestPC, NestLP);
	OutpostRescueTestHelpers::CleanupLocalPlayer(PC2, LP2);
	OutpostRescueTestHelpers::CleanupLocalPlayer(PC1, LP1);
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
