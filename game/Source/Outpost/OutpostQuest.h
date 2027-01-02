#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Misc/Optional.h"
#include "OutpostDialog.h"
#include "OutpostSave.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "OutpostQuest.generated.h"

class AController;
class AOutpostCharacter;
class AOutpostEnemy;
class APlayerController;
class UOutpostDialogData;
class UOutpostGrayboxData;
class UPointLightComponent;

UENUM()
enum class EOutpostQuestTargetKind : uint8
{
	Point,
	SearchCircle,
};

UENUM()
enum class EOutpostQuestBookState : uint8
{
	Active,
	Completed,
};

UENUM()
enum class EOutpostObjectiveType : uint8
{
	ReachLocation,
	Interact,
	DefeatEnemies,
	CollectAndInstall,
	SurviveTime,
	TalkTo,
	BranchChoice,
	ShootingRange,
};

UENUM()
enum class EOutpostEffectType : uint8
{
	SetGate,
	SetCourtyardState,
	SetSceneSwitch,
	TriggerEvent,
	CoreWorldEvent,
	SpawnEnemies,
	TriggerDialog,
	TriggerLight,
	TriggerSound,
	StartWave,
	ResumeWave,
	AddWorldTag,
	AddPlayerTag,
	GrantItem,
	GrantWeaponSoul,
	StartQuest,
	ShowEnding,
};

/** One data-driven consequence executed on quest/objective/wave events. */
struct FOutpostQuestEffectDef
{
	EOutpostEffectType Type = EOutpostEffectType::TriggerDialog;
	FString Target;
	bool bBoolValue = true;
	/** Optional K1 flag for core_world_event: false = transient backdrop (e.g. overflight), never persisted or replayed on load. */
	bool bPersist = true;
	bool bRadioOverride = false;
	bool bAutoEquip = false;
	FString SightDefId;
	FName WaitForDialogLineId = NAME_None;
	int32 IntValue = 0;
	int32 PerExtraPlayer = 0;
	float FloatValue = 0.f;
	FString MarkerName;
	FVector Location = FVector::ZeroVector;
	bool bHasLocation = false;
	FLinearColor Color = FLinearColor::White;
	bool bHasColor = false;
	FString LabelEn;
	FString LabelDe;

	// Enemy spawn & placeholder miniboss/boss override fields
	FString EnemyId;
	FString EnemyTag;
	float SpreadRadiusCm = 200.f;
	FString OverrideName;
	float OverrideHealth = 0.f;
	float OverrideScale = 0.f;
	float OverrideSpeed = 0.f;
	float OverrideAttackDamage = 0.f;
	float OverrideAttackRange = 0.f;
	/** Optional explicit kill-soul override from quests.json (0 = use enemy default formula; > 0 forwarded to inventory). */
	int32 SoulValue = 0;
	/** Data-driven elite combat traits (e.g. N39 Known Offenders: Old Tin, The Choirboy, Mother's Help, Nine Lives). */
	bool bEliteBackShield = false;
	bool bEliteHighPitchTelegraph = false;
	float EliteReviveSeconds = 0.f;
	float EliteReviveCooldown = 0.f;
	int32 EliteMaxFleeCount = 0;
	/** When true on repeatable quests, repeat spawns suppress soul & personal loot to prevent farming exploits. */
	bool bSuppressLootAndSoul = false;
	bool bSuppressLootAndSoulOnRepeat = false;
	FVector GoalLocation = FVector::ZeroVector;
	bool bHasGoalLocation = false;
};

/** One action-based outcome branch for EOutpostObjectiveType::BranchChoice (e.g. N2 report vs. walk away). */
struct FOutpostQuestBranchDef
{
	FName Id = NAME_None;
	/** "interact" (press E at Location/InteractTag) or "reach_location" (walk into Location/RadiusCm). */
	FString Kind = TEXT("interact");
	FString LabelEn;
	FString LabelDe;
	FString MarkerName;
	FVector Location = FVector::ZeroVector;
	float RadiusCm = 450.f;
	FString InteractTag;
	EOutpostQuestTargetKind TargetKind = EOutpostQuestTargetKind::Point;
	float SearchRadiusCm = 0.f;
	FName MapLayer = FName(TEXT("outside"));
	TArray<FOutpostQuestEffectDef> OnChoose;
};

/** One difficulty tier for EOutpostObjectiveType::ShootingRange (e.g. N17 Top of the Board). */
struct FOutpostShootingRangeDifficultyDef
{
	int32 DifficultyIndex = 0;
	FName Id = NAME_None;
	FString LabelEn;
	FString LabelDe;
	int32 TargetCount = 30;
	float DurationSeconds = 60.f;
	int32 ScoreToBeat = 15;
	float TargetScale = 0.85f;
	int32 MaxSimultaneousTargets = 5;
	/** One-time first-clear rewards per difficulty (guarded by GrantedItemKeys; never repeatable-exploitable). */
	TArray<FOutpostQuestEffectDef> FirstClearRewards;
};

struct FOutpostQuestPartDef
{
	FName Id = NAME_None;
	FString LabelEn;
	FString LabelDe;
	FString MarkerName;
	FVector Location = FVector::ZeroVector;
	float RadiusCm = 350.f;
	EOutpostQuestTargetKind TargetKind = EOutpostQuestTargetKind::Point;
	float SearchRadiusCm = 0.f;
	FName MapLayer = FName(TEXT("outside"));
	/** Optional data-driven K1 core world event fired when this part is collected (e.g. gun_breech). */
	FName CoreEvent = NAME_None;
};

struct FOutpostProximityTriggerDef
{
	FName Id = NAME_None;
	FString MarkerName;
	FVector Location = FVector::ZeroVector;
	float RadiusCm = 600.f;
	/** Optional prior proximity trigger IDs that must already have fired before this trigger can activate. */
	TArray<FName> RequiredTriggers;
	/** Optional quest enemy tag that must have zero living enemies before this trigger can activate. */
	FString RequiredZeroLivingTag;
	TArray<FOutpostQuestEffectDef> Effects;
};

struct FOutpostHealthTriggerDef
{
	float Fraction = 0.5f;
	TArray<FOutpostQuestEffectDef> Effects;
};

struct FOutpostQuestObjectiveDef
{
	FName Id = NAME_None;
	EOutpostObjectiveType Type = EOutpostObjectiveType::ReachLocation;
	FString LabelEn;
	FString LabelDe;
	FString AlternativeHintEn;
	FString AlternativeHintDe;
	bool bHideInHud = false;
	FString MarkerName;
	FVector Location = FVector::ZeroVector;
	float RadiusCm = 500.f;
	/** Optional fallback interaction point (e.g. clock ladder base fallbackCm while upper walkway is primary). */
	FVector FallbackLocation = FVector::ZeroVector;
	float FallbackRadiusCm = 500.f;
	bool bHasFallbackLocation = false;
	EOutpostQuestTargetKind TargetKind = EOutpostQuestTargetKind::Point;
	float SearchRadiusCm = 0.f;
	FName MapLayer = FName(TEXT("outside"));
	FName ParallelGroup = NAME_None;

	FString InteractTag;
	FString SpeakerName;
	FString DialogTrigger;
	/** Optional dialog line ID that must finish (if dialog is currently playing) before OnStart/EncounterSpawns fire (e.g. H1-14 before first monster). */
	FName DeferStartUntilDialogLineId = NAME_None;

	FString EnemyTag;
	FString EnemyId;
	/** Optional enemy tag that also counts toward DefeatEnemies and must have 0 living enemies before completion. */
	FString RequiredClearEnemyTag;
	/** Optional proximity trigger IDs that must all have fired before a DefeatEnemies objective can complete. */
	TArray<FName> RequiredProximityTriggers;
	FString FirstKillDialogTrigger;
	FString FirstKillFollowUpDialogTrigger;
	FString FirstKillRequiredWeaponId;
	int32 RequiredCount = 1;

	TArray<FOutpostQuestPartDef> Parts;
	float DurationSeconds = 0.f;

	/** Optional camera/view-cone kill filter for DefeatEnemies (e.g. N16 Hold That Pose). */
	bool bRequireKillInViewCone = false;
	FVector ViewOriginLocation = FVector::ZeroVector;
	float ViewDirectionYaw = 0.f;
	float ViewHalfAngleDegrees = 55.f;
	float ViewRangeCm = 2400.f;

	/** Action-based decision branches for BranchChoice (e.g. N2, N23, N26, N31, N33, N34). */
	TArray<FOutpostQuestBranchDef> Branches;

	/** Target spawn points & difficulty tiers for ShootingRange (e.g. N17 Top of the Board). */
	TArray<FVector> RangeTargetSpots;
	TArray<FOutpostShootingRangeDifficultyDef> RangeDifficulties;

	FName WaveId = NAME_None;
	int32 WaveStageIndex = INDEX_NONE;

	TArray<FOutpostQuestEffectDef> EncounterSpawns;
	TArray<FOutpostProximityTriggerDef> ProximityTriggers;
	TArray<FOutpostHealthTriggerDef> HealthTriggers;
	TArray<FOutpostQuestEffectDef> OnStart;
	TArray<FOutpostQuestEffectDef> OnComplete;
	/** Optional data-driven K1 core events to reset when this boss encounter restarts/wipes (e.g. egg_group_0..3). */
	TArray<FName> ResetCoreEventsOnWipe;
};

