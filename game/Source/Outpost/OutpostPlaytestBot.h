#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "HAL/CriticalSection.h"
#include "InputCoreTypes.h"
#include "Math/RandomStream.h"
#include "Misc/OutputDevice.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostPlaytestBot.generated.h"

#if !UE_BUILD_SHIPPING

class AOutpostCharacter;
class AOutpostEnemy;
class AOutpostLift;
class APlayerController;
class FOutpostInputRouterCore;
class UOutpostInputRouter;
class UOutpostSettings;
struct FOutpostActionBinding;
struct FOutpostQuestObjectiveDef;
struct FOutpostReplicatedQuestSummary;

/** Playtest scenario presets for Auftrag Q2. */
enum class EOutpostPlaytestVariant : uint8
{
	Normal = 0,
	PoorPlayer = 1,
	MidRunSaveReload = 2,
	Coop75ms = 3,
	/** Full H1-H9 campaign audit: 45% hit rate, 1 death & 1 reload per quest, 1 intentional loss against each boss. */
	FullCampaignAudit = 4,
};

/** Tunable human-like playtest bot configuration (all randomness derived from Seed). */
struct FOutpostPlaytestBotConfig
{
	EOutpostPlaytestVariant Variant = EOutpostPlaytestVariant::Normal;
	int32 Seed = 20270101;
	int32 PlayerSlotIndex = 0;

	// Human capability parameters (configurable via CLI / CVar / console command; default 45% hit rate)
	float MoveSpeedScale = 0.92f;
	float SprintDistanceThresholdCm = 1150.f;
	float TurnSpeedDegPerSec = 135.f;
	float TargetHitRate = 0.45f;
	float AimJitterDegrees = 2.8f;
	float MissOffsetDegrees = 6.8f;
	float FireConeDegrees = 8.5f;
	float ReactionDelaySeconds = 0.24f;
	float DodgeChance = 0.72f;
	float DodgeTriggerDistanceCm = 300.f;
	float ReloadAtAmmoFraction = 0.22f;
	float BurstMinSeconds = 0.45f;
	float BurstMaxSeconds = 1.05f;
	float BurstPauseSeconds = 0.22f;
	float HesitationChancePerSec = 0.015f;
	float AimLeadSeconds = 0.14f;

	// Variant & run control parameters
	bool bSaveAndReloadMidRun = false;
	int32 ReloadAfterCompletedObjectives = 8;
	/** Full-campaign audit switches (enabled automatically by FullCampaignAudit / 'volltest' / 'audit'). */
	bool bTestDeathPerQuest = false;
	bool bTestReloadPerQuest = false;
	bool bTestLoseEachBoss = false;
	/** Optional toggleable side-quest pass (OFF by default so main-quest timing stays comparable). */
	bool bIncludeSideQuests = false;
	int32 SimulatedPingMs = 0;
	int32 SimulatedPingVarianceMs = 0;
	int32 CoopPartyId = 0;
	float StuckAlertThresholdSeconds = 20.0f;
	float AbortOnStuckSeconds = 90.0f;
	float MaxRunDurationSeconds = 2700.0f; // 45 min hard safety cap
	bool bAutoDismissMenu = true;
	bool bQuitOnFinish = false;
	FString ReportOutputPath;

	static FOutpostPlaytestBotConfig MakePreset(EOutpostPlaytestVariant InVariant, int32 InSeed = 20270101, int32 InSlot = 0);
	static bool ParseVariantName(const FString& Name, EOutpostPlaytestVariant& OutVariant);
	static FString VariantToString(EOutpostPlaytestVariant InVariant);
	/** Parses CLI arguments (-PlaytestBot, -BotVariant=..., -BotSeed=..., etc.). Returns true if -PlaytestBot was requested. */
	static bool ParseFromCommandLine(const TCHAR* CmdLine, FOutpostPlaytestBotConfig& OutConfig);
};

