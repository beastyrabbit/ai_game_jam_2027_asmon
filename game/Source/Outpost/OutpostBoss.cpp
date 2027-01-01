#include "OutpostBoss.h"

#include "AI/NavigationSystemBase.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAttack.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostShapes.h"

namespace
{
	const FName PorterAddQuestTag(TEXT("Enemy.Miniboss.PorterAdd"));
}

AOutpostBossPropActor::AOutpostBossPropActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

UOutpostBossComponent::UOutpostBossComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UOutpostBossComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UOutpostBossComponent, BossState);
}

void UOutpostBossComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CleanupSpawnedAdds();
	ClearPillarDamageVisuals();
	Super::EndPlay(EndPlayReason);
}

AOutpostEnemy* UOutpostBossComponent::GetEnemyOwner() const
{
	return Cast<AOutpostEnemy>(GetOwner());
}

const FOutpostBossDef* UOutpostBossComponent::GetBossDef() const
{
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data || !Data->Bosses().IsValidIndex(BossState.BossDefIndex))
	{
		return nullptr;
	}
	return &Data->Bosses()[BossState.BossDefIndex];
}

bool UOutpostBossComponent::ConfigureForBoss(int32 InBossDefIndex)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Enemy || !Data || !Data->Bosses().IsValidIndex(InBossDefIndex))
	{
		return false;
	}

	const FOutpostBossDef& Def = Data->Bosses()[InBossDefIndex];
	EOutpostBossKind ParsedKind = EOutpostBossKind::None;
	if (!OutpostBossRules::ParseBossKind(Def.BossKind, ParsedKind))
	{
		return false;
	}

	CleanupSpawnedAdds();
	ClearPillarDamageVisuals();

	const FOutpostBossState OldState = BossState;
	BossState = FOutpostBossState();
	BossState.BossKind = ParsedKind;
	BossState.BossDefIndex = InBossDefIndex;
	BossState.ActivePhaseNumber = 1;
	BossState.Action = EOutpostBossAction::Idle;
	BossState.StuckPillarIndex = -1;
	BossState.bEncounterEngaged = false;
	BossState.ChargeDirection = Enemy->GetActorForwardVector().GetSafeNormal2D().IsNearlyZero()
		? FVector::ForwardVector
		: Enemy->GetActorForwardVector().GetSafeNormal2D();

	EncounterHomeLocation = Enemy->GetActorLocation();
	BaseMaxHealth = Enemy->GetMaxHealth();
	ScaledParticipantCount = 1;
	ActionEnteredTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NextChargeTime = 0.0;
	NextSlamTime = 0.0;
	StuckUntilTime = 0.0;
	RecoverUntilTime = 0.0;
	ChargeStartLocation = EncounterHomeLocation;
	ChargeDistanceTraveled = 0.f;
	LastBossAttackId = 0;
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	SelfUnstickCount = 0;
	TotalSpawnedAdds = 0;
	ProgressAnchorLocation = EncounterHomeLocation;
	ProgressAnchorTime = -1.0;
	bSawPlayerDeathSinceEngage = false;
	bSawAnyPlayerSinceEngage = false;
	EmptyArenaSince = -1.0;
	LastKnownLivingPlayers = 0;

	// Ensure boss collision never clips or blocks the player's third-person camera.
	if (UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	ConfigureBossVisuals();
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
	return true;
}

void UOutpostBossComponent::SyncBaseMaxHealth(float NewBaseMaxHealth)
{
	if (NewBaseMaxHealth > 0.f)
	{
		BaseMaxHealth = NewBaseMaxHealth;
	}
}

void UOutpostBossComponent::ClearBossState()
{
	CleanupSpawnedAdds();
	ClearPillarDamageVisuals();
	const FOutpostBossState OldState = BossState;
	BossState = FOutpostBossState();
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	SelfUnstickCount = 0;
	TotalSpawnedAdds = 0;
	LastBossAttackId = 0;
	bSawPlayerDeathSinceEngage = false;
	EmptyArenaSince = -1.0;
	if (OldState.BossKind != EOutpostBossKind::None)
	{
		OnRep_BossState(OldState);
	}
}

FName UOutpostBossComponent::GetHitZoneSocketName(int32 PartIndex) const
{
	if (const FOutpostBossDef* Def = GetBossDef())
	{
		if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
		{
			if (!Zone->BoneSocket.IsEmpty())
			{
				return FName(*Zone->BoneSocket);
			}
		}
	}
	return NAME_None;
}

bool UOutpostBossComponent::IsHitZoneWeakspot(int32 PartIndex) const
{
	if (const FOutpostBossDef* Def = GetBossDef())
	{
		if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
		{
			return Zone->Weakspot;
		}
	}
	return false;
}

bool UOutpostBossComponent::IsFrontArmorHit(int32 PartIndex, const FVector& ShotDirection) const
{
	const FOutpostBossDef* Def = GetBossDef();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Def || !Enemy || BossState.BossKind != EOutpostBossKind::Porter)
	{
		return false;
	}
	return OutpostBossRules::IsPorterFrontArmorHit(
		*Def, PartIndex, Enemy->GetActorForwardVector(), ShotDirection, IsStuckInPillar());
}

