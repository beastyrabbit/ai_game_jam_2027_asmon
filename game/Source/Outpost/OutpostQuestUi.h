#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "OutpostMap.h"
#include "OutpostQuest.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostQuestUi.generated.h"

class APlayerController;
class FOutpostQuestUiInputProcessor;
class SOutpostQuestUiWidget;
class SWidget;
class UOutpostGrayboxData;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnOutpostQuestUiResetGameplayInput);

USTRUCT()
struct FOutpostQuestMapPointM
{
	GENERATED_BODY()

	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
};

USTRUCT()
struct FOutpostQuestUiRectConfig
{
	GENERATED_BODY()

	UPROPERTY() float Left = 310.f;
	UPROPERTY() float Top = 96.f;
	UPROPERTY() float Width = 1300.f;
	UPROPERTY() float Height = 860.f;
};

USTRUCT()
struct FOutpostQuestUiImageEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString ImagePath;
};

USTRUCT()
struct FOutpostRegionDef
{
	GENERATED_BODY()

	UPROPERTY() FString ZoneKey;
	UPROPERTY() FString TitleEn;
	UPROPERTY() FString TitleDe;
	UPROPERTY() FString SoldierNickEn;
	UPROPERTY() FString SoldierNickDe;
};

USTRUCT()
struct FOutpostUnknownAreaDef
{
	GENERATED_BODY()

	UPROPERTY() FString NameEn;
	UPROPERTY() FString NameDe;
	UPROPERTY() FOutpostQuestMapPointM LabelCenterM;
	UPROPERTY() TArray<FOutpostQuestMapPointM> PolygonM;
};

USTRUCT()
struct FOutpostQuestUiLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostQuestUiConfig
{
	GENERATED_BODY()

	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() float RegionBannerDurationSeconds = 3.0f;
	UPROPERTY() FOutpostQuestUiRectConfig DefaultQuestbookRect;
	UPROPERTY() TArray<FOutpostQuestUiImageEntry> PlaceImages;
	UPROPERTY() TArray<FOutpostQuestUiImageEntry> PortraitImages;
	UPROPERTY() TArray<FOutpostRegionDef> Regions;
	UPROPERTY() TArray<FOutpostUnknownAreaDef> UnknownAreas;
	UPROPERTY() TArray<FOutpostQuestUiLocEntry> Localization;
};

/**
 * Pure, unit-testable region-name banner state machine (3 seconds in upper third;
 * deferred while in combat and shown once combat ends).
 */
struct FOutpostRegionBannerState
{
	FName LastAnnouncedZone = NAME_None;
	FName PendingZone = NAME_None;
	FString ActiveTitle;
	FString ActiveSoldierNick;
	float RemainingSeconds = 0.f;
	float TotalDuration = 3.f;

	bool IsVisible() const { return RemainingSeconds > 0.f && !ActiveTitle.IsEmpty(); }

	/** Computes smooth fade-in / hold / fade-out alpha for the 3-second banner. */
	float GetAlpha() const
	{
		if (!IsVisible()) { return 0.f; }
		const float Elapsed = TotalDuration - RemainingSeconds;
		if (Elapsed < 0.35f) { return FMath::Clamp(Elapsed / 0.35f, 0.f, 1.f); }
		if (RemainingSeconds < 0.55f) { return FMath::Clamp(RemainingSeconds / 0.55f, 0.f, 1.f); }
		return 1.f;
	}

	/** Reports current region zone and combat state; defers display if bInCombat is true. */
	void NotifyRegion(FName NewZone, bool bInCombat, const FOutpostQuestUiConfig& Config, bool bGerman);

	/** Advances display timer and releases any deferred banner once combat ends. */
	void Tick(float DeltaSeconds, bool bInCombat, const FOutpostQuestUiConfig& Config, bool bGerman);
};

/** Resolved display coordinates of a quest target on the currently viewed map layer. */
struct FOutpostResolvedMapTarget
{
	FVector2f DisplayXYCm = FVector2f::ZeroVector;
	float DisplaySearchRadiusCm = 0.f;
	bool bIsSearchCircle = false;
	/** True when the objective lives on a different map layer (shown at nearest transition with a stairs icon). */
	bool bOnOtherLayer = false;
	float DistanceMeters = 0.f;
};

/** Directed floor/layer transition extracted from real graybox.json markers & gate boxes. */
struct FOutpostLayerTransition
{
	EOutpostMapLayer FromLayer = EOutpostMapLayer::Outside;
	EOutpostMapLayer ToLayer = EOutpostMapLayer::Hall;
	FVector2f EntryXYCm = FVector2f::ZeroVector;
	FVector2f ExitXYCm = FVector2f::ZeroVector;
	bool bRoofTransition = false;
	FString Name;
};

