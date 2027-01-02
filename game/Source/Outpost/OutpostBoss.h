#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "OutpostAttack.h"
#include "OutpostBoss.generated.h"

class AOutpostCharacter;
class AOutpostEnemy;
class UStaticMeshComponent;

/** Boss archetypes driven by Content/Data/bosses.json. */
UENUM()
enum class EOutpostBossKind : uint8
{
	None = 0,
	Porter = 1,
	BroodMother = 2,
};

/** Replicated high-level boss action state for animations, weakspot cues and combat tests. */
UENUM()
enum class EOutpostBossAction : uint8
{
	Idle = 0,
	Stalking = 1,
	ChargeWindup = 2,
	Charging = 3,
	StuckInPillar = 4,
	ChargeRecover = 5,
	AttackWindup = 6,
	ScreamWindup = 7,
	CeilingFall = 8,
};

/** One named boss hit zone with future 3D model socket binding and directional/stuck multipliers. */
USTRUCT()
struct FOutpostBossHitZoneDef
{
	GENERATED_BODY()

	UPROPERTY() int32 PartIndex = 0;
	UPROPERTY() FString ZoneId;
	/** Named skeletal bone/socket attachment point prepared for real 3D boss models. */
	UPROPERTY() FString BoneSocket;
	UPROPERTY() bool Weakspot = false;
	UPROPERTY() bool Breakable = false;
	UPROPERTY() float PartHealth = 0.f;
	UPROPERTY() float FrontDamageMultiplier = 1.f;
	UPROPERTY() float BackDamageMultiplier = 1.f;
	UPROPERTY() float StuckDamageMultiplier = 1.f;
};

/** One arena landmark (pillar in Porter's hall, cover rock, egg cluster or ammo supply spot). */
USTRUCT()
struct FOutpostBossLandmarkDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() TArray<float> Location;
	UPROPERTY() float RadiusCm = 150.f;
	/** Exact rotated 2D half-extents & yaw (e.g. Porter's 250x250 cm pillars at -45 deg; 0 falls back to RadiusCm). */
	UPROPERTY() float HalfExtentX = 0.f;
	UPROPERTY() float HalfExtentY = 0.f;
	UPROPERTY() float YawDegrees = 0.f;
	UPROPERTY() float HeightCm = 400.f;
	/** Optional verified safe standing spot behind a cover rock (from cover.json / bosses.json); falls back to SafeSpotRadiusCm behind rock from arena center. */
	UPROPERTY() TArray<float> SafeSpot;
	UPROPERTY() float SafeSpotRadiusCm = 1250.f;

	FVector ToVector() const
	{
		return Location.Num() == 3 ? FVector(Location[0], Location[1], Location[2]) : FVector::ZeroVector;
	}

	bool HasAuthoredSafeSpot() const
	{
		return SafeSpot.Num() == 3;
	}

	FVector GetAuthoredSafeSpot() const
	{
		return SafeSpot.Num() == 3 ? FVector(SafeSpot[0], SafeSpot[1], SafeSpot[2]) : FVector::ZeroVector;
	}
};

/** One add-spawn wave triggered by boss health or pillar stuns (e.g. Porter's 6 runners in 2 waves). */
USTRUCT()
struct FOutpostBossAddWaveDef
{
	GENERATED_BODY()

	UPROPERTY() float HealthFractionTrigger = 0.75f;
	UPROPERTY() int32 PillarStunTrigger = 0;
	UPROPERTY() FString EnemyId = TEXT("runner");
	UPROPERTY() int32 Count = 3;
	UPROPERTY() int32 PerExtraPlayer = 0;
	UPROPERTY() float SpawnOffsetRadiusCm = 1000.f;
};

/**
 * One data-driven boss phase.
 * Brood Mother Phase 1 is active in core; Phase 2 and Phase 3 live in the same array so they can be added purely from data.
 */
USTRUCT()
struct FOutpostBossPhaseDef
{
	GENERATED_BODY()

	UPROPERTY() int32 PhaseNumber = 1;
	UPROPERTY() bool Active = true;
	UPROPERTY() float MinHealthFraction = 0.f;
	UPROPERTY() float MaxHealthFraction = 1.f;
	UPROPERTY() TArray<FString> AttackIds;
	UPROPERTY() float ChargeSpeed = 1480.f;
	UPROPERTY() float ChargeWarningSeconds = 1.25f;
	UPROPERTY() float ChargeCooldownSeconds = 4.8f;
	UPROPERTY() float ChargeMaxDistanceCm = 1550.f;
	UPROPERTY() float ChargeStopBufferCm = 185.f;
	UPROPERTY() float StuckDurationSeconds = 4.8f;
	UPROPERTY() float SelfUnstickSeconds = 2.8f;
	UPROPERTY() float ScreamCooldownSeconds = 0.f;
	UPROPERTY() float EggCooldownSeconds = 0.f;
	UPROPERTY() bool FinishByCeilingFall = false;
};

/** Brood Mother spatial posture driven authoritatively by the server (Mater.json Hang / Drop / Grounded). */
UENUM()
enum class EOutpostBroodPose : uint8
{
	Hanging = 0,
	Dropping = 1,
	Grounded = 2,
};

/** 4x4 matrix stored as 16 row-major floats in column-vector convention (from Mater.json; transposed once to UE FMatrix). */
USTRUCT()
struct FOutpostMat4Data
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> M;

	bool IsValid() const { return M.Num() == 16; }
};

/** Data-driven Brood Mother ceiling-drop timings, world-matrix trajectory & impact bounds (matches Mater.json AS_Mater_Drop @ 30 fps). */
USTRUCT()
struct FOutpostBossCeilingDropDef
{
	GENERATED_BODY()

	UPROPERTY() FString DropClipName = TEXT("AS_Mater_Drop");
	UPROPERTY() float DropFps = 30.f;
	/** Frame 12 @ 30 fps: shudder ends, silk snaps, h8_brood_release fires once. */
	UPROPERTY() float ReleaseSeconds = 0.400f;
	/** Frame 58 @ 30 fps: floor impact, sound, shake and quest victory fire together. */
	UPROPERTY() float ImpactSeconds = 1.933333f;
	/** Frame 72 @ 30 fps: end of drop animation (legs settled -> Death or Grounded Idle). */
	UPROPERTY() float EndSeconds = 2.400f;
	/** All players standing under her are gently pushed clear by this timestamp (just before impact). */
	UPROPERTY() float PushoutClearBySeconds = 1.900f;
	/** World-space impact footprint including scythes (relative to nest6_hoehle origin -2200, 1800, -2600). */
	UPROPERTY() float ImpactMinXCm = -3694.60f;
	UPROPERTY() float ImpactMaxXCm = -1331.98f;
	UPROPERTY() float ImpactMinYCm = 1149.32f;
	UPROPERTY() float ImpactMaxYCm = 2452.43f;
	UPROPERTY() float PushoutMarginCm = 85.f;
	/** Authoritative hanging pose from Mater.json placement.ue_world_matrix. */
	UPROPERTY() FOutpostMat4Data HangWorldMatrix;
	/** Authoritative landed pose at (-2905, 1800, -2600) facing -X. */
	UPROPERTY() FOutpostMat4Data LandedWorldMatrix;
	/** 73 world poses at 30 Hz from Mater.json drop.ue_world_matrices (transposed once to UE FMatrix). */
	UPROPERTY() TArray<FOutpostMat4Data> DropWorldMatrices;

	bool HasHangWorldMatrix() const { return HangWorldMatrix.IsValid(); }
	bool HasLandedWorldMatrix() const { return LandedWorldMatrix.IsValid(); }
	bool HasDropWorldMatrices() const { return DropWorldMatrices.Num() >= 2 && DropWorldMatrices[0].IsValid(); }
};

/** Complete data definition of a boss loaded from Content/Data/bosses.json. */
USTRUCT()
struct FOutpostBossDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Name;
	/** Quest EnemyTag that activates this boss when spawned by OutpostQuest (e.g. Enemy.Miniboss.Porter). */
	UPROPERTY() FString QuestTag;
	/** Matching entry in enemies.json (gives ServerShoot proper scale slack and base defaults). */
	UPROPERTY() FString EnemyDefId;
	/** "porter" or "broodmother". */
	UPROPERTY() FString BossKind;
	/** Minimum solo base HP (ensures ~2 min Porter / ~3 min Brood Mother regardless of older quest overrides). */
	UPROPERTY() float MinBossBaseHealth = 0.f;
	UPROPERTY() TArray<float> ArenaCenter;
	UPROPERTY() float ArenaRadiusCm = 1650.f;
	UPROPERTY() float FloorZ = 0.f;
	UPROPERTY() float CeilingAnchorZ = 0.f;
	UPROPERTY() float FrontArmorAngleDegrees = 68.f;
	UPROPERTY() float FrontArmorDamageMultiplier = 0.08f;
	UPROPERTY() float FlankDamageMultiplier = 0.55f;
	UPROPERTY() float BackWeakspotAngleDegrees = 62.f;
	UPROPERTY() float BackWeakspotDamageMultiplier = 1.75f;
	UPROPERTY() float StuckWeakspotDamageMultiplier = 2.40f;
	UPROPERTY() float StuckAnyAngleDamageMultiplier = 1.35f;
	UPROPERTY() float PlayerWallPinClearanceCm = 185.f;
	UPROPERTY() float ScaleHpPerExtraPlayer = 0.25f;
	UPROPERTY() int32 MaxScaledPlayers = 6;
	/** Per-player server cooldown and interaction radius for usable boss arena ammo supply crates. */
	UPROPERTY() float AmmoCrateCooldownSeconds = 45.f;
	UPROPERTY() float AmmoCrateUseRadiusCm = 240.f;
	/** C11: Expected authored hit zone count for this boss (e.g. 13 for Porter, 11 for Brood Mother). */
	UPROPERTY() int32 ExpectedHitZoneCount = 11;
	UPROPERTY() FOutpostBossCeilingDropDef CeilingDrop;
	UPROPERTY() TArray<FOutpostBossHitZoneDef> HitZones;
	UPROPERTY() TArray<FOutpostBossLandmarkDef> Pillars;
	UPROPERTY() TArray<FOutpostBossLandmarkDef> CoverRocks;
	UPROPERTY() TArray<FOutpostBossLandmarkDef> EggSpots;
	UPROPERTY() TArray<FOutpostBossLandmarkDef> AmmoSupplySpots;
	UPROPERTY() TArray<FOutpostBossAddWaveDef> AddWaves;
	UPROPERTY() TArray<FOutpostBossPhaseDef> Phases;

	FVector GetArenaCenter() const
	{
		return ArenaCenter.Num() == 3 ? FVector(ArenaCenter[0], ArenaCenter[1], ArenaCenter[2]) : FVector::ZeroVector;
	}

	const FOutpostBossHitZoneDef* FindHitZone(int32 PartIndex) const
	{
		return HitZones.FindByPredicate([PartIndex](const FOutpostBossHitZoneDef& Zone)
		{
			return Zone.PartIndex == PartIndex;
		});
	}
};

USTRUCT()
struct FOutpostBossFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostBossDef> Bosses;
};

/** Replicated runtime state of an active boss encounter. */
USTRUCT()
struct FOutpostBossState
{
	GENERATED_BODY()

