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

/** Replicated announcement sent from server to clients with exact server impact timestamp. */
USTRUCT()
struct FOutpostAttackAnnouncement
{
	GENERATED_BODY()

	UPROPERTY() uint32 AttackId = 0;
	UPROPERTY() EOutpostAttackShape Shape = EOutpostAttackShape::Circle;
	UPROPERTY() FVector_NetQuantize Origin = FVector::ZeroVector;
	UPROPERTY() FVector_NetQuantizeNormal Direction = FVector::ForwardVector;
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

/** Pure, unit-testable geometry, timing and lag-tolerant hit-resolution rules for data-driven attacks. */
namespace OutpostAttackRules
{
	/** Minimum telegraph warning time for ground attacks (~1 second). */
	inline constexpr float MinGroundWarningSeconds = 1.0f;

	/** Minimum telegraph warning time for any non-ground telegraphed attack. */
	inline constexpr float MinAnyWarningSeconds = 0.35f;

	/** Server accepts hit reports up to this early/late around ImpactServerTime (covers 150 ms+ lag and jitter). */
	inline constexpr double ServerEarlyToleranceSeconds = 0.20;
	inline constexpr double ServerLateToleranceSeconds = 0.65;

	/** Coarse server-side drift allowance between client-reported impact position and server-observed position. */
	inline constexpr float ServerMaxPlausibleLagDriftCm = 550.f;

	/** Extra margin granted on the server's coarse shape check so legitimate 150 ms hits are never rejected. */
	inline constexpr float ServerShapeCheckSlackCm = 35.f;

	/** Default player capsule radius used when evaluating overlap with an attack footprint. */
	inline constexpr float DefaultPlayerCapsuleRadiusCm = 36.f;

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

	inline float ComputeTelegraphProgress(double ServerNow, double StartServerTime, double ImpactServerTime)
	{
		const double Duration = ImpactServerTime - StartServerTime;
		if (Duration <= KINDA_SMALL_NUMBER)
		{
			return 1.f;
		}
		return FMath::Clamp(static_cast<float>((ServerNow - StartServerTime) / Duration), 0.f, 1.f);
	}

	inline bool IsPointInsideShape(const FOutpostAttackAnnouncement& Attack, const FVector& Point, float ExtraMarginCm = 0.f)
	{
		const FVector Delta = Point - FVector(Attack.Origin);
		const float VerticalLimit = FMath::Max(40.f, Attack.VerticalHalfHeight) + FMath::Max(0.f, ExtraMarginCm);
		if (FMath::Abs(Delta.Z) > VerticalLimit)
		{
			return false;
		}

		const FVector2D Delta2D(Delta.X, Delta.Y);
		const float DistSq2D = Delta2D.SizeSquared();
		const float Margin = FMath::Max(0.f, ExtraMarginCm);

		switch (Attack.Shape)
		{
		case EOutpostAttackShape::Circle:
		{
			const float Limit = FMath::Max(0.f, Attack.Radius) + Margin;
			return DistSq2D <= Limit * Limit;
		}
		case EOutpostAttackShape::Ring:
		{
			const float Outer = FMath::Max(0.f, Attack.Radius) + Margin;
			const float Inner = FMath::Max(0.f, Attack.InnerRadius - Margin);
			return DistSq2D <= Outer * Outer && DistSq2D >= Inner * Inner;
		}
		case EOutpostAttackShape::Cone:
		{
			const float Limit = FMath::Max(0.f, Attack.Radius) + Margin;
			if (DistSq2D > Limit * Limit)
			{
				return false;
			}
			const float Dist2D = FMath::Sqrt(DistSq2D);
			if (Dist2D <= Margin + KINDA_SMALL_NUMBER)
			{
				return true;
			}
			FVector2D Forward2D(Attack.Direction.X, Attack.Direction.Y);
			if (!Forward2D.Normalize())
			{
				Forward2D = FVector2D(1.f, 0.f);
			}
			const FVector2D ToPoint2D = Delta2D / Dist2D;
			const float CosAngle = FMath::Clamp(FVector2D::DotProduct(Forward2D, ToPoint2D), -1.f, 1.f);
			const float ExtraAngleRad = (Margin > 0.f && Dist2D > Margin) ? FMath::Asin(FMath::Clamp(Margin / Dist2D, 0.f, 1.f)) : 0.f;
			const float MaxAngleRad = FMath::DegreesToRadians(FMath::Clamp(Attack.HalfAngleDegrees, 0.f, 180.f)) + ExtraAngleRad;
			return FMath::Acos(CosAngle) <= MaxAngleRad;
		}
		case EOutpostAttackShape::Line:
		{
			FVector2D Forward2D(Attack.Direction.X, Attack.Direction.Y);
			if (!Forward2D.Normalize())
			{
				Forward2D = FVector2D(1.f, 0.f);
			}
			const float Along = FVector2D::DotProduct(Delta2D, Forward2D);
			if (Along < -Margin || Along > FMath::Max(0.f, Attack.Length) + Margin)
			{
				return false;
			}
			const float Perp = FMath::Abs(Delta2D.X * Forward2D.Y - Delta2D.Y * Forward2D.X);
			return Perp <= FMath::Max(0.f, Attack.HalfWidth) + Margin;
		}
		default:
			return false;
		}
	}

