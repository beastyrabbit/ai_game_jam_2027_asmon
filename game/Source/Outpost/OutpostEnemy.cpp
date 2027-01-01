#include "OutpostEnemy.h"

#include "AI/NavigationSystemBase.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAttack.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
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
		TArray<AOutpostCharacter*> LivingPlayers;
		TMap<FIntPoint, TArray<AOutpostEnemy*>> EnemyGrid;
		int32 RepathsThisTick = 0;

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
			World = InWorld;
			Frame = GFrameCounter;
			WorldTime = Now;
			RepathsThisTick = 0;
			LivingPlayers.Reset();
			EnemyGrid.Reset();

			for (TActorIterator<AOutpostCharacter> It(InWorld); It; ++It)
			{
				if (It->IsAlive())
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
			}
		}
	};

	FOutpostEnemyFrameCache& GetEnemyFrameCache(UWorld* World)
	{
		static FOutpostEnemyFrameCache Cache;
		Cache.RefreshIfNeeded(World);
		return Cache;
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
	if (State.bDead)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

void AOutpostEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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
	check(Parts.Num() == PartCount);
}

bool AOutpostEnemy::IsWeakspot(int32 Part) const
{
	if (Part == HeadPart)
	{
		return true;
	}
	return Part == AccessoryPart && Def().HasWeakspotAccessory && IsAccessoryIntact();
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

	// Default beetle layout: hide optional accessory and gear parts.
	Parts[AccessoryPart].Mesh->SetVisibility(false);
	Parts[AccessoryPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts[GearPart].Mesh->SetVisibility(false);
	Parts[GearPart].Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (D.VisualStyle.Equals(TEXT("spitter"), ESearchCase::IgnoreCase))
	{
		// Low wide acid bug with large glowing dorsal acid sac weakspot.
		SetPart(BodyPart, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -6.f), FVector(1.15f, 0.90f, 0.56f)), true, true);
		SetPart(HeadPart, FTransform(FRotator::ZeroRotator, FVector(68.f, 0.f, 6.f), FVector(0.56f, 0.58f, 0.36f)), true, true);
		SetPart(AccessoryPart, FTransform(FRotator(-12.f, 0.f, 0.f), FVector(-26.f, 0.f, 44.f), FVector(0.86f, 0.72f, 0.62f)), true, true);
		OutpostShapes::SetColor(Parts[AccessoryPart].Mesh, Accent);
	}
	else if (D.VisualStyle.Equals(TEXT("beetle_spores"), ESearchCase::IgnoreCase))
	{
		// Distinct data-only 5th form: elevated armored carapace with broad glowing spore cluster.
		SetPart(BodyPart, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 6.f), FVector(1.38f, 0.95f, 0.74f)), true, true);
		SetPart(FirstPlate + 2, FTransform(FRotator(10.f, 0.f, 0.f), FVector(-12.f, 0.f, 38.f), FVector(1.10f, 0.86f, 0.42f)), true, true);
		SetPart(AccessoryPart, FTransform(FRotator::ZeroRotator, FVector(-10.f, 0.f, 66.f), FVector(0.68f, 0.88f, 0.54f)), true, true);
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
}

void AOutpostEnemy::ResetParts()
{
	const FOutpostEnemyDef& D = Def();
	Visual->SetRelativeScale3D(FVector(GetEffectiveScale()));
	Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Flinch = FVector::ZeroVector;
	Windup = 0.f;
	PredictedHealth = State.Health;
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
	ConfigureVisualSilhouette();
}