	UPROPERTY() EOutpostBossKind BossKind = EOutpostBossKind::None;
	UPROPERTY() int32 BossDefIndex = INDEX_NONE;
	UPROPERTY() uint8 ActivePhaseNumber = 1;
	UPROPERTY() EOutpostBossAction Action = EOutpostBossAction::Idle;
	/** Pillar index [0..3] when Porter is currently stuck in a pillar; INDEX_NONE otherwise. */
	UPROPERTY() int8 StuckPillarIndex = -1;
	UPROPERTY() uint16 BrokenBossParts = 0;
	/** Replicated visible damage stage [0..3] per hall pillar (pillars stay standing at every stage). */
	UPROPERTY() uint8 PillarDamage0 = 0;
	UPROPERTY() uint8 PillarDamage1 = 0;
	UPROPERTY() uint8 PillarDamage2 = 0;
	UPROPERTY() uint8 PillarDamage3 = 0;
	UPROPERTY() uint8 EncounterResetRevision = 0;
	UPROPERTY() bool bEncounterEngaged = false;
	/** True while Brood Mother's throat core weakspot is open & dipped down (ScreamWindup, exhaust window or part break). */
	UPROPERTY() bool bThroatWindowOpen = false;
	/** Finding 1 (28441c8): true once Brood Mother releases from the ceiling (0.400 s) so wipe resets never abort her fall. */
	UPROPERTY() bool bVictoryLocked = false;
	/** Finding 2 (28441c8): shared server clock timestamp when CeilingFall began so clients advance Drop clip & pose cleanly. */
	UPROPERTY() double CeilingDropStartServerTime = -1.0;
	UPROPERTY() EOutpostBroodPose BroodPose = EOutpostBroodPose::Hanging;
	UPROPERTY() FName ActiveClipId = NAME_None;
	UPROPERTY() uint8 ClipRevision = 0;
	UPROPERTY() FVector_NetQuantizeNormal ChargeDirection = FVector::ForwardVector;

	uint8 GetPillarDamageStage(int32 PillarIndex) const
	{
		switch (PillarIndex)
		{
		case 0: return PillarDamage0;
		case 1: return PillarDamage1;
		case 2: return PillarDamage2;
		case 3: return PillarDamage3;
		default: return 0;
		}
	}

	void SetPillarDamageStage(int32 PillarIndex, uint8 Stage)
	{
		switch (PillarIndex)
		{
		case 0: PillarDamage0 = Stage; break;
		case 1: PillarDamage1 = Stage; break;
		case 2: PillarDamage2 = Stage; break;
		case 3: PillarDamage3 = Stage; break;
		default: break;
		}
	}
};

/** Pure, unit-testable rules for The Porter and Die Brutmutter (geometry, damage, pillar stuns, unstick, anti-pin, reset, scaling). */
namespace OutpostBossRules
{
	inline constexpr uint8 MaxPillarDamageStage = 3;
	/** Porter stays strictly inside raum5_porter (16 m hall radius); engage margin is small at the doorway. */
	inline constexpr float ArenaEngageMarginCm = 120.f;
	inline constexpr float ArenaResetMarginCm = 240.f;
	inline constexpr double EmptyArenaResetSeconds = 2.5;
	inline constexpr float BossStallMinMoveCm = 45.f;
	inline constexpr float AntiPinTriggerDistanceCm = 240.f;
	inline constexpr float WallInnerMarginCm = 145.f;
	inline constexpr float BroodCeilingHangHeightCm = 1020.f;
	inline constexpr float BroodThroatDipOffsetCm = 260.f;
	inline constexpr float BroodUnderPlayerMinOffsetCm = 460.f;
	inline constexpr float BroodMaxLateralShiftCm = 380.f;
	/** Fallback AS_Mater_Drop timings (30 fps) used only when JSON omits ceilingDrop. */
	inline constexpr float BroodReleaseShudderSeconds = 0.400f;
	inline constexpr float BroodDropImpactSeconds = 1.933f;
	inline constexpr float BroodDropEndSeconds = 2.400f;
	inline constexpr float BroodDropPushoutClearBySeconds = 1.900f;
	/** Height (~10 m) of the four cave ring segments broken away on h8_brood_release. */
	inline constexpr float BroodCaveRingHeightCm = 1000.f;
	/** Verified safe standing pocket behind each cave cover rock (3D-Modelle hull check: 12.5 m from center, 84x84x205 cm player, >= 3.36 m from boss). */
	inline constexpr float BroodCoverSafeSpotRadiusCm = 1250.f;
	inline constexpr float BroodCoverSafePlayerHalfWidthCm = 42.f;
	inline constexpr float BroodCoverSafeMinBossClearanceCm = 336.f;
	inline const FName BroodReleaseWorldEventName(TEXT("h8_brood_release"));
	inline constexpr float BroodScreamHatchlingHoldDistCm = 460.f;
	inline constexpr int32 BroodScytheLeftPart = 2;
	inline constexpr int32 BroodScytheRightPart = 3;
	inline constexpr int32 BroodAbdomenPart = 4;
	inline constexpr int32 BroodThroatCorePart = 9;
	inline constexpr int32 BroodSilkAnchorPart = 10;
	inline constexpr int32 MaxActiveBroodHatchlings = 8;
	inline constexpr float DefaultAmmoCrateCooldownSeconds = 45.f;
	inline constexpr float DefaultAmmoCrateUseRadiusCm = 240.f;
	inline constexpr float DefaultAmmoCrateAutoTouchRadiusCm = 145.f;

	/** Pure server-side eligibility check for using a boss arena ammo supply crate (range + per-player cooldown). */
	inline bool CanUseAmmoCrate(
		const FVector& PlayerLocation,
		const FVector& CrateLocation,
		float UseRadiusCm,
		double Now,
		double PlayerCooldownUntil,
		bool bTargetablePlayer)
	{
		if (!bTargetablePlayer || Now < PlayerCooldownUntil)
		{
			return false;
		}
		const float EffectiveRadius = FMath::Max(80.f, UseRadiusCm);
		return FVector::DistSquared2D(PlayerLocation, CrateLocation) <= EffectiveRadius * EffectiveRadius
			&& FMath::Abs(PlayerLocation.Z - CrateLocation.Z) <= 200.f;
	}

