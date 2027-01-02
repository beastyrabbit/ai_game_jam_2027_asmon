#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "OutpostAudio.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostMap.h"
#include "OutpostQuality.h"
#include "OutpostQuest.h"
#include "OutpostQuestUi.h"
#include "Styling/SlateBrush.h"
#include "OutpostHud.generated.h"

class SOutpostHudWidget;
class SWidget;
class UGameViewportClient;
class ULocalPlayer;
class UTexture2D;

/** Combat HUD presentation style. Additional styles ("Bar", painted) bind to the same FOutpostHudSnapshot. */
UENUM()
enum class EOutpostHudVariant : uint8
{
	Line,
	Bar,
};

/** Ammunition display mode supported by clean styles. */
UENUM()
enum class EOutpostHudAmmoMode : uint8
{
	Both,
	Number,
	Bars,
};

/** Contextual one-time control hints for a player's first minutes (non-blocking, toggleable, active-device key). */
UENUM()
enum class EOutpostOnboardingHint : uint8
{
	None = 0,
	Move = 1,
	Pickup = 2,
	Aim = 3,
	Dodge = 4,
	SwapWeapon = 5,
	Repair = 6,
	Ladder = 7,
	SupplyCrate = 8,
	Serum = 9,
};

/** Pure, unit-testable state machine for brief one-time control hints (no popup windows, no pause). */
struct FOutpostOnboardingHintController
{
	EOutpostOnboardingHint ActiveHint = EOutpostOnboardingHint::None;
	float ElapsedSeconds = 0.f;
	float DisplayDurationSeconds = 6.0f;
	float CooldownRemaining = 0.f;
	TSet<FName> SeenHintIds;

	void Reset();
	bool HasSeen(EOutpostOnboardingHint Hint, const class UOutpostSettings* OptionalSettings = nullptr) const;
	bool TryShowHint(EOutpostOnboardingHint Hint, bool bHintsEnabled, const class UOutpostSettings* OptionalSettings = nullptr);
	void DismissActiveHint(class UOutpostSettings* OptionalSettings = nullptr);
	void DismissIfMatches(EOutpostOnboardingHint Hint, class UOutpostSettings* OptionalSettings = nullptr);
	void Tick(float DeltaSeconds, bool bHintsEnabled, class UOutpostSettings* OptionalSettings = nullptr);
	float GetAlpha() const;
};

/** Movement posture shown in the HUD. */
UENUM()
enum class EOutpostHudStance : uint8
{
	Standing,
	Crouching,
	Prone,
};

UENUM()
enum class EOutpostHudSkillState : uint8
{
	Ready,
	Next,
	Cooldown,
	Done,
	Locked,
};

USTRUCT()
struct FOutpostHudColorConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> Ink = { 1.f, 0.973f, 0.918f, 1.f };
	UPROPERTY() TArray<float> Accent = { 1.f, 0.761f, 0.278f, 1.f };
	UPROPERTY() TArray<float> Danger = { 1.f, 0.384f, 0.282f, 1.f };
	UPROPERTY() TArray<float> Shadow = { 0.043f, 0.039f, 0.035f, 1.f };

	static FLinearColor ToLinearColor(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]);
		}
		if (Rgba.Num() == 3)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f);
		}
		return Fallback;
	}
};

USTRUCT()
struct FOutpostHudSizesConfig
{
	GENERATED_BODY()

	UPROPERTY() float HealthWidth = 372.f;
	UPROPERTY() float HealthHeight = 8.f;
	UPROPERTY() float AmmoWidth = 372.f;
	UPROPERTY() float AmmoBarHeight = 14.f;
	UPROPERTY() float AmmoContinuousHeight = 8.f;
	UPROPERTY() int32 AmmoIndividualMax = 40;
	UPROPERTY() float WeaponWidth = 210.f;
	UPROPERTY() float SecondWeaponWidth = 72.f;
	UPROPERTY() float PistolWidth = 32.f;
	UPROPERTY() float DodgeWidth = 44.f;
	UPROPERTY() float DodgeHeight = 5.f;
	UPROPERTY() float DodgeGap = 8.f;
	UPROPERTY() float StatusIconSize = 28.f;
	UPROPERTY() float StatusStep = 62.f;
	UPROPERTY() float SkillStep = 66.f;
	UPROPERTY() float SkillIconSize = 38.f;
	UPROPERTY() float SkillGroupGap = 14.f;
	UPROPERTY() float MinimapRadius = 88.f;
	UPROPERTY() float MinimapRangeCm = 4500.f;
	UPROPERTY() float DamageArcRadius = 190.f;
	UPROPERTY() float BottomShadeHeight = 280.f;
};

