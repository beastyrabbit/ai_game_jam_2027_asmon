#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSettings.generated.h"

UENUM()
enum class EOutpostSettingsTab : uint8
{
	Display = 0,
	Sound = 1,
	Language = 2,
	Controls = 3,
	Interface = 4,
	Comfort = 5,
	Count = 6,
};

UENUM()
enum class EOutpostInputDevice : uint8
{
	KeyboardMouse = 0,
	Controller = 1,
};

UENUM()
enum class EOutpostButtonLabelStyle : uint8
{
	Automatic = 0,
	Letters = 1,
	Shapes = 2,
};

UENUM()
enum class EOutpostAimAssistMode : uint8
{
	Off = 0,
	Light = 1,
	Medium = 2,
};

UENUM()
enum class EOutpostHudCombatVisibility : uint8
{
	Essentials = 0,
	Everything = 1,
};

UENUM()
enum class EOutpostDamageNumberMode : uint8
{
	All = 0,
	CriticalOnly = 1,
	None = 2,
};

UENUM()
enum class EOutpostColorBlindMode : uint8
{
	Standard = 0,
	RedGreen = 1,
	BlueYellow = 2,
};

UENUM()
enum class EOutpostSubtitleSize : uint8
{
	Small = 0,
	Medium = 1,
	Large = 2,
};

/** One bindable keyboard/mouse or controller action (supports optional chord modifier like LB + X). */
USTRUCT()
struct FOutpostActionBinding
{
	GENERATED_BODY()

	UPROPERTY() FString ActionId;
	UPROPERTY() FString LabelKey;
	UPROPERTY() FString PrimaryKey;
	UPROPERTY() FString ModifierKey;

	bool IsBound() const { return !PrimaryKey.IsEmpty(); }
	FKey GetPrimaryFKey() const { return PrimaryKey.IsEmpty() ? EKeys::Invalid : FKey(FName(*PrimaryKey)); }
	FKey GetModifierFKey() const { return ModifierKey.IsEmpty() ? EKeys::Invalid : FKey(FName(*ModifierKey)); }

	bool MatchesChord(const FOutpostActionBinding& Other) const
	{
		return IsBound()
			&& Other.IsBound()
			&& PrimaryKey.Equals(Other.PrimaryKey, ESearchCase::IgnoreCase)
			&& ModifierKey.Equals(Other.ModifierKey, ESearchCase::IgnoreCase);
	}

	bool MatchesKeys(const FKey& InPrimary, const FKey& InModifier = EKeys::Invalid) const
	{
		if (!IsBound() || !InPrimary.IsValid())
		{
			return false;
		}
		const FString InPrimaryStr = InPrimary.GetFName().ToString();
		const FString InModStr = InModifier.IsValid() ? InModifier.GetFName().ToString() : FString();
		return PrimaryKey.Equals(InPrimaryStr, ESearchCase::IgnoreCase)
			&& ModifierKey.Equals(InModStr, ESearchCase::IgnoreCase);
	}
};

/** Result of rebinding an action when another action already used the same key or button chord. */
struct FOutpostBindingConflict
{
	bool bHadConflict = false;
	int32 ConflictingIndex = INDEX_NONE;
	FString ConflictingActionId;
	FString ConflictingLabelKey;
};

/** Serializable user settings snapshot saved to Saved/Config/OutpostSettings.json alongside UGameUserSettings. */
USTRUCT()
struct FOutpostSettingsData
{
	GENERATED_BODY()

