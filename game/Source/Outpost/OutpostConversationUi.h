#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostConversationUi.generated.h"

class AActor;
class ACameraActor;
class FOutpostConversationInputProcessor;
class SOutpostConversationWidget;
class SWidget;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostConvLineCompleted, FName /*LineId*/, bool /*bWasSkipped*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostConvChoiceSelected, FName /*SceneId*/, FName /*LineId*/, FName /*ChoiceTag*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostConvFinished, FName /*SceneId*/, bool /*bCompletedNormally*/, bool /*bWasSkipped*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostConvProtectionChanged, bool /*bProtectedInConversation*/);

UENUM()
enum class EOutpostConvChoiceIcon : uint8
{
	Talk = 0,
	Accept = 1,
	Leave = 2,
	Gesture = 3,
};

/** One selectable reply or silent gesture (Spare never speaks; H2-14 offers Nod / Shake your head). */
USTRUCT()
struct FOutpostConversationChoice
{
	GENERATED_BODY()

	UPROPERTY() FName ChoiceTag = NAME_None;
	UPROPERTY() FString LabelEn;
	UPROPERTY() FString LabelDe;
	UPROPERTY() FString SubLabelEn;
	UPROPERTY() FString SubLabelDe;
	UPROPERTY() EOutpostConvChoiceIcon Icon = EOutpostConvChoiceIcon::Talk;
	/** True when picking this choice ends the conversation immediately (e.g. accept / decline side quest). */
	UPROPERTY() bool bEndsConversation = false;
	/** True for "decline / leave" choices where the quest is NOT accepted. */
	UPROPERTY() bool bDeclinesQuest = false;
	/** Optional line index to jump to inside the scene (INDEX_NONE = advance to next line). */
	UPROPERTY() int32 NextLineIndex = INDEX_NONE;
};

/** One spoken beat in a safe-zone conversation scene. */
USTRUCT()
struct FOutpostConversationLine
{
	GENERATED_BODY()

	UPROPERTY() FName LineId = NAME_None;
	UPROPERTY() FString SpeakerId;
	UPROPERTY() FString SpeakerNameEn;
	UPROPERTY() FString SpeakerNameDe;
	UPROPERTY() FString TextEn;
	UPROPERTY() FString TextDe;
	/** Duration of recorded voice WAV, or <= 0 to estimate from word count automatically. */
	UPROPERTY() float VoiceDurationSeconds = 0.f;
	/** Optional world actor to frame with the conversation camera (upper body / chest framing until U4 heads exist). */
	TWeakObjectPtr<AActor> SpeakerActor;
	/** Optional choices shown on the right after 0.35 s (Auto pauses here). */
	UPROPERTY() TArray<FOutpostConversationChoice> Choices;
};

/** Full description of an interactive safe-zone conversation scene. */
USTRUCT()
struct FOutpostConversationScene
{
	GENERATED_BODY()

	UPROPERTY() FName SceneId = NAME_None;
	UPROPERTY() bool bIsMainStory = true;
	/** True for safe-zone side quests where B/Esc may leave the conversation early. */
	UPROPERTY() bool bAllowEarlyExit = false;
	/** Optional 1-sentence summary shown briefly if the player skipped a main scene. */
	UPROPERTY() FString SkipSummaryEn;
	UPROPERTY() FString SkipSummaryDe;
	/** Optional primary NPC actor monitored for distance / death abort checks. */
	TWeakObjectPtr<AActor> AnchorActor;
	UPROPERTY() TArray<FOutpostConversationLine> Lines;
};

/** One recorded entry in the in-conversation log (View / Log button). */
struct FOutpostConversationLogEntry
{
	FString SpeakerEn;
	FString SpeakerDe;
	FString TextEn;
	FString TextDe;
	bool bIsPlayerAction = false;
};

USTRUCT()
struct FOutpostConvColorsConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> BottomShade = { 0.031f, 0.027f, 0.024f, 0.84f };
	UPROPERTY() TArray<float> PanelBg = { 0.059f, 0.055f, 0.049f, 0.94f };
	UPROPERTY() TArray<float> Border = { 0.435f, 0.400f, 0.345f, 1.f };
	UPROPERTY() TArray<float> Ink = { 0.941f, 0.902f, 0.808f, 1.f };
	UPROPERTY() TArray<float> InkBright = { 1.f, 0.965f, 0.863f, 1.f };
	UPROPERTY() TArray<float> Dim = { 0.710f, 0.667f, 0.569f, 1.f };
	UPROPERTY() TArray<float> Gold = { 1.f, 0.776f, 0.361f, 1.f };

	static FLinearColor ToLinear(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]); }
		if (Rgba.Num() == 3) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f); }
		return Fallback;
	}
};

