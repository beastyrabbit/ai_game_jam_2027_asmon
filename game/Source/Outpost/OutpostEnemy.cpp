#include "OutpostEnemy.h"

#include "AI/NavigationSystemBase.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAttack.h"
#include "OutpostAudio.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostDroneData.h"
#include "OutpostEnemyAnim.h"
#include "OutpostGraybox.h"
#include "OutpostInventory.h"
#include "OutpostQuest.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarMaxAttackers(
	TEXT("outpost.MaxAttackersPerPlayer"),
	OutpostEnemyRules::DefaultMaxAttackersPerPlayer,
	TEXT("Maximum number of enemies actively attacking the same player at once"));

static TAutoConsoleVariable<int32> CVarMaxRepathsPerTick(
	TEXT("outpost.MaxRepathsPerTick"),
	16,
	TEXT("Maximum synchronous NavMesh path queries issued per server tick across all enemies"));

static TAutoConsoleVariable<int32> CVarMaxCoverSearchesPerTick(
	TEXT("outpost.MaxCoverSearchesPerTick"),
	8,
	TEXT("Maximum cover searches issued per server tick across all shooters"));

namespace
{
	constexpr float SpatialGridCellSizeCm = 300.f;

	FIntPoint ToGridCell(const FVector& Location)
	{
		return FIntPoint(
			FMath::FloorToInt(Location.X / SpatialGridCellSizeCm),
			FMath::FloorToInt(Location.Y / SpatialGridCellSizeCm));
	}

	struct FOutpostEnemyFrameCache
	{
		TWeakObjectPtr<UWorld> World;
		uint64 Frame = MAX_uint64;
		double WorldTime = -1.0;
		uint32 RefreshCount = 0;
		TArray<AOutpostCharacter*> LivingPlayers;
		TArray<AOutpostEnemy*> FallenEnemies;
		TMap<FIntPoint, TArray<AOutpostEnemy*>> EnemyGrid;
		int32 RepathsThisTick = 0;
		int32 CoverSearchesThisTick = 0;

		void RefreshIfNeeded(UWorld* InWorld)
		{
			if (!InWorld)
			{
				return;
			}
			const double Now = InWorld->GetTimeSeconds();
			if (World.Get() == InWorld && Frame == GFrameCounter && FMath::IsNearlyEqual(WorldTime, Now))
			{
				return;
			}
			const bool bWorldChanged = World.Get() != InWorld;
			World = InWorld;
			Frame = GFrameCounter;
			WorldTime = Now;
			RefreshCount++;
			RepathsThisTick = 0;
			CoverSearchesThisTick = 0;
			LivingPlayers.Reset();
			FallenEnemies.Reset();

			// Reuse TArray bucket allocations across frames instead of reallocating every tick; prune periodically.
			if (bWorldChanged || (RefreshCount % 300 == 0))
			{
				EnemyGrid.Reset();
			}
			else
			{
				for (TPair<FIntPoint, TArray<AOutpostEnemy*>>& Pair : EnemyGrid)
				{
					Pair.Value.Reset();
				}
			}

			for (TActorIterator<AOutpostCharacter> It(InWorld); It; ++It)
			{
				if (AOutpostEnemy::IsTargetableCombatPlayer(*It))
				{
					LivingPlayers.Add(*It);
				}
			}
			for (TActorIterator<AOutpostEnemy> It(InWorld); It; ++It)
			{
				if (It->IsAlive())
				{
					EnemyGrid.FindOrAdd(ToGridCell(It->GetActorLocation())).Add(*It);
				}
				else if (!It->IsDismembered() && It->GetReviveCount() < OutpostEnemyRules::MaxRevivesPerEnemy)
				{
					FallenEnemies.Add(*It);
				}
			}
		}
	};

	FOutpostEnemyFrameCache& GetEnemyFrameCache(UWorld* World)
	{
		static FOutpostEnemyFrameCache Cache;
		Cache.RefreshIfNeeded(World);
		return Cache;
	}

	double GetSharedEnemyServerTime(const UWorld* World)
	{
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}
}

AOutpostEnemy::AOutpostEnemy()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(20.f);
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(48.f, 60.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0, 600, 0);
	Move->MaxAcceleration = 3200.f;
	Move->UpdateNavAgent(*GetCapsuleComponent());

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(GetCapsuleComponent());

	RealMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RealMesh"));
	RealMesh->SetupAttachment(GetCapsuleComponent());
	RealMesh->SetVisibility(false);
	RealMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RealMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	RealMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	// Performance (Auftrag 6b / U5): zero animation/bone evaluation on dedicated servers (300 enemies),
	// and built-in UE 5.9 URO frame skipping across LOD0..LOD3 on clients (40+ runners @ 60 FPS).
	RealMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	RealMesh->bEnableUpdateRateOptimizations = true;
	RealMesh->OnAnimUpdateRateParamsCreated.BindStatic(&OutpostEnemyAnimRules::ConfigureAnimUpdateRateParams);
	RealMesh->SetAnimInstanceClass(UOutpostEnemyAnimInstance::StaticClass());

	EggStaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EggStaticMesh"));
	EggStaticMesh->SetupAttachment(GetCapsuleComponent());
	EggStaticMesh->SetVisibility(false);
	EggStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EggStaticMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	EggStaticMesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
	EggStaticMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	EggWeakspotZone = CreateDefaultSubobject<UCapsuleComponent>(TEXT("EggWeakspotZone"));
	EggWeakspotZone->SetupAttachment(GetCapsuleComponent());
	EggWeakspotZone->InitCapsuleSize(13.f, 13.f);
	EggWeakspotZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EggWeakspotZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	EggWeakspotZone->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
	EggWeakspotZone->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	RangeTargetStaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RangeTargetStaticMesh"));
	RangeTargetStaticMesh->SetupAttachment(GetCapsuleComponent());
	RangeTargetStaticMesh->SetVisibility(false);
	RangeTargetStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RangeTargetStaticMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	RangeTargetStaticMesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
	RangeTargetStaticMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Boss = CreateDefaultSubobject<UOutpostBossComponent>(TEXT("Boss"));

	CapsulePointLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CapsulePointLight"));
	CapsulePointLight->SetupAttachment(Visual);
	CapsulePointLight->SetCastShadows(false);
	CapsulePointLight->SetVisibility(false);
	CapsulePointLight->SetIntensity(0.f);
	CapsulePointLight->SetAttenuationRadius(260.f);
}

void AOutpostEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostEnemy, State);
}

const FOutpostEnemyDef& AOutpostEnemy::Def() const
{
	return UOutpostData::Get(this).Enemies()[State.DefIndex];
}

FLinearColor AOutpostEnemy::Color(const TArray<float>& Rgb) const
{
	return Rgb.Num() == 3 ? FLinearColor(Rgb[0], Rgb[1], Rgb[2]) : FLinearColor::Gray;
}

