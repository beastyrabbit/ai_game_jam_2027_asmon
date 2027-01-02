#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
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
			OutLP = NewObject<ULocalPlayer>(GEngine);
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

	/**
	 * Triggers a real, server-validated telegraphed attack via UOutpostAttackSubsystem::StartAttackFromDef
	 * and advances real world ticks until the attack impacts and delivers damage (respects 60 dmg / 1.5 s burst cap).
	 */
	bool DownPlayerViaRealEnemyAttacks(
		FTestWorldWrapper& WorldWrapper,
		UWorld* World,
		AOutpostEnemy* Attacker,
		AOutpostCharacter* Victim,
		const FString& AttackIdStr)
	{
		UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(World);
		if (!AttackSys || !Attacker || !Victim)
		{
			return false;
		}
		FOutpostAttackDef Def;
		Def.Id = AttackIdStr;
		Def.Shape = TEXT("circle");
		Def.Radius = 350.f;
		Def.WarningSeconds = 0.40f;
		Def.Damage = 55.f;
		Def.GroundTelegraph = false;
		Def.RequireLineOfSight = false;

		for (int32 Wave = 0; Wave < 3 && Victim->IsAlive(); ++Wave)
		{
			const uint32 Id = AttackSys->StartAttackFromDef(Attacker, Def, Victim->GetActorLocation(), FVector::ForwardVector);
			// Advance past warning + server fallback timeout so UOutpostAttackSubsystem::Tick delivers real damage!
			for (int32 Step = 0; Step < 28 && Victim->IsAlive(); ++Step)
			{
				WorldWrapper.TickTestWorld(0.05f);
				if (Step == 9 && Id != 0)
				{
					AttackSys->ReceiveClientAttackOutcome(Victim, Id, true, Victim->GetActorLocation());
				}
			}
			// Wait past the 1.5 s rolling burst cap window before the next lethal attack wave.
			for (int32 Wait = 0; Wait < 24 && Victim->IsAlive(); ++Wait)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
		}
		return Victim->IsDowned();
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

	// B7: Verify real graybox.json safe markers (Nest -> Airlock, Courtyard -> Start im Innenhof, Forecourt -> Start auf dem Vorplatz).
	const FOutpostSafePointInfo NestSafe = OutpostRescueRules::ResolveSafePointForLocation(World, FVector(-4000.f, 1800.f, -2600.f), TEXT("nest6_hoehle"));
	TestEqual(TEXT("Nest safe point zone is schleuse"), NestSafe.ZoneId, FName(TEXT("schleuse")));
	TestTrue(TEXT("Nest safe point near Airlock"), FVector::Dist(NestSafe.Location, FVector(-6000.f, 0.f, -500.f)) < 50.f);

	const FOutpostSafePointInfo CourtyardSafe = OutpostRescueRules::ResolveSafePointForLocation(World, FVector(900.f, -1500.f, 50.f), TEXT("raum4_innenhof"));
	TestEqual(TEXT("Courtyard safe point resolves to real 'Start im Innenhof' marker"), CourtyardSafe.ZoneId, FName(TEXT("raum4_innenhof")));
	TestTrue(TEXT("Courtyard safe point is at Start im Innenhof (1100, -1700), NOT Soft Landing"),
		FVector::Dist2D(CourtyardSafe.Location, FVector(1100.f, -1700.f, 0.f)) < 100.f);

	const FOutpostSafePointInfo ForecourtSafe = OutpostRescueRules::ResolveSafePointForLocation(World, FVector(-3500.f, -8000.f, 50.f), TEXT("aussen_vorplatz"));
	TestTrue(TEXT("Forecourt safe point is at Start auf dem Vorplatz (-3800, -8400)"),
		FVector::Dist2D(ForecourtSafe.Location, FVector(-3800.f, -8400.f, 0.f)) < 100.f);

	// 1. Spawn player + real Spitter enemy and down the player via REAL UOutpostAttackSubsystem attacks!
	APlayerController* PC = nullptr;
	ULocalPlayer* LP = nullptr;
	AOutpostCharacter* Player = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-3800.f, -8400.f, 110.f), PC, LP);
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Spitter = World->SpawnActor<AOutpostEnemy>(FVector(-3400.f, -8400.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (!TestNotNull(TEXT("Player spawned"), Player) || !TestNotNull(TEXT("Spitter spawned"), Spitter))
	{
		OutpostRescueTestHelpers::CleanupLocalPlayer(PC, LP);
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const int32 SpitterDefIdx = UOutpostData::Get(World).Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D)
	{
		return D.Id.Equals(TEXT("spitter"), ESearchCase::IgnoreCase);
	});
	Spitter->Activate(SpitterDefIdx != INDEX_NONE ? SpitterDefIdx : 0, FVector(-3400.f, -8400.f, 0.f));

	TestTrue(TEXT("Real telegraphed Spitter attacks downed player"),
		OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Spitter, Player, TEXT("spit")));
	TestTrue(TEXT("Player entered Downed state"), Player->IsDowned());
	TestFalse(TEXT("Downed player is not Alive"), Player->IsAlive());
	TestTrue(TEXT("Downed player carries shared OutpostEnemyRules::DownedPlayerTag"), OutpostEnemyRules::HasDownedTag(Player->Tags));
	TestFalse(TEXT("Enemies ignore downed player"), AOutpostEnemy::IsTargetableCombatPlayer(Player));

	// C14: Verify real attack definition ID & attacker type reached UOutpostDeathUiSubsystem!
	TestEqual(TEXT("DeathUi entered Downed phase"), static_cast<uint8>(DeathUi->GetPhase()), static_cast<uint8>(EOutpostDeathUiPhase::Downed));
	TestEqual(TEXT("C14: DeathUi preserves exact real AttackId ('spit')"), DeathUi->GetState().KillingHit.AttackId, FName(TEXT("spit")));
	TestTrue(TEXT("DeathUi recorded prior hit from wave 1"), DeathUi->GetState().PriorHits.Num() >= 1);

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
		Spitter->Destroy();
		OutpostRescueTestHelpers::CleanupLocalPlayer(PC, LP);
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	TestFalse(TEXT("Rescue drone has actor collision disabled"), Drone->GetActorEnableCollision());
	TestTrue(TEXT("Rescue drone carries OutpostEnemyRules::RescueDroneTag"), OutpostEnemyRules::HasRescueDroneTag(Drone->Tags));
	TestTrue(TEXT("Enemies/bosses ignore rescue drone"), UOutpostBossComponent::IsActorIgnoredByEnemies(Drone));
	TestEqual(TEXT("DeathUi transitioned to DroneFlight"), static_cast<uint8>(DeathUi->GetPhase()), static_cast<uint8>(EOutpostDeathUiPhase::DroneFlight));

	// C12: While flying the drone, body jump/dodge/fire inputs MUST NOT move or control the downed body!
	const FVector BodyPosBeforeDroneInput = Player->GetActorLocation();
	Router->ResetAllGameplayInputs();
	Router->GetCore().HandleKeyDown(EKeys::SpaceBar);
	Router->GetCore().HandleKeyDown(EKeys::LeftMouseButton);
	Router->GetCore().HandleKeyDown(EKeys::W);
	for (int32 i = 0; i < 8; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	Router->GetCore().HandleKeyUp(EKeys::W);
	Router->GetCore().HandleKeyUp(EKeys::LeftMouseButton);
	Router->GetCore().HandleKeyUp(EKeys::SpaceBar);
	TestTrue(TEXT("C12: Downed body stayed stationary while controlling rescue drone"),
		FVector::Dist2D(Player->GetActorLocation(), BodyPosBeforeDroneInput) < 5.f);

	// 3. Toggle autopilot via DeathUi -> drone flies to body and reaches serum range!
	DeathUi->RequestToggleAutopilot();
	for (int32 i = 0; i < 240; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
		if (DeathUi->GetState().bDroneInSerumRange)
		{
			break;
		}
	}
	TestTrue(TEXT("Autopilot active on drone & UI"), DeathUi->GetState().bAutopilotActive);
	TestTrue(TEXT("Drone reached serum range of body via autopilot"), DeathUi->GetState().bDroneInSerumRange);

	// 4. A2 check: Hold serum via DeathUi delegate -> enters SerumInject (>1%) and DOES NOT self-cancel; completes 1.5s cleanly!
	DeathUi->SetSerumHoldInput(true);
	bool bObservedSerumInjectPhase = false;
	for (int32 i = 0; i < 45 && Player->IsDowned(); ++i) // up to 2.25 s
	{
		WorldWrapper.TickTestWorld(0.05f);
		if (DeathUi->GetPhase() == EOutpostDeathUiPhase::SerumInject)
		{
			bObservedSerumInjectPhase = true;
		}
	}
	DeathUi->SetSerumHoldInput(false);
	TestTrue(TEXT("A2: Observed SerumInject phase without self-cancelling serum hold"), bObservedSerumInjectPhase);
	TestFalse(TEXT("Player stood up after 1.5s amber serum hold"), Player->IsDowned());
	TestTrue(TEXT("Player is Alive again"), Player->IsAlive());
	TestFalse(TEXT("DownedPlayerTag removed on stand-up"), OutpostEnemyRules::HasDownedTag(Player->Tags));
	TestTrue(TEXT("SerumProtectedTag active for 3s protection"), OutpostEnemyRules::HasDamageProtectionTag(Player->Tags));
	TestEqual(TEXT("Stood up with half health (50 HP)"), Player->GetHealth(), Player->GetMaxHealth() * 0.5f, 0.5f);
	TestTrue(TEXT("3-second spawn protection active after revive"), Player->IsSpawnProtected());
	TestNull(TEXT("Rescue drone destroyed after revive"), Player->GetRescueRepState().ActiveDrone.Get());

	// C13: Passive health regeneration MUST restart its 4 s timer on stand-up (still at 50 HP after 1.0 s)!
	for (int32 i = 0; i < 20; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestEqual(TEXT("C13: Regen does NOT fire immediately after standing up (still 50 HP at +1s)"),
		Player->GetHealth(), Player->GetMaxHealth() * 0.5f, 0.5f);

	// Damage during remaining 3-second protection must be completely blocked!
	FDamageEvent TestDmg;
	const float Blocked = Player->TakeDamage(40.f, TestDmg, nullptr, Spitter);
	TestEqual(TEXT("Damage blocked during 3s spawn protection"), Blocked, 0.f, 0.01f);

	// After 3 seconds total, SerumProtectedTag clears cleanly!
	for (int32 i = 0; i < 50; ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestFalse(TEXT("3s spawn protection expired"), Player->IsSpawnProtected());
	TestFalse(TEXT("SerumProtectedTag removed after 3s"), OutpostEnemyRules::HasDamageProtectionTag(Player->Tags));

	Spitter->Destroy();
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
	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	if (!TestNotNull(TEXT("RescueSubsystem present"), RescueSub) || !TestNotNull(TEXT("InputRouter present"), Router))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// 1. B6 check: Embedded body spot resolves walkable spot within 10 m, and mid-air void (no floor) is REJECTED!
	const FVector ClearFloor(-3800.f, -8400.f, 100.f);
	AActor* BlockerActor = World->SpawnActor<AActor>(ClearFloor, FRotator::ZeroRotator);
	if (BlockerActor)
	{
		OutpostShapes::RequireAssets();
		USceneComponent* Root = NewObject<USceneComponent>(BlockerActor);
		BlockerActor->SetRootComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldLocation(ClearFloor);
		UStaticMeshComponent* BlockerBox = OutpostShapes::Add(BlockerActor, Root, OutpostShapes::EShape::Cube, FVector::ZeroVector, FVector(180.f, 180.f, 260.f), FLinearColor::Gray);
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

	FVector VoidSpot = FVector::ZeroVector;
	bool bVoidFallback = false;
	TestFalse(TEXT("B6: Mid-air void far outside geometry is rejected (never stand up in air)"),
		OutpostRescueRules::ResolveSafeStandUpLocation(World, nullptr, FVector(90000.f, 90000.f, 5000.f), FVector(90000.f, 90000.f, 5000.f), VoidSpot, bVoidFallback));

	// 2. B9 server-clock ally revive (immune to same-tick RPC spam!) + companion NPC auto-revive (A4 safe iteration)!
	APlayerController* PC1 = nullptr;
	ULocalPlayer* LP1 = nullptr;
	APlayerController* PC2 = nullptr;
	ULocalPlayer* LP2 = nullptr;
	AOutpostCharacter* Player1 = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-3600.f, -8200.f, 110.f), PC1, LP1);
	AOutpostCharacter* Player2 = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-2600.f, -8200.f, 110.f), PC2, LP2);
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Runner = World->SpawnActor<AOutpostEnemy>(FVector(-3400.f, -8200.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Player1 spawned"), Player1) && TestNotNull(TEXT("Player2 spawned"), Player2) && TestNotNull(TEXT("Runner spawned"), Runner))
	{
		Runner->Activate(0, FVector(-3400.f, -8200.f, 0.f));
		TestTrue(TEXT("Real Runner attacks downed Player1"),
			OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Runner, Player1, TEXT("bite")));
		Player2->SetActorLocation(Player1->GetActorLocation() + FVector(80.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);

		// B9: Spamming ServerTickAllyRevive 60 times in the SAME server tick must NOT complete revive!
		for (int32 Spam = 0; Spam < 60; ++Spam)
		{
			RescueSub->ServerTickAllyRevive(Player2, TEXT("Teammate"), Player1);
		}
		TestTrue(TEXT("B9: Same-tick RPC spam cannot speed up ally revive"), Player1->IsDowned());

		// Real server ticks over 2.0 s complete ally revive cleanly without serum!
		for (int32 i = 0; i < 45 && Player1->IsDowned(); ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
			RescueSub->ServerTickAllyRevive(Player2, TEXT("Teammate"), Player1);
		}
		TestFalse(TEXT("Teammate revived Player1 without serum using server clock"), Player1->IsDowned());
		TestTrue(TEXT("Player1 alive with half health"), Player1->IsAlive() && FMath::IsNearlyEqual(Player1->GetHealth(), 50.f, 0.5f));

		// A4: Companion NPC auto-revives downed player via real ServerTickRescues without mutating ActiveRescues mid-loop!
		Player1->CompleteReviveAtLocation(FVector(-3600.f, -8200.f, 110.f), 1.f, 0.f, false);
		AOutpostNpc* Companion = World->SpawnActor<AOutpostNpc>(FVector(-3540.f, -8200.f, 110.f), FRotator::ZeroRotator, EnemyParams);
		if (TestNotNull(TEXT("Companion NPC spawned"), Companion))
		{
			TestTrue(TEXT("Real Runner attacks downed Player1 before companion revive"),
				OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Runner, Player1, TEXT("bite")));
			for (int32 i = 0; i < 55 && Player1->IsDowned(); ++i)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			TestFalse(TEXT("Living companion NPC automatically revived Player1 without serum"), Player1->IsDowned());
			Companion->Destroy();
		}
		Runner->Destroy();
	}

	// 3. A1 + A3 + B10: Real lethal boss attack inside UOutpostAttackSubsystem::Tick -> deferred reset, NO crash,
	//    and BOTH players stand back up at the safe boss entrance with full movement control restored!
	AOutpostEnemy* Porter = World->SpawnActor<AOutpostEnemy>(FVector(-4600.f, 0.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Porter boss actor spawned"), Porter))
	{
		Porter->Activate(0, FVector(-4600.f, 0.f, 0.f));
		const int32 PorterBossIndex = UOutpostData::Get(World).FindBossIndexById(TEXT("porter"));
		UOutpostBossComponent* BossComp = Porter->GetBossComponent();
		const bool bConfigured = BossComp && PorterBossIndex != INDEX_NONE && BossComp->ConfigureForBoss(PorterBossIndex);
		if (TestTrue(TEXT("Porter configured as active boss"), bConfigured && BossComp->IsActiveBoss()))
		{
			const FVector ArenaCenter = BossComp->GetBossDef()->GetArenaCenter();
			// B10: Verify 3D arena isolation (Z=-2600 nest point is NOT inside Porter's Z=0 arena!).
			TestFalse(TEXT("B10: Nest point (Z=-2600) is outside Porter 3D arena (Z=0)"),
				UOutpostBossComponent::IsPointInsideBossArena(*BossComp->GetBossDef(), FVector(ArenaCenter.X, ArenaCenter.Y, -2600.f)));

			Player1->CompleteReviveAtLocation(ArenaCenter + FVector(200.f, 0.f, 100.f), 1.f, 0.f, false);
			Player2->CompleteReviveAtLocation(ArenaCenter + FVector(-200.f, 0.f, 100.f), 1.f, 0.f, false);

			// Player1 downed by real Porter slam while Player2 still lives -> waits at entrance, boss does NOT reset yet!
			TestTrue(TEXT("Real Porter slam downed Player1"),
				OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Porter, Player1, TEXT("slam")));
			FOutpostDeathUiState BossUiState;
			Player1->BuildDeathUiState(BossUiState);
			TestTrue(TEXT("Drone waits at boss entrance while teammate still fights"), BossUiState.bWaitingAtBossEntrance);
			TestEqual(TEXT("Boss NOT reset while Player2 still alive"), BossComp->GetEncounterResetCount(), 0);

			// Now Player2 is also downed by a real Porter slam -> A1 deferred boss reset + A3 BOTH players stand up at safe entrance with full control!
			TestTrue(TEXT("Real Porter slam downed Player2 (squad wipe)"),
				OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Porter, Player2, TEXT("slam")));
			WorldWrapper.TickTestWorld(0.05f);
			TestTrue(TEXT("Boss encounter reset after real lethal boss attack wipe"), BossComp->GetEncounterResetCount() >= 1);
			TestFalse(TEXT("A3: Player1 stood back up after boss reset (not permanently downed)"), Player1->IsDowned());
			TestTrue(TEXT("A3: Player1 is Alive at safe boss entrance"), Player1->IsAlive());
			TestFalse(TEXT("A3: Player2 stood back up after boss reset"), Player2->IsDowned());
			TestTrue(TEXT("A3: Player2 is Alive at safe boss entrance"), Player2->IsAlive());

			// Finding 9: Both players (including Player2 who died BEHIND Porter on the -X side) MUST land at the
			// fixed verified courtyard entrance (-2600, 0, 96), strictly outside the boss arena!
			const FVector FixedPorterEntrance = OutpostRescueRules::ResolveFixedBossEntrance(*BossComp->GetBossDef());
			TestFalse(TEXT("Finding 9: Fixed Porter entrance is outside Porter boss arena"),
				UOutpostBossComponent::IsPointInsideBossArena(*BossComp->GetBossDef(), FixedPorterEntrance));
			TestTrue(TEXT("Finding 9: Player1 stood up at fixed Porter entrance"),
				FVector::Dist2D(Player1->GetActorLocation(), FixedPorterEntrance) <= 1050.f);
			TestTrue(TEXT("Finding 9: Player2 (died behind Porter) ALSO stood up at fixed Porter entrance, not wrong side"),
				FVector::Dist2D(Player2->GetActorLocation(), FixedPorterEntrance) <= 1050.f);

			// Verify BroodMother fixed entrance as well (nest5_wandbild anteroom west of cave, outside arena)
			const int32 BroodIdx = UOutpostData::Get(World).FindBossIndexById(TEXT("broodmother"));
			if (TestTrue(TEXT("BroodMother boss def present"), BroodIdx != INDEX_NONE))
			{
				const FOutpostBossDef& BroodDef = UOutpostData::Get(World).Bosses()[BroodIdx];
				const FVector FixedBroodEntrance = OutpostRescueRules::ResolveFixedBossEntrance(BroodDef);
				TestFalse(TEXT("Finding 9: Fixed BroodMother entrance is outside BroodMother arena"),
					UOutpostBossComponent::IsPointInsideBossArena(BroodDef, FixedBroodEntrance));
				TestTrue(TEXT("Finding 9: Fixed BroodMother entrance is on west anteroom side (nest5_wandbild)"),
					FixedBroodEntrance.X < BroodDef.GetArenaCenter().X - BroodDef.ArenaRadiusCm);
				FVector VerifiedBroodSpot = FVector::ZeroVector;
				bool bBroodFallback = false;
				TestTrue(TEXT("Finding 9: Fixed BroodMother entrance resolves walkable floor in graybox"),
					OutpostRescueRules::ResolveSafeStandUpLocation(World, Player1, FixedBroodEntrance, FixedBroodEntrance, VerifiedBroodSpot, bBroodFallback));
			}

			// Verify full player movement control was genuinely regained after boss reset!
			const FVector PosAfterReset = Player1->GetActorLocation();
			Router->ResetAllGameplayInputs();
			Router->GetCore().HandleKeyDown(EKeys::W);
			for (int32 i = 0; i < 10; ++i)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			Router->GetCore().HandleKeyUp(EKeys::W);
			TestTrue(TEXT("A3: Player1 regained real movement control after boss-wipe stand-up"),
				FVector::Dist2D(Player1->GetActorLocation(), PosAfterReset) > 50.f);

			// 3b. Arena isolation: separate groups in Porter arena and BroodMother arena simultaneously!
			//     Group A in Porter arena has Player1 downed while Player2 still fights;
			//     Group B in BroodMother arena wipes -> ONLY BroodMother group stands up at BroodMother entrance;
			//     Porter's downed Player1 MUST stay downed in Porter's arena (never pulled across arenas!).
			const int32 BroodIdxIso = UOutpostData::Get(World).FindBossIndexById(TEXT("broodmother"));
			if (BroodIdxIso != INDEX_NONE)
			{
				const FOutpostBossDef& BroodDefIso = UOutpostData::Get(World).Bosses()[BroodIdxIso];
				const FVector BroodCenter = BroodDefIso.GetArenaCenter();
				AOutpostEnemy* BroodBoss = World->SpawnActor<AOutpostEnemy>(BroodCenter, FRotator::ZeroRotator, EnemyParams);
				APlayerController* BroodPC = nullptr;
				ULocalPlayer* BroodLP = nullptr;
				AOutpostCharacter* BroodPlayer = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, BroodCenter + FVector(150.f, 0.f, 100.f), BroodPC, BroodLP);
				if (TestNotNull(TEXT("BroodMother boss spawned for arena isolation"), BroodBoss)
					&& TestNotNull(TEXT("BroodMother group player spawned"), BroodPlayer))
				{
					BroodBoss->Activate(0, BroodCenter);
					UOutpostBossComponent* BroodComp = BroodBoss->GetBossComponent();
					if (TestTrue(TEXT("BroodMother configured as active boss"), BroodComp && BroodComp->ConfigureForBoss(BroodIdxIso) && BroodComp->IsActiveBoss()))
					{
						const int32 PorterResetsBefore = BossComp->GetEncounterResetCount();
						Player1->CompleteReviveAtLocation(ArenaCenter + FVector(200.f, 0.f, 100.f), 1.f, 0.f, false);
						Player2->CompleteReviveAtLocation(ArenaCenter + FVector(-200.f, 0.f, 100.f), 1.f, 0.f, false);
						const FVector Player1DownSpot = Player1->GetActorLocation();

						// Down Player1 in Porter arena while Player2 stays alive in Porter arena.
						TestTrue(TEXT("Group A: Player1 downed in Porter arena"),
							OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, Porter, Player1, TEXT("slam")));
						TestTrue(TEXT("Group A: Player1 is downed while Player2 fights"), Player1->IsDowned() && Player2->IsAlive());

						// Wipe Group B (BroodPlayer solo) in BroodMother arena!
						TestTrue(TEXT("Group B: BroodPlayer downed (wipe in BroodMother arena)"),
							OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, BroodBoss, BroodPlayer, TEXT("brood_slam")));
						WorldWrapper.TickTestWorld(0.05f);

						TestFalse(TEXT("Arena isolation: Group B BroodPlayer stood up at BroodMother entrance"), BroodPlayer->IsDowned());
						TestTrue(TEXT("Arena isolation: Group A Player1 in Porter arena stayed downed (not pulled to BroodMother!)"),
							Player1->IsDowned());
						TestTrue(TEXT("Arena isolation: Group A Player1 stayed near Porter body position"),
							FVector::Dist2D(Player1->GetActorLocation(), Player1DownSpot) < 250.f);
						TestEqual(TEXT("Arena isolation: Porter boss was NOT reset by BroodMother wipe"),
							BossComp->GetEncounterResetCount(), PorterResetsBefore);

						// Restore Player1 cleanly for step 4.
						Player1->CompleteReviveAtLocation(FixedPorterEntrance, 1.f, 0.f, false);
					}
					BroodBoss->Destroy();
					OutpostRescueTestHelpers::CleanupLocalPlayer(BroodPC, BroodLP);
				}
			}
		}
		Porter->Destroy();
	}

	// 4. B11: Quitting/saving while downed in Nest persists Airlock safe point (per-player server save + reload round-trip)!
	APlayerController* NestPC = nullptr;
	ULocalPlayer* NestLP = nullptr;
	AOutpostCharacter* NestPlayer = OutpostRescueTestHelpers::SpawnPossessedPlayer(World, FVector(-4000.f, 1800.f, -2500.f), NestPC, NestLP);
	AOutpostEnemy* NestRunner = World->SpawnActor<AOutpostEnemy>(FVector(-3900.f, 1800.f, -2500.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Nest player spawned"), NestPlayer) && TestNotNull(TEXT("Nest runner spawned"), NestRunner))
	{
		NestRunner->Activate(0, FVector(-3900.f, 1800.f, -2550.f));
		TestTrue(TEXT("Real Runner attacks downed Nest player"),
			OutpostRescueTestHelpers::DownPlayerViaRealEnemyAttacks(WorldWrapper, World, NestRunner, NestPlayer, TEXT("bite")));
		FOutpostSafePointInfo SavePt;
		TestTrue(TEXT("ResolveSafeSaveLocationForDownedPlayer succeeds"),
			UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(NestPlayer, SavePt));
		TestEqual(TEXT("Downed Nest save points to Airlock (schleuse)"), SavePt.ZoneId, FName(TEXT("schleuse")));
		TestTrue(TEXT("Downed Nest save location is Airlock, not cave body"),
			FVector::Dist(SavePt.Location, FVector(-6000.f, 0.f, -500.f)) < 50.f);

		// B11: Round-trip per-player server world place persistence!
		if (UOutpostSaveSubsystem* SaveSub = UOutpostSaveSubsystem::Find(World))
		{
			const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("OutpostRescueB11SaveTest");
			SaveSub->SetStorageDirectoryOverrideForTests(TempDir);
			TestTrue(TEXT("B11: SaveServerPlayerWorldPlace succeeds"),
				SaveSub->SaveServerPlayerWorldPlace(TEXT("player_alpha_hash"), SavePt.Location, SavePt.Yaw, SavePt.ZoneId));
			FOutpostWorldPlaceSave Reloaded;
			TestTrue(TEXT("B11: LoadServerPlayerWorldPlace reloads exact Airlock safe point for player_alpha_hash"),
				SaveSub->LoadServerPlayerWorldPlace(TEXT("player_alpha_hash"), Reloaded));
			TestEqual(TEXT("B11: Reloaded zone is schleuse"), Reloaded.Zone, FName(TEXT("schleuse")));
			TestTrue(TEXT("B11: Reloaded position matches Airlock"),
				FVector::Dist(Reloaded.PositionCm, SavePt.Location) < 1.f);
			// Different player identity MUST NOT see player_alpha_hash's saved safe point!
			FOutpostWorldPlaceSave OtherReloaded;
			TestFalse(TEXT("B11: Isolated per-player world place (player_beta_hash has none)"),
				SaveSub->LoadServerPlayerWorldPlace(TEXT("player_beta_hash"), OtherReloaded));
		}
		NestRunner->Destroy();
	}

	Router->ResetAllGameplayInputs();
	OutpostRescueTestHelpers::CleanupLocalPlayer(NestPC, NestLP);
	OutpostRescueTestHelpers::CleanupLocalPlayer(PC2, LP2);
	OutpostRescueTestHelpers::CleanupLocalPlayer(PC1, LP1);
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
