#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostScene.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostNpc.generated.h"

class AOutpostCharacter;
class AOutpostEnemy;
class UAnimSequence;
class UMaterialInstanceDynamic;
class UOutpostDialogData;
class UOutpostQuestSubsystem;
class UPointLightComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Named animation/behavior states for living-world NPCs.
 * Later 3D meshes bind directly to these state names without rewriting AI logic.
 */
UENUM()
enum class EOutpostNpcActivity : uint8
{
	Idle = 0,
	Walking = 1,
	Cooking = 2,        // kochen
	Welding = 3,        // schweissen
	Radioing = 4,       // funken
	TendingWounded = 5, // versorgen
	CarryingCrates = 6, // kisten_tragen
	AtShrine = 7,       // am_schrein
	Planning = 8,       // karte_pruefen
	Guarding = 9,       // wache
	Resting = 10,       // rasten
	Patrolling = 11,    // patrouille
	Fighting = 12,      // kampf
	RecoveringRifle = 13, // gewehr_bergen
	Dead = 14,          // tot
};

/** Server-controlled simulation detail tier based on nearest player distance. */
UENUM()
enum class EOutpostNpcSimLod : uint8
{
	Full = 0,
	Simplified = 1,
	Sleeping = 2,
};

UENUM()
enum class EOutpostNpcRole : uint8
{
	Worker = 0,
	WorkScene = 1,
	Guard = 2,
	PatrolSoldier = 3,
};

struct FOutpostNpcLimitsDef
{
	int32 MaxCombatNpcs = 15;
	int32 MaxTotalNpcs = 32;
	int32 MaxVisiblePatrols = 1;
	int32 MaxVisibleWorkScenes = 1;
	float VisibilityRadiusCm = 6500.f;
	float FullSimRadiusCm = 4500.f;
	float SleepRadiusCm = 11000.f;
	float MinDialogIntervalSeconds = 120.f;
	float NestForbiddenBelowZCm = -150.f;
	float PatrolRespawnSeconds = 45.f;
	float PatrolEngageRadiusCm = 1400.f;
	float PatrolLeashRadiusCm = 1800.f;
	float PlayerYieldRadiusCm = 180.f;
};

struct FOutpostNpcWorkplaceDef
{
	FName Name = NAME_None;
	FVector StandCm = FVector::ZeroVector;
	float Yaw = 0.f;
	FVector LeftHandCm = FVector::ZeroVector;
	FVector RightHandCm = FVector::ZeroVector;
	bool bHasHandTargets = false;
};

struct FOutpostNpcScheduleStepDef
{
	FName Workplace = NAME_None;
	EOutpostNpcActivity Activity = EOutpostNpcActivity::Idle;
	float DurationSeconds = 30.f;
	TArray<FVector> Waypoints;
};

struct FOutpostNpcQuestPositionDef
{
	FName QuestId = NAME_None;
	/** Optional list of actionable objective IDs; empty means active for the whole quest. */
	TArray<FName> ObjectiveIds;
	FVector PosCm = FVector::ZeroVector;
	float Yaw = 0.f;
	EOutpostNpcActivity Activity = EOutpostNpcActivity::Guarding;
};

struct FOutpostNpcDef
{
	FName Id = NAME_None;
	FString DisplayName;
	EOutpostNpcRole Role = EOutpostNpcRole::Worker;
	EOutpostCourtyardState MinCourtyardState = EOutpostCourtyardState::Vorposten;
	FString WeaponId;
	FLinearColor ArmorColor = FLinearColor(0.20f, 0.21f, 0.19f);
	FLinearColor AccentColor = FLinearColor(0.60f, 0.38f, 0.10f);
	TArray<FName> DialogLineIds;
	TArray<FOutpostNpcQuestPositionDef> QuestPositions;
	TArray<FOutpostNpcScheduleStepDef> Schedule;
};

struct FOutpostPatrolWaypointDef
{
	FVector Pos = FVector::ZeroVector;
	float RestSeconds = 6.f;
};