struct FOutpostQuestGroupDef
{
	FName Id = NAME_None;
	FString Category;
	FString TitleEn;
	FString TitleDe;
	FString TitleStatus;
	bool bAnyOrder = true;
	FString OrderHintEn;
	FString OrderHintDe;
	FString GiverEn;
	FString GiverDe;
	FName GiverId = NAME_None;
	FString PlaceNameEn;
	FString PlaceNameDe;
	FName PlaceImageId = NAME_None;
	FString SummaryEn;
	FString SummaryDe;
	FString RewardEn;
	FString RewardDe;
	TArray<FName> MemberQuestIds;
};

struct FOutpostQuestDef
{
	FName Id = NAME_None;
	FName GroupId = NAME_None;
	FString TagString;
	FGameplayTag QuestTag;
	FString Category;
	FString TitleEn;
	FString TitleDe;
	FString TitleStatus;
	bool bAutoStart = true;
	bool bRepeatable = false;
	/** For repeatable quests: GrantItem/GrantWeaponSoul rewards are strictly first-clear only (never exploitable). */
	bool bFirstClearRewardsOnly = true;
	/** Optional giver/board offer point for non-autoStart side quests (and repeatable restarts). */
	bool bHasOffer = false;
	FVector OfferLocation = FVector::ZeroVector;
	float OfferRadiusCm = 450.f;
	FString OfferInteractTag;
	FString OfferDialogTrigger;
	FName OfferMapLayer = FName(TEXT("outside"));
	/** When true (e.g. N39 Known Offenders), spotting one of the quest's WorldAmbientSpawns reveals & starts the quest. */
	bool bAutoOfferOnSighting = false;
	float SightingRadiusCm = 2800.f;
	TArray<FOutpostQuestEffectDef> WorldAmbientSpawns;
	FString GiverEn;
	FString GiverDe;
	FName GiverId = NAME_None;
	FString PlaceNameEn;
	FString PlaceNameDe;
	FName PlaceImageId = NAME_None;
	FString SummaryEn;
	FString SummaryDe;
	FString RewardEn;
	FString RewardDe;
	FVector RespawnLocation = FVector::ZeroVector;
	float RespawnYaw = 0.f;
	bool bHasRespawnLocation = false;
	TArray<FName> AllOfPrerequisites;
	TArray<FName> AnyOfPrerequisites;
	TArray<FOutpostQuestEffectDef> OnStart;
	TArray<FOutpostQuestEffectDef> OnComplete;
	/** Models and character assets without which this quest would show placeholders (hidden in Shipping if any is missing). */
	TArray<FString> RequiredAssets;
	TArray<FOutpostQuestObjectiveDef> Objectives;
};

struct FOutpostWaveFrontDef
{
	FName Id = NAME_None;
	FString NameEn;
	FString NameDe;
	int32 BellStrokes = 1;
	FName GateId = NAME_None;
	TArray<FVector> SpawnPoints;
	FVector GoalPoint = FVector::ZeroVector;
};

struct FOutpostWaveSpawnDef
{
	FName FrontId = NAME_None;
	FString EnemyId;
	int32 BaseCount = 4;
	int32 PerExtraPlayer = 2;
	float SpawnIntervalSeconds = 1.5f;
	FString Tag;
};

struct FOutpostWaveStageDef
{
	int32 StageIndex = 0;
	FString NameEn;
	FString NameDe;
	int32 BellStrokes = 1;
	bool bPauseAfterStage = false;
	TArray<FOutpostQuestEffectDef> OnWarningEffects;
	TArray<FOutpostQuestEffectDef> OnStartEffects;
	TArray<FOutpostQuestEffectDef> OnCompleteEffects;
	TArray<FOutpostWaveSpawnDef> Spawns;
};

struct FOutpostWaveConfigDef
{
	FName Id = NAME_None;
	FString NameEn;
	FString NameDe;
	FVector BreachPoint = FVector::ZeroVector;
	float BreachRadiusCm = 550.f;
	int32 MaxBreaches = 8;
	int32 MaxConcurrentEnemies = 36;
	int32 MaxScaledPlayers = 6;
	float WaveAreaRadiusCm = 14000.f;
	FString SkipPausePlayerTag;
	float RetryDelaySeconds = 6.f;
	float ClockWarningSeconds = 10.f;
	FString ClockRepairTag;
	FString EastGunRepairTag;
	FString SpeakersRepairTag;
	FName EastGunFrontId = NAME_None;
	float EastGunKillIntervalSeconds = 2.2f;
	TArray<FOutpostWaveFrontDef> Fronts;
	TArray<FOutpostQuestEffectDef> OnFailEffects;
	TArray<FOutpostQuestEffectDef> OnWinEffects;
	TArray<FOutpostWaveStageDef> Stages;
};

struct FOutpostSupplyCrateContentDef
{
	FName Id = NAME_None;
	FName ItemId = NAME_None;
	FName EventName = NAME_None;
};

/** Data-driven interactive supply crate definition (e.g. supply_0..supply_3 in quests.json; zero hardcoded names in C++). */
struct FOutpostSupplyCrateDef
{
	FName Id = NAME_None;
	FName OpenEvent = NAME_None;
	FString LabelEn;
	FString LabelDe;
	FVector Location = FVector::ZeroVector;
	float RadiusCm = 320.f;
	TArray<FOutpostSupplyCrateContentDef> Contents;
};

struct FOutpostQuestFile
{
	int32 Version = 1;
	TArray<FName> EntryQuestIds;
	TArray<FOutpostQuestGroupDef> Groups;
	TArray<FOutpostWaveConfigDef> Waves;
	TArray<FOutpostQuestDef> Quests;
	TArray<FOutpostSupplyCrateDef> SupplyCrates;
};

/** One map/minimap/HUD target for a quest step: either an exact point or a search circle, with its map layer from ebenen.json. */
USTRUCT()
struct FOutpostQuestTargetInfo
{
	GENERATED_BODY()

	UPROPERTY() EOutpostQuestTargetKind Kind = EOutpostQuestTargetKind::Point;
	UPROPERTY() FVector LocationCm = FVector::ZeroVector;
	UPROPERTY() float SearchRadiusCm = 0.f;
	UPROPERTY() FName MapLayer = FName(TEXT("outside"));
	UPROPERTY() FString LabelEn;
	UPROPERTY() FString LabelDe;
};

/** Readable step row for the Questbook UI (with progress counter and map targets). */
struct FOutpostQuestBookStep
{
	FName QuestId = NAME_None;
	FName StepId = NAME_None;
	FString LabelEn;
	FString LabelDe;
	FString AlternativeHintEn;
	FString AlternativeHintDe;
	bool bCompleted = false;
	bool bActionable = false;
	int32 ProgressCurrent = 0;
	int32 ProgressRequired = 1;
	TArray<FOutpostQuestTargetInfo> Targets;
};

/** Readable quest or grouped-quest entry for the Questbook window (main and future side quests). */
struct FOutpostQuestBookEntry
{
	FName EntryId = NAME_None;
	FName Category = FName(TEXT("main"));
	EOutpostQuestBookState State = EOutpostQuestBookState::Active;
	bool bIsGroup = false;
	bool bAnyOrder = false;
	bool bRepeatable = false;
	/** 1..3 when tracked (shared across Questbook, HUD, Minimap and Map), 0 when not tracked. */
	int32 TrackSlot = 0;
	FString TitleEn;
	FString TitleDe;
	FString TitleStatus;
	FString OrderHintEn;
	FString OrderHintDe;
	FString GiverEn;
	FString GiverDe;
	FName GiverId = NAME_None;
	FString PlaceNameEn;
	FString PlaceNameDe;
	FName PlaceImageId = NAME_None;
	FString SummaryEn;
	FString SummaryDe;
	FString RewardEn;
	FString RewardDe;
	TArray<FName> MemberQuestIds;
	TArray<FOutpostQuestBookStep> Steps;
};

/** Compact tracked quest entry (slots 1..3) replicated to clients so Questbook, HUD, Minimap and Map share one numbering. */
USTRUCT()
struct FOutpostTrackedQuestRef
{
	GENERATED_BODY()

	UPROPERTY() int32 TrackSlot = 0;
	UPROPERTY() FName EntryId = NAME_None;
	UPROPERTY() bool bIsMain = true;
	UPROPERTY() FString TitleEn;
	UPROPERTY() FString TitleDe;
	UPROPERTY() FString ActiveStepEn;
	UPROPERTY() FString ActiveStepDe;
	UPROPERTY() int32 ProgressCurrent = 0;
	UPROPERTY() int32 ProgressRequired = 0;
	UPROPERTY() bool bHasTarget = false;
	UPROPERTY() FOutpostQuestTargetInfo PrimaryTarget;
};

/** Replicated state of the active Great Wave (readable by clients, HUD and late joiners). */
USTRUCT()
struct FOutpostReplicatedWaveState
{
	GENERATED_BODY()

	UPROPERTY() FName WaveId = NAME_None;
	UPROPERTY() bool bActive = false;
	UPROPERTY() bool bWarningPhase = false;
	UPROPERTY() bool bWaitingForResume = false;
	UPROPERTY() bool bFailed = false;
	UPROPERTY() bool bWon = false;
	UPROPERTY() int32 CurrentStageIndex = 0;
	UPROPERTY() int32 TotalStages = 0;
	UPROPERTY() int32 BellStrokes = 0;
	UPROPERTY() float WarningRemainingSeconds = 0.f;
	UPROPERTY() int32 BreachCount = 0;
	UPROPERTY() int32 MaxBreaches = 0;
	UPROPERTY() int32 RemainingEnemies = 0;
	UPROPERTY() float RetryRemainingSeconds = 0.f;
	UPROPERTY() int32 AttemptNumber = 0;
	/** Review a736475 Finding 9: visible wave failure notice replicated for HUD/subtitle display. */
	UPROPERTY() FString FailNoticeEn;
	UPROPERTY() FString FailNoticeDe;
};