	// Display (mirrored to UGameUserSettings + render CVars)
	/** 0 = Borderless (WindowedFullscreen), 1 = Fullscreen, 2 = Windowed. */
	UPROPERTY() int32 ScreenMode = 0;
	UPROPERTY() int32 ResolutionX = 1920;
	UPROPERTY() int32 ResolutionY = 1080;
	/** 0 = Low, 1 = Medium, 2 = High, 3 = Very high (UGameUserSettings overall scalability). */
	UPROPERTY() int32 QualityLevel = 2;
	/** 30, 60, 120, 144, or 0 for unlimited. */
	UPROPERTY() int32 FrameRateLimit = 120;
	UPROPERTY() bool bVSync = false;
	UPROPERTY() int32 FieldOfView = 90;
	UPROPERTY() int32 Brightness = 50;
	UPROPERTY() bool bMotionBlur = false;
	/** Automatic smooth resolution protection when frame time exceeds target for 20 s (never jumps mid-combat). */
	UPROPERTY() bool bAutoResolutionScale = true;
	/** True once the <= 5 s first-launch hardware benchmark has selected an initial quality tier. */
	UPROPERTY() bool bHasRunHardwareBenchmark = false;
	/** True once the player explicitly chose a quality tier so auto-benchmark never overwrites it (finding #12). */
	UPROPERTY() bool bHasUserChosenQuality = false;

	// Sound (0..100)
	UPROPERTY() int32 MasterVolume = 80;
	UPROPERTY() int32 SfxVolume = 90;
	UPROPERTY() int32 VoicesVolume = 100;
	UPROPERTY() int32 MusicVolume = 70;
	UPROPERTY() int32 UiVolume = 60;
	UPROPERTY() bool bMuteInBackground = true;

	// Language
	UPROPERTY() FString TextLanguage = TEXT("en");
	UPROPERTY() FString VoiceLanguage = TEXT("en");
	UPROPERTY() bool bSubtitles = true;
	UPROPERTY() EOutpostSubtitleSize SubtitleSize = EOutpostSubtitleSize::Medium;
	UPROPERTY() bool bHasSavedLanguage = false;

	// Controls
	UPROPERTY() EOutpostInputDevice ActiveDevice = EOutpostInputDevice::KeyboardMouse;
	UPROPERTY() int32 MouseSensitivity = 45;
	UPROPERTY() int32 MouseAimSensitivity = 45;
	UPROPERTY() bool bInvertMouseY = false;
	UPROPERTY() int32 StickSensitivity = 50;
	UPROPERTY() int32 StickAimSensitivity = 35;
	UPROPERTY() EOutpostAimAssistMode AimAssist = EOutpostAimAssistMode::Light;
	UPROPERTY() bool bVibration = true;
	UPROPERTY() EOutpostButtonLabelStyle ButtonLabels = EOutpostButtonLabelStyle::Automatic;
	UPROPERTY() TArray<FOutpostActionBinding> KeyBindings;
	UPROPERTY() TArray<FOutpostActionBinding> GamepadBindings;

	// Interface (coupled to OutpostHud CVars: outpost.HudVariant, outpost.HudAmmoMode, outpost.HudScale)
	/** "line" or "bar" (matching AOutpostHUD::ParseVariant). */
	UPROPERTY() FString HudVariant = TEXT("line");
	/** "both", "number", or "bars" (matching AOutpostHUD::ParseAmmoMode / outpost.HudAmmoMode). */
	UPROPERTY() FString HudAmmoMode = TEXT("both");
	UPROPERTY() EOutpostHudCombatVisibility HudCombatVisibility = EOutpostHudCombatVisibility::Essentials;
	UPROPERTY() EOutpostDamageNumberMode DamageNumbers = EOutpostDamageNumberMode::CriticalOnly;
	/** 75..150 % (writes outpost.HudScale). */
	UPROPERTY() int32 InterfaceSizePercent = 100;
	UPROPERTY() bool bStreamMode = false;
	/** Shows brief one-time contextual control hints for new players (toggleable in Interface settings). */
	UPROPERTY() bool bShowControlHints = true;
	/** Automatically rejects incoming party invitations on the server (KO1-N4). */
	UPROPERTY() bool bDeclinePartyInvites = false;
	/** Persisted IDs of one-time control hints already shown to this player. */
	UPROPERTY() TArray<FString> SeenControlHintIds;

