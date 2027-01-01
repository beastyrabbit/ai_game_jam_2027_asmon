#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostLift.generated.h"

class ACharacter;
class AController;
class AOutpostCharacter;
class APawn;
class UStaticMeshComponent;

/** Replicated operational state of a nest-to-porter elevator cabin. */
UENUM()
enum class EOutpostLiftPhase : uint8
{
	Locked = 0,
	WaitingAtBottom = 1,
	MovingUp = 2,
	ArrivedAtTop = 3,
	ReturningDown = 4,
};

/** Compact replicated state from which every client deterministically computes exact cabin position using shared server time. */
USTRUCT()
struct FOutpostLiftNetState
{
	GENERATED_BODY()

	UPROPERTY() int32 GroupId = 0;
	UPROPERTY() EOutpostLiftPhase Phase = EOutpostLiftPhase::Locked;
	UPROPERTY() double TripStartTime = -1.0;
	UPROPERTY() float TripDuration = 16.0f;
	UPROPERTY() bool bBossDead = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostLiftArrivedAtFloor, int32 /*GroupId*/, FName /*FloorZone*/);

/** Pure, unit-testable path evaluation, door safety invariants, floor-zone handoff and group isolation rules. */
namespace OutpostLiftRules
{
	/** Total arc length across all straight segments of Path (cm). */
	float ComputePathLength(const TArray<FVector>& Path);

	/**
	 * Deterministic world position of the cabin floor center at ElapsedSeconds into a trip of DurationSeconds.
	 * Constant speed along the straight path segments with zero rotation; bReverse travels from top back to bottom.
	 */
	FVector EvaluatePathPosition(const TArray<FVector>& Path, double ElapsedSeconds, float DurationSeconds, bool bReverse);

	/** Safety invariant: returns whether bottom/top doors may be open in Phase (NEVER open during MovingUp or ReturningDown). */
	void ResolveDoorStates(EOutpostLiftPhase Phase, bool& bOutBottomOpen, bool& bOutTopOpen);

	/** Floor zone tag handed to the cabin floor so OutpostMap automatically switches from Nest to Hall upon top arrival (clemency.md:68). */
	FName ResolveFloorZoneForPhase(EOutpostLiftPhase Phase);

	/** True when PointCm lies within the 5x5 m cabin interior above CabinOriginCm. */
	bool IsPointInsideCabin(const FVector& CabinOriginCm, const FVector& PointCm);

	/** True when PointCm is in the lower nest level below the shaft (used for straggler detection). */
	bool IsPointInLowerNest(const FVector& PointCm);

	/** True when PointCm lies in the lower nest OR anywhere inside the elevator shaft / cabin along Path (before exiting past porter_sperre). */
	bool IsPointInLiftShaftOrNest(const TArray<FVector>& Path, const FVector& PointCm);

	/** True when PointCm is in the lower nest near the bottom elevator boarding station. */
	bool IsPointNearBottomStation(const FVector& BottomCabinOriginCm, const FVector& PointCm);

	/** Group isolation rule: cabins of another group never block players (including in the Porter hall). */
	bool ShouldCabinBlockGroup(int32 CabinGroupId, int32 PlayerGroupId);

	/** Safe exit location in raum5_porter directly north of porter_sperre where dead riders / reloaded post-boss players arrive safely. */
	FVector ResolveSafeTopExitPosition(const FVector& TopCabinOriginCm);
}

/**
 * Nest-to-Porter elevator cabin (Order 9).
 * Uses Unreal 5.9's built-in UCharacterMovementComponent::UpdateBasedMovement on Movable floor/wall components moved
 * deterministically from replicated server start time and duration so players walk, jump and shoot smoothly even under lag.
 * Each group gets an isolated lift instance so concurrent groups never block one another in the Porter hall.
 */
