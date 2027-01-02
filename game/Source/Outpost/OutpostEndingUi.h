#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostEndingUi.generated.h"

class AActor;
class ACameraActor;
class AOutpostNpc;
class FOutpostEndingInputProcessor;
class SOutpostEndingWidget;
class SWidget;
class UOutpostDialogSubsystem;
class UTexture2D;
struct FOutpostEndingHorizonState;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostHorizonSwitch, FName /*SwitchName*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostApproachRing, int32 /*RingIndex*/, FName /*MaterialSlot*/, FName /*LightName*/);
DECLARE_MULTICAST_DELEGATE(FOnOutpostEndingAction);

/** Phases of the live I6c ending sequence (no pre-rendered video; runs over the live Post Relief roof). */
UENUM()
enum class EOutpostEndingPhase : uint8
{
	None = 0,
	RoofScene = 1,
	TitleCard = 2,
	Credits = 3,
	FinalScreen = 4,
};

USTRUCT()
struct FOutpostEndingPointCm
{
	GENERATED_BODY()

	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() float Z = 0.f;

	FVector ToVector() const { return FVector(X, Y, Z); }
};

USTRUCT()
struct FOutpostEndingCameraDef
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() float EyeX = 0.f;
	UPROPERTY() float EyeY = 0.f;
	UPROPERTY() float EyeZ = 0.f;
	UPROPERTY() float AimX = 0.f;
	UPROPERTY() float AimY = 0.f;
	UPROPERTY() float AimZ = 0.f;
	UPROPERTY() float Hfov = 66.f;
	UPROPERTY() FString SwitchName;

	FVector Eye() const { return FVector(EyeX, EyeY, EyeZ); }
	FVector Aim() const { return FVector(AimX, AimY, AimZ); }
};

USTRUCT()
struct FOutpostEndingCastDef
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() float Z = 2400.f;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float EndYaw = 90.f;
};

USTRUCT()
struct FOutpostEndingRingDelayDef
{
	GENERATED_BODY()

	UPROPERTY() int32 RingIndex = 0;
	UPROPERTY() FString MaterialSlot;
	UPROPERTY() FString LightName;
	UPROPERTY() float DelaySeconds = 0.f;
};

USTRUCT()
struct FOutpostEndingSlideDef
{
	GENERATED_BODY()

	UPROPERTY() FString CaptionEn;
	UPROPERTY() FString CaptionDe;
	UPROPERTY() FString ImagePath;
	UPROPERTY() FString FallbackPath;
};

USTRUCT()
struct FOutpostEndingLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostEndingUiConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FString CreditsFile = TEXT("Data/credits.txt");
	UPROPERTY() float RoofDurationSeconds = 23.f;
	UPROPERTY() float TitleDurationSeconds = 7.f;
	UPROPERTY() float CreditsDurationSeconds = 42.f;
	UPROPERTY() float FailsafeTimeoutSeconds = 90.f;
	UPROPERTY() int32 PostsStartCount = 412;
	UPROPERTY() int32 PostsEndCount = 411;
	UPROPERTY() FString AfterLine = TEXT("H9-11");
	UPROPERTY() TArray<FString> SwitchOrder;
	UPROPERTY() TArray<FOutpostEndingRingDelayDef> RingDelays;
	UPROPERTY() TArray<FOutpostEndingPointCm> CameraPathCm;
	UPROPERTY() TArray<FOutpostEndingCameraDef> Cameras;
	UPROPERTY() TArray<FOutpostEndingCastDef> Cast;
	UPROPERTY() TArray<FOutpostEndingSlideDef> CreditSlides;
	UPROPERTY() TArray<FOutpostEndingLocEntry> Localization;
};

/**
 * Pure, unit-testable sequencer for I6c (live roof scene -> title card 412->411 -> credits -> final screen).
 * Drives the three horizon switches in strict order (h9_forbearance, h9_deep_kindness, h9_safe_arrival),
 * staggered approach rings (0.0, 0.38, 0.76 s), camera interpolation (instant 'wide' cut on Reduced Motion),
 * credits scrolling (manual scroll on Reduced Motion), Esc/B skip and the 90 s failsafe.
 */
struct FOutpostEndingSequencer
{
	EOutpostEndingPhase Phase = EOutpostEndingPhase::None;
	float PhaseElapsedSeconds = 0.f;
	float TotalRoofSeconds = 0.f;
	int32 DisplayedPostsCount = 412;
	bool bH911Passed = false;
	bool bAllHorizonTargetsActivated = false;
	bool bEndingUnlocked = false;
	bool bUseServerHorizonAuthority = false;
	float TimeSinceH911 = 0.f;