int32 AOutpostEnemy::FindPart(const UPrimitiveComponent* Component) const
{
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
	SetClaimedTarget(nullptr);
	DamageByPlayerAndWeapon.Reset();
	LastBiteTime = -100.0;
	const FOutpostEnemyState Old = State;
	State.Generation++;
	State.HealRevision = 0;
	bAlerted = false;
	State.DefIndex = DefIndex;
	State.bDead = false;
	State.bInvulnerable = false;
	State.bAwake = false;
	State.BrokenParts = 0;
	State.ScaleOverride = 0.f;
	State.Health = UOutpostData::Get(this).Enemies()[DefIndex].Health;
	QuestEnemyTag = NAME_None;
	SoulValue = 0;
	bLastHitByNpc = false;
	bHasWaveGoal = false;
	WaveGoal = FVector::ZeroVector;
	OverrideMaxHealth = 0.f;
	OverrideSpeed = 0.f;
	OverrideAttackDamage = 0.f;
	OverrideAttackRange = 0.f;
	QuestDamageContributors.Reset();
	for (int32 i = 0; i < PartCount; ++i)
	{
		PartHealth[i] = (i >= FirstLeg && i < AccessoryPart) ? 45.f : 20.f;
	}
	PartHealth[AccessoryPart] = Def().HasWeakspotAccessory ? FMath::Max(10.f, Def().AccessoryHealth) : 0.f;
	PartHealth[GearPart] = 0.f;
	LastTriggeredAttackId = 0;
	const float Scale = Def().Scale;
	GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
	GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
	GetCharacterMovement()->MaxWalkSpeed = Def().Speed;
	SetActorLocation(Location + FVector(0, 0, 60.f * Scale + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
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
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::SetHomeLocation(const FVector& InHomeLocation)
{
	HomeLocation = InHomeLocation;
	ResetProgressTracker();
}

void AOutpostEnemy::ApplyStatOverrides(float InHealth, float InScale, float InSpeed, float InAttackDamage, float InAttackRange)
{
	const FOutpostEnemyState Old = State;
	if (InHealth > 0.f)
	{
		OverrideMaxHealth = InHealth;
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
	PredictedHealth = State.Health;
	OnRep_State(Old);
	ForceNetUpdate();
}

void AOutpostEnemy::RecordDamageContributor(AOutpostCharacter* Contributor)
{
	if (!HasAuthority() || !Contributor)
	{
		return;
	}
	bLastHitByNpc = false;
	QuestDamageContributors.AddUnique(Contributor);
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

bool AOutpostEnemy::IsReusable() const
{
	return State.bDead && GetWorld()->GetTimeSeconds() - DeadSince > Def().CorpseSeconds;
}

bool AOutpostEnemy::ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback, APawn* Attacker, int64 WeaponInstanceId)
{
	if (State.bDead || State.bInvulnerable || Damage <= 0.f)
	{
		return false;
	}
	const FOutpostEnemyState Old = State;
	State.LastHitDirection = Direction;
	bAlerted = true;
	const float EffectiveDamage = FMath::Min(Damage, FMath::Max(0.f, State.Health));
	State.Health -= Damage;
	// Track ONLY accepted damage on vulnerable enemies, keyed per player and weapon instance ID.
	if (HasAuthority() && Attacker && EffectiveDamage > 0.f)
	{
		if (AOutpostCharacter* AttackerChar = Cast<AOutpostCharacter>(Attacker))
		{
			RecordDamageContributor(AttackerChar);
		}
		if (AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(Attacker))
		{
			bLastHitByNpc = false;
			PS->NotifyCombatActivity();
			DamageByPlayerAndWeapon.FindOrAdd(PS).FindOrAdd(WeaponInstanceId) += EffectiveDamage;
		}
	}

	if (Part >= FirstPlate && Part < PartCount && PartHealth[Part] > 0.f)
	{
		PartHealth[Part] -= Damage;
		if (PartHealth[Part] <= 0.f)
		{
			State.BrokenParts |= 1 << Part;
			if (Part >= FirstLeg && Part < AccessoryPart)
			{
				GetCharacterMovement()->MaxWalkSpeed *= 0.8f;
			}
		}
	}
	const double Now = GetWorld()->GetTimeSeconds();
	GetCharacterMovement()->AddImpulse(FVector(Direction.X, Direction.Y, 0) * Knockback / GetEffectiveScale(), true);
	StaggeredUntil = Now + (IsWeakspot(Part) ? 0.25 : 0.08);
	if (State.Health <= 0.f)
	{
		State.bDead = true;
		State.bInvulnerable = false;
		DeadSince = Now;
		LastBiteTime = -100.0;
		SetClaimedTarget(nullptr);
		PathPoints.Reset();
		if (HasAuthority())
		{
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
			{
				QuestSys->NotifyEnemyKilled(this, QuestDamageContributors);
			}

			// Grant FULL kill soul (using GetSoulValue() single source of truth) to EVERY participating player
			// on the weapon that dealt their highest damage, plus personal loot.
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
						float BestDamage = -1.f;
						for (const TPair<int64, float>& WeapEntry : PlayerEntry.Value)
						{
							if (WeapEntry.Value > BestDamage)
							{
								BestDamage = WeapEntry.Value;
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
	const bool bHealedReset = !bRespawned && State.HealRevision != Old.HealRevision;

	if (bRespawned)
	{
		const float Scale = GetEffectiveScale();
		GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
		GetCharacterMovement()->UpdateNavAgent(*GetCapsuleComponent());
		ResetParts();
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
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
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(PendingBiteTimer);
		}
	}

	const FVector Direction = State.LastHitDirection;
	const uint16 NewlyBroken = State.BrokenParts & ~((bRespawned || bHealedReset) ? 0 : Old.BrokenParts);
	for (int32 i = 0; i < PartCount; ++i)
	{
		if (NewlyBroken & (1 << i))
		{
			ThrowPart(i, Direction, 420.f);
			const FVector Location = Parts[i].Mesh->GetComponentLocation();
			OutpostShapes::Splash(GetWorld(), Location, Direction, Color(Def().FleshColor), 5, 9.f);
			UOutpostAudio::Play(this, TEXT("crack"), &Location, 0.7f, 0.15f);
		}
	}
	if (State.bDead && (!Old.bDead || bRespawned))
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		for (int32 i = 0; i < PartCount; ++i)
		{
			ThrowPart(i, Direction, i == BodyPart ? 300.f : FMath::FRandRange(180.f, 480.f));
		}
		OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), 16, 13.f);
	}
	else if (!State.bDead && bRespawned)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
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
	OutpostShapes::Splash(GetWorld(), Point, -Direction, Color(Def().FleshColor), IsWeakspot(Part) ? 6 : 3, IsWeakspot(Part) ? 9.f : 6.f);
	UStaticMeshComponent* PartMesh = Parts[Part].Mesh;
	if (PartMesh->IsSimulatingPhysics())
	{
		// Bodies on the ground keep reacting to shots.
		PartMesh->AddImpulseAtLocation(Direction * 260.f * PartMesh->GetMass(), Point);
		return false;
	}
	if (State.bInvulnerable)
	{
		return false;
	}
	Flinch = GetActorRotation().UnrotateVector(Direction) * (IsWeakspot(Part) ? 26.f : 15.f);
	const bool bWasAlive = PredictedHealth > 0.f;
	PredictedHealth -= Damage;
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
	WindupLength = Windup = Def().AttackWindup;
	if (!Target || !Target->IsLocallyControlled())
	{
		return;
	}
	TWeakObjectPtr<AOutpostCharacter> WeakTarget = Target;
	const uint8 Generation = State.Generation;
	const uint8 HealRev = State.HealRevision;
	GetWorldTimerManager().ClearTimer(PendingBiteTimer);
	GetWorldTimerManager().SetTimer(PendingBiteTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakTarget, Generation, HealRev]
	{
		AOutpostCharacter* Player = WeakTarget.Get();
		if (Player && IsAlive() && !IsInvulnerable()
			&& State.Generation == Generation && State.HealRevision == HealRev
			&& !Player->IsDodging()
			&& FVector::Dist(Player->GetActorLocation(), GetActorLocation()) <= GetEffectiveAttackRange()
			&& HasAttackLineOfSight(Player))
		{
			Player->ServerBitten(this);
		}
	}), WindupLength, false);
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
	DamageByPlayerAndWeapon.Reset();
	QuestDamageContributors.Reset();
	const FOutpostEnemyState Old = State;
	State.Health = GetMaxHealth();
	State.bInvulnerable = false;
	State.bAwake = false;
	State.BrokenParts = 0;
	State.HealRevision++;
	for (int32 i = 0; i < PartCount; ++i)
	{
		PartHealth[i] = (i >= FirstLeg && i < AccessoryPart) ? 45.f : 20.f;
	}
	PartHealth[AccessoryPart] = Def().HasWeakspotAccessory ? FMath::Max(10.f, Def().AccessoryHealth) : 0.f;
	PartHealth[GearPart] = 0.f;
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

	// Local spatial-grid separation: checks only the 3x3 neighborhood cells instead of all enemies.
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
				const FVector Away = CurrentLocation - Other->GetActorLocation();
				const float Distance = Away.Size2D();
				if (Distance > 1.f && Distance < 140.f && FMath::Abs(Away.Z) < 120.f)
				{
					Move += Away.GetSafeNormal2D() * (1.f - Distance / 140.f) * 0.9f;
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

void AOutpostEnemy::Think(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now < StaggeredUntil)
	{
		ResetProgressTracker();
		return;
	}
	if (BrainState == EOutpostEnemyBrainState::Sleeping && Now < NextWakeCheckTime)
	{
		return;
	}

	const FOutpostEnemyFrameCache& Cache = GetEnemyFrameCache(World);
	const int32 MaxAttackers = FMath::Max(1, CVarMaxAttackers.GetValueOnGameThread());
	const FVector CurrentLocation = GetActorLocation();

	AOutpostCharacter* NearestPlayer = nullptr;
	float NearestDistSq = TNumericLimits<float>::Max();
	AOutpostCharacter* NoticedPlayer = nullptr;
	float NoticedDistSq = TNumericLimits<float>::Max();
	for (AOutpostCharacter* Player : Cache.LivingPlayers)
	{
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
	const float AcquireRadiusSq = FMath::Square(EffectiveAttackRange * OutpostEnemyRules::AttackSlotAcquireMultiplier);
	if (NoticedDistSq <= AcquireRadiusSq)
	{
		float BestNearDistSq = TNumericLimits<float>::Max();
		for (AOutpostCharacter* Player : Cache.LivingPlayers)
		{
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
	}

	const FVector ToTarget = Target->GetActorLocation() - CurrentLocation;
	const FVector Forward = ToTarget.GetSafeNormal2D();
	const float Distance = ToTarget.Size();

	const bool bAlreadyClaimed = ClaimedTarget.Get() == Target;
	const bool bWithinSlotRange = Distance <= EffectiveAttackRange * (bAlreadyClaimed
		? OutpostEnemyRules::AttackSlotReleaseMultiplier
		: OutpostEnemyRules::AttackSlotAcquireMultiplier);
	const bool bHasLos = bWithinSlotRange ? HasAttackLineOfSight(Target) : false;
	const bool bHasReachablePath = !bLastPathFailed || bHasLos;

	bool bHasAttackSlot = false;
	if (OutpostEnemyRules::ShouldHoldAttackSlot(Distance, EffectiveAttackRange, bHasLos, bHasReachablePath, bAlreadyClaimed)
		&& OutpostEnemyRules::CanClaimAttackSlot(Target->GetAttackerCount(), MaxAttackers, bAlreadyClaimed))
	{
		SetClaimedTarget(Target);
		bHasAttackSlot = true;
	}
	else
	{
		SetClaimedTarget(nullptr);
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
			if (AOutpostPlayerState* TargetPS = AOutpostPlayerState::FromPawn(Target))
			{
				TargetPS->NotifyCombatActivity();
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
	FollowNavPathTo(Target->GetActorLocation(), Now);
	const float RemainingDist = OutpostEnemyRules::ComputeRemainingPathDistance(CurrentLocation, PathPoints, PathIndex, Target->GetActorLocation());
	if (OutpostEnemyRules::UpdateProgressTracker(Target->GetActorLocation(), RemainingDist, Now, ProgressTrackedGoal, ProgressBestRemainingCm, LastProgressTime))
	{
		RecoverFromStuck(Target->GetActorLocation(), Now);
	}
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
		LastTriggeredAttackId = AttackId;
		if (AOutpostPlayerState* TargetPS = AOutpostPlayerState::FromPawn(Target))
		{
			TargetPS->NotifyCombatActivity();
		}
		const float EffectiveWarning = OutpostAttackRules::ComputeEffectiveWarningSeconds(AttackDef);
		WindupLength = Windup = EffectiveWarning;
		NextAttack = Now + static_cast<double>(FMath::Max(AttackDef.CooldownSeconds, EffectiveWarning));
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

void AOutpostEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State.bDead)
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
