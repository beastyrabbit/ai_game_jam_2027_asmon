#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "OutpostMap.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostAudio.generated.h"

class UAudioComponent;
class USoundWaveProcedural;
struct FOutpostSettingsData;

/** Volume bus mapped directly to the sliders in UOutpostSettings. */
UENUM()
enum class EOutpostAudioBus : uint8
{
	Sfx,
	Voices,
	Music,
	Ui,
};

/** Surface hit categories for distinct weapon impact feedback. */
UENUM()
enum class EOutpostHitSurface : uint8
{
	Armor,
	Flesh,
	Weakspot,
};

/** Who fired a weapon shot for U9 spatialization, priority and room acoustics. */
UENUM()
enum class EOutpostShotSourceKind : uint8
{
	OwnPlayer,
	OtherPlayer,
	Companion,
	Enemy,
};

/** Coarse acoustic space at the shot location (outdoor courtyard vs. indoor hall vs. underground nest/cave). */
UENUM()
enum class EOutpostAcousticSpace : uint8
{
	Outdoor,
	Indoor,
	Cave,
};

/** Visual sound cue urgency for players playing without audio. */
UENUM()
enum class EOutpostVisualCueKind : uint8
{
	None,
	Danger,
	World,
	Status,
};

/** Serializable cue entry loaded from Content/Data/sounds.json. */
USTRUCT()
struct FOutpostSoundCueConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() TArray<FString> Files;
	/** Optional room-tail comparison variants (used only when outpost.AudioSpatialCompare 1; originals stay untouched). */
	UPROPERTY() TArray<FString> SpatialCompareFiles;
	UPROPERTY() FString Bus = TEXT("sfx");
	UPROPERTY() int32 Priority = 50;
	UPROPERTY() bool NeverCut = false;
	UPROPERTY() float Volume = 1.f;
	UPROPERTY() float VolumeJitter = 0.04f;
	UPROPERTY() float PitchJitter = 0.04f;
	UPROPERTY() int32 MaxInstances = 4;
	UPROPERTY() float FalloffCm = 4500.f;
	UPROPERTY() bool AllowOcclusion = true;
	UPROPERTY() bool Loop = false;
	UPROPERTY() FString CueKind = TEXT("none");
	UPROPERTY() FString CueLabelEn;
	UPROPERTY() FString CueLabelDe;
};

/** Root configuration structure for Content/Data/sounds.json. */
USTRUCT()
struct FOutpostAudioConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 MaxTotalVoices = 24;
	UPROPERTY() int32 MaxSimultaneousShots = 8;
	UPROPERTY() float AmbientCrossfadeSeconds = 2.5f;
	UPROPERTY() float OcclusionVolumeMultiplier = 0.48f;
	UPROPERTY() float OcclusionLowPassHz = 1150.f;
	UPROPERTY() float LowHealthThreshold = 35.f;
	UPROPERTY() float LowHealthPulseIntervalSeconds = 1.25f;
	UPROPERTY() float VisualCueDurationSeconds = 2.2f;
	UPROPERTY() TArray<FOutpostSoundCueConfig> Cues;
};

/** Pure voice descriptor used by voice-limiting & stealing rules. */
struct FOutpostVoiceDescriptor
{
	FName CueId = NAME_None;
	int32 Priority = 50;
	bool bNeverCut = false;
	bool bIsShotVoice = false;
	float DistanceCm = 0.f;
	double StartTimeSeconds = 0.0;
};

/** Computed U9 acoustic parameters for a single weapon shot (pure, unit-testable). */
struct FOutpostShotAcousticProfile
{
	bool bSpatialize3D = false;
	bool bNeverCut = false;
	bool bUseRoomTailVariant = false;
	bool bPlayIndoorTailLayer = false;
	int32 Priority = 100;
	float VolumeMultiplier = 1.f;
	float PitchMultiplier = 1.f;
	float FalloffCm = 7500.f;
	float DistanceLowPassHz = 20000.f;
	float RoomTailVolumeMultiplier = 0.f;
	float RoomTailPitchMultiplier = 1.f;
};

/** Result of lightweight wall occlusion computation. */
struct FOutpostAudioOcclusionResult
{
	float VolumeMultiplier = 1.f;
	bool bEnableLowPass = false;
	float LowPassHz = 20000.f;
};

