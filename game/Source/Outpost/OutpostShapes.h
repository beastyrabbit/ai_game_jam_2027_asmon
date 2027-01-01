#pragma once

#include "CoreMinimal.h"

class AActor;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

/** Trace channel for shots, defined in DefaultEngine.ini. */
#define OUTPOST_WEAPON_TRACE ECC_GameTraceChannel1

/** Builds stand-in models from the engine's basic shapes until real models exist. */
namespace OutpostShapes
{
	enum class EShape : uint8 { Cube, Sphere, Cylinder, Cone };

	/** Call only from constructors. Keeps the shapes and their material in the packaged game. */
	void RequireAssets();

	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, EShape Shape, const FVector& Location, const FVector& SizeCm, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);

	void SetColor(UPrimitiveComponent* Component, const FLinearColor& Color);

	/** True when the player has switched to calmer hit effects: no fluid, no torn off parts. */
	bool ReducedEffects();

	/** Throws short-lived pieces. Does nothing when hit effects are reduced. */
	void Splash(UWorld* World, const FVector& Location, const FVector& Direction, const FLinearColor& Color, int32 Count, float SizeCm);

	/** A streak from the muzzle to the impact. */
	void Tracer(UWorld* World, const FVector& From, const FVector& To);
}