USTRUCT()
struct FOutpostConvLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostConversationUiConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() float AutoPostLinePauseSeconds = 0.5f;
	UPROPERTY() float ChoiceRevealDelaySeconds = 0.35f;
	UPROPERTY() float SkipSummaryDurationSeconds = 4.5f;
	UPROPERTY() float MaxSpeakerDistanceCm = 750.f;
	UPROPERTY() FOutpostConvColorsConfig Colors;
	UPROPERTY() TArray<FOutpostConvLocEntry> Localization;
};

/**
 * Pure, unit-testable state machine for I6a conversations:
 * Auto (+0.5 s pause after voice/text, pauses on choices), Skip (jumps to next choice or end while
 * firing every skipped line's quest callbacks and logging it), Log, and H2-14 Spare gestures.
 */
struct FOutpostConversationStateMachine
{
	bool bActive = false;
	bool bAutoAdvance = true;
	bool bLogOpen = false;
	bool bWasSkipped = false;
	int32 CurrentLineIndex = 0;
	int32 SelectedChoiceIndex = 0;
	float LineElapsedSeconds = 0.f;
	float CurrentLineDurationSeconds = 2.1f;

	FOutpostConversationScene Scene;
	TArray<FOutpostConversationLogEntry> LogEntries;

	void Start(const FOutpostConversationScene& InScene, float PostPauseSeconds);
	void Reset();
	const FOutpostConversationLine* GetCurrentLine() const;
	bool CurrentLineHasChoices() const;
	bool AreChoicesVisible(float RevealDelaySeconds) const;
	float GetAutoProgress01() const;

	/** Advances timers; returns true if Auto advanced to the next line or ended the scene. */
	bool Tick(
		float DeltaSeconds,
		float PostPauseSeconds,
		TArray<FName>& OutCompletedLineIds,
		bool& bOutSceneFinished);

	/** Advances one line (E / A / click) when no choice is blocking. */
	bool AdvanceLine(
		float PostPauseSeconds,
		TArray<FName>& OutCompletedLineIds,
		bool& bOutSceneFinished);

	/** Selects choice at ChoiceIndex (or SelectedChoiceIndex). */
	bool SelectChoice(
		int32 ChoiceIndex,
		float PostPauseSeconds,
		FName& OutChosenTag,
		FName& OutLineId,
		bool& bOutSceneFinished,
		bool& bOutDeclinedQuest);

	/** Skips forward to the next line that has choices, or to the end, recording ALL skipped lines & firing their LineIds. */
	bool SkipToNextChoiceOrEnd(
		float PostPauseSeconds,
		TArray<FName>& OutSkippedLineIds,
		bool& bOutSceneFinished);

private:
	void EnterCurrentLine(float PostPauseSeconds);
};

/** Pure rules & helpers for I6a conversations. */
namespace OutpostConversationRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostConversationUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostConversationUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/**
	 * True ONLY for story/quest conversations explicitly marked SafeConversation at safe locations
	 * (never SubtitleOnly lines like H1 chant / H7-04, never combat callouts, never radio, never inside the Nest).
	 */
	bool ShouldUseCinematicConversation(
		bool bInSafeZone,
		bool bInNest,
		bool bIsRadio,
		bool bIsCallout,
		bool bIsSafeConversationMode = true);

	/** Computes line duration = (VoiceDuration > 0 ? VoiceDuration : Max(1.6, Words/2.6)) + PostPause (0.5 s). */
	float ComputeAutoLineDurationSeconds(const FString& Text, float VoiceDurationSeconds, float PostPauseSeconds = 0.5f);

	/** Builds the two silent Spare gesture choices for H2-14 (Lowe: "Are you my relief?"). */
	TArray<FOutpostConversationChoice> BuildH214SpareGestures();

	/** Computes a clean upper-body / chest camera transform looking at SpeakerLocation (fallback before U4 close-up heads). */
	FTransform ComputeSpeakerCameraTransform(const FVector& SpeakerLocation, const FRotator& SpeakerRotation);
}

