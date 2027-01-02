#include "OutpostAudio.h"

#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostMenu.h"
#include "OutpostSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "Stats/Stats.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarAudioSpatialCompare(
	TEXT("outpost.AudioSpatialCompare"),
	0,
	TEXT("0: keep original weapon audio untouched (default). 1: play room-tail comparison variants for weapon shots."));

static TAutoConsoleVariable<int32> CVarAudioVisualCues(
	TEXT("outpost.AudioVisualCues"),
	1,
	TEXT("1: show directional visual cues for important sounds in the HUD (accessibility for muted play)."));

static TAutoConsoleVariable<int32> CVarAudioMaxVoices(
	TEXT("outpost.AudioMaxVoices"),
	0,
	TEXT("Overrides max concurrent audio voices from sounds.json when > 0."));

static TAutoConsoleVariable<int32> CVarAudioMaxShots(
	TEXT("outpost.AudioMaxShots"),
	0,
	TEXT("Overrides max concurrent weapon-shot voices from sounds.json when > 0 (own shots are never cut)."));

static TAutoConsoleVariable<int32> CVarAudioShotRoomTail(
	TEXT("outpost.AudioShotRoomTail"),
	1,
	TEXT("1 (default): layer subtle existing room-tail WAVs on indoor/cave own shots; 0: dry own shots only."));

namespace
{
	constexpr int32 MaxSimultaneousVisualCues = 5;

	bool ParsePcmWavBytes(const TArray<uint8>& FileBytes, int32& OutSampleRate, TArray<uint8>& OutPcm)
	{
		OutSampleRate = 22050;
		OutPcm.Reset();
		if (FileBytes.Num() < 44)
		{
			return false;
		}
		if (FMemory::Memcmp(FileBytes.GetData(), "RIFF", 4) != 0
			|| FMemory::Memcmp(FileBytes.GetData() + 8, "WAVE", 4) != 0)
		{
			return false;
		}

		bool bFoundFmt = false;
		bool bFoundData = false;
		int32 Offset = 12;
		while (Offset + 8 <= FileBytes.Num())
		{
			const uint8* Chunk = FileBytes.GetData() + Offset;
			uint32 ChunkSize = 0;
			FMemory::Memcpy(&ChunkSize, Chunk + 4, sizeof(uint32));
			const int32 DataOffset = Offset + 8;
			const int32 SafeEnd = FMath::Min(FileBytes.Num(), DataOffset + static_cast<int32>(ChunkSize));

			if (FMemory::Memcmp(Chunk, "fmt ", 4) == 0 && SafeEnd - DataOffset >= 16)
			{
				FMemory::Memcpy(&OutSampleRate, FileBytes.GetData() + DataOffset + 4, sizeof(int32));
				bFoundFmt = OutSampleRate > 0;
			}
			else if (FMemory::Memcmp(Chunk, "data", 4) == 0 && SafeEnd > DataOffset)
			{
				OutPcm.Append(FileBytes.GetData() + DataOffset, SafeEnd - DataOffset);
				bFoundData = !OutPcm.IsEmpty();
			}

			const int32 PaddedSize = static_cast<int32>((ChunkSize + 1u) & ~1u);
			Offset = DataOffset + PaddedSize;
		}
		return bFoundFmt && bFoundData;
	}
}

// ---------------------------------------------------------------------------
// OutpostAudioRules (pure, unit-testable)
// ---------------------------------------------------------------------------