	/** Verifies a crate can be reached cleanly along a straight path from ArenaEntrance without walking through BossLocation. */
	inline bool IsCrateReachableWithoutCrossingBoss(
		const FVector& EntranceLocation,
		const FVector& CrateLocation,
		const FVector& BossLocation,
		float BossClearanceRadiusCm)
	{
		const FVector2D A(EntranceLocation.X, EntranceLocation.Y);
		const FVector2D B(CrateLocation.X, CrateLocation.Y);
		const FVector2D P(BossLocation.X, BossLocation.Y);
		const FVector2D AB = B - A;
		const float LenSq = AB.SizeSquared();
		const float T = LenSq > 1e-4f ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LenSq, 0.f, 1.f) : 0.f;
		const FVector2D Closest = A + AB * T;
		return FVector2D::DistSquared(Closest, P) >= FMath::Square(FMath::Max(100.f, BossClearanceRadiusCm));
	}

	inline bool ParseBossKind(const FString& KindName, EOutpostBossKind& OutKind)
	{
		if (KindName.Equals(TEXT("porter"), ESearchCase::IgnoreCase))
		{
			OutKind = EOutpostBossKind::Porter;
			return true;
		}
		if (KindName.Equals(TEXT("broodmother"), ESearchCase::IgnoreCase))
		{
			OutKind = EOutpostBossKind::BroodMother;
			return true;
		}
		OutKind = EOutpostBossKind::None;
		return false;
	}

	/** Scales boss max HP cleanly for 1..MaxScaledPlayers participants (never unfair solo). */
	inline float ComputeScaledBossHealth(float BaseHealth, float ScaleHpPerExtraPlayer, int32 ParticipantCount, int32 MaxScaledPlayers = 6)
	{
		const int32 ClampedPlayers = FMath::Clamp(ParticipantCount, 1, FMath::Max(1, MaxScaledPlayers));
		const float ExtraFactor = FMath::Max(0.f, ScaleHpPerExtraPlayer) * static_cast<float>(ClampedPlayers - 1);
		return FMath::Max(1.f, BaseHealth * (1.f + ExtraFactor));
	}

	/**
	 * Selects the unambiguous active phase for HealthFraction from bosses.json.
	 * Each phase owns a non-overlapping [MinHealthFraction, MaxHealthFraction] band (e.g. P1 [0.65..1], P2 [0.30..0.65], P3 [0..0.30]).
	 * When only Phase 1 is active in core and HP drops below 0.65, Phase 1 cleanly remains active.
	 */
	inline const FOutpostBossPhaseDef* SelectActivePhase(const FOutpostBossDef& Def, float HealthFraction)
	{
		const float ClampedHp = FMath::Clamp(HealthFraction, 0.f, 1.f);
		const FOutpostBossPhaseDef* ExactMatch = nullptr;
		const FOutpostBossPhaseDef* LowestMinActive = nullptr;
		const FOutpostBossPhaseDef* HighestMaxActive = nullptr;

		for (const FOutpostBossPhaseDef& Phase : Def.Phases)
		{
			if (!Phase.Active)
			{
				continue;
			}
			if (!LowestMinActive || Phase.MinHealthFraction < LowestMinActive->MinHealthFraction
				|| (FMath::IsNearlyEqual(Phase.MinHealthFraction, LowestMinActive->MinHealthFraction) && Phase.PhaseNumber > LowestMinActive->PhaseNumber))
			{
				LowestMinActive = &Phase;
			}
			if (!HighestMaxActive || Phase.MaxHealthFraction > HighestMaxActive->MaxHealthFraction)
			{
				HighestMaxActive = &Phase;
			}

			const bool bInsideBand = ClampedHp >= Phase.MinHealthFraction - KINDA_SMALL_NUMBER
				&& ClampedHp <= Phase.MaxHealthFraction + KINDA_SMALL_NUMBER;
			if (bInsideBand)
			{
				// At shared boundaries (e.g. 0.65 between P1 and P2), prefer the lower-HP / higher-numbered phase only if HP <= Max,
				// except at 1.0 where Phase 1 always wins.
				if (!ExactMatch || (ClampedHp < 0.999f && Phase.PhaseNumber > ExactMatch->PhaseNumber))
				{
					ExactMatch = &Phase;
				}
			}
		}
		if (ExactMatch)
		{
			return ExactMatch;
		}
		// Below all active phases (e.g. Phase 1 only in core at 20% HP) -> hold the lowest-min active phase.
		if (LowestMinActive && ClampedHp < LowestMinActive->MinHealthFraction)
		{
			return LowestMinActive;
		}
		return HighestMaxActive;
	}

	/**
	 * Computes directional + hit-zone damage multiplier for The Porter:
	 * - Shots from the front into his overgrown gate deal minimal chip damage (~8%).
	 * - Shots from behind (especially into his exposed back weakspot while stuck in a pillar) deal heavy damage.
	 * ShotDirection points FROM shooter TOWARD the boss (matching AOutpostCharacter::ServerShoot).
	 */
	inline float ComputePorterDamageMultiplier(
		const FOutpostBossDef& Def,
		int32 PartIndex,
		const FVector& BossForward,
		const FVector& ShotDirection,
		bool bIsStuckInPillar)
	{
		const FOutpostBossHitZoneDef* Zone = Def.FindHitZone(PartIndex);
		FVector2D Forward2D(BossForward.X, BossForward.Y);
		if (!Forward2D.Normalize())
		{
			Forward2D = FVector2D(1.f, 0.f);
		}
		// Direction from boss toward shooter is -ShotDirection.
		FVector2D ToShooter2D(-ShotDirection.X, -ShotDirection.Y);
		if (!ToShooter2D.Normalize())
		{
			ToShooter2D = Forward2D;
		}
		const float Dot = FVector2D::DotProduct(Forward2D, ToShooter2D);
		const float FrontCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Def.FrontArmorAngleDegrees, 10.f, 89.f)));
		const float BackCos = -FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Def.BackWeakspotAngleDegrees, 10.f, 89.f)));

		const bool bIsBackWeakspot = Zone && Zone->Weakspot;
		const bool bIsFrontShieldPart = Zone && (Zone->ZoneId.Contains(TEXT("gate"), ESearchCase::IgnoreCase));

		// Front hits against the overgrown iron gate are heavily mitigated unless hitting the exposed back.
		if (Dot >= FrontCos)
		{
			if (Zone)
			{
				return FMath::Clamp(Zone->FrontDamageMultiplier, 0.02f, 1.f);
			}
			return FMath::Clamp(Def.FrontArmorDamageMultiplier, 0.02f, 1.f);
		}

		// Rear hits (behind the gate): exposed back weakspot shines, especially while stuck in a pillar.
		// A5: Do not clamp weakspot multipliers up to 1.0 since ServerShoot already multiplies by Weapon.WeakspotMultiplier.
		if (Dot <= BackCos)
		{
			if (bIsStuckInPillar)
			{
				if (bIsBackWeakspot)
				{
					return FMath::Max(0.25f, Zone ? Zone->StuckDamageMultiplier : Def.StuckWeakspotDamageMultiplier);
				}
				return FMath::Max(0.25f, Zone ? Zone->StuckDamageMultiplier : Def.StuckAnyAngleDamageMultiplier);
			}
			if (bIsBackWeakspot)
			{
				return FMath::Max(0.25f, Zone ? Zone->BackDamageMultiplier : Def.BackWeakspotDamageMultiplier);
			}
			return Zone ? FMath::Max(0.25f, Zone->BackDamageMultiplier) : 1.15f;
		}

		// Flank hits: hitting the glowing back core from a rear-quarter angle still rewards accuracy; gate hits stay tough.
		if (bIsBackWeakspot && Dot < 0.15f)
		{
			return bIsStuckInPillar
				? FMath::Max(0.25f, Zone->StuckDamageMultiplier)
				: FMath::Max(0.25f, Zone->BackDamageMultiplier);
		}
		if (bIsFrontShieldPart)
		{
			return bIsStuckInPillar ? 0.35f : FMath::Clamp(Def.FrontArmorDamageMultiplier * 2.5f, 0.12f, 0.45f);
		}
		return bIsStuckInPillar ? FMath::Max(0.85f, Def.StuckAnyAngleDamageMultiplier * 0.85f) : FMath::Clamp(Def.FlankDamageMultiplier, 0.2f, 1.f);
	}

	/** True when a shot struck Porter's armored iron front gate (used for metallic ricochet feedback). */
	inline bool IsPorterFrontArmorHit(
		const FOutpostBossDef& Def,
		int32 PartIndex,
		const FVector& BossForward,
		const FVector& ShotDirection,
		bool bIsStuckInPillar)
	{
		return ComputePorterDamageMultiplier(Def, PartIndex, BossForward, ShotDirection, bIsStuckInPillar) <= 0.25f;
	}

	/** Closest 2D distance squared from Point2D to segment [SegA, SegB]. */
	inline float PointToSegmentDistSq2D(const FVector2D& Point, const FVector2D& SegA, const FVector2D& SegB)
	{
		const FVector2D AB = SegB - SegA;
		const float LenSq = AB.SizeSquared();
		if (LenSq <= KINDA_SMALL_NUMBER)
		{
			return FVector2D::DistSquared(Point, SegA);
		}
		const float T = FMath::Clamp(FVector2D::DotProduct(Point - SegA, AB) / LenSq, 0.f, 1.f);
		const FVector2D Closest = SegA + AB * T;
		return FVector2D::DistSquared(Point, Closest);
	}

	/** Exact 2D slab-intersection of segment [SegA, SegB] against a rotated box (OBB) expanded by ExpandCm. */
	inline bool SegmentIntersectsRotatedBox2D(
		const FVector2D& SegA,
		const FVector2D& SegB,
		const FVector2D& BoxCenter,
		float HalfX,
		float HalfY,
		float YawDegrees,
		float ExpandCm,
		float& OutHitT)
	{
		OutHitT = 1.f;
		const float Rad = FMath::DegreesToRadians(-YawDegrees);
		const float C = FMath::Cos(Rad);
		const float S = FMath::Sin(Rad);
		auto ToLocal = [&](const FVector2D& P) -> FVector2D
		{
			const FVector2D D = P - BoxCenter;
			return FVector2D(D.X * C - D.Y * S, D.X * S + D.Y * C);
		};
		const FVector2D A = ToLocal(SegA);
		const FVector2D B = ToLocal(SegB);
		const FVector2D Dir = B - A;
		const float ExtX = FMath::Max(10.f, HalfX) + FMath::Max(0.f, ExpandCm);
		const float ExtY = FMath::Max(10.f, HalfY) + FMath::Max(0.f, ExpandCm);

		float TMin = 0.f;
		float TMax = 1.f;
		auto CheckAxis = [&](float Start, float Delta, float Limit) -> bool
		{
			if (FMath::Abs(Delta) <= KINDA_SMALL_NUMBER)
			{
				return FMath::Abs(Start) <= Limit;
			}
			float T1 = (-Limit - Start) / Delta;
			float T2 = (Limit - Start) / Delta;
			if (T1 > T2) { Swap(T1, T2); }
			TMin = FMath::Max(TMin, T1);
			TMax = FMath::Min(TMax, T2);
			return TMin <= TMax;
		};
		if (!CheckAxis(A.X, Dir.X, ExtX) || !CheckAxis(A.Y, Dir.Y, ExtY))
		{
			return false;
		}
		OutHitT = FMath::Clamp(TMin, 0.f, 1.f);
		return true;
	}

	/** Checks whether a world 2D point lies on or within MarginCm of any rotated pillar OBB (Finding 6). */
	inline int32 FindPillarAtPoint(const FOutpostBossDef& Def, const FVector& Point, float MarginCm)
	{
		const FVector2D P(Point.X, Point.Y);
		for (int32 i = 0; i < Def.Pillars.Num(); ++i)
		{
			const FOutpostBossLandmarkDef& Pillar = Def.Pillars[i];
			const FVector Center = Pillar.ToVector();
			const float HX = Pillar.HalfExtentX > 0.f ? Pillar.HalfExtentX : Pillar.RadiusCm;
			const float HY = Pillar.HalfExtentY > 0.f ? Pillar.HalfExtentY : Pillar.RadiusCm;
			float UnusedT = 0.f;
			if (SegmentIntersectsRotatedBox2D(P, P, FVector2D(Center.X, Center.Y), HX, HY, Pillar.YawDegrees, MarginCm, UnusedT))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Swept 2D rotated-square (OBB) pillar collision check for The Porter (Finding 6).
	 * CRITICAL INVARIANT: Returns false (OutPillarIndex = INDEX_NONE) unless CurrentAction == Charging.
	 */
	inline bool CheckChargePillarImpact(
		const FOutpostBossDef& Def,
		EOutpostBossAction CurrentAction,
		const FVector& PrevLocation,
		const FVector& NewLocation,
		float BossRadiusCm,
		int32& OutPillarIndex,
		float* OutHitT = nullptr)
	{
		OutPillarIndex = INDEX_NONE;
		if (OutHitT) { *OutHitT = 1.f; }
		if (CurrentAction != EOutpostBossAction::Charging)
		{
			return false;
		}
		const FVector2D SegA(PrevLocation.X, PrevLocation.Y);
		const FVector2D SegB(NewLocation.X, NewLocation.Y);
		float BestHitT = 2.f;
		for (int32 i = 0; i < Def.Pillars.Num(); ++i)
		{
			const FOutpostBossLandmarkDef& Pillar = Def.Pillars[i];
			const FVector PillarLoc = Pillar.ToVector();
			const float HX = Pillar.HalfExtentX > 0.f ? Pillar.HalfExtentX : Pillar.RadiusCm;
			const float HY = Pillar.HalfExtentY > 0.f ? Pillar.HalfExtentY : Pillar.RadiusCm;
			float HitT = 1.f;
			if (SegmentIntersectsRotatedBox2D(SegA, SegB, FVector2D(PillarLoc.X, PillarLoc.Y), HX, HY, Pillar.YawDegrees, FMath::Max(40.f, BossRadiusCm), HitT))
			{
				if (HitT < BestHitT)
				{
					BestHitT = HitT;
					OutPillarIndex = i;
				}
			}
		}
		if (OutHitT && OutPillarIndex != INDEX_NONE)
		{
			*OutHitT = BestHitT;
		}
		return OutPillarIndex != INDEX_NONE;
	}

	/** Records visible damage on a pillar after a charge impact; pillars ALWAYS stay standing. */
	inline uint8 RecordPillarImpactDamage(uint8 CurrentStage)
	{
		return static_cast<uint8>(FMath::Min<int32>(MaxPillarDamageStage, static_cast<int32>(CurrentStage) + 1));
	}

	/** Pillars in Porter's hall show damage stages 1..3 but remain standing throughout the fight. */
	inline bool IsPillarStanding(uint8 /*DamageStage*/)
	{
		return true;
	}

	/** True when the boss has made insufficient movement progress for SelfUnstickSeconds and must free itself. */
	inline bool ShouldSelfUnstick(double Now, double ProgressLostSince, double SelfUnstickSeconds)
	{
		return ProgressLostSince >= 0.0 && SelfUnstickSeconds > 0.0 && (Now - ProgressLostSince) >= SelfUnstickSeconds;
	}

	/** Picks an open recovery spot inside the arena far from pillars and walls so a wedged boss always breaks free. */
	inline FVector FindClearUnstickSpot(const FOutpostBossDef& Def, const FVector& CurrentLocation, float BossRadiusCm)
	{
		const FVector Center = Def.GetArenaCenter();
		const float SafeRadius = FMath::Max(300.f, Def.ArenaRadiusCm - WallInnerMarginCm - BossRadiusCm);

		auto IsSpotClear = [&](const FVector& Candidate) -> bool
		{
			if (FVector::Dist2D(Candidate, Center) > SafeRadius)
			{
				return false;
			}
			for (const FOutpostBossLandmarkDef& Pillar : Def.Pillars)
			{
				const float Clearance = Pillar.RadiusCm + BossRadiusCm + 120.f;
				if (FVector::DistSquared2D(Candidate, Pillar.ToVector()) < Clearance * Clearance)
				{
					return false;
				}
			}
			return true;
		};

		const FVector CenterFloor(Center.X, Center.Y, Def.FloorZ);
		if (IsSpotClear(CenterFloor) && FVector::DistSquared2D(CenterFloor, CurrentLocation) > FMath::Square(180.f))
		{
			return CenterFloor;
		}
		static constexpr float Radii[] = { 350.f, 700.f, 1050.f };
		for (float R : Radii)
		{
			for (int32 Dir = 0; Dir < 8; ++Dir)
			{
				const float AngleRad = FMath::DegreesToRadians(Dir * 45.f);
				const FVector Candidate(Center.X + FMath::Cos(AngleRad) * R, Center.Y + FMath::Sin(AngleRad) * R, Def.FloorZ);
				if (IsSpotClear(Candidate))
				{
					return Candidate;
				}
			}
		}
		return CenterFloor;
	}

	/**
	 * Anti-wall-pin guard: detects when a player is caught directly between the charging/advancing boss and
	 * the arena perimeter wall (or a pillar). Returns true when Porter must halt short AND outputs a smooth
	 * lateral escape offset so nobody can ever be pinned between Porter and a wall.
	 */
	inline bool ComputeAntiWallPinAdjustment(
		const FOutpostBossDef& Def,
		const FVector& BossLocation,
		const FVector& MoveDir,
		const FVector& PlayerLocation,
		float BossRadiusCm,
		FVector& OutLateralPlayerEscape)
	{
		OutLateralPlayerEscape = FVector::ZeroVector;
		FVector2D Dir2D(MoveDir.X, MoveDir.Y);
		if (!Dir2D.Normalize())
		{
			return false;
		}
		const FVector2D ToPlayer2D(PlayerLocation.X - BossLocation.X, PlayerLocation.Y - BossLocation.Y);
		const float Along = FVector2D::DotProduct(ToPlayer2D, Dir2D);
		const float Perp = FMath::Abs(ToPlayer2D.X * Dir2D.Y - ToPlayer2D.Y * Dir2D.X);
		const float PinReach = BossRadiusCm + AntiPinTriggerDistanceCm;
		if (Along < -20.f || Along > PinReach || Perp > BossRadiusCm + 110.f)
		{
			return false;
		}

		const FVector Center = Def.GetArenaCenter();
		const float PlayerDistFromCenter = FVector::Dist2D(PlayerLocation, Center);
		const float WallClearance = Def.ArenaRadiusCm - PlayerDistFromCenter;
		bool bNearObstacleBehindPlayer = WallClearance <= Def.PlayerWallPinClearanceCm;
		FVector2D ObstacleNormal2D = (FVector2D(Center.X - PlayerLocation.X, Center.Y - PlayerLocation.Y)).GetSafeNormal();

		if (!bNearObstacleBehindPlayer)
		{
			for (const FOutpostBossLandmarkDef& Pillar : Def.Pillars)
			{
				const FVector P = Pillar.ToVector();
				const FVector2D PlayerToPillar(P.X - PlayerLocation.X, P.Y - PlayerLocation.Y);
				const float DistToPillar = PlayerToPillar.Size() - Pillar.RadiusCm;
				if (DistToPillar <= Def.PlayerWallPinClearanceCm && FVector2D::DotProduct(PlayerToPillar, Dir2D) > 0.f)
				{
					bNearObstacleBehindPlayer = true;
					ObstacleNormal2D = (-PlayerToPillar).GetSafeNormal();
					break;
				}
			}
		}

		if (!bNearObstacleBehindPlayer)
		{
			return false;
		}

		// Choose the lateral tangent direction away from the boss centerline and slightly inward from the wall.
		const FVector2D LeftTangent(-Dir2D.Y, Dir2D.X);
		const float SideSign = FVector2D::DotProduct(ToPlayer2D, LeftTangent) >= 0.f ? 1.f : -1.f;
		FVector2D Escape2D = LeftTangent * SideSign * 1.15f + ObstacleNormal2D * 0.55f;
		if (!Escape2D.Normalize())
		{
			Escape2D = LeftTangent;
		}
		OutLateralPlayerEscape = FVector(Escape2D.X, Escape2D.Y, 0.f) * 145.f;
		return true;
	}

	/** Determines which add waves are now due (Porter: 2 waves of 3 runners = 6 total). */
	inline void CollectDueAddWaveIndices(
		const FOutpostBossDef& Def,
		float HealthFraction,
		int32 PillarStunCount,
		uint32 AlreadySpawnedMask,
		TArray<int32>& OutDueWaves)
	{
		OutDueWaves.Reset();
		for (int32 i = 0; i < Def.AddWaves.Num() && i < 32; ++i)
		{
			if ((AlreadySpawnedMask & (1u << i)) != 0)
			{
				continue;
			}
			const FOutpostBossAddWaveDef& Wave = Def.AddWaves[i];
			const bool bHealthReached = Wave.HealthFractionTrigger > 0.f && HealthFraction <= Wave.HealthFractionTrigger + KINDA_SMALL_NUMBER;
			const bool bStunReached = Wave.PillarStunTrigger > 0 && PillarStunCount >= Wave.PillarStunTrigger;
			if (bHealthReached || bStunReached)
			{
				OutDueWaves.Add(i);
			}
		}
	}

	/**
	 * Determines when an engaged boss encounter must reset cleanly (Auftrag I6b: solo downed OR all players in arena downed,
	 * or arena vacated — NEVER losing quest progress, and Rescue Drones never count as living players).
	 */
	inline bool ShouldResetEncounter(
		bool bEncounterEngaged,
		int32 LivingPlayersInArena,
		int32 TotalLivingPlayersInWorld,
		bool bSawPlayerDeathSinceEngage,
		double EmptyArenaSeconds,
		int32 DownedPlayersInArena = 0)
	{
		if (!bEncounterEngaged)
		{
			return false;
		}
		if (LivingPlayersInArena > 0)
		{
			return false;
		}
		if (DownedPlayersInArena > 0 || TotalLivingPlayersInWorld == 0 || bSawPlayerDeathSinceEngage)
		{
			return true;
		}
		return EmptyArenaSeconds >= EmptyArenaResetSeconds;
	}

	/** True when a point on the cave floor is sheltered behind one of the Brood Mother's cover rocks from Origin. */
	inline bool IsPointBehindCoverRock(
		const FOutpostBossDef& Def,
		const FVector& Origin,
		const FVector& PlayerLocation)
	{
		const FVector2D Orig2D(Origin.X, Origin.Y);
		const FVector2D Player2D(PlayerLocation.X, PlayerLocation.Y);
		const FVector2D ToPlayer = Player2D - Orig2D;
		const float PlayerDist = ToPlayer.Size();
		if (PlayerDist <= 10.f)
		{
			return false;
		}
		const FVector2D Dir = ToPlayer / PlayerDist;
		for (const FOutpostBossLandmarkDef& Rock : Def.CoverRocks)
		{
			const FVector R = Rock.ToVector();
			const FVector2D Rock2D(R.X, R.Y);
			const FVector2D ToRock = Rock2D - Orig2D;
			const float RockAlong = FVector2D::DotProduct(ToRock, Dir);
			// Rock must lie strictly between origin and player.
			if (RockAlong <= 0.f || RockAlong >= PlayerDist)
			{
				continue;
			}
			const float Perp = FMath::Abs(ToRock.X * Dir.Y - ToRock.Y * Dir.X);
			// Shadow widens slightly behind the rock so standing visibly behind it is reliably safe.
			const float SafeHalfWidth = FMath::Max(120.f, Rock.RadiusCm * 1.05f);
			if (Perp <= SafeHalfWidth && FVector2D::Distance(Player2D, Rock2D) <= Rock.RadiusCm + 520.f)
			{
				return true;
			}
		}
		return false;
	}

	/** Counts how many of the Brood Mother's two giant scythe claws (Parts 2 & 3) have been broken off. */
	inline int32 CountBrokenBroodScythes(uint16 BrokenBossParts)
	{
		int32 Count = 0;
		if ((BrokenBossParts & (1u << BroodScytheLeftPart)) != 0)
		{
			Count++;
		}
		if ((BrokenBossParts & (1u << BroodScytheRightPart)) != 0)
		{
			Count++;
		}
		return Count;
	}

	inline bool IsBroodAbdomenBroken(uint16 BrokenBossParts)
	{
		return (BrokenBossParts & (1u << BroodAbdomenPart)) != 0;
	}

	/**
	 * Computes Brood Mother hit-zone damage multiplier:
	 * - Glowing amber throat core (Part 9) is ONLY vulnerable during clearly shown open windows (bThroatWindowOpen),
	 *   preventing 4..12 s instant kills and keeping solo fights around ~3 minutes.
	 * - Note: OutpostCharacter::ServerShoot already applies Weapon.WeakspotMultiplier when IsWeakspot() is true,
	 *   so StuckDamageMultiplier stays calibrated without double-stacking.
	 */
	inline float ComputeBroodMotherDamageMultiplier(
		const FOutpostBossDef& Def,
		int32 PartIndex,
		uint16 BrokenBossParts,
		EOutpostBossAction Action,
		bool bThroatWindowOpen)
	{
		const FOutpostBossHitZoneDef* Zone = Def.FindHitZone(PartIndex);
		if (!Zone)
		{
			return 1.f;
		}
		if (PartIndex == BroodThroatCorePart)
		{
			const bool bOpen = bThroatWindowOpen || Action == EOutpostBossAction::ScreamWindup;
			return bOpen ? FMath::Max(0.25f, Zone->StuckDamageMultiplier) : FMath::Clamp(Zone->FrontDamageMultiplier, 0.25f, 1.f);
		}
		const bool bPartBroken = PartIndex >= 0 && PartIndex < 16 && (BrokenBossParts & (1u << PartIndex)) != 0;
		if (bPartBroken && Zone->Breakable)
		{
			return FMath::Max(0.45f, Zone->FrontDamageMultiplier * 0.72f);
		}
		return FMath::Max(0.25f, Zone->FrontDamageMultiplier);
	}

	/**
	 * Computes Brood Mother's ceiling anchor position (Finding 14):
	 * - Drifts laterally away if a player stands directly underneath her (< 460 cm) so camera pitch never exceeds 80 deg.
	 * - Dips her body/throat lower during open throat windows & ScreamWindup so the weakspot is comfortable to aim at.
	 */
	inline FVector ComputeBroodCeilingHangLocation(
		const FOutpostBossDef& Def,
		const FVector& NearestPlayerLocation,
		bool bHasPlayer,
		bool bThroatWindowOpen)
	{
		const FVector Center = Def.GetArenaCenter();
		FVector2D Offset2D = FVector2D::ZeroVector;
		if (bHasPlayer)
		{
			const FVector2D PlayerFromCenter(NearestPlayerLocation.X - Center.X, NearestPlayerLocation.Y - Center.Y);
			const float Dist2D = PlayerFromCenter.Size();
			if (Dist2D < BroodUnderPlayerMinOffsetCm)
			{
				FVector2D AwayDir = Dist2D > 5.f ? (-PlayerFromCenter / Dist2D) : FVector2D(1.f, 0.f);
				const float ShiftAmount = FMath::Lerp(BroodMaxLateralShiftCm, 0.f, FMath::Clamp(Dist2D / BroodUnderPlayerMinOffsetCm, 0.f, 1.f));
				Offset2D = AwayDir * ShiftAmount;
			}
		}
		const float DipZ = bThroatWindowOpen ? BroodThroatDipOffsetCm : 0.f;
		return FVector(Center.X + Offset2D.X, Center.Y + Offset2D.Y, Def.FloorZ + BroodCeilingHangHeightCm - DipZ);
	}

	/** Pure camera pitch angle in degrees from PlayerEye to TargetPoint (used to verify Finding 14 <= 80 deg). */
	inline float ComputeAimPitchDegrees(const FVector& PlayerEye, const FVector& TargetPoint)
	{
		const FVector Delta = TargetPoint - PlayerEye;
		const float Horiz = FMath::Max(1.f, Delta.Size2D());
		return FMath::RadiansToDegrees(FMath::Atan2(Delta.Z, Horiz));
	}

	/**
	 * Transposes a 4x4 row-major column-vector matrix (Mater.json layout: translation in last column)
	 * into Unreal Engine's row-vector FMatrix (translation in row 3). Must be applied strictly ONCE.
	 */
	inline bool TransposeColumnMatrixToUnreal(const FOutpostMat4Data& ColMat, FMatrix& OutMatrix)
	{
		if (!ColMat.IsValid())
		{
			OutMatrix = FMatrix::Identity;
			return false;
		}
		OutMatrix = FMatrix::Identity;
		for (int32 Row = 0; Row < 4; ++Row)
		{
			for (int32 Col = 0; Col < 4; ++Col)
			{
				OutMatrix.M[Col][Row] = ColMat.M[Row * 4 + Col];
			}
		}
		return true;
	}

	/** Converts a column-vector Mater.json world matrix into a rigid Unreal FTransform (scale = 1, transposed once). */
	inline bool ColumnMatrixToUnrealTransform(const FOutpostMat4Data& ColMat, FTransform& OutTransform)
	{
		FMatrix UeMat = FMatrix::Identity;
		if (!TransposeColumnMatrixToUnreal(ColMat, UeMat))
		{
			OutTransform = FTransform::Identity;
			return false;
		}
		const FQuat Rot = FQuat(UeMat).GetNormalized();
		const FVector Origin = UeMat.GetOrigin();
		OutTransform = FTransform(Rot, Origin, FVector::OneVector);
		return true;
	}

	/** Returns Brood Mother's authoritative hanging world transform (placement.ue_world_matrix or cave-ceiling fallback). */
	inline FTransform GetBroodHangWorldTransform(const FOutpostBossDef& Def)
	{
		FTransform Out = FTransform::Identity;
		if (Def.CeilingDrop.HasHangWorldMatrix() && ColumnMatrixToUnrealTransform(Def.CeilingDrop.HangWorldMatrix, Out))
		{
			return Out;
		}
		const FVector Center = Def.GetArenaCenter();
		return FTransform(FRotator(0.f, 180.f, 0.f), FVector(Center.X, Center.Y, Def.FloorZ + BroodCeilingHangHeightCm), FVector::OneVector);
	}

	/** Returns Brood Mother's authoritative landed world transform ((-2905, 1800, -2600) facing -X). */
	inline FTransform GetBroodLandedWorldTransform(const FOutpostBossDef& Def)
	{
		FTransform Out = FTransform::Identity;
		if (Def.CeilingDrop.HasLandedWorldMatrix() && ColumnMatrixToUnrealTransform(Def.CeilingDrop.LandedWorldMatrix, Out))
		{
			return Out;
		}
		if (Def.CeilingDrop.HasDropWorldMatrices() && ColumnMatrixToUnrealTransform(Def.CeilingDrop.DropWorldMatrices.Last(), Out))
		{
			return Out;
		}
		return FTransform(FRotator(0.f, 180.f, 0.f), FVector(-2905.f, 1800.f, Def.FloorZ), FVector::OneVector);
	}

	/** Resolves effective AS_Mater_Drop timings from bosses.json with safe fallback defaults when omitted. */
	inline FOutpostBossCeilingDropDef ResolveCeilingDropTimings(const FOutpostBossDef& Def)
	{
		FOutpostBossCeilingDropDef Out = Def.CeilingDrop;
		if (Out.DropFps <= 0.f) { Out.DropFps = 30.f; }
		if (Out.ReleaseSeconds <= 0.f) { Out.ReleaseSeconds = BroodReleaseShudderSeconds; }
		if (Out.ImpactSeconds <= Out.ReleaseSeconds + 0.05f) { Out.ImpactSeconds = BroodDropImpactSeconds; }
		if (Out.EndSeconds < Out.ImpactSeconds) { Out.EndSeconds = BroodDropEndSeconds; }
		if (Out.PushoutClearBySeconds <= Out.ReleaseSeconds || Out.PushoutClearBySeconds > Out.ImpactSeconds)
		{
			Out.PushoutClearBySeconds = FMath::Min(BroodDropPushoutClearBySeconds, Out.ImpactSeconds - 0.02f);
		}
		if (Out.ImpactMaxXCm <= Out.ImpactMinXCm || Out.ImpactMaxYCm <= Out.ImpactMinYCm)
		{
			Out.ImpactMinXCm = -3694.60f;
			Out.ImpactMaxXCm = -1331.98f;
			Out.ImpactMinYCm = 1149.32f;
			Out.ImpactMaxYCm = 2452.43f;
		}
		if (Out.PushoutMarginCm <= 0.f) { Out.PushoutMarginCm = 85.f; }
		return Out;
	}

	/** Computes Brood Mother's exact Z height at DropElapsedSeconds when drop.ue_world_matrices is absent (fallback). */
	inline float EvaluateCeilingDropZ(const FOutpostBossCeilingDropDef& Drop, float DropElapsedSeconds, float StartZ, float LandingZ)
	{
		if (DropElapsedSeconds <= Drop.ReleaseSeconds)
		{
			return StartZ;
		}
		const float FallDuration = FMath::Max(0.05f, Drop.ImpactSeconds - Drop.ReleaseSeconds);
		const float Alpha = FMath::Clamp((DropElapsedSeconds - Drop.ReleaseSeconds) / FallDuration, 0.f, 1.f);
		// Gravity-like quadratic ease-in that reaches LandingZ EXACTLY at ImpactSeconds (frame 58 = 1.933 s).
		return FMath::Lerp(StartZ, LandingZ, Alpha * Alpha);
	}

	/**
	 * Evaluates Brood Mother's exact world transform at DropElapsedSeconds from Mater.json's 73 drop.ue_world_matrices (30 Hz).
	 * Returns true when the authored world-matrix trajectory was used, or false when falling back to vertical drop.
	 */
	inline bool EvaluateCeilingDropTransform(
		const FOutpostBossDef& Def,
		float DropElapsedSeconds,
		const FVector& FallbackCurrentXY,
		float FallbackStartZ,
		FTransform& OutTransform)
	{
		const FOutpostBossCeilingDropDef Drop = ResolveCeilingDropTimings(Def);
		if (Drop.HasDropWorldMatrices())
		{
			const int32 MaxIdx = Drop.DropWorldMatrices.Num() - 1;
			const float FrameFloat = FMath::Clamp(DropElapsedSeconds * Drop.DropFps, 0.f, static_cast<float>(MaxIdx));
			const int32 Idx0 = FMath::Clamp(FMath::FloorToInt(FrameFloat), 0, MaxIdx);
			const int32 Idx1 = FMath::Clamp(Idx0 + 1, 0, MaxIdx);
			const float Frac = FMath::Clamp(FrameFloat - static_cast<float>(Idx0), 0.f, 1.f);

			FTransform T0 = FTransform::Identity;
			FTransform T1 = FTransform::Identity;
			if (ColumnMatrixToUnrealTransform(Drop.DropWorldMatrices[Idx0], T0)
				&& ColumnMatrixToUnrealTransform(Drop.DropWorldMatrices[Idx1], T1))
			{
				const FVector Loc = FMath::Lerp(T0.GetLocation(), T1.GetLocation(), Frac);
				const FQuat Rot = FQuat::Slerp(T0.GetRotation(), T1.GetRotation(), Frac).GetNormalized();
				OutTransform = FTransform(Rot, Loc, FVector::OneVector);
				return true;
			}
		}

		// Fallback when drop.ue_world_matrices is missing: vertical descent coupled to ReleaseSeconds/ImpactSeconds.
		const float LandingZ = Def.FloorZ + 140.f;
		const float StartZ = FallbackStartZ > LandingZ ? FallbackStartZ : (Def.FloorZ + BroodCeilingHangHeightCm);
		const float NextZ = EvaluateCeilingDropZ(Drop, DropElapsedSeconds, StartZ, LandingZ);
		OutTransform = FTransform(FRotator(0.f, 180.f, 0.f), FVector(FallbackCurrentXY.X, FallbackCurrentXY.Y, NextZ), FVector::OneVector);
		return false;
	}

	/** Maps a Brood Mother attack ID cleanly to its authored Mater.json animation clip name. */
	inline FName ResolveBroodClipIdForAttack(const FString& AttackId, bool bHanging)
	{
		if (AttackId.Equals(TEXT("brood_claw_swipe"), ESearchCase::IgnoreCase)) { return FName(TEXT("Slash")); }
		if (AttackId.Equals(TEXT("brood_acid_arc"), ESearchCase::IgnoreCase)) { return FName(TEXT("Arc")); }
		if (AttackId.Equals(TEXT("brood_roots_inner"), ESearchCase::IgnoreCase)
			|| AttackId.Equals(TEXT("brood_roots_outer"), ESearchCase::IgnoreCase)) { return FName(TEXT("Roots")); }
		if (AttackId.Equals(TEXT("brood_scream"), ESearchCase::IgnoreCase)) { return FName(TEXT("Scream")); }
		if (AttackId.Equals(TEXT("brood_stomp"), ESearchCase::IgnoreCase)) { return FName(TEXT("Stomp")); }
		if (AttackId.Equals(TEXT("brood_spit"), ESearchCase::IgnoreCase)) { return FName(TEXT("Spit")); }
		if (AttackId.Equals(TEXT("brood_draw"), ESearchCase::IgnoreCase)) { return FName(TEXT("Draw")); }
		if (AttackId.Equals(TEXT("brood_guard"), ESearchCase::IgnoreCase)) { return FName(TEXT("Guard")); }
		if (AttackId.Equals(TEXT("brood_flood"), ESearchCase::IgnoreCase)) { return FName(TEXT("Flood")); }
		if (AttackId.Equals(TEXT("brood_last_call"), ESearchCase::IgnoreCase)) { return FName(TEXT("LastCall")); }
		return bHanging ? FName(TEXT("Slash")) : FName(TEXT("Stomp"));
	}

	/** True when Point sits inside Brood Mother's authored world-space landing footprint (including scythes). */
	inline bool IsInsideBroodImpactFootprint(const FOutpostBossCeilingDropDef& Drop, const FVector& Point, float ExtraMarginCm = 0.f)
	{
		return Point.X >= (Drop.ImpactMinXCm - ExtraMarginCm)
			&& Point.X <= (Drop.ImpactMaxXCm + ExtraMarginCm)
			&& Point.Y >= (Drop.ImpactMinYCm - ExtraMarginCm)
			&& Point.Y <= (Drop.ImpactMaxYCm + ExtraMarginCm);
	}

	/** Euclidean 2D distance from Point to Brood Mother's landing footprint AABB (0 when inside). */
	inline float Distance2DToBroodImpactFootprint(const FOutpostBossCeilingDropDef& Drop, const FVector& Point)
	{
		const float Dx = Point.X < Drop.ImpactMinXCm ? (Drop.ImpactMinXCm - Point.X)
			: (Point.X > Drop.ImpactMaxXCm ? (Point.X - Drop.ImpactMaxXCm) : 0.f);
		const float Dy = Point.Y < Drop.ImpactMinYCm ? (Drop.ImpactMinYCm - Point.Y)
			: (Point.Y > Drop.ImpactMaxYCm ? (Point.Y - Drop.ImpactMaxYCm) : 0.f);
		return FMath::Sqrt(Dx * Dx + Dy * Dy);
	}

	/**
	 * Resolves the verified safe standing spot behind one of Brood Mother's cover rocks:
	 * uses authored safeSpot coordinates (from cover.json / bosses.json) when present,
	 * otherwise places it at 12.5 m (SafeSpotRadiusCm) from cave center behind the rock.
	 */
	inline FVector GetCoverRockSafeSpot(const FOutpostBossDef& Def, const FOutpostBossLandmarkDef& Rock)
	{
		if (Rock.HasAuthoredSafeSpot())
		{
			return Rock.GetAuthoredSafeSpot();
		}
		const FVector Center = Def.GetArenaCenter();
		const FVector R = Rock.ToVector();
		const FVector2D Outward = (FVector2D(R.X - Center.X, R.Y - Center.Y)).GetSafeNormal();
		const float DistFromCenter = Rock.SafeSpotRadiusCm > 100.f ? Rock.SafeSpotRadiusCm : BroodCoverSafeSpotRadiusCm;
		return FVector(Center.X + Outward.X * DistFromCenter, Center.Y + Outward.Y * DistFromCenter, Def.FloorZ);
	}

	/** Exact 2D OBB (when half-extents are authored) or circle containment test for an arena landmark. */
	inline bool IsPointInsideLandmark2D(const FOutpostBossLandmarkDef& Landmark, const FVector2D& Point2D, float ExtraPaddingCm = 0.f)
	{
		const FVector L = Landmark.ToVector();
		const FVector2D Rel = Point2D - FVector2D(L.X, L.Y);
		if (Landmark.HalfExtentX > 0.f && Landmark.HalfExtentY > 0.f)
		{
			const float Rad = FMath::DegreesToRadians(-Landmark.YawDegrees);
			const float CosA = FMath::Cos(Rad);
			const float SinA = FMath::Sin(Rad);
			const float LocalX = Rel.X * CosA - Rel.Y * SinA;
			const float LocalY = Rel.X * SinA + Rel.Y * CosA;
			return FMath::Abs(LocalX) < (Landmark.HalfExtentX + ExtraPaddingCm)
				&& FMath::Abs(LocalY) < (Landmark.HalfExtentY + ExtraPaddingCm);
		}
		const float PadRadius = Landmark.RadiusCm + ExtraPaddingCm;
		return Rel.SizeSquared() < PadRadius * PadRadius;
	}

	/** 2D segment vs landmark OBB/circle intersection test so landing pushout prefers obstacle-free slide paths. */
	inline bool SegmentIntersectsLandmark2D(
		const FOutpostBossLandmarkDef& Landmark,
		const FVector2D& Start2D,
		const FVector2D& End2D,
		float ExtraPaddingCm = 0.f)
	{
		const FVector L = Landmark.ToVector();
		const FVector2D Center2D(L.X, L.Y);
		if (Landmark.HalfExtentX > 0.f && Landmark.HalfExtentY > 0.f)
		{
			const float Rad = FMath::DegreesToRadians(-Landmark.YawDegrees);
			const float CosA = FMath::Cos(Rad);
			const float SinA = FMath::Sin(Rad);
			auto ToLocal = [&](const FVector2D& P) -> FVector2D
			{
				const FVector2D R = P - Center2D;
				return FVector2D(R.X * CosA - R.Y * SinA, R.X * SinA + R.Y * CosA);
			};
			const FVector2D A = ToLocal(Start2D);
			const FVector2D B = ToLocal(End2D);
			const FVector2D D = B - A;
			const float HalfX = Landmark.HalfExtentX + ExtraPaddingCm;
			const float HalfY = Landmark.HalfExtentY + ExtraPaddingCm;
			float TMin = 0.f;
			float TMax = 1.f;
			auto ClipAxis = [&](float StartCoord, float DeltaCoord, float HalfExtent) -> bool
			{
				if (FMath::IsNearlyZero(DeltaCoord, 1e-4f))
				{
					return FMath::Abs(StartCoord) <= HalfExtent;
				}
				float T0 = (-HalfExtent - StartCoord) / DeltaCoord;
				float T1 = (HalfExtent - StartCoord) / DeltaCoord;
				if (T0 > T1) { Swap(T0, T1); }
				TMin = FMath::Max(TMin, T0);
				TMax = FMath::Min(TMax, T1);
				return TMin <= TMax;
			};
			return ClipAxis(A.X, D.X, HalfX) && ClipAxis(A.Y, D.Y, HalfY);
		}
		const FVector2D Seg = End2D - Start2D;
		const float LenSq = Seg.SizeSquared();
		const float T = LenSq > 1e-4f ? FMath::Clamp(FVector2D::DotProduct(Center2D - Start2D, Seg) / LenSq, 0.f, 1.f) : 0.f;
		const FVector2D Closest = Start2D + Seg * T;
		const float PadRadius = Landmark.RadiusCm + ExtraPaddingCm;
		return FVector2D::DistSquared(Closest, Center2D) < PadRadius * PadRadius;
	}

	/**
	 * Computes a gentle, obstacle-safe destination OUTSIDE Brood Mother's authored world-space landing footprint
	 * (X [-3694.6..-1332.0], Y [1149.3..2452.4]) while keeping players inside the cave and clear of the 3 cover rocks.
	 * Players already outside the footprint (including all 3 verified 12.5 m cover-rock safe pockets) are NEVER moved.
	 * The 3 verified cover-rock safe spots are explicitly included as safe pushout targets.
	 */
	inline bool ComputeBroodLandingSafePushout(
		const FOutpostBossDef& Def,
		const FVector& PlayerLocation,
		FVector& OutSafeLocation)
	{
		OutSafeLocation = PlayerLocation;
		const FOutpostBossCeilingDropDef Drop = ResolveCeilingDropTimings(Def);
		if (!IsInsideBroodImpactFootprint(Drop, PlayerLocation, 0.f))
		{
			return false;
		}

		const FVector ArenaCenter = Def.GetArenaCenter();
		const FVector2D Center2D(ArenaCenter.X, ArenaCenter.Y);
		const float SafeArenaMax = FMath::Max(800.f, Def.ArenaRadiusCm - 110.f);
		const float Margin = Drop.PushoutMarginCm;
		const float RockClearancePad = BroodCoverSafePlayerHalfWidthCm + 8.f; // 84x84 cm player half-width (42 cm) + safety buffer

		auto IsValidSafeSpot = [&](const FVector2D& Pos2D) -> bool
		{
			if (IsInsideBroodImpactFootprint(Drop, FVector(Pos2D.X, Pos2D.Y, PlayerLocation.Z), 10.f))
			{
				return false;
			}
			if (FVector2D::Distance(Pos2D, Center2D) > SafeArenaMax)
			{
				return false;
			}
			for (const FOutpostBossLandmarkDef& Rock : Def.CoverRocks)
			{
				if (IsPointInsideLandmark2D(Rock, Pos2D, RockClearancePad))
				{
					return false;
				}
			}
			return true;
		};

		const FVector2D Player2D(PlayerLocation.X, PlayerLocation.Y);
		auto IsPathClearOfRocks = [&](const FVector2D& Dest2D) -> bool
		{
			for (const FOutpostBossLandmarkDef& Rock : Def.CoverRocks)
			{
				if (SegmentIntersectsLandmark2D(Rock, Player2D, Dest2D, BroodCoverSafePlayerHalfWidthCm))
				{
					return false;
				}
			}
			return true;
		};

		// Evaluate the 3 verified cover-rock safe pockets (12.5 m from center / cover.json) + shortest exits through
		// all 4 edges of the landing AABB, preferring an unobstructed gentle slide path!
		TArray<FVector2D> Candidates;
		Candidates.Reserve(16);
		for (const FOutpostBossLandmarkDef& Rock : Def.CoverRocks)
		{
			const FVector SafeSpot = GetCoverRockSafeSpot(Def, Rock);
			Candidates.Add(FVector2D(SafeSpot.X, SafeSpot.Y));
		}
		const float ClampedX = FMath::Clamp(PlayerLocation.X, Drop.ImpactMinXCm + 60.f, Drop.ImpactMaxXCm - 60.f);
		const float ClampedY = FMath::Clamp(PlayerLocation.Y, Drop.ImpactMinYCm + 60.f, Drop.ImpactMaxYCm - 60.f);
		Candidates.Add(FVector2D(ClampedX, Drop.ImpactMinYCm - Margin));
		Candidates.Add(FVector2D(ClampedX, Drop.ImpactMaxYCm + Margin));
		Candidates.Add(FVector2D(Drop.ImpactMaxXCm + Margin, ClampedY));
		Candidates.Add(FVector2D(Drop.ImpactMinXCm - Margin, ClampedY));
		Candidates.Add(FVector2D(ClampedX + 260.f, Drop.ImpactMinYCm - Margin));
		Candidates.Add(FVector2D(ClampedX - 260.f, Drop.ImpactMinYCm - Margin));
		Candidates.Add(FVector2D(ClampedX + 260.f, Drop.ImpactMaxYCm + Margin));
		Candidates.Add(FVector2D(ClampedX - 260.f, Drop.ImpactMaxYCm + Margin));
		Candidates.Add(FVector2D(Drop.ImpactMaxXCm + Margin, ClampedY + 260.f));
		Candidates.Add(FVector2D(Drop.ImpactMaxXCm + Margin, ClampedY - 260.f));

		bool bFoundUnobstructed = false;
		float BestUnobstructedDistSq = TNumericLimits<float>::Max();
		FVector2D BestUnobstructedPos = Player2D;

		bool bFoundAny = false;
		float BestAnyDistSq = TNumericLimits<float>::Max();
		FVector2D BestAnyPos = Player2D;

		for (const FVector2D& Cand : Candidates)
		{
			if (!IsValidSafeSpot(Cand))
			{
				continue;
			}
			const float DistSq = FVector2D::DistSquared(Player2D, Cand);
			if (IsPathClearOfRocks(Cand) && DistSq < BestUnobstructedDistSq)
			{
				BestUnobstructedDistSq = DistSq;
				BestUnobstructedPos = Cand;
				bFoundUnobstructed = true;
			}
			if (DistSq < BestAnyDistSq)
			{
				BestAnyDistSq = DistSq;
				BestAnyPos = Cand;
				bFoundAny = true;
			}
		}
		if (bFoundUnobstructed)
		{
			OutSafeLocation = FVector(BestUnobstructedPos.X, BestUnobstructedPos.Y, PlayerLocation.Z);
			return true;
		}
		if (bFoundAny)
		{
			OutSafeLocation = FVector(BestAnyPos.X, BestAnyPos.Y, PlayerLocation.Z);
			return true;
		}
		// Guaranteed fallback: first verified cover rock safe spot or south rim outside YMin inside cave.
		if (!Def.CoverRocks.IsEmpty())
		{
			const FVector FallbackSpot = GetCoverRockSafeSpot(Def, Def.CoverRocks[0]);
			OutSafeLocation = FVector(FallbackSpot.X, FallbackSpot.Y, PlayerLocation.Z);
			return true;
		}
		OutSafeLocation = FVector(ArenaCenter.X, Drop.ImpactMinYCm - Margin, PlayerLocation.Z);
		return true;
	}

	/**
	 * Pure server-side hit-zone proximity validation helper (Finding 5):
	 * verifies the reported impact point actually sits within the zone's world bounds + lag slack.
	 */
	inline bool ValidateHitZoneLocation(
		const FVector& ImpactPoint,
		const FVector& ZoneCenter,
		float ZoneBoundingRadiusCm,
		bool bZoneIntact,
		bool bLineOfSightClear,
		float LagSlackCm = 65.f)
	{
		if (!bZoneIntact || !bLineOfSightClear)
		{
			return false;
		}
		const float MaxDist = FMath::Max(25.f, ZoneBoundingRadiusCm) + FMath::Max(0.f, LagSlackCm);
		return FVector::DistSquared(ImpactPoint, ZoneCenter) <= MaxDist * MaxDist;
	}

	/**
	 * Deterministic fight-duration model (Main's Kampfdauer test):
	 * computes expected solo time-to-kill in seconds given sustained weapon DPS, weapon weakspot multiplier,
	 * player hit rate, shooting uptime, and boss effective average multiplier.
	 */
	inline float EstimateBossFightDurationSeconds(
		float BossMaxHealth,
		float WeaponSustainedDps,
		float HitRate01,
		float ShootingUptime01,
		float EffectiveDamageMultiplier)
	{
		const float EffDps = FMath::Max(0.1f, WeaponSustainedDps * HitRate01 * ShootingUptime01 * EffectiveDamageMultiplier);
		return BossMaxHealth / EffDps;
	}

	/**
	 * Visibly alters brood_claw_swipe when 1 or 2 scythe claws are broken off:
	 * narrows the floor line hazard, slows the warning telegraph and lowers damage.
	 */
	inline FOutpostAttackDef ComputeBroodClawAttackOverride(const FOutpostAttackDef& BaseDef, uint16 BrokenBossParts)
	{
		FOutpostAttackDef Out = BaseDef;
		const int32 BrokenScythes = CountBrokenBroodScythes(BrokenBossParts);
		if (BrokenScythes == 1)
		{
			Out.HalfWidth = FMath::Max(80.f, BaseDef.HalfWidth * 0.70f);
			Out.WarningSeconds = BaseDef.WarningSeconds + 0.25f;
			Out.Damage = BaseDef.Damage * 0.88f;
		}
		else if (BrokenScythes >= 2)
		{
			Out.HalfWidth = FMath::Max(70.f, BaseDef.HalfWidth * 0.52f);
			Out.WarningSeconds = BaseDef.WarningSeconds + 0.45f;
			Out.Damage = BaseDef.Damage * 0.75f;
		}
		return Out;
	}

	/**
	 * Scales Brood Mother egg cluster supply for 1..6 participants (always fair solo!)
	 * and visibly weakens egg spawning/hatching once her egg abdomen (Part 4) is broken.
	 */
	inline void ComputeBroodEggSupply(
		int32 ParticipantCount,
		bool bAbdomenBroken,
		int32& OutClusterCount,
		float& OutEggHealth,
		float& OutHatchSeconds,
		int32& OutHatchlingsPerEgg)
	{
		const int32 Players = FMath::Clamp(ParticipantCount, 1, 6);
		if (Players <= 1)
		{
			OutClusterCount = 1;
			OutEggHealth = 70.f;
			OutHatchSeconds = 11.0f;
			OutHatchlingsPerEgg = 1;
		}
		else if (Players <= 3)
		{
			OutClusterCount = bAbdomenBroken ? 1 : 2;
			OutEggHealth = 95.f;
			OutHatchSeconds = 10.5f;
			OutHatchlingsPerEgg = 1;
		}
		else
		{
			OutClusterCount = bAbdomenBroken ? 2 : (Players >= 6 ? 4 : 3);
			OutEggHealth = 125.f;
			OutHatchSeconds = 10.0f;
			OutHatchlingsPerEgg = 2;
		}
		if (bAbdomenBroken)
		{
			OutHatchSeconds += 4.5f;
			OutEggHealth = FMath::Max(45.f, OutEggHealth * 0.80f);
		}
	}

	/** Applies damage to a breakable boss hit zone and sets its BrokenBossParts bit once depleted. */
	inline bool ApplyBreakableZoneDamage(
		const FOutpostBossDef& Def,
		int32 PartIndex,
		float Damage,
		float* InOutPartHealth,
		int32 PartHealthCount,
		uint16& InOutBrokenParts)
	{
		if (Damage <= 0.f || !InOutPartHealth || PartIndex < 0 || PartIndex >= PartHealthCount || PartIndex >= 16)
		{
			return false;
		}
		const FOutpostBossHitZoneDef* Zone = Def.FindHitZone(PartIndex);
		if (!Zone || !Zone->Breakable || Zone->PartHealth <= 0.f)
		{
			return false;
		}
		if ((InOutBrokenParts & (1u << PartIndex)) != 0)
		{
			return false;
		}
		InOutPartHealth[PartIndex] -= Damage;
		if (InOutPartHealth[PartIndex] <= 0.f)
		{
			InOutPartHealth[PartIndex] = 0.f;
			InOutBrokenParts |= static_cast<uint16>(1u << PartIndex);
			return true;
		}
		return false;
	}
}

/** Non-replicated visual-only actor for boss arena overlays (pillar cracks/rubble, ceiling silk strands). */
UCLASS(NotBlueprintable)
class AOutpostBossPropActor : public AActor
{
	GENERATED_BODY()

public:
	AOutpostBossPropActor();

	USceneComponent* GetPropRoot() const { return Root.Get(); }

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;
};

/** Replicated world-event state for Brood Mother's h8_brood_release cave ring collapse (K1-compatible). */
USTRUCT()
struct FOutpostBroodReleaseNetState
{
	GENERATED_BODY()

	/** True once h8_brood_release has fired (four ~10 m cave ring pieces released); false when intact/reset. */
	UPROPERTY() bool bReleased = false;
	/** True on post-victory reload or late-join so clients apply the final broken state immediately without animation. */
	UPROPERTY() bool bInstantEndState = false;
	/** Finding 2 (28441c8): shared server clock timestamp when live release began (>= 0 takes precedence over instant end state while falling). */
	UPROPERTY() double ReleaseStartServerTime = -1.0;
	UPROPERTY() uint16 Revision = 0;
};

DECLARE_MULTICAST_DELEGATE_FourParams(
	FOnOutpostBroodReleaseEvent,
	UWorld* /*World*/,
	FName /*EventName*/,
	bool /*bReleased*/,
	bool /*bInstant*/);

/**
 * Always-relevant replicated world actor owning the h8_brood_release cave-ring state:
 * - Server triggers h8_brood_release once when Brood Mother lets go after her 0.4 s shudder.
 * - Boss reset restores the intact state; loading after victory or late-joining applies the final state immediately.
 * - Placeholder ring pieces & falling debris strictly use NoCollision and deal 0 damage.
 */
UCLASS(NotBlueprintable)
class AOutpostBroodReleaseState : public AActor
{
	GENERATED_BODY()

public:
	AOutpostBroodReleaseState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static AOutpostBroodReleaseState* Find(const UWorld* World);
	static AOutpostBroodReleaseState* FindOrSpawn(UWorld* World);
	static FOnOutpostBroodReleaseEvent& OnBroodReleaseEvent();

	/** Server: fires h8_brood_release once (idempotent while already released). Returns true if newly triggered. */
	bool TriggerReleaseOnServer(bool bInstant = false);

	/** Server: reverts h8_brood_release on boss encounter reset so the 4 cave ring pieces return intact. */
	void ResetReleaseOnServer();

	/** Server: checks quest progress on load and jumps immediately to the final released state if H8 is already won. */
	bool SyncFromQuestProgressOnServer(const FString& PlayerKey = FString());

	/** Test/Late-join helper: simulates a newly connected client receiving the replicated server snapshot for the first time. */
	void ApplyReplicatedStateForLateJoiner(const FOutpostBroodReleaseNetState& ServerSnapshot, double SimulatedServerNow = -1.0);

	bool IsReleased() const { return ReleaseState.bReleased; }
	bool WasLastApplyInstant() const { return bLastApplyWasInstant; }
	bool IsBreakAnimationPlaying() const { return bBreakAnimActive; }
	float GetBreakAnimElapsed() const { return BreakAnimElapsed; }
	int32 GetServerTriggerCount() const { return ServerTriggerCount; }
	const FOutpostBroodReleaseNetState& GetReleaseState() const { return ReleaseState; }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetRingPieceMeshes() const { return RingPieces; }

private:
	UFUNCTION()
	void OnRep_ReleaseState();

	void EnsureRingPiecesBuilt();
	void ApplyStateLocally(bool bEffectiveInstant, float InitialElapsedSeconds = 0.f);

	UPROPERTY(ReplicatedUsing = OnRep_ReleaseState)
	FOutpostBroodReleaseNetState ReleaseState;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> RingPieces;

	FVector RingRestLocations[4] = {};
	FRotator RingRestRotations[4] = {};
	bool bHasAppliedInitialRep = false;
	bool bLastApplyWasInstant = false;
	bool bBreakAnimActive = false;
	float BreakAnimElapsed = 0.f;
	int32 ServerTriggerCount = 0;
};

DECLARE_MULTICAST_DELEGATE_FourParams(
	FOnOutpostAmmoCrateUsed,
	UWorld* /*World*/,
	AOutpostCharacter* /*Player*/,
	const FString& /*CrateId*/,
	int32 /*RefilledSlots*/);

/** Finding 3 (28441c8): replicated per-player ammo crate cooldown timestamp (shared server clock) so clients know their own cooldown & ready color. */
USTRUCT()
struct FOutpostAmmoCrateCooldownEntry
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerKey;
	UPROPERTY() double ReadyServerTime = 0.0;
};