/**
 * Pure-Slate subsystem for I6a safe-zone conversations: speaker camera blend, subtitles, Auto (+0.5 s),
 * Skip with full quest-consequence callbacks, Log overlay, right-aligned choices with left key badge,
 * full mouse/keyboard/controller support, and fail-safe abort on disconnect/death/walk-away/reload.
 */
UCLASS()
class UOutpostConversationSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostConversationSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/** Starts a safe-zone conversation scene for the local player (each squad member views it independently). */
	bool StartConversation(const FOutpostConversationScene& Scene);

	/**
	 * Connects I6a to the player's live UOutpostDialogSubsystem channel: when a safe-zone story/quest
	 * dialog starts for this player (non-radio, non-callout, outside Nest & combat, excluding H9 roof finale),
	 * promotes it into an interactive conversation scene bound to the server dialog channel.
	 */
	bool TrySyncFromDialogChannel(UWorld* World, const FString& OverridePlayerKey = FString());

	/** Immediately ends any active conversation and restores the player camera cleanly (disconnect, death, reload, walk-away). */
	void AbortConversation(const FString& Reason = TEXT("Aborted"));

	bool IsConversationActive() const { return Machine.bActive; }
	/** True while the local player is in a safe-zone conversation and must not take damage. */
	bool IsPlayerProtectedInConversation() const { return Machine.bActive; }
	bool IsLogOpen() const { return Machine.bActive && Machine.bLogOpen; }
	bool IsAutoEnabled() const { return Machine.bAutoAdvance; }
	TSharedPtr<SWidget> GetFocusWidget() const;

	const FOutpostConversationUiConfig& GetConfig() const { return Config; }
	const FOutpostConversationStateMachine& GetStateMachine() const { return Machine; }
	const FString& GetActiveSkipSummary() const { return ActiveSkipSummary; }

	// Player controls (keyboard, mouse, controller: A continue/confirm, Y auto, X skip, View log, B exit/close log)
	void HandleContinueOrConfirm();
	void HandleSelectChoice(int32 ChoiceIndex);
	void HandleNavigateChoice(int32 Delta);
	void HandleToggleAuto();
	void HandleSkip();
	void HandleToggleLog();
	void HandleBackOrLeave();

	FOnOutpostConvLineCompleted OnLineCompleted;
	FOnOutpostConvChoiceSelected OnChoiceSelected;
	FOnOutpostConvFinished OnConversationFinished;
	FOnOutpostConvProtectionChanged OnProtectionChanged;

private:
	void EnsureWidgetAttached();
	void RemoveWidget();
	void UpdateSpeakerCamera(bool bInstant = false);
	void RestorePlayerCamera();
	void FinishConversationInternal(bool bCompletedNormally, bool bWasSkipped);
	void DispatchCompletedLines(const TArray<FName>& LineIds, bool bSkipped);
	void SyncBoundConversationFromServer(float DeltaTime);
	void NotifyServerDialogLogOpen(bool bOpen);
	void ApplyDamageProtectionToLocalPlayer(bool bProtected);
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostConversationUiConfig Config;
	FOutpostConversationStateMachine Machine;
	FString ActiveSkipSummary;
	float SkipSummaryRemainingSec = 0.f;

	// Live binding to the local player's server-authoritative UOutpostDialogSubsystem channel
	bool bBoundToDialogChannel = false;
	FString BoundPlayerKey;
	FName BoundActiveLineId = NAME_None;
	uint32 BoundActiveLineSerial = 0;
	uint32 LastHandledDialogSerial = 0;
	bool bSceneHadAnchorActor = false;
	TWeakObjectPtr<UWorld> BoundWorld;

	TWeakObjectPtr<ACameraActor> ConversationCamera;
	TWeakObjectPtr<AActor> PreviousViewTarget;
	TWeakObjectPtr<AActor> LastFramedSpeaker;
	FDelegateHandle WorldTearDownHandle;

	TSharedPtr<SOutpostConversationWidget> Widget;
	TSharedPtr<FOutpostConversationInputProcessor> InputProcessor;
	TWeakObjectPtr<UGameViewportClient> AttachedViewport;
};