struct FOutpostPatrolRouteDef
{
	FName Id = NAME_None;
	FString NameEn;
	FString NameDe;
	EOutpostCourtyardState MinCourtyardState = EOutpostCourtyardState::Fertig;
	float InitialDelaySeconds = 0.f;
	FVector SpawnPoint = FVector::ZeroVector;
	TArray<FOutpostPatrolWaypointDef> Waypoints;
};

struct FOutpostPatrolMemberDef
{
	FName Id = NAME_None;
	FString Callsign;
};

struct FOutpostPatrolSquadDef
{
	FName Id = NAME_None;
	FName RouteId = NAME_None;
	FString WeaponId = TEXT("assault_rifle");
	float Health = 120.f;
	float AttackDamage = 14.f;
	float FireIntervalSeconds = 0.45f;
	float WalkSpeedCmPerSec = 360.f;
	TArray<FName> DialogLineIds;
	TArray<FOutpostPatrolMemberDef> Members;
};

struct FOutpostNpcFile
{
	int32 Version = 1;
	FString WorkplacesSource;
	FOutpostNpcLimitsDef Limits;
	TMap<FName, FOutpostNpcWorkplaceDef> Workplaces;
	TArray<FOutpostPatrolRouteDef> PatrolRoutes;
	TArray<FOutpostNpcDef> Npcs;
	TArray<FOutpostPatrolSquadDef> PatrolSquads;
};

/** Compact replicated state for living-world NPC visuals and animation states. */
USTRUCT()
struct FOutpostNpcRepState
{
	GENERATED_BODY()

	UPROPERTY() FName NpcId = NAME_None;
	UPROPERTY() EOutpostNpcRole Role = EOutpostNpcRole::Worker;
	UPROPERTY() EOutpostNpcActivity Activity = EOutpostNpcActivity::Idle;
	UPROPERTY() EOutpostNpcSimLod SimLod = EOutpostNpcSimLod::Full;
	UPROPERTY() bool bDead = false;
	UPROPERTY() bool bHasWeapon = false;
	UPROPERTY() bool bHasCrate = false;
	UPROPERTY() bool bHasHandTargets = false;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float TargetYaw = 0.f;
	UPROPERTY() FVector LeftHandTargetCm = FVector::ZeroVector;
	UPROPERTY() FVector RightHandTargetCm = FVector::ZeroVector;
	UPROPERTY() FLinearColor ArmorColor = FLinearColor(0.20f, 0.21f, 0.19f);
	UPROPERTY() FLinearColor AccentColor = FLinearColor(0.60f, 0.38f, 0.10f);
	UPROPERTY() FString DisplayName;
	UPROPERTY() uint8 RifleGeneration = 1;
};

/** Result of the headless 30-minute timelapse stability & boundary simulation. */
struct FOutpostNpcTimelapseReport
{
	bool bSuccess = false;
	float SimulatedSeconds = 0.f;
	int32 PeakCombatNpcs = 0;
	int32 PeakTotalNpcs = 0;
	int32 UnresolvedStuckCount = 0;
	int32 BlockedMoveCount = 0;
	int32 WallPenetrationCount = 0;
	int32 ScheduleTransitions = 0;
	int32 PatrolWaypointsReached = 0;
	/** Review a736475 Finding 10: tracked separately from PatrolWaypointsReached so crate carriers never mask stalled patrols. */
	int32 CrateCarrierWaypointsReached = 0;
	int32 PatrolCombatKills = 0;
	int32 PatrolDeaths = 0;
	int32 PatrolReplacements = 0;
	int32 AmbientDialogLines = 0;
	TArray<FString> CollisionDiagnostics;
	FString FailureReason;
};

