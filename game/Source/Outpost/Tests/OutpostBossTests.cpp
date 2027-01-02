#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostLift.h"
#include "OutpostQuest.h"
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
			World->SetGameMode(FURL(nullptr, TEXT("?game=/Script/Engine.GameModeBase"), TRAVEL_Absolute));
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			if (AWorldSettings* WS = World->GetWorldSettings())
			{
				WS->NotifyBeginPlay();
			}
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

	/** Spawns a real ECC_WorldStatic blocking box (wall or cover rock) for live line-of-sight and collision tests. */
	AActor* SpawnStaticBlockerBox(UWorld* World, const FVector& Center, const FVector& HalfExtents, float YawDeg = 0.f)
	{
		if (!World)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Blocker = World->SpawnActor<AActor>(AActor::StaticClass(), Center, FRotator(0.f, YawDeg, 0.f), Params);
		if (!Blocker)
		{
			return nullptr;
		}
		UBoxComponent* Box = NewObject<UBoxComponent>(Blocker, TEXT("StaticBlockerBox"));
		Box->SetBoxExtent(HalfExtents, false);
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetWorldLocationAndRotation(Center, FRotator(0.f, YawDeg, 0.f));
		Blocker->SetRootComponent(Box);
		Box->RegisterComponent();
		return Blocker;
	}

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

	float ComputeWeaponSustainedDps(const FOutpostWeaponDef& Weapon)
	{
		const float MagFireSec = static_cast<float>(FMath::Max(1, Weapon.Magazine)) * Weapon.ShotInterval();
		const float CycleSec = MagFireSec + FMath::Max(0.1f, Weapon.ReloadSeconds);
		return (Weapon.Damage * static_cast<float>(FMath::Max(1, Weapon.Magazine))) / CycleSec;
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
	TestTrue(TEXT("Porter arena clamped to 16 m hall (Finding 6)"), Porter->ArenaRadiusCm <= 1650.f);
	for (const FOutpostBossLandmarkDef& Pillar : Porter->Pillars)
	{
		TestTrue(TEXT("Porter pillar has rotated-square HalfExtentX/Y (Finding 6)"),
			Pillar.HalfExtentX >= 120.f && Pillar.HalfExtentY >= 120.f && FMath::IsNearlyEqual(Pillar.YawDegrees, -45.f, 0.5f));
	}
	TestTrue(TEXT("Porter defines rim ammo supply spots"), Porter->AmmoSupplySpots.Num() >= 2);
	TestEqual(TEXT("Porter defines 2 runner add waves"), Porter->AddWaves.Num(), 2);
	int32 TotalPorterRunners = 0;
	for (const FOutpostBossAddWaveDef& W : Porter->AddWaves)
	{
		TotalPorterRunners += W.Count;
	}
	TestEqual(TEXT("Porter spawns 6 runners across 2 waves"), TotalPorterRunners, 6);

	TestEqual(TEXT("Brood Mother defines 3 cover rocks matching nest6_hoehle"), Brood->CoverRocks.Num(), 3);
	TestEqual(TEXT("Brood Mother defines 4 egg cluster spots"), Brood->EggSpots.Num(), 4);
	TestTrue(TEXT("Brood Mother defines cave-rim ammo supply spots"), Brood->AmmoSupplySpots.Num() >= 3);
	TestEqual(TEXT("Brood Mother defines 3 phase entries (Phase 1 active, Phase 2 & 3 data-ready)"), Brood->Phases.Num(), 3);
	TestTrue(TEXT("Brood Mother Phase 1 is active"), Brood->Phases[0].Active);
	TestFalse(TEXT("Brood Mother Phase 2 is prepared in data (inactive in core)"), Brood->Phases[1].Active);
	TestFalse(TEXT("Brood Mother Phase 3 is prepared in data (inactive in core)"), Brood->Phases[2].Active);

	// Finding 12: inner roots MUST be escapable by normal walking/running (570 cm/s * warning > radius).
	const FOutpostAttackDef* InnerRoots = AttackFile.Attacks.FindByPredicate([](const FOutpostAttackDef& A)
	{
		return A.Id == TEXT("brood_roots_inner");
	});
	if (TestNotNull(TEXT("brood_roots_inner exists in attacks.json"), InnerRoots))
	{
		const float NormalRunReachCm = 570.f * OutpostAttackRules::ComputeEffectiveWarningSeconds(*InnerRoots);
		TestTrue(FString::Printf(TEXT("Normal run reach (%.0f cm) clears brood_roots_inner radius (%.0f cm) (Finding 12)"),
			NormalRunReachCm, InnerRoots->Radius),
			NormalRunReachCm >= InnerRoots->Radius + 120.f);
	}

	// Every hit zone matches its model's authored ExpectedHitZoneCount (C11: Porter=13, BroodMother=11), has a named socket, and every boss attack has >= 1.0 s warning.
	TestEqual(TEXT("Porter expects 13 hit zones matching real 6-legged model (C11)"), Porter->ExpectedHitZoneCount, 13);
	TestEqual(TEXT("BroodMother expects 11 hit zones (C11)"), Brood->ExpectedHitZoneCount, 11);
	for (const FOutpostBossDef& Boss : BossFile.Bosses)
	{
		TestTrue(FString::Printf(TEXT("%s enforces calibrated MinBossBaseHealth"), *Boss.Id), Boss.MinBossBaseHealth >= 3000.f);
		TestEqual(FString::Printf(TEXT("%s hit zone count matches ExpectedHitZoneCount (C11)"), *Boss.Id), Boss.HitZones.Num(), Boss.ExpectedHitZoneCount);
		for (const FOutpostBossHitZoneDef& Zone : Boss.HitZones)
		{
			TestFalse(FString::Printf(TEXT("%s part %d has BoneSocket"), *Boss.Id, Zone.PartIndex), Zone.BoneSocket.IsEmpty());
			TestFalse(FString::Printf(TEXT("%s part %d has ZoneId"), *Boss.Id, Zone.PartIndex), Zone.ZoneId.IsEmpty());
		}
		for (const FOutpostBossPhaseDef& Phase : Boss.Phases)
		{
			TestTrue(FString::Printf(TEXT("%s phase %d has valid [Min,Max] band"), *Boss.Id, Phase.PhaseNumber),
				Phase.MinHealthFraction >= 0.f && Phase.MaxHealthFraction <= 1.f && Phase.MinHealthFraction < Phase.MaxHealthFraction);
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

	// 2. Finding 6: Rotated -45 deg square OBB detects corner contact accurately (diagonal half-length = 125*sqrt(2) = 176.8 cm).
	const FVector CornerApproach(Pillar0.X - 360.f, Pillar0.Y + 135.f, 120.f);
	const FVector CornerGraze(Pillar0.X, Pillar0.Y + 135.f, 120.f);
	float HitT = 1.f;
	TestTrue(TEXT("Charging into rotated-square pillar corner hits Pillar 0 (Finding 6)"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Charging, CornerApproach, CornerGraze, 90.f, HitPillar, &HitT));
	TestEqual(TEXT("Struck pillar index is 0"), HitPillar, 0);
	TestTrue(TEXT("First-contact HitT is strictly before center"), HitT < 0.85f);

	// 3. Charging cleanly along open hall centerline misses all 4 pillars.
	const FVector OpenStart(-5400.f, 0.f, 120.f);
	const FVector OpenEnd(-3200.f, 0.f, 120.f);
	TestFalse(TEXT("Charging through open corridor misses all 4 pillars"),
		OutpostBossRules::CheckChargePillarImpact(*PorterDef, EOutpostBossAction::Charging, OpenStart, OpenEnd, 90.f, HitPillar));

	// 4. Live actor test with a REAL ECC_WorldStatic east wall: hitting the wall enters ChargeRecover (NEVER StuckInPillar).
	AActor* RealEastWall = SpawnStaticBlockerBox(Harness.World, FVector(-3900.f, 0.f, 150.f), FVector(50.f, 450.f, 250.f));
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-4600.f, 0.f, 120.f));
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Real east wall spawned"), RealEastWall)
		|| !TestNotNull(TEXT("Quest Porter spawned with BossComponent"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("Porter activated as active boss via QuestTag"), Boss->IsActiveBoss());
	TestEqual(TEXT("BossKind is Porter"), static_cast<int32>(Boss->GetBossKind()), static_cast<int32>(EOutpostBossKind::Porter));
	// A3: Switching DefIndex from runner_old -> porter must rebuild capsule scale and never leave runner bone colliders behind.
	TestEqual(TEXT("Quest Porter switched DefIndex to porter (A3)"), Porter->Def().Id, FString(TEXT("porter")));
	TestTrue(TEXT("Quest Porter rebuilt capsule radius for boss scale (A3)"),
		Porter->GetCapsuleComponent()->GetUnscaledCapsuleRadius() >= 48.f * 1.85f);
	if (!Porter->IsUsingRealModel())
	{
		TestTrue(TEXT("Quest Porter fallback keeps placeholder gate visible & no stale runner bone zones active (A3)"),
			Porter->GetBossPartMeshes()[10]->IsVisible()
			&& (!Porter->GetBoneHitZone(0) || Porter->GetBoneHitZone(0)->GetCollisionEnabled() == ECollisionEnabled::NoCollision));
	}

	// Charge directly into the real ECC_WorldStatic wall: must stop short of wall in ChargeRecover, NEVER StuckInPillar!
	TestTrue(TEXT("Force charge toward real static wall"), Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f)));
	for (int32 Step = 0; Step < 30 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestEqual(TEXT("Real wall impact transitions to ChargeRecover"),
		static_cast<int32>(Boss->GetBossAction()), static_cast<int32>(EOutpostBossAction::ChargeRecover));
	TestFalse(TEXT("Real wall impact never traps Porter in a pillar"), Boss->IsStuckInPillar());
	TestTrue(TEXT("Porter stopped before passing through real static wall"), Porter->GetActorLocation().X < -3920.f);
	TestEqual(TEXT("Pillar 0 undamaged after real wall charge"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 0);

	// 5. Real pillar mesh + rotated OBB: charge into Pillar 0 (with a real static rotated pillar box present!) -> StuckInPillar!
	AActor* RealPillar0 = SpawnStaticBlockerBox(Harness.World, FVector(Pillar0.X, Pillar0.Y, 200.f), FVector(125.f, 125.f, 450.f), -45.f);
	TestNotNull(TEXT("Real rotated pillar 0 spawned"), RealPillar0);
	Porter->SetActorLocation(FVector(Pillar0.X - 420.f, Pillar0.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Force charge directly into real rotated Pillar 0"), Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f)));
	for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestTrue(TEXT("Charging into real rotated Pillar 0 puts Porter into StuckInPillar (Finding 6)"), Boss->IsStuckInPillar());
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

	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 120.f));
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

	// 2. Shot from behind (A5: verify ComputePorterDamageMultiplier returns exact 0.85x, NEVER clamped up to 1.0!).
	const float HpBeforeBack = Porter->GetHealth();
	const FVector RearShotDir(1.f, 0.f, 0.f);
	const float ExactUnstuckBackMult = OutpostBossRules::ComputePorterDamageMultiplier(
		*Boss->GetBossDef(), 9, Porter->GetActorForwardVector(), RearShotDir, false);
	TestTrue(FString::Printf(TEXT("Unstuck back weakspot multiplier preserves exact 0.85x without Max(1.f) clamp (got %.3f) (A5)"), ExactUnstuckBackMult),
		FMath::IsNearlyEqual(ExactUnstuckBackMult, Boss->GetBossDef()->FindHitZone(9)->BackDamageMultiplier, 0.005f));
	TestFalse(TEXT("Rear weakspot hit is NOT front armor"), Boss->IsFrontArmorHit(9, RearShotDir));
	Porter->ApplyHit(9, 200.f, RearShotDir, 100.f);
	const float RearDamageTaken = HpBeforeBack - Porter->GetHealth();
	TestTrue(FString::Printf(TEXT("Rear weakspot hit with 2x weapon mult deals ~170 dmg (got %.1f)"), RearDamageTaken),
		RearDamageTaken >= 155.f && RearDamageTaken <= 185.f);

	// 3. Ram Pillar 0 so Porter is StuckInPillar -> rear weakspot hit deals 2.0x * 1.15x = 230 dmg (>18x front!).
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
	const FVector StuckRearShotDir = Porter->GetActorForwardVector().GetSafeNormal2D();
	Porter->ApplyHit(9, 200.f, StuckRearShotDir, 100.f);
	const float StuckRearDamageTaken = HpBeforeStuckBack - Porter->GetHealth();
	TestTrue(FString::Printf(TEXT("Stuck rear weakspot hit deals ~280 dmg (got %.1f)"), StuckRearDamageTaken),
		StuckRearDamageTaken >= 265.f && StuckRearDamageTaken <= 295.f);
	TestTrue(TEXT("Stuck rear damage exceeds unstuck rear damage and is >15x front damage"),
		StuckRearDamageTaken > RearDamageTaken && StuckRearDamageTaken > FrontDamageTaken * 15.f);

	// 4. Finding 5: Authoritative hit-zone validation (proximity, intact part, real ECC_WorldStatic LOS).
	const UStaticMeshComponent* BackCoreMesh = Porter->GetBossPartMeshes()[9];
	const FVector BackCoreWorld = BackCoreMesh->GetComponentLocation();
	const FVector ClearShooter = BackCoreWorld - StuckRearShotDir * 500.f;
	TestTrue(TEXT("Valid shot onto intact BackCore with clear LOS passes ValidateReportedShotHit (Finding 5)"),
		Porter->ValidateReportedShotHit(ClearShooter, BackCoreWorld, 9, 4000.f));
	TestFalse(TEXT("Spoofed shot claiming BackCore from 300 cm away is rejected (Finding 5)"),
		Porter->ValidateReportedShotHit(ClearShooter, BackCoreWorld + FVector(300.f, 300.f, 0.f), 9, 4000.f));

	// Place a real ECC_WorldStatic wall directly between shooter and BackCore -> must reject LOS!
	AActor* LosWall = SpawnStaticBlockerBox(Harness.World, (ClearShooter + BackCoreWorld) * 0.5f, FVector(40.f, 250.f, 250.f));
	TestNotNull(TEXT("Static LOS blocker wall spawned"), LosWall);
	TestFalse(TEXT("Shot blocked by real ECC_WorldStatic wall is rejected by ValidateReportedShotHit (Finding 5)"),
		Porter->ValidateReportedShotHit(ClearShooter, BackCoreWorld, 9, 4000.f));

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

	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 120.f));
	UOutpostBossComponent* PorterBoss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Porter spawned"), Porter) || !TestNotNull(TEXT("Porter boss component"), PorterBoss))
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

	// Finding 2: Resetting or killing a boss IMMEDIATELY cancels ALL pending/active attacks (no post-death Scream hit!).
	TestTrue(TEXT("Pending boss attacks exist before reset"), AttackSys->GetActiveAttacks().Num() >= BossAttacks.Num());
	PorterBoss->ResetBossEncounter();
	TestEqual(TEXT("ResetBossEncounter cancels ALL pending boss attacks (Finding 2)"), AttackSys->GetActiveAttacks().Num(), 0);

	// Repeat for boss death (e.g. Brood Mother killed mid-ScreamWindup).
	AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
	UOutpostBossComponent* BroodBoss = Brood ? Brood->GetBossComponent() : nullptr;
	if (TestNotNull(TEXT("BroodMother spawned"), BroodBoss))
	{
		const uint32 ScreamId = BroodBoss->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector);
		TestTrue(TEXT("Scream attack started"), ScreamId != 0 && AttackSys->GetActiveAttacks().Num() == 1);
		Brood->ApplyHit(0, Brood->GetMaxHealth() + 500.f, FVector::ForwardVector, 0.f);
		TestEqual(TEXT("Lethal hit / CeilingFall immediately cancels pending Scream so it NEVER hits after victory (Finding 2)"),
			AttackSys->GetActiveAttacks().Num(), 0);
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

	// 2. Finding 10: Real ECC_WorldStatic wall + real AOutpostCharacter pinned between charging Porter and wall!
	// East hall perimeter is at X = -4600 + 1600 = -3000. Spawn real wall at X = -2960 and player at X = -3050.
	AActor* EastWall = SpawnStaticBlockerBox(Harness.World, FVector(-2940.f, 0.f, 150.f), FVector(60.f, 600.f, 300.f));
	FActorSpawnParameters CharParams;
	CharParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-3060.f, 20.f, 100.f), FRotator::ZeroRotator, CharParams);
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-3300.f, 0.f, 120.f));
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Real east wall spawned"), EastWall)
		|| !TestNotNull(TEXT("Real player spawned near wall"), Player)
		|| !TestNotNull(TEXT("Porter spawned"), Boss))
	{
		return false;
	}

	const FVector PlayerStartLoc = Player->GetActorLocation();
	TestTrue(TEXT("Force charge toward pinned player near real wall"), Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f)));
	Boss->ServerTickBoss(0.05f);
	const float PlayerEscapedDist = FVector::Dist2D(Player->GetActorLocation(), PlayerStartLoc);
	TestTrue(FString::Printf(TEXT("Anti-wall-pin verified real escape displacement (moved %.1f cm >= 55 cm) (Finding 10)"), PlayerEscapedDist),
		PlayerEscapedDist >= 55.f);
	TestFalse(TEXT("Porter halted charge instead of pinning player against wall"), Boss->GetBossAction() == EOutpostBossAction::Charging);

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

	// 4. Even in a bad fight where the player NEVER uses a pillar and only shoots front armor, fight still terminates cleanly!
	AOutpostEnemy* NoPillarPorter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 120.f));
	if (TestNotNull(TEXT("Second Porter spawned for no-pillar termination test"), NoPillarPorter))
	{
		NoPillarPorter->SetActorRotation(FRotator::ZeroRotator);
		const float FrontPerShot = FMath::Max(1.f, NoPillarPorter->GetMaxHealth() * 0.015f);
		bool bKilledNoPillar = false;
		for (int32 Shot = 0; Shot < 2000 && !bKilledNoPillar; ++Shot)
		{
			bKilledNoPillar = NoPillarPorter->ApplyHit(10, FrontPerShot / 0.08f, FVector(-1.f, 0.f, 0.f), 50.f, Player);
		}
		TestTrue(TEXT("Fight ALWAYS terminates even without ever using a pillar"), bKilledNoPillar && !NoPillarPorter->IsAlive());
	}

	// 5. Realistic pillar-stun fight terminates cleanly across 4 different pillars (NW, NE, SW, SE).
	bool bKilledWithPillars = false;
	for (int32 Cycle = 0; Cycle < 4 && !bKilledWithPillars; ++Cycle)
	{
		const FVector PillarLoc = PorterDef->Pillars[Cycle % PorterDef->Pillars.Num()].ToVector();
		Porter->SetActorLocation(FVector(PillarLoc.X - 380.f, PillarLoc.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
		Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f));
		for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
		{
			Boss->ServerTickBoss(0.05f);
		}
		if (Boss->IsStuckInPillar())
		{
			const FVector RearDir = Porter->GetActorForwardVector().GetSafeNormal2D();
			bKilledWithPillars = Porter->ApplyHit(9, Porter->GetMaxHealth() * 0.28f, RearDir, 0.f, Player);
		}
	}
	TestTrue(TEXT("Porter fight terminates cleanly across 4 pillar stuns"), bKilledWithPillars && !Porter->IsAlive());

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossResetOnPlayerDeathTest,
	"Outpost.Boss.PorterResetOnPlayerDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossResetOnPlayerDeathTest::RunTest(const FString& Parameters)
{
	// 1. Live world test with a REAL AOutpostCharacter engaging Porter and dying via TakeDamage!
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	const FVector HomePos(-5400.f, 0.f, 120.f);
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, HomePos);
	UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
	FActorSpawnParameters CharParams;
	CharParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-4600.f, 0.f, 100.f), FRotator::ZeroRotator, CharParams);
	if (!TestNotNull(TEXT("Porter spawned"), Boss) || !TestNotNull(TEXT("Real player spawned in Porter hall"), Player))
	{
		return false;
	}

	// Engage Porter by ticking while real player stands inside raum5_porter.
	Boss->ServerTickBoss(0.05f);
	TestTrue(TEXT("Porter engaged automatically when real player entered hall"), Boss->IsEncounterEngaged());

	// Finding 8: Participant count change at 2% HP MUST NEVER heal back up to 5%, and MaxHealth must replicate.
	const float SoloMax = Porter->GetMaxHealth();
	Porter->ApplyHit(9, SoloMax * 0.98f / 0.85f, Porter->GetActorForwardVector(), 0.f, Player);
	const float LowFracBefore = Porter->GetHealthFraction();
	TestTrue(FString::Printf(TEXT("Porter dropped below 5%% HP (%.3f)"), LowFracBefore), LowFracBefore > 0.f && LowFracBefore < 0.04f);

	Boss->ApplyParticipantCountForTest(3);
	const float ScaledMax3 = Porter->GetMaxHealth();
	const float LowFracAfter = Porter->GetHealthFraction();
	TestTrue(TEXT("MaxHealth scaled up for 3 participants"), ScaledMax3 > SoloMax * 1.5f);
	TestTrue(FString::Printf(TEXT("Participant change at 2%% HP NEVER heals to 5%% (before=%.4f after=%.4f) (Finding 8)"),
		LowFracBefore, LowFracAfter),
		LowFracAfter <= LowFracBefore + 0.005f && LowFracAfter < 0.04f);

	// Ram a pillar so pillar damage is also non-zero before player death.
	const FVector Pillar0 = Boss->GetBossDef()->Pillars[0].ToVector();
	Porter->SetActorLocation(FVector(Pillar0.X - 380.f, Pillar0.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f));
	for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
	{
		Boss->ServerTickBoss(0.05f);
	}
	TestEqual(TEXT("Pillar 0 has damage stage 1 before player death"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 1);

	// Kill the REAL player via TakeDamage -> next boss tick must detect player death and auto-reset cleanly!
	FDamageEvent LethalDmg;
	Player->TakeDamage(500.f, LethalDmg, nullptr, Porter);
	TestFalse(TEXT("Real player died via TakeDamage"), Player->IsAlive());

	Boss->ServerTickBoss(0.05f);
	TestFalse(TEXT("Boss disengaged after real player death"), Boss->IsEncounterEngaged());
	TestTrue(TEXT("Porter HP fully restored to solo max after real player death"),
		FMath::IsNearlyEqual(Porter->GetHealth(), SoloMax, 1.f) && FMath::IsNearlyEqual(Porter->GetMaxHealth(), SoloMax, 1.f));
	TestEqual(TEXT("Porter action reset to Idle"), static_cast<int32>(Boss->GetBossAction()), static_cast<int32>(EOutpostBossAction::Idle));
	TestFalse(TEXT("Porter no longer stuck in pillar"), Boss->IsStuckInPillar());
	TestEqual(TEXT("Pillar 0 damage stage cleared on automatic reset"), static_cast<int32>(Boss->GetPillarDamageStage(0)), 0);
	TestEqual(TEXT("Spawned adds cleared on automatic reset"), Boss->GetTotalSpawnedAdds(), 0);
	TestEqual(TEXT("EncounterResetCount incremented automatically"), Boss->GetEncounterResetCount(), 1);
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

	// 1. Scale, ceiling anchor, camera safety, A3 DefIndex rebuild & Finding 14 aim-pitch check.
	TestTrue(TEXT("BroodMother activated via QuestTag"), Boss->IsActiveBoss());
	TestEqual(TEXT("BossKind is BroodMother"), static_cast<int32>(Boss->GetBossKind()), static_cast<int32>(EOutpostBossKind::BroodMother));
	TestEqual(TEXT("Quest BroodMother switched DefIndex from runner_old to broodmother (A3)"), Brood->Def().Id, FString(TEXT("broodmother")));
	TestFalse(TEXT("BroodMother with empty model hitZones never switches to invulnerable real-model mode (A2/A3)"), Brood->IsUsingRealModel());
	TestTrue(TEXT("BroodMother rebuilt capsule radius for boss scale (A3)"),
		Brood->GetCapsuleComponent()->GetUnscaledCapsuleRadius() >= 48.f * 2.5f);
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

	// Finding 14: player standing directly at cave center underneath her -> lateral drift + throat dip keep pitch <= 75 deg!
	const FVector CaveCenter = Def->GetArenaCenter();
	const FVector PlayerEyeUnderCenter(CaveCenter.X, CaveCenter.Y, Def->FloorZ + 154.f);
	const FVector DippedHangLoc = OutpostBossRules::ComputeBroodCeilingHangLocation(*Def, PlayerEyeUnderCenter, true, true);
	const FVector ThroatWorldPos = DippedHangLoc + FVector(0.f, 0.f, -150.f);
	const float AimPitchDeg = OutpostBossRules::ComputeAimPitchDegrees(PlayerEyeUnderCenter, ThroatWorldPos);
	TestTrue(FString::Printf(TEXT("Aim pitch to open throat directly underneath stays <= 75 deg (< 80 deg camera cap, got %.1f deg) (Finding 14)"), AimPitchDeg),
		AimPitchDeg <= 75.f);

	// Throat core is WINDOWED (closed by default -> NOT weakspot; open window -> weakspot!).
	TestFalse(TEXT("Throat core is NOT permanently open as weakspot"), Brood->IsWeakspot(9));
	TestTrue(TEXT("Egg abdomen is weakspot"), Brood->IsWeakspot(4));

	// 2. All Phase-1 floor attacks & Schrei project directly onto cave floor underneath her with >= 1.0 s warning.
	const TArray<FString> Phase1Attacks = {
		TEXT("brood_claw_swipe"),
		TEXT("brood_acid_arc"),
		TEXT("brood_roots_inner"),
		TEXT("brood_roots_outer"),
		TEXT("brood_scream")
	};
	uint32 ScreamAttackId = 0;
	for (const FString& AttackId : Phase1Attacks)
	{
		const uint32 Id = Boss->TriggerBroodAttackForTest(AttackId, FVector::ForwardVector);
		if (AttackId == TEXT("brood_scream"))
		{
			ScreamAttackId = Id;
		}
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
					FMath::Abs(Active->Data.Origin.Z - Def->FloorZ) <= 20.f);
			}
		}
	}

	// Finding 13: Green safe-cover pads MUST sit clearly ABOVE the Scream telegraph disc!
	TestTrue(TEXT("ScreamWindup opens throat weakspot window"), Brood->IsWeakspot(9));
	const AOutpostBossPropActor* SafeCover = Boss->GetScreamSafeCoverActor();
	if (TestNotNull(TEXT("ScreamSafeCoverActor spawned during ScreamWindup (Finding 13)"), SafeCover))
	{
		const float ScreamDiscTopZ = Def->FloorZ + 12.f;
		TestTrue(FString::Printf(TEXT("Green safe cover pad Z (%.1f) sits above Scream disc top (%.1f) (Finding 13)"),
			SafeCover->GetActorLocation().Z, ScreamDiscTopZ),
			SafeCover->GetActorLocation().Z > ScreamDiscTopZ + 8.f);
	}

	// 3. REAL ECC_WorldStatic line-of-sight cover check for Scream using CoverRock 0 and a real AOutpostCharacter!
	const FOutpostBossLandmarkDef& Rock0 = Def->CoverRocks[0];
	const FVector RockPos = Rock0.ToVector();
	AActor* RealRock = SpawnStaticBlockerBox(
		Harness.World,
		FVector(RockPos.X, RockPos.Y, Def->FloorZ + 175.f),
		FVector(Rock0.HalfExtentX > 0.f ? Rock0.HalfExtentX : 125.f, Rock0.HalfExtentY > 0.f ? Rock0.HalfExtentY : 200.f, 175.f),
		Rock0.YawDegrees);
	const FVector Outward = (RockPos - CaveCenter).GetSafeNormal2D();
	const FVector InFrontPos(RockPos.X - Outward.X * 320.f, RockPos.Y - Outward.Y * 320.f, Def->FloorZ + 100.f);
	const FVector BehindPos(RockPos.X + Outward.X * 320.f, RockPos.Y + Outward.Y * 320.f, Def->FloorZ + 100.f);

	FActorSpawnParameters CharParams;
	CharParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(InFrontPos, FRotator::ZeroRotator, CharParams);
	const UOutpostAttackSubsystem::FActiveAttack* ScreamEntry = AttackSys->GetActiveAttacks().FindByPredicate(
		[ScreamAttackId](const UOutpostAttackSubsystem::FActiveAttack& Entry) { return Entry.Data.AttackId == ScreamAttackId; });
	if (TestNotNull(TEXT("Real cover rock spawned"), RealRock)
		&& TestNotNull(TEXT("Real player spawned for Scream LOS test"), Player)
		&& TestNotNull(TEXT("Active Scream entry found"), ScreamEntry))
	{
		TestTrue(TEXT("Player in front of real cover rock has exposed Scream LOS"),
			AttackSys->HasAttackLineOfSight(ScreamEntry->Data, Player));
		Player->SetActorLocation(BehindPos, false, nullptr, ETeleportType::TeleportPhysics);
		TestFalse(TEXT("Player behind real ECC_WorldStatic cover rock is sheltered from Scream LOS"),
			AttackSys->HasAttackLineOfSight(ScreamEntry->Data, Player));
	}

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

	// 1. Windowed throat core: closed throat deals 0.90x (no weapon weakspot); OPEN throat deals 1.45x (* 2.0x ServerShoot = 2.90x).
	const float ClosedThroatDmg = Boss->ModifyIncomingDamage(OutpostBossRules::BroodThroatCorePart, 100.f, FVector::ForwardVector);
	Boss->SetThroatWindowForTest(true);
	const float OpenThroatDmg = Boss->ModifyIncomingDamage(OutpostBossRules::BroodThroatCorePart, 100.f, FVector::ForwardVector);
	const float LegDmg = Boss->ModifyIncomingDamage(5, 100.f, FVector::ForwardVector);
	TestTrue(FString::Printf(TEXT("Closed throat (%.1f) is much weaker than open throat (%.1f)"), ClosedThroatDmg, OpenThroatDmg),
		OpenThroatDmg > ClosedThroatDmg * 1.5f && OpenThroatDmg > LegDmg * 2.0f);
	Boss->SetThroatWindowForTest(false);

	// 2. Breaking Left Scythe (Part 2, 1750 HP) visibly narrows & slows subsequent brood_claw_swipe telegraphs.
	const uint32 BeforeBreakId = Boss->TriggerBroodAttackForTest(TEXT("brood_claw_swipe"), FVector::ForwardVector);
	const UOutpostAttackSubsystem::FActiveAttack* BeforeAtk = AttackSys->GetActiveAttacks().FindByPredicate(
		[BeforeBreakId](const UOutpostAttackSubsystem::FActiveAttack& E) { return E.Data.AttackId == BeforeBreakId; });
	const float WidthBefore = BeforeAtk ? BeforeAtk->Data.HalfWidth : 0.f;
	const double WarnBefore = BeforeAtk ? (BeforeAtk->Data.ImpactServerTime - BeforeAtk->Data.StartServerTime) : 0.0;

	TestFalse(TEXT("Left scythe starts intact"), Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart));
	Brood->ApplyHit(OutpostBossRules::BroodScytheLeftPart, 1300.f, FVector::ForwardVector, 0.f);
	TestTrue(TEXT("Left scythe breaks after taking >= 1750 adjusted damage"), Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart));
	TestTrue(TEXT("Breaking a scythe briefly opens the throat punish window"), Boss->IsThroatWindowOpen());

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

	// 2b. Breaking Egg Abdomen (Part 4) slows egg hatching & lowers cluster supply (restored check).
	int32 IntactClusters = 0, BrokenClusters = 0, IntactHatchlings = 0, BrokenHatchlings = 0;
	float IntactEggHp = 0.f, BrokenEggHp = 0.f, IntactHatchSec = 0.f, BrokenHatchSec = 0.f;
	OutpostBossRules::ComputeBroodEggSupply(6, false, IntactClusters, IntactEggHp, IntactHatchSec, IntactHatchlings);
	OutpostBossRules::ComputeBroodEggSupply(6, true, BrokenClusters, BrokenEggHp, BrokenHatchSec, BrokenHatchlings);
	TestTrue(TEXT("Breaking abdomen reduces 6-player egg clusters"), BrokenClusters < IntactClusters);
	TestTrue(TEXT("Breaking abdomen increases hatch timer"), BrokenHatchSec > IntactHatchSec + 3.f);

	int32 SoloClusters = 0, SoloHatch = 0;
	float SoloEggHp = 0.f, SoloSec = 0.f;
	OutpostBossRules::ComputeBroodEggSupply(1, false, SoloClusters, SoloEggHp, SoloSec, SoloHatch);
	TestTrue(TEXT("Solo egg supply is strictly lighter than 6-player supply"),
		SoloClusters < IntactClusters && SoloEggHp < IntactEggHp && SoloHatch < IntactHatchlings);

	// 3. Finding 4: Dead eggs and dead hatchlings are cleanly destroyed after the short cleanup delay!
	const int32 Spawned1 = Boss->ForceSpawnBroodEggsForTest(1);
	TestEqual(TEXT("Solo spawns 1 egg cluster"), Spawned1, 1);

	TWeakObjectPtr<AOutpostEnemy> ShotEgg;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (*It != Brood && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodEgg")))
		{
			ShotEgg = *It;
			It->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f);
		}
	}
	TestTrue(TEXT("Egg shot dead"), ShotEgg.IsValid() && !ShotEgg->IsAlive());
	Boss->TickBroodEggsAtTimeForTest(25.0);
	TestEqual(TEXT("Destroyed egg counted as destroyed"), Boss->GetDestroyedEggCount(), 1);
	TestEqual(TEXT("Destroyed egg spawns ZERO hatchlings"), Boss->GetHatchedEggCount(), 0);
	Boss->TickBroodEggsAtTimeForTest(28.5);
	TestFalse(TEXT("Dead egg actor was automatically destroyed after cleanup delay (Finding 4)"), ShotEgg.IsValid());

	// Spawn a second egg, let it hatch, kill the hatchling, and verify the dead hatchling is also cleaned up!
	Boss->ForceSpawnBroodEggsForTest(1);
	Boss->TickBroodEggsAtTimeForTest(45.0);
	TestEqual(TEXT("Unattended egg hatched after time limit"), Boss->GetHatchedEggCount(), 1);

	TWeakObjectPtr<AOutpostEnemy> Hatchling;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (*It != Brood && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodHatchling")))
		{
			Hatchling = *It;
			It->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f);
		}
	}
	TestTrue(TEXT("Hatchling spawned and killed"), Hatchling.IsValid() && !Hatchling->IsAlive());
	Boss->TickBroodEggsAtTimeForTest(50.0);
	Boss->TickBroodEggsAtTimeForTest(53.5);
	TestFalse(TEXT("Dead hatchling actor was automatically destroyed after cleanup delay (Finding 4)"), Hatchling.IsValid());

	// 3b. C7: Hard-enforce MaxActiveBroodHatchlings (<= 8) even under repeated 6-player egg hatching!
	for (int32 Wave = 0; Wave < 4; ++Wave)
	{
		Boss->ForceSpawnBroodEggsForTest(6);
		Boss->TickBroodEggsAtTimeForTest(80.0 + Wave * 20.0);
	}
	TestTrue(FString::Printf(TEXT("Living Brood Mother hatchlings NEVER exceed 8 (got %d) (C7)"), Boss->GetLivingAddCount()),
		Boss->GetLivingAddCount() <= OutpostBossRules::MaxActiveBroodHatchlings && Boss->GetLivingAddCount() >= 6);

	// 4. Finding 11: Unified burst-damage cap (Scream 48 + 5 simultaneous bites 5*12 = 108 -> capped strictly at 60 in 1.5 s!).
	TArray<OutpostAttackRules::FRecentDamageEntry> CapHistory;
	float TotalApplied = 0.f;
	TotalApplied += OutpostAttackRules::ApplyRollingDamageCap(CapHistory, 10.0, 48.f); // Scream
	for (int32 Bite = 0; Bite < 5; ++Bite)
	{
		TotalApplied += OutpostAttackRules::ApplyRollingDamageCap(CapHistory, 10.0 + Bite * 0.1, 12.f);
	}
	TestTrue(FString::Printf(TEXT("Scream (48) + 5 bites (60) capped strictly to <= 60 within 1.5 s (got %.1f) (Finding 11)"), TotalApplied),
		FMath::IsNearlyEqual(TotalApplied, OutpostAttackRules::MaxDamagePerWindow, 0.01f));

	// After 1.6 s passes, fresh damage budget is available again.
	const float AfterWindow = OutpostAttackRules::ApplyRollingDamageCap(CapHistory, 11.7, 20.f);
	TestTrue(TEXT("Damage budget recovers cleanly after 1.5 s window"), FMath::IsNearlyEqual(AfterWindow, 20.f, 0.01f));

	// Live ScreamWindup flag lets nearby hatchlings hold back during Scream!
	Boss->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector);
	TestTrue(TEXT("IsAnyBroodScreamActiveNear returns true during ScreamWindup (Finding 11)"),
		UOutpostBossComponent::IsAnyBroodScreamActiveNear(Harness.World, Brood->GetActorLocation()));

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

	// Set up REAL QuestSubsystem on h8_down_into_nest + REAL AOutpostLift + REAL AOutpostCharacter!
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Harness.World);
	AOutpostLift* Lift = AOutpostLift::SpawnGroupLift(Harness.World, 0);
	FActorSpawnParameters CharParams;
	CharParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 1200.f, -2500.f), FRotator::ZeroRotator, CharParams);
	if (!TestNotNull(TEXT("QuestSubsystem available"), QuestSys)
		|| !TestNotNull(TEXT("Real Lift spawned"), Lift)
		|| !TestNotNull(TEXT("Real player spawned"), Player))
	{
		return false;
	}

	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);
	QuestSys->RegisterOrRestorePlayer(Key, 0);
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave (spawns BroodMother)"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Quest H8 spawned BroodMother"), Brood)
		|| !TestNotNull(TEXT("BroodMother has BossComponent"), Boss))
	{
		return false;
	}
	const FOutpostBossDef* Def = Boss->GetBossDef();

	// 1. Finding 9: With all 3 phases active in data, each HP band unambiguously picks its own phase!
	FOutpostBossDef AllThreeActive = *Def;
	AllThreeActive.Phases[0].Active = true;
	AllThreeActive.Phases[1].Active = true;
	AllThreeActive.Phases[2].Active = true;
	const FOutpostBossPhaseDef* P1 = OutpostBossRules::SelectActivePhase(AllThreeActive, 0.90f);
	const FOutpostBossPhaseDef* P2 = OutpostBossRules::SelectActivePhase(AllThreeActive, 0.50f);
	const FOutpostBossPhaseDef* P3 = OutpostBossRules::SelectActivePhase(AllThreeActive, 0.20f);
	TestTrue(TEXT("90% HP selects Phase 1 (Finding 9)"), P1 && P1->PhaseNumber == 1);
	TestTrue(TEXT("50% HP selects Phase 2 (Finding 9)"), P2 && P2->PhaseNumber == 2);
	TestTrue(TEXT("20% HP selects Phase 3 (Finding 9)"), P3 && P3->PhaseNumber == 3);

	// 2. Solo vs 6-player HP & egg scaling.
	const float SoloHp = OutpostBossRules::ComputeScaledBossHealth(Def->MinBossBaseHealth, Def->ScaleHpPerExtraPlayer, 1, Def->MaxScaledPlayers);
	const float SixPlayerHp = OutpostBossRules::ComputeScaledBossHealth(Def->MinBossBaseHealth, Def->ScaleHpPerExtraPlayer, 6, Def->MaxScaledPlayers);
	TestTrue(TEXT("6-player HP scales smoothly above solo HP"), SixPlayerHp > SoloHp * 2.5f);

	// 3. Finding 7: Lethal blow starts replicated CeilingFall; Quest H8 & Lift stay LOCKED until real floor impact!
	Brood->RecordDamageContributor(Player);
	const bool bImmediateKill = Brood->ApplyHit(0, Brood->GetMaxHealth() + 500.f, FVector::ForwardVector, 0.f, Player);
	QuestSys->Tick(0.1f);
	TestFalse(TEXT("Lethal hit starts CeilingFall instead of completing victory in mid-air (Finding 7)"), bImmediateKill);
	TestTrue(TEXT("BroodMother stays alive during plunge until floor impact (Finding 7)"), Brood->IsAlive());
	TestEqual(TEXT("Action is CeilingFall during plunge"),
		static_cast<int32>(Boss->GetBossAction()), static_cast<int32>(EOutpostBossAction::CeilingFall));
	TestFalse(TEXT("Quest H8 NOT completed while still falling (Finding 7)"),
		QuestSys->IsQuestCompletedForPlayer(Key, TEXT("h8_down_into_nest")));
	TestFalse(TEXT("Lift still LOCKED while still falling (Finding 7)"), Lift->IsBossDead());

	// Step time-coupled AS_Mater_Drop descent until exact impact at 1.933 s (45 * 0.05 = 2.25 s).
	const float HeightBeforeFall = Brood->GetActorLocation().Z;
	for (int32 Step = 0; Step < 45 && !Brood->IsStateDead(); ++Step)
	{
		Boss->StepCeilingFallForTest(0.05f);
	}
	QuestSys->Tick(0.1f);

	TestTrue(TEXT("BroodMother died EXACTLY on cave floor impact (Finding 7)"), Brood->IsStateDead());
	const FTransform ExpectedLanded = OutpostBossRules::GetBroodLandedWorldTransform(*Def);
	TestTrue(TEXT("BroodMother physically dropped along Mater.json world matrices onto (-2905, 1800, -2600) facing -X"),
		Brood->GetActorLocation().Z < HeightBeforeFall - 600.f
		&& FVector::Dist(Brood->GetActorLocation(), ExpectedLanded.GetLocation()) <= 15.f
		&& FVector::DotProduct(Brood->GetActorForwardVector().GetSafeNormal2D(), FVector(-1.f, 0.f, 0.f)) >= 0.99f);
	TestTrue(TEXT("Quest H8 completed cleanly on floor impact (Finding 7)"),
		QuestSys->IsQuestCompletedForPlayer(Key, TEXT("h8_down_into_nest")));
	TestTrue(TEXT("Real Lift unlocked cleanly on floor impact (Finding 7)"), Lift->IsBossDead());

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossFightDurationBalanceTest,
	"Outpost.Boss.FightDurationBalance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossFightDurationBalanceTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const FOutpostBossDef* PorterDef = Data ? Data->FindBossById(TEXT("porter")) : nullptr;
	const FOutpostBossDef* BroodDef = Data ? Data->FindBossById(TEXT("broodmother")) : nullptr;
	if (!TestNotNull(TEXT("Data loaded"), Data)
		|| !TestNotNull(TEXT("Porter def loaded"), PorterDef)
		|| !TestNotNull(TEXT("BroodMother def loaded"), BroodDef))
	{
		return false;
	}

	const FOutpostWeaponDef* AssaultRifle = Data->Weapons().FindByPredicate([](const FOutpostWeaponDef& W) { return W.Id == TEXT("assault_rifle"); });
	const FOutpostWeaponDef* Patience = Data->Weapons().FindByPredicate([](const FOutpostWeaponDef& W) { return W.Id == TEXT("patience"); });
	if (!TestNotNull(TEXT("assault_rifle loaded from weapons.json"), AssaultRifle)
		|| !TestNotNull(TEXT("patience loaded from weapons.json"), Patience))
	{
		return false;
	}

	// B: Real shot-by-shot combat simulation using the EXACT game damage function
	// (ServerShoot: Weapon.Damage * (Enemy->IsWeakspot(Part) ? Weapon.WeakspotMultiplier : 1.f) -> Enemy->ApplyHit),
	// real weapon cadence (ShotInterval()), magazine capacity, reload time and periodic open weakspot windows!
	auto SimulatePorterFightSeconds = [&](const FOutpostWeaponDef& Weapon, float HitRate, float Uptime, float WeakspotSkill) -> float
	{
		AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 120.f));
		UOutpostBossComponent* Boss = Porter ? Porter->GetBossComponent() : nullptr;
		if (!Porter || !Boss)
		{
			return -1.f;
		}
		Porter->SetActorRotation(FRotator::ZeroRotator);
		const float Interval = Weapon.ShotInterval();
		const int32 MagSize = FMath::Max(1, Weapon.Magazine);
		const float ReloadSec = FMath::Max(0.1f, Weapon.ReloadSeconds);
		const float StunDur = PorterDef->Phases[0].StuckDurationSeconds;
		const float CycleSec = PorterDef->Phases[0].ChargeCooldownSeconds + PorterDef->Phases[0].ChargeWarningSeconds + 1.5f + StunDur;
		const float NonStunSec = CycleSec - StunDur;

		float Time = 0.f;
		constexpr float Dt = 0.05f;
		int32 InMag = MagSize;
		float NextShot = 0.f;
		float ReloadUntil = -1.f;
		int32 ShotIdx = 0;
		bool bCurrentlyStuck = false;

		while (Porter->IsAlive() && Time < 600.f)
		{
			const float CycleT = FMath::Fmod(Time, CycleSec);
			const bool bWantStuck = CycleT >= NonStunSec;
			if (bWantStuck && !bCurrentlyStuck)
			{
				const FVector PillarLoc = PorterDef->Pillars[(static_cast<int32>(Time / CycleSec)) % PorterDef->Pillars.Num()].ToVector();
				Porter->SetActorLocation(FVector(PillarLoc.X - 380.f, PillarLoc.Y, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
				Boss->ForceStartChargeForTest(FVector(1.f, 0.f, 0.f));
				for (int32 Step = 0; Step < 25 && Boss->GetBossAction() == EOutpostBossAction::Charging; ++Step)
				{
					Boss->ServerTickBoss(0.05f);
				}
				bCurrentlyStuck = Boss->IsStuckInPillar();
			}
			else if (!bWantStuck && bCurrentlyStuck)
			{
				// Exit real StuckInPillar action state cleanly without resetting HP so unstuck multipliers apply!
				Boss->EndPillarStunForTest();
				Porter->SetActorRotation(FRotator::ZeroRotator);
				bCurrentlyStuck = false;
			}

			const bool bCanShoot = bCurrentlyStuck
				? ((CycleT - NonStunSec) < StunDur * 0.85f)
				: ((CycleT / FMath::Max(1.f, NonStunSec)) < Uptime * 0.70f);

			if (ReloadUntil >= 0.f)
			{
				if (Time >= ReloadUntil)
				{
					InMag = MagSize;
					ReloadUntil = -1.f;
				}
			}
			else if (bCanShoot && Time >= NextShot)
			{
				NextShot = Time + Interval;
				InMag--;
				ShotIdx++;
				if (((ShotIdx * 37) % 100) < FMath::RoundToInt(HitRate * 100.f))
				{
					const int32 Roll = (ShotIdx * 53) % 100;
					const FVector BossFwd = Porter->GetActorForwardVector().GetSafeNormal2D();
					int32 Part = 0;
					FVector ShotDir = BossFwd; // traveling along BossFwd = from behind
					if (bCurrentlyStuck)
					{
						Part = (Roll < FMath::RoundToInt(WeakspotSkill * 100.f)) ? 9 : 0;
						ShotDir = BossFwd;
					}
					else
					{
						if (Roll < FMath::RoundToInt(WeakspotSkill * 25.f))
						{
							Part = 9;
							ShotDir = BossFwd;
						}
						else if (Roll < 70)
						{
							Part = 0;
							ShotDir = FVector(-BossFwd.Y, BossFwd.X, 0.f); // flank shot
						}
						else
						{
							Part = 10;
							ShotDir = -BossFwd; // front gate shot
						}
					}
					// Exact ServerShoot damage formula -> real Enemy->ApplyHit!
					const float WeaponDmg = Weapon.Damage * (Porter->IsWeakspot(Part) ? Weapon.WeakspotMultiplier : 1.f);
					Porter->ApplyHit(Part, WeaponDmg, ShotDir, 0.f);
				}
				if (InMag <= 0)
				{
					ReloadUntil = Time + ReloadSec;
				}
			}
			Time += Dt;
		}
		Porter->Destroy();
		return Time;
	};

	auto SimulateBroodFightSeconds = [&](const FOutpostWeaponDef& Weapon, float HitRate, float Uptime, float WeakspotSkill) -> float
	{
		AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
		UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
		if (!Brood || !Boss)
		{
			return -1.f;
		}
		const float Interval = Weapon.ShotInterval();
		const int32 MagSize = FMath::Max(1, Weapon.Magazine);
		const float ReloadSec = FMath::Max(0.1f, Weapon.ReloadSeconds);

		float Time = 0.f;
		constexpr float Dt = 0.05f;
		int32 InMag = MagSize;
		float NextShot = 0.f;
		float ReloadUntil = -1.f;
		float PartBreakWindowUntil = -1.f;
		int32 ShotIdx = 0;

		while (Brood->IsAlive() && !Boss->IsFallingToDeath() && Time < 600.f)
		{
			const bool bCanShoot = FMath::Fmod(Time, 10.f) < (10.f * Uptime);
			const bool bScheduledOpen = (FMath::Fmod(Time, 11.5f) < 4.5f) || (FMath::Fmod(Time, 18.f) < 3.0f);
			const bool bWindowOpen = bScheduledOpen || (Time < PartBreakWindowUntil);
			if (Boss->IsThroatWindowOpen() != bWindowOpen)
			{
				Boss->SetThroatWindowForTest(bWindowOpen);
			}

			if (ReloadUntil >= 0.f)
			{
				if (Time >= ReloadUntil)
				{
					InMag = MagSize;
					ReloadUntil = -1.f;
				}
			}
			else if (bCanShoot && Time >= NextShot)
			{
				NextShot = Time + Interval;
				InMag--;
				ShotIdx++;
				if (((ShotIdx * 37) % 100) < FMath::RoundToInt(HitRate * 100.f))
				{
					const int32 Roll = (ShotIdx * 53) % 100;
					int32 Part = 0;
					if (Boss->IsThroatWindowOpen() && Roll < FMath::RoundToInt(WeakspotSkill * 100.f))
					{
						Part = OutpostBossRules::BroodThroatCorePart;
					}
					else if (!Boss->IsBossPartBroken(OutpostBossRules::BroodAbdomenPart) && Roll < FMath::RoundToInt(WeakspotSkill * 80.f))
					{
						Part = OutpostBossRules::BroodAbdomenPart;
					}
					else if (!Boss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart) && Roll < 70)
					{
						Part = OutpostBossRules::BroodScytheLeftPart;
					}
					else if (!Boss->IsBossPartBroken(OutpostBossRules::BroodScytheRightPart) && Roll < 70)
					{
						Part = OutpostBossRules::BroodScytheRightPart;
					}
					else
					{
						Part = 0; // thorax
					}
					const uint16 BrokenBefore = Boss->GetBrokenBossParts();
					// Exact ServerShoot damage formula -> real Enemy->ApplyHit!
					const float WeaponDmg = Weapon.Damage * (Brood->IsWeakspot(Part) ? Weapon.WeakspotMultiplier : 1.f);
					Brood->ApplyHit(Part, WeaponDmg, FVector::ForwardVector, 0.f);
					if (Boss->GetBrokenBossParts() != BrokenBefore)
					{
						PartBreakWindowUntil = FMath::Max(PartBreakWindowUntil, Time + 3.5f);
					}
				}
				if (InMag <= 0)
				{
					ReloadUntil = Time + ReloadSec;
				}
			}
			Time += Dt;
		}
		Brood->Destroy();
		return Time;
	};

	// Porter (Patience is NOT unlocked yet at Porter -> assault_rifle only!).
	const float PorterGoodSec = SimulatePorterFightSeconds(*AssaultRifle, 0.50f, 0.50f, 0.80f);
	const float PorterWeakSec = SimulatePorterFightSeconds(*AssaultRifle, 0.35f, 0.45f, 0.40f);

	// Brood Mother (assault_rifle + Patience; weak player MUST clear in <= 4.5 min = 270 s!).
	const float BroodGoodArSec = SimulateBroodFightSeconds(*AssaultRifle, 0.50f, 0.50f, 0.80f);
	const float BroodGoodPatienceSec = SimulateBroodFightSeconds(*Patience, 0.50f, 0.50f, 0.80f);
	const float BroodWeakArSec = SimulateBroodFightSeconds(*AssaultRifle, 0.42f, 0.52f, 0.30f);
	const float BroodWeakPatienceSec = SimulateBroodFightSeconds(*Patience, 0.40f, 0.50f, 0.25f);

	AddInfo(FString::Printf(TEXT("Real-sim Porter (7000 HP, AR): Good=%.1fs (%.2f min) | Weak=%.1fs (%.2f min)"),
		PorterGoodSec, PorterGoodSec / 60.f, PorterWeakSec, PorterWeakSec / 60.f));
	AddInfo(FString::Printf(TEXT("Real-sim BroodMother (15500 HP): Good(AR)=%.1fs (%.2f min) | Good(Patience)=%.1fs (%.2f min) | Weak(AR)=%.1fs (%.2f min) | Weak(Patience)=%.1fs (%.2f min)"),
		BroodGoodArSec, BroodGoodArSec / 60.f, BroodGoodPatienceSec, BroodGoodPatienceSec / 60.f,
		BroodWeakArSec, BroodWeakArSec / 60.f, BroodWeakPatienceSec, BroodWeakPatienceSec / 60.f));

	TestTrue(FString::Printf(TEXT("Porter good-player solo (AR) lands near ~2 min [90..150s] (got %.1fs)"), PorterGoodSec),
		PorterGoodSec >= 90.f && PorterGoodSec <= 150.f);
	TestTrue(FString::Printf(TEXT("Porter weak-player solo (AR) is slower than good player and clearable [140..270s] (got %.1fs)"), PorterWeakSec),
		PorterWeakSec > PorterGoodSec && PorterWeakSec <= 270.f);

	TestTrue(FString::Printf(TEXT("BroodMother good-player solo (AR) lands near ~3 min [155..220s] (got %.1fs)"), BroodGoodArSec),
		BroodGoodArSec >= 155.f && BroodGoodArSec <= 220.f);
	TestTrue(FString::Printf(TEXT("BroodMother good-player solo (Patience) stays in [125..190s] (got %.1fs)"), BroodGoodPatienceSec),
		BroodGoodPatienceSec >= 125.f && BroodGoodPatienceSec <= 190.f);
	TestTrue(FString::Printf(TEXT("BroodMother weak-player solo (AR) clears in <= 4.5 min (<= 270s, got %.1fs)"), BroodWeakArSec),
		BroodWeakArSec > BroodGoodArSec && BroodWeakArSec <= 270.f);
	TestTrue(FString::Printf(TEXT("BroodMother weak-player solo (Patience) clears in <= 4.5 min (<= 270s, got %.1fs)"), BroodWeakPatienceSec),
		BroodWeakPatienceSec > BroodGoodPatienceSec && BroodWeakPatienceSec <= 270.f);

	// Ammo supply verification: all weapons either carry unlimited reserve (-1) or boss arenas expose rim ammo supply spots.
	for (const FOutpostWeaponDef& W : Data->Weapons())
	{
		TestTrue(FString::Printf(TEXT("Weapon '%s' has sufficient ammo supply (reserve=-1 or cave/hall supply spots)"), *W.Id),
			W.Reserve < 0 || (BroodDef->AmmoSupplySpots.Num() >= 3 && PorterDef->AmmoSupplySpots.Num() >= 2));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossI6bDownedRestartAndDroneIgnoreTest,
	"Outpost.Boss.I6bDownedRestartAndDroneIgnore",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossI6bDownedRestartAndDroneIgnoreTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Boss test world created"), Harness.Create()))
	{
		return false;
	}
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Harness.World);
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Harness.World);
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	if (!TestNotNull(TEXT("QuestSubsystem available"), QuestSys)
		|| !TestNotNull(TEXT("AttackSubsystem available"), AttackSys)
		|| !TestNotNull(TEXT("OutpostData available"), Data))
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1. Solo downed at Brood Mother with active Quest H8:
	//    Boss restarts cleanly (HP, phase 1, broken parts restored, eggs/adds cleared, pending attacks cancelled)
	//    WITHOUT losing any quest progress!
	AOutpostCharacter* SoloPlayer = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 1200.f, -2500.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Solo player spawned"), SoloPlayer))
	{
		return false;
	}
	const FString SoloKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(SoloPlayer);
	QuestSys->RegisterOrRestorePlayer(SoloKey, 0);
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), SoloKey, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(SoloKey));
	TestTrue(TEXT("Complete h8_reach_cave (spawns BroodMother)"), QuestSys->CompleteCurrentObjectiveForPlayer(SoloKey));

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	UOutpostBossComponent* BroodBoss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("BroodMother spawned"), BroodBoss))
	{
		return false;
	}
	const float BroodSoloMaxHp = Brood->GetMaxHealth();
	BroodBoss->ServerTickBoss(0.05f);
	TestTrue(TEXT("BroodMother engaged with standing solo player"), BroodBoss->IsEncounterEngaged());

	// Deal heavy mid-fight state: damage boss, break left scythe, spawn eggs, hatch adds, trigger pending Scream.
	Brood->ApplyHit(OutpostBossRules::BroodScytheLeftPart, 1500.f, FVector::ForwardVector, 0.f, SoloPlayer);
	BroodBoss->ForceSpawnBroodEggsForTest(1);
	BroodBoss->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector);
	TestTrue(TEXT("Mid-fight state dirty before player goes down"),
		Brood->GetHealth() < BroodSoloMaxHp
		&& BroodBoss->IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart)
		&& BroodBoss->GetActiveEggCount() > 0
		&& !AttackSys->GetActiveAttacks().IsEmpty());

	// Mark solo player downed (I6b lying state) AND spawn a Rescue Drone hovering right at the cave entrance.
	SoloPlayer->Tags.Add(OutpostEnemyRules::DownedPlayerTag);
	AOutpostCharacter* RescueDrone = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 400.f, -2450.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Rescue drone actor spawned"), RescueDrone))
	{
		RescueDrone->Tags.Add(OutpostEnemyRules::RescueDroneTag);
	}
	TestTrue(TEXT("Rescue drone is strictly ignored by enemies & bosses (I6b)"),
		UOutpostBossComponent::IsActorIgnoredByEnemies(RescueDrone));

	BroodBoss->ServerTickBoss(0.05f);
	TestFalse(TEXT("BroodMother cleanly restarted when solo player went down (even with Rescue Drone nearby)"),
		BroodBoss->IsEncounterEngaged());
	TestTrue(TEXT("BroodMother HP restored to full solo max"), FMath::IsNearlyEqual(Brood->GetHealth(), BroodSoloMaxHp, 1.f));
	TestEqual(TEXT("BroodMother Phase reset to 1"), static_cast<int32>(BroodBoss->GetBossState().ActivePhaseNumber), 1);
	TestEqual(TEXT("BroodMother broken parts fully restored"), static_cast<int32>(BroodBoss->GetBrokenBossParts()), 0);
	TestEqual(TEXT("BroodMother active eggs cleared"), BroodBoss->GetActiveEggCount(), 0);
	TestEqual(TEXT("BroodMother adds cleared"), BroodBoss->GetTotalSpawnedAdds(), 0);
	TestEqual(TEXT("BroodMother pending attacks cancelled"), AttackSys->GetActiveAttacks().Num(), 0);
	TestTrue(TEXT("Quest H8 remains ACTIVE with ZERO quest progress lost after boss restart (I6b)"),
		QuestSys->IsQuestActiveForPlayer(SoloKey, TEXT("h8_down_into_nest"))
		&& !QuestSys->IsQuestCompletedForPlayer(SoloKey, TEXT("h8_down_into_nest")));

	// Hovering Rescue Drone inside the cave MUST NEVER re-engage the boss!
	RescueDrone->SetActorLocation(FVector(-2200.f, 1600.f, -2450.f), false, nullptr, ETeleportType::TeleportPhysics);
	BroodBoss->ServerTickBoss(0.05f);
	TestFalse(TEXT("Rescue Drone inside cave NEVER re-engages BroodMother (I6b)"), BroodBoss->IsEncounterEngaged());

	// 2. Group of 2 at The Porter: 1 downed + 1 standing -> boss keeps fighting; BOTH downed -> boss restarts!
	SoloPlayer->Destroy();
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5400.f, 0.f, 120.f));
	UOutpostBossComponent* PorterBoss = Porter ? Porter->GetBossComponent() : nullptr;
	AOutpostCharacter* AllyA = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-4600.f, -150.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostCharacter* AllyB = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-4600.f, 150.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Porter spawned"), PorterBoss)
		|| !TestNotNull(TEXT("AllyA spawned"), AllyA)
		|| !TestNotNull(TEXT("AllyB spawned"), AllyB))
	{
		return false;
	}
	PorterBoss->ServerTickBoss(0.05f);
	TestTrue(TEXT("Porter engaged with 2-player group"), PorterBoss->IsEncounterEngaged());
	Porter->ApplyHit(9, 400.f, Porter->GetActorForwardVector(), 0.f, AllyA);

	// AllyA goes down while AllyB is still standing: Porter MUST NOT reset yet!
	AllyA->Tags.Add(OutpostEnemyRules::DownedPlayerTag);
	PorterBoss->ServerTickBoss(0.05f);
	TestTrue(TEXT("Porter stays engaged when 1 of 2 players is downed (ally can still revive) (I6b)"),
		PorterBoss->IsEncounterEngaged());

	// Now AllyB ALSO goes down (all players downed): Porter MUST restart immediately!
	AllyB->Tags.Add(OutpostEnemyRules::DownedPlayerTag);
	PorterBoss->ServerTickBoss(0.05f);
	TestFalse(TEXT("Porter cleanly restarted once ALL players in arena are downed (I6b)"),
		PorterBoss->IsEncounterEngaged());
	TestTrue(TEXT("Porter HP fully restored after full party down"),
		FMath::IsNearlyEqual(Porter->GetHealth(), Porter->GetMaxHealth(), 1.f));

	// 3. Regular enemy ignores Rescue Drone completely (never targets or claims it).
	const int32 RunnerIdx = Data->FindEnemyIndex(TEXT("runner"));
	AOutpostEnemy* Runner = Harness.World->SpawnActor<AOutpostEnemy>(FVector(1000.f, 1000.f, 120.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Regular runner spawned"), Runner) && TestTrue(TEXT("Runner def valid"), RunnerIdx != INDEX_NONE))
	{
		Runner->Activate(RunnerIdx, FVector(1000.f, 1000.f, 120.f));
		RescueDrone->SetActorLocation(FVector(1180.f, 1000.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
		Runner->Tick(0.05f);
		TestNull(TEXT("Regular runner completely ignores Rescue Drone right next to it (I6b)"), Runner->GetClaimedTarget());
		TestFalse(TEXT("Regular runner is not alerted by Rescue Drone"), Runner->IsAwake());
	}

	// 4. Direct server hook for Programmierung (A6): arena-scoped reset NEVER touches the other boss arena
	//    and NEVER resets a Brood Mother already in CeilingFall!
	AllyA->Tags.Remove(OutpostEnemyRules::DownedPlayerTag);
	PorterBoss->ServerTickBoss(0.05f);
	TestTrue(TEXT("Porter re-engaged with standing AllyA"), PorterBoss->IsEncounterEngaged());

	// Also re-engage BroodMother in her cave (Z=-2600, 3000 cm 2D away from Porter at Z=0).
	AOutpostCharacter* CavePlayer = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 1200.f, -2500.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("CavePlayer spawned for arena-isolation check"), CavePlayer))
	{
		BroodBoss->ServerTickBoss(0.05f);
		TestTrue(TEXT("BroodMother engaged simultaneously with Porter"), BroodBoss->IsEncounterEngaged());

		// Resetting the cave arena MUST restart ONLY BroodMother and MUST leave Porter untouched (A6)!
		const int32 CaveResets = UOutpostBossComponent::NotifyAllPlayersDownedInBossArena(Harness.World, FVector(-2200.f, 1800.f, -2600.f));
		TestEqual(TEXT("Cave arena reset hits strictly 1 boss (BroodMother) (A6)"), CaveResets, 1);
		TestFalse(TEXT("BroodMother disengaged after cave arena reset"), BroodBoss->IsEncounterEngaged());
		TestTrue(TEXT("Porter in separate hall (Z=0) remains UNTOUCHED by cave reset (A6)"), PorterBoss->IsEncounterEngaged());

		// Re-engage BroodMother and put her into CeilingFall -> NEITHER arena hook NOR global reset may revive her (A6)!
		BroodBoss->ServerTickBoss(0.05f);
		Brood->ApplyHit(0, Brood->GetMaxHealth() + 500.f, FVector::ForwardVector, 0.f, CavePlayer);
		TestTrue(TEXT("BroodMother is now falling to death (CeilingFall)"), BroodBoss->IsFallingToDeath());
		const int32 FallingArenaResets = UOutpostBossComponent::NotifyAllPlayersDownedInBossArena(Harness.World, FVector(-2200.f, 1800.f, -2600.f));
		TestEqual(TEXT("NotifyAllPlayersDownedInBossArena ignores falling BroodMother (A6)"), FallingArenaResets, 0);
		TestTrue(TEXT("Falling BroodMother stays in CeilingFall after arena reset call"), BroodBoss->IsFallingToDeath());

		const int32 GlobalResets = UOutpostBossComponent::ResetAllEngagedBosses(Harness.World);
		TestEqual(TEXT("ResetAllEngagedBosses resets Porter (1) but skips falling BroodMother (A6)"), GlobalResets, 1);
		TestFalse(TEXT("Porter disengaged after global reset"), PorterBoss->IsEncounterEngaged());
		TestTrue(TEXT("Falling BroodMother stays in CeilingFall after global reset (A6)"), BroodBoss->IsFallingToDeath());
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossBroodReleaseEventResetReloadLateJoinTest,
	"Outpost.Boss.BroodReleaseEventResetReloadAndLateJoin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossBroodReleaseEventResetReloadLateJoinTest::RunTest(const FString& Parameters)
{
	// 1. Live victory: 0.4 s invulnerable shudder -> h8_brood_release fires ONCE -> ring breaks collision-free ->
	//    player underneath is gently pushed out with 0 damage -> floor impact completes H8!
	FOutpostBroodReleaseNetState SavedVictoryNetState;
	{
		FBossTestWorld Harness;
		if (!TestTrue(TEXT("Victory test world created"), Harness.Create()))
		{
			return false;
		}
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Harness.World);
		AOutpostLift* Lift = AOutpostLift::SpawnGroupLift(Harness.World, 0);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Place player directly underneath Brood Mother at cave center to verify safe zero-damage pushout!
		AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 1800.f, -2500.f), FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("QuestSubsystem available"), QuestSys)
			|| !TestNotNull(TEXT("Lift spawned"), Lift)
			|| !TestNotNull(TEXT("Player spawned directly under Brood Mother"), Player))
		{
			return false;
		}

		const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);
		QuestSys->RegisterOrRestorePlayer(Key, 0);
		TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
		TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
		TestTrue(TEXT("Complete h8_reach_cave"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

		AOutpostEnemy* Brood = nullptr;
		for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
		{
			if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
			{
				Brood = *It;
				break;
			}
		}
		UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
		AOutpostBroodReleaseState* ReleaseState = AOutpostBroodReleaseState::Find(Harness.World);
		if (!TestNotNull(TEXT("BroodMother spawned"), Boss)
			|| !TestNotNull(TEXT("AOutpostBroodReleaseState created for cave ring"), ReleaseState))
		{
			return false;
		}

		// Ring starts intact with 4 strictly NoCollision pieces at ~10 m height.
		TestFalse(TEXT("h8_brood_release starts intact before victory"), ReleaseState->IsReleased());
		TestEqual(TEXT("Four cave ring pieces built"), ReleaseState->GetRingPieceMeshes().Num(), 4);
		for (const TObjectPtr<UStaticMeshComponent>& Piece : ReleaseState->GetRingPieceMeshes())
		{
			TestTrue(TEXT("Ring piece has NoCollision (Requirement 3)"),
				Piece && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}

		int32 DelegateReleaseCalls = 0;
		int32 DelegateResetCalls = 0;
		bool bLastDelegateInstant = true;
		FName LastEventName = NAME_None;
		const FDelegateHandle Handle = AOutpostBroodReleaseState::OnBroodReleaseEvent().AddLambda(
			[&](UWorld* W, FName EvName, bool bReleased, bool bInstant)
			{
				if (W == Harness.World)
				{
					LastEventName = EvName;
					bLastDelegateInstant = bInstant;
					if (bReleased) { DelegateReleaseCalls++; } else { DelegateResetCalls++; }
				}
			});

		const float HealthBeforeFall = Player->GetHealth();
		const FOutpostBossDef* BroodDef = Boss->GetBossDef();
		const FOutpostBossCeilingDropDef DropDef = OutpostBossRules::ResolveCeilingDropTimings(*BroodDef);
		TestEqual(TEXT("Drop clip name loaded from bosses.json"), DropDef.DropClipName, FString(TEXT("AS_Mater_Drop")));
		TestTrue(TEXT("Release time loaded as 0.400 s"), FMath::IsNearlyEqual(DropDef.ReleaseSeconds, 0.400f, 0.002f));
		TestTrue(TEXT("Impact time loaded as 1.933 s"), FMath::IsNearlyEqual(DropDef.ImpactSeconds, 1.933f, 0.002f));
		TestTrue(TEXT("End time loaded as 2.400 s"), FMath::IsNearlyEqual(DropDef.EndSeconds, 2.400f, 0.002f));

		// Verify all 3 cover-rock safe spots (12.5 m from cave center, 84x84x205 cm player envelope, >= 3.36 m from boss):
		// strictly outside AS_Mater_Drop footprint, clear of cover rock OBB, and NEVER displaced by pushout!
		const FVector CaveOrigin = BroodDef->GetArenaCenter();
		for (int32 r = 0; r < BroodDef->CoverRocks.Num(); ++r)
		{
			const FOutpostBossLandmarkDef& Rock = BroodDef->CoverRocks[r];
			const FVector SafeSpot = OutpostBossRules::GetCoverRockSafeSpot(*BroodDef, Rock);
			const float DistFromCenter = FVector::Dist2D(SafeSpot, CaveOrigin);
			const float BossClearance = OutpostBossRules::Distance2DToBroodImpactFootprint(DropDef, SafeSpot);
			TestTrue(FString::Printf(TEXT("Cover rock %d safe spot sits at 12.5 m from center (got %.1f cm)"), r, DistFromCenter),
				FMath::IsNearlyEqual(DistFromCenter, OutpostBossRules::BroodCoverSafeSpotRadiusCm, 5.f));
			TestFalse(FString::Printf(TEXT("Cover rock %d safe spot is strictly outside AS_Mater_Drop footprint"), r),
				OutpostBossRules::IsInsideBroodImpactFootprint(DropDef, SafeSpot, 0.f));
			TestTrue(FString::Printf(TEXT("Cover rock %d safe spot keeps >= 3.36 m clearance from boss impact (got %.1f cm)"), r, BossClearance),
				BossClearance >= OutpostBossRules::BroodCoverSafeMinBossClearanceCm);
			TestFalse(FString::Printf(TEXT("Cover rock %d safe spot clears rock OBB for 84x84 cm player"), r),
				OutpostBossRules::IsPointInsideLandmark2D(Rock, FVector2D(SafeSpot.X, SafeSpot.Y), OutpostBossRules::BroodCoverSafePlayerHalfWidthCm));
			FVector IgnoredOut = FVector::ZeroVector;
			TestFalse(FString::Printf(TEXT("Player standing at cover rock %d safe spot is NEVER pushed"), r),
				OutpostBossRules::ComputeBroodLandingSafePushout(*BroodDef, SafeSpot, IgnoredOut));
		}

		// Spawn a second player standing behind cave_rock_sw (12.5 m safe spot) to verify 0.0 cm displacement during live fall!
		const FVector SwSafeSpot = OutpostBossRules::GetCoverRockSafeSpot(*BroodDef, BroodDef->CoverRocks[1]);
		const FVector SwStartPos(SwSafeSpot.X, SwSafeSpot.Y, BroodDef->FloorZ + 100.f);
		AOutpostCharacter* CoverPlayer = Harness.World->SpawnActor<AOutpostCharacter>(SwStartPos, FRotator::ZeroRotator, Params);
		TestNotNull(TEXT("Second player spawned behind cave_rock_sw at 12.5 m safe spot"), CoverPlayer);
		const float CoverPlayerHealthBefore = CoverPlayer ? CoverPlayer->GetHealth() : 0.f;

		// Verify Mater.json world matrices (placement.ue_world_matrix + 73 drop.ue_world_matrices @ 30 Hz, transposed once):
		TestTrue(TEXT("Mater placement.ue_world_matrix loaded into bosses.json"), BroodDef->CeilingDrop.HasHangWorldMatrix());
		TestTrue(TEXT("Mater landed world matrix loaded into bosses.json"), BroodDef->CeilingDrop.HasLandedWorldMatrix());
		TestEqual(TEXT("All 73 Mater drop.ue_world_matrices loaded at 30 Hz"), BroodDef->CeilingDrop.DropWorldMatrices.Num(), 73);
		const FTransform HangXform = OutpostBossRules::GetBroodHangWorldTransform(*BroodDef);
		const FTransform LandedXform = OutpostBossRules::GetBroodLandedWorldTransform(*BroodDef);
		TestTrue(TEXT("Hanging origin matches placement.ue_world_matrix (-2884.79, 1800, -1647.58)"),
			FVector::Dist(HangXform.GetLocation(), FVector(-2884.793f, 1800.f, -1647.580f)) <= 1.f);
		TestTrue(TEXT("Landed origin matches Mater.json (-2905, 1800, -2600)"),
			FVector::Dist(LandedXform.GetLocation(), FVector(-2905.f, 1800.f, -2600.f)) <= 0.5f);
		TestTrue(TEXT("Landed facing points strictly toward -X"),
			FVector::DotProduct(LandedXform.GetUnitAxis(EAxis::X), FVector(-1.f, 0.f, 0.f)) >= 0.999f);
		TestTrue(TEXT("Spawned BroodMother starts in Hanging pose at placement.ue_world_matrix (not pulled to floor)"),
			Boss->GetBroodPose() == EOutpostBroodPose::Hanging
			&& Boss->IsBroodHangingOrDropping()
			&& Brood->GetCharacterMovement()->MovementMode == MOVE_Flying
			&& FVector::Dist(Brood->GetActorLocation(), HangXform.GetLocation()) <= 2.f);

		// Verify attack-to-Mater-clip mapping while hanging (Slash, Arc, Roots, Scream, BroodPulse).
		TestTrue(TEXT("brood_claw_swipe maps to Slash clip"),
			Boss->TriggerBroodAttackForTest(TEXT("brood_claw_swipe"), FVector(-1.f, 0.f, 0.f)) != 0
			&& Boss->GetActiveClipId() == FName(TEXT("Slash")));
		TestTrue(TEXT("brood_acid_arc maps to Arc clip"),
			Boss->TriggerBroodAttackForTest(TEXT("brood_acid_arc"), FVector(-1.f, 0.f, 0.f)) != 0
			&& Boss->GetActiveClipId() == FName(TEXT("Arc")));
		TestTrue(TEXT("brood_roots_inner maps to Roots clip"),
			Boss->TriggerBroodAttackForTest(TEXT("brood_roots_inner"), FVector(-1.f, 0.f, 0.f)) != 0
			&& Boss->GetActiveClipId() == FName(TEXT("Roots")));
		TestTrue(TEXT("brood_scream maps to Scream clip"),
			Boss->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector(-1.f, 0.f, 0.f)) != 0
			&& Boss->GetActiveClipId() == FName(TEXT("Scream")));

		Brood->RecordDamageContributor(Player);
		Brood->ApplyHit(0, Brood->GetMaxHealth() + 500.f, FVector::ForwardVector, 0.f, Player);
		TestEqual(TEXT("CeilingFall switches replicated clip to Drop"), Boss->GetActiveClipId(), FName(TEXT("Drop")));
		TestEqual(TEXT("CeilingFall sets BroodPose to Dropping"),
			static_cast<int32>(Boss->GetBroodPose()), static_cast<int32>(EOutpostBroodPose::Dropping));

		// 1a. During the 0.400 s shudder (0..0.35 s): defeated & invulnerable, NOT released, NOT falling yet, player already nudging gently outward.
		TestTrue(TEXT("BroodMother immediately invulnerable during 0.4 s shudder (Requirement 1)"), Brood->IsInvulnerable());
		TestTrue(TEXT("BroodMother in CeilingFall shudder state"), Boss->IsFallingToDeath());
		const float HangZ = Brood->GetActorLocation().Z;
		for (int32 s = 0; s < 7; ++s) // 0.35 s < 0.400 s
		{
			Boss->StepCeilingFallForTest(0.05f);
		}
		TestFalse(TEXT("h8_brood_release has NOT fired before 0.400 s shudder completes"), ReleaseState->IsReleased());
		TestEqual(TEXT("Delegate not yet fired during shudder"), DelegateReleaseCalls, 0);
		TestTrue(TEXT("BroodMother stays aloft during shudder"), FMath::IsNearlyEqual(Brood->GetActorLocation().Z, HangZ, 2.f));

		// 1b. Step to 1.90 s (31 more * 0.05 = 1.90 s total): release fired at 0.400 s, player ALREADY clear by 1.9 s, impact NOT yet reached (< 1.933 s)!
		for (int32 s = 0; s < 31; ++s)
		{
			Boss->StepCeilingFallForTest(0.05f);
		}
		TestTrue(TEXT("h8_brood_release fired at 0.400 s"), ReleaseState->IsReleased());
		TestEqual(TEXT("h8_brood_release fired STRICTLY ONCE"), ReleaseState->GetServerTriggerCount(), 1);
		TestTrue(TEXT("After 0.400 s release, victory is locked so player death cannot abort the fall (Finding 1, 28441c8)"),
			Boss->IsCeilingFallVictoryLocked() && !Brood->IsAlive());
		TestFalse(TEXT("Before 1.933 s impact, BroodMother has not yet completed deferred death"), Brood->IsStateDead());
		TestTrue(TEXT("CeilingDropStartServerTime is replicated and drives elapsed fall time on clients (Finding 2, 28441c8)"),
			Boss->GetCeilingDropStartServerTime() >= 0.0
			&& FMath::IsNearlyEqual(Boss->GetCeilingDropElapsed(Boss->GetCeilingDropStartServerTime() + 2.20), 2.20f, 0.05f));
		TestFalse(TEXT("Player is already gently pushed outside the entire AS_Mater_Drop footprint by 1.90 s"),
			OutpostBossRules::IsInsideBroodImpactFootprint(DropDef, Player->GetActorLocation(), 0.f));
		TestTrue(TEXT("Player took ZERO damage while being pushed clear"),
			FMath::IsNearlyEqual(Player->GetHealth(), HealthBeforeFall, 0.01f));

		// 1c. Step past 1.933 s (1 more 0.05 s step -> 1.95 s >= 1.933 s): impact, sound & quest victory land together!
		Boss->StepCeilingFallForTest(0.05f);
		QuestSys->Tick(0.1f);

		TestEqual(TEXT("Delegate fired strictly once with h8_brood_release"), DelegateReleaseCalls, 1);
		TestEqual(TEXT("Event name is h8_brood_release"), LastEventName, OutpostBossRules::BroodReleaseWorldEventName);
		TestFalse(TEXT("Live victory triggers animated release (bInstant == false)"), bLastDelegateInstant);
		TestFalse(TEXT("BroodMother completed death EXACTLY at 1.933 s impact"), Brood->IsAlive());
		TestTrue(TEXT("Quest H8 completed on impact"), QuestSys->IsQuestCompletedForPlayer(Key, TEXT("h8_down_into_nest")));
		TestTrue(TEXT("Lift unlocked on impact"), Lift->IsBossDead());
		TestTrue(TEXT("Player still at full pre-fall HP after impact (Requirement 3)"),
			FMath::IsNearlyEqual(Player->GetHealth(), HealthBeforeFall, 0.01f));
		if (CoverPlayer)
		{
			TestTrue(TEXT("Player standing behind cover rock (12.5 m) was NOT displaced at all during live fall"),
				FVector::Dist2D(CoverPlayer->GetActorLocation(), SwStartPos) < 0.5f);
			TestTrue(TEXT("Player standing behind cover rock took ZERO damage"),
				FMath::IsNearlyEqual(CoverPlayer->GetHealth(), CoverPlayerHealthBefore, 0.01f));
		}
		for (const TObjectPtr<UStaticMeshComponent>& Piece : ReleaseState->GetRingPieceMeshes())
		{
			TestTrue(TEXT("Broken ring debris keeps NoCollision"),
				Piece && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}

		// Snapshot server replicated state for Late-Join check below!
		SavedVictoryNetState = ReleaseState->GetReleaseState();

		// 2. Boss reset reverts h8_brood_release back to intact state AND restores Hanging pose at placement.ue_world_matrix!
		Boss->ResetBossEncounter();
		TestFalse(TEXT("ResetBossEncounter reverts h8_brood_release back to intact (Requirement 2)"), ReleaseState->IsReleased());
		TestEqual(TEXT("ResetBossEncounter restores BroodPose to Hanging"),
			static_cast<int32>(Boss->GetBroodPose()), static_cast<int32>(EOutpostBroodPose::Hanging));
		TestEqual(TEXT("ResetBossEncounter restores ActiveClipId to Hang"), Boss->GetActiveClipId(), FName(TEXT("Hang")));
		TestTrue(TEXT("ResetBossEncounter restores placement.ue_world_matrix and MOVE_Flying (not pulled to floor)"),
			Brood->GetCharacterMovement()->MovementMode == MOVE_Flying
			&& FMath::IsNearlyZero(Brood->GetCharacterMovement()->GravityScale)
			&& FVector::Dist(Brood->GetActorLocation(), HangXform.GetLocation()) <= 2.f);
		TestEqual(TEXT("Reset broadcast fired cleanly"), DelegateResetCalls, 1);

		// 2b. Verify grounded post-landing stance (-2905, 1800, -2600 facing -X) and clean reset back to Hanging!
		Boss->ForceEnterGroundedPoseForTest();
		TestEqual(TEXT("Grounded stance sets BroodPose to Grounded"),
			static_cast<int32>(Boss->GetBroodPose()), static_cast<int32>(EOutpostBroodPose::Grounded));
		TestEqual(TEXT("Grounded stance sets ActiveClipId to Idle"), Boss->GetActiveClipId(), FName(TEXT("Idle")));
		TestTrue(TEXT("Grounded stance places origin at (-2905, 1800, -2600) facing -X"),
			FVector::Dist(Brood->GetActorLocation(), LandedXform.GetLocation()) <= 2.f
			&& FVector::DotProduct(Brood->GetActorForwardVector().GetSafeNormal2D(), FVector(-1.f, 0.f, 0.f)) >= 0.99f);
		Boss->ResetBossEncounter();
		TestEqual(TEXT("Reset from Grounded returns cleanly to Hanging pose"),
			static_cast<int32>(Boss->GetBroodPose()), static_cast<int32>(EOutpostBroodPose::Hanging));
		TestTrue(TEXT("Reset from Grounded returns to placement.ue_world_matrix"),
			FVector::Dist(Brood->GetActorLocation(), HangXform.GetLocation()) <= 2.f);
		for (const TObjectPtr<UStaticMeshComponent>& Piece : ReleaseState->GetRingPieceMeshes())
		{
			TestTrue(TEXT("Ring piece visible & intact again after boss reset"), Piece && Piece->IsVisible());
		}

		AOutpostBroodReleaseState::OnBroodReleaseEvent().Remove(Handle);
	}

	// 3. Reload after victory: fresh world with saved completed H8 immediately applies final state (bInstant == true)!
	{
		FBossTestWorld ReloadHarness;
		if (!TestTrue(TEXT("Reload test world created"), ReloadHarness.Create()))
		{
			return false;
		}
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(ReloadHarness.World);
		const FString SavedKey(TEXT("player_saved_winner"));
		QuestSys->RegisterOrRestorePlayer(SavedKey, 0);
		FOutpostPlayerQuestSaveData SaveData;
		SaveData.PlayerKey = SavedKey;
		SaveData.CompletedQuestIds.Add(FName(TEXT("h8_down_into_nest")));
		TestTrue(TEXT("Import saved quest progress with H8 already completed"), QuestSys->ImportPlayerQuestSave(SaveData, true));

		AOutpostBroodReleaseState* ReloadRelease = AOutpostBroodReleaseState::FindOrSpawn(ReloadHarness.World);
		if (TestNotNull(TEXT("Release state spawned in reloaded world"), ReloadRelease))
		{
			TestTrue(TEXT("SyncFromQuestProgressOnServer recognizes H8 victory on reload"),
				ReloadRelease->SyncFromQuestProgressOnServer(SavedKey));
			TestTrue(TEXT("Reload after victory immediately sets h8_brood_release == released (Requirement 2)"),
				ReloadRelease->IsReleased());
			TestTrue(TEXT("Reload after victory applies final state instantly without animation (bInstant == true)"),
				ReloadRelease->WasLastApplyInstant() && !ReloadRelease->IsBreakAnimationPlaying());
		}

		// 4. Second player joins mid-fall vs AFTER victory (Finding 2, 28441c8):
		//    a valid replicated start timestamp takes precedence over instant end state while falling,
		//    and snaps to the final state once elapsed >= BroodRingBreakAnimSeconds!
		FActorSpawnParameters LateParams;
		LateParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostBroodReleaseState* MidFallClientView = ReloadHarness.World->SpawnActor<AOutpostBroodReleaseState>(
			FVector(-2200.f, 1800.f, -1600.f), FRotator::ZeroRotator, LateParams);
		if (TestNotNull(TEXT("Mid-fall client replica created"), MidFallClientView))
		{
			TestTrue(TEXT("Live server snapshot carries valid ReleaseStartServerTime >= 0"),
				SavedVictoryNetState.ReleaseStartServerTime >= 0.0);
			MidFallClientView->ApplyReplicatedStateForLateJoiner(
				SavedVictoryNetState, SavedVictoryNetState.ReleaseStartServerTime + 0.50);
			TestTrue(TEXT("Client syncing mid-fall plays break animation from shared server clock (Finding 2)"),
				!MidFallClientView->WasLastApplyInstant() && MidFallClientView->IsBreakAnimationPlaying()
				&& FMath::IsNearlyEqual(MidFallClientView->GetBreakAnimElapsed(), 0.50f, 0.05f));
		}
		AOutpostBroodReleaseState* LateJoinClientView = ReloadHarness.World->SpawnActor<AOutpostBroodReleaseState>(
			FVector(-2200.f, 1800.f, -1600.f), FRotator::ZeroRotator, LateParams);
		if (TestNotNull(TEXT("Late-join client replica created"), LateJoinClientView))
		{
			TestFalse(TEXT("Live server snapshot had bInstantEndState=false"), SavedVictoryNetState.bInstantEndState);
			LateJoinClientView->ApplyReplicatedStateForLateJoiner(
				SavedVictoryNetState, SavedVictoryNetState.ReleaseStartServerTime + 10.0);
			TestTrue(TEXT("Late-joining second player sees h8_brood_release == released"), LateJoinClientView->IsReleased());
			TestTrue(TEXT("Late-joining second player gets immediate final state without replaying break animation"),
				LateJoinClientView->WasLastApplyInstant() && !LateJoinClientView->IsBreakAnimationPlaying());
		}

		// 5. Finding 1 (28441c8):
		//    (a) If the player dies AFTER 0.400 s release, wipe reset MUST NOT destroy the falling BroodMother; fall finishes to victory.
		//    (b) If a falling BroodMother is forcibly destroyed BEFORE impact, EndPlay calls ResetReleaseOnServer() so the ring is never stranded broken.
		{
			FBossTestWorld AbortHarness;
			if (TestTrue(TEXT("Mid-fall abort safety world created"), AbortHarness.Create()))
			{
				UOutpostQuestSubsystem* QSys = UOutpostQuestSubsystem::Find(AbortHarness.World);
				AOutpostBroodReleaseState* Rel = AOutpostBroodReleaseState::FindOrSpawn(AbortHarness.World);
				AOutpostEnemy* Brd = SpawnQuestBroodMother(AbortHarness.World);
				UOutpostBossComponent* BrdBoss = Brd ? Brd->GetBossComponent() : nullptr;
				FActorSpawnParameters PParams;
				PParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AOutpostCharacter* P = AbortHarness.World->SpawnActor<AOutpostCharacter>(FVector(-2200.f, 1800.f, -2520.f), FRotator::ZeroRotator, PParams);
				if (TestNotNull(TEXT("QSys"), QSys) && TestNotNull(TEXT("Rel"), Rel) && TestNotNull(TEXT("BrdBoss"), BrdBoss) && TestNotNull(TEXT("P"), P))
				{
					const FString PKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(P);
					QSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), PKey, false);
					QSys->CompleteCurrentObjectiveForPlayer(PKey);
					QSys->CompleteCurrentObjectiveForPlayer(PKey);
					BrdBoss->ServerTickBoss(0.05f);
					Brd->ApplyHit(OutpostBossRules::BroodAbdomenPart, Brd->GetMaxHealth() * 2.f, FVector::ForwardVector, 0.f, P);
					// Step past 0.400 s release (0.50 s)
					for (int32 s = 0; s < 10; ++s) { BrdBoss->StepCeilingFallForTest(0.05f); }
					TestTrue(TEXT("Ring released at 0.400 s and victory locked"), Rel->IsReleased() && BrdBoss->IsCeilingFallVictoryLocked());

					// Kill player mid-fall and tick QuestSys: BroodMother MUST survive and finish her fall!
					P->TakeDamage(9999.f, FDamageEvent(), nullptr, nullptr);
					QSys->Tick(0.1f);
					TestFalse(TEXT("Player death after 0.400 s release does NOT destroy falling BroodMother (Finding 1)"),
						Brd->IsActorBeingDestroyed());
					for (int32 s = 0; s < 35 && !Brd->IsStateDead(); ++s) { BrdBoss->ServerTickBoss(0.05f); }
					QSys->Tick(0.1f);
					TestTrue(TEXT("Fall completes to impact and Quest H8 finishes even if player died after release (Finding 1)"),
						Brd->IsStateDead() && QSys->IsQuestCompletedForPlayer(PKey, TEXT("h8_down_into_nest")));

					// Now spawn a second BroodMother, release at 0.400 s, and forcibly Destroy() before impact -> EndPlay must ResetReleaseOnServer!
					Rel->ResetReleaseOnServer();
					AOutpostEnemy* Brd2 = SpawnQuestBroodMother(AbortHarness.World);
					UOutpostBossComponent* BrdBoss2 = Brd2 ? Brd2->GetBossComponent() : nullptr;
					if (TestNotNull(TEXT("Second BroodMother spawned"), BrdBoss2))
					{
						Brd2->ApplyHit(OutpostBossRules::BroodAbdomenPart, Brd2->GetMaxHealth() * 2.f, FVector::ForwardVector, 0.f, P);
						for (int32 s = 0; s < 10; ++s) { BrdBoss2->StepCeilingFallForTest(0.05f); }
						TestTrue(TEXT("Second release active before forced destroy"), Rel->IsReleased());
						Brd2->Destroy();
						TestFalse(TEXT("Forced destroy mid-fall BEFORE impact resets h8_brood_release via EndPlay (Finding 1)"),
							Rel->IsReleased());
					}
				}
			}
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossAmmoCratesTest,
	"Outpost.Boss.AmmoCratesRefillPerPlayerCooldownResetAndEntranceReach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBossAmmoCratesTest::RunTest(const FString& Parameters)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Ammo crate test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	AOutpostEnemy* Porter = SpawnQuestPorter(Harness.World, FVector(-5800.f, 0.f, 0.f));
	AOutpostEnemy* Brood = SpawnQuestBroodMother(Harness.World);
	UOutpostBossComponent* PorterBoss = Porter ? Porter->GetBossComponent() : nullptr;
	UOutpostBossComponent* BroodBoss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("OutpostData loaded"), Data)
		|| !TestNotNull(TEXT("Porter boss spawned"), PorterBoss)
		|| !TestNotNull(TEXT("BroodMother boss spawned"), BroodBoss))
	{
		return false;
	}

	// 1. Both arenas spawn real replicated AOutpostBossAmmoCrate actors (not visual-only props).
	TestEqual(TEXT("Porter hall spawns 3 usable ammo crates (east doorway, north lift, south rim)"),
		PorterBoss->GetAmmoCrates().Num(), 3);
	TestEqual(TEXT("Brood Mother cave spawns 3 usable ammo crates (west doorway, south rim, north rim)"),
		BroodBoss->GetAmmoCrates().Num(), 3);

	// 2. Crates must be reachable directly from arena entrances WITHOUT running through the boss!
	const FVector PorterPos(-5800.f, 0.f, 0.f);
	const FVector PorterEastDoor(-2950.f, 0.f, 0.f);
	const FVector PorterNorthLift(-4600.f, 2000.f, 0.f);
	AOutpostBossAmmoCrate* PorterEastCrate = PorterBoss->GetAmmoCrates()[0].Get();
	AOutpostBossAmmoCrate* PorterNorthCrate = PorterBoss->GetAmmoCrates()[1].Get();
	TestTrue(TEXT("porter_ammo_east reachable from east doorway without crossing Porter"),
		PorterEastCrate && OutpostBossRules::IsCrateReachableWithoutCrossingBoss(PorterEastDoor, PorterEastCrate->GetActorLocation(), PorterPos, 900.f));
	TestTrue(TEXT("porter_ammo_north reachable from north lift without crossing Porter"),
		PorterNorthCrate && OutpostBossRules::IsCrateReachableWithoutCrossingBoss(PorterNorthLift, PorterNorthCrate->GetActorLocation(), PorterPos, 900.f));

	const FVector CaveWestDoor(-4200.f, 1800.f, -2600.f);
	AOutpostBossAmmoCrate* CaveWestCrate = BroodBoss->GetAmmoCrates()[0].Get();
	const FOutpostBossCeilingDropDef BroodDrop = OutpostBossRules::ResolveCeilingDropTimings(*BroodBoss->GetBossDef());
	TestTrue(TEXT("cave_ammo_west reachable from west cave entrance without crossing Brood Mother"),
		CaveWestCrate
		&& OutpostBossRules::IsCrateReachableWithoutCrossingBoss(CaveWestDoor, CaveWestCrate->GetActorLocation(), Brood->GetActorLocation(), 700.f)
		&& !OutpostBossRules::IsInsideBroodImpactFootprint(BroodDrop, CaveWestCrate->GetActorLocation(), 0.f));

	// 3. Server-decided per-player refill + independent per-player cooldown + immediate ready after boss reset!
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* PlayerA = Harness.World->SpawnActor<AOutpostCharacter>(
		PorterEastCrate->GetActorLocation() + FVector(450.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostCharacter* PlayerB = Harness.World->SpawnActor<AOutpostCharacter>(
		PorterEastCrate->GetActorLocation() + FVector(60.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostCharacter* RescueDrone = Harness.World->SpawnActor<AOutpostCharacter>(
		PorterEastCrate->GetActorLocation() + FVector(30.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("PlayerA spawned"), PlayerA)
		|| !TestNotNull(TEXT("PlayerB spawned"), PlayerB)
		|| !TestNotNull(TEXT("RescueDrone spawned"), RescueDrone))
	{
		return false;
	}
	RescueDrone->Tags.Add(OutpostEnemyRules::RescueDroneTag);

	int32 RefillCallbacks = 0;
	int32 LastRefilledSlots = 0;
	const FDelegateHandle Handle = AOutpostBossAmmoCrate::OnAmmoCrateUsedOnServer().AddLambda(
		[&](UWorld* W, AOutpostCharacter* P, const FString& CrateId, int32 Slots)
		{
			if (W == Harness.World)
			{
				RefillCallbacks++;
				LastRefilledSlots = Slots;
			}
		});

	// Out-of-range player & Rescue Drone are rejected by server.
	TestFalse(TEXT("Out-of-range player cannot use ammo crate"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 10.0));
	TestFalse(TEXT("Rescue Drone cannot use ammo crate"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, RescueDrone, 10.0));

	// Move PlayerA into range -> succeeds, starts PlayerA's cooldown while PlayerB remains independently ready!
	PlayerA->SetActorLocation(PorterEastCrate->GetActorLocation() + FVector(80.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("PlayerA uses porter_ammo_east on server"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 10.0));
	TestEqual(TEXT("Refill callback fired with >= 1 carried finite-reserve slot"), RefillCallbacks, 1);
	TestTrue(TEXT("At least one carried weapon slot refilled"), LastRefilledSlots >= 1);
	TestFalse(TEXT("PlayerA blocked during per-player cooldown (t=20 s < 55 s)"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 20.0));
	TestTrue(TEXT("PlayerA remaining cooldown reported accurately (~35 s)"),
		FMath::IsNearlyEqual(PorterEastCrate->GetRemainingCooldownSeconds(PlayerA, 20.0), 35.f, 0.5f));
	// Finding 3 (28441c8): per-player cooldown replicated to clients, ready visual dims per local player and restores after cooldown expires!
	TestTrue(TEXT("PlayerA cooldown entry replicated so clients know own cooldown (Finding 3)"),
		PorterEastCrate->GetReplicatedCooldowns().Num() >= 1);
	TestFalse(TEXT("Crate stripe dims while PlayerA is on cooldown (Finding 3)"), PorterEastCrate->IsRenderedReady());
	PorterEastCrate->SyncLocalReadyVisual(PlayerB, 20.0);
	TestTrue(TEXT("Crate stripe stays READY for PlayerB while only PlayerA is on cooldown (Finding 3)"),
		PorterEastCrate->IsRenderedReady());
	PorterEastCrate->SyncLocalReadyVisual(PlayerA, 20.0);
	TestFalse(TEXT("Crate stripe stays dim mid-cooldown for PlayerA"), PorterEastCrate->IsRenderedReady());
	PorterEastCrate->SyncLocalReadyVisual(PlayerA, 10.0 + PorterEastCrate->GetCooldownSeconds() + 1.0);
	TestTrue(TEXT("Crate stripe AUTOMATICALLY turns ready again for PlayerA after cooldown expires (Finding 3)"),
		PorterEastCrate->IsRenderedReady());

	// PlayerB has an independent cooldown and can use the SAME crate immediately!
	TestTrue(TEXT("PlayerB can use the same crate independently while PlayerA is on cooldown"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerB, 20.0));
	TestFalse(TEXT("PlayerB now on own cooldown (t=30 s < 65 s)"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerB, 30.0));

	// Boss reset after defeat IMMEDIATELY clears ALL player cooldowns so crates are ready for the next attempt!
	PorterBoss->ResetBossEncounter();
	TestTrue(TEXT("After ResetBossEncounter, PlayerA cooldown is immediately 0 s"),
		PorterEastCrate->IsReadyForPlayer(PlayerA, 31.0));
	TestTrue(TEXT("After ResetBossEncounter, PlayerB cooldown is immediately 0 s"),
		PorterEastCrate->IsReadyForPlayer(PlayerB, 31.0));
	TestTrue(TEXT("PlayerA can refill immediately after boss reset"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 31.0));

	// Cooldown also expires naturally after 45 s without reset.
	TestFalse(TEXT("Still on cooldown at +44 s"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 75.0));
	TestTrue(TEXT("Ready again naturally at +45 s"),
		UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(Harness.World, PlayerA, 76.5));

	AOutpostBossAmmoCrate::OnAmmoCrateUsedOnServer().Remove(Handle);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossNoDuplicateDuringCeilingFallTest,
	"Outpost.Boss.NoDuplicateDuringCeilingFallAndVictoryLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostBossNoDuplicateDuringCeilingFallTest::RunTest(const FString&)
{
	FBossTestWorld Harness;
	if (!TestTrue(TEXT("Brood fall encounter respawn test world created"), Harness.Create()))
	{
		return false;
	}

	UOutpostQuestSubsystem* QSys = UOutpostQuestSubsystem::Find(Harness.World);
	FActorSpawnParameters PParams;
	PParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(
		FVector(-2200.f, 1800.f, -2520.f), FRotator::ZeroRotator, PParams);
	if (!TestNotNull(TEXT("QSys"), QSys) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	QSys->SetAutoSaveEnabled(false);

	const FString PKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);
	TestTrue(TEXT("Jump to h8_down_into_nest"), QSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), PKey, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QSys->CompleteCurrentObjectiveForPlayer(PKey));
	TestTrue(TEXT("Complete h8_reach_cave (spawns BroodMother)"), QSys->CompleteCurrentObjectiveForPlayer(PKey));
	QSys->Tick(0.1f);

	auto CountBroodMothers = [&]() -> int32
	{
		int32 Count = 0;
		for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
			{
				Count++;
			}
		}
		return Count;
	};

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	UOutpostBossComponent* Boss = Brood ? Brood->GetBossComponent() : nullptr;
	if (!TestNotNull(TEXT("Initial BroodMother spawned"), Brood) || !TestNotNull(TEXT("Boss component present"), Boss))
	{
		return false;
	}
	TestEqual(TEXT("Exactly 1 BroodMother exists before fall"), CountBroodMothers(), 1);

	// Deal lethal damage and step past 0.400 s release (0.50 s) into the victory-locked fall window (0.400..1.933 s).
	Boss->ServerTickBoss(0.05f);
	Brood->RecordDamageContributor(Player);
	Brood->ApplyHit(OutpostBossRules::BroodAbdomenPart, Brood->GetMaxHealth() * 2.f, FVector::ForwardVector, 0.f, Player);
	for (int32 s = 0; s < 10; ++s)
	{
		Boss->StepCeilingFallForTest(0.05f);
	}
	TestTrue(TEXT("BroodMother is victory-locked mid-fall"), Boss->IsCeilingFallVictoryLocked());
	TestFalse(TEXT("BroodMother reports !IsAlive() during victory-locked fall"), Brood->IsAlive());
	TestFalse(TEXT("BroodMother is not yet IsStateDead() before 1.933 s impact"), Brood->IsStateDead());

	// Tick encounter respawns repeatedly (Tick clamps Dt to 0.25 s; 10x 0.25 s = 2.5 s > 2x 1.0 s cadence)
	// while living player is in the cave: MUST NOT spawn a 2nd BroodMother!
	for (int32 t = 0; t < 10; ++t)
	{
		QSys->Tick(0.25f);
	}
	TestEqual(TEXT("No duplicate BroodMother spawned during 0.400..1.933 s fall window"), CountBroodMothers(), 1);

	// Victory lock MUST still prevent ResetBossEncountersOnWipe from destroying her if the player dies mid-fall!
	Player->TakeDamage(9999.f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("Player downed mid-fall"), Player->IsAlive());
	QSys->Tick(0.1f);
	TestFalse(TEXT("Victory lock preserves falling BroodMother on mid-fall player death"), Brood->IsActorBeingDestroyed());
	TestEqual(TEXT("Still exactly 1 BroodMother after mid-fall player death"), CountBroodMothers(), 1);

	// Stepping via IsStateDead() completes the fall cleanly past 1.933 s impact and completes H8.
	for (int32 FallStep = 0; FallStep < 60 && !Brood->IsStateDead() && Brood->StepFallingBossIfNeeded(0.05f); ++FallStep)
	{
	}
	QSys->Tick(0.1f);
	TestTrue(TEXT("BroodMother reached IsStateDead() on impact"), Brood->IsStateDead());
	TestTrue(TEXT("H8 completed on floor impact"), QSys->IsQuestCompletedForPlayer(PKey, FName(TEXT("h8_down_into_nest"))));
	TestEqual(TEXT("Still only 1 BroodMother after completion"), CountBroodMothers(), 1);

	return !HasAnyErrors();
}

#endif
