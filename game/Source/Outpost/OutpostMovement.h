#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "OutpostLadder.h"
#include "OutpostMovement.generated.h"

/** Custom movement sub-modes for MOVE_Custom (replicated natively via UCharacterMovementComponent::CustomMovementMode). */
UENUM()
enum class EOutpostCustomMovement : uint8
{
	None = 0,
	Ladder = 1
};

/** Extends Unreal's packed client->server movement RPC with ladder inputs (all four custom compressed flags are already taken). */
struct FOutpostNetworkMoveData : public FCharacterNetworkMoveData
{
	using Super = FCharacterNetworkMoveData;

	static constexpr uint8 FlagUse = 0x01;
	static constexpr uint8 FlagDismount = 0x02;

	uint8 LadderActionFlags = 0;
	int8 QuantizedClimbInput = 0;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

struct FOutpostNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FOutpostNetworkMoveDataContainer()
	{
		NewMoveData = &OutpostMoves[0];
		PendingMoveData = &OutpostMoves[1];
		OldMoveData = &OutpostMoves[2];
	}

private:
	FOutpostNetworkMoveData OutpostMoves[3];
};

/** Adds sprint, dodge, slide and ladder climbing to the engine's predicted movement, so all react at once and stay in step with the server. */
UCLASS()
class UOutpostMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UOutpostMovement();

	void RequestDodge() { bWantsDodge = true; }
	void SetSprinting(bool bSprint) { bWantsSprint = bSprint; }
	void SetAiming(bool bAim) { bWantsAim = bAim; }
	bool IsAiming() const { return bWantsAim; }
	/** Lying down uses the crouched capsule and is predicted the same way. */
	void SetStance(bool bCrouch, bool bProne) { bWantsToCrouch = bCrouch || bProne; bWantsProne = bProne; }
	bool IsProne() const { return bWantsProne && IsCrouching(); }
	bool IsDodging() const { return DodgeLeft > 0.f; }
	bool IsSliding() const { return SlideLeft > 0.f; }
	bool CanDodge() const { return !IsClimbing() && DodgeCooldown <= 0.f && IsMovingOnGround(); }
	/** Returns 0 while dodging, refills linearly from 0 to 1 over the dodge cooldown. */
	float GetDodgeCharge() const;
	bool IsSprinting() const { return !IsClimbing() && bWantsSprint && !bWantsAim && Velocity.SizeSquared2D() > FMath::Square(300.f); }

	/** Ladder climbing controls (predicted via MOVE_Custom + FOutpostNetworkMoveData). */
	void SetClimbInput(float InClimbInput)
	{
		const int32 Quantized = FMath::Clamp(FMath::RoundToInt(FMath::Clamp(InClimbInput, -1.f, 1.f) * 100.f), -100, 100);
		ClimbInput = static_cast<float>(Quantized) / 100.f;
	}
	float GetClimbInput() const { return ClimbInput; }
	void RequestLadderUse() { bWantsLadderUse = true; }
	void RequestLadderDismount() { bWantsLadderDismount = true; }
	bool IsClimbing() const { return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(EOutpostCustomMovement::Ladder); }
	int32 GetActiveLadderId() const { return ActiveLadderId; }
	bool GetActiveLadder(FOutpostLadderDef& OutDef) const;
	float GetLadderRemountCooldown() const { return LadderRemountCooldown; }

	/** Immediately drops the character from a ladder (used on server when hit by enemies or killed). */
	void ForceDismountFromLadder(bool bFromDamage);

	/** Deterministic mount helper (also used by automated tests). */
	bool TryMountLadderImmediate(int32 LadderId, EOutpostLadderEntrySide Side);

	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void PhysCustom(float deltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

private:
	friend class FOutpostSavedMove;

	void PhysLadder(float DeltaTime, int32 Iterations);
	bool EnterLadder(const FOutpostLadderDef& Def, EOutpostLadderEntrySide Side);
	bool TryExitLadderTop(const FOutpostLadderDef& Def);
	bool TryExitLadderBottom(const FOutpostLadderDef& Def);
	void DismountJumpOff(const FOutpostLadderDef& Def, bool bFromDamage);
	bool FindSafeExitSpot(const TArray<FVector>& Candidates, float MinValidZ, FVector& OutLocation) const;
	void EnsureActiveLadderResolved();
	void ApplyLadderCollisionOverlap(bool bEnableOverlap);

	FOutpostNetworkMoveDataContainer OutpostMoveDataContainer;

	uint8 bWantsDodge : 1 = false;
	uint8 bWantsSprint : 1 = false;
	uint8 bWantsAim : 1 = false;
	uint8 bWantsProne : 1 = false;
	uint8 bWantsLadderUse : 1 = false;
	uint8 bWantsLadderDismount : 1 = false;
	/** Set when mounting from the top with forward held so holding W does not immediately climb back off the top. */
	uint8 bWaitForNeutralClimbInput : 1 = false;
	/** Holds entry position on the mount tick so ClimbInput can sync from the character before clearing neutral wait. */
	uint8 bJustEnteredLadder : 1 = false;
	uint8 bSavedPawnCollisionValid : 1 = false;
	ECollisionResponse SavedPawnCollisionResponse = ECR_Block;
	float DodgeLeft = 0.f;
	float DodgeCooldown = 0.f;
	FVector DodgeDirection = FVector::ForwardVector;
	/** Crouching out of a sprint turns into a slide. */
	bool bSprintedLastMove = false;
	float SlideLeft = 0.f;
	FVector SlideDirection = FVector::ForwardVector;
	float ClimbInput = 0.f;
	int32 ActiveLadderId = INDEX_NONE;
	float LadderRemountCooldown = 0.f;
};
