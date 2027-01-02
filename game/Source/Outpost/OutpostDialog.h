#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostDialog.generated.h"

/** Presentation mode for a dialog line (I6a: safe-place scenes show camera conversation; combat/radio/nest stay subtitle-only). */
UENUM()
enum class EOutpostDialogSceneMode : uint8
{
	SubtitleOnly = 0,
	SafeConversation = 1,
};

/** Choice icon indicator matching interface/entscheidungen.md (Haken, Sprechblase, Tür, Figur/Geste). */
UENUM()
enum class EOutpostDialogChoiceIcon : uint8
{
	Confirm = 0,
	Ask = 1,
	Exit = 2,
	Gesture = 3,
};

/** One silent gesture / response option on a dialog line (e.g. H2-14 Nod / Shake your head). */
USTRUCT()
struct FOutpostDialogChoiceDef
{
	GENERATED_BODY()

	UPROPERTY() FName Id = NAME_None;
	UPROPERTY() EOutpostDialogChoiceIcon Icon = EOutpostDialogChoiceIcon::Gesture;
	UPROPERTY() FString LabelEn;
	UPROPERTY() FString LabelDe;
	UPROPERTY() FName GestureAnim = NAME_None;
	/** Optional follow-up dialog trigger played only when the player selects this choice (e.g. "Ask" / "Nachfragen"). */
	UPROPERTY() FString FollowUpTrigger;
};

/** One timed world scene-switch cue triggered when a line finishes (e.g. H9-11 -> h9_forbearance, h9_deep_kindness, h9_safe_arrival). */
struct FOutpostDialogSwitchCueDef
{
	FName SwitchName = NAME_None;
	float DelaySeconds = 0.f;
	TArray<float> RingOffsetsSeconds;
};

/** One spoken dialog line loaded from Content/Data/dialog.json. */
USTRUCT()
struct FOutpostDialogLineDef
{
	GENERATED_BODY()

	UPROPERTY() FName Id = NAME_None;
	UPROPERTY() FString Part;
	UPROPERTY() FString Speaker;
	UPROPERTY() FString TextEn;
	UPROPERTY() FString TextDe;
	UPROPERTY() FString DeStatus;
	UPROPERTY() FString Trigger;
	UPROPERTY() int32 SequenceOrder = 1;
	UPROPERTY() int32 Priority = 50;
	UPROPERTY() float CooldownSeconds = 0.f;
	UPROPERTY() bool bRadio = false;
	UPROPERTY() bool bCallout = false;
	UPROPERTY() FString Sound;
	UPROPERTY() EOutpostDialogSceneMode SceneMode = EOutpostDialogSceneMode::SubtitleOnly;
	UPROPERTY() FString SkipSummaryEn;
	UPROPERTY() FString SkipSummaryDe;
	UPROPERTY() float PostFinishHoldSeconds = 0.f;
	UPROPERTY() TArray<FOutpostDialogChoiceDef> Choices;

	/** Timed world scene switches fired when this line completes (e.g. H9-11 horizon beacons). */
	TArray<FOutpostDialogSwitchCueDef> OnFinishSwitches;

	/** Registered GameplayTag matching Trigger (populated on load). */
	FGameplayTag TriggerTag;
};

/** Parsed root structure of Content/Data/dialog.json. */
struct FOutpostDialogFile
{
	int32 Version = 1;
	float WordsPerSecond = 2.6f;
	float MinDurationSeconds = 1.6f;
	float MaxDurationSeconds = 9.0f;
	float CalloutGlobalCooldownSeconds = 60.0f;
	TArray<FOutpostDialogLineDef> Lines;
};

/** Snapshot of the currently active subtitle line (read by HUD / tests / replication). */
USTRUCT()
struct FOutpostDialogActiveSubtitle
{
	GENERATED_BODY()

	UPROPERTY() FName LineId = NAME_None;
	UPROPERTY() FString Speaker;
	UPROPERTY() FString TextEn;
	UPROPERTY() FString TextDe;
	UPROPERTY() int32 Priority = 0;
	UPROPERTY() bool bRadio = false;
	UPROPERTY() bool bCallout = false;
	UPROPERTY() bool bHasAudio = false;
	UPROPERTY() EOutpostDialogSceneMode SceneMode = EOutpostDialogSceneMode::SubtitleOnly;
	UPROPERTY() bool bWaitingForChoice = false;
	UPROPERTY() bool bHoldUntilAdvance = false;
	UPROPERTY() float DurationSeconds = 0.f;
	UPROPERTY() float RemainingSeconds = 0.f;
	UPROPERTY() uint32 Serial = 0;