USTRUCT()
struct FOutpostHudSkillConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Slot = 1;
	UPROPERTY() FString KeyLabel;
	UPROPERTY() FString Icon;
	UPROPERTY() FString State = TEXT("ready");
	UPROPERTY() float CooldownSeconds = 0.f;
	UPROPERTY() int32 Charges = -1;
	UPROPERTY() int32 MaxCharges = 0;
};

USTRUCT()
struct FOutpostHudStatusConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Icon;
	UPROPERTY() bool Good = true;
	UPROPERTY() float RemainingSeconds = 0.f;
};

USTRUCT()
struct FOutpostHudQuestConfig
{
	GENERATED_BODY()

	UPROPERTY() FString MainKey;
	UPROPERTY() FString SubKey;
	UPROPERTY() TArray<float> TargetWorldPos;
};

USTRUCT()
struct FOutpostHudLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostHudConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Variant = TEXT("line");
	UPROPERTY() FString AmmoDisplay = TEXT("both");
	UPROPERTY() float ScalePercent = 100.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() float SafeMarginX = 64.f;
	UPROPERTY() float SafeMarginY = 52.f;
	UPROPERTY() FString FontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FOutpostHudColorConfig Colors;
	UPROPERTY() FOutpostHudSizesConfig Sizes;
	UPROPERTY() TArray<FOutpostHudSkillConfig> Skills;
	UPROPERTY() TArray<FOutpostHudStatusConfig> Statuses;
	UPROPERTY() FOutpostHudQuestConfig Quest;
	UPROPERTY() TArray<FOutpostHudLocEntry> Localization;
};

/** Style-independent skill slot state rendered by any HUD variant. */
struct FOutpostHudSkillSnapshot
{
	int32 Slot = 1;
	FString KeyLabel;
	FName Icon = NAME_None;
	EOutpostHudSkillState State = EOutpostHudSkillState::Ready;
	float CooldownSeconds = 0.f;
	int32 Charges = -1;
	int32 MaxCharges = 0;
};

/** Style-independent buff/debuff indicator rendered by any HUD variant. */
struct FOutpostHudStatusSnapshot
{
	FName Icon = NAME_None;
	bool bGood = true;
	float RemainingSeconds = 0.f;
};

/** One tracked quest (slots 1..3) shared by combat HUD, Minimap and World Map ("M"). */
struct FOutpostHudTrackedQuestSnapshot
{
	int32 TrackSlot = 0;
	FName EntryId = NAME_None;
	bool bIsMain = true;
	FText Title;
	FText ActiveStep;
	int32 ProgressCurrent = 0;
	int32 ProgressRequired = 0;
	bool bHasTarget = false;
	FVector2f DisplayXYCm = FVector2f::ZeroVector;
	float DisplaySearchRadiusCm = 0.f;
	bool bIsSearchCircle = false;
	bool bOnOtherLayer = false;
	float DistanceMeters = 0.f;
};

/** Active/toggleable goggles (N) or device (G) readout below the health line in "Linie". */
struct FOutpostHudGadgetSnapshot
{
	bool bVisible = false;
	bool bActive = false;
	float CooldownSeconds = 0.f;
	FName IconName = NAME_None;
	FString KeyLabel;
};

/** One party teammate row rendered in "Linie" style at top-left (name + live health, never exposes keys). */
struct FOutpostHudPartyMemberSnapshot
{
	FString DisplayName;
	float Health = 100.f;
	float MaxHealth = 100.f;
	bool bIsLeader = false;
	bool bAlive = true;
	bool bDowned = false;
	bool bConnected = true;
};

/** Complete, variant-independent per-frame HUD and map data snapshot. */
struct FOutpostHudSnapshot
{
	bool bValid = false;
	bool bAlive = true;
	bool bHideCombatHud = false;
	bool bUsingGraybox = true;
	bool bShowPlaceholders = false;