struct FOutpostBotObjectiveRecord
{
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	FString LabelEn;
	FString ObjectiveType;
	double StartSeconds = 0.0;
	double EndSeconds = 0.0;
	double DurationSeconds = 0.0;
	double NetDurationSeconds = 0.0;
	bool bCompleted = false;
	int32 DeathsDuring = 0;
	int32 ShotsFiredDuring = 0;
	int32 ReloadsDuring = 0;
	int32 StuckCountDuring = 0;
};

struct FOutpostBotQuestRecord
{
	FName QuestId = NAME_None;
	FString TitleEn;
	double StartSeconds = 0.0;
	double EndSeconds = 0.0;
	double GrossDurationSeconds = 0.0;
	double NetDurationSeconds = 0.0;
	bool bCompleted = false;
	int32 DeathsDuring = 0;
	int32 ReloadsDuring = 0;
	bool bIntentionalDeathTested = false;
	bool bReloadTested = false;
};

struct FOutpostBotBossFightRecord
{
	FString BossId; // "porter" or "broodmother"
	FString DisplayName;
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	double TargetMinSeconds = 120.0; // 120s Porter, 180s Brood Mother
	double WinningAttemptSeconds = 0.0;
	double TotalFightSeconds = 0.0;
	int32 Attempts = 0;
	int32 Losses = 0;
	bool bIntentionalLossTested = false;
	bool bCompleted = false;
	bool bMeetsDurationGoal = false;
	int32 EndMagazine = 0;
	int32 EndReserve = 0;
};

struct FOutpostBotCombatAmmoRecord
{
	double TimeSeconds = 0.0;
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	FString ContextLabel;
	int32 ActiveWeaponIndex = 0;
	FString ActiveWeaponId;
	int32 Magazine = 0;
	int32 Reserve = 0;
	int32 ShotsFiredInFight = 0;
	int32 ReloadsInFight = 0;
};

struct FOutpostBotLogEntry
{
	double FirstTimeSeconds = 0.0;
	FString Verbosity; // "Error" or "Warning"
	FString Category;
	FString Message;
	int32 Count = 1;
};

struct FOutpostBotDeathRecord
{
	double TimeSeconds = 0.0;
	FVector LocationCm = FVector::ZeroVector;
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	FString Cause;
	bool bIntentionalTestDeath = false;
};

struct FOutpostBotStuckRecord
{
	double StartTimeSeconds = 0.0;
	double DurationSeconds = 0.0;
	FVector PlayerLocationCm = FVector::ZeroVector;
	FVector TargetLocationCm = FVector::ZeroVector;
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	FString ObjectiveLabel;
	int32 ProgressCurrent = 0;
	int32 ProgressRequired = 0;
	FString Reason;
};

struct FOutpostBotReloadRecord
{
	double TimeSeconds = 0.0;
	FName QuestId = NAME_None;
	FName ObjectiveId = NAME_None;
	int32 CompletedObjectivesBefore = 0;
	FVector LocationCm = FVector::ZeroVector;
	bool bSaveSucceeded = false;
	bool bReloadTriggered = false;
	bool bProgressPreservedAfterReload = false;
};

struct FOutpostBotAmmoStats
{
	int32 ShotsFired = 0;
	int32 ShotsHit = 0;
	int32 ShotsWeakspot = 0;
	int32 ShotsKill = 0;
	int32 ReloadsStarted = 0;
	int32 WeaponSwaps = 0;
	int32 DodgesTriggered = 0;
	int32 InteractPresses = 0;
	int32 EmptyMagEvents = 0;
	int32 EndingWeaponIndex = 0;
	int32 EndingMagazine = 0;
	int32 EndingReserve = 0;

	float GetMeasuredHitRate() const
	{
		return ShotsFired > 0 ? static_cast<float>(ShotsHit) / static_cast<float>(ShotsFired) : 0.f;
	}
};