	bool IsActive() const { return !LineId.IsNone() && (RemainingSeconds > 0.f || bWaitingForChoice || bHoldUntilAdvance); }
};

/** One chronological entry in the per-player conversation log (includes spoken, skipped lines, and Spare's silent gestures). */
struct FOutpostDialogLogEntry
{
	FName LineId = NAME_None;
	FString Speaker;
	FString TextEn;
	FString TextDe;
	bool bWasSkipped = false;
	bool bIsPlayerGesture = false;
	FName GestureAnim = NAME_None;
};

/** Read-only conversation state snapshot consumed by the Menu thread's I6a conversation UI. */
struct FOutpostDialogConversationSnapshot
{
	bool bInConversation = false;
	bool bIsSafeScene = false;
	bool bAutoAdvance = true;
	bool bLogOpenPaused = false;
	bool bWaitingForManualAdvance = false;
	bool bWaitingForChoice = false;
	bool bInPostFinishBeat = false;
	/** 0..1 progress ring for the 0.5-second Auto pause after a line finishes speaking. */
	float AutoRingProgress = 0.f;
	FOutpostDialogActiveSubtitle ActiveLine;
	TArray<FOutpostDialogChoiceDef> Choices;
	FString LastSkipSummaryEn;
	FString LastSkipSummaryDe;
	TArray<FOutpostDialogLogEntry> LogEntries;
};

/** Pure, unit-testable dialog timing, priority, cooldown and subtitle rules. */
namespace OutpostDialogRules
{
	inline constexpr int32 PriorityCallout = 20;
	inline constexpr int32 PriorityQuest = 80;
	inline constexpr int32 PriorityCritical = 100;
	/** I6a rule: Auto waits until voice/line duration ends, then exactly 0.5 seconds before advancing. */
	inline constexpr float AutoPostLineDelaySeconds = 0.5f;

	/** Parses dialog.json from disk into OutFile without touching Engine subsystems. */
	bool ParseDialogFile(const FString& FilePath, FOutpostDialogFile& OutFile, FString* OutError = nullptr);

	/** Estimates display duration from word count when no voice WAV exists for a line. */
	float ComputeTextDurationSeconds(const FString& Text, float WordsPerSecond, float MinSeconds, float MaxSeconds);

	/** Checks whether a 16-bit PCM WAV exists at FullPath and returns its duration in seconds. */
	bool TryReadWavDurationSeconds(const FString& FullPath, float& OutSeconds);

	/** Returns localized subtitle text (German for "de*", English otherwise). */
	FString SelectLocalizedText(const FString& TextEn, const FString& TextDe, const FString& CultureCode);

	/**
	 * Decides whether Candidate may start or enqueue given active playback and cooldown timestamps.
	 * Callouts are rejected while any non-callout quest line is playing or within global/line cooldown.
	 */
	bool CanAcceptLine(
		const FOutpostDialogLineDef& Candidate,
		bool bHasActiveLine,
		int32 ActivePriority,
		bool bActiveIsCallout,
		double NowSeconds,
		double LastCalloutTimeSeconds,
		double GlobalCalloutCooldownSeconds,
		double LastSameLineTimeSeconds);
}

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostDialogLineFinished, FName /*LineId*/, bool /*bWasSkipped*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostPlayerDialogLineFinished, const FString& /*PlayerKey*/, FName /*LineId*/, bool /*bWasSkipped*/);
DECLARE_MULTICAST_DELEGATE_FourParams(FOnOutpostPlayerDialogGesture, const FString& /*PlayerKey*/, FName /*LineId*/, FName /*ChoiceId*/, FName /*GestureAnim*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostHorizonBeaconSwitch, FName /*SwitchName*/, int32 /*StepIndex*/, const TArray<float>& /*RingOffsets*/);

