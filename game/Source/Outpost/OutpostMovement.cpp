#include "OutpostMovement.h"

#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "OutpostCharacter.h"

namespace
{
	constexpr float DodgeSeconds = 0.42f;
	constexpr float DodgeCooldownSeconds = 0.75f;
	constexpr float DodgeSpeed = 1280.f;
	constexpr float SlideSeconds = 0.8f;
	constexpr float SlideSpeed = 1180.f;

	int8 QuantizeClimbInputValue(float Value)
	{
		return static_cast<int8>(FMath::Clamp(FMath::RoundToInt(FMath::Clamp(Value, -1.f, 1.f) * 100.f), -100, 100));
	}
}

class FOutpostSavedMove : public FSavedMove_Character
{
public:
	using Super = FSavedMove_Character;

	uint8 GetLadderActionFlags() const
	{
		return (bLadderUse ? FOutpostNetworkMoveData::FlagUse : 0)
			| (bLadderDismount ? FOutpostNetworkMoveData::FlagDismount : 0);
	}

	int8 GetQuantizedClimbInput() const
	{
		return QuantizedClimbInput;
	}

	virtual void Clear() override
	{
		Super::Clear();
		bDodge = bSprint = bAim = bProne = false;
		bLadderUse = bLadderDismount = false;
		bWaitForNeutralClimb = false;
		QuantizedClimbInput = 0;
		SavedLadderId = INDEX_NONE;
		SavedLadderRemountCooldown = 0.f;
		DodgeLeft = DodgeCooldown = SlideLeft = 0.f;
		bSprintedLastMove = false;
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return Super::GetCompressedFlags() | (bDodge ? FLAG_Custom_0 : 0) | (bSprint ? FLAG_Custom_1 : 0) | (bAim ? FLAG_Custom_2 : 0) | (bProne ? FLAG_Custom_3 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
	{
		const FOutpostSavedMove* Other = static_cast<const FOutpostSavedMove*>(NewMove.Get());
		return bDodge == Other->bDodge && bSprint == Other->bSprint && bAim == Other->bAim && bProne == Other->bProne
			&& !bLadderUse && !Other->bLadderUse && !bLadderDismount && !Other->bLadderDismount
			&& bWaitForNeutralClimb == Other->bWaitForNeutralClimb
			&& QuantizedClimbInput == Other->QuantizedClimbInput
			&& SavedLadderId == Other->SavedLadderId
			&& SavedLadderRemountCooldown <= 0.f && Other->SavedLadderRemountCooldown <= 0.f
			&& bSprintedLastMove == Other->bSprintedLastMove
			&& DodgeLeft <= 0.f && Other->DodgeLeft <= 0.f && SlideLeft <= 0.f && Other->SlideLeft <= 0.f
			&& Super::CanCombineWith(NewMove, Character, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& Data) override
	{
		Super::SetMoveFor(Character, InDeltaTime, NewAccel, Data);
		const UOutpostMovement* Move = CastChecked<UOutpostMovement>(Character->GetCharacterMovement());
		bDodge = Move->bWantsDodge;
		bSprint = Move->bWantsSprint;
		bAim = Move->bWantsAim;
		bProne = Move->bWantsProne;
		bLadderUse = Move->bWantsLadderUse;
		bLadderDismount = Move->bWantsLadderDismount;
		bWaitForNeutralClimb = Move->bWaitForNeutralClimbInput;
		QuantizedClimbInput = QuantizeClimbInputValue(Move->ClimbInput);
		SavedLadderId = Move->ActiveLadderId;
		SavedLadderRemountCooldown = Move->LadderRemountCooldown;
		DodgeLeft = Move->DodgeLeft;
		DodgeCooldown = Move->DodgeCooldown;
		DodgeDirection = Move->DodgeDirection;
		bSprintedLastMove = Move->bSprintedLastMove;
		SlideLeft = Move->SlideLeft;
		SlideDirection = Move->SlideDirection;
	}

	virtual void PrepMoveFor(ACharacter* Character) override
	{
		Super::PrepMoveFor(Character);
		UOutpostMovement* Move = CastChecked<UOutpostMovement>(Character->GetCharacterMovement());
		Move->bWantsLadderUse = bLadderUse;
		Move->bWantsLadderDismount = bLadderDismount;
		Move->bWaitForNeutralClimbInput = bWaitForNeutralClimb;
		Move->ClimbInput = static_cast<float>(QuantizedClimbInput) / 100.f;
		Move->DodgeLeft = DodgeLeft;
		Move->DodgeCooldown = DodgeCooldown;
		Move->DodgeDirection = DodgeDirection;
		Move->bSprintedLastMove = bSprintedLastMove;
		Move->SlideLeft = SlideLeft;
		Move->SlideDirection = SlideDirection;
		// Do not blindly overwrite ActiveLadderId or LadderRemountCooldown here:
		// if the server forced a knock-off correction to MOVE_Falling, keeping the server-corrected
		// mode and cooldown ensures the client replay drops off the ladder instead of re-sticking.
		if (Move->IsClimbing() && Move->ActiveLadderId == INDEX_NONE)
		{
			Move->ActiveLadderId = SavedLadderId;
		}
	}

private:
	bool bDodge = false;
	bool bSprint = false;
	bool bAim = false;
	bool bProne = false;
	bool bLadderUse = false;
	bool bLadderDismount = false;
	bool bWaitForNeutralClimb = false;
	int8 QuantizedClimbInput = 0;
	int32 SavedLadderId = INDEX_NONE;
	float SavedLadderRemountCooldown = 0.f;
	float DodgeLeft = 0.f;
	float DodgeCooldown = 0.f;
	FVector DodgeDirection = FVector::ForwardVector;
	bool bSprintedLastMove = false;
	float SlideLeft = 0.f;
	FVector SlideDirection = FVector::ForwardVector;
};

void FOutpostNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
	Super::ClientFillNetworkMoveData(ClientMove, MoveType);
	const FOutpostSavedMove& OutpostMove = static_cast<const FOutpostSavedMove&>(ClientMove);
	LadderActionFlags = OutpostMove.GetLadderActionFlags();
	QuantizedClimbInput = OutpostMove.GetQuantizedClimbInput();
}

bool FOutpostNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	const bool bBaseOk = Super::Serialize(CharacterMovement, Ar, PackageMap, MoveType);
	uint8 bHasLadderData = (LadderActionFlags != 0 || QuantizedClimbInput != 0) ? 1 : 0;
	Ar.SerializeBits(&bHasLadderData, 1);
	if (bHasLadderData)
	{
		Ar << LadderActionFlags;
		Ar << QuantizedClimbInput;
	}
	else if (!Ar.IsSaving())
	{
		LadderActionFlags = 0;
		QuantizedClimbInput = 0;
	}
	return bBaseOk && !Ar.IsError();
}

class FOutpostPredictionData : public FNetworkPredictionData_Client_Character
{
public:
	using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;
	virtual FSavedMovePtr AllocateNewMove() override { return MakeShared<FOutpostSavedMove>(); }
};

UOutpostMovement::UOutpostMovement()
{
	SetNetworkMoveDataContainer(OutpostMoveDataContainer);

	// Starts and stops almost at once. Slow acceleration is what makes shooters feel mushy.
	MaxWalkSpeed = 572.f;
	MaxAcceleration = 6000.f;
	BrakingDecelerationWalking = 5000.f;
	GroundFriction = 10.f;
	JumpZVelocity = 560.f;
	GravityScale = 1.5f;
	AirControl = 0.45f;
	bOrientRotationToMovement = false;
	GetNavAgentPropertiesRef().bCanCrouch = true;
	MaxWalkSpeedCrouched = 264.f;
	SetCrouchedHalfHeight(60.f);
}

float UOutpostMovement::GetDodgeCharge() const
{
	if (DodgeLeft > 0.f)
	{
		return 0.f;
	}
	if (DodgeCooldown <= 0.f)
	{
		return 1.f;
	}
	return FMath::Clamp(1.f - DodgeCooldown / DodgeCooldownSeconds, 0.f, 1.f);
}

bool UOutpostMovement::GetActiveLadder(FOutpostLadderDef& OutDef) const
{
	if (!IsClimbing() || ActiveLadderId == INDEX_NONE)
	{
		return false;
	}
	if (const UOutpostLadderSubsystem* Sub = UOutpostLadderSubsystem::Find(this))
	{
		if (const FOutpostLadderDef* Found = Sub->FindLadderById(ActiveLadderId))
		{
			OutDef = *Found;
			return true;
		}
	}
	return false;
}

float UOutpostMovement::GetMaxSpeed() const
{
	if (IsClimbing())
	{
		return OutpostLadderRules::DefaultClimbUpSpeedCmPerSec;
	}
	if (DodgeLeft > 0.f)
	{
		return DodgeSpeed;
	}
	if (SlideLeft > 0.f)
	{
		return SlideSpeed;
	}
	float WeaponMoveScale = 1.f;
	if (const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(CharacterOwner))
	{
		WeaponMoveScale = OutpostChar->GetActiveWeaponMoveSpeedScale();
	}
	const float Base = Super::GetMaxSpeed() * WeaponMoveScale;
	if (IsCrouching())
	{
		return (IsProne() ? (110.f * WeaponMoveScale) : Base) * (bWantsAim ? 0.8f : 1.f);
	}
	return bWantsAim ? Base * 0.62f : bWantsSprint ? Base * 1.45f : Base;
}

void UOutpostMovement::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsDodge = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsSprint = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bWantsAim = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
	bWantsProne = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0;
}