	/**
	 * Authoritative client-side hit decision at impact time on the target player's own screen.
	 * Never hits a player who visibly stepped out of the area or is currently dodge-rolling.
	 */
	inline bool EvaluateClientHit(
		const FOutpostAttackAnnouncement& Attack,
		const FVector& ClientPlayerLocation,
		bool bTargetAlive,
		bool bTargetDodging,
		bool bHasLineOfSight,
		float PlayerCapsuleRadiusCm = DefaultPlayerCapsuleRadiusCm)
	{
		if (!bTargetAlive || bTargetDodging)
		{
			return false;
		}
		if (Attack.bRequireLineOfSight && !bHasLineOfSight)
		{
			return false;
		}
		return IsPointInsideShape(Attack, ClientPlayerLocation, PlayerCapsuleRadiusCm);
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
		bool bServerHasLineOfSight,
		float PlayerCapsuleRadiusCm = DefaultPlayerCapsuleRadiusCm)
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
		if (!IsPointInsideShape(Attack, ReportedLocation, PlayerCapsuleRadiusCm + ServerShapeCheckSlackCm))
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
}

/** Single always-relevant replicated world relay that broadcasts telegraphed attacks without per-attack actors. */
UCLASS(NotBlueprintable)
class AOutpostAttackRelay : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAttackRelay();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastAnnounceAttack(const FOutpostAttackAnnouncement& Announcement);
};

/** Owner-only replicated proxy per PlayerController so clients report hits without modifying OutpostCharacter.*. */
UCLASS(NotBlueprintable)
class AOutpostAttackClientProxy : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAttackClientProxy();

	UFUNCTION(Server, Reliable)
	void ServerReportAttackHit(uint32 AttackId, FVector_NetQuantize ReportedLocation);
};

/** Local-only (non-replicated) pooled placeholder visual representing an active telegraph shape. */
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
 * World subsystem coordinating server-announced, client-decided, server-verified data-driven attacks.
 * Uses a single replicated relay + owner-only hit proxies + local pooled placeholder visuals.
 */
UCLASS()
class UOutpostAttackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FActiveAttack
	{
		FOutpostAttackAnnouncement Data;
		bool bClientEvaluated = false;
		bool bImpactEffectsShown = false;
		double ExpireServerTime = 0.0;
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

	/** Server: announces an attack directly from a parsed definition (also supports data-only tests). */
	uint32 StartAttackFromDef(AOutpostEnemy* SourceEnemy, const FOutpostAttackDef& Def, const FVector& Origin, const FVector& Direction);

	/** Called on clients and server when an attack announcement arrives. */
	void ReceiveAttackAnnouncement(const FOutpostAttackAnnouncement& Announcement);

	/** Server: validates a hit reported by the affected client and applies damage if plausible. */
	bool ValidateAndApplyClientHit(AOutpostCharacter* Victim, uint32 AttackId, const FVector& ReportedLocation);

	/** Line-of-sight check used for RequireLineOfSight attacks (ignores SourceEnemy and Target). */
	bool HasAttackLineOfSight(const FOutpostAttackAnnouncement& Attack, const AOutpostCharacter* Target) const;

	/** Projects a world point onto the nearest static ground below it (for ground telegraphs). */
	FVector ProjectToGround(const FVector& Point, const AActor* IgnoreActor = nullptr) const;

	const TArray<FActiveAttack>& GetActiveAttacks() const { return ActiveAttacks; }
	int32 GetTotalAnnouncedCount() const { return TotalAnnouncedCount; }
	int32 GetTotalConfirmedHitCount() const { return TotalConfirmedHitCount; }
	int32 GetTotalRejectedHitCount() const { return TotalRejectedHitCount; }
	float GetTotalConfirmedDamage() const { return TotalConfirmedDamage; }

private:
	void EnsureRelaySpawned();
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void HandleLogout(AGameModeBase* GameMode, AController* Exiting);
	AOutpostAttackClientProxy* FindLocalClientProxy() const;
	AOutpostAttackTelegraphVisual* AcquireVisual();
	void ReleaseVisual(AOutpostAttackTelegraphVisual* Visual);
	void EvaluateLocalPlayerImpact(FActiveAttack& Entry);
	void PlayImpactFeedback(const FOutpostAttackAnnouncement& Attack);
	void ApplyValidatedDamage(AOutpostCharacter* Victim, const FOutpostAttackAnnouncement& Attack);

	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;

	UPROPERTY()
	TObjectPtr<AOutpostAttackRelay> Relay;

	UPROPERTY()
	TArray<TObjectPtr<AOutpostAttackTelegraphVisual>> VisualPool;

	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AOutpostAttackClientProxy>> ClientProxies;
	TArray<FActiveAttack> ActiveAttacks;

	uint32 NextAttackId = 1;
	int32 TotalAnnouncedCount = 0;
	int32 TotalConfirmedHitCount = 0;
	int32 TotalRejectedHitCount = 0;
	float TotalConfirmedDamage = 0.f;
};
