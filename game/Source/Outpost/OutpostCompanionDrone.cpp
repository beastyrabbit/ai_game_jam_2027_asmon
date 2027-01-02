#include "OutpostCompanionDrone.h"

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostInventory.h"
#include "OutpostShapes.h"

namespace
{
	USkeletalMesh* TryLoadDroneSkeletalMesh(const FString& AssetPath)
	{
		if (AssetPath.IsEmpty())
		{
			return nullptr;
		}
		const FString Pkg = FPackageName::ObjectPathToPackageName(AssetPath);
		if (Pkg.IsEmpty() || !FPackageName::IsValidLongPackageName(Pkg) || !FPackageName::DoesPackageExist(Pkg))
		{
			return nullptr;
		}
		return LoadObject<USkeletalMesh>(nullptr, *AssetPath);
	}

	UAnimSequence* TryLoadDroneAnim(const FString& AssetPath)
	{
		if (AssetPath.IsEmpty())
		{
			return nullptr;
		}
		const FString Pkg = FPackageName::ObjectPathToPackageName(AssetPath);
		if (Pkg.IsEmpty() || !FPackageName::IsValidLongPackageName(Pkg) || !FPackageName::DoesPackageExist(Pkg))
		{
			return nullptr;
		}
		return LoadObject<UAnimSequence>(nullptr, *AssetPath);
	}

	void ConfigureZeroCollisionMesh(USkeletalMeshComponent* MeshComp)
	{
		if (!MeshComp)
		{
			return;
		}
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCollisionResponseToAllChannels(ECR_Ignore);
		MeshComp->SetGenerateOverlapEvents(false);
		MeshComp->CanCharacterStepUpOn = ECB_No;
		MeshComp->bReceivesDecals = false;
	}
}

namespace OutpostCompanionDroneRules
{
	FVector ComputeShoulderHoverLocation(
		const FVector& OwnerLocation,
		float ViewYawDegrees,
		float ViewPitchDegrees,
		bool bAiming,
		bool bLookingThroughSight,
		float DroneSizeCm)
	{
		(void)ViewPitchDegrees;
		const FRotator YawRot(0.f, ViewYawDegrees, 0.f);
		const FVector Forward = YawRot.Vector();
		const FVector Right = FRotationMatrix(YawRot).GetScaledAxis(EAxis::Y);

		const float SizeFactor = FMath::Clamp((DroneSizeCm - 24.f) / 160.f, 0.f, 1.f);
		// Strictly behind the player's shoulder and out to the right so it never enters aim/camera view.
		float BackOffsetCm = FMath::Lerp(78.f, 118.f, SizeFactor);
		float RightOffsetCm = FMath::Lerp(68.f, 98.f, SizeFactor);
		float UpOffsetCm = FMath::Lerp(142.f, 174.f, SizeFactor);

		if (bAiming || bLookingThroughSight)
		{
			BackOffsetCm += 36.f;
			RightOffsetCm += 34.f;
			UpOffsetCm += 14.f;
		}

		return OwnerLocation - Forward * BackOffsetCm + Right * RightOffsetCm + FVector(0.f, 0.f, UpOffsetCm);
	}