namespace OutpostAudioRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostAudioConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read audio config '%s'"), *FilePath); }
			return false;
		}
		FOutpostAudioConfig Parsed;
		FText Reason;
		// StrictMode must be false so optional per-cue fields (e.g. spatialCompareFiles, only set on rifle/pistol)
		// do not cause FJsonObjectConverter to reject the entire sounds.json catalog.
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid sounds.json: %s"), *Reason.ToString()); }
			return false;
		}
		if (Parsed.Cues.IsEmpty())
		{
			if (OutError) { *OutError = TEXT("Invalid sounds.json: cues array is empty"); }
			return false;
		}
		for (const FOutpostSoundCueConfig& Cue : Parsed.Cues)
		{
			if (Cue.Id.IsEmpty() || Cue.Files.IsEmpty())
			{
				if (OutError) { *OutError = FString::Printf(TEXT("Invalid sounds.json: cue '%s' is missing id or files"), *Cue.Id); }
				return false;
			}
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	EOutpostAudioBus ParseBus(const FString& BusName)
	{
		if (BusName.Equals(TEXT("voices"), ESearchCase::IgnoreCase) || BusName.Equals(TEXT("voice"), ESearchCase::IgnoreCase))
		{
			return EOutpostAudioBus::Voices;
		}
		if (BusName.Equals(TEXT("music"), ESearchCase::IgnoreCase) || BusName.Equals(TEXT("ambience"), ESearchCase::IgnoreCase))
		{
			return EOutpostAudioBus::Music;
		}
		if (BusName.Equals(TEXT("ui"), ESearchCase::IgnoreCase))
		{
			return EOutpostAudioBus::Ui;
		}
		return EOutpostAudioBus::Sfx;
	}

	EOutpostVisualCueKind ParseCueKind(const FString& KindName)
	{
		if (KindName.Equals(TEXT("danger"), ESearchCase::IgnoreCase)) { return EOutpostVisualCueKind::Danger; }
		if (KindName.Equals(TEXT("world"), ESearchCase::IgnoreCase)) { return EOutpostVisualCueKind::World; }
		if (KindName.Equals(TEXT("status"), ESearchCase::IgnoreCase)) { return EOutpostVisualCueKind::Status; }
		return EOutpostVisualCueKind::None;
	}

	float ComputeBusGain(EOutpostAudioBus Bus, const FOutpostSettingsData& Settings)
	{
		const float Master = FMath::Clamp(static_cast<float>(Settings.MasterVolume) / 100.f, 0.f, 1.f);
		int32 BusPct = Settings.SfxVolume;
		switch (Bus)
		{
		case EOutpostAudioBus::Voices: BusPct = Settings.VoicesVolume; break;
		case EOutpostAudioBus::Music: BusPct = Settings.MusicVolume; break;
		case EOutpostAudioBus::Ui: BusPct = Settings.UiVolume; break;
		case EOutpostAudioBus::Sfx:
		default: BusPct = Settings.SfxVolume; break;
		}
		return Master * FMath::Clamp(static_cast<float>(BusPct) / 100.f, 0.f, 1.f);
	}

	int32 SelectVoiceToSteal(
		const TArray<FOutpostVoiceDescriptor>& ActiveVoices,
		int32 IncomingPriority,
		float IncomingDistanceCm,
		bool bIncomingNeverCut,
		int32 MaxVoices)
	{
		if (MaxVoices <= 0) { return INDEX_NONE; }
		if (ActiveVoices.Num() < MaxVoices) { return INDEX_NONE; }

		int32 BestVictimIdx = INDEX_NONE;
		for (int32 i = 0; i < ActiveVoices.Num(); ++i)
		{
			const FOutpostVoiceDescriptor& V = ActiveVoices[i];
			// Never cut protected voices (own weapon shots & ambient beds)
			if (V.bNeverCut)
			{
				continue;
			}
			const bool bCanBeat = bIncomingNeverCut
				|| (IncomingPriority > V.Priority)
				|| (IncomingPriority == V.Priority && IncomingDistanceCm + 150.f < V.DistanceCm);
			if (!bCanBeat)
			{
				continue;
			}

			if (BestVictimIdx == INDEX_NONE)
			{
				BestVictimIdx = i;
				continue;
			}
			const FOutpostVoiceDescriptor& Cur = ActiveVoices[BestVictimIdx];
			if (V.Priority < Cur.Priority
				|| (V.Priority == Cur.Priority && V.DistanceCm > Cur.DistanceCm + 1.f)
				|| (V.Priority == Cur.Priority && FMath::IsNearlyEqual(V.DistanceCm, Cur.DistanceCm, 1.f) && V.StartTimeSeconds < Cur.StartTimeSeconds))
			{
				BestVictimIdx = i;
			}
		}
		return BestVictimIdx;
	}

	FOutpostAudioOcclusionResult ComputeOcclusion(
		bool bWallBetween,
		float OcclusionVolumeMult,
		float OcclusionLowPassHz)
	{
		FOutpostAudioOcclusionResult R;
		if (bWallBetween)
		{
			R.VolumeMultiplier = FMath::Clamp(OcclusionVolumeMult, 0.1f, 1.f);
			R.bEnableLowPass = true;
			R.LowPassHz = FMath::Clamp(OcclusionLowPassHz, 300.f, 8000.f);
		}
		return R;
	}

	FName ResolveAmbientZoneForLocation(EOutpostMapLayer MapLayer, const FVector2f& PlayerXYCm, float PlayerZCm)
	{
		if (MapLayer == EOutpostMapLayer::Nest)
		{
			return FName(TEXT("nest"));
		}
		if (MapLayer == EOutpostMapLayer::Hall)
		{
			if (PlayerZCm < -350.f)
			{
				return FName(TEXT("lower"));
			}
			return FName(TEXT("hall"));
		}
		if (PlayerXYCm.Y < -11500.f || PlayerXYCm.Y > 8500.f)
		{
			return FName(TEXT("swamp"));
		}
		return FName(TEXT("courtyard"));
	}

	EOutpostAcousticSpace ResolveAcousticSpaceForLocation(EOutpostMapLayer MapLayer, const FVector2f& /*XYCm*/, float ZCm)
	{
		if (MapLayer == EOutpostMapLayer::Nest || ZCm < -200.f)
		{
			return EOutpostAcousticSpace::Cave;
		}
		if (MapLayer == EOutpostMapLayer::Hall)
		{
			return EOutpostAcousticSpace::Indoor;
		}
		return EOutpostAcousticSpace::Outdoor;
	}

	FOutpostShotAcousticProfile ComputeShotAcousticProfile(
		EOutpostShotSourceKind SourceKind,
		EOutpostAcousticSpace Space,
		float DistanceCm,
		float BaseFalloffCm,
		FName WeaponId)
	{
		FOutpostShotAcousticProfile P;
		const float SafeFalloff = BaseFalloffCm > 0.f ? BaseFalloffCm : 7000.f;

		// Preserve accepted 7f5a804 pitch 1.0 for assault_rifle and service_pistol; give other weapon classes distinct pitch character.
		float WeaponPitch = 1.f;
		const FString WepLower = WeaponId.ToString().ToLower();
		if (WepLower == TEXT("patience"))
		{
			WeaponPitch = 0.82f;
		}
		else if (WepLower == TEXT("schrotflinte"))
		{
			WeaponPitch = 0.88f;
		}
		else if (WepLower == TEXT("scharfschuetze"))
		{
			WeaponPitch = 0.78f;
		}
		else if (WepLower == TEXT("maschinenpistole"))
		{
			WeaponPitch = 1.12f;
		}

		if (SourceKind == EOutpostShotSourceKind::OwnPlayer)
		{
			P.bSpatialize3D = false;
			P.bNeverCut = true;
			P.Priority = 100;
			P.VolumeMultiplier = 1.f;
			P.PitchMultiplier = WeaponPitch;
			P.FalloffCm = SafeFalloff;
			P.DistanceLowPassHz = 20000.f;
			P.bUseRoomTailVariant = false; // Own shot keeps direct punch; indoor/cave reflection is added as a separate low-priority tail.
			if (Space == EOutpostAcousticSpace::Indoor)
			{
				P.bPlayIndoorTailLayer = true;
				P.RoomTailVolumeMultiplier = 0.24f;
				P.RoomTailPitchMultiplier = WeaponPitch * 0.98f;
			}
			else if (Space == EOutpostAcousticSpace::Cave)
			{
				P.bPlayIndoorTailLayer = true;
				P.RoomTailVolumeMultiplier = 0.34f;
				P.RoomTailPitchMultiplier = WeaponPitch * 0.92f;
			}
			return P;
		}

		P.bSpatialize3D = true;
		P.bNeverCut = false;
		switch (SourceKind)
		{
		case EOutpostShotSourceKind::OtherPlayer:
			P.Priority = 78;
			P.VolumeMultiplier = 0.85f;
			break;
		case EOutpostShotSourceKind::Enemy:
			P.Priority = 74;
			P.VolumeMultiplier = 0.92f;
			break;
		case EOutpostShotSourceKind::Companion:
		default:
			P.Priority = 64;
			P.VolumeMultiplier = 0.65f;
			break;
		}

		float SpaceLowPassCap = 20000.f;
		if (Space == EOutpostAcousticSpace::Indoor)
		{
			P.bUseRoomTailVariant = true;
			P.FalloffCm = SafeFalloff * 0.85f;
			P.VolumeMultiplier *= 1.08f;
			P.PitchMultiplier = WeaponPitch * 0.98f;
			SpaceLowPassCap = 7500.f;
		}
		else if (Space == EOutpostAcousticSpace::Cave)
		{
			P.bUseRoomTailVariant = true;
			P.FalloffCm = SafeFalloff * 0.90f;
			P.VolumeMultiplier *= 1.12f;
			P.PitchMultiplier = WeaponPitch * 0.93f;
			SpaceLowPassCap = 5800.f;
		}
		else
		{
			P.bUseRoomTailVariant = false;
			P.FalloffCm = SafeFalloff * 1.15f;
			P.PitchMultiplier = WeaponPitch;
		}

		// Distant shots lose crisp high frequencies naturally (from 1500 cm to FalloffCm -> down to 2200 Hz).
		const float SafeDist = FMath::Max(0.f, DistanceCm);
		const float DistAlpha = FMath::Clamp((SafeDist - 1500.f) / FMath::Max(1000.f, P.FalloffCm - 1500.f), 0.f, 1.f);
		const float DistLowPass = FMath::Lerp(20000.f, 2200.f, DistAlpha);
		P.DistanceLowPassHz = FMath::Min(SpaceLowPassCap, DistLowPass);
		return P;
	}

	int32 SelectShotVoiceToSteal(
		const TArray<FOutpostVoiceDescriptor>& ActiveVoices,
		int32 IncomingPriority,
		float IncomingDistanceCm,
		bool bIncomingNeverCut,
		int32 MaxSimultaneousShots)
	{
		if (MaxSimultaneousShots <= 0)
		{
			return INDEX_NONE;
		}
		int32 ActiveShotCount = 0;
		for (const FOutpostVoiceDescriptor& V : ActiveVoices)
		{
			if (V.bIsShotVoice)
			{
				++ActiveShotCount;
			}
		}
		if (ActiveShotCount < MaxSimultaneousShots)
		{
			return INDEX_NONE;
		}

		int32 BestVictimIdx = INDEX_NONE;
		for (int32 i = 0; i < ActiveVoices.Num(); ++i)
		{
			const FOutpostVoiceDescriptor& V = ActiveVoices[i];
			if (!V.bIsShotVoice || V.bNeverCut)
			{
				continue;
			}
			const bool bCanBeat = bIncomingNeverCut
				|| V.Priority < IncomingPriority
				|| (V.Priority == IncomingPriority && V.DistanceCm > IncomingDistanceCm + 50.f);
			if (!bCanBeat)
			{
				continue;
			}
			if (BestVictimIdx == INDEX_NONE)
			{
				BestVictimIdx = i;
				continue;
			}
			const FOutpostVoiceDescriptor& Cur = ActiveVoices[BestVictimIdx];
			if (V.Priority < Cur.Priority
				|| (V.Priority == Cur.Priority && V.DistanceCm > Cur.DistanceCm + 1.f)
				|| (V.Priority == Cur.Priority && FMath::IsNearlyEqual(V.DistanceCm, Cur.DistanceCm, 1.f) && V.StartTimeSeconds < Cur.StartTimeSeconds))
			{
				BestVictimIdx = i;
			}
		}
		return BestVictimIdx;
	}

	FName AmbientCueForZone(FName ZoneId)
	{
		if (ZoneId == FName(TEXT("swamp"))) { return FName(TEXT("amb_swamp")); }
		if (ZoneId == FName(TEXT("hall"))) { return FName(TEXT("amb_hall")); }
		if (ZoneId == FName(TEXT("lower"))) { return FName(TEXT("amb_lower")); }
		if (ZoneId == FName(TEXT("nest"))) { return FName(TEXT("amb_nest")); }
		return FName(TEXT("amb_courtyard"));
	}

	FName EnemyTelegraphCueForId(FName EnemyId)
	{
		const FString Lower = EnemyId.ToString().ToLower();
		if (Lower.Contains(TEXT("spitter")) || Lower.Contains(TEXT("caustic"))) { return FName(TEXT("enemy_spitter_windup")); }
		if (Lower.Contains(TEXT("shooter"))) { return FName(TEXT("enemy_shooter_windup")); }
		if (Lower.Contains(TEXT("shepherd"))) { return FName(TEXT("enemy_shepherd_revive")); }
		if (Lower.Contains(TEXT("old"))) { return FName(TEXT("enemy_old_windup")); }
		return FName(TEXT("enemy_runner_windup"));
	}

	FName AttackTelegraphCueForId(FName AttackDefId)
	{
		const FString Lower = AttackDefId.ToString().ToLower();
		if (Lower.Contains(TEXT("shooter")) || Lower.Contains(TEXT("rifle"))) { return FName(TEXT("enemy_shooter_windup")); }
		if (Lower.Contains(TEXT("spitter")) || Lower.Contains(TEXT("caustic")) || Lower.Contains(TEXT("acid"))) { return FName(TEXT("enemy_spitter_windup")); }
		if (Lower.Contains(TEXT("shepherd")) || Lower.Contains(TEXT("staff"))) { return FName(TEXT("enemy_old_windup")); }
		return FName(TEXT("enemy_runner_windup"));
	}

	FName AttackImpactCueForId(FName AttackDefId)
	{
		const FString Lower = AttackDefId.ToString().ToLower();
		if (Lower.Contains(TEXT("shooter")) || Lower.Contains(TEXT("rifle"))) { return FName(TEXT("enemy_shooter_fire")); }
		if (Lower.Contains(TEXT("spitter")) || Lower.Contains(TEXT("caustic")) || Lower.Contains(TEXT("acid"))) { return FName(TEXT("enemy_spitter_spit")); }
		if (Lower.Contains(TEXT("shepherd")) || Lower.Contains(TEXT("staff"))) { return FName(TEXT("enemy_old_attack")); }
		return FName(TEXT("enemy_runner_attack"));
	}

	FName EnemyIdleCueForId(FName EnemyId)
	{
		const FString Lower = EnemyId.ToString().ToLower();
		if (Lower.Contains(TEXT("spitter")) || Lower.Contains(TEXT("caustic"))) { return FName(TEXT("enemy_spitter_idle")); }
		if (Lower.Contains(TEXT("shooter"))) { return FName(TEXT("enemy_shooter_idle")); }
		if (Lower.Contains(TEXT("shepherd"))) { return FName(TEXT("enemy_shepherd_idle")); }
		if (Lower.Contains(TEXT("old"))) { return FName(TEXT("enemy_old_idle")); }
		return FName(TEXT("enemy_runner_idle"));
	}

	float ComputeRelativeAngleDegrees(const FVector& ListenerLocation, float ListenerYawDegrees, const FVector& SourceLocation)
	{
		const FVector Delta = SourceLocation - ListenerLocation;
		if (Delta.SizeSquared2D() < 1e-4)
		{
			return 0.f;
		}
		const float SourceYawDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
		return FMath::UnwindDegrees(SourceYawDeg - ListenerYawDegrees);
	}

	int32 PickVariantIndex(int32 VariantCount, int32 LastVariantIndex, float UnitRandom01)
	{
		if (VariantCount <= 1) { return 0; }
		const float Clamped = FMath::Clamp(UnitRandom01, 0.f, 0.99999f);
		int32 Pick = FMath::FloorToInt(Clamped * static_cast<float>(VariantCount));
		if (Pick == LastVariantIndex)
		{
			Pick = (Pick + 1) % VariantCount;
		}
		return Pick;
	}
}

