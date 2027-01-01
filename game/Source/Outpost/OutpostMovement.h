#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OutpostMovement.generated.h"

/** Adds sprint and dodge to the engine's predicted movement, so both react at once and stay in step with the server. */
UCLASS()
class UOutpostMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UOutpostMovement();

	void RequestDodge() { bWantsDodge = true; }
	void SetSprinting(bool bSprint) { bWantsSprint = bSprint; }
	void SetAiming(bool bAim) { bWantsAim = bAim; }
	/** Lying down uses the crouched capsule and is predicted the same way. */
	void SetStance(bool bCrouch, bool bProne) { bWantsToCrouch = bCrouch || bProne; bWantsProne = bProne; }
	bool IsProne() const { return bWantsProne && IsCrouching(); }
	bool IsDodging() const { return DodgeLeft > 0.f; }
	bool IsSliding() const { return SlideLeft > 0.f; }
	bool CanDodge() const { return DodgeCooldown <= 0.f && IsMovingOnGround(); }
	/** Returns 0 while dodging, refills linearly from 0 to 1 over the dodge cooldown. */
	float GetDodgeCharge() const;
	bool IsSprinting() const { return bWantsSprint && !bWantsAim && Velocity.SizeSquared2D() > FMath::Square(300.f); }

	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

private:
	friend class FOutpostSavedMove;

	uint8 bWantsDodge : 1 = false;
	uint8 bWantsSprint : 1 = false;
	uint8 bWantsAim : 1 = false;
	uint8 bWantsProne : 1 = false;
	float DodgeLeft = 0.f;
	float DodgeCooldown = 0.f;
	FVector DodgeDirection = FVector::ForwardVector;
	/** Crouching out of a sprint turns into a slide. */
	bool bSprintedLastMove = false;
	float SlideLeft = 0.f;
	FVector SlideDirection = FVector::ForwardVector;
};
