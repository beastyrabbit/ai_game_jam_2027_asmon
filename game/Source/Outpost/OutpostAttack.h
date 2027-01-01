#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostAttack.generated.h"

class AController;
class AGameModeBase;
class AOutpostCharacter;
class AOutpostEnemy;
class APlayerController;
class UStaticMeshComponent;

/** Four data-driven base shapes for telegraphed enemy attacks. */
UENUM()
enum class EOutpostAttackShape : uint8
{
	Circle = 0,
	Cone = 1,
	Line = 2,
	Ring = 3,
};

/** One attack definition loaded from Content/Data/attacks.json. Field names match JSON keys. */
USTRUCT()
struct FOutpostAttackDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Name;
	/** "circle", "cone", "line", or "ring". */
	UPROPERTY() FString Shape = TEXT("circle");
	/** True for floor-telegraphed attacks, which enforce at least 1.0 s warning time. */
	UPROPERTY() bool GroundTelegraph = true;
	/** Seconds between announcement and impact. Ground attacks enforce >= 1.0 s. */
	UPROPERTY() float WarningSeconds = 1.1f;
	/** Outer radius in cm (Circle, Cone, Ring). */
	UPROPERTY() float Radius = 220.f;
	/** Inner safe radius in cm (Ring only; must be < Radius). */
	UPROPERTY() float InnerRadius = 0.f;
	/** Half-angle in degrees from Direction (Cone only). */
	UPROPERTY() float HalfAngleDegrees = 30.f;
	/** Forward length in cm along Direction (Line only). */
	UPROPERTY() float Length = 1200.f;
	/** Half-width in cm perpendicular to Direction (Line only). */
	UPROPERTY() float HalfWidth = 70.f;
	/** Vertical half-height in cm above/below Origin that can be hit. */
	UPROPERTY() float VerticalHalfHeight = 140.f;
	UPROPERTY() float Damage = 15.f;
	UPROPERTY() float CooldownSeconds = 2.0f;
	UPROPERTY() float MinRange = 0.f;
	UPROPERTY() float MaxRange = 1800.f;
	/** When true, static geometry between Origin and victim blocks the hit (e.g., shooter line). */
	UPROPERTY() bool RequireLineOfSight = false;
	/** When true, Origin is placed at the target's ground position; otherwise at the attacker's position. */
	UPROPERTY() bool TargetAtPlayer = true;
	UPROPERTY() TArray<float> Color;
};

USTRUCT()
struct FOutpostAttackFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostAttackDef> Attacks;
};

/** Replicated announcement sent from server to nearby clients (batched per tick) with exact server impact time. */
USTRUCT()
struct FOutpostAttackAnnouncement
{
	GENERATED_BODY()

	UPROPERTY() uint32 AttackId = 0;
	/** C14: Attack definition ID from attacks.json (e.g. spitter_acid_pool, porter_gate_charge, brood_scream) for I6b death screen. */
	UPROPERTY() FName AttackDefId = NAME_None;
	UPROPERTY() EOutpostAttackShape Shape = EOutpostAttackShape::Circle;
	UPROPERTY() FVector_NetQuantize Origin = FVector::ZeroVector;
	UPROPERTY() FVector_NetQuantizeNormal Direction = FVector::ForwardVector;
	/** Surface normal of the static ground at Origin so telegraphs align cleanly with ramps and slopes. */
	UPROPERTY() FVector_NetQuantizeNormal GroundNormal = FVector::UpVector;
	UPROPERTY() double StartServerTime = 0.0;
	UPROPERTY() double ImpactServerTime = 0.0;
	UPROPERTY() float Radius = 0.f;
	UPROPERTY() float InnerRadius = 0.f;
	UPROPERTY() float HalfAngleDegrees = 0.f;
	UPROPERTY() float Length = 0.f;
	UPROPERTY() float HalfWidth = 0.f;
	UPROPERTY() float VerticalHalfHeight = 140.f;
	UPROPERTY() float Damage = 0.f;
	UPROPERTY() bool bGroundTelegraph = true;
	UPROPERTY() bool bRequireLineOfSight = false;
	UPROPERTY() FLinearColor Color = FLinearColor(0.95f, 0.35f, 0.1f);
	UPROPERTY() TObjectPtr<AOutpostEnemy> SourceEnemy = nullptr;
};