/** Active visual sound cue shown in the HUD for players playing without audio. */
struct FOutpostAudioVisualCue
{
	FName CueId = NAME_None;
	EOutpostVisualCueKind Kind = EOutpostVisualCueKind::World;
	FString LabelEn;
	FString LabelDe;
	bool bHasDirection = false;
	/** Clockwise relative angle in degrees (0 = front, +90 = right, -90 = left, +/-180 = behind). */
	float RelativeAngleDegrees = 0.f;
	float RemainingSeconds = 0.f;
	float TotalSeconds = 2.2f;

	float GetAlpha() const
	{
		if (RemainingSeconds <= 0.f || TotalSeconds <= 0.f) { return 0.f; }
		return FMath::Clamp(RemainingSeconds / FMath::Min(0.6f, TotalSeconds), 0.f, 1.f);
	}
};

/** Pure, unit-testable audio rules (voice stealing, bus gain, wall occlusion, area ambience, visual cues). */
namespace OutpostAudioRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostAudioConfig& OutConfig, FString* OutError = nullptr);
	EOutpostAudioBus ParseBus(const FString& BusName);
	EOutpostVisualCueKind ParseCueKind(const FString& KindName);

	/** Combines Master volume with the matching bus slider (0..100 -> 0..1). */
	float ComputeBusGain(EOutpostAudioBus Bus, const FOutpostSettingsData& Settings);

	/**
	 * Voice-limit & stealing rule:
	 * - Never steals a voice with bNeverCut == true (own weapon shots & ambience).
	 * - Prefers higher priority; on ties prefers closer sounds.
	 * - Returns index to steal, or INDEX_NONE if the incoming sound should be dropped.
	 */
	int32 SelectVoiceToSteal(
		const TArray<FOutpostVoiceDescriptor>& ActiveVoices,
		int32 IncomingPriority,
		float IncomingDistanceCm,
		bool bIncomingNeverCut,
		int32 MaxVoices);

	/** Lightweight single-trace wall occlusion result (volume dip + low-pass muffle). */
	FOutpostAudioOcclusionResult ComputeOcclusion(
		bool bWallBetween,
		float OcclusionVolumeMult = 0.48f,
		float OcclusionLowPassHz = 1150.f);

	/** Resolves which of the 5 ambient areas applies (swamp, courtyard, hall, lower, nest). */
	FName ResolveAmbientZoneForLocation(EOutpostMapLayer MapLayer, const FVector2f& PlayerXYCm, float PlayerZCm);

	/** U9: Maps world location/layer to Outdoor, Indoor or Cave acoustic response for weapon shots. */
	EOutpostAcousticSpace ResolveAcousticSpaceForLocation(EOutpostMapLayer MapLayer, const FVector2f& XYCm, float ZCm);

	/**
	 * U9: Computes weapon shot spatialization, distance rolloff/low-pass and indoor/outdoor room coloration.
	 * - OwnPlayer: strictly 2D direct + protected (neverCut), keeps accepted rifle/pistol pitch 1.0, optional indoor room tail.
	 * - OtherPlayer / Companion / Enemy: strictly 3D spatialized with distance attenuation, low-pass and indoor/cave room variants.
	 */
	FOutpostShotAcousticProfile ComputeShotAcousticProfile(
		EOutpostShotSourceKind SourceKind,
		EOutpostAcousticSpace Space,
		float DistanceCm,
		float BaseFalloffCm,
		FName WeaponId = NAME_None);

	/** U9: Enforces the dedicated concurrent weapon-shot cap without ever cutting protected own shots. */
	int32 SelectShotVoiceToSteal(
		const TArray<FOutpostVoiceDescriptor>& ActiveVoices,
		int32 IncomingPriority,
		float IncomingDistanceCm,
		bool bIncomingNeverCut,
		int32 MaxSimultaneousShots);

	/** Maps ambient zone key to its sounds.json cue ID ("amb_swamp" .. "amb_nest"). */
	FName AmbientCueForZone(FName ZoneId);

	/** Maps enemy ID ("runner", "runner_old", "spitter", "shooter", "shepherd") to its attack telegraph cue ID. */
	FName EnemyTelegraphCueForId(FName EnemyId);

	/** Maps an OutpostAttack attack ID (e.g. "spitter_acid_pool", "shooter_rifle_shot", "shepherd_staff_wave") to its telegraph cue ID. */
	FName AttackTelegraphCueForId(FName AttackDefId);

	/** Maps an OutpostAttack attack ID to its impact/fire cue ID. */
	FName AttackImpactCueForId(FName AttackDefId);

	/** Maps enemy ID to its idle ambient vocalization cue ID. */
	FName EnemyIdleCueForId(FName EnemyId);

	/** Computes clockwise angle in [-180..+180] degrees relative to listener forward yaw (0 = ahead, +90 = right). */
	float ComputeRelativeAngleDegrees(const FVector& ListenerLocation, float ListenerYawDegrees, const FVector& SourceLocation);

	/** Picks a variant index avoiding immediate repeats when VariantCount > 1. */
	int32 PickVariantIndex(int32 VariantCount, int32 LastVariantIndex, float UnitRandom01);
}