void AOutpostEnemy::BeginPlay()
{
	Super::BeginPlay();
	BuildParts();
	ResetParts();
	if (IsBroodEgg())
	{
		UpdateEggVisuals();
	}
	else if (State.bDead)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

void AOutpostEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelReviveChannel();
	SetClaimedTarget(nullptr);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PendingBiteTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void AOutpostEnemy::BuildParts()
{
	using namespace OutpostShapes;
	const FLinearColor Grey = FLinearColor::Gray;
	auto Make = [&](EShape Shape, const FVector& Location, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* PartMesh = Add(this, Visual, Shape, Location, Size, Grey, Rotation);
		PartMeshes.Add(PartMesh);
		const FTransform Rel = PartMesh->GetRelativeTransform();
		Parts.Add({PartMesh, Rel, Rel});
	};
	Make(EShape::Sphere, FVector(0, 0, 0), FVector(130, 75, 62));
	Make(EShape::Sphere, FVector(72, 0, 14), FVector(52, 46, 42));
	Make(EShape::Sphere, FVector(-8, -30, 16), FVector(104, 34, 48));
	Make(EShape::Sphere, FVector(-8, 30, 16), FVector(104, 34, 48));
	Make(EShape::Sphere, FVector(-20, 0, 30), FVector(92, 58, 34));
	Make(EShape::Cone, FVector(36, -42, -30), FVector(20, 20, 66), FRotator(0, 0, 160));
	Make(EShape::Cone, FVector(36, 42, -30), FVector(20, 20, 66), FRotator(0, 0, -160));
	Make(EShape::Cone, FVector(-36, -42, -30), FVector(20, 20, 66), FRotator(0, 0, 160));
	Make(EShape::Cone, FVector(-36, 42, -30), FVector(20, 20, 66), FRotator(0, 0, -160));
	// Role-specific weakspot accessory (acid sac, amber capsule, spore pods) and gear (staff, rifle).
	Make(EShape::Sphere, FVector(-20, 0, 44), FVector(64, 54, 48));
	Make(EShape::Cylinder, FVector(34, 34, 30), FVector(12, 12, 130));
	// Extra rear-leg placeholder slots (hidden on placeholder beetles; mapped 1:1 on real 6-legged beetle models).
	Make(EShape::Cone, FVector(-54, -36, -30), FVector(18, 18, 60), FRotator(0, 0, 160));
	Make(EShape::Cone, FVector(-54, 36, -30), FVector(18, 18, 60), FRotator(0, 0, -160));
	check(Parts.Num() == PartCount);

	// Bone-attached hit-zone capsules for real skeletal models (one per Part index; dormant while placeholder is active).
	BoneHitZones.Reset(PartCount);
	for (int32 i = 0; i < PartCount; ++i)
	{
		UCapsuleComponent* Zone = NewObject<UCapsuleComponent>(this, *FString::Printf(TEXT("BoneHitZone_%d"), i));
		Zone->InitCapsuleSize(20.f, 28.f);
		Zone->SetCollisionObjectType(ECC_WorldDynamic);
		Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
		Zone->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
		Zone->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Zone->SetHiddenInGame(true);
		Zone->SetupAttachment(RealMesh);
		Zone->RegisterComponent();
		BoneHitZones.Add(Zone);
	}

	if (GetNetMode() == NM_DedicatedServer && RealMesh)
	{
		// Dedicated servers never tick skeletal animation or evaluate bones for 300 enemies.
		RealMesh->SetComponentTickEnabled(false);
	}

	// Shepherd hose (amber capsule -> staff) and golden revival beam (visual-only, non-hittable).
	ReviveHoseMesh = Add(this, Visual, EShape::Cylinder, FVector(12, 37, 56), FVector(6, 6, 48), FLinearColor(0.25f, 0.22f, 0.16f), FRotator(48, 0, 8));
	ReviveHoseMesh->SetCastShadow(false);
	ReviveHoseMesh->SetVisibility(false);

	ReviveBeamMesh = Add(this, GetRootComponent(), EShape::Cylinder, FVector::ZeroVector, FVector(14, 14, 100), FLinearColor(1.0f, 0.78f, 0.15f));
	ReviveBeamMesh->SetCastShadow(false);
	ReviveBeamMesh->SetVisibility(false);
}

bool AOutpostEnemy::IsWeakspot(int32 Part) const
{
	if (Boss && Boss->IsActiveBoss())
	{
		return Boss->IsHitZoneWeakspot(Part);
	}
	if ((bUsingRealModel || bSyntheticBoneZonesActive) && !Def().Model.HitZones.IsEmpty())
	{
		const FOutpostEnemyBoneHitZoneDef* Zone = Def().Model.HitZones.FindByPredicate(
			[Part](const FOutpostEnemyBoneHitZoneDef& Z) { return Z.Part == Part; });
		if (Zone)
		{
			return Zone->Weakspot;
		}
	}
	if (Part == HeadPart)
	{
		return true;
	}
	return Part == AccessoryPart && Def().HasWeakspotAccessory && IsAccessoryIntact();
}

UOutpostEnemyAnimInstance* AOutpostEnemy::GetEnemyAnimInstance() const
{
	return RealMesh ? Cast<UOutpostEnemyAnimInstance>(RealMesh->GetAnimInstance()) : nullptr;
}

uint8 AOutpostEnemy::ResolveDataAttackActionClipRaw() const
{
	// C9: Data-driven clip selection works for spitter, spitter_caustic (role="ranged") and any future spitter variant.
	const EOutpostEnemyActionClip Clip = !Def().Model.AnimSpit.IsEmpty()
		? EOutpostEnemyActionClip::Spit
		: EOutpostEnemyActionClip::AttackLunge;
	return static_cast<uint8>(Clip);
}

void AOutpostEnemy::NotifyClientDataAttackStarted()
{
	if (State.bDead || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	const bool bIsShooterShot = Model.ShotFrame > 0 && !Model.MuzzleBone.IsEmpty() && Model.ReloadSeconds > 0.f;
	const bool bIsSpitterShot = Model.ShotFrame > 0 && !Model.MuzzleBone.IsEmpty() && !Model.AnimSpit.IsEmpty();
	if (bIsShooterShot || bIsSpitterShot)
	{
		if (const UWorld* World = GetWorld())
		{
			const float CueDelay = static_cast<float>(Model.ShotFrame) / 30.f; // Shooter frame 32 (1.067 s) / Spitter frame 26 (0.867 s)
			PendingMuzzleShotTime = World->GetTimeSeconds() + static_cast<double>(CueDelay);
		}
	}
	if (!bUsingRealModel)
	{
		return;
	}
	if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
	{
		if (bIsShooterShot)
		{
			AnimInst->TriggerShooterShotSequence();
		}
		else
		{
			AnimInst->TriggerActionClip(static_cast<EOutpostEnemyActionClip>(ResolveDataAttackActionClipRaw()), true);
		}
	}
}

FVector AOutpostEnemy::ComputeMuzzleWorldLocation() const
{
	const FOutpostEnemyModelDef& Model = Def().Model;
	if (bUsingRealModel && RealMesh && !Model.MuzzleBone.IsEmpty())
	{
		const FName BoneName(*Model.MuzzleBone);
		if (RealMesh->GetBoneIndex(BoneName) != INDEX_NONE)
		{
			const FVector LocalOff = bHasCachedMuzzleBoneOffset
				? CachedMuzzleBoneLocalOffset
				: (Model.MuzzleBoneOffset.Num() == 3
					? FVector(Model.MuzzleBoneOffset[0], Model.MuzzleBoneOffset[1], Model.MuzzleBoneOffset[2])
					: FVector::ZeroVector);
			return RealMesh->GetSocketTransform(BoneName, RTS_World).TransformPosition(LocalOff);
		}
	}
	if (Model.MuzzleLocalPos.Num() == 3)
	{
		const float Scale = Model.MeshScale > 0.f ? Model.MeshScale : GetEffectiveScale();
		const float CapsuleHalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 60.f;
		const float OffsetZ = Model.MeshOffsetZ != 0.f ? Model.MeshOffsetZ : -CapsuleHalfH;
		const FVector LocalMuzzle = FVector(Model.MuzzleLocalPos[0], Model.MuzzleLocalPos[1], Model.MuzzleLocalPos[2]) * Scale + FVector(0.f, 0.f, OffsetZ);
		return GetActorTransform().TransformPosition(LocalMuzzle);
	}
	if (Parts.IsValidIndex(GearPart) && Parts[GearPart].Mesh)
	{
		return Parts[GearPart].Mesh->GetComponentLocation() + GetActorForwardVector() * (75.f * GetEffectiveScale());
	}
	return GetActorLocation() + GetActorForwardVector() * 90.f;
}

void AOutpostEnemy::PlayShooterMuzzleEffects()
{
	if (GetNetMode() == NM_DedicatedServer || State.bDead)
	{
		return;
	}
	const FVector MuzzleLoc = ComputeMuzzleWorldLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal();
	// Loud rifle bang + bright muzzle flash + smoke puff at gear muzzle (Shooter02.json: [164.3, -24, 96]).
	UOutpostAudio::Play(this, TEXT("rifle"), &MuzzleLoc, 0.95f, 0.06f);
	if (!OutpostShapes::ReducedEffects())
	{
		OutpostShapes::Splash(GetWorld(), MuzzleLoc, Forward, FLinearColor(1.0f, 0.78f, 0.28f), 7, 14.f);
		OutpostShapes::Splash(GetWorld(), MuzzleLoc + Forward * 18.f, Forward + FVector(0.f, 0.f, 0.45f), FLinearColor(0.58f, 0.56f, 0.52f), 5, 22.f);
	}
}

void AOutpostEnemy::PlaySpitterMuzzleEffects()
{
	if (GetNetMode() == NM_DedicatedServer || State.bDead)
	{
		return;
	}
	const FVector MuzzleLoc = ComputeMuzzleWorldLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal();
	const FLinearColor AcidCol = Color(Def().AccentColor);
	UOutpostAudio::Play(this, TEXT("crack"), &MuzzleLoc, 0.65f, 0.14f);
	if (!OutpostShapes::ReducedEffects())
	{
		OutpostShapes::Splash(GetWorld(), MuzzleLoc, Forward + FVector(0.f, 0.f, 0.35f), AcidCol, 8, 16.f);
	}
}

bool AOutpostEnemy::IsLegPart(int32 Part) const
{
	return (Part >= FirstLeg && Part < AccessoryPart) || Part == RearLegLeftPart || Part == RearLegRightPart;
}

bool AOutpostEnemy::IsBreakablePart(int32 Part) const
{
	return (Part >= FirstPlate && Part < AccessoryPart) || Part == AccessoryPart || Part == RearLegLeftPart || Part == RearLegRightPart;
}

bool AOutpostEnemy::IsRealPartBrokenOrHidden(int32 Part) const
{
	return Part >= 0 && Part < 16 && (RealHiddenPartsMask & (1u << Part)) != 0;
}

void AOutpostEnemy::InitPartHealthFromDef()
{
	for (int32 i = 0; i < PartCount; ++i)
	{
		PartHealth[i] = IsLegPart(i) ? 45.f : 20.f;
	}
	PartHealth[BodyPart] = 0.f;
	PartHealth[HeadPart] = 0.f;
	PartHealth[AccessoryPart] = Def().HasWeakspotAccessory ? FMath::Max(10.f, Def().AccessoryHealth) : 0.f;
	PartHealth[GearPart] = 0.f;
	for (const FOutpostEnemyBoneHitZoneDef& Zone : Def().Model.HitZones)
	{
		if (Zone.Part >= 0 && Zone.Part < PartCount)
		{
			PartHealth[Zone.Part] = Zone.Breakable ? FMath::Max(0.f, Zone.PartHealth) : 0.f;
		}
	}
}

void AOutpostEnemy::SetPlaceholderVisualVisible(bool bVisible)
{
	if (Visual)
	{
		Visual->SetVisibility(bVisible, true);
	}
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		if (!Parts[i].Mesh)
		{
			continue;
		}
		if (!bVisible)
		{
			Parts[i].Mesh->SetVisibility(false);
			Parts[i].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void AOutpostEnemy::BindBoneHitZones(bool bAttachToRealMesh)
{
	const FOutpostEnemyModelDef& Model = Def().Model;
	for (int32 i = 0; i < BoneHitZones.Num(); ++i)
	{
		if (UCapsuleComponent* Zone = BoneHitZones[i])
		{
			Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Zone->AttachToComponent(RealMesh ? static_cast<USceneComponent*>(RealMesh.Get()) : GetCapsuleComponent(),
				FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			Zone->SetRelativeTransform(FTransform::Identity);
		}
	}
	if (!bAttachToRealMesh && !bSyntheticBoneZonesActive)
	{
		return;
	}
	for (const FOutpostEnemyBoneHitZoneDef& ZoneDef : Model.HitZones)
	{
		if (!BoneHitZones.IsValidIndex(ZoneDef.Part) || !BoneHitZones[ZoneDef.Part])
		{
			continue;
		}
		UCapsuleComponent* Zone = BoneHitZones[ZoneDef.Part];
		const FName BoneFName = ZoneDef.BoneName.IsEmpty() ? NAME_None : FName(*ZoneDef.BoneName);
		const bool bHasBone = bAttachToRealMesh && RealMesh && !BoneFName.IsNone() && RealMesh->GetBoneIndex(BoneFName) != INDEX_NONE;
		USceneComponent* ParentComp = (bAttachToRealMesh && RealMesh) ? static_cast<USceneComponent*>(RealMesh.Get()) : GetCapsuleComponent();
		Zone->AttachToComponent(ParentComp, FAttachmentTransformRules::KeepRelativeTransform, bHasBone ? BoneFName : NAME_None);
		Zone->SetCapsuleSize(FMath::Max(6.f, ZoneDef.CapsuleRadius), FMath::Max(8.f, ZoneDef.CapsuleHalfHeight));
		FVector Loc = ZoneDef.Offset.Num() == 3 ? FVector(ZoneDef.Offset[0], ZoneDef.Offset[1], ZoneDef.Offset[2]) : FVector::ZeroVector;
		// When bone socket is absent (e.g. synthetic test or fallback without skeleton), honor authored rest-pose capsule coords
		// from Shepherd02.json so the capsule hit zone stays locked to the exact shoulder position even at far distance.
		if (ZoneDef.Part == AccessoryPart && Model.CapsuleLocalPos.Num() == 3)
		{
			if (bHasBone && RealMesh)
			{
				const FVector RestWeakspot(Model.CapsuleLocalPos[0], Model.CapsuleLocalPos[1], Model.CapsuleLocalPos[2]);
				Loc = RealMesh->GetSocketTransform(BoneFName, RTS_Component).InverseTransformPosition(RestWeakspot);
			}
			else
			{
				const float BaseScale = Model.MeshScale > 0.f ? Model.MeshScale : GetEffectiveScale();
				const float CapsuleHalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 60.f;
				const float OffsetZ = Model.UseWorldMatrixPlacement ? 0.f : (Model.MeshOffsetZ != 0.f ? Model.MeshOffsetZ : -CapsuleHalfH);
				Loc = FVector(Model.CapsuleLocalPos[0], Model.CapsuleLocalPos[1], Model.CapsuleLocalPos[2]) * BaseScale + FVector(0.f, 0.f, OffsetZ);
			}
		}
		const FRotator Rot = ZoneDef.Rotation.Num() == 3 ? FRotator(ZoneDef.Rotation[0], ZoneDef.Rotation[1], ZoneDef.Rotation[2]) : FRotator::ZeroRotator;
		Zone->SetRelativeLocationAndRotation(Loc, Rot);
		const bool bBroken = (State.BrokenParts & (1u << ZoneDef.Part)) != 0;
		Zone->SetCollisionEnabled(bBroken ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

void AOutpostEnemy::ConfigureRealModelOrFallback()
{
	const FOutpostEnemyDef& D = Def();
	const FOutpostEnemyModelDef& Model = D.Model;
	RealHiddenPartsMask = 0;

	// A2: Never switch to real model when enemies.json has no valid bone hit zones (would make the enemy invulnerable!).
	const bool bHasValidZones = OutpostEnemyAnimRules::HasValidBoneHitZones(Model, PartCount);
	FString ResolvedMeshPath;
	USkeletalMesh* LoadedMesh = nullptr;
	bool bUsedFallbackMesh = false;
	if (bHasValidZones && RealMesh)
	{
		if (!Model.SkeletalMeshPath.IsEmpty())
		{
			LoadedMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(Model.SkeletalMeshPath);
			if (LoadedMesh)
			{
				ResolvedMeshPath = Model.SkeletalMeshPath;
			}
		}
		if (!LoadedMesh && !Model.FallbackSkeletalMeshPath.IsEmpty())
		{
			LoadedMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(Model.FallbackSkeletalMeshPath);
			if (LoadedMesh)
			{
				ResolvedMeshPath = Model.FallbackSkeletalMeshPath;
				bUsedFallbackMesh = true;
			}
		}
	}

	if (!LoadedMesh || !RealMesh)
	{
		if (bHasValidZones && !Model.SkeletalMeshPath.IsEmpty() && RealMesh)
		{
			static TSet<FString> WarnedMissingModels;
			if (!WarnedMissingModels.Contains(Model.SkeletalMeshPath))
			{
				WarnedMissingModels.Add(Model.SkeletalMeshPath);
				UE_LOG(LogTemp, Warning, TEXT("OutpostEnemy: Model '%s' for '%s' is missing; using placeholder fallback."),
					*Model.SkeletalMeshPath, *D.Id);
			}
		}
		const bool bKeepSyntheticZones = bSyntheticBoneZonesActive && bHasValidZones;
		bUsingRealModel = false;
		bUsedFallbackRealMesh = false;
		bHasCachedMuzzleBoneOffset = false;
		bSyntheticBoneZonesActive = bKeepSyntheticZones;
		LoadedRealMeshPath.Reset();
		if (Visual)
		{
			if (bKeepSyntheticZones)
			{
				SetPlaceholderVisualVisible(false);
			}
			else
			{
				// Restore placeholder root visibility (child visibility was already configured by ResetParts / ConfigureBossVisuals).
				Visual->SetVisibility(true, false);
			}
		}
		if (RealMesh)
		{
			RealMesh->SetVisibility(false);
			RealMesh->SetComponentTickEnabled(false);
		}
		BindBoneHitZones(false);
		ApplyVisualMorphVariant();
		UpdateCapsulePointLight();
		return;
	}

	bUsingRealModel = true;
	bUsedFallbackRealMesh = bUsedFallbackMesh;
	bSyntheticBoneZonesActive = false;
	SetPlaceholderVisualVisible(false);

	if (!LoadedRealMeshPath.Equals(ResolvedMeshPath, ESearchCase::CaseSensitive))
	{
		RealMesh->SetSkeletalMesh(LoadedMesh, true);
		LoadedRealMeshPath = ResolvedMeshPath;
	}
	// Populate rest-pose bone transforms once so bone-bound hit zones (e.g. Shepherd capsule at far LOD or Dedicated Server)
	// immediately sit at their exact authored positions even when skeletal ticking is disabled.
	RealMesh->RefreshBoneTransforms();
	bHasCachedMuzzleBoneOffset = false;
	if (!Model.MuzzleBone.IsEmpty() && Model.MuzzleLocalPos.Num() == 3)
	{
		const FName MuzzleFName(*Model.MuzzleBone);
		if (RealMesh->GetBoneIndex(MuzzleFName) != INDEX_NONE)
		{
			const FVector RestMuzzle(Model.MuzzleLocalPos[0], Model.MuzzleLocalPos[1], Model.MuzzleLocalPos[2]);
			CachedMuzzleBoneLocalOffset = RealMesh->GetSocketTransform(MuzzleFName, RTS_Component).InverseTransformPosition(RestMuzzle);
			bHasCachedMuzzleBoneOffset = true;
		}
	}
	const FString& EffectiveMatPath = (bUsedFallbackMesh && !Model.FallbackMaterialPath.IsEmpty())
		? Model.FallbackMaterialPath
		: Model.MaterialPath;
	if (UMaterialInterface* Mat = OutpostEnemyAnimRules::TryLoadOptionalAsset<UMaterialInterface>(EffectiveMatPath))
	{
		for (int32 Slot = 0; Slot < RealMesh->GetNumMaterials(); ++Slot)
		{
			RealMesh->SetMaterial(Slot, Mat);
		}
	}

	const float CapsuleHalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 60.f;
	const float BaseScale = Model.MeshScale > 0.f ? Model.MeshScale : 1.f;
	if (Model.UseWorldMatrixPlacement)
	{
		// Authoritative world-matrix models (e.g. Mater.json) keep Identity relative transform so ue_world_matrix applies strictly ONCE.
		RealMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		RealMesh->SetRelativeScale3D(FVector(BaseScale));
	}
	else
	{
		const float QuestScaleRatio = (State.ScaleOverride > 0.f && D.Scale > 0.f) ? (State.ScaleOverride / D.Scale) : 1.f;
		const float EffectiveMeshScale = BaseScale * QuestScaleRatio;
		const float OffsetZ = Model.MeshOffsetZ != 0.f ? Model.MeshOffsetZ : -CapsuleHalfH;
		RealMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, OffsetZ), FRotator(0.f, Model.MeshYawOffset, 0.f));
		RealMesh->SetRelativeScale3D(FVector(EffectiveMeshScale));
	}
	RealMesh->SetVisibility(GetNetMode() != NM_DedicatedServer);
	RealMesh->SetComponentTickEnabled(GetNetMode() != NM_DedicatedServer);

	// Restore every breakable bone on reuse/respawn before re-applying any currently broken bits.
	for (const FOutpostEnemyBoneHitZoneDef& ZoneDef : Model.HitZones)
	{
		if (ZoneDef.Breakable && !ZoneDef.BoneName.IsEmpty())
		{
			RealMesh->UnHideBoneByName(FName(*ZoneDef.BoneName));
		}
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
		{
			AnimInst->ConfigureFromModelDef(Model, GetUniqueID());
		}
	}

	BindBoneHitZones(true);
	SyncBrokenPartsOnRealModel(0, FVector::UpVector);
	ApplyVisualMorphVariant();
	UpdateCapsulePointLight();
}

void AOutpostEnemy::SetVisualVariantForTest(uint8 InVariantIndex)
{
	const FOutpostEnemyState Old = State;
	const int32 VariantCount = Def().Model.MorphVariants.Num();
	State.VisualVariantIndex = VariantCount > 0 ? static_cast<uint8>(InVariantIndex % VariantCount) : 0;
	ApplyVisualMorphVariant();
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	(void)Old;
}

void AOutpostEnemy::ApplyVisualMorphVariant()
{
	const FOutpostEnemyDef& D = Def();
	const FOutpostEnemyModelDef& Model = D.Model;
	const FOutpostEnemyMorphVariantDef* Variant = Model.FindMorphVariant(State.VisualVariantIndex);
	const float VariantScale = (Variant && Variant->VisualScale > 0.f) ? FMath::Clamp(Variant->VisualScale, 0.5f, 1.5f) : 1.f;
	const FLinearColor DyeLinear = (Variant && Variant->DyeColor.Num() == 3)
		? FLinearColor(Variant->DyeColor[0], Variant->DyeColor[1], Variant->DyeColor[2], 1.f)
		: FLinearColor::White;

	if (bUsingRealModel && RealMesh)
	{
		RealMesh->ClearMorphTargets();
		if (Variant)
		{
			if (!Variant->MorphTargetName.IsEmpty() && Variant->MorphWeight > 0.f)
			{
				RealMesh->SetMorphTarget(FName(*Variant->MorphTargetName), Variant->MorphWeight, true);
			}
			for (const FOutpostMorphWeightDef& Extra : Variant->ExtraMorphs)
			{
				if (!Extra.Name.IsEmpty() && Extra.Weight > 0.f)
				{
					RealMesh->SetMorphTarget(FName(*Extra.Name), Extra.Weight, true);
				}
			}
		}

		// Visual-only scale: counter-scale attached BoneHitZones by 1/VariantScale so hit-zone sizes stay 100% identical across all 3 variants!
		if (!Model.UseWorldMatrixPlacement)
		{
			const float BaseScale = Model.MeshScale > 0.f ? Model.MeshScale : 1.f;
			const float QuestScaleRatio = (State.ScaleOverride > 0.f && D.Scale > 0.f) ? (State.ScaleOverride / D.Scale) : 1.f;
			RealMesh->SetRelativeScale3D(FVector(BaseScale * QuestScaleRatio * VariantScale));
			const float InvVariant = 1.f / FMath::Max(0.1f, VariantScale);
			for (UCapsuleComponent* Zone : BoneHitZones)
			{
				if (Zone && Zone->GetAttachParent() == RealMesh)
				{
					Zone->SetRelativeScale3D(FVector(InvVariant));
				}
			}
		}

		// Apply linear RGB dye & arbitrary data-driven scalar/vector material overrides on clients.
		if (GetNetMode() != NM_DedicatedServer && Variant
			&& (Variant->DyeColor.Num() == 3 || !Variant->ScalarParams.IsEmpty() || !Variant->VectorParams.IsEmpty()))
		{
			const FName DyeParam = Model.DyeParameterName.IsEmpty() ? FName(TEXT("Dye")) : FName(*Model.DyeParameterName);
			const int32 NumMats = RealMesh->GetNumMaterials();
			for (int32 Slot = 0; Slot < NumMats; ++Slot)
			{
				UMaterialInterface* SlotMat = RealMesh->GetMaterial(Slot);
				if (!SlotMat)
				{
					continue;
				}
				const FString MatName = SlotMat->GetName();
				bool bShouldDye = Model.DyeMaterialSlots.IsEmpty();
				for (const FString& Wanted : Model.DyeMaterialSlots)
				{
					if (!Wanted.IsEmpty() && MatName.Contains(Wanted, ESearchCase::IgnoreCase))
					{
						bShouldDye = true;
						break;
					}
				}
				const bool bHasExtraOverrides = !Variant->ScalarParams.IsEmpty() || !Variant->VectorParams.IsEmpty();
				if (!bShouldDye && !bHasExtraOverrides)
				{
					continue;
				}
				if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(SlotMat)
					? Cast<UMaterialInstanceDynamic>(SlotMat)
					: RealMesh->CreateDynamicMaterialInstance(Slot, SlotMat))
				{
					if (bShouldDye && Variant->DyeColor.Num() == 3)
					{
						Mid->SetVectorParameterValue(DyeParam, DyeLinear);
						if (DyeParam != FName(TEXT("Tint")))
						{
							Mid->SetVectorParameterValue(FName(TEXT("Tint")), DyeLinear);
						}
					}
					for (const FOutpostMaterialScalarParam& Sp : Variant->ScalarParams)
					{
						if (!Sp.Name.IsEmpty()) { Mid->SetScalarParameterValue(FName(*Sp.Name), Sp.Value); }
					}
					for (const FOutpostMaterialVectorParam& Vp : Variant->VectorParams)
					{
						if (!Vp.Name.IsEmpty() && Vp.Value.Num() >= 3)
						{
							const float A = Vp.Value.Num() >= 4 ? Vp.Value[3] : 1.f;
							Mid->SetVectorParameterValue(FName(*Vp.Name), FLinearColor(Vp.Value[0], Vp.Value[1], Vp.Value[2], A));
						}
					}
				}
			}
		}
		return;
	}

	// Placeholder mode: reflect visual scale & plate tint while keeping capsule & BoneHitZone sizes strictly identical!
	if (Visual && (!Boss || !Boss->IsActiveBoss()))
	{
		Visual->SetRelativeScale3D(FVector(GetEffectiveScale() * VariantScale));
	}
	if (Variant && Variant->DyeColor.Num() == 3 && GetNetMode() != NM_DedicatedServer && (!Boss || !Boss->IsActiveBoss()))
	{
		const FLinearColor BasePlate = Color(D.PlateColor);
		const FLinearColor TintedPlate(
			FMath::Clamp(BasePlate.R * DyeLinear.R, 0.f, 1.f),
			FMath::Clamp(BasePlate.G * DyeLinear.G, 0.f, 1.f),
			FMath::Clamp(BasePlate.B * DyeLinear.B, 0.f, 1.f), 1.f);
		for (int32 i = FirstPlate; i < FirstLeg && Parts.IsValidIndex(i); ++i)
		{
			if (Parts[i].Mesh)
			{
				OutpostShapes::SetColor(Parts[i].Mesh, TintedPlate);
			}
		}
	}
}

void AOutpostEnemy::UpdateCapsulePointLight()
{
	if (!CapsulePointLight)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	const bool bConfigured = Model.HasCapsuleLight || Model.CapsuleLightOffset.Num() == 3;
	const bool bShouldGlow = GetNetMode() != NM_DedicatedServer
		&& bConfigured
		&& !State.bDead
		&& Def().HasWeakspotAccessory
		&& IsAccessoryIntact();
	if (!bShouldGlow)
	{
		CapsulePointLight->SetVisibility(false);
		CapsulePointLight->SetIntensity(0.f);
		return;
	}

	const FName LightBone = Model.CapsuleLightBone.IsEmpty() ? FName(TEXT("capsule")) : FName(*Model.CapsuleLightBone);
	const bool bAttachToBone = bUsingRealModel && RealMesh && RealMesh->GetBoneIndex(LightBone) != INDEX_NONE;
	USceneComponent* TargetParent = bAttachToBone
		? static_cast<USceneComponent*>(RealMesh.Get())
		: (bSyntheticBoneZonesActive && BoneHitZones.IsValidIndex(AccessoryPart) && BoneHitZones[AccessoryPart]
			? static_cast<USceneComponent*>(BoneHitZones[AccessoryPart].Get())
			: (Parts.IsValidIndex(AccessoryPart) && Parts[AccessoryPart].Mesh
				? static_cast<USceneComponent*>(Parts[AccessoryPart].Mesh.Get())
				: static_cast<USceneComponent*>(Visual.Get())));
	if (TargetParent)
	{
		CapsulePointLight->AttachToComponent(TargetParent, FAttachmentTransformRules::KeepRelativeTransform, bAttachToBone ? LightBone : NAME_None);
	}
	const FVector LocalOff = Model.CapsuleLightOffset.Num() == 3
		? FVector(Model.CapsuleLightOffset[0], Model.CapsuleLightOffset[1], Model.CapsuleLightOffset[2])
		: FVector::ZeroVector;
	CapsulePointLight->SetRelativeLocation(LocalOff);
	const FLinearColor GlowColor = Model.CapsuleLightColor.Num() == 3
		? Color(Model.CapsuleLightColor)
		: Color(Def().AccentColor);
	CapsulePointLight->SetIntensityUnits(ELightUnits::Lumens);
	CapsulePointLight->SetLightColor(GlowColor);
	CapsulePointLight->SetIntensity(FMath::Max(10.f, Model.CapsuleLightIntensity));
	CapsulePointLight->SetAttenuationRadius(FMath::Max(60.f, Model.CapsuleLightRadiusCm));
	CapsulePointLight->SetSourceRadius(FMath::Max(0.f, Model.CapsuleLightSourceRadiusCm));
	CapsulePointLight->SetUseInverseSquaredFalloff(Model.CapsuleLightInverseSquared);
	CapsulePointLight->SetVisibility(true);
}

void AOutpostEnemy::UpdateDistanceBasedSkeletalLod(double Now)
{
	if (!bUsingRealModel || !RealMesh || GetNetMode() == NM_DedicatedServer || Now < NextLodCheckTime)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	if (Model.Lod1DistanceCm <= 0.f && Model.Lod2DistanceCm <= 0.f)
	{
		return;
	}
	NextLodCheckTime = Now + 0.25;
	const UWorld* World = GetWorld();
	const APlayerController* LocalPC = World ? World->GetFirstPlayerController() : nullptr;
	if (!LocalPC)
	{
		return;
	}
	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	LocalPC->GetPlayerViewPoint(ViewLoc, ViewRot);
	const float DistCm = FVector::Dist(ViewLoc, GetActorLocation());
	const int32 DesiredLod = OutpostEnemyAnimRules::ComputeDesiredSkeletalLodIndex(
		DistCm, Model.Lod1DistanceCm, Model.Lod2DistanceCm, RealMesh->GetNumLODs(), Model.Lod3DistanceCm);
	const int32 ForcedArg = DesiredLod >= 0 ? (DesiredLod + 1) : 0;
	if (ForcedArg != LastForcedLodArg)
	{
		LastForcedLodArg = ForcedArg;
		RealMesh->SetForcedLOD(ForcedArg);
	}
}

void AOutpostEnemy::ActivateBoneHitZonesForTest()
{
	// A2: Refuse synthetic bone-zone mode when the enemy definition has no valid bone hit zones.
	if (!OutpostEnemyAnimRules::HasValidBoneHitZones(Def().Model, PartCount))
	{
		bSyntheticBoneZonesActive = false;
		BindBoneHitZones(false);
		return;
	}
	bSyntheticBoneZonesActive = true;
	SetPlaceholderVisualVisible(false);
	BindBoneHitZones(false);
	UpdateCapsulePointLight();
}

void AOutpostEnemy::SyncBrokenPartsOnRealModel(uint16 NewlyBrokenMask, const FVector& Direction)
{
	if (!bUsingRealModel && !bSyntheticBoneZonesActive)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	for (const FOutpostEnemyBoneHitZoneDef& ZoneDef : Model.HitZones)
	{
		if (ZoneDef.Part < 0 || ZoneDef.Part >= PartCount)
		{
			continue;
		}
		const uint16 Bit = static_cast<uint16>(1u << ZoneDef.Part);
		const bool bBroken = (State.BrokenParts & Bit) != 0;
		const bool bWasHidden = (RealHiddenPartsMask & Bit) != 0;
		if (bBroken && !bWasHidden)
		{
			RealHiddenPartsMask |= Bit;
			if (bUsingRealModel && RealMesh && !ZoneDef.BoneName.IsEmpty())
			{
				RealMesh->HideBoneByName(FName(*ZoneDef.BoneName), PBO_None);
			}
			if (BoneHitZones.IsValidIndex(ZoneDef.Part) && BoneHitZones[ZoneDef.Part])
			{
				BoneHitZones[ZoneDef.Part]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			if ((NewlyBrokenMask & Bit) != 0)
			{
				ThrowRealPart(ZoneDef.Part, Direction, 420.f);
			}
		}
		else if (!bBroken && bWasHidden)
		{
			RealHiddenPartsMask &= ~Bit;
			if (bUsingRealModel && RealMesh && !ZoneDef.BoneName.IsEmpty())
			{
				RealMesh->UnHideBoneByName(FName(*ZoneDef.BoneName));
			}
			if (BoneHitZones.IsValidIndex(ZoneDef.Part) && BoneHitZones[ZoneDef.Part])
			{
				BoneHitZones[ZoneDef.Part]->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			}
		}
	}
	if ((NewlyBrokenMask & static_cast<uint16>(1u << AccessoryPart)) != 0)
	{
		UpdateCapsulePointLight();
	}
}

void AOutpostEnemy::ThrowRealPart(int32 Part, const FVector& Direction, float Speed)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	const FOutpostEnemyBoneHitZoneDef* ZoneDef = Model.HitZones.FindByPredicate(
		[Part](const FOutpostEnemyBoneHitZoneDef& Z) { return Z.Part == Part; });
	if (!ZoneDef || (ZoneDef->DetachedMeshPath.IsEmpty() && ZoneDef->FallbackDetachedMeshPath.IsEmpty()))
	{
		return;
	}
	bool bUsedFallbackPart = false;
	UStaticMesh* DetachedMesh = !ZoneDef->DetachedMeshPath.IsEmpty()
		? OutpostEnemyAnimRules::TryLoadOptionalAsset<UStaticMesh>(ZoneDef->DetachedMeshPath)
		: nullptr;
	if (!DetachedMesh && !ZoneDef->FallbackDetachedMeshPath.IsEmpty())
	{
		DetachedMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<UStaticMesh>(ZoneDef->FallbackDetachedMeshPath);
		bUsedFallbackPart = DetachedMesh != nullptr;
	}
	UWorld* World = GetWorld();
	if (!DetachedMesh || !World)
	{
		return;
	}
	FTransform SpawnXform = GetActorTransform();
	if (RealMesh && !ZoneDef->BoneName.IsEmpty() && RealMesh->GetBoneIndex(FName(*ZoneDef->BoneName)) != INDEX_NONE)
	{
		SpawnXform = RealMesh->GetSocketTransform(FName(*ZoneDef->BoneName), RTS_World);
	}
	const FString& EffectiveMatPath = (bUsedFallbackPart || bUsedFallbackRealMesh) && !Model.FallbackMaterialPath.IsEmpty()
		? Model.FallbackMaterialPath
		: Model.MaterialPath;
	UMaterialInterface* Mat = OutpostEnemyAnimRules::TryLoadOptionalAsset<UMaterialInterface>(EffectiveMatPath);
	const FOutpostEnemyMorphVariantDef* Variant = GetActiveMorphVariant();
	const float VariantScale = (Variant && Variant->VisualScale > 0.f) ? Variant->VisualScale : 1.f;
	const float BaseScale = RealMesh ? RealMesh->GetComponentScale().X : (GetEffectiveScale() * VariantScale);
	AOutpostDetachedPartActor::SpawnCappedDebris(
		World,
		SpawnXform,
		DetachedMesh,
		Mat,
		BaseScale,
		Direction,
		Speed,
		Variant,
		Model.DyeParameterName,
		&Model.DyeMaterialSlots);
}

void AOutpostEnemy::BurstAllRemainingDebrisOnDeath(const FVector& Direction)
{
	if (GetNetMode() == NM_DedicatedServer || !bUsingRealModel || !RealMesh)
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	const int32 MaxPerDeath = OutpostShapes::ReducedEffects() ? 3 : 8;
	int32 SpawnedThisDeath = 0;
	for (const FOutpostEnemyBoneHitZoneDef& ZoneDef : Model.HitZones)
	{
		if (SpawnedThisDeath >= MaxPerDeath)
		{
			break;
		}
		if (!ZoneDef.Breakable || ZoneDef.Part < 0 || ZoneDef.Part >= PartCount)
		{
			continue;
		}
		if (ZoneDef.DetachedMeshPath.IsEmpty() && ZoneDef.FallbackDetachedMeshPath.IsEmpty())
		{
			continue;
		}
		const uint16 Bit = static_cast<uint16>(1u << ZoneDef.Part);
		if ((RealHiddenPartsMask & Bit) != 0)
		{
			continue;
		}
		RealHiddenPartsMask |= Bit;
		if (!ZoneDef.BoneName.IsEmpty())
		{
			RealMesh->HideBoneByName(FName(*ZoneDef.BoneName), PBO_None);
		}
		if (BoneHitZones.IsValidIndex(ZoneDef.Part) && BoneHitZones[ZoneDef.Part])
		{
			BoneHitZones[ZoneDef.Part]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		ThrowRealPart(ZoneDef.Part, Direction, 320.f);
		SpawnedThisDeath++;
	}
}

bool AOutpostEnemy::IsAlive() const
{
	if (State.bDead)
	{
		return false;
	}
	// Finding 1 (28441c8): Once Brood Mother releases from the ceiling (0.400 s), the encounter is won;
	// report not-alive so wipe checks (OutpostQuest.cpp) never abort/destroy her mid-fall while the fall finishes.
	if (Boss && Boss->IsCeilingFallVictoryLocked())
	{
		return false;
	}
	return true;
}

bool AOutpostEnemy::IsBoss() const
{
	return Boss && Boss->IsActiveBoss();
}

void AOutpostEnemy::SetBossPartHome(int32 PartIndex, const FTransform& Transform)
{
	if (Parts.IsValidIndex(PartIndex))
	{
		Parts[PartIndex].CurrentHome = Transform;
	}
}

void AOutpostEnemy::BossFollowNavPathTo(const FVector& Goal, double Now)
{
	BrainState = EOutpostEnemyBrainState::Chasing;
	SetAwakeReplicated(true);
	FollowNavPathTo(Goal, Now);
}

void AOutpostEnemy::ApplyBossScaledMaxHealth(float NewMaxHealth, float NewCurrentHealth)
{
	if (NewMaxHealth <= 0.f)
	{
		return;
	}
	const FOutpostEnemyState Old = State;
	OverrideMaxHealth = NewMaxHealth;
	State.MaxHealthOverride = NewMaxHealth;
	State.Health = FMath::Clamp(NewCurrentHealth, 0.5f, NewMaxHealth);
	PredictedHealth = State.Health;
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::CompleteDeferredBossDeath()
{
	if (!HasAuthority() || State.bDead)
	{
		return;
	}
	const FOutpostEnemyState Old = State;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	CancelReviveChannel();
	if (Boss && Boss->IsActiveBoss())
	{
		Boss->OnBossDeath();
	}
	State.Health = 0.f;
	State.bDead = true;
	State.bHatching = false;
	State.bInvulnerable = false;
	HatchEndServerTime = -1.0;
	DeadSince = Now;
	LastBiteTime = -100.0;
	SetClaimedTarget(nullptr);
	PathPoints.Reset();
	if (ReviveCount == 0)
	{
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->NotifyEnemyKilled(this, QuestDamageContributors);
		}
		if (!WasKilledByNpcOnly())
		{
			const int32 EnemyLevel = 1 + static_cast<int32>(State.DefIndex) * 2;
			const float RarityBonus = State.DefIndex > 0 ? 1.0f : 0.f;
			const int32 SoulGrant = GetSoulValue();
			const FVector DropPos = GetActorLocation();
			for (const TPair<TWeakObjectPtr<AOutpostPlayerState>, TMap<int64, float>>& PlayerEntry : DamageByPlayerAndWeapon)
			{
				if (AOutpostPlayerState* PS = PlayerEntry.Key.Get())
				{
					int64 BestWeaponId = 0;
					float BestWeaponDamage = -1.f;
					float BestFallbackDamage = -1.f;
					for (const TPair<int64, float>& WeapEntry : PlayerEntry.Value)
					{
						// Player weapon damage (Key > 0) always takes priority over companion/unarmed damage (Key == 0)
						// so Watchbill finishing off an enemy still awards kill soul to the player's weapon.
						if (WeapEntry.Key > 0)
						{
							if (WeapEntry.Value > BestWeaponDamage)
							{
								BestWeaponDamage = WeapEntry.Value;
								BestWeaponId = WeapEntry.Key;
							}
						}
						else if (BestWeaponId == 0 && WeapEntry.Value > BestFallbackDamage)
						{
							BestFallbackDamage = WeapEntry.Value;
							BestWeaponId = WeapEntry.Key;
						}
					}
					PS->NotifyEnemyKilledWithWeapon(BestWeaponId, EnemyLevel, RarityBonus, DropPos, SoulGrant);
				}
			}
		}
		DamageByPlayerAndWeapon.Reset();
		QuestDamageContributors.Reset();
	}
	OnRep_State(Old);
	ForceNetUpdate();
}

bool AOutpostEnemy::ValidateReportedShotHit(
	const FVector& ShotOrigin,
	const FVector& ImpactPoint,
	int32 ReportedPart,
	float WeaponRangeCm,
	float LagSlackCm) const
{
	if (ReportedPart < 0 || ReportedPart >= PartCount)
	{
		return false;
	}
	if (FVector::Dist(ShotOrigin, ImpactPoint) > FMath::Max(100.f, WeaponRangeCm) + 300.f)
	{
		return false;
	}

	// 1. Verify the reported part is still attached/intact (cannot farm broken parts or hidden boss claws).
	bool bZoneIntact = (State.BrokenParts & (1u << ReportedPart)) == 0;
	if (bZoneIntact && Boss && Boss->IsActiveBoss())
	{
		if (Boss->IsBossPartBroken(ReportedPart))
		{
			// Only intact breakable parts keep full mesh collision; broken scythe claws are hidden.
			if (const FOutpostBossDef* BDef = Boss->GetBossDef())
			{
				if (const FOutpostBossHitZoneDef* Zone = BDef->FindHitZone(ReportedPart); Zone && Zone->Breakable)
				{
					if (Parts.IsValidIndex(ReportedPart) && Parts[ReportedPart].Mesh && !Parts[ReportedPart].Mesh->IsVisible())
					{
						bZoneIntact = false;
					}
				}
			}
		}
	}

	// 2. Verify ImpactPoint actually lies near the reported part's bounds/center (BroodEgg02, real-model BoneHitZones OR placeholder Parts).
	FVector ZoneCenter = GetActorLocation();
	float ZoneRadius = 90.f * GetEffectiveScale();
	if (IsBroodEgg() && ReportedPart == HeadPart && EggWeakspotZone)
	{
		if (EggWeakspotZone->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			bZoneIntact = false;
		}
		ZoneCenter = EggWeakspotZone->GetComponentLocation();
		ZoneRadius = FMath::Max(20.f, EggWeakspotZone->GetScaledCapsuleRadius() * 1.4f);
	}
	else if (IsBroodEgg() && ReportedPart == BodyPart && bEggUsingRealStaticMesh && EggStaticMesh)
	{
		if (!EggStaticMesh->IsVisible() || EggStaticMesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			bZoneIntact = false;
		}
		ZoneCenter = EggStaticMesh->Bounds.Origin;
		ZoneRadius = FMath::Max(50.f, static_cast<float>(EggStaticMesh->Bounds.SphereRadius));
	}
	else if (IsRangeTarget() && ReportedPart == BodyPart && bRangeTargetUsingRealStaticMesh && RangeTargetStaticMesh)
	{
		if (RangeTargetStaticMesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			bZoneIntact = false;
		}
		ZoneCenter = RangeTargetStaticMesh->Bounds.Origin;
		ZoneRadius = FMath::Max(45.f, static_cast<float>(RangeTargetStaticMesh->Bounds.SphereRadius));
	}
	else if ((bUsingRealModel || bSyntheticBoneZonesActive) && BoneHitZones.IsValidIndex(ReportedPart) && BoneHitZones[ReportedPart])
	{
		const UCapsuleComponent* Capsule = BoneHitZones[ReportedPart];
		if (Capsule->GetCollisionEnabled() == ECollisionEnabled::NoCollision || IsRealPartBrokenOrHidden(ReportedPart))
		{
			bZoneIntact = false;
		}
		ZoneCenter = Capsule->GetComponentLocation();
		ZoneRadius = FMath::Max(30.f, Capsule->GetScaledCapsuleHalfHeight() + Capsule->GetScaledCapsuleRadius());
	}
	else if (Parts.IsValidIndex(ReportedPart) && Parts[ReportedPart].Mesh)
	{
		const UStaticMeshComponent* Mesh = Parts[ReportedPart].Mesh;
		if (!Mesh->IsVisible() || Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			bZoneIntact = false;
		}
		ZoneCenter = Mesh->Bounds.Origin;
		ZoneRadius = FMath::Max(30.f, static_cast<float>(Mesh->Bounds.SphereRadius));
	}

	// 3. Verify static world line of sight from shooter to ImpactPoint (WorldStatic only).
	bool bLosClear = true;
	if (const UWorld* World = GetWorld())
	{
		FHitResult WallHit;
		FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostShotZoneLOS), false, this);
		bLosClear = !World->LineTraceSingleByObjectType(WallHit, ShotOrigin, ImpactPoint, StaticObjects, Query);
	}

	return OutpostBossRules::ValidateHitZoneLocation(ImpactPoint, ZoneCenter, ZoneRadius, bZoneIntact, bLosClear, LagSlackCm);
}

void AOutpostEnemy::ApplyBossEncounterReset(const FVector& ResetLocation)
{
	DamageByPlayerAndWeapon.Reset();
	QuestDamageContributors.Reset();
	LastKillingWeaponDefId = NAME_None;
	SetClaimedTarget(nullptr);
	CachedNearestPlayer.Reset();
	CachedNoticedTarget.Reset();
	NextTargetScanTime = 0.0;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PendingBiteTimer);
	}
	InitPartHealthFromDef();
	RealHiddenPartsMask = 0;
	const FOutpostEnemyState Old = State;
	State.Health = GetMaxHealth();
	State.bDead = false;
	State.bDismembered = false;
	State.bInvulnerable = false;
	State.bHatching = false;
	HatchEndServerTime = -1.0;
	State.bAwake = false;
	State.BrokenParts = 0;
	State.HealRevision++;
	bAlerted = false;
	BrainState = EOutpostEnemyBrainState::Chasing;
	PathPoints.Reset();
	PathIndex = 0;
	ResetProgressTracker();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->MaxWalkSpeed = GetEffectiveSpeed();
	if (Boss && Boss->IsBroodHangingOrDropping())
	{
		GetCharacterMovement()->GravityScale = 0.f;
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	}
	SetActorLocation(ResetLocation, false, nullptr, ETeleportType::TeleportPhysics);
	OnRep_State(Old);
	ForceNetUpdate();
}

bool AOutpostEnemy::IsTargetableCombatPlayer(const AOutpostCharacter* Player)
{
	if (!Player)
	{
		return false;
	}
	return OutpostEnemyRules::IsStandingCombatTarget(Player->IsAlive(), Player->Tags);
}

bool AOutpostEnemy::IsActorIgnoredByEnemies(const AActor* Actor)
{
	if (!Actor)
	{
		return true;
	}
	if (OutpostEnemyRules::HasRescueDroneTag(Actor->Tags))
	{
		return true;
	}
	const AOutpostCharacter* Player = Cast<AOutpostCharacter>(Actor);
	if (!Player)
	{
		// Any non-AOutpostCharacter pawn/actor (including a dedicated Rescue Drone pawn class) is ignored by enemies.
		return true;
	}
	return !IsTargetableCombatPlayer(Player);
}

void AOutpostEnemy::SetQuestEnemyTag(FName InTag)
{
	QuestEnemyTag = InTag;
	if (!HasAuthority() || !Boss)
	{
		return;
	}
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data)
	{
		return;
	}
	const int32 BossIndex = Data->FindBossIndexByQuestTag(InTag);
	if (BossIndex == INDEX_NONE)
	{
		return;
	}
	const FOutpostBossDef& BossDef = Data->Bosses()[BossIndex];
	// A3: Configure boss component and switch DefIndex to the dedicated boss definition, then rebuild
	// capsule size, part health, visuals and model/hit-zones cleanly on both server and clients.
	const FOutpostEnemyState Old = State;
	const int32 BossEnemyDefIdx = Data->FindEnemyIndex(BossDef.EnemyDefId);
	const bool bDefSwitched = BossEnemyDefIdx != INDEX_NONE && BossEnemyDefIdx != static_cast<int32>(State.DefIndex);
	if (bDefSwitched)
	{
		State.DefIndex = static_cast<uint8>(BossEnemyDefIdx);
		InitPartHealthFromDef();
	}
	Boss->ConfigureForBoss(BossIndex);
	if (bDefSwitched)
	{
		OnRep_State(Old);
		ForceNetUpdate();
	}
}

bool AOutpostEnemy::StepFallingBossIfNeeded(float DeltaSeconds)
{
	if (!Boss || !Boss->IsActiveBoss() || !Boss->IsFallingToDeath())
	{
		return false;
	}
	if (DeltaSeconds <= 0.f)
	{
		return true;
	}
	return Boss->StepCeilingFallForTest(DeltaSeconds);
}

bool AOutpostEnemy::IsAccessoryIntact() const
{
	return Def().HasWeakspotAccessory && (State.BrokenParts & (1 << AccessoryPart)) == 0;
}

bool AOutpostEnemy::HasDataAttacks() const
{
	return !Def().Attacks.IsEmpty();
}

void AOutpostEnemy::ConfigureVisualSilhouette()
{
	const FOutpostEnemyDef& D = Def();
	const FLinearColor Accent = D.AccentColor.Num() == 3 ? Color(D.AccentColor) : Color(D.FleshColor);
	const FLinearColor Plate = Color(D.PlateColor);
	const FLinearColor Flesh = Color(D.FleshColor);

	auto SetPart = [this](int32 Index, const FTransform& Transform, bool bVisible, bool bHittable)
	{
		Parts[Index].CurrentHome = Transform;
		Parts[Index].Mesh->SetRelativeTransform(Transform);
		Parts[Index].Mesh->SetVisibility(bVisible);
		Parts[Index].Mesh->SetCollisionEnabled(bHittable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	};

	// Default beetle layout: hide optional accessory, gear and extra real-model rear leg placeholders.
	Parts[AccessoryPart].Mesh->SetVisibility(false);
	Parts[AccessoryPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts[GearPart].Mesh->SetVisibility(false);
	Parts[GearPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts[RearLegLeftPart].Mesh->SetVisibility(false);
	Parts[RearLegLeftPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts[RearLegRightPart].Mesh->SetVisibility(false);
	Parts[RearLegRightPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (ReviveHoseMesh)
	{
		ReviveHoseMesh->SetVisibility(false);
	}
	if (ReviveBeamMesh)
	{
		ReviveBeamMesh->SetVisibility(false);
	}

	if (D.VisualStyle.Equals(TEXT("spitter"), ESearchCase::IgnoreCase))
	{
		// Low wide acid bug with large glowing dorsal acid sac weakspot.
		SetPart(BodyPart, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -6.f), FVector(1.15f, 0.90f, 0.56f)), true, true);
		SetPart(HeadPart, FTransform(FRotator::ZeroRotator, FVector(68.f, 0.f, 6.f), FVector(0.56f, 0.58f, 0.36f)), true, true);
		SetPart(AccessoryPart, FTransform(FRotator(-12.f, 0.f, 0.f), FVector(-26.f, 0.f, 44.f), FVector(0.86f, 0.72f, 0.62f)), true, true);
		OutpostShapes::SetColor(Parts[AccessoryPart].Mesh, Accent);
	}
	else if (D.VisualStyle.Equals(TEXT("humanoid_staff"), ESearchCase::IgnoreCase))
	{
		// Upright Shepherd silhouette: broad torso/head, single shoulder Amber Capsule weakspot and tall Revival Staff.
		SetPart(BodyPart, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 16.f), FVector(0.56f, 0.68f, 0.96f)), true, true);
		SetPart(HeadPart, FTransform(FRotator::ZeroRotator, FVector(10.f, 0.f, 70.f), FVector(0.46f, 0.54f, 0.42f)), true, true);
		SetPart(FirstPlate, FTransform(FRotator::ZeroRotator, FVector(0.f, -38.f, 38.f), FVector(0.36f, 0.34f, 0.44f)), true, true);
		SetPart(FirstPlate + 1, FTransform(FRotator::ZeroRotator, FVector(0.f, 38.f, 38.f), FVector(0.36f, 0.34f, 0.44f)), true, true);
		SetPart(FirstPlate + 2, FTransform(FRotator::ZeroRotator, FVector(-24.f, 0.f, 30.f), FVector(0.30f, 0.48f, 0.62f)), true, true);
		SetPart(FirstLeg, FTransform(FRotator(0.f, 0.f, 180.f), FVector(0.f, -18.f, -34.f), FVector(0.24f, 0.24f, 0.68f)), true, true);
		SetPart(FirstLeg + 1, FTransform(FRotator(0.f, 0.f, 180.f), FVector(0.f, 18.f, -34.f), FVector(0.24f, 0.24f, 0.68f)), true, true);
		SetPart(FirstLeg + 2, Parts[FirstLeg + 2].Home, false, false);
		SetPart(FirstLeg + 3, Parts[FirstLeg + 3].Home, false, false);
		// Single glowing Amber Capsule over the right shoulder (destructible weakspot).
		SetPart(AccessoryPart, FTransform(FRotator::ZeroRotator, FVector(-8.f, 40.f, 74.f), FVector(0.34f, 0.34f, 0.46f)), true, true);
		OutpostShapes::SetColor(Parts[AccessoryPart].Mesh, Accent);
		// Tall revival staff held forward-right.
		SetPart(GearPart, FTransform(FRotator(14.f, 0.f, 0.f), FVector(34.f, 34.f, 34.f), FVector(0.11f, 0.11f, 1.55f)), true, true);
		OutpostShapes::SetColor(Parts[GearPart].Mesh, FMath::Lerp(Plate, Accent, 0.45f));
		if (ReviveHoseMesh)
		{
			ReviveHoseMesh->SetVisibility(true);
		}
	}
	else if (D.VisualStyle.Equals(TEXT("humanoid_rifle"), ESearchCase::IgnoreCase))
	{
		// Upright Shooter silhouette: wide shoulder armor, bipedal legs and long forward-pointed rifle.
		SetPart(BodyPart, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 14.f), FVector(0.48f, 0.60f, 0.88f)), true, true);
		SetPart(HeadPart, FTransform(FRotator::ZeroRotator, FVector(8.f, 0.f, 66.f), FVector(0.42f, 0.46f, 0.38f)), true, true);
		SetPart(FirstPlate, FTransform(FRotator::ZeroRotator, FVector(0.f, -34.f, 36.f), FVector(0.32f, 0.30f, 0.36f)), true, true);
		SetPart(FirstPlate + 1, FTransform(FRotator::ZeroRotator, FVector(0.f, 34.f, 36.f), FVector(0.32f, 0.30f, 0.36f)), true, true);
		SetPart(FirstPlate + 2, FTransform(FRotator::ZeroRotator, FVector(-20.f, 0.f, 26.f), FVector(0.24f, 0.44f, 0.52f)), true, true);
		SetPart(FirstLeg, FTransform(FRotator(0.f, 0.f, 180.f), FVector(0.f, -16.f, -34.f), FVector(0.22f, 0.22f, 0.66f)), true, true);
		SetPart(FirstLeg + 1, FTransform(FRotator(0.f, 0.f, 180.f), FVector(0.f, 16.f, -34.f), FVector(0.22f, 0.22f, 0.66f)), true, true);
		SetPart(FirstLeg + 2, Parts[FirstLeg + 2].Home, false, false);
		SetPart(FirstLeg + 3, Parts[FirstLeg + 3].Home, false, false);
		// Long rifle barrel pointed forward.
		SetPart(GearPart, FTransform(FRotator(90.f, 0.f, 0.f), FVector(56.f, 22.f, 28.f), FVector(0.10f, 0.10f, 1.32f)), true, true);
		OutpostShapes::SetColor(Parts[GearPart].Mesh, Accent);
	}
	else
	{
		OutpostShapes::SetColor(Parts[HeadPart].Mesh, Flesh);
	}

	// Apply purely data-driven part overrides from enemies.json (enables new silhouettes with zero C++ code).
	for (const FOutpostEnemyPartOverride& Ov : D.PartOverrides)
	{
		if (!Parts.IsValidIndex(Ov.Part))
		{
			continue;
		}
		const FVector Loc = Ov.Location.Num() == 3 ? FVector(Ov.Location[0], Ov.Location[1], Ov.Location[2]) : Parts[Ov.Part].CurrentHome.GetLocation();
		const FRotator Rot = Ov.Rotation.Num() == 3 ? FRotator(Ov.Rotation[0], Ov.Rotation[1], Ov.Rotation[2]) : Parts[Ov.Part].CurrentHome.Rotator();
		const FVector Sc = Ov.Scale.Num() == 3 ? FVector(Ov.Scale[0], Ov.Scale[1], Ov.Scale[2]) : Parts[Ov.Part].CurrentHome.GetScale3D();
		SetPart(Ov.Part, FTransform(Rot, Loc, Sc), Ov.Visible, Ov.Visible);
		if (Ov.Color.Num() == 3)
		{
			OutpostShapes::SetColor(Parts[Ov.Part].Mesh, Color(Ov.Color));
		}
		else if (Ov.Part == AccessoryPart)
		{
			OutpostShapes::SetColor(Parts[Ov.Part].Mesh, Accent);
		}
	}

	if (Boss && Boss->IsActiveBoss())
	{
		Boss->ConfigureBossVisuals();
	}
	ConfigureRealModelOrFallback();
}