/** Loads Content/Data/dialog.json once per GameInstance and registers GameplayTags and EN/DE localization. */
UCLASS()
class UOutpostDialogData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostDialogData* Find(const UObject* WorldContext);
	static const UOutpostDialogData& Get(const UObject* WorldContext);

	bool IsLoaded() const { return bLoaded; }
	const FOutpostDialogFile& File() const { return DialogFile; }
	const TArray<FOutpostDialogLineDef>& Lines() const { return DialogFile.Lines; }

	const FOutpostDialogLineDef* FindLineById(FName LineId) const;
	void FindLinesByTrigger(const FString& TriggerOrLineId, TArray<const FOutpostDialogLineDef*>& OutLines) const;
	void FindLinesByTag(const FGameplayTag& TriggerTag, TArray<const FOutpostDialogLineDef*>& OutLines) const;

	/** Resolves localized subtitle text via Unreal's FTextLocalizationManager ("Outpost.Dialog"). */
	FText GetLocalizedSubtitleText(FName LineId) const;

private:
	void RegisterTagsAndLocalization();

	bool bLoaded = false;
	FOutpostDialogFile DialogFile;
	TMap<FName, int32> IdToIndex;
	TMap<FName, TArray<int32>> TriggerToIndices;
};

/**
 * Runtime dialog queue, subtitle controller and I6a/I6c conversation flow engine.
 * - Safe-place conversations support Auto (0.5 s post-line ring), manual advance, Skip-to-choice/end with
 *   identical quest/switch consequences, Log pause, silent player gestures (H2-14), and clean abort safety.
 * - Combat callouts, radio and nest lines stay non-blocking subtitle-only.
 */