	// Comfort
	UPROPERTY() int32 CameraShake = 60;
	/** Remembers last non-zero shake so F4 quick-toggle can restore it. */
	UPROPERTY() int32 LastNonZeroCameraShake = 60;
	/** Also stops animated menu dog tags and floating sparks. */
	UPROPERTY() bool bFewerFlashes = false;
	/** Writes outpost.HitEffects (false -> 1 full, true -> 0 reduced). */
	UPROPERTY() bool bReducedHitEffects = false;
	UPROPERTY() EOutpostColorBlindMode ColorBlindMode = EOutpostColorBlindMode::Standard;
	UPROPERTY() bool bStrongTextOutlines = false;
	UPROPERTY() bool bHoldToSprint = true;
	/** Reserved placeholder for camera perspective setting once the design decision is finalized (hidden in UI until decided). */
	UPROPERTY() FString ReservedPerspective;
};

/** Pure, unit-testable settings helpers (conversion, persistence, conflict detection, language auto-detect). */
namespace OutpostSettingsRules
{
	/** Maps UI slider 1..100 to AOutpostCharacter mouse sensitivity scale (45 -> ~1.0, range 0.1..4.0). */
	float MouseSliderToScale(int32 SliderValue);

	/** Maps UI brightness slider 0..100 to r.TonemapperGamma (50 -> 2.2, range 1.6..2.8). */
	float BrightnessSliderToGamma(int32 SliderValue);

	/** Maps ScreenMode index (0 Borderless, 1 Fullscreen, 2 Windowed) to EWindowMode::Type. */
	EWindowMode::Type ScreenModeIndexToWindowMode(int32 ScreenModeIndex);
	int32 WindowModeToScreenModeIndex(EWindowMode::Type WindowMode);

	/** Picks matching language code from SupportedCodes based on OS culture (e.g. "de-DE" -> "de"), fallback "en". */
	FString ResolveInitialLanguage(const FString& SystemCultureName, const TArray<FString>& SupportedCodes);

	/** Builds built-in fallback keyboard/mouse bindings (matches OutpostCharacter + game-design.md). */
	TArray<FOutpostActionBinding> BuildDefaultKeyBindings();

	/** Builds built-in fallback controller bindings (matches interface/entscheidungen.md). */
	TArray<FOutpostActionBinding> BuildDefaultGamepadBindings();

	/** Rebinds BindingIndex to PrimaryKey/ModifierKey, clearing any conflicting binding in the same device list. */
	FOutpostBindingConflict RebindActionInList(
		TArray<FOutpostActionBinding>& Bindings,
		int32 BindingIndex,
		const FString& NewPrimaryKey,
		const FString& NewModifierKey = FString());

	/** Finds all indices that share a non-empty chord with at least one other binding in the same device list. */
	TArray<int32> FindDuplicateBindingIndices(const TArray<FOutpostActionBinding>& Bindings);

	/** Formats an Unreal FKey name into a concise human label for keyboard/mouse or controller display. */
	FString FormatKeyLabel(const FString& KeyName, bool bGamepad, EOutpostButtonLabelStyle Style);

	/** Formats a full binding (including optional modifier chord like "LB + Up") for HUD/UI prompts. */
	FString FormatActionBindingLabel(const FOutpostActionBinding& Binding, bool bGamepad, EOutpostButtonLabelStyle Style);

	/** Clamps all numeric fields of Data to safe ranges. */
	void Sanitize(FOutpostSettingsData& Data);

	/** Merges any missing default actions into Bindings without overwriting existing user bindings. */
	void EnsureRequiredBindings(TArray<FOutpostActionBinding>& Bindings, const TArray<FOutpostActionBinding>& Defaults);

	/** Resets only the fields belonging to Tab back to defaults. */
	void ResetTab(
		FOutpostSettingsData& Data,
		EOutpostSettingsTab Tab,
		const TArray<FOutpostActionBinding>& DefaultKeyBindings,
		const TArray<FOutpostActionBinding>& DefaultGamepadBindings);

	/** Saves/loads FOutpostSettingsData as UTF-8 JSON to/from FilePath. */
	bool SaveDataToFile(const FOutpostSettingsData& Data, const FString& FilePath, FString* OutError = nullptr);
	bool LoadDataFromFile(const FString& FilePath, FOutpostSettingsData& OutData, FString* OutError = nullptr);