void AOutpostEnemy::ResetParts()
{
	const FOutpostEnemyDef& D = Def();
	Visual->SetVisibility(true, true);
	Visual->SetRelativeScale3D(FVector(GetEffectiveScale()));
	Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Flinch = FVector::ZeroVector;
	Windup = 0.f;
	PredictedHealth = State.Health;
	RealHiddenPartsMask = 0;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		UStaticMeshComponent* PartMesh = Parts[i].Mesh;
		PartMesh->SetSimulatePhysics(false);
		PartMesh->AttachToComponent(Visual, FAttachmentTransformRules::KeepRelativeTransform);
		Parts[i].CurrentHome = Parts[i].Home;
		PartMesh->SetRelativeTransform(Parts[i].Home);
		PartMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		PartMesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
		PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		PartMesh->SetVisibility(true);
		const bool bFlesh = i == HeadPart || i == BodyPart;
		OutpostShapes::SetColor(PartMesh, i == HeadPart ? Color(D.FleshColor) : bFlesh ? Color(D.FleshColor) * 0.35f : Color(D.PlateColor));
	}
	if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
	{
		AnimInst->ResetAnimationState();
	}
	ConfigureVisualSilhouette();
}

int32 AOutpostEnemy::FindPart(const UPrimitiveComponent* Component) const
{
	if (!Component)
	{
		return INDEX_NONE;
	}
	if (IsBroodEgg())
	{
		if (Component == EggWeakspotZone.Get())
		{
			return HeadPart;
		}
		if (Component == EggStaticMesh.Get())
		{
			return BodyPart;
		}
	}
	if (IsRangeTarget() && Component == RangeTargetStaticMesh.Get())
	{
		return BodyPart;
	}
	const int32 BoneZoneIdx = BoneHitZones.IndexOfByPredicate([Component](const TObjectPtr<UCapsuleComponent>& Z) { return Z.Get() == Component; });
	if (BoneZoneIdx != INDEX_NONE)
	{
		return BoneZoneIdx;
	}
	return Parts.IndexOfByPredicate([Component](const FPart& P) { return P.Mesh == Component; });
}

void AOutpostEnemy::SetClaimedTarget(AOutpostCharacter* NewTarget)
{
	AOutpostCharacter* OldTarget = ClaimedTarget.Get();
	if (OldTarget == NewTarget)
	{
		return;
	}
	if (OldTarget)
	{
		OldTarget->RemoveAttacker();
	}
	ClaimedTarget = NewTarget;
	if (NewTarget)
	{
		NewTarget->AddAttacker();
	}
}

