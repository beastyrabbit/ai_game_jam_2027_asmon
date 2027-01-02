#include "OutpostCompanionDrone.h"

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostInventory.h"
#include "OutpostShapes.h"
#include "Stats/Stats.h"

namespace
{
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
	void ComputeCharacterCameraPose(
		const FVector& OwnerLocation,
		float ViewYawDegrees,
		float ViewPitchDegrees,
		bool bAiming,
		bool bFirstPerson,
		float ClampedArmLengthCm,
		FVector& OutCameraLocation,
		FVector& OutCameraForward,
		float& OutCameraFovDeg)
	{
		const FRotator ViewRot(FMath::Clamp(FRotator::NormalizeAxis(ViewPitchDegrees), -89.f, 89.f), ViewYawDegrees, 0.f);
		const FRotationMatrix ViewMat(ViewRot);
		OutCameraForward = ViewMat.GetScaledAxis(EAxis::X);
		const FVector CamRight = ViewMat.GetScaledAxis(EAxis::Y);
		const FVector CamUp = ViewMat.GetScaledAxis(EAxis::Z);

		// Matches OutpostCharacter.cpp: Arm->SetRelativeLocation(0, 0, EyeHeight - HalfHeight) = (0, 0, 62).
		const FVector ArmPivot = OwnerLocation + FVector(0.f, 0.f, CharacterStandingEyeHeightCm - CharacterCapsuleHalfHeightCm);
		if (bFirstPerson)
		{
			OutCameraLocation = ArmPivot;
			OutCameraFovDeg = bAiming ? CharacterAimFovDeg : CharacterFirstPersonFovDeg;
			return;
		}

		const float BaseArm = bAiming ? CharacterAimArmCm : CharacterHipArmCm;
		const float EffectiveArm = (ClampedArmLengthCm >= 0.f) ? FMath::Min(BaseArm, ClampedArmLengthCm) : BaseArm;
		OutCameraLocation = ArmPivot
			- OutCameraForward * EffectiveArm
			+ CamRight * CharacterShoulderOffsetCm.Y
			+ CamUp * CharacterShoulderOffsetCm.Z;
		OutCameraFovDeg = bAiming ? CharacterAimFovDeg : CharacterHipFovDeg;
	}

	FVector ComputeShoulderHoverLocation(
		const FVector& OwnerLocation,
		float ViewYawDegrees,
		float ViewPitchDegrees,
		bool bAiming,
		bool bLookingThroughSight,
		float DroneSizeCm,
		bool bFirstPerson,
		float ClampedArmLengthCm)
	{
		const float NormPitch = FMath::Clamp(FRotator::NormalizeAxis(ViewPitchDegrees), -89.f, 89.f);
		const FRotator YawRot(0.f, ViewYawDegrees, 0.f);
		const FVector YawForward = YawRot.Vector();
		const FVector YawRight = FRotationMatrix(YawRot).GetScaledAxis(EAxis::Y);

		const float SizeFactor = FMath::Clamp((DroneSizeCm - 24.f) / 160.f, 0.f, 1.f);
		const float DroneRadiusCm = FMath::Max(16.f, DroneSizeCm * 0.55f);

		// Drone ALWAYS hovers on the LEFT shoulder side (-YawRight), opposite the RIGHT-shoulder camera (+88 cm).
		const float BaseBackCm = FMath::Lerp(92.f, 150.f, SizeFactor);
		const float BaseLeftCm = FMath::Lerp(84.f, 138.f, SizeFactor);
		const float BaseUpCm = FMath::Lerp(72.f, 118.f, SizeFactor);

		FVector Desired = OwnerLocation - YawForward * BaseBackCm - YawRight * BaseLeftCm + FVector(0.f, 0.f, BaseUpCm);

		FVector CamLoc = FVector::ZeroVector;
		FVector CamFwd = YawForward;
		float CamFovDeg = CharacterHipFovDeg;
		ComputeCharacterCameraPose(OwnerLocation, ViewYawDegrees, NormPitch, bAiming, bFirstPerson, ClampedArmLengthCm, CamLoc, CamFwd, CamFovDeg);

		const float EffectiveArm = (ClampedArmLengthCm >= 0.f) ? ClampedArmLengthCm : (bAiming ? CharacterAimArmCm : CharacterHipArmCm);
		const bool bTightRoom = !bFirstPerson && EffectiveArm < 210.f;
		const bool bSteepPitch = FMath::Abs(NormPitch) > 22.f;
		const bool bMustRetreatBehindCamera = bAiming || bLookingThroughSight || bFirstPerson || bTightRoom || bSteepPitch;

		if (bMustRetreatBehindCamera)
		{
			// Large drones like Watchbill retreat further behind the camera and higher so zero geometry can clip the view.
			const float ExtraBackMarginCm = FMath::Lerp(32.f, 64.f, SizeFactor);
			const float ExtraLeftCm = FMath::Lerp(24.f, 52.f, SizeFactor);
			const float ExtraUpCm = FMath::Lerp(12.f, 44.f, SizeFactor);
			Desired -= YawRight * ExtraLeftCm;
			Desired.Z += ExtraUpCm;

			const float ForwardDepth = FVector::DotProduct(Desired - CamLoc, CamFwd);
			const float RequiredDepth = -(DroneRadiusCm + ExtraBackMarginCm);
			if (ForwardDepth > RequiredDepth)
			{
				Desired -= CamFwd * (ForwardDepth - RequiredDepth);
			}
		}
		else
		{
			// Hip-fire 3rd-person guard: ensure the entire bounding sphere stays well clear of the right-shoulder aim cone.
			const float SafeConeDeg = FMath::Max(24.f, CamFovDeg * 0.30f);
			if (!IsOutsideAimSightline(CamLoc, CamFwd, Desired, DroneRadiusCm, SafeConeDeg, false))
			{
				Desired -= YawRight * (45.f + DroneRadiusCm * 0.4f);
				Desired -= YawForward * (40.f + DroneRadiusCm * 0.3f);
			}
		}

		return Desired;
	}

