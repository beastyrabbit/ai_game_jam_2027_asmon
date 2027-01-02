#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "OutpostDeathUi.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostRescue.generated.h"

class AOutpostCharacter;
class AOutpostEnemy;
class UAnimSequence;
class UCameraComponent;
class UPointLightComponent;
class USceneComponent;
class USkeletalMeshComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FOutpostBossDef;

/** Resolved safe point for spawning the rescue drone or reloading after quitting while downed. */
USTRUCT()
struct FOutpostSafePointInfo
{
	GENERATED_BODY()

	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() FName ZoneId = NAME_None;
	/** Phrases matching death_ui.json "From {0}" / "Von {0}". */
	UPROPERTY() FString DisplayNameEn = TEXT("the north gate");
	UPROPERTY() FString DisplayNameDe = TEXT("dem Nordtor");
};

/** Replicated per-character I6b rescue state mirrored directly into UOutpostDeathUiSubsystem (FOutpostDeathUiState). */
USTRUCT()
struct FOutpostRescueRepState
{
	GENERATED_BODY()

	UPROPERTY() EOutpostDeathUiPhase Phase = EOutpostDeathUiPhase::None;
	UPROPERTY() bool bAutopilotActive = false;
	UPROPERTY() bool bDroneInSerumRange = false;
	UPROPERTY() bool bLandingOffsetActive = false;
	UPROPERTY() bool bWaitingAtBossEntrance = false;
	UPROPERTY() bool bSquadWipedAtBoss = false;
	UPROPERTY() float SerumHoldProgress = 0.f;
	UPROPERTY() float SerumInjectProgress = 0.f;
	UPROPERTY() bool bAllyComingToRevive = false;
	UPROPERTY() FString AllyName;
	UPROPERTY() float AllyReviveProgress = 0.f;
	UPROPERTY() FString RevivedByAllyName;
	UPROPERTY() FVector BodyLocation = FVector::ZeroVector;
	UPROPERTY() FVector SafePointLocation = FVector::ZeroVector;
	UPROPERTY() FName SafePointZone = NAME_None;
	UPROPERTY() FString SafePointNameEn = TEXT("the north gate");
	UPROPERTY() FString SafePointNameDe = TEXT("dem Nordtor");
	UPROPERTY() FName KillingAttackerTypeId = NAME_None;
	UPROPERTY() FName KillingAttackId = NAME_None;
	UPROPERTY() float KillingDamage = 0.f;
	UPROPERTY() TArray<FName> PriorAttackerTypeIds;
	UPROPERTY() TArray<FName> PriorAttackIds;
	UPROPERTY() TArray<float> PriorDamages;
	UPROPERTY() TArray<float> PriorSecondsBeforeDeath;
	UPROPERTY() TObjectPtr<class AOutpostRescueDrone> ActiveDrone = nullptr;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostRescuePhaseChanged, AOutpostCharacter* /*Character*/, EOutpostDeathUiPhase /*NewPhase*/);

/** Pure, unit-testable rules for I6b death, rescue drone, safe points, serum & enemy/attack labels. */
namespace OutpostRescueRules
{
	constexpr float SerumHoldDurationSeconds = 1.5f;     // Matches Rescue.json Serum handover at 1.5 s
	constexpr float SerumHandoverRearOffsetCm = 25.5f;   // Matches Rescue.json 25.5 cm behind drone
	constexpr float AllyReviveDurationSeconds = 2.0f;
	constexpr float ReviveHealthFraction = 0.5f;         // Stand up with half health
	constexpr float ReviveProtectionSeconds = 3.0f;      // 3 s spawn protection after standing up
	constexpr float DirectSerumRangeCm = 260.f;          // Hover/land right next to body
	constexpr float FallbackLandingMaxRadiusCm = 1000.f; // Up to 10 m away if body is unreachable/overrun
	constexpr float AllyReviveRangeCm = 260.f;
	constexpr float DroneBaseSpeedCmPerSec = 900.f;
	constexpr float DroneBoostSpeedCmPerSec = 1550.f;
	constexpr float DroneAutopilotSpeedCmPerSec = 1150.f;
	constexpr float DroneCruiseClearanceZCm = 180.f;

	/** Resolves the designated safe point for a given world position/zone (e.g. Airlock inside the Nest). */
	FOutpostSafePointInfo ResolveSafePointForLocation(
		const UWorld* World,
		const FVector& WorldLocation,
		FName FloorZone);

	/**
	 * Resolves a fixed, verified entrance location outside the given boss arena (independent of where the player died).
	 * - porter:      (-2600, 0, FloorZ+96) on the raum5_porter courtyard entrance floor (outside 1600+240 cm arena)
	 * - broodmother: (-4650, 1800, FloorZ+96) on the nest5_wandbild anteroom floor (outside 2000+240 cm arena)
	 */
	FVector ResolveFixedBossEntrance(const FOutpostBossDef& BossDef);