void AOutpostEnemy::ResetProgressTracker()
{
	ProgressTrackedGoal = FVector::ZeroVector;
	ProgressBestRemainingCm = TNumericLimits<float>::Max();
	LastProgressTime = -1.0;
}

bool AOutpostEnemy::HasAttackLineOfSight(const AOutpostCharacter* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !Target)
	{
		return false;
	}
	const float Scale = GetEffectiveScale();
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 35.f * Scale);
	const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostEnemyLOS), false, this);
	Query.AddIgnoredActor(Target);
	return !World->LineTraceTestByChannel(Start, End, ECC_WorldStatic, Query);
}

void AOutpostEnemy::Activate(int32 DefIndex, const FVector& Location)
{
	CancelReviveChannel();
	SetClaimedTarget(nullptr);
	DamageByPlayerAndWeapon.Reset();
	LastBiteTime = -100.0;
	const FOutpostEnemyState Old = State;
	State.Generation++;
	State.HealRevision = 0;
	bAlerted = false;
	State.DefIndex = DefIndex;
	State.bDead = false;
	State.bDismembered = false;
	State.bInvulnerable = false;
	State.bAwake = false;
	State.bHatching = false;
	HatchEndServerTime = -1.0;
	State.EggState = EOutpostEggState::Whole;
	State.EggHatchServerTime = -1.0;
	State.EggTerminalServerTime = -1.0;
	bEggVisualInitialized = false;
	bEggUsingRealStaticMesh = false;
	LastEggFadeScale = 1.f;
	LastEggEmission = 1.6f;
	if (EggStaticMesh)
	{
		EggStaticMesh->SetVisibility(false);
		EggStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (EggWeakspotZone)
	{
		EggWeakspotZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	bRangeTargetUsingRealStaticMesh = false;
	if (RangeTargetStaticMesh)
	{
		RangeTargetStaticMesh->SetVisibility(false);
		RangeTargetStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	State.BrokenParts = 0;
	State.MaxHealthOverride = 0.f;
	State.ScaleOverride = 0.f;
	State.ReviveTarget = nullptr;
	State.EliteFlags = 0;
	const FOutpostEnemyDef& SpawnDef = UOutpostData::Get(this).Enemies()[DefIndex];
	State.Health = SpawnDef.Health;
	if (const FOutpostEnemyNamedClipDef* HatchClip = SpawnDef.Model.FindNamedClip(FName(TEXT("Hatch"))))
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const float HatchSec = FMath::Max(0.1f, HatchClip->GetDurationSeconds());
		State.bHatching = true;
		State.bAwake = true;
		HatchEndServerTime = Now + static_cast<double>(HatchSec);
	}
	if (SpawnDef.Model.MorphVariants.Num() > 0)
	{
		static uint32 GVariantSpawnSeq = 0;
		State.VisualVariantIndex = OutpostEnemyAnimRules::SelectMixedVariantIndex(GVariantSpawnSeq++, SpawnDef.Model.MorphVariants.Num());
	}
	else
	{
		State.VisualVariantIndex = 0;
	}
	CorpseDamageTaken = 0.f;
	ActiveReviver.Reset();
	ReviveCount = 0;
	ReviveCompleteTime = -1.0;
	NextReviveTime = 0.0;
	ShooterPhase = EShooterPhase::SeekingCover;
	ShooterPhaseEnteredTime = 0.0;
	NextCoverSearchTime = 0.0;
	CurrentCoverSpot = FVector::ZeroVector;
	CurrentPeekSpot = FVector::ZeroVector;
	LastCoverSpot = FVector::ZeroVector;
	bHasCoverSpot = false;
	ShotsFromCurrentCover = 0;
	RepositionCount = 0;
	CoverWaitUntil = 0.0;
	CachedNearestPlayer.Reset();
	CachedNoticedTarget.Reset();
	NextTargetScanTime = 0.0;
	QuestEnemyTag = NAME_None;
	LastKillingWeaponDefId = NAME_None;
	SoulValue = 0;
	bSuppressLootAndSoul = false;
	EliteTraits = FOutpostEnemyEliteTraits();
	bLastShotBlockedByBackShield = false;
	HighPitchTelegraphCount = 0;
	FleeCount = 0;
	FleeUntilTime = -100.0;
	FleeInvulnUntilTime = -100.0;
	FleeGoalLocation = FVector::ZeroVector;
	bHasFleeGoal = false;
	bLastHitByNpc = false;
	bHasWaveGoal = false;
	WaveGoal = FVector::ZeroVector;
	OverrideMaxHealth = 0.f;
	OverrideSpeed = 0.f;
	OverrideAttackDamage = 0.f;
	OverrideAttackRange = 0.f;
	WaveRescueAttempts = 0;
	StuckResetCount = 0;
	QuestDamageContributors.Reset();
	InitPartHealthFromDef();
	LastTriggeredAttackId = 0;
	const float Scale = Def().Scale;
	const float CapsuleRadius = 48.f * Scale;
	const float CapsuleHalfHeight = 60.f * Scale;
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
	GetCharacterMovement()->MaxWalkSpeed = Def().Speed;

	// Never spawn an enemy embedded inside blocking world debris (e.g. SM_Hoch_Bruch) or off the NavMesh:
	// project to NavMesh and resolve an unobstructed capsule spot so both spawn and HomeLocation are guaranteed clear.
	FVector SpawnLoc = Location + FVector(0.f, 0.f, CapsuleHalfHeight + 5.f);
	const bool bKeepAirborneBoss = (Boss && Boss->IsBroodHangingOrDropping())
		|| Def().Id.Equals(TEXT("broodmother"), ESearchCase::IgnoreCase);
	if (UWorld* World = GetWorld(); World && !bKeepAirborneBoss)
	{
		const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);
		FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(OutpostEnemySpawnCheck), false, this);
		UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		const FNavAgentProperties& AgentProps = GetNavAgentPropertiesRef();
		const FRotator SpawnRot = GetActorRotation();

		auto IsSpotClear = [&](const FVector& Candidate) -> bool
		{
			return !World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldStatic, CapsuleShape, OverlapParams);
		};

		FNavLocation Projected;
		const bool bStartOnNav = !NavSys || NavSys->ProjectPointToNavigation(Location, Projected, FVector(40.f, 40.f, 160.f), &AgentProps);
		if (!IsSpotClear(SpawnLoc) || !bStartOnNav)
		{
			bool bResolved = false;
			if (NavSys && NavSys->ProjectPointToNavigation(Location, Projected, FVector(320.f, 320.f, 220.f), &AgentProps))
			{
				FVector Candidate = Projected.Location + FVector(0.f, 0.f, CapsuleHalfHeight + 5.f);
				if (World->FindTeleportSpot(this, Candidate, SpawnRot) && IsSpotClear(Candidate))
				{
					SpawnLoc = Candidate;
					bResolved = true;
				}
			}
			for (int32 Ring = 1; Ring <= 4 && !bResolved; ++Ring)
			{
				const float RingDist = Ring * 120.f;
				for (int32 DirIdx = 0; DirIdx < 8 && !bResolved; ++DirIdx)
				{
					const float AngleRad = FMath::DegreesToRadians(DirIdx * 45.f);
					const FVector Probe = Location + FVector(FMath::Cos(AngleRad) * RingDist, FMath::Sin(AngleRad) * RingDist, 0.f);
					if (NavSys && !NavSys->ProjectPointToNavigation(Probe, Projected, FVector(120.f, 120.f, 220.f), &AgentProps))
					{
						continue;
					}
					FVector Candidate = (NavSys ? Projected.Location : Probe) + FVector(0.f, 0.f, CapsuleHalfHeight + 5.f);
					if (World->FindTeleportSpot(this, Candidate, SpawnRot) && IsSpotClear(Candidate))
					{
						SpawnLoc = Candidate;
						bResolved = true;
					}
				}
			}
		}
	}

	SetActorLocation(SpawnLoc, false, nullptr, ETeleportType::TeleportPhysics);
	BrainState = EOutpostEnemyBrainState::Chasing;
	HomeLocation = GetActorLocation();
	PathPoints.Reset();
	PathIndex = 0;
	LastPathAttemptTime = -1.0;
	NextPathUpdateTime = 0.0;
	bLastPathFailed = false;
	ConsecutivePathFailures = 0;
	NextWakeCheckTime = 0.0;
	ReturnStartedTime = -1.0;
	ResetProgressTracker();
	ConsecutiveStuckResets = 0;
	if (Boss)
	{
		const UOutpostData* Data = UOutpostData::Find(this);
		const int32 BossIdx = Data ? Data->FindBossIndexById(Def().Id) : INDEX_NONE;
		if (BossIdx != INDEX_NONE)
		{
			Boss->ConfigureForBoss(BossIdx);
		}
		else
		{
			Boss->ClearBossState();
		}
	}
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::SetHomeLocation(const FVector& InHomeLocation)
{
	HomeLocation = InHomeLocation;
	ResetProgressTracker();
}