/** Pure, unit-testable parsing, validation, LOD, yielding and combat rules for the living world. */
namespace OutpostNpcRules
{
	bool ParseNpcFile(const FString& NpcJsonPath, const FString& FallbackFertigJsonPath, FOutpostNpcFile& OutFile, FString* OutError = nullptr);
	bool ValidateNpcFile(const FOutpostNpcFile& File, const UOutpostDialogData* DialogData, TArray<FString>& OutErrors);
	/** Review a736475 Finding 10: evaluates timelapse metrics strictly — requires genuine patrol waypoint progress when patrols are active. */
	void EvaluateTimelapseReport(FOutpostNpcTimelapseReport& InOutReport, bool bRequirePatrolProgress);

	bool ParseActivity(const FString& Value, EOutpostNpcActivity& OutActivity);
	FName ActivityToStateName(EOutpostNpcActivity Activity);

	/** Selects Full / Simplified / Sleeping LOD tier based on nearest player distance. */
	EOutpostNpcSimLod ComputeSimLod(float NearestPlayerDistCm, float FullRadiusCm, float SleepRadiusCm);

	/** Computes a lateral yield offset when a player approaches within YieldRadiusCm so NPCs never block paths. */
	FVector ComputePlayerYieldVector(const FVector& NpcLocation, const FVector& PlayerLocation, float YieldRadiusCm);

	/** True when an NPC with MinState should exist in CurrentState (Ruine = nobody; patrols disabled during wave). */
	bool ShouldExistForWorldState(EOutpostCourtyardState MinState, EOutpostCourtyardState CurrentState, bool bIsPatrol, bool bWaveActive);

	/** Enforces no quest-stealing, no nest combat, and strict leash radius to avoid chain aggro. */
	bool CanPatrolEngageEnemy(
		bool bEnemyAlive,
		bool bEnemyProtectedQuest,
		float EnemyZCm,
		float NestForbiddenBelowZCm,
		float DistToEnemyCm,
		float DistFromRouteAnchorCm,
		float EngageRadiusCm,
		float LeashRadiusCm);
}

/**
 * Living-world NPC (worker, guard, work-scene helper, or patrol soldier).
 * Built from the same OutpostShapes primitives as AOutpostCharacter; exposes named animation states
 * (kochen, schweissen, funken, versorgen, kisten_tragen, am_schrein, patrouille, kampf, tot).
 * Server-authoritative navigation over Recast NavMesh; never blocks player movement or weapon traces.
 */
UCLASS(NotBlueprintable)
class AOutpostNpc : public ACharacter
{
	GENERATED_BODY()

public:
	AOutpostNpc();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	// Server setup
	void InitializeWorker(const FOutpostNpcDef& Def, const FOutpostNpcWorkplaceDef* InitialWorkplace);
	void InitializePatrolSoldier(
		const FOutpostPatrolSquadDef& SquadDef,
		const FOutpostPatrolMemberDef& MemberDef,
		const FOutpostPatrolRouteDef& RouteDef,
		int32 SlotInSquad,
		uint8 InRifleGeneration);

	// Server state controls
	void SetSimLod(EOutpostNpcSimLod NewLod);
	void SetQuestOverridePose(bool bEnable, const FVector& PosCm = FVector::ZeroVector, float Yaw = 0.f, EOutpostNpcActivity Activity = EOutpostNpcActivity::Guarding);
	void StepServerBrain(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations, bool bWaveActive);
	void ApplyEnemyDamage(float Damage);
	void TriggerRifleRecovery(float DurationSeconds);