	// Health & posture
	float Health = 100.f;
	float MaxHealth = 100.f;
	float GhostHealth = 100.f;
	bool bLowHealth = false;
	EOutpostHudStance Stance = EOutpostHudStance::Standing;
	float DodgeCharges[2] = { 1.f, 1.f };

	// Active weapon & sets
	FName ActiveSilhouette = TEXT("carbine");
	FName SecondSilhouette = TEXT("heavy");
	FName PistolSilhouette = TEXT("pistol");
	int32 Magazine = 30;
	int32 MagazineCapacity = 30;
	int32 Reserve = 240;
	int32 SpareMagazines = 0;
	bool bLowAmmo = false;
	bool bReloading = false;
	float ReloadShare = 0.f;
	FText WeaponName;

	// Reticle, hits & damage direction
	float SpreadDegrees = 1.f;
	float FovDegrees = 90.f;
	EOutpostHitMark HitMark = EOutpostHitMark::None;
	float HitMarkAge = 100.f;
	float HurtAge = 100.f;
	float DamageAngleDegrees = 0.f;
	bool bHasDamageDirection = false;

	// Skills 1..9 & statuses (empty in Shipping until gameplay systems bind real data)
	TArray<FOutpostHudSkillSnapshot> Skills;
	TArray<FOutpostHudStatusSnapshot> Statuses;

	// Shared Minimap & World Map state (same layer, coordinates and markers)
	EOutpostMapLayer ActiveMapLayer = EOutpostMapLayer::Outside;
	FVector2f PlayerWorldXYCm = FVector2f::ZeroVector;
	float PlayerYawDegrees = 0.f;
	float MinimapDiameterCm = 17600.f;
	bool bWorldMapOpen = false;
	TArray<FOutpostMapEntityMarker> MapMarkers;

	// Quest readout & tracked quests (1..3) from AOutpostQuestState (live in both Dev & Shipping)
	TArray<FOutpostHudTrackedQuestSnapshot> TrackedQuests;
	FText QuestMain;
	FText QuestSub;
	float ObjectiveDistanceMeters = 0.f;
	bool bHasObjective = false;

	// Active dialog subtitle (from UOutpostDialogSubsystem / AOutpostQuestState)
	bool bShowSubtitles = true;
	int32 SubtitleSizeMode = 1; // 0 = Small, 1 = Medium, 2 = Large
	bool bStrongTextOutlines = false;
	int32 ColorBlindMode = 0;   // 0 = Standard, 1 = RedGreen, 2 = BlueYellow
	bool bHasSubtitle = false;
	FString SubtitleSpeaker;
	FString SubtitleText;
	bool bSubtitleRadio = false;

	// Nearby interact prompt ("E  Take a rifle", reflecting live UOutpostSettings key binding)
	bool bHasInteractPrompt = false;
	FString InteractKeyLabel;
	FString InteractActionText;

	// KO1-1 & KO1-N4/N5: Simple 2-5 player party readout ("Linie" style, top-left, zero images), pending invite banner & dedicated look-at invite prompt
	int32 PartyId = 0;
	bool bIsPartyLeader = false;
	TArray<FOutpostHudPartyMemberSnapshot> PartyMembers;
	bool bHasPendingPartyInvite = false;
	uint32 PendingInviteId = 0;
	FString PendingInviteFromName;
	float PendingInviteRemainingSeconds = 0.f;
	FString PartyAcceptKeyLabel;
	FString PartyDeclineKeyLabel;
	bool bHasPartyInvitePrompt = false;
	FString PartyInviteKeyLabel;
	FString PartyInviteTargetName;

	// Top-center Boss bar (H2 The Porter, H8 Brood Mother) + bright paper attack announcement card
	bool bHasBoss = false;
	EOutpostBossKind BossKind = EOutpostBossKind::None;
	FString BossName;
	float BossHealth = 0.f;
	float BossMaxHealth = 1.f;
	int32 BossPhase = 1;
	bool bBossHasAnnouncement = false;
	FString BossAnnouncementTitle;
	FString BossAnnouncementDetail;