void AOutpostEnemy::ApplyEliteTraits(const FOutpostEnemyEliteTraits& InTraits)
{
	const FOutpostEnemyState Old = State;
	EliteTraits = InTraits;
	bLastShotBlockedByBackShield = false;
	HighPitchTelegraphCount = 0;
	FleeCount = 0;
	FleeUntilTime = -100.0;
	FleeInvulnUntilTime = -100.0;
	FleeGoalLocation = FVector::ZeroVector;
	bHasFleeGoal = false;

	uint8 Flags = 0;
	if (EliteTraits.bHasBackShield) { Flags |= 0x01u; }
	if (EliteTraits.bHighPitchAttackTelegraph) { Flags |= 0x02u; }
	if (EliteTraits.OverrideReviveSeconds > 0.f || EliteTraits.OverrideReviveCooldown > 0.f) { Flags |= 0x04u; }
	if (EliteTraits.MaxFleeCount > 0) { Flags |= 0x08u; }
	State.EliteFlags = Flags;

	ApplyEliteBackShieldVisual();
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::ApplyEliteBackShieldVisual()
{
	// Placeholder visual cue for Old Tin's church shield on its back until dedicated 3D asset exists.
	if (HasBackShield() && Parts.IsValidIndex(FirstPlate + 2) && Parts[FirstPlate + 2].Mesh)
	{
		OutpostShapes::SetColor(Parts[FirstPlate + 2].Mesh, FLinearColor(0.82f, 0.66f, 0.22f));
	}
}

void AOutpostEnemy::UpdateRangeTargetVisuals()
{
	if (!IsRangeTarget() || !RangeTargetStaticMesh)
	{
		return;
	}
	if (State.bDead)
	{
		RangeTargetStaticMesh->SetVisibility(false);
		RangeTargetStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	const FString& MeshPath = !Def().Model.StaticMeshPath.IsEmpty()
		? Def().Model.StaticMeshPath
		: FString(TEXT("/Game/World/SideQuests/SM_Side_RangeTarget.SM_Side_RangeTarget"));
	UStaticMesh* LoadedMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<UStaticMesh>(MeshPath);
	bRangeTargetUsingRealStaticMesh = (LoadedMesh != nullptr);
	const float Scale = GetEffectiveScale();
	const float FloorOffsetZ = GetCapsuleComponent() ? -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : -60.f;
	if (bRangeTargetUsingRealStaticMesh)
	{
		RangeTargetStaticMesh->SetStaticMesh(LoadedMesh);
		RangeTargetStaticMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, FloorOffsetZ), FRotator::ZeroRotator);
		RangeTargetStaticMesh->SetRelativeScale3D(FVector(Scale));
		RangeTargetStaticMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		RangeTargetStaticMesh->SetVisibility(GetNetMode() != NM_DedicatedServer);
		SetPlaceholderVisualVisible(false);
		for (FPart& P : Parts)
		{
			if (P.Mesh)
			{
				P.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}
	else
	{
		RangeTargetStaticMesh->SetVisibility(false);
		RangeTargetStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

FVector AOutpostEnemy::PickReachableFleeGoal(const FVector& ThreatLocation) const
{
	const FVector CurrentLocation = GetActorLocation();
	FVector BaseAway = (CurrentLocation - ThreatLocation).GetSafeNormal2D();
	if (BaseAway.IsNearlyZero())
	{
		BaseAway = (HomeLocation - CurrentLocation).GetSafeNormal2D();
	}
	if (BaseAway.IsNearlyZero())
	{
		BaseAway = GetActorForwardVector().GetSafeNormal2D();
	}
	if (BaseAway.IsNearlyZero())
	{
		BaseAway = FVector::ForwardVector;
	}

	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (NavSys)
	{
		const FNavAgentProperties& AgentProps = GetNavAgentPropertiesRef();
		static constexpr float CandidateAngles[] = { 0.f, 35.f, -35.f, 70.f, -70.f, 110.f, -110.f, 150.f, -150.f };
		static constexpr float CandidateDistances[] = { 1100.f, 750.f };

		bool bFoundBest = false;
		FVector BestPoint = CurrentLocation;
		float BestScoreSq = -1.f;
		for (float DistCm : CandidateDistances)
		{
			for (float AngleDeg : CandidateAngles)
			{
				const FVector Dir = BaseAway.RotateAngleAxis(AngleDeg, FVector::UpVector);
				const FVector Probe = CurrentLocation + Dir * DistCm;
				FNavLocation Projected;
				if (!NavSys->ProjectPointToNavigation(Probe, Projected, FVector(220.f, 220.f, 260.f), &AgentProps))
				{
					continue;
				}
				if (FVector::DistSquared2D(Projected.Location, CurrentLocation) < FMath::Square(250.f))
				{
					continue;
				}
				UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, CurrentLocation, Projected.Location, const_cast<AOutpostEnemy*>(this));
				if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2)
				{
					continue;
				}
				const float ScoreSq = static_cast<float>(FVector::DistSquared2D(Projected.Location, ThreatLocation));
				if (ScoreSq > BestScoreSq)
				{
					BestScoreSq = ScoreSq;
					BestPoint = Projected.Location;
					bFoundBest = true;
				}
			}
			if (bFoundBest)
			{
				return BestPoint;
			}
		}

		FNavLocation RandomPt;
		if (NavSys->GetRandomReachablePointInRadius(CurrentLocation, 1000.f, RandomPt))
		{
			return RandomPt.Location;
		}
	}

	// Minimal world without NavMesh: pick a fixed world point away from threat so we never spin in place.
	return CurrentLocation + BaseAway * 900.f;
}

bool AOutpostEnemy::IsFleeing() const
{
	if (State.bDead || FleeCount <= 0)
	{
		return false;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return Now < FleeUntilTime;
}

void AOutpostEnemy::UpdateFleeState(double Now)
{
	if (State.bInvulnerable && FleeInvulnUntilTime > 0.0 && Now >= FleeInvulnUntilTime)
	{
		FleeInvulnUntilTime = -100.0;
		State.bInvulnerable = false;
		ForceNetUpdate();
	}
}

void AOutpostEnemy::ApplyStatOverrides(float InHealth, float InScale, float InSpeed, float InAttackDamage, float InAttackRange)
{
	const FOutpostEnemyState Old = State;
	if (InHealth > 0.f)
	{
		OverrideMaxHealth = InHealth;
		State.MaxHealthOverride = InHealth;
		State.Health = InHealth;
	}
	if (InScale > 0.f)
	{
		State.ScaleOverride = InScale;
		GetCapsuleComponent()->SetCapsuleSize(48.f * InScale, 60.f * InScale);
		GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
		if (Visual)
		{
			Visual->SetRelativeScale3D(FVector(InScale));
		}
	}
	if (InSpeed > 0.f)
	{
		OverrideSpeed = InSpeed;
		GetCharacterMovement()->MaxWalkSpeed = InSpeed;
	}
	if (InAttackDamage > 0.f)
	{
		OverrideAttackDamage = InAttackDamage;
	}
	if (InAttackRange > 0.f)
	{
		OverrideAttackRange = InAttackRange;
	}
	if (Boss && Boss->IsActiveBoss())
	{
		Boss->SyncBaseMaxHealth(GetMaxHealth());
	}
	PredictedHealth = State.Health;
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::RecordDamageContributor(AOutpostCharacter* Contributor)
{
	if (!HasAuthority() || !Contributor || State.bDead || State.bInvulnerable)
	{
		return;
	}
	bLastHitByNpc = false;
	QuestDamageContributors.AddUnique(Contributor);
	if (AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(Contributor))
	{
		PS->NotifyCombatActivity();
		DamageByPlayerAndWeapon.FindOrAdd(PS).FindOrAdd(0) += 0.01f;
	}
}

bool AOutpostEnemy::HasDamageContributionFrom(const AOutpostCharacter* Player) const
{
	if (!Player || State.bDead || State.bInvulnerable)
	{
		return false;
	}
	for (const TWeakObjectPtr<AOutpostCharacter>& WeakContrib : QuestDamageContributors)
	{
		if (WeakContrib.Get() == Player)
		{
			return true;
		}
	}
	if (const AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(Player))
	{
		for (const TPair<TWeakObjectPtr<AOutpostPlayerState>, TMap<int64, float>>& Entry : DamageByPlayerAndWeapon)
		{
			if (Entry.Key.Get() == PS)
			{
				for (const TPair<int64, float>& WeaponDmg : Entry.Value)
				{
					if (WeaponDmg.Value > 0.f)
					{
						return true;
					}
				}
			}
		}
	}
	return false;
}

void AOutpostEnemy::AcknowledgeStuckRescue()
{
	StuckResetCount = 0;
	ConsecutiveStuckResets = 0;
	WaveRescueAttempts++;
	PathPoints.Reset();
	PathIndex = 0;
	ResetProgressTracker();
}

void AOutpostEnemy::ResetStuckTrackingAfterRelocation()
{
	StuckResetCount = 0;
	ConsecutiveStuckResets = 0;
	PathPoints.Reset();
	PathIndex = 0;
	ResetProgressTracker();
}

void AOutpostEnemy::SilentDespawnStuckWaveEnemy()
{
	if (!HasAuthority())
	{
		return;
	}
	State.bDead = true;
	State.bHatching = false;
	State.bInvulnerable = false;
	HatchEndServerTime = -1.0;
	State.Health = 0.f;
	SetClaimedTarget(nullptr);
	DamageByPlayerAndWeapon.Reset();
	QuestDamageContributors.Reset();
	PathPoints.Reset();
	UE_LOG(LogTemp, Warning, TEXT("outpost.Wave: enemy '%s' silently cleared after %d failed stuck rescues (no soul/loot)"),
		*GetName(), WaveRescueAttempts);
	Destroy();
}

bool AOutpostEnemy::ApplyNpcHit(float Damage, const FVector& Direction, float Knockback)
{
	if (!HasAuthority() || State.bDead || State.bInvulnerable)
	{
		return false;
	}
	if (QuestDamageContributors.IsEmpty() && DamageByPlayerAndWeapon.IsEmpty())
	{
		bLastHitByNpc = true;
	}
	return ApplyHit(BodyPart, Damage, Direction, Knockback);
}

bool AOutpostEnemy::IsProtectedQuestEnemy() const
{
	if (QuestEnemyTag.IsNone())
	{
		return false;
	}
	const FString TagStr = QuestEnemyTag.ToString();
	return !TagStr.Equals(TEXT("runner"), ESearchCase::IgnoreCase)
		&& !TagStr.Equals(TEXT("runner_old"), ESearchCase::IgnoreCase)
		&& !TagStr.Equals(TEXT("spitter"), ESearchCase::IgnoreCase)
		&& !TagStr.Equals(TEXT("shepherd"), ESearchCase::IgnoreCase)
		&& !TagStr.Equals(TEXT("shooter"), ESearchCase::IgnoreCase)
		&& !TagStr.Equals(TEXT("spitter_caustic"), ESearchCase::IgnoreCase);
}

bool AOutpostEnemy::IsActivelyBeingRevived() const
{
	const AOutpostEnemy* Reviver = ActiveReviver.Get();
	return Reviver != nullptr && Reviver->IsAlive() && Reviver->GetReviveTarget() == this;
}

bool AOutpostEnemy::IsReusable() const
{
	if (!State.bDead || IsActivelyBeingRevived())
	{
		return false;
	}
	const double CorpseAge = GetWorld()->GetTimeSeconds() - DeadSince;
	const bool bCanStillBeRevived = !State.bDismembered
		&& !Def().CanRevive
		&& ReviveCount < OutpostEnemyRules::MaxRevivesPerEnemy
		&& CorpseAge <= OutpostEnemyRules::MaxCorpseReviveAgeSeconds;
	const float Grace = bCanStillBeRevived ? 6.f : 0.f;
	return CorpseAge > (Def().CorpseSeconds + Grace);
}

bool AOutpostEnemy::IsReviveCapsuleIntact() const
{
	return Def().CanRevive && IsAccessoryIntact();
}

bool AOutpostEnemy::CanReviveNow() const
{
	return IsAlive() && !IsInvulnerable() && OutpostEnemyRules::CanShepherdRevive(Def().CanRevive, IsReviveCapsuleIntact());
}

bool AOutpostEnemy::CanBeRevived() const
{
	if (IsBoss() || IsBroodEgg() || IsRangeTarget())
	{
		return false;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double CorpseAge = State.bDead ? FMath::Max(0.0, Now - DeadSince) : 0.0;
	return OutpostEnemyRules::CanCorpseBeRevived(
		State.bDead,
		State.bDismembered,
		Def().CanRevive,
		IsActivelyBeingRevived(),
		ReviveCount,
		CorpseAge);
}

bool AOutpostEnemy::ApplyCorpseDamage(int32 Part, float Damage, const FVector& Direction)
{
	if (!HasAuthority() || !State.bDead || State.bDismembered || Damage <= 0.f)
	{
		return false;
	}
	const FOutpostEnemyState Old = State;
	bool bPartBroke = false;
	if (Part >= FirstPlate && Part < PartCount && PartHealth[Part] > 0.f)
	{
		PartHealth[Part] -= Damage;
		if (PartHealth[Part] <= 0.f)
		{
			State.BrokenParts |= 1 << Part;
			bPartBroke = true;
		}
	}
	CorpseDamageTaken += Damage;
	const float Threshold = FMath::Max(1.f, Def().DismemberDamage);
	const int32 BrokenLimbs = OutpostEnemyRules::CountBrokenLimbs(State.BrokenParts, FirstPlate, PartCount);
	if (CorpseDamageTaken >= Threshold || BrokenLimbs >= OutpostEnemyRules::DismemberBrokenPartsThreshold)
	{
		return DismemberCorpse(Direction);
	}
	if (bPartBroke)
	{
		State.LastHitDirection = Direction.GetSafeNormal().IsNearlyZero() ? FVector::UpVector : Direction.GetSafeNormal();
		OnRep_State(Old);
		ForceNetUpdate();
	}
	return false;
}

bool AOutpostEnemy::DismemberCorpse(const FVector& Direction)
{
	if (!HasAuthority() || !State.bDead || State.bDismembered)
	{
		return false;
	}
	const FOutpostEnemyState Old = State;
	State.bDismembered = true;
	State.LastHitDirection = Direction.GetSafeNormal().IsNearlyZero() ? FVector::UpVector : Direction.GetSafeNormal();
	ActiveReviver.Reset();
	OnRep_State(Old);
	ForceNetUpdate();
	return true;
}

bool AOutpostEnemy::ReviveFromShepherd(AOutpostEnemy* Shepherd, float HealthFraction)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double CorpseAge = State.bDead ? FMath::Max(0.0, Now - DeadSince) : 0.0;
	if (!HasAuthority() || !State.bDead || State.bDismembered || Def().CanRevive
		|| ReviveCount >= OutpostEnemyRules::MaxRevivesPerEnemy
		|| CorpseAge > OutpostEnemyRules::MaxCorpseReviveAgeSeconds)
	{
		return false;
	}
	if (!Shepherd || !Shepherd->CanReviveNow())
	{
		return false;
	}
	const FOutpostEnemyState Old = State;
	State.Generation++;
	State.bDead = false;
	State.bDismembered = false;
	State.bInvulnerable = false;
	State.bAwake = true;
	State.BrokenParts = 0;
	State.ReviveTarget = nullptr;
	State.Health = FMath::Max(1.f, GetMaxHealth() * FMath::Clamp(HealthFraction, 0.1f, 1.f));
	CorpseDamageTaken = 0.f;
	ActiveReviver.Reset();
	ReviveCount++;
	DamageByPlayerAndWeapon.Reset();
	QuestDamageContributors.Reset();
	bAlerted = true;
	BrainState = EOutpostEnemyBrainState::Chasing;
	InitPartHealthFromDef();
	GetCharacterMovement()->MaxWalkSpeed = GetEffectiveSpeed();
	ResetProgressTracker();
	OnRep_State(Old);
	ForceNetUpdate();
	return true;
}

void AOutpostEnemy::CancelReviveChannel()
{
	if (AOutpostEnemy* RevTarget = State.ReviveTarget.Get())
	{
		if (RevTarget->ActiveReviver.Get() == this)
		{
			RevTarget->ActiveReviver.Reset();
		}
	}
	if (State.ReviveTarget != nullptr)
	{
		State.ReviveTarget = nullptr;
		ForceNetUpdate();
	}
	if (ReviveBeamMesh)
	{
		ReviveBeamMesh->SetVisibility(false);
	}
	ReviveCompleteTime = -1.0;
}

bool AOutpostEnemy::ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback, APawn* Attacker, int64 WeaponInstanceId)
{
	const double HitNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	UpdateFleeState(HitNow);
	if (State.bDead || State.bInvulnerable || Damage <= 0.f)
	{
		return false;
	}
	const bool bRangeTgt = IsRangeTarget();
	const bool bActiveBoss = Boss && Boss->IsActiveBoss();
	float AdjustedDamage = bActiveBoss ? Boss->ModifyIncomingDamage(Part, Damage, Direction) : Damage;

	// N39 Old Tin trait: church shield mounted on back deflects rear shots.
	bLastShotBlockedByBackShield = false;
	if (EliteTraits.bHasBackShield && !bRangeTgt && !Direction.IsNearlyZero())
	{
		const FVector Facing2D = GetActorForwardVector().GetSafeNormal2D();
		const FVector ShotDir2D = Direction.GetSafeNormal2D();
		if (!Facing2D.IsNearlyZero() && !ShotDir2D.IsNearlyZero() && FVector::DotProduct(Facing2D, ShotDir2D) > 0.35f)
		{
			AdjustedDamage *= 0.25f;
			bLastShotBlockedByBackShield = true;
		}
	}

	const FOutpostEnemyState Old = State;
	State.LastHitDirection = Direction;
	bAlerted = !bRangeTgt;
	if (!bRangeTgt)
	{
		State.bAwake = true;
	}
	NextTargetScanTime = 0.0;
	const float EffectiveDamage = FMath::Min(AdjustedDamage, FMath::Max(0.f, State.Health));
	State.Health -= AdjustedDamage;

	// N39 Nine Lives trait: flees MaxFleeCount (3) times at evenly spaced health thresholds before it can finally fall.
	bool bTriggeredFlee = false;
	if (HasAuthority() && !bRangeTgt && EliteTraits.MaxFleeCount > 0 && FleeCount < EliteTraits.MaxFleeCount)
	{
		const float MaxHp = FMath::Max(1.f, GetMaxHealth());
		const float ThresholdFrac = static_cast<float>(EliteTraits.MaxFleeCount - FleeCount)
			/ static_cast<float>(EliteTraits.MaxFleeCount + 1);
		const float ThresholdHp = FMath::Max(1.f, MaxHp * ThresholdFrac);
		if (State.Health <= ThresholdHp)
		{
			State.Health = ThresholdHp;
			FleeCount++;
			FleeUntilTime = HitNow + 2.2;
			FleeInvulnUntilTime = HitNow + 0.65;
			State.bInvulnerable = true;
			bTriggeredFlee = true;
			const FVector ThreatLoc = Attacker ? Attacker->GetActorLocation() : (GetActorLocation() - Direction * 600.f);
			FleeGoalLocation = PickReachableFleeGoal(ThreatLoc);
			bHasFleeGoal = true;
			PathPoints.Reset();
			PathIndex = 0;
			LastPathAttemptTime = -1.0;
			ResetProgressTracker();
			CancelReviveChannel();
			SetClaimedTarget(nullptr);
			UE_LOG(LogTemp, Display, TEXT("outpost.Enemy: '%s' triggered flee %d/%d at %.0f HP"),
				*GetName(), FleeCount, EliteTraits.MaxFleeCount, State.Health);
		}
	}

	// Track ONLY accepted damage on vulnerable enemies, keyed per player and weapon instance ID.
	if (HasAuthority() && Attacker && EffectiveDamage > 0.f)
	{
		bLastHitByNpc = false;
		AOutpostCharacter* AttackerChar = Cast<AOutpostCharacter>(Attacker);
		if (AttackerChar)
		{
			QuestDamageContributors.AddUnique(AttackerChar);
		}
		if (AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(Attacker))
		{
			bLastHitByNpc = false;
			if (!bRangeTgt)
			{
				PS->NotifyCombatActivity();
			}
			if (!IsLootAndSoulSuppressed())
			{
				DamageByPlayerAndWeapon.FindOrAdd(PS).FindOrAdd(WeaponInstanceId) += EffectiveDamage;
			}
			if (const UOutpostInventoryComponent* Inv = PS->GetInventory())
			{
				if (WeaponInstanceId > 0)
				{
					if (const FOutpostItemInstance* Inst = Inv->FindItemById(WeaponInstanceId))
					{
						LastKillingWeaponDefId = Inst->DefId;
					}
				}
				if (LastKillingWeaponDefId.IsNone())
				{
					const bool bSidearm = AttackerChar && AttackerChar->GetWeaponIndex() == 1;
					const FName ActiveDef = PS->GetActiveWeaponDefId(bSidearm);
					if (!ActiveDef.IsNone())
					{
						LastKillingWeaponDefId = ActiveDef;
					}
				}
			}
		}
		if (LastKillingWeaponDefId.IsNone() && AttackerChar)
		{
			LastKillingWeaponDefId = FName(*AttackerChar->Weapon().Id);
		}
	}

	bool bAccessoryJustBroke = false;
	if (bActiveBoss)
	{
		Boss->NotifyBossHit(Part, AdjustedDamage, Direction);
	}
	else if (!bRangeTgt && IsBreakablePart(Part) && Part >= 0 && Part < PartCount && PartHealth[Part] > 0.f)
	{
		PartHealth[Part] -= AdjustedDamage;
		if (PartHealth[Part] <= 0.f)
		{
			State.BrokenParts |= 1 << Part;
			if (IsLegPart(Part))
			{
				GetCharacterMovement()->MaxWalkSpeed *= 0.85f;
			}
			else if (Part == AccessoryPart)
			{
				bAccessoryJustBroke = true;
				CancelReviveChannel();
			}
		}
	}
	const double Now = HitNow;
	if (!bActiveBoss && !bRangeTgt && !bTriggeredFlee)
	{
		GetCharacterMovement()->AddImpulse(FVector(Direction.X, Direction.Y, 0) * Knockback / GetEffectiveScale(), true);
		StaggeredUntil = Now + (bAccessoryJustBroke ? 0.45 : IsWeakspot(Part) ? 0.25 : 0.08);
	}
	if (State.Health <= 0.f)
	{
		// Finding 7: When Brood Mother finishes Phase 1 by CeilingFall, start the replicated ceiling fall now
		// and defer NotifyEnemyKilled/loot until exact floor impact (CompleteDeferredBossDeath).
		if (bActiveBoss && Boss->TryBeginDeferredCeilingFall())
		{
			State.Health = 0.01f;
			State.bInvulnerable = true;
			OnRep_State(Old);
			ForceNetUpdate();
			return false;
		}
		CancelReviveChannel();
		if (bActiveBoss)
		{
			Boss->OnBossDeath();
		}
		State.bDead = true;
		State.bHatching = false;
		HatchEndServerTime = -1.0;
		if (IsBroodEgg())
		{
			State.EggState = EOutpostEggState::Broken;
			State.EggTerminalServerTime = GetSharedEnemyServerTime(GetWorld());
			State.bDismembered = true;
		}
		else if (bRangeTgt)
		{
			State.bDismembered = true;
		}
		else
		{
			const int32 BrokenLimbs = OutpostEnemyRules::CountBrokenLimbs(State.BrokenParts, FirstPlate, PartCount);
			State.bDismembered = OutpostEnemyRules::ShouldDismemberOnDeath(-State.Health, BrokenLimbs, Def().DismemberDamage);
		}
		State.bInvulnerable = false;
		DeadSince = Now;
		LastBiteTime = -100.0;
		SetClaimedTarget(nullptr);
		PathPoints.Reset();
		if (HasAuthority() && ReviveCount == 0)
		{
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
			{
				QuestSys->NotifyEnemyKilled(this, QuestDamageContributors);
			}

			// Grant FULL kill soul (using GetSoulValue() single source of truth, incl. quests.json soulValue)
			// to EVERY participating player on the weapon that dealt their highest damage, plus personal loot.
			// Range targets and repeat-suppressed elite spawns never grant soul or loot (anti-exploit).
			if (!WasKilledByNpcOnly() && !IsLootAndSoulSuppressed())
			{
				const int32 EnemyLevel = 1 + static_cast<int32>(State.DefIndex) * 2;
				const float RarityBonus = State.DefIndex > 0 ? 1.0f : 0.f;
				const int32 SoulGrant = GetSoulValue();
				const FVector DropPos = GetActorLocation();
				for (const TPair<TWeakObjectPtr<AOutpostPlayerState>, TMap<int64, float>>& PlayerEntry : DamageByPlayerAndWeapon)
				{
					if (AOutpostPlayerState* PS = PlayerEntry.Key.Get())
					{
						int64 BestWeaponId = 0;
						float BestWeaponDamage = -1.f;
						float BestFallbackDamage = -1.f;
						for (const TPair<int64, float>& WeapEntry : PlayerEntry.Value)
						{
							// Player weapon damage (Key > 0) always takes priority over companion/unarmed damage (Key == 0)
							// so Watchbill finishing off an enemy still awards kill soul to the player's weapon.
							if (WeapEntry.Key > 0)
							{
								if (WeapEntry.Value > BestWeaponDamage)
								{
									BestWeaponDamage = WeapEntry.Value;
									BestWeaponId = WeapEntry.Key;
								}
							}
							else if (BestWeaponId == 0 && WeapEntry.Value > BestFallbackDamage)
							{
								BestFallbackDamage = WeapEntry.Value;
								BestWeaponId = WeapEntry.Key;
							}
						}
						PS->NotifyEnemyKilledWithWeapon(BestWeaponId, EnemyLevel, RarityBonus, DropPos, SoulGrant);
						// Auftrag D1: D14 Gleaner blueprint drops guaranteed from The Porter (once per player).
						const bool bIsPorter = QuestEnemyTag == FName(TEXT("Enemy.Miniboss.Porter"))
							|| (Boss && Boss->GetBossKind() == EOutpostBossKind::Porter);
						if (bIsPorter)
						{
							if (UOutpostInventoryComponent* Inv = PS->GetInventory())
							{
								Inv->ServerUnlockDroneBlueprint(FName(TEXT("D14")));
							}
						}
					}
				}
			}
			DamageByPlayerAndWeapon.Reset();
			QuestDamageContributors.Reset();
		}
	}
	OnRep_State(Old);
	ForceNetUpdate();
	return State.bDead;
}

void AOutpostEnemy::OnRep_State(const FOutpostEnemyState& Old)
{
	if (Parts.IsEmpty())
	{
		return; // BeginPlay builds the parts from the current state.
	}
	const bool bRespawned = State.Generation != Old.Generation;
	const bool bDefChanged = !bRespawned && State.DefIndex != Old.DefIndex;
	const bool bHealedReset = !bRespawned && State.HealRevision != Old.HealRevision;

	if (bRespawned || bDefChanged)
	{
		const float Scale = GetEffectiveScale();
		GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
		GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
		if (HasAuthority())
		{
			InitPartHealthFromDef();
		}
		ResetParts();
		if (bRespawned)
		{
			SetActorHiddenInGame(false);
			SetActorEnableCollision(true);
		}
	}
	else if (bHealedReset)
	{
		ResetParts();
	}
	else if (!FMath::IsNearlyEqual(State.ScaleOverride, Old.ScaleOverride))
	{
		const float Scale = GetEffectiveScale();
		GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
		GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
		if (Visual)
		{
			Visual->SetRelativeScale3D(FVector(Scale));
		}
	}
	else if (State.VisualVariantIndex != Old.VisualVariantIndex)
	{
		ApplyVisualMorphVariant();
	}

	if (bRespawned || bHealedReset || State.bInvulnerable || State.Health > Old.Health)
	{
		PredictedHealth = State.Health;
	}
	else
	{
		PredictedHealth = FMath::Min(PredictedHealth, State.Health);
	}

	if (bRespawned || bHealedReset || State.bInvulnerable || State.bDead)
	{
		Windup = 0.f;
		PendingMuzzleShotTime = -1.0;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(PendingBiteTimer);
		}
	}

	const FVector Direction = State.LastHitDirection;
	const uint16 NewlyBroken = State.BrokenParts & ~((bRespawned || bHealedReset) ? 0 : Old.BrokenParts);
	if (bUsingRealModel || bSyntheticBoneZonesActive)
	{
		SyncBrokenPartsOnRealModel(NewlyBroken, Direction);
		if (NewlyBroken != 0 && GetNetMode() != NM_DedicatedServer)
		{
			const FVector Location = GetActorLocation();
			OutpostShapes::Splash(GetWorld(), Location, Direction, Color(Def().FleshColor), 5, 9.f);
			if ((NewlyBroken & (1u << AccessoryPart)) != 0 && Def().HasWeakspotAccessory)
			{
				UOutpostAudio::PlayCue(this, FName(TEXT("enemy_shepherd_capsule_break")), &Location);
			}
			else
			{
				UOutpostAudio::Play(this, TEXT("crack"), &Location, 0.7f, 0.15f);
			}
			if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
			{
				AnimInst->TriggerActionClip(EOutpostEnemyActionClip::Stagger, true);
			}
		}
	}
	else
	{
		for (int32 i = 0; i < PartCount; ++i)
		{
			if (NewlyBroken & (1 << i))
			{
				ThrowPart(i, Direction, 420.f);
				const FVector Location = Parts[i].Mesh->GetComponentLocation();
				OutpostShapes::Splash(GetWorld(), Location, Direction, Color(Def().FleshColor), 5, 9.f);
				if (i == AccessoryPart && Def().HasWeakspotAccessory)
				{
					UOutpostAudio::PlayCue(this, FName(TEXT("enemy_shepherd_capsule_break")), &Location);
				}
				else
				{
					UOutpostAudio::Play(this, TEXT("crack"), &Location, 0.7f, 0.15f);
				}
			}
		}
	}
	if (State.ReviveTarget != nullptr && Old.ReviveTarget == nullptr)
	{
		const FVector ReviveOrigin = GetActorLocation();
		UOutpostAudio::PlayCue(this, FName(TEXT("enemy_shepherd_revive")), &ReviveOrigin);
	}
	if (IsBroodEgg())
	{
		UpdateEggVisuals();
		return;
	}
	if (State.EliteFlags != 0)
	{
		EliteTraits.bHasBackShield = (State.EliteFlags & 0x01u) != 0;
		EliteTraits.bHighPitchAttackTelegraph = (State.EliteFlags & 0x02u) != 0;
		ApplyEliteBackShieldVisual();
	}
	if (IsRangeTarget())
	{
		UpdateRangeTargetVisuals();
	}
	if (State.bDead && (!Old.bDead || bRespawned))
	{
		if (!bRespawned && !IsRangeTarget())
		{
			const FVector DeathOrigin = GetActorLocation();
			UOutpostAudio::PlayCue(this, FName(TEXT("enemy_death")), &DeathOrigin);
		}
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		if (ReviveBeamMesh)
		{
			ReviveBeamMesh->SetVisibility(false);
		}
		if (bUsingRealModel)
		{
			if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
			{
				AnimInst->TriggerActionClip(EOutpostEnemyActionClip::Death, true);
			}
			if (!bRespawned)
			{
				BurstAllRemainingDebrisOnDeath(Direction);
			}
			OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), State.bDismembered ? 16 : 8, State.bDismembered ? 13.f : 9.f);
		}
		else if (State.bDismembered)
		{
			for (int32 i = 0; i < PartCount; ++i)
			{
				ThrowPart(i, Direction, i == BodyPart ? 300.f : FMath::FRandRange(180.f, 480.f));
			}
			OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), 16, 13.f);
		}
		else
		{
			// Intact fallen body collapses on the floor so players can dismember it or a Shepherd can revive it.
			Visual->SetRelativeLocation(FVector(0.f, 0.f, -32.f * GetEffectiveScale()));
			Visual->SetRelativeRotation(FRotator(0.f, 0.f, -82.f));
			OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), 8, 9.f);
		}
	}
	else if (State.bDead && State.bDismembered && !Old.bDismembered)
	{
		// Corpse was shot and dismembered while lying on the ground.
		if (bUsingRealModel || bSyntheticBoneZonesActive)
		{
			uint16 AllBreakable = 0;
			for (const FOutpostEnemyBoneHitZoneDef& Z : Def().Model.HitZones)
			{
				if (Z.Breakable && Z.Part >= 0 && Z.Part < PartCount)
				{
					AllBreakable |= static_cast<uint16>(1u << Z.Part);
				}
			}
			const uint16 Remaining = AllBreakable & ~RealHiddenPartsMask;
			State.BrokenParts |= Remaining;
			SyncBrokenPartsOnRealModel(Remaining, Direction);
		}
		else
		{
			for (int32 i = 0; i < PartCount; ++i)
			{
				ThrowPart(i, Direction, i == BodyPart ? 280.f : FMath::FRandRange(200.f, 480.f));
			}
		}
		OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), 16, 13.f);
	}
	else if (!State.bDead && bRespawned)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (Boss && Boss->IsBroodHangingOrDropping())
		{
			GetCharacterMovement()->GravityScale = 0.f;
			GetCharacterMovement()->bOrientRotationToMovement = false;
			GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		}
		else
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
	}
	UpdateCapsulePointLight();
}

void AOutpostEnemy::ThrowPart(int32 Part, const FVector& Direction, float Speed)
{
	UStaticMeshComponent* PartMesh = Parts[Part].Mesh;
	if (!PartMesh->IsVisible() || PartMesh->IsSimulatingPhysics() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (OutpostShapes::ReducedEffects() && Part != BodyPart)
	{
		if (State.bDead)
		{
			// The body falls in one piece.
			PartMesh->AttachToComponent(Parts[BodyPart].Mesh, FAttachmentTransformRules::KeepWorldTransform);
		}
		else
		{
			PartMesh->SetVisibility(false);
			PartMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return;
	}
	PartMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	PartMesh->SetCollisionObjectType(ECC_PhysicsBody);
	PartMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	PartMesh->SetSimulatePhysics(true);
	PartMesh->SetPhysicsLinearVelocity(FMath::VRandCone(Direction, 0.5f) * Speed + FVector(0, 0, 190));
	PartMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 420.f);
}

bool AOutpostEnemy::ShowHit(int32 Part, const FVector& Point, const FVector& Direction, float Damage)
{
	const bool bRangeTgt = IsRangeTarget();
	const bool bActiveBoss = Boss && Boss->IsActiveBoss();
	const bool bArmoredFront = bActiveBoss && Boss->IsFrontArmorHit(Part, Direction);
	const bool bBackShieldHit = HasBackShield() && !bRangeTgt && !Direction.IsNearlyZero()
		&& FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), Direction.GetSafeNormal2D()) > 0.35f;
	const bool bDeflected = bArmoredFront || bBackShieldHit;
	const FLinearColor SplashColor = bDeflected ? FLinearColor(0.75f, 0.78f, 0.84f) : Color(Def().FleshColor);
	OutpostShapes::Splash(GetWorld(), Point, -Direction, SplashColor, IsWeakspot(Part) ? 6 : 3, IsWeakspot(Part) ? 9.f : 6.f);
	UStaticMeshComponent* PartMesh = Parts.IsValidIndex(Part) ? Parts[Part].Mesh.Get() : nullptr;
	if (PartMesh && PartMesh->IsSimulatingPhysics())
	{
		// Bodies on the ground keep reacting to shots.
		PartMesh->AddImpulseAtLocation(Direction * 260.f * PartMesh->GetMass(), Point);
		return false;
	}
	if (State.bInvulnerable)
	{
		return false;
	}
	float PredictedDamage = bActiveBoss ? Boss->ModifyIncomingDamage(Part, Damage, Direction) : Damage;
	if (bBackShieldHit)
	{
		PredictedDamage *= 0.25f;
	}
	if (bUsingRealModel)
	{
		if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
		{
			const EOutpostEnemyActionClip HitClip = OutpostEnemyAnimRules::ComputeHitDirectionClip(
				GetActorForwardVector(), GetActorRightVector(), Direction);
			AnimInst->TriggerActionClip(HitClip, true);
		}
	}
	Flinch = GetActorRotation().UnrotateVector(Direction) * (bDeflected ? 4.f : IsWeakspot(Part) ? 26.f : 15.f);
	const bool bWasAlive = PredictedHealth > 0.f;
	PredictedHealth -= PredictedDamage;
	// Shooting-range targets show hit feedback only and NEVER count as kills.
	if (bRangeTgt)
	{
		return false;
	}
	return bWasAlive && PredictedHealth <= 0.f;
}

void AOutpostEnemy::MulticastHit_Implementation(uint8 Part, FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, APawn* Shooter)
{
	// The shooter has already seen this hit. (Damage contribution & combat lock are tracked strictly inside ApplyHit.)
	if (GetNetMode() != NM_DedicatedServer && Parts.IsValidIndex(Part) && !(Shooter && Shooter->IsLocallyControlled()))
	{
		ShowHit(Part, Point, Direction, 0.f);
	}
}

