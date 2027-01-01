#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "OutpostGameMode.generated.h"

class AOutpostArena;
class AOutpostEnemy;
struct FOutpostGrayboxMarker;

/** Exists on server and clients, so it is the place that builds the room on both. */
UCLASS()
class AOutpostGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void SetUseGraybox(bool bInUseGraybox);
	bool IsUsingGraybox() const { return RoomMode != 1; }

private:
	virtual void BeginPlay() override;
	void SyncArena();

	UFUNCTION()
	void OnRep_RoomMode();

	/** 0 = unset, 1 = shooting range, 2 = graybox. */
	UPROPERTY(ReplicatedUsing = OnRep_RoomMode)
	uint8 RoomMode = 0;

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
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* Player) override;

	void SetRoomMode(bool bInUseGraybox);
	bool SetActiveSpawnPoint(const FString& Query);

private:
	FVector SpawnPoint() const;
	FTransform GrayboxSpawnTransform(int32 Slot) const;
	FTransform RangeSpawnTransform(int32 Slot) const;
	bool FindSafeSpawnTransform(const AActor* ActorToPlace, int32 Slot, FTransform& OutTransform) const;
	bool TeleportPlayerToSafeSpawn(APlayerController* PC, int32 Slot) const;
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
	TArray<float> TickSamplesMs;
	FString LastRoomCVar;
	TSet<FString> WarnedMissingEnemyDefs;
};

/** Crosshair, hit marks, ammunition and health. Plain drawing until the real interface exists. */
UCLASS()
class AOutpostHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	float SmoothedFps = 60.f;
	double NextShotTime = 3.0;
};