void UOutpostMovement::MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel)
{
	if (const FOutpostNetworkMoveData* OutpostData = static_cast<const FOutpostNetworkMoveData*>(GetCurrentNetworkMoveData()))
	{
		bWantsLadderUse = (OutpostData->LadderActionFlags & FOutpostNetworkMoveData::FlagUse) != 0;
		bWantsLadderDismount = (OutpostData->LadderActionFlags & FOutpostNetworkMoveData::FlagDismount) != 0;
		ClimbInput = FMath::Clamp(static_cast<float>(OutpostData->QuantizedClimbInput) / 100.f, -1.f, 1.f);
	}
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

FNetworkPredictionData_Client* UOutpostMovement::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		const_cast<UOutpostMovement*>(this)->ClientPredictionData = new FOutpostPredictionData(*this);
	}
	return ClientPredictionData;
}

void UOutpostMovement::ApplyLadderCollisionOverlap(bool bEnableOverlap)
{
	if (!CharacterOwner)
	{
		return;
	}
	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	if (!Capsule)
	{
		return;
	}
	if (bEnableOverlap)
	{
		if (!bSavedPawnCollisionValid)
		{
			SavedPawnCollisionResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
			bSavedPawnCollisionValid = true;
		}
		// Two players climbing the same ladder pass through each other smoothly instead of snagging.
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}
	else if (bSavedPawnCollisionValid)
	{
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnCollisionResponse);
		bSavedPawnCollisionValid = false;
	}
}