void AOutpostEnemy::MulticastAttack_Implementation(AOutpostCharacter* Target)
{
	if (State.bDead || State.bInvulnerable)
	{
		return;
	}
	// Visual windup + telegraph audio; melee bite hit-resolution, client acknowledgement, and server silent-client fallback
	// all run through UOutpostAttackSubsystem (single unified attack path, no duplicate ServerBitten path).
	WindupLength = Windup = Def().AttackWindup;
	UOutpostAudio::PlayEnemyTelegraph(this, FName(*Def().Id), GetActorLocation());
	if (bUsingRealModel && GetNetMode() != NM_DedicatedServer)
	{
		if (UOutpostEnemyAnimInstance* AnimInst = GetEnemyAnimInstance())
		{
			AnimInst->TriggerActionClip(EOutpostEnemyActionClip::AttackLunge, true);
		}
	}
}

void AOutpostEnemy::MulticastPlayTelegraphCue_Implementation(FName CueId, FVector_NetQuantize Location)
{
	if (State.bDead || CueId.IsNone())
	{
		return;
	}
	HighPitchTelegraphCount++;
	if (GetNetMode() != NM_DedicatedServer)
	{
		const FVector Loc(Location);
		UOutpostAudio::PlayCue(this, CueId, &Loc, 1.0f, false);
	}
}

void AOutpostEnemy::SetAwakeReplicated(bool bNewAwake)
{
	const bool bTarget = !State.bDead && bNewAwake;
	if (State.bAwake != bTarget)
	{
		const FOutpostEnemyState Old = State;
		State.bAwake = bTarget;
		OnRep_State(Old);
		ForceNetUpdate();
	}
}

void AOutpostEnemy::EnterSleeping(double Now)
{
	CancelReviveChannel();
	CachedNearestPlayer.Reset();
	CachedNoticedTarget.Reset();
	NextTargetScanTime = 0.0;
	BrainState = EOutpostEnemyBrainState::Sleeping;
	bAlerted = false;
	SetAwakeReplicated(false);
	SetClaimedTarget(nullptr);
	LastBiteTime = -100.0;
	PathPoints.Reset();
	PathIndex = 0;
	bLastPathFailed = false;
	ConsecutivePathFailures = 0;
	ResetProgressTracker();
	NextWakeCheckTime = Now + 0.5;
}

void AOutpostEnemy::EnterReturning(double Now)
{
	CancelReviveChannel();
	BrainState = EOutpostEnemyBrainState::Returning;
	SetClaimedTarget(nullptr);
	LastBiteTime = -100.0;
	PathPoints.Reset();
	PathIndex = 0;
	LastPathAttemptTime = -1.0;
	NextPathUpdateTime = 0.0;
	bLastPathFailed = false;
	ConsecutivePathFailures = 0;
	ConsecutiveStuckResets = 0;
	ReturnStartedTime = Now;
	ResetProgressTracker();
	if (!State.bInvulnerable || State.bAwake)
	{
		const FOutpostEnemyState Old = State;
		State.bInvulnerable = true;
		State.bAwake = false;
		OnRep_State(Old);
		ForceNetUpdate();
	}
}

void AOutpostEnemy::FinishReturning()
{
	CancelReviveChannel();
	DamageByPlayerAndWeapon.Reset();
	QuestDamageContributors.Reset();
	const FOutpostEnemyState Old = State;
	State.Health = GetMaxHealth();
	State.bInvulnerable = false;
	State.bAwake = false;
	State.BrokenParts = 0;
	State.HealRevision++;
	ShooterPhase = EShooterPhase::SeekingCover;
	ShooterPhaseEnteredTime = 0.0;
	NextCoverSearchTime = 0.0;
	bHasCoverSpot = false;
	ShotsFromCurrentCover = 0;
	CachedNearestPlayer.Reset();
	CachedNoticedTarget.Reset();
	NextTargetScanTime = 0.0;
	InitPartHealthFromDef();
	GetCharacterMovement()->MaxWalkSpeed = GetEffectiveSpeed();
	BrainState = EOutpostEnemyBrainState::Chasing;
	bAlerted = false;
	ReturnStartedTime = -1.0;
	PathPoints.Reset();
	PathIndex = 0;
	bLastPathFailed = false;
	ConsecutivePathFailures = 0;
	ResetProgressTracker();
	ConsecutiveStuckResets = 0;
	if (Boss)
	{
		const UOutpostData* Data = UOutpostData::Find(this);
		const int32 BossIdx = Data ? Data->FindBossIndexById(Def().Id) : INDEX_NONE;
		if (BossIdx != INDEX_NONE)
		{
			Boss->ConfigureForBoss(BossIdx);
		}
		else
		{
			Boss->ClearBossState();
		}
	}
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::TeleportToSafeHome()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		FinishReturning();
		return;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 60.f;
	const FNavAgentProperties& AgentProps = GetNavAgentPropertiesRef();
	const FRotator Rot = GetActorRotation();

	auto TryPlace = [this, World, NavSys, HalfHeight, &AgentProps, Rot](const FVector& Point, bool bProject) -> bool
	{
		FVector Candidate = Point;
		if (bProject && NavSys)
		{
			FNavLocation Projected;
			if (!NavSys->ProjectPointToNavigation(Point, Projected, FVector(220.f, 220.f, 260.f), &AgentProps))
			{
				return false;
			}
			Candidate = Projected.Location + FVector(0.f, 0.f, HalfHeight + 5.f);
		}
		if (World->FindTeleportSpot(this, Candidate, Rot))
		{
			return TeleportTo(Candidate, Rot, false, false);
		}
		return false;
	};

	bool bPlaced = TryPlace(HomeLocation, true) || TryPlace(HomeLocation, false);

	// Search concentric rings around HomeLocation for a valid navigable fallback spot.
	if (!bPlaced)
	{
		for (int32 Ring = 1; Ring <= 4 && !bPlaced; ++Ring)
		{
			const float Radius = Ring * 140.f;
			for (int32 Dir = 0; Dir < 8 && !bPlaced; ++Dir)
			{
				const float AngleRad = FMath::DegreesToRadians(Dir * 45.f);
				const FVector Probe = HomeLocation + FVector(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 0.f);
				bPlaced = TryPlace(Probe, true);
			}
		}
	}

	// Fallback to any other clear enemy spawn marker in graybox.json.
	if (!bPlaced)
	{
		if (const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this); Data && Data->IsLoaded())
		{
			for (const FOutpostGrayboxMarker& Marker : Data->EnemySpawns())
			{
				if (TryPlace(Marker.Pos + FVector(0.f, 0.f, HalfHeight + 5.f), true))
				{
					HomeLocation = GetActorLocation();
					bPlaced = true;
					break;
				}
			}
		}
	}

	// Final guaranteed fallback so a returning enemy can never remain stuck and permanently invulnerable.
	if (!bPlaced)
	{
		SetActorLocation(HomeLocation + FVector(0.f, 0.f, HalfHeight + 10.f), false, nullptr, ETeleportType::TeleportPhysics);
	}

	FinishReturning();
}

void AOutpostEnemy::FollowNavPathTo(const FVector& Goal, double Now)
{
	UWorld* World = GetWorld();
	FOutpostEnemyFrameCache& Cache = GetEnemyFrameCache(World);
	const double Stagger = static_cast<double>(GetUniqueID() % 11) * 0.03;
	const bool bGoalMoved = FVector::DistSquared(Goal, LastPathGoal) > FMath::Square(180.f);

	bool bWantRepath = false;
	if (bLastPathFailed)
	{
		// After a failed pathfinding attempt, always wait out the failure cooldown before retrying.
		bWantRepath = Now >= NextPathUpdateTime;
	}
	else if (LastPathAttemptTime < 0.0)
	{
		bWantRepath = true;
	}
	else if (Now >= NextPathUpdateTime)
	{
		bWantRepath = true;
	}
	else if ((PathPoints.IsEmpty() || !PathPoints.IsValidIndex(PathIndex) || bGoalMoved)
		&& (Now - LastPathAttemptTime) >= 0.25)
	{
		bWantRepath = true;
	}

	const int32 MaxRepaths = FMath::Max(1, CVarMaxRepathsPerTick.GetValueOnGameThread());
	if (bWantRepath && Cache.RepathsThisTick < MaxRepaths)
	{
		Cache.RepathsThisTick++;
		LastPathAttemptTime = Now;
		LastPathGoal = Goal;
		UNavigationPath* NavPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, GetActorLocation(), Goal, this);
		if (NavPath && NavPath->IsValid() && !NavPath->IsPartial() && NavPath->PathPoints.Num() >= 2)
		{
			PathPoints = NavPath->PathPoints;
			PathIndex = 1;
			bLastPathFailed = false;
			ConsecutivePathFailures = 0;
			NextPathUpdateTime = Now + 0.35 + Stagger;
		}
		else if (NavPath && NavPath->IsValid() && NavPath->PathPoints.Num() >= 2)
		{
			// Partial path (for example blocked by a closed gate): still walk toward the closest reachable edge,
			// but mark the path as incomplete and apply the failure cooldown to avoid spamming queries.
			PathPoints = NavPath->PathPoints;
			PathIndex = 1;
			bLastPathFailed = true;
			ConsecutivePathFailures++;
			NextPathUpdateTime = Now + OutpostEnemyRules::ComputePathFailureCooldown(ConsecutivePathFailures, Stagger);
		}
		else
		{
			PathPoints.Reset();
			PathIndex = 0;
			bLastPathFailed = true;
			ConsecutivePathFailures++;
			NextPathUpdateTime = Now + OutpostEnemyRules::ComputePathFailureCooldown(ConsecutivePathFailures, Stagger);
		}
	}

	const FVector CurrentLocation = GetActorLocation();
	while (PathPoints.IsValidIndex(PathIndex))
	{
		const FVector Delta = PathPoints[PathIndex] - CurrentLocation;
		if (Delta.SizeSquared2D() <= FMath::Square(OutpostEnemyRules::WaypointReachRadiusCm)
			&& FMath::Abs(Delta.Z) <= OutpostEnemyRules::WaypointReachZCm)
		{
			PathIndex++;
		}
		else
		{
			break;
		}
	}

	FVector Move = FVector::ZeroVector;
	if (PathPoints.IsValidIndex(PathIndex))
	{
		Move = (PathPoints[PathIndex] - CurrentLocation).GetSafeNormal2D();
	}
	else if (!bLastPathFailed)
	{
		Move = (Goal - CurrentLocation).GetSafeNormal2D();
	}

	// Local spatial-grid separation + anti-conga-line flanking so groups spread out instead of queuing in a line.
	const FVector DesiredMoveDir = Move.GetSafeNormal2D();
	const FIntPoint MyCell = ToGridCell(CurrentLocation);
	for (int32 Dx = -1; Dx <= 1; ++Dx)
	{
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		{
			const TArray<AOutpostEnemy*>* Bucket = Cache.EnemyGrid.Find(FIntPoint(MyCell.X + Dx, MyCell.Y + Dy));
			if (!Bucket)
			{
				continue;
			}
			for (const AOutpostEnemy* Other : *Bucket)
			{
				if (!Other || Other == this)
				{
					continue;
				}
				const FVector OtherPos = Other->GetActorLocation();
				const FVector Away = CurrentLocation - OtherPos;
				const float Distance = Away.Size2D();
				if (Distance > 1.f && Distance < 140.f && FMath::Abs(Away.Z) < 120.f)
				{
					Move += Away.GetSafeNormal2D() * (1.f - Distance / 140.f) * 0.9f;
				}
				if (!DesiredMoveDir.IsNearlyZero())
				{
					Move += OutpostEnemyRules::ComputeCongaAvoidanceVector(CurrentLocation, OtherPos, DesiredMoveDir, GetUniqueID());
				}
			}
		}
	}

	if (!Move.IsNearlyZero())
	{
		AddMovementInput(Move.GetSafeNormal2D());
	}
}

void AOutpostEnemy::RecoverFromStuck(const FVector& Goal, double Now)
{
	StuckResetCount++;
	ConsecutiveStuckResets++;
	PathPoints.Reset();
	PathIndex = 0;
	NextPathUpdateTime = Now + 0.15;

	if (BrainState == EOutpostEnemyBrainState::Returning)
	{
		TeleportToSafeHome();
		return;
	}

	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 48.f;
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 60.f;
	const FNavAgentProperties& AgentProps = GetNavAgentPropertiesRef();
	const FVector CurrentLocation = GetActorLocation();
	const FRotator Rot = GetActorRotation();

	bool bRecovered = false;
	if (ConsecutiveStuckResets < 2 && NavSys && World)
	{
		const FVector Forward = (Goal - CurrentLocation).GetSafeNormal2D();
		const FVector BaseDir = Forward.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : Forward;
		const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
		FCollisionQueryParams SweepParams(SCENE_QUERY_STAT(OutpostEnemyStuckSweep), false, this);

		static constexpr float CandidateAngles[] = { 0.f, 45.f, -45.f, 90.f, -90.f };
		for (float AngleDeg : CandidateAngles)
		{
			const FVector Dir = BaseDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
			const FVector Desired = CurrentLocation + Dir * 140.f;

			// 1. Must project onto the matching NavMesh; never accept an unprojected fallback point.
			FNavLocation Projected;
			if (!NavSys->ProjectPointToNavigation(Desired, Projected, FVector(150.f, 150.f, 180.f), &AgentProps))
			{
				continue;
			}
			FVector Candidate = Projected.Location + FVector(0.f, 0.f, HalfHeight + 5.f);

			// 2. Capsule sweep must be completely unobstructed (blocks closed doors and walls).
			if (World->SweepTestByChannel(CurrentLocation, Candidate, FQuat::Identity, ECC_Pawn, CapsuleShape, SweepParams))
			{
				continue;
			}

			// 3. Target must be reachable by a short, complete NavMesh path from CurrentLocation.
			UNavigationPath* ReachPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, CurrentLocation, Projected.Location, this);
			if (!ReachPath || !ReachPath->IsValid() || ReachPath->IsPartial() || ReachPath->GetPathLength() > 400.f)
			{
				continue;
			}

			if (World->FindTeleportSpot(this, Candidate, Rot) && TeleportTo(Candidate, Rot, false, false))
			{
				bRecovered = true;
				break;
			}
		}
	}

	if (!bRecovered)
	{
		if (bHasWaveGoal && World)
		{
			// Wave attackers never leash back invulnerably; nudge onto a clear navigable point toward WaveGoal or home.
			FVector RetrySpot = HomeLocation;
			if (NavSys)
			{
				FNavLocation Projected;
				const FVector MidGoal = FMath::Lerp(CurrentLocation, WaveGoal, 0.25f);
				if (NavSys->ProjectPointToNavigation(MidGoal, Projected, FVector(300.f, 300.f, 300.f), &AgentProps))
				{
					RetrySpot = Projected.Location + FVector(0.f, 0.f, HalfHeight + 5.f);
				}
			}
			if (World->FindTeleportSpot(this, RetrySpot, Rot))
			{
				TeleportTo(RetrySpot, Rot, false, false);
			}
			ResetProgressTracker();
		}
		else
		{
			// No unobstructed local recovery spot: return home instead of teleporting through geometry.
			EnterReturning(Now);
		}
	}
	else
	{
		ResetProgressTracker();
	}

	UE_LOG(LogTemp, Verbose, TEXT("outpost: stuck recovery for '%s' (count=%d, local=%d)"),
		*GetName(), StuckResetCount, bRecovered ? 1 : 0);
}

void AOutpostEnemy::TickHatchStateForTest(double SimulatedNow)
{
	if (State.bHatching && SimulatedNow >= HatchEndServerTime)
	{
		State.bHatching = false;
		HatchEndServerTime = -1.0;
	}
}