	bool IsOutsideAimSightline(
		const FVector& CameraLocation,
		const FVector& CameraForward,
		const FVector& DroneLocation,
		float DroneRadiusCm,
		float MinSightConeDegrees)
	{
		const FVector Fwd = CameraForward.GetSafeNormal();
		if (Fwd.IsNearlyZero())
		{
			return true;
		}
		const FVector ToDrone = DroneLocation - CameraLocation;
		const float Dist = ToDrone.Size();
		if (Dist <= KINDA_SMALL_NUMBER)
		{
			return false;
		}
		const float AlongRay = FVector::DotProduct(ToDrone, Fwd);
		if (AlongRay <= 0.f)
		{
			// Behind the camera plane -> never in sightline.
			return true;
		}
		const FVector ClosestOnRay = CameraLocation + Fwd * AlongRay;
		const float PerpDist = FVector::Dist(DroneLocation, ClosestOnRay);
		if (PerpDist <= FMath::Max(12.f, DroneRadiusCm))
		{
			return false;
		}
		const float CosAngle = FMath::Clamp(AlongRay / Dist, -1.f, 1.f);
		const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(CosAngle));
		return AngleDeg >= MinSightConeDegrees;
	}

	FVector ComputeParkedLocation(const FVector& OwnerLocation, float OwnerYawDegrees, float DroneSizeCm)
	{
		const FRotator YawRot(0.f, OwnerYawDegrees, 0.f);
		const FVector Forward = YawRot.Vector();
		const FVector Right = FRotationMatrix(YawRot).GetScaledAxis(EAxis::Y);
		const float ClearOffset = FMath::Clamp(DroneSizeCm * 0.45f, 36.f, 110.f);
		return OwnerLocation - Forward * 35.f + Right * (55.f + ClearOffset) + FVector(0.f, 0.f, 24.f);
	}

	bool CanGleanerClaimDrop(
		const FOutpostPersonalLootDrop& Drop,
		const FString& OwnerPlayerId,
		const FVector& OwnerLocation,
		float MaxPickupRadiusCm)
	{
		if (Drop.bClaimed || OwnerPlayerId.IsEmpty() || Drop.OwnerPlayerId != OwnerPlayerId)
		{
			return false;
		}
		return FVector::Dist(OwnerLocation, Drop.WorldPosCm) <= FMath::Max(100.f, MaxPickupRadiusCm);
	}

	bool CanWatchbillEngageEnemy(
		const AOutpostEnemy* Enemy,
		const AOutpostCharacter* OwnerChar,
		const FVector& DroneLocation,
		float MaxRangeCm,
		bool bHasLineOfSight)
	{
		if (!Enemy || !OwnerChar || !OwnerChar->IsAlive() || OwnerChar->IsDowned())
		{
			return false;
		}
		if (!Enemy->IsAlive() || Enemy->IsInvulnerable() || !Enemy->IsAwake())
		{
			return false;
		}
		// Crucial rule from Auftrag D1: Watchbill NEVER attacks an enemy the owner is not already fighting.
		if (!Enemy->HasDamageContributionFrom(OwnerChar))
		{
			return false;
		}
		if (!bHasLineOfSight)
		{
			return false;
		}
		return FVector::Dist(DroneLocation, Enemy->GetActorLocation()) <= FMath::Max(100.f, MaxRangeCm);
	}

	void ResolveMoteLightParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutIntensity,
		float& OutAttenuationRadiusCm)
	{
		const float RangePct = Validation.GetModifier(FName(TEXT("lightRangePct")), 0.f);
		const float ConePct = Validation.GetModifier(FName(TEXT("lightConePct")), 0.f);
		OutAttenuationRadiusCm = FMath::Clamp(750.f * (1.f + RangePct * 0.01f), 450.f, 1200.f);
		OutIntensity = FMath::Clamp(3600.f * (1.f + ConePct * 0.005f), 2200.f, 5200.f);
	}

	void ResolveGleanerParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutPickupRangeCm,
		float& OutScanIntervalSeconds)
	{
		const float RangePct = Validation.GetModifier(FName(TEXT("pickupRangePct")), 0.f);
		const float SpeedPct = Validation.GetModifier(FName(TEXT("pickupSpeedPct")), 0.f);
		OutPickupRangeCm = FMath::Clamp(1100.f * (1.f + RangePct * 0.01f), 700.f, 1800.f);
		OutScanIntervalSeconds = FMath::Clamp(0.85f / FMath::Max(0.5f, 1.f + SpeedPct * 0.01f), 0.45f, 1.5f);
	}

	void ResolveWatchbillParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutDamagePerShot,
		float& OutFireIntervalSeconds,
		float& OutRangeCm)
	{
		const float DmgPct = Validation.GetModifier(FName(TEXT("damagePct")), 0.f);
		const float RatePct = Validation.GetModifier(FName(TEXT("fireRatePct")), 0.f);
		const float RangePct = Validation.GetModifier(FName(TEXT("weaponRangePct")), 0.f);
		OutDamagePerShot = FMath::Clamp(12.f * (1.f + DmgPct * 0.01f), 6.f, 24.f);
		OutFireIntervalSeconds = FMath::Clamp(0.38f / FMath::Max(0.5f, 1.f + RatePct * 0.01f), 0.22f, 0.75f);
		OutRangeCm = FMath::Clamp(2200.f * (1.f + RangePct * 0.01f), 1400.f, 3200.f);
	}
}

// ============================================================================
// AOutpostCompanionDrone
// ============================================================================

AOutpostCompanionDrone::AOutpostCompanionDrone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(20.f);
	SetMinNetUpdateFrequency(4.f);
	NetCullDistanceSquared = FMath::Square(15000.f);
	SetActorEnableCollision(false);

	// Always ignored by enemies/bosses and never blocks shots.
	Tags.AddUnique(OutpostEnemyRules::RescueDroneTag);
	Tags.AddUnique(OutpostCompanionDroneRules::CompanionDroneTag);

	DroneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneRoot"));
	SetRootComponent(DroneRoot);
}

void AOutpostCompanionDrone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostCompanionDrone, RepState);
}

void AOutpostCompanionDrone::BeginPlay()
{
	Super::BeginPlay();
	SetActorEnableCollision(false);
	RebuildVisualsFromData();
	UpdateVisualLightAndAnimation();
}

void AOutpostCompanionDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		const UWorld* World = GetWorld();
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
		StepCompanionOnServer(DeltaSeconds, ServerNow);
	}
	else
	{
		UpdateVisualLightAndAnimation();
	}
}

