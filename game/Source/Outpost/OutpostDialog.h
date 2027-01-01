#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostDialog.generated.h"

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
	UPROPERTY() float DurationSeconds = 0.f;
	UPROPERTY() float RemainingSeconds = 0.f;
	UPROPERTY() uint32 Serial = 0;

	bool IsActive() const { return !LineId.IsNone() && RemainingSeconds > 0.f; }
};

/** Pure, unit-testable dialog timing, priority, cooldown and subtitle rules. */
namespace OutpostDialogRules
{
	inline constexpr int32 PriorityCallout = 20;
	inline constexpr int32 PriorityQuest = 80;
	inline constexpr int32 PriorityCritical = 100;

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

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostDialogLineFinished, FName /*LineId*/, bool /*bWasSkipped*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostPlayerDialogLineFinished, const FString& /*PlayerKey*/, FName /*LineId*/, bool /*bWasSkipped*/);

/**
 * Non-blocking runtime dialog queue and subtitle controller.
 * Plays per-line WAV files from Content/Sounds/ when present, otherwise sizes subtitle duration by text length.
 * Respects priority, callout suppression during quest lines, and per-line/global cooldowns.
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
	 * Per-player dialog trigger: quest/story lines run strictly in PlayerKey's own channel (progress, finish & skip
	 * isolated per player), while combat callouts remain shared.
	 */
	int32 TriggerDialogForPlayer(const FString& PlayerKey, const FString& TriggerOrLineId, bool bRadioOverride = false);

	/** Skips ONLY PlayerKey's currently playing quest line (never skips other players' dialog). */
	void SkipCurrentLineForPlayer(const FString& PlayerKey);

	/** Returns true when LineId has finished (or been skipped) for PlayerKey specifically. */
	bool HasLineFinishedForPlayer(const FString& PlayerKey, FName LineId) const;

	/** Returns PlayerKey's active quest subtitle (or shared combat callout if no personal quest line is playing). */
	bool GetCurrentSubtitleForPlayer(const FString& PlayerKey, FOutpostDialogActiveSubtitle& OutSubtitle) const;

	/** Returns pending queued dialog lines for PlayerKey (used by I6a conversation UI to assemble multi-line safe-zone scenes). */
	void GetPendingQueueForPlayer(const FString& PlayerKey, TArray<FOutpostDialogLineDef>& OutQueue) const;

	/** Pauses/resumes automatic countdown on PlayerKey's personal dialog channel while I6a conversation UI drives pacing. */
	void SetPlayerConversationPaused(const FString& PlayerKey, bool bPaused);

	/** Fired when a line finishes naturally or is skipped on a specific player channel. */
	FOnOutpostPlayerDialogLineFinished& OnPlayerLineFinished() { return PlayerLineFinishedEvent; }

	/** Applies a server-replicated dialog broadcast on clients (discards expired lines for late joiners). */
	void ApplyReplicatedDialog(
		FName LineId,
		const FString& Speaker,
		const FString& TextEn,
		const FString& TextDe,
		int32 Priority,
		bool bRadio,
		float DurationSeconds,
		double ServerEndTimeSeconds,
		uint32 Serial);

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

	struct FPlayerDialogChannel
	{
		FOutpostDialogActiveSubtitle ActiveSubtitle;
		TArray<FQueuedLine> PendingQueue;
		TMap<FName, double> LastPlayedTimeByLine;
		TArray<FName> PlayedHistory;
		TSet<FName> FinishedHistory;
		bool bPausedByConversation = false;
	};

	void StartLine(const FOutpostDialogLineDef& Line, bool bRadioOverride, bool bBroadcastToQuestState);
	void StartLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bRadioOverride);
	void PlayLineAudioAndComputeDuration(const FOutpostDialogLineDef& Line, float& OutDurationSeconds, bool& bOutHasAudio) const;
	double NowSeconds() const;

	FOutpostDialogActiveSubtitle ActiveSubtitle;
	TArray<FQueuedLine> PendingQueue;
	TMap<FName, double> LastPlayedTimeByLine;
	TMap<FString, FPlayerDialogChannel> PlayerChannels;
	double LastCalloutTime = -1000.0;
	uint32 NextSerial = 1;
	uint32 LastAppliedReplicatedSerial = 0;
	TArray<FName> PlayedHistory;
	TSet<FName> FinishedHistory;
	FOnOutpostDialogLineFinished LineFinishedEvent;
	FOnOutpostPlayerDialogLineFinished PlayerLineFinishedEvent;
};
