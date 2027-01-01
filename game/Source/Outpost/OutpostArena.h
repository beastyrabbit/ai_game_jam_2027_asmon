#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostArena.generated.h"

class ANavMeshBoundsVolume;
class AOutpostEvents;
class AOutpostLift;
class AOutpostScene;
class UPointLightComponent;
class UStaticMeshComponent;

/** The first test room. Built from code on server and client alike, so it needs no map file. */
UCLASS(NotBlueprintable)
class AOutpostArena : public AActor
{
	GENERATED_BODY()

public:
	AOutpostArena();

	/** Half the length of a side in cm. */
	static constexpr float HalfSize = 3200.f;

	void SetUseGraybox(bool bInUseGraybox) { bUseGraybox = bInUseGraybox; }
	bool IsUsingGraybox() const { return bUseGraybox; }
	int32 GetBuiltBoxCount() const { return BuiltBoxCount; }
	AOutpostScene* GetScene() const { return Scene; }
	AOutpostEvents* GetEvents() const { return Events; }
	AOutpostLift* GetLift() const { return Lift; }

private:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void Block(const FVector& Location, const FVector& Size, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);
	FBox ComputeNavigationBounds() const;
	void BuildNavigation(const FBox& WorldBounds);

	UPROPERTY()
	TObjectPtr<ANavMeshBoundsVolume> NavBounds;

	UPROPERTY()
	TObjectPtr<AOutpostScene> Scene;

	UPROPERTY()
	TObjectPtr<AOutpostEvents> Events;

	UPROPERTY()
	TObjectPtr<AOutpostLift> Lift;

	TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>> GrayboxZoneMeshes;
	TArray<TObjectPtr<UPointLightComponent>> GrayboxLights;

	bool bUseGraybox = true;
	int32 BuiltBoxCount = 0;
};