UCLASS()
class UOutpostDialogSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UOutpostDialogSubsystem* Find(const UObject* WorldContext);

	/** Triggers a dialog sequence by GameplayTag string or single line ID. Returns number of lines accepted. */
	int32 TriggerDialog(const FString& TriggerOrLineId, bool bRadioOverride = false);
	int32 TriggerDialogByTag(const FGameplayTag& TriggerTag, bool bRadioOverride = false);

	/**
	 * Per-player dialog trigger: quest/story lines run strictly in PlayerKey's own channel (progress, finish,
	 * Auto/Skip, gestures & log isolated per player), while combat callouts remain shared.
	 */
	int32 TriggerDialogForPlayer(const FString& PlayerKey, const FString& TriggerOrLineId, bool bRadioOverride = false);

	/** Single-line skip on PlayerKey's channel (advances only if ExpectedLineId/ExpectedSerial match when provided, never hitting the next line). */
	void SkipCurrentLineForPlayer(const FString& PlayerKey, FName ExpectedLineId = NAME_None, uint32 ExpectedSerial = 0);

	// --- Auftrag I6a / I6c conversation flow API (for Menu thread I6a & I6c) ---

	/** Advances current line manually (E / Space / Click / Controller A) when ExpectedLineId/ExpectedSerial match (never hits the next line). */
	bool AdvanceLineForPlayer(const FString& PlayerKey, FName ExpectedLineId = NAME_None, uint32 ExpectedSerial = 0);

	/**
	 * I6a Skip (X / Controller X): jumps to the next choice (e.g. H2-14) or the end of the sequence,
	 * firing ALL line-completion & scene-switch consequences identically to listening, recording every skipped
	 * line in LogEntries, and returning the 1-sentence summary.
	 */
	bool SkipToNextChoiceOrEndForPlayer(const FString& PlayerKey, FString* OutSummaryEn = nullptr, FString* OutSummaryDe = nullptr);

	/** Selects one of the active line's silent gestures/choices (e.g. H2-14: 0 = Nod, 1 = Shake your head). */
	bool SelectDialogChoiceForPlayer(const FString& PlayerKey, int32 ChoiceIndex);

	/** Toggles or sets remembered Auto-advance mode (default ON, waits 0.5 s after voice/line duration; pauses at choices). */
	void SetAutoAdvanceForPlayer(const FString& PlayerKey, bool bEnabled);
	bool ToggleAutoAdvanceForPlayer(const FString& PlayerKey);
	bool IsAutoAdvanceEnabledForPlayer(const FString& PlayerKey) const;

	/** Pauses/resumes conversation playback while the player inspects the conversation Log (L / View). */
	void SetConversationLogOpenForPlayer(const FString& PlayerKey, bool bOpen);

	/** Cleanly terminates any active conversation on disconnect, speaker death, walking away, reload, or cancel (never loses quest consequences). */
	void EndConversationCleanlyForPlayer(const FString& PlayerKey, FName Reason = NAME_None);

	/**
	 * Recovers a stalled or reloaded dialog sequence for PlayerKey from ResumeFromLineId (or the line immediately
	 * after it when bStartAfterLine is true), clearing any hung pause/log state and re-enabling Auto-advance so the
	 * sequence can finish naturally (e.g. H9 roof ending reaching H9-14).
	 */
	bool RestartDialogFromLineForPlayer(
		const FString& PlayerKey,
		const FString& TriggerOrLineId,
		FName ResumeFromLineId = NAME_None,
		bool bStartAfterLine = false);

	/** True when PlayerKey is currently in a safe-place camera conversation (untargetable/invulnerable while active). */
	bool IsPlayerInSafeConversation(const FString& PlayerKey) const;

	/** Returns the world origin where PlayerKey's current SafeConversation began (for walk-away abort check). */
	bool GetSafeConversationOrigin(const FString& PlayerKey, FVector& OutOriginCm) const;

	/** Fills complete conversation snapshot (line, Auto ring, choices, skip summary, log entries) for the Menu I6a UI. */
	void GetConversationSnapshotForPlayer(const FString& PlayerKey, FOutpostDialogConversationSnapshot& OutSnapshot) const;

	/** Returns true when LineId has finished (or been skipped) for PlayerKey specifically. */
	bool HasLineFinishedForPlayer(const FString& PlayerKey, FName LineId) const;

	/** Returns PlayerKey's active quest subtitle (or shared combat callout if no personal quest line is playing). */
	bool GetCurrentSubtitleForPlayer(const FString& PlayerKey, FOutpostDialogActiveSubtitle& OutSubtitle) const;

	/** Returns pending queued dialog lines for PlayerKey (used by I6a conversation UI to assemble multi-line safe-zone scenes). */
	void GetPendingQueueForPlayer(const FString& PlayerKey, TArray<FOutpostDialogLineDef>& OutQueue) const;

	/** Deprecated no-op: the server dialog channel is always the single authoritative clock in both solo and co-op. */
	void SetPlayerConversationPaused(const FString& PlayerKey, bool bPaused);

	/** Frame counter of the last engine-driven UOutpostDialogSubsystem::Tick call (used by automation tests ticking UI without World::Tick). */
	uint64 GetLastRealTickFrame() const { return LastRealTickFrame; }
	/** Advances the dialog clock from UI-only automation tests without stamping LastRealTickFrame. */
	void TickForAutomation(float DeltaTime);

	/** Fired when a line finishes naturally or is skipped on a specific player channel. */
	FOnOutpostPlayerDialogLineFinished& OnPlayerLineFinished() { return PlayerLineFinishedEvent; }

	/** Fired when Spare performs a silent gesture choice (e.g. H2-14 Nod / Shake your head). */
	FOnOutpostPlayerDialogGesture& OnPlayerDialogGesture() { return PlayerDialogGestureEvent; }

	/** Fired when a line's timed world switch triggers (e.g. H9-11 -> h9_forbearance, h9_deep_kindness, h9_safe_arrival). */
	FOnOutpostHorizonBeaconSwitch& OnHorizonBeaconSwitch() { return HorizonBeaconSwitchEvent; }

	/** Applies a server-replicated dialog broadcast on clients (discards expired lines for late joiners, keeps active choice lines alive). */
	void ApplyReplicatedDialog(
		FName LineId,
		const FString& Speaker,
		const FString& TextEn,
		const FString& TextDe,
		int32 Priority,
		bool bRadio,
		float DurationSeconds,
		double ServerEndTimeSeconds,
		uint32 Serial,
		bool bWaitingForChoice = false,
		bool bIsSafeConversation = false);

	/** Clears an expired personal quest subtitle on clients without touching active shared combat callouts. */
	void ClearReplicatedPersonalDialog();

	/** Fired when a line finishes naturally or is skipped (used e.g. to reveal H9 ending after H9-14). */
	FOnOutpostDialogLineFinished& OnLineFinished() { return LineFinishedEvent; }

	/** Returns true when LineId has already played and finished (or been skipped) in this session. */
	bool HasLineFinished(FName LineId) const { return FinishedHistory.Contains(LineId); }

	/** Skips the currently playing line immediately and advances to the next queued line if any. */
	void SkipCurrentLine();

	/** Clears active subtitle and queue (e.g. on quest reset). */
	void ResetDialogState();

	/** Current active subtitle snapshot for HUD or tests. */
	bool GetCurrentSubtitle(FOutpostDialogActiveSubtitle& OutSubtitle) const;
	bool HasActiveSubtitle() const { return ActiveSubtitle.IsActive(); }

	/** Formatted subtitle text in the active language (EN/DE), empty when idle. */
	FString GetActiveSubtitleFormatted() const;

	/** History of all line IDs that started playing in this world (used by headless verification tests). */
	const TArray<FName>& GetPlayedLineHistory() const { return PlayedHistory; }
	int32 GetQueuedLineCount() const { return PendingQueue.Num(); }

	/** Returns the active language code ("de" or "en") honoring outpost.DialogLang and FInternationalization. */
	static FString GetActiveLanguageCode();