bool AOutpostCompanionDrone::ConfigureOnServer(
	AOutpostCharacter* InOwnerCharacter,
	FName InPlanId,
	const FString& InBuildCode,
	double InCooldownEndServerTime)
{
	if (!HasAuthority() || !InOwnerCharacter || InPlanId.IsNone())
	{
		return false;
	}
	const UOutpostDroneDatabase* Db = UOutpostDroneDatabase::Find(this);
	if (!Db || !Db->IsLoaded())
	{
		return false;
	}
	const FOutpostDroneBlueprintDef* Bp = Db->FindBlueprint(InPlanId);
	if (!Bp)
	{
		return false;
	}

	TArray<FOutpostDroneSlotSelection> Selections;
	FName DecodedPlan = NAME_None;
	if (!InBuildCode.IsEmpty() && OutpostDroneRules::DecodeBuildCode(InBuildCode, DecodedPlan, Selections) && DecodedPlan == InPlanId)
	{
		// Use decoded custom parts
	}
	else
	{
		Selections = OutpostDroneRules::BuildDefaultSelections(*Bp);
	}

	CachedValidation = OutpostDroneRules::ValidateConfiguration(
		*Db, InPlanId, Selections, false, Db->AllowUnimportedModelsForTests());
	if (!CachedValidation.bValid)
	{
		Selections = OutpostDroneRules::BuildDefaultSelections(*Bp);
		CachedValidation = OutpostDroneRules::ValidateConfiguration(*Db, InPlanId, Selections, false, true);
	}

	CachedDroneSizeCm = static_cast<float>(FMath::Max(20, Bp->SizeCm));
	OutpostCompanionDroneRules::ResolveMoteLightParams(CachedValidation, CachedMoteIntensity, CachedMoteRadiusCm);
	OutpostCompanionDroneRules::ResolveGleanerParams(CachedValidation, CachedGleanerRangeCm, CachedGleanerIntervalSeconds);
	OutpostCompanionDroneRules::ResolveWatchbillParams(CachedValidation, CachedWatchbillDamage, CachedWatchbillIntervalSeconds, CachedWatchbillRangeCm);

	SetOwner(InOwnerCharacter);

	RepState.OwnerCharacter = InOwnerCharacter;
	RepState.PlanId = InPlanId;
	RepState.BuildCode = OutpostDroneRules::EncodeBuildCode(InPlanId, Selections);
	RepState.Behavior = Bp->Behavior;
	RepState.State = (InOwnerCharacter->IsDowned() || !InOwnerCharacter->IsAlive())
		? EOutpostCompanionDroneState::Parked
		: EOutpostCompanionDroneState::Hovering;
	RepState.bFeatureActive = true;
	RepState.CooldownEndServerTime = InCooldownEndServerTime;

	// Position immediately at safe shoulder hover or parked location.
	const float OwnerYaw = InOwnerCharacter->GetControlRotation().Yaw;
	const FVector InitialPos = (RepState.State == EOutpostCompanionDroneState::Parked)
		? OutpostCompanionDroneRules::ComputeParkedLocation(InOwnerCharacter->GetActorLocation(), OwnerYaw, CachedDroneSizeCm)
		: OutpostCompanionDroneRules::ComputeShoulderHoverLocation(
			InOwnerCharacter->GetActorLocation(), OwnerYaw, 0.f,
			InOwnerCharacter->IsAiming(), InOwnerCharacter->IsLookingThroughSight(), CachedDroneSizeCm);
	SetActorLocationAndRotation(InitialPos, FRotator(0.f, OwnerYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);

	RebuildVisualsFromData();
	UpdateVisualLightAndAnimation();
	ForceNetUpdate();
	return true;
}

void AOutpostCompanionDrone::SetCooldownEndServerTimeOnServer(double InEndTime)
{
	if (!HasAuthority())
	{
		return;
	}
	RepState.CooldownEndServerTime = InEndTime;
	ForceNetUpdate();
}

void AOutpostCompanionDrone::RequestToggleFeatureActive()
{
	if (HasAuthority())
	{
		ServerToggleFeatureActive_Implementation();
	}
	else
	{
		ServerToggleFeatureActive();
	}
}

void AOutpostCompanionDrone::ServerToggleFeatureActive_Implementation()
{
	AOutpostCharacter* OwnerChar = RepState.OwnerCharacter.Get();
	if (!OwnerChar || OwnerChar->IsDowned() || !OwnerChar->IsAlive())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);

	if (RepState.Behavior == EOutpostDroneBehavior::Mote)
	{
		// Mote toggles its single searchlight cleanly on G (no heavy lockout).
		RepState.bFeatureActive = !RepState.bFeatureActive;
	}
	else
	{
		if (ServerNow < RepState.CooldownEndServerTime)
		{
			return;
		}
		RepState.bFeatureActive = !RepState.bFeatureActive;
		const UOutpostDroneDatabase* Db = UOutpostDroneDatabase::Find(this);
		const FOutpostDroneBlueprintDef* Bp = Db ? Db->FindBlueprint(RepState.PlanId) : nullptr;
		const float Cooldown = Bp ? Bp->CooldownSeconds : 20.f;
		// Short activation pulse cooldown persisted across swaps on the subsystem.
		RepState.CooldownEndServerTime = ServerNow + static_cast<double>(FMath::Max(1.f, Cooldown * 0.15f));
		if (UOutpostCompanionDroneSubsystem* Sub = UOutpostCompanionDroneSubsystem::Find(this))
		{
			if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(OwnerChar))
			{
				const FString Key = !Inv->GetOwnerPlayerId().IsEmpty() ? Inv->GetOwnerPlayerId() : OwnerChar->GetName();
				Sub->SetCooldownEndForPlayer(Key, RepState.CooldownEndServerTime);
			}
		}
	}
	UpdateVisualLightAndAnimation();
	ForceNetUpdate();
}