/**
 * Replicated usable ammo supply crate placed in Porter's hall and Brood Mother's cave:
 * - Server-authoritative per-player refill of carried weapon reserves (main + sidearm with finite reserve).
 * - Independent per-player cooldown replicated to clients; stripe color automatically returns ready when cooldown expires or on ResetBossEncounter().
 * - Reachable directly from each arena entrance without running through the boss.
 */
UCLASS(NotBlueprintable)
class AOutpostBossAmmoCrate : public AActor
{
	GENERATED_BODY()

public:
	AOutpostBossAmmoCrate();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	void ConfigureCrate(const FString& InCrateId, float InYawDegrees, float InCooldownSeconds, float InUseRadiusCm);

	/** Server: attempts to refill carried weapon reserves for Player if within UseRadiusCm and off per-player cooldown. */
	bool TryUseOnServer(AOutpostCharacter* Player, double NowOverride = -1.0);

	/** Server: immediately clears all per-player cooldowns (called on boss encounter reset after defeat). */
	void ResetCooldownsOnServer();

	float GetRemainingCooldownSeconds(const AOutpostCharacter* Player, double NowOverride = -1.0) const;
	bool IsReadyForPlayer(const AOutpostCharacter* Player, double NowOverride = -1.0) const;
	/** Refreshes the crate's local ready color for LocalPlayer (or first local pawn when null). */
	void SyncLocalReadyVisual(const AOutpostCharacter* LocalPlayerOverride = nullptr, double NowOverride = -1.0);
	bool IsRenderedReady() const { return bLastRenderedReady; }
	const TArray<FOutpostAmmoCrateCooldownEntry>& GetReplicatedCooldowns() const { return ReplicatedCooldowns; }
	const FString& GetCrateId() const { return CrateId; }
	float GetUseRadiusCm() const { return UseRadiusCm; }
	float GetCooldownSeconds() const { return CooldownSeconds; }
	int32 GetServerUseCount() const { return ServerUseCount; }