void UOutpostMovement::EnsureActiveLadderResolved()
{
	if (ActiveLadderId != INDEX_NONE || !CharacterOwner)
	{
		return;
	}
	if (const UOutpostLadderSubsystem* Sub = UOutpostLadderSubsystem::Find(this))
	{
		if (const FOutpostLadderDef* Nearest = Sub->FindNearestLadder(CharacterOwner->GetActorLocation()))
		{
			ActiveLadderId = Nearest->LadderId;
		}
	}
}

void UOutpostMovement::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	const bool bWasClimbing = (PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EOutpostCustomMovement::Ladder));
	const bool bNowClimbing = IsClimbing();

	if (bNowClimbing && !bWasClimbing)
	{
		DodgeLeft = 0.f;
		SlideLeft = 0.f;
		bWantsDodge = false;
		bWantsSprint = false;
		bWantsAim = false;
		bWantsToCrouch = false;
		bWantsProne = false;
		bSprintedLastMove = false;
		StopMovementImmediately();
		EnsureActiveLadderResolved();
		ApplyLadderCollisionOverlap(true);
		if (CharacterOwner)
		{
			if (CharacterOwner->IsCrouched())
			{
				UnCrouch(true);
			}
			CharacterOwner->bUseControllerRotationYaw = false;
			FOutpostLadderDef Def;
			if (GetActiveLadder(Def))
			{
				CharacterOwner->SetActorRotation(Def.ClimbForward.Rotation());
			}
		}
	}
	else if (bWasClimbing && !bNowClimbing)
	{
		ApplyLadderCollisionOverlap(false);
		bWaitForNeutralClimbInput = false;
		bJustEnteredLadder = false;
		float CooldownSec = OutpostLadderRules::DefaultRemountCooldownSeconds;
		if (CharacterOwner)
		{
			CharacterOwner->bUseControllerRotationYaw = true;
			if (const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(CharacterOwner))
			{
				CooldownSec = OutpostChar->GetReplicatedLadderCooldownSeconds();
			}
		}
		ActiveLadderId = INDEX_NONE;
		LadderRemountCooldown = FMath::Max(LadderRemountCooldown, CooldownSec);
	}
}