void AOutpostCompanionDrone::MulticastWatchbillShot_Implementation(FVector_NetQuantize MuzzleLocation, FVector_NetQuantize ImpactLocation)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FVector From(MuzzleLocation);
	const FVector To(ImpactLocation);
	OutpostShapes::Tracer(GetWorld(), From, To);
	UOutpostAudio::PlayWeaponShot(
		this,
		TEXT("rifle"),
		FName(TEXT("drone_d12_watchbill")),
		EOutpostShotSourceKind::Companion,
		&From,
		0.72f);
}

void AOutpostCompanionDrone::OnRep_DroneState()
{
	RebuildVisualsFromData();
	UpdateVisualLightAndAnimation();
}

void AOutpostCompanionDrone::ApplyReplicatedStateForPeerTest(const FOutpostCompanionDroneRepState& ServerSnapshot)
{
	RepState = ServerSnapshot;
	OnRep_DroneState();
}

int32 AOutpostCompanionDrone::GetRealLightCount() const
{
	return (SingleRealLight != nullptr) ? 1 : 0;
}

bool AOutpostCompanionDrone::IsRealLightCurrentlyLit() const
{
	return SingleRealLight != nullptr && SingleRealLight->IsVisible() && SingleRealLight->Intensity > 1.f;
}

float AOutpostCompanionDrone::GetRealLightAttenuationRadiusCm() const
{
	return SingleRealLight ? SingleRealLight->AttenuationRadius : 0.f;
}

void AOutpostCompanionDrone::ClearVisuals()
{
	if (SingleRealLight)
	{
		SingleRealLight->DestroyComponent();
		SingleRealLight = nullptr;
	}
	if (MountedWeaponMesh)
	{
		MountedWeaponMesh->DestroyComponent();
		MountedWeaponMesh = nullptr;
	}
	for (USkeletalMeshComponent* PartComp : FollowerPartMeshes)
	{
		if (PartComp)
		{
			PartComp->DestroyComponent();
		}
	}
	FollowerPartMeshes.Reset();
	if (LeaderFrameMesh)
	{
		LeaderFrameMesh->DestroyComponent();
		LeaderFrameMesh = nullptr;
	}
	AnimHover = nullptr;
	AnimLand = nullptr;
	CurrentClip = nullptr;
	BuiltVisualPlanId = NAME_None;
	BuiltVisualBuildCode.Reset();
}

void AOutpostCompanionDrone::RebuildVisualsFromData()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (BuiltVisualPlanId == RepState.PlanId && BuiltVisualBuildCode == RepState.BuildCode && !RepState.PlanId.IsNone())
	{
		return;
	}

	ClearVisuals();
	if (RepState.PlanId.IsNone())
	{
		return;
	}
	const UOutpostDroneDatabase* Db = UOutpostDroneDatabase::Find(this);
	const FOutpostDroneBlueprintDef* Bp = Db ? Db->FindBlueprint(RepState.PlanId) : nullptr;
	if (!Bp)
	{
		return;
	}

	// Recompute client-side light tuning from BuildCode so peers see exact swap-part beam differences.
	TArray<FOutpostDroneSlotSelection> Selections;
	FName DecodedPlan = NAME_None;
	if (!RepState.BuildCode.IsEmpty() && OutpostDroneRules::DecodeBuildCode(RepState.BuildCode, DecodedPlan, Selections) && DecodedPlan == RepState.PlanId)
	{
		CachedValidation = OutpostDroneRules::ValidateConfiguration(*Db, RepState.PlanId, Selections, false, true);
	}
	else
	{
		CachedValidation = OutpostDroneRules::ValidateConfiguration(*Db, RepState.PlanId, OutpostDroneRules::BuildDefaultSelections(*Bp), false, true);
	}
	OutpostCompanionDroneRules::ResolveMoteLightParams(CachedValidation, CachedMoteIntensity, CachedMoteRadiusCm);

	// Data-driven leader/follower SkeletalMeshes — NEVER spawns primitive placeholder meshes!
	if (USkeletalMesh* FrameSkel = TryLoadDroneSkeletalMesh(Bp->Model.FrameMeshPath))
	{
		LeaderFrameMesh = NewObject<USkeletalMeshComponent>(this, TEXT("DroneFrameMesh"));
		LeaderFrameMesh->SetupAttachment(DroneRoot);
		LeaderFrameMesh->SetSkeletalMesh(FrameSkel);
		ConfigureZeroCollisionMesh(LeaderFrameMesh);
		LeaderFrameMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		LeaderFrameMesh->RegisterComponent();

		for (const TPair<FName, FString>& PartPair : Bp->Model.PartMeshPaths)
		{
			if (USkeletalMesh* PartSkel = TryLoadDroneSkeletalMesh(PartPair.Value))
			{
				USkeletalMeshComponent* Follower = NewObject<USkeletalMeshComponent>(this, *FString::Printf(TEXT("DronePart_%s"), *PartPair.Key.ToString()));
				Follower->SetupAttachment(LeaderFrameMesh);
				Follower->SetSkeletalMesh(PartSkel);
				ConfigureZeroCollisionMesh(Follower);
				Follower->SetLeaderPoseComponent(LeaderFrameMesh);
				Follower->RegisterComponent();
				FollowerPartMeshes.Add(Follower);
			}
		}

		// Watchbill carries real weapon mesh on payload shoe without duplicating weapon assets.
		if (!Bp->Model.WeaponMeshPath.IsEmpty())
		{
			if (USkeletalMesh* WepSkel = TryLoadDroneSkeletalMesh(Bp->Model.WeaponMeshPath))
			{
				MountedWeaponMesh = NewObject<USkeletalMeshComponent>(this, TEXT("DroneMountedWeapon"));
				const FName AttachSocket = !Bp->Model.MuzzleSocketBone.IsNone() ? Bp->Model.MuzzleSocketBone : NAME_None;
				MountedWeaponMesh->SetupAttachment(LeaderFrameMesh, AttachSocket);
				MountedWeaponMesh->SetSkeletalMesh(WepSkel);
				ConfigureZeroCollisionMesh(MountedWeaponMesh);
				MountedWeaponMesh->RegisterComponent();
			}
		}

		if (const FString* HoverPath = Bp->Model.ClipPaths.Find(FName(TEXT("Hover"))))
		{
			AnimHover = TryLoadDroneAnim(*HoverPath);
		}
		if (const FString* LandPath = Bp->Model.ClipPaths.Find(FName(TEXT("Land"))))
		{
			AnimLand = TryLoadDroneAnim(*LandPath);
		}
	}

	// Enforce hard limit: at most 1 real light per drone (only for blueprints with bHasRealLight, e.g. D01 Mote).
	if (Bp->bHasRealLight && Bp->MaxRealLights > 0 && Db->MaxRealLightsPerDrone() >= 1)
	{
		SingleRealLight = NewObject<UPointLightComponent>(this, TEXT("DroneSingleLight"));
		if (LeaderFrameMesh && !Bp->Model.LightSocketBone.IsNone() && LeaderFrameMesh->DoesSocketExist(Bp->Model.LightSocketBone))
		{
			SingleRealLight->SetupAttachment(LeaderFrameMesh, Bp->Model.LightSocketBone);
		}
		else
		{
			SingleRealLight->SetupAttachment(DroneRoot);
			SingleRealLight->SetRelativeLocation(FVector(14.f, 0.f, -4.f));
		}
		SingleRealLight->SetLightColor(OutpostCompanionDroneRules::MoteLightColor);
		SingleRealLight->SetIntensity(CachedMoteIntensity);
		SingleRealLight->SetAttenuationRadius(CachedMoteRadiusCm);
		SingleRealLight->SetCastShadows(false);
		SingleRealLight->RegisterComponent();
	}

	BuiltVisualPlanId = RepState.PlanId;
	BuiltVisualBuildCode = RepState.BuildCode;
}