	/** Resolves a walkable, obstacle-free stand-up point near BodyLocation (within 10 m if body is unreachable/overrun). */
	bool ResolveSafeStandUpLocation(
		UWorld* World,
		const AOutpostCharacter* TargetCharacter,
		const FVector& BodyLocation,
		const FVector& PreferredNearLocation,
		FVector& OutLocation,
		bool& bOutUsedFallback);

	/** Returns true if BodyLocation is unobstructed and not surrounded by enemies on the NavMesh. */
	bool IsBodySpotDirectlyReachable(
		UWorld* World,
		const AOutpostCharacter* TargetCharacter,
		const FVector& BodyLocation);

	/** Normalizes enemy/attack IDs to match death_ui.json counterTips keys and resolves EN/DE names. */
	FName NormalizeAttackerTypeId(FName RawEnemyId);
	void ResolveAttackerNames(FName AttackerTypeId, FString& OutEn, FString& OutDe);
	void ResolveAttackNames(FName AttackId, FString& OutEn, FString& OutDe);
}

/**
 * Per-player rescue drone spawned on the server when a downed player requests it.
 * Carries OutpostEnemyRules::RescueDroneTag (ignored by all enemies/bosses), cannot trigger switches
 * or pick up loot, and carries amber serum (never red).
 * Loads imported /Game/Drone/SK_Rescue (art-source/export/drone/Rescue.json) when available and falls back
 * seamlessly to a geometric amber placeholder before asset import.
 */
UCLASS(NotBlueprintable)
class AOutpostRescueDrone : public APawn
{
	GENERATED_BODY()

public:
	AOutpostRescueDrone();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server-only initialization binding this drone strictly to one downed character. */
	void InitializeForCharacter(
		AOutpostCharacter* InOwnerCharacter,
		const FVector& InStartLocation,
		const FVector& InTargetBodyLocation,
		bool bInWaitingAtBossEntrance,
		const FVector& InBossEntranceLocation);

	/** Server updates flight control inputs forwarded from the owning player's controller. */
	void SetServerFlightInput(float Forward, float SteerYaw, float Vertical, bool bBoost);
	void SetServerAutopilot(bool bEnable);
	void SetServerSerumHold(bool bHolding);
	void SetWaitingAtBossEntrance(bool bWaiting, const FVector& InEntranceLocation);
	/** Server (B5): tracks live downed body location (e.g. falling off ladder, moving lift, hatch, collapsing floor). */
	void UpdateTargetBodyLocation(const FVector& NewBodyLocation);

	bool IsAutopilotActive() const { return bAutopilotActive; }
	bool IsHoldingSerum() const { return bHoldingSerum; }
	bool IsWaitingAtBossEntrance() const { return bWaitingAtBossEntrance; }
	bool IsWithinSerumRange() const { return bWithinSerumRange; }
	bool IsUsingFallbackLanding() const { return bUsingFallbackLanding; }
	float GetSerumProgress() const { return SerumProgress; }
	float GetDistanceToBodyCm() const;
	FVector GetResolvedStandUpLocation() const { return ResolvedStandUpLocation; }
	AOutpostCharacter* GetOwningCharacter() const { return OwningCharacter.Get(); }