	// H7 Wave progress readout (from AOutpostQuestState::GetWaveState)
	bool bHasWaveBanner = false;
	bool bWaveWarning = false;
	bool bWaveFailed = false;
	FString WaveBannerText;
	FString WaveSubText;

	// Per-player campaign ending overlay (triggered strictly by local player's Summary->bCampaignEnded)
	bool bEndingScreenOpen = false;
	FString EndingTitle;
	FString EndingPlaytime;
	int32 EndingCompletedQuests = 0;
	int32 EndingCompletedSideQuests = 0;
	int32 EndingTotalSideQuests = 0;
	int32 EndingSelectedButton = 0;

	// One-time contextual control hint strip (toggleable in Interface settings; never blocks or pauses)
	bool bHasOnboardingHint = false;
	FString OnboardingKeyLabel;
	FString OnboardingActionText;
	float OnboardingAlpha = 0.f;

	// Goggles (N / D-Pad Up) and Device (G / D-Pad Down) indicators in "Linie"
	FOutpostHudGadgetSnapshot GogglesGadget;
	FOutpostHudGadgetSnapshot DeviceGadget;
	bool bUsingGamepad = false;
	bool bShowEverythingHeld = false;

	// Directional visual sound cues for players playing without audio
	TArray<FOutpostAudioVisualCue> VisualAudioCues;

	// Presentation controls
	EOutpostHudVariant Variant = EOutpostHudVariant::Line;
	EOutpostHudAmmoMode AmmoMode = EOutpostHudAmmoMode::Both;
	float ScalePercent = 100.f;

	// Optional debug readout (only drawn when outpost.HudDebug 1)
	bool bShowDebug = false;
	float SmoothedFps = 60.f;
	float PingMs = 0.f;
	float MouseSensitivity = 1.f;
	int32 Kills = 0;

#if !UE_BUILD_SHIPPING
	// Performance telemetry overlay (outpost.PerfOverlay / -OutpostPerfOverlay; stripped in Shipping)
	bool bShowPerfOverlay = false;
	FOutpostPerfSummary PerfSummary;
#endif
};

/** Pure, unit-testable layout metrics computed for any resolution (16:9, 4K, 21:9) and HUD scale %. */
struct FOutpostHudRect
{
	float Left = 0.f;
	float Top = 0.f;
	float Width = 0.f;
	float Height = 0.f;

	float Right() const { return Left + Width; }
	float Bottom() const { return Top + Height; }

	bool Contains(const FVector2f& Point) const
	{
		return Point.X >= Left && Point.X <= Right() && Point.Y >= Top && Point.Y <= Bottom();
	}

	bool Overlaps(const FOutpostHudRect& Other) const
	{
		return Left < Other.Right() && Right() > Other.Left && Top < Other.Bottom() && Bottom() > Other.Top;
	}
};

struct FOutpostHudLayoutMetrics
{
	FVector2f Viewport = FVector2f(1920.f, 1080.f);
	float Scale = 1.f;
	float SafeLeft = 64.f;
	float SafeRight = 1856.f;
	float SafeTop = 52.f;
	float SafeBottom = 1028.f;
	float BaseLineY = 1004.f;

	FOutpostHudRect CenterClearZone;
	FOutpostHudRect HealthBlock;
	FOutpostHudRect SkillsBlock;
	FOutpostHudRect AmmoBlock;
	FOutpostHudRect MinimapBlock;
	FOutpostHudRect QuestBlock;
};

namespace OutpostHudLayout
{
	inline constexpr float MinScalePercent = 50.f;
	inline constexpr float MaxScalePercent = 150.f;

	/** True when the magazine should be rendered as individual round bars rather than a continuous line. */
	inline bool UseIndividualAmmoBars(int32 MagazineCapacity, int32 IndividualMax = 40)
	{
		return MagazineCapacity > 0 && MagazineCapacity <= IndividualMax;
	}

	/** Advances the red ghost-health trail smoothly after damage and resets immediately on heal/respawn. */
	inline float StepGhostHealth(float CurrentGhost, float CurrentHealth, float MaxHealth, float DeltaSeconds)
	{
		if (CurrentHealth >= CurrentGhost || (CurrentHealth <= 0.f && CurrentGhost <= 0.f))
		{
			return CurrentHealth;
		}
		const float Decay = FMath::Max(1.f, MaxHealth) * 0.28f * FMath::Max(0.f, DeltaSeconds);
		return FMath::Max(CurrentHealth, CurrentGhost - Decay);
	}