/** Pure, unit-testable rules for Questbook, map transitions, region names and end-screen playtime formatting. */
namespace OutpostQuestUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostQuestUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostQuestUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);
	bool IsGermanCultureActive();

	/** Builds real directed floor/layer transitions (descent, nest lift, roof access, hall doors) from UOutpostGrayboxData. */
	void BuildTransitionsFromGraybox(const UOutpostGrayboxData* Graybox, TArray<FOutpostLayerTransition>& OutTransitions);

	/**
	 * Resolves a quest target onto ActiveLayer; cross-layer targets snap to the real transition from graybox.json
	 * chosen by source layer, destination layer, direction (e.g. descent vs. nest lift vs. roof access) and distance.
	 */
	FOutpostResolvedMapTarget ResolveTargetForLayer(
		const FOutpostQuestTargetInfo& Target,
		EOutpostMapLayer ActiveLayer,
		const FVector2f& PlayerXYCm,
		const TArray<FOutpostLayerTransition>* OptionalTransitions = nullptr);

	/** Resolves canonical zone key ("PostRelief", "SoftLanding", "Hall", "Nest") from player position & map layer. */
	FName ResolveRegionZoneKey(EOutpostMapLayer ActiveLayer, const FVector2f& PlayerXYCm);

	/** Formats total elapsed playtime in seconds as HH:MM:SS (or MM:SS under 1 hour). */
	FString FormatPlaytime(double Seconds);

	/** Converts a replicated FOutpostTrackedQuestRef into a fallback FOutpostQuestBookEntry on pure remote clients. */
	FOutpostQuestBookEntry MakeClientFallbackEntry(const FOutpostTrackedQuestRef& Tracked);

	/** Splits Questbook entries into separate Main and Side lists (preserving order within each section). */
	void PartitionEntriesByCategory(
		const TArray<FOutpostQuestBookEntry>& AllEntries,
		TArray<FOutpostQuestBookEntry>& OutMainEntries,
		TArray<FOutpostQuestBookEntry>& OutSideEntries);
}

/**
 * Pure-Slate subsystem managing the draggable Questbook window (L / Controller View hold)
 * and the 3-second combat-deferred Region Name banner.
 */
UCLASS()
class UOutpostQuestUiSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostQuestUiSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	bool IsQuestbookOpen() const;
	bool IsAnyModalOrWindowOpen() const { return IsQuestbookOpen(); }
	TSharedPtr<SWidget> GetFocusWidget() const;

	void ToggleQuestbook();
	void OpenQuestbookToEntry(FName EntryId);
	void CloseQuestbook();
	/** Closes the Questbook if open (Esc / Controller B). */
	bool CloseTopmost();

	/** Fetches readable Questbook entries (uses GetQuestbookEntries on authority/solo, replicated TrackedQuests fallback on remote clients). */
	void QueryQuestbookEntries(TArray<FOutpostQuestBookEntry>& OutEntries, bool& OutIsClientFallback) const;

	/** Predicts which tracked side quest would be replaced when tracking EntryId while full (returns false if none). */
	bool QueryTrackReplaceCandidate(FName EntryId, FString& OutReplacedTitle) const;

	/** Sends track/untrack via AOutpostPlayerController::GetQuestControllerComponent (or authority QuestSubsystem). */
	void RequestToggleTrack(FName EntryId, bool bTrack);

	/** Opens the World Map focused on a specific quest target. */
	void ShowQuestOnMap(const FOutpostQuestTargetInfo& Target);

	const FOutpostQuestUiConfig& GetConfig() const { return Config; }
	const FOutpostRegionBannerState& GetRegionBanner() const { return RegionBanner; }
	const FSlateBrush* FindPlaceBrush(FName PlaceImageId) const;
	const FSlateBrush* FindPortraitBrush(FName GiverId) const;

	bool IsUsingGamepad() const { return bLastInputWasGamepad; }
	void SetLastInputWasGamepad(bool bGamepad) { bLastInputWasGamepad = bGamepad; }

	bool HandlePreKeyDown(const FKeyEvent& KeyEvent);
	bool HandlePreAnalog(const FAnalogInputEvent& AnalogEvent);

	FOnOutpostQuestUiResetGameplayInput OnResetGameplayInput;

private:
	void LoadResources();
	void EnsureWidgetAttached();
	void RemoveWidget();
	void BindQuestStateEventsIfNeeded();
	void UnbindQuestStateEvents();
	void BindRouterQuestsHoldIfNeeded();
	void UnbindRouterQuestsHold();
	void UpdateInputMode();
	void ReleaseInputLock();
	void OnApplicationActivationChanged(bool bIsActive);
	void OnWorldBeginTearDown(UWorld* World);
	FString ResolveLocalPlayerKey() const;

	FOutpostQuestUiConfig Config;
	FOutpostRegionBannerState RegionBanner;

	TSharedPtr<SOutpostQuestUiWidget> QuestUiWidget;
	TSharedPtr<FOutpostQuestUiInputProcessor> InputProcessor;

	TWeakObjectPtr<AOutpostQuestState> BoundQuestState;
	FDelegateHandle QuestStateChangedHandle;
	FDelegateHandle RouterQuestsHandle;
	FDelegateHandle WorldTearDownHandle;
	FDelegateHandle AppActivationHandle;

	bool bLastInputWasGamepad = false;
	bool bInputLockApplied = false;
	TWeakObjectPtr<APlayerController> LockedPC;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedTextures;

	TMap<FName, FSlateBrush> PlaceBrushes;
	TMap<FName, FSlateBrush> PortraitBrushes;
};