	// Queries
	FName GetNpcId() const { return !NpcId.IsNone() ? NpcId : RepState.NpcId; }
	FName GetSquadId() const { return SquadId; }
	EOutpostNpcRole GetRole() const { return HasAuthority() ? Role : RepState.Role; }
	const FOutpostNpcRepState& GetRepState() const { return RepState; }
	bool IsUsingRealCharacterModel() const { return bUsingRealNpcModel; }
	bool HasModularArmorMeshes() const { return bHasNpcModularArmorMeshes; }
	bool HasVisibleWeaponVisual() const;
	bool IsCombatNpc() const { return Role == EOutpostNpcRole::PatrolSoldier; }
	bool IsAlive() const { return !RepState.bDead; }
	bool IsDunmoreNpc() const;
	bool IsDunmoreTemporarilyDowned() const { return DunmoreDownedRecoveryTimer > 0.f; }
	EOutpostNpcActivity GetActivity() const { return RepState.Activity; }
	FName GetActivityStateName() const { return OutpostNpcRules::ActivityToStateName(RepState.Activity); }
	EOutpostNpcSimLod GetSimLod() const { return RepState.SimLod; }
	uint8 GetRifleGeneration() const { return RepState.RifleGeneration; }
	int32 GetUnresolvedStuckCount() const { return UnresolvedStuckCount; }
	int32 GetBlockedMoveCount() const { return BlockedMoveCount; }
	int32 GetWallPenetrationCount() const { return WallPenetrationCount; }
	int32 GetScheduleTransitionCount() const { return ScheduleTransitionCount; }
	int32 GetWaypointsReachedCount() const { return WaypointsReachedCount; }
	int32 GetCrateCarrierWaypointsReachedCount() const { return CrateCarrierWaypointsReachedCount; }
	int32 GetCombatKillCount() const { return CombatKillCount; }
	int32 GetPatrolTargetScanCount() const { return PatrolTargetScanCount; }
	const TArray<FString>& GetCollisionDiagnostics() const { return CollisionDiagnostics; }
	const TArray<FName>& GetDialogLineIds() const { return DialogLineIds; }

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastNpcShot(FVector_NetQuantize EndPoint);

protected:
	virtual void BeginPlay() override;

private:
	void BuildPlaceholderBody();
	void TryBuildRealNpcCharacter();
	void RebuildNpcModularAppearance();
	void ApplyNpcArmorTints();
	void UpdatePlaceholderVisuals(float DeltaSeconds);
	void SetActivity(EOutpostNpcActivity NewActivity);
	bool MoveTowardGoalNavMesh(const FVector& Goal, float DeltaSeconds, float AcceptanceCm, bool bSimplifiedStep, const TArray<FVector>& PlayerLocations, float YieldRadiusCm);
	void StepWorkerSchedule(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations);
	void StepPatrolSoldier(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations);
	bool StepDunmoreWaveIncident(float DeltaSeconds, bool bWaveActive);
	bool HasLineOfSightToEnemy(const AOutpostEnemy* Enemy) const;
	bool IsPatrolTargetStillValid(const AOutpostEnemy* Enemy, const FOutpostNpcLimitsDef& Limits) const;
	AOutpostEnemy* FindValidPatrolTarget(const FOutpostNpcLimitsDef& Limits) const;
	FVector CurrentPatrolAnchor() const;
	bool TrySafeTeleportToNav(const FVector& DesiredLocation);
	void VerifyPostMoveIntegrity(const FVector& PrevPos, const FVector& ActualNewPos, const FVector& Goal);

	UFUNCTION()
	void OnRep_RepState();

	UPROPERTY(ReplicatedUsing = OnRep_RepState)
	FOutpostNpcRepState RepState;

	UPROPERTY() TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY() TObjectPtr<USceneComponent> LeftHandPivot;
	UPROPERTY() TObjectPtr<USceneComponent> RightHandPivot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WeaponMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CrateMesh;
	UPROPERTY() TObjectPtr<UPointLightComponent> MuzzleFlash;
	// U1+6b real Spare-based NPC/companion mesh with modular spare/modules armor & tint
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> NpcArmorSlotMeshes;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> NpcRealWeaponMesh;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> NpcRifleFireAnim;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> NpcTintMaterials;
	bool bUsingRealNpcModel = false;
	bool bHasNpcModularArmorMeshes = false;
	FName AppliedVisualNpcId = NAME_None;
	EOutpostNpcRole AppliedVisualNpcRole = EOutpostNpcRole::Worker;
	bool bHasBuiltNpcModulesOnce = false;

