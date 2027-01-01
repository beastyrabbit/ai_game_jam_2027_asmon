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

	/** Called by AOutpostScene when real door visuals replace the graybox gate blocks (keeps collision intact). */
	void SetVisualsSuppressedByScene(bool bSuppressed);

	/** Called by AOutpostLift when moving cabin doors (nest_einstieg, nest_ausstieg) replace the static gate clones. */
	void SetSuppressedByLift(bool bSuppressed);

	FName GetGateId() const { return GateId; }
	bool IsOpen() const { return bOpen; }
	bool IsPendingClose() const { return bPendingClose; }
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BuildGeometry();
	void ApplyMeshState(bool bShowClosed);
	void RefreshGate(bool bAllowPushOut);
	void DeferCloseUntilClear();
	bool TryPushCharactersOut();
	void RetryPendingClose();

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

	bool bPendingClose = false;
	bool bVisualsSuppressedByScene = false;
	bool bSuppressedByLift = false;
	FTimerHandle RetryCloseTimer;
};