/** Pure, unit-testable geometry, fairness, timing and lag-tolerant hit-resolution rules for data-driven attacks. */
namespace OutpostAttackRules
{
	/** Minimum telegraph warning time for ground attacks (~1 second). */
	inline constexpr float MinGroundWarningSeconds = 1.0f;

	/** Minimum telegraph warning time for any non-ground telegraphed attack. */
	inline constexpr float MinAnyWarningSeconds = 0.35f;

	/** Minimum visible warning time on the client after packet receipt; late packets never deal unfair hits. */
	inline constexpr double MinClientVisibleWarningSeconds = 0.60;
	/** Minimum visible warning time for fast non-ground melee bites (e.g. 0.45 s runner windup with 150 ms lag). */
	inline constexpr double MinMeleeVisibleWarningSeconds = 0.25;

	/** Conservative outward margin added to visuals so the displayed hazard is always >= the real hit footprint. */
	inline constexpr float VisualSafetyMarginCm = 6.f;

	/** Server accepts client outcome reports within this window around ImpactServerTime (covers 150 ms+ lag). */
	inline constexpr double ServerEarlyToleranceSeconds = 0.20;
	inline constexpr double ServerLateToleranceSeconds = 0.65;

	/** If an affected client stays silent past ImpactServerTime + timeout, server runs a generous fallback check. */
	inline constexpr double ServerAckTimeoutSeconds = 0.55;

	/** Generous inward shrink applied during server fallback when a client failed to acknowledge. */
	inline constexpr float ServerFallbackGenerousShrinkCm = 30.f;

	/** Coarse server-side drift allowance between client-reported impact position and server-observed position. */
	inline constexpr float ServerMaxPlausibleLagDriftCm = 550.f;

	/** Extra margin granted on the server's coarse shape check of a client-confirmed hit. */
	inline constexpr float ServerShapeCheckSlackCm = 35.f;

	/** Base distance around an attack within which players receive the batched announcement. */
	inline constexpr float AttackRelevanceRadiusCm = 4500.f;

	/** Shared burst-damage protection across boss attacks + helper bites combined (Finding 11). */
	inline constexpr double DamageCapWindowSeconds = 1.5;
	inline constexpr float MaxDamagePerWindow = 60.f;

	struct FRecentDamageEntry
	{
		double Time = 0.0;
		float Amount = 0.f;
	};

	/** Clamps incoming damage so a player never loses more than MaxDamagePerWindow (60) within DamageCapWindowSeconds (1.5 s). */
	inline float ApplyRollingDamageCap(TArray<FRecentDamageEntry>& InOutHistory, double Now, float IncomingDamage)
	{
		if (IncomingDamage <= 0.f)
		{
			return 0.f;
		}
		float RecentSum = 0.f;
		for (int32 i = InOutHistory.Num() - 1; i >= 0; --i)
		{
			if ((Now - InOutHistory[i].Time) > DamageCapWindowSeconds)
			{
				InOutHistory.RemoveAtSwap(i);
			}
			else
			{
				RecentSum += InOutHistory[i].Amount;
			}
		}
		const float RemainingBudget = FMath::Max(0.f, MaxDamagePerWindow - RecentSum);
		const float Accepted = FMath::Min(IncomingDamage, RemainingBudget);
		if (Accepted > 0.f)
		{
			InOutHistory.Add({ Now, Accepted });
		}
		return Accepted;
	}

	/** Shared visual dimensions guaranteed to be >= the real hit area (never smaller). */
	struct FVisualFootprint
	{
		float OuterRadius = 0.f;
		float InnerSafeRadius = 0.f;
		float HalfAngleDegrees = 0.f;
		float Length = 0.f;
		float HalfWidth = 0.f;
	};

	inline bool ParseShape(const FString& ShapeName, EOutpostAttackShape& OutShape)
	{
		if (ShapeName.Equals(TEXT("circle"), ESearchCase::IgnoreCase))
		{
			OutShape = EOutpostAttackShape::Circle;
			return true;
		}
		if (ShapeName.Equals(TEXT("cone"), ESearchCase::IgnoreCase))
		{
			OutShape = EOutpostAttackShape::Cone;
			return true;
		}
		if (ShapeName.Equals(TEXT("line"), ESearchCase::IgnoreCase))
		{
			OutShape = EOutpostAttackShape::Line;
			return true;
		}
		if (ShapeName.Equals(TEXT("ring"), ESearchCase::IgnoreCase))
		{
			OutShape = EOutpostAttackShape::Ring;
			return true;
		}
		return false;
	}