	/** Default persistence path: Saved/Config/OutpostSettings.json. */
	FString GetDefaultSettingsFilePath();
}

class APlayerController;

DECLARE_MULTICAST_DELEGATE(FOnOutpostSettingsChanged);
DECLARE_MULTICAST_DELEGATE(FOnOutpostBindingsChanged);

/**
 * Persistent game settings subsystem.
 * Applies Display & Quality through UGameUserSettings, pushes HUD/Audio/Comfort values to engine systems and CVars,
 * and saves immediately on every change so settings survive restarts.
 */
UCLASS()
class UOutpostSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostSettings* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FOutpostSettingsData& GetData() const { return Data; }
	FOutpostSettingsData& MutableData() { return Data; }

	/** Provides menu.json defaults for bindings and supported languages before/after loading saved preferences. */
	void ConfigureDefaults(
		const TArray<FOutpostActionBinding>& InDefaultKeyBindings,
		const TArray<FOutpostActionBinding>& InDefaultGamepadBindings,
		const TArray<FString>& InSupportedLanguageCodes);

	/** Applies all settings immediately and persists them to disk (UGameUserSettings + OutpostSettings.json). */
	void ApplyAndSave(bool bApplyVideoMode = true);

	/** Applies a quality tier selected by the first-launch hardware benchmark without flagging it as manual override. */
	void ApplyBenchmarkChosenQuality(int32 ChosenTier);

	/** True when an existing OutpostSettings.json was loaded from disk on startup (finding #12). */
	bool WasLoadedFromDisk() const { return bLoadedFromDisk; }

	/**
	 * Applies screen mode and resolution provisionally without saving or confirming.
	 * Starts a 15-second confirmation timer; if not confirmed, RevertPendingVideoMode() restores the last confirmed mode.
	 */
	void ApplyVideoModeForConfirmation(int32 NewScreenMode, int32 NewResolutionX, int32 NewResolutionY);

	/** Confirms and persists the provisionally applied video mode (UGameUserSettings + OutpostSettings.json). */
	void ConfirmPendingVideoMode();

	/** Reverts a provisionally applied video mode back to the last confirmed screen mode and resolution. */
	void RevertPendingVideoMode();

	/** Advances the 15-second display confirmation countdown; returns true when it expired and auto-reverted. */
	bool TickPendingVideoModeConfirm(float DeltaSeconds);

	bool HasPendingVideoModeConfirm() const { return bPendingVideoModeConfirm; }
	int32 GetPendingVideoModeSecondsRemaining() const { return bPendingVideoModeConfirm ? FMath::Max(1, FMath::CeilToInt(PendingVideoConfirmRemainingSec)) : 0; }
	float GetPendingVideoModeRemainingFloat() const { return bPendingVideoModeConfirm ? PendingVideoConfirmRemainingSec : 0.f; }

	/** Applies only non-video settings (CVars, audio, language, color vision, controller vibration) without resizing the window. */
	void ApplyRuntimeSettings();

	/** Re-applies user overrides (Motion Blur, Brightness, FOV) after quality tier presets are written so scalability never overwrites them. */
	void ReapplyPostQualityUserOverrides();

	/** Re-applies the active color vision deficiency mode to FSlateRenderer once Slate is initialized. */
	void ReapplyColorVisionDeficiency();

	/** Rebinds an action on Device, reports any cleared conflict, applies and saves immediately. */
	FOutpostBindingConflict RebindAction(
		EOutpostInputDevice Device,
		int32 BindingIndex,
		const FString& NewPrimaryKey,
		const FString& NewModifierKey = FString());

	/** Clears a single binding (sets it to unbound), applies and saves immediately. */
	void ClearActionBinding(EOutpostInputDevice Device, int32 BindingIndex);

	/** Resets one settings tab to defaults, applies and saves immediately (Display mode/res changes use 15 s confirmation). */
	void ResetTabToDefaults(EOutpostSettingsTab Tab);

	/** Queries the currently bound primary/modifier keys for an action ID (e.g. "Fire", "Map", "Dodge"). */
	bool FindBinding(EOutpostInputDevice Device, const FString& ActionId, FOutpostActionBinding& OutBinding) const;

	/** Returns the primary FKey bound to ActionId on Device, or EKeys::Invalid if unbound. */
	FKey GetPrimaryKeyForAction(EOutpostInputDevice Device, const FString& ActionId) const;

	/** Returns the optional modifier FKey bound to ActionId on Device (e.g. LB on controller), or EKeys::Invalid. */
	FKey GetModifierKeyForAction(EOutpostInputDevice Device, const FString& ActionId) const;

	/** Returns all active bindings (keyboard/mouse and controller) for ActionId so gameplay input can rebuild dynamically. */
	TArray<FOutpostActionBinding> GetBindingsForAction(const FString& ActionId) const;

	/** True when Key (plus optional HeldModifier) matches either the keyboard/mouse or controller binding for ActionId. */
	bool IsActionMatchingKey(const FString& ActionId, const FKey& Key, const FKey& HeldModifier = EKeys::Invalid) const;

	/** Live gameplay helper: true if either the keyboard/mouse or controller binding for ActionId is currently held on PC. */
	bool IsActionPressed(const APlayerController* PC, const FString& ActionId) const;

	/** True when either Fewer Flashes / Reduced Motion is enabled in Comfort settings. */
	bool IsReducedMotionEnabled() const { return Data.bFewerFlashes; }

	/** True when one-time control hints are enabled in Interface settings. */
	bool AreControlHintsEnabled() const { return Data.bShowControlHints; }

	/** Returns true if a one-time onboarding control hint ID has already been shown to this player. */
	bool HasSeenControlHint(const FString& HintId) const;

	/** Persists a one-time control hint ID so it is never shown again across restarts. */
	void MarkControlHintSeen(const FString& HintId);

	/** Quick-toggles camera shake (F4) between 0 and the previous non-zero value, applying and saving immediately. */
	void ToggleCameraShakeEnabled();

	/** Pulls outpost.CameraShake back into Data if F4 toggled it during gameplay. */
	void SyncCameraShakeFromCVar();

	/** Test helper: redirects OutpostSettings.json reads/writes to an isolated temp path so tests never overwrite real settings. */
	void SetStorageFileOverrideForTests(const FString& InFilePath);

	FOnOutpostSettingsChanged OnSettingsChanged;
	FOnOutpostBindingsChanged OnBindingsChanged;

