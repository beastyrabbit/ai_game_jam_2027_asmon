#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostLadder.generated.h"

/** Side from which a character mounts a ladder. */
UENUM()
enum class EOutpostLadderEntrySide : uint8
{
	None = 0,
	Bottom = 1,
	Top = 2
};

/** Outcome of one deterministic ladder climb step. */
UENUM()
enum class EOutpostClimbStepOutcome : uint8
{
	Continue = 0,
	ExitTop = 1,
	ExitBottom = 2
};

/** Pure definition of a climbable vertical ladder derived from graybox.json (outside.ladder). */
struct FOutpostLadderDef
{
	int32 LadderId = INDEX_NONE;
	/** Foot position at the bottom, standing in front of the rungs (XY defines the vertical climb line). */
	FVector BottomPoint = FVector::ZeroVector;
	/** Foot position at the top walkway/ledge where the player steps off safely. */
	FVector TopPoint = FVector::ZeroVector;
	/** Horizontal unit vector pointing from the climb line toward the ladder / top walkway. */
	FVector ClimbForward = FVector::ForwardVector;
	/** Horizontal unit vector pointing away from the ladder / tower into open space. */
	FVector ClimbOutNormal = -FVector::ForwardVector;
	/** Half-width of the climbable entry corridor perpendicular to ClimbForward. */
	float HalfWidthCm = 90.f;
	/** Entry radius around the bottom foot point. */
	float BottomTriggerRadiusCm = 130.f;
	/** Entry radius around the top walkway point. */
	float TopTriggerRadiusCm = 140.f;
	/** Climbing speed upwards in cm/s (5600 cm / 350 cm/s = 16.0 s). */
	float ClimbUpSpeedCmPerSec = 350.f;
	/** Climbing speed downwards in cm/s (5600 cm / 420 cm/s = 13.33 s). */
	float ClimbDownSpeedCmPerSec = 420.f;

	bool IsValid() const
	{
		return LadderId != INDEX_NONE && TopPoint.Z > BottomPoint.Z + 50.f;
	}

	float HeightCm() const
	{
		return FMath::Max(0.f, TopPoint.Z - BottomPoint.Z);
	}
};

struct FOutpostClimbStepResult
{
	EOutpostClimbStepOutcome Outcome = EOutpostClimbStepOutcome::Continue;
	float NewFeetZ = 0.f;
	float VelocityZ = 0.f;
};

/** Pure, unit-testable rules for ladder geometry, mounting, stepping, dismounting, and keeping the camera outside the tower. */
namespace OutpostLadderRules
{
	constexpr float DefaultClimbUpSpeedCmPerSec = 350.f;
	constexpr float DefaultClimbDownSpeedCmPerSec = 420.f;
	constexpr float DefaultRemountCooldownSeconds = 0.45f;
	constexpr float DamageRemountCooldownSeconds = 0.65f;
	constexpr float JumpOffBackSpeedCmPerSec = 260.f;
	constexpr float JumpOffUpSpeedCmPerSec = 220.f;
	constexpr float KnockOffBackSpeedCmPerSec = 320.f;
	constexpr float KnockOffUpSpeedCmPerSec = 120.f;
	constexpr float TopExitMarginCm = 12.f;
	constexpr float BottomExitMarginCm = 8.f;
	constexpr float TopEntryOffsetBelowTopCm = 70.f;
	constexpr float BottomEntryOffsetAboveBottomCm = 15.f;
	constexpr float LadderPlaneForwardOffsetCm = 50.f;
	constexpr float CameraOutsideClearanceCm = 25.f;
	/** Capsule diameter (2 * 36 cm = 72 cm) plus safety margin so two players always stand side-by-side cleanly. */
	constexpr float DefaultCapsuleRadiusCm = 36.f;
	constexpr float ExitSideBySideClearanceCm = 18.f;
	constexpr float MinSideBySideExitSpacingCm = DefaultCapsuleRadiusCm * 2.f + ExitSideBySideClearanceCm; // 90 cm >= 72 cm

	/** Builds a ladder definition from the two [Bottom, Top] foot coordinates in graybox.json. */
	bool BuildFromEndpoints(int32 LadderId, const FVector& BottomPoint, const FVector& TopPoint, FOutpostLadderDef& OutDef);