float UOutpostBossComponent::ModifyIncomingDamage(int32 PartIndex, float RawDamage, const FVector& ShotDirection) const
{
	if (RawDamage <= 0.f)
	{
		return 0.f;
	}
	const FOutpostBossDef* Def = GetBossDef();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Def || !Enemy)
	{
		return RawDamage;
	}
	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		const float Mult = OutpostBossRules::ComputePorterDamageMultiplier(
			*Def, PartIndex, Enemy->GetActorForwardVector(), ShotDirection, IsStuckInPillar());
		return FMath::Max(0.5f, RawDamage * Mult);
	}
	if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
	{
		return FMath::Max(0.5f, RawDamage * FMath::Max(0.1f, Zone->FrontDamageMultiplier));
	}
	return RawDamage;
}

void UOutpostBossComponent::SetBossAction(EOutpostBossAction NewAction, double Now)
{
	if (BossState.Action == NewAction)
	{
		return;
	}
	const FOutpostBossState OldState = BossState;
	BossState.Action = NewAction;
	if (NewAction != EOutpostBossAction::StuckInPillar)
	{
		BossState.StuckPillarIndex = -1;
	}
	ActionEnteredTime = Now;
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}
}

AOutpostCharacter* UOutpostBossComponent::FindNearestLivingPlayerInArena(
	const FOutpostBossDef& Def,
	int32& OutArenaCount,
	int32& OutWorldLivingCount,
	bool& OutAnyDeadPlayerInWorld) const
{
	OutArenaCount = 0;
	OutWorldLivingCount = 0;
	OutAnyDeadPlayerInWorld = false;

	const UWorld* World = GetWorld();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!World || !Enemy)
	{
		return nullptr;
	}

	const FVector ArenaCenter = Def.GetArenaCenter();
	const float ActiveRadius = Def.ArenaRadiusCm + (BossState.bEncounterEngaged ? OutpostBossRules::ArenaResetMarginCm : OutpostBossRules::ArenaEngageMarginCm);
	const float ActiveRadiusSq = ActiveRadius * ActiveRadius;
	const FVector BossLoc = Enemy->GetActorLocation();

	AOutpostCharacter* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player)
		{
			continue;
		}
		if (!Player->IsAlive())
		{
			OutAnyDeadPlayerInWorld = true;
			continue;
		}
		OutWorldLivingCount++;
		const FVector PlayerLoc = Player->GetActorLocation();
		const bool bVerticalMatch = FMath::Abs(PlayerLoc.Z - Def.FloorZ) <= 950.f;
		if (bVerticalMatch && FVector::DistSquared2D(PlayerLoc, ArenaCenter) <= ActiveRadiusSq)
		{
			OutArenaCount++;
			const float DistSq = FVector::DistSquared(PlayerLoc, BossLoc);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Player;
			}
		}
	}
	return Best;
}

void UOutpostBossComponent::ApplyParticipantHealthScaling(const FOutpostBossDef& Def, int32 ParticipantCount)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || BaseMaxHealth <= 0.f)
	{
		return;
	}
	const int32 EffectiveParticipants = FMath::Clamp(ParticipantCount, 1, FMath::Max(1, Def.MaxScaledPlayers));
	if (EffectiveParticipants == ScaledParticipantCount)
	{
		return;
	}
	const float OldMax = Enemy->GetMaxHealth();
	const float CurrentFrac = OldMax > 0.f ? FMath::Clamp(Enemy->GetHealth() / OldMax, 0.05f, 1.f) : 1.f;
	const float NewMax = OutpostBossRules::ComputeScaledBossHealth(BaseMaxHealth, Def.ScaleHpPerExtraPlayer, EffectiveParticipants, Def.MaxScaledPlayers);
	ScaledParticipantCount = EffectiveParticipants;
	Enemy->ApplyBossScaledMaxHealth(NewMax, NewMax * CurrentFrac);
}