void AOutpostCompanionDrone::UpdateVisualLightAndAnimation()
{
	if (SingleRealLight)
	{
		const bool bShouldLight = RepState.bFeatureActive
			&& RepState.State != EOutpostCompanionDroneState::Parked
			&& RepState.State != EOutpostCompanionDroneState::Stowed;
		SingleRealLight->SetVisibility(bShouldLight);
		SingleRealLight->SetIntensity(bShouldLight ? CachedMoteIntensity : 0.f);
		SingleRealLight->SetAttenuationRadius(CachedMoteRadiusCm);
	}

	if (LeaderFrameMesh)
	{
		UAnimSequence* Desired = (RepState.State == EOutpostCompanionDroneState::Parked && AnimLand)
			? AnimLand.Get()
			: AnimHover.Get();
		if (Desired && Desired != CurrentClip)
		{
			CurrentClip = Desired;
			const bool bLoop = (Desired == AnimHover);
			LeaderFrameMesh->PlayAnimation(Desired, bLoop);
		}
	}
}

void AOutpostCompanionDrone::StepCompanionOnServer(float DeltaSeconds, double ServerNow)
{
	if (!HasAuthority())
	{
		return;
	}
	AOutpostCharacter* OwnerChar = RepState.OwnerCharacter.Get();
	if (!OwnerChar || !IsValid(OwnerChar))
	{
		Destroy();
		return;
	}

	const float OwnerYaw = OwnerChar->GetControlRotation().Yaw;
	const float OwnerPitch = OwnerChar->GetControlRotation().Pitch;

	// Death & stand-up rule: park beside owner while downed/dead, resume hovering once standing.
	if (OwnerChar->IsDowned() || !OwnerChar->IsAlive())
	{
		RepState.State = EOutpostCompanionDroneState::Parked;
		const FVector ParkPos = OutpostCompanionDroneRules::ComputeParkedLocation(
			OwnerChar->GetActorLocation(), OwnerYaw, CachedDroneSizeCm);
		const FVector NewLoc = (DeltaSeconds > 0.f)
			? FMath::VInterpTo(GetActorLocation(), ParkPos, DeltaSeconds, 5.f)
			: ParkPos;
		SetActorLocationAndRotation(NewLoc, FRotator(0.f, OwnerYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		UpdateVisualLightAndAnimation();
		return;
	}

	if (RepState.State == EOutpostCompanionDroneState::Parked)
	{
		RepState.State = EOutpostCompanionDroneState::Hovering;
	}
	else if ((RepState.State == EOutpostCompanionDroneState::Working || RepState.State == EOutpostCompanionDroneState::Firing)
		&& ServerNow >= WorkStateClearTime)
	{
		RepState.State = EOutpostCompanionDroneState::Hovering;
	}

	FVector DesiredLoc = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(
		OwnerChar->GetActorLocation(),
		OwnerYaw,
		OwnerPitch,
		OwnerChar->IsAiming(),
		OwnerChar->IsLookingThroughSight(),
		CachedDroneSizeCm);

	// Gentle bobbing while hovering (never enters sightline).
	const float BobZ = FMath::Sin(static_cast<float>(ServerNow * 2.3)) * 3.5f;
	DesiredLoc.Z += BobZ;

	// Mote subtly leans outward into dark corners along view yaw while staying behind/outside aim cone.
	if (RepState.Behavior == EOutpostDroneBehavior::Mote && RepState.bFeatureActive && !OwnerChar->IsAiming() && !OwnerChar->IsLookingThroughSight())
	{
		const FVector RightDir = FRotationMatrix(FRotator(0.f, OwnerYaw, 0.f)).GetScaledAxis(EAxis::Y);
		DesiredLoc += RightDir * 14.f;
	}

	const FVector NewLoc = (DeltaSeconds > 0.f)
		? FMath::VInterpTo(GetActorLocation(), DesiredLoc, DeltaSeconds, 7.5f)
		: DesiredLoc;

	FRotator DesiredRot(0.f, OwnerYaw, 0.f);
	if (RepState.State == EOutpostCompanionDroneState::Firing && !RepState.WorkTargetLocation.IsZero())
	{
		const FVector AimDir = (FVector(RepState.WorkTargetLocation) - NewLoc).GetSafeNormal();
		if (!AimDir.IsNearlyZero())
		{
			DesiredRot = AimDir.Rotation();
		}
	}
	SetActorLocationAndRotation(NewLoc, DesiredRot, false, nullptr, ETeleportType::TeleportPhysics);

	if (RepState.bFeatureActive)
	{
		if (RepState.Behavior == EOutpostDroneBehavior::Gleaner)
		{
			TickGleanerOnServer(OwnerChar, ServerNow);
		}
		else if (RepState.Behavior == EOutpostDroneBehavior::Watchbill)
		{
			TickWatchbillOnServer(OwnerChar, ServerNow);
		}
	}

	UpdateVisualLightAndAnimation();
}

void AOutpostCompanionDrone::TickGleanerOnServer(AOutpostCharacter* OwnerChar, double ServerNow)
{
	if (!OwnerChar || ServerNow < NextGleanerScanTime)
	{
		return;
	}
	NextGleanerScanTime = ServerNow + static_cast<double>(CachedGleanerIntervalSeconds);

	UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(OwnerChar);
	if (!Inv)
	{
		return;
	}
	const FString& OwnerId = Inv->GetOwnerPlayerId();
	if (OwnerId.IsEmpty())
	{
		return;
	}

	const FVector OwnerLoc = OwnerChar->GetActorLocation();
	int64 BestLootId = 0;
	FVector BestLootPos = FVector::ZeroVector;
	float BestDistSq = TNumericLimits<float>::Max();

	for (const FOutpostPersonalLootDrop& Drop : Inv->GetPersonalLootDrops())
	{
		if (!OutpostCompanionDroneRules::CanGleanerClaimDrop(Drop, OwnerId, OwnerLoc, CachedGleanerRangeCm))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(OwnerLoc, Drop.WorldPosCm);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestLootId = Drop.LootId;
			BestLootPos = Drop.WorldPosCm;
		}
	}

	if (BestLootId > 0)
	{
		const EOutpostInventoryOpResult ClaimRes = Inv->ServerClaimPersonalLootByDrone(BestLootId, OwnerId, CachedGleanerRangeCm);
		if (ClaimRes == EOutpostInventoryOpResult::Success)
		{
			GleanerPickupCount++;
			RepState.State = EOutpostCompanionDroneState::Working;
			RepState.WorkTargetLocation = BestLootPos;
			WorkStateClearTime = ServerNow + 0.75;
			ForceNetUpdate();
		}
	}
}

bool AOutpostCompanionDrone::HasClearLineOfSightToEnemy(const FVector& FromLocation, const AOutpostEnemy* Enemy) const
{
	const UWorld* World = GetWorld();
	if (!World || !Enemy)
	{
		return false;
	}
	const FVector TargetPos = Enemy->GetActorLocation() + FVector(0.f, 0.f, 55.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostWatchbillLos), false, this);
	Params.AddIgnoredActor(this);
	if (const AOutpostCharacter* OwnerChar = RepState.OwnerCharacter.Get())
	{
		Params.AddIgnoredActor(OwnerChar);
	}
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, FromLocation, TargetPos, ECC_Visibility, Params))
	{
		return true;
	}
	return Hit.GetActor() == Enemy;
}

