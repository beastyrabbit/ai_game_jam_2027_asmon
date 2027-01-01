#include "OutpostAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

const UOutpostAudio::FClip* UOutpostAudio::Load(const FString& Name)
{
	if (const FClip* Known = Clips.Find(Name))
	{
		return Known;
	}
	FClip Clip;
	TArray<uint8> File;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Sounds") / (Name + TEXT(".wav"));
	constexpr int32 HeaderSize = 44; // The files come from tools/make_sounds.py, which writes a plain header.
	if (FFileHelper::LoadFileToArray(File, *Path) && File.Num() > HeaderSize)
	{
		FMemory::Memcpy(&Clip.SampleRate, File.GetData() + 24, sizeof(int32));
		Clip.Pcm.Append(File.GetData() + HeaderSize, File.Num() - HeaderSize);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Sound missing: %s"), *Path);
	}
	return &Clips.Add(Name, MoveTemp(Clip));
}

void UOutpostAudio::Play(const UObject* WorldContext, const FString& Name, const FVector* Location, float Volume, float PitchJitter)
{
	UWorld* World = WorldContext->GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FClip* Clip = World->GetGameInstance()->GetSubsystem<UOutpostAudio>()->Load(Name);
	if (Clip->Pcm.IsEmpty())
	{
		return;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->SetSampleRate(Clip->SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->QueueAudio(Clip->Pcm.GetData(), Clip->Pcm.Num());

	const float Pitch = 1.f + FMath::FRandRange(-PitchJitter, PitchJitter);
	UAudioComponent* Audio = nullptr;
	if (Location)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>();
		Attenuation->Attenuation.FalloffDistance = 6000.f;
		Audio = UGameplayStatics::SpawnSoundAtLocation(World, Wave, *Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Attenuation);
	}
	else
	{
		Audio = UGameplayStatics::SpawnSound2D(World, Wave, Volume, Pitch);
	}
	if (Audio)
	{
		// Procedural waves never end on their own.
		const float Seconds = Clip->Pcm.Num() / (2.f * Clip->SampleRate) / Pitch + 0.1f;
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Audio, [Audio] { Audio->Stop(); }), Seconds, false);
	}
}
