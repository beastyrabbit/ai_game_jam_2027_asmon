#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostAudio.generated.h"

/** Plays the 16 bit mono WAV files from Content/Sounds, so sounds need no imported assets yet. */
UCLASS()
class UOutpostAudio : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Plays at a place in the world, or directly in the ears when Location is null. */
	static void Play(const UObject* WorldContext, const FString& Name, const FVector* Location = nullptr, float Volume = 1.f, float PitchJitter = 0.04f);

private:
	struct FClip
	{
		TArray<uint8> Pcm;
		int32 SampleRate = 48000;
	};

	const FClip* Load(const FString& Name);

	TMap<FString, FClip> Clips;
};