/** Replicated lighting preset triggered by quest/wave effects (applied on clients and late joiners). */
USTRUCT()
struct FOutpostReplicatedLightState
{
	GENERATED_BODY()

	UPROPERTY() FName PresetName = NAME_None;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() bool bHasLocation = false;
	UPROPERTY() FLinearColor Color = FLinearColor::White;
	UPROPERTY() float Intensity = 7.f;
	UPROPERTY() uint32 Revision = 0;
};

/** Replicated campaign ending & credits readout (players keep playing in the finished outpost afterwards). */
USTRUCT()
struct FOutpostReplicatedEndingState
{
	GENERATED_BODY()

	UPROPERTY() bool bEnded = false;
	UPROPERTY() FName EndingId = NAME_None;
	UPROPERTY() FString TitleEn;
	UPROPERTY() FString TitleDe;
};

/** Replicated I6c ending horizon beacon state (lit sequentially after H9-11 and before H9-12). */
USTRUCT()
struct FOutpostEndingHorizonState
{
	GENERATED_BODY()

	UPROPERTY() bool bForbearanceLit = false;
	UPROPERTY() bool bDeepKindnessLit = false;
	UPROPERTY() bool bSafeArrivalLit = false;
	UPROPERTY() int32 LitCount = 0;
	/** Server world time when h9_safe_arrival lit (drives M_H9_Ring1..3 / Anflugring1..3 stagger offsets). */
	UPROPERTY() double SafeArrivalStartServerTime = 0.0;
	/** Stagger offsets in seconds for the 3 approach rings (0.0, 0.38, 0.76). */
	UPROPERTY() TArray<float> RingOffsetsSeconds;
};

/** Replicated dialog broadcast for clients & late joiners. */
USTRUCT()
struct FOutpostReplicatedDialogState
{
	GENERATED_BODY()

	UPROPERTY() FName LineId = NAME_None;
	UPROPERTY() FString Speaker;
	UPROPERTY() FString TextEn;
	UPROPERTY() FString TextDe;
	UPROPERTY() int32 Priority = 0;
	UPROPERTY() bool bRadio = false;
	UPROPERTY() bool bWaitingForChoice = false;
	UPROPERTY() bool bIsSafeConversation = false;
	UPROPERTY() float DurationSeconds = 0.f;
	UPROPERTY() double ServerEndTimeSeconds = 0.0;
	UPROPERTY() uint32 Serial = 0;
};

/** Per-player ending & completion summary for the Ending/Credits UI (Auftrag I5). */
USTRUCT()
struct FOutpostPlayerEndingInfo
{
	GENERATED_BODY()

	UPROPERTY() bool bEndingReached = false;
	UPROPERTY() bool bEndingSeen = false;
	UPROPERTY() FName EndingId = NAME_None;
	UPROPERTY() FString TitleEn;
	UPROPERTY() FString TitleDe;
	UPROPERTY() float PlaytimeSeconds = 0.f;
	UPROPERTY() int32 CompletedQuestCount = 0;
	UPROPERTY() int32 TotalQuestCount = 0;
	UPROPERTY() int32 CompletedSideQuestCount = 0;
	UPROPERTY() int32 TotalSideQuestCount = 0;
	UPROPERTY() TArray<FName> CompletedQuestIds;
};

/** Replicated party teammate snapshot for HUD "Linie" party display (safe display name + health, never exposes keys). */
USTRUCT()
struct FOutpostReplicatedPartyMember
{
	GENERATED_BODY()

	UPROPERTY() FString DisplayName;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float MaxHealth = 100.f;
	UPROPERTY() bool bIsLeader = false;
	UPROPERTY() bool bAlive = true;
	UPROPERTY() bool bDowned = false;
	UPROPERTY() bool bConnected = true;
	UPROPERTY() bool bIsSelf = false;
};

/** One currently actionable interactable target replicated for remote-client [E] prompts (KO1-6: hides collected H2b parts, shows all open side objectives). */
USTRUCT()
struct FOutpostReplicatedInteractTarget
{
	GENERATED_BODY()

	UPROPERTY() FName QuestId = NAME_None;
	UPROPERTY() FName ObjectiveId = NAME_None;
	UPROPERTY() FName PartId = NAME_None;
	/** 0 = active main quest, 1 = active side quest, 2 = available side quest offer (matches server E priority). */
	UPROPERTY() uint8 PriorityTier = 0;
	UPROPERTY() FVector LocationCm = FVector::ZeroVector;
	UPROPERTY() float RadiusCm = 350.f;
	UPROPERTY() FString LabelEn;
	UPROPERTY() FString LabelDe;
};

/** Compact per-player active objective summary replicated for HUD & map objective markers. */
USTRUCT()
struct FOutpostReplicatedQuestSummary
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerKey;
	UPROPERTY() int32 PartyId = 0;
	UPROPERTY() bool bIsPartyLeader = false;
	UPROPERTY() TArray<FOutpostReplicatedPartyMember> PartyMembers;
	UPROPERTY() bool bHasPendingPartyInvite = false;
	UPROPERTY() uint32 PendingInviteId = 0;
	UPROPERTY() FString PendingInviteFromName;
	UPROPERTY() float PendingInviteRemainingSeconds = 0.f;
	UPROPERTY() FName PrimaryQuestId = NAME_None;
	UPROPERTY() FName PrimaryObjectiveId = NAME_None;
	UPROPERTY() FString QuestTitleEn;
	UPROPERTY() FString QuestTitleDe;
	UPROPERTY() FString ObjectiveLabelEn;
	UPROPERTY() FString ObjectiveLabelDe;
	UPROPERTY() int32 ProgressCurrent = 0;
	UPROPERTY() int32 ProgressRequired = 0;
	UPROPERTY() FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY() bool bHasTargetLocation = false;
	UPROPERTY() EOutpostQuestTargetKind PrimaryTargetKind = EOutpostQuestTargetKind::Point;
	UPROPERTY() float PrimarySearchRadiusCm = 0.f;
	UPROPERTY() FName PrimaryMapLayer = FName(TEXT("outside"));
	UPROPERTY() bool bHideInHud = false;
	UPROPERTY() int32 ActiveQuestCount = 0;
	UPROPERTY() int32 CompletedQuestCount = 0;
	UPROPERTY() int32 TotalQuestCount = 0;
	UPROPERTY() int32 CompletedSideQuestCount = 0;
	UPROPERTY() int32 TotalSideQuestCount = 0;
	UPROPERTY() float PlaytimeSeconds = 0.f;
	UPROPERTY() TArray<FOutpostTrackedQuestRef> TrackedQuests;
	UPROPERTY() TArray<FOutpostReplicatedInteractTarget> ActionableInteractTargets;
	UPROPERTY() FOutpostReplicatedDialogState ActiveDialog;
	UPROPERTY() FOutpostEndingHorizonState EndingHorizon;
	UPROPERTY() bool bInSafeConversation = false;
	UPROPERTY() bool bCampaignEnded = false;
	UPROPERTY() bool bEndingSeen = false;
	UPROPERTY() bool bShouldShowEnding = false;
	UPROPERTY() FName EndingId = NAME_None;
	UPROPERTY() FString EndingTitleEn;
	UPROPERTY() FString EndingTitleDe;
	UPROPERTY() TArray<FName> ClaimedSupplyCrateIds;
};

/** Flat, pointer-free serializable save record for a single objective (ready for OutpostSave.*). */
USTRUCT()
struct FOutpostQuestObjectiveSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName ObjectiveId = NAME_None;
	UPROPERTY() bool bCompleted = false;
	UPROPERTY() int32 Count = 0;
	UPROPERTY() float ElapsedSeconds = 0.f;
	UPROPERTY() TArray<FName> CollectedParts;
	UPROPERTY() TArray<FName> FiredProximityTriggers;
	UPROPERTY() TArray<int32> FiredHealthTriggers;
	UPROPERTY() FName ChosenBranchId = NAME_None;
};

/** Flat, pointer-free serializable save record for one active quest. */
USTRUCT()
struct FOutpostActiveQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName QuestId = NAME_None;
	UPROPERTY() TArray<FOutpostQuestObjectiveSaveData> Objectives;
};

/** Flat, pointer-free serializable player quest snapshot (compatible with OutpostSave.* JSON/struct persistence). */
USTRUCT()
struct FOutpostPlayerQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerKey;
	UPROPERTY() int32 PartyId = 0;
	UPROPERTY() TArray<FName> CompletedQuestIds;
	UPROPERTY() TArray<FOutpostActiveQuestSaveData> ActiveQuests;
	UPROPERTY() TArray<FName> TrackedEntryIds;
	UPROPERTY() bool bHasSavedTrackState = false;
	UPROPERTY() bool bCampaignEnded = false;
	UPROPERTY() bool bEndingSeen = false;
	UPROPERTY() bool bPendingEnding = false;
	UPROPERTY() float PendingEndingElapsedSeconds = 0.f;
	UPROPERTY() FName EndingId = NAME_None;
	UPROPERTY() FName PendingEndingWaitLineId = NAME_None;
	UPROPERTY() FString EndingTitleEn;
	UPROPERTY() FString EndingTitleDe;
	UPROPERTY() float PlaytimeSeconds = 0.f;
	UPROPERTY() TArray<FString> PlayerTagNames;
	UPROPERTY() TArray<FString> WorldTagNames;
	UPROPERTY() TArray<FName> GrantedItemKeys;
	UPROPERTY() TArray<FName> PendingGrantKeys;
	UPROPERTY() TArray<FName> AppliedCoreEventNames;
	UPROPERTY() TArray<FName> ClaimedSupplyCrateIds;
	UPROPERTY() TMap<FName, int32> QuestCompletionCounts;
	UPROPERTY() TMap<FName, int32> ShootingRangeBestScores;
	UPROPERTY() TMap<FName, FName> RecordedBranchChoices;
};

