#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "OutpostGameMode.generated.h"

class AOutpostEnemy;

/** Exists on server and clients, so it is the place that builds the room on both. */
UCLASS()
class AOutpostGameState : public AGameStateBase
{
	GENERATED_BODY()

private:
	virtual void BeginPlay() override;
};

/** Keeps the room filled with enemies. Amounts come from enemies.json. */
UCLASS()
class AOutpostGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOutpostGameMode();

	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* Player) override;

private:
	FVector SpawnPoint() const;

	UPROPERTY()
	TArray<TObjectPtr<AOutpostEnemy>> Pool;

	float SpawnTimer = 2.f;
	float ReportTimer = 0.f;
	float WorstTick = 0.f;
	int32 Spawned = 0;
};

/** Crosshair, hit marks, ammunition and health. Plain drawing until the real interface exists. */
UCLASS()
class AOutpostHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	virtual void BeginPlay() override;

	// Test menu on Escape, see OutpostTestMenu.cpp
	void OpenMenu(bool bOpen);
	void DrawMenu();
	bool DrawButton(const FString& Text, float X, float Y, float W, float H, bool bActive);
	/** Sharp at every size. Size and place are for a screen height of 1080. */
	void Write(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCentre = false, bool bBold = false);

	bool bMenuOpen = false;
	float SmoothedFps = 60.f;
	double NextShotTime = 3.0;
};
