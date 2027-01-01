#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostGate.generated.h"

class UStaticMeshComponent;

/** One removable barrier or gate from graybox.json, switched on the server and replicated to all clients. */
UCLASS(NotBlueprintable)
class AOutpostGate : public AActor
{
	GENERATED_BODY()

public:
	AOutpostGate();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: sets zone name and initial open state before FinishSpawning. */
	void InitializeGate(FName InGateId, bool bInitiallyOpen);

	/** Server: opens or closes this barrier and pushes overlapping characters out on close. */
	void SetOpen(bool bNewOpen);

	FName GetGateId() const { return GateId; }
	bool IsOpen() const { return bOpen; }
	int32 GetBoxCount() const { return Meshes.Num(); }

	static int32 SpawnAllGates(UWorld* World);
	static void DestroyAllGates(UWorld* World);
	static AOutpostGate* FindGate(UWorld* World, FName InGateId);
	static bool SetGateOpenByName(UWorld* World, FName InGateId, bool bNewOpen);
	static void ApplyQuestH2(UWorld* World, bool bNewOpen = true);
	static void ApplyBossDead(UWorld* World, bool bNewOpen = true);
	static void ResetGatesToArrival(UWorld* World);
	static void SetAllGatesOpen(UWorld* World, bool bNewOpen);

protected:
	virtual void BeginPlay() override;

private:
	void BuildGeometry();
	void RefreshGate(bool bAllowPushOut);
	void PushCharactersOut();

	UFUNCTION()
	void OnRep_GateId();

	UFUNCTION()
	void OnRep_Open();

	UPROPERTY(ReplicatedUsing = OnRep_GateId)
	FName GateId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_Open)
	bool bOpen = false;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
};