/** Full structured playtest run report serialized to both JSON and readable Markdown. */
struct FOutpostPlaytestBotReport
{
	FOutpostPlaytestBotConfig Config;
	FString Verdict; // "durchgespielt", "hängt bei <Quest>/<Obj>", or "abgebrochen (...)"
	bool bCompletedCampaign = false;
	bool bMeetsJam15MinRule = false;
	bool bMeetsPorter2MinGoal = false;
	bool bMeetsBroodMother3MinGoal = false;
	FName StuckQuestId = NAME_None;
	FName StuckObjectiveId = NAME_None;
	FString AbortReason;
	FString StuckScreenshotPath;
	FString StartedAtUtc;
	FString FinishedAtUtc;
	double TotalPlaytimeSeconds = 0.0;
	double BotPauseOverheadSeconds = 0.0;
	double SideQuestPlaytimeSeconds = 0.0;
	double NetPlaytimeSeconds = 0.0;
	int32 CompletedQuests = 0;
	int32 CompletedSideQuests = 0;
	int32 TotalQuests = 0;
	FOutpostBotAmmoStats Ammo;
	TArray<FOutpostBotQuestRecord> Quests;
	TArray<FOutpostBotObjectiveRecord> Objectives;
	TArray<FOutpostBotBossFightRecord> BossFights;
	TArray<FOutpostBotCombatAmmoRecord> CombatEndAmmo;
	TArray<FOutpostBotDeathRecord> Deaths;
	TArray<FOutpostBotStuckRecord> StuckSpots;
	TArray<FOutpostBotReloadRecord> Reloads;
	TArray<FOutpostBotLogEntry> LogErrorsAndWarnings;
	int32 TotalLogErrors = 0;
	int32 TotalLogWarnings = 0;

	/** Evaluates Jam 15-min rule (net playtime >= 900s + campaign completed) and both boss duration goals (Porter >= 120s, Brood Mother >= 180s). */
	void EvaluateGoals();
	FString ToJsonString() const;
	FString ToMarkdownString() const;
	bool WriteToFiles(const FString& PrimaryOutputPath, FString* OutJsonPath = nullptr, FString* OutMarkdownPath = nullptr) const;
};

/**
 * Pure gameplay input driver sending 100% real actions and analog sticks through FOutpostInputRouterCore.
 * Never teleports, never damages enemies directly, never forces objectives.
 */
class FOutpostBotInputDriver
{
public:
	void RefreshBindings(const UOutpostSettings* Settings);
	/** Releases single-frame pulsed actions from the previous tick so edge-triggered actions can fire again cleanly. */
	void BeginFrame(FOutpostInputRouterCore& Core);
	void SetActionHeld(FOutpostInputRouterCore& Core, FName ActionId, bool bHeld);
	void PulseAction(FOutpostInputRouterCore& Core, FName ActionId);
	void SetMoveStick(FOutpostInputRouterCore& Core, float Forward, float Right);
	void SetLookStick(FOutpostInputRouterCore& Core, float YawAxis, float PitchAxis, bool bInvertY);
	/** Computes LookStick X/Y in [-1, 1] to steer toward DeltaYawDeg/DeltaPitchDeg at TurnSpeedDegPerSec. */
	static FVector2f ComputeLookStickAxes(
		float DeltaYawDeg,
		float DeltaPitchDeg,
		float DeltaSeconds,
		float TurnSpeedDegPerSec,
		float EffectiveStickDegPerSec);
	/** Releases all actions and zeros both sticks cleanly so no input can stick when stopping. */
	void ReleaseAll(FOutpostInputRouterCore& Core);

	bool IsActionHeld(FName ActionId) const { return HeldActions.Contains(ActionId); }
	const FKey* FindKeyForAction(FName ActionId) const { return ActionToKey.Find(ActionId); }

private:
	static FVector2f InvertRadialDeadzone(const FVector2f& Desired, float Deadzone);

	TMap<FName, FKey> ActionToKey;
	TSet<FName> HeldActions;
	TSet<FName> PulsedActionsToRelease;
	bool bBindingsInitialized = false;
};

/**
 * Stateful, deterministic real-input playtest bot playing from H1 through H9 ending via UOutpostInputRouter and NavMesh.
 * Survives OpenLevel for the mid-run Save & Reload variant.
 */