UCLASS(NotBlueprintable)
class AOutpostLift : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float DefaultTravelDurationSeconds = 16.0f;
	static constexpr float DefaultAllBoardedDelaySeconds = 1.0f;
	static constexpr float DefaultBoardingTimeoutSeconds = 10.0f;
	static constexpr float DefaultTopIdleEvictSeconds = 8.0f;
	static constexpr float DefaultReturnGraceSeconds = 2.0f;

	AOutpostLift();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Builds movable cabin geometry (nest_aufzug, nest_einstieg, nest_ausstieg) from graybox.json and hides static clones. */
	void InitializeLift(
		int32 InGroupId,
		const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* GrayboxZoneMeshes = nullptr);

	// --- Server API (for quests, console commands and tests) ---

	/** Triggers broodmother_dead activation: unlocks lift and opens bottom doors (nest_sperre + nest_einstieg). */
	void ActivateAfterBossDead(double ExplicitServerTime = -1.0);

	/** Forces immediate departure upward (after boarding companions and pushing doorway actors inside). */
	bool StartTripUp(double ExplicitServerTime = -1.0);

	/** Forces immediate empty return downward (used for stragglers or console testing). */
	bool StartReturnDown(double ExplicitServerTime = -1.0);

	/** Re-applies moving cabin door and station barrier states after AOutpostGate::SpawnAllGates completes. */
	void ReapplyDoorAndGateStates();

	/** Resets lift back to Locked at bottom station. */
	void ResetLift();

	/** Advances lift state machine deterministically (called from Tick on authority, callable directly in automated tests). */
	void StepLift(double ServerTime, float DeltaSeconds);

	/** Registers a player or companion actor's group id so cabins from other groups never collide with or block them. */
	void ApplyGroupCollisionFilter(AActor* TargetActor, int32 TargetGroupId);

	/** Registers a companion actor belonging to this lift's group (boarded automatically if it does not enter before departure). */
	void RegisterGroupCompanion(APawn* CompanionPawn);

	/** Registers an explicit group member player pawn (if empty, all living players in world are considered part of GroupId 0). */
	void RegisterGroupMember(APawn* PlayerPawn);

	/** Resolves a guaranteed safe arrival transform in raum5_porter for players who died mid-ride or reloaded after boss victory. */
	FTransform GetSafeTopExitTransform() const;

	// --- Read-only state queries ---

	int32 GetGroupId() const { return NetState.GroupId; }
	EOutpostLiftPhase GetPhase() const { return NetState.Phase; }
	const FOutpostLiftNetState& GetNetState() const { return NetState; }
	bool IsBossDead() const { return NetState.bBossDead; }
	bool AreBottomDoorsOpen() const;
	bool AreTopDoorsOpen() const;
	FName GetCurrentFloorZone() const { return CurrentFloorZone; }
	FVector GetCabinLocationAtServerTime(double ServerTime) const;
	const TArray<FVector>& GetPath() const { return LiftPath; }
	UStaticMeshComponent* GetFloorComponent() const { return FloorComponent; }

	FOnOutpostLiftArrivedAtFloor& OnArrivedAtFloor() { return ArrivedAtFloorEvent; }

	// --- World-wide static helpers ---

	static AOutpostLift* FindLift(UWorld* World, int32 GroupId = 0);
	static AOutpostLift* SpawnGroupLift(UWorld* World, int32 GroupId);
	static bool TriggerBroodmotherDead(UWorld* World, int32 GroupId = 0);
	/** Resolves a safe post-boss arrival transform (used in standalone fallback without per-player key). */
	static bool ResolvePostBossSafeSpawn(UWorld* World, FTransform& OutTransform, int32 GroupId = 0);
	/** Per-player post-boss recovery: only returns true if THIS player personally defeated Brood Mother. */
	static bool ResolvePostBossSafeSpawnForPlayer(UWorld* World, const AController* Controller, const AOutpostCharacter* Character, FTransform& OutTransform, int32 GroupId = 0);
	static bool ResolvePostBossSafeSpawnForPlayerKey(UWorld* World, const FString& PlayerKey, FTransform& OutTransform, int32 GroupId = 0);
	/** Returns true if THIS player has personally defeated Brood Mother (or solo offline save has broodmother_dead). */
	static bool HasPlayerDefeatedBroodmother(const UWorld* World, const AController* Controller, const AOutpostCharacter* Character);
	static bool HasPlayerDefeatedBroodmotherByKey(const UWorld* World, const FString& PlayerKey);

private:
	UFUNCTION()
	void OnRep_NetState();

	void BuildCabinGeometry(const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* GrayboxZoneMeshes);
	void ApplyStateAtTime(double ServerTime);
	/** Keeps jumping, unpossessed or non-controller pawns inside the moving cabin without double-moving based riders. */
	void CarryUnbasedCabinPawns(const FVector& OldCabinPos, const FVector& NewCabinPos);
	void ApplyDoorStates(bool bBottomOpen, bool bTopOpen);
	void UpdateFloorZoneTag(FName NewZone);
	void BoardCompanionsIntoCabin();
	/** Safely disembarks any companions still inside the cabin into Porter hall upon top arrival so they never ride back down. */
	void DisembarkCompanionsIntoPorterHall();
	/** Attempts to clear pawns out of the closing doorway; returns false if any pawn could not be safely moved. */
	bool PushActorsClearOfCabinDoors(bool bClosingBottomDoor);
	void EvictIdleRidersIntoPorterHall(const TArray<APawn*>& Players);
	bool HasPlayerLiftAccess(const APawn* Pawn) const;
	void CollectGroupPlayers(TArray<APawn*>& OutLivingPlayers) const;
	bool HasAnyRiderInsideCabin(const TArray<APawn*>& Players) const;
	bool AreAllPlayersInsideCabin(const TArray<APawn*>& Players) const;
	bool HasStragglersAtBottom(const TArray<APawn*>& Players) const;
	void PersistTopArrivalCheckpoint();
	double ResolveServerTime() const;

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FOutpostLiftNetState NetState;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> FloorComponent;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CabinStructureMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BottomDoorMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TopDoorMeshes;

	TArray<FVector> LiftPath;
	TArray<TWeakObjectPtr<APawn>> ExplicitGroupMembers;
	TArray<TWeakObjectPtr<APawn>> GroupCompanions;

	FName CurrentFloorZone = TEXT("nest_aufzug");
	double LastAppliedServerTime = -1.0;
	bool bInitialized = false;
	bool bLastBottomDoorOpen = false;
	bool bLastTopDoorOpen = false;
	bool bHasAppliedInitialDoors = false;
	bool bSavedTopArrival = false;

	float BoardingWaitElapsed = 0.f;
	float AllBoardedElapsed = 0.f;
	float TopIdleEvictElapsed = 0.f;
	float ReturnGraceElapsed = 0.f;

	FOnOutpostLiftArrivedAtFloor ArrivedAtFloorEvent;
};
