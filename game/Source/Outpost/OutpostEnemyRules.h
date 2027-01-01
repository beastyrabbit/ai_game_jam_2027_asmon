#pragma once

#include "CoreMinimal.h"

enum class EOutpostEnemyBrainState : uint8
{
	Sleeping,
	Chasing,
	Attacking,
	Returning,
};

/** Pure, unit-testable enemy navigation and engagement rules for order 3. */
namespace OutpostEnemyRules
{
	/** Enemies sleep when no living player is within 100 m. */
	inline constexpr float SleepDistanceCm = 10000.f;

	/** Enemies return home, heal and become invulnerable when lured beyond 65 m from home. */
	inline constexpr float LeashDistanceCm = 6500.f;

	/** Distance to home considered returned. */
	inline constexpr float HomeArrivalRadiusCm = 220.f;

	/** Absolute time limit on returning home so an enemy can never remain permanently invulnerable. */
	inline constexpr double MaxReturnDurationSeconds = 15.0;

	/** Fraction of max health healed per second while returning home. */
	inline constexpr float ReturnHealFractionPerSecond = 0.35f;

	/** Maximum simultaneous enemies actively attacking the same player by default. */
	inline constexpr int32 DefaultMaxAttackersPerPlayer = 5;

	/** Alerted enemies keep tracking a sneaking player up to 3x their base notice radius. */
	inline constexpr float AlertedNoticeMultiplier = 3.f;

	/** Only reserve an attack slot once close enough with clear line of sight. */
	inline constexpr float AttackSlotAcquireMultiplier = 2.2f;
	inline constexpr float AttackSlotReleaseMultiplier = 2.8f;

	/** Minimum reduction in remaining path distance within StuckTimeoutSeconds before considered stuck. */
	inline constexpr float StuckMinMoveCm = 80.f;

	/** Goal shift large enough to reset path-progress tracking. */
	inline constexpr float StuckGoalResetDistanceCm = 250.f;

	/** Strictly below the 5 s acceptance limit so stuck enemies recover quickly. */
	inline constexpr double StuckTimeoutSeconds = 3.0;

	/** Backoff delays after failed pathfinding attempts so failed paths are never retried every tick. */
	inline constexpr double PathFailureBaseCooldownSeconds = 0.75;
	inline constexpr double PathFailureStepCooldownSeconds = 0.25;
	inline constexpr double PathFailureMaxCooldownSeconds = 1.5;

	/** Waypoint reach tolerances (2D + vertical, keeping multi-story ramps/galleries distinct). */
	inline constexpr float WaypointReachRadiusCm = 90.f;
	inline constexpr float WaypointReachZCm = 140.f;

	inline bool ShouldSleep(bool bHasLivingPlayer, float NearestPlayerDistanceCm)
	{
		return !bHasLivingPlayer || NearestPlayerDistanceCm > SleepDistanceCm;
	}

	inline bool CanNoticePlayer(float DistanceCm, float NoticeRadiusCm, bool bAlerted)
	{
		if (NoticeRadiusCm <= 0.f)
		{
			return false;
		}
		const float EffectiveRadius = NoticeRadiusCm * (bAlerted ? AlertedNoticeMultiplier : 1.f);
		return DistanceCm <= EffectiveRadius;
	}

	inline bool ShouldLeash(const FVector& CurrentLocation, const FVector& HomeLocation)
	{
		return FVector::DistSquared(CurrentLocation, HomeLocation) > FMath::Square(LeashDistanceCm);
	}

	inline bool HasReachedHome(const FVector& CurrentLocation, const FVector& HomeLocation)
	{
		return FVector::DistSquared(CurrentLocation, HomeLocation) <= FMath::Square(HomeArrivalRadiusCm);
	}

	inline bool HasReturnTimedOut(double Now, double ReturnStartedTime)
	{
		return ReturnStartedTime >= 0.0 && (Now - ReturnStartedTime) >= MaxReturnDurationSeconds;
	}

	inline float ComputeReturnHeal(float CurrentHealth, float MaxHealth, float DeltaSeconds)
	{
		if (MaxHealth <= 0.f || DeltaSeconds <= 0.f)
		{
			return CurrentHealth;
		}
		return FMath::Min(MaxHealth, CurrentHealth + MaxHealth * ReturnHealFractionPerSecond * DeltaSeconds);
	}