	inline float ComputeEffectiveWarningSeconds(const FOutpostAttackDef& Def)
	{
		const float Floor = Def.GroundTelegraph ? MinGroundWarningSeconds : MinAnyWarningSeconds;
		return FMath::Max(Floor, Def.WarningSeconds);
	}

	inline bool HasSufficientVisibleWarning(double LocalReceiveServerTime, double ImpactServerTime, bool bGroundTelegraph = true)
	{
		const double MinVisible = bGroundTelegraph ? MinClientVisibleWarningSeconds : MinMeleeVisibleWarningSeconds;
		return (ImpactServerTime - LocalReceiveServerTime) >= MinVisible;
	}

	inline float ComputeTelegraphProgress(double ServerNow, double StartServerTime, double ImpactServerTime)
	{
		const double Duration = ImpactServerTime - StartServerTime;
		if (Duration <= KINDA_SMALL_NUMBER)
		{
			return 1.f;
		}
		return FMath::Clamp(static_cast<float>((ServerNow - StartServerTime) / Duration), 0.f, 1.f);
	}

	/** Computes visual dimensions directly from the attack geometry with conservative outward safety margin. */
	inline FVisualFootprint ComputeVisualFootprint(const FOutpostAttackAnnouncement& Attack)
	{
		FVisualFootprint Out;
		Out.OuterRadius = FMath::Max(10.f, Attack.Radius + VisualSafetyMarginCm);
		Out.InnerSafeRadius = FMath::Max(0.f, Attack.InnerRadius - VisualSafetyMarginCm);
		Out.HalfAngleDegrees = FMath::Clamp(Attack.HalfAngleDegrees + 1.5f, 5.f, 178.f);
		Out.Length = FMath::Max(20.f, Attack.Length + VisualSafetyMarginCm);
		Out.HalfWidth = FMath::Max(8.f, Attack.HalfWidth + VisualSafetyMarginCm);
		return Out;
	}

	inline float ComputeAttackMaxReachCm(const FOutpostAttackAnnouncement& Attack)
	{
		return Attack.Shape == EOutpostAttackShape::Line
			? FMath::Max(0.f, Attack.Length)
			: FMath::Max(0.f, Attack.Radius);
	}

	inline bool IsAttackRelevantToViewer(const FOutpostAttackAnnouncement& Attack, const FVector& ViewerLocation)
	{
		const float MaxDist = AttackRelevanceRadiusCm + ComputeAttackMaxReachCm(Attack);
		return FVector::DistSquared2D(FVector(Attack.Origin), ViewerLocation) <= MaxDist * MaxDist;
	}