FVector AOutpostCompanionDrone::ResolveMuzzleWorldLocation() const
{
	if (LeaderFrameMesh && LeaderFrameMesh->DoesSocketExist(FName(TEXT("payload"))))
	{
		return LeaderFrameMesh->GetSocketLocation(FName(TEXT("payload")));
	}
	return GetActorLocation() + GetActorForwardVector() * 30.f + FVector(0.f, 0.f, -15.f);
}

void AOutpostCompanionDrone::TickWatchbillOnServer(AOutpostCharacter* OwnerChar, double ServerNow)
{
	if (!OwnerChar || ServerNow < NextWatchbillShotTime)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector MuzzleLoc = ResolveMuzzleWorldLocation();
	AOutpostEnemy* BestTarget = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!IsValid(Enemy))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(MuzzleLoc, Enemy->GetActorLocation());
		if (DistSq > FMath::Square(CachedWatchbillRangeCm) || DistSq >= BestDistSq)
		{
			continue;
		}
		const bool bHasLos = HasClearLineOfSightToEnemy(MuzzleLoc, Enemy);
		if (!OutpostCompanionDroneRules::CanWatchbillEngageEnemy(Enemy, OwnerChar, MuzzleLoc, CachedWatchbillRangeCm, bHasLos))
		{
			continue;
		}
		BestDistSq = DistSq;
		BestTarget = Enemy;
	}

	if (!BestTarget)
	{
		return;
	}

	const FVector ImpactLoc = BestTarget->GetActorLocation() + FVector(0.f, 0.f, 55.f);
	const FVector ShotDir = (ImpactLoc - MuzzleLoc).GetSafeNormal();
	// WeaponInstanceId = 0 so companion damage never distorts the player's own weapon soul tracking.
	BestTarget->ApplyHit(AOutpostEnemy::BodyPart, CachedWatchbillDamage, ShotDir, 35.f, OwnerChar, 0);

	WatchbillShotsFiredCount++;
	LastWatchbillTarget = BestTarget;
	NextWatchbillShotTime = ServerNow + static_cast<double>(CachedWatchbillIntervalSeconds);
	RepState.State = EOutpostCompanionDroneState::Firing;
	RepState.WorkTargetLocation = ImpactLoc;
	WorkStateClearTime = ServerNow + 0.55;
	MulticastWatchbillShot(MuzzleLoc, ImpactLoc);
	ForceNetUpdate();
}