bool UOutpostMovement::EnterLadder(const FOutpostLadderDef& Def, EOutpostLadderEntrySide Side)
{
	if (!Def.IsValid() || !CharacterOwner || !UpdatedComponent || Side == EOutpostLadderEntrySide::None)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;

	if (CharacterOwner->IsCrouched())
	{
		bWantsToCrouch = false;
		bWantsProne = false;
		UnCrouch(true);
	}
	const float StandingHalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : HalfHeight;
	const float EntryFeetZ = (Side == EOutpostLadderEntrySide::Top)
		? OutpostLadderRules::ComputeTopEntryFeetZ(Def, StandingHalfHeight)
		: OutpostLadderRules::ComputeBottomEntryFeetZ(Def);
	const FVector EntryLocation = OutpostLadderRules::ComputeClimbLocationForFeetZ(Def, EntryFeetZ, StandingHalfHeight);

	ActiveLadderId = Def.LadderId;
	// If mounting from the top walkway, treat forward input (W) as neutral until released so
	// holding W on the mount frame (even before ClimbInput syncs) never immediately exits back out.
	bWaitForNeutralClimbInput = (Side == EOutpostLadderEntrySide::Top);
	bJustEnteredLadder = true;
	if (AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(CharacterOwner))
	{
		OutpostChar->SetReplicatedLadderCooldownSeconds(OutpostLadderRules::DefaultRemountCooldownSeconds);
	}
	SetMovementMode(MOVE_Custom, static_cast<uint8>(EOutpostCustomMovement::Ladder));
	UpdatedComponent->SetWorldLocationAndRotation(EntryLocation, Def.ClimbForward.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = FVector::ZeroVector;
	Acceleration = FVector::ZeroVector;
	return true;
}

bool UOutpostMovement::TryMountLadderImmediate(int32 LadderId, EOutpostLadderEntrySide Side)
{
	const UOutpostLadderSubsystem* Sub = UOutpostLadderSubsystem::Find(this);
	const FOutpostLadderDef* Def = Sub ? Sub->FindLadderById(LadderId) : nullptr;
	return Def ? EnterLadder(*Def, Side) : false;
}

bool UOutpostMovement::FindSafeExitSpot(const TArray<FVector>& Candidates, float MinValidZ, FVector& OutLocation) const
{
	if (!CharacterOwner || !GetWorld())
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 36.f;
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostLadderExit), false, CharacterOwner);
	UWorld* World = GetWorld();

	// Pass 1: exact overlap-free spot against world geometry and other pawns (deterministic on client and server).
	for (const FVector& Candidate : Candidates)
	{
		const bool bBlockedStatic = World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldStatic, CapsuleShape, Query);
		const bool bBlockedDynamic = World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldDynamic, CapsuleShape, Query);
		const bool bBlockedPawn = World->OverlapAnyTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, CapsuleShape, Query);
		if (!bBlockedStatic && !bBlockedDynamic && !bBlockedPawn)
		{
			OutLocation = Candidate;
			return true;
		}
	}

	// Pass 2: allow Unreal's FindTeleportSpot to nudge out of minor edge overlaps while staying above MinValidZ.
	const FRotator ActorRot = CharacterOwner->GetActorRotation();
	for (const FVector& Candidate : Candidates)
	{
		FVector TestLoc = Candidate;
		if (World->FindTeleportSpot(CharacterOwner, TestLoc, ActorRot) && TestLoc.Z >= MinValidZ)
		{
			OutLocation = TestLoc;
			return true;
		}
	}
	return false;
}