	inline bool CanClaimAttackSlot(int32 CurrentAttackersOnTarget, int32 MaxAttackersPerPlayer, bool bAlreadyClaimed)
	{
		if (bAlreadyClaimed)
		{
			return true;
		}
		return MaxAttackersPerPlayer <= 0 || CurrentAttackersOnTarget < MaxAttackersPerPlayer;
	}

	inline bool ShouldHoldAttackSlot(float DistanceCm, float AttackRangeCm, bool bHasLineOfSight, bool bHasReachablePath, bool bCurrentlyHeld)
	{
		if (!bHasLineOfSight || !bHasReachablePath)
		{
			return false;
		}
		const float Limit = AttackRangeCm * (bCurrentlyHeld ? AttackSlotReleaseMultiplier : AttackSlotAcquireMultiplier);
		return DistanceCm <= Limit;
	}

	inline double ComputePathFailureCooldown(int32 ConsecutiveFailures, double StaggerSeconds)
	{
		const int32 Steps = FMath::Max(0, ConsecutiveFailures - 1);
		const double Delay = FMath::Min(
			PathFailureMaxCooldownSeconds,
			PathFailureBaseCooldownSeconds + static_cast<double>(Steps) * PathFailureStepCooldownSeconds);
		return Delay + FMath::Max(0.0, StaggerSeconds);
	}

	inline float ComputeRemainingPathDistance(const FVector& CurrentLocation, const TArray<FVector>& PathPoints, int32 PathIndex, const FVector& Goal)
	{
		if (!PathPoints.IsValidIndex(PathIndex))
		{
			return FVector::Dist(CurrentLocation, Goal);
		}
		float Total = FVector::Dist(CurrentLocation, PathPoints[PathIndex]);
		for (int32 i = PathIndex; i + 1 < PathPoints.Num(); ++i)
		{
			Total += FVector::Dist(PathPoints[i], PathPoints[i + 1]);
		}
		Total += FVector::Dist(PathPoints.Last(), Goal);
		return Total;
	}

	/**
	 * Tracks monotonic progress along the path toward Goal.
	 * Oscillating back and forth by >= 80 cm does not reduce BestRemainingCm and is caught as stuck.
	 */
	inline bool UpdateProgressTracker(
		const FVector& Goal,
		float RemainingDistanceCm,
		double Now,
		FVector& InOutTrackedGoal,
		float& InOutBestRemainingCm,
		double& InOutLastProgressTime)
	{
		if (InOutLastProgressTime < 0.0
			|| FVector::DistSquared(Goal, InOutTrackedGoal) > FMath::Square(StuckGoalResetDistanceCm))
		{
			InOutTrackedGoal = Goal;
			InOutBestRemainingCm = RemainingDistanceCm;
			InOutLastProgressTime = Now;
			return false;
		}
		if (RemainingDistanceCm <= InOutBestRemainingCm - StuckMinMoveCm)
		{
			InOutBestRemainingCm = RemainingDistanceCm;
			InOutLastProgressTime = Now;
			return false;
		}
		return (Now - InOutLastProgressTime) >= StuckTimeoutSeconds;
	}

	/** Standoff spacing directive for ranged enemies (Spitter, Shooter, data-driven ranged forms). */
	enum class EStandoffMove : uint8
	{
		Retreat,
		HoldAndStrafe,
		Advance,
	};

	inline EStandoffMove EvaluateStandoffMove(float DistanceCm, float PreferredMinRangeCm, float PreferredMaxRangeCm, bool bHasLineOfSight)
	{
		if (!bHasLineOfSight)
		{
			return EStandoffMove::Advance;
		}
		if (PreferredMinRangeCm > 0.f && DistanceCm < PreferredMinRangeCm)
		{
			return EStandoffMove::Retreat;
		}
		if (PreferredMaxRangeCm > 0.f && DistanceCm > PreferredMaxRangeCm)
		{
			return EStandoffMove::Advance;
		}
		return EStandoffMove::HoldAndStrafe;
	}

	/** True when a data-driven attack can fire at TargetDistanceCm given its range and LOS requirement. */
	inline bool CanUseDataAttack(float TargetDistanceCm, float AttackMinRangeCm, float AttackMaxRangeCm, bool bRequireLos, bool bHasLos)
	{
		if (bRequireLos && !bHasLos)
		{
			return false;
		}
		return TargetDistanceCm >= AttackMinRangeCm && TargetDistanceCm <= AttackMaxRangeCm;
	}
}