// ---------------------------------------------------------------------------
// UOutpostAudio
// ---------------------------------------------------------------------------

UOutpostAudio* UOutpostAudio::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostAudio>() : nullptr;
}

void UOutpostAudio::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSettings>();
	LoadCatalog();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
		{
			SettingsChangedHandle = Settings->OnSettingsChanged.AddUObject(this, &UOutpostAudio::RefreshActiveVoiceVolumes);
		}
	}
	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostAudio::OnWorldBeginTearDown);
}

void UOutpostAudio::Deinitialize()
{
	StopAllAmbientChannels();
	for (FActiveVoice& V : ActiveVoices)
	{
		if (UAudioComponent* Comp = V.Component.Get())
		{
			Comp->Stop();
		}
	}
	ActiveVoices.Reset();
	VisualCues.Reset();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (SettingsChangedHandle.IsValid())
		{
			if (UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
			{
				Settings->OnSettingsChanged.Remove(SettingsChangedHandle);
			}
			SettingsChangedHandle.Reset();
		}
	}
	if (WorldTearDownHandle.IsValid())
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
		WorldTearDownHandle.Reset();
	}
	Clips.Reset();
	Super::Deinitialize();
}

void UOutpostAudio::LoadCatalog()
{
	CueIdToIndex.Reset();
	FString Err;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/sounds.json");
	if (!OutpostAudioRules::LoadConfigFromFile(Path, Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost audio: %s (using direct WAV fallback)"), *Err);
		return;
	}
	for (int32 i = 0; i < Config.Cues.Num(); ++i)
	{
		if (!Config.Cues[i].Id.IsEmpty())
		{
			CueIdToIndex.Add(FName(*Config.Cues[i].Id), i);
		}
	}
}

const FOutpostSoundCueConfig* UOutpostAudio::FindCueConfig(FName CueId) const
{
	if (const int32* Idx = CueIdToIndex.Find(CueId))
	{
		return Config.Cues.IsValidIndex(*Idx) ? &Config.Cues[*Idx] : nullptr;
	}
	return nullptr;
}

const UOutpostAudio::FClip* UOutpostAudio::LoadWavFile(const FString& RelativeWavPath)
{
	FString Normalized = RelativeWavPath;
	if (!Normalized.EndsWith(TEXT(".wav"), ESearchCase::IgnoreCase))
	{
		Normalized += TEXT(".wav");
	}
	if (const FClip* Known = Clips.Find(Normalized))
	{
		return Known->bValid ? Known : nullptr;
	}

	FClip Clip;
	TArray<uint8> File;
	const FString FullPath = FPaths::ProjectContentDir() / TEXT("Sounds") / Normalized;
	if (FFileHelper::LoadFileToArray(File, *FullPath) && ParsePcmWavBytes(File, Clip.SampleRate, Clip.Pcm))
	{
		Clip.bValid = true;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost audio: missing or invalid WAV '%s'"), *FullPath);
	}
	const FClip& Stored = Clips.Add(Normalized, MoveTemp(Clip));
	return Stored.bValid ? &Stored : nullptr;
}

float UOutpostAudio::ResolveBusGain(EOutpostAudioBus Bus) const
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (const UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
		{
			return OutpostAudioRules::ComputeBusGain(Bus, Settings->GetData());
		}
	}
	// Fallback to console variables when settings subsystem is unavailable (e.g. minimal test world)
	float Gain = 0.8f;
	const TCHAR* CVarName = TEXT("outpost.VolumeSfx");
	switch (Bus)
	{
	case EOutpostAudioBus::Voices: CVarName = TEXT("outpost.VolumeVoices"); break;
	case EOutpostAudioBus::Music: CVarName = TEXT("outpost.VolumeMusic"); break;
	case EOutpostAudioBus::Ui: CVarName = TEXT("outpost.VolumeUi"); break;
	case EOutpostAudioBus::Sfx:
	default: CVarName = TEXT("outpost.VolumeSfx"); break;
	}
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(CVarName))
	{
		Gain = FMath::Clamp(Var->GetFloat(), 0.f, 1.f);
	}
	if (IConsoleVariable* MasterVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.VolumeMaster")))
	{
		Gain *= FMath::Clamp(MasterVar->GetFloat(), 0.f, 1.f);
	}
	return Gain;
}

