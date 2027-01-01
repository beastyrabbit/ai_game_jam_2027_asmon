#include "OutpostMovement.h"

#include "GameFramework/Character.h"

namespace
{
	constexpr float DodgeSeconds = 0.42f;
	constexpr float DodgeCooldownSeconds = 0.75f;
	constexpr float DodgeSpeed = 1280.f;
	constexpr float SlideSeconds = 0.8f;
	constexpr float SlideSpeed = 1180.f;
}

class FOutpostSavedMove : public FSavedMove_Character
{
public:
	using Super = FSavedMove_Character;

	virtual void Clear() override
	{
		Super::Clear();
		bDodge = bSprint = bAim = bProne = false;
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
			&& bSprintedLastMove == Other->bSprintedLastMove
			&& DodgeLeft <= 0.f && Other->DodgeLeft <= 0.f && SlideLeft <= 0.f && Other->SlideLeft <= 0.f && Super::CanCombineWith(NewMove, Character, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& Data) override
	{
		Super::SetMoveFor(Character, InDeltaTime, NewAccel, Data);
		const UOutpostMovement* Move = CastChecked<UOutpostMovement>(Character->GetCharacterMovement());
		bDodge = Move->bWantsDodge;
		bSprint = Move->bWantsSprint;
		bAim = Move->bWantsAim;
		bProne = Move->bWantsProne;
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
		Move->DodgeLeft = DodgeLeft;
		Move->DodgeCooldown = DodgeCooldown;
		Move->DodgeDirection = DodgeDirection;
		Move->bSprintedLastMove = bSprintedLastMove;
		Move->SlideLeft = SlideLeft;
		Move->SlideDirection = SlideDirection;
	}

private:
	bool bDodge = false;
	bool bSprint = false;
	bool bAim = false;
	bool bProne = false;
	float DodgeLeft = 0.f;
	float DodgeCooldown = 0.f;
	FVector DodgeDirection = FVector::ForwardVector;
	bool bSprintedLastMove = false;
	float SlideLeft = 0.f;
	FVector SlideDirection = FVector::ForwardVector;
};

class FOutpostPredictionData : public FNetworkPredictionData_Client_Character
{
public:
	using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;
	virtual FSavedMovePtr AllocateNewMove() override { return MakeShared<FOutpostSavedMove>(); }
};

UOutpostMovement::UOutpostMovement()
{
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

float UOutpostMovement::GetMaxSpeed() const
{
	if (DodgeLeft > 0.f)
	{
		return DodgeSpeed;
	}
	if (SlideLeft > 0.f)
	{
		return SlideSpeed;
	}
	const float Base = Super::GetMaxSpeed();
	if (IsCrouching())
	{
		return (IsProne() ? 110.f : Base) * (bWantsAim ? 0.8f : 1.f);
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

FNetworkPredictionData_Client* UOutpostMovement::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		const_cast<UOutpostMovement*>(this)->ClientPredictionData = new FOutpostPredictionData(*this);
	}
	return ClientPredictionData;
}

void UOutpostMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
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