	// Server-only runtime fields
	FName NpcId = NAME_None;
	FName SquadId = NAME_None;
	EOutpostNpcRole Role = EOutpostNpcRole::Worker;
	TArray<FName> DialogLineIds;
	TArray<FOutpostNpcScheduleStepDef> Schedule;
	int32 ScheduleIndex = 0;
	int32 ScheduleWaypointIndex = 0;
	float ScheduleTimer = 0.f;

	FOutpostPatrolRouteDef PatrolRoute;
	int32 PatrolWaypointIndex = 0;
	float PatrolRestTimer = 0.f;
	int32 SquadSlotIndex = 0;
	float AttackDamage = 14.f;
	float FireIntervalSeconds = 0.45f;
	float FireCooldown = 0.f;
	float EnemyCounterDamageTimer = 0.f;
	float RecoveryTimer = 0.f;
	float WalkSpeedCmPerSec = 300.f;
	TWeakObjectPtr<AOutpostEnemy> CachedPatrolTarget;
	float PatrolTargetScanTimer = 0.f;
	mutable int32 PatrolTargetScanCount = 0;
	bool bDunmoreWaveDownedOnce = false;
	float DunmoreDownedRecoveryTimer = 0.f;
	float DunmoreWaveScanTimer = 0.f;

	// NavMesh pathing & anti-stuck / anti-wall tracking
	TArray<FVector> PathPoints;
	int32 PathIndex = 0;
	FVector LastPathGoal = FVector::ZeroVector;
	float RepathTimer = 0.f;
	bool bLastPathFailed = false;
	int32 ConsecutivePathFailures = 0;
	bool bHasQuestOverridePose = false;
	FVector QuestOverridePosCm = FVector::ZeroVector;
	float QuestOverrideYaw = 0.f;
	EOutpostNpcActivity QuestOverrideActivity = EOutpostNpcActivity::Guarding;
	FVector StuckCheckPos = FVector::ZeroVector;
	float StuckElapsed = 0.f;
	int32 UnresolvedStuckCount = 0;
	int32 BlockedMoveCount = 0;
	int32 WallPenetrationCount = 0;
	int32 ScheduleTransitionCount = 0;
	int32 WaypointsReachedCount = 0;
	int32 CrateCarrierWaypointsReachedCount = 0;
	int32 CombatKillCount = 0;
	TArray<FString> CollisionDiagnostics;
	TSet<FString> LoggedCollisionKeys;

	// Client visual timers
	float AnimPhase = 0.f;
	float FlashTimer = 0.f;
};

/** Loads Content/Data/npcs.json and workplaces from Content/Data/World/zustaende/fertig.json. */
UCLASS()
class UOutpostNpcData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostNpcData* Find(const UObject* WorldContext);

	bool IsLoaded() const { return bLoaded; }
	const FOutpostNpcFile& File() const { return NpcFile; }
	const FOutpostNpcWorkplaceDef* FindWorkplace(FName Name) const { return NpcFile.Workplaces.Find(Name); }
	const FOutpostPatrolRouteDef* FindRoute(FName RouteId) const;

private:
	bool bLoaded = false;
	FOutpostNpcFile NpcFile;
};

/**
 * Server-authoritative living-world manager.
 * Spawns workers and patrols matching AOutpostScene courtyard state, enforces combat/visibility/dialog limits,
 * drives LOD tiers (Full / Simplified / Sleeping), replaces fallen patrol soldiers from the outpost,
 * and provides a headless 30-minute timelapse verifier.
 */