	/** Computes resolution-independent anchored layout boxes for 1080p, 1440p, 4K and 21:9 ultrawide. */
	FOutpostHudLayoutMetrics ComputeLayoutMetrics(const FVector2f& ViewportSize, const FOutpostHudConfig& Config, float ScalePercentOverride = -1.f);

	/** Registers all EN/DE localization keys from Config into Unreal's FTextLocalizationManager. */
	void RegisterLocalization(const FOutpostHudConfig& Config);

	/** Resolves a key in the "Outpost.Hud" namespace using Unreal's localization manager. */
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/** Parses hud.json into OutConfig; returns false on missing/invalid JSON. */
	bool LoadConfigFromFile(const FString& FilePath, FOutpostHudConfig& OutConfig, FString* OutError = nullptr);

	/**
	 * True only for active/toggleable goggles & devices shown below the health line in "Linie"
	 * (nachtsicht, laterne, puppe, funk). Passive spore goggles ("staubbrille") stay hidden.
	 */
	inline bool ShouldShowGadgetInHud(FName DefId)
	{
		if (DefId.IsNone())
		{
			return false;
		}
		return DefId == FName(TEXT("nachtsicht"))
			|| DefId == FName(TEXT("laterne"))
			|| DefId == FName(TEXT("puppe"))
			|| DefId == FName(TEXT("funk"))
			|| DefId.ToString().StartsWith(TEXT("drone_"));
	}

	/** Maps an equipped gadget DefId to its HUD vector icon name. */
	inline FName ResolveGadgetIconName(FName DefId)
	{
		if (DefId == FName(TEXT("nachtsicht"))) { return FName(TEXT("gadget_goggles")); }
		if (DefId == FName(TEXT("laterne"))) { return FName(TEXT("gadget_lantern")); }
		if (DefId == FName(TEXT("puppe"))) { return FName(TEXT("gadget_doll")); }
		if (DefId == FName(TEXT("funk"))) { return FName(TEXT("gadget_radio")); }
		if (!DefId.IsNone() && DefId.ToString().StartsWith(TEXT("drone_"))) { return FName(TEXT("gadget_drone")); }
		return NAME_None;
	}

	/** Formats total elapsed playtime in seconds as HH:MM:SS (or MM:SS under 1 hour). */
	FString FormatPlaytime(double Seconds);

	/** Formats a subtitle speaker header, adding localized radio prefix when bRadio is true. */
	FString FormatSubtitleSpeakerHeader(const FString& Speaker, bool bRadio, bool bGerman);

	/** Formats an actionable objective label (with optional progress counter "2/3"). */
	FString FormatObjectiveStepText(const FString& BaseLabel, int32 ProgressCurrent, int32 ProgressRequired);

	/** Formats a TalkTo/Interact prompt label in EN or DE. */
	FString FormatInteractObjectiveLabel(const FOutpostQuestObjectiveDef& ObjDef, bool bGerman);

	/** Resolves localized EN/DE display name for an active boss (The Porter / Brood Mother). */
	FString ResolveBossDisplayName(EOutpostBossKind Kind, bool bGerman);

	/** Resolves localized EN/DE weapon display name so German names in weapons.json never leak into English HUD. */
	FString ResolveWeaponDisplayName(const FString& WeaponId, const FString& FallbackName, bool bGerman);

	/** Resolves the bright paper boss-announcement title & action hint for telegraphed boss attacks. */
	bool ResolveBossAnnouncement(
		EOutpostBossKind Kind,
		EOutpostBossAction Action,
		bool bGerman,
		FString& OutTitle,
		FString& OutDetail);

	/** Formats the H7 Wave HUD banner from replicated FOutpostReplicatedWaveState. */
	bool FormatWaveStatusText(
		const FOutpostReplicatedWaveState& Wave,
		bool bGerman,
		FString& OutMainText,
		FString& OutSubText,
		bool& bOutWarning,
		bool& bOutFailed);