bool UOutpostAudio::GetListenerTransform(UWorld* World, FVector& OutLocation, float& OutYawDegrees) const
{
	if (!World) { return false; }
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			OutLocation = Pawn->GetActorLocation() + FVector(0.f, 0.f, 60.f);
			OutYawDegrees = PC->GetControlRotation().Yaw;
			return true;
		}
		FVector CamLoc;
		FRotator CamRot;
		PC->GetPlayerViewPoint(CamLoc, CamRot);
		OutLocation = CamLoc;
		OutYawDegrees = CamRot.Yaw;
		return true;
	}
	return false;
}

bool UOutpostAudio::CheckWallOcclusion(UWorld* World, const FVector& ListenerLoc, const FVector& SourceLoc) const
{
	if (!World) { return false; }
	if (FVector::DistSquared(ListenerLoc, SourceLoc) < FMath::Square(160.f))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostAudioOcclusion), false);
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Params.AddIgnoredActor(Pawn);
		}
	}
	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, ListenerLoc, SourceLoc, ECC_Visibility, Params);
	if (!bBlocked) { return false; }
	return FVector::DistSquared(Hit.ImpactPoint, SourceLoc) > FMath::Square(120.f);
}

void UOutpostAudio::CleanupFinishedVoices(double Now)
{
	for (int32 i = ActiveVoices.Num() - 1; i >= 0; --i)
	{
		UAudioComponent* Comp = ActiveVoices[i].Component.Get();
		if (!Comp || !Comp->IsPlaying() || Now >= ActiveVoices[i].EndTimeSeconds)
		{
			ActiveVoices.RemoveAtSwap(i);
		}
	}
}

void UOutpostAudio::RegisterVisualCue(UWorld* World, const FOutpostSoundCueConfig& Cue, const FVector* Location)
{
	if (CVarAudioVisualCues.GetValueOnGameThread() == 0)
	{
		return;
	}
	const EOutpostVisualCueKind Kind = OutpostAudioRules::ParseCueKind(Cue.CueKind);
	if (Kind == EOutpostVisualCueKind::None || Cue.CueLabelEn.IsEmpty())
	{
		return;
	}

	const FName CueId(*Cue.Id);
	bool bHasDir = false;
	float AngleDeg = 0.f;
	if (Location)
	{
		FVector ListenerLoc;
		float ListenerYaw = 0.f;
		if (GetListenerTransform(World, ListenerLoc, ListenerYaw))
		{
			bHasDir = true;
			AngleDeg = OutpostAudioRules::ComputeRelativeAngleDegrees(ListenerLoc, ListenerYaw, *Location);
		}
	}

	const float Duration = FMath::Max(0.8f, Config.VisualCueDurationSeconds);
	for (FOutpostAudioVisualCue& Existing : VisualCues)
	{
		if (Existing.CueId == CueId)
		{
			Existing.bHasDirection = bHasDir;
			Existing.RelativeAngleDegrees = AngleDeg;
			Existing.RemainingSeconds = Duration;
			Existing.TotalSeconds = Duration;
			return;
		}
	}

	if (VisualCues.Num() >= MaxSimultaneousVisualCues)
	{
		VisualCues.RemoveAt(0);
	}
	FOutpostAudioVisualCue NewCue;
	NewCue.CueId = CueId;
	NewCue.Kind = Kind;
	NewCue.LabelEn = Cue.CueLabelEn;
	NewCue.LabelDe = Cue.CueLabelDe.IsEmpty() ? Cue.CueLabelEn : Cue.CueLabelDe;
	NewCue.bHasDirection = bHasDir;
	NewCue.RelativeAngleDegrees = AngleDeg;
	NewCue.RemainingSeconds = Duration;
	NewCue.TotalSeconds = Duration;
	VisualCues.Add(MoveTemp(NewCue));
}