/** Recorded world event trigger (dispatched to AOutpostEvents on server). */
struct FOutpostTriggeredWorldEvent
{
	FName EventName = NAME_None;
	int32 Count = 0;
	double TimeSeconds = 0.0;
};

/** Result of the headless automatic end-to-end core playthrough. */
struct FOutpostPlaythroughReport
{
	bool bSuccess = false;
	int32 StepsExecuted = 0;
	TArray<FName> CompletedQuestOrder;
	FName StuckQuestId = NAME_None;
	FName StuckObjectiveId = NAME_None;
	FString FailureReason;
};

/** Pure, unit-testable parsing, validation and scaling helpers for quests.json. */
namespace OutpostQuestRules
{
	inline constexpr int32 MaxTrackedQuests = 3;
	inline constexpr int32 MaxPartySize = 5;
	inline constexpr float PartyInviteRangeCm = 800.f;
	inline constexpr float PartyInviteTimeoutSeconds = 30.f;
	inline constexpr float PartyInviteDeclineCooldownSeconds = 60.f;
	inline constexpr float PartyInviteLookAtSeconds = 0.5f;
	inline constexpr float PartyShareProximityRadiusCm = 6000.f;
	inline constexpr float PartyShareMaxDeltaZCm = 1500.f;

	bool ParseQuestFile(const FString& FilePath, FOutpostQuestFile& OutFile, FString* OutError = nullptr);

	/** Validates DAG acyclicity, groups, map layers, target kinds, prerequisites, wave references, and cross-references. */
	bool ValidateQuestFile(
		const FOutpostQuestFile& File,
		const UOutpostGrayboxData* GrayboxData,
		const UOutpostDialogData* DialogData,
		TArray<FString>& OutErrors);

	/** Returns true when MapLayer matches one of the layers in karte/ebenen.json (outside, hall, nest). */
	bool IsValidMapLayer(FName MapLayer);

	/** Returns true when a required model/character package (/Game/...) or Content/... file exists on disk. */
	bool DoesRequiredAssetExist(const FString& AssetPath);

	/** Pure 2D+range cone check for view-constrained kills (e.g. N16 Hold That Pose camera frame). */
	bool IsPointInsideViewCone(
		const FVector& Point,
		const FVector& Origin,
		float DirectionYawDeg,
		float HalfAngleDeg,
		float MaxRangeCm);

	/**
	 * Applies a track/untrack request with the max-3 rule: when full, replaces the lowest tracked side quest,
	 * never a main quest. Main quests are ordered ahead of side quests so slots 1..3 remain consistent everywhere.
	 */
	bool ApplyTrackRequest(
		TArray<FName>& InOutTracked,
		FName EntryId,
		bool bTrack,
		TFunctionRef<bool(FName)> IsMainFn,
		FName* OutEvictedEntryId = nullptr);

	/** Reports which tracked side quest would be replaced if EntryId were tracked while full (for UI button preview). */
	bool FindTrackReplaceCandidate(
		const TArray<FName>& Tracked,
		FName EntryId,
		TFunctionRef<bool(FName)> IsMainFn,
		FName& OutReplacedEntryId);

	/** Computes scaled enemy spawn count for a wave spawn entry given active player count (>= 1). */
	int32 ComputeScaledWaveCount(int32 BaseCount, int32 PerExtraPlayer, int32 PlayerCount);

	/** Checks whether a quest's prerequisites (allOf and anyOf) are satisfied by CompletedQuests. */
	bool ArePrerequisitesMet(const FOutpostQuestDef& Quest, const TSet<FName>& CompletedQuests);

	/** Dispatches named animated world events (luke_oeffnen, raeumer_schieben, uhr_starten, glocke_schlagen, boden_brechen). */
	void DispatchNamedWorldEvent(UWorld* World, FName EventName, int32 Count, bool bBypassOnceFlag = false);

	/** Returns true for one-time world events tracked via UOutpostSaveSubsystem::SetFlag/HasFlag. */
	bool IsOneTimeWorldEvent(FName EventName);

	/** Returns the canonical save flag name for a one-time world event ("Event:<name>"). */
	FName MakeWorldEventFlagName(FName EventName);

	/** Compares two replicated quest summaries for real gameplay/UI changes (ignoring sub-second playtime drift) to avoid redundant network traffic. */
	bool AreReplicatedSummariesEqual(const FOutpostReplicatedQuestSummary& A, const FOutpostReplicatedQuestSummary& B);
}

DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostQuestbookChanged, const FString& /*PlayerKey*/);
DECLARE_MULTICAST_DELEGATE(FOnOutpostQuestStateChanged);
/** Fired for every data-driven K1 core world event (bInstant=true on load or late-join restore, false on live trigger). */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostCoreWorldEvent, FName /*EventName*/, bool /*bInstant*/);
/** Fired when a previously active K1 core world event is reverted/reset (e.g. h8_brood_release, egg_group_0..3 on Brood Mother restart). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostCoreWorldEventReset, FName /*EventName*/);
/** Fired whenever the I6c ending horizon beacons change (after H9-11, before H9-12). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostEndingHorizonChanged, const FOutpostEndingHorizonState& /*HorizonState*/);

/**
 * Replicated world actor holding quest world state, active wave state, lighting, ending and per-player HUD summaries.
 * Always relevant so late joiners receive the exact state immediately.
 */
UCLASS(NotBlueprintable)
class AOutpostQuestState : public AActor
{
	GENERATED_BODY()

public:
	AOutpostQuestState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static AOutpostQuestState* Find(const UWorld* World);

	void SetWorldTags(const FGameplayTagContainer& InTags);
	void SetWaveState(const FOutpostReplicatedWaveState& InWaveState);
	void SetLightState(const FOutpostReplicatedLightState& InLightState);
	void SetEndingState(const FOutpostReplicatedEndingState& InEndingState);
	void SetEndingHorizonState(const FOutpostEndingHorizonState& InHorizonState);
	void SetDialogState(const FOutpostReplicatedDialogState& InDialogState);
	void SetPlayerSummaries(const TArray<FOutpostReplicatedQuestSummary>& InSummaries);
	void SetAppliedCoreEvents(const TArray<FName>& InEvents, bool bInstantReplay = false);
	/** Replicates a one-shot, non-persistent K1 backdrop event (e.g. overflight) to currently connected clients without saving it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastTransientCoreWorldEvent(FName EventName);

	const FGameplayTagContainer& GetWorldTags() const { return WorldTags; }
	const FOutpostReplicatedWaveState& GetWaveState() const { return WaveState; }
	const FOutpostReplicatedLightState& GetLightState() const { return LightState; }
	const FOutpostReplicatedEndingState& GetEndingState() const { return EndingState; }
	const FOutpostEndingHorizonState& GetEndingHorizonState() const { return EndingHorizonState; }
	const FOutpostReplicatedDialogState& GetDialogState() const { return DialogState; }
	const TArray<FOutpostReplicatedQuestSummary>& GetPlayerSummaries() const { return PlayerSummaries; }
	const FOutpostReplicatedQuestSummary* FindPlayerSummary(const FString& PlayerKey) const;

	/** Replicated list of all data-driven K1 core world events applied in this session (ordered, deduplicated). */
	const TArray<FName>& GetAppliedCoreEvents() const { return AppliedCoreEvents; }
	bool HasCoreWorldEvent(FName EventName) const { return AppliedCoreEvents.Contains(EventName); }

	/** Fires on server updates and client OnRep_PlayerSummaries so HUD/Questbook/Minimap/Map refresh immediately. */
	FOnOutpostQuestStateChanged& OnQuestStateChanged() { return QuestStateChangedEvent; }

	/** Re-applies local player's personal quest dialog & notifies UI listeners (called on OnRep_PlayerSummaries and OnRep_OwnerPlayerId). */
	void RefreshLocalClientState();

	/**
	 * Small, stable K1 hook for AOutpostScene (Bau & Test):
	 * - Live trigger on server/clients fires with bInstant=false.
	 * - Savegame restore and late-join initial replication fire with bInstant=true (apply without playing animation).
	 */
	FOnOutpostCoreWorldEvent& OnCoreWorldEvent() { return CoreWorldEventDelegate; }

	/**
	 * Fires on server & clients whenever a previously active K1 core world event is reverted/reset
	 * (e.g. h8_brood_release and egg_group_0..3 when the Brood Mother encounter restarts so shells hide and egg clusters return).
	 */
	FOnOutpostCoreWorldEventReset& OnCoreWorldEventReset() { return CoreWorldEventResetDelegate; }

	/** Fires when the 3 I6c ending horizon beacons light up (h9_forbearance, h9_deep_kindness, h9_safe_arrival). */
	FOnOutpostEndingHorizonChanged& OnEndingHorizonChanged() { return EndingHorizonChangedEvent; }

protected:
	virtual void BeginPlay() override;

private:
	void ApplyLightStateLocally();
	void ApplyDialogStateLocally();
	void ApplyLocalPlayerDialogFromSummaries();
	void DispatchPendingCoreEvents(bool bInstant);