	bool IsOutsideAimSightline(
		const FVector& CameraLocation,
		const FVector& CameraForward,
		const FVector& DroneLocation,
		float DroneRadiusCm,
		float MinSightConeDegrees,
		bool bRequireBehindCameraPlane)
	{
		const FVector Fwd = CameraForward.GetSafeNormal();
		if (Fwd.IsNearlyZero())
		{
			return true;
		}
		const float SafeRadius = FMath::Max(12.f, DroneRadiusCm);
		const FVector ToDrone = DroneLocation - CameraLocation;
		const float AlongRay = FVector::DotProduct(ToDrone, Fwd);
		if (bRequireBehindCameraPlane)
		{
			// Entire bounding sphere must sit strictly behind the camera plane.
			return AlongRay <= -SafeRadius;
		}
		if (AlongRay <= -SafeRadius)
		{
			return true;
		}
		const float Dist = ToDrone.Size();
		if (Dist <= SafeRadius)
		{
			return false;
		}
		const FVector ClosestOnRay = CameraLocation + Fwd * FMath::Max(0.f, AlongRay);
		const float PerpDist = FVector::Dist(DroneLocation, ClosestOnRay);
		if (PerpDist <= SafeRadius)
		{
			return false;
		}
		// Subtract angular radius of the drone sphere so no edge of the drone enters MinSightConeDegrees.
		const float CenterAngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(AlongRay / Dist, -1.f, 1.f)));
		const float AngularRadiusDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(SafeRadius / Dist, 0.f, 1.f)));
		return (CenterAngleDeg - AngularRadiusDeg) >= MinSightConeDegrees;
	}

	FVector ComputeParkedLocation(const FVector& OwnerLocation, float OwnerYawDegrees, float DroneSizeCm)
	{
		const FRotator YawRot(0.f, OwnerYawDegrees, 0.f);
		const FVector Forward = YawRot.Vector();
		const FVector Right = FRotationMatrix(YawRot).GetScaledAxis(EAxis::Y);
		const float ClearOffset = FMath::Clamp(DroneSizeCm * 0.45f, 36.f, 110.f);
		return OwnerLocation - Forward * 35.f - Right * (55.f + ClearOffset) + FVector(0.f, 0.f, 24.f);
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
	SetNetCullDistanceSquared(FMath::Square(15000.f));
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

void AOutpostCompanionDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearVisuals();
	Super::EndPlay(EndPlayReason);
}

void AOutpostCompanionDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double TimeSec = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	if (HasAuthority())
	{
		StepCompanionOnServer(DeltaSeconds, TimeSec);
	}
	else
	{
		UpdateVisualLightAndAnimation();
	}
	// Stand8 P5b: Apply gentle hover bobbing strictly client-side on the visual mesh (never jittering replicated actor position).
	if (LeaderFrameMesh && (!World || World->GetNetMode() != NM_DedicatedServer))
	{
		const float BobZ = (RepState.State == EOutpostCompanionDroneState::Parked || RepState.State == EOutpostCompanionDroneState::Stowed)
			? 0.f
			: FMath::Sin(static_cast<float>(TimeSec * 2.3)) * 3.5f;
		LeaderFrameMesh->SetRelativeLocation(FVector(0.f, 0.f, BobZ));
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
	if (ActiveVisualLoadHandle.IsValid())
	{
		ActiveVisualLoadHandle->CancelHandle();
		ActiveVisualLoadHandle.Reset();
	}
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
	ResolvedFrameMeshPath.Reset();
	ResolvedPartMeshPaths.Reset();
	ResolvedWeaponMeshPath.Reset();
	ResolvedHoverAnimPath.Reset();
	ResolvedLandAnimPath.Reset();
	ResolvedLightSocketBone = NAME_None;
	ResolvedMuzzleSocketBone = NAME_None;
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

	// Recompute client-side light tuning AND concrete swapped part mesh paths from replicated BuildCode.
	TArray<FOutpostDroneSlotSelection> Selections;
	FName DecodedPlan = NAME_None;
	if (!RepState.BuildCode.IsEmpty() && OutpostDroneRules::DecodeBuildCode(RepState.BuildCode, DecodedPlan, Selections) && DecodedPlan == RepState.PlanId)
	{
		CachedValidation = OutpostDroneRules::ValidateConfiguration(*Db, RepState.PlanId, Selections, false, true);
	}
	if (!CachedValidation.bValid || Selections.IsEmpty())
	{
		Selections = OutpostDroneRules::BuildDefaultSelections(*Bp);
		CachedValidation = OutpostDroneRules::ValidateConfiguration(*Db, RepState.PlanId, Selections, false, true);
	}
	OutpostCompanionDroneRules::ResolveMoteLightParams(CachedValidation, CachedMoteIntensity, CachedMoteRadiusCm);

	ResolvedFrameMeshPath = Bp->Model.FrameMeshPath;
	ResolvedLightSocketBone = Bp->Model.LightSocketBone;
	ResolvedMuzzleSocketBone = Bp->Model.MuzzleSocketBone;
	OutpostDroneRules::ResolvePartMeshPathsForConfiguration(*Db, *Bp, Selections, ResolvedPartMeshPaths, ResolvedWeaponMeshPath);
	if (const FString* HoverPath = Bp->Model.ClipPaths.Find(FName(TEXT("Hover"))))
	{
		ResolvedHoverAnimPath = *HoverPath;
	}
	if (const FString* LandPath = Bp->Model.ClipPaths.Find(FName(TEXT("Land"))))
	{
		ResolvedLandAnimPath = *LandPath;
	}

	// Enforce hard limit: at most 1 real light per drone (only for blueprints with bHasRealLight, e.g. D01 Mote).
	if (Bp->bHasRealLight && Bp->MaxRealLights > 0 && Db->MaxRealLightsPerDrone() >= 1)
	{
		SingleRealLight = NewObject<UPointLightComponent>(this, TEXT("DroneSingleLight"));
		SingleRealLight->SetupAttachment(DroneRoot);
		SingleRealLight->SetRelativeLocation(FVector(14.f, 0.f, -4.f));
		SingleRealLight->SetLightColor(OutpostCompanionDroneRules::MoteLightColor);
		SingleRealLight->SetIntensity(CachedMoteIntensity);
		SingleRealLight->SetAttenuationRadius(CachedMoteRadiusCm);
		SingleRealLight->SetCastShadows(false);
		SingleRealLight->RegisterComponent();
	}

	BuiltVisualPlanId = RepState.PlanId;
	BuiltVisualBuildCode = RepState.BuildCode;

	// Async asset streaming (NEVER synchronous LoadObject during gameplay!).
	TArray<FSoftObjectPath> AssetsToStream;
	auto QueueIfCachedExists = [&Db, &AssetsToStream](const FString& Path)
	{
		if (!Path.IsEmpty() && Db->DoesAssetPackageExistCached(Path))
		{
			if (FindObject<UObject>(nullptr, *Path) == nullptr)
			{
				AssetsToStream.AddUnique(FSoftObjectPath(Path));
			}
		}
	};

	if (Db->DoesAssetPackageExistCached(ResolvedFrameMeshPath))
	{
		QueueIfCachedExists(ResolvedFrameMeshPath);
		for (const TPair<FName, FString>& Pair : ResolvedPartMeshPaths)
		{
			QueueIfCachedExists(Pair.Value);
		}
		QueueIfCachedExists(ResolvedWeaponMeshPath);
		QueueIfCachedExists(ResolvedHoverAnimPath);
		QueueIfCachedExists(ResolvedLandAnimPath);

		if (AssetsToStream.IsEmpty())
		{
			ApplyLoadedVisualAssets();
		}
		else if (UAssetManager::IsInitialized())
		{
			ActiveVisualLoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
				AssetsToStream,
				FStreamableDelegate::CreateUObject(this, &AOutpostCompanionDrone::ApplyLoadedVisualAssets));
		}
	}
}