void UOutpostAudio::PlayInternal(
	UWorld* World,
	const FString& NameOrCue,
	const FVector* Location,
	float VolumeScale,
	float PitchJitterOverride,
	bool bUseOverrideJitter,
	bool bForceOwnShot,
	bool bIsShotVoice,
	bool bForceRoomTailVariant,
	float PitchScaleMultiplier,
	float OverrideFalloffCm,
	float ExtraLowPassHz,
	int32 OverridePriority)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer || NameOrCue.IsEmpty())
	{
		return;
	}

	const FName CueId(*NameOrCue);
	const FOutpostSoundCueConfig* CueCfg = FindCueConfig(CueId);

	EOutpostAudioBus Bus = EOutpostAudioBus::Sfx;
	int32 Priority = OverridePriority >= 0 ? OverridePriority : 55;
	bool bNeverCut = bForceOwnShot;
	float CueBaseVol = 1.f;
	float VolJitter = 0.03f;
	float PitchJitter = bUseOverrideJitter ? PitchJitterOverride : 0.04f;
	int32 MaxPerCue = 4;
	float FalloffCm = OverrideFalloffCm > 0.f ? OverrideFalloffCm : 5500.f;
	bool bAllowOcclusion = (Location != nullptr);
	FString SelectedWavPath = NameOrCue;

	if (CueCfg)
	{
		Bus = OutpostAudioRules::ParseBus(CueCfg->Bus);
		Priority = OverridePriority >= 0 ? OverridePriority : CueCfg->Priority;
		const bool bIsOwnWeaponShot = bForceOwnShot || (CueCfg->NeverCut && Location == nullptr);
		bNeverCut = bIsOwnWeaponShot;
		if (OverridePriority < 0 && CueCfg->NeverCut && Location != nullptr && !bForceOwnShot)
		{
			Priority = FMath::Min(Priority, 75);
		}
		CueBaseVol = CueCfg->Volume;
		VolJitter = CueCfg->VolumeJitter;
		PitchJitter = bUseOverrideJitter ? PitchJitterOverride : CueCfg->PitchJitter;
		MaxPerCue = FMath::Max(1, CueCfg->MaxInstances);
		if (OverrideFalloffCm > 0.f)
		{
			FalloffCm = OverrideFalloffCm;
		}
		else
		{
			FalloffCm = CueCfg->FalloffCm > 0.f ? CueCfg->FalloffCm : 5500.f;
		}
		bAllowOcclusion = CueCfg->AllowOcclusion && (Location != nullptr);

		const bool bUseSpatialCompare = (bForceRoomTailVariant || CVarAudioSpatialCompare.GetValueOnGameThread() != 0)
			&& !CueCfg->SpatialCompareFiles.IsEmpty();
		const TArray<FString>& FilePool = bUseSpatialCompare ? CueCfg->SpatialCompareFiles : CueCfg->Files;
		if (!FilePool.IsEmpty())
		{
			const int32 LastIdx = LastVariantByCue.Contains(CueId) ? LastVariantByCue[CueId] : INDEX_NONE;
			const int32 PickIdx = OutpostAudioRules::PickVariantIndex(FilePool.Num(), LastIdx, FMath::FRand());
			LastVariantByCue.Add(CueId, PickIdx);
			SelectedWavPath = FilePool[PickIdx];
		}

		// Register accessibility visual cue even when audio is muted!
		RegisterVisualCue(World, *CueCfg, Location);
	}
	else if (NameOrCue.StartsWith(TEXT("Dialog/"), ESearchCase::IgnoreCase))
	{
		Bus = EOutpostAudioBus::Voices;
		Priority = 95;
		bAllowOcclusion = false;
		VolJitter = 0.f;
		PitchJitter = 0.f;
	}

	const float BusGain = ResolveBusGain(Bus);
	if (BusGain <= 0.001f)
	{
		return;
	}

	const FClip* Clip = LoadWavFile(SelectedWavPath);
	if (!Clip || Clip->Pcm.IsEmpty())
	{
		return;
	}

	FVector ListenerLoc = FVector::ZeroVector;
	float ListenerYaw = 0.f;
	const bool bHasListener = GetListenerTransform(World, ListenerLoc, ListenerYaw);
	const float DistCm = (Location && bHasListener) ? static_cast<float>(FVector::Dist(ListenerLoc, *Location)) : 0.f;
	if (Location && FalloffCm > 0.f && DistCm > FalloffCm * 1.15f)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	CleanupFinishedVoices(Now);

	int32 SameCueCount = 0;
	int32 WorstSameIdx = INDEX_NONE;
	for (int32 i = 0; i < ActiveVoices.Num(); ++i)
	{
		if (ActiveVoices[i].Desc.CueId == CueId)
		{
			++SameCueCount;
			if (!ActiveVoices[i].Desc.bNeverCut)
			{
				if (WorstSameIdx == INDEX_NONE || ActiveVoices[i].Desc.DistanceCm > ActiveVoices[WorstSameIdx].Desc.DistanceCm)
				{
					WorstSameIdx = i;
				}
			}
		}
	}
	if (SameCueCount >= MaxPerCue && !bNeverCut)
	{
		if (WorstSameIdx != INDEX_NONE && DistCm <= ActiveVoices[WorstSameIdx].Desc.DistanceCm + 50.f)
		{
			if (UAudioComponent* VictimComp = ActiveVoices[WorstSameIdx].Component.Get())
			{
				VictimComp->Stop();
			}
			ActiveVoices.RemoveAtSwap(WorstSameIdx);
		}
		else
		{
			return;
		}
	}

	// Dedicated U9 concurrent weapon-shot cap (never cuts protected own shots).
	if (bIsShotVoice)
	{
		const int32 OverrideShots = CVarAudioMaxShots.GetValueOnGameThread();
		const int32 MaxShots = OverrideShots > 0 ? OverrideShots : FMath::Max(2, Config.MaxSimultaneousShots);
		int32 ActiveShotCount = 0;
		for (const FActiveVoice& V : ActiveVoices)
		{
			if (V.Desc.bIsShotVoice)
			{
				++ActiveShotCount;
			}
		}
		if (ActiveShotCount >= MaxShots)
		{
			TArray<FOutpostVoiceDescriptor> Descs;
			Descs.Reserve(ActiveVoices.Num());
			for (const FActiveVoice& V : ActiveVoices) { Descs.Add(V.Desc); }
			const int32 ShotVictimIdx = OutpostAudioRules::SelectShotVoiceToSteal(Descs, Priority, DistCm, bNeverCut, MaxShots);
			if (ShotVictimIdx != INDEX_NONE)
			{
				if (UAudioComponent* VictimComp = ActiveVoices[ShotVictimIdx].Component.Get())
				{
					VictimComp->Stop();
				}
				ActiveVoices.RemoveAtSwap(ShotVictimIdx);
			}
			else if (!bNeverCut)
			{
				return;
			}
		}
	}

	const int32 OverrideMax = CVarAudioMaxVoices.GetValueOnGameThread();
	const int32 MaxVoices = OverrideMax > 0 ? OverrideMax : FMath::Max(4, Config.MaxTotalVoices);
	if (ActiveVoices.Num() >= MaxVoices)
	{
		TArray<FOutpostVoiceDescriptor> Descs;
		Descs.Reserve(ActiveVoices.Num());
		for (const FActiveVoice& V : ActiveVoices) { Descs.Add(V.Desc); }
		const int32 VictimIdx = OutpostAudioRules::SelectVoiceToSteal(Descs, Priority, DistCm, bNeverCut, MaxVoices);
		if (VictimIdx != INDEX_NONE)
		{
			if (UAudioComponent* VictimComp = ActiveVoices[VictimIdx].Component.Get())
			{
				VictimComp->Stop();
			}
			ActiveVoices.RemoveAtSwap(VictimIdx);
		}
		else if (!bNeverCut)
		{
			return;
		}
	}

	FOutpostAudioOcclusionResult Occ;
	if (Location && bAllowOcclusion && bHasListener)
	{
		const bool bBlocked = CheckWallOcclusion(World, ListenerLoc, *Location);
		Occ = OutpostAudioRules::ComputeOcclusion(bBlocked, Config.OcclusionVolumeMultiplier, Config.OcclusionLowPassHz);
	}

	const float RandVol = VolJitter > 0.f ? FMath::FRandRange(1.f - VolJitter, 1.f + VolJitter) : 1.f;
	const float BaseVolume = FMath::Max(0.001f, VolumeScale * CueBaseVol * RandVol);
	const float FinalVolume = BaseVolume * BusGain * Occ.VolumeMultiplier;
	const float Pitch = FMath::Clamp(PitchScaleMultiplier * (1.f + FMath::FRandRange(-PitchJitter, PitchJitter)), 0.5f, 2.0f);

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->SetSampleRate(Clip->SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->QueueAudio(Clip->Pcm.GetData(), Clip->Pcm.Num());

	UAudioComponent* Audio = nullptr;
	if (Location)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>();
		Attenuation->Attenuation.bAttenuate = true;
		Attenuation->Attenuation.bSpatialize = true;
		Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Attenuation->Attenuation.FalloffDistance = FalloffCm;
		Audio = UGameplayStatics::SpawnSoundAtLocation(World, Wave, *Location, FRotator::ZeroRotator, FinalVolume, Pitch, 0.f, Attenuation);
	}
	else
	{
		Audio = UGameplayStatics::SpawnSound2D(World, Wave, FinalVolume, Pitch);
	}

	if (Audio)
	{
		const float EffectiveLowPassHz = FMath::Min(Occ.bEnableLowPass ? Occ.LowPassHz : 20000.f, ExtraLowPassHz);
		if (EffectiveLowPassHz < 19500.f)
		{
			Audio->SetLowPassFilterEnabled(true);
			Audio->SetLowPassFilterFrequency(FMath::Clamp(EffectiveLowPassHz, 300.f, 19500.f));
		}
		const float Seconds = (static_cast<float>(Clip->Pcm.Num()) / (2.f * static_cast<float>(FMath::Max(1, Clip->SampleRate)))) / Pitch + 0.1f;

		FActiveVoice Voice;
		Voice.Desc.CueId = CueId;
		Voice.Desc.Priority = Priority;
		Voice.Desc.bNeverCut = bNeverCut;
		Voice.Desc.bIsShotVoice = bIsShotVoice;
		Voice.Desc.DistanceCm = DistCm;
		Voice.Desc.StartTimeSeconds = Now;
		Voice.Bus = Bus;
		Voice.BaseVolume = BaseVolume;
		Voice.OcclusionMult = Occ.VolumeMultiplier;
		Voice.EndTimeSeconds = Now + Seconds;
		Voice.Component = Audio;
		ActiveVoices.Add(MoveTemp(Voice));

		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Audio, [Audio] { Audio->Stop(); }), Seconds, false);
	}
}