private:
	FString ResolveSettingsFilePath() const;
	void SyncFromGameUserSettings();
	void ApplyDisplayToGameUserSettings(bool bApplyVideoMode, bool bConfirmAndSaveVideoMode = true);
	void SaveConfirmedDataToDisk() const;
	void ApplySoundSettings();
	void ApplyLanguageSettings();
	void ApplyControlsSettings();
	void ApplyInterfaceSettings();
	void ApplyComfortSettings();

	FOutpostSettingsData Data;
	TArray<FOutpostActionBinding> DefaultKeyBindings;
	TArray<FOutpostActionBinding> DefaultGamepadBindings;
	TArray<FString> SupportedLanguageCodes = { TEXT("en"), TEXT("de") };
	FString TestStorageFileOverride;
	bool bLoadedFromDisk = false;
	bool bHasAppliedQualityOnce = false;
	bool bApplyingBenchmarkQuality = false;
	int32 LastAppliedQualityLevel = INDEX_NONE;
	bool bLastAppliedAutoScale = true;

	// Provisional display mode / resolution confirmation state (15 s auto-revert)
	bool bPendingVideoModeConfirm = false;
	float PendingVideoConfirmRemainingSec = 0.f;
	int32 ConfirmedScreenMode = 0;
	int32 ConfirmedResolutionX = 1920;
	int32 ConfirmedResolutionY = 1080;
};
