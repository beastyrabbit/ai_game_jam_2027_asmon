#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "OutpostData.h"
#include "UObject/SoftObjectPath.h"
#include "OutpostEnemyAnim.generated.h"

class AOutpostEnemy;
class UAnimSequence;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
struct FAnimUpdateRateParameters;

/** Base locomotion clip selection driven by ground speed and charge state. */
UENUM()
enum class EOutpostLocomotionClip : uint8
{
	Idle = 0,
	Walk = 1,
	Run = 2,
	ChargeRun = 3,
};

/** Full-body action / hit-reaction overlay states mapped directly to imported beetle clips. */
UENUM()
enum class EOutpostEnemyActionClip : uint8
{
	None = 0,
	ChargeWarn = 1,
	AttackLunge = 2,
	Spit = 3,
	RamStuck = 4,
	HitFront = 5,
	HitLeft = 6,
	HitRight = 7,
	Stagger = 8,
	Death = 9,
};

/** Pure, unit-testable animation, secondary-motion, Foot IK (U5) and URO/LOD rules for real enemy models. */
namespace OutpostEnemyAnimRules
{
	inline constexpr int32 MaxFootIkLegs = 6;
	inline constexpr int32 MaxFootIkTracesPerBeetlePerTick = 2;
	inline constexpr int32 DefaultMaxFootIkTracesPerFrame = 24;
	inline constexpr int32 DefaultMaxDetachedDebris = 48;
	inline constexpr int32 ReducedEffectsMaxDetachedDebris = 16;
	inline constexpr float DetachedDebrisLifetimeSeconds = 6.0f;
	inline constexpr float DetachedDebrisFadeSeconds = 1.5f;
	inline constexpr float FootIkMaxOffsetCm = 42.f;

	/** Smooth scale fade-out curve for client-only detached debris pieces (1.0 until FadeStart, easing to 0.0 at LifeSeconds). */
	inline float ComputeDebrisFadeScaleFactor(float AgeSeconds, float LifeSeconds = DetachedDebrisLifetimeSeconds, float FadeSeconds = DetachedDebrisFadeSeconds)
	{
		const float SafeLife = FMath::Max(0.2f, LifeSeconds);
		const float SafeFade = FMath::Clamp(FadeSeconds, 0.1f, SafeLife);
		const float FadeStart = SafeLife - SafeFade;
		if (AgeSeconds <= FadeStart)
		{
			return 1.f;
		}
		const float T = FMath::Clamp((AgeSeconds - FadeStart) / SafeFade, 0.f, 1.f);
		return FMath::Max(0.01f, 1.f - (T * T * (3.f - 2.f * T)));
	}

	/**
	 * Evaluates BroodEgg02's 24-frame (0.8 s @ 30 Hz) pulse curve from JSON keyframes, accelerating smoothly
	 * as hatch approaches (1.0x -> 1.85x speed) so players clearly read imminent hatching danger.
	 */
	inline void EvaluateEggPulse(
		const TArray<FOutpostEggPulseKeyDef>& Keys,
		float Fps,
		float TimeRemainingSec,
		float PulseWindowSec,
		float& OutScaleXY,
		float& OutScaleZ,
		float& OutEmission,
		float& OutSpeedMultiplier)
	{
		const float BaseEmission = Keys.Num() > 0 ? Keys[0].Emission : 1.6f;
		OutScaleXY = 1.f;
		OutScaleZ = 1.f;
		OutEmission = BaseEmission;
		OutSpeedMultiplier = 1.f;

		const float SafeWindow = FMath::Max(0.4f, PulseWindowSec);
		if (TimeRemainingSec >= SafeWindow)
		{
			return;
		}
		const float ClampedRem = FMath::Clamp(TimeRemainingSec, 0.f, SafeWindow);
		const float ElapsedInWindow = SafeWindow - ClampedRem;
		const float Urgency01 = FMath::Clamp(ElapsedInWindow / SafeWindow, 0.f, 1.f);
		// Monotonic integral of instantaneous speed (1 + 0.85 * u^2) -> never steps backward while accelerating!
		OutSpeedMultiplier = 1.f + 0.85f * Urgency01 * Urgency01;
		const float PhaseSeconds = ElapsedInWindow * (1.f + (0.85f / 3.f) * Urgency01 * Urgency01);

		const float SafeFps = Fps > 1.f ? Fps : 30.f;
		if (Keys.Num() >= 2)
		{
			const float MaxFrame = static_cast<float>(FMath::Max(1, Keys.Last().Frame));
			const float CycleSec = MaxFrame / SafeFps;
			const float CycleFrame = FMath::Fmod(PhaseSeconds, CycleSec) * SafeFps;

			int32 Lo = 0;
			int32 Hi = 1;
			for (int32 i = 0; i + 1 < Keys.Num(); ++i)
			{
				if (CycleFrame >= static_cast<float>(Keys[i].Frame) && CycleFrame <= static_cast<float>(Keys[i + 1].Frame))
				{
					Lo = i;
					Hi = i + 1;
					break;
				}
			}
			const float Span = FMath::Max(1e-4f, static_cast<float>(Keys[Hi].Frame - Keys[Lo].Frame));
			const float Alpha = FMath::Clamp((CycleFrame - static_cast<float>(Keys[Lo].Frame)) / Span, 0.f, 1.f);
			OutScaleXY = FMath::Lerp(Keys[Lo].ScaleXY, Keys[Hi].ScaleXY, Alpha);
			OutScaleZ = FMath::Lerp(Keys[Lo].ScaleZ, Keys[Hi].ScaleZ, Alpha);
			OutEmission = FMath::Lerp(Keys[Lo].Emission, Keys[Hi].Emission, Alpha);
		}
		else
		{
			const float CycleSec = 0.8f;
			const float Phase01 = FMath::Fmod(PhaseSeconds, CycleSec) / CycleSec;
			const float Wave = 0.5f - 0.5f * FMath::Cos(Phase01 * 2.f * PI);
			OutScaleXY = 1.f + 0.021f * Wave;
			OutScaleZ = 1.f + 0.082f * Wave;
			OutEmission = 1.6f + 5.4f * Wave;
		}
	}