/**
 * Pure-C++ procedural WAV audio subsystem (no binary .uasset files, no editor required).
 * Preserves existing UOutpostAudio::Play(...) compatibility while adding:
 * - Data-driven sounds.json catalog with multi-variant pitch/volume variation
 * - Voice limiting with priority/distance stealing (own shots never cut)
 * - Lightweight single-trace wall occlusion (volume + low-pass filter)
 * - Seamless crossfading 5-area world ambience & low-health heartbeat pulse
 * - Live volume coupling to UOutpostSettings sliders (Master, SFX, Voices, Music, UI)
 * - Optional spatial room-tail comparison toggle for weapon shots (outpost.AudioSpatialCompare)
 * - Directional visual sound cues for players without audio
 */
UCLASS()
class UOutpostAudio : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostAudio* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/**
	 * Backwards-compatible playback entry point used across the codebase.
	 * Plays at a world Location (3D with optional wall occlusion), or 2D in the ears when Location is null.
	 */
	static void Play(const UObject* WorldContext, const FString& Name, const FVector* Location = nullptr, float Volume = 1.f, float PitchJitter = 0.04f);

	/** Plays a catalog cue from sounds.json with full voice priority, bus gain, occlusion & visual cue support. */
	static void PlayCue(const UObject* WorldContext, FName CueId, const FVector* Location = nullptr, float VolumeScale = 1.f, bool bIsOwnShot = false);

	/**
	 * U9: Plays a weapon shot using only existing catalog WAVs (rifle/pistol/T1 room tails/enemy_shooter_fire):
	 * - OwnPlayer: direct 2D, never cut, plus subtle indoor/cave room tail when indoors.
	 * - OtherPlayer, Companion, Enemy: spatial 3D with distance low-pass, wall occlusion, indoor/outdoor coloration and shot voice cap.
	 */
	static void PlayWeaponShot(
		const UObject* WorldContext,
		const FString& SoundCueName,
		FName WeaponId,
		EOutpostShotSourceKind SourceKind,
		const FVector* Location,
		float VolumeScale = 1.f);

	/** Convenience 2D playback on the UI bus (menus, bag, questbook, loot). */
	static void PlayUi(const UObject* WorldContext, FName CueId, float VolumeScale = 1.f);

	/** Plays the unmistakable attack telegraph for an enemy type (audible from behind + visual cue). */
	static void PlayEnemyTelegraph(const UObject* WorldContext, FName EnemyId, const FVector& Location);

	/** Plays the unmistakable telegraph cue for a data-driven OutpostAttack announcement (spitter gurgle, shooter bolt rack, shepherd wave). */
	static void PlayAttackTelegraph(const UObject* WorldContext, FName AttackDefId, const FVector& Location);

	/** Plays the impact/fire cue for a data-driven OutpostAttack resolution. */
	static void PlayAttackImpact(const UObject* WorldContext, FName AttackDefId, const FVector& Location);

	/** Plays distinct impact feedback (Armor / Flesh / Weakspot) plus optional kill confirmation. */
	static void PlayHitFeedback(const UObject* WorldContext, EOutpostHitSurface Surface, bool bKill, const FVector* Location = nullptr);

	/** Plays 3-step reload cues: 0 = mag out, 1 = mag in, 2 = bolt rack. */
	static void PlayReloadStep(const UObject* WorldContext, int32 StepIndex);

	/** Plays directional incoming-hit audio & registers a directional visual cue from AttackerLocation. */
	static void PlayPlayerHurtFromDirection(const UObject* WorldContext, const FVector& AttackerLocation);

	/** Requests a smooth crossfade to one of the 5 ambient zones (swamp, courtyard, hall, lower, nest). */
	static void SetAmbientZone(const UObject* WorldContext, FName ZoneId);

	/** Returns active visual sound cues for the HUD (accessibility for players without audio). */
	static void GetActiveVisualCues(const UObject* WorldContext, TArray<FOutpostAudioVisualCue>& OutCues);

	const FOutpostAudioConfig& GetConfig() const { return Config; }
	FName GetCurrentAmbientZone() const { return CurrentAmbientZone; }
	int32 GetActiveVoiceCount() const { return ActiveVoices.Num(); }

