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

	/** Fraction of max health healed per second while returning home. */
	inline constexpr float ReturnHealFractionPerSecond = 0.35f;

	/** Maximum simultaneous enemies actively attacking the same player by default. */
	inline constexpr int32 DefaultMaxAttackersPerPlayer = 5;

	/** Minimum progress needed within StuckTimeoutSeconds before an enemy is considered stuck. */
	inline constexpr float StuckMinMoveCm = 80.f;

	/** Strictly below the 5 s acceptance limit so stuck enemies recover quickly. */
	inline constexpr double StuckTimeoutSeconds = 3.0;

	/** Waypoint reach tolerances (2D + vertical, keeping multi-story ramps/galleries distinct). */
	inline constexpr float WaypointReachRadiusCm = 90.f;
	inline constexpr float WaypointReachZCm = 140.f;

	inline bool ShouldSleep(bool bHasLivingPlayer, float NearestPlayerDistanceCm)
	{
		return !bHasLivingPlayer || NearestPlayerDistanceCm > SleepDistanceCm;
	}

	inline bool ShouldLeash(const FVector& CurrentLocation, const FVector& HomeLocation)
	{
		return FVector::DistSquared(CurrentLocation, HomeLocation) > FMath::Square(LeashDistanceCm);
	}

	inline bool HasReachedHome(const FVector& CurrentLocation, const FVector& HomeLocation)
	{
		return FVector::DistSquared(CurrentLocation, HomeLocation) <= FMath::Square(HomeArrivalRadiusCm);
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

	/** Updates the stuck anchor and returns true once the enemy has failed to make progress for StuckTimeoutSeconds. */
	inline bool UpdateStuckTracker(const FVector& CurrentLocation, double Now, FVector& InOutAnchor, double& InOutSinceTime)
	{
		if (InOutSinceTime < 0.0 || FVector::DistSquared(CurrentLocation, InOutAnchor) >= FMath::Square(StuckMinMoveCm))
		{
			InOutAnchor = CurrentLocation;
			InOutSinceTime = Now;
			return false;
		}
		return (Now - InOutSinceTime) >= StuckTimeoutSeconds;
	}
}