	/** Smooth scale fade-out for collision-free Open/Broken brood egg remains. */
	inline float ComputeEggRemainsFadeScale(float AgeSinceTerminalSec, float LifeSec = 3.2f, float FadeSec = 1.5f)
	{
		return ComputeDebrisFadeScaleFactor(FMath::Max(0.f, AgeSinceTerminalSec), LifeSec, FadeSec);
	}
	inline constexpr float FootIkTraceUpCm = 55.f;
	inline constexpr float FootIkTraceDownCm = 75.f;

	/** C10: Per-frame global Foot-IK trace budget gate (caps 100 beetles from 36,000/s down to <= 1,440/s). */
	inline bool TryConsumeFootIkTraceBudget(uint64 CurrentFrame, uint64& InOutFrame, int32& InOutUsed, int32 MaxBudget)
	{
		if (InOutFrame != CurrentFrame)
		{
			InOutFrame = CurrentFrame;
			InOutUsed = 0;
		}
		if (MaxBudget <= 0 || InOutUsed >= MaxBudget)
		{
			return false;
		}
		InOutUsed++;
		return true;
	}

	/** Safely loads an optional .uasset without throwing missing-asset errors when the file is not imported yet. */
	template <typename TAsset>
	inline TAsset* TryLoadOptionalAsset(const FString& ObjectPathStr)
	{
		if (ObjectPathStr.IsEmpty())
		{
			return nullptr;
		}
		const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPathStr);
		if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return Cast<TAsset>(FSoftObjectPath(ObjectPathStr).TryLoad());
	}

	/**
	 * A2 guard: real-model mode may ONLY activate when enemies.json defines at least one valid bone hit zone.
	 * Prevents enemies whose model hitZones are still empty (e.g. shepherd, shooter, broodmother) from becoming invulnerable.
	 */
	inline bool HasValidBoneHitZones(const FOutpostEnemyModelDef& Model, int32 MaxPartCount = 13)
	{
		for (const FOutpostEnemyBoneHitZoneDef& Zone : Model.HitZones)
		{
			if (Zone.Part >= 0 && Zone.Part < MaxPartCount
				&& !Zone.BoneName.IsEmpty()
				&& Zone.CapsuleRadius > 0.f
				&& Zone.CapsuleHalfHeight > 0.f)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Computes locomotion clip pair, blend alpha and ground-matched play rate from current horizontal speed.
	 * Keeps feet synced to authored Walk (107), Run (492) and ChargeRun (656 cm/s) velocities without foot sliding.
	 */
	inline void ComputeLocomotionBlend(
		float GroundSpeedCmS,
		bool bCharging,
		float WalkRefSpeedCmS,
		float RunRefSpeedCmS,
		float ChargeRefSpeedCmS,
		EOutpostLocomotionClip& OutPrimary,
		EOutpostLocomotionClip& OutSecondary,
		float& OutSecondaryWeight,
		float& OutPlayRate)
	{
		const float SafeWalk = FMath::Max(20.f, WalkRefSpeedCmS);
		const float SafeRun = FMath::Max(SafeWalk + 1.f, RunRefSpeedCmS);
		const float SafeCharge = FMath::Max(SafeRun, ChargeRefSpeedCmS);
		const float Speed = FMath::Max(0.f, GroundSpeedCmS);

		if (Speed < 12.f)
		{
			OutPrimary = EOutpostLocomotionClip::Idle;
			OutSecondary = EOutpostLocomotionClip::Idle;
			OutSecondaryWeight = 0.f;
			OutPlayRate = 1.f;
			return;
		}

		if (bCharging && Speed >= SafeWalk)
		{
			OutPrimary = EOutpostLocomotionClip::ChargeRun;
			OutSecondary = EOutpostLocomotionClip::ChargeRun;
			OutSecondaryWeight = 0.f;
			// Scale playback linearly when a boss moves faster than authored step speed (e.g. Mater Charge 92 cm/s).
			OutPlayRate = FMath::Clamp(Speed / SafeCharge, 0.7f, 4.5f);
			return;
		}

		if (Speed < SafeWalk)
		{
			OutPrimary = EOutpostLocomotionClip::Idle;
			OutSecondary = EOutpostLocomotionClip::Walk;
			OutSecondaryWeight = FMath::Clamp(Speed / SafeWalk, 0.f, 1.f);
			OutPlayRate = FMath::Clamp(Speed / SafeWalk, 0.65f, 1.25f);
			return;
		}

		if (Speed < SafeRun)
		{
			const float Alpha = FMath::Clamp((Speed - SafeWalk) / FMath::Max(1.f, SafeRun - SafeWalk), 0.f, 1.f);
			OutPrimary = EOutpostLocomotionClip::Walk;
			OutSecondary = EOutpostLocomotionClip::Run;
			OutSecondaryWeight = Alpha;
			const float BlendedRefSpeed = FMath::Lerp(SafeWalk, SafeRun, Alpha);
			OutPlayRate = FMath::Clamp(Speed / FMath::Max(1.f, BlendedRefSpeed), 0.75f, 2.5f);
			return;
		}

		OutPrimary = EOutpostLocomotionClip::Run;
		OutSecondary = EOutpostLocomotionClip::Run;
		OutSecondaryWeight = 0.f;
		// Scale playback linearly when moving faster than RunRefSpeedCmS (e.g. Mater Pursue 74 / Charge 92 cm/s).
		OutPlayRate = FMath::Clamp(Speed / SafeRun, 0.85f, 4.5f);
	}

	/** Picks HitFront, HitLeft or HitRight based on incoming shot direction (ShotDirection points from shooter to enemy). */
	inline EOutpostEnemyActionClip ComputeHitDirectionClip(
		const FVector& EnemyForward,
		const FVector& EnemyRight,
		const FVector& ShotDirection)
	{
		// Direction from enemy toward the shooter is -ShotDirection.
		const FVector FromDir = (-ShotDirection).GetSafeNormal2D();
		if (FromDir.IsNearlyZero())
		{
			return EOutpostEnemyActionClip::HitFront;
		}
		const FVector Fwd = EnemyForward.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : EnemyForward.GetSafeNormal2D();
		const FVector Right = EnemyRight.GetSafeNormal2D().IsNearlyZero() ? FVector::RightVector : EnemyRight.GetSafeNormal2D();
		const float RightDot = FVector::DotProduct(Right, FromDir);
		const float FrontDot = FVector::DotProduct(Fwd, FromDir);
		if (FMath::Abs(RightDot) > 0.42f && FMath::Abs(RightDot) >= FMath::Abs(FrontDot) * 0.75f)
		{
			return RightDot < 0.f ? EOutpostEnemyActionClip::HitLeft : EOutpostEnemyActionClip::HitRight;
		}
		return EOutpostEnemyActionClip::HitFront;
	}

	/**
	 * Irregular, beetle-unique secondary motion for jaw, tusks, lids and antennae even while standing still.
	 * Suppressed cleanly during attacks, hits, stagger and death (matching stand.md).
	 */
	inline void ComputeSecondaryMotionOffsets(
		double WorldTime,
		uint32 BeetleSeed,
		bool bAllowExtraReactions,
		float& OutJawPitchDeg,
		float& OutTuskYawDeg,
		float& OutLidCloseAlpha,
		float& OutAntennaSwayDeg)
	{
		OutJawPitchDeg = 0.f;
		OutTuskYawDeg = 0.f;
		OutLidCloseAlpha = 0.f;
		OutAntennaSwayDeg = 0.f;
		if (!bAllowExtraReactions)
		{
			return;
		}

		const float PhaseA = static_cast<float>((BeetleSeed * 2654435761u) & 0xFFFFu) / 65535.f * 6.283185f;
		const float PhaseB = static_cast<float>(((BeetleSeed + 17u) * 2246822519u) & 0xFFFFu) / 65535.f * 6.283185f;
		const float RateScale = 0.82f + static_cast<float>(BeetleSeed % 37u) * 0.01f;
		const float T = static_cast<float>(WorldTime) * RateScale;

		// Irregular jaw chatter + subtle mandible breathing (non-periodic sum of incommensurate harmonics).
		const float JawWave = 0.5f * FMath::Sin(T * 1.73f + PhaseA)
			+ 0.35f * FMath::Sin(T * 3.91f + PhaseB)
			+ 0.15f * FMath::Sin(T * 7.13f + PhaseA * 1.7f);
		OutJawPitchDeg = FMath::Clamp(JawWave * 7.5f, -6.f, 10.f);

		// Tusks flex slightly out of phase with the jaw.
		const float TuskWave = 0.6f * FMath::Sin(T * 2.11f + PhaseB) + 0.4f * FMath::Sin(T * 5.27f + PhaseA);
		OutTuskYawDeg = FMath::Clamp(TuskWave * 6.5f, -8.f, 8.f);

		// Occasional quick irregular eyelid twitch/blink pulses.
		const float BlinkCycle = FMath::Fmod(FMath::Abs(T * 0.31f + PhaseA * 0.5f), 1.f);
		if (BlinkCycle > 0.91f && BlinkCycle < 0.98f)
		{
			const float Local = (BlinkCycle - 0.91f) / 0.07f;
			OutLidCloseAlpha = FMath::Sin(Local * PI);
		}

		// Antenna / fan subtle twitching.
		OutAntennaSwayDeg = (0.65f * FMath::Sin(T * 2.83f + PhaseA) + 0.35f * FMath::Sin(T * 6.41f + PhaseB)) * 8.f;
	}

	/** Schedules irregular per-beetle Snap & Blink additive clip triggers (suppressed during actions/hits/death). */
	inline void UpdateAdditiveTriggerSchedule(
		double Now,
		uint32 BeetleSeed,
		bool bAllowExtraReactions,
		double& InOutNextSnapTime,
		double& InOutNextBlinkTime,
		uint32& InOutCounter,
		bool& OutTriggerSnap,
		bool& OutTriggerBlink)
	{
		OutTriggerSnap = false;
		OutTriggerBlink = false;
		auto NextHash01 = [&]() -> float
		{
			InOutCounter++;
			const uint32 H = (BeetleSeed * 747796405u + InOutCounter * 2891336453u) ^ (InOutCounter * 277803737u);
			return static_cast<float>(H & 0xFFFFu) / 65535.f;
		};

		if (InOutNextBlinkTime <= 0.0)
		{
			InOutNextBlinkTime = Now + 1.4 + static_cast<double>(NextHash01()) * 3.8;
		}
		if (InOutNextSnapTime <= 0.0)
		{
			InOutNextSnapTime = Now + 2.2 + static_cast<double>(NextHash01()) * 5.2;
		}
		if (!bAllowExtraReactions)
		{
			return;
		}
		if (Now >= InOutNextBlinkTime)
		{
			OutTriggerBlink = true;
			InOutNextBlinkTime = Now + 2.1 + static_cast<double>(NextHash01()) * 4.4;
		}
		if (Now >= InOutNextSnapTime)
		{
			OutTriggerSnap = true;
			InOutNextSnapTime = Now + 3.4 + static_cast<double>(NextHash01()) * 5.8;
		}
	}

	/** Smooth cubic distance fade-out for U5 Foot IK: 1.0 inside FadeStartCm, 0.0 beyond MaxDistCm. */
	inline float ComputeFootIkDistanceWeight(float DistanceToCameraCm, float FadeStartCm, float MaxDistCm)
	{
		if (MaxDistCm <= 0.f || DistanceToCameraCm >= MaxDistCm)
		{
			return 0.f;
		}
		if (DistanceToCameraCm <= FadeStartCm || MaxDistCm <= FadeStartCm)
		{
			return 1.f;
		}
		const float T = 1.f - FMath::Clamp((DistanceToCameraCm - FadeStartCm) / (MaxDistCm - FadeStartCm), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	/**
	 * Stance-phase weight for a single leg (U5): holds the foot grounded during stance and smoothly releases on lift.
	 * At idle (SpeedAlpha == 0) all intact feet stay firmly grounded (weight = 1.0).
	 */
	inline float ComputeFootStanceWeight(float GaitCycle01, float LegPhaseOffset, float SpeedAlpha)
	{
		const float ClampedSpeed = FMath::Clamp(SpeedAlpha, 0.f, 1.f);
		if (ClampedSpeed <= 0.05f)
		{
			return 1.f;
		}
		const float Phase = FMath::Fmod(FMath::Abs(GaitCycle01 + LegPhaseOffset), 1.f);
		// 0.0..0.55 = planted stance; 0.55..0.68 = lift-off fade; 0.68..0.88 = airborne swing; 0.88..1.0 = touch-down fade.
		float DynamicWeight = 1.f;
		if (Phase < 0.55f)
		{
			DynamicWeight = 1.f;
		}
		else if (Phase < 0.68f)
		{
			DynamicWeight = 1.f - (Phase - 0.55f) / 0.13f;
		}
		else if (Phase < 0.88f)
		{
			DynamicWeight = 0.f;
		}
		else
		{
			DynamicWeight = (Phase - 0.88f) / 0.12f;
		}
		return FMath::Lerp(1.f, DynamicWeight, ClampedSpeed);
	}

	/**
	 * Analytical 2-bone law-of-cosines IK solver in component space (preserves femur & tibia lengths and outward knee bend).
	 */
	inline bool SolveAnalyticalTwoBoneIk(
		const FVector& HipPos,
		const FVector& KneePos,
		const FVector& FootPos,
		const FVector& TargetFootPos,
		FVector& OutNewKneePos,
		FVector& OutNewFootPos)
	{
		const float UpperLen = FVector::Dist(HipPos, KneePos);
		const float LowerLen = FVector::Dist(KneePos, FootPos);
		if (UpperLen <= 1.f || LowerLen <= 1.f)
		{
			OutNewKneePos = KneePos;
			OutNewFootPos = FootPos;
			return false;
		}

		FVector ToTarget = TargetFootPos - HipPos;
		const float RawDist = ToTarget.Size();
		if (RawDist <= KINDA_SMALL_NUMBER)
		{
			OutNewKneePos = KneePos;
			OutNewFootPos = FootPos;
			return false;
		}
		const float MinReach = FMath::Abs(UpperLen - LowerLen) + 1.f;
		const float MaxReach = (UpperLen + LowerLen) * 0.995f;
		const float ClampedDist = FMath::Clamp(RawDist, MinReach, MaxReach);
		const FVector Dir = ToTarget / RawDist;
		OutNewFootPos = HipPos + Dir * ClampedDist;

		// Preserve the beetle's outward knee bend plane from the current authored pose.
		const FVector CurrentKneeVec = KneePos - HipPos;
		FVector BendNormal = CurrentKneeVec - Dir * FVector::DotProduct(CurrentKneeVec, Dir);
		if (!BendNormal.Normalize())
		{
			BendNormal = FVector::UpVector;
		}

		const float CosAngle = FMath::Clamp(
			(UpperLen * UpperLen + ClampedDist * ClampedDist - LowerLen * LowerLen) / (2.f * UpperLen * ClampedDist),
			-1.f, 1.f);
		const float SinAngle = FMath::Sqrt(FMath::Max(0.f, 1.f - CosAngle * CosAngle));
		OutNewKneePos = HipPos + Dir * (UpperLen * CosAngle) + BendNormal * (UpperLen * SinAngle);
		return true;
	}

	/**
	 * Deterministic balanced variant mixer for multi-morph enemy packs (e.g. Runner02 Chalk / Reed / Flint):
	 * guarantees every group of N spawns mixes all variants evenly; replicated via FOutpostEnemyState::VisualVariantIndex.
	 */
	inline uint8 SelectMixedVariantIndex(uint32 SpawnSequence, int32 VariantCount)
	{
		if (VariantCount <= 1)
		{
			return 0;
		}
		return static_cast<uint8>(SpawnSequence % static_cast<uint32>(VariantCount));
	}

	/**
	 * Distance-based skeletal LOD selector (0..3) honoring authored thresholds
	 * (e.g. Shepherd02/Shooter02: 12/40 m; Runner02: 25/40/80 m). Returns -1 when auto LOD should be used.
	 */
	inline int32 ComputeDesiredSkeletalLodIndex(
		float DistanceCm,
		float Lod1DistanceCm,
		float Lod2DistanceCm,
		int32 NumLods,
		float Lod3DistanceCm = 0.f)
	{
		if (NumLods <= 1 || (Lod1DistanceCm <= 0.f && Lod2DistanceCm <= 0.f && Lod3DistanceCm <= 0.f))
		{
			return -1;
		}
		if (Lod3DistanceCm > 0.f && DistanceCm >= Lod3DistanceCm)
		{
			return FMath::Min(3, NumLods - 1);
		}
		if (Lod2DistanceCm > 0.f && DistanceCm >= Lod2DistanceCm)
		{
			return FMath::Min(2, NumLods - 1);
		}
		if (Lod1DistanceCm > 0.f && DistanceCm >= Lod1DistanceCm)
		{
			return FMath::Min(1, NumLods - 1);
		}
		return 0;
	}

	/** Configures UE 5.9 built-in Update Rate Optimizations (URO) LOD frame-skip table for 40+ runners at 60 FPS. */
	void ConfigureAnimUpdateRateParams(FAnimUpdateRateParameters* Params);
}

/** Plain POD snapshot copied from game thread to FOutpostEnemyAnimInstanceProxy for thread-safe pose evaluation. */
struct FOutpostEnemyAnimSnapshot
{
	double WorldTime = 0.0;
	uint32 BeetleSeed = 1;
	float GroundSpeedCmS = 0.f;
	float WalkRefSpeedCmS = 107.f;
	float RunRefSpeedCmS = 492.f;
	float ChargeRefSpeedCmS = 656.f;
	float GaitCycle01 = 0.f;
	bool bDead = false;
	bool bCharging = false;
	bool bAllowExtraReactions = true;
	EOutpostEnemyActionClip ActiveAction = EOutpostEnemyActionClip::None;
	float ActionTime = 0.f;
	float ActionBlendWeight = 0.f;
	/** Optional named base idle clip override (e.g. "Hang" while Brood Mother hangs from ceiling roots). */
	FName BaseIdleOverrideClip = NAME_None;
	/** Optional named full-body authored clip (e.g. Mater's 19 clips: Drop, Slash, Arc, Roots, BroodPulse, Scream, etc.). */
	FName ActiveNamedClipId = NAME_None;
	float NamedClipTime = 0.f;
	float NamedClipBlendWeight = 0.f;
	bool bNamedClipLoop = false;
	bool bSnapActive = false;
	float SnapTime = 0.f;
	bool bBlinkActive = false;
	float BlinkTime = 0.f;
	uint16 BrokenParts = 0;

	// U5 nearby Foot IK state (component-space vertical deltas computed on game thread via ECC_WorldStatic).
	float FootIkGlobalWeight = 0.f;
	float LegDeltaZ[OutpostEnemyAnimRules::MaxFootIkLegs] = {};
	float LegStanceWeight[OutpostEnemyAnimRules::MaxFootIkLegs] = {};
	bool LegValid[OutpostEnemyAnimRules::MaxFootIkLegs] = {};
};

/** Loaded animation clips for one enemy model (nullable pointers when assets are not imported). */
struct FOutpostEnemyLoadedClips
{
	TObjectPtr<UAnimSequence> Idle = nullptr;
	TObjectPtr<UAnimSequence> Walk = nullptr;
	TObjectPtr<UAnimSequence> Run = nullptr;
	TObjectPtr<UAnimSequence> ChargeWarn = nullptr;
	TObjectPtr<UAnimSequence> ChargeRun = nullptr;
	TObjectPtr<UAnimSequence> AttackLunge = nullptr;
	TObjectPtr<UAnimSequence> Spit = nullptr;
	TObjectPtr<UAnimSequence> RamStuck = nullptr;
	TObjectPtr<UAnimSequence> HitFront = nullptr;
	TObjectPtr<UAnimSequence> HitLeft = nullptr;
	TObjectPtr<UAnimSequence> HitRight = nullptr;
	TObjectPtr<UAnimSequence> Stagger = nullptr;
	TObjectPtr<UAnimSequence> Death = nullptr;
	TObjectPtr<UAnimSequence> Snap = nullptr;
	TObjectPtr<UAnimSequence> Blink = nullptr;
	TMap<FName, TObjectPtr<UAnimSequence>> NamedClips;
};

/** Native UE 5.9 FAnimInstanceProxy evaluating authored clips, local additives, secondary motion and U5 Foot IK in C++. */
USTRUCT()
struct FOutpostEnemyAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FOutpostEnemyAnimInstanceProxy() = default;
	explicit FOutpostEnemyAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	void ApplySnapshot(const FOutpostEnemyAnimSnapshot& InSnapshot) { Snapshot = InSnapshot; }
	void BindAssets(const FOutpostEnemyLoadedClips& InClips, const FOutpostEnemyModelDef& ModelDef);

private:
	UAnimSequence* ResolveLocomotionSequence(EOutpostLocomotionClip Clip) const;
	UAnimSequence* ResolveActionSequence(EOutpostEnemyActionClip Clip) const;
	UAnimSequence* ResolveNamedSequence(FName ClipId) const;
	void ApplySecondaryBoneMotion(FCompactPose& Pose) const;
	void ApplyAnalyticalFootIk(FCompactPose& Pose) const;

	FOutpostEnemyAnimSnapshot Snapshot;
	float LocomotionTime = 0.f;

	TWeakObjectPtr<UAnimSequence> SeqIdle;
	TWeakObjectPtr<UAnimSequence> SeqWalk;
	TWeakObjectPtr<UAnimSequence> SeqRun;
	TWeakObjectPtr<UAnimSequence> SeqChargeWarn;
	TWeakObjectPtr<UAnimSequence> SeqChargeRun;
	TWeakObjectPtr<UAnimSequence> SeqAttackLunge;
	TWeakObjectPtr<UAnimSequence> SeqSpit;
	TWeakObjectPtr<UAnimSequence> SeqRamStuck;
	TWeakObjectPtr<UAnimSequence> SeqHitFront;
	TWeakObjectPtr<UAnimSequence> SeqHitLeft;
	TWeakObjectPtr<UAnimSequence> SeqHitRight;
	TWeakObjectPtr<UAnimSequence> SeqStagger;
	TWeakObjectPtr<UAnimSequence> SeqDeath;
	TWeakObjectPtr<UAnimSequence> SeqSnap;
	TWeakObjectPtr<UAnimSequence> SeqBlink;
	TMap<FName, TWeakObjectPtr<UAnimSequence>> SeqNamedClips;

	FName JawBoneName = NAME_None;
	TArray<FName> TuskBoneNames;
	TArray<FName> LidBoneNames;
	TArray<FName> AntennaBoneNames;

	struct FLegBoneNames
	{
		FName Hip = NAME_None;
		FName Knee = NAME_None;
		FName Foot = NAME_None;
		int32 BreakablePart = -1;
	};
	FLegBoneNames IkLegs[OutpostEnemyAnimRules::MaxFootIkLegs];
	int32 IkLegCount = 0;
};

/** Pure C++ AnimInstance (zero Blueprints) driving real enemy skeletal meshes, secondary motion and nearby U5 Foot IK. */
UCLASS()
class UOutpostEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Loads optional clips from FOutpostEnemyModelDef and binds them into the evaluation proxy. */
	void ConfigureFromModelDef(const FOutpostEnemyModelDef& InModelDef, uint32 InBeetleSeed);

	/** Triggers a one-shot full-body animation (hit direction, attack lunge, spit, charge warn, stagger, death). */
	void TriggerActionClip(EOutpostEnemyActionClip Action, bool bForceRestart = true);

	/** Triggers a data-driven named clip from ModelDef.NamedClips (e.g. Mater's Hang, Drop, Slash, Arc, Roots, Scream, etc.). */
	void TriggerNamedClip(FName ClipId, bool bForceRestart = true);

	/** Starts Shooter02's chained Aim (32 frames) -> Shot (12 frames) -> Reload (54 frames = 1.8 s) sequence. */
	void TriggerShooterShotSequence();

	/** Resets animation state cleanly when an enemy is pooled/reused or healed back to full. */
	void ResetAnimationState();

	EOutpostEnemyActionClip GetActiveActionClip() const { return CurrentAction; }
	FName GetActiveNamedClipId() const { return CurrentNamedClip; }
	FName GetLastBaseIdleClipId() const { return LastBaseIdleClip; }
	uint8 GetShooterSeqStage() const { return ShooterSeqStage; }
	bool IsSnapActive() const { return bSnapPlaying; }
	bool IsBlinkActive() const { return bBlinkPlaying; }
	float GetLastFootIkWeight() const { return LastFootIkWeight; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	float GetActionClipLength(EOutpostEnemyActionClip Action) const;
	float GetNamedClipLength(FName ClipId) const;
	bool IsNamedClipLooping(FName ClipId) const;
	void UpdateNearbyFootIkTraces(const AOutpostEnemy* Enemy, float DeltaSeconds, FOutpostEnemyAnimSnapshot& OutSnapshot);

	FOutpostEnemyAnimInstanceProxy* EnemyProxy = nullptr;
	FOutpostEnemyModelDef CachedModelDef;
	FOutpostEnemyLoadedClips LoadedClips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> KeptAliveClips;

	uint32 BeetleSeed = 1;
	EOutpostEnemyActionClip CurrentAction = EOutpostEnemyActionClip::None;
	float ActionElapsed = 0.f;
	FName CurrentNamedClip = NAME_None;
	float NamedClipElapsed = 0.f;
	FName LastBaseIdleClip = NAME_None;
	uint8 LastBossClipRevision = 0;
	bool bWasChannelingRevive = false;
	bool bWasHatching = false;
	/** 0 = idle, 1 = Aim (32f), 2 = Shot (12f), 3 = Reload (54f = 1.8 s) for Shooter02. */
	uint8 ShooterSeqStage = 0;
	bool bSnapPlaying = false;
	float SnapElapsed = 0.f;
	bool bBlinkPlaying = false;
	float BlinkElapsed = 0.f;
	double NextSnapTime = 0.0;
	double NextBlinkTime = 0.0;
	uint32 TriggerRngCounter = 0;
	float SmoothedLegDeltaZ[OutpostEnemyAnimRules::MaxFootIkLegs] = {};
	float CachedLegTargetDeltaZ[OutpostEnemyAnimRules::MaxFootIkLegs] = {};
	int32 FootTraceCursor = 0;
	float GaitCycleAccumulator = 0.f;
	float LastFootIkWeight = 0.f;
};

/**
 * Local-only (non-replicated) short-lived detached real limb/plate debris actor (SM_Runner02_*, SM_Spitter02_*, SM_Porter_02_*).
 * Spawned ONLY on clients on part break or death — hard global cap (outpost.MaxDetachedDebris), smooth scale fade-out,
 * and automatic variant scale + linear-RGB dye inheritance (zero network physics data).
 */
UCLASS(NotBlueprintable)
class AOutpostDetachedPartActor : public AActor
{
	GENERATED_BODY()

public:
	AOutpostDetachedPartActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void InitDetachedPart(
		UStaticMesh* Mesh,
		UMaterialInterface* Material,
		float UniformScale,
		const FVector& LaunchDirection,
		float LaunchSpeed,
		const FOutpostEnemyMorphVariantDef* Variant = nullptr,
		const FString& DyeParamName = FString(),
		const TArray<FString>* DyeSlots = nullptr);

	/** Spawns a client-only detached piece while strictly enforcing the active debris cap (evicting oldest when full). */
	static AOutpostDetachedPartActor* SpawnCappedDebris(
		UWorld* World,
		const FTransform& SpawnXform,
		UStaticMesh* Mesh,
		UMaterialInterface* Material,
		float UniformScale,
		const FVector& LaunchDirection,
		float LaunchSpeed,
		const FOutpostEnemyMorphVariantDef* Variant = nullptr,
		const FString& DyeParamName = FString(),
		const TArray<FString>* DyeSlots = nullptr);

	static int32 GetActiveDebrisCount(const UWorld* World);
	static int32 GetEffectiveDebrisCap();

	UStaticMeshComponent* GetDebrisMesh() const { return DebrisMesh.Get(); }
	float GetAgeSeconds() const { return AgeSeconds; }

private:
	static void RegisterAndEnforceCap(UWorld* World, AOutpostDetachedPartActor* NewPiece);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DebrisMesh;

	float InitialScale = 1.f;
	float AgeSeconds = 0.f;
	float LifeSeconds = OutpostEnemyAnimRules::DetachedDebrisLifetimeSeconds;
	float FadeSeconds = OutpostEnemyAnimRules::DetachedDebrisFadeSeconds;
	bool bFadingOut = false;
};