bool UOutpostMovement::TryExitLadderTop(const FOutpostLadderDef& Def)
{
	if (!CharacterOwner || !UpdatedComponent)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
	TArray<FVector> Candidates;
	OutpostLadderRules::BuildTopExitCandidates(Def, HalfHeight, Candidates);

	FVector SafeLoc = FVector::ZeroVector;
	const float MinValidZ = Def.TopPoint.Z + HalfHeight - 25.f;
	if (!FindSafeExitSpot(Candidates, MinValidZ, SafeLoc))
	{
		return false;
	}

	UpdatedComponent->SetWorldLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = FVector::ZeroVector;
	Acceleration = FVector::ZeroVector;
	SetMovementMode(MOVE_Walking);
	bForceNextFloorCheck = true;
	return true;
}

bool UOutpostMovement::TryExitLadderBottom(const FOutpostLadderDef& Def)
{
	if (!CharacterOwner || !UpdatedComponent)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
	TArray<FVector> Candidates;
	OutpostLadderRules::BuildBottomExitCandidates(Def, HalfHeight, Candidates);

	FVector SafeLoc = FVector::ZeroVector;
	const float MinValidZ = Def.BottomPoint.Z + HalfHeight - 40.f;
	if (!FindSafeExitSpot(Candidates, MinValidZ, SafeLoc))
	{
		return false;
	}

	UpdatedComponent->SetWorldLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = FVector::ZeroVector;
	Acceleration = FVector::ZeroVector;
	SetMovementMode(MOVE_Walking);
	bForceNextFloorCheck = true;
	return true;
}

void UOutpostMovement::DismountJumpOff(const FOutpostLadderDef& Def, bool bFromDamage)
{
	const float CooldownSec = bFromDamage
		? OutpostLadderRules::DamageRemountCooldownSeconds
		: OutpostLadderRules::DefaultRemountCooldownSeconds;
	if (AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(CharacterOwner))
	{
		OutpostChar->SetReplicatedLadderCooldownSeconds(CooldownSec);
	}
	const FVector LaunchVel = Def.IsValid()
		? OutpostLadderRules::ComputeJumpOffVelocity(Def, bFromDamage)
		: FVector(0.f, 0.f, OutpostLadderRules::JumpOffUpSpeedCmPerSec);
	SetMovementMode(MOVE_Falling);
	Velocity = LaunchVel;
	Acceleration = FVector::ZeroVector;
	LadderRemountCooldown = FMath::Max(LadderRemountCooldown, CooldownSec);
	bForceNextFloorCheck = true;
}

void UOutpostMovement::ForceDismountFromLadder(bool bFromDamage)
{
	if (!IsClimbing())
	{
		return;
	}
	FOutpostLadderDef Def;
	GetActiveLadder(Def);
	bWantsLadderUse = false;
	bWantsLadderDismount = false;
	ClimbInput = 0.f;
	DismountJumpOff(Def, bFromDamage);
}

void UOutpostMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	if (CharacterOwner && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy)
	{
		LadderRemountCooldown = FMath::Max(0.f, LadderRemountCooldown - DeltaSeconds);
		const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(CharacterOwner);
		const bool bAlive = !OutpostChar || OutpostChar->IsAlive();

		if (IsClimbing())
		{
			EnsureActiveLadderResolved();
			FOutpostLadderDef ActiveDef;
			const bool bHasDef = GetActiveLadder(ActiveDef);
			bWantsDodge = false;
			bWantsSprint = false;
			bWantsAim = false;
			bWantsToCrouch = false;
			bWantsProne = false;

			if (!bAlive || !bHasDef)
			{
				DismountJumpOff(ActiveDef, !bAlive);
			}
			else if (bWantsLadderDismount)
			{
				DismountJumpOff(ActiveDef, false);
			}
			else if (bWantsLadderUse && UpdatedComponent)
			{
				const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
				const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
				const float FeetZ = UpdatedComponent->GetComponentLocation().Z - HalfHeight;
				if (FeetZ >= ActiveDef.TopPoint.Z - 110.f)
				{
					if (!TryExitLadderTop(ActiveDef))
					{
						DismountJumpOff(ActiveDef, false);
					}
				}
				else if (FeetZ <= ActiveDef.BottomPoint.Z + 110.f)
				{
					if (!TryExitLadderBottom(ActiveDef))
					{
						DismountJumpOff(ActiveDef, false);
					}
				}
				else
				{
					DismountJumpOff(ActiveDef, false);
				}
			}

			bWantsLadderUse = false;
			bWantsLadderDismount = false;
			Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
			return;
		}

		// Try mounting a nearby ladder when alive, not dodging/sliding, and off remount cooldown.
		if (bAlive && LadderRemountCooldown <= 0.f && DodgeLeft <= 0.f)
		{
			if (const UOutpostLadderSubsystem* Sub = UOutpostLadderSubsystem::Find(this))
			{
				const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
				const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
				const FVector ViewForward2D = CharacterOwner->GetControlRotation().Vector().GetSafeNormal2D();
				const bool bAllowAutoMount = !bWantsAim && SlideLeft <= 0.f && IsMovingOnGround();
				EOutpostLadderEntrySide EntrySide = EOutpostLadderEntrySide::None;
				if (const FOutpostLadderDef* Candidate = Sub->FindBestMountLadder(
					CharacterOwner->GetActorLocation(),
					HalfHeight,
					ViewForward2D,
					ClimbInput,
					bWantsLadderUse,
					bAllowAutoMount,
					EntrySide))
				{
					if (EnterLadder(*Candidate, EntrySide))
					{
						bWantsLadderUse = false;
						bWantsLadderDismount = false;
						Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
						return;
					}
				}
			}
		}

		bWantsLadderUse = false;
		bWantsLadderDismount = false;
	}

	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}
	DodgeLeft = FMath::Max(0.f, DodgeLeft - DeltaSeconds);
	DodgeCooldown = FMath::Max(0.f, DodgeCooldown - DeltaSeconds);
	if (bWantsDodge && CanDodge())
	{
		DodgeDirection = Acceleration.IsNearlyZero() ? -CharacterOwner->GetActorForwardVector() : Acceleration.GetSafeNormal2D();
		DodgeLeft = DodgeSeconds;
		DodgeCooldown = DodgeCooldownSeconds;
	}
	bWantsDodge = false;

	SlideLeft = bWantsToCrouch && IsMovingOnGround() && DodgeLeft <= 0.f ? FMath::Max(0.f, SlideLeft - DeltaSeconds) : 0.f;
	if (bSprintedLastMove && bWantsToCrouch && !bWantsProne && IsMovingOnGround() && DodgeLeft <= 0.f && Velocity.SizeSquared2D() > FMath::Square(MaxWalkSpeed))
	{
		SlideLeft = SlideSeconds;
		SlideDirection = Velocity.GetSafeNormal2D();
	}
	bSprintedLastMove = bWantsSprint && !bWantsToCrouch;
}

void UOutpostMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (IsClimbing())
	{
		return;
	}
	if (DodgeLeft > 0.f)
	{
		const float Speed = FMath::Lerp(MaxWalkSpeed, DodgeSpeed, DodgeLeft / DodgeSeconds);
		Velocity = FVector(DodgeDirection.X * Speed, DodgeDirection.Y * Speed, Velocity.Z);
		return;
	}
	if (SlideLeft > 0.f)
	{
		// Fast at first, then it runs out into the crouched walk.
		const float Speed = FMath::Lerp(MaxWalkSpeedCrouched, SlideSpeed, FMath::Sqrt(SlideLeft / SlideSeconds));
		Velocity = FVector(SlideDirection.X * Speed, SlideDirection.Y * Speed, Velocity.Z);
		return;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void UOutpostMovement::PhysCustom(float deltaTime, int32 Iterations)
{
	if (CustomMovementMode == static_cast<uint8>(EOutpostCustomMovement::Ladder))
	{
		PhysLadder(deltaTime, Iterations);
		return;
	}
	Super::PhysCustom(deltaTime, Iterations);
}

void UOutpostMovement::PhysLadder(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME || !HasValidData())
	{
		return;
	}

	EnsureActiveLadderResolved();
	FOutpostLadderDef Def;
	if (!GetActiveLadder(Def))
	{
		SetMovementMode(MOVE_Falling);
		return;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 92.f;
	const FVector CurrentLoc = UpdatedComponent->GetComponentLocation();
	const float CurrentFeetZ = CurrentLoc.Z - HalfHeight;

	if (bJustEnteredLadder)
	{
		bJustEnteredLadder = false;
		Velocity = FVector::ZeroVector;
		Acceleration = FVector::ZeroVector;
		return;
	}

	float EffectiveClimbInput = ClimbInput;
	if (bWaitForNeutralClimbInput)
	{
		if (ClimbInput <= 0.05f)
		{
			bWaitForNeutralClimbInput = false;
		}
		else
		{
			EffectiveClimbInput = 0.f;
		}
	}

	const FOutpostClimbStepResult Step = OutpostLadderRules::EvaluateClimbStep(Def, CurrentFeetZ, EffectiveClimbInput, DeltaTime);
	if (Step.Outcome == EOutpostClimbStepOutcome::ExitTop)
	{
		if (TryExitLadderTop(Def))
		{
			return;
		}
		// Top exit temporarily obstructed: hold safely at the top rung without falling or penetrating walls.
		const FVector HoldTop = OutpostLadderRules::ComputeClimbLocationForFeetZ(Def, Def.TopPoint.Z, HalfHeight);
		FHitResult HoldHit;
		SafeMoveUpdatedComponent(HoldTop - CurrentLoc, Def.ClimbForward.Rotation(), true, HoldHit);
		Velocity = FVector::ZeroVector;
		return;
	}
	if (Step.Outcome == EOutpostClimbStepOutcome::ExitBottom)
	{
		if (TryExitLadderBottom(Def))
		{
			return;
		}
		const FVector HoldBottom = OutpostLadderRules::ComputeClimbLocationForFeetZ(Def, Def.BottomPoint.Z, HalfHeight);
		FHitResult HoldHit;
		SafeMoveUpdatedComponent(HoldBottom - CurrentLoc, Def.ClimbForward.Rotation(), true, HoldHit);
		Velocity = FVector::ZeroVector;
		return;
	}

	const FVector TargetLoc = OutpostLadderRules::ComputeClimbLocationForFeetZ(Def, Step.NewFeetZ, HalfHeight);
	const FVector Delta = TargetLoc - CurrentLoc;
	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, Def.ClimbForward.Rotation(), true, Hit);

	if (Hit.IsValidBlockingHit())
	{
		// If descending directly into the floor, step off cleanly at the bottom.
		if (ClimbInput < -0.1f && Hit.ImpactNormal.Z > 0.7f)
		{
			if (TryExitLadderBottom(Def))
			{
				return;
			}
		}
		Velocity = FVector::ZeroVector;
	}
	else
	{
		Velocity = FVector(0.f, 0.f, Step.VelocityZ);
	}
	Acceleration = FVector::ZeroVector;
}