	UFUNCTION()
	void OnRep_LightState();

	UFUNCTION()
	void OnRep_DialogState();

	UFUNCTION()
	void OnRep_PlayerSummaries();

	UFUNCTION()
	void OnRep_AppliedCoreEvents();

	UFUNCTION()
	void OnRep_EndingHorizonState();

	UPROPERTY(Replicated)
	FGameplayTagContainer WorldTags;

	UPROPERTY(Replicated)
	FOutpostReplicatedWaveState WaveState;

	UPROPERTY(ReplicatedUsing = OnRep_LightState)
	FOutpostReplicatedLightState LightState;

	UPROPERTY(Replicated)
	FOutpostReplicatedEndingState EndingState;

	UPROPERTY(ReplicatedUsing = OnRep_EndingHorizonState)
	FOutpostEndingHorizonState EndingHorizonState;

	UPROPERTY(ReplicatedUsing = OnRep_DialogState)
	FOutpostReplicatedDialogState DialogState;

	UPROPERTY(ReplicatedUsing = OnRep_PlayerSummaries)
	TArray<FOutpostReplicatedQuestSummary> PlayerSummaries;

	UPROPERTY(ReplicatedUsing = OnRep_AppliedCoreEvents)
	TArray<FName> AppliedCoreEvents;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> DynamicEventLight;

	TSet<FName> NotifiedCoreEvents;
	bool bHasReceivedInitialCoreEvents = false;
	FOnOutpostQuestStateChanged QuestStateChangedEvent;
	FOnOutpostCoreWorldEvent CoreWorldEventDelegate;
	FOnOutpostCoreWorldEventReset CoreWorldEventResetDelegate;
	FOnOutpostEndingHorizonChanged EndingHorizonChangedEvent;
};

/** Loads Content/Data/quests.json once per GameInstance and registers GameplayTags. */
UCLASS()
class UOutpostQuestData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostQuestData* Find(const UObject* WorldContext);
	static const UOutpostQuestData& Get(const UObject* WorldContext);

	bool IsLoaded() const { return bLoaded; }
	const FOutpostQuestFile& File() const { return QuestFile; }
	const TArray<FOutpostQuestGroupDef>& Groups() const { return QuestFile.Groups; }
	const TArray<FOutpostQuestDef>& Quests() const { return QuestFile.Quests; }
	const TArray<FOutpostWaveConfigDef>& Waves() const { return QuestFile.Waves; }
	const TArray<FOutpostSupplyCrateDef>& SupplyCrates() const { return QuestFile.SupplyCrates; }

	const FOutpostQuestGroupDef* FindGroup(FName GroupId) const;
	const FOutpostQuestDef* FindQuest(FName QuestId) const;
	const FOutpostWaveConfigDef* FindWave(FName WaveId) const;
	const FOutpostSupplyCrateDef* FindSupplyCrate(FName CrateId) const;
	/** Counts quests belonging to category "main" (excluding side quests). */
	int32 CountMainQuests() const;

	/** Returns the Questbook/tracking entry ID for a quest (GroupId if grouped, otherwise QuestId). */
	static FName GetEntryIdForQuest(const FOutpostQuestDef& Def) { return !Def.GroupId.IsNone() ? Def.GroupId : Def.Id; }

	/** Resolves an optional graybox marker name to world position, falling back to FallbackLocation. */
	static FVector ResolveLocation(const UObject* WorldContext, const FString& MarkerName, const FVector& FallbackLocation);

private:
	void RegisterGameplayTags();

	bool bLoaded = false;
	FOutpostQuestFile QuestFile;
	TMap<FName, int32> GroupIdToIndex;
	TMap<FName, int32> QuestIdToIndex;
	TMap<FName, int32> WaveIdToIndex;
	TMap<FName, int32> SupplyCrateIdToIndex;
};

/**
 * Server-authoritative, fully data-driven quest, wave and multiplayer progress controller.
 * Knows no quest by name: all progression, objectives, prerequisites, waves and consequences come from quests.json.
 */
