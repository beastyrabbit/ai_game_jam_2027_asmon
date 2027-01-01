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

	// --- Auftrag I6 (I6a Gespräch & I6b Tod mit Rettungsdrohne) shared actor-tag contract ---
	/** Tag on the personal Rescue Drone actor (enemies and bosses ignore it completely). */
	inline const FName RescueDroneTag(TEXT("Outpost.RescueDrone"));
	inline const FName RescueDroneShortTag(TEXT("RescueDrone"));
	/** Tag on a downed player lying on the ground waiting for Serum or ally revive. */
	inline const FName DownedPlayerTag(TEXT("Outpost.Player.Downed"));
	inline const FName DownedPlayerShortTag(TEXT("Player.Downed"));
	/** Tag on a player currently in a safe-zone main dialog (I6a: cannot be hit). */
	inline const FName DialogProtectedTag(TEXT("Outpost.Player.InDialog"));
	inline const FName DialogProtectedShortTag(TEXT("Player.InDialog"));
	/** Tag on a player during the 3-second invulnerability window after standing up with Serum (I6b). */
	inline const FName SerumProtectedTag(TEXT("Outpost.Player.SerumProtected"));

	inline bool HasRescueDroneTag(const TArray<FName>& ActorTags)
	{
		return ActorTags.Contains(RescueDroneTag) || ActorTags.Contains(RescueDroneShortTag);
	}

	inline bool HasDownedTag(const TArray<FName>& ActorTags)
	{
		return ActorTags.Contains(DownedPlayerTag) || ActorTags.Contains(DownedPlayerShortTag);
	}

	inline bool HasDamageProtectionTag(const TArray<FName>& ActorTags)
	{
		return ActorTags.Contains(DialogProtectedTag)
			|| ActorTags.Contains(DialogProtectedShortTag)
			|| ActorTags.Contains(SerumProtectedTag);
	}

	/** True when an AOutpostCharacter is standing and targetable by enemies/bosses (never a drone, downed, or in safe dialog). */
	inline bool IsStandingCombatTarget(bool bIsAlive, const TArray<FName>& ActorTags)
	{
		if (!bIsAlive || HasRescueDroneTag(ActorTags) || HasDownedTag(ActorTags))
		{
			return false;
		}
		if (ActorTags.Contains(DialogProtectedTag) || ActorTags.Contains(DialogProtectedShortTag))
		{
			return false;
		}
		return true;
	}

	/** True when an AOutpostCharacter counts as downed/lying on the ground for I6b boss-restart evaluation. */
	inline bool IsDownedPlayerState(bool bIsAlive, const TArray<FName>& ActorTags)
	{
		if (HasRescueDroneTag(ActorTags))
		{
			return false;
		}
		return !bIsAlive || HasDownedTag(ActorTags);
	}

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

	/**
	 * Ranged attackers only claim an attack slot when inside actual weapon range, with clear LOS,
	 * and genuinely ready to engage (never from 70 m away or while hiding/repositioning/on long cooldown).
	 */
	inline bool ShouldHoldRangedAttackSlot(float DistanceCm, float MaxAttackRangeCm, bool bHasLineOfSight, bool bReadyToEngage)
	{
		return bHasLineOfSight && bReadyToEngage && MaxAttackRangeCm > 0.f && DistanceCm <= MaxAttackRangeCm;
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

	/** Minimum number of broken plates/legs on death that counts as dismembered without extra corpse shots. */
	inline constexpr int32 DismemberBrokenPartsThreshold = 3;

	/** Default health fraction restored when a Shepherd completes a revival. */
	inline constexpr float DefaultReviveHealthFraction = 0.65f;

	/** Maximum times a single enemy can ever be revived so waves always terminate cleanly. */
	inline constexpr int32 MaxRevivesPerEnemy = 1;

	/** Maximum corpse age in seconds eligible for revival (older corpses cannot be raised). */
	inline constexpr double MaxCorpseReviveAgeSeconds = 20.0;

	/** Minimum distance a Shooter must relocate when changing cover positions after a burst. */
	inline constexpr float MinShooterRepositionDistanceCm = 450.f;

	/** Timeout for a Shooter stuck waiting/peeking without a clean firing angle before changing tactics. */
	inline constexpr double ShooterPhaseTimeoutSeconds = 3.5;

	inline int32 CountBrokenLimbs(uint16 BrokenPartsMask, int32 FirstLimbBit, int32 EndLimbBit)
	{
		int32 Count = 0;
		for (int32 Bit = FirstLimbBit; Bit < EndLimbBit; ++Bit)
		{
			if ((BrokenPartsMask & (1u << Bit)) != 0)
			{
				Count++;
			}
		}
		return Count;
	}

	/** True when a killing blow's overkill or cumulative broken parts immediately dismembers the body. */
	inline bool ShouldDismemberOnDeath(float OverkillDamage, int32 BrokenLimbCount, float DismemberDamageThreshold)
	{
		if (BrokenLimbCount >= DismemberBrokenPartsThreshold)
		{
			return true;
		}
		return DismemberDamageThreshold > 0.f && OverkillDamage >= DismemberDamageThreshold;
	}

	/** A Shepherd can only revive while its role permits revival AND its shoulder Amber Capsule is intact. */
	inline bool CanShepherdRevive(bool bDefCanRevive, bool bCapsuleIntact)
	{
		return bDefCanRevive && bCapsuleIntact;
	}

	/**
	 * Dismembered bodies, other Shepherds, already-revived enemies (ReviveCount >= 1),
	 * and corpses older than 20 seconds can never be revived.
	 */
	inline bool CanCorpseBeRevived(
		bool bDead,
		bool bDismembered,
		bool bTargetIsShepherd,
		bool bAlreadyClaimedByReviver,
		int32 ReviveCount = 0,
		double CorpseAgeSeconds = 0.0)
	{
		return bDead
			&& !bDismembered
			&& !bTargetIsShepherd
			&& !bAlreadyClaimedByReviver
			&& ReviveCount < MaxRevivesPerEnemy
			&& CorpseAgeSeconds >= 0.0
			&& CorpseAgeSeconds <= MaxCorpseReviveAgeSeconds;
	}

	inline bool ShouldShooterReposition(int32 ShotsFromCurrentSpot, int32 ShotsBeforeReposition)
	{
		return ShotsBeforeReposition > 0 && ShotsFromCurrentSpot >= ShotsBeforeReposition;
	}

	/**
	 * Scores a candidate cover position for a Shooter.
	 * Returns < 0 when disqualified (out of range, or too close to PreviousCoverPos when relocating).
	 */
	inline float ScoreCoverSpot(
		const FVector& CandidatePos,
		const FVector& EnemyPos,
		const FVector& TargetPos,
		const FVector& PreviousCoverPos,
		float PreferredMinRangeCm,
		float PreferredMaxRangeCm,
		bool bBlocksCrouchLos,
		bool bHasPeekLos,
		bool bForceRelocate)
	{
		const float DistToTarget = FVector::Dist2D(CandidatePos, TargetPos);
		const float MinAllowed = FMath::Max(250.f, PreferredMinRangeCm * 0.65f);
		const float MaxAllowed = FMath::Max(MinAllowed + 300.f, PreferredMaxRangeCm * 1.15f);
		if (DistToTarget < MinAllowed || DistToTarget > MaxAllowed)
		{
			return -1e9f;
		}
		if (bForceRelocate && FVector::Dist2D(CandidatePos, PreviousCoverPos) < MinShooterRepositionDistanceCm)
		{
			return -1e9f;
		}

		float Score = 100.f;
		if (bBlocksCrouchLos)
		{
			Score += 320.f;
		}
		if (bHasPeekLos)
		{
			Score += 180.f;
		}
		const float IdealDist = 0.5f * (PreferredMinRangeCm + PreferredMaxRangeCm);
		Score -= FMath::Abs(DistToTarget - IdealDist) * 0.08f;
		Score -= FVector::Dist2D(CandidatePos, EnemyPos) * 0.12f;
		if (bForceRelocate)
		{
			Score += FMath::Min(800.f, FVector::Dist2D(CandidatePos, PreviousCoverPos)) * 0.15f;
		}
		return Score;
	}

	/**
	 * Computes an intermediate flanking approach waypoint so pursuing groups fan out
	 * around the player instead of running in a single-file line.
	 */
	inline FVector ComputeFlankApproachPoint(
		const FVector& EnemyPos,
		const FVector& TargetPos,
		uint32 EnemySeed,
		float FlankWeight,
		float AttackRangeCm)
	{
		const float ClampedWeight = FMath::Clamp(FlankWeight, 0.f, 1.f);
		if (ClampedWeight <= KINDA_SMALL_NUMBER)
		{
			return TargetPos;
		}
		const FVector FromTarget = EnemyPos - TargetPos;
		const float Dist2D = FromTarget.Size2D();
		const float DirectThreshold = FMath::Max(320.f, AttackRangeCm * 1.5f);
		if (Dist2D <= DirectThreshold)
		{
			return TargetPos;
		}

		static constexpr float FlankAnglesDeg[] = { 32.f, -32.f, 56.f, -56.f, 78.f, -78.f };
		const float BaseAngle = FlankAnglesDeg[EnemySeed % UE_ARRAY_COUNT(FlankAnglesDeg)];
		// Taper the angle smoothly down to 0 as the enemy closes into DirectThreshold.
		const float Taper = FMath::Clamp((Dist2D - DirectThreshold) / 700.f, 0.f, 1.f);
		const float AngleDeg = BaseAngle * ClampedWeight * Taper;

		const FVector Radial2D = FromTarget.GetSafeNormal2D();
		const FVector Rotated = Radial2D.RotateAngleAxis(AngleDeg, FVector::UpVector);
		const float RingDist = FMath::Clamp(Dist2D * 0.58f, 240.f, 900.f);
		return FVector(TargetPos.X + Rotated.X * RingDist, TargetPos.Y + Rotated.Y * RingDist, TargetPos.Z);
	}

	/**
	 * Computes a lateral sidestep vector when another ally is directly ahead in the travel cone,
	 * breaking up single-file conga lines during group pursuit.
	 */
	inline FVector ComputeCongaAvoidanceVector(
		const FVector& SelfPos,
		const FVector& OtherPos,
		const FVector& MoveDir2D,
		uint32 SelfSeed)
	{
		const FVector ToOther = OtherPos - SelfPos;
		if (FMath::Abs(ToOther.Z) > 120.f)
		{
			return FVector::ZeroVector;
		}
		const float Dist2D = ToOther.Size2D();
		if (Dist2D <= 1.f || Dist2D >= 260.f)
		{
			return FVector::ZeroVector;
		}
		const FVector DirToOther = ToOther.GetSafeNormal2D();
		const float AheadDot = FVector::DotProduct(MoveDir2D, DirToOther);
		if (AheadDot <= 0.65f)
		{
			return FVector::ZeroVector;
		}
		const FVector Right = FVector::CrossProduct(FVector::UpVector, MoveDir2D).GetSafeNormal2D();
		const float SideCross = FVector::DotProduct(Right, DirToOther);
		const float SteerSign = FMath::Abs(SideCross) > 0.08f ? (SideCross > 0.f ? -1.f : 1.f) : ((SelfSeed % 2 == 0) ? 1.f : -1.f);
		const float Strength = (1.f - Dist2D / 260.f) * AheadDot * 1.15f;
		return Right * (SteerSign * Strength);
	}
}