private:
	struct FQueuedLine
	{
		FOutpostDialogLineDef Line;
		bool bRadioOverride = false;
	};

	struct FPendingSwitchCue
	{
		FOutpostDialogSwitchCueDef Cue;
		int32 StepIndex = 0;
		float RemainingDelaySeconds = 0.f;
	};

	struct FPlayerDialogChannel
	{
		FOutpostDialogActiveSubtitle ActiveSubtitle;
		FOutpostDialogLineDef ActiveLineDef;
		bool bHasActiveLineDef = false;
		bool bAutoAdvance = true;
		bool bLogOpenPaused = false;
		bool bWaitingForManualAdvance = false;
		bool bWaitingForChoice = false;
		bool bWaitingAutoDelay = false;
		float AutoDelayRemainingSeconds = 0.f;
		float PostFinishHoldRemainingSeconds = 0.f;
		FName PostFinishHoldLineId = NAME_None;
		uint32 PostFinishHoldSerial = 0;
		FVector ConversationOriginCm = FVector::ZeroVector;
		bool bHasConversationOrigin = false;
		TArray<FPendingSwitchCue> PendingSwitches;
		TArray<FQueuedLine> PendingQueue;
		TMap<FName, double> LastPlayedTimeByLine;
		TArray<FName> PlayedHistory;
		TSet<FName> FinishedHistory;
		TArray<FOutpostDialogLogEntry> LogEntries;
		FString LastSkipSummaryEn;
		FString LastSkipSummaryDe;
	};

	void StartLine(const FOutpostDialogLineDef& Line, bool bRadioOverride, bool bBroadcastToQuestState);
	void StartLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bRadioOverride);
	void CompleteActiveLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, bool bWasSkipped, bool bImmediateSwitches);
	void DispatchLineFinishSwitches(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bImmediate);
	void ExecuteSwitchCueNow(const FString& PlayerKey, const FOutpostDialogSwitchCueDef& Cue, int32 StepIndex);
	void AdvanceQueueForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel);
	void AppendLogEntry(FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bWasSkipped);
	void PlayLineAudioAndComputeDuration(const FOutpostDialogLineDef& Line, float& OutDurationSeconds, bool& bOutHasAudio) const;
	void TickInternal(float DeltaTime);
	double NowSeconds() const;

	FOutpostDialogActiveSubtitle ActiveSubtitle;
	TArray<FQueuedLine> PendingQueue;
	TMap<FName, double> LastPlayedTimeByLine;
	TMap<FString, FPlayerDialogChannel> PlayerChannels;
	double LastCalloutTime = -1000.0;
	double AccumulatedTickSeconds = 0.0;
	uint32 NextSerial = 1;
	uint32 LastAppliedReplicatedSerial = 0;
	uint64 LastRealTickFrame = MAX_uint64;
	TArray<FName> PlayedHistory;
	TSet<FName> FinishedHistory;
	FOnOutpostDialogLineFinished LineFinishedEvent;
	FOnOutpostPlayerDialogLineFinished PlayerLineFinishedEvent;
	FOnOutpostPlayerDialogGesture PlayerDialogGestureEvent;
	FOnOutpostHorizonBeaconSwitch HorizonBeaconSwitchEvent;
};