UCLASS()
class UOutpostQuestSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UOutpostQuestSubsystem* Find(const UObject* WorldContext);

	// --- Player lifecycle & multiplayer ---
	/** Resolves a stable player key surviving death and reconnect. */
	static FString ResolvePlayerKey(const AController* Controller);
	static FString ResolvePlayerKeyForCharacter(const AOutpostCharacter* Character);

	/** Registers or restores a player on the server (called automatically on PostLogin, or directly in tests). Never auto-enrolls into a party. */
	void RegisterOrRestorePlayer(const FString& PlayerKey, int32 DefaultPartyId = 0);
	void NotifyPlayerDisconnected(const FString& PlayerKey);
	void SetPlayerParty(const FString& PlayerKey, int32 NewPartyId);
	int32 GetPlayerParty(const FString& PlayerKey) const;

	// --- KO1-1: Simple 2-5 player party system (invite, accept/decline, leave, leader, reconnect persistence) ---
	bool InvitePlayerToParty(const FString& InviterKey, const FString& TargetKey, FString* OutReason = nullptr);
	bool RespondToPartyInvite(const FString& TargetKey, uint32 InviteId, bool bAccept);
	bool LeaveParty(const FString& PlayerKey);
	void SetPlayerDeclinePartyInvites(const FString& PlayerKey, bool bDecline);
	bool IsPlayerDecliningPartyInvites(const FString& PlayerKey) const;
	FString GetPartyLeader(int32 PartyId) const;
	int32 GetPartyMemberCount(int32 PartyId) const;
	bool HasPendingPartyInvite(const FString& TargetKey, FString* OutInviterKey = nullptr, uint32* OutInviteId = nullptr) const;
	static FString SanitizePlayerDisplayName(const FString& RawName, int32 FallbackIndex = 1);
	static FString ResolveSafePlayerDisplayName(const UWorld* World, const FString& PlayerKey, int32 FallbackIndex = 1);
	/** Returns a non-identifying log tag so raw PlayerKey / identity hashes never appear in logs (KO1-N9). */
	static FString RedactPlayerKeyForLog(const FString& PlayerKey);

	// --- Save/load integration with UOutpostSaveSubsystem (Offline & Online separated by UOutpostSaveSubsystem) ---
	bool ExportPlayerQuestSave(const FString& PlayerKey, FOutpostPlayerQuestSaveData& OutSave) const;
	bool ImportPlayerQuestSave(const FOutpostPlayerQuestSaveData& InSave, bool bReapplyWorldState = true);

	/** Serializes PlayerKey's current progress into FOutpostQuestProgressSave and persists it (plus world place) via UOutpostSaveSubsystem. */
	bool SavePlayerProgressToSaveSubsystem(const FString& PlayerKey);

	/** Restores PlayerKey's progress from UOutpostSaveSubsystem::GetQuestProgress() and synchronizes gates, courtyard, switches, clock and floor breach. */
	bool LoadPlayerProgressFromSaveSubsystem(const FString& PlayerKey, bool bRestoreWorldPlace = false);

	/** Enables or disables automatic writes to UOutpostSaveSubsystem on objective completion (enabled by default in non-dedicated-server play). */
	void SetAutoSaveEnabled(bool bInEnabled) { bAutoSaveEnabled = bInEnabled; }
	bool IsAutoSaveEnabled() const { return bAutoSaveEnabled; }

	/** Forces per-player server quest file persistence in standalone automation tests (mirrors UOutpostInventoryComponent). */
	void SetForcePerPlayerServerStorageForTests(bool bForce) { bForcePerPlayerServerStorageForTests = bForce; }
	bool UsePerPlayerServerStorage() const;
	static bool HasUniqueServerPlayerKey(const FString& PlayerKey);
	bool WasLastServerQuestLoadCorrupt() const { return bLastServerQuestLoadCorrupt; }

	/** Checks whether a saved world position/zone is reachable and valid for PlayerKey's current quest progress. */
	bool IsSavedLocationCompatibleWithProgress(const FString& PlayerKey, const FVector& PositionCm, FName Zone) const;

	/** Returns how many disk saves occurred in this world (for verifying we save per completed objective, not per kill). */
	int32 GetDiskSaveCount() const { return DiskSaveCount; }

	// --- Gameplay hooks (server authoritative) ---
	/** Called by AOutpostEnemy on death with all players who contributed damage. */
	void NotifyEnemyKilled(AOutpostEnemy* Enemy, const TArray<TWeakObjectPtr<AOutpostCharacter>>& Contributors);

	/** Called when a player presses Interact (or via outpost.Interact console command). Returns true if it progressed an objective. */
	bool NotifyPlayerInteract(AOutpostCharacter* Player, FName OptionalInteractTag = NAME_None);
	bool NotifyPlayerInteractByKey(const FString& PlayerKey, const FVector& Location, FName OptionalInteractTag = NAME_None);

	/** Review a736475 Finding 6: ground fallback interact (fallbackCm, e.g. clock ladder base) is OFF by default now that the ladder exists. */
	static void SetGroundFallbackInteractEnabled(bool bEnabled);
	static bool IsGroundFallbackInteractEnabled();
	/** True ONLY when ObjDef defines a fallback location AND ground fallback is explicitly enabled (so HUD & interaction agree). */
	static bool IsFallbackLocationActiveForHud(const FOutpostQuestObjectiveDef& ObjDef);

	// --- Auftrag K1: Generic core world events & data-driven supply crates (zero hardcoded event names) ---
	/** Fires any named core.json event on the server, replicates it to all clients & late joiners, and persists it. Never blocks quests. */
	bool TriggerCoreWorldEvent(FName EventName, bool bInstant = false);
	/** Reverts a previously triggered persistent K1 event (e.g. h8_brood_release, egg_group_0..3 on boss restart) across quest state and OutpostScene. */
	bool ResetCoreWorldEvent(FName EventName);
	/** Fires a transient, repeatable K1 backdrop event (e.g. overflight) live without saving it or replaying it to late joiners/reloads. */
	bool TriggerTransientCoreWorldEvent(FName EventName);
	bool HasCoreWorldEvent(FName EventName) const;
	void GetAppliedCoreWorldEvents(TArray<FName>& OutEvents) const { OutEvents = AppliedCoreWorldEvents; }
	FOnOutpostCoreWorldEvent& OnCoreWorldEvent() { return CoreWorldEventDelegate; }
	FOnOutpostCoreWorldEventReset& OnCoreWorldEventReset() { return CoreWorldEventResetDelegate; }

	/** Data-driven supply crate queries & server-authoritative 2-step interact (1st opens lid, 2nd grants contents once per player). */
	bool IsSupplyCrateOpen(FName CrateId) const;
	bool HasPlayerClaimedSupplyCrate(const FString& PlayerKey, FName CrateId) const;
	bool TryInteractSupplyCrateForPlayer(const FString& PlayerKey, const FVector& Location, FName OptionalCrateId = NAME_None);

	/** Called by AOutpostGameState::SyncArena right after AOutpostGate::SpawnAllGates finishes so restored world state is applied once. */
	void OnArenaGatesReady();

	/** Broadcasts a shared combat callout dialog line through AOutpostQuestState to all clients and late joiners. */
	void BroadcastDialogLine(const FOutpostDialogActiveSubtitle& Subtitle);

	/** Updates a single player's personal quest dialog line in their replicated summary (never affects other players). */
	void BroadcastDialogLineForPlayer(const FString& PlayerKey, const FOutpostDialogActiveSubtitle& Subtitle);

	/** Called by UOutpostDialogSubsystem when a line's timed horizon switch triggers (e.g. H9-11 -> h9_forbearance/deep_kindness/safe_arrival). */
	void NotifyHorizonBeaconTriggered(FName SwitchName, int32 StepIndex, const TArray<float>& RingOffsets);
	void NotifyHorizonBeaconTriggeredForPlayer(const FString& PlayerKey, FName SwitchName, int32 StepIndex, const TArray<float>& RingOffsets);
	const FOutpostEndingHorizonState& GetEndingHorizonState() const { return ReplicatedHorizon; }

	/** Resolves a safe respawn transform for the player's current quest section (hand-off for OutpostCharacter::Respawn). */
	bool ResolveSafeRespawnTransform(const FString& PlayerKey, FTransform& OutTransform) const;
	bool ResolveSafeRespawnTransformForCharacter(const AOutpostCharacter* Character, FTransform& OutTransform) const;

	/** Applies quest-driven weapon unlocks (e.g. Player.Weapon.Patience) & buffs to spawned characters immediately. */
	void SyncPlayerWeaponUnlocks() { SyncCharacterQuestBuffs(); }
	/** Explicitly pushes replicated quest & owner-only personal/party state (called after server auth login). */
	void SyncReplicatedStateNow() { SyncReplicatedState(); }

	/** Returns per-player ending & completion summary (bEndingReached, title, playtime, completed quests) for Menu I5. */
	bool GetPlayerEndingInfo(const FString& PlayerKey, FOutpostPlayerEndingInfo& OutInfo) const;

	// --- Questbook & unified tracking API (for Questbook window, HUD, Minimap and Map) ---
	/** Returns all active and completed quest entries (grouped where configured, e.g. H2b) with steps, counters, targets and TrackSlot 1..3. */
	void GetQuestbookEntries(const FString& PlayerKey, TArray<FOutpostQuestBookEntry>& OutEntries) const;

	/** Returns the player's currently tracked quests (max 3) in slot order 1..3 with primary target & map layer. */
	void GetTrackedQuests(const FString& PlayerKey, TArray<FOutpostTrackedQuestRef>& OutTracked) const;

	/** Tracks or untracks an entry (max 3; replaces lowest side quest when full, never main quest) and persists to save. */
	bool RequestSetQuestTracked(const FString& PlayerKey, FName EntryId, bool bTrack, FName* OutEvictedEntryId = nullptr);

	/** Predicts which tracked side quest would be replaced when tracking EntryId while full (returns false if no replacement needed/possible). */
	bool GetTrackReplaceCandidate(const FString& PlayerKey, FName EntryId, FName& OutReplacedEntryId) const;

	/** Returns the 1..3 tracking slot of EntryId for PlayerKey, or 0 if not tracked. */
	int32 GetTrackSlotForEntry(const FString& PlayerKey, FName EntryId) const;

	/** Broadcast whenever a player's quest list, step progress or tracked slots change. */
	FOnOutpostQuestbookChanged& OnQuestbookChanged() { return QuestbookChangedEvent; }

	// --- Queries (for HUD, tests, console) ---
	bool GetPlayerSummary(const FString& PlayerKey, FOutpostReplicatedQuestSummary& OutSummary) const;
	bool IsQuestActiveForPlayer(const FString& PlayerKey, FName QuestId) const;
	bool IsQuestActiveForAnyPlayer(FName QuestId) const;
	bool IsObjectiveActionableForAnyPlayer(FName QuestId, FName ObjectiveId) const;
	bool IsQuestCompletedForPlayer(const FString& PlayerKey, FName QuestId) const;
	void GetActiveQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const;
	void GetCompletedQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const;

	// --- Side quests: offer/accept, branching outcomes, repeatability & shooting range ---
	/** Accepts an available (or repeatable) side quest on the server. Blocked during active wave/boss/nest. */
	bool AcceptSideQuestForPlayer(const FString& PlayerKey, FName QuestId, bool bAllowRepeat = true);
	bool IsQuestAvailableToAcceptForPlayer(const FString& PlayerKey, FName QuestId) const;
	void GetAvailableSideQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const;
	int32 GetQuestCompletionCountForPlayer(const FString& PlayerKey, FName QuestId) const;
	FName GetRecordedBranchChoiceForPlayer(const FString& PlayerKey, FName QuestId, FName ObjectiveId) const;
	/** True while the Great Wave is active, or PlayerKey is inside the Nest or an active Boss encounter. */
	bool IsSideQuestContextSuppressedForPlayer(const FString& PlayerKey) const;
	/** Finds the closest available (and non-blocked/non-suppressed) side-quest offer prompt for the HUD "E" hint. */
	bool FindNearbySideQuestOfferPrompt(const FString& PlayerKey, const FVector& PlayerLocation, bool bGerman, FString& OutLabel) const;

	/** True when Shipping asset gating is active (always true in UE_BUILD_SHIPPING; overridable in non-Shipping tests). */
	bool IsShippingAssetGateActive() const;
	/** Checks whether every model/character listed in Def.RequiredAssets is present; optionally collects missing paths. */
	bool AreQuestRequiredAssetsPresent(const FOutpostQuestDef& Def, TArray<FString>* OutMissing = nullptr) const;
	/**
	 * Returns true when Def must be completely hidden because required models/characters are missing in Shipping.
	 * Outside Shipping, logs one warning per quest and returns false so development/test runs remain playable.
	 */
	bool IsQuestBlockedByMissingAssets(const FOutpostQuestDef& Def) const;
	/** Non-Shipping test hooks so automation tests can verify both Shipping suppression and Dev warning behavior. */
	void SetShippingAssetGateOverrideForTests(TOptional<bool> bSimulateShipping);
	void SetAssetExistsOverrideForTests(TFunction<bool(const FString&)> InPredicate);

	/** Starts a timed shooting-range run (e.g. N17 Top of the Board, difficulties 0..2). Never starts during wave/boss/nest. */
	bool StartShootingRangeForPlayer(const FString& PlayerKey, FName QuestId, int32 DifficultyIndex = 0);
	void CancelShootingRangeForPlayer(const FString& PlayerKey, bool bCleanupTargets = true);
	bool IsShootingRangeActiveForPlayer(const FString& PlayerKey) const;
	int32 GetShootingRangeBestScore(const FString& PlayerKey, FName QuestId, int32 DifficultyIndex) const;
	int32 GetShootingRangeCurrentScore(const FString& PlayerKey) const;
	float GetShootingRangeRemainingSeconds(const FString& PlayerKey) const;
	static FName MakeShootingRangeTargetTag(const FString& PlayerKey, FName QuestId);

	const FGameplayTagContainer& GetWorldTags() const { return WorldTags; }
	const FGameplayTagContainer* FindPlayerTags(const FString& PlayerKey) const;
	const FOutpostReplicatedWaveState& GetWaveState() const { return ReplicatedWave; }
	/** Stand8 P6: Collects keys of all currently participating players in the active Great Wave. */
	void GetActiveWaveParticipantKeys(TArray<FString>& OutKeys) const;
	const FOutpostReplicatedEndingState& GetEndingState() const { return ReplicatedEnding; }
	/** Returns true when PlayerKey has personally completed Brood Mother (h8_down_into_nest or later). */
	bool HasPlayerDefeatedBroodmother(const FString& PlayerKey) const;

	bool HasPlayerReachedEnding(const FString& PlayerKey) const;
	bool HasPlayerPendingEnding(const FString& PlayerKey) const;
	bool HasPlayerSeenEnding(const FString& PlayerKey) const;
	/** Persists that PlayerKey has viewed/dismissed the campaign ending so loading or opening the menu never re-shows it. */
	void MarkEndingSeenForPlayer(const FString& PlayerKey);
	int32 GetPendingItemGrantCount(const FString& PlayerKey) const;
	bool HasGrantedItemKey(const FString& PlayerKey, FName GrantKey) const;
	int32 GetBossWipeScanCount() const { return BossWipeScanCount; }
	const TArray<FOutpostTriggeredWorldEvent>& GetTriggeredWorldEvents() const { return TriggeredWorldEvents; }

	// --- Debug / Jump / Wave controls (server) ---
	bool JumpToQuest(FName TargetQuestId, const FString& PlayerKey = FString(), bool bTeleportPlayer = true);
	bool CompleteCurrentObjectiveForPlayer(const FString& PlayerKey);
	void ResetAllProgress();
	bool ForceFailActiveWave();
	/** Resets quest-side boss encounter state (adds/eggs, health triggers, K1 events) for a specific boss arena BEFORE players stand up after a wipe. */
	bool ResetBossEncounterForArena(FName BossQuestTag, const FVector& ArenaCenter, bool bDestroyBossActor = false);

	/**
	 * Headless end-to-end automated playthrough of all data-defined quests in quests.json.
	 * Uses zero hardcoded quest IDs; steps through every active objective using real game actions
	 * and reports exact quest/objective coordinates if progression stalls.
	 */
	FOutpostPlaythroughReport RunAutomatedPlaythrough(
		const FString& PlayerKey,
		const TArray<FName>& PreferredChoiceOrder = TArray<FName>(),
		bool bTestWaveFailureAndRetry = true,
		bool bIncludeSideQuests = false);

	/** Internal hook used by OutpostQuestRules::DispatchNamedWorldEvent to log into this world. */
	void RecordWorldEvent(FName EventName, int32 Count);

