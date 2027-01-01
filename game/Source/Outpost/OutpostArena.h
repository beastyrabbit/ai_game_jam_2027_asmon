#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostArena.generated.h"

class ANavMeshBoundsVolume;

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

private:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void Block(const FVector& Location, const FVector& Size, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);
	FBox ComputeNavigationBounds() const;
	void BuildNavigation(const FBox& WorldBounds);

	UPROPERTY()
	TObjectPtr<ANavMeshBoundsVolume> NavBounds;

	bool bUseGraybox = true;
	int32 BuiltBoxCount = 0;
};