	/** Returns the persisted settings key (e.g. "hint_move", "hint_ladder") for a one-time onboarding hint. */
	FName GetOnboardingHintId(EOutpostOnboardingHint Hint);

	/** Formats the keycap & 1-line text for an onboarding hint using the currently active input device & live bindings. */
	bool FormatOnboardingHint(
		EOutpostOnboardingHint Hint,
		bool bUsingGamepad,
		bool bGerman,
		const class UOutpostSettings* OptionalSettings,
		FString& OutKeyCap,
		FString& OutActionText);

	/** Checks whether PlayerLocation is in interact range of a closed or open-unclaimed supply crate from quests.json. */
	bool FindSupplyCratePromptInRange(
		const UOutpostQuestData* QuestData,
		const UOutpostQuestSubsystem* OptionalAuthorityQuestSys,
		const FVector& PlayerLocation,
		bool bGerman,
		FString& OutActionLabel,
		const FString& OptionalPlayerKey = FString(),
		const FOutpostReplicatedQuestSummary* OptionalLocalSummary = nullptr,
		const AOutpostQuestState* OptionalQuestState = nullptr);

	/**
	 * Finds the nearest actionable quest interaction in range of PlayerLocation using the exact
	 * radii from quests.json (matching UOutpostQuestSubsystem::NotifyPlayerInteractByKey).
	 * Works on authority/solo via Questbook entries and on remote clients via Summary + QuestData.
	 */
	bool FindInteractPromptInRange(
		const UObject* WorldContext,
		const UOutpostQuestData* QuestData,
		const FVector& PlayerLocation,
		const TArray<FOutpostQuestBookEntry>* OptionalAuthorityEntries,
		const FOutpostReplicatedQuestSummary* OptionalSummary,
		bool bGerman,
		FString& OutActionLabel);

	enum class EInteractPromptKind : uint8
	{
		None = 0,
		LadderLetGo,
		LadderMount,
		QuestAction,
		SupplyCrate,
		DroneWorkbench,
	};

	/**
	 * Resolves HUD interact-prompt priority strictly matching UOutpostQuestControllerComponent::ExecuteInteractOnServer:
	 * climbing / mountable ladder > quest > supply crate > drone workbench.
	 */
	EInteractPromptKind ResolveInteractPromptKind(
		bool bIsClimbing,
		bool bCanMountNearbyLadder,
		bool bHasQuestPrompt,
		bool bHasSupplyCratePrompt,
		bool bHasDroneWorkbenchPrompt = false);
}

/**
 * Clean combat HUD ("Linie" default) + shared Minimap and full World Map ("M") in pure Slate (no binary .uasset files).
 * Reads game state into FOutpostHudSnapshot so later styles ("Leiste", painted) share the same data.
 */
UCLASS()
class AOutpostHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	const FOutpostHudSnapshot& GetSnapshot() const { return Snapshot; }
	const FOutpostHudConfig& GetConfig() const { return Config; }
	const FOutpostMapConfig& GetMapConfig() const { return MapConfig; }
	bool IsWorldMapOpen() const { return bWorldMapOpen; }
	bool IsWorldMapInputActive() const;
	bool IsEndingScreenOpen() const { return bEndingScreenOpen; }
	bool IsBlockingOverlayOpen() const { return IsWorldMapInputActive() || bEndingScreenOpen; }
	TSharedPtr<SWidget> GetFocusWidget() const;
	uint64 GetLastWorldMapToggleFrame() const { return WorldMapToggleFrame; }
	void SetWorldMapOpen(bool bOpen);
	/** Opens the World Map ("M") centered on a specific world position (e.g. from Questbook "Show on map"). */
	void OpenWorldMapAtLocation(const FVector2f& WorldXYCm);
	/** Triggers the per-player campaign ending overlay when the local player's Summary->bCampaignEnded becomes true. */
	void TriggerEndingScreenForLocalPlayer(const FString& TitleEn, const FString& TitleDe, int32 CompletedQuests);
	void DismissEndingContinuePlaying();
	void EndingReturnToMainMenu();
	void SetEndingSelectedButton(int32 ButtonIndex);
	/** Handles clicks on the Minimap (opens World Map) or HUD tracked quests when the cursor is visible. */
	bool TryHandleHudClick(const FVector2f& LocalPos, const FVector2f& ViewSize);
	void ToggleGoggles();
	void TriggerDevice();
	int32 GetLastSnapshotEnemyScanPasses() const { return LastSnapshotEnemyScanPasses; }
	void RefreshSnapshotForTest(float DeltaSeconds = 0.016f) { UpdateSnapshot(DeltaSeconds); }
	void SetSimulateRemoteClientForTests(bool bSimulate) { bSimulateRemoteClientForTests = bSimulate; }
	/** Returns the nearby looked-at player ready for a dedicated PartyInvite action (after >= 0.5 s continuous unobstructed gaze). */
	class APlayerState* GetReadyPartyInviteTarget() const { return ReadyInviteTargetPS.Get(); }