void AOutpostEnemy::Think(float DeltaSeconds)
{
	if (Boss && Boss->IsActiveBoss())
	{
		Boss->ServerTickBoss(DeltaSeconds);
		return;
	}
	if (IsBroodEgg() || IsRangeTarget())
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	UpdateFleeState(Now);
	if (Now < FleeUntilTime)
	{
		// N39 Nine Lives: flee along the NavMesh to a fixed reachable goal with stuck recovery (never spin in place).
		SetClaimedTarget(nullptr);
		SetAwakeReplicated(true);
		const FVector CurrentLoc = GetActorLocation();
		if (!bHasFleeGoal)
		{
			const FVector ThreatLoc = CachedNearestPlayer.Get() ? CachedNearestPlayer->GetActorLocation() : HomeLocation;
			FleeGoalLocation = PickReachableFleeGoal(ThreatLoc);
			bHasFleeGoal = true;
			ResetProgressTracker();
		}
		if (FVector::DistSquared2D(CurrentLoc, FleeGoalLocation) <= FMath::Square(140.f))
		{
			FleeUntilTime = Now;
			bHasFleeGoal = false;
			ResetProgressTracker();
			return;
		}
		FollowNavPathTo(FleeGoalLocation, Now);
		const float RemainingFlee = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLoc, PathPoints, PathIndex, FleeGoalLocation);
		if (OutpostEnemyRules::UpdateProgressTracker(FleeGoalLocation, RemainingFlee, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
		{
			RecoverFromStuck(FleeGoalLocation, Now);
			const FVector ThreatLoc = CachedNearestPlayer.Get() ? CachedNearestPlayer->GetActorLocation() : CurrentLoc;
			FleeGoalLocation = PickReachableFleeGoal(ThreatLoc);
			ResetProgressTracker();
		}
		return;
	}
	if (State.bHatching)
	{
		if (Now < HatchEndServerTime)
		{
			// Hatchling is already vulnerable to player fire during its 32-frame Hatch clip,
			// but stays rooted and does not claim attack slots or attack until standing up.
			SetClaimedTarget(nullptr);
			ResetProgressTracker();
			return;
		}
		State.bHatching = false;
		HatchEndServerTime = -1.0;
		ForceNetUpdate();
	}
	if (Now < StaggeredUntil)
	{
		ResetProgressTracker();
		return;
	}
	if (BrainState == EOutpostEnemyBrainState::Sleeping && Now < NextWakeCheckTime)
	{
		return;
	}

	FOutpostEnemyFrameCache& Cache = GetEnemyFrameCache(World);
	const int32 MaxAttackers = FMath::Max(1, CVarMaxAttackers.GetValueOnGameThread());
	const FVector CurrentLocation = GetActorLocation();
	const double TargetScanStagger = static_cast<double>(GetUniqueID() % 9) * 0.03;

	// Stagger full living-player scans across enemies (4 Hz instead of every tick at 300 enemies).
	AOutpostCharacter* NearestPlayer = CachedNearestPlayer.Get();
	AOutpostCharacter* NoticedPlayer = CachedNoticedTarget.Get();
	const bool bNeedFullScan = Now >= NextTargetScanTime
		|| !NearestPlayer || !NearestPlayer->IsAlive()
		|| (NoticedPlayer && !NoticedPlayer->IsAlive());

	float NearestDistSq = TNumericLimits<float>::Max();
	float NoticedDistSq = TNumericLimits<float>::Max();
	if (bNeedFullScan)
	{
		NextTargetScanTime = Now + 0.25 + TargetScanStagger;
		NearestPlayer = nullptr;
		NoticedPlayer = nullptr;
		for (AOutpostCharacter* Player : Cache.LivingPlayers)
		{
			if (!IsValid(Player) || !IsTargetableCombatPlayer(Player))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Player->GetActorLocation(), CurrentLocation);
			if (DistSq < NearestDistSq)
			{
				NearestDistSq = DistSq;
				NearestPlayer = Player;
			}
			if (DistSq < NoticedDistSq
				&& OutpostEnemyRules::CanNoticePlayer(FMath::Sqrt(DistSq), Player->NoticeRadius(), bAlerted))
			{
				NoticedDistSq = DistSq;
				NoticedPlayer = Player;
			}
		}
		CachedNearestPlayer = NearestPlayer;
		CachedNoticedTarget = NoticedPlayer;
	}
	else
	{
		NearestDistSq = FVector::DistSquared(NearestPlayer->GetActorLocation(), CurrentLocation);
		if (NoticedPlayer)
		{
			NoticedDistSq = FVector::DistSquared(NoticedPlayer->GetActorLocation(), CurrentLocation);
			if (!OutpostEnemyRules::CanNoticePlayer(FMath::Sqrt(NoticedDistSq), NoticedPlayer->NoticeRadius(), bAlerted))
			{
				NoticedPlayer = nullptr;
				CachedNoticedTarget.Reset();
				NoticedDistSq = TNumericLimits<float>::Max();
			}
		}
		else if (OutpostEnemyRules::CanNoticePlayer(FMath::Sqrt(NearestDistSq), NearestPlayer->NoticeRadius(), bAlerted))
		{
			NoticedPlayer = NearestPlayer;
			CachedNoticedTarget = NearestPlayer;
			NoticedDistSq = NearestDistSq;
		}
	}

	if (BrainState == EOutpostEnemyBrainState::Returning)
	{
		State.Health = OutpostEnemyRules::ComputeReturnHeal(State.Health, GetMaxHealth(), DeltaSeconds);
		if (OutpostEnemyRules::HasReachedHome(CurrentLocation, HomeLocation))
		{
			FinishReturning();
			if (OutpostEnemyRules::ShouldSleep(NearestPlayer != nullptr, NearestPlayer ? FMath::Sqrt(NearestDistSq) : TNumericLimits<float>::Max()))
			{
				EnterSleeping(Now);
			}
			return;
		}
		if (OutpostEnemyRules::HasReturnTimedOut(Now, ReturnStartedTime))
		{
			TeleportToSafeHome();
			return;
		}
		FollowNavPathTo(HomeLocation, Now);
		const float RemainingHome = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, HomeLocation);
		if (OutpostEnemyRules::UpdateProgressTracker(HomeLocation, RemainingHome, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
		{
			RecoverFromStuck(HomeLocation, Now);
		}
		return;
	}

	const float NearestDistance = NearestPlayer ? FMath::Sqrt(NearestDistSq) : TNumericLimits<float>::Max();
	if (bHasWaveGoal)
	{
		// Wave attackers march relentlessly toward the breach point (Porter's hall) unless a player intercepts nearby.
		const float InterceptRange = GetEffectiveAttackRange() * 4.5f;
		if (!NoticedPlayer || FMath::Sqrt(NoticedDistSq) > InterceptRange)
		{
			CancelReviveChannel();
			SetClaimedTarget(nullptr);
			BrainState = EOutpostEnemyBrainState::Chasing;
			SetAwakeReplicated(true);
			FollowNavPathTo(WaveGoal, Now);
			const float RemainingWave = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, WaveGoal);
			if (OutpostEnemyRules::UpdateProgressTracker(WaveGoal, RemainingWave, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
			{
				RecoverFromStuck(WaveGoal, Now);
			}
			return;
		}
	}
	else
	{
		if (OutpostEnemyRules::ShouldSleep(NearestPlayer != nullptr, NearestDistance))
		{
			EnterSleeping(Now);
			return;
		}

		if (OutpostEnemyRules::ShouldLeash(CurrentLocation, HomeLocation))
		{
			EnterReturning(Now);
			return;
		}

		// Sneaking check: players outside NoticeRadius() remain undetected until they shoot or get close.
		bAlerted = NoticedPlayer != nullptr;
		if (!NoticedPlayer)
		{
			EnterSleeping(Now);
			return;
		}
	}

	// Prefer an already-reachable nearby noticed player with a free attack slot; never claim slots from far away or behind walls.
	AOutpostCharacter* Target = NoticedPlayer;
	const float EffectiveAttackRange = GetEffectiveAttackRange();
	const bool bIsRanged = HasDataAttacks();
	const float SlotAcquireCap = bIsRanged ? EffectiveAttackRange : (EffectiveAttackRange * OutpostEnemyRules::AttackSlotAcquireMultiplier);
	const float AcquireRadiusSq = FMath::Square(SlotAcquireCap);
	if (bNeedFullScan && NoticedDistSq <= AcquireRadiusSq)
	{
		float BestNearDistSq = TNumericLimits<float>::Max();
		for (AOutpostCharacter* Player : Cache.LivingPlayers)
		{
			if (!IsValid(Player) || !IsTargetableCombatPlayer(Player))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Player->GetActorLocation(), CurrentLocation);
			if (DistSq > AcquireRadiusSq || DistSq >= BestNearDistSq)
			{
				continue;
			}
			if (!OutpostEnemyRules::CanNoticePlayer(FMath::Sqrt(DistSq), Player->NoticeRadius(), bAlerted))
			{
				continue;
			}
			const bool bAlreadyClaimed = ClaimedTarget.Get() == Player;
			if (OutpostEnemyRules::CanClaimAttackSlot(Player->GetAttackerCount(), MaxAttackers, bAlreadyClaimed)
				&& HasAttackLineOfSight(Player))
			{
				BestNearDistSq = DistSq;
				Target = Player;
			}
		}
		CachedNoticedTarget = Target;
	}

	const FVector ToTarget = Target->GetActorLocation() - CurrentLocation;
	const FVector Forward = ToTarget.GetSafeNormal2D();
	const float Distance = ToTarget.Size();

	// Finding 11: During Brood Mother's Scream windup, cave hatchlings hold back at safe distance instead of stacking bites.
	if ((QuestEnemyTag == FName(TEXT("Enemy.Boss.BroodHatchling")) || QuestEnemyTag == FName(TEXT("Enemy.Boss.Broodlings")))
		&& UOutpostBossComponent::IsAnyBroodScreamActiveNear(World, CurrentLocation))
	{
		SetClaimedTarget(nullptr);
		BrainState = EOutpostEnemyBrainState::Chasing;
		SetAwakeReplicated(true);
		ResetProgressTracker();
		if (Distance < OutpostBossRules::BroodScreamHatchlingHoldDistCm && !Forward.IsNearlyZero())
		{
			AddMovementInput(-Forward);
		}
		return;
	}

	const bool bAlreadyClaimed = ClaimedTarget.Get() == Target;
	const float SlotCheckRange = bIsRanged
		? EffectiveAttackRange
		: (EffectiveAttackRange * (bAlreadyClaimed ? OutpostEnemyRules::AttackSlotReleaseMultiplier : OutpostEnemyRules::AttackSlotAcquireMultiplier));
	const bool bWithinSlotRange = Distance <= SlotCheckRange;
	const bool bHasLos = bWithinSlotRange ? HasAttackLineOfSight(Target) : false;
	const bool bHasReachablePath = !bLastPathFailed || bHasLos;

	// Ranged enemies only claim a slot when genuinely ready to fire (not seeking/waiting in cover, reviving, or on long cooldown).
	const bool bReadyForRangedSlot = Now >= (NextAttack - 0.35)
		&& !IsChannelingRevive()
		&& (!Def().UsesCover || ShooterPhase == EShooterPhase::PeekingToFire);
	const bool bWantSlot = bIsRanged
		? OutpostEnemyRules::ShouldHoldRangedAttackSlot(Distance, EffectiveAttackRange, bHasLos, bReadyForRangedSlot)
		: OutpostEnemyRules::ShouldHoldAttackSlot(Distance, EffectiveAttackRange, bHasLos, bHasReachablePath, bAlreadyClaimed);

	bool bHasAttackSlot = false;
	if (bWantSlot && OutpostEnemyRules::CanClaimAttackSlot(Target->GetAttackerCount(), MaxAttackers, bAlreadyClaimed))
	{
		SetClaimedTarget(Target);
		bHasAttackSlot = true;
	}
	else
	{
		SetClaimedTarget(nullptr);
	}

	if (Def().CanRevive && ThinkShepherd(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds))
	{
		return;
	}

	if (Def().UsesCover)
	{
		ThinkShooter(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds);
		return;
	}

	if (HasDataAttacks())
	{
		ThinkDataDrivenRanged(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds);
		return;
	}

	if (bHasAttackSlot && bHasLos && Distance < EffectiveAttackRange * 0.85f)
	{
		BrainState = EOutpostEnemyBrainState::Attacking;
		SetAwakeReplicated(true);
		ResetProgressTracker();
		ConsecutiveStuckResets = 0;
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Forward.Rotation(), DeltaSeconds, 10.f));
		if (Now >= NextAttack)
		{
			NextAttack = Now + Def().AttackInterval;
			LastBiteTime = Now + Def().AttackWindup;
			if (HasHighPitchAttackTelegraph())
			{
				MulticastPlayTelegraphCue(FName(TEXT("enemy_choirboy_telegraph")), GetActorLocation());
			}
			if (AOutpostPlayerState* TargetPS = AOutpostPlayerState::FromPawn(Target))
			{
				TargetPS->NotifyCombatActivity();
			}
			// Route melee bites through UOutpostAttackSubsystem so the hit PC decides & acknowledges,
			// while a silent client falls back to the generous server check (no second bite-only path).
			if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(this))
			{
				FOutpostAttackDef BiteDef;
				BiteDef.Id = TEXT("melee_bite");
				BiteDef.Name = Def().Name;
				BiteDef.Shape = TEXT("cone");
				BiteDef.GroundTelegraph = false;
				BiteDef.WarningSeconds = Def().AttackWindup;
				BiteDef.Radius = EffectiveAttackRange;
				BiteDef.HalfAngleDegrees = 65.f;
				BiteDef.VerticalHalfHeight = 160.f;
				BiteDef.Damage = GetEffectiveAttackDamage();
				BiteDef.RequireLineOfSight = true;
				BiteDef.TargetAtPlayer = false;
				BiteDef.Color = Def().FleshColor;
				LastTriggeredAttackId = AttackSys->StartAttackFromDef(this, BiteDef, GetActorLocation(), Forward);
			}
			MulticastAttack(Target);
		}
		return;
	}
	if (Now < LastBiteTime)
	{
		if (!bHasLos || !bHasAttackSlot)
		{
			LastBiteTime = -100.0;
		}
		else
		{
			ResetProgressTracker();
			return;
		}
	}

	// Waiting enemies with clear sight hold at a short standoff radius instead of crowding the target.
	if (!bHasAttackSlot && bHasLos && Distance <= EffectiveAttackRange * 2.1f)
	{
		BrainState = EOutpostEnemyBrainState::Chasing;
		SetAwakeReplicated(true);
		ResetProgressTracker();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Forward.Rotation(), DeltaSeconds, 8.f));
		if (Distance < EffectiveAttackRange * 1.4f)
		{
			AddMovementInput(-Forward);
		}
		else
		{
			const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Forward) * (GetUniqueID() % 2 ? 1.f : -1.f);
			AddMovementInput(Tangent * 0.45f);
		}
		return;
	}

	BrainState = EOutpostEnemyBrainState::Chasing;
	SetAwakeReplicated(true);
	const FVector ApproachGoal = ComputeFlankGoal(Target->GetActorLocation());
	FollowNavPathTo(ApproachGoal, Now);
	const float RemainingDist = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, Target->GetActorLocation());
	if (OutpostEnemyRules::UpdateProgressTracker(Target->GetActorLocation(), RemainingDist, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
	{
		RecoverFromStuck(Target->GetActorLocation(), Now);
	}
}

FVector AOutpostEnemy::ComputeFlankGoal(const FVector& TargetLocation) const
{
	const FVector CurrentLocation = GetActorLocation();
	// Only flank on the same floor so multi-story spirals and gallery ramps follow the direct NavMesh path.
	if (FMath::Abs(TargetLocation.Z - CurrentLocation.Z) > 160.f || Def().FlankWeight <= KINDA_SMALL_NUMBER)
	{
		return TargetLocation;
	}
	const FVector FlankCandidate = OutpostEnemyRules::ComputeFlankApproachPoint(
		CurrentLocation, TargetLocation, GetUniqueID(), Def().FlankWeight, GetEffectiveAttackRange());
	if (FlankCandidate.Equals(TargetLocation, 1.f))
	{
		return TargetLocation;
	}
	if (UWorld* World = GetWorld())
	{
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(FlankCandidate, Projected, FVector(160.f, 160.f, 180.f), &GetNavAgentPropertiesRef()))
			{
				// Never project a flank point across a wall into another room or outside the courtyard.
				FCollisionQueryParams FlankWallQuery(SCENE_QUERY_STAT(OutpostFlankWallCheck), false, this);
				const FVector TargetChest = TargetLocation + FVector(0.f, 0.f, 60.f);
				const FVector FlankChest = Projected.Location + FVector(0.f, 0.f, 60.f);
				if (!World->LineTraceTestByChannel(TargetChest, FlankChest, ECC_WorldStatic, FlankWallQuery))
				{
					return Projected.Location;
				}
			}
			return TargetLocation;
		}
	}
	return FlankCandidate;
}

bool AOutpostEnemy::ThinkShepherd(
	AOutpostCharacter* Target,
	float Distance,
	const FVector& Forward,
	bool bHasLos,
	bool bHasAttackSlot,
	double Now,
	float DeltaSeconds)
{
	const FOutpostEnemyDef& D = Def();
	const FVector CurrentLocation = GetActorLocation();

	// Continue or validate an active revival channel.
	if (AOutpostEnemy* ChannelTarget = State.ReviveTarget.Get())
	{
		const float DistToCorpse = FVector::Dist(CurrentLocation, ChannelTarget->GetActorLocation());
		if (!CanReviveNow() || !ChannelTarget->State.bDead || ChannelTarget->IsDismembered()
			|| DistToCorpse > FMath::Max(400.f, D.ReviveRange * 1.25f))
		{
			CancelReviveChannel();
			return false;
		}
		SetClaimedTarget(nullptr);
		BrainState = EOutpostEnemyBrainState::Attacking;
		SetAwakeReplicated(true);
		ResetProgressTracker();
		const FVector ToCorpse = (ChannelTarget->GetActorLocation() - CurrentLocation).GetSafeNormal2D();
		if (!ToCorpse.IsNearlyZero())
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), ToCorpse.Rotation(), DeltaSeconds, 9.f));
		}
		if (Now >= ReviveCompleteTime)
		{
			ChannelTarget->ReviveFromShepherd(this);
			CancelReviveChannel();
			NextReviveTime = Now + static_cast<double>(FMath::Max(0.5f, GetEffectiveReviveCooldown()));
		}
		return true;
	}

	// If the shoulder Amber Capsule was destroyed or cooldown is active, fall back to ranged self-defense.
	if (!CanReviveNow() || Now < NextReviveTime)
	{
		return false;
	}

	// Scan the per-frame fallen corpse cache for the nearest non-dismembered fallen ally.
	const FOutpostEnemyFrameCache& Cache = GetEnemyFrameCache(GetWorld());
	AOutpostEnemy* BestCorpse = nullptr;
	float BestDistSq = FMath::Square(FMath::Max(600.f, D.ReviveRange * 1.75f));
	for (AOutpostEnemy* Candidate : Cache.FallenEnemies)
	{
		if (!Candidate || Candidate == this || !Candidate->CanBeRevived())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(CurrentLocation, Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestCorpse = Candidate;
		}
	}
	if (!BestCorpse)
	{
		return false;
	}

	SetClaimedTarget(nullptr);
	SetAwakeReplicated(true);
	const float DistToCorpse = FMath::Sqrt(BestDistSq);
	if (DistToCorpse <= FMath::Max(350.f, D.ReviveRange))
	{
		const FOutpostEnemyState Old = State;
		State.ReviveTarget = BestCorpse;
		BestCorpse->ActiveReviver = this;
		ReviveCompleteTime = Now + static_cast<double>(FMath::Max(0.4f, GetEffectiveReviveSeconds()));
		BrainState = EOutpostEnemyBrainState::Attacking;
		ResetProgressTracker();
		OnRep_State(Old);
		ForceNetUpdate();
		return true;
	}

	BrainState = EOutpostEnemyBrainState::Chasing;
	FollowNavPathTo(BestCorpse->GetActorLocation(), Now);
	const float RemainingDist = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, BestCorpse->GetActorLocation());
	if (OutpostEnemyRules::UpdateProgressTracker(BestCorpse->GetActorLocation(), RemainingDist, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
	{
		RecoverFromStuck(BestCorpse->GetActorLocation(), Now);
	}
	return true;
}

void AOutpostEnemy::UpdateShepherdBeamVisual(double Now)
{
	if (!ReviveBeamMesh)
	{
		return;
	}
	const AOutpostEnemy* RevTarget = State.ReviveTarget.Get();
	if (State.bDead || !RevTarget || !IsReviveCapsuleIntact() || !Parts.IsValidIndex(GearPart))
	{
		ReviveBeamMesh->SetVisibility(false);
		return;
	}
	FVector StaffTip = Parts[GearPart].Mesh->GetComponentLocation() + GetActorUpVector() * (68.f * GetEffectiveScale());
	const FOutpostEnemyModelDef& Model = Def().Model;
	if (bUsingRealModel && RealMesh && !Model.BeamOriginBone.IsEmpty())
	{
		const FName BeamBone(*Model.BeamOriginBone);
		if (RealMesh->GetBoneIndex(BeamBone) != INDEX_NONE)
		{
			const FVector LocalTip = Model.BeamOriginOffset.Num() == 3
				? FVector(Model.BeamOriginOffset[0], Model.BeamOriginOffset[1], Model.BeamOriginOffset[2])
				: FVector::ZeroVector;
			StaffTip = RealMesh->GetSocketTransform(BeamBone, RTS_World).TransformPosition(LocalTip);
		}
	}
	const FVector Goal = RevTarget->GetActorLocation();
	const FVector Delta = Goal - StaffTip;
	const float Length = Delta.Size();
	if (Length < 10.f)
	{
		ReviveBeamMesh->SetVisibility(false);
		return;
	}
	const FQuat BeamRot = FRotationMatrix::MakeFromZ(Delta / Length).ToQuat();
	const float Pulse = 1.f + 0.35f * FMath::Sin(static_cast<float>(Now) * 14.f);
	ReviveBeamMesh->SetWorldLocationAndRotation(StaffTip + Delta * 0.5f, BeamRot);
	ReviveBeamMesh->SetWorldScale3D(FVector(0.11f * Pulse, 0.11f * Pulse, Length / 100.f));
	OutpostShapes::SetColor(ReviveBeamMesh, FLinearColor(1.0f, 0.78f, 0.14f) * (1.0f + 0.3f * Pulse));
	ReviveBeamMesh->SetVisibility(true);
}

void AOutpostEnemy::SetShooterPhase(EShooterPhase NewPhase, double Now)
{
	if (ShooterPhase != NewPhase)
	{
		ShooterPhase = NewPhase;
		ShooterPhaseEnteredTime = Now;
		const bool bNowInCover = (NewPhase == EShooterPhase::InCoverWait);
		if (HasAuthority() && State.bInCover != bNowInCover)
		{
			State.bInCover = bNowInCover;
			ForceNetUpdate();
		}
	}
}

void AOutpostEnemy::GetAttackRangeBounds(float& OutMinRange, float& OutMaxRange) const
{
	OutMinRange = TNumericLimits<float>::Max();
	OutMaxRange = 0.f;
	if (const UOutpostData* Data = UOutpostData::Find(this))
	{
		for (const FString& AttackId : Def().Attacks)
		{
			if (const FOutpostAttackDef* AttackDef = Data->FindAttack(AttackId))
			{
				OutMinRange = FMath::Min(OutMinRange, AttackDef->MinRange);
				OutMaxRange = FMath::Max(OutMaxRange, AttackDef->MaxRange);
			}
		}
	}
	if (OutMinRange > OutMaxRange)
	{
		OutMinRange = 0.f;
		OutMaxRange = GetEffectiveAttackRange();
	}
}

bool AOutpostEnemy::FindBestCoverSpot(const AOutpostCharacter* Target, bool bForceRelocate, FVector& OutCoverPos, FVector& OutPeekPos) const
{
	UWorld* World = GetWorld();
	if (!World || !Target)
	{
		return false;
	}
	const FVector EnemyPos = GetActorLocation();
	const FVector TargetPos = Target->GetActorLocation();
	const FOutpostEnemyDef& D = Def();
	const float PrefMin = D.PreferredMinRange > 0.f ? D.PreferredMinRange : 900.f;
	const float PrefMax = D.PreferredMaxRange > 0.f ? D.PreferredMaxRange : 2200.f;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const FNavAgentProperties& AgentProps = GetNavAgentPropertiesRef();

	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostCoverCheck), false, this);
	Query.AddIgnoredActor(Target);

	auto HasLosFrom = [World, &TargetPos, &StaticObjects, &Query](const FVector& Point, float HeightCm) -> bool
	{
		FHitResult DummyHit;
		return !World->LineTraceSingleByObjectType(DummyHit, Point + FVector(0.f, 0.f, HeightCm), TargetPos + FVector(0.f, 0.f, 45.f), StaticObjects, Query);
	};

	auto ProjectNav = [NavSys, &AgentProps](const FVector& Raw, FVector& OutProjected) -> bool
	{
		if (!NavSys)
		{
			OutProjected = Raw;
			return true;
		}
		FNavLocation Proj;
		if (!NavSys->ProjectPointToNavigation(Raw, Proj, FVector(140.f, 140.f, 180.f), &AgentProps))
		{
			return false;
		}
		OutProjected = Proj.Location;
		return true;
	};

	float BestScore = -1e8f;
	FVector BestCover = FVector::ZeroVector;
	FVector BestPeek = FVector::ZeroVector;

	auto EvaluateCandidate = [&](const FVector& RawCover, const FVector& RawPeekLeft, const FVector& RawPeekRight)
	{
		FVector Cover = RawCover;
		if (!ProjectNav(RawCover, Cover) || FMath::Abs(Cover.Z - EnemyPos.Z) > 260.f)
		{
			return;
		}
		FVector PeekLeft = Cover;
		FVector PeekRight = Cover;
		const bool bPeekLeftValid = ProjectNav(RawPeekLeft, PeekLeft) && FMath::Abs(PeekLeft.Z - Cover.Z) <= 120.f && HasLosFrom(PeekLeft, 95.f);
		const bool bPeekRightValid = ProjectNav(RawPeekRight, PeekRight) && FMath::Abs(PeekRight.Z - Cover.Z) <= 120.f && HasLosFrom(PeekRight, 95.f);
		const bool bStandingPeekValid = HasLosFrom(Cover, 115.f);
		const bool bHasPeek = bPeekLeftValid || bPeekRightValid || bStandingPeekValid;
		if (!bHasPeek)
		{
			// Never choose cover that has zero valid firing angle.
			return;
		}
		const bool bBlocksCrouch = !HasLosFrom(Cover, 65.f);
		const float Score = OutpostEnemyRules::ScoreCoverSpot(
			Cover, EnemyPos, TargetPos, LastCoverSpot, PrefMin, PrefMax, bBlocksCrouch, bHasPeek, bForceRelocate);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestCover = Cover;
			BestPeek = bPeekLeftValid ? PeekLeft : (bPeekRightValid ? PeekRight : Cover);
		}
	};

	// 1. Evaluate actual cover geometry from graybox.json (blocks with kind == "cover").
	if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(this); Graybox && Graybox->IsLoaded())
	{
		for (const FOutpostGrayboxBox& Box : Graybox->Boxes())
		{
			if (!Box.Kind.Equals(TEXT("cover"), ESearchCase::IgnoreCase))
			{
				continue;
			}
			if (FVector::DistSquared2D(Box.Center, EnemyPos) > FMath::Square(2600.f))
			{
				continue;
			}
			const FVector AwayFromTarget = (Box.Center - TargetPos).GetSafeNormal2D();
			if (AwayFromTarget.IsNearlyZero())
			{
				continue;
			}
			const FVector Side = FVector::CrossProduct(FVector::UpVector, AwayFromTarget).GetSafeNormal2D();
			const float HalfExtent = FMath::Max(Box.Size.X, Box.Size.Y) * 0.5f;
			const FVector CoverPoint(Box.Center.X + AwayFromTarget.X * (HalfExtent + 80.f),
				Box.Center.Y + AwayFromTarget.Y * (HalfExtent + 80.f), EnemyPos.Z);
			const FVector PeekLeft = CoverPoint + Side * (HalfExtent + 75.f);
			const FVector PeekRight = CoverPoint - Side * (HalfExtent + 75.f);
			EvaluateCandidate(CoverPoint, PeekLeft, PeekRight);
		}
	}

	// 2. Also probe a radial ring around the Shooter (supports the shooting range and open terrain).
	const FVector FromTarget = (EnemyPos - TargetPos).GetSafeNormal2D();
	const FVector BaseDir = FromTarget.IsNearlyZero() ? FVector::ForwardVector : FromTarget;
	const float IdealDist = 0.5f * (PrefMin + PrefMax);
	static constexpr float ProbeAngles[] = { -70.f, -45.f, -25.f, 0.f, 25.f, 45.f, 70.f };
	for (float AngleDeg : ProbeAngles)
	{
		const FVector Ray = BaseDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Ray).GetSafeNormal2D();
		const FVector Probe(TargetPos.X + Ray.X * IdealDist, TargetPos.Y + Ray.Y * IdealDist, EnemyPos.Z);
		EvaluateCandidate(Probe, Probe + Side * 130.f, Probe - Side * 130.f);
	}

	if (BestScore > -1e7f)
	{
		OutCoverPos = BestCover;
		OutPeekPos = BestPeek;
		return true;
	}
	return false;
}

