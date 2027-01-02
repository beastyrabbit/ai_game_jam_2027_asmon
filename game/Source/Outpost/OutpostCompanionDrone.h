#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostDroneData.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostCompanionDrone.generated.h"

class AOutpostCharacter;
class AOutpostEnemy;
class UAnimSequence;
class UPointLightComponent;
class USceneComponent;
class USkeletalMeshComponent;
struct FOutpostPersonalLootDrop;

/** Live state of a player's active companion drone (replicated to all peers). */
UENUM()
enum class EOutpostCompanionDroneState : uint8
{
	Hovering = 0,
	Parked = 1,
	Working = 2,
	Firing = 3,
	Stowed = 4,
};

/** Compact replicated state so all peers see the exact same drone blueprint, parts, state and single light. */
USTRUCT()
struct FOutpostCompanionDroneRepState
{
	GENERATED_BODY()

	UPROPERTY() TWeakObjectPtr<AOutpostCharacter> OwnerCharacter;
	UPROPERTY() FName PlanId = NAME_None;
	UPROPERTY() FString BuildCode;
	UPROPERTY() EOutpostDroneBehavior Behavior = EOutpostDroneBehavior::None;
	UPROPERTY() EOutpostCompanionDroneState State = EOutpostCompanionDroneState::Hovering;
	UPROPERTY() bool bFeatureActive = true;
	UPROPERTY() FVector_NetQuantize WorkTargetLocation = FVector::ZeroVector;
	UPROPERTY() double CooldownEndServerTime = -100.0;
};

/** Pure, unit-testable flight, sightline, light, Gleaner loot-ownership and Watchbill target rules. */
namespace OutpostCompanionDroneRules
{
	/** Actor tag identifying player-owned companion drones (always paired with OutpostEnemyRules::RescueDroneTag). */
	inline const FName CompanionDroneTag(TEXT("Outpost.CompanionDrone"));
	/** Warm amber/lantern tone for Mote's single real light (never red, per drohnen.md). */
	inline const FLinearColor MoteLightColor(1.0f, 0.78f, 0.42f, 1.f);
	/** Hard cap from Auftrag D1: at most 1 real light per drone. */
	inline constexpr int32 MaxRealLightsPerDrone = 1;

	/**
	 * Computes the shoulder hover target behind and lateral to the owner, dynamically shifted
	 * further back and outward while aiming or looking through a sight so the drone never enters
	 * the crosshair, sight, or camera frustum.
	 */
	FVector ComputeShoulderHoverLocation(
		const FVector& OwnerLocation,
		float ViewYawDegrees,
		float ViewPitchDegrees,
		bool bAiming,
		bool bLookingThroughSight,
		float DroneSizeCm);

	/**
	 * Verifies that DroneLocation lies safely outside the camera's forward aim cone
	 * (either behind the camera plane or outside MinSightConeDegrees + DroneRadiusCm clearance).
	 */
	bool IsOutsideAimSightline(
		const FVector& CameraLocation,
		const FVector& CameraForward,
		const FVector& DroneLocation,
		float DroneRadiusCm,
		float MinSightConeDegrees = 20.f);

	/** Computes the safe parked hover/rest position beside a downed player until they stand up again. */
	FVector ComputeParkedLocation(const FVector& OwnerLocation, float OwnerYawDegrees, float DroneSizeCm);

	/** Strict personal-loot guard for D14 Gleaner: only unclaimed drops owned by OwnerPlayerId within radius. */
	bool CanGleanerClaimDrop(
		const FOutpostPersonalLootDrop& Drop,
		const FString& OwnerPlayerId,
		const FVector& OwnerLocation,
		float MaxPickupRadiusCm);

	/**
	 * Strict engagement guard for D12 Watchbill: only alive, awake, non-invulnerable enemies
	 * that OwnerChar has ALREADY damaged/engaged, within range and with clear line of sight.
	 */
	bool CanWatchbillEngageEnemy(
		const AOutpostEnemy* Enemy,
		const AOutpostCharacter* OwnerChar,
		const FVector& DroneLocation,
		float MaxRangeCm,
		bool bHasLineOfSight);

