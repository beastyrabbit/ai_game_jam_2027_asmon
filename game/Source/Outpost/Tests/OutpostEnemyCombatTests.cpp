#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "OutpostAttack.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostShepherdReviveAndDismemberTest,
	"Outpost.AI.ShepherdCapsuleAndDismember",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostShepherdReviveAndDismemberTest::RunTest(const FString& Parameters)
{
	// 1. Pure rules: Shepherd without capsule cannot revive; dismembered bodies can never be revived.
	TestTrue(TEXT("Shepherd with intact capsule can revive"), OutpostEnemyRules::CanShepherdRevive(true, true));
	TestFalse(TEXT("Shepherd without capsule cannot revive"), OutpostEnemyRules::CanShepherdRevive(true, false));
	TestFalse(TEXT("Non-Shepherd cannot revive"), OutpostEnemyRules::CanShepherdRevive(false, true));

	TestTrue(TEXT("Dead, intact non-Shepherd can be revived"), OutpostEnemyRules::CanCorpseBeRevived(true, false, false, false));
	TestFalse(TEXT("Dismembered corpse can NEVER be revived"), OutpostEnemyRules::CanCorpseBeRevived(true, true, false, false));
	TestFalse(TEXT("Living enemy is not a revive target"), OutpostEnemyRules::CanCorpseBeRevived(false, false, false, false));
	TestFalse(TEXT("Fallen Shepherd cannot be revived by another Shepherd"), OutpostEnemyRules::CanCorpseBeRevived(true, false, true, false));
	TestTrue(TEXT("Heavy overkill immediately dismembers on death"), OutpostEnemyRules::ShouldDismemberOnDeath(60.f, 0, 45.f));
	TestTrue(TEXT("3+ broken limbs immediately dismember on death"), OutpostEnemyRules::ShouldDismemberOnDeath(5.f, 3, 45.f));
	TestFalse(TEXT("Clean kill without overkill leaves intact revivable body"), OutpostEnemyRules::ShouldDismemberOnDeath(5.f, 0, 45.f));

	// 2. Live world test: Shepherd revives intact fallen Runner, fails on dismembered Runner, and stops permanently when capsule is shot off.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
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
	const UOutpostData* Data = UOutpostData::Find(World);
	if (!TestNotNull(TEXT("OutpostData loaded"), Data))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const int32 RunnerIdx = Data->FindEnemyIndex(TEXT("runner"));
	const int32 ShepherdIdx = Data->FindEnemyIndex(TEXT("shepherd"));
	if (!TestTrue(TEXT("runner def found"), RunnerIdx != INDEX_NONE)
		|| !TestTrue(TEXT("shepherd def found"), ShepherdIdx != INDEX_NONE))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* Shepherd = World->SpawnActor<AOutpostEnemy>(FVector(900.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* IntactRunner = World->SpawnActor<AOutpostEnemy>(FVector(650.f, 120.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* DismemberedRunner = World->SpawnActor<AOutpostEnemy>(FVector(650.f, -120.f, 100.f), FRotator::ZeroRotator, Params);

	if (Player && Shepherd && IntactRunner && DismemberedRunner)
	{
		Shepherd->Activate(ShepherdIdx, FVector(900.f, 0.f, 0.f));
		IntactRunner->Activate(RunnerIdx, FVector(650.f, 120.f, 0.f));
		DismemberedRunner->Activate(RunnerIdx, FVector(650.f, -120.f, 0.f));

		TestTrue(TEXT("Shepherd Amber Capsule is intact on spawn"), Shepherd->IsReviveCapsuleIntact());
		TestTrue(TEXT("Shepherd Amber Capsule is a weakspot"), Shepherd->IsWeakspot(AOutpostEnemy::GetAccessoryPartIndex()));
		TestTrue(TEXT("Shepherd can revive initially"), Shepherd->CanReviveNow());

		// Kill DismemberedRunner with heavy overkill -> immediately dismembered -> must NEVER revive.
		DismemberedRunner->ApplyHit(0, 220.f, FVector::ForwardVector, 100.f);
		TestFalse(TEXT("DismemberedRunner is dead"), DismemberedRunner->IsAlive());
		TestTrue(TEXT("DismemberedRunner is dismembered by overkill"), DismemberedRunner->IsDismembered());
		TestFalse(TEXT("DismemberedRunner cannot be revived"), DismemberedRunner->CanBeRevived());
		TestFalse(TEXT("Direct ReviveFromShepherd refuses dismembered body"), DismemberedRunner->ReviveFromShepherd(Shepherd));
		TestFalse(TEXT("DismemberedRunner stays dead"), DismemberedRunner->IsAlive());

		// Kill IntactRunner cleanly (exact lethal damage, zero overkill) -> intact fallen body.
		IntactRunner->ApplyHit(0, 100.f, FVector::ForwardVector, 50.f);
		TestFalse(TEXT("IntactRunner is dead"), IntactRunner->IsAlive());
		TestFalse(TEXT("IntactRunner is NOT dismembered"), IntactRunner->IsDismembered());
		TestTrue(TEXT("IntactRunner can be revived"), IntactRunner->CanBeRevived());

		// Tick world so Shepherd channels its golden beam and completes the revival (~2.8 s).
		bool bObservedChannel = false;
		bool bRevived = false;
		for (int32 Step = 0; Step < 90; ++Step) // up to 4.5 s
		{
			WorldWrapper.TickTestWorld(0.05f);
			if (Shepherd->IsChannelingRevive() && Shepherd->GetReviveTarget() == IntactRunner)
			{
				bObservedChannel = true;
			}
			if (IntactRunner->IsAlive())
			{
				bRevived = true;
				break;
			}
		}
		TestTrue(TEXT("Shepherd channeled revival onto IntactRunner"), bObservedChannel);
		TestTrue(TEXT("Shepherd successfully revived non-dismembered Runner"), bRevived);
		TestEqual(TEXT("IntactRunner revive count incremented"), IntactRunner->GetReviveCount(), 1);
		TestFalse(TEXT("DismemberedRunner NEVER stood back up"), DismemberedRunner->IsAlive());

		// Test post-death corpse dismemberment via 3-arg ApplyCorpseDamage (same signature as ServerShoot): kills IntactRunner cleanly, then dismembers corpse.
		IntactRunner->ApplyHit(0, IntactRunner->GetHealth(), FVector::ForwardVector, 40.f);
		TestFalse(TEXT("IntactRunner killed again cleanly"), IntactRunner->IsDismembered());
		TestTrue(TEXT("CanBeDismembered is true on intact dead corpse"), IntactRunner->CanBeDismembered());
		TestTrue(TEXT("ApplyCorpseDamage(Part, Damage, Dir) dismembers fallen corpse"), IntactRunner->ApplyCorpseDamage(0, 100.f, FVector::ForwardVector));
		TestTrue(TEXT("Corpse is now dismembered"), IntactRunner->IsDismembered());
		TestFalse(TEXT("CanBeDismembered is false once already dismembered"), IntactRunner->CanBeDismembered());
		TestFalse(TEXT("Dismembered corpse cannot be revived"), IntactRunner->ReviveFromShepherd(Shepherd));

		// Spawn a third intact fallen Runner, then destroy Shepherd's Amber Capsule -> Shepherd can NEVER revive again!
		AOutpostEnemy* ThirdRunner = World->SpawnActor<AOutpostEnemy>(FVector(720.f, 220.f, 100.f), FRotator::ZeroRotator, Params);
		if (ThirdRunner)
		{
			ThirdRunner->Activate(RunnerIdx, FVector(720.f, 220.f, 0.f));
			ThirdRunner->ApplyHit(0, 100.f, FVector::ForwardVector, 30.f);
			TestTrue(TEXT("ThirdRunner is intact and revivable"), ThirdRunner->CanBeRevived());

			// Shoot the Shepherd's shoulder Amber Capsule (AccessoryPart) until it breaks (non-lethal to Shepherd).
			Shepherd->ApplyHit(AOutpostEnemy::GetAccessoryPartIndex(), 55.f, FVector::ForwardVector, 40.f);
			TestTrue(TEXT("Shepherd survives capsule destruction"), Shepherd->IsAlive());
			TestFalse(TEXT("Shepherd Amber Capsule is now destroyed"), Shepherd->IsReviveCapsuleIntact());
			TestFalse(TEXT("Shepherd without capsule CANNOT revive"), Shepherd->CanReviveNow());
			TestFalse(TEXT("Shepherd stopped channeling immediately"), Shepherd->IsChannelingRevive());
			TestFalse(TEXT("ReviveFromShepherd rejects Shepherd without capsule"), ThirdRunner->ReviveFromShepherd(Shepherd));

			// Tick for 8 seconds (well past ReviveCooldown + ReviveSeconds): ThirdRunner must NEVER wake up.
			for (int32 Step = 0; Step < 160; ++Step)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			TestFalse(TEXT("Shepherd without capsule revived NOBODY over 8 s"), ThirdRunner->IsAlive());
			ThirdRunner->Destroy();
		}
	}

	if (DismemberedRunner) DismemberedRunner->Destroy();
	if (IntactRunner) IntactRunner->Destroy();
	if (Shepherd) Shepherd->Destroy();
	if (Player) Player->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostShooterCoverAndRepositionTest,
	"Outpost.AI.ShooterCoverAndReposition",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostShooterCoverAndRepositionTest::RunTest(const FString& Parameters)
{
	// 1. Pure cover scoring & reposition rules.
	TestFalse(TEXT("Does not reposition before shot threshold"), OutpostEnemyRules::ShouldShooterReposition(2, 3));
	TestTrue(TEXT("Repositions once shot threshold is reached"), OutpostEnemyRules::ShouldShooterReposition(3, 3));

	const FVector EnemyPos(1500.f, 0.f, 0.f);
	const FVector TargetPos(0.f, 0.f, 0.f);
	const FVector OldCover(1500.f, 0.f, 0.f);
	const FVector NearOld(1600.f, 100.f, 0.f);
	const FVector FarCover(1400.f, 800.f, 0.f);

	const float ScoreNearRelocate = OutpostEnemyRules::ScoreCoverSpot(NearOld, EnemyPos, TargetPos, OldCover, 1100.f, 2300.f, true, true, true);
	const float ScoreFarRelocate = OutpostEnemyRules::ScoreCoverSpot(FarCover, EnemyPos, TargetPos, OldCover, 1100.f, 2300.f, true, true, true);
	const float ScoreBlocked = OutpostEnemyRules::ScoreCoverSpot(FarCover, EnemyPos, TargetPos, OldCover, 1100.f, 2300.f, true, true, false);
	const float ScoreExposed = OutpostEnemyRules::ScoreCoverSpot(FarCover, EnemyPos, TargetPos, OldCover, 1100.f, 2300.f, false, true, false);

	TestTrue(TEXT("Relocating rejects cover too close to previous spot"), ScoreNearRelocate < 0.f);
	TestTrue(TEXT("Relocating accepts cover >= 450 cm away"), ScoreFarRelocate > 0.f);
	TestTrue(TEXT("Real blocking cover scores higher than exposed ground"), ScoreBlocked > ScoreExposed);

	// 2. Live world test: Shooter takes cover, fires telegraphed Line shots, and repositions after ShotsBeforeReposition shots.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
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
	const UOutpostData* Data = UOutpostData::Find(World);
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(World);
	const int32 ShooterIdx = Data ? Data->FindEnemyIndex(TEXT("shooter")) : INDEX_NONE;
	if (!TestNotNull(TEXT("AttackSubsystem loaded"), AttackSys) || !TestTrue(TEXT("shooter def found"), ShooterIdx != INDEX_NONE))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* Shooter = World->SpawnActor<AOutpostEnemy>(FVector(1500.f, 200.f, 100.f), FRotator::ZeroRotator, Params);

	if (Player && Shooter)
	{
		Shooter->Activate(ShooterIdx, FVector(1500.f, 200.f, 0.f));
		TestTrue(TEXT("Shooter uses cover from data"), Shooter->Def().UsesCover);
		TestTrue(TEXT("Shooter repositions after configured shots"), Shooter->Def().ShotsBeforeReposition >= 2);

		bool bSawLineTelegraph = false;
		const int32 InitialAttacks = AttackSys->GetTotalAnnouncedCount();
		for (int32 Step = 0; Step < 280; ++Step) // up to 14 s (enough for 3 shots + reposition)
		{
			WorldWrapper.TickTestWorld(0.05f);
			for (const UOutpostAttackSubsystem::FActiveAttack& A : AttackSys->GetActiveAttacks())
			{
				if (A.Data.SourceEnemy.Get() == Shooter && A.Data.Shape == EOutpostAttackShape::Line)
				{
					bSawLineTelegraph = true;
					TestTrue(TEXT("Shooter telegraphs shot >= 1.0 s before impact"),
						(A.Data.ImpactServerTime - A.Data.StartServerTime) >= 1.0 - 0.001);
				}
			}
			if (bSawLineTelegraph && Shooter->GetRepositionCount() > 0)
			{
				break;
			}
		}

		TestTrue(TEXT("Shooter fired at least one telegraphed Line attack"),
			bSawLineTelegraph && AttackSys->GetTotalAnnouncedCount() > InitialAttacks);
		TestTrue(TEXT("Shooter repositioned after firing its burst"), Shooter->GetRepositionCount() >= 1);

		Shooter->Destroy();
		Player->Destroy();
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostGroupAttackerCapFlankStealthTest,
	"Outpost.AI.GroupCapFlankingAndStealth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostGroupAttackerCapFlankStealthTest::RunTest(const FString& Parameters)
{
	// 1. Flanking & anti-conga-line pure rules: multiple pursuing enemies fan out across BOTH sides instead of collinearly.
	const FVector TargetPos(0.f, 0.f, 0.f);
	const FVector StartCluster(1800.f, 0.f, 0.f);
	float MinY = TNumericLimits<float>::Max();
	float MaxY = -TNumericLimits<float>::Max();
	for (uint32 Seed = 0; Seed < 6; ++Seed)
	{
		const FVector Waypoint = OutpostEnemyRules::ComputeFlankApproachPoint(StartCluster, TargetPos, Seed, 0.75f, 190.f);
		MinY = FMath::Min(MinY, Waypoint.Y);
		MaxY = FMath::Max(MaxY, Waypoint.Y);
	}
	TestTrue(FString::Printf(TEXT("Group flank goals fan out across both sides (span=%.0f cm)"), MaxY - MinY),
		MinY < -180.f && MaxY > 180.f && (MaxY - MinY) > 500.f);

	const FVector CongaSteer = OutpostEnemyRules::ComputeCongaAvoidanceVector(
		FVector(1000.f, 0.f, 0.f), FVector(850.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), 1);
	TestTrue(TEXT("Conga-line avoidance steers laterally around ally ahead"),
		FMath::Abs(CongaSteer.Y) > 0.3f && FMath::Abs(CongaSteer.X) < 0.05f);

	// 2. Stealth & shot reveal rules via NoticeRadius().
	TestFalse(TEXT("Unalerted enemy ignores crouched player at 20 m (NoticeRadius=11 m)"),
		OutpostEnemyRules::CanNoticePlayer(2000.f, 1100.f, false));
	TestFalse(TEXT("Unalerted enemy ignores prone player at 8 m (NoticeRadius=5 m)"),
		OutpostEnemyRules::CanNoticePlayer(800.f, 500.f, false));
	TestTrue(TEXT("Shooting expands NoticeRadius to 70 m and immediately reveals player at 20 m"),
		OutpostEnemyRules::CanNoticePlayer(2000.f, 7000.f, false));

	// 3. Live world test: 10 mixed enemies (Runners, Spitters, Shooters) attacking 1 player NEVER exceed MaxAttackersPerPlayer.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable CapCVar(TEXT("outpost.MaxAttackersPerPlayer"));
	const int32 Cap = 4;
	CapCVar.Set(FString::FromInt(Cap));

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
	const UOutpostData* Data = UOutpostData::Find(World);
	const int32 RunnerIdx = Data ? Data->FindEnemyIndex(TEXT("runner")) : INDEX_NONE;
	const int32 SpitterIdx = Data ? Data->FindEnemyIndex(TEXT("spitter")) : INDEX_NONE;
	const int32 ShooterIdx = Data ? Data->FindEnemyIndex(TEXT("shooter")) : INDEX_NONE;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);

	TArray<AOutpostEnemy*> Group;
	if (Player && RunnerIdx != INDEX_NONE && SpitterIdx != INDEX_NONE && ShooterIdx != INDEX_NONE)
	{
		for (int32 i = 0; i < 10; ++i)
		{
			const float Angle = static_cast<float>(i) * 36.f;
			const int32 DefIdx = (i < 6) ? RunnerIdx : (i < 8 ? SpitterIdx : ShooterIdx);
			const float Dist = (i < 6) ? 260.f : 1150.f;
			const FVector Pos = FRotator(0.f, Angle, 0.f).Vector() * Dist;
			if (AOutpostEnemy* E = World->SpawnActor<AOutpostEnemy>(Pos + FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator, Params))
			{
				E->Activate(DefIdx, Pos);
				Group.Add(E);
			}
		}

		int32 PeakAttackers = 0;
		bool bExceededCap = false;
		for (int32 Step = 0; Step < 40; ++Step) // 2.0 s of active mixed combat
		{
			WorldWrapper.TickTestWorld(0.05f);
			const int32 Current = Player->GetAttackerCount();
			PeakAttackers = FMath::Max(PeakAttackers, Current);
			if (Current > Cap)
			{
				bExceededCap = true;
			}
		}

		TestFalse(FString::Printf(TEXT("Active attackers NEVER exceeded cap %d (peak=%d)"), Cap, PeakAttackers), bExceededCap);
		TestTrue(FString::Printf(TEXT("Enemies actively claimed attack slots up to cap (peak=%d)"), PeakAttackers),
			PeakAttackers >= 1 && PeakAttackers <= Cap);
	}

	for (AOutpostEnemy* E : Group)
	{
		if (E) E->Destroy();
	}
	if (Player) Player->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