// ============================================================================
// UOutpostCompanionDroneSubsystem
// ============================================================================

UOutpostCompanionDroneSubsystem* UOutpostCompanionDroneSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostCompanionDroneSubsystem>() : nullptr;
}

bool UOutpostCompanionDroneSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World != nullptr && World->IsGameWorld();
}

void UOutpostCompanionDroneSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UOutpostCompanionDroneSubsystem::Deinitialize()
{
	ActiveDronesByCharacter.Reset();
	CooldownEndByPlayerKey.Reset();
	Super::Deinitialize();
}

TStatId UOutpostCompanionDroneSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostCompanionDroneSubsystem, STATGROUP_Tickables);
}

bool UOutpostCompanionDroneSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return World != nullptr && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

double UOutpostCompanionDroneSubsystem::ResolveServerTimeSeconds() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	if (const AGameStateBase* GS = World->GetGameState())
	{
		return GS->GetServerWorldTimeSeconds();
	}
	return World->GetTimeSeconds();
}

FString UOutpostCompanionDroneSubsystem::ResolvePlayerKeyForCharacter(const AOutpostCharacter* Character) const
{
	if (!Character)
	{
		return FString();
	}
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Character))
	{
		if (!Inv->GetOwnerPlayerId().IsEmpty())
		{
			return Inv->GetOwnerPlayerId();
		}
	}
	return Character->GetName();
}

void UOutpostCompanionDroneSubsystem::Tick(float DeltaTime)
{
	(void)DeltaTime;
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const double ServerNow = ResolveServerTimeSeconds();

	// Clean up drones whose owners vanished.
	for (auto It = ActiveDronesByCharacter.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !IsValid(It.Value()))
		{
			if (IsValid(It.Value()))
			{
				It.Value()->Destroy();
			}
			It.RemoveCurrent();
		}
	}

	// Synchronize every player character's Device slot -> strictly 0 or 1 active companion drone.
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (IsValid(Char) && Char->HasAuthority())
		{
			SyncCompanionForCharacterOnServer(Char, ServerNow);
		}
	}
}

void UOutpostCompanionDroneSubsystem::SyncAndStepAllForTest(float DeltaSeconds, double ExplicitServerNow)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = (ExplicitServerNow >= 0.0) ? ExplicitServerNow : ResolveServerTimeSeconds();
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (IsValid(Char) && Char->HasAuthority())
		{
			SyncCompanionForCharacterOnServer(Char, Now);
		}
	}
	for (TPair<TWeakObjectPtr<AOutpostCharacter>, TObjectPtr<AOutpostCompanionDrone>>& Pair : ActiveDronesByCharacter)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->StepCompanionOnServer(DeltaSeconds, Now);
		}
	}
}