void UOutpostBossComponent::ServerTickBoss(float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	const UWorld* World = GetWorld();
	if (!Enemy || !Def || !World || !Enemy->HasAuthority() || !Enemy->IsAlive())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	int32 ArenaLiving = 0;
	int32 WorldLiving = 0;
	bool bAnyDeadInWorld = false;
	AOutpostCharacter* NearestInArena = FindNearestLivingPlayerInArena(*Def, ArenaLiving, WorldLiving, bAnyDeadInWorld);

	if (BossState.bEncounterEngaged)
	{
		if (ArenaLiving > 0 || WorldLiving > 0)
		{
			bSawAnyPlayerSinceEngage = true;
		}
		if (bAnyDeadInWorld || (bSawAnyPlayerSinceEngage && WorldLiving < LastKnownLivingPlayers))
		{
			bSawPlayerDeathSinceEngage = true;
		}
		if (ArenaLiving == 0)
		{
			if (EmptyArenaSince < 0.0)
			{
				EmptyArenaSince = Now;
			}
		}
		else
		{
			EmptyArenaSince = -1.0;
		}
		const double EmptyDur = EmptyArenaSince >= 0.0 ? (Now - EmptyArenaSince) : 0.0;
		if ((bSawAnyPlayerSinceEngage || bAnyDeadInWorld) && OutpostBossRules::ShouldResetEncounter(
			BossState.bEncounterEngaged, ArenaLiving, WorldLiving, bSawPlayerDeathSinceEngage, EmptyDur))
		{
			ResetBossEncounter();
			return;
		}
	}
	LastKnownLivingPlayers = WorldLiving;

	if (!BossState.bEncounterEngaged)
	{
		if (!NearestInArena)
		{
			return;
		}
		// Player entered the boss arena: start the fight cleanly!
		const FOutpostBossState OldState = BossState;
		BossState.bEncounterEngaged = true;
		BossState.Action = EOutpostBossAction::Stalking;
		ActionEnteredTime = Now;
		// First charge fires early (~2.0 s) so players immediately see and learn the pillar mechanic.
		NextChargeTime = Now + 2.0;
		NextSlamTime = Now + 1.5;
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
		bSawPlayerDeathSinceEngage = false;
		bSawAnyPlayerSinceEngage = true;
		EmptyArenaSince = -1.0;
		ApplyParticipantHealthScaling(*Def, ArenaLiving);
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}

	const FOutpostBossPhaseDef* ActivePhase = OutpostBossRules::SelectActivePhase(*Def, Enemy->GetHealthFraction());
	if (!ActivePhase)
	{
		return;
	}
	if (BossState.ActivePhaseNumber != static_cast<uint8>(ActivePhase->PhaseNumber))
	{
		const FOutpostBossState OldState = BossState;
		BossState.ActivePhaseNumber = static_cast<uint8>(ActivePhase->PhaseNumber);
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}

	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		ServerTickPorter(*Def, *ActivePhase, DeltaSeconds, Now);
	}
}

void UOutpostBossComponent::ServerTickPorter(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	float DeltaSeconds,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy)
	{
		return;
	}

	CheckAndSpawnPorterAddWaves(Def, Now);

	int32 ArenaLiving = 0, WorldLiving = 0;
	bool bAnyDead = false;
	AOutpostCharacter* Target = FindNearestLivingPlayerInArena(Def, ArenaLiving, WorldLiving, bAnyDead);

	switch (BossState.Action)
	{
	case EOutpostBossAction::StuckInPillar:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if (Now >= StuckUntilTime)
		{
			RecoverUntilTime = Now + 0.75;
			SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		}
		return;
	}

	case EOutpostBossAction::ChargeRecover:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if (Target)
		{
			const FVector ToTarget = (Target->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), ToTarget.Rotation(), DeltaSeconds, 4.5f));
			}
		}
		if (Now >= RecoverUntilTime)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	case EOutpostBossAction::ChargeWindup:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		const FVector LockedDir = FVector(BossState.ChargeDirection).GetSafeNormal2D();
		if (!LockedDir.IsNearlyZero())
		{
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), LockedDir.Rotation(), DeltaSeconds, 12.f));
		}
		float EffectiveWarning = FMath::Max(OutpostAttackRules::MinGroundWarningSeconds, Phase.ChargeWarningSeconds);
		if (const UOutpostData* Data = UOutpostData::Find(Enemy))
		{
			if (const FOutpostAttackDef* ChargeDef = Data->FindAttack(TEXT("porter_charge_line")))
			{
				EffectiveWarning = FMath::Max(EffectiveWarning, OutpostAttackRules::ComputeEffectiveWarningSeconds(*ChargeDef));
			}
		}
		if ((Now - ActionEnteredTime) >= static_cast<double>(EffectiveWarning))
		{
			ChargeStartLocation = Enemy->GetActorLocation();
			ChargeDistanceTraveled = 0.f;
			SetBossAction(EOutpostBossAction::Charging, Now);
		}
		return;
	}

	case EOutpostBossAction::Charging:
	{
		ExecutePorterChargeStep(Def, Phase, DeltaSeconds, Now);
		return;
	}

	case EOutpostBossAction::AttackWindup:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if ((Now - ActionEnteredTime) >= 1.15)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	case EOutpostBossAction::Idle:
	case EOutpostBossAction::Stalking:
	default:
	{
		if (!Target)
		{
			return;
		}
		const FVector CurrentLoc = Enemy->GetActorLocation();
		const FVector TargetLoc = Target->GetActorLocation();
		const FVector ToTarget = TargetLoc - CurrentLoc;
		const FVector Forward = ToTarget.GetSafeNormal2D();
		const float Distance2D = ToTarget.Size2D();

		if (!Forward.IsNearlyZero())
		{
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), Forward.Rotation(), DeltaSeconds, 6.f));
		}

		// Prevent pinning any player against a hall wall while stalking.
		bool bMustHalt = false;
		EnforceAntiWallPin(Def, Forward, bMustHalt);

		// 1. Telegraphed Charge (Ansturm): Porter's signature attack that teaches the pillar-ram loop.
		if (Now >= NextChargeTime && Distance2D >= 260.f && Distance2D <= 2400.f)
		{
			StartPorterChargeWindup(Def, Phase, Target, Now);
			return;
		}

		// 2. Close-range telegraphed gate slam if player hugs Porter between charges.
		if (Now >= NextSlamTime && Distance2D <= 410.f)
		{
			if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
			{
				const uint32 Id = AttackSys->StartAttack(Enemy, TEXT("porter_slam_cone"), CurrentLoc, Forward);
				if (Id != 0)
				{
					LastBossAttackId = Id;
					NextSlamTime = Now + 3.2;
					SetBossAction(EOutpostBossAction::AttackWindup, Now);
					return;
				}
			}
		}

		// 3. Steady stalking approach with self-unstick protection if wedged between pillars.
		if (!bMustHalt)
		{
			Enemy->BossFollowNavPathTo(TargetLoc, Now);
		}
		if (FVector::Dist2D(CurrentLoc, ProgressAnchorLocation) >= OutpostBossRules::BossStallMinMoveCm)
		{
			ProgressAnchorLocation = CurrentLoc;
			ProgressAnchorTime = Now;
		}
		else if (OutpostBossRules::ShouldSelfUnstick(Now, ProgressAnchorTime, Phase.SelfUnstickSeconds))
		{
			PerformBossSelfUnstick(Def, Now);
		}
		return;
	}
	}
}