	/**
	 * Unified shape test used for client hit decision (MarginCm = 0: player center must be inside),
	 * generous server fallback (MarginCm = -30: shrunk inward), and coarse server hit check (MarginCm = +35).
	 */
	inline bool IsPointInsideShape(const FOutpostAttackAnnouncement& Attack, const FVector& Point, float MarginCm = 0.f)
	{
		const FVector Delta = Point - FVector(Attack.Origin);
		const float VerticalLimit = FMath::Max(40.f, Attack.VerticalHalfHeight + MarginCm);
		if (FMath::Abs(Delta.Z) > VerticalLimit)
		{
			return false;
		}

		const FVector2D Delta2D(Delta.X, Delta.Y);
		const float DistSq2D = Delta2D.SizeSquared();

		switch (Attack.Shape)
		{
		case EOutpostAttackShape::Circle:
		{
			const float Limit = Attack.Radius + MarginCm;
			return Limit > 0.f && DistSq2D <= Limit * Limit;
		}
		case EOutpostAttackShape::Ring:
		{
			const float Outer = Attack.Radius + MarginCm;
			const float Inner = FMath::Max(0.f, Attack.InnerRadius - MarginCm);
			if (Outer <= Inner)
			{
				return false;
			}
			return DistSq2D <= Outer * Outer && DistSq2D >= Inner * Inner;
		}
		case EOutpostAttackShape::Cone:
		{
			const float Limit = Attack.Radius + MarginCm;
			if (Limit <= 0.f || DistSq2D > Limit * Limit)
			{
				return false;
			}
			const float Dist2D = FMath::Sqrt(DistSq2D);
			if (Dist2D <= KINDA_SMALL_NUMBER)
			{
				return MarginCm >= 0.f;
			}
			if (MarginCm > 0.f && Dist2D <= MarginCm)
			{
				return true;
			}
			if (MarginCm < 0.f && Dist2D < -MarginCm)
			{
				return false;
			}
			FVector2D Forward2D(Attack.Direction.X, Attack.Direction.Y);
			if (!Forward2D.Normalize())
			{
				Forward2D = FVector2D(1.f, 0.f);
			}
			const FVector2D ToPoint2D = Delta2D / Dist2D;
			const float CosAngle = FMath::Clamp(FVector2D::DotProduct(Forward2D, ToPoint2D), -1.f, 1.f);
			const float AngleAdjustRad = (MarginCm >= 0.f)
				? FMath::Asin(FMath::Clamp(MarginCm / Dist2D, 0.f, 1.f))
				: -FMath::Asin(FMath::Clamp(-MarginCm / Dist2D, 0.f, 1.f));
			const float MaxAngleRad = FMath::DegreesToRadians(FMath::Clamp(Attack.HalfAngleDegrees, 0.f, 180.f)) + AngleAdjustRad;
			return MaxAngleRad >= 0.f && FMath::Acos(CosAngle) <= MaxAngleRad;
		}
		case EOutpostAttackShape::Line:
		{
			FVector2D Forward2D(Attack.Direction.X, Attack.Direction.Y);
			if (!Forward2D.Normalize())
			{
				Forward2D = FVector2D(1.f, 0.f);
			}
			const float Along = FVector2D::DotProduct(Delta2D, Forward2D);
			const float MinAlong = -MarginCm;
			const float MaxAlong = Attack.Length + MarginCm;
			const float MaxPerp = Attack.HalfWidth + MarginCm;
			if (MaxAlong <= MinAlong || MaxPerp <= 0.f)
			{
				return false;
			}
			if (Along < MinAlong || Along > MaxAlong)
			{
				return false;
			}
			const float Perp = FMath::Abs(Delta2D.X * Forward2D.Y - Delta2D.Y * Forward2D.X);
			return Perp <= MaxPerp;
		}
		default:
			return false;
		}
	}

	/**
	 * Authoritative client-side hit decision at impact time on the victim's own screen.
	 * Uses player center (MarginCm = 0): never hits outside the visible shape, never hits while dodge-rolling,
	 * and never hits if the announcement arrived with < 0.6 s of visible warning.
	 */
	inline bool EvaluateClientHit(
		const FOutpostAttackAnnouncement& Attack,
		const FVector& ClientPlayerLocation,
		bool bTargetAlive,
		bool bTargetDodging,
		bool bHasLineOfSight,
		double LocalReceiveServerTime = -1.0)
	{
		if (!bTargetAlive || bTargetDodging)
		{
			return false;
		}
		if (LocalReceiveServerTime >= 0.0 && !HasSufficientVisibleWarning(LocalReceiveServerTime, Attack.ImpactServerTime, Attack.bGroundTelegraph))
		{
			return false;
		}
		if (Attack.bRequireLineOfSight && !bHasLineOfSight)
		{
			return false;
		}
		return IsPointInsideShape(Attack, ClientPlayerLocation, 0.f);
	}

	/**
	 * Coarse server-side plausibility check on a hit reported by the victim's PC.
	 * Validates timing window, reported shape overlap, bounded lag drift, and optional rough LOS.
	 */
	inline bool ValidateServerHit(
		const FOutpostAttackAnnouncement& Attack,
		double ServerNow,
		const FVector& ReportedLocation,
		const FVector& ServerObservedLocation,
		bool bTargetAlive,
		bool bAlreadyHitThisPlayer,
		bool bServerHasLineOfSight)
	{
		if (!bTargetAlive || bAlreadyHitThisPlayer)
		{
			return false;
		}
		if (ServerNow < Attack.ImpactServerTime - ServerEarlyToleranceSeconds
			|| ServerNow > Attack.ImpactServerTime + ServerLateToleranceSeconds)
		{
			return false;
		}
		if (!IsPointInsideShape(Attack, ReportedLocation, ServerShapeCheckSlackCm))
		{
			return false;
		}
		if (FVector::Dist(ReportedLocation, ServerObservedLocation) > ServerMaxPlausibleLagDriftCm)
		{
			return false;
		}
		if (Attack.bRequireLineOfSight && !bServerHasLineOfSight)
		{
			return false;
		}
		return true;
	}