	static FOnOutpostAmmoCrateUsed& OnAmmoCrateUsedOnServer();

private:
	UFUNCTION()
	void OnRep_ResetRevision();

	UFUNCTION()
	void OnRep_Cooldowns();

	static FString ResolvePlayerCooldownKey(const AOutpostCharacter* Player);
	void BuildCrateVisuals();
	void RefreshReadyVisual(bool bReady);

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CrateMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StripeMesh;

	UPROPERTY(Replicated)
	FString CrateId;

	UPROPERTY(Replicated)
	float CooldownSeconds = OutpostBossRules::DefaultAmmoCrateCooldownSeconds;

	UPROPERTY(Replicated)
	float UseRadiusCm = OutpostBossRules::DefaultAmmoCrateUseRadiusCm;

	UPROPERTY(ReplicatedUsing = OnRep_ResetRevision)
	uint16 ResetRevision = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Cooldowns)
	TArray<FOutpostAmmoCrateCooldownEntry> ReplicatedCooldowns;

	bool bLastRenderedReady = true;
	int32 ServerUseCount = 0;
};

/**
 * Replicated boss controller component attached to AOutpostEnemy.
 * Remains completely dormant (zero tick cost) for regular enemies and activates automatically when an enemy
 * matches a boss entry in Content/Data/bosses.json by QuestTag or EnemyDefId.
 */