void UOutpostBossComponent::StartPorterChargeWindup(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	AOutpostCharacter* Target,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Target)
	{
		return;
	}

	const FVector CurrentLoc = Enemy->GetActorLocation();
	FVector Dir = (Target->GetActorLocation() - CurrentLoc).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Enemy->GetActorForwardVector().GetSafeNormal2D();
	}
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::ForwardVector;
	}

	// Announce the telegraphed charge line through OutpostAttack (enforces >= 1.0 s warning, exact floor strip).
	if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
	{
		const uint32 Id = AttackSys->StartAttack(Enemy, TEXT("porter_charge_line"), CurrentLoc, Dir);
		if (Id != 0)
		{
			LastBossAttackId = Id;
		}
	}

	const FOutpostBossState OldState = BossState;
	BossState.ChargeDirection = Dir;
	BossState.Action = EOutpostBossAction::ChargeWindup;
	BossState.StuckPillarIndex = -1;
	ActionEnteredTime = Now;
	const float EffectiveWarning = FMath::Max(OutpostAttackRules::MinGroundWarningSeconds, Phase.ChargeWarningSeconds);
	NextChargeTime = Now + static_cast<double>(FMath::Max(Phase.ChargeCooldownSeconds, EffectiveWarning + 2.5f));
	Enemy->SetActorRotation(Dir.Rotation());
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

bool UOutpostBossComponent::ForceStartChargeForTest(const FVector& Direction)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss() || BossState.BossKind != EOutpostBossKind::Porter)
	{
		return false;
	}
	const FVector Dir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const FOutpostBossState OldState = BossState;
	BossState.bEncounterEngaged = true;
	BossState.ChargeDirection = Dir;
	BossState.Action = EOutpostBossAction::Charging;
	BossState.StuckPillarIndex = -1;
	ChargeStartLocation = Enemy->GetActorLocation();
	ChargeDistanceTraveled = 0.f;
	ActionEnteredTime = Now;
	ProgressAnchorLocation = ChargeStartLocation;
	ProgressAnchorTime = Now;
	Enemy->SetActorRotation(Dir.Rotation());
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
	return true;
}

