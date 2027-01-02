#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyAnim.h"
#include "OutpostShapes.h"

namespace
{
	struct FModelTestWorld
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
			World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("OutpostEnemyModelTestWorld")));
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

		~FModelTestWorld() { Destroy(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEnemyModelFallbackAndDataTest,
	"Outpost.Model.FallbackWhenAssetsMissing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostEnemyModelFallbackAndDataTest::RunTest(const FString& Parameters)
{
	// 1. Optional asset loader never fails or crashes when an imported .uasset is not present.
	USkeletalMesh* Missing = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(
		TEXT("/Game/Enemies/DoesNotExist/SK_MissingModel.SK_MissingModel"));
	TestNull(TEXT("Missing .uasset safely resolves to nullptr"), Missing);

	FModelTestWorld Harness;
	if (!TestTrue(TEXT("Model test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	if (!TestNotNull(TEXT("OutpostData loaded"), Data))
	{
		return false;
	}

	// 2. Verify data-driven model entries exist for runner, spitter, shepherd, shooter, porter and broodmother.
	const int32 RunnerIdx = Data->FindEnemyIndex(TEXT("runner"));
	const int32 ShepherdIdx = Data->FindEnemyIndex(TEXT("shepherd"));
	const int32 ShooterIdx = Data->FindEnemyIndex(TEXT("shooter"));
	const int32 SpitterIdx = Data->FindEnemyIndex(TEXT("spitter"));
	const int32 CausticIdx = Data->FindEnemyIndex(TEXT("spitter_caustic"));
	const int32 PorterIdx = Data->FindEnemyIndex(TEXT("porter"));
	if (!TestTrue(TEXT("runner defined"), RunnerIdx != INDEX_NONE)
		|| !TestTrue(TEXT("shepherd defined"), ShepherdIdx != INDEX_NONE)
		|| !TestTrue(TEXT("shooter defined"), ShooterIdx != INDEX_NONE)
		|| !TestTrue(TEXT("spitter defined"), SpitterIdx != INDEX_NONE)
		|| !TestTrue(TEXT("spitter_caustic defined"), CausticIdx != INDEX_NONE)
		|| !TestTrue(TEXT("porter defined"), PorterIdx != INDEX_NONE))
	{
		return false;
	}

	// C11: Verify per-model authored expectedPartCount matches actual HitZones for every enemy in enemies.json (including 13 on Porter).
	for (const FOutpostEnemyDef& EnemyDef : Data->Enemies())
	{
		TestEqual(FString::Printf(TEXT("%s model HitZones count matches expectedPartCount (C11)"), *EnemyDef.Id),
			EnemyDef.Model.HitZones.Num(), EnemyDef.Model.ExpectedPartCount);
	}
	TestEqual(TEXT("Porter model expects 13 hit zones (C11)"), Data->Enemies()[PorterIdx].Model.ExpectedPartCount, 13);
	const FOutpostEnemyModelDef& PorterModel = Data->Enemies()[PorterIdx].Model;
	TestEqual(TEXT("Porter skeletal mesh path matches import_manifest SK_Porter_02"),
		PorterModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Porter/SK_Porter_02.SK_Porter_02")));
	TestTrue(TEXT("Porter Walk reference speed matches Porter_02.json (68.57 cm/s)"),
		FMath::IsNearlyEqual(PorterModel.WalkRefSpeedCmS, 68.57f, 0.05f));
	TestTrue(TEXT("Porter Run reference speed matches Porter_02.json (314.62 cm/s)"),
		FMath::IsNearlyEqual(PorterModel.RunRefSpeedCmS, 314.62f, 0.05f));
	TestTrue(TEXT("Porter ChargeRun reference speed matches Porter_02.json (420.0 cm/s)"),
		FMath::IsNearlyEqual(PorterModel.ChargeRefSpeedCmS, 420.0f, 0.05f));
	int32 PorterBreakableParts = 0;
	for (const FOutpostEnemyBoneHitZoneDef& Z : PorterModel.HitZones)
	{
		if (Z.Breakable && Z.DetachedMeshPath.Contains(TEXT("SM_Porter_02_")))
		{
			PorterBreakableParts++;
		}
	}
	TestEqual(TEXT("Porter defines all 8 SM_Porter_02_* breakable part meshes"), PorterBreakableParts, 8);
	TestEqual(TEXT("Porter_02 defines all 13 authored clips"), PorterModel.NamedClips.Num(), 13);
	TestTrue(TEXT("Porter_02 weak_spot_cm_rest loaded (-219, 0, 168)"),
		PorterModel.CapsuleLocalPos.Num() == 3
		&& FMath::IsNearlyEqual(PorterModel.CapsuleLocalPos[0], -219.f, 0.5f)
		&& FMath::IsNearlyEqual(PorterModel.CapsuleLocalPos[2], 168.f, 0.5f));
	{
		EOutpostLocomotionClip PPrim = EOutpostLocomotionClip::Idle, PSec = EOutpostLocomotionClip::Idle;
		float PSecW = 0.f, PRate = 0.f;
		OutpostEnemyAnimRules::ComputeLocomotionBlend(1480.f, true, PorterModel.WalkRefSpeedCmS, PorterModel.RunRefSpeedCmS, PorterModel.ChargeRefSpeedCmS, PPrim, PSec, PSecW, PRate);
		TestTrue(FString::Printf(TEXT("Porter_02 ChargeRun at 1480 cm/s scales playRate to ~3.52x (got %.2f)"), PRate),
			PPrim == EOutpostLocomotionClip::ChargeRun && FMath::IsNearlyEqual(PRate, 1480.f / 420.f, 0.05f));
	}
	TestEqual(TEXT("Runner model expects 11 hit zones (C11)"), Data->Enemies()[RunnerIdx].Model.ExpectedPartCount, 11);
	TestEqual(TEXT("Spitter model expects 12 hit zones (C11)"), Data->Enemies()[SpitterIdx].Model.ExpectedPartCount, 12);
	TestEqual(TEXT("Caustic Spitter model expects 12 hit zones (C11)"), Data->Enemies()[CausticIdx].Model.ExpectedPartCount, 12);

	// Verify Brood Mother Mater.json (d4efeef) integration: SK_Mater, all 19 clips with cues & speeds, 11 bone hit zones, world-matrix flag!
	const int32 BroodIdx = Data->FindEnemyIndex(TEXT("broodmother"));
	if (TestTrue(TEXT("broodmother defined in enemies.json"), BroodIdx != INDEX_NONE))
	{
		const FOutpostEnemyModelDef& MaterModel = Data->Enemies()[BroodIdx].Model;
		TestEqual(TEXT("BroodMother skeletal mesh path matches import_manifest SK_Mater_LOD0"),
			MaterModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Broodmother/SK_Mater_LOD0.SK_Mater_LOD0")));
		TestTrue(TEXT("BroodMother enables UseWorldMatrixPlacement so ue_world_matrix applies strictly once"),
			MaterModel.UseWorldMatrixPlacement);
		TestEqual(TEXT("BroodMother defines all 19 AS_Mater_* clips"), MaterModel.NamedClips.Num(), 19);
		TestEqual(TEXT("BroodMother defines all 11 bone-bound hit zones"), MaterModel.HitZones.Num(), 11);
		TestTrue(TEXT("Mater Pursue reference speed == 74 cm/s"), FMath::IsNearlyEqual(MaterModel.WalkRefSpeedCmS, 74.f, 0.1f));
		TestTrue(TEXT("Mater Charge reference speed == 92 cm/s"), FMath::IsNearlyEqual(MaterModel.RunRefSpeedCmS, 92.f, 0.1f));
		TestTrue(TEXT("Mater ChargeRun reference speed == 92 cm/s"), FMath::IsNearlyEqual(MaterModel.ChargeRefSpeedCmS, 92.f, 0.1f));
		const FOutpostEnemyNamedClipDef* DropClip = MaterModel.FindNamedClip(FName(TEXT("Drop")));
		TestTrue(TEXT("Drop clip metadata matches 72 frames / cue 58 @ 30 fps (1.933 s impact, 2.400 s end)"),
			DropClip && DropClip->LastFrame == 72 && DropClip->CueFrame == 58
			&& FMath::IsNearlyEqual(DropClip->GetCueSeconds(), 1.9333f, 0.005f)
			&& FMath::IsNearlyEqual(DropClip->GetDurationSeconds(), 2.400f, 0.005f));

		// Verify speed-scaled locomotion playback for Mater (Pursue 74 cm/s, Charge 92 cm/s -> playRate scales linearly when faster!).
		EOutpostLocomotionClip Prim = EOutpostLocomotionClip::Idle, Sec = EOutpostLocomotionClip::Idle;
		float SecW = 0.f, Rate = 0.f;
		OutpostEnemyAnimRules::ComputeLocomotionBlend(74.f, false, 74.f, 92.f, 92.f, Prim, Sec, SecW, Rate);
		TestTrue(TEXT("Mater at 74 cm/s plays Pursue at 1.0x"), Prim == EOutpostLocomotionClip::Walk && FMath::IsNearlyEqual(Rate, 1.0f, 0.05f));
		OutpostEnemyAnimRules::ComputeLocomotionBlend(92.f, true, 74.f, 92.f, 92.f, Prim, Sec, SecW, Rate);
		TestTrue(TEXT("Mater charging at 92 cm/s plays Charge at 1.0x"), Prim == EOutpostLocomotionClip::ChargeRun && FMath::IsNearlyEqual(Rate, 1.0f, 0.05f));
		OutpostEnemyAnimRules::ComputeLocomotionBlend(276.f, true, 74.f, 92.f, 92.f, Prim, Sec, SecW, Rate);
		TestTrue(FString::Printf(TEXT("Mater charging 3x faster (276 cm/s) scales Charge playRate to 3.0x (got %.2f)"), Rate),
			Prim == EOutpostLocomotionClip::ChargeRun && FMath::IsNearlyEqual(Rate, 3.0f, 0.05f));
	}

	// Verify Shepherd02 (beb2aa1) integration: SK_Shepherd02, 9 clips, Walk 55.69 / Run 135.0 cm/s scaled at 410 cm/s,
	// 11 bone hit zones with capsule on "capsule" bone [-6, 38, 144] and optional amber point light!
	{
		const FOutpostEnemyModelDef& ShepModel = Data->Enemies()[ShepherdIdx].Model;
		TestEqual(TEXT("Shepherd skeletal mesh path points to SK_Shepherd02"),
			ShepModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Shepherd/SK_Shepherd02.SK_Shepherd02")));
		TestEqual(TEXT("Shepherd02 defines all 9 authored clips"), ShepModel.NamedClips.Num(), 9);
		TestEqual(TEXT("Shepherd02 defines 11 bone-bound hit zones"), ShepModel.HitZones.Num(), 11);
		TestTrue(TEXT("Shepherd02 scaled Walk speed == 55.69 cm/s (41.25 * 1.35)"),
			FMath::IsNearlyEqual(ShepModel.WalkRefSpeedCmS, 55.69f, 0.1f));
		TestTrue(TEXT("Shepherd02 scaled Run speed == 135.0 cm/s (100 * 1.35)"),
			FMath::IsNearlyEqual(ShepModel.RunRefSpeedCmS, 135.0f, 0.1f));
		TestTrue(TEXT("Shepherd02 capsule local pos loaded from Shepherd02.json (-6, 38, 144)"),
			ShepModel.CapsuleLocalPos.Num() == 3
			&& FMath::IsNearlyEqual(ShepModel.CapsuleLocalPos[0], -6.f, 0.5f)
			&& FMath::IsNearlyEqual(ShepModel.CapsuleLocalPos[1], 38.f, 0.5f)
			&& FMath::IsNearlyEqual(ShepModel.CapsuleLocalPos[2], 144.f, 0.5f));
		TestEqual(TEXT("Shepherd02 staff beam origin bound to gear bone"), ShepModel.BeamOriginBone, FString(TEXT("gear")));
		const FOutpostEnemyNamedClipDef* RevClip = ShepModel.FindNamedClip(FName(TEXT("Revive")));
		const FOutpostEnemyNamedClipDef* CancelClip = ShepModel.FindNamedClip(FName(TEXT("Cancel")));
		TestTrue(TEXT("Shepherd02 Revive clip is 84 frames @ 30 fps (2.800 s matching reviveSeconds)"),
			RevClip && RevClip->LastFrame == 84 && FMath::IsNearlyEqual(RevClip->GetDurationSeconds(), 2.8f, 0.01f));
		TestTrue(TEXT("Shepherd02 Cancel clip is 22 frames @ 30 fps (0.733 s)"),
			CancelClip && CancelClip->LastFrame == 22);

		// At game speed 410 cm/s, Run playRate must scale to 410 / 135 = 3.04x (zero foot sliding).
		EOutpostLocomotionClip Prim = EOutpostLocomotionClip::Idle, Sec = EOutpostLocomotionClip::Idle;
		float SecW = 0.f, Rate = 0.f;
		OutpostEnemyAnimRules::ComputeLocomotionBlend(410.f, false, ShepModel.WalkRefSpeedCmS, ShepModel.RunRefSpeedCmS, ShepModel.ChargeRefSpeedCmS, Prim, Sec, SecW, Rate);
		TestTrue(FString::Printf(TEXT("Shepherd02 at 410 cm/s scales Run playRate to ~3.04x (got %.2f)"), Rate),
			Prim == EOutpostLocomotionClip::Run && FMath::IsNearlyEqual(Rate, 410.f / 135.f, 0.05f));

		// Spawn Shepherd, verify capsule hit zone sits at authored shoulder offset even without .uasset,
		// and shattering capsule disables hit zone + extinguishes optional CapsulePointLight!
		FActorSpawnParameters ShepParams;
		ShepParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* Shep = Harness.World->SpawnActor<AOutpostEnemy>(FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator, ShepParams);
		if (TestNotNull(TEXT("Shepherd spawned for capsule zone & light test"), Shep))
		{
			Shep->Activate(ShepherdIdx, FVector(400.f, 0.f, 0.f));
			Shep->ActivateBoneHitZonesForTest();
			UCapsuleComponent* CapZone = Shep->GetBoneHitZone(AOutpostEnemy::GetAccessoryPartIndex());
			TestNotNull(TEXT("Shepherd capsule bone hit zone exists"), CapZone);
			if (CapZone)
			{
				const FVector ExpectedLocal = FVector(-6.f, 38.f, 144.f) * 1.35f + FVector(0.f, 0.f, -81.f);
				TestTrue(TEXT("Shepherd capsule hit zone sits at exact authored shoulder coords ([-6,38,144]*1.35 - 81 Z)"),
					FVector::Dist(CapZone->GetRelativeLocation(), ExpectedLocal) <= 2.f);
				TestTrue(TEXT("Capsule hit zone is recognized as weakspot"), Shep->IsWeakspot(AOutpostEnemy::GetAccessoryPartIndex()));
				TestTrue(TEXT("Capsule hit zone blocks OUTPOST_WEAPON_TRACE"),
					CapZone->GetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE) == ECR_Block);
			}
			TestTrue(TEXT("Optional Shepherd capsule point light is lit while capsule intact"),
				Shep->GetCapsulePointLight() && Shep->GetCapsulePointLight()->IsVisible());
			TestTrue(TEXT("Shepherd02 c361d768 capsule light matches 375 lm / 115 cm / 4 cm source radius"),
				FMath::IsNearlyEqual(ShepModel.CapsuleLightIntensity, 375.f, 1.f)
				&& FMath::IsNearlyEqual(ShepModel.CapsuleLightRadiusCm, 115.f, 1.f)
				&& FMath::IsNearlyEqual(ShepModel.CapsuleLightSourceRadiusCm, 4.f, 0.5f)
				&& ShepModel.CapsuleLightInverseSquared);
			TestEqual(TEXT("Shepherd02 LOD0 < 12 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(800.f, ShepModel.Lod1DistanceCm, ShepModel.Lod2DistanceCm, 3), 0);
			TestEqual(TEXT("Shepherd02 LOD1 at 25 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(2500.f, ShepModel.Lod1DistanceCm, ShepModel.Lod2DistanceCm, 3), 1);
			TestEqual(TEXT("Shepherd02 far LOD2 at >= 40 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(4000.f, ShepModel.Lod1DistanceCm, ShepModel.Lod2DistanceCm, 3), 2);
			Shep->ApplyHit(AOutpostEnemy::GetAccessoryPartIndex(), 60.f, FVector::ForwardVector, 0.f);
			TestFalse(TEXT("Capsule shattered after >= 45 damage"), Shep->IsReviveCapsuleIntact());
			TestFalse(TEXT("Shattered capsule extinguishes optional point light"),
				Shep->GetCapsulePointLight() && Shep->GetCapsulePointLight()->IsVisible());
			TestTrue(TEXT("Shattered capsule hit zone turns NoCollision"),
				CapZone && CapZone->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
	}

	// Verify Shooter02 (c361d768) integration: SK_Shooter02, 10 clips (Aim 32f, Shot 12f, Reload 54f = 1.8 s),
	// shared 41-bone marsh-folk rig (10 hit zones), muzzle (164.3, -24, 96) on gear, 440 cm/s -> 4.0x Run, far LOD2 @ 40 m!
	{
		const FOutpostEnemyModelDef& ShootModel = Data->Enemies()[ShooterIdx].Model;
		TestEqual(TEXT("Shooter skeletal mesh path points to SK_Shooter02"),
			ShootModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Shooter/SK_Shooter02.SK_Shooter02")));
		TestEqual(TEXT("Shooter02 defines all 10 authored clips"), ShootModel.NamedClips.Num(), 10);
		TestEqual(TEXT("Shooter02 defines 10 bone-bound hit zones reusing Shepherd02 rig"), ShootModel.HitZones.Num(), 10);
		TestEqual(TEXT("Shooter02 shot_frame == 32"), ShootModel.ShotFrame, 32);
		TestEqual(TEXT("Shooter02 shot_bone == gear"), ShootModel.MuzzleBone, FString(TEXT("gear")));
		TestTrue(TEXT("Shooter02 reloadSeconds == 1.8 s"), FMath::IsNearlyEqual(ShootModel.ReloadSeconds, 1.8f, 0.01f));
		TestTrue(TEXT("Shooter02 muzzle_rest_cm loaded as (164.3, -24, 96)"),
			ShootModel.MuzzleLocalPos.Num() == 3
			&& FMath::IsNearlyEqual(ShootModel.MuzzleLocalPos[0], 164.3f, 0.2f)
			&& FMath::IsNearlyEqual(ShootModel.MuzzleLocalPos[1], -24.f, 0.2f)
			&& FMath::IsNearlyEqual(ShootModel.MuzzleLocalPos[2], 96.f, 0.2f));
		TestEqual(TEXT("Shooter02 far LOD2 activates at 40 m"),
			OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(4000.f, ShootModel.Lod1DistanceCm, ShootModel.Lod2DistanceCm, 3), 2);
		const FOutpostEnemyNamedClipDef* AimClip = ShootModel.FindNamedClip(FName(TEXT("Aim")));
		const FOutpostEnemyNamedClipDef* ShotClip = ShootModel.FindNamedClip(FName(TEXT("Shot")));
		const FOutpostEnemyNamedClipDef* ReloadClip = ShootModel.FindNamedClip(FName(TEXT("Reload")));
		TestTrue(TEXT("Shooter02 Aim (32f) / Shot (12f) / Reload (54f = 1.8 s) clip timings exact"),
			AimClip && AimClip->LastFrame == 32
			&& ShotClip && ShotClip->LastFrame == 12
			&& ReloadClip && ReloadClip->LastFrame == 54 && FMath::IsNearlyEqual(ReloadClip->GetDurationSeconds(), 1.8f, 0.01f));

		// At game speed 440 cm/s, Run (110 cm/s) scales playRate cleanly to 4.0x.
		EOutpostLocomotionClip SPrim = EOutpostLocomotionClip::Idle, SSec = EOutpostLocomotionClip::Idle;
		float SSecW = 0.f, SRate = 0.f;
		OutpostEnemyAnimRules::ComputeLocomotionBlend(440.f, false, ShootModel.WalkRefSpeedCmS, ShootModel.RunRefSpeedCmS, ShootModel.ChargeRefSpeedCmS, SPrim, SSec, SSecW, SRate);
		TestTrue(FString::Printf(TEXT("Shooter02 at 440 cm/s scales Run playRate to 4.0x (got %.2f)"), SRate),
			SPrim == EOutpostLocomotionClip::Run && FMath::IsNearlyEqual(SRate, 4.0f, 0.05f));

		FActorSpawnParameters ShootParams;
		ShootParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* ShooterActor = Harness.World->SpawnActor<AOutpostEnemy>(FVector(800.f, 0.f, 100.f), FRotator::ZeroRotator, ShootParams);
		if (TestNotNull(TEXT("Shooter spawned for muzzle & placeholder fallback test"), ShooterActor))
		{
			ShooterActor->Activate(ShooterIdx, FVector(800.f, 0.f, 0.f));
			const FVector ExpectedLocalMuzzle = FVector(164.3f, -24.f, 96.f) * 1.1f + FVector(0.f, 0.f, -66.f);
			const FVector ExpectedWorldMuzzle = ShooterActor->GetActorTransform().TransformPosition(ExpectedLocalMuzzle);
			TestTrue(TEXT("Shooter02 ComputeMuzzleWorldLocation matches authored (164.3, -24, 96) muzzle"),
				FVector::Dist(ShooterActor->ComputeMuzzleWorldLocation(), ExpectedWorldMuzzle) <= 2.f);
			TestFalse(TEXT("Without imported .uasset, Shooter02 cleanly keeps placeholder mode"), ShooterActor->IsUsingRealModel());
		}
	}

	const FOutpostEnemyModelDef& RunnerModel = Data->Enemies()[RunnerIdx].Model;
	TestEqual(TEXT("Runner primary skeletal mesh points to Runner02 (98ad0af)"),
		RunnerModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Runner/SK_Runner02.SK_Runner02")));
	TestEqual(TEXT("Runner fallback skeletal mesh preserves SK_Beetle_Runner until SK_Runner02 is imported"),
		RunnerModel.FallbackSkeletalMeshPath, FString(TEXT("/Game/Enemies/Beetle/Runner/SK_Beetle_Runner.SK_Beetle_Runner")));
	TestEqual(TEXT("Runner fallback material matches M_Beetle"),
		RunnerModel.FallbackMaterialPath, FString(TEXT("/Game/Enemies/Beetle/Shared/M_Beetle.M_Beetle")));
	TestEqual(TEXT("Runner02 defines all 13 AS_Runner02_* clips"), RunnerModel.NamedClips.Num(), 13);
	TestEqual(TEXT("Runner02 defines 3 morph variants (Chalk, Reed, Flint)"), RunnerModel.MorphVariants.Num(), 3);
	if (RunnerModel.MorphVariants.Num() == 3)
	{
		TestEqual(TEXT("Variant 0 is Chalk (base, no morph, scale 1.0)"), RunnerModel.MorphVariants[0].VariantId, FString(TEXT("Chalk")));
		TestTrue(TEXT("Chalk scale == 1.0 and empty morph"), FMath::IsNearlyEqual(RunnerModel.MorphVariants[0].VisualScale, 1.0f, 0.005f) && RunnerModel.MorphVariants[0].MorphTargetName.IsEmpty());
		TestEqual(TEXT("Variant 1 is Reed (morph Reed, scale 0.93)"), RunnerModel.MorphVariants[1].MorphTargetName, FString(TEXT("Reed")));
		TestTrue(TEXT("Reed scale == 0.93"), FMath::IsNearlyEqual(RunnerModel.MorphVariants[1].VisualScale, 0.93f, 0.005f));
		TestEqual(TEXT("Variant 2 is Flint (morph Flint, scale 1.07)"), RunnerModel.MorphVariants[2].MorphTargetName, FString(TEXT("Flint")));
		TestTrue(TEXT("Flint scale == 1.07"), FMath::IsNearlyEqual(RunnerModel.MorphVariants[2].VisualScale, 1.07f, 0.005f));
	}
	TestEqual(TEXT("Runner02 LOD1 at 25 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(2500.f, RunnerModel.Lod1DistanceCm, RunnerModel.Lod2DistanceCm, 4, RunnerModel.Lod3DistanceCm), 1);
	TestEqual(TEXT("Runner02 LOD2 at 40 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(4000.f, RunnerModel.Lod1DistanceCm, RunnerModel.Lod2DistanceCm, 4, RunnerModel.Lod3DistanceCm), 2);
	TestEqual(TEXT("Runner02 LOD3 at 80 m"), OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(8000.f, RunnerModel.Lod1DistanceCm, RunnerModel.Lod2DistanceCm, 4, RunnerModel.Lod3DistanceCm), 3);

	// Spawn 3 Runners and verify mixed Chalk/Reed/Flint assignment with IDENTICAL stats, capsule and hit-zone sizes!
	{
		FActorSpawnParameters PackParams;
		PackParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TSet<uint8> SeenVariants;
		TArray<AOutpostEnemy*> Pack;
		for (int32 i = 0; i < 3; ++i)
		{
			AOutpostEnemy* R = Harness.World->SpawnActor<AOutpostEnemy>(FVector(1200.f + i * 250.f, 0.f, 100.f), FRotator::ZeroRotator, PackParams);
			if (TestNotNull(TEXT("Runner pack member spawned"), R))
			{
				R->Activate(RunnerIdx, FVector(1200.f + i * 250.f, 0.f, 0.f));
				R->ActivateBoneHitZonesForTest();
				SeenVariants.Add(R->GetVisualVariantIndex());
				Pack.Add(R);
			}
		}
		TestEqual(TEXT("Pack of 3 Runners mixes all 3 variants (Chalk, Reed, Flint)"), SeenVariants.Num(), 3);
		if (Pack.Num() == 3)
		{
			Pack[0]->SetVisualVariantForTest(0); // Chalk (1.0)
			Pack[1]->SetVisualVariantForTest(1); // Reed (0.93)
			Pack[2]->SetVisualVariantForTest(2); // Flint (1.07)
			for (int32 i = 1; i < 3; ++i)
			{
				TestTrue(TEXT("All 3 Runner variants have IDENTICAL max health"),
					FMath::IsNearlyEqual(Pack[i]->GetMaxHealth(), Pack[0]->GetMaxHealth(), 0.01f));
				TestTrue(TEXT("All 3 Runner variants have IDENTICAL speed"),
					FMath::IsNearlyEqual(Pack[i]->GetEffectiveSpeed(), Pack[0]->GetEffectiveSpeed(), 0.01f));
				TestTrue(TEXT("All 3 Runner variants have IDENTICAL attack damage"),
					FMath::IsNearlyEqual(Pack[i]->GetEffectiveAttackDamage(), Pack[0]->GetEffectiveAttackDamage(), 0.01f));
				TestTrue(TEXT("All 3 Runner variants keep IDENTICAL collision capsule radius"),
					FMath::IsNearlyEqual(Pack[i]->GetCapsuleComponent()->GetScaledCapsuleRadius(),
						Pack[0]->GetCapsuleComponent()->GetScaledCapsuleRadius(), 0.01f));
				UCapsuleComponent* Z0 = Pack[0]->GetBoneHitZone(0);
				UCapsuleComponent* Zi = Pack[i]->GetBoneHitZone(0);
				TestTrue(TEXT("All 3 Runner variants keep IDENTICAL world-space bone hit-zone radius"),
					Z0 && Zi && FMath::IsNearlyEqual(Zi->GetScaledCapsuleRadius(), Z0->GetScaledCapsuleRadius(), 0.25f));
			}
		}
	}
	TestFalse(TEXT("Runner Idle clip configured"), RunnerModel.AnimIdle.IsEmpty());
	TestFalse(TEXT("Runner Walk clip configured"), RunnerModel.AnimWalk.IsEmpty());
	TestFalse(TEXT("Runner Run clip configured"), RunnerModel.AnimRun.IsEmpty());
	TestFalse(TEXT("Runner ChargeWarn clip configured"), RunnerModel.AnimChargeWarn.IsEmpty());
	TestFalse(TEXT("Runner ChargeRun clip configured"), RunnerModel.AnimChargeRun.IsEmpty());
	TestFalse(TEXT("Runner AttackLunge clip configured"), RunnerModel.AnimAttackLunge.IsEmpty());
	TestFalse(TEXT("Runner HitFront clip configured"), RunnerModel.AnimHitFront.IsEmpty());
	TestFalse(TEXT("Runner HitLeft clip configured"), RunnerModel.AnimHitLeft.IsEmpty());
	TestFalse(TEXT("Runner HitRight clip configured"), RunnerModel.AnimHitRight.IsEmpty());
	TestFalse(TEXT("Runner Stagger clip configured"), RunnerModel.AnimStagger.IsEmpty());
	TestFalse(TEXT("Runner Death clip configured"), RunnerModel.AnimDeath.IsEmpty());
	TestFalse(TEXT("Runner additive Snap clip configured"), RunnerModel.AnimSnap.IsEmpty());
	TestFalse(TEXT("Runner additive Blink clip configured"), RunnerModel.AnimBlink.IsEmpty());
	TestEqual(TEXT("Runner defines 6 Foot IK legs"), RunnerModel.FootIkLegs.Num(), 6);

	int32 RunnerPrimaryParts = 0;
	int32 RunnerFallbackParts = 0;
	for (const FOutpostEnemyBoneHitZoneDef& Zone : RunnerModel.HitZones)
	{
		if (Zone.Breakable && Zone.DetachedMeshPath.Contains(TEXT("SM_Runner02_")))
		{
			RunnerPrimaryParts++;
		}
		if (Zone.Breakable && Zone.FallbackDetachedMeshPath.Contains(TEXT("SM_Beetle_Runner_")))
		{
			RunnerFallbackParts++;
		}
	}
	TestEqual(TEXT("Runner02 defines all 8 SM_Runner02_* breakable part meshes"), RunnerPrimaryParts, 8);
	TestEqual(TEXT("Runner02 keeps all 8 SM_Beetle_Runner_* fallback part meshes"), RunnerFallbackParts, 8);

	// Verify Spitter02 (d4373b6) integration: SK_Spitter02, 11 clips (Spit frame 26 = 0.867 s), muzzle (114.91, 0, 131.54),
	// weakspot (76.68, 0, 71.28), 8 SM_Spitter02_* + fallback parts, and 4 LOD distances (25/40/80 m).
	{
		const FOutpostEnemyModelDef& SpitModel = Data->Enemies()[SpitterIdx].Model;
		TestEqual(TEXT("Spitter02 primary skeletal mesh points to SK_Spitter02"),
			SpitModel.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Spitter/SK_Spitter02.SK_Spitter02")));
		TestEqual(TEXT("Spitter02 fallback skeletal mesh keeps SK_Beetle_Spitter"),
			SpitModel.FallbackSkeletalMeshPath, FString(TEXT("/Game/Enemies/Beetle/Spitter/SK_Beetle_Spitter.SK_Beetle_Spitter")));
		TestEqual(TEXT("Spitter02 defines all 11 AS_Spitter02_* clips"), SpitModel.NamedClips.Num(), 11);
		TestEqual(TEXT("Spitter02 shotFrame == 26"), SpitModel.ShotFrame, 26);
		TestEqual(TEXT("Spitter02 muzzleBone == head"), SpitModel.MuzzleBone, FString(TEXT("head")));
		TestTrue(TEXT("Spitter02 lip_cm_rest loaded as (114.91, 0, 131.54)"),
			SpitModel.MuzzleLocalPos.Num() == 3
			&& FMath::IsNearlyEqual(SpitModel.MuzzleLocalPos[0], 114.91f, 0.05f)
			&& FMath::IsNearlyEqual(SpitModel.MuzzleLocalPos[1], 0.f, 0.05f)
			&& FMath::IsNearlyEqual(SpitModel.MuzzleLocalPos[2], 131.54f, 0.05f));
		TestTrue(TEXT("Spitter02 weak_spot_cm_rest loaded as (76.68, 0, 71.28)"),
			SpitModel.CapsuleLocalPos.Num() == 3
			&& FMath::IsNearlyEqual(SpitModel.CapsuleLocalPos[0], 76.68f, 0.05f)
			&& FMath::IsNearlyEqual(SpitModel.CapsuleLocalPos[1], 0.f, 0.05f)
			&& FMath::IsNearlyEqual(SpitModel.CapsuleLocalPos[2], 71.28f, 0.05f));
		const FOutpostEnemyNamedClipDef* SpitClip = SpitModel.FindNamedClip(FName(TEXT("Spit")));
		TestTrue(TEXT("Spitter02 Spit clip is 45 frames with cue at frame 26 (~0.867 s)"),
			SpitClip && SpitClip->LastFrame == 45 && SpitClip->CueFrame == 26
			&& FMath::IsNearlyEqual(SpitClip->GetCueSeconds(), 26.f / 30.f, 0.005f));
		TestTrue(TEXT("Spitter02 Walk/Run ref speeds match 116 / 531 cm/s"),
			FMath::IsNearlyEqual(SpitModel.WalkRefSpeedCmS, 116.f, 0.1f)
			&& FMath::IsNearlyEqual(SpitModel.RunRefSpeedCmS, 531.f, 0.1f));
		int32 SpitterPrimaryParts = 0;
		int32 SpitterFallbackParts = 0;
		for (const FOutpostEnemyBoneHitZoneDef& Z : SpitModel.HitZones)
		{
			if (Z.Breakable && Z.DetachedMeshPath.Contains(TEXT("SM_Spitter02_")))
			{
				SpitterPrimaryParts++;
			}
			if (Z.Breakable && Z.FallbackDetachedMeshPath.Contains(TEXT("SM_Beetle_Spitter_")))
			{
				SpitterFallbackParts++;
			}
		}
		TestEqual(TEXT("Spitter02 defines all 8 SM_Spitter02_* breakable part meshes"), SpitterPrimaryParts, 8);
		TestEqual(TEXT("Spitter02 keeps all 8 SM_Beetle_Spitter_* fallback part meshes"), SpitterFallbackParts, 8);

		FActorSpawnParameters SpitParams;
		SpitParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* SpitActor = Harness.World->SpawnActor<AOutpostEnemy>(FVector(1600.f, 0.f, 100.f), FRotator::ZeroRotator, SpitParams);
		if (TestNotNull(TEXT("Spitter02 spawned for muzzle & weakspot test"), SpitActor))
		{
			SpitActor->Activate(SpitterIdx, FVector(1600.f, 0.f, 0.f));
			SpitActor->ActivateBoneHitZonesForTest();
			const float BaseScale = SpitModel.MeshScale > 0.f ? SpitModel.MeshScale : SpitActor->GetEffectiveScale();
			const FVector ExpectedLocalMuzzle = FVector(114.91f, 0.f, 131.54f) * BaseScale + FVector(0.f, 0.f, SpitModel.MeshOffsetZ);
			const FVector ExpectedWorldMuzzle = SpitActor->GetActorTransform().TransformPosition(ExpectedLocalMuzzle);
			TestTrue(TEXT("Spitter02 ComputeMuzzleWorldLocation matches lip_cm_rest (114.91, 0, 131.54)"),
				FVector::Dist(SpitActor->ComputeMuzzleWorldLocation(), ExpectedWorldMuzzle) <= 2.f);
			UCapsuleComponent* OrganWeak = SpitActor->GetBoneHitZone(AOutpostEnemy::GetAccessoryPartIndex());
			const FVector ExpectedWeakLocal = FVector(76.68f, 0.f, 71.28f) * BaseScale + FVector(0.f, 0.f, SpitModel.MeshOffsetZ);
			TestTrue(TEXT("Spitter02 weakspot capsule sits at exact authored weak_spot_cm_rest (76.68, 0, 71.28)"),
				OrganWeak && FVector::Dist(OrganWeak->GetRelativeLocation(), ExpectedWeakLocal) <= 2.f);
		}
	}

	// Verify pure data-only variants on runner_old (Elder 1.45) & spitter_caustic (Caustic 1.2) from 661f8eb (zero C++ needed).
	{
		const int32 OldRunnerIdx = Data->FindEnemyIndex(TEXT("runner_old"));
		if (TestTrue(TEXT("runner_old defined"), OldRunnerIdx != INDEX_NONE))
		{
			const FOutpostEnemyDef& OldDef = Data->Enemies()[OldRunnerIdx];
			const FOutpostEnemyModelDef& OldModel = OldDef.Model;
			TestTrue(TEXT("runner_old scale == 1.45 (Elder 661f8eb)"),
				FMath::IsNearlyEqual(OldDef.Scale, 1.45f, 0.005f) && FMath::IsNearlyEqual(OldModel.MeshScale, 1.45f, 0.005f));
			TestEqual(TEXT("runner_old defines single Elder morph variant"), OldModel.MorphVariants.Num(), 1);
			if (OldModel.MorphVariants.Num() == 1)
			{
				const FOutpostEnemyMorphVariantDef& V = OldModel.MorphVariants[0];
				TestEqual(TEXT("runner_old morph target == Elder"), V.MorphTargetName, FString(TEXT("Elder")));
				TestTrue(TEXT("runner_old morph weight == 1.0"), FMath::IsNearlyEqual(V.MorphWeight, 1.0f, 0.001f));
				TestTrue(TEXT("runner_old Elder dye == (0.49, 0.288, 0.77)"),
					V.DyeColor.Num() == 3 && FMath::IsNearlyEqual(V.DyeColor[0], 0.49f, 0.005f)
					&& FMath::IsNearlyEqual(V.DyeColor[1], 0.288f, 0.005f)
					&& FMath::IsNearlyEqual(V.DyeColor[2], 0.77f, 0.005f));
				TestTrue(TEXT("runner_old Elder Emission == 2.3 and Scar/Growth/Resin vectors loaded"),
					V.ScalarParams.Num() == 1 && FMath::IsNearlyEqual(V.ScalarParams[0].Value, 2.3f, 0.01f)
					&& V.VectorParams.Num() == 3);
			}
		}
		const FOutpostEnemyDef& CausticDef = Data->Enemies()[CausticIdx];
		const FOutpostEnemyModelDef& CausticModel = CausticDef.Model;
		TestTrue(TEXT("spitter_caustic scale == 1.2 (Caustic 661f8eb)"),
			FMath::IsNearlyEqual(CausticDef.Scale, 1.2f, 0.005f) && FMath::IsNearlyEqual(CausticModel.MeshScale, 1.2f, 0.005f));
		TestEqual(TEXT("spitter_caustic defines single Caustic morph variant"), CausticModel.MorphVariants.Num(), 1);
		if (CausticModel.MorphVariants.Num() == 1)
		{
			const FOutpostEnemyMorphVariantDef& V = CausticModel.MorphVariants[0];
			TestEqual(TEXT("spitter_caustic morph target == Caustic"), V.MorphTargetName, FString(TEXT("Caustic")));
			TestTrue(TEXT("spitter_caustic morph weight == 1.0"), FMath::IsNearlyEqual(V.MorphWeight, 1.0f, 0.001f));
			TestTrue(TEXT("spitter_caustic Caustic dye == (0.23, 0.61, 0.72)"),
				V.DyeColor.Num() == 3 && FMath::IsNearlyEqual(V.DyeColor[0], 0.23f, 0.005f)
				&& FMath::IsNearlyEqual(V.DyeColor[1], 0.61f, 0.005f)
				&& FMath::IsNearlyEqual(V.DyeColor[2], 0.72f, 0.005f));
			TestTrue(TEXT("spitter_caustic Caustic Emission == 2.64 and Scar/Growth/Resin vectors loaded"),
				V.ScalarParams.Num() == 1 && FMath::IsNearlyEqual(V.ScalarParams[0].Value, 2.64f, 0.01f)
				&& V.VectorParams.Num() == 3);
		}
	}

	// 3. Spawn an enemy whose model hitZones are empty (brood_egg): must NEVER switch to invulnerable real-model mode (A2).
	const int32 EggIdx = Data->FindEnemyIndex(TEXT("brood_egg"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* EmptyZoneEnemy = Harness.World->SpawnActor<AOutpostEnemy>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestTrue(TEXT("brood_egg defined"), EggIdx != INDEX_NONE) || !TestNotNull(TEXT("EmptyZoneEnemy spawned"), EmptyZoneEnemy))
	{
		return false;
	}
	EmptyZoneEnemy->Activate(EggIdx, FVector(0.f, 0.f, 0.f));
	TestFalse(TEXT("Empty model hitZones fail HasValidBoneHitZones guard (A2)"),
		OutpostEnemyAnimRules::HasValidBoneHitZones(EmptyZoneEnemy->Def().Model));
	TestFalse(TEXT("Without valid hitZones / .uasset, enemy stays on placeholder mode"), EmptyZoneEnemy->IsUsingRealModel());
	EmptyZoneEnemy->ActivateBoneHitZonesForTest();
	TestTrue(TEXT("Even after ActivateBoneHitZonesForTest, enemy with empty hitZones stays hittable on placeholders (A2)"),
		EmptyZoneEnemy->GetBossPartMeshes()[0]->IsVisible()
		&& EmptyZoneEnemy->GetBossPartMeshes()[0]->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
	const TArray<TObjectPtr<UStaticMeshComponent>>& Placeholders = EmptyZoneEnemy->GetBossPartMeshes();
	TestTrue(TEXT("Placeholder body mesh remains visible and hittable"),
		Placeholders.IsValidIndex(0) && Placeholders[0] && Placeholders[0]->IsVisible()
		&& EmptyZoneEnemy->FindPart(Placeholders[0]) == 0);

	// 4. Verify real-mesh performance settings (URO + OnlyTickPoseWhenRendered).
	USkeletalMeshComponent* RealMesh = EmptyZoneEnemy->GetRealMesh();
	if (TestNotNull(TEXT("RealMesh component exists"), RealMesh))
	{
		TestEqual(TEXT("RealMesh ticks pose only when rendered (0 server cost)"),
			static_cast<int32>(RealMesh->VisibilityBasedAnimTickOption),
			static_cast<int32>(EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered));
		TestTrue(TEXT("RealMesh enables Update Rate Optimizations (URO)"),
			static_cast<bool>(RealMesh->bEnableUpdateRateOptimizations));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEnemyModelHitZonesAndReuseTest,
	"Outpost.Model.EveryBoneHitZoneAndBreakRestoreOnReuse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostEnemyModelHitZonesAndReuseTest::RunTest(const FString& Parameters)
{
	FModelTestWorld Harness;
	if (!TestTrue(TEXT("Model test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const int32 RunnerIdx = Data ? Data->FindEnemyIndex(TEXT("runner")) : INDEX_NONE;
	if (!TestTrue(TEXT("Runner index valid"), RunnerIdx != INDEX_NONE))
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Runner = Harness.World->SpawnActor<AOutpostEnemy>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Runner spawned"), Runner))
	{
		return false;
	}
	Runner->Activate(RunnerIdx, FVector(0.f, 0.f, 0.f));
	Runner->ApplyStatOverrides(2000.f, 1.f, 616.f, 12.f, 190.f);

	// Use the real imported skeletal model if present on disk; otherwise activate the exact bone hit-zone colliders for headless CI.
	if (!Runner->IsUsingRealModel())
	{
		Runner->ActivateBoneHitZonesForTest();
	}

	const FOutpostEnemyModelDef& Model = Runner->Def().Model;
	TestEqual(TEXT("Runner hit zone count matches ExpectedPartCount (C11)"), Model.HitZones.Num(), Model.ExpectedPartCount);

	// 1. Every single bone hit zone MUST be hit by a REAL OUTPOST_WEAPON_TRACE raycast (C11), resolve via FindPart, ignore camera, and apply damage!
	TArray<int32> BreakableParts;
	for (const FOutpostEnemyBoneHitZoneDef& ZoneDef : Model.HitZones)
	{
		UCapsuleComponent* Zone = Runner->GetBoneHitZone(ZoneDef.Part);
		if (!TestNotNull(FString::Printf(TEXT("BoneHitZone exists for part %d (%s)"), ZoneDef.Part, *ZoneDef.BoneName), Zone))
		{
			continue;
		}
		// Fire a real weapon line trace from outside the capsule toward the zone's world center,
		// ignoring only sibling zone capsules that sit directly in front of this interior/adjacent zone.
		const FVector ZoneCenter = Zone->GetComponentLocation();
		FVector OutwardDir = (ZoneCenter - Runner->GetActorLocation()).GetSafeNormal();
		if (OutwardDir.IsNearlyZero())
		{
			OutwardDir = FVector::UpVector;
		}
		const FVector RayStart = ZoneCenter + OutwardDir * (Zone->GetScaledCapsuleHalfHeight() + Zone->GetScaledCapsuleRadius() + 120.f);
		const FVector RayEnd = ZoneCenter - OutwardDir * 30.f;
		FCollisionQueryParams RayQuery(SCENE_QUERY_STAT(OutpostModelZoneRayTest), false);
		for (const FOutpostEnemyBoneHitZoneDef& OtherDef : Model.HitZones)
		{
			if (OtherDef.Part != ZoneDef.Part)
			{
				if (UCapsuleComponent* OtherZone = Runner->GetBoneHitZone(OtherDef.Part))
				{
					RayQuery.AddIgnoredComponent(OtherZone);
				}
			}
		}
		FHitResult RayHit;
		const bool bRayHit = Harness.World->LineTraceSingleByChannel(RayHit, RayStart, RayEnd, OUTPOST_WEAPON_TRACE, RayQuery);
		TestTrue(FString::Printf(TEXT("Real weapon raycast hits bone zone %s (part %d) (C11)"), *ZoneDef.BoneName, ZoneDef.Part),
			bRayHit && RayHit.GetComponent() == Zone);
		TestEqual(FString::Printf(TEXT("Real weapon raycast resolves FindPart(%s) to part %d (C11)"), *ZoneDef.BoneName, ZoneDef.Part),
			Runner->FindPart(RayHit.GetComponent()), ZoneDef.Part);
		TestEqual(FString::Printf(TEXT("Zone %s ignores camera"), *ZoneDef.BoneName),
			static_cast<int32>(Zone->GetCollisionResponseToChannel(ECC_Camera)),
			static_cast<int32>(ECR_Ignore));
		TestEqual(FString::Printf(TEXT("Zone %s weakspot matches enemies.json"), *ZoneDef.BoneName),
			Runner->IsWeakspot(ZoneDef.Part), ZoneDef.Weakspot);

		const float HpBefore = Runner->GetHealth();
		Runner->ApplyHit(ZoneDef.Part, 5.f, FVector::ForwardVector, 0.f);
		TestTrue(FString::Printf(TEXT("Hit on zone %s reduces HP"), *ZoneDef.BoneName),
			Runner->GetHealth() < HpBefore);

		if (ZoneDef.Breakable)
		{
			BreakableParts.Add(ZoneDef.Part);
		}
	}
	TestEqual(TEXT("All 8 breakable beetle parts tested"), BreakableParts.Num(), 8);

	// 1b. C9: Verify both spitter AND spitter_caustic (role="ranged") select EOutpostEnemyActionClip::Spit!
	const int32 SpitterIdx = Data->FindEnemyIndex(TEXT("spitter"));
	const int32 CausticIdx = Data->FindEnemyIndex(TEXT("spitter_caustic"));
	AOutpostEnemy* Spitter = Harness.World->SpawnActor<AOutpostEnemy>(FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* Caustic = Harness.World->SpawnActor<AOutpostEnemy>(FVector(600.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Spitter spawned"), Spitter) && TestNotNull(TEXT("Caustic spitter spawned"), Caustic)
		&& SpitterIdx != INDEX_NONE && CausticIdx != INDEX_NONE)
	{
		Spitter->Activate(SpitterIdx, FVector(400.f, 0.f, 0.f));
		Caustic->Activate(CausticIdx, FVector(600.f, 0.f, 0.f));
		TestEqual(TEXT("spitter resolves Spit action clip (C9)"),
			static_cast<int32>(Spitter->ResolveDataAttackActionClipRaw()), static_cast<int32>(EOutpostEnemyActionClip::Spit));
		TestEqual(TEXT("spitter_caustic (role=ranged) ALSO resolves Spit action clip (C9)"),
			static_cast<int32>(Caustic->ResolveDataAttackActionClipRaw()), static_cast<int32>(EOutpostEnemyActionClip::Spit));
	}

	// 2. Break all 8 parts (2 vanes + 6 legs) and verify every broken part is hidden and its collider disabled.
	for (int32 Part : BreakableParts)
	{
		Runner->ApplyHit(Part, 80.f, FVector::ForwardVector, 0.f);
		TestTrue(FString::Printf(TEXT("Breakable part %d bit set in BrokenParts"), Part),
			(Runner->GetBrokenPartsMask() & (1u << Part)) != 0);
		TestTrue(FString::Printf(TEXT("Breakable part %d marked hidden on real model"), Part),
			Runner->IsRealPartBrokenOrHidden(Part));
		UCapsuleComponent* Zone = Runner->GetBoneHitZone(Part);
		TestTrue(FString::Printf(TEXT("Broken part %d hit zone collision disabled"), Part),
			Zone && Zone->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}

	// 3. Reuse / respawn the enemy: all 8 broken parts must come back intact and hittable!
	Runner->Activate(RunnerIdx, FVector(200.f, 0.f, 0.f));
	TestEqual(TEXT("Reused enemy has 0 broken parts"), static_cast<int32>(Runner->GetBrokenPartsMask()), 0);
	for (int32 Part : BreakableParts)
	{
		TestFalse(FString::Printf(TEXT("Reused enemy un-hides part %d"), Part),
			Runner->IsRealPartBrokenOrHidden(Part));
		UCapsuleComponent* Zone = Runner->GetBoneHitZone(Part);
		TestTrue(FString::Printf(TEXT("Reused enemy restores part %d collision"), Part),
			Zone && Zone->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEnemyAnimSecondaryIkAndUroTest,
	"Outpost.Model.AnimBlendSecondaryMotionFootIkAndUro",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostEnemyAnimSecondaryIkAndUroTest::RunTest(const FString& Parameters)
{
	// 1. Locomotion blend matches authored Walk (107), Run (492) and ChargeRun (656 cm/s).
	EOutpostLocomotionClip Pri = EOutpostLocomotionClip::Idle, Sec = EOutpostLocomotionClip::Idle;
	float SecW = 0.f, Rate = 0.f;

	OutpostEnemyAnimRules::ComputeLocomotionBlend(0.f, false, 107.f, 492.f, 656.f, Pri, Sec, SecW, Rate);
	TestEqual(TEXT("0 cm/s selects Idle"), static_cast<int32>(Pri), static_cast<int32>(EOutpostLocomotionClip::Idle));

	OutpostEnemyAnimRules::ComputeLocomotionBlend(107.f, false, 107.f, 492.f, 656.f, Pri, Sec, SecW, Rate);
	TestEqual(TEXT("107 cm/s selects Walk"), static_cast<int32>(Pri), static_cast<int32>(EOutpostLocomotionClip::Walk));
	TestTrue(TEXT("107 cm/s Walk play rate is ~1.0"), FMath::IsNearlyEqual(Rate, 1.f, 0.05f));

	OutpostEnemyAnimRules::ComputeLocomotionBlend(616.f, false, 107.f, 492.f, 656.f, Pri, Sec, SecW, Rate);
	TestEqual(TEXT("616 cm/s selects Run"), static_cast<int32>(Pri), static_cast<int32>(EOutpostLocomotionClip::Run));
	TestTrue(TEXT("616 cm/s Run play rate scales to ~1.25x"), FMath::IsNearlyEqual(Rate, 616.f / 492.f, 0.05f));

	OutpostEnemyAnimRules::ComputeLocomotionBlend(656.f, true, 107.f, 492.f, 656.f, Pri, Sec, SecW, Rate);
	TestEqual(TEXT("Charging selects ChargeRun"), static_cast<int32>(Pri), static_cast<int32>(EOutpostLocomotionClip::ChargeRun));
	TestTrue(TEXT("656 cm/s ChargeRun play rate is ~1.0"), FMath::IsNearlyEqual(Rate, 1.f, 0.05f));

	// 2. Directional hit reactions (Front / Left / Right).
	TestEqual(TEXT("Front shot triggers HitFront"),
		static_cast<int32>(OutpostEnemyAnimRules::ComputeHitDirectionClip(FVector::ForwardVector, FVector::RightVector, FVector(-1.f, 0.f, 0.f))),
		static_cast<int32>(EOutpostEnemyActionClip::HitFront));
	TestEqual(TEXT("Left-side shot triggers HitLeft"),
		static_cast<int32>(OutpostEnemyAnimRules::ComputeHitDirectionClip(FVector::ForwardVector, FVector::RightVector, FVector(0.f, 1.f, 0.f))),
		static_cast<int32>(EOutpostEnemyActionClip::HitLeft));
	TestEqual(TEXT("Right-side shot triggers HitRight"),
		static_cast<int32>(OutpostEnemyAnimRules::ComputeHitDirectionClip(FVector::ForwardVector, FVector::RightVector, FVector(0.f, -1.f, 0.f))),
		static_cast<int32>(EOutpostEnemyActionClip::HitRight));

	// 3. Irregular secondary motion in Idle differs per beetle seed and suppresses during attacks/hits/death.
	float JawA = 0.f, TuskA = 0.f, LidA = 0.f, AntA = 0.f;
	float JawB = 0.f, TuskB = 0.f, LidB = 0.f, AntB = 0.f;
	OutpostEnemyAnimRules::ComputeSecondaryMotionOffsets(4.2, 101u, true, JawA, TuskA, LidA, AntA);
	OutpostEnemyAnimRules::ComputeSecondaryMotionOffsets(4.2, 202u, true, JawB, TuskB, LidB, AntB);
	TestTrue(TEXT("Idle secondary motion moves jaw/tusks/antennae"),
		FMath::Abs(JawA) > 0.05f || FMath::Abs(TuskA) > 0.05f || FMath::Abs(AntA) > 0.05f);
	TestTrue(TEXT("Different beetles have distinct secondary motion phases"),
		!FMath::IsNearlyEqual(JawA, JawB, 0.05f) || !FMath::IsNearlyEqual(TuskA, TuskB, 0.05f));

	float SupJaw = 99.f, SupTusk = 99.f, SupLid = 99.f, SupAnt = 99.f;
	OutpostEnemyAnimRules::ComputeSecondaryMotionOffsets(4.2, 101u, false, SupJaw, SupTusk, SupLid, SupAnt);
	TestTrue(TEXT("Secondary motion suppressed during attack/hit/death"),
		SupJaw == 0.f && SupTusk == 0.f && SupLid == 0.f && SupAnt == 0.f);

	// 4. Additive Snap & Blink trigger irregularly over time.
	double NextSnap = 0.0, NextBlink = 0.0;
	uint32 Rng = 0;
	int32 SnapHits = 0, BlinkHits = 0;
	for (int32 Step = 0; Step < 200; ++Step)
	{
		bool bS = false, bB = false;
		OutpostEnemyAnimRules::UpdateAdditiveTriggerSchedule(Step * 0.1, 77u, true, NextSnap, NextBlink, Rng, bS, bB);
		if (bS) { SnapHits++; }
		if (bB) { BlinkHits++; }
	}
	TestTrue(TEXT("Additive Snap triggers multiple times over 20 s"), SnapHits >= 2);
	TestTrue(TEXT("Additive Blink triggers multiple times over 20 s"), BlinkHits >= 3);

	// 5. U5 Foot IK distance fade-out, stance phase and exact 2-bone solver.
	TestTrue(TEXT("Foot IK weight is 1.0 nearby"),
		FMath::IsNearlyEqual(OutpostEnemyAnimRules::ComputeFootIkDistanceWeight(600.f, 1200.f, 1800.f), 1.f, 0.001f));
	const float MidFade = OutpostEnemyAnimRules::ComputeFootIkDistanceWeight(1500.f, 1200.f, 1800.f);
	TestTrue(TEXT("Foot IK fades smoothly between 1200 and 1800 cm"), MidFade > 0.2f && MidFade < 0.8f);
	TestTrue(TEXT("Foot IK weight is 0.0 beyond 1800 cm"),
		FMath::IsNearlyEqual(OutpostEnemyAnimRules::ComputeFootIkDistanceWeight(1900.f, 1200.f, 1800.f), 0.f, 0.001f));

	TestTrue(TEXT("Stance leg grounded at phase 0.2"), OutpostEnemyAnimRules::ComputeFootStanceWeight(0.2f, 0.f, 1.f) > 0.9f);
	TestTrue(TEXT("Swing leg released at phase 0.78"), OutpostEnemyAnimRules::ComputeFootStanceWeight(0.78f, 0.f, 1.f) < 0.05f);

	const FVector Hip(35.f, 44.f, 44.f);
	const FVector Knee(59.f, 83.f, 55.f);
	const FVector Foot(92.f, 82.f, 16.f);
	const float UpperOrig = FVector::Dist(Hip, Knee);
	const float LowerOrig = FVector::Dist(Knee, Foot);
	const FVector RaisedTarget = Foot + FVector(0.f, 0.f, 20.f);
	FVector NewKnee = FVector::ZeroVector, NewFoot = FVector::ZeroVector;
	TestTrue(TEXT("2-bone IK solves raised step cleanly"),
		OutpostEnemyAnimRules::SolveAnalyticalTwoBoneIk(Hip, Knee, Foot, RaisedTarget, NewKnee, NewFoot));
	TestTrue(TEXT("2-bone IK reaches raised target"), FVector::Dist(NewFoot, RaisedTarget) <= 0.5f);
	TestTrue(TEXT("2-bone IK preserves femur length"), FMath::IsNearlyEqual(FVector::Dist(Hip, NewKnee), UpperOrig, 0.25f));
	TestTrue(TEXT("2-bone IK preserves tibia length"), FMath::IsNearlyEqual(FVector::Dist(NewKnee, NewFoot), LowerOrig, 0.25f));

	// 6. UE 5.9 URO LOD frame-skip table configured cleanly.
	FAnimUpdateRateParameters UroParams;
	OutpostEnemyAnimRules::ConfigureAnimUpdateRateParams(&UroParams);
	TestTrue(TEXT("URO uses LOD map"), static_cast<bool>(UroParams.bShouldUseLodMap));
	TestTrue(TEXT("URO interpolates skipped frames"), static_cast<bool>(UroParams.bInterpolateSkippedFrames));
	TestEqual(TEXT("LOD0 skips 0 frames"), UroParams.LODToFrameSkipMap.FindRef(0), 0);
	TestEqual(TEXT("LOD1 skips 1 frame"), UroParams.LODToFrameSkipMap.FindRef(1), 1);
	TestEqual(TEXT("LOD2 skips 2 frames"), UroParams.LODToFrameSkipMap.FindRef(2), 2);
	TestEqual(TEXT("LOD3 skips 4 frames"), UroParams.LODToFrameSkipMap.FindRef(3), 4);

	// 7. C10: Per-frame global Foot-IK trace budget hard-caps 100 nearby beetles cleanly.
	uint64 BudgetFrame = MAX_uint64;
	int32 BudgetUsed = 0;
	int32 AllowedSameFrame = 0;
	for (int32 Req = 0; Req < 600; ++Req)
	{
		if (OutpostEnemyAnimRules::TryConsumeFootIkTraceBudget(100u, BudgetFrame, BudgetUsed, OutpostEnemyAnimRules::DefaultMaxFootIkTracesPerFrame))
		{
			AllowedSameFrame++;
		}
	}
	TestEqual(TEXT("Foot-IK trace budget caps 600 requests in one frame to 24 (C10)"),
		AllowedSameFrame, OutpostEnemyAnimRules::DefaultMaxFootIkTracesPerFrame);
	TestTrue(TEXT("Foot-IK trace budget resets cleanly on next frame (C10)"),
		OutpostEnemyAnimRules::TryConsumeFootIkTraceBudget(101u, BudgetFrame, BudgetUsed, OutpostEnemyAnimRules::DefaultMaxFootIkTracesPerFrame));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostClientDebrisCapAndFadeOutTest,
	"Outpost.Model.ClientDebrisCapAndFadeOut",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostClientDebrisCapAndFadeOutTest::RunTest(const FString& Parameters)
{
	// 1. Fade-out scale curve stays 1.0 before FadeStart (4.5 s) and smoothly fades to 0.01 at 6.0 s.
	TestTrue(TEXT("Debris scale is 1.0 at t=0 s"),
		FMath::IsNearlyEqual(OutpostEnemyAnimRules::ComputeDebrisFadeScaleFactor(0.f), 1.f, 0.001f));
	TestTrue(TEXT("Debris scale is 1.0 at t=4.5 s (FadeStart)"),
		FMath::IsNearlyEqual(OutpostEnemyAnimRules::ComputeDebrisFadeScaleFactor(4.5f), 1.f, 0.001f));
	const float MidFade = OutpostEnemyAnimRules::ComputeDebrisFadeScaleFactor(5.25f);
	TestTrue(FString::Printf(TEXT("Debris scale is ~0.5 mid-fade at 5.25 s (got %.3f)"), MidFade),
		MidFade > 0.45f && MidFade < 0.55f);
	TestTrue(TEXT("Debris scale reaches 0.01 at t=6.0 s"),
		FMath::IsNearlyEqual(OutpostEnemyAnimRules::ComputeDebrisFadeScaleFactor(6.0f), 0.01f, 0.005f));

	// 2. Client-only debris cap enforcement & smooth fade-out lifecycle in a real world.
	FModelTestWorld Harness;
	if (!TestTrue(TEXT("Debris test world created"), Harness.Create()))
	{
		return false;
	}
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Built-in cube mesh available for headless debris test"), CubeMesh))
	{
		return false;
	}
	const int32 Cap = AOutpostDetachedPartActor::GetEffectiveDebrisCap();
	TestTrue(TEXT("Debris cap is positive and bounded"), Cap >= 16 && Cap <= OutpostEnemyAnimRules::DefaultMaxDetachedDebris);

	TWeakObjectPtr<AOutpostDetachedPartActor> FirstPiece;
	AOutpostDetachedPartActor* LastPiece = nullptr;
	for (int32 i = 0; i < Cap + 10; ++i)
	{
		const FTransform Xform(FRotator::ZeroRotator, FVector(i * 40.f, 0.f, 120.f));
		AOutpostDetachedPartActor* Piece = AOutpostDetachedPartActor::SpawnCappedDebris(
			Harness.World, Xform, CubeMesh, nullptr, 1.0f, FVector::ForwardVector, 220.f);
		if (i == 0)
		{
			FirstPiece = Piece;
		}
		LastPiece = Piece;
		if (Piece)
		{
			TestFalse(TEXT("Detached debris actor is strictly client-only (not replicated)"), Piece->GetIsReplicated());
		}
	}
	TestTrue(TEXT("Active debris count never exceeds effective global cap"),
		AOutpostDetachedPartActor::GetActiveDebrisCount(Harness.World) <= Cap);
	TestTrue(TEXT("Oldest debris piece was evicted when exceeding cap (FIFO)"),
		!FirstPiece.IsValid() || FirstPiece->IsActorBeingDestroyed());

	if (TestNotNull(TEXT("Newest debris piece remains alive"), LastPiece))
	{
		const int32 CountBeforeDestroy = AOutpostDetachedPartActor::GetActiveDebrisCount(Harness.World);
		LastPiece->Tick(5.25f);
		TestTrue(TEXT("Debris piece shrinks smoothly during fade-out window"),
			LastPiece->GetDebrisMesh() && LastPiece->GetDebrisMesh()->GetComponentScale().X < 0.65f);
		TestTrue(TEXT("Debris piece disables collision during fade-out"),
			LastPiece->GetDebrisMesh() && LastPiece->GetDebrisMesh()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		LastPiece->Tick(1.0f); // Age 6.25 s >= 6.0 s -> Destroy()
		TestTrue(TEXT("Debris piece destroys itself after fade-out completes"),
			LastPiece->IsActorBeingDestroyed()
			|| AOutpostDetachedPartActor::GetActiveDebrisCount(Harness.World) < CountBeforeDestroy);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBroodHatchlingScaleHatchAndVulnerabilityTest,
	"Outpost.Model.BroodHatchlingScaleHatchAndVulnerability",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBroodHatchlingScaleHatchAndVulnerabilityTest::RunTest(const FString& Parameters)
{
	FModelTestWorld Harness;
	if (!TestTrue(TEXT("Hatchling test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const int32 HatchIdx = Data ? Data->FindEnemyIndex(TEXT("brood_hatchling")) : INDEX_NONE;
	if (!TestTrue(TEXT("brood_hatchling defined in enemies.json"), HatchIdx != INDEX_NONE))
	{
		return false;
	}

	const FOutpostEnemyDef& Def = Data->Enemies()[HatchIdx];
	const FOutpostEnemyModelDef& Model = Def.Model;
	TestTrue(TEXT("Hatchling scale == 0.39 (~107x102x49 cm)"), FMath::IsNearlyEqual(Def.Scale, 0.39f, 0.002f));
	TestTrue(TEXT("Hatchling meshScale == 0.39"), FMath::IsNearlyEqual(Model.MeshScale, 0.39f, 0.002f));
	TestTrue(TEXT("Hatchling meshOffsetZ == -23.4 cm"), FMath::IsNearlyEqual(Model.MeshOffsetZ, -23.4f, 0.1f));
	TestEqual(TEXT("Hatchling skeletal mesh points to SK_Hatchling02"),
		Model.SkeletalMeshPath, FString(TEXT("/Game/Enemies/Hatchling/SK_Hatchling02.SK_Hatchling02")));
	TestEqual(TEXT("Hatchling shares 13 Runner02 clips + 1 Hatch clip = 14 clips"), Model.NamedClips.Num(), 14);
	TestEqual(TEXT("Hatchling shares 11 bone hit zones matching Runner02 skeleton"), Model.HitZones.Num(), 11);

	const FOutpostEnemyNamedClipDef* HatchClip = Model.FindNamedClip(FName(TEXT("Hatch")));
	TestTrue(TEXT("Hatch clip is 32 frames @ 30 Hz (~1.067 s, non-looping)"),
		HatchClip && HatchClip->LastFrame == 32 && !HatchClip->Loop
		&& FMath::IsNearlyEqual(HatchClip->GetDurationSeconds(), 32.f / 30.f, 0.005f));

	// Stride speeds scaled to 0.39 (41.73 / 191.88 / 255.84 cm/s); running at 616 cm/s scales playRate cleanly to ~3.21x.
	TestTrue(TEXT("Hatchling Walk ref speed == 41.73 cm/s"), FMath::IsNearlyEqual(Model.WalkRefSpeedCmS, 41.73f, 0.1f));
	TestTrue(TEXT("Hatchling Run ref speed == 191.88 cm/s"), FMath::IsNearlyEqual(Model.RunRefSpeedCmS, 191.88f, 0.1f));
	EOutpostLocomotionClip Prim = EOutpostLocomotionClip::Idle, Sec = EOutpostLocomotionClip::Idle;
	float SecW = 0.f, Rate = 0.f;
	OutpostEnemyAnimRules::ComputeLocomotionBlend(Def.Speed, false, Model.WalkRefSpeedCmS, Model.RunRefSpeedCmS, Model.ChargeRefSpeedCmS, Prim, Sec, SecW, Rate);
	TestTrue(FString::Printf(TEXT("Hatchling at 616 cm/s scales Run playRate to ~3.21x (got %.2f)"), Rate),
		Prim == EOutpostLocomotionClip::Run && FMath::IsNearlyEqual(Rate, Def.Speed / Model.RunRefSpeedCmS, 0.05f));

	// Spawn a live Hatchling next to a player: scaled collision capsule, Hatch active, vulnerable to shots, does NOT attack during Hatch.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = Harness.World->SpawnActor<AOutpostCharacter>(FVector(100.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* Hatchling = Harness.World->SpawnActor<AOutpostEnemy>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Player spawned"), Player) || !TestNotNull(TEXT("Hatchling spawned"), Hatchling))
	{
		return false;
	}
	Hatchling->Activate(HatchIdx, FVector(0.f, 0.f, 0.f));
	Hatchling->SetQuestEnemyTag(FName(TEXT("Enemy.Boss.BroodHatchling")));

	TestTrue(TEXT("Hatchling collision capsule radius scales to ~18.72 cm (48 * 0.39)"),
		FMath::IsNearlyEqual(Hatchling->GetCapsuleComponent()->GetScaledCapsuleRadius(), 48.f * 0.39f, 0.25f));
	TestTrue(TEXT("Hatchling collision capsule half-height scales to ~23.4 cm (60 * 0.39)"),
		FMath::IsNearlyEqual(Hatchling->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 60.f * 0.39f, 0.25f));
	TestTrue(TEXT("Hatchling enters Hatch state immediately on spawn"), Hatchling->IsHatching());
	TestFalse(TEXT("Hatchling is ALREADY vulnerable during Hatch"), Hatchling->IsInvulnerable());

	// Tick during Hatch with player at 100 cm: must NOT claim attack slot or attack!
	Hatchling->Tick(0.1f);
	TestTrue(TEXT("Hatchling still hatching before 1.067 s"), Hatchling->IsHatching());
	TestNull(TEXT("Hatchling does NOT claim an attack slot during Hatch"), Hatchling->GetClaimedTarget());

	// Shooting the Hatchling during Hatch immediately deals full damage!
	const float HpBefore = Hatchling->GetHealth();
	Hatchling->ApplyHit(0, 35.f, FVector::ForwardVector, 0.f);
	TestTrue(TEXT("Hatchling takes damage while hatching"), Hatchling->GetHealth() < HpBefore - 30.f);

	// After Hatch completes (32 frames = 1.067 s), Hatch state clears so normal hunting/combat starts.
	Hatchling->TickHatchStateForTest(Hatchling->GetHatchEndServerTime() + 0.05);
	TestFalse(TEXT("Hatch state ends cleanly after 32 frames"), Hatchling->IsHatching());

	// Killing another Hatchling mid-Hatch cleanly kills it and clears Hatch state.
	AOutpostEnemy* KilledMidHatch = Harness.World->SpawnActor<AOutpostEnemy>(FVector(300.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Second hatchling spawned"), KilledMidHatch))
	{
		KilledMidHatch->Activate(HatchIdx, FVector(300.f, 0.f, 0.f));
		TestTrue(TEXT("Second hatchling starts hatching"), KilledMidHatch->IsHatching());
		KilledMidHatch->ApplyHit(0, 200.f, FVector::ForwardVector, 0.f);
		TestFalse(TEXT("Hatchling can be killed mid-Hatch"), KilledMidHatch->IsAlive());
		TestFalse(TEXT("Killed hatchling clears Hatch state"), KilledMidHatch->IsHatching());
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBroodEggStatesPulseWeakspotAndCleanupTest,
	"Outpost.Model.BroodEggStatesPulseWeakspotLateJoinAndReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBroodEggStatesPulseWeakspotAndCleanupTest::RunTest(const FString& Parameters)
{
	FModelTestWorld Harness;
	if (!TestTrue(TEXT("BroodEgg test world created"), Harness.Create()))
	{
		return false;
	}
	const UOutpostData* Data = UOutpostData::Find(Harness.World);
	const int32 EggIdx = Data ? Data->FindEnemyIndex(TEXT("brood_egg")) : INDEX_NONE;
	const int32 BroodIdx = Data ? Data->FindEnemyIndex(TEXT("broodmother")) : INDEX_NONE;
	if (!TestTrue(TEXT("brood_egg defined"), EggIdx != INDEX_NONE)
		|| !TestTrue(TEXT("broodmother defined"), BroodIdx != INDEX_NONE))
	{
		return false;
	}

	const FOutpostEnemyDef& EggDef = Data->Enemies()[EggIdx];
	const FOutpostEnemyModelDef& EggModel = EggDef.Model;
	TestTrue(TEXT("BroodEgg02 scale == 1.5"), FMath::IsNearlyEqual(EggDef.Scale, 1.5f, 0.005f));
	TestEqual(TEXT("BroodEgg02 Whole mesh path"), EggModel.EggMeshWholePath, FString(TEXT("/Game/Enemies/BroodEgg/SM_BroodEgg_Whole.SM_BroodEgg_Whole")));
	TestEqual(TEXT("BroodEgg02 Open mesh path"), EggModel.EggMeshOpenPath, FString(TEXT("/Game/Enemies/BroodEgg/SM_BroodEgg_Open.SM_BroodEgg_Open")));
	TestEqual(TEXT("BroodEgg02 Broken mesh path"), EggModel.EggMeshBrokenPath, FString(TEXT("/Game/Enemies/BroodEgg/SM_BroodEgg_Broken.SM_BroodEgg_Broken")));
	TestTrue(TEXT("BroodEgg02 weakspot local pos == (0, 0, 73), radius == 13 before 1.5x scale"),
		EggModel.EggWeakspotLocalPos.Num() == 3
		&& FMath::IsNearlyEqual(EggModel.EggWeakspotLocalPos[2], 73.f, 0.1f)
		&& FMath::IsNearlyEqual(EggModel.EggWeakspotRadiusCm, 13.f, 0.1f));
	TestEqual(TEXT("BroodEgg02 loads all 25 JSON pulse keyframes (0..24 @ 30 Hz = 0.8 s)"), EggModel.EggPulseKeys.Num(), 25);

	// 1. Pulse evaluation accelerates as hatch approaches and hits authored JSON peak (~1.021 / ~1.082 / ~7.0).
	float SxyIdle = 0.f, SzIdle = 0.f, EmIdle = 0.f, SpdIdle = 0.f;
	OutpostEnemyAnimRules::EvaluateEggPulse(EggModel.EggPulseKeys, 30.f, 5.0f, 2.4f, SxyIdle, SzIdle, EmIdle, SpdIdle);
	TestTrue(TEXT("Outside pulse window egg stays at rest (1.0 / 1.0 / 1.6)"),
		FMath::IsNearlyEqual(SxyIdle, 1.f, 0.001f) && FMath::IsNearlyEqual(SzIdle, 1.f, 0.001f) && FMath::IsNearlyEqual(EmIdle, 1.6f, 0.01f));

	float SxyEarly = 0.f, SzEarly = 0.f, EmEarly = 0.f, SpdEarly = 0.f;
	float SxyLate = 0.f, SzLate = 0.f, EmLate = 0.f, SpdLate = 0.f;
	OutpostEnemyAnimRules::EvaluateEggPulse(EggModel.EggPulseKeys, 30.f, 2.0f, 2.4f, SxyEarly, SzEarly, EmEarly, SpdEarly);
	OutpostEnemyAnimRules::EvaluateEggPulse(EggModel.EggPulseKeys, 30.f, 0.2f, 2.4f, SxyLate, SzLate, EmLate, SpdLate);
	TestTrue(TEXT("Pulse accelerates significantly right before hatching (SpdLate > SpdEarly + 0.5)"), SpdLate > SpdEarly + 0.5f);

	float PeakZ = 1.f, PeakEm = 0.f;
	for (int32 Step = 0; Step < 240; ++Step)
	{
		float Xy = 1.f, Z = 1.f, Em = 0.f, Sp = 1.f;
		OutpostEnemyAnimRules::EvaluateEggPulse(EggModel.EggPulseKeys, 30.f, 2.4f - Step * 0.01f, 2.4f, Xy, Z, Em, Sp);
		PeakZ = FMath::Max(PeakZ, Z);
		PeakEm = FMath::Max(PeakEm, Em);
	}
	TestTrue(TEXT("Pulse hits BroodEgg02.json Z peak (~1.082)"), PeakZ >= 1.080f);
	TestTrue(TEXT("Pulse hits BroodEgg02.json Germ emission peak (~7.0)"), PeakEm >= 6.9f);

	// 2. Spawn live egg via Brood Mother: verify Whole -> Pulsing (with scaling weakspot!) -> Open (NoCollision + fading + Hatchling in Hatch!).
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Brood = Harness.World->SpawnActor<AOutpostEnemy>(FVector(-2200.f, 1800.f, -2600.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("BroodMother spawned"), Brood))
	{
		return false;
	}
	Brood->Activate(BroodIdx, FVector(-2200.f, 1800.f, -2600.f));
	Brood->SetQuestEnemyTag(FName(TEXT("Enemy.Boss.Broodmother")));
	UOutpostBossComponent* Boss = Brood->GetBossComponent();
	if (!TestNotNull(TEXT("Brood BossComponent active"), Boss))
	{
		return false;
	}

	TestEqual(TEXT("Solo BroodMother spawns 1 egg cluster"), Boss->ForceSpawnBroodEggsForTest(1), 1);
	AOutpostEnemy* Egg = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (*It != Brood && It->IsBroodEgg())
		{
			Egg = *It;
			break;
		}
	}
	if (!TestNotNull(TEXT("BroodEgg actor spawned"), Egg))
	{
		return false;
	}
	TestEqual(TEXT("Fresh egg starts in Whole state"), static_cast<int32>(Egg->GetEggState()), static_cast<int32>(EOutpostEggState::Whole));
	UCapsuleComponent* WeakZone = Egg->GetEggWeakspotZone();
	if (TestNotNull(TEXT("BroodEgg weakspot zone created"), WeakZone))
	{
		TestEqual(TEXT("Weakspot zone resolves to HeadPart (weakspot)"), Egg->FindPart(WeakZone), 1);
		TestTrue(TEXT("Part 1 is recognized as weakspot"), Egg->IsWeakspot(1));
		TestTrue(TEXT("Weakspot radius at rest == 13 * 1.5 = 19.5 cm"),
			FMath::IsNearlyEqual(WeakZone->GetUnscaledCapsuleRadius(), 19.5f, 0.25f));
		// Floor is at -90 cm (60 * 1.5); weakspot at +73 * 1.5 = +109.5 cm above floor -> +19.5 cm relative Z!
		TestTrue(TEXT("Weakspot rest Z sits at 73 * 1.5 cm above floor (+19.5 cm relative)"),
			FMath::IsNearlyEqual(WeakZone->GetRelativeLocation().Z, 19.5f, 0.5f));
	}

	// Step into pulse danger window (1.5 s before HatchTime): server switches Whole -> Pulsing!
	const double HatchAt = Egg->GetEggHatchServerTime();
	Boss->TickBroodEggsAtTimeForTest(HatchAt - 1.5);
	TestEqual(TEXT("Server transitions egg to Pulsing before hatch"), static_cast<int32>(Egg->GetEggState()), static_cast<int32>(EOutpostEggState::Pulsing));
	Egg->UpdateEggVisuals(HatchAt - 0.35);
	if (WeakZone)
	{
		TestTrue(TEXT("Pulsing egg scales weakspot Z upward along with the pulse"), WeakZone->GetRelativeLocation().Z >= 19.5f);
	}

	// Step past HatchTime: egg transitions to collision-free Open remains (NOT deleted instantly!) and spawns a Hatching broodling!
	Boss->TickBroodEggsAtTimeForTest(HatchAt + 0.1);
	TestTrue(TEXT("Hatched egg remains briefly as Open shell instead of instant deletion"), !Egg->IsActorBeingDestroyed());
	TestEqual(TEXT("Hatched egg enters Open state"), static_cast<int32>(Egg->GetEggState()), static_cast<int32>(EOutpostEggState::Open));
	TestTrue(TEXT("Open egg shell has strictly NoCollision on capsule & weakspot"),
		Egg->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision
		&& (!WeakZone || WeakZone->GetCollisionEnabled() == ECollisionEnabled::NoCollision));
	Egg->UpdateEggVisuals(HatchAt + 2.5);
	TestTrue(TEXT("Open egg shell smoothly fades out over final 1.5 s"), Egg->GetEggCurrentFadeScale() < 0.75f);

	AOutpostEnemy* SpawnedHatchling = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodHatchling")))
		{
			SpawnedHatchling = *It;
			break;
		}
	}
	TestTrue(TEXT("BroodHatchling spawned from Open egg starts in Hatch state"),
		SpawnedHatchling && SpawnedHatchling->IsHatching());

	// 3. Late joiner receiving replicated Open snapshot sees exact same Open state, NoCollision & fade!
	AOutpostEnemy* LateJoinEgg = Harness.World->SpawnActor<AOutpostEnemy>(FVector(-2100.f, 1800.f, -2600.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Late-join egg replica spawned"), LateJoinEgg))
	{
		LateJoinEgg->ApplyReplicatedEggStateForLateJoinerForTest(Egg->GetEnemyState(), HatchAt + 2.5);
		TestEqual(TEXT("Late joiner sees Open egg state"), static_cast<int32>(LateJoinEgg->GetEggState()), static_cast<int32>(EOutpostEggState::Open));
		TestTrue(TEXT("Late joiner sees same faded scale & NoCollision"),
			LateJoinEgg->GetEggCurrentFadeScale() < 0.75f
			&& LateJoinEgg->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}

	// 4. Shooting a fresh egg BEFORE hatch -> Broken state, NoCollision, ZERO hatchlings!
	const int32 HatchedBefore = Boss->GetHatchedEggCount();
	Boss->ForceSpawnBroodEggsForTest(1);
	AOutpostEnemy* SecondEgg = nullptr;
	for (TActorIterator<AOutpostEnemy> It(Harness.World); It; ++It)
	{
		if (*It != Brood && *It != Egg && *It != LateJoinEgg && It->IsBroodEgg() && It->IsAlive())
		{
			SecondEgg = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Second egg spawned for early-destroy check"), SecondEgg))
	{
		SecondEgg->ApplyHit(1, 500.f, FVector::ForwardVector, 0.f);
		TestEqual(TEXT("Destroyed egg enters Broken state"), static_cast<int32>(SecondEgg->GetEggState()), static_cast<int32>(EOutpostEggState::Broken));
		TestTrue(TEXT("Broken egg has strictly NoCollision"),
			SecondEgg->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& (!SecondEgg->GetEggWeakspotZone() || SecondEgg->GetEggWeakspotZone()->GetCollisionEnabled() == ECollisionEnabled::NoCollision));
		Boss->TickBroodEggsAtTimeForTest(HatchAt + 0.2);
		TestEqual(TEXT("Destroyed egg produces ZERO hatchlings"), Boss->GetHatchedEggCount(), HatchedBefore);

		// 5. Boss reset wipes ALL eggs (active + Open/Broken remains) & hatchlings immediately!
		TWeakObjectPtr<AOutpostEnemy> WeakOpenEgg = Egg;
		TWeakObjectPtr<AOutpostEnemy> WeakBrokenEgg = SecondEgg;
		TWeakObjectPtr<AOutpostEnemy> WeakHatchling = SpawnedHatchling;
		Boss->ResetBossEncounter();
		TestFalse(TEXT("Boss reset removes Open egg remains"), WeakOpenEgg.IsValid() && !WeakOpenEgg->IsActorBeingDestroyed());
		TestFalse(TEXT("Boss reset removes Broken egg remains"), WeakBrokenEgg.IsValid() && !WeakBrokenEgg->IsActorBeingDestroyed());
		TestFalse(TEXT("Boss reset removes spawned hatchling"), WeakHatchling.IsValid() && !WeakHatchling->IsActorBeingDestroyed());
	}

	return !HasAnyErrors();
}

#endif