UCLASS()
class UOutpostNpcSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UOutpostNpcSubsystem* Find(const UObject* WorldContext);

	/** Forces an immediate courtyard-state reconciliation (called automatically on Tick when courtyard or wave state changes). */
	void SyncPopulationToWorldState();

	/** Destroys all spawned living-world NPCs and resets timers. */
	void ClearAllNpcs();

	/** Counts active living NPCs on the server. */
	int32 GetTotalNpcCount() const;
	int32 GetActiveCombatNpcCount() const;
	int32 GetNpcCountByRole(EOutpostNpcRole Role) const;
	void GetActiveNpcs(TArray<AOutpostNpc*>& OutNpcs) const;
	void NotifyPatrolCombatKill() { TotalPatrolCombatKills++; }
	int32 GetArchivedPatrolWaypointsReached() const { return ArchivedPatrolWaypointsReached; }
	int32 GetArchivedWallPenetrationCount() const { return ArchivedWallPenetrationCount; }

	/** Runs a headless timelapse simulation (default 1800s = 30 min) verifying no stuck NPCs, no wall penetrations, and strict limits. */
	FOutpostNpcTimelapseReport RunTimelapseSimulation(float DurationSeconds = 1800.f, float StepSeconds = 0.5f, bool bInjectPatrolCombat = true);

private:
	struct FPendingReplacement
	{
		FName SquadId = NAME_None;
		FName MemberId = NAME_None;
		int32 SlotIndex = 0;
		uint8 NextRifleGeneration = 2;
		float RemainingSeconds = 45.f;
	};

	bool IsServerWorld() const;
	void SpawnWorkerNpc(const FOutpostNpcDef& Def, const UOutpostNpcData& Data);
	void SyncQuestPositionedNpcs(const UOutpostNpcData& Data, const UOutpostQuestSubsystem* QuestSys);
	void SpawnPatrolSquad(const FOutpostPatrolSquadDef& SquadDef, const UOutpostNpcData& Data);
	AOutpostNpc* SpawnPatrolMember(const FOutpostPatrolSquadDef& SquadDef, const FOutpostPatrolMemberDef& MemberDef, const FOutpostPatrolRouteDef& RouteDef, int32 SlotIndex, uint8 RifleGen);
	void TickPatrolReplacements(float DeltaSeconds, const UOutpostNpcData& Data, bool bAllowPatrols);
	void TickAmbientDialog(float DeltaSeconds, const UOutpostNpcData& Data, const TArray<FVector>& PlayerLocations);
	/** K1 props (24bbfc8): drives one-time work scene A2 (a2_welded) on proximity and repeatable non-persisted sky backdrop (overflight). */
	void TickLivingWorldCoreEvents(float DeltaSeconds, EOutpostCourtyardState CurrentCourtyard, bool bWaveActive, const TArray<FVector>& PlayerLocations, UOutpostQuestSubsystem* QuestSys);
	void HandleFallenPatrolMember(AOutpostNpc* Fallen, const UOutpostNpcData& Data);
	/** Review a736475 Finding 10: preserves all metrics of a fallen/replaced NPC before Destroy(). */
	void ArchiveNpcMetricsBeforeDestroy(const AOutpostNpc* Npc);
	void ResetArchivedMetrics();

	TArray<TWeakObjectPtr<AOutpostNpc>> SpawnedNpcs;
	TSet<FName> HandledDeadMemberIds;
	TMap<FName, float> SquadDelayTimers;
	TArray<FPendingReplacement> PendingReplacements;

	EOutpostCourtyardState LastSyncedCourtyard = EOutpostCourtyardState::Ruine;
	bool bLastWaveActive = false;
	bool bHasSyncedOnce = false;
	float AmbientDialogCooldown = 120.f;
	bool bA2WeldingStarted = false;
	float A2WeldingRemainingSeconds = 12.f;
	float OverflightCooldownSeconds = 150.f;
	int32 AmbientDialogTriggeredCount = 0;
	int32 TotalPatrolDeaths = 0;
	int32 TotalPatrolReplacements = 0;
	int32 TotalPatrolCombatKills = 0;
	int32 ArchivedUnresolvedStuckCount = 0;
	int32 ArchivedBlockedMoveCount = 0;
	int32 ArchivedWallPenetrationCount = 0;
	int32 ArchivedScheduleTransitions = 0;
	int32 ArchivedPatrolWaypointsReached = 0;
	int32 ArchivedCrateCarrierWaypointsReached = 0;
	TArray<FString> ArchivedCollisionDiagnostics;
};