void UOutpostBossComponent::ExecutePorterChargeStep(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	float DeltaSeconds,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}

	const FVector Dir = FVector(BossState.ChargeDirection).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		RecoverUntilTime = Now + 0.9;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	// Never pin a player between Porter and a wall or pillar.
	bool bMustHaltForPin = false;
	EnforceAntiWallPin(Def, Dir, bMustHaltForPin);
	if (bMustHaltForPin)
	{
		RecoverUntilTime = Now + 1.1;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	const FVector PrevLoc = Enemy->GetActorLocation();
	const float StepCm = FMath::Max(200.f, Phase.ChargeSpeed) * FMath::Clamp(DeltaSeconds, 0.001f, 0.1f);
	const FVector DesiredLoc = PrevLoc + Dir * StepCm;
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	const float BossHalfHeight = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 114.f;

	// 1. Check swept impact against the 4 hall pillars FIRST (only during active Charging!).
	int32 HitPillarIndex = INDEX_NONE;
	if (OutpostBossRules::CheckChargePillarImpact(Def, BossState.Action, PrevLoc, DesiredLoc, BossRadius, HitPillarIndex))
	{
		// Place Porter cleanly right against the struck pillar face without overlapping inside it.
		const FVector PillarLoc = Def.Pillars[HitPillarIndex].ToVector();
		const FVector2D FromPillar = (FVector2D(PrevLoc.X - PillarLoc.X, PrevLoc.Y - PillarLoc.Y)).GetSafeNormal();
		const float StandDist = Def.Pillars[HitPillarIndex].RadiusCm + BossRadius + 8.f;
		const FVector ImpactLoc(PillarLoc.X + FromPillar.X * StandDist, PillarLoc.Y + FromPillar.Y * StandDist, PrevLoc.Z);
		Enemy->SetActorLocation(ImpactLoc, false, nullptr, ETeleportType::TeleportPhysics);
		EnterPorterStuckInPillar(Def, Phase, HitPillarIndex, Now);
		return;
	}

	// 2. Check static world geometry along the charge step (walls stop the charge cleanly without getting stuck).
	FHitResult StaticHit;
	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostPorterChargeSweep), false, Enemy);
	const FCollisionShape BossShape = FCollisionShape::MakeCapsule(BossRadius * 0.85f, BossHalfHeight * 0.85f);
	const bool bHitStaticWall = World->SweepSingleByObjectType(
		StaticHit, PrevLoc, DesiredLoc, FQuat::Identity, StaticObjects, BossShape, Query);

	const float DistFromCenter = FVector::Dist2D(DesiredLoc, Def.GetArenaCenter());
	const float PerimeterLimit = FMath::Max(400.f, Def.ArenaRadiusCm - FMath::Max(OutpostBossRules::WallInnerMarginCm, Phase.ChargeStopBufferCm));
	if (bHitStaticWall || DistFromCenter >= PerimeterLimit)
	{
		if (bHitStaticWall && StaticHit.Time > 0.02f)
		{
			const FVector StopLoc = FMath::Lerp(PrevLoc, DesiredLoc, FMath::Max(0.f, StaticHit.Time - 0.05f));
			Enemy->SetActorLocation(StopLoc, false, nullptr, ETeleportType::TeleportPhysics);
		}
		// Hitting a wall (not a pillar) ends the charge in a short recovery, NEVER StuckInPillar.
		RecoverUntilTime = Now + 1.3;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	Enemy->SetActorLocation(DesiredLoc, true);
	const float ActualMoved = FVector::Dist2D(PrevLoc, Enemy->GetActorLocation());
	ChargeDistanceTraveled += ActualMoved;

	if (ChargeDistanceTraveled >= FMath::Max(300.f, Phase.ChargeMaxDistanceCm))
	{
		RecoverUntilTime = Now + 1.25;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	// Guard against wedging during a charge if sweep blocked silently.
	if (ActualMoved >= 4.f)
	{
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
	}
	else if (OutpostBossRules::ShouldSelfUnstick(Now, ProgressAnchorTime, FMath::Min(1.2, static_cast<double>(Phase.SelfUnstickSeconds))))
	{
		PerformBossSelfUnstick(Def, Now);
	}
}

void UOutpostBossComponent::EnterPorterStuckInPillar(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	int32 PillarIndex,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Def.Pillars.IsValidIndex(PillarIndex))
	{
		return;
	}

	const FOutpostBossState OldState = BossState;
	BossState.Action = EOutpostBossAction::StuckInPillar;
	BossState.StuckPillarIndex = static_cast<int8>(PillarIndex);
	const uint8 NextStage = OutpostBossRules::RecordPillarImpactDamage(BossState.GetPillarDamageStage(PillarIndex));
	BossState.SetPillarDamageStage(PillarIndex, NextStage);

	PillarStunCount++;
	ActionEnteredTime = Now;
	StuckUntilTime = Now + static_cast<double>(FMath::Max(2.5f, Phase.StuckDurationSeconds));
	Enemy->GetCharacterMovement()->StopMovementImmediately();

	const FVector PillarLoc = Def.Pillars[PillarIndex].ToVector();
	const FVector ToPillar = (PillarLoc - Enemy->GetActorLocation()).GetSafeNormal2D();
	if (!ToPillar.IsNearlyZero())
	{
		Enemy->SetActorRotation(ToPillar.Rotation());
	}

	// Visual + audio impact feedback at the pillar (pillar shows cracks/debris but stays standing).
	if (GetNetMode() != NM_DedicatedServer)
	{
		const FVector ImpactPoint(PillarLoc.X, PillarLoc.Y, Def.FloorZ + 140.f);
		OutpostShapes::Splash(GetWorld(), ImpactPoint, -ToPillar, FLinearColor(0.42f, 0.39f, 0.35f), 14, 16.f);
		UOutpostAudio::Play(Enemy, TEXT("crack"), &ImpactPoint, 1.0f, 0.1f);
	}

	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::EnforceAntiWallPin(const FOutpostBossDef& Def, const FVector& MoveDir, bool& OutMustHalt)
{
	OutMustHalt = false;
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}
	const FVector BossLoc = Enemy->GetActorLocation();
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player || !Player->IsAlive())
		{
			continue;
		}
		FVector EscapeOffset = FVector::ZeroVector;
		if (OutpostBossRules::ComputeAntiWallPinAdjustment(
			Def, BossLoc, MoveDir, Player->GetActorLocation(), BossRadius, EscapeOffset))
		{
			OutMustHalt = true;
			const FVector SafeSpot = Player->GetActorLocation() + EscapeOffset;
			Player->SetActorLocation(SafeSpot, true);
		}
	}
}

void UOutpostBossComponent::PerformBossSelfUnstick(const FOutpostBossDef& Def, double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	const float BossHalfHeight = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 114.f;
	FVector TargetSpot = OutpostBossRules::FindClearUnstickSpot(Def, Enemy->GetActorLocation(), BossRadius);
	TargetSpot.Z = Def.FloorZ + BossHalfHeight + 8.f;

	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(TargetSpot, Projected, FVector(260.f, 260.f, 260.f), &Enemy->GetNavAgentPropertiesRef()))
		{
			TargetSpot = Projected.Location + FVector(0.f, 0.f, BossHalfHeight + 8.f);
		}
	}

	Enemy->SetActorLocation(TargetSpot, false, nullptr, ETeleportType::TeleportPhysics);
	SelfUnstickCount++;
	ProgressAnchorLocation = Enemy->GetActorLocation();
	ProgressAnchorTime = Now;
	RecoverUntilTime = Now + 0.5;
	SetBossAction(EOutpostBossAction::ChargeRecover, Now);
}