UCLASS()
class UOutpostBossComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOutpostBossComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: binds this enemy to a boss definition from bosses.json. */
	bool ConfigureForBoss(int32 InBossDefIndex);

	/** Server: clears boss mode when the enemy is reused as a normal enemy. */
	void ClearBossState();

	bool IsActiveBoss() const { return BossState.BossKind != EOutpostBossKind::None && BossState.BossDefIndex != INDEX_NONE; }
	bool IsEncounterEngaged() const { return BossState.bEncounterEngaged; }
	bool IsThroatWindowOpen() const { return BossState.bThroatWindowOpen || BossState.Action == EOutpostBossAction::ScreamWindup; }
	bool IsFallingToDeath() const { return BossState.Action == EOutpostBossAction::CeilingFall; }
	bool IsVictoryLocked() const { return BossState.bVictoryLocked; }
	bool CanResetOnPlayerWipe() const;
	/** Finding 1 (28441c8): true once Brood Mother has released at 0.400 s and the fall is locked to finish victory. */
	bool IsCeilingFallVictoryLocked() const { return BossState.Action == EOutpostBossAction::CeilingFall && BossState.bVictoryLocked; }
	/** True while Brood Mother is hanging from cave ceiling roots or executing her drop trajectory (must never be pulled to floor). */
	bool IsBroodHangingOrDropping() const
	{
		return BossState.BossKind == EOutpostBossKind::BroodMother
			&& (BossState.BroodPose == EOutpostBroodPose::Hanging
				|| BossState.BroodPose == EOutpostBroodPose::Dropping
				|| BossState.Action == EOutpostBossAction::CeilingFall);
	}
	EOutpostBossKind GetBossKind() const { return BossState.BossKind; }
	EOutpostBossAction GetBossAction() const { return BossState.Action; }
	EOutpostBroodPose GetBroodPose() const { return BossState.BroodPose; }
	FName GetActiveClipId() const { return BossState.ActiveClipId; }
	uint8 GetClipRevision() const { return BossState.ClipRevision; }
	/** Finding 2 (28441c8): computes elapsed fall time from replicated server start timestamp on both server and clients. */
	float GetCeilingDropElapsed(double ServerNowOverride = -1.0) const;
	double GetCeilingDropStartServerTime() const { return BossState.CeilingDropStartServerTime; }
	const FOutpostBossState& GetBossState() const { return BossState; }
	const FOutpostBossDef* GetBossDef() const;
	uint8 GetPillarDamageStage(int32 PillarIndex) const { return BossState.GetPillarDamageStage(PillarIndex); }
	int32 GetStuckPillarIndex() const { return static_cast<int32>(BossState.StuckPillarIndex); }
	bool IsStuckInPillar() const { return BossState.Action == EOutpostBossAction::StuckInPillar && BossState.StuckPillarIndex >= 0; }
	int32 GetPillarStunCount() const { return PillarStunCount; }
	int32 GetSelfUnstickCount() const { return SelfUnstickCount; }
	int32 GetEncounterResetCount() const { return EncounterResetCount; }
	int32 GetTotalSpawnedAdds() const { return TotalSpawnedAdds; }
	int32 GetActiveEggCount() const { return ActiveEggs.Num(); }
	int32 GetLivingAddCount() const;
	int32 GetHatchedEggCount() const { return HatchedEggCount; }
	int32 GetDestroyedEggCount() const { return DestroyedEggCount; }
	int32 GetScaledParticipantCount() const { return ScaledParticipantCount; }
	uint16 GetBrokenBossParts() const { return BossState.BrokenBossParts; }
	bool IsBossPartBroken(int32 PartIndex) const { return PartIndex >= 0 && PartIndex < 16 && (BossState.BrokenBossParts & (1u << PartIndex)) != 0; }
	bool DidFinishByCeilingFall() const { return bFinishedByCeilingFall; }
	uint32 GetLastBossAttackId() const { return LastBossAttackId; }

	/** Returns the named skeletal socket/bone for future 3D model replacement. */
	FName GetHitZoneSocketName(int32 PartIndex) const;
	bool IsHitZoneWeakspot(int32 PartIndex) const;
	bool IsFrontArmorHit(int32 PartIndex, const FVector& ShotDirection) const;

	/** Computes directional/weakspot/stuck damage scaling for an accepted shot. */
	float ModifyIncomingDamage(int32 PartIndex, float RawDamage, const FVector& ShotDirection) const;

	/** Server: updates breakable boss hit zones when an accepted shot lands. Returns true when a part just broke. */
	bool NotifyBossHit(int32 PartIndex, float AdjustedDamage, const FVector& Direction);

	/** Server: main per-tick boss brain (called from AOutpostEnemy::Think when IsActiveBoss()). */
	void ServerTickBoss(float DeltaSeconds);

	/** Server: intercepts lethal damage when Brood Mother finishes by CeilingFall so quest victory waits for real floor impact. */
	bool TryBeginDeferredCeilingFall();

	/** Server: called when the boss dies (cancels all active attacks, cleans up adds/eggs). */
	void OnBossDeath();

	/** True when any Brood Mother in World is currently winding up her Scream near Location (hatchlings hold back). */
	static bool IsAnyBroodScreamActiveNear(const UWorld* World, const FVector& Location);

	/**
	 * Auftrag I6b (shared 3D boss arena ownership test aligned with jam/gegner fc1417e):
	 * Checks vertical FloorZ band (+/- 950 cm) and horizontal arena radius (+ ArenaResetMarginCm, capped by SearchRadiusCm)
	 * so Porter (Z=0) and Brood Mother (Z=-2600) never cross-match.
	 */
	static bool IsPointInsideBossArena(const FOutpostBossDef& Def, const FVector& Point, float SearchRadiusCm = 3500.f);

	/**
	 * Auftrag I6b (Programmierung death/drone hook): cleanly restarts any engaged boss near ArenaHint when
	 * a solo player goes down or all group members in the boss arena are downed. Preserves all quest progress!
	 */
	static int32 NotifyAllPlayersDownedInBossArena(UWorld* World, const FVector& ArenaHint, float SearchRadiusCm = 3500.f);

	/** Auftrag I6b: cleanly restarts every engaged boss in World without losing quest progress. */
	static int32 ResetAllEngagedBosses(UWorld* World);

	/** Auftrag I6b: true when Actor must be ignored by all enemies & bosses (e.g. Rescue Drone). */
	static bool IsActorIgnoredByEnemies(const AActor* Actor);

	/** HW1 P11: O(active bosses) registry queries replacing per-frame full-world actor scans. */
	static bool HasAnyEngagedBoss(const UWorld* World);
	static void GetActiveBosses(const UWorld* World, TArray<UOutpostBossComponent*>& OutBosses);
	static int32 GetRegisteredBossCount(const UWorld* World);

	/** Server: lets Player use the nearest ready boss arena ammo crate within UseRadiusCm (e.g. from Use/E input). */
	static bool TryUseNearbyAmmoCrateOnServer(UWorld* World, AOutpostCharacter* Player, double NowOverride = -1.0);

	/** Exposes the active boss arena ammo supply crates for UI prompts and automated verification. */
	const TArray<TObjectPtr<AOutpostBossAmmoCrate>>& GetAmmoCrates() const { return AmmoCrateActors; }

	/** Test helper: forces Brood Mother's throat weakspot window open or closed. */
	void SetThroatWindowForTest(bool bOpen);

	/** Test helper: steps Brood Mother's replicated ceiling-fall physics tick cleanly. */
	bool StepCeilingFallForTest(float DeltaSeconds);

	/** Test helper: exercises live participant health scaling without needing multiple PlayerControllers. */
	void ApplyParticipantCountForTest(int32 ParticipantCount);

	/** Exposes SafeCoverActor Z for elevation verification tests (Finding 13). */
	const AOutpostBossPropActor* GetScreamSafeCoverActor() const { return ScreamSafeCoverActor.Get(); }

	/** Server: cleanly resets the entire boss encounter (health, position, adds, eggs, pillar damage, phase). */
	void ResetBossEncounter();

	/** Configures recognizable placeholder boss silhouette and camera-safe collision on the owning enemy. */
	void ConfigureBossVisuals();

	/** Client/ListenServer: applies boss-specific visual posture (windup, charge, pillar stun glow, ceiling fall). */
	void UpdateBossVisuals(float DeltaSeconds);

	/** Server: keeps BaseMaxHealth in sync when ApplyStatOverrides runs after ConfigureForBoss. */
	void SyncBaseMaxHealth(float NewBaseMaxHealth);

	/** Test helper: forces Porter immediately into Charging along Direction to verify pillar-impact rules. */
	bool ForceStartChargeForTest(const FVector& Direction);

	/** Test helper: ends Porter's StuckInPillar state cleanly after a simulated stun window without resetting HP. */
	void EndPillarStunForTest();

	/** Test helper: spawns Brood Mother egg clusters immediately for automated testing. */
	int32 ForceSpawnBroodEggsForTest(int32 ParticipantCountOverride = 0);

	/** Test helper: ticks Brood Mother egg timers using a simulated world clock. */
	void TickBroodEggsAtTimeForTest(double SimulatedNow);

	/** Test helper: triggers a specific Brood Mother attack ID cleanly from the cave floor. */
	uint32 TriggerBroodAttackForTest(const FString& AttackId, const FVector& TargetDirection);

	/** Test helper: places Brood Mother in her grounded post-landing stance ((-2905, 1800, -2600), facing -X). */
	void ForceEnterGroundedPoseForTest();