	/** Deterministic simulation step (also callable directly from automated tests). */
	void StepDrone(float DeltaSeconds);

private:
	void BuildVisuals();
	bool TryAttachImportedRescueMesh();
	void BuildPlaceholderVisuals();
	void UpdateImportedAnimation();
	void UpdateBodyBeaconVisual();
	void UpdateFlightMovement(float DeltaSeconds);
	void UpdateSerumProgress(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> DroneRoot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ImportedMesh;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimHover;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimBank;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimLand;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimSerum;
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> AmberSerumTank;
	UPROPERTY() TObjectPtr<UPointLightComponent> AmberLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyBeaconPillar;

	UPROPERTY(Replicated) TWeakObjectPtr<AOutpostCharacter> OwningCharacter;
	UPROPERTY(Replicated) FVector TargetBodyLocation = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector BossEntranceLocation = FVector::ZeroVector;
	UPROPERTY(Replicated) bool bAutopilotActive = false;
	UPROPERTY(Replicated) bool bWaitingAtBossEntrance = false;
	UPROPERTY(Replicated) bool bWithinSerumRange = false;
	UPROPERTY(Replicated) bool bUsingFallbackLanding = false;
	UPROPERTY(Replicated) float SerumProgress = 0.f;

	// Server-only flight & handover state
	float InputForward = 0.f;
	float InputSteerYaw = 0.f;
	float InputVertical = 0.f;
	bool bInputBoost = false;
	bool bHoldingSerum = false;
	FVector ResolvedStandUpLocation = FVector::ZeroVector;
	bool bHasResolvedStandUpLocation = false;
	double NextStandUpCheckTime = 0.0;
	// B8: autopilot progress watchdog so the drone can never get stuck on walls/ledges.
	float AutopilotProgressAnchorDistCm = -1.f;
	float AutopilotStuckSeconds = 0.f;
};

/**
 * Authoritative world subsystem orchestrating I6b death, rescue drones, ally/companion revives,
 * safe-point persistence on quit-while-downed, and boss encounter resets via UOutpostBossComponent.
 * Builds FOutpostDeathUiState snapshots directly for UOutpostDeathUiSubsystem.
 */
UCLASS()
class UOutpostRescueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostRescueSubsystem* Find(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Server: transitions a character whose health reached 0 into Downed state (replaces 2.5 s instant respawn). */
	void NotifyCharacterDowned(
		AOutpostCharacter* Character,
		const FOutpostDamageHitEntry& KillingHit,
		const TArray<FOutpostDamageHitEntry>& PriorHits);

	/** Server: launches the personal rescue drone from the resolved safe point (triggered via OutpostDeathUi::OnRequestSendDrone). */
	bool RequestSendDroneForCharacter(AOutpostCharacter* Character);

	/** Server: ticks all active downed states, companion auto-revives and boss-wipe checks. */
	void ServerTickRescues(float DeltaSeconds);

	/** Server: teammate or companion holds interact to help a downed player up (without serum; duration uses server clock only). */
	bool ServerTickAllyRevive(AActor* HelperActor, const FString& HelperName, AOutpostCharacter* DownedTarget);

	/** Server: completes revive (either from serum or ally) -> half health, 3 s protection, removes drone. */
	void CompleteReviveOnServer(AOutpostCharacter* Character, const FVector& StandUpLocation, bool bUsedSerum, const FString& RevivedByAllyName = FString());

	/** Server: evaluates boss arena wipe and calls UOutpostBossComponent::NotifyAllPlayersDownedInBossArena when appropriate. */
	bool EvaluateBossEncounterWipe(
		AOutpostCharacter* DownedCharacter,
		bool& bOutInsideActiveBossArena,
		FVector& OutBossEntrance,
		AOutpostEnemy** OutBossEnemy = nullptr,
		FVector* OutBossArenaCenter = nullptr);

	/** Server: cleans up drone/tracking when a character leaves or is destroyed. */
	void CleanupForCharacter(AOutpostCharacter* Character);

	/** Builds the exact FOutpostDeathUiState snapshot consumed by UOutpostDeathUiSubsystem::SetState(). */
	static bool BuildDeathUiStateForPlayer(
		const AOutpostCharacter* Character,
		const APlayerController* LocalController,
		FOutpostDeathUiState& OutState);

	/** Returns the safe point to persist when saving/quitting while downed (always safe, never lying in danger). */
	static bool ResolveSafeSaveLocationForDownedPlayer(const AOutpostCharacter* Character, FOutpostSafePointInfo& OutSafePoint);

	FOnOutpostRescuePhaseChanged& OnRescuePhaseChanged() { return RescuePhaseChangedEvent; }

private:
	struct FActiveRescueRecord
	{
		TWeakObjectPtr<AOutpostCharacter> Character;
		TWeakObjectPtr<AOutpostRescueDrone> Drone;
		TWeakObjectPtr<AOutpostEnemy> BossEnemy;
		FOutpostSafePointInfo SafePoint;
		FVector BodyLocation = FVector::ZeroVector;
		FVector BossEntranceLocation = FVector::ZeroVector;
		FVector BossArenaCenter = FVector::ZeroVector;
		bool bInsideActiveBossArena = false;
		bool bSquadWipedAtBoss = false;
		bool bPendingBossWipeRevive = false;
		double DownedAtTime = 0.0;
		bool bDroneSpawned = false;
		float AllyReviveSeconds = 0.f;
		FString ActiveAllyName;
		double LastAllyTickTime = -100.0;
	};

	struct FPendingBossReset
	{
		TWeakObjectPtr<AOutpostEnemy> BossEnemy;
		FVector ArenaCenter = FVector::ZeroVector;
		FVector SafeEntranceLocation = FVector::ZeroVector;
	};

	FActiveRescueRecord* FindRecord(const AOutpostCharacter* Character);
	void SpawnDroneForRecord(FActiveRescueRecord& Rec);
	void FlushPendingBossResets();
	void TickCompanionAutoRevives(float DeltaSeconds);
	void SyncRepStateToCharacter(const FActiveRescueRecord& Rec);
	bool FindActiveBossContainingPoint(const FVector& Point, AOutpostEnemy*& OutBossEnemy, FVector& OutEntranceSpot) const;
	static bool DoesRescueRecordBelongToBossArena(
		const FActiveRescueRecord& Rec,
		const AOutpostEnemy* TargetBoss,
		const FOutpostBossDef* TargetBossDef,
		const FVector& TargetArenaCenter);

	TArray<FActiveRescueRecord> ActiveRescues;
	TArray<FPendingBossReset> PendingBossResets;
	FOnOutpostRescuePhaseChanged RescuePhaseChangedEvent;
};