	/** Resolves Mote's single light parameters from validated swap-part modifiers. */
	void ResolveMoteLightParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutIntensity,
		float& OutAttenuationRadiusCm);

	/** Resolves Gleaner's pickup range and scan cadence from validated swap-part modifiers. */
	void ResolveGleanerParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutPickupRangeCm,
		float& OutScanIntervalSeconds);

	/** Resolves Watchbill's helper shot damage, cadence and range from validated swap-part modifiers. */
	void ResolveWatchbillParams(
		const FOutpostDroneValidationResult& Validation,
		float& OutDamagePerShot,
		float& OutFireIntervalSeconds,
		float& OutRangeCm);
}

/**
 * Replicated player companion drone actor (D01 Mote, D14 Gleaner, D12 Watchbill).
 * - Server-authoritative spawning, positioning, loot pickup and target fire.
 * - Strictly zero collision / never blocks bullets / ignored by enemies and bosses.
 * - Never creates placeholder primitive meshes: loads modular leader/follower SkeletalMeshes via data.
 * - Completely separate from AOutpostRescueDrone (parks cleanly while owner is downed, resumes on stand-up).
 * - Enforces at most 1 real light per drone (1 on Mote, 0 on Gleaner/Watchbill).
 */
UCLASS(NotBlueprintable)
class AOutpostCompanionDrone : public AActor
{
	GENERATED_BODY()

public:
	AOutpostCompanionDrone();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: initializes or reconfigures this companion for OwnerChar with PlanId & BuildCode. */
	bool ConfigureOnServer(
		AOutpostCharacter* InOwnerCharacter,
		FName InPlanId,
		const FString& InBuildCode,
		double InCooldownEndServerTime = -100.0);

	/** Server: advances flight, parking on death, Mote light, Gleaner pickup, and Watchbill fire. */
	void StepCompanionOnServer(float DeltaSeconds, double ServerNow);

	/** Client or Server: requests toggling the drone's active device action (G key). */
	void RequestToggleFeatureActive();

	UFUNCTION(Server, Reliable)
	void ServerToggleFeatureActive();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastWatchbillShot(FVector_NetQuantize MuzzleLocation, FVector_NetQuantize ImpactLocation);

	// --- Queries (gameplay, HUD, tests) ---

	const FOutpostCompanionDroneRepState& GetRepState() const { return RepState; }
	AOutpostCharacter* GetOwnerCharacter() const { return RepState.OwnerCharacter.Get(); }
	FName GetPlanId() const { return RepState.PlanId; }
	const FString& GetBuildCode() const { return RepState.BuildCode; }
	EOutpostDroneBehavior GetBehavior() const { return RepState.Behavior; }
	EOutpostCompanionDroneState GetDroneState() const { return RepState.State; }
	bool IsParked() const { return RepState.State == EOutpostCompanionDroneState::Parked; }
	bool IsFeatureActive() const { return RepState.bFeatureActive; }
	double GetCooldownEndServerTime() const { return RepState.CooldownEndServerTime; }
	void SetCooldownEndServerTimeOnServer(double InEndTime);

	/** Exact count of real light components attached to this drone (strictly <= 1; 1 for Mote, 0 for Gleaner/Watchbill). */
	int32 GetRealLightCount() const;
	bool IsRealLightCurrentlyLit() const;
	float GetRealLightAttenuationRadiusCm() const;
	bool HasLoadedRealModel() const { return LeaderFrameMesh != nullptr && LeaderFrameMesh->GetSkeletalMeshAsset() != nullptr; }
	int32 GetPlaceholderPrimitiveCount() const { return 0; }
	int32 GetWatchbillShotsFiredForTest() const { return WatchbillShotsFiredCount; }
	int32 GetGleanerPickupsForTest() const { return GleanerPickupCount; }
	AOutpostEnemy* GetLastWatchbillTargetForTest() const { return LastWatchbillTarget.Get(); }