EOutpostAcousticSpace UOutpostAudio::ResolveWorldAcousticSpace(UWorld* World, const FVector& Location) const
{
	if (!World)
	{
		return EOutpostAcousticSpace::Outdoor;
	}
	EOutpostMapLayer Layer = EOutpostMapLayer::Outside;
	FName FloorZone = NAME_None;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostAudioSpaceTrace), false);
	if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 60.f), Location - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, Params)
		&& Hit.Component.IsValid())
	{
		FloorZone = OutpostGraybox::FindComponentZone(Hit.Component.Get());
		if (!FloorZone.IsNone())
		{
			const FString ZoneStr = FloorZone.ToString();
			if (ZoneStr.StartsWith(TEXT("nest"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("schacht"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("schleuse"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("hoehle"), ESearchCase::IgnoreCase)
				|| Location.Z < -200.f)
			{
				Layer = EOutpostMapLayer::Nest;
			}
			else if (ZoneStr.StartsWith(TEXT("raum"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("halle"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("galerie"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("porter"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("rueckweg"), ESearchCase::IgnoreCase)
				|| ZoneStr.Contains(TEXT("aufgang"), ESearchCase::IgnoreCase))
			{
				Layer = EOutpostMapLayer::Hall;
			}
			else
			{
				Layer = EOutpostMapLayer::Outside;
			}
		}
	}
	if (FloorZone.IsNone())
	{
		if (Location.Z < -200.f)
		{
			Layer = EOutpostMapLayer::Nest;
		}
		else if (CurrentAmbientZone == FName(TEXT("hall")) || CurrentAmbientZone == FName(TEXT("lower")))
		{
			Layer = EOutpostMapLayer::Hall;
		}
		else if (CurrentAmbientZone == FName(TEXT("nest")))
		{
			Layer = EOutpostMapLayer::Nest;
		}
	}
	return OutpostAudioRules::ResolveAcousticSpaceForLocation(
		Layer,
		FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y)),
		static_cast<float>(Location.Z));
}

void UOutpostAudio::PlayWeaponShot(
	const UObject* WorldContext,
	const FString& SoundCueName,
	FName WeaponId,
	EOutpostShotSourceKind SourceKind,
	const FVector* Location,
	float VolumeScale)
{
	if (!WorldContext || SoundCueName.IsEmpty())
	{
		return;
	}
	UWorld* World = WorldContext->GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UOutpostAudio* Sub = Get(WorldContext);
	if (!Sub)
	{
		return;
	}

	FVector ListenerLoc = FVector::ZeroVector;
	float ListenerYaw = 0.f;
	const bool bHasListener = Sub->GetListenerTransform(World, ListenerLoc, ListenerYaw);
	const FVector RefLocation = Location ? *Location : ListenerLoc;
	const float DistCm = (Location && bHasListener) ? static_cast<float>(FVector::Dist(ListenerLoc, *Location)) : 0.f;

	const FOutpostSoundCueConfig* CueCfg = Sub->FindCueConfig(FName(*SoundCueName));
	const float BaseFalloffCm = (CueCfg && CueCfg->FalloffCm > 0.f) ? CueCfg->FalloffCm : 7000.f;
	const EOutpostAcousticSpace Space = Sub->ResolveWorldAcousticSpace(World, RefLocation);
	const FOutpostShotAcousticProfile Profile = OutpostAudioRules::ComputeShotAcousticProfile(
		SourceKind, Space, DistCm, BaseFalloffCm, WeaponId);

	const FVector* EffectiveLocation = Profile.bSpatialize3D ? Location : nullptr;
	Sub->PlayInternal(
		World,
		SoundCueName,
		EffectiveLocation,
		VolumeScale * Profile.VolumeMultiplier,
		0.03f,
		true,
		Profile.bNeverCut,
		true,
		Profile.bUseRoomTailVariant,
		Profile.PitchMultiplier,
		Profile.FalloffCm,
		Profile.DistanceLowPassHz,
		Profile.Priority);

	// For own shots fired indoors or in the underground cave, layer a subtle existing T1 room-tail WAV without ever cutting the direct shot.
	if (Profile.bPlayIndoorTailLayer
		&& CVarAudioShotRoomTail.GetValueOnGameThread() != 0
		&& CueCfg && !CueCfg->SpatialCompareFiles.IsEmpty())
	{
		Sub->PlayInternal(
			World,
			SoundCueName,
			nullptr,
			VolumeScale * Profile.RoomTailVolumeMultiplier,
			0.03f,
			true,
			false,
			false,
			true,
			Profile.RoomTailPitchMultiplier,
			-1.f,
			Space == EOutpostAcousticSpace::Cave ? 5200.f : 8000.f,
			40);
	}
}

void UOutpostAudio::Play(const UObject* WorldContext, const FString& Name, const FVector* Location, float Volume, float PitchJitter)
{
	if (!WorldContext) { return; }
	UWorld* World = WorldContext->GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	if (UOutpostAudio* Sub = Get(WorldContext))
	{
		Sub->PlayInternal(World, Name, Location, Volume, PitchJitter, true, false);
	}
}

void UOutpostAudio::PlayCue(const UObject* WorldContext, FName CueId, const FVector* Location, float VolumeScale, bool bIsOwnShot)
{
	if (!WorldContext || CueId.IsNone()) { return; }
	UWorld* World = WorldContext->GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	if (UOutpostAudio* Sub = Get(WorldContext))
	{
		Sub->PlayInternal(World, CueId.ToString(), Location, VolumeScale, 0.f, false, bIsOwnShot);
	}
}

void UOutpostAudio::PlayUi(const UObject* WorldContext, FName CueId, float VolumeScale)
{
	PlayCue(WorldContext, CueId, nullptr, VolumeScale, false);
}

void UOutpostAudio::PlayEnemyTelegraph(const UObject* WorldContext, FName EnemyId, const FVector& Location)
{
	PlayCue(WorldContext, OutpostAudioRules::EnemyTelegraphCueForId(EnemyId), &Location, 1.f, false);
}

void UOutpostAudio::PlayAttackTelegraph(const UObject* WorldContext, FName AttackDefId, const FVector& Location)
{
	PlayCue(WorldContext, OutpostAudioRules::AttackTelegraphCueForId(AttackDefId), &Location, 1.f, false);
}

void UOutpostAudio::PlayAttackImpact(const UObject* WorldContext, FName AttackDefId, const FVector& Location)
{
	PlayCue(WorldContext, OutpostAudioRules::AttackImpactCueForId(AttackDefId), &Location, 0.95f, false);
}

void UOutpostAudio::PlayHitFeedback(const UObject* WorldContext, EOutpostHitSurface Surface, bool bKill, const FVector* Location)
{
	FName Cue = FName(TEXT("hit_flesh"));
	switch (Surface)
	{
	case EOutpostHitSurface::Armor: Cue = FName(TEXT("hit_armor")); break;
	case EOutpostHitSurface::Weakspot: Cue = FName(TEXT("hit_weakspot")); break;
	case EOutpostHitSurface::Flesh:
	default: Cue = FName(TEXT("hit_flesh")); break;
	}
	PlayCue(WorldContext, Cue, Location, 0.9f, false);
	if (bKill)
	{
		PlayCue(WorldContext, FName(TEXT("hit_kill")), nullptr, 0.95f, false);
	}
}

void UOutpostAudio::PlayReloadStep(const UObject* WorldContext, int32 StepIndex)
{
	const FName Cue = (StepIndex <= 0)
		? FName(TEXT("reload_out"))
		: (StepIndex == 1 ? FName(TEXT("reload_in")) : FName(TEXT("reload_bolt")));
	PlayCue(WorldContext, Cue, nullptr, 0.9f, false);
}

void UOutpostAudio::PlayPlayerHurtFromDirection(const UObject* WorldContext, const FVector& AttackerLocation)
{
	PlayCue(WorldContext, FName(TEXT("player_hurt")), &AttackerLocation, 1.f, false);
}

void UOutpostAudio::SetAmbientZone(const UObject* WorldContext, FName ZoneId)
{
	if (UOutpostAudio* Sub = Get(WorldContext))
	{
		Sub->bManualAmbientZone = !ZoneId.IsNone();
		if (!ZoneId.IsNone())
		{
			Sub->CurrentAmbientZone = ZoneId;
		}
	}
}

void UOutpostAudio::GetActiveVisualCues(const UObject* WorldContext, TArray<FOutpostAudioVisualCue>& OutCues)
{
	OutCues.Reset();
	if (CVarAudioVisualCues.GetValueOnGameThread() == 0)
	{
		return;
	}
	if (const UOutpostAudio* Sub = Get(WorldContext))
	{
		OutCues = Sub->VisualCues;
	}
}

void UOutpostAudio::RefreshActiveVoiceVolumes()
{
	for (const FActiveVoice& V : ActiveVoices)
	{
		if (UAudioComponent* Comp = V.Component.Get(); Comp && Comp->IsPlaying())
		{
			Comp->SetVolumeMultiplier(V.BaseVolume * ResolveBusGain(V.Bus) * V.OcclusionMult);
		}
	}
	const float AmbGain = ResolveBusGain(EOutpostAudioBus::Music);
	for (int32 i = 0; i < 2; ++i)
	{
		if (UAudioComponent* Comp = AmbientChannels[i].Component.Get(); Comp && Comp->IsPlaying())
		{
			Comp->SetVolumeMultiplier(FMath::Max(0.0001f, AmbientChannels[i].Weight * AmbientChannels[i].BaseVolume * AmbGain));
		}
	}
}

void UOutpostAudio::StopAllAmbientChannels()
{
	for (int32 i = 0; i < 2; ++i)
	{
		if (UAudioComponent* Comp = AmbientChannels[i].Component.Get())
		{
			Comp->Stop();
		}
		AmbientChannels[i] = FAmbientChannel();
	}
	CurrentAmbientZone = NAME_None;
	bManualAmbientZone = false;
}

void UOutpostAudio::OnWorldBeginTearDown(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	StopAllAmbientChannels();
	for (FActiveVoice& V : ActiveVoices)
	{
		if (UAudioComponent* Comp = V.Component.Get())
		{
			Comp->Stop();
		}
	}
	ActiveVoices.Reset();
	VisualCues.Reset();
	LowHealthTimer = 0.f;
	ClockTickTimer = 0.f;
	WorldPropTimer = 0.f;
}

void UOutpostAudio::TickAmbientCrossfade(UWorld* World, float DeltaTime)
{
	if (!World || !World->IsGameWorld()) { return; }

	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	const bool bInMainMenu = Menu && Menu->GetScreen() == EOutpostMenuScreen::MainMenu;

	FName TargetZone = CurrentAmbientZone;
	if (!bManualAmbientZone && !bInMainMenu)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (const AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
			{
				const FOutpostHudSnapshot& Snap = Hud->GetSnapshot();
				if (Snap.bValid)
				{
					const APawn* Pawn = PC->GetPawn();
					const float PlayerZ = Pawn ? static_cast<float>(Pawn->GetActorLocation().Z) : 0.f;
					TargetZone = OutpostAudioRules::ResolveAmbientZoneForLocation(Snap.ActiveMapLayer, Snap.PlayerWorldXYCm, PlayerZ);
					CurrentAmbientZone = TargetZone;
				}
			}
		}
	}

	const float FadeSpeed = 1.f / FMath::Max(0.25f, Config.AmbientCrossfadeSeconds);
	const float AmbBusGain = ResolveBusGain(EOutpostAudioBus::Music);

	if (!bInMainMenu && !TargetZone.IsNone() && AmbientChannels[ActiveAmbientSlot].ZoneId != TargetZone)
	{
		const int32 NextSlot = 1 - ActiveAmbientSlot;
		FAmbientChannel& Next = AmbientChannels[NextSlot];
		if (UAudioComponent* OldComp = Next.Component.Get())
		{
			OldComp->Stop();
		}
		Next = FAmbientChannel();

		const FName CueId = OutpostAudioRules::AmbientCueForZone(TargetZone);
		const FOutpostSoundCueConfig* CueCfg = FindCueConfig(CueId);
		const FString WavRel = (CueCfg && !CueCfg->Files.IsEmpty()) ? CueCfg->Files[0] : FString::Printf(TEXT("T1/%s.wav"), *CueId.ToString());
		if (const FClip* Clip = LoadWavFile(WavRel))
		{
			USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
			Wave->SetSampleRate(Clip->SampleRate);
			Wave->NumChannels = 1;
			Wave->Duration = INDEFINITELY_LOOPING_DURATION;
			Wave->QueueAudio(Clip->Pcm.GetData(), Clip->Pcm.Num());
			Wave->QueueAudio(Clip->Pcm.GetData(), Clip->Pcm.Num());

			Next.ZoneId = TargetZone;
			Next.CueId = CueId;
			Next.FilePath = WavRel;
			Next.Weight = 0.01f;
			Next.BaseVolume = CueCfg ? CueCfg->Volume : 0.45f;
			Next.Wave = Wave;
			Next.Component = UGameplayStatics::SpawnSound2D(World, Wave, FMath::Max(0.0001f, Next.Weight * Next.BaseVolume * AmbBusGain), 1.f);
			ActiveAmbientSlot = NextSlot;
		}
	}

	for (int32 i = 0; i < 2; ++i)
	{
		FAmbientChannel& Ch = AmbientChannels[i];
		UAudioComponent* Comp = Ch.Component.Get();
		USoundWaveProcedural* Wave = Ch.Wave.Get();
		if (!Comp || !Wave)
		{
			Ch.Weight = 0.f;
			continue;
		}
		const bool bTargetActive = (!bInMainMenu && i == ActiveAmbientSlot && !TargetZone.IsNone());
		Ch.Weight = FMath::Clamp(Ch.Weight + (bTargetActive ? 1.f : -1.f) * FadeSpeed * DeltaTime, 0.f, 1.f);

		if (Ch.Weight <= 0.001f && !bTargetActive)
		{
			Comp->Stop();
			Ch = FAmbientChannel();
			continue;
		}

		Comp->SetVolumeMultiplier(FMath::Max(0.0001f, Ch.Weight * Ch.BaseVolume * AmbBusGain));

		if (const FClip* Clip = LoadWavFile(Ch.FilePath); Clip && !Clip->Pcm.IsEmpty())
		{
			if (Wave->GetAvailableAudioByteCount() < Clip->Pcm.Num())
			{
				Wave->QueueAudio(Clip->Pcm.GetData(), Clip->Pcm.Num());
			}
		}
	}
}

void UOutpostAudio::TickLowHealthPulse(UWorld* World, float DeltaTime)
{
	if (!World || !World->IsGameWorld()) { return; }
	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	if (Menu && Menu->IsMenuOpen())
	{
		LowHealthTimer = 0.f;
		return;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	const AOutpostCharacter* Player = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || !Player->IsAlive() || Player->GetHealth() > Config.LowHealthThreshold)
	{
		LowHealthTimer = 0.f;
		return;
	}
	LowHealthTimer -= DeltaTime;
	if (LowHealthTimer <= 0.f)
	{
		LowHealthTimer = FMath::Max(0.6f, Config.LowHealthPulseIntervalSeconds);
		PlayCue(World, FName(TEXT("low_health_pulse")), nullptr, 0.85f, false);
	}
}

void UOutpostAudio::TickWorldProps(UWorld* World, float DeltaTime)
{
	if (!World || !World->IsGameWorld()) { return; }
	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	if (Menu && Menu->IsMenuOpen()) { return; }

	FVector ListenerLoc;
	float ListenerYaw = 0.f;
	if (!GetListenerTransform(World, ListenerLoc, ListenerYaw)) { return; }

	// Subtle nearby spatial clocktower tick, candles and kitchen beds (only when player is close enough)
	ClockTickTimer -= DeltaTime;
	if (ClockTickTimer <= 0.f)
	{
		ClockTickTimer = 1.0f;
		const FVector ClockPos(4200.f, -1200.f, 450.f);
		if (FVector::DistSquared(ListenerLoc, ClockPos) <= FMath::Square(3600.f))
		{
			PlayCue(World, FName(TEXT("world_clock_tick")), &ClockPos, 0.55f, false);
		}
	}

	WorldPropTimer -= DeltaTime;
	if (WorldPropTimer <= 0.f)
	{
		WorldPropTimer = 2.6f;
		if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(World))
		{
			for (const FOutpostGrayboxMarker& Marker : Graybox->Markers())
			{
				if (Marker.Name.Contains(TEXT("Schrein"), ESearchCase::IgnoreCase)
					|| Marker.Name.Contains(TEXT("Kerze"), ESearchCase::IgnoreCase))
				{
					if (FVector::DistSquared(ListenerLoc, Marker.Pos) <= FMath::Square(1300.f))
					{
						PlayCue(World, FName(TEXT("world_candles_loop")), &Marker.Pos, 0.55f, false);
					}
				}
				else if (Marker.Name.Contains(TEXT("Kueche"), ESearchCase::IgnoreCase)
					|| Marker.Name.Contains(TEXT("Küche"), ESearchCase::IgnoreCase)
					|| Marker.Name.Contains(TEXT("Kitchen"), ESearchCase::IgnoreCase))
				{
					if (FVector::DistSquared(ListenerLoc, Marker.Pos) <= FMath::Square(2000.f))
					{
						PlayCue(World, FName(TEXT("world_kitchen_loop")), &Marker.Pos, 0.60f, false);
					}
				}
			}
		}
	}
}

void UOutpostAudio::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const float ClampedDt = FMath::Clamp(DeltaTime, 0.f, 0.25f);
	CleanupFinishedVoices(World->GetTimeSeconds());

	for (int32 i = VisualCues.Num() - 1; i >= 0; --i)
	{
		VisualCues[i].RemainingSeconds -= ClampedDt;
		if (VisualCues[i].RemainingSeconds <= 0.f)
		{
			VisualCues.RemoveAt(i);
		}
	}

	TickAmbientCrossfade(World, ClampedDt);
	TickLowHealthPulse(World, ClampedDt);
	TickWorldProps(World, ClampedDt);
}

bool UOutpostAudio::IsTickable() const
{
	return !IsTemplate() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

TStatId UOutpostAudio::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostAudio, STATGROUP_Tickables);
}

UWorld* UOutpostAudio::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}