void AOutpostEnemy::ThinkShooter(
	AOutpostCharacter* Target,
	float Distance,
	const FVector& Forward,
	bool bHasLos,
	bool bHasAttackSlot,
	double Now,
	float DeltaSeconds)
{
	const FVector CurrentLocation = GetActorLocation();
	const FOutpostEnemyDef& D = Def();
	SetAwakeReplicated(true);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Forward.Rotation(), DeltaSeconds, 9.f));

	// Dead-zone protection: if player rushed inside MinRange (< 420 cm) or moved past MaxRange (> 2500 cm), break cover and kite/advance.
	float MinAttackRange = 0.f;
	float MaxAttackRange = GetEffectiveAttackRange();
	GetAttackRangeBounds(MinAttackRange, MaxAttackRange);
	if (Distance < MinAttackRange || Distance > MaxAttackRange)
	{
		bHasCoverSpot = false;
		SetClaimedTarget(nullptr);
		ThinkDataDrivenRanged(Target, Distance, Forward, bHasLos, false, Now, DeltaSeconds);
		return;
	}

	const bool bTargetMovedFar = bHasCoverSpot && FVector::Dist2D(CurrentCoverSpot, Target->GetActorLocation()) > (D.PreferredMaxRange * 1.25f);
	if (!bHasCoverSpot || bTargetMovedFar || ShooterPhase == EShooterPhase::Repositioning)
	{
		const bool bForceRelocate = (ShooterPhase == EShooterPhase::Repositioning);
		FOutpostEnemyFrameCache& Cache = GetEnemyFrameCache(GetWorld());
		const int32 MaxCoverSearches = FMath::Max(1, CVarMaxCoverSearchesPerTick.GetValueOnGameThread());
		const double Stagger = static_cast<double>(GetUniqueID() % 11) * 0.05;

		if (Now >= NextCoverSearchTime && Cache.CoverSearchesThisTick < MaxCoverSearches)
		{
			Cache.CoverSearchesThisTick++;
			FVector NewCover = FVector::ZeroVector;
			FVector NewPeek = FVector::ZeroVector;
			if (FindBestCoverSpot(Target, bForceRelocate, NewCover, NewPeek))
			{
				CurrentCoverSpot = NewCover;
				CurrentPeekSpot = NewPeek;
				bHasCoverSpot = true;
				NextCoverSearchTime = Now + 1.0 + Stagger;
				SetShooterPhase(EShooterPhase::SeekingCover, Now);
			}
			else
			{
				// Back off after failed cover search so we never hammer traces every tick.
				NextCoverSearchTime = Now + 1.5 + Stagger;
				ThinkDataDrivenRanged(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds);
				return;
			}
		}
		else
		{
			ThinkDataDrivenRanged(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds);
			return;
		}
	}

	// Phase timeout protection: never wait forever in SeekingCover, InCoverWait, or PeekingToFire.
	if ((Now - ShooterPhaseEnteredTime) >= OutpostEnemyRules::ShooterPhaseTimeoutSeconds && ShooterPhase != EShooterPhase::Repositioning)
	{
		LastCoverSpot = CurrentCoverSpot;
		bHasCoverSpot = false;
		SetShooterPhase(EShooterPhase::Repositioning, Now);
		ThinkDataDrivenRanged(Target, Distance, Forward, bHasLos, bHasAttackSlot, Now, DeltaSeconds);
		return;
	}

	if (ShooterPhase == EShooterPhase::SeekingCover)
	{
		if (FVector::Dist2D(CurrentLocation, CurrentCoverSpot) <= 135.f)
		{
			SetShooterPhase(EShooterPhase::InCoverWait, Now);
			CoverWaitUntil = Now + 0.45;
			ResetProgressTracker();
			return;
		}
		BrainState = EOutpostEnemyBrainState::Chasing;
		FollowNavPathTo(CurrentCoverSpot, Now);
		const float Remaining = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, CurrentCoverSpot);
		if (OutpostEnemyRules::UpdateProgressTracker(CurrentCoverSpot, Remaining, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
		{
			bHasCoverSpot = false;
			RecoverFromStuck(CurrentCoverSpot, Now);
		}
		return;
	}

	if (ShooterPhase == EShooterPhase::InCoverWait)
	{
		BrainState = EOutpostEnemyBrainState::Chasing;
		ResetProgressTracker();
		if (Now >= CoverWaitUntil && Now >= NextAttack)
		{
			SetShooterPhase(EShooterPhase::PeekingToFire, Now);
		}
		return;
	}

	// PeekingToFire: step out to CurrentPeekSpot if needed, then fire a clearly telegraphed Line shot.
	const bool bClearShot = HasAttackLineOfSight(Target);
	if (!bClearShot)
	{
		if (FVector::Dist2D(CurrentLocation, CurrentPeekSpot) > 105.f)
		{
			BrainState = EOutpostEnemyBrainState::Chasing;
			FollowNavPathTo(CurrentPeekSpot, Now);
			return;
		}
		// Target moved behind cover from our peek spot too: relocate to a fresh firing angle.
		LastCoverSpot = CurrentCoverSpot;
		bHasCoverSpot = false;
		SetShooterPhase(EShooterPhase::Repositioning, Now);
		return;
	}

	if (bClearShot && bHasAttackSlot && Now >= NextAttack)
	{
		if (const FOutpostAttackDef* AttackDef = SelectReadyDataAttack(Distance, true))
		{
			if (TriggerDataAttack(*AttackDef, Target, Now) != 0)
			{
				BrainState = EOutpostEnemyBrainState::Attacking;
				ResetProgressTracker();
				ConsecutiveStuckResets = 0;
				ShotsFromCurrentCover++;
				if (OutpostEnemyRules::ShouldShooterReposition(ShotsFromCurrentCover, D.ShotsBeforeReposition))
				{
					LastCoverSpot = CurrentCoverSpot;
					ShotsFromCurrentCover = 0;
					bHasCoverSpot = false;
					RepositionCount++;
					SetShooterPhase(EShooterPhase::Repositioning, Now);
				}
				else
				{
					SetShooterPhase(EShooterPhase::InCoverWait, Now);
					CoverWaitUntil = Now + 0.70;
				}
				return;
			}
		}
	}

	// Waiting for attack slot or cooldown while holding peek/cover.
	BrainState = EOutpostEnemyBrainState::Chasing;
	ResetProgressTracker();
}

const FOutpostAttackDef* AOutpostEnemy::SelectReadyDataAttack(float TargetDistance, bool bHasLos) const
{
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data)
	{
		return nullptr;
	}
	for (const FString& AttackId : Def().Attacks)
	{
		const FOutpostAttackDef* AttackDef = Data->FindAttack(AttackId);
		if (!AttackDef)
		{
			continue;
		}
		if (OutpostEnemyRules::CanUseDataAttack(TargetDistance, AttackDef->MinRange, AttackDef->MaxRange, AttackDef->RequireLineOfSight, bHasLos))
		{
			return AttackDef;
		}
	}
	return nullptr;
}

uint32 AOutpostEnemy::TriggerDataAttack(const FOutpostAttackDef& AttackDef, AOutpostCharacter* Target, double Now)
{
	if (!Target)
	{
		return 0;
	}
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(this);
	if (!AttackSys)
	{
		return 0;
	}
	const FVector Origin = AttackDef.TargetAtPlayer ? Target->GetActorLocation() : GetActorLocation();
	const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const uint32 AttackId = AttackSys->StartAttackFromDef(this, AttackDef, Origin, Dir.IsNearlyZero() ? GetActorForwardVector() : Dir);
	if (AttackId != 0)
	{
		if (HasHighPitchAttackTelegraph())
		{
			MulticastPlayTelegraphCue(FName(TEXT("enemy_choirboy_telegraph")), GetActorLocation());
		}
		LastTriggeredAttackId = AttackId;
		if (AOutpostPlayerState* TargetPS = AOutpostPlayerState::FromPawn(Target))
		{
			TargetPS->NotifyCombatActivity();
		}
		const float EffectiveWarning = OutpostAttackRules::ComputeEffectiveWarningSeconds(AttackDef);
		WindupLength = Windup = EffectiveWarning;
		const float MinCycleWithReload = EffectiveWarning + (Def().Model.ReloadSeconds > 0.f ? (0.4f + Def().Model.ReloadSeconds) : 0.f);
		NextAttack = Now + static_cast<double>(FMath::Max(AttackDef.CooldownSeconds, MinCycleWithReload));
		// C9: Client & ListenServer spit/attack animations are triggered in UOutpostAttackSubsystem::ReceiveAttackAnnouncement
		// when the batched attack announcement arrives (works across dedicated server + clients with zero extra RPCs).
	}
	return AttackId;
}

void AOutpostEnemy::ThinkDataDrivenRanged(
	AOutpostCharacter* Target,
	float Distance,
	const FVector& Forward,
	bool bHasLos,
	bool bHasAttackSlot,
	double Now,
	float DeltaSeconds)
{
	const FVector CurrentLocation = GetActorLocation();
	const FOutpostEnemyDef& D = Def();
	SetAwakeReplicated(true);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Forward.Rotation(), DeltaSeconds, 9.f));

	if (bHasAttackSlot && Now >= NextAttack)
	{
		if (const FOutpostAttackDef* AttackDef = SelectReadyDataAttack(Distance, bHasLos))
		{
			if (TriggerDataAttack(*AttackDef, Target, Now) != 0)
			{
				BrainState = EOutpostEnemyBrainState::Attacking;
				ResetProgressTracker();
				ConsecutiveStuckResets = 0;
				return;
			}
		}
	}

	const OutpostEnemyRules::EStandoffMove MoveDirective =
		OutpostEnemyRules::EvaluateStandoffMove(Distance, D.PreferredMinRange, D.PreferredMaxRange, bHasLos);
	if (MoveDirective == OutpostEnemyRules::EStandoffMove::Retreat)
	{
		BrainState = EOutpostEnemyBrainState::Chasing;
		ResetProgressTracker();
		const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Forward) * (GetUniqueID() % 2 ? 1.f : -1.f);
		const FVector RetreatDir = (-Forward + Tangent * 0.35f).GetSafeNormal2D();
		AddMovementInput(RetreatDir);
		return;
	}
	if (MoveDirective == OutpostEnemyRules::EStandoffMove::HoldAndStrafe)
	{
		BrainState = EOutpostEnemyBrainState::Chasing;
		ResetProgressTracker();
		const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Forward) * (GetUniqueID() % 2 ? 1.f : -1.f);
		AddMovementInput(Tangent * 0.5f);
		return;
	}

	BrainState = EOutpostEnemyBrainState::Chasing;
	FollowNavPathTo(Target->GetActorLocation(), Now);
	const float RemainingDist = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, Target->GetActorLocation());
	if (OutpostEnemyRules::UpdateProgressTracker(Target->GetActorLocation(), RemainingDist, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
	{
		RecoverFromStuck(Target->GetActorLocation(), Now);
	}
}

void AOutpostEnemy::ConfigureEggLifecycleOnServer(double InHatchServerTime)
{
	if (!HasAuthority() || !IsBroodEgg())
	{
		return;
	}
	const FOutpostEnemyState Old = State;
	State.EggState = EOutpostEggState::Whole;
	State.EggHatchServerTime = InHatchServerTime;
	State.EggTerminalServerTime = -1.0;
	State.bDead = false;
	State.bDismembered = false;
	State.bInvulnerable = false;
	bEggVisualInitialized = false;
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::SetEggPulsingOnServer()
{
	if (!HasAuthority() || !IsBroodEgg() || State.bDead || State.EggState != EOutpostEggState::Whole)
	{
		return;
	}
	const FOutpostEnemyState Old = State;
	State.EggState = EOutpostEggState::Pulsing;
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::TransitionEggToOpenOnServer(double ServerNow)
{
	if (!HasAuthority() || !IsBroodEgg())
	{
		return;
	}
	const FOutpostEnemyState Old = State;
	State.EggState = EOutpostEggState::Open;
	State.EggTerminalServerTime = ServerNow >= 0.0 ? ServerNow : GetSharedEnemyServerTime(GetWorld());
	State.Health = 0.f;
	State.bDead = true;
	State.bDismembered = true;
	State.bInvulnerable = false;
	DeadSince = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetClaimedTarget(nullptr);
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::ApplyReplicatedEggStateForLateJoinerForTest(const FOutpostEnemyState& ServerSnapshot, double SimulatedServerNow)
{
	State = ServerSnapshot;
	bEggVisualInitialized = false;
	UpdateEggVisuals(SimulatedServerNow);
}

void AOutpostEnemy::UpdateEggVisuals(double ServerNowOverride)
{
	if (!IsBroodEgg())
	{
		return;
	}
	const FOutpostEnemyModelDef& Model = Def().Model;
	const float Scale = GetEffectiveScale();
	const float CapsuleHalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 60.f;
	const float FloorOffsetZ = -CapsuleHalfH;
	const double ServerNow = ServerNowOverride >= 0.0 ? ServerNowOverride : GetSharedEnemyServerTime(GetWorld());
	const bool bTerminal = (State.EggState == EOutpostEggState::Open || State.EggState == EOutpostEggState::Broken || State.bDead);

	// 1. Load static state mesh (SM_BroodEgg_Whole / Open / Broken) if imported; otherwise keep placeholder fallback.
	if (!bEggVisualInitialized || LastAppliedEggVisualState != State.EggState)
	{
		bEggVisualInitialized = true;
		LastAppliedEggVisualState = State.EggState;
		const FString& MeshPath = (State.EggState == EOutpostEggState::Open)
			? Model.EggMeshOpenPath
			: ((State.EggState == EOutpostEggState::Broken) ? Model.EggMeshBrokenPath : Model.EggMeshWholePath);
		UStaticMesh* LoadedEgg = !MeshPath.IsEmpty()
			? OutpostEnemyAnimRules::TryLoadOptionalAsset<UStaticMesh>(MeshPath)
			: nullptr;
		bEggUsingRealStaticMesh = (LoadedEgg != nullptr && EggStaticMesh != nullptr);
		if (bEggUsingRealStaticMesh)
		{
			EggStaticMesh->SetStaticMesh(LoadedEgg);
			EggStaticMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, FloorOffsetZ), FRotator::ZeroRotator);
			EggStaticMesh->SetVisibility(GetNetMode() != NM_DedicatedServer);
			SetPlaceholderVisualVisible(false);
		}
		else if (EggStaticMesh)
		{
			EggStaticMesh->SetVisibility(false);
			EggStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SetPlaceholderVisualVisible(GetNetMode() != NM_DedicatedServer);
		}
	}

	// 2. Terminal states (Open / Broken): strictly NoCollision on EVERY component + smooth fade-out over a few seconds!
	if (bTerminal)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		if (EggStaticMesh)
		{
			EggStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (EggWeakspotZone)
		{
			EggWeakspotZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		for (FPart& P : Parts)
		{
			if (P.Mesh)
			{
				P.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		const float Age = State.EggTerminalServerTime >= 0.0
			? static_cast<float>(FMath::Max(0.0, ServerNow - State.EggTerminalServerTime))
			: 0.f;
		const float Fade = OutpostEnemyAnimRules::ComputeEggRemainsFadeScale(
			Age, Model.EggRemainsLifetimeSeconds, Model.EggRemainsFadeSeconds);
		LastEggFadeScale = Fade;
		LastEggEmission = 0.f;
		const bool bVisibleNow = GetNetMode() != NM_DedicatedServer && Age < Model.EggRemainsLifetimeSeconds;
		if (bEggUsingRealStaticMesh && EggStaticMesh)
		{
			EggStaticMesh->SetRelativeLocation(FVector(0.f, 0.f, FloorOffsetZ));
			EggStaticMesh->SetRelativeScale3D(FVector(Scale * Fade));
			EggStaticMesh->SetVisibility(bVisibleNow);
		}
		else if (Visual)
		{
			// Recognizable placeholder fallback for Open (wide low empty rim) vs Broken (collapsed flat rubble).
			const float ZSquash = (State.EggState == EOutpostEggState::Broken) ? 0.25f : 0.48f;
			const float XYSpread = (State.EggState == EOutpostEggState::Open) ? 1.18f : 0.92f;
			Visual->SetRelativeLocation(FVector(0.f, 0.f, FloorOffsetZ * (1.f - ZSquash * Fade)));
			Visual->SetRelativeScale3D(FVector(Scale * XYSpread * Fade, Scale * XYSpread * Fade, Scale * ZSquash * Fade));
			for (FPart& P : Parts)
			{
				if (P.Mesh)
				{
					P.Mesh->SetVisibility(bVisibleNow && (State.EggState == EOutpostEggState::Open || P.Mesh == Parts[BodyPart].Mesh));
					OutpostShapes::SetColor(P.Mesh, State.EggState == EOutpostEggState::Open
						? FLinearColor(0.32f, 0.28f, 0.20f)
						: FLinearColor(0.18f, 0.16f, 0.14f));
				}
			}
		}
		return;
	}

	// 3. Whole / Pulsing: evaluate BroodEgg02's 24-frame (0.8 s) JSON pulse curve, accelerating right before hatch!
	float ScaleXY = 1.f;
	float ScaleZ = 1.f;
	float Emission = Model.EggPulseKeys.Num() > 0 ? Model.EggPulseKeys[0].Emission : 1.6f;
	float SpeedMult = 1.f;
	if (State.EggState == EOutpostEggState::Pulsing && State.EggHatchServerTime >= 0.0)
	{
		const float TimeRem = static_cast<float>(FMath::Max(0.0, State.EggHatchServerTime - ServerNow));
		OutpostEnemyAnimRules::EvaluateEggPulse(
			Model.EggPulseKeys, Model.EggPulseFps, TimeRem, Model.EggPulseWindowSeconds,
			ScaleXY, ScaleZ, Emission, SpeedMult);
	}
	LastEggFadeScale = 1.f;
	LastEggEmission = Emission;

	// Scale body & update M_Brood_Germ emission on static mesh (or placeholder glow).
	if (bEggUsingRealStaticMesh && EggStaticMesh)
	{
		EggStaticMesh->SetRelativeLocation(FVector(0.f, 0.f, FloorOffsetZ));
		EggStaticMesh->SetRelativeScale3D(FVector(Scale * ScaleXY, Scale * ScaleXY, Scale * ScaleZ));
		EggStaticMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		EggStaticMesh->SetVisibility(GetNetMode() != NM_DedicatedServer);
		if (GetNetMode() != NM_DedicatedServer)
		{
			const FName EmissiveParam = Model.EggEmissionParamName.IsEmpty() ? FName(TEXT("Emission")) : FName(*Model.EggEmissionParamName);
			for (int32 Slot = 0; Slot < EggStaticMesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Mat = EggStaticMesh->GetMaterial(Slot);
				if (Mat && (Model.EggGermMaterialSlot.IsEmpty() || Mat->GetName().Contains(Model.EggGermMaterialSlot, ESearchCase::IgnoreCase)))
				{
					UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Mat);
					if (!Mid)
					{
						Mid = EggStaticMesh->CreateDynamicMaterialInstance(Slot, Mat);
					}
					if (Mid)
					{
						Mid->SetScalarParameterValue(EmissiveParam, Emission);
					}
				}
			}
		}
	}
	else if (Visual)
	{
		Visual->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
		Visual->SetRelativeScale3D(FVector(Scale * ScaleXY, Scale * ScaleXY, Scale * ScaleZ));
		if (GetNetMode() != NM_DedicatedServer && Parts.IsValidIndex(HeadPart) && Parts[HeadPart].Mesh)
		{
			const float GlowAlpha = FMath::Clamp((Emission - 1.6f) / 5.4f, 0.f, 1.f);
			const FLinearColor CapColor = FMath::Lerp(FLinearColor(0.75f, 0.92f, 0.22f), FLinearColor(1.0f, 1.0f, 0.65f), GlowAlpha);
			OutpostShapes::SetColor(Parts[HeadPart].Mesh, CapColor);
		}
	}

	// 4. Weakspot hit zone at authored (0, 0, 73) cm, radius 13 cm BEFORE 1.5x scale — scales WITH the pulse (brut.md)!
	if (EggWeakspotZone && Model.EggWeakspotLocalPos.Num() == 3 && Model.EggWeakspotRadiusCm > 0.f)
	{
		const FVector WeakLocal(
			Model.EggWeakspotLocalPos[0] * Scale * ScaleXY,
			Model.EggWeakspotLocalPos[1] * Scale * ScaleXY,
			FloorOffsetZ + Model.EggWeakspotLocalPos[2] * Scale * ScaleZ);
		const float ScaledR = Model.EggWeakspotRadiusCm * Scale * ScaleXY;
		EggWeakspotZone->SetRelativeLocation(WeakLocal);
		EggWeakspotZone->SetCapsuleSize(ScaledR, ScaledR);
		EggWeakspotZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
}

void AOutpostEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State.bDead)
	{
		if (ReviveBeamMesh)
		{
			ReviveBeamMesh->SetVisibility(false);
		}
		if (IsBroodEgg())
		{
			UpdateEggVisuals();
			return;
		}
		if (GetNetMode() != NM_DedicatedServer && Boss && Boss->IsActiveBoss() && Boss->GetBossAction() == EOutpostBossAction::CeilingFall)
		{
			Boss->UpdateBossVisuals(DeltaSeconds);
		}
		return;
	}
	if (IsBroodEgg())
	{
		UpdateEggVisuals();
		return;
	}
	if (IsRangeTarget())
	{
		return;
	}
	if (HasAuthority())
	{
		Think(DeltaSeconds);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Boss && Boss->IsActiveBoss())
	{
		Boss->UpdateBossVisuals(DeltaSeconds);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	UpdateShepherdBeamVisual(Now);
	UpdateDistanceBasedSkeletalLod(Now);
	if (PendingMuzzleShotTime > 0.0 && Now >= PendingMuzzleShotTime)
	{
		PendingMuzzleShotTime = -1.0;
		if (!Def().Model.AnimSpit.IsEmpty())
		{
			PlaySpitterMuzzleEffects();
		}
		else
		{
			PlayShooterMuzzleEffects();
		}
	}
	if (bUsingRealModel || Parts.Num() < AccessoryPart)
	{
		return;
	}

	Flinch = FMath::VInterpTo(Flinch, FVector::ZeroVector, DeltaSeconds, 14.f);
	Windup = FMath::Max(0.f, Windup - DeltaSeconds);
	// Pulls back while winding up, then lunges, so the bite can be read and dodged.
	const float Pull = WindupLength > 0.f && Windup > 0.f ? (Windup / WindupLength > 0.25f ? -22.f : 46.f) : 0.f;
	const float Speed = GetVelocity().Size2D();
	RunPhase += DeltaSeconds * Speed * 0.035f;
	const float Bob = FMath::Abs(FMath::Sin(RunPhase)) * FMath::Min(Speed / 100.f, 5.f);
	Visual->SetRelativeLocation(FMath::VInterpTo(Visual->GetRelativeLocation(), Flinch + FVector(Pull, 0, Bob), DeltaSeconds, 30.f));
	Visual->SetRelativeRotation(FRotator(Flinch.X * 0.9f, 0, Flinch.Y * 1.2f));
	for (int32 i = FirstLeg; i < AccessoryPart; ++i)
	{
		if (Parts[i].Mesh->IsVisible() && !Parts[i].Mesh->IsSimulatingPhysics())
		{
			const float Swing = FMath::Sin(RunPhase * 2.f + (i % 2 ? 0.f : PI) + (i > FirstLeg + 1 ? HALF_PI : 0.f)) * FMath::Min(Speed / 14.f, 34.f);
			Parts[i].Mesh->SetRelativeRotation(FQuat(FRotator(Swing, 0, 0)) * Parts[i].CurrentHome.GetRotation());
		}
	}
}
