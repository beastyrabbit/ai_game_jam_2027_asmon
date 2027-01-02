#include "OutpostRescue.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostGraybox.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostShapes.h"

namespace
{
	bool IsNestZoneOrDepth(const FVector& Location, FName FloorZone)
	{
		if (Location.Z < -200.f)
		{
			return true;
		}
		if (!FloorZone.IsNone())
		{
			const FString Z = FloorZone.ToString();
			return Z.StartsWith(TEXT("nest"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("schacht"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("schleuse"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("hoehle"), ESearchCase::IgnoreCase);
		}
		return false;
	}

	bool IsInsideLowerBuilding(const FVector& Location, FName FloorZone)
	{
		if (!FloorZone.IsNone())
		{
			const FString Z = FloorZone.ToString();
			if (Z.StartsWith(TEXT("raum"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("galerie"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("innenhof"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("porter"), ESearchCase::IgnoreCase)
				|| Z.Contains(TEXT("rueckweg"), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return Location.Y > -4500.f && Location.Z >= -200.f;
	}
}

namespace OutpostRescueRules
{
	FOutpostSafePointInfo ResolveSafePointForLocation(
		const UWorld* World,
		const FVector& WorldLocation,
		FName FloorZone)
	{
		FOutpostSafePointInfo Result;
		// 1. Nest / Root Shaft / Brood Cave -> always the Airlock ("Schleuse").
		if (IsNestZoneOrDepth(WorldLocation, FloorZone))
		{
			Result.Location = FVector(-6000.f, 0.f, -500.f);
			Result.Yaw = 180.f;
			Result.ZoneId = TEXT("schleuse");
			Result.DisplayNameEn = TEXT("the airlock");
			Result.DisplayNameDe = TEXT("der Schleuse");
			return Result;
		}

		// 2. B7: Use real existing graybox.json player markers (Start vor dem Nest / Start im Innenhof / Start auf dem Vorplatz / Soft Landing).
		if (const UOutpostGrayboxData* Graybox = World ? UOutpostGrayboxData::Find(World) : nullptr;
			Graybox && Graybox->IsLoaded())
		{
			const FOutpostGrayboxMarker* Marker = nullptr;
			const FString ZoneStr = FloorZone.ToString();
			const bool bInPorterOrDescent = ZoneStr.Contains(TEXT("porter"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("rueckweg"), ESearchCase::IgnoreCase)
				|| (WorldLocation.X < -2200.f && WorldLocation.Y > -2000.f && WorldLocation.Z >= -200.f);
			const bool bInCourtyardOrHall = IsInsideLowerBuilding(WorldLocation, FloorZone);

			if (bInPorterOrDescent)
			{
				Marker = Graybox->FindPlayerSpawn(TEXT("Start vor dem Nest"));
				if (Marker)
				{
					Result.Location = Marker->Pos + FVector(0.f, 0.f, 95.f);
					Result.Yaw = Marker->bHasYaw ? Marker->Yaw : 0.f;
					Result.ZoneId = TEXT("raum5_porter");
					Result.DisplayNameEn = TEXT("the nest entrance");
					Result.DisplayNameDe = TEXT("dem Eingang zum Nest");
					return Result;
				}
			}

			if (bInCourtyardOrHall)
			{
				Marker = Graybox->FindPlayerSpawn(TEXT("Start im Innenhof"));
				if (Marker)
				{
					Result.Location = Marker->Pos + FVector(0.f, 0.f, 95.f);
					Result.Yaw = Marker->bHasYaw ? Marker->Yaw : 0.f;
					Result.ZoneId = TEXT("raum4_innenhof");
					Result.DisplayNameEn = TEXT("the courtyard");
					Result.DisplayNameDe = TEXT("dem Innenhof");
					return Result;
				}
			}

			Marker = Graybox->FindPlayerSpawn(TEXT("Start auf dem Vorplatz"));
			if (!Marker)
			{
				Marker = Graybox->FindDefaultPlayerSpawn();
			}
			if (Marker)
			{
				Result.Location = Marker->Pos + FVector(0.f, 0.f, 95.f);
				Result.Yaw = Marker->bHasYaw ? Marker->Yaw : 0.f;
				Result.ZoneId = TEXT("aussen_vorplatz");
				Result.DisplayNameEn = TEXT("the forecourt");
				Result.DisplayNameDe = TEXT("dem Vorplatz");
				return Result;
			}
		}

		// 3. Fallback for shooting range / unit test worlds without graybox.json.
		Result.Location = FVector(0.f, 0.f, 110.f);
		Result.Yaw = 0.f;
		Result.ZoneId = TEXT("safe_origin");
		Result.DisplayNameEn = TEXT("the safe point");
		Result.DisplayNameDe = TEXT("dem sicheren Punkt");
		return Result;
	}

	FVector ResolveFixedBossEntrance(const FOutpostBossDef& BossDef)
	{
		// Fixed, graybox-verified entrance spots outside each boss arena so dying behind the boss
		// NEVER places players on the wrong side (e.g. behind locked gates or the shaft).
		if (BossDef.Id.Equals(TEXT("porter"), ESearchCase::IgnoreCase))
		{
			// raum5_porter courtyard entry floor: center=[-2600, 0, -50.25], size=[800, 600, 99.5]
			// 2000 cm east of arenaCenter (-4600, 0, 0) -> strictly outside 1600 + 240 = 1840 cm arena.
			return FVector(-2600.f, 0.f, BossDef.FloorZ + 96.f);
		}
		if (BossDef.Id.Equals(TEXT("broodmother"), ESearchCase::IgnoreCase))
		{
			// nest5_wandbild anteroom floor: center=[-5575, 1800, -2650], size=[2850, 800, 100] (X=-7000..-4150)
			// 2450 cm west of arenaCenter (-2200, 1800, -2600) -> strictly outside 2000 + 240 = 2240 cm arena.
			return FVector(-4650.f, 1800.f, BossDef.FloorZ + 96.f);
		}
		const FVector Center = BossDef.GetArenaCenter();
		return FVector(Center.X - (BossDef.ArenaRadiusCm + 260.f), Center.Y, BossDef.FloorZ + 96.f);
	}

	bool IsBodySpotDirectlyReachable(
		UWorld* World,
		const AOutpostCharacter* TargetCharacter,
		const FVector& BodyLocation)
	{
		if (!World)
		{
			return true;
		}
		const float HalfHeight = (TargetCharacter && TargetCharacter->GetCapsuleComponent())
			? TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
			: 92.f;
		const float Radius = (TargetCharacter && TargetCharacter->GetCapsuleComponent())
			? TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius()
			: 36.f;

		const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostRescueBodyCheck), false, TargetCharacter);
		if (World->OverlapBlockingTestByChannel(BodyLocation, FQuat::Identity, ECC_WorldStatic, Capsule, Query))
		{
			return false;
		}

		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			if (NavSys->GetDefaultNavDataInstance() != nullptr)
			{
				FNavLocation Projected;
				if (!NavSys->ProjectPointToNavigation(BodyLocation, Projected, FVector(120.f, 120.f, 220.f)))
				{
					return false;
				}
			}
		}

		int32 CrowdingEnemies = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			const AOutpostEnemy* Enemy = *It;
			if (Enemy && Enemy->IsAlive() && FVector::DistSquared(Enemy->GetActorLocation(), BodyLocation) < FMath::Square(170.f))
			{
				CrowdingEnemies++;
			}
		}
		return CrowdingEnemies < 2;
	}

	bool ResolveSafeStandUpLocation(
		UWorld* World,
		const AOutpostCharacter* TargetCharacter,
		const FVector& BodyLocation,
		const FVector& PreferredNearLocation,
		FVector& OutLocation,
		bool& bOutUsedFallback)
	{
		OutLocation = BodyLocation;
		bOutUsedFallback = false;
		if (!World)
		{
			return true;
		}

		const float HalfHeight = (TargetCharacter && TargetCharacter->GetCapsuleComponent())
			? TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
			: 92.f;
		const float Radius = (TargetCharacter && TargetCharacter->GetCapsuleComponent())
			? TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius()
			: 36.f;
		const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostRescueStandUp), false, TargetCharacter);
		UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		const bool bHasNavData = NavSys && NavSys->GetDefaultNavDataInstance() != nullptr;

		auto ValidateWalkableSpot = [&](const FVector& Probe, FVector& OutValid) -> bool
		{
			FVector Candidate = Probe;
			if (bHasNavData)
			{
				FNavLocation NavLoc;
				if (!NavSys->ProjectPointToNavigation(Probe, NavLoc, FVector(160.f, 160.f, 260.f)))
				{
					return false;
				}
				Candidate = NavLoc.Location + FVector(0.f, 0.f, HalfHeight + 4.f);
			}
			else
			{
				// B6: NEVER accept a spot floating in mid-air without solid ground beneath it!
				FHitResult FloorHit;
				if (!World->LineTraceSingleByChannel(
					FloorHit,
					Candidate + FVector(0.f, 0.f, 120.f),
					Candidate - FVector(0.f, 0.f, 350.f),
					ECC_WorldStatic,
					Query))
				{
					return false;
				}
				Candidate.Z = FloorHit.ImpactPoint.Z + HalfHeight + 4.f;
			}

			if (FVector::Dist2D(Candidate, BodyLocation) > FallbackLandingMaxRadiusCm + 25.f)
			{
				return false;
			}
			// B6: Reject any overlap with static geometry OR dynamic barriers/doors/gates so players never stand up inside walls.
			if (World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldStatic, Capsule, Query)
				|| World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldDynamic, Capsule, Query))
			{
				return false;
			}
			OutValid = Candidate;
			return true;
		};

		if (IsBodySpotDirectlyReachable(World, TargetCharacter, BodyLocation))
		{
			FVector DirectSpot;
			if (ValidateWalkableSpot(BodyLocation, DirectSpot))
			{
				OutLocation = DirectSpot;
				bOutUsedFallback = false;
				return true;
			}
		}

		bOutUsedFallback = true;
		if (FVector::Dist2D(PreferredNearLocation, BodyLocation) <= FallbackLandingMaxRadiusCm)
		{
			FVector DroneSideSpot;
			if (ValidateWalkableSpot(PreferredNearLocation, DroneSideSpot))
			{
				OutLocation = DroneSideSpot;
				return true;
			}
		}

		const FVector ApproachDir = (PreferredNearLocation - BodyLocation).GetSafeNormal2D();
		const FVector BaseDir = ApproachDir.IsNearlyZero() ? FVector::ForwardVector : ApproachDir;
		static constexpr float Radii[] = { 180.f, 340.f, 520.f, 720.f, 920.f };
		for (float R : Radii)
		{
			for (int32 DirIdx = 0; DirIdx < 12; ++DirIdx)
			{
				const float AngleDeg = (DirIdx % 2 == 0 ? 1.f : -1.f) * ((DirIdx + 1) / 2) * 30.f;
				const FVector Dir = BaseDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
				const FVector Probe = BodyLocation + Dir * R;
				FVector Found;
				if (ValidateWalkableSpot(Probe, Found))
				{
					OutLocation = Found;
					return true;
				}
			}
		}

		return false;
	}

	FName NormalizeAttackerTypeId(FName RawEnemyId)
	{
		const FString Id = RawEnemyId.ToString();
		if (Id.StartsWith(TEXT("runner"), ESearchCase::IgnoreCase)) { return FName(TEXT("runner")); }
		if (Id.StartsWith(TEXT("spitter"), ESearchCase::IgnoreCase)) { return FName(TEXT("spitter")); }
		if (Id.Contains(TEXT("shooter"), ESearchCase::IgnoreCase)) { return FName(TEXT("shooter")); }
		if (Id.Contains(TEXT("shepherd"), ESearchCase::IgnoreCase)) { return FName(TEXT("shepherd")); }
		if (Id.Contains(TEXT("porter"), ESearchCase::IgnoreCase)) { return FName(TEXT("porter")); }
		if (Id.Contains(TEXT("brood"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("brut"), ESearchCase::IgnoreCase))
		{
			return FName(TEXT("broodmother"));
		}
		return RawEnemyId.IsNone() ? FName(TEXT("default")) : RawEnemyId;
	}

	void ResolveAttackerNames(FName AttackerTypeId, FString& OutEn, FString& OutDe)
	{
		const FName Norm = NormalizeAttackerTypeId(AttackerTypeId);
		if (Norm == FName(TEXT("runner")))
		{
			OutEn = TEXT("Runner");
			OutDe = TEXT("Läufer");
			return;
		}
		if (Norm == FName(TEXT("spitter")))
		{
			OutEn = TEXT("Spitter");
			OutDe = TEXT("Spucker");
			return;
		}
		if (Norm == FName(TEXT("shooter")))
		{
			OutEn = TEXT("Shooter");
			OutDe = TEXT("Schütze");
			return;
		}
		if (Norm == FName(TEXT("shepherd")))
		{
			OutEn = TEXT("Shepherd");
			OutDe = TEXT("Hirte");
			return;
		}
		if (Norm == FName(TEXT("porter")))
		{
			OutEn = TEXT("The Porter");
			OutDe = TEXT("The Porter");
			return;
		}
		if (Norm == FName(TEXT("broodmother")))
		{
			OutEn = TEXT("Broodmother");
			OutDe = TEXT("Brutmutter");
			return;
		}
		OutEn = AttackerTypeId.IsNone() ? TEXT("Hostile") : AttackerTypeId.ToString();
		OutDe = AttackerTypeId.IsNone() ? TEXT("Gegner") : AttackerTypeId.ToString();
	}

	void ResolveAttackNames(FName AttackId, FString& OutEn, FString& OutDe)
	{
		const FString Id = AttackId.ToString();
		if (Id.Equals(TEXT("bite"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("bite"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Lunge Bite");
			OutDe = TEXT("Sprungbiss");
			return;
		}
		if (Id.Equals(TEXT("spit"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("acid"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Acid Spit");
			OutDe = TEXT("Säurebogen");
			return;
		}
		if (Id.Equals(TEXT("shot"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("rifle"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Aimed Shot");
			OutDe = TEXT("Gezielter Schuss");
			return;
		}
		if (Id.Equals(TEXT("staff"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("wave"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Staff Shockwave");
			OutDe = TEXT("Stabwelle");
			return;
		}
		if (Id.Equals(TEXT("slam"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("charge"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Gate Slam");
			OutDe = TEXT("Tor-Ansturm");
			return;
		}
		if (Id.Equals(TEXT("scream"), ESearchCase::IgnoreCase) || Id.Contains(TEXT("scream"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Brood Scream");
			OutDe = TEXT("Brutmutter-Schrei");
			return;
		}
		if (Id.Contains(TEXT("root"), ESearchCase::IgnoreCase))
		{
			OutEn = TEXT("Root Eruption");
			OutDe = TEXT("Wurzelausbruch");
			return;
		}
		OutEn = AttackId.IsNone() ? TEXT("Direct Hit") : AttackId.ToString();
		OutDe = AttackId.IsNone() ? TEXT("Direkter Treffer") : AttackId.ToString();
	}
}

// ============================================================================
// AOutpostRescueDrone
// ============================================================================

AOutpostRescueDrone::AOutpostRescueDrone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	bAlwaysRelevant = false;
	SetNetUpdateFrequency(30.f);
	// Shared I6b contract (jam/gegner ee92261): enemies and bosses ignore any actor carrying RescueDroneTag.
	Tags.AddUnique(OutpostEnemyRules::RescueDroneTag);
	// Never triggers world overlaps, never blocks enemies or players, never picks up loot.
	SetActorEnableCollision(false);

	DroneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneRoot"));
	DroneRoot->SetMobility(EComponentMobility::Movable);
	RootComponent = DroneRoot;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("DroneCameraArm"));
	CameraArm->SetupAttachment(DroneRoot);
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	CameraArm->TargetArmLength = 220.f;
	CameraArm->bDoCollisionTest = true;
	CameraArm->bUsePawnControlRotation = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("DroneCamera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(88.f);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneVisual"));
	VisualRoot->SetupAttachment(DroneRoot);
}

void AOutpostRescueDrone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostRescueDrone, OwningCharacter);
	DOREPLIFETIME(AOutpostRescueDrone, TargetBodyLocation);
	DOREPLIFETIME(AOutpostRescueDrone, BossEntranceLocation);
	DOREPLIFETIME(AOutpostRescueDrone, bAutopilotActive);
	DOREPLIFETIME(AOutpostRescueDrone, bWaitingAtBossEntrance);
	DOREPLIFETIME(AOutpostRescueDrone, bWithinSerumRange);
	DOREPLIFETIME(AOutpostRescueDrone, bUsingFallbackLanding);
	DOREPLIFETIME(AOutpostRescueDrone, SerumProgress);
}

void AOutpostRescueDrone::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildVisuals();
	}
}

void AOutpostRescueDrone::BuildVisuals()
{
	if (!TryAttachImportedRescueMesh())
	{
		BuildPlaceholderVisuals();
	}
	else
	{
		// Amber serum glow (strictly amber, never red) + golden body beacon pillar also enhance SK_Rescue.
		const FLinearColor Amber(0.910f, 0.659f, 0.220f, 1.f);
		AmberLight = NewObject<UPointLightComponent>(this);
		AmberLight->SetupAttachment(VisualRoot);
		AmberLight->SetRelativeLocation(FVector(-OutpostRescueRules::SerumHandoverRearOffsetCm, 0.f, 8.f));
		AmberLight->SetLightColor(Amber);
		AmberLight->SetIntensity(1800.f);
		AmberLight->SetAttenuationRadius(360.f);
		AmberLight->SetCastShadows(false);
		AmberLight->RegisterComponent();

		OutpostShapes::RequireAssets();
		BodyBeaconPillar = OutpostShapes::Add(this, DroneRoot, OutpostShapes::EShape::Cylinder, FVector::ZeroVector, FVector(34.f, 34.f, 1800.f), FLinearColor(0.988f, 0.788f, 0.369f));
		BodyBeaconPillar->SetCastShadow(false);
		UpdateBodyBeaconVisual();
	}
}

bool AOutpostRescueDrone::TryAttachImportedRescueMesh()
{
	USkeletalMesh* RescueMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Drone/SK_Rescue.SK_Rescue"));
	if (!RescueMesh)
	{
		return false;
	}
	ImportedMesh = NewObject<USkeletalMeshComponent>(this, TEXT("ImportedRescueMesh"));
	ImportedMesh->SetupAttachment(VisualRoot);
	ImportedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImportedMesh->SetSkeletalMesh(RescueMesh);
	ImportedMesh->RegisterComponent();

	AnimHover = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Drone/AS_Rescue_Hover.AS_Rescue_Hover"));
	AnimBank = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Drone/AS_Rescue_Bank.AS_Rescue_Bank"));
	AnimLand = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Drone/AS_Rescue_Land.AS_Rescue_Land"));
	AnimSerum = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Drone/AS_Rescue_Serum.AS_Rescue_Serum"));
	if (AnimHover)
	{
		CurrentAnim = AnimHover;
		ImportedMesh->PlayAnimation(AnimHover, true);
	}
	return true;
}

void AOutpostRescueDrone::UpdateImportedAnimation()
{
	if (!ImportedMesh)
	{
		return;
	}
	UAnimSequence* Desired = AnimHover;
	bool bLoop = true;
	if (SerumProgress > 0.01f && AnimSerum)
	{
		Desired = AnimSerum;
		bLoop = false;
	}
	else if (bWithinSerumRange && AnimLand)
	{
		Desired = AnimLand;
		bLoop = false;
	}
	else if ((FMath::Abs(InputSteerYaw) > 0.25f || bAutopilotActive) && AnimBank)
	{
		Desired = AnimBank;
		bLoop = true;
	}
	if (Desired && Desired != CurrentAnim)
	{
		CurrentAnim = Desired;
		ImportedMesh->PlayAnimation(Desired, bLoop);
	}
}

void AOutpostRescueDrone::BuildPlaceholderVisuals()
{
	OutpostShapes::RequireAssets();
	using namespace OutpostShapes;
	const FLinearColor Shell(0.24f, 0.25f, 0.23f);
	const FLinearColor Brass(0.62f, 0.44f, 0.14f);
	// Warm amber serum matching death_ui.json (strictly never red!)
	const FLinearColor Amber(0.910f, 0.659f, 0.220f, 1.f);

	Add(this, VisualRoot, EShape::Sphere, FVector::ZeroVector, FVector(52.f, 38.f, 26.f), Shell);
	Add(this, VisualRoot, EShape::Cube, FVector(22.f, -28.f, 6.f), FVector(28.f, 6.f, 6.f), Brass, FRotator(0.f, -35.f, 0.f));
	Add(this, VisualRoot, EShape::Cube, FVector(22.f, 28.f, 6.f), FVector(28.f, 6.f, 6.f), Brass, FRotator(0.f, 35.f, 0.f));
	Add(this, VisualRoot, EShape::Cube, FVector(-22.f, -28.f, 6.f), FVector(28.f, 6.f, 6.f), Brass, FRotator(0.f, 35.f, 0.f));
	Add(this, VisualRoot, EShape::Cube, FVector(-22.f, 28.f, 6.f), FVector(28.f, 6.f, 6.f), Brass, FRotator(0.f, -35.f, 0.f));

	// Rear amber serum canister aligned with Rescue.json (25.5 cm behind drone).
	AmberSerumTank = Add(this, VisualRoot, EShape::Cylinder, FVector(-OutpostRescueRules::SerumHandoverRearOffsetCm, 0.f, -8.f), FVector(12.f, 12.f, 22.f), Amber);

	AmberLight = NewObject<UPointLightComponent>(this);
	AmberLight->SetupAttachment(VisualRoot);
	AmberLight->SetRelativeLocation(FVector(-OutpostRescueRules::SerumHandoverRearOffsetCm, 0.f, -14.f));
	AmberLight->SetLightColor(Amber);
	AmberLight->SetIntensity(1800.f);
	AmberLight->SetAttenuationRadius(360.f);
	AmberLight->SetCastShadows(false);
	AmberLight->RegisterComponent();

	// Golden light pillar marking the downed body (purely visual, no collision).
	BodyBeaconPillar = Add(this, DroneRoot, EShape::Cylinder, FVector::ZeroVector, FVector(34.f, 34.f, 1800.f), FLinearColor(0.988f, 0.788f, 0.369f));
	BodyBeaconPillar->SetCastShadow(false);
	UpdateBodyBeaconVisual();
}

void AOutpostRescueDrone::UpdateBodyBeaconVisual()
{
	if (!BodyBeaconPillar)
	{
		return;
	}
	const AOutpostCharacter* OwnerChar = OwningCharacter.Get();
	const bool bShowForOwner = OwnerChar && OwnerChar->IsLocallyControlled();
	BodyBeaconPillar->SetVisibility(bShowForOwner);
	if (bShowForOwner)
	{
		BodyBeaconPillar->SetWorldLocation(TargetBodyLocation + FVector(0.f, 0.f, 820.f));
		BodyBeaconPillar->SetWorldRotation(FRotator::ZeroRotator);
	}
}

void AOutpostRescueDrone::InitializeForCharacter(
	AOutpostCharacter* InOwnerCharacter,
	const FVector& InStartLocation,
	const FVector& InTargetBodyLocation,
	bool bInWaitingAtBossEntrance,
	const FVector& InBossEntranceLocation)
{
	OwningCharacter = InOwnerCharacter;
	TargetBodyLocation = InTargetBodyLocation;
	bWaitingAtBossEntrance = bInWaitingAtBossEntrance;
	BossEntranceLocation = InBossEntranceLocation;
	bAutopilotActive = false;
	bHoldingSerum = false;
	SerumProgress = 0.f;
	bHasResolvedStandUpLocation = false;

	const FVector SpawnLoc = InStartLocation + FVector(0.f, 0.f, OutpostRescueRules::DroneCruiseClearanceZCm);
	const FVector AimTarget = bWaitingAtBossEntrance ? BossEntranceLocation : TargetBodyLocation;
	const FRotator InitialRot = (AimTarget - SpawnLoc).GetSafeNormal2D().IsNearlyZero()
		? FRotator::ZeroRotator
		: (AimTarget - SpawnLoc).GetSafeNormal2D().Rotation();
	SetActorLocationAndRotation(SpawnLoc, InitialRot, false, nullptr, ETeleportType::TeleportPhysics);
	SetOwner(InOwnerCharacter ? InOwnerCharacter->GetController() : nullptr);
	ForceNetUpdate();
}

void AOutpostRescueDrone::SetServerFlightInput(float Forward, float SteerYaw, float Vertical, bool bBoost)
{
	InputForward = FMath::Clamp(Forward, -1.f, 1.f);
	InputSteerYaw = FMath::Clamp(SteerYaw, -1.f, 1.f);
	InputVertical = FMath::Clamp(Vertical, -1.f, 1.f);
	bInputBoost = bBoost;
}

void AOutpostRescueDrone::SetServerAutopilot(bool bEnable)
{
	bAutopilotActive = bEnable;
	ForceNetUpdate();
}

void AOutpostRescueDrone::SetServerSerumHold(bool bHolding)
{
	bHoldingSerum = bHolding;
}

void AOutpostRescueDrone::SetWaitingAtBossEntrance(bool bWaiting, const FVector& InEntranceLocation)
{
	bWaitingAtBossEntrance = bWaiting;
	BossEntranceLocation = InEntranceLocation;
	if (bWaiting)
	{
		SerumProgress = 0.f;
		bWithinSerumRange = false;
	}
	ForceNetUpdate();
}

void AOutpostRescueDrone::UpdateTargetBodyLocation(const FVector& NewBodyLocation)
{
	if (FVector::DistSquared(TargetBodyLocation, NewBodyLocation) > FMath::Square(20.f))
	{
		TargetBodyLocation = NewBodyLocation;
		bHasResolvedStandUpLocation = false;
		ForceNetUpdate();
	}
}

float AOutpostRescueDrone::GetDistanceToBodyCm() const
{
	return static_cast<float>(FVector::Dist(GetActorLocation(), TargetBodyLocation));
}

void AOutpostRescueDrone::UpdateFlightMovement(float DeltaSeconds)
{
	const FVector CurrentLoc = GetActorLocation();
	FRotator CurrentRot = GetActorRotation();

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!bHasResolvedStandUpLocation || Now >= NextStandUpCheckTime)
	{
		NextStandUpCheckTime = Now + 0.35;
		FVector CandidateSpot = TargetBodyLocation;
		bool bFallback = false;
		if (OutpostRescueRules::ResolveSafeStandUpLocation(GetWorld(), OwningCharacter.Get(), TargetBodyLocation, CurrentLoc, CandidateSpot, bFallback))
		{
			ResolvedStandUpLocation = CandidateSpot;
			bUsingFallbackLanding = bFallback;
			bHasResolvedStandUpLocation = true;
		}
	}

	const FVector FlightGoal = bWaitingAtBossEntrance
		? (BossEntranceLocation + FVector(0.f, 0.f, OutpostRescueRules::DroneCruiseClearanceZCm))
		: ((bHasResolvedStandUpLocation ? ResolvedStandUpLocation : TargetBodyLocation) + FVector(0.f, 0.f, 110.f));

	FVector DesiredMove = FVector::ZeroVector;
	if (bAutopilotActive || bWaitingAtBossEntrance)
	{
		const FVector ToGoal = FlightGoal - CurrentLoc;
		const float Dist = static_cast<float>(ToGoal.Size());
		if (Dist > 35.f)
		{
			FVector SteerTarget = FlightGoal;
			if (Dist > 450.f)
			{
				if (UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), CurrentLoc, FlightGoal))
				{
					if (Path->IsValid() && Path->PathPoints.Num() >= 2)
					{
						SteerTarget = Path->PathPoints[1] + FVector(0.f, 0.f, OutpostRescueRules::DroneCruiseClearanceZCm);
					}
				}
			}
			const FVector Dir = (SteerTarget - CurrentLoc).GetSafeNormal();
			const float Speed = FMath::Min(OutpostRescueRules::DroneAutopilotSpeedCmPerSec, Dist / FMath::Max(0.05f, DeltaSeconds));
			DesiredMove = Dir * Speed * DeltaSeconds;
			const FVector FlatDir = Dir.GetSafeNormal2D();
			if (!FlatDir.IsNearlyZero())
			{
				CurrentRot = FMath::RInterpTo(CurrentRot, FlatDir.Rotation(), DeltaSeconds, 6.f);
			}
		}
	}
	else
	{
		CurrentRot.Yaw = FRotator::NormalizeAxis(CurrentRot.Yaw + InputSteerYaw * 140.f * DeltaSeconds);
		const float Speed = bInputBoost ? OutpostRescueRules::DroneBoostSpeedCmPerSec : OutpostRescueRules::DroneBaseSpeedCmPerSec;
		const FVector ForwardDir = FRotator(0.f, CurrentRot.Yaw, 0.f).Vector();
		const FVector TargetDir = (FlightGoal - CurrentLoc);
		const float AutoZ = FMath::Abs(InputVertical) > 0.05f
			? InputVertical
			: FMath::Clamp(static_cast<float>(TargetDir.Z) / 300.f, -0.55f, 0.55f);
		DesiredMove = (ForwardDir * InputForward + FVector(0.f, 0.f, AutoZ * 0.65f)) * Speed * DeltaSeconds;
	}

	if (!DesiredMove.IsNearlyZero())
	{
		FVector NewLoc = CurrentLoc + DesiredMove;
		if (UWorld* World = GetWorld())
		{
			FHitResult WallHit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostDroneMove), false, this);
			if (OwningCharacter.IsValid())
			{
				Params.AddIgnoredActor(OwningCharacter.Get());
			}
			const FCollisionShape DroneSphere = FCollisionShape::MakeSphere(32.f);
			if (World->SweepSingleByChannel(WallHit, CurrentLoc, NewLoc, FQuat::Identity, ECC_WorldStatic, DroneSphere, Params))
			{
				const FVector Slide = FVector::VectorPlaneProject(DesiredMove * (1.f - WallHit.Time), WallHit.ImpactNormal);
				NewLoc = WallHit.Location + WallHit.ImpactNormal * 2.f + Slide;
			}
		}
		SetActorLocationAndRotation(NewLoc, CurrentRot, false, nullptr, ETeleportType::None);
	}
	else
	{
		SetActorRotation(CurrentRot);
	}

	if (bWaitingAtBossEntrance)
	{
		bWithinSerumRange = false;
		return;
	}

	const FVector EffectiveAnchor = bHasResolvedStandUpLocation ? ResolvedStandUpLocation : TargetBodyLocation;
	const float DistToAnchor = static_cast<float>(FVector::Dist(GetActorLocation(), EffectiveAnchor));
	const float DistToBody = static_cast<float>(FVector::Dist(GetActorLocation(), TargetBodyLocation));

	// B8: Autopilot progress watchdog — if the drone stalls against a doorway/ledge, first climb above obstacles
	// and after 5 s without progress relocate cleanly to the resolved fallback landing spot so a player can NEVER get stuck!
	if (bAutopilotActive && !bWaitingAtBossEntrance && DistToAnchor > OutpostRescueRules::DirectSerumRangeCm)
	{
		if (AutopilotProgressAnchorDistCm < 0.f || DistToAnchor < AutopilotProgressAnchorDistCm - 50.f)
		{
			AutopilotProgressAnchorDistCm = DistToAnchor;
			AutopilotStuckSeconds = 0.f;
		}
		else
		{
			AutopilotStuckSeconds += DeltaSeconds;
			if (AutopilotStuckSeconds >= 2.5f && AutopilotStuckSeconds < 5.0f)
			{
				const FVector UnstickHop = GetActorLocation() + FVector(0.f, 0.f, 120.f * DeltaSeconds);
				SetActorLocation(UnstickHop, false, nullptr, ETeleportType::None);
			}
			else if (AutopilotStuckSeconds >= 5.0f)
			{
				const FVector SafeLandingHover = EffectiveAnchor + FVector(0.f, 0.f, 110.f);
				SetActorLocation(SafeLandingHover, false, nullptr, ETeleportType::TeleportPhysics);
				bUsingFallbackLanding = true;
				AutopilotStuckSeconds = 0.f;
				AutopilotProgressAnchorDistCm = 0.f;
			}
		}
	}
	else
	{
		AutopilotProgressAnchorDistCm = -1.f;
		AutopilotStuckSeconds = 0.f;
	}

	const float FinalDistToAnchor = static_cast<float>(FVector::Dist(GetActorLocation(), EffectiveAnchor));
	const float FinalDistToBody = static_cast<float>(FVector::Dist(GetActorLocation(), TargetBodyLocation));
	bWithinSerumRange = (FinalDistToBody <= OutpostRescueRules::DirectSerumRangeCm)
		|| (bUsingFallbackLanding && FinalDistToAnchor <= OutpostRescueRules::DirectSerumRangeCm && FinalDistToBody <= OutpostRescueRules::FallbackLandingMaxRadiusCm + 120.f);
}

void AOutpostRescueDrone::UpdateSerumProgress(float DeltaSeconds)
{
	if (bWaitingAtBossEntrance || !bWithinSerumRange || !bHoldingSerum)
	{
		SerumProgress = FMath::Max(0.f, SerumProgress - DeltaSeconds * 1.5f);
		return;
	}

	SerumProgress = FMath::Clamp(SerumProgress + DeltaSeconds / OutpostRescueRules::SerumHoldDurationSeconds, 0.f, 1.f);
	if (SerumProgress >= 1.f)
	{
		if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
		{
			// B6: Handle ResolveSafeStandUpLocation failure cleanly — NEVER stand up in mid-air or inside walls!
			FVector FinalSpot = FVector::ZeroVector;
			bool bUnusedFallback = false;
			const bool bFoundLocalSpot = OutpostRescueRules::ResolveSafeStandUpLocation(
				GetWorld(), OwningCharacter.Get(), TargetBodyLocation, GetActorLocation(), FinalSpot, bUnusedFallback);
			if (!bFoundLocalSpot)
			{
				FOutpostSafePointInfo SafePt;
				if (UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(OwningCharacter.Get(), SafePt))
				{
					FinalSpot = SafePt.Location;
				}
				else
				{
					FinalSpot = OutpostRescueRules::ResolveSafePointForLocation(GetWorld(), TargetBodyLocation, NAME_None).Location;
				}
			}
			RescueSub->CompleteReviveOnServer(OwningCharacter.Get(), FinalSpot, /*bUsedSerum=*/true);
		}
	}
}

void AOutpostRescueDrone::StepDrone(float DeltaSeconds)
{
	if (HasAuthority())
	{
		UpdateFlightMovement(DeltaSeconds);
		UpdateSerumProgress(DeltaSeconds);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateBodyBeaconVisual();
		UpdateImportedAnimation();
		if (VisualRoot)
		{
			const float Time = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
			VisualRoot->SetRelativeLocation(FVector(0.f, 0.f, FMath::Sin(Time * 4.2f) * 4.5f));
		}
	}
}

void AOutpostRescueDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepDrone(DeltaSeconds);
}

// ============================================================================
// UOutpostRescueSubsystem
// ============================================================================

UOutpostRescueSubsystem* UOutpostRescueSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostRescueSubsystem>() : nullptr;
}

void UOutpostRescueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ActiveRescues.Reset();
}

void UOutpostRescueSubsystem::Deinitialize()
{
	for (FActiveRescueRecord& Rec : ActiveRescues)
	{
		if (AOutpostRescueDrone* Drone = Rec.Drone.Get())
		{
			Drone->Destroy();
		}
	}
	ActiveRescues.Reset();
	Super::Deinitialize();
}

UOutpostRescueSubsystem::FActiveRescueRecord* UOutpostRescueSubsystem::FindRecord(const AOutpostCharacter* Character)
{
	if (!Character)
	{
		return nullptr;
	}
	return ActiveRescues.FindByPredicate([Character](const FActiveRescueRecord& Rec)
	{
		return Rec.Character.Get() == Character;
	});
}

bool UOutpostRescueSubsystem::FindActiveBossContainingPoint(const FVector& Point, AOutpostEnemy*& OutBossEnemy, FVector& OutEntranceSpot) const
{
	OutBossEnemy = nullptr;
	OutEntranceSpot = Point;
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// B10: Use the exact shared 3D boss arena test from UOutpostBossComponent::IsPointInsideBossArena (jam/gegner fc1417e).
	float BestDistSq3D = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->IsAlive())
		{
			continue;
		}
		UOutpostBossComponent* Boss = Enemy->GetBossComponent();
		if (!Boss || !Boss->IsActiveBoss() || Boss->IsFallingToDeath())
		{
			continue;
		}
		const FOutpostBossDef* Def = Boss->GetBossDef();
		if (!Def)
		{
			continue;
		}
		if (UOutpostBossComponent::IsPointInsideBossArena(*Def, Point))
		{
			const FVector Center = Def->GetArenaCenter();
			const float DistSq3D = FVector::DistSquared(Center, Point);
			if (DistSq3D < BestDistSq3D)
			{
				BestDistSq3D = DistSq3D;
				OutBossEnemy = Enemy;
				// Finding 9: Always use the boss's fixed, verified entrance location rather than extrapolating
				// from the player's death position (prevents landing on the wrong side when dying behind the boss).
				OutEntranceSpot = OutpostRescueRules::ResolveFixedBossEntrance(*Def);
			}
		}
	}
	return OutBossEnemy != nullptr;
}

bool UOutpostRescueSubsystem::DoesRescueRecordBelongToBossArena(
	const FActiveRescueRecord& Rec,
	const AOutpostEnemy* TargetBoss,
	const FOutpostBossDef* TargetBossDef,
	const FVector& TargetArenaCenter)
{
	if (Rec.BossEnemy.IsValid() && TargetBoss)
	{
		return Rec.BossEnemy.Get() == TargetBoss;
	}
	if (TargetBossDef)
	{
		return UOutpostBossComponent::IsPointInsideBossArena(*TargetBossDef, Rec.BodyLocation);
	}
	if (!Rec.BossArenaCenter.IsNearlyZero() && !TargetArenaCenter.IsNearlyZero())
	{
		return FVector::DistSquared(Rec.BossArenaCenter, TargetArenaCenter) <= FMath::Square(150.f);
	}
	return false;
}

bool UOutpostRescueSubsystem::EvaluateBossEncounterWipe(
	AOutpostCharacter* DownedCharacter,
	bool& bOutInsideActiveBossArena,
	FVector& OutBossEntrance,
	AOutpostEnemy** OutBossEnemy,
	FVector* OutBossArenaCenter)
{
	bOutInsideActiveBossArena = false;
	OutBossEntrance = DownedCharacter ? DownedCharacter->GetActorLocation() : FVector::ZeroVector;
	if (OutBossEnemy) { *OutBossEnemy = nullptr; }
	if (OutBossArenaCenter) { *OutBossArenaCenter = FVector::ZeroVector; }
	UWorld* World = GetWorld();
	if (!World || !DownedCharacter)
	{
		return false;
	}

	AOutpostEnemy* BossEnemy = nullptr;
	if (!FindActiveBossContainingPoint(DownedCharacter->GetActorLocation(), BossEnemy, OutBossEntrance) || !BossEnemy)
	{
		return false;
	}
	bOutInsideActiveBossArena = true;

	UOutpostBossComponent* BossComp = BossEnemy->GetBossComponent();
	const FOutpostBossDef* BossDef = BossComp ? BossComp->GetBossDef() : nullptr;
	if (!BossComp || !BossDef)
	{
		return false;
	}
	const FVector ThisArenaCenter = BossDef->GetArenaCenter();
	if (OutBossEnemy) { *OutBossEnemy = BossEnemy; }
	if (OutBossArenaCenter) { *OutBossArenaCenter = ThisArenaCenter; }

	int32 LivingInArena = 0;
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		const AOutpostCharacter* Player = *It;
		if (!Player || !Player->IsAlive() || OutpostEnemyRules::HasDownedTag(Player->Tags))
		{
			continue;
		}
		// B10: Same 3D boss arena test as UOutpostBossComponent::IsPointInsideBossArena.
		if (UOutpostBossComponent::IsPointInsideBossArena(*BossDef, Player->GetActorLocation()))
		{
			LivingInArena++;
		}
	}

	// Solo or everyone in THIS boss arena is downed -> defer the boss reset until ServerTickRescues (A1: never mutate
	// ActiveAttacks mid-evaluation) and stand only players from THIS arena up at its fixed entrance (never pull another group!).
	if (LivingInArena == 0)
	{
		const bool bAlreadyQueued = PendingBossResets.ContainsByPredicate([BossEnemy](const FPendingBossReset& Item)
		{
			return Item.BossEnemy.Get() == BossEnemy;
		});
		if (!bAlreadyQueued)
		{
			FPendingBossReset ResetReq;
			ResetReq.BossEnemy = BossEnemy;
			ResetReq.ArenaCenter = ThisArenaCenter;
			ResetReq.SafeEntranceLocation = OutBossEntrance;
			PendingBossResets.Add(ResetReq);
		}
		for (FActiveRescueRecord& Rec : ActiveRescues)
		{
			if (Rec.bInsideActiveBossArena && DoesRescueRecordBelongToBossArena(Rec, BossEnemy, BossDef, ThisArenaCenter))
			{
				Rec.bSquadWipedAtBoss = true;
				Rec.bPendingBossWipeRevive = true;
				if (AOutpostRescueDrone* Drone = Rec.Drone.Get())
				{
					Drone->SetWaitingAtBossEntrance(false, Rec.BossEntranceLocation);
				}
				SyncRepStateToCharacter(Rec);
			}
		}
		return true;
	}
	return false;
}

void UOutpostRescueSubsystem::FlushPendingBossResets()
{
	UWorld* World = GetWorld();
	if (!World || PendingBossResets.IsEmpty())
	{
		return;
	}
	TArray<FPendingBossReset> ResetsToRun = MoveTemp(PendingBossResets);
	PendingBossResets.Reset();

	for (const FPendingBossReset& Req : ResetsToRun)
	{
		const AOutpostEnemy* ReqBoss = Req.BossEnemy.Get();
		const UOutpostBossComponent* ReqBossComp = ReqBoss ? ReqBoss->GetBossComponent() : nullptr;
		const FOutpostBossDef* ReqBossDef = ReqBossComp ? ReqBossComp->GetBossDef() : nullptr;

		// HW1 Nachtrag P3: If the boss already died, entered CeilingFall, or is victory-locked
		// (e.g. simultaneous last-player death and boss kill), NEVER reset the boss or the quest —
		// only stand the downed players back up cleanly.
		const bool bBossDefeatedOrLocked =
			(ReqBoss && !ReqBoss->IsAlive())
			|| (ReqBossComp && (ReqBossComp->IsFallingToDeath() || ReqBossComp->IsVictoryLocked()));

		if (!bBossDefeatedOrLocked)
		{
			const int32 ResetCount = UOutpostBossComponent::NotifyAllPlayersDownedInBossArena(World, Req.ArenaCenter);
			if (ResetCount == 0)
			{
				if (AOutpostEnemy* BossEnemy = Req.BossEnemy.Get())
				{
					if (UOutpostBossComponent* BossComp = BossEnemy->GetBossComponent(); BossComp && BossComp->CanResetOnPlayerWipe())
					{
						BossComp->ResetBossEncounter();
					}
				}
			}

			// HW1 P4: Reset the quest state for THIS boss arena (adds, eggs, health triggers, K1 events)
			// strictly BEFORE standing up downed players, so quest reset never races against revive.
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
			{
				const FName BossTag = (ReqBossDef && !ReqBossDef->QuestTag.IsEmpty())
					? FName(*ReqBossDef->QuestTag)
					: (ReqBoss ? ReqBoss->GetQuestEnemyTag() : NAME_None);
				QuestSys->ResetBossEncounterForArena(BossTag, Req.ArenaCenter, /*bDestroyBossActor=*/false);
			}
		}

		// A3 + Finding 9 + Arena filter: Collect ONLY downed players belonging to THIS boss arena
		// (never pull downed players from a different group/arena!), then stand them up at this boss's fixed entrance!
		TArray<TPair<TWeakObjectPtr<AOutpostCharacter>, FVector>> PlayersToStandUp;
		for (const FActiveRescueRecord& Rec : ActiveRescues)
		{
			if ((Rec.bPendingBossWipeRevive || Rec.bInsideActiveBossArena || Rec.bSquadWipedAtBoss)
				&& Rec.Character.IsValid()
				&& DoesRescueRecordBelongToBossArena(Rec, ReqBoss, ReqBossDef, Req.ArenaCenter))
			{
				const FVector EntranceSpot = !Req.SafeEntranceLocation.IsNearlyZero() ? Req.SafeEntranceLocation : Rec.BossEntranceLocation;
				PlayersToStandUp.Emplace(Rec.Character, EntranceSpot);
			}
		}

		for (const TPair<TWeakObjectPtr<AOutpostCharacter>, FVector>& Pair : PlayersToStandUp)
		{
			AOutpostCharacter* Char = Pair.Key.Get();
			if (!Char || !Char->IsDowned())
			{
				continue;
			}
			FVector SafeStandSpot = Pair.Value;
			bool bUnusedFallback = false;
			if (!OutpostRescueRules::ResolveSafeStandUpLocation(World, Char, Pair.Value, Pair.Value, SafeStandSpot, bUnusedFallback))
			{
				if (const FActiveRescueRecord* Rec = FindRecord(Char))
				{
					SafeStandSpot = Rec->SafePoint.Location;
				}
			}
			CompleteReviveOnServer(Char, SafeStandSpot, /*bUsedSerum=*/false, FString());
		}
	}
}

void UOutpostRescueSubsystem::NotifyCharacterDowned(
	AOutpostCharacter* Character,
	const FOutpostDamageHitEntry& KillingHit,
	const TArray<FOutpostDamageHitEntry>& PriorHits)
{
	UWorld* World = GetWorld();
	if (!World || !Character || !Character->HasAuthority())
	{
		return;
	}

	CleanupForCharacter(Character);

	FName FloorZone = NAME_None;
	if (const UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		FloorZone = OutpostGraybox::FindComponentZone(Move->CurrentFloor.HitResult.GetComponent());
	}

	FActiveRescueRecord Rec;
	Rec.Character = Character;
	Rec.BodyLocation = Character->GetActorLocation();
	Rec.SafePoint = OutpostRescueRules::ResolveSafePointForLocation(World, Rec.BodyLocation, FloorZone);
	Rec.DownedAtTime = World->GetTimeSeconds();

	// Tag character as downed BEFORE evaluating boss wipe so jam/gegner's IsDownedPlayerState sees it immediately!
	Character->Tags.AddUnique(OutpostEnemyRules::DownedPlayerTag);
	Character->Tags.Remove(OutpostEnemyRules::SerumProtectedTag);

	bool bInBossArena = false;
	FVector BossEntrance = Rec.BodyLocation;
	AOutpostEnemy* MatchedBoss = nullptr;
	FVector MatchedArenaCenter = FVector::ZeroVector;
	const bool bBossReset = EvaluateBossEncounterWipe(Character, bInBossArena, BossEntrance, &MatchedBoss, &MatchedArenaCenter);
	Rec.bInsideActiveBossArena = bInBossArena && !bBossReset;
	Rec.bSquadWipedAtBoss = bBossReset;
	Rec.bPendingBossWipeRevive = bBossReset;
	Rec.BossEntranceLocation = BossEntrance;
	Rec.BossEnemy = MatchedBoss;
	Rec.BossArenaCenter = MatchedArenaCenter;

	FOutpostRescueRepState RepState;
	RepState.Phase = EOutpostDeathUiPhase::Downed;
	RepState.bWaitingAtBossEntrance = Rec.bInsideActiveBossArena;
	RepState.bSquadWipedAtBoss = bBossReset;
	RepState.BodyLocation = Rec.BodyLocation;
	RepState.SafePointLocation = Rec.SafePoint.Location;
	RepState.SafePointZone = Rec.SafePoint.ZoneId;
	RepState.SafePointNameEn = Rec.SafePoint.DisplayNameEn;
	RepState.SafePointNameDe = Rec.SafePoint.DisplayNameDe;
	RepState.KillingAttackerTypeId = OutpostRescueRules::NormalizeAttackerTypeId(KillingHit.AttackerTypeId);
	RepState.KillingAttackId = KillingHit.AttackId;
	RepState.KillingDamage = KillingHit.DamageAmount;

	const int32 PriorStart = FMath::Max(0, PriorHits.Num() - 2);
	for (int32 i = PriorStart; i < PriorHits.Num(); ++i)
	{
		RepState.PriorAttackerTypeIds.Add(OutpostRescueRules::NormalizeAttackerTypeId(PriorHits[i].AttackerTypeId));
		RepState.PriorAttackIds.Add(PriorHits[i].AttackId);
		RepState.PriorDamages.Add(PriorHits[i].DamageAmount);
		RepState.PriorSecondsBeforeDeath.Add(PriorHits[i].SecondsBeforeDeath);
	}
	Character->ApplyServerRescueState(RepState);

	ActiveRescues.Add(MoveTemp(Rec));
	RescuePhaseChangedEvent.Broadcast(Character, EOutpostDeathUiPhase::Downed);
}

bool UOutpostRescueSubsystem::RequestSendDroneForCharacter(AOutpostCharacter* Character)
{
	if (!Character || !Character->HasAuthority() || !Character->IsDowned())
	{
		return false;
	}
	FActiveRescueRecord* Rec = FindRecord(Character);
	if (!Rec)
	{
		return false;
	}
	if (!Rec->bDroneSpawned)
	{
		SpawnDroneForRecord(*Rec);
	}
	return Rec->Drone.IsValid();
}

void UOutpostRescueSubsystem::SpawnDroneForRecord(FActiveRescueRecord& Rec)
{
	UWorld* World = GetWorld();
	AOutpostCharacter* Char = Rec.Character.Get();
	if (!World || !Char || Rec.bDroneSpawned)
	{
		return;
	}
	Rec.bDroneSpawned = true;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostRescueDrone* Drone = World->SpawnActor<AOutpostRescueDrone>(Rec.SafePoint.Location, FRotator::ZeroRotator, Params);
	if (Drone)
	{
		Drone->InitializeForCharacter(Char, Rec.SafePoint.Location, Rec.BodyLocation, Rec.bInsideActiveBossArena, Rec.BossEntranceLocation);
		Rec.Drone = Drone;
		SyncRepStateToCharacter(Rec);
		RescuePhaseChangedEvent.Broadcast(Char, EOutpostDeathUiPhase::DroneFlight);
	}
}

void UOutpostRescueSubsystem::TickCompanionAutoRevives(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || ActiveRescues.IsEmpty())
	{
		return;
	}
	// A4: Snapshot helper->target pairs BEFORE invoking ServerTickAllyRevive (which can complete a revive and remove from ActiveRescues).
	struct FCompanionReviveStep
	{
		TWeakObjectPtr<AOutpostNpc> Npc;
		FString NpcName;
		TWeakObjectPtr<AOutpostCharacter> Downed;
	};
	TArray<FCompanionReviveStep> Steps;
	for (const FActiveRescueRecord& Rec : ActiveRescues)
	{
		AOutpostCharacter* Downed = Rec.Character.Get();
		if (!Downed || !Downed->IsDowned())
		{
			continue;
		}
		for (TActorIterator<AOutpostNpc> It(World); It; ++It)
		{
			AOutpostNpc* Npc = *It;
			if (!Npc || !Npc->IsAlive())
			{
				continue;
			}
			if (FVector::Dist(Npc->GetActorLocation(), Downed->GetActorLocation()) <= OutpostRescueRules::AllyReviveRangeCm)
			{
				Steps.Add({ Npc, Npc->GetNpcId().ToString(), Downed });
				break;
			}
		}
	}

	for (const FCompanionReviveStep& Step : Steps)
	{
		if (AOutpostNpc* Npc = Step.Npc.Get())
		{
			if (AOutpostCharacter* Downed = Step.Downed.Get(); Downed && Downed->IsDowned())
			{
				ServerTickAllyRevive(Npc, Step.NpcName, Downed);
			}
		}
	}
}

bool UOutpostRescueSubsystem::ServerTickAllyRevive(
	AActor* HelperActor,
	const FString& HelperName,
	AOutpostCharacter* DownedTarget)
{
	UWorld* World = GetWorld();
	if (!World || !HelperActor || !DownedTarget || !DownedTarget->HasAuthority() || !DownedTarget->IsDowned())
	{
		return false;
	}
	if (HelperActor == DownedTarget)
	{
		return false;
	}
	if (const AOutpostCharacter* HelperChar = Cast<AOutpostCharacter>(HelperActor); HelperChar && !HelperChar->IsAlive())
	{
		return false;
	}
	if (FVector::Dist(HelperActor->GetActorLocation(), DownedTarget->GetActorLocation()) > OutpostRescueRules::AllyReviveRangeCm + 40.f)
	{
		return false;
	}

	FActiveRescueRecord* Rec = FindRecord(DownedTarget);
	if (!Rec)
	{
		return false;
	}

	// B9: Advance revive duration strictly by authoritative server clock (never trust client-sent DeltaSeconds / immune to RPC spam!).
	const double ServerNow = World->GetTimeSeconds();
	double ServerDelta = 0.0;
	if (Rec->LastAllyTickTime > -50.0 && ServerNow > Rec->LastAllyTickTime && (ServerNow - Rec->LastAllyTickTime) < 0.35)
	{
		ServerDelta = FMath::Min(ServerNow - Rec->LastAllyTickTime, 0.25);
	}
	Rec->LastAllyTickTime = ServerNow;
	Rec->ActiveAllyName = HelperName;
	Rec->AllyReviveSeconds += static_cast<float>(ServerDelta);

	if (Rec->AllyReviveSeconds >= OutpostRescueRules::AllyReviveDurationSeconds)
	{
		// B6: Handle ResolveSafeStandUpLocation failure cleanly (never stand up in mid-air or inside walls!).
		FVector StandUpSpot = FVector::ZeroVector;
		bool bUnusedFallback = false;
		if (!OutpostRescueRules::ResolveSafeStandUpLocation(World, DownedTarget, Rec->BodyLocation, HelperActor->GetActorLocation(), StandUpSpot, bUnusedFallback))
		{
			StandUpSpot = Rec->SafePoint.Location;
		}
		CompleteReviveOnServer(DownedTarget, StandUpSpot, /*bUsedSerum=*/false, HelperName);
		return true;
	}

	SyncRepStateToCharacter(*Rec);
	return true;
}

void UOutpostRescueSubsystem::CompleteReviveOnServer(
	AOutpostCharacter* Character,
	const FVector& StandUpLocation,
	bool bUsedSerum,
	const FString& RevivedByAllyName)
{
	if (!Character || !Character->HasAuthority())
	{
		return;
	}
	if (FActiveRescueRecord* Rec = FindRecord(Character))
	{
		if (AOutpostRescueDrone* Drone = Rec->Drone.Get())
		{
			Drone->Destroy();
		}
		ActiveRescues.RemoveAll([Character](const FActiveRescueRecord& Entry)
		{
			return Entry.Character.Get() == Character;
		});
	}

	Character->CompleteReviveAtLocation(
		StandUpLocation,
		OutpostRescueRules::ReviveHealthFraction,
		OutpostRescueRules::ReviveProtectionSeconds,
		bUsedSerum,
		RevivedByAllyName);
	RescuePhaseChangedEvent.Broadcast(Character, EOutpostDeathUiPhase::RevivedProtection);

	// HW1 P10: R-01 ("Up. The rifle's still working.") — rate-limited by dialog.json 60s callout cooldown and suppressed during quest lines.
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(Character))
	{
		const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Character);
		Dialog->TriggerDialogForPlayer(PlayerKey, TEXT("Dialog.Callout.Revived"));
	}
}