AOutpostCompanionDrone* UOutpostCompanionDroneSubsystem::FindCompanionForCharacter(const AOutpostCharacter* Character) const
{
	if (!Character)
	{
		return nullptr;
	}
	if (const TObjectPtr<AOutpostCompanionDrone>* Found = ActiveDronesByCharacter.Find(const_cast<AOutpostCharacter*>(Character)))
	{
		if (IsValid(*Found))
		{
			return Found->Get();
		}
	}
	// Client fallback: scan replicated AOutpostCompanionDrone actors.
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AOutpostCompanionDrone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwnerCharacter() == Character)
			{
				return *It;
			}
		}
	}
	return nullptr;
}

bool UOutpostCompanionDroneSubsystem::TriggerDeviceToggleForCharacter(AOutpostCharacter* Character)
{
	if (!Character)
	{
		return false;
	}
	AOutpostCompanionDrone* Drone = FindCompanionForCharacter(Character);
	if (!Drone)
	{
		return false;
	}
	Drone->RequestToggleFeatureActive();
	return true;
}

float UOutpostCompanionDroneSubsystem::GetRemainingCooldownSeconds(const AOutpostCharacter* Character) const
{
	if (!Character)
	{
		return 0.f;
	}
	const double Now = ResolveServerTimeSeconds();
	const FString Key = ResolvePlayerKeyForCharacter(Character);
	if (const double* EndTime = CooldownEndByPlayerKey.Find(Key))
	{
		return static_cast<float>(FMath::Max(0.0, *EndTime - Now));
	}
	if (const AOutpostCompanionDrone* Drone = FindCompanionForCharacter(Character))
	{
		return static_cast<float>(FMath::Max(0.0, Drone->GetCooldownEndServerTime() - Now));
	}
	return 0.f;
}

void UOutpostCompanionDroneSubsystem::SetCooldownEndForPlayer(const FString& PlayerKey, double EndServerTime)
{
	if (!PlayerKey.IsEmpty())
	{
		CooldownEndByPlayerKey.Add(PlayerKey, EndServerTime);
	}
}

double UOutpostCompanionDroneSubsystem::GetCooldownEndForPlayer(const FString& PlayerKey) const
{
	if (const double* Found = CooldownEndByPlayerKey.Find(PlayerKey))
	{
		return *Found;
	}
	return -100.0;
}

void UOutpostCompanionDroneSubsystem::DestroyCompanionForCharacter(const AOutpostCharacter* Character)
{
	if (!Character)
	{
		return;
	}
	TObjectPtr<AOutpostCompanionDrone> Existing;
	if (ActiveDronesByCharacter.RemoveAndCopyValue(const_cast<AOutpostCharacter*>(Character), Existing))
	{
		if (IsValid(Existing))
		{
			Existing->Destroy();
		}
	}
}

void UOutpostCompanionDroneSubsystem::SyncCompanionForCharacterOnServer(AOutpostCharacter* Character, double ServerNow)
{
	(void)ServerNow;
	const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Character);
	const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(Character);
	if (!Inv || !DroneDb || !DroneDb->IsLoaded())
	{
		DestroyCompanionForCharacter(Character);
		return;
	}

	const FOutpostItemInstance* EquippedDevice = Inv->GetEquippedItem(EOutpostEquipSlot::Device);
	if (!EquippedDevice)
	{
		DestroyCompanionForCharacter(Character);
		return;
	}

	const FOutpostDroneBlueprintDef* Bp = DroneDb->FindBlueprintByItemDefId(EquippedDevice->DefId);
	if (!Bp || !Bp->bImplementedCompanion)
	{
		DestroyCompanionForCharacter(Character);
		return;
	}

	// Never spawn a live placeholder drone if the 3D model package is missing in gameplay.
	if (!OutpostDroneRules::IsModelPackageAvailable(Bp->Model, DroneDb->AllowUnimportedModelsForTests()))
	{
		DestroyCompanionForCharacter(Character);
		return;
	}

	const FString PlayerKey = ResolvePlayerKeyForCharacter(Character);
	const double PersistentCooldownEnd = GetCooldownEndForPlayer(PlayerKey);
	const FString DesiredBuildCode = !EquippedDevice->DroneBuildCode.IsEmpty()
		? EquippedDevice->DroneBuildCode
		: OutpostDroneRules::EncodeBuildCode(Bp->Id, OutpostDroneRules::BuildDefaultSelections(*Bp));

	AOutpostCompanionDrone* Existing = FindCompanionForCharacter(Character);
	if (Existing)
	{
		if (Existing->GetPlanId() != Bp->Id || Existing->GetBuildCode() != DesiredBuildCode)
		{
			Existing->ConfigureOnServer(Character, Bp->Id, DesiredBuildCode, PersistentCooldownEnd);
		}
		else if (PersistentCooldownEnd > Existing->GetCooldownEndServerTime())
		{
			Existing->SetCooldownEndServerTimeOnServer(PersistentCooldownEnd);
		}
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Character;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCompanionDrone* NewDrone = World->SpawnActor<AOutpostCompanionDrone>(
		AOutpostCompanionDrone::StaticClass(),
		Character->GetActorLocation(),
		Character->GetActorRotation(),
		SpawnParams);
	if (NewDrone)
	{
		NewDrone->ConfigureOnServer(Character, Bp->Id, DesiredBuildCode, PersistentCooldownEnd);
		ActiveDronesByCharacter.Add(Character, NewDrone);
	}
}