	/**
	 * Generous server fallback when a relevant client stayed silent past ServerAckTimeoutSeconds.
	 * Prevents silent-client invulnerability while shrinking the hit footprint inward in favor of the player.
	 */
	inline bool EvaluateServerFallbackHit(
		const FOutpostAttackAnnouncement& Attack,
		const FVector& ServerPlayerLocation,
		bool bTargetAlive,
		bool bTargetDodging,
		bool bServerHasLineOfSight)
	{
		if (!bTargetAlive || bTargetDodging)
		{
			return false;
		}
		if (Attack.bRequireLineOfSight && !bServerHasLineOfSight)
		{
			return false;
		}
		return IsPointInsideShape(Attack, ServerPlayerLocation, -ServerFallbackGenerousShrinkCm);
	}
}

/**
 * Owner-only replicated proxy per PlayerController:
 * - Delivers relevance-filtered, per-tick batched attack announcements from server to this client.
 * - Reports this client's hit-or-dodge acknowledgement back to the server without modifying OutpostCharacter.*.
 */
UCLASS(NotBlueprintable)
class AOutpostAttackClientProxy : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAttackClientProxy();

	UFUNCTION(Client, Reliable)
	void ClientAnnounceAttackBatch(const TArray<FOutpostAttackAnnouncement>& Batch);

	UFUNCTION(Client, Reliable)
	void ClientCancelAttacksFromSource(AOutpostEnemy* SourceEnemy);

	UFUNCTION(Server, Reliable)
	void ServerReportAttackOutcome(uint32 AttackId, bool bHit, FVector_NetQuantize ReportedLocation);
};

/** Local-only (non-replicated) pooled placeholder visual representing an active slope-aligned telegraph shape. */
UCLASS(NotBlueprintable)
class AOutpostAttackTelegraphVisual : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAttackTelegraphVisual();

	void Configure(const FOutpostAttackAnnouncement& Announcement);
	void UpdateProgress(float Progress, bool bImpacted);
	void HideVisual();

private:
	void EnsureComponents();

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> OuterDisc;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> InnerFillDisc;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SafeCoreDisc;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Strips;

	FOutpostAttackAnnouncement CachedAnnouncement;
	bool bInitialized = false;
};

/**
 * World subsystem coordinating relevance-filtered, per-tick batched attacks:
 * server announces ImpactServerTime -> affected client decides & acknowledges hit/dodge
 * (skipping late < 0.6 s warnings) -> server coarsely validates hits and runs a generous
 * fallback if a client stays silent past ServerAckTimeoutSeconds.
 */