private:
	struct FObjectiveProgress
	{
		FName ObjectiveId = NAME_None;
		bool bCompleted = false;
		bool bFirstKillDialogFired = false;
		int32 Count = 0;
		float ElapsedSeconds = 0.f;
		TSet<FName> CollectedParts;
		TSet<FName> FiredProximityTriggers;
		TSet<int32> FiredHealthTriggers;
		FName ChosenBranchId = NAME_None;
	};

	struct FActiveQuestInstance
	{
		FName QuestId = NAME_None;
		TArray<FObjectiveProgress> Objectives;
	};

	struct FPendingQuestItemGrant
	{
		FName GrantKey = NAME_None;
		FOutpostQuestEffectDef Effect;
	};

	struct FPlayerProgress
	{
		FString PlayerKey;
		int32 PartyId = 0;
		bool bConnected = true;
		bool bDeclinePartyInvites = false;
		TArray<FActiveQuestInstance> ActiveQuests;
		TSet<FName> CompletedQuests;
		TArray<FName> TrackedEntryIds;
		bool bHasExplicitTrackState = false;
		FGameplayTagContainer PlayerTags;
		TSet<FName> ClaimedSupplyCrates;
		TMap<FName, int32> EarlyKillsByTag;
		TSet<FName> GrantedItemKeys;
		TArray<FPendingQuestItemGrant> PendingItemGrants;
		TMap<FName, int32> QuestCompletionCounts;
		TMap<FName, int32> ShootingRangeBestScores;
		TMap<FName, FName> RecordedBranchChoices;
		TSet<FName> RepeatLootSuppressedQuests;
		FOutpostReplicatedDialogState ActiveDialog;
		FOutpostEndingHorizonState EndingHorizon;
		float PlaytimeSeconds = 0.f;
		float PendingEndingElapsedSeconds = 0.f;
		FName PendingEndingLastActiveLineId = NAME_None;
		FName PendingEndingLastFinishedLineId = NAME_None;
		int32 PendingEndingRecoveryAttempts = 0;
		bool bCampaignEnded = false;
		bool bEndingSeen = false;
		bool bPendingEnding = false;
		FName PendingEndingId = NAME_None;
		FName PendingEndingWaitLineId = NAME_None;
		FString EndingTitleEn;
		FString EndingTitleDe;
	};

	struct FWaveSpawnRuntime
	{
		FOutpostWaveSpawnDef Def;
		int32 TotalToSpawn = 0;
		int32 SpawnedSoFar = 0;
		float NextSpawnTimer = 0.f;
	};

	struct FWaveEnemyEntry
	{
		TWeakObjectPtr<AOutpostEnemy> Enemy;
		FName FrontId = NAME_None;
	};

	struct FWaveRuntime
	{
		bool bActive = false;
		FName WaveId = NAME_None;
		int32 StageIndex = 0;
		bool bWarningPhase = false;
		bool bWaitingForResume = false;
		bool bResumedInAttempt = false;
		bool bFailed = false;
		bool bWon = false;
		bool bStageFirstSalvoDialogFired = false;
		float WarningTimer = 0.f;
		float RetryTimer = 0.f;
		float EastGunTimer = 0.f;
		int32 BreachCount = 0;
		int32 AttemptNumber = 0;
		FString FailNoticeEn;
		FString FailNoticeDe;
		TArray<FWaveSpawnRuntime> StageSpawns;
		TArray<FWaveEnemyEntry> SpawnedEnemies;
		TMap<FString, int32> LastObservedStageWeaponMagByPlayer;
	};

	struct FShootingRangeRuntime
	{
		bool bActive = false;
		FString PlayerKey;
		FName QuestId = NAME_None;
		FName ObjectiveId = NAME_None;
		int32 DifficultyIndex = 0;
		float RemainingSeconds = 0.f;
		int32 TargetsSpawned = 0;
		int32 TargetsHit = 0;
		int32 TotalTargets = 30;
		int32 ScoreToBeat = 15;
		float TargetScale = 0.85f;
		int32 MaxSimultaneous = 5;
		FVector RangeOrigin = FVector::ZeroVector;
		TArray<TWeakObjectPtr<AOutpostEnemy>> ActiveTargets;
	};

	bool IsServerWorld() const;
	bool IsSoloMainMenuActive() const;
	void EnsureQuestStateActor();
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void HandleLogout(AGameModeBase* GameMode, AController* Exiting);

	void EvaluateAutoStartQuests(FPlayerProgress& Progress, bool bExecuteEffects);
	bool StartQuestForPlayer(FPlayerProgress& Progress, const FOutpostQuestDef& Def, bool bExecuteEffects);
	void StartEligibleObjectives(FPlayerProgress& Progress, FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, bool bExecuteEffects);
	void GetCurrentActionableObjectiveIndices(const FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, TArray<int32>& OutIndices) const;
	bool ArePriorObjectivesComplete(const FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, int32 ObjectiveIndex) const;
	bool IsDefeatEnemiesObjectiveReadyToComplete(const FOutpostQuestObjectiveDef& ObjDef, const FObjectiveProgress& ObjProg) const;
	void ComputeDefeatEnemiesProgress(const FOutpostQuestObjectiveDef& ObjDef, const FObjectiveProgress* ObjProg, int32& OutCurrent, int32& OutRequired) const;
	bool IsObjectiveStartDeferredByDialog(const FString& PlayerKey, const FOutpostQuestObjectiveDef& ObjDef) const;
	void TickDeferredObjectiveStarts();
	void CompleteObjective(FPlayerProgress& Progress, FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, int32 ObjIndex, bool bExecuteEffects);
	void TryCompleteQuest(FPlayerProgress& Progress, int32 ActiveQuestIndex, bool bExecuteEffects);
	struct FPartyRecord
	{
		int32 PartyId = 0;
		FString LeaderPlayerKey;
		TArray<FString> MemberKeys;
	};

	struct FPendingPartyInvite
	{
		uint32 InviteId = 0;
		FString InviterKey;
		FString InviterDisplayName;
		FString TargetKey;
		int32 PartyId = 0;
		float RemainingSeconds = OutpostQuestRules::PartyInviteTimeoutSeconds;
	};

	struct FPartyInviteCooldown
	{
		FString InviterKey;
		FString TargetKey;
		float RemainingSeconds = OutpostQuestRules::PartyInviteDeclineCooldownSeconds;
	};

	void SyncPlayerStatePartyIds() const;
	void CollectPartyMembers(
		const FString& SourcePlayerKey,
		TArray<FPlayerProgress*>& OutMembers,
		const FVector* OptionalProximityOrigin = nullptr,
		float MaxProximityCm = OutpostQuestRules::PartyShareProximityRadiusCm);
	void CollectEligiblePartyMembers(const FString& SourcePlayerKey, FName RequiredQuestId, bool bAllowCompleted, TArray<FPlayerProgress*>& OutMembers, FName RequiredObjectiveId = NAME_None);

	void ExecuteEffects(const TArray<FOutpostQuestEffectDef>& Effects, const FString& ContextPlayerKey, FName ContextQuestId = NAME_None, FName ContextObjectiveId = NAME_None);
	void ExecuteWaveEffects(const FOutpostWaveConfigDef& Config, const TArray<FOutpostQuestEffectDef>& Effects, const TArray<FString>* OptionalParticipantKeys = nullptr);
	void ExecuteSingleEffect(const FOutpostQuestEffectDef& Effect, const FString& ContextPlayerKey, FName ContextQuestId = NAME_None, FName ContextObjectiveId = NAME_None);
	bool GrantQuestItemEffectForPlayer(const FString& PlayerKey, const FOutpostQuestEffectDef& Effect, FName GrantKey = NAME_None, bool* bOutDeferredMissingInventory = nullptr);
	bool GrantWeaponSoulEffectForPlayer(const FString& PlayerKey, const FOutpostQuestEffectDef& Effect, FName GrantKey = NAME_None, bool* bOutDeferredMissingInventory = nullptr);
	void ProcessPendingItemGrants();
	static FName MakeGrantItemKey(FName QuestId, FName ObjectiveId, const FOutpostQuestEffectDef& Effect);
	static FName MakeBranchRecordKey(FName QuestId, FName ObjectiveId);
	static FName MakeRangeBestKey(FName QuestId, int32 DifficultyIndex);
	bool IsQuestMainCategory(const FOutpostQuestDef& Def) const;
	void TickShootingRanges(float DeltaSeconds);
	void SpawnShootingRangeTargetsIfNeeded(FShootingRangeRuntime& Range, const FOutpostQuestObjectiveDef& ObjDef);
	void CompleteShootingRangeRun(FShootingRangeRuntime& Range, bool bBeatScore);
	void TickSideQuestSightingOffers(float DeltaSeconds);
	bool TryAcceptSideQuestOfferByInteract(const FString& PlayerKey, const FVector& Location, FName OptionalInteractTag);
	void CompleteBranchChoiceForParty(const FString& SourcePlayerKey, FName QuestId, int32 ObjIdx, const FOutpostQuestBranchDef& Branch);
	void HandlePlayerDialogGesture(const FString& PlayerKey, FName LineId, FName ChoiceId, FName GestureAnim);
	FVector FindFreeSpawnPoint(const FVector& BaseLoc, float SpreadRadiusCm, int32 SpawnIndex) const;
	AOutpostEnemy* SpawnQuestEnemy(const FOutpostQuestEffectDef& Effect, const FVector& SpawnLoc);
	int32 ResolveEnemyDefIndex(const FString& EnemyId) const;
	int32 CountActivePlayers() const;
	bool IsPlayerParticipatingInWave(
		const FPlayerProgress& Progress,
		const FOutpostWaveConfigDef& Config,
		const UOutpostQuestData& Data,
		bool bRequireActionableObjective = true,
		bool bRequireAlivePawn = false) const;
	int32 CountWaveParticipants(const FOutpostWaveConfigDef& Config) const;
	bool CheckPartyOrInviteVisualChanged();
	bool ShouldSkipWavePause(const FOutpostWaveConfigDef& Config) const;
	int32 CountLivingEnemiesForObjective(const FOutpostQuestObjectiveDef& ObjDef) const;
	int32 CountLivingEnemiesWithTag(FName EnemyTag) const;
	void EnsureEncounterSpawnsForObjective(const FOutpostQuestObjectiveDef& ObjDef, const FString& PlayerKey, FName QuestId);
	void HandleDialogLineFinished(FName LineId, bool bWasSkipped);
	void HandlePlayerDialogLineFinished(const FString& PlayerKey, FName LineId, bool bWasSkipped);
	void HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem);
	void ActivateEndingForPlayer(FPlayerProgress& Progress, FName EndingId, const FString& TitleEn, const FString& TitleDe);
	FString FindClosingDialogTriggerForPlayer(const FPlayerProgress& Progress) const;
	void SyncCharacterQuestBuffs();
	FName CanonicalizeEntryId(FName RawEntryId) const;

	// Wave runtime
	void StartWave(FName WaveId, int32 StartStageIndex);
	void ResumeWave(FName WaveId, int32 NextStageIndex);
	void BeginWaveStage(const FOutpostWaveConfigDef& Config, int32 StageIdx);
	void TickWave(float DeltaSeconds);
	void FailActiveWave(const FOutpostWaveConfigDef& Config, const FString& Reason);
	void CleanupWaveEnemies();
	void CompleteWaveStageObjectives(FName WaveId, int32 CompletedStageIndex);
	void FireWaveStageFirstSalvoDialogs(FName WaveId, int32 StageIdx, bool bIncludeFirstSalvoLine);

	// Tick checks
	void TickPlayersProximityAndTimers(float DeltaSeconds);
	void TickEncounterRespawns(float DeltaSeconds);
	void RescueUnreachableObjectiveEnemies(const FOutpostQuestObjectiveDef& ObjDef, const FVector& PlayerLoc, const FVector& TargetLoc);
	void ResetBossEncountersOnWipe();
	void TickBossHealthTriggers();
	void TickCleanupDeadQuestEnemies();
	void TickAmbientCallouts(float DeltaSeconds);
	void SyncReplicatedState();
	FOutpostReplicatedQuestSummary BuildPlayerSummary(const FPlayerProgress& Progress) const;
	bool IsEntryMainQuest(FName EntryId) const;
	bool IsEntryActiveForPlayer(const FPlayerProgress& Progress, FName EntryId) const;
	void PruneAndAutoTrack(FPlayerProgress& Progress, bool bAutoTrackMain);
	void BuildStepFromObjective(
		const FOutpostQuestDef& Def,
		const FActiveQuestInstance* ActiveInst,
		int32 ObjIdx,
		const TArray<int32>& ActionableIndices,
		FOutpostQuestBookStep& OutStep) const;
	void BuildTrackedQuestRefs(const FPlayerProgress& Progress, TArray<FOutpostTrackedQuestRef>& OutTracked) const;
	void NotifyQuestbookChangedForPlayer(const FString& PlayerKey);

	void BuildOutpostQuestProgressSave(const FPlayerProgress& Progress, FOutpostQuestProgressSave& OutSave, bool bIncludeSoloForeignFlags = true) const;
	bool ApplySavedQuestProgressStruct(const FString& PlayerKey, const FOutpostQuestProgressSave& Saved, bool bRestoreWorldPlace, bool bResetWorldFirst);
	void ReapplyWorldStateForProgress(const FPlayerProgress& Progress, const TArray<FName>& SavedFlags, uint8 SavedCourtyardState, bool bResetWorldFirst = true);
	void RestoreActiveCheckpointsForProgress(const FPlayerProgress& Progress);
	bool ShouldAutoPersistForPlayer(const FString& PlayerKey) const;
	FName DetectZoneUnderCharacter(const AOutpostCharacter* Character) const;

	TWeakObjectPtr<AOutpostQuestState> QuestStateActor;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;
	FDelegateHandle DialogFinishedHandle;
	FDelegateHandle PlayerDialogFinishedHandle;
	FDelegateHandle PlayerDialogGestureHandle;
	FDelegateHandle BeforeSaveHandle;
	FOnOutpostQuestbookChanged QuestbookChangedEvent;

	bool bArenaGatesReady = false;
	bool bPendingWorldStateApply = false;
	bool bPendingWorldApplyResetFirst = true;
	bool bPausedForSoloMainMenu = false;
	TArray<TPair<FString, int32>> PendingMenuStartPlayers;
	FString PendingWorldApplyPlayerKey;
	TArray<FName> PendingSavedFlags;
	uint8 PendingSavedCourtyardState = 0;

	TMap<FString, FPlayerProgress> PlayersByKey;
	TMap<int32, FPartyRecord> PartiesById;
	TArray<FPendingPartyInvite> PendingPartyInvites;
	TArray<FPartyInviteCooldown> PartyInviteCooldowns;
	TMap<FString, uint32> LastPartyMemberVisualHashByKey;
	TMap<FString, int32> LastPendingInviteSecondByTarget;
	TMap<FString, bool> PendingDeclinePartyInvitesByKey;
	int32 NextPartyId = 100;
	uint32 NextPartyInviteId = 1;
	float PartyHudRefreshTimer = 0.f;
	FGameplayTagContainer WorldTags;
	TSet<FName> ExecutedWorldEffectKeys;
	FWaveRuntime ActiveWave;
	FOutpostReplicatedWaveState ReplicatedWave;
	FOutpostReplicatedLightState ReplicatedLight;
	FOutpostReplicatedEndingState ReplicatedEnding;
	FOutpostEndingHorizonState ReplicatedHorizon;
	TArray<FOutpostTriggeredWorldEvent> TriggeredWorldEvents;
	TArray<FName> AppliedCoreWorldEvents;
	FOnOutpostCoreWorldEvent CoreWorldEventDelegate;
	FOnOutpostCoreWorldEventReset CoreWorldEventResetDelegate;
	TArray<TWeakObjectPtr<AOutpostEnemy>> ManagedQuestEnemies;
	TMap<FString, FShootingRangeRuntime> ActiveShootingRanges;
	TOptional<bool> TestShippingAssetGateOverride;
	TFunction<bool(const FString&)> TestAssetExistsOverride;
	mutable TMap<FString, bool> CachedRequiredAssetExists;
	mutable TSet<FName> WarnedMissingAssetQuests;
	float SightingCheckTimer = 0.f;
	FString PrimarySavedPlayerKey;
	bool bAutoSaveEnabled = true;
	bool bForcePerPlayerServerStorageForTests = false;
	bool bLastServerQuestLoadCorrupt = false;
	bool bInitialSaveChecked = false;
	int32 DiskSaveCount = 0;
	float EncounterRespawnTimer = 0.f;
	float BossWipeCheckTimer = 0.f;
	int32 BossWipeScanCount = 0;
	float QuietMomentSeconds = 0.f;
	bool bStateDirty = true;
};