private:
	struct FActiveBroodEgg
	{
		TWeakObjectPtr<AOutpostEnemy> EggActor;
		int32 SpotIndex = 0;
		double SpawnTime = 0.0;
		double HatchTime = 0.0;
		int32 HatchlingsOnTimeout = 1;
	};

	UFUNCTION()
	void OnRep_BossState(const FOutpostBossState& OldState);

	AOutpostEnemy* GetEnemyOwner() const;
	void SetBossAction(EOutpostBossAction NewAction, double Now);
	void SetBossClip(FName ClipId);
	void TransitionBroodToGroundedPose(const FOutpostBossDef& Def, double Now);
	void InitializeBreakablePartHealth(const FOutpostBossDef& Def);
	void ServerTickPorter(const FOutpostBossDef& Def, const FOutpostBossPhaseDef& Phase, float DeltaSeconds, double Now);
	void ServerTickBroodMother(const FOutpostBossDef& Def, const FOutpostBossPhaseDef& Phase, float DeltaSeconds, double Now);
	void TickBroodEggs(const FOutpostBossDef& Def, double Now);
	int32 SpawnBroodEggClusters(const FOutpostBossDef& Def, double Now, int32 ParticipantCount);
	uint32 TriggerBroodAttack(const FOutpostBossDef& Def, const FString& AttackId, const FVector& AimDir, double Now);
	void CleanupBroodEggs();
	void TickBroodCeilingFall(const FOutpostBossDef& Def, float DeltaSeconds);
	void PushPlayersGentlyOutOfLandingZone(const FOutpostBossDef& Def, const FOutpostBossCeilingDropDef& Drop, float DeltaSeconds);
	void CleanupPendingDeadHelpers(double Now, bool bForceImmediate);
	void RefreshAmmoSupplyCrates();
	void ResetAmmoSupplyCrateCooldowns();
	void ClearAmmoSupplyCrates();
	void RefreshBroodSilkVisuals();
	void ClearBroodSilkVisuals();
	void RefreshScreamSafeCoverVisuals(bool bVisible);
	void StartPorterChargeWindup(const FOutpostBossDef& Def, const FOutpostBossPhaseDef& Phase, AOutpostCharacter* Target, double Now);
	void ExecutePorterChargeStep(const FOutpostBossDef& Def, const FOutpostBossPhaseDef& Phase, float DeltaSeconds, double Now);
	void EnterPorterStuckInPillar(const FOutpostBossDef& Def, const FOutpostBossPhaseDef& Phase, int32 PillarIndex, double Now);
	void CheckAndSpawnPorterAddWaves(const FOutpostBossDef& Def, double Now);
	void SpawnAddWave(const FOutpostBossDef& Def, const FOutpostBossAddWaveDef& Wave);
	void CleanupSpawnedAdds();
	void EnforceAntiWallPin(const FOutpostBossDef& Def, const FVector& MoveDir, bool& OutMustHalt);
	void PerformBossSelfUnstick(const FOutpostBossDef& Def, double Now);
	void RefreshPillarDamageVisuals();
	void ClearPillarDamageVisuals();
	AOutpostCharacter* FindNearestLivingPlayerInArena(
		const FOutpostBossDef& Def,
		int32& OutArenaCount,
		int32& OutWorldLivingCount,
		bool& OutAnyDeadPlayerInWorld,
		int32* OutArenaDownedCount = nullptr) const;
	void ApplyParticipantHealthScaling(const FOutpostBossDef& Def, int32 ParticipantCount);

	UPROPERTY(ReplicatedUsing = OnRep_BossState)
	FOutpostBossState BossState;

	UPROPERTY()
	TArray<TObjectPtr<AOutpostBossPropActor>> PillarDamageVisualActors;

	UPROPERTY()
	TObjectPtr<AOutpostBossPropActor> BroodSilkActor;

	UPROPERTY()
	TObjectPtr<AOutpostBossPropActor> ScreamSafeCoverActor;

	UPROPERTY()
	TArray<TObjectPtr<AOutpostBossAmmoCrate>> AmmoCrateActors;

	struct FPendingDeadHelper
	{
		TWeakObjectPtr<AOutpostEnemy> Actor;
		double DestroyAtTime = 0.0;
	};

	TArray<TWeakObjectPtr<AOutpostEnemy>> SpawnedAdds;
	TArray<FPendingDeadHelper> PendingDeadHelpers;
	TArray<FActiveBroodEgg> ActiveEggs;
	float BossPartHealth[13] = {};
	FVector EncounterHomeLocation = FVector::ZeroVector;
	FRotator EncounterHomeRotation = FRotator::ZeroRotator;
	float BaseMaxHealth = 0.f;
	int32 ScaledParticipantCount = 1;
	double ActionEnteredTime = 0.0;
	double NextChargeTime = 0.0;
	double NextSlamTime = 0.0;
	double NextBroodAttackTime = 0.0;
	double NextBroodScreamTime = 0.0;
	double NextBroodEggTime = 0.0;
	double NextLegacyBroodlingScanTime = 0.0;
	int32 CachedLegacyBroodlingCount = 0;
	double ThroatWindowUntilTime = 0.0;
	int32 BroodRotationStep = 0;
	float CeilingDropStartZ = 0.f;
	float CeilingDropElapsed = 0.f;
	bool bBroodReleaseDispatched = false;
	bool bCeilingImpactDispatched = false;
	bool bBroodFirstScreamCalloutFired = false;
	bool bLoggedMissingDropMatrixWarning = false;
	double StuckUntilTime = 0.0;
	double RecoverUntilTime = 0.0;
	FVector ChargeStartLocation = FVector::ZeroVector;
	float ChargeDistanceTraveled = 0.f;
	uint32 LastBossAttackId = 0;
	uint32 SpawnedWaveMask = 0;
	int32 PillarStunCount = 0;
	int32 SelfUnstickCount = 0;
	int32 EncounterResetCount = 0;
	int32 TotalSpawnedAdds = 0;
	int32 HatchedEggCount = 0;
	int32 DestroyedEggCount = 0;
	bool bFinishedByCeilingFall = false;
	float CeilingFallVisualOffsetZ = 0.f;

	// Stall / self-unstick tracking
	FVector ProgressAnchorLocation = FVector::ZeroVector;
	double ProgressAnchorTime = -1.0;

	// Wipe / death reset tracking
	bool bSawPlayerDeathSinceEngage = false;
	bool bSawAnyPlayerSinceEngage = false;
	double EmptyArenaSince = -1.0;
	int32 LastKnownLivingPlayers = 0;
};