private:
	void LoadMapResources();
	void EnsureSlateHudAttached();
	void RemoveSlateHud();
	void BindInputRouterActions();
	void UnbindInputRouterActions();
	void ApplyEndingInputLock(bool bLock);
	void PopulatePlaceholderSlots();
	void UpdateSnapshot(float DeltaSeconds);
	FName ResolveWeaponSilhouette(const FString& WeaponId) const;
	bool ResolveActorLayer(const AActor* Actor, EOutpostMapLayer& OutLayer) const;

	FOutpostHudConfig Config;
	FOutpostMapConfig MapConfig;
	FOutpostHudSnapshot Snapshot;
	FOutpostMapViewState WorldMapView;
	TSharedPtr<SOutpostHudWidget> HudWidget;
	TWeakObjectPtr<UGameViewportClient> AttachedViewport;
	TWeakObjectPtr<ULocalPlayer> AttachedLocalPlayer;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedMapTextures;

	FSlateBrush MapBrushes[static_cast<int32>(EOutpostMapLayer::Count)];

	EOutpostMapLayer ActiveMapLayer = EOutpostMapLayer::Outside;
	bool bHasInitialLayer = false;
	bool bWorldMapOpen = false;
	uint64 WorldMapToggleFrame = 0;
	bool bHasPendingMapFocus = false;
	FVector2f PendingMapFocusXYCm = FVector2f::ZeroVector;
	bool bPlaceholdersPopulated = false;
	bool bLayerTransitionsBuilt = false;
	TArray<FOutpostLayerTransition> CachedLayerTransitions;

	// Per-player campaign ending overlay state
	bool bEndingScreenOpen = false;
	bool bEndingSeenForLocalPlayer = false;
	bool bEndingInputLockApplied = false;
	FString EndingTitleEn;
	FString EndingTitleDe;
	int32 EndingCompletedQuests = 0;
	int32 EndingCompletedSideQuests = 0;
	int32 EndingTotalSideQuests = 0;
	int32 EndingSelectedButton = 0;
	double ActivePlaySeconds = 0.0;

	bool bGogglesActive = false;
	bool bDeviceActive = false;
	float DeviceCooldownSeconds = 0.f;
	FName LastGogglesDefId = NAME_None;
	FName LastDeviceDefId = NAME_None;
	/** Stand8 P5b: Cached weak reference to the local player's companion drone (avoids per-frame world scans). */
	TWeakObjectPtr<class AOutpostCompanionDrone> CachedLocalCompanionDrone;
	float CachedCompanionLookupTimer = 0.25f;

	FDelegateHandle RouterGogglesHandle;
	FDelegateHandle RouterDeviceHandle;
	FDelegateHandle RouterMapHandle;

	float SmoothedFps = 60.f;
	float GhostHealth = 100.f;
	bool bWasDodging = false;
	float DodgeCooldownRemaining = 0.f;
	int32 LastObservedWeaponIndex = INDEX_NONE;
	bool bHasObservedInitialMove = false;
	FOutpostOnboardingHintController OnboardingHints;
	TWeakObjectPtr<class APlayerState> LookedAtInviteTargetPS;
	float LookedAtInviteSeconds = 0.f;
	TWeakObjectPtr<class APlayerState> ReadyInviteTargetPS;
	double NextShotTime = 3.0;
	FString LastAppliedCulture;
	int32 LastSnapshotEnemyScanPasses = 0;
	bool bSimulateRemoteClientForTests = false;
};