	TSet<FName> ActivatedSwitches;
	TSet<int32> ActivatedRings;
	float SafeArrivalActivatedAt = -1.f;

	float CreditsScrollPx = 0.f;
	float CreditsTotalHeightPx = 1600.f;
	bool bFastForwardHeld = false;
	int32 SelectedFinalButton = 0; // 0 = Keep playing, 1 = Credits, 2 = Main menu

	void Reset();
	void StartRoofScene(bool bReducedMotion, const FOutpostEndingUiConfig& Config);
	void StartTitleCard(const FOutpostEndingUiConfig& Config);
	void StartCredits(const FOutpostEndingUiConfig& Config);
	void StartFinalScreen(const FOutpostEndingUiConfig& Config);
	void NotifyH911Completed();
	/** Called strictly when H9-14 completes or UOutpostQuestSubsystem's single 90 s safety net unlocks bShouldShowEnding. */
	void NotifyCampaignEndingUnlocked(const FOutpostEndingUiConfig& Config, TArray<FName>& OutNewSwitches, TArray<int32>& OutNewRings);
	bool AreAllHorizonTargetsActivated(const FOutpostEndingUiConfig& Config) const;
	void SkipCurrentPhase(const FOutpostEndingUiConfig& Config, TArray<FName>& OutNewSwitches, TArray<int32>& OutNewRings);

	/** Syncs horizon beacons & approach rings directly from the server's replicated EndingHorizonState (identical in solo and co-op). */
	void SyncHorizonFromServer(
		const FOutpostEndingHorizonState& ServerHorizon,
		double ServerNow,
		const FOutpostEndingUiConfig& Config,
		TArray<FName>& OutNewSwitches,
		TArray<int32>& OutNewRings);

	/** Steps active ending timers; emits newly triggered horizon switches and staggered approach rings. */
	void Tick(
		float DeltaSeconds,
		bool bReducedMotion,
		const FOutpostEndingUiConfig& Config,
		TArray<FName>& OutNewSwitches,
		TArray<int32>& OutNewRings);

	/** Evaluates the current roof camera Eye, Aim & HFOV according to ende.json and Reduced Motion. */
	void EvaluateRoofCamera(
		bool bReducedMotion,
		const FOutpostEndingUiConfig& Config,
		FVector& OutEyeCm,
		FVector& OutAimCm,
		float& OutHfov) const;
};

struct FOutpostEndingCreditRow
{
	FString Text;
	bool bIsHeading = false;
	bool bIsLabel = false;
	bool bIsSpacer = false;
};

namespace OutpostEndingUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostEndingUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostEndingUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);
	void BuildCreditsRowsFromText(const FString& RawText, TArray<FOutpostEndingCreditRow>& OutRows);
	bool LoadCreditsRows(const FString& FilePath, TArray<FOutpostEndingCreditRow>& OutRows);
	bool LoadCreditsLines(const FString& FilePath, TArray<FString>& OutLines);
	void WrapTextToWidth(const FString& Text, float MaxWidthPx, TFunctionRef<float(const FString&)> MeasureFn, TArray<FString>& OutWrapped);
}

/**
 * Pure-Slate & live-world camera subsystem for I6c (Ending with live roof scene, title card 412->411,
 * scrolling credits from credits.txt and final screen: Keep playing / Credits / Main menu).
 */
