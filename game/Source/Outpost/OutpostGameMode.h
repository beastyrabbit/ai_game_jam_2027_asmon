#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "OutpostEvents.h"
#include "OutpostScene.h"
#include "OutpostGameMode.generated.h"

class AOutpostArena;
class AOutpostEnemy;
struct FOutpostGrayboxMarker;
struct FOutpostWorldPlaceSave;

/** Exists on server and clients, so it is the place that builds the room on both. */
UCLASS()
class AOutpostGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void SetUseGraybox(bool bInUseGraybox);
	bool IsUsingGraybox() const { return RoomMode != 1; }

	void SetCourtyardState(EOutpostCourtyardState NewState);
	EOutpostCourtyardState GetCourtyardState() const { return CourtyardState; }

	void SetSceneSwitch(FName SwitchName, bool bVisible);
	void ClearSceneSwitchesWithPrefix(const FString& Prefix);
	const TArray<FOutpostSceneSwitchState>& GetSwitchOverrides() const { return SwitchOverrides; }

	const FOutpostWorldEventsState& GetWorldEventsState() const { return WorldEvents; }
	bool TriggerLukeOeffnen();
	bool TriggerRaeumerSchieben();
	bool TriggerUhrStarten();
	bool TriggerGlockeSchlagen(int32 Strikes);
	bool TriggerBodenBrechen();

	/** Resets replicated world events, scene switch overrides, courtyard state and client scene visibility back to arrival. */
	void ResetWorldStateToArrival();
	uint16 GetWorldResetEpoch() const { return WorldResetEpoch; }

	/** Test helper: simulates client receiving replicated empty SwitchOverrides + bumped WorldResetEpoch. */
	void SimulateClientWorldResetRepForTests();

private:
	virtual void BeginPlay() override;
	void SyncArena();
	void SyncCourtyard();
	void SyncSwitches();
	void SyncWorldEvents();

	UFUNCTION()
	void OnRep_RoomMode();

	UFUNCTION()
	void OnRep_CourtyardState();

	UFUNCTION()
	void OnRep_SwitchOverrides();

	UFUNCTION()
	void OnRep_WorldEvents();

	UFUNCTION()
	void OnRep_WorldResetEpoch();

	/** 0 = unset, 1 = shooting range, 2 = graybox. */
	UPROPERTY(ReplicatedUsing = OnRep_RoomMode)
	uint8 RoomMode = 0;

	/** Server-switched courtyard state (Ruine / Vorposten / Fertig), replicated including to late joiners. */
	UPROPERTY(ReplicatedUsing = OnRep_CourtyardState)
	EOutpostCourtyardState CourtyardState = EOutpostCourtyardState::Ruine;

	/** Replicated scene switch overrides (e.g. uhrfeder, zeichen, bolzen, uhrlicht, bruch) for late joiners and clients. */
	UPROPERTY(ReplicatedUsing = OnRep_SwitchOverrides)
	TArray<FOutpostSceneSwitchState> SwitchOverrides;

	/** Replicated shared server timestamps for W2 scripted events (hatch, raeumer, clock, bell, floor collapse). */
	UPROPERTY(ReplicatedUsing = OnRep_WorldEvents)
	FOutpostWorldEventsState WorldEvents;

	/** Monotonic counter incremented on full world reset so clients restore initial scene switch visibility/collision. */
	UPROPERTY(ReplicatedUsing = OnRep_WorldResetEpoch)
	uint16 WorldResetEpoch = 0;

	uint16 LastAppliedResetEpoch = 0;

	UPROPERTY()
	TObjectPtr<AOutpostArena> Arena;

	uint8 BuiltRoomMode = 0;
};

/** Keeps the room filled with enemies. Amounts come from enemies.json. */
UCLASS()
class AOutpostGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOutpostGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	/** Initializes standalone solo loadout ONLY when not held by the solo Main Menu (unlocks Patience before first clamp). */
	void InitializeStandalonePlayerLoadoutIfReady(APlayerController* NewPlayer);
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* Player) override;

	/** Server-side accountless session auth registry (one identity per connection, rejects duplicate active sessions). */
	bool IsPlayerAuthenticated(const AController* Controller) const;
	/** Returns the authenticated SHA-1 identity hash for Controller on the server, or empty if unauthenticated. */
	FString GetAuthenticatedPlayerKey(const AController* Controller) const;
	bool RegisterAuthenticatedPlayer(APlayerController* PC, const FString& IdentityHash, FString& OutRejectReason);
	void RejectUnauthenticatedPlayer(APlayerController* PC, const FText& Reason);
	void SetRequireAuthForTests(bool bInRequire) { bForceRequireAuthForTests = bInRequire; }

	void SetRoomMode(bool bInUseGraybox);
	bool SetActiveSpawnPoint(const FString& Query);
	bool TeleportPlayerToSafeSpawn(APlayerController* PC, int32 Slot) const;
	bool FindSafeSpawnTransform(const AActor* ActorToPlace, int32 Slot, FTransform& OutTransform) const;

private:
	FVector SpawnPoint() const;
	FTransform GrayboxSpawnTransform(int32 Slot) const;
	bool ResolveSafeSavedWorldPlace(
		const FOutpostWorldPlaceSave& SavedPlace,
		const FString& PlayerKey,
		bool bCheckQuestCompatibility,
		FTransform& OutTransform) const;
	FTransform RangeSpawnTransform(int32 Slot) const;
	void TickGrayboxEnemies(float DeltaSeconds);
	int32 ResolveEnemyDefIndex(const FString& MarkerName);
	AOutpostEnemy* AcquirePooledEnemy();
	void ActivateEnemyAtMarker(AOutpostEnemy* Enemy, const FOutpostGrayboxMarker& Marker);

	UPROPERTY()
	TArray<TObjectPtr<AOutpostEnemy>> Pool;

	float SpawnTimer = 2.f;
	float ReportTimer = 0.f;
	float WorstTick = 0.f;
	TArray<float> TickSamplesMs;
	int32 Spawned = 0;
	bool bUseGraybox = true;
	bool bDistributedSpawns = false;
	bool bGrayboxEnemiesSpawned = false;
	int32 ActivePlayerSpawnIndex = INDEX_NONE;
	int32 GrayboxPlayerSlot = 0;
	int32 NextGrayboxEnemyMarker = 0;
	int32 PeakPlayers = 0;
	int32 DisconnectCount = 0;
	FString LastRoomCVar;
	TSet<FString> WarnedMissingEnemyDefs;
	TMap<TWeakObjectPtr<const APlayerController>, FString> AuthenticatedPlayersByController;
	TMap<FString, TWeakObjectPtr<APlayerController>> ActiveControllerByIdentityHash;
	bool bForceRequireAuthForTests = false;
};
