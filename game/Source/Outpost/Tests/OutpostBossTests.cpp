#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
#include "OutpostBoss.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FBossTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		FWorldContext* WorldContext = nullptr;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			GameInstance->AddToRoot();
			World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("OutpostBossTestWorld")));
			if (!World)
			{
				Destroy();
				return false;
			}
			World->AddToRoot();
			WorldContext = &GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext->SetCurrentWorld(World);
			WorldContext->OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			GameInstance->Init();
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			return true;
		}

		void Destroy()
		{
			if (World)
			{
				World->DestroyWorld(false);
				World->RemoveFromRoot();
				if (GEngine && WorldContext)
				{
					GEngine->DestroyWorldContext(World);
				}
				World = nullptr;
				WorldContext = nullptr;
			}
			if (GameInstance)
			{
				GameInstance->Shutdown();
				GameInstance->RemoveFromRoot();
				GameInstance = nullptr;
			}
		}

		~FBossTestWorld() { Destroy(); }
	};

	bool FindNullBossJsonValue(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutNullPath)
	{
		if (!Value.IsValid() || Value->IsNull())
		{
			OutNullPath = Path;
			return true;
		}
		if (Value->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> Obj = Value->AsObject();
			if (Obj.IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
				{
					const FString ChildPath = Path.IsEmpty() ? Pair.Key : (Path + TEXT(".") + Pair.Key);
					if (FindNullBossJsonValue(Pair.Value, ChildPath, OutNullPath))
					{
						return true;
					}
				}
			}
		}
		else if (Value->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
			for (int32 i = 0; i < Arr.Num(); ++i)
			{
				const FString ChildPath = FString::Printf(TEXT("%s[%d]"), *Path, i);
				if (FindNullBossJsonValue(Arr[i], ChildPath, OutNullPath))
				{
					return true;
				}
			}
		}
		return false;
	}

	bool StrictParseBossJson(const FString& JsonText, FOutpostBossFile& OutFile, FString& OutError)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			OutError = TEXT("invalid JSON syntax");
			return false;
		}
		FString NullPath;
		if (FindNullBossJsonValue(MakeShared<FJsonValueObject>(Root), FString(), NullPath))
		{
			OutError = FString::Printf(TEXT("null value at '%s'"), *NullPath);
			return false;
		}
		FText FailReason;
		TArray<FJsonImportDiagnostic> Diagnostics;
		const bool bOk = FJsonObjectConverter::JsonObjectToUStruct(
			Root.ToSharedRef(),
			&OutFile,
			0,
			0,
			true,
			&FailReason,
			nullptr,
			&Diagnostics,
			EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
		if (!bOk)
		{
			OutError = FailReason.ToString();
			return false;
		}
		if (!Diagnostics.IsEmpty())
		{
			OutError = FString::Printf(TEXT("diagnostic path='%s' key='%s'"), *Diagnostics[0].Path, *Diagnostics[0].JsonKey);
			return false;
		}
		return true;
	}

	AOutpostEnemy* SpawnQuestPorter(UWorld* World, const FVector& SpawnLoc)
	{
		const UOutpostData* Data = UOutpostData::Find(World);
		if (!World || !Data)
		{
			return nullptr;
		}
		// Match OutpostQuest.cpp exact spawn path: runner_old -> ApplyStatOverrides -> SetQuestEnemyTag.
		const int32 RunnerOldIdx = Data->FindEnemyIndex(TEXT("runner_old"));
		if (RunnerOldIdx == INDEX_NONE)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* Porter = World->SpawnActor<AOutpostEnemy>(SpawnLoc, FRotator::ZeroRotator, Params);
		if (!Porter)
		{
			return nullptr;
		}
		Porter->Activate(RunnerOldIdx, SpawnLoc);
		Porter->ApplyStatOverrides(1200.f, 1.9f, 360.f, 28.f, 280.f);
		Porter->SetQuestEnemyTag(FName(TEXT("Enemy.Miniboss.Porter")));
		Porter->SetSoulValue(25);
		return Porter;
	}

	AOutpostEnemy* SpawnQuestBroodMother(UWorld* World)
	{
		const UOutpostData* Data = UOutpostData::Find(World);
		if (!World || !Data)
		{
			return nullptr;
		}
		// Match OutpostQuest.cpp H8 exact spawn path: runner_old -> ApplyStatOverrides -> SetQuestEnemyTag.
		const int32 RunnerOldIdx = Data->FindEnemyIndex(TEXT("runner_old"));
		if (RunnerOldIdx == INDEX_NONE)
		{
			return nullptr;
		}
		const FVector SpawnLoc(-2200.f, 1800.f, -2600.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* Brood = World->SpawnActor<AOutpostEnemy>(SpawnLoc, FRotator::ZeroRotator, Params);
		if (!Brood)
		{
			return nullptr;
		}
		Brood->Activate(RunnerOldIdx, SpawnLoc);
		Brood->ApplyStatOverrides(2400.f, 2.6f, 320.f, 32.f, 340.f);
		Brood->SetQuestEnemyTag(FName(TEXT("Enemy.Boss.BroodMother")));
		Brood->SetSoulValue(100);
		return Brood;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossDataJsonTest,
	"Outpost.Boss.DataJsonStrict",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossDataJsonTest::RunTest(const FString& Parameters)
{
	const FString BossPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("bosses.json");
	const FString AttackPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("attacks.json");
	FString BossText, AttackText;
	if (!TestTrue(TEXT("bosses.json can be read"), FFileHelper::LoadFileToString(BossText, *BossPath))
		|| !TestTrue(TEXT("attacks.json can be read"), FFileHelper::LoadFileToString(AttackText, *AttackPath)))
	{
		return false;
	}

	FOutpostBossFile BossFile;
	FString ParseErr;
	if (!TestTrue(FString::Printf(TEXT("bosses.json strictly parses (%s)"), *ParseErr), StrictParseBossJson(BossText, BossFile, ParseErr)))
	{
		return false;
	}

	FOutpostAttackFile AttackFile;
	if (!TestTrue(TEXT("attacks.json parses"), FJsonObjectConverter::JsonObjectStringToUStruct(AttackText, &AttackFile)))
	{
		return false;
	}

	const FOutpostBossDef* Porter = BossFile.Bosses.FindByPredicate([](const FOutpostBossDef& B) { return B.Id == TEXT("porter"); });
	const FOutpostBossDef* Brood = BossFile.Bosses.FindByPredicate([](const FOutpostBossDef& B) { return B.Id == TEXT("broodmother"); });
	if (!TestNotNull(TEXT("bosses.json defines porter"), Porter)
		|| !TestNotNull(TEXT("bosses.json defines broodmother"), Brood))
	{
		return false;
	}

	TestEqual(TEXT("Porter defines 4 pillars matching raum5_porter"), Porter->Pillars.Num(), 4);
	TestEqual(TEXT("Porter defines 2 runner add waves"), Porter->AddWaves.Num(), 2);
	int32 TotalPorterRunners = 0;
	for (const FOutpostBossAddWaveDef& W : Porter->AddWaves)
	{
		TotalPorterRunners += W.Count;
	}
	TestEqual(TEXT("Porter spawns 6 runners across 2 waves"), TotalPorterRunners, 6);

	TestEqual(TEXT("Brood Mother defines 3 cover rocks matching nest6_hoehle"), Brood->CoverRocks.Num(), 3);
	TestEqual(TEXT("Brood Mother defines 4 egg cluster spots"), Brood->EggSpots.Num(), 4);
	TestEqual(TEXT("Brood Mother defines 3 phase entries (Phase 1 active, Phase 2 & 3 data-ready)"), Brood->Phases.Num(), 3);
	TestTrue(TEXT("Brood Mother Phase 1 is active"), Brood->Phases[0].Active);
	TestFalse(TEXT("Brood Mother Phase 2 is prepared in data (inactive in core)"), Brood->Phases[1].Active);
	TestFalse(TEXT("Brood Mother Phase 3 is prepared in data (inactive in core)"), Brood->Phases[2].Active);

	// Every hit zone has a named socket for future 3D model replacement, and every boss attack has >= 1.0 s warning.
	for (const FOutpostBossDef& Boss : BossFile.Bosses)
	{
		TestTrue(FString::Printf(TEXT("%s has named hit zones"), *Boss.Id), Boss.HitZones.Num() >= AOutpostEnemy::NumParts());
		for (const FOutpostBossHitZoneDef& Zone : Boss.HitZones)
		{
			TestFalse(FString::Printf(TEXT("%s part %d has BoneSocket"), *Boss.Id, Zone.PartIndex), Zone.BoneSocket.IsEmpty());
			TestFalse(FString::Printf(TEXT("%s part %d has ZoneId"), *Boss.Id, Zone.PartIndex), Zone.ZoneId.IsEmpty());
		}
		for (const FOutpostBossPhaseDef& Phase : Boss.Phases)
		{
			for (const FString& AttackId : Phase.AttackIds)
			{
				const FOutpostAttackDef* Atk = AttackFile.Attacks.FindByPredicate([&AttackId](const FOutpostAttackDef& A)
				{
					return A.Id == AttackId;
				});
				if (TestNotNull(FString::Printf(TEXT("Boss %s attack '%s' exists in attacks.json"), *Boss.Id, *AttackId), Atk))
				{
					TestTrue(
						FString::Printf(TEXT("Boss attack '%s' enforces full >= 1.0 s warning time"), *AttackId),
						OutpostAttackRules::ComputeEffectiveWarningSeconds(*Atk) >= OutpostAttackRules::MinGroundWarningSeconds);
				}
			}
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossPorterPillarStunOnlyOnChargeTest,
	"Outpost.Boss.PorterPillarStunOnlyOnCharge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossPorterPillarStunOnlyOnChargeTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}

	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const FOutpostBossDef* PorterDef = Data ? Data->FindBossById(TEXT("porter")) : nullptr;
	if (!TestNotNull(TEXT("Porter boss def loaded"), PorterDef))
	{
		return false;
	}

	const FVector Pillar0 = PorterDef->Pillars[0].ToVector();
	const FVector ApproachFrom(Pillar0.X - 350.f, Pillar0.Y, 120.f);
	const FVector IntoPillar(Pillar0.X, Pillar0.Y, 120.f);

	// 1. Non-charge actions NEVER trigger pillar stun, even when moving straight through a pillar position.
	int32 HitPillar = INDEX_NONE;
	TestFalse(TEXT("Idle never gets stuck in pillar"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Idle, ApproachFrom, IntoPillar, 90.f, HitPillar));
	TestFalse(TEXT("Stalking never gets stuck in pillar"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Stalking, ApproachFrom, IntoPillar, 90.f, HitPillar));
	TestFalse(TEXT("ChargeWindup never gets stuck in pillar"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::ChargeWindup, ApproachFrom, IntoPillar, 90.f, HitPillar));
	TestFalse(TEXT("ChargeRecover never gets stuck in pillar"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::ChargeRecover, ApproachFrom, IntoPillar, 90.f, HitPillar));

	// 2. Active Charging straight into a pillar DOES trigger pillar impact.
	TestTrue(TEXT("Charging into Pillar 0 triggers pillar impact"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Charging, ApproachFrom, IntoPillar, 90.f, HitPillar));
	TestEqual(TEXT("Struck pillar index is 0"), HitPillar, 0);

	// 3. Charging cleanly along open hall centerline (no pillar) does NOT trigger pillar stun.
	const FVector OpenStart(-5400.f, 0.f, 120.f);
	const FVector OpenEnd(-3200.f, 0.f, 120.f);
	TestFalse(TEXT("Charging through open corridor misses all 4 pillars"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Charging, OpenStart, OpenEnd, 90.f, HitPillar));

	// 4. Live actor test: Porter charges toward open wall -> ChargeRecover (NOT stuck); then charges into Pillar 0 -> StuckInPillar + pillar damage stage rises while standing.
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 0.f));
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Quest Porter spawned with BossComponent"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("Porter activated as active boss via QuestTag"), Boss->IsActiveBoss());
	TestEqual(TEXT("BossKind is Porter"), static_cast<int32>(Boss->GetBossKind()), static_cast<int32>(EOutpostBossKind::Porter));

	// Charge along clear Y=0 corridor toward east wall: must reach ChargeRecover, NEVER StuckInPillar.
	TestTrue(TEXT("Force charge along open centerline"), Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f)));
	for (int32 Step = 0; Step < 40 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestFalse(TEXT("Wall/max-distance charge does not trap Porter in a pillar"), Boss->IsStuckInPillar());
	TestEqual(TEXT("Pillar 0 undamaged after open charge"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 0);

	// Position Porter aligned directly with Pillar 0 and charge straight into it.
	Porter->SetActorLocation(FVector(Pillar0.X - 420.f, Pillar0.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Force charge directly toward Pillar 0"), Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f)));
	for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestTrue(TEXT("Charging into Pillar 0 puts Porter into StuckInPillar"), Boss->IsStuckInPillar());
	TestEqual(TEXT("StuckPillarIndex is 0"), Boss->GetStuckPillarIndex(), 0);
	TestEqual(TEXT("Pillar 0 shows damage stage 1 after impact"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 1);
	TestTrue(TEXT("Damaged pillar stays standing"), OutpostBossRules::IsPillarStanding(Boss->GetPillarDamageStage(0)));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossPorterFrontVsRearDamageTest,
	"Outpost.Boss.PorterFrontVsRearDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossPorterFrontVsRearDamageTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}

	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 0.f));
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Porter spawned"), Boss))
	{
		return false;
	}
	Porter->SetActorRotation(FRotator::ZeroRotator); // Facing +X.

	// Verify named model attachment sockets and weakspot flags.
	TestEqual(TEXT("Front gate part 10 has Socket_Porter_GateShield"),
		Boss->GetHitZoneSocketName(10), FName(TEXT("Socket_Porter_GateShield")));
	TestEqual(TEXT("Back weakspot part 9 has Socket_Porter_BackCore"),
		Boss->GetHitZoneSocketName(9), FName(TEXT("Socket_Porter_BackCore")));
	TestFalse(TEXT("Front gate shield is NOT a weakspot"), Porter->IsWeakspot(10));
	TestTrue(TEXT("Exposed back core IS a weakspot"), Porter->IsWeakspot(9));

	// 1. Shot from the front (traveling -X into Porter's +X facing gate shield).
	const float HpBeforeFront = Porter->GetHealth();
	const FVector FrontShotDir(-1.f, 0.f, 0.f);
	TestTrue(TEXT("Front gate hit recognized as front armor"), Boss->IsFrontArmorHit(10, FrontShotDir));
	Porter->ApplyHit(10, 100.f, FrontShotDir, 100.f);
	const float FrontDamageTaken = HpBeforeFront - Porter->GetHealth();
	TestTrue(FString::Printf(TEXT("Front gate reduces 100 raw dmg to tiny chip (got %.1f)"), FrontDamageTaken),
		FrontDamageTaken > 0.f && FrontDamageTaken <= 12.f);

	// 2. Shot from behind (traveling +X into Porter's back weakspot, unstuck).
	const float HpBeforeBack = Porter->GetHealth();
	const FVector RearShotDir(1.f, 0.f, 0.f);
	TestFalse(TEXT("Rear weakspot hit is NOT front armor"), Boss->IsFrontArmorHit(9, RearShotDir));
	Porter->ApplyHit(9, 100.f, RearShotDir, 100.f);
	const float RearDamageTaken = HpBeforeBack - Porter->GetHealth();
	TestTrue(FString::Printf(TEXT("Rear weakspot hit deals >= 150 dmg (got %.1f)"), RearDamageTaken),
		RearDamageTaken >= 150.f);

	// 3. Ram Pillar 0 so Porter is StuckInPillar -> rear weakspot hit deals even higher stuck bonus damage.
	const FOutpostBossDef* PorterDef = Boss->GetBossDef();
	const FVector Pillar0 = PorterDef->Pillars[0].ToVector();
	Porter->SetActorLocation(FVector(Pillar0.X - 380.f, Pillar0.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f));
	for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestTrue(TEXT("Porter is stuck in pillar"), Boss->IsStuckInPillar());

	const float HpBeforeStuckBack = Porter->GetHealth();
	const FVector StuckRearShotDir = Porter->GetActorForwardVector().GetSafeNormal2D(); // Shot traveling along Porter's facing = from behind!
	Porter->ApplyHit(9, 100.f, StuckRearShotDir, 100.f);
	const float StuckRearDamageTaken = HpBeforeStuckBack - Porter->GetHealth();
	TestTrue(FString::Printf(TEXT("Stuck rear weakspot hit deals >= 220 dmg (got %.1f)"), StuckRearDamageTaken),
		StuckRearDamageTaken >= 220.f);
	TestTrue(TEXT("Stuck rear damage exceeds unstuck rear damage and is >15x front damage"),
		StuckRearDamageTaken > RearDamageTaken && StuckRearDamageTaken > FrontDamageTaken * 15.f);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossAttacksFullWarningTimeTest,
	"Outpost.Boss.AttacksFullWarningTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossAttacksFullWarningTimeTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Harness.World);
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	if (!TestNotNull(TEXT("AttackSubsystem available"), AttackSys) || !TestNotNull(TEXT("OutpostData available"), Data))
	{
		return false;
	}

	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 0.f));
	if (!TestNotNull(TEXT("Porter spawned"), Porter))
	{
		return false;
	}

	const TArray<FString> BossAttacks = {
		TEXT("porter_charge_line"),
		TEXT("porter_slam_cone"),
		TEXT("brood_claw_swipe"),
		TEXT("brood_acid_arc"),
		TEXT("brood_roots_inner"),
		TEXT("brood_roots_outer"),
		TEXT("brood_scream")
	};

	for (const FString& AttackId : BossAttacks)
	{
		const uint32 Id = AttackSys->StartAttack(Porter, AttackId, FVector(-4600.f, 0.f, 0.f), FVector::ForwardVector);
		if (TestTrue(FString::Printf(TEXT("Boss attack '%s' starts cleanly"), *AttackId), Id != 0))
		{
			const UOutpostAttackSubsystem::FActiveAttack* Active = AttackSys->GetActiveAttacks().FindByPredicate(
				[Id](const UOutpostAttackSubsystem::FActiveAttack& Entry) { return Entry.Data.AttackId == Id; });
			if (TestNotNull(FString::Printf(TEXT("Boss attack '%s' tracked as active"), *AttackId), Active))
			{
				const double WarningDur = Active->Data.ImpactServerTime - Active->Data.StartServerTime;
				TestTrue(
					FString::Printf(TEXT("Boss attack '%s' keeps full >= 1.0 s warning time (got %.2f s)"), *AttackId, WarningDur),
					WarningDur >= OutpostAttackRules::MinGroundWarningSeconds - 0.001);
			}
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossTerminationAndAntiPinTest,
	"Outpost.Boss.PorterAlwaysTerminatesAndAntiPin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossTerminationAndAntiPinTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}

	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const FOutpostBossDef* PorterDef = Data ? Data->FindBossById(TEXT("porter")) : nullptr;
	if (!TestNotNull(TEXT("Porter def loaded"), PorterDef))
	{
		return false;
	}

	// 1. Self-unstick rule fires after SelfUnstickSeconds and finds a clear spot far from all 4 pillars.
	TestFalse(TEXT("No self-unstick before timeout"), OutpostBossRules::ShouldSelfUnstick(2.0, 0.0, 2.8));
	TestTrue(TEXT("Self-unstick triggers at timeout"), OutpostBossRules::ShouldSelfUnstick(2.9, 0.0, 2.8));

	const FVector WedgedPos(-5250.f, 500.f, 0.f);
	const FVector ClearSpot = OutpostBossRules::FindClearUnstickSpot(*PorterDef, WedgedPos, 90.f);
	for (int32 i = 0; i < PorterDef->Pillars.Num(); ++i)
	{
		const float DistToPillar = FVector::Dist2D(ClearSpot, PorterDef->Pillars[i].ToVector());
		TestTrue(FString::Printf(TEXT("Unstick spot clears pillar %d (dist=%.1f)"), i, DistToPillar),
			DistToPillar >= PorterDef->Pillars[i].RadiusCm + 90.f);
	}

	// 2. Anti-wall-pin guard stops Porter and nudges a player caught between Porter and the east hall wall.
	const FVector BossNearWall(-3280.f, 0.f, 0.f);
	const FVector PlayerAgainstWall(-3020.f, 15.f, 0.f); // Distance to arena center (-4600,0) = 1580 cm -> only 70 cm from wall!
	FVector EscapeOffset = FVector::ZeroVector;
	TestTrue(TEXT("Anti-wall-pin triggers when player is trapped between Porter and wall"),
		OutpostBossRules::ComputeAntiWallPinAdjustment(*PorterDef, BossNearWall, FVector(1.f, 0.f, 0.f), PlayerAgainstWall, 90.f, EscapeOffset));
	TestTrue(TEXT("Anti-wall-pin produces non-zero lateral escape offset"), EscapeOffset.Size2D() >= 100.f);

	// 3. Two runner add waves trigger cleanly (3 + 3 = 6 total, never repeating).
	uint32 SpawnedMask = 0;
	TArray<int32> Due;
	OutpostBossRules::CollectDueAddWaveIndices(*PorterDef, 0.90f, 0, SpawnedMask, Due);
	TestEqual(TEXT("No add wave at 90% HP and 0 stuns"), Due.Num(), 0);

	OutpostBossRules::CollectDueAddWaveIndices(*PorterDef, 0.74f, 0, SpawnedMask, Due);
	TestEqual(TEXT("Wave 1 due at 74% HP"), Due.Num(), 1);
	SpawnedMask |= (1u << Due[0]);

	OutpostBossRules::CollectDueAddWaveIndices(*PorterDef, 0.39f, 1, SpawnedMask, Due);
	TestEqual(TEXT("Wave 2 due at 39% HP"), Due.Num(), 1);
	SpawnedMask |= (1u << Due[0]);

	OutpostBossRules::CollectDueAddWaveIndices(*PorterDef, 0.05f, 5, SpawnedMask, Due);
	TestEqual(TEXT("No extra add waves beyond the 2 waves (6 runners)"), Due.Num(), 0);

	// 4. Even in a bad fight where the player never uses a pillar and only shoots front armor, fight still terminates cleanly.
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 0.f));
	if (!TestNotNull(TEXT("Porter spawned for termination test"), Porter))
	{
		return false;
	}
	Porter->SetActorRotation(FRotator::ZeroRotator);
	bool bKilled = false;
	for (int32 Shot = 0; Shot < 300 && !bKilled; ++Shot)
	{
		bKilled = Porter->ApplyHit(10, 60.f, FVector(-1.f, 0.f, 0.f), 50.f);
	}
	TestTrue(TEXT("Fight always terminates even without using pillars"), bKilled && !Porter->IsAlive());

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossResetOnPlayerDeathTest,
	"Outpost.Boss.PorterResetOnPlayerDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossResetOnPlayerDeathTest::RunTest(const FString& Parameters)
{
	// 1. Pure encounter reset triggers on player wipe / player death.
	TestFalse(TEXT("Unengaged boss does not reset"),
		OutpostBossRules::ShouldResetEncounter(false, 0, 0, true, 10.0));
	TestFalse(TEXT("Engaged boss with living player in arena stays active"),
		OutpostBossRules::ShouldResetEncounter(true, 1, 1, false, 0.0));
	TestTrue(TEXT("Engaged boss resets immediately when all players in world die"),
		OutpostBossRules::ShouldResetEncounter(true, 0, 0, true, 0.0));
	TestTrue(TEXT("Engaged boss resets when player dies and respawns outside arena"),
		OutpostBossRules::ShouldResetEncounter(true, 0, 1, true, 0.0));

	// 2. Live world reset restores HP, clears pillar damage & stuck state, despawns adds and returns home.
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	const FVector HomePos(-5400.f, 0.f, 0.f);
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, HomePos);
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Porter spawned"), Boss))
	{
		return false;
	}
	const float InitialMaxHp = Porter->GetMaxHealth();
	const FVector Pillar0 = Boss->GetBossDef()->Pillars[0].ToVector();

	// Simulate mid-fight state: damaged HP, stuck in pillar 0, pillar damage stage 1.
	Porter->SetActorLocation(FVector(Pillar0.X - 380.f, Pillar0.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f));
	for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	Porter->ApplyHit(9, 250.f, Porter->GetActorForwardVector(), 0.f);
	TestTrue(TEXT("Porter took mid-fight damage"), Porter->GetHealth() < InitialMaxHp);
	TestTrue(TEXT("Porter is stuck in pillar before reset"), Boss->IsStuckInPillar());
	TestEqual(TEXT("Pillar 0 has damage stage 1 before reset"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 1);

	// Trigger clean encounter reset (as happens automatically on player death).
	Boss->ResetBossEncounter();

	TestTrue(TEXT("Porter HP fully restored after encounter reset"), FMath::IsNearlyEqual(Porter->GetHealth(), InitialMaxHp, 0.5f));
	TestEqual(TEXT("Porter action reset to Idle"), static_cast<int32>(Boss->GetBossAction()), static_cast<int32>(EOutpostBossAction::Idle));
	TestFalse(TEXT("Porter no longer stuck in pillar"), Boss->IsStuckInPillar());
	TestEqual(TEXT("Pillar 0 damage stage cleared on reset"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 0);
	TestEqual(TEXT("Spawned adds cleared on reset"), Boss->GetTotalSpawnedAdds(), 0);
	TestEqual(TEXT("EncounterResetCount incremented"), Boss->GetEncounterResetCount(), 1);
	TestTrue(TEXT("Porter returned to encounter home position"),
		FVector::Dist2D(Porter->GetActorLocation(), HomePos) <= 50.f);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossBroodPhase1AttacksAndCoverTest,
	"Outpost.Boss.BroodMotherPhase1AttacksAndScreamCover",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossBroodPhase1AttacksAndCoverTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Harness.World);
	AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
	UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("AttackSubsystem available"), AttackSys)
		|| !TestNotNull(TEXT("Quest BroodMother spawned with BossComponent"), Boss))
	{
		return false;
	}

	const FOutpostBossDef* Def = Boss->GetBossDef();
	if (!TestNotNull(TEXT("BroodMother boss def loaded"), Def))
	{
		return false;
	}

	// 1. Scale, ceiling anchor & camera safety: hangs high above cave floor and ignores ECC_Camera everywhere.
	TestTrue(TEXT("BroodMother activated via QuestTag"), Boss->IsActiveBoss());
	TestEqual(TEXT("BossKind is BroodMother"), static_cast<int32>(Boss->GetBossKind()), static_cast<int32>(EOutpostBossKind::BroodMother));
	TestTrue(TEXT("BroodMother hangs high above cave floor (danger from above)"),
		Brood->GetActorLocation().Z >= Def->FloorZ + 900.f);
	TestEqual(TEXT("Boss capsule ignores camera channel"),
		static_cast<int32>(Brood->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera)),
		static_cast<int32>(ECR_Ignore));
	for (const TObjectPtr<UStaticMeshComponent>& Mesh : Brood->GetBossPartMeshes())
	{
		if (Mesh)
		{
			TestEqual(TEXT("Boss part mesh ignores camera channel"),
				static_cast<int32>(Mesh->GetCollisionResponseToChannel(ECC_Camera)),
				static_cast<int32>(ECR_Ignore));
		}
	}
	TestEqual(TEXT("Throat core socket named"), Boss->GetHitZoneSocketName(9), FName(TEXT("Socket_Brood_ThroatCore")));
	TestEqual(TEXT("Left scythe socket named"), Boss->GetHitZoneSocketName(2), FName(TEXT("Socket_Brood_Scythe_L")));
	TestEqual(TEXT("Egg abdomen socket named"), Boss->GetHitZoneSocketName(4), FName(TEXT("Socket_Brood_Abdomen")));
	TestTrue(TEXT("Throat core is weakspot"), Brood->IsWeakspot(9));
	TestTrue(TEXT("Egg abdomen is weakspot"), Brood->IsWeakspot(4));

	// 2. All Phase-1 floor attacks & Schrei project directly onto cave floor underneath her with >= 1.0 s warning.
	const TArray<FString> Phase1Attacks = {
		TEXT("brood_claw_swipe"),
		TEXT("brood_acid_arc"),
		TEXT("brood_roots_inner"),
		TEXT("brood_roots_outer"),
		TEXT("brood_scream")
	};
	for (const FString& AttackId : Phase1Attacks)
	{
		const uint32 Id = Boss->TriggerBroodAttackForTest(AttackId, FVector::ForwardVector);
		if (TestTrue(FString::Printf(TEXT("Brood attack '%s' triggers cleanly"), *AttackId), Id != 0))
		{
			const UOutpostAttackSubsystem::FActiveAttack* Active = AttackSys->GetActiveAttacks().FindByPredicate(
				[Id](const UOutpostAttackSubsystem::FActiveAttack& Entry) { return Entry.Data.AttackId == Id; });
			if (TestNotNull(FString::Printf(TEXT("Brood attack '%s' active"), *AttackId), Active))
			{
				const double Warning = Active->Data.ImpactServerTime - Active->Data.StartServerTime;
				TestTrue(FString::Printf(TEXT("'%s' keeps full >= 1.0 s warning (%.2f s)"), *AttackId, Warning),
					Warning >= OutpostAttackRules::MinGroundWarningSeconds - 0.001);
				TestTrue(FString::Printf(TEXT("'%s' telegraph sits directly on cave floor underneath her (Z=%.1f)"), *AttackId, Active->Data.Origin.Z),
					FMath::Abs(Active->Data.Origin.Z - Def->FloorZ) <= 80.f);
			}
		}
	}

	// 3. Schrei cover check: standing behind any of the 3 cave rocks shelters the player; open floor does not.
	const FVector CaveCenter = Def->GetArenaCenter();
	for (int32 i = 0; i < Def->CoverRocks.Num(); ++i)
	{
		const FVector RockPos = Def->CoverRocks[i].ToVector();
		const FVector Outward = (RockPos - CaveCenter).GetSafeNormal2D();
		const FVector BehindRock = RockPos + Outward * (Def->CoverRocks[i].RadiusCm + 140.f);
		const FVector InFrontOfRock = RockPos - Outward * (Def->CoverRocks[i].RadiusCm + 160.f);
		TestTrue(FString::Printf(TEXT("Position behind cave rock %d is sheltered from Scream"), i),
			OutpostBossRules::IsPointBehindCoverRock(*Def, CaveCenter, BehindRock));
		TestFalse(FString::Printf(TEXT("Position in front of cave rock %d is exposed to Scream"), i),
			OutpostBossRules::IsPointBehindCoverRock(*Def, CaveCenter, InFrontOfRock));
	}
	TestFalse(TEXT("Open floor between rocks is exposed to Scream"),
		OutpostBossRules::IsPointBehindCoverRock(*Def, CaveCenter, CaveCenter + FVector(0.f, 950.f, 0.f)));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossBroodBreakablePartsAndEggsTest,
	"Outpost.Boss.BroodMotherBreakablePartsAndEggs",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossBroodBreakablePartsAndEggsTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Harness.World);
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
	UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
	const FOutpostAttackDef* BaseClaw = Data ? Data->FindAttack(TEXT("brood_claw_swipe")) : nullptr;
	if (!TestNotNull(TEXT("AttackSubsystem available"), AttackSys)
		|| !TestNotNull(TEXT("BroodMother spawned"), Boss)
		|| !TestNotNull(TEXT("Base brood_claw_swipe def found"), BaseClaw))
	{
		return false;
	}

	// 1. Throat core weakspot deals significantly higher damage than armored leg hit.
	const float ThroatDmg = Boss->ModifyIncomingDamage(OutpostBossRules::BroodThroatCorePart, 100.f, FVector::ForwardVector);
	const float LegDmg = Boss->ModifyIncomingDamage(5, 100.f, FVector::ForwardVector);
	TestTrue(FString::Printf(TEXT("Throat weakspot (%.1f) deals >2x leg hit (%.1f)"), ThroatDmg, LegDmg),
		ThroatDmg > LegDmg * 2.f);

	// 2. Breaking Left Scythe (Part 2) visibly narrows & slows subsequent brood_claw_swipe telegraphs.
	const uint32 BeforeBreakId = Boss->TriggerBroodAttackForTest(TEXT("brood_claw_swipe"), FVector::ForwardVector);
	const UOutpostAttackSubsystem::FActiveAttack* BeforeAtk = AttackSys->GetActiveAttacks().FindByPredicate(
		[BeforeBreakId](const UOutpostAttackSubsystem::FActiveAttack& E) { return E.Data.AttackId == BeforeBreakId; });
	const float WidthBefore = BeforeAtk ? BeforeAtk->Data.HalfWidth : 0.f;
	const double WarnBefore = BeforeAtk ? (BeforeAtk->Data.ImpactServerTime - BeforeAtk->Data.StartServerTime) : 0.0;

	TestFalse(TEXT("Left scythe starts intact"), Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart));
	Brood->ApplyHit(OutpostBossRules::BroodScytheLeftPart, 450.f, FVector::ForwardVector, 0.f);
	TestTrue(TEXT("Left scythe breaks after taking >= 420 damage"), Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart));

	const uint32 AfterBreakId = Boss->TriggerBroodAttackForTest(TEXT("brood_claw_swipe"), FVector::ForwardVector);
	const UOutpostAttackSubsystem::FActiveAttack* AfterAtk = AttackSys->GetActiveAttacks().FindByPredicate(
		[AfterBreakId](const UOutpostAttackSubsystem::FActiveAttack& E) { return E.Data.AttackId == AfterBreakId; });
	if (TestNotNull(TEXT("Post-break claw swipe active"), AfterAtk))
	{
		TestTrue(FString::Printf(TEXT("Broken scythe narrows claw swipe (%.1f < %.1f)"), AfterAtk->Data.HalfWidth, WidthBefore),
			AfterAtk->Data.HalfWidth < WidthBefore - 20.f);
		TestTrue(FString::Printf(TEXT("Broken scythe slows claw warning (%.2f > %.2f)"),
			AfterAtk->Data.ImpactServerTime - AfterAtk->Data.StartServerTime, WarnBefore),
			(AfterAtk->Data.ImpactServerTime - AfterAtk->Data.StartServerTime) > WarnBefore + 0.15);
	}

	// 3. Breaking Egg Abdomen (Part 4) slows egg hatching & lowers cluster supply.
	int32 IntactClusters = 0, BrokenClusters = 0, IntactHatchlings = 0, BrokenHatchlings = 0;
	float IntactEggHp = 0.f, BrokenEggHp = 0.f, IntactHatchSec = 0.f, BrokenHatchSec = 0.f;
	OutpostBossRules::ComputeBroodEggSupply(6, false, IntactClusters, IntactEggHp, IntactHatchSec, IntactHatchlings);
	OutpostBossRules::ComputeBroodEggSupply(6, true, BrokenClusters, BrokenEggHp, BrokenHatchSec, BrokenHatchlings);
	TestTrue(TEXT("Breaking abdomen reduces 6-player egg clusters"), BrokenClusters < IntactClusters);
	TestTrue(TEXT("Breaking abdomen increases hatch timer"), BrokenHatchSec > IntactHatchSec + 3.f);

	// 4. Live egg cluster lifecycle: destroyed before timer => 0 hatchlings; ignored past timer => hatches!
	const int32 Spawned1 = Boss->ForceSpawnBroodEggsForTest(1);
	TestEqual(TEXT("Solo spawns 1 egg cluster"), Spawned1, 1);
	TestEqual(TEXT("1 active egg tracked"), Boss->GetActiveEggCount(), 1);

	// Find and destroy the spawned egg cluster before its hatch timer expires.
	int32 KilledEggs = 0;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (*It != Brood && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodEgg")))
		{
			It->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f);
			KilledEggs++;
		}
	}
	TestEqual(TEXT("Player shot and destroyed the egg cluster"), KilledEggs, 1);
	Boss->TickBroodEggsAtTimeForTest(25.0);
	TestEqual(TEXT("Destroyed egg counted as destroyed"), Boss->GetDestroyedEggCount(), 1);
	TestEqual(TEXT("Destroyed egg spawns ZERO hatchlings"), Boss->GetHatchedEggCount(), 0);
	TestEqual(TEXT("Total hatched adds still 0"), Boss->GetTotalSpawnedAdds(), 0);

	// Spawn a second egg and let its timer expire without shooting it -> must hatch!
	const int32 Spawned2 = Boss->ForceSpawnBroodEggsForTest(1);
	TestEqual(TEXT("Second solo egg spawned"), Spawned2, 1);
	Boss->TickBroodEggsAtTimeForTest(25.0);
	TestEqual(TEXT("Unattended egg hatched after time limit"), Boss->GetHatchedEggCount(), 1);
	TestTrue(TEXT("Hatched egg spawned at least 1 hatchling"), Boss->GetTotalSpawnedAdds() >= 1);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossBroodScalingCeilingFallAndResetTest,
	"Outpost.Boss.BroodMotherScalingCeilingFallAndReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossBroodScalingCeilingFallAndResetTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
	UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("BroodMother spawned"), Boss))
	{
		return false;
	}
	const FOutpostBossDef* Def = Boss->GetBossDef();

	// 1. Solo vs. 6-player HP & egg scaling (fair solo, scales smoothly to 6 players).
	const float SoloHp = OutpostBossRules::ComputeScaledBossHealth(2400.f, Def->ScaleHpPerExtraPlayer, 1, Def->MaxScaledPlayers);
	const float SixPlayerHp = OutpostBossRules::ComputeScaledBossHealth(2400.f, Def->ScaleHpPerExtraPlayer, 6, Def->MaxScaledPlayers);
	TestTrue(TEXT("Solo HP equals base 2400"), FMath::IsNearlyEqual(SoloHp, 2400.f, 0.5f));
	TestTrue(FString::Printf(TEXT("6-player HP scales up cleanly (%.0f > %.0f)"), SixPlayerHp, SoloHp), SixPlayerHp > SoloHp * 2.5f);

	int32 SoloClusters = 0, GroupClusters = 0, SoloHatch = 0, GroupHatch = 0;
	float SoloEggHp = 0.f, GroupEggHp = 0.f, SoloSec = 0.f, GroupSec = 0.f;
	OutpostBossRules::ComputeBroodEggSupply(1, false, SoloClusters, SoloEggHp, SoloSec, SoloHatch);
	OutpostBossRules::ComputeBroodEggSupply(6, false, GroupClusters, GroupEggHp, GroupSec, GroupHatch);
	TestTrue(TEXT("Solo egg supply is strictly lighter than 6-player supply"),
		SoloClusters < GroupClusters && SoloEggHp < GroupEggHp && SoloHatch < GroupHatch);

	// 2. Data-only Phase 2 & 3 readiness: flipping Active=true in data activates Phase 2/3 with zero C++ changes.
	FOutpostBossDef DataExpanded = *Def;
	DataExpanded.Phases[1].Active = true;
	DataExpanded.Phases[2].Active = true;
	const FOutpostBossPhaseDef* MidPhase = OutpostBossRules::SelectActivePhase(DataExpanded, 0.45f);
	TestTrue(TEXT("Data-enabled Phase 2 activates automatically at 45% HP"), MidPhase && MidPhase->PhaseNumber == 2);

	// 3. Reset on player death clears eggs, broken parts and restores full HP & ceiling position.
	Brood->ApplyHit(OutpostBossRules::BroodScytheLeftPart, 450.f, FVector::ForwardVector, 0.f);
	Boss->ForceSpawnBroodEggsForTest(2);
	TestTrue(TEXT("BroodMother damaged and has broken part & active eggs before reset"),
		Brood->GetHealth() < Brood->GetMaxHealth() && Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart) && Boss->GetActiveEggCount() > 0);
	Boss->ResetBossEncounter();
	TestTrue(TEXT("Reset restores full BroodMother HP"), FMath::IsNearlyEqual(Brood->GetHealth(), Brood->GetMaxHealth(), 0.5f));
	TestEqual(TEXT("Reset clears all broken boss parts"), static_cast<int32>(Boss->GetBrokenBossParts()), 0);
	TestEqual(TEXT("Reset clears all active egg clusters"), Boss->GetActiveEggCount(), 0);
	TestTrue(TEXT("Reset keeps BroodMother anchored at ceiling height"),
		Brood->GetActorLocation().Z >= Def->FloorZ + 900.f);

	// 4. Phase-1 core ending: lethal blow snaps ceiling silk and drops her to cave floor (FinishByCeilingFall).
	const bool bKilled = Brood->ApplyHit(OutpostBossRules::BroodThroatCorePart, 5000.f, FVector::ForwardVector, 0.f);
	TestTrue(TEXT("Lethal blow kills BroodMother"), bKilled && !Brood->IsAlive());
	TestTrue(TEXT("Phase-1 core ending triggers CeilingFall"), Boss->DidFinishByCeilingFall());
	TestEqual(TEXT("Action set to CeilingFall on death"),
		static_cast<int32>(Boss->GetBossAction()), static_cast<int32>(EOutpostBossAction::CeilingFall));
	TestTrue(FString::Printf(TEXT("BroodMother drops onto cave floor on death (Z=%.1f)"), Brood->GetActorLocation().Z),
		FMath::Abs(Brood->GetActorLocation().Z - (Def->FloorZ + 140.f)) <= 40.f);

	return !HasAnyErrors();
}

#endif
