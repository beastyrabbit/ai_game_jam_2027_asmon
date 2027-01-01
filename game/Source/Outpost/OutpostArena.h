#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostArena.generated.h"

/** The first test room. Built from code on server and client alike, so it needs no map file. */
UCLASS(NotBlueprintable)
class AOutpostArena : public AActor
{
	GENERATED_BODY()

public:
	AOutpostArena();

	/** Half the length of a side in cm. */
	static constexpr float HalfSize = 3200.f;

private:
	virtual void BeginPlay() override;
	void Block(const FVector& Location, const FVector& Size, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);
};