	/** Test helper: applies a server state snapshot to simulate what another player's client sees. */
	void ApplyReplicatedStateForPeerTest(const FOutpostCompanionDroneRepState& ServerSnapshot);

private:
	UFUNCTION()
	void OnRep_DroneState();

	void RebuildVisualsFromData();
	void ClearVisuals();
	void UpdateVisualLightAndAnimation();
	void TickGleanerOnServer(AOutpostCharacter* OwnerChar, double ServerNow);
	void TickWatchbillOnServer(AOutpostCharacter* OwnerChar, double ServerNow);
	bool HasClearLineOfSightToEnemy(const FVector& FromLocation, const AOutpostEnemy* Enemy) const;
	FVector ResolveMuzzleWorldLocation() const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> DroneRoot;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> LeaderFrameMesh;

	UPROPERTY()
	TArray<TObjectPtr<USkeletalMeshComponent>> FollowerPartMeshes;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> MountedWeaponMesh;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> SingleRealLight;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimHover;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimLand;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CurrentClip;

	UPROPERTY(ReplicatedUsing = OnRep_DroneState)
	FOutpostCompanionDroneRepState RepState;

	FName BuiltVisualPlanId = NAME_None;
	FString BuiltVisualBuildCode;
	FOutpostDroneValidationResult CachedValidation;
	float CachedDroneSizeCm = 60.f;
	float CachedMoteIntensity = 3600.f;
	float CachedMoteRadiusCm = 750.f;
	float CachedGleanerRangeCm = 1100.f;
	float CachedGleanerIntervalSeconds = 0.85f;
	float CachedWatchbillDamage = 12.f;
	float CachedWatchbillIntervalSeconds = 0.38f;
	float CachedWatchbillRangeCm = 2200.f;

	double NextGleanerScanTime = 0.0;
	double NextWatchbillShotTime = 0.0;
	double WorkStateClearTime = -100.0;
	int32 WatchbillShotsFiredCount = 0;
	int32 GleanerPickupCount = 0;
	TWeakObjectPtr<AOutpostEnemy> LastWatchbillTarget;
};

/**
 * World subsystem managing active player companion drones on the server.
 * Guarantees strictly at most ONE companion drone per player (driven by EOutpostEquipSlot::Device),
 * preserves cooldowns across device swaps, and never interferes with AOutpostRescueDrone.
 */
UCLASS()
class UOutpostCompanionDroneSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostCompanionDroneSubsystem* Find(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	/** Finds the live companion drone belonging to Character (works on both server and clients). */
	AOutpostCompanionDrone* FindCompanionForCharacter(const AOutpostCharacter* Character) const;

	/** Triggers/toggles the active companion drone on G key press (respects persistent cooldown). */
	bool TriggerDeviceToggleForCharacter(AOutpostCharacter* Character);

	/** Returns remaining device cooldown in seconds for Character (persists even after unequipping/swapping). */
	float GetRemainingCooldownSeconds(const AOutpostCharacter* Character) const;

	/** Records/reads persistent per-player device cooldown timestamp on the server. */
	void SetCooldownEndForPlayer(const FString& PlayerKey, double EndServerTime);
	double GetCooldownEndForPlayer(const FString& PlayerKey) const;

	/** Deterministic headless sync + step helper for automated tests. */
	void SyncAndStepAllForTest(float DeltaSeconds, double ExplicitServerNow = -1.0);

private:
	double ResolveServerTimeSeconds() const;
	FString ResolvePlayerKeyForCharacter(const AOutpostCharacter* Character) const;
	void SyncCompanionForCharacterOnServer(AOutpostCharacter* Character, double ServerNow);
	void DestroyCompanionForCharacter(const AOutpostCharacter* Character);

	UPROPERTY()
	TMap<TWeakObjectPtr<AOutpostCharacter>, TObjectPtr<AOutpostCompanionDrone>> ActiveDronesByCharacter;

	TMap<FString, double> CooldownEndByPlayerKey;
};