private:
	struct FClip
	{
		TArray<uint8> Pcm;
		int32 SampleRate = 22050;
		bool bValid = false;
	};

	struct FActiveVoice
	{
		FOutpostVoiceDescriptor Desc;
		EOutpostAudioBus Bus = EOutpostAudioBus::Sfx;
		float BaseVolume = 1.f;
		float OcclusionMult = 1.f;
		double EndTimeSeconds = 0.0;
		TWeakObjectPtr<UAudioComponent> Component;
	};

	struct FAmbientChannel
	{
		FName ZoneId = NAME_None;
		FName CueId = NAME_None;
		FString FilePath;
		float Weight = 0.f;
		float BaseVolume = 0.45f;
		TWeakObjectPtr<UAudioComponent> Component;
		TWeakObjectPtr<USoundWaveProcedural> Wave;
	};

	void LoadCatalog();
	const FClip* LoadWavFile(const FString& RelativeWavPath);
	const FOutpostSoundCueConfig* FindCueConfig(FName CueId) const;
	void PlayInternal(
		UWorld* World,
		const FString& NameOrCue,
		const FVector* Location,
		float VolumeScale,
		float PitchJitterOverride,
		bool bUseOverrideJitter,
		bool bForceOwnShot,
		bool bIsShotVoice = false,
		bool bForceRoomTailVariant = false,
		float PitchScaleMultiplier = 1.f,
		float OverrideFalloffCm = -1.f,
		float ExtraLowPassHz = 20000.f,
		int32 OverridePriority = -1);
	EOutpostAcousticSpace ResolveWorldAcousticSpace(UWorld* World, const FVector& Location) const;
	void CleanupFinishedVoices(double Now);
	bool CheckWallOcclusion(UWorld* World, const FVector& ListenerLoc, const FVector& SourceLoc) const;
	void RegisterVisualCue(UWorld* World, const FOutpostSoundCueConfig& Cue, const FVector* Location);
	void TickAmbientCrossfade(UWorld* World, float DeltaTime);
	void TickLowHealthPulse(UWorld* World, float DeltaTime);
	void TickWorldProps(UWorld* World, float DeltaTime);
	void RefreshActiveVoiceVolumes();
	void StopAllAmbientChannels();
	void OnWorldBeginTearDown(UWorld* World);
	float ResolveBusGain(EOutpostAudioBus Bus) const;
	bool GetListenerTransform(UWorld* World, FVector& OutLocation, float& OutYawDegrees) const;

	FOutpostAudioConfig Config;
	TMap<FName, int32> CueIdToIndex;
	TMap<FString, FClip> Clips;
	TMap<FName, int32> LastVariantByCue;

	TArray<FActiveVoice> ActiveVoices;
	TArray<FOutpostAudioVisualCue> VisualCues;

	FName CurrentAmbientZone = NAME_None;
	bool bManualAmbientZone = false;
	FAmbientChannel AmbientChannels[2];
	int32 ActiveAmbientSlot = 0;

	float LowHealthTimer = 0.f;
	float ClockTickTimer = 0.f;
	float WorldPropTimer = 0.f;
	FDelegateHandle SettingsChangedHandle;
	FDelegateHandle WorldTearDownHandle;
};