void UOutpostRescueSubsystem::CleanupForCharacter(AOutpostCharacter* Character)
{
	if (!Character)
	{
		return;
	}
	for (FActiveRescueRecord& Rec : ActiveRescues)
	{
		if (Rec.Character.Get() == Character)
		{
			if (AOutpostRescueDrone* Drone = Rec.Drone.Get())
			{
				Drone->Destroy();
			}
		}
	}
	ActiveRescues.RemoveAll([Character](const FActiveRescueRecord& Rec)
	{
		return Rec.Character.Get() == Character || !Rec.Character.IsValid();
	});
}

void UOutpostRescueSubsystem::SyncRepStateToCharacter(const FActiveRescueRecord& Rec)
{
	AOutpostCharacter* Char = Rec.Character.Get();
	if (!Char)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const bool bAllyActive = (Now - Rec.LastAllyTickTime) < 0.35 && Rec.AllyReviveSeconds > 0.f;

	FOutpostRescueRepState Rep = Char->GetRescueRepState();
	Rep.ActiveDrone = Rec.Drone.Get();
	Rep.BodyLocation = Rec.BodyLocation;
	Rep.SafePointLocation = Rec.SafePoint.Location;
	Rep.SafePointZone = Rec.SafePoint.ZoneId;
	Rep.SafePointNameEn = Rec.SafePoint.DisplayNameEn;
	Rep.SafePointNameDe = Rec.SafePoint.DisplayNameDe;
	Rep.bWaitingAtBossEntrance = Rec.bInsideActiveBossArena;
	Rep.bSquadWipedAtBoss = Rec.bSquadWipedAtBoss;
	Rep.bAllyComingToRevive = bAllyActive;
	Rep.AllyName = bAllyActive ? Rec.ActiveAllyName : FString();
	Rep.AllyReviveProgress = bAllyActive ? FMath::Clamp(Rec.AllyReviveSeconds / OutpostRescueRules::AllyReviveDurationSeconds, 0.f, 1.f) : 0.f;

	if (const AOutpostRescueDrone* Drone = Rec.Drone.Get())
	{
		Rep.bAutopilotActive = Drone->IsAutopilotActive();
		Rep.bDroneInSerumRange = Drone->IsWithinSerumRange() && !Rec.bInsideActiveBossArena;
		Rep.bLandingOffsetActive = Drone->IsUsingFallbackLanding();
		Rep.SerumHoldProgress = Drone->GetSerumProgress();
		Rep.SerumInjectProgress = Drone->GetSerumProgress();
	}
	else
	{
		Rep.bAutopilotActive = false;
		Rep.bDroneInSerumRange = false;
		Rep.bLandingOffsetActive = false;
		Rep.SerumHoldProgress = 0.f;
		Rep.SerumInjectProgress = 0.f;
	}

	if (Rep.SerumHoldProgress > 0.01f)
	{
		Rep.Phase = EOutpostDeathUiPhase::SerumInject;
	}
	else if (Rec.bDroneSpawned && Rec.Drone.IsValid())
	{
		Rep.Phase = EOutpostDeathUiPhase::DroneFlight;
	}
	else
	{
		Rep.Phase = EOutpostDeathUiPhase::Downed;
	}

	Char->ApplyServerRescueState(Rep);
}