class FOutpostPlaytestBot
{
public:
	FOutpostPlaytestBot();
	~FOutpostPlaytestBot();

	void StartRun(const FOutpostPlaytestBotConfig& InConfig, UWorld* InitialWorld);
	void StopRun(UWorld* World, const FString& Reason = TEXT("manuell gestoppt"));
	void Tick(UWorld* World, float DeltaSeconds);
	void HandleWorldCleanup(UWorld* World);
	void HandleWorldInitialized(UWorld* NewWorld);

	bool IsRunning() const { return bRunning; }
	bool NeedsTick() const { return bRunning || bPendingQuitAfterScreenshot; }
	bool IsFinished() const { return bFinished; }
	const FOutpostPlaytestBotConfig& GetConfig() const { return Config; }
	const FOutpostPlaytestBotReport& GetReport() const { return Report; }
	FString GetStatusSummary() const;

	/** Optional override hook for automated tests to intercept mid-run level reload without calling UGameplayStatics::OpenLevel. */
	TFunction<bool(UWorld*, const FOutpostBotReloadRecord&)> MidRunReloadOverrideForTests;

	/** Resolves the deterministic effective seed for a given base seed and slot index. */
	static int32 ComputeEffectiveSeed(int32 BaseSeed, int32 SlotIndex);

private:
	enum class EBotPhase : uint8
	{
		WaitingForWorld = 0,
		Playing = 1,
		WaitingAfterMidRunReload = 2,
		ListeningClosingDialog = 3,
		Finished = 4,
	};

	void ApplyNetworkSimulation(UWorld* World);
	void EnsureClientNavMeshIfNeeded(UWorld* World);
	void DismissMenusIfNeeded(UWorld* World);
	APlayerController* ResolveLocalController(UWorld* World) const;
	AOutpostCharacter* ResolveLocalCharacter(UWorld* World, APlayerController*& OutPC) const;
	FString ResolveLocalPlayerKey(UWorld* World, const APlayerController* PC, const AOutpostCharacter* Char) const;
	bool QueryActiveQuestSummary(UWorld* World, const FString& PlayerKey, FOutpostReplicatedQuestSummary& OutSummary) const;

	void UpdateTelemetry(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary, float DeltaSeconds);
	void TrackObjectiveTransitions(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary);
	void CloseCurrentObjectiveRecord(AOutpostCharacter* Char, bool bCompleted);
	void CloseCurrentQuestRecord(bool bCompleted);
	void RecordCombatEndAmmo(AOutpostCharacter* Char, FName QuestId, FName ObjectiveId, const FString& ContextLabel);
	void UpdateBossFightTracking(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary, float DeltaSeconds);
	bool HandleSafeConversation(UWorld* World, APlayerController* PC, const FString& PlayerKey, float DeltaSeconds);
	bool HandleLadderNavigation(
		UWorld* World,
		AOutpostCharacter* Char,
		UOutpostInputRouter* Router,
		const FVector& ObjectiveGoal,
		FVector& OutMoveGoal,
		bool& bOutClimbingControlHandled,
		FString& OutDiagHint);
	void StartLogCapture();
	void StopLogCapture();
	void FlushCapturedLogsIntoReport();
	FString DiagnoseDeathCause(UWorld* World, const AOutpostCharacter* Char) const;
	void UpdateStuckTracking(
		UWorld* World,
		const AOutpostCharacter* Char,
		const FOutpostReplicatedQuestSummary& Summary,
		const FVector& DesiredGoal,
		bool bExpectingStationaryWait,
		const FString& DiagnosticHint,
		float DeltaSeconds);

	AOutpostEnemy* SelectCombatTarget(
		UWorld* World,
		const AOutpostCharacter* Char,
		const FOutpostQuestObjectiveDef* ObjDef,
		bool bWaveActive,
		const FVector& WaveBreachPoint,
		bool& bOutHasLineOfSight) const;
	bool HasWeaponLineOfSight(UWorld* World, const AOutpostCharacter* Char, const AOutpostEnemy* Enemy) const;