UCLASS()
class UOutpostEndingSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostEndingSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/** Starts the live roof ending sequence (e.g. triggered on H9-07 or H9-11). */
	void BeginRoofEnding(double PlaytimeSeconds, int32 CompletedQuests, int32 CompletedSideQuests = 0, int32 TotalSideQuests = 0);

	/** Starts directly at the TitleCard over the live roof (e.g. when bCampaignEnded fires after H9-14 or 90 s failsafe). */
	void BeginEndingFromCampaignComplete(double PlaytimeSeconds, int32 CompletedQuests, int32 CompletedSideQuests = 0, int32 TotalSideQuests = 0);

	/** Notifies the sequencer that H9-11 ("Four hundred and eleven.") finished so the three horizon lights trigger before H9-12. */
	void NotifyH911Completed();

	/** Places Spare + Config.Cast NPCs on their Post Relief roof coordinates (Z = 2400) facing Yaw or EndYaw. */
	void PositionCastOnRoof(bool bFaceHorizon);

	/** Releases roof override poses on NPCs placed by PositionCastOnRoof. */
	void ReleaseCastRoofOverrides();

	/** Syncs live H9-07..H9-14 dialog channel and authoritative quest ending state (bShouldShowEnding / single 90 s failsafe). */
	void SyncLiveDialogAndQuest(UWorld* World, const FString& OverridePlayerKey = FString());

	/** Ensures all activated horizon targets remain visible when the player returns to the roof later. */
	void RestoreActivatedHorizonTargets();

	bool IsEndingActive() const { return Sequencer.Phase != EOutpostEndingPhase::None; }
	EOutpostEndingPhase GetPhase() const { return Sequencer.Phase; }
	const FOutpostEndingUiConfig& GetConfig() const { return Config; }
	const FOutpostEndingSequencer& GetSequencer() const { return Sequencer; }
	const TArray<FString>& GetCreditsLines() const { return CreditsLines; }
	const TArray<FOutpostEndingCreditRow>& GetCreditsRows() const { return CreditsRows; }
	void UpdateMeasuredCreditsHeight(float MeasuredHeightPx) const;
	const FSlateBrush* GetSlideBrush(int32 SlideIndex) const;
	FString GetFormattedPlaytime() const;
	int32 GetCompletedQuests() const { return SavedCompletedQuests; }
	int32 GetCompletedSideQuests() const { return SavedCompletedSideQuests; }
	int32 GetTotalSideQuests() const { return SavedTotalSideQuests; }
	bool GetActiveRoofSubtitle(FString& OutSpeaker, FString& OutText) const;
	TSharedPtr<SWidget> GetFocusWidget() const;

	// Controls
	void SkipCurrentPhase();
	void SetFastForwardHeld(bool bHeld) { Sequencer.bFastForwardHeld = bHeld; }
	void ScrollCreditsManual(float DeltaPx);
	void SelectFinalButton(int32 Index);
	void ActivateSelectedFinalButton();
	void KeepPlaying();
	void ReplayCredits();
	void ReturnToMainMenu();

	/** Delegates for 3D-Welt / Quests to bind custom horizon/ring animations in addition to built-in actor toggling. */
	FOnOutpostHorizonSwitch OnHorizonSwitchActivated;
	FOnOutpostApproachRing OnApproachRingActivated;
	FOnOutpostEndingAction OnKeepPlayingChosen;

private:
	UWorld* GetEndingWorld() const;
	void EnsureWidgetAttached();
	void RemoveWidget();
	void LoadSlideTextures();
	void UpdateEndingCamera(bool bInstant = false);
	void RestorePlayerCamera();
	void ApplyHorizonSwitchToWorld(FName SwitchName);
	void ApplyApproachRingToWorld(int32 RingIndex);
	void ProcessTriggeredEvents(const TArray<FName>& NewSwitches, const TArray<int32>& NewRings);
	void EnsureDialogFinishHook(UWorld* World);
	void ClearDialogFinishHook();
	void HandlePlayerDialogLineFinished(const FString& PlayerKey, FName LineId, bool bWasSkipped);
	void ResumeDialogIfPausedForHorizon();
	void AcknowledgeEndingSeenOnQuestSubsystem();
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostEndingUiConfig Config;
	mutable FOutpostEndingSequencer Sequencer;
	TArray<FString> CreditsLines;
	TArray<FOutpostEndingCreditRow> CreditsRows;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedSlideTextures;
	TArray<FSlateBrush> SlideBrushes;

	double SavedPlaytimeSeconds = 0.0;
	int32 SavedCompletedQuests = 0;
	int32 SavedCompletedSideQuests = 0;
	int32 SavedTotalSideQuests = 0;

	FString ActivePlayerKey;
	FName LastObservedDialogLineId = NAME_None;
	FName ActiveRoofLineId = NAME_None;
	uint32 ActiveRoofLineSerial = 0;
	FString ActiveRoofSpeaker;
	FString ActiveRoofSubtitleText;
	bool bPausedDialogForHorizon = false;
	bool bCastPlacedOnRoof = false;
	bool bCastFacingHorizon = false;
	bool bDismissedForCurrentRun = false;

	TWeakObjectPtr<UWorld> ActiveWorld;
	TWeakObjectPtr<UOutpostDialogSubsystem> HookedDialogSubsystem;
	FDelegateHandle PlayerDialogFinishedHandle;
	TArray<TWeakObjectPtr<AOutpostNpc>> PlacedCastNpcs;

	TWeakObjectPtr<ACameraActor> EndingCamera;
	TWeakObjectPtr<AActor> PreviousViewTarget;
	FDelegateHandle WorldTearDownHandle;

	TSharedPtr<SOutpostEndingWidget> Widget;
	TSharedPtr<FOutpostEndingInputProcessor> InputProcessor;
	TWeakObjectPtr<UGameViewportClient> AttachedViewport;
};