void UOutpostRescueSubsystem::ServerTickRescues(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A1 & A3: Execute deferred boss encounter resets and safe-entrance stand-ups outside any attack evaluation loop.
	FlushPendingBossResets();

	if (ActiveRescues.IsEmpty())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	ActiveRescues.RemoveAll([](const FActiveRescueRecord& Rec)
	{
		return !Rec.Character.IsValid() || !Rec.Character->IsDowned();
	});

	// A4: Iterate over a snapshot of downed characters so record removal can NEVER invalidate iterators or references.
	TArray<TWeakObjectPtr<AOutpostCharacter>> DownedSnapshot;
	DownedSnapshot.Reserve(ActiveRescues.Num());
	for (const FActiveRescueRecord& Rec : ActiveRescues)
	{
		DownedSnapshot.Add(Rec.Character);
	}

	for (const TWeakObjectPtr<AOutpostCharacter>& WeakChar : DownedSnapshot)
	{
		AOutpostCharacter* Char = WeakChar.Get();
		FActiveRescueRecord* Rec = FindRecord(Char);
		if (!Char || !Rec)
		{
			continue;
		}

		// B5: Continuously track live body location (falling off ladder, moving lift, opening hatch, collapsing floor).
		const FVector LiveBodyLoc = Char->GetActorLocation();
		if (FVector::DistSquared(Rec->BodyLocation, LiveBodyLoc) > FMath::Square(5.f))
		{
			Rec->BodyLocation = LiveBodyLoc;
			if (AOutpostRescueDrone* LiveDrone = Rec->Drone.Get())
			{
				LiveDrone->UpdateTargetBodyLocation(LiveBodyLoc);
			}
		}

		// B8: If an active drone was unexpectedly lost/destroyed while the player is still downed, respawn it cleanly!
		if (Rec->bDroneSpawned && !Rec->Drone.IsValid())
		{
			Rec->bDroneSpawned = false;
			SpawnDroneForRecord(*Rec);
		}

		// If waiting at a boss entrance, check if the boss died OR all remaining players dropped (wipe reset).
		if (Rec->bInsideActiveBossArena)
		{
			AOutpostEnemy* BossEnemy = nullptr;
			FVector UnusedEntrance;
			if (!FindActiveBossContainingPoint(Rec->BodyLocation, BossEnemy, UnusedEntrance))
			{
				Rec->bInsideActiveBossArena = false;
				Rec->BossEnemy.Reset();
				Rec->BossArenaCenter = FVector::ZeroVector;
				if (AOutpostRescueDrone* Drone = Rec->Drone.Get())
				{
					Drone->SetWaitingAtBossEntrance(false, Rec->BossEntranceLocation);
				}
			}
			else
			{
				bool bStillInArena = false;
				AOutpostEnemy* MatchedBoss = nullptr;
				FVector MatchedArenaCenter = FVector::ZeroVector;
				EvaluateBossEncounterWipe(Char, bStillInArena, Rec->BossEntranceLocation, &MatchedBoss, &MatchedArenaCenter);
				if (MatchedBoss)
				{
					Rec->BossEnemy = MatchedBoss;
					Rec->BossArenaCenter = MatchedArenaCenter;
				}
			}
		}

		if (Rec->AllyReviveSeconds > 0.f && (Now - Rec->LastAllyTickTime) > 0.35)
		{
			Rec->AllyReviveSeconds = FMath::Max(0.f, Rec->AllyReviveSeconds - DeltaSeconds * 2.f);
		}

		SyncRepStateToCharacter(*Rec);
	}

	// Flush any boss wipes triggered during the boss-entrance check above.
	FlushPendingBossResets();

	TickCompanionAutoRevives(DeltaSeconds);
}