	bool HandleLiftNavigation(
		UWorld* World,
		const AOutpostCharacter* Char,
		const FVector& ObjectiveGoal,
		FVector& OutMoveGoal,
		bool& bOutHoldInsideCabin,
		FString& OutDiagHint) const;

	void UpdateNavPath(UWorld* World, const AOutpostCharacter* Char, const FVector& Goal, float DeltaSeconds);
	FVector ComputeSteeringDirection(UWorld* World, const AOutpostCharacter* Char, const FVector& FallbackGoal) const;
	void DriveAimAndCombat(
		UWorld* World,
		AOutpostCharacter* Char,
		UOutpostInputRouter* Router,
		const UOutpostSettings* Settings,
		AOutpostEnemy* Target,
		bool bTargetHasLOS,
		const FVector& MoveDirWorld,
		float DeltaSeconds);
	void DriveMovementAndDodge(
		UWorld* World,
		AOutpostCharacter* Char,
		UOutpostInputRouter* Router,
		AOutpostEnemy* ThreatEnemy,
		const FVector& MoveDirWorld,
		float DistanceToGoal,
		bool bHoldPosition,
		bool bAllowSprint,
		float DeltaSeconds);

	bool TryTriggerMidRunSaveReload(UWorld* World, const AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary);
	void FinishRun(UWorld* World, bool bCompletedCampaign, const FString& VerdictText, const FString& Reason);
	FString ResolveDefaultReportPath() const;

	FOutpostPlaytestBotConfig Config;
	FOutpostPlaytestBotReport Report;
	FOutpostBotInputDriver InputDriver;
	FRandomStream Rng;

	EBotPhase Phase = EBotPhase::WaitingForWorld;
	bool bRunning = false;
	bool bFinished = false;
	bool bAppliedNetLag = false;
	bool bAppliedCoopParty = false;
	bool bLocalClientNavBuilt = false;
	bool bMidRunReloadDone = false;
	bool bMidRunReloadVerified = false;
	int32 CompletedObjectivesCount = 0;
	int32 ExpectedCompletedQuestsAfterReload = 0;
	FName ExpectedQuestAfterReload = NAME_None;
	FName ExpectedObjectiveAfterReload = NAME_None;
	float ReloadGraceTimer = 0.f;

	// Run timers
	double RunElapsedSeconds = 0.0;
	double BotPauseOverheadSeconds = 0.0;
	double LastObjectiveProgressSeconds = 0.0;
	float ClosingDialogWaitSeconds = 0.f;
	float WorldReadyWaitSeconds = 0.f;
	bool bPendingQuitAfterScreenshot = false;
	float PendingQuitDelaySeconds = 0.f;

	// Objective & quest tracking
	FName ActiveQuestId = NAME_None;
	FName ActiveObjectiveId = NAME_None;
	int32 LastObservedProgressCurrent = -1;
	int32 LastObservedCompletedQuests = -1;
	int32 CurrentObjectiveRecordIndex = INDEX_NONE;
	int32 CurrentQuestRecordIndex = INDEX_NONE;
	int32 FightStartShotsFired = 0;
	int32 FightStartReloads = 0;
	bool bWasInActiveCombat = false;

	// Full-campaign audit state (1 death & 1 reload per quest, 1 intentional loss per boss)
	TSet<FName> QuestsWithDeathTested;
	TSet<FName> QuestsWithReloadTested;
	TSet<FString> BossesWithLossTested;
	TSet<FName> CompletedSideQuestsInRun;
	bool bIntentionalDeathInProgress = false;
	bool bRespawningFromIntentionalDeath = false;
	float IntentionalDeathTimer = 0.f;
	FString ActiveBossFightId;
	double ActiveBossAttemptSeconds = 0.0;
	bool bActiveBossEngagedThisAttempt = false;
	float ConversationChoiceThinkTimer = 0.f;
	float LadderMountCooldown = 0.f;