void UOutpostBossComponent::CheckAndSpawnPorterAddWaves(const FOutpostBossDef& Def, double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Enemy->HasAuthority())
	{
		return;
	}
	TArray<int32> DueWaves;
	OutpostBossRules::CollectDueAddWaveIndices(Def, Enemy->GetHealthFraction(), PillarStunCount, SpawnedWaveMask, DueWaves);
	for (int32 WaveIdx : DueWaves)
	{
		SpawnedWaveMask |= (1u << WaveIdx);
		SpawnAddWave(Def, Def.AddWaves[WaveIdx]);
	}
	(void)Now;
}

void UOutpostBossComponent::SpawnAddWave(const FOutpostBossDef& Def, const FOutpostBossAddWaveDef& Wave)
{
	UWorld* World = GetWorld();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!World || !Data || Wave.Count <= 0)
	{
		return;
	}
	const int32 AddDefIdx = Data->FindEnemyIndex(Wave.EnemyId);
	if (AddDefIdx == INDEX_NONE)
	{
		return;
	}
	const FVector ArenaCenter = Def.GetArenaCenter();
	const float SpawnRing = FMath::Clamp(Wave.SpawnOffsetRadiusCm, 350.f, FMath::Max(400.f, Def.ArenaRadiusCm - 260.f));
	const int32 TotalToSpawn = FMath::Max(1, Wave.Count);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 i = 0; i < TotalToSpawn; ++i)
	{
		const float AngleRad = FMath::DegreesToRadians((360.f / TotalToSpawn) * i + TotalSpawnedAdds * 35.f);
		FVector SpawnLoc(
			ArenaCenter.X + FMath::Cos(AngleRad) * SpawnRing,
			ArenaCenter.Y + FMath::Sin(AngleRad) * SpawnRing,
			Def.FloorZ);

		// Keep runner spawns clear of the 4 pillars.
		for (const FOutpostBossLandmarkDef& Pillar : Def.Pillars)
		{
			const FVector P = Pillar.ToVector();
			const float MinDist = Pillar.RadiusCm + 110.f;
			if (FVector::DistSquared2D(SpawnLoc, P) < MinDist * MinDist)
			{
				const FVector2D Away = (FVector2D(SpawnLoc.X - P.X, SpawnLoc.Y - P.Y)).GetSafeNormal();
				SpawnLoc.X = P.X + Away.X * (MinDist + 40.f);
				SpawnLoc.Y = P.Y + Away.Y * (MinDist + 40.f);
			}
		}

		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(SpawnLoc, Projected, FVector(220.f, 220.f, 220.f)))
			{
				SpawnLoc = Projected.Location;
			}
		}

		if (AOutpostEnemy* Add = World->SpawnActor<AOutpostEnemy>(SpawnLoc, FRotator::ZeroRotator, Params))
		{
			Add->Activate(AddDefIdx, SpawnLoc);
			Add->SetHomeLocation(ArenaCenter);
			Add->SetQuestEnemyTag(PorterAddQuestTag);
			Add->SetSoulValue(10);
			SpawnedAdds.Add(Add);
			TotalSpawnedAdds++;
		}
	}
}

void UOutpostBossComponent::CleanupSpawnedAdds()
{
	for (TWeakObjectPtr<AOutpostEnemy>& WeakAdd : SpawnedAdds)
	{
		if (AOutpostEnemy* Add = WeakAdd.Get())
		{
			if (Add->HasAuthority())
			{
				Add->Destroy();
			}
		}
	}
	SpawnedAdds.Reset();
}

void UOutpostBossComponent::OnBossDeath()
{
	CleanupSpawnedAdds();
	const FOutpostBossState OldState = BossState;
	BossState.Action = EOutpostBossAction::Idle;
	BossState.StuckPillarIndex = -1;
	BossState.bEncounterEngaged = false;
	OnRep_BossState(OldState);
}