bool UOutpostRescueSubsystem::BuildDeathUiStateForPlayer(
	const AOutpostCharacter* Character,
	const APlayerController* LocalController,
	FOutpostDeathUiState& OutState)
{
	OutState = FOutpostDeathUiState();
	if (!Character)
	{
		return false;
	}
	const FOutpostRescueRepState& Rep = Character->GetRescueRepState();
	const float ProtectionRemaining = Character->GetSpawnProtectionRemaining();

	if (!Character->IsDowned())
	{
		if (ProtectionRemaining > 0.01f)
		{
			OutState.Phase = EOutpostDeathUiPhase::RevivedProtection;
			OutState.ProtectionSecondsRemaining = ProtectionRemaining;
			OutState.RevivedByAllyName = Rep.RevivedByAllyName;
			return true;
		}
		OutState.Phase = EOutpostDeathUiPhase::None;
		return true;
	}

	OutState.Phase = Rep.Phase;
	OutState.SafePointNameEn = Rep.SafePointNameEn;
	OutState.SafePointNameDe = Rep.SafePointNameDe;
	OutState.bDroneInSerumRange = Rep.bDroneInSerumRange;
	OutState.bLandingOffsetActive = Rep.bLandingOffsetActive;
	OutState.bAutopilotActive = Rep.bAutopilotActive;
	OutState.SerumHoldProgress = Rep.SerumHoldProgress;
	OutState.SerumInjectProgress = Rep.SerumInjectProgress;
	OutState.bAllyComingToRevive = Rep.bAllyComingToRevive;
	OutState.AllyName = Rep.AllyName;
	OutState.AllyReviveProgress = Rep.AllyReviveProgress;
	OutState.bWaitingAtBossEntrance = Rep.bWaitingAtBossEntrance;
	OutState.bSquadWipedAtBoss = Rep.bSquadWipedAtBoss;

	if (const AOutpostRescueDrone* Drone = Rep.ActiveDrone.Get())
	{
		OutState.DistanceToBodyMeters = Drone->GetDistanceToBodyCm() / 100.f;
	}
	else
	{
		OutState.DistanceToBodyMeters = static_cast<float>(FVector::Dist(Rep.SafePointLocation, Rep.BodyLocation)) / 100.f;
	}

	// Project downed body world position into normalized 0..1 screen coordinates for the 3D body distance marker.
	if (LocalController)
	{
		FVector2D ScreenPos = FVector2D::ZeroVector;
		int32 ViewW = 0;
		int32 ViewH = 0;
		LocalController->GetViewportSize(ViewW, ViewH);
		if (ViewW > 0 && ViewH > 0 && LocalController->ProjectWorldLocationToScreen(Rep.BodyLocation + FVector(0.f, 0.f, 120.f), ScreenPos, true))
		{
			OutState.bHasBodyScreenPos = true;
			OutState.BodyScreenPosNorm = FVector2f(
				FMath::Clamp(static_cast<float>(ScreenPos.X / static_cast<double>(ViewW)), 0.05f, 0.95f),
				FMath::Clamp(static_cast<float>(ScreenPos.Y / static_cast<double>(ViewH)), 0.08f, 0.90f));
		}
	}

	OutState.KillingHit.AttackerTypeId = Rep.KillingAttackerTypeId;
	OutpostRescueRules::ResolveAttackerNames(Rep.KillingAttackerTypeId, OutState.KillingHit.AttackerNameEn, OutState.KillingHit.AttackerNameDe);
	OutState.KillingHit.AttackId = Rep.KillingAttackId;
	OutpostRescueRules::ResolveAttackNames(Rep.KillingAttackId, OutState.KillingHit.AttackNameEn, OutState.KillingHit.AttackNameDe);
	OutState.KillingHit.DamageAmount = Rep.KillingDamage;

	const int32 PriorCount = FMath::Min(2, Rep.PriorAttackerTypeIds.Num());
	for (int32 i = 0; i < PriorCount; ++i)
	{
		FOutpostDamageHitEntry Entry;
		Entry.AttackerTypeId = Rep.PriorAttackerTypeIds[i];
		OutpostRescueRules::ResolveAttackerNames(Entry.AttackerTypeId, Entry.AttackerNameEn, Entry.AttackerNameDe);
		Entry.AttackId = Rep.PriorAttackIds.IsValidIndex(i) ? Rep.PriorAttackIds[i] : NAME_None;
		OutpostRescueRules::ResolveAttackNames(Entry.AttackId, Entry.AttackNameEn, Entry.AttackNameDe);
		Entry.DamageAmount = Rep.PriorDamages.IsValidIndex(i) ? Rep.PriorDamages[i] : 0.f;
		Entry.SecondsBeforeDeath = Rep.PriorSecondsBeforeDeath.IsValidIndex(i) ? Rep.PriorSecondsBeforeDeath[i] : 0.f;
		OutState.PriorHits.Add(MoveTemp(Entry));
	}

	return true;
}

bool UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(
	const AOutpostCharacter* Character,
	FOutpostSafePointInfo& OutSafePoint)
{
	if (!Character || !Character->IsDowned())
	{
		return false;
	}
	const FOutpostRescueRepState& Rep = Character->GetRescueRepState();
	OutSafePoint = OutpostRescueRules::ResolveSafePointForLocation(Character->GetWorld(), Rep.BodyLocation, Rep.SafePointZone);
	if (!Rep.SafePointLocation.IsNearlyZero())
	{
		OutSafePoint.Location = Rep.SafePointLocation;
	}
	if (!Rep.SafePointZone.IsNone())
	{
		OutSafePoint.ZoneId = Rep.SafePointZone;
	}
	return true;
}