	/** Thread-safe FOutputDevice capturing all Warnings and Errors emitted during a playtest run. */
	class FLogCaptureDevice : public FOutputDevice
	{
	public:
		explicit FLogCaptureDevice(const double* InElapsedSecondsPtr) : ElapsedSecondsPtr(InElapsedSecondsPtr) {}
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override;
		void CopyAndClear(TArray<FOutpostBotLogEntry>& OutEntries, int32& OutErrors, int32& OutWarnings);
		void Reset();

	private:
		FCriticalSection Mutex;
		const double* ElapsedSecondsPtr = nullptr;
		TArray<FOutpostBotLogEntry> Entries;
		TMap<FString, int32> KeyToIndex;
		int32 ErrorCount = 0;
		int32 WarningCount = 0;
	};
	TUniquePtr<FLogCaptureDevice> LogCapture;
	bool bLogCaptureRegistered = false;

	// Telemetry edge detection
	bool bWasAliveLastTick = true;
	int32 LastWeaponIndex = INDEX_NONE;
	int32 LastMagazine = -1;
	bool bWasReloadingLastTick = false;
	bool bWasDodgingLastTick = false;
	bool bPrimaryKnownDry = false;
	float LastHitMarkAge = 999.f;

	// Stuck tracking (> 20s)
	FVector StuckAnchorLocation = FVector::ZeroVector;
	bool bHasStuckAnchor = false;
	float StallTimerSeconds = 0.f;
	float ContinuousObjectiveStallSeconds = 0.f;
	bool bRecordedCurrentStall = false;
	float RecoveryManeuverTimer = 0.f;
	float RecoveryStrafeSign = 1.f;
	float InteractCooldownSeconds = 0.f;
	float HesitationTimerSeconds = 0.f;

	// Navigation path cache
	TArray<FVector> CachedPathPoints;
	int32 CachedPathIndex = 0;
	FVector CachedPathGoal = FVector::ZeroVector;
	float RepathTimerSeconds = 0.f;
	bool bLastPathValid = false;

	// Human combat & aim state (all driven by Rng)
	TWeakObjectPtr<AOutpostEnemy> LastTargetEnemy;
	float TargetReactionTimer = 0.f;
	float BurstTimerSeconds = 0.f;
	bool bInBurstFire = false;
	bool bCurrentBurstOnTarget = true;
	float BurstYawMissDeg = 0.f;
	float BurstPitchMissDeg = 0.f;
	float AimSwayPhase = 0.f;
	float StrafeSign = 1.f;
	float StrafeSwitchTimer = 0.f;
	float SemiAutoPulseTimer = 0.f;
	float DodgeReactionTimer = 0.f;
	bool bWaitingToDodge = false;
};

#endif // !UE_BUILD_SHIPPING

/**
 * GameInstance subsystem hosting the Q2 real-input Playtest Bot.
 * Completely disabled and never instantiated in Shipping builds (ShouldCreateSubsystem returns false).
 * Survives OpenLevel for MidRunSaveReload and isolates multiple PIE instances cleanly.
 */
UCLASS()
class UOutpostPlaytestBotSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UOutpostPlaytestBotSubsystem* Find(const UObject* WorldContext);

#if !UE_BUILD_SHIPPING
	bool StartPlaytest(const FOutpostPlaytestBotConfig& Config, UWorld* World = nullptr);
	void StopPlaytest(const FString& Reason = TEXT("manuell gestoppt"));
	bool IsPlaytestRunning() const;
	FOutpostPlaytestBot* GetBot() const { return Bot.Get(); }
#endif

private:
#if !UE_BUILD_SHIPPING
	void HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS);
	void HandleWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	TUniquePtr<FOutpostPlaytestBot> Bot;
	FOutpostPlaytestBotConfig PendingCliConfig;
	bool bHasPendingCliStart = false;
	FDelegateHandle PostWorldInitHandle;
	FDelegateHandle PreActorTickHandle;
	FDelegateHandle WorldCleanupHandle;
#endif
};