void AOutpostCompanionDrone::ApplyLoadedVisualAssets()
{
	ActiveVisualLoadHandle.Reset();
	if (GetNetMode() == NM_DedicatedServer || !IsValid(this) || ResolvedFrameMeshPath.IsEmpty())
	{
		return;
	}
	USkeletalMesh* FrameSkel = FindObject<USkeletalMesh>(nullptr, *ResolvedFrameMeshPath);
	if (!FrameSkel)
	{
		return;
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

	// Data-driven leader/follower SkeletalMeshes — NEVER spawns primitive placeholder meshes!
	LeaderFrameMesh = NewObject<USkeletalMeshComponent>(this, TEXT("DroneFrameMesh"));
	LeaderFrameMesh->SetupAttachment(DroneRoot);
	LeaderFrameMesh->SetSkeletalMesh(FrameSkel);
	ConfigureZeroCollisionMesh(LeaderFrameMesh);
	LeaderFrameMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	LeaderFrameMesh->RegisterComponent();

	for (const TPair<FName, FString>& PartPair : ResolvedPartMeshPaths)
	{
		if (USkeletalMesh* PartSkel = FindObject<USkeletalMesh>(nullptr, *PartPair.Value))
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

	if (!ResolvedWeaponMeshPath.IsEmpty())
	{
		if (USkeletalMesh* WepSkel = FindObject<USkeletalMesh>(nullptr, *ResolvedWeaponMeshPath))
		{
			MountedWeaponMesh = NewObject<USkeletalMeshComponent>(this, TEXT("DroneMountedWeapon"));
			const FName AttachSocket = !ResolvedMuzzleSocketBone.IsNone() ? ResolvedMuzzleSocketBone : NAME_None;
			MountedWeaponMesh->SetupAttachment(LeaderFrameMesh, AttachSocket);
			MountedWeaponMesh->SetSkeletalMesh(WepSkel);
			ConfigureZeroCollisionMesh(MountedWeaponMesh);
			MountedWeaponMesh->RegisterComponent();
		}
	}

	if (SingleRealLight && !ResolvedLightSocketBone.IsNone() && LeaderFrameMesh->DoesSocketExist(ResolvedLightSocketBone))
	{
		SingleRealLight->AttachToComponent(LeaderFrameMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, ResolvedLightSocketBone);
	}

	AnimHover = !ResolvedHoverAnimPath.IsEmpty() ? FindObject<UAnimSequence>(nullptr, *ResolvedHoverAnimPath) : nullptr;
	AnimLand = !ResolvedLandAnimPath.IsEmpty() ? FindObject<UAnimSequence>(nullptr, *ResolvedLandAnimPath) : nullptr;
	CurrentClip = nullptr;
	UpdateVisualLightAndAnimation();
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

float AOutpostCompanionDrone::ProbeClampedCameraArmLengthCm(const AOutpostCharacter* OwnerChar, float DesiredArmCm, float ViewYawDeg, float ViewPitchDeg) const
{
	const UWorld* World = GetWorld();
	if (!World || !OwnerChar)
	{
		return DesiredArmCm;
	}
	const FRotator ViewRot(FMath::Clamp(FRotator::NormalizeAxis(ViewPitchDeg), -89.f, 89.f), ViewYawDeg, 0.f);
	const FVector CamFwd = ViewRot.Vector();
	const FVector Pivot = OwnerChar->GetActorLocation() + FVector(0.f, 0.f,
		OutpostCompanionDroneRules::CharacterStandingEyeHeightCm - OutpostCompanionDroneRules::CharacterCapsuleHalfHeightCm);
	const FVector End = Pivot - CamFwd * DesiredArmCm;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostDroneCamArm), false, this);
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(OwnerChar);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Pivot, End, ECC_Camera, Params))
	{
		return FMath::Max(0.f, Hit.Distance - 12.f);
	}
	return DesiredArmCm;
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

	const bool bOwnerAiming = OwnerChar->IsAiming();
	const bool bOwnerSight = OwnerChar->IsLookingThroughSight();
	const float BaseArm = bOwnerAiming ? OutpostCompanionDroneRules::CharacterAimArmCm : OutpostCompanionDroneRules::CharacterHipArmCm;
	const float ClampedArm = ProbeClampedCameraArmLengthCm(OwnerChar, BaseArm, OwnerYaw, OwnerPitch);

	FVector DesiredLoc = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(
		OwnerChar->GetActorLocation(),
		OwnerYaw,
		OwnerPitch,
		bOwnerAiming,
		bOwnerSight,
		CachedDroneSizeCm,
		false,
		ClampedArm);

	// Mote subtly leans outward to the LEFT while searching in hipfire (never right into camera).
	// (Visual hover bobbing runs strictly client-side on LeaderFrameMesh so stationary drones never churn replication.)
	if (RepState.Behavior == EOutpostDroneBehavior::Mote && RepState.bFeatureActive && !bOwnerAiming && !bOwnerSight)
	{
		const FVector RightDir = FRotationMatrix(FRotator(0.f, OwnerYaw, 0.f)).GetScaledAxis(EAxis::Y);
		DesiredLoc -= RightDir * 14.f;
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
	if (!NewLoc.Equals(GetActorLocation(), 0.25f) || !DesiredRot.Equals(GetActorRotation(), 0.25f))
	{
		SetActorLocationAndRotation(NewLoc, DesiredRot, false, nullptr, ETeleportType::TeleportPhysics);
	}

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
	if (!OwnerChar || ServerNow < NextWatchbillShotTime || ServerNow < NextWatchbillScanTime)
	{
		return;
	}
	// Rate-limit enemy scans to at most once every 0.15 s even when no target is engaged.
	NextWatchbillScanTime = ServerNow + OutpostCompanionDroneRules::WatchbillScanIntervalSeconds;
	WatchbillScanCount++;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector MuzzleLoc = ResolveMuzzleWorldLocation();
	const float MaxRangeSq = FMath::Square(CachedWatchbillRangeCm);
	AOutpostEnemy* BestTarget = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!IsValid(Enemy))
		{
			continue;
		}
		// Cheap filter FIRST: never run line-of-sight traces for enemies the owner is not even fighting!
		if (!Enemy->IsAlive() || Enemy->IsInvulnerable() || !Enemy->IsAwake() || !Enemy->HasDamageContributionFrom(OwnerChar))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(MuzzleLoc, Enemy->GetActorLocation());
		if (DistSq > MaxRangeSq || DistSq >= BestDistSq)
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
	ActiveDrones.Reset();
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