void UOutpostBossComponent::ResetBossEncounter()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	if (!Enemy || !Def || !Enemy->HasAuthority())
	{
		return;
	}

	CleanupSpawnedAdds();

	const FOutpostBossState OldState = BossState;
	BossState.ActivePhaseNumber = 1;
	BossState.Action = EOutpostBossAction::Idle;
	BossState.StuckPillarIndex = -1;
	BossState.BrokenBossParts = 0;
	BossState.PillarDamage0 = 0;
	BossState.PillarDamage1 = 0;
	BossState.PillarDamage2 = 0;
	BossState.PillarDamage3 = 0;
	BossState.bEncounterEngaged = false;
	BossState.EncounterResetRevision++;

	ScaledParticipantCount = 1;
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	TotalSpawnedAdds = 0;
	LastBossAttackId = 0;
	NextChargeTime = 0.0;
	NextSlamTime = 0.0;
	StuckUntilTime = 0.0;
	RecoverUntilTime = 0.0;
	ChargeDistanceTraveled = 0.f;
	bSawPlayerDeathSinceEngage = false;
	bSawAnyPlayerSinceEngage = false;
	EmptyArenaSince = -1.0;
	EncounterResetCount++;

	if (BaseMaxHealth > 0.f)
	{
		Enemy->ApplyBossScaledMaxHealth(BaseMaxHealth, BaseMaxHealth);
	}
	Enemy->ApplyBossEncounterReset(EncounterHomeLocation);
	ProgressAnchorLocation = Enemy->GetActorLocation();
	ProgressAnchorTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::ConfigureBossVisuals()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss())
	{
		return;
	}
	const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes = Enemy->GetBossPartMeshes();
	if (Meshes.Num() < AOutpostEnemy::NumParts())
	{
		return;
	}

	auto SetupPart = [&](int32 Index, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Col, bool bVisible = true)
	{
		if (!Meshes.IsValidIndex(Index) || !Meshes[Index])
		{
			return;
		}
		UStaticMeshComponent* Mesh = Meshes[Index];
		Mesh->SetRelativeTransform(FTransform(Rot, Loc, Scale));
		Mesh->SetVisibility(bVisible);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, bVisible ? ECR_Block : ECR_Ignore);
		Mesh->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		OutpostShapes::SetColor(Mesh, Col);
		Enemy->SetBossPartHome(Index, FTransform(Rot, Loc, Scale));
	};

	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		// Unmistakable Porter silhouette: massive dark armored Brecher with an overgrown rusted iron gate welded across the front,
		// and a glowing amber-orange core weakspot on his exposed back.
		const FLinearColor DarkChitin(0.16f, 0.14f, 0.13f);
		const FLinearColor RustedGate(0.32f, 0.25f, 0.20f);
		const FLinearColor IronFrame(0.24f, 0.23f, 0.22f);
		const FLinearColor BackWeakspotGlow(1.0f, 0.56f, 0.08f);

		// Part 0: heavy hunched torso
		SetupPart(0, FVector(-8.f, 0.f, 6.f), FRotator(0.f, 0.f, 0.f), FVector(1.38f, 1.05f, 0.88f), DarkChitin);
		// Part 1: armored low head tucked behind the gate
		SetupPart(1, FVector(52.f, 0.f, 12.f), FRotator(0.f, 0.f, 0.f), FVector(0.55f, 0.55f, 0.45f), DarkChitin * 1.25f);
		// Part 2 & 3: left/right heavy gate wing plates grown into his shoulders
		SetupPart(2, FVector(46.f, -56.f, 22.f), FRotator(0.f, -18.f, 8.f), FVector(0.42f, 0.62f, 1.08f), RustedGate);
		SetupPart(3, FVector(46.f, 56.f, 22.f), FRotator(0.f, 18.f, -8.f), FVector(0.42f, 0.62f, 1.08f), RustedGate);
		// Part 4: heavy upper gate lintel / crossbeam
		SetupPart(4, FVector(56.f, 0.f, 66.f), FRotator(0.f, 0.f, 0.f), FVector(0.36f, 1.48f, 0.28f), IronFrame);
		// Part 5..8: four thick sturdy Brecher legs
		SetupPart(5, FVector(34.f, -48.f, -34.f), FRotator(0.f, 0.f, 162.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(6, FVector(34.f, 48.f, -34.f), FRotator(0.f, 0.f, -162.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(7, FVector(-44.f, -48.f, -34.f), FRotator(0.f, 0.f, 164.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(8, FVector(-44.f, 48.f, -34.f), FRotator(0.f, 0.f, -164.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		// Part 9: exposed glowing Back Core Weakspot (unmistakable bright orange/amber target behind the gate!)
		SetupPart(9, FVector(-64.f, 0.f, 34.f), FRotator(-14.f, 0.f, 0.f), FVector(0.76f, 0.72f, 0.64f), BackWeakspotGlow);
		// Part 10: central overgrown rusted iron door shield across his entire front
		SetupPart(10, FVector(78.f, 0.f, 18.f), FRotator(6.f, 0.f, 0.f), FVector(0.30f, 1.32f, 1.18f), RustedGate * 1.15f);
	}
}

void UOutpostBossComponent::UpdateBossVisuals(float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes = Enemy->GetBossPartMeshes();
	USceneComponent* VisualRoot = Enemy->GetBossVisualRoot();
	if (!VisualRoot || Meshes.Num() < AOutpostEnemy::NumParts())
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		FVector TargetOffset = FVector::ZeroVector;
		FRotator TargetRot = FRotator::ZeroRotator;
		FLinearColor WeakspotColor(1.0f, 0.56f, 0.08f);

		switch (BossState.Action)
		{
		case EOutpostBossAction::ChargeWindup:
		{
			// Brace low and rumble sideways so the incoming charge is impossible to miss.
			const float Shake = FMath::Sin(static_cast<float>(Now) * 42.f) * 6.f;
			TargetOffset = FVector(-20.f, Shake, -14.f);
			TargetRot = FRotator(-10.f, 0.f, Shake * 0.5f);
			WeakspotColor = FLinearColor(1.0f, 0.62f, 0.14f);
			break;
		}
		case EOutpostBossAction::Charging:
		{
			TargetOffset = FVector(28.f, 0.f, -8.f);
			TargetRot = FRotator(-16.f, 0.f, 0.f);
			break;
		}
		case EOutpostBossAction::StuckInPillar:
		{
			// Front gate jammed deep into pillar; rear tilts up and pulses bright gold-white!
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 14.f);
			const float Struggle = FMath::Sin(static_cast<float>(Now) * 18.f) * 4.f;
			TargetOffset = FVector(16.f, Struggle, -16.f);
			TargetRot = FRotator(-24.f, 0.f, Struggle);
			WeakspotColor = FMath::Lerp(FLinearColor(1.0f, 0.58f, 0.08f), FLinearColor(1.0f, 0.94f, 0.55f), Pulse);
			break;
		}
		default:
			break;
		}

		VisualRoot->SetRelativeLocation(FMath::VInterpTo(VisualRoot->GetRelativeLocation(), TargetOffset, DeltaSeconds, 14.f));
		VisualRoot->SetRelativeRotation(FMath::RInterpTo(VisualRoot->GetRelativeRotation(), TargetRot, DeltaSeconds, 12.f));
		if (Meshes.IsValidIndex(AOutpostEnemy::GetAccessoryPartIndex()) && Meshes[AOutpostEnemy::GetAccessoryPartIndex()])
		{
			OutpostShapes::SetColor(Meshes[AOutpostEnemy::GetAccessoryPartIndex()], WeakspotColor);
		}
	}
}

void UOutpostBossComponent::RefreshPillarDamageVisuals()
{
	UWorld* World = GetWorld();
	const FOutpostBossDef* Def = GetBossDef();
	if (!World || !Def || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	ClearPillarDamageVisuals();
	if (BossState.BossKind != EOutpostBossKind::Porter)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < Def->Pillars.Num() && i < 4; ++i)
	{
		const uint8 Stage = BossState.GetPillarDamageStage(i);
		if (Stage == 0)
		{
			continue;
		}
		const FVector PillarLoc = Def->Pillars[i].ToVector();
		AOutpostBossPropActor* ScarActor = World->SpawnActor<AOutpostBossPropActor>(
			FVector(PillarLoc.X, PillarLoc.Y, Def->FloorZ), FRotator::ZeroRotator, Params);
		if (!ScarActor || !ScarActor->GetPropRoot())
		{
			continue;
		}
		USceneComponent* Root = ScarActor->GetPropRoot();

		// Build visible crack bands + rubble chunks around the damaged pillar base (pillar itself remains standing!).
		const float Ring = Def->Pillars[i].RadiusCm + 10.f;
		const FLinearColor CrackColor(0.14f, 0.12f, 0.11f);
		const FLinearColor RubbleColor(0.38f, 0.35f, 0.32f);
		for (int32 s = 0; s < static_cast<int32>(Stage); ++s)
		{
			const float ZHeight = 115.f + s * 65.f;
			const float Angle = s * 55.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			const FVector ScarPos(FMath::Cos(Rad) * Ring, FMath::Sin(Rad) * Ring, ZHeight);
			UStaticMeshComponent* Gouge = OutpostShapes::Add(
				ScarActor, Root, OutpostShapes::EShape::Cube, ScarPos, FVector(28.f, 130.f + s * 22.f, 22.f), CrackColor, FRotator(14.f * (s + 1), Angle, 0.f));
			Gouge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Gouge->SetCastShadow(false);

			const FVector RubblePos(FMath::Cos(Rad + 0.6f) * (Ring + 45.f), FMath::Sin(Rad + 0.6f) * (Ring + 45.f), 18.f);
			UStaticMeshComponent* Rubble = OutpostShapes::Add(
				ScarActor, Root, OutpostShapes::EShape::Cube, RubblePos, FVector(48.f + s * 14.f, 42.f, 34.f), RubbleColor, FRotator(12.f, Angle + 30.f, 8.f));
			Rubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rubble->SetCastShadow(false);
		}
		PillarDamageVisualActors.Add(ScarActor);
	}
}

void UOutpostBossComponent::ClearPillarDamageVisuals()
{
	for (AActor* Actor : PillarDamageVisualActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	PillarDamageVisualActors.Reset();
}

void UOutpostBossComponent::OnRep_BossState(const FOutpostBossState& OldState)
{
	const bool bBossChanged = BossState.BossKind != OldState.BossKind || BossState.BossDefIndex != OldState.BossDefIndex;
	const bool bReset = BossState.EncounterResetRevision != OldState.EncounterResetRevision;
	const bool bPillarDamageChanged =
		BossState.PillarDamage0 != OldState.PillarDamage0
		|| BossState.PillarDamage1 != OldState.PillarDamage1
		|| BossState.PillarDamage2 != OldState.PillarDamage2
		|| BossState.PillarDamage3 != OldState.PillarDamage3;

	if (bBossChanged || bReset)
	{
		ConfigureBossVisuals();
	}
	if (bBossChanged || bReset || bPillarDamageChanged)
	{
		RefreshPillarDamageVisuals();
	}
}