UCLASS()
class UOutpostAttackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FActiveAttack
	{
		FOutpostAttackAnnouncement Data;
		double LocalReceiveServerTime = 0.0;
		bool bClientEvaluated = false;
		bool bImpactEffectsShown = false;
		bool bServerFallbackResolved = false;
		double ExpireServerTime = 0.0;
		TSet<TWeakObjectPtr<AOutpostCharacter>> RelevantPlayers;
		TSet<TWeakObjectPtr<AOutpostCharacter>> AcknowledgedPlayers;
		TSet<TWeakObjectPtr<AOutpostCharacter>> HitPlayers;
		TWeakObjectPtr<AOutpostAttackTelegraphVisual> Visual;
	};

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UOutpostAttackSubsystem* Find(const UObject* WorldContext);

	/** Synchronized server clock (uses AGameStateBase::GetServerWorldTimeSeconds when available). */
	double GetSyncedServerTime() const;

	/** Server: announces an attack from attacks.json by Id and returns its unique AttackId (0 on failure). */
	uint32 StartAttack(AOutpostEnemy* SourceEnemy, const FString& AttackDefId, const FVector& Origin, const FVector& Direction);

	/** Server: announces an attack directly from a parsed definition (queued for per-tick relevance batching). */
	uint32 StartAttackFromDef(AOutpostEnemy* SourceEnemy, const FOutpostAttackDef& Def, const FVector& Origin, const FVector& Direction);

	/** Cancels all pending/active attacks & telegraphs belonging to SourceEnemy (called on boss death & encounter reset). */
	int32 CancelAttacksForSource(const AOutpostEnemy* SourceEnemy);

	/** Called when an attack announcement arrives locally (OptionalReceiveTimeOverride >= 0 is used for latency tests). */
	void ReceiveAttackAnnouncement(const FOutpostAttackAnnouncement& Announcement, double OptionalReceiveTimeOverride = -1.0);

	/** Server: processes a client's hit-or-dodge acknowledgement for AttackId. Returns true if damage was applied. */
	bool ReceiveClientAttackOutcome(AOutpostCharacter* Player, uint32 AttackId, bool bClientSaysHit, const FVector& ReportedLocation);

	/** Server: validates a hit reported by the victim's PC and applies TakeDamage once if plausible. */
	bool ValidateAndApplyClientHit(AOutpostCharacter* Victim, uint32 AttackId, const FVector& ReportedLocation);

	/** Line-of-sight check against WorldStatic geometry only (ignores pawns and debris). */
	bool HasAttackLineOfSight(const FOutpostAttackAnnouncement& Attack, const AOutpostCharacter* Target) const;

	/** Projects a world point onto static ground (ECC_WorldStatic object type only, never hitting characters). */
	FVector ProjectToGround(const FVector& Point, FVector& OutGroundNormal, const AActor* IgnoreActor = nullptr) const;
	FVector ProjectToGround(const FVector& Point, const AActor* IgnoreActor = nullptr) const;

	const TArray<FActiveAttack>& GetActiveAttacks() const { return ActiveAttacks; }
	int32 GetTotalAnnouncedCount() const { return TotalAnnouncedCount; }
	int32 GetTotalConfirmedHitCount() const { return TotalConfirmedHitCount; }
	int32 GetTotalDodgedAckCount() const { return TotalDodgedAckCount; }
	int32 GetTotalFallbackHitCount() const { return TotalFallbackHitCount; }
	int32 GetTotalRejectedHitCount() const { return TotalRejectedHitCount; }
	int32 GetTotalBatchesSentCount() const { return TotalBatchesSentCount; }
	float GetTotalConfirmedDamage() const { return TotalConfirmedDamage; }

private:
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void HandleLogout(AGameModeBase* GameMode, AController* Exiting);
	void FlushPendingAttackBatches();
	void ResolveSilentClientFallback(FActiveAttack& Entry);
	AOutpostAttackClientProxy* FindLocalClientProxy() const;
	AOutpostAttackTelegraphVisual* AcquireVisual();
	void ReleaseVisual(AOutpostAttackTelegraphVisual* Visual);
	void EvaluateLocalPlayerImpact(FActiveAttack& Entry);
	void PlayImpactFeedback(const FOutpostAttackAnnouncement& Attack);
	void ApplyValidatedDamage(AOutpostCharacter* Victim, const FOutpostAttackAnnouncement& Attack);

	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;

	UPROPERTY()
	TArray<TObjectPtr<AOutpostAttackTelegraphVisual>> VisualPool;

	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AOutpostAttackClientProxy>> ClientProxies;
	TMap<TWeakObjectPtr<AOutpostCharacter>, TArray<OutpostAttackRules::FRecentDamageEntry>> RecentDamageByPlayer;
	TArray<FOutpostAttackAnnouncement> PendingBroadcastBatch;
	TArray<FActiveAttack> ActiveAttacks;
	bool bIsTickingAttacks = false;
	TArray<TWeakObjectPtr<const AOutpostEnemy>> DeferredCancelSources;

	int32 CancelAttacksForSourceImmediate(const AOutpostEnemy* SourceEnemy);

	uint32 NextAttackId = 1;
	int32 TotalAnnouncedCount = 0;
	int32 TotalConfirmedHitCount = 0;
	int32 TotalDodgedAckCount = 0;
	int32 TotalFallbackHitCount = 0;
	int32 TotalRejectedHitCount = 0;
	int32 TotalBatchesSentCount = 0;
	float TotalConfirmedDamage = 0.f;
};