void UOutpostCompanionDroneSubsystem::CleanupOrphanedAndDuplicateDronesOnServer()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// Ensure every live world companion drone is tracked and destroy orphaned or duplicate drones per player/character.
	TSet<const AOutpostCharacter*> SeenOwners;
	TSet<FString> SeenPlayerKeys;
	for (TActorIterator<AOutpostCompanionDrone> It(World); It; ++It)
	{
		AOutpostCompanionDrone* Drone = *It;
		if (!IsValid(Drone) || !Drone->HasAuthority())
		{
			continue;
		}
		const AOutpostCharacter* OwnerChar = Drone->GetOwnerCharacter();
		const FString Key = Drone->GetOwnerPlayerKey();
		const bool bOrphaned = !IsValid(OwnerChar);
		const bool bDupChar = !bOrphaned && SeenOwners.Contains(OwnerChar);
		const bool bDupKey = !Key.IsEmpty() && SeenPlayerKeys.Contains(Key);
		if (bOrphaned || bDupChar || bDupKey)
		{
			Drone->Destroy();
			continue;
		}
		SeenOwners.Add(OwnerChar);
		if (!Key.IsEmpty())
		{
			SeenPlayerKeys.Add(Key);
		}
		ActiveDrones.AddUnique(Drone);
	}

	for (int32 i = ActiveDrones.Num() - 1; i >= 0; --i)
	{
		if (!::IsValid(ActiveDrones[i].Get()))
		{
			ActiveDrones.RemoveAtSwap(i);
		}
	}
}

void UOutpostCompanionDroneSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	// Stand8 P5b: Run companion slot synchronization at most 4x per second (0.25 s).
	SyncAccumulator += FMath::Clamp(DeltaTime, 0.f, 1.f);
	if (SyncAccumulator < 0.25f)
	{
		return;
	}
	SyncAccumulator = 0.f;

	const double ServerNow = ResolveServerTimeSeconds();
	CleanupOrphanedAndDuplicateDronesOnServer();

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
	CleanupOrphanedAndDuplicateDronesOnServer();
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (IsValid(Char) && Char->HasAuthority())
		{
			SyncCompanionForCharacterOnServer(Char, Now);
		}
	}
	for (TObjectPtr<AOutpostCompanionDrone>& DronePtr : ActiveDrones)
	{
		if (AOutpostCompanionDrone* Drone = DronePtr.Get(); ::IsValid(Drone))
		{
			Drone->StepCompanionOnServer(DeltaSeconds, Now);
		}
	}
}

AOutpostCompanionDrone* UOutpostCompanionDroneSubsystem::FindCompanionForCharacter(const AOutpostCharacter* Character) const
{
	if (!Character)
	{
		return nullptr;
	}
	for (const TObjectPtr<AOutpostCompanionDrone>& DronePtr : ActiveDrones)
	{
		if (AOutpostCompanionDrone* Drone = DronePtr.Get(); ::IsValid(Drone) && Drone->GetOwnerCharacter() == Character)
		{
			return Drone;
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
	for (int32 i = ActiveDrones.Num() - 1; i >= 0; --i)
	{
		AOutpostCompanionDrone* Drone = ActiveDrones[i].Get();
		if (!::IsValid(Drone) || Drone->GetOwnerCharacter() == Character)
		{
			if (::IsValid(Drone))
			{
				Drone->Destroy();
			}
			ActiveDrones.RemoveAtSwap(i);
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
	if (!Bp || !OutpostDroneRules::IsBlueprintPlayableInGame(*DroneDb, *Bp))
	{
		DestroyCompanionForCharacter(Character);
		return;
	}

	const FString PlayerKey = ResolvePlayerKeyForCharacter(Character);
	const double PersistentCooldownEnd = GetCooldownEndForPlayer(PlayerKey);
	const FString DesiredBuildCode = !EquippedDevice->DroneBuildCode.IsEmpty()
		? EquippedDevice->DroneBuildCode
		: OutpostDroneRules::EncodeBuildCode(Bp->Id, OutpostDroneRules::BuildDefaultSelections(*Bp));

	// Reconnect/respawn guard: remove any stale drone belonging to this same PlayerKey on a previous Character.
	for (int32 i = ActiveDrones.Num() - 1; i >= 0; --i)
	{
		AOutpostCompanionDrone* Drone = ActiveDrones[i].Get();
		if (!::IsValid(Drone))
		{
			ActiveDrones.RemoveAtSwap(i);
			continue;
		}
		if (Drone->GetOwnerCharacter() != Character && !PlayerKey.IsEmpty() && Drone->GetOwnerPlayerKey() == PlayerKey)
		{
			Drone->Destroy();
			ActiveDrones.RemoveAtSwap(i);
		}
	}

	AOutpostCompanionDrone* Existing = FindCompanionForCharacter(Character);
	if (Existing)
	{
		Existing->SetOwnerPlayerKeyOnServer(PlayerKey);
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
		NewDrone->SetOwnerPlayerKeyOnServer(PlayerKey);
		NewDrone->ConfigureOnServer(Character, Bp->Id, DesiredBuildCode, PersistentCooldownEnd);
		ActiveDrones.Add(NewDrone);
	}
}

void UOutpostCompanionDroneSubsystem::ResetAllCompanionsAndCooldowns()
{
	for (TObjectPtr<AOutpostCompanionDrone>& DronePtr : ActiveDrones)
	{
		if (AOutpostCompanionDrone* Drone = DronePtr.Get(); ::IsValid(Drone))
		{
			Drone->Destroy();
		}
	}
	ActiveDrones.Reset();
	CooldownEndByPlayerKey.Reset();
	SyncAccumulator = 0.25f;
}