	/** World capsule center on the vertical climb line for a given foot Z height. */
	FVector ComputeClimbLocationForFeetZ(const FOutpostLadderDef& Def, float FeetZ, float CapsuleHalfHeight);

	/** Initial foot Z when mounting from the bottom (slightly above ground so step 1 does not immediately dismount). */
	float ComputeBottomEntryFeetZ(const FOutpostLadderDef& Def);

	/** Initial foot Z when mounting from the top walkway (safely below top exit threshold). */
	float ComputeTopEntryFeetZ(const FOutpostLadderDef& Def, float CapsuleHalfHeight);

	/** Safe standing capsule center on the top walkway. */
	FVector ComputeTopExitLocation(const FOutpostLadderDef& Def, float CapsuleHalfHeight);

	/** Safe standing capsule center at the bottom in front of the ladder. */
	FVector ComputeBottomExitLocation(const FOutpostLadderDef& Def, float CapsuleHalfHeight);

	/** Candidate exit spots on the top walkway (center first, then lateral offsets so two players never stack). */
	void BuildTopExitCandidates(const FOutpostLadderDef& Def, float CapsuleHalfHeight, TArray<FVector>& OutCandidates);

	/** Candidate exit spots at the bottom (center first, then back/lateral offsets). */
	void BuildBottomExitCandidates(const FOutpostLadderDef& Def, float CapsuleHalfHeight, TArray<FVector>& OutCandidates);

	/** Evaluates whether a character at ActorLocation can mount Def from the bottom or top. */
	bool EvaluateMountCandidate(
		const FOutpostLadderDef& Def,
		const FVector& ActorLocation,
		float CapsuleHalfHeight,
		const FVector& ViewForward2D,
		float ForwardInput,
		bool bExplicitUse,
		bool bAllowAutoMount,
		EOutpostLadderEntrySide& OutSide);

	/** Advances one deterministic climb step. Safe for large delta times (lag spikes) without overshooting or sticking. */
	FOutpostClimbStepResult EvaluateClimbStep(
		const FOutpostLadderDef& Def,
		float CurrentFeetZ,
		float ClimbInput,
		float DeltaSeconds);

	/** Computes launch velocity away from the ladder on jump-off, dodge-off, or enemy knock-off. */
	FVector ComputeJumpOffVelocity(const FOutpostLadderDef& Def, bool bFromDamage);

	/** Returns the full traversal duration from bottom to top (or top to bottom) in seconds. */
	float ComputeClimbDurationSeconds(const FOutpostLadderDef& Def, bool bGoingUp);

	/**
	 * Clamps the spring-arm length so the camera can never cross the ladder plane toward the tower,
	 * regardless of yaw/pitch look angle.
	 */
	float ClampCameraArmOutsideTower(
		const FOutpostLadderDef& Def,
		const FVector& ArmPivotWorld,
		const FVector& ArmDirectionWorld,
		float DesiredArmLength);
}

/**
 * World-scoped registry of climbable ladders (populated identically on server and clients from graybox.json).
 * Sharing deterministic LadderIds avoids spawn-replication races during predicted climbing.
 */
UCLASS()
class UOutpostLadderSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostLadderSubsystem* Find(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Populates the ladder list from UOutpostGrayboxData::Outside().Ladder (idempotent). */
	void LoadFromGraybox();

	/** Clears all registered ladders (used in shooting range or test teardown). */
	void ClearLadders();

	/** Replaces the ladder list explicitly (used by automated tests). */
	void SetLaddersForTests(const TArray<FOutpostLadderDef>& InLadders);

	const TArray<FOutpostLadderDef>& GetLadders() const { return Ladders; }
	const FOutpostLadderDef* FindLadderById(int32 LadderId) const;
	const FOutpostLadderDef* FindNearestLadder(const FVector& ActorLocation, float MaxDistance2D = 260.f) const;
	const FOutpostLadderDef* FindBestMountLadder(
		const FVector& ActorLocation,
		float CapsuleHalfHeight,
		const FVector& ViewForward2D,
		float ForwardInput,
		bool bExplicitUse,
		bool bAllowAutoMount,
		EOutpostLadderEntrySide& OutSide) const;

private:
	TArray<FOutpostLadderDef> Ladders;
};
