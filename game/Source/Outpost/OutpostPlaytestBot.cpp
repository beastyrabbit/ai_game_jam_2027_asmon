#include "OutpostPlaytestBot.h"

#if !UE_BUILD_SHIPPING

#include "AI/NavigationSystemBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostLadder.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "OutpostShapes.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"

namespace
{
	static TAutoConsoleVariable<float> CVarBotSpeedScale(
		TEXT("outpost.Bot.SpeedScale"),
		-1.f,
		TEXT("Override playtest bot move speed scale (0.3..1.0); < 0 uses variant preset"));

	static TAutoConsoleVariable<float> CVarBotHitRate(
		TEXT("outpost.Bot.HitRate"),
		-1.f,
		TEXT("Override playtest bot target hit rate (0.05..0.95); < 0 uses variant preset"));

	static TAutoConsoleVariable<float> CVarBotTurnSpeed(
		TEXT("outpost.Bot.TurnSpeed"),
		-1.f,
		TEXT("Override playtest bot max turn speed in deg/s; < 0 uses variant preset"));

	static TAutoConsoleVariable<float> CVarBotStuckSeconds(
		TEXT("outpost.Bot.StuckSeconds"),
		20.f,
		TEXT("Seconds without meaningful progress before logging a stuck spot in the report"));

	static TAutoConsoleVariable<int32> CVarBotLagMs(
		TEXT("outpost.Bot.LagMs"),
		-1,
		TEXT("Override simulated network lag in ms for playtest bot; < 0 uses variant preset"));

	static TAutoConsoleVariable<int32> CVarBotSideQuests(
		TEXT("outpost.Bot.SideQuests"),
		-1,
		TEXT("Optional side-quest pass after main quests (-1 = config default off, 0 = off, 1 = on)"));

	FString FormatDurationMMSS(double Seconds)
	{
		const int32 TotalSec = FMath::Max(0, FMath::RoundToInt(Seconds));
		const int32 Mins = TotalSec / 60;
		const int32 Secs = TotalSec % 60;
		return FString::Printf(TEXT("%02d:%02d"), Mins, Secs);
	}

	FString ObjectiveTypeToString(EOutpostObjectiveType Type)
	{
		switch (Type)
		{
		case EOutpostObjectiveType::ReachLocation: return TEXT("reach_location");
		case EOutpostObjectiveType::Interact: return TEXT("interact");
		case EOutpostObjectiveType::DefeatEnemies: return TEXT("defeat_enemies");
		case EOutpostObjectiveType::CollectAndInstall: return TEXT("collect_and_install");
		case EOutpostObjectiveType::SurviveTime: return TEXT("survive_time");
		case EOutpostObjectiveType::TalkTo: return TEXT("talk_to");
		case EOutpostObjectiveType::BranchChoice: return TEXT("branch_choice");
		case EOutpostObjectiveType::ShootingRange: return TEXT("shooting_range");
		default: return TEXT("unknown");
		}
	}

	TSharedRef<FJsonObject> MakeVecJson(const FVector& V)
	{
		TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetNumberField(TEXT("x"), FMath::RoundToDouble(V.X * 10.0) / 10.0);
		Obj->SetNumberField(TEXT("y"), FMath::RoundToDouble(V.Y * 10.0) / 10.0);
		Obj->SetNumberField(TEXT("z"), FMath::RoundToDouble(V.Z * 10.0) / 10.0);
		return Obj;
	}

	void ApplyCVarOverrides(FOutpostPlaytestBotConfig& Config)
	{
		if (CVarBotSpeedScale.GetValueOnGameThread() > 0.f)
		{
			Config.MoveSpeedScale = FMath::Clamp(CVarBotSpeedScale.GetValueOnGameThread(), 0.3f, 1.f);
		}
		if (CVarBotHitRate.GetValueOnGameThread() > 0.f)
		{
			Config.TargetHitRate = FMath::Clamp(CVarBotHitRate.GetValueOnGameThread(), 0.05f, 0.95f);
		}
		if (CVarBotTurnSpeed.GetValueOnGameThread() > 0.f)
		{
			Config.TurnSpeedDegPerSec = FMath::Clamp(CVarBotTurnSpeed.GetValueOnGameThread(), 30.f, 360.f);
		}
		if (CVarBotStuckSeconds.GetValueOnGameThread() >= 5.f)
		{
			Config.StuckAlertThresholdSeconds = CVarBotStuckSeconds.GetValueOnGameThread();
		}
		if (CVarBotLagMs.GetValueOnGameThread() >= 0)
		{
			Config.SimulatedPingMs = CVarBotLagMs.GetValueOnGameThread();
		}
		if (CVarBotSideQuests.GetValueOnGameThread() >= 0)
		{
			Config.bIncludeSideQuests = (CVarBotSideQuests.GetValueOnGameThread() != 0);
		}
	}

	void CmdStartPlaytestBot(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.PlaytestBot: no active UWorld."));
			return;
		}
		UOutpostPlaytestBotSubsystem* Sub = UOutpostPlaytestBotSubsystem::Find(World);
		if (!Sub)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.PlaytestBot: subsystem unavailable."));
			return;
		}

		EOutpostPlaytestVariant Variant = EOutpostPlaytestVariant::Normal;
		if (Args.Num() >= 1 && !Args[0].IsEmpty())
		{
			if (!FOutpostPlaytestBotConfig::ParseVariantName(Args[0], Variant))
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost.PlaytestBot: unknown variant '%s' (expected: normal, volltest/audit, poor/schlecht, reload/speichern, coop75/zu_zweit)."), *Args[0]);
				return;
			}
		}

		int32 Seed = 20270101;
		if (Args.Num() >= 2 && !Args[1].IsEmpty())
		{
			Seed = FCString::Atoi(*Args[1]);
		}

		const int32 DefaultSlot = (World->GetNetMode() == NM_Client) ? 1 : 0;
		FOutpostPlaytestBotConfig Config = FOutpostPlaytestBotConfig::MakePreset(Variant, Seed, DefaultSlot);
		ApplyCVarOverrides(Config);

		if (Args.Num() >= 3 && !Args[2].IsEmpty())
		{
			Config.TargetHitRate = FMath::Clamp(FCString::Atof(*Args[2]), 0.05f, 0.95f);
		}
		if (Args.Num() >= 4 && !Args[3].IsEmpty())
		{
			Config.MoveSpeedScale = FMath::Clamp(FCString::Atof(*Args[3]), 0.3f, 1.f);
		}
		if (Args.Num() >= 5 && !Args[4].IsEmpty())
		{
			Config.ReportOutputPath = Args[4];
		}

		Sub->StartPlaytest(Config, World);
	}

	void CmdStopPlaytestBot(const TArray<FString>&, UWorld* World)
	{
		if (UOutpostPlaytestBotSubsystem* Sub = UOutpostPlaytestBotSubsystem::Find(World))
		{
			Sub->StopPlaytest(TEXT("per Konsolenbefehl gestoppt"));
		}
	}

	void CmdStatusPlaytestBot(const TArray<FString>&, UWorld* World)
	{
		if (UOutpostPlaytestBotSubsystem* Sub = UOutpostPlaytestBotSubsystem::Find(World))
		{
			if (const FOutpostPlaytestBot* Bot = Sub->GetBot())
			{
				UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBotStatus: %s"), *Bot->GetStatusSummary());
				return;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBotStatus: inaktiv"));
	}

	FAutoConsoleCommandWithWorldAndArgs GCmdPlaytestBot(
		TEXT("outpost.PlaytestBot"),
		TEXT("Starts the real-input story playtest bot: outpost.PlaytestBot [normal|volltest|poor|reload|coop75] [seed] [hitRate=0.45] [speedScale] [reportPath]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdStartPlaytestBot));

	FAutoConsoleCommandWithWorldAndArgs GCmdPlaytestBotStop(
		TEXT("outpost.PlaytestBotStop"),
		TEXT("Stops the active playtest bot, releases all OutpostInputRouter inputs, and writes the report"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdStopPlaytestBot));

	FAutoConsoleCommandWithWorldAndArgs GCmdPlaytestBotStatus(
		TEXT("outpost.PlaytestBotStatus"),
		TEXT("Prints current playtest bot status, elapsed time, objective, deaths, ammo and stuck timer"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdStatusPlaytestBot));
}

// ---------------------------------------------------------------------------
// FOutpostPlaytestBotConfig
// ---------------------------------------------------------------------------

FOutpostPlaytestBotConfig FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant InVariant, int32 InSeed, int32 InSlot)
{
	FOutpostPlaytestBotConfig Cfg;
	Cfg.Variant = InVariant;
	Cfg.Seed = InSeed;
	Cfg.PlayerSlotIndex = FMath::Max(0, InSlot);

	switch (InVariant)
	{
	case EOutpostPlaytestVariant::Normal:
		Cfg.MoveSpeedScale = 0.92f;
		Cfg.SprintDistanceThresholdCm = 1150.f;
		Cfg.TurnSpeedDegPerSec = 135.f;
		Cfg.TargetHitRate = 0.45f; // Honest human baseline: 45% accuracy (never inflate numbers)
		Cfg.AimJitterDegrees = 2.8f;
		Cfg.MissOffsetDegrees = 6.8f;
		Cfg.FireConeDegrees = 8.5f;
		Cfg.ReactionDelaySeconds = 0.24f;
		Cfg.DodgeChance = 0.72f;
		Cfg.DodgeTriggerDistanceCm = 300.f;
		Cfg.ReloadAtAmmoFraction = 0.22f;
		Cfg.BurstMinSeconds = 0.45f;
		Cfg.BurstMaxSeconds = 1.05f;
		Cfg.BurstPauseSeconds = 0.22f;
		Cfg.HesitationChancePerSec = 0.015f;
		Cfg.AimLeadSeconds = 0.14f;
		break;

	case EOutpostPlaytestVariant::FullCampaignAudit:
		Cfg = MakePreset(EOutpostPlaytestVariant::Normal, InSeed, InSlot);
		Cfg.Variant = EOutpostPlaytestVariant::FullCampaignAudit;
		Cfg.TargetHitRate = 0.45f;
		Cfg.bTestDeathPerQuest = true;
		Cfg.bTestReloadPerQuest = true;
		Cfg.bTestLoseEachBoss = true;
		Cfg.MaxRunDurationSeconds = 3600.0f; // 60 min hard cap including per-quest reloads & boss losses
		break;

	case EOutpostPlaytestVariant::PoorPlayer:
		Cfg.MoveSpeedScale = 0.78f;
		Cfg.SprintDistanceThresholdCm = 2400.f;
		Cfg.TurnSpeedDegPerSec = 82.f;
		Cfg.TargetHitRate = 0.24f;
		Cfg.AimJitterDegrees = 4.8f;
		Cfg.MissOffsetDegrees = 10.5f;
		Cfg.FireConeDegrees = 14.0f;
		Cfg.ReactionDelaySeconds = 0.48f;
		Cfg.DodgeChance = 0.30f;
		Cfg.DodgeTriggerDistanceCm = 240.f;
		Cfg.ReloadAtAmmoFraction = 0.0f; // Waits until magazine runs dry
		Cfg.BurstMinSeconds = 0.65f;
		Cfg.BurstMaxSeconds = 1.35f;
		Cfg.BurstPauseSeconds = 0.42f;
		Cfg.HesitationChancePerSec = 0.08f;
		Cfg.AimLeadSeconds = 0.03f;
		break;

	case EOutpostPlaytestVariant::MidRunSaveReload:
		Cfg = MakePreset(EOutpostPlaytestVariant::Normal, InSeed, InSlot);
		Cfg.Variant = EOutpostPlaytestVariant::MidRunSaveReload;
		Cfg.bSaveAndReloadMidRun = true;
		Cfg.ReloadAfterCompletedObjectives = 8;
		break;

	case EOutpostPlaytestVariant::Coop75ms:
		Cfg = MakePreset(EOutpostPlaytestVariant::Normal, InSeed, InSlot);
		Cfg.Variant = EOutpostPlaytestVariant::Coop75ms;
		Cfg.SimulatedPingMs = 75;
		Cfg.SimulatedPingVarianceMs = 8;
		Cfg.CoopPartyId = 1;
		break;
	}

	return Cfg;
}

bool FOutpostPlaytestBotConfig::ParseVariantName(const FString& Name, EOutpostPlaytestVariant& OutVariant)
{
	const FString Lower = Name.TrimStartAndEnd().ToLower();
	if (Lower == TEXT("normal") || Lower == TEXT("standard") || Lower == TEXT("default"))
	{
		OutVariant = EOutpostPlaytestVariant::Normal;
		return true;
	}
	if (Lower == TEXT("poor") || Lower == TEXT("poorplayer") || Lower == TEXT("schlecht") || Lower == TEXT("schlechter_spieler"))
	{
		OutVariant = EOutpostPlaytestVariant::PoorPlayer;
		return true;
	}
	if (Lower == TEXT("reload") || Lower == TEXT("savereload") || Lower == TEXT("midreload") || Lower == TEXT("speichern") || Lower == TEXT("neuladen"))
	{
		OutVariant = EOutpostPlaytestVariant::MidRunSaveReload;
		return true;
	}
	if (Lower == TEXT("coop75") || Lower == TEXT("coop") || Lower == TEXT("coop_75ms") || Lower == TEXT("zu_zweit") || Lower == TEXT("zuzweit"))
	{
		OutVariant = EOutpostPlaytestVariant::Coop75ms;
		return true;
	}
	if (Lower == TEXT("audit") || Lower == TEXT("volltest") || Lower == TEXT("full") || Lower == TEXT("kampagne") || Lower == TEXT("campaign"))
	{
		OutVariant = EOutpostPlaytestVariant::FullCampaignAudit;
		return true;
	}
	return false;
}

FString FOutpostPlaytestBotConfig::VariantToString(EOutpostPlaytestVariant InVariant)
{
	switch (InVariant)
	{
	case EOutpostPlaytestVariant::Normal: return TEXT("normal");
	case EOutpostPlaytestVariant::PoorPlayer: return TEXT("poor");
	case EOutpostPlaytestVariant::MidRunSaveReload: return TEXT("reload");
	case EOutpostPlaytestVariant::Coop75ms: return TEXT("coop75");
	case EOutpostPlaytestVariant::FullCampaignAudit: return TEXT("volltest");
	default: return TEXT("normal");
	}
}

bool FOutpostPlaytestBotConfig::ParseFromCommandLine(const TCHAR* CmdLine, FOutpostPlaytestBotConfig& OutConfig)
{
	if (!CmdLine || *CmdLine == TEXT('\0'))
	{
		return false;
	}

	FString VariantStr;
	const bool bHasPlaytestParam = FParse::Param(CmdLine, TEXT("PlaytestBot"));
	const bool bHasVariantVal = FParse::Value(CmdLine, TEXT("BotVariant="), VariantStr);
	if (!bHasPlaytestParam && !bHasVariantVal)
	{
		return false;
	}

	EOutpostPlaytestVariant Variant = EOutpostPlaytestVariant::Normal;
	if (!VariantStr.IsEmpty())
	{
		ParseVariantName(VariantStr, Variant);
	}

	int32 Seed = 20270101;
	FParse::Value(CmdLine, TEXT("BotSeed="), Seed);

	int32 Slot = 0;
	FParse::Value(CmdLine, TEXT("BotSlot="), Slot);

	OutConfig = MakePreset(Variant, Seed, Slot);

	float FloatVal = 0.f;
	if (FParse::Value(CmdLine, TEXT("BotSpeed="), FloatVal))
	{
		OutConfig.MoveSpeedScale = FMath::Clamp(FloatVal, 0.3f, 1.f);
	}
	if (FParse::Value(CmdLine, TEXT("BotHitRate="), FloatVal))
	{
		OutConfig.TargetHitRate = FMath::Clamp(FloatVal, 0.05f, 0.95f);
	}
	if (FParse::Value(CmdLine, TEXT("BotTurnSpeed="), FloatVal))
	{
		OutConfig.TurnSpeedDegPerSec = FMath::Clamp(FloatVal, 30.f, 360.f);
	}
	if (FParse::Value(CmdLine, TEXT("BotStuckSeconds="), FloatVal))
	{
		OutConfig.StuckAlertThresholdSeconds = FMath::Max(5.f, FloatVal);
	}
	if (FParse::Value(CmdLine, TEXT("BotAbortOnStuckSeconds="), FloatVal))
	{
		OutConfig.AbortOnStuckSeconds = FMath::Max(OutConfig.StuckAlertThresholdSeconds + 10.f, FloatVal);
	}
	if (FParse::Value(CmdLine, TEXT("BotMaxMinutes="), FloatVal))
	{
		OutConfig.MaxRunDurationSeconds = FMath::Max(60.f, FloatVal * 60.f);
	}

	int32 IntVal = 0;
	if (FParse::Value(CmdLine, TEXT("BotLagMs="), IntVal))
	{
		OutConfig.SimulatedPingMs = FMath::Clamp(IntVal, 0, 500);
		if (OutConfig.SimulatedPingMs > 0 && OutConfig.SimulatedPingVarianceMs <= 0)
		{
			OutConfig.SimulatedPingVarianceMs = FMath::Max(2, OutConfig.SimulatedPingMs / 10);
		}
	}
	if (FParse::Value(CmdLine, TEXT("BotReloadAfter="), IntVal))
	{
		OutConfig.bSaveAndReloadMidRun = IntVal > 0;
		OutConfig.ReloadAfterCompletedObjectives = FMath::Max(1, IntVal);
	}
	if (FParse::Value(CmdLine, TEXT("BotParty="), IntVal))
	{
		OutConfig.CoopPartyId = FMath::Max(0, IntVal);
	}

	FString ReportPath;
	if (FParse::Value(CmdLine, TEXT("BotReport="), ReportPath))
	{
		OutConfig.ReportOutputPath = ReportPath.TrimQuotes();
	}

	if (FParse::Param(CmdLine, TEXT("BotQuitOnFinish")))
	{
		OutConfig.bQuitOnFinish = true;
	}
	if (FParse::Param(CmdLine, TEXT("BotKeepMenu")))
	{
		OutConfig.bAutoDismissMenu = false;
	}
	if (FParse::Param(CmdLine, TEXT("BotDeathPerQuest")))
	{
		OutConfig.bTestDeathPerQuest = true;
	}
	if (FParse::Param(CmdLine, TEXT("BotReloadPerQuest")))
	{
		OutConfig.bTestReloadPerQuest = true;
	}
	if (FParse::Param(CmdLine, TEXT("BotLoseEachBoss")))
	{
		OutConfig.bTestLoseEachBoss = true;
	}
	if (FParse::Param(CmdLine, TEXT("BotSideQuests")) || FParse::Param(CmdLine, TEXT("BotIncludeSideQuests")))
	{
		OutConfig.bIncludeSideQuests = true;
	}

	return true;
}

// ---------------------------------------------------------------------------
// FOutpostPlaytestBotReport
// ---------------------------------------------------------------------------

void FOutpostPlaytestBotReport::EvaluateGoals()
{
	// Keep main-quest net playtime strictly comparable even when optional side quests are enabled!
	NetPlaytimeSeconds = FMath::Max(0.0, TotalPlaytimeSeconds - BotPauseOverheadSeconds - SideQuestPlaytimeSeconds);
	// Honest Jam evaluation: requires BOTH full H1-H9 completion AND >= 15:00 net playtime without bot pauses!
	bMeetsJam15MinRule = bCompletedCampaign && (NetPlaytimeSeconds >= 900.0);

	bMeetsPorter2MinGoal = false;
	bMeetsBroodMother3MinGoal = false;
	for (FOutpostBotBossFightRecord& Boss : BossFights)
	{
		Boss.bMeetsDurationGoal = Boss.bCompleted && (Boss.WinningAttemptSeconds >= Boss.TargetMinSeconds);
		if (Boss.BossId.Equals(TEXT("porter"), ESearchCase::IgnoreCase))
		{
			bMeetsPorter2MinGoal = Boss.bMeetsDurationGoal;
		}
		else if (Boss.BossId.Equals(TEXT("broodmother"), ESearchCase::IgnoreCase))
		{
			bMeetsBroodMother3MinGoal = Boss.bMeetsDurationGoal;
		}
	}
}

FString FOutpostPlaytestBotReport::ToJsonString() const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("verdict"), Verdict);
	Root->SetBoolField(TEXT("completedCampaign"), bCompletedCampaign);
	Root->SetBoolField(TEXT("meetsJam15MinRule"), bMeetsJam15MinRule);
	Root->SetBoolField(TEXT("meetsPorter2MinGoal"), bMeetsPorter2MinGoal);
	Root->SetBoolField(TEXT("meetsBroodMother3MinGoal"), bMeetsBroodMother3MinGoal);
	Root->SetStringField(TEXT("variant"), FOutpostPlaytestBotConfig::VariantToString(Config.Variant));
	Root->SetNumberField(TEXT("seed"), Config.Seed);
	Root->SetNumberField(TEXT("effectiveSeed"), FOutpostPlaytestBot::ComputeEffectiveSeed(Config.Seed, Config.PlayerSlotIndex));
	Root->SetNumberField(TEXT("playerSlot"), Config.PlayerSlotIndex);
	Root->SetNumberField(TEXT("simulatedPingMs"), Config.SimulatedPingMs);
	Root->SetStringField(TEXT("startedAtUtc"), StartedAtUtc);
	Root->SetStringField(TEXT("finishedAtUtc"), FinishedAtUtc);
	Root->SetNumberField(TEXT("totalPlaytimeSeconds"), FMath::RoundToDouble(TotalPlaytimeSeconds * 100.0) / 100.0);
	Root->SetStringField(TEXT("totalPlaytimeFormatted"), FormatDurationMMSS(TotalPlaytimeSeconds));
	Root->SetNumberField(TEXT("botPauseOverheadSeconds"), FMath::RoundToDouble(BotPauseOverheadSeconds * 100.0) / 100.0);
	Root->SetNumberField(TEXT("sideQuestPlaytimeSeconds"), FMath::RoundToDouble(SideQuestPlaytimeSeconds * 100.0) / 100.0);
	Root->SetNumberField(TEXT("netPlaytimeSeconds"), FMath::RoundToDouble(NetPlaytimeSeconds * 100.0) / 100.0);
	Root->SetStringField(TEXT("netPlaytimeFormatted"), FormatDurationMMSS(NetPlaytimeSeconds));
	Root->SetNumberField(TEXT("completedQuests"), CompletedQuests);
	Root->SetNumberField(TEXT("completedSideQuests"), CompletedSideQuests);
	Root->SetNumberField(TEXT("totalQuests"), TotalQuests);
	Root->SetNumberField(TEXT("totalLogErrors"), TotalLogErrors);
	Root->SetNumberField(TEXT("totalLogWarnings"), TotalLogWarnings);
	if (!StuckQuestId.IsNone())
	{
		Root->SetStringField(TEXT("stuckQuestId"), StuckQuestId.ToString());
	}
	if (!StuckObjectiveId.IsNone())
	{
		Root->SetStringField(TEXT("stuckObjectiveId"), StuckObjectiveId.ToString());
	}
	if (!AbortReason.IsEmpty())
	{
		Root->SetStringField(TEXT("abortReason"), AbortReason);
	}
	if (!StuckScreenshotPath.IsEmpty())
	{
		Root->SetStringField(TEXT("stuckScreenshotPath"), StuckScreenshotPath);
	}

	// Config block
	TSharedRef<FJsonObject> CfgObj = MakeShared<FJsonObject>();
	CfgObj->SetNumberField(TEXT("moveSpeedScale"), Config.MoveSpeedScale);
	CfgObj->SetNumberField(TEXT("targetHitRate"), Config.TargetHitRate);
	CfgObj->SetNumberField(TEXT("turnSpeedDegPerSec"), Config.TurnSpeedDegPerSec);
	CfgObj->SetNumberField(TEXT("reactionDelaySeconds"), Config.ReactionDelaySeconds);
	CfgObj->SetNumberField(TEXT("dodgeChance"), Config.DodgeChance);
	CfgObj->SetNumberField(TEXT("stuckAlertThresholdSeconds"), Config.StuckAlertThresholdSeconds);
	CfgObj->SetBoolField(TEXT("saveAndReloadMidRun"), Config.bSaveAndReloadMidRun);
	CfgObj->SetNumberField(TEXT("reloadAfterCompletedObjectives"), Config.ReloadAfterCompletedObjectives);
	CfgObj->SetBoolField(TEXT("testDeathPerQuest"), Config.bTestDeathPerQuest);
	CfgObj->SetBoolField(TEXT("testReloadPerQuest"), Config.bTestReloadPerQuest);
	CfgObj->SetBoolField(TEXT("testLoseEachBoss"), Config.bTestLoseEachBoss);
	CfgObj->SetBoolField(TEXT("includeSideQuests"), Config.bIncludeSideQuests);
	Root->SetObjectField(TEXT("config"), CfgObj);

	// Ammo & combat block
	TSharedRef<FJsonObject> AmmoObj = MakeShared<FJsonObject>();
	AmmoObj->SetNumberField(TEXT("shotsFired"), Ammo.ShotsFired);
	AmmoObj->SetNumberField(TEXT("shotsHit"), Ammo.ShotsHit);
	AmmoObj->SetNumberField(TEXT("shotsWeakspot"), Ammo.ShotsWeakspot);
	AmmoObj->SetNumberField(TEXT("shotsKill"), Ammo.ShotsKill);
	AmmoObj->SetNumberField(TEXT("measuredHitRate"), FMath::RoundToDouble(Ammo.GetMeasuredHitRate() * 1000.0) / 1000.0);
	AmmoObj->SetNumberField(TEXT("reloadsStarted"), Ammo.ReloadsStarted);
	AmmoObj->SetNumberField(TEXT("weaponSwaps"), Ammo.WeaponSwaps);
	AmmoObj->SetNumberField(TEXT("dodgesTriggered"), Ammo.DodgesTriggered);
	AmmoObj->SetNumberField(TEXT("interactPresses"), Ammo.InteractPresses);
	AmmoObj->SetNumberField(TEXT("emptyMagEvents"), Ammo.EmptyMagEvents);
	AmmoObj->SetNumberField(TEXT("endingWeaponIndex"), Ammo.EndingWeaponIndex);
	AmmoObj->SetNumberField(TEXT("endingMagazine"), Ammo.EndingMagazine);
	AmmoObj->SetNumberField(TEXT("endingReserve"), Ammo.EndingReserve);
	Root->SetObjectField(TEXT("ammo"), AmmoObj);

	// Quests array (time per quest)
	TArray<TSharedPtr<FJsonValue>> QuestArr;
	for (const FOutpostBotQuestRecord& Q : Quests)
	{
		TSharedRef<FJsonObject> QO = MakeShared<FJsonObject>();
		QO->SetStringField(TEXT("questId"), Q.QuestId.ToString());
		QO->SetStringField(TEXT("titleEn"), Q.TitleEn);
		QO->SetNumberField(TEXT("startSeconds"), FMath::RoundToDouble(Q.StartSeconds * 100.0) / 100.0);
		QO->SetNumberField(TEXT("endSeconds"), FMath::RoundToDouble(Q.EndSeconds * 100.0) / 100.0);
		QO->SetNumberField(TEXT("grossDurationSeconds"), FMath::RoundToDouble(Q.GrossDurationSeconds * 100.0) / 100.0);
		QO->SetNumberField(TEXT("netDurationSeconds"), FMath::RoundToDouble(Q.NetDurationSeconds * 100.0) / 100.0);
		QO->SetBoolField(TEXT("completed"), Q.bCompleted);
		QO->SetNumberField(TEXT("deathsDuring"), Q.DeathsDuring);
		QO->SetNumberField(TEXT("reloadsDuring"), Q.ReloadsDuring);
		QO->SetBoolField(TEXT("intentionalDeathTested"), Q.bIntentionalDeathTested);
		QO->SetBoolField(TEXT("reloadTested"), Q.bReloadTested);
		QuestArr.Add(MakeShared<FJsonValueObject>(QO));
	}
	Root->SetArrayField(TEXT("quests"), QuestArr);

	// Objectives array
	TArray<TSharedPtr<FJsonValue>> ObjArr;
	for (const FOutpostBotObjectiveRecord& Rec : Objectives)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("questId"), Rec.QuestId.ToString());
		O->SetStringField(TEXT("objectiveId"), Rec.ObjectiveId.ToString());
		O->SetStringField(TEXT("labelEn"), Rec.LabelEn);
		O->SetStringField(TEXT("type"), Rec.ObjectiveType);
		O->SetNumberField(TEXT("startSeconds"), FMath::RoundToDouble(Rec.StartSeconds * 100.0) / 100.0);
		O->SetNumberField(TEXT("endSeconds"), FMath::RoundToDouble(Rec.EndSeconds * 100.0) / 100.0);
		O->SetNumberField(TEXT("durationSeconds"), FMath::RoundToDouble(Rec.DurationSeconds * 100.0) / 100.0);
		O->SetNumberField(TEXT("netDurationSeconds"), FMath::RoundToDouble(Rec.NetDurationSeconds * 100.0) / 100.0);
		O->SetBoolField(TEXT("completed"), Rec.bCompleted);
		O->SetNumberField(TEXT("deathsDuring"), Rec.DeathsDuring);
		O->SetNumberField(TEXT("shotsFiredDuring"), Rec.ShotsFiredDuring);
		O->SetNumberField(TEXT("reloadsDuring"), Rec.ReloadsDuring);
		O->SetNumberField(TEXT("stuckCountDuring"), Rec.StuckCountDuring);
		ObjArr.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("objectives"), ObjArr);

	// Boss fights array (Porter >= 2 min, Brood Mother >= 3 min)
	TArray<TSharedPtr<FJsonValue>> BossArr;
	for (const FOutpostBotBossFightRecord& B : BossFights)
	{
		TSharedRef<FJsonObject> BO = MakeShared<FJsonObject>();
		BO->SetStringField(TEXT("bossId"), B.BossId);
		BO->SetStringField(TEXT("displayName"), B.DisplayName);
		BO->SetStringField(TEXT("questId"), B.QuestId.ToString());
		BO->SetStringField(TEXT("objectiveId"), B.ObjectiveId.ToString());
		BO->SetNumberField(TEXT("targetMinSeconds"), B.TargetMinSeconds);
		BO->SetNumberField(TEXT("winningAttemptSeconds"), FMath::RoundToDouble(B.WinningAttemptSeconds * 100.0) / 100.0);
		BO->SetNumberField(TEXT("totalFightSeconds"), FMath::RoundToDouble(B.TotalFightSeconds * 100.0) / 100.0);
		BO->SetNumberField(TEXT("attempts"), B.Attempts);
		BO->SetNumberField(TEXT("losses"), B.Losses);
		BO->SetBoolField(TEXT("intentionalLossTested"), B.bIntentionalLossTested);
		BO->SetBoolField(TEXT("completed"), B.bCompleted);
		BO->SetBoolField(TEXT("meetsDurationGoal"), B.bMeetsDurationGoal);
		BO->SetNumberField(TEXT("endMagazine"), B.EndMagazine);
		BO->SetNumberField(TEXT("endReserve"), B.EndReserve);
		BossArr.Add(MakeShared<FJsonValueObject>(BO));
	}
	Root->SetArrayField(TEXT("bossFights"), BossArr);

	// Combat end ammo array
	TArray<TSharedPtr<FJsonValue>> CombatAmmoArr;
	for (const FOutpostBotCombatAmmoRecord& C : CombatEndAmmo)
	{
		TSharedRef<FJsonObject> CO = MakeShared<FJsonObject>();
		CO->SetNumberField(TEXT("timeSeconds"), FMath::RoundToDouble(C.TimeSeconds * 100.0) / 100.0);
		CO->SetStringField(TEXT("questId"), C.QuestId.ToString());
		CO->SetStringField(TEXT("objectiveId"), C.ObjectiveId.ToString());
		CO->SetStringField(TEXT("context"), C.ContextLabel);
		CO->SetNumberField(TEXT("activeWeaponIndex"), C.ActiveWeaponIndex);
		CO->SetStringField(TEXT("activeWeaponId"), C.ActiveWeaponId);
		CO->SetNumberField(TEXT("magazine"), C.Magazine);
		CO->SetNumberField(TEXT("reserve"), C.Reserve);
		CO->SetNumberField(TEXT("shotsFiredInFight"), C.ShotsFiredInFight);
		CO->SetNumberField(TEXT("reloadsInFight"), C.ReloadsInFight);
		CombatAmmoArr.Add(MakeShared<FJsonValueObject>(CO));
	}
	Root->SetArrayField(TEXT("combatEndAmmo"), CombatAmmoArr);

	// Deaths array
	TArray<TSharedPtr<FJsonValue>> DeathArr;
	for (const FOutpostBotDeathRecord& D : Deaths)
	{
		TSharedRef<FJsonObject> DO = MakeShared<FJsonObject>();
		DO->SetNumberField(TEXT("timeSeconds"), FMath::RoundToDouble(D.TimeSeconds * 100.0) / 100.0);
		DO->SetObjectField(TEXT("locationCm"), MakeVecJson(D.LocationCm));
		DO->SetStringField(TEXT("questId"), D.QuestId.ToString());
		DO->SetStringField(TEXT("objectiveId"), D.ObjectiveId.ToString());
		DO->SetStringField(TEXT("cause"), D.Cause);
		DO->SetBoolField(TEXT("intentionalTestDeath"), D.bIntentionalTestDeath);
		DeathArr.Add(MakeShared<FJsonValueObject>(DO));
	}
	Root->SetArrayField(TEXT("deaths"), DeathArr);

	// Stuck spots (> 20s)
	TArray<TSharedPtr<FJsonValue>> StuckArr;
	for (const FOutpostBotStuckRecord& S : StuckSpots)
	{
		TSharedRef<FJsonObject> SO = MakeShared<FJsonObject>();
		SO->SetNumberField(TEXT("startTimeSeconds"), FMath::RoundToDouble(S.StartTimeSeconds * 100.0) / 100.0);
		SO->SetNumberField(TEXT("durationSeconds"), FMath::RoundToDouble(S.DurationSeconds * 100.0) / 100.0);
		SO->SetObjectField(TEXT("playerLocationCm"), MakeVecJson(S.PlayerLocationCm));
		SO->SetObjectField(TEXT("targetLocationCm"), MakeVecJson(S.TargetLocationCm));
		SO->SetStringField(TEXT("questId"), S.QuestId.ToString());
		SO->SetStringField(TEXT("objectiveId"), S.ObjectiveId.ToString());
		SO->SetStringField(TEXT("objectiveLabel"), S.ObjectiveLabel);
		SO->SetNumberField(TEXT("progressCurrent"), S.ProgressCurrent);
		SO->SetNumberField(TEXT("progressRequired"), S.ProgressRequired);
		SO->SetStringField(TEXT("reason"), S.Reason);
		StuckArr.Add(MakeShared<FJsonValueObject>(SO));
	}
	Root->SetArrayField(TEXT("stuckSpots"), StuckArr);

	// Mid-run reloads
	TArray<TSharedPtr<FJsonValue>> ReloadArr;
	for (const FOutpostBotReloadRecord& R : Reloads)
	{
		TSharedRef<FJsonObject> RO = MakeShared<FJsonObject>();
		RO->SetNumberField(TEXT("timeSeconds"), FMath::RoundToDouble(R.TimeSeconds * 100.0) / 100.0);
		RO->SetStringField(TEXT("questId"), R.QuestId.ToString());
		RO->SetStringField(TEXT("objectiveId"), R.ObjectiveId.ToString());
		RO->SetNumberField(TEXT("completedObjectivesBefore"), R.CompletedObjectivesBefore);
		RO->SetObjectField(TEXT("locationCm"), MakeVecJson(R.LocationCm));
		RO->SetBoolField(TEXT("saveSucceeded"), R.bSaveSucceeded);
		RO->SetBoolField(TEXT("reloadTriggered"), R.bReloadTriggered);
		RO->SetBoolField(TEXT("progressPreservedAfterReload"), R.bProgressPreservedAfterReload);
		ReloadArr.Add(MakeShared<FJsonValueObject>(RO));
	}
	Root->SetArrayField(TEXT("reloads"), ReloadArr);

	// Captured log errors & warnings
	TArray<TSharedPtr<FJsonValue>> LogArr;
	for (const FOutpostBotLogEntry& L : LogErrorsAndWarnings)
	{
		TSharedRef<FJsonObject> LO = MakeShared<FJsonObject>();
		LO->SetNumberField(TEXT("firstTimeSeconds"), FMath::RoundToDouble(L.FirstTimeSeconds * 100.0) / 100.0);
		LO->SetStringField(TEXT("verbosity"), L.Verbosity);
		LO->SetStringField(TEXT("category"), L.Category);
		LO->SetStringField(TEXT("message"), L.Message);
		LO->SetNumberField(TEXT("count"), L.Count);
		LogArr.Add(MakeShared<FJsonValueObject>(LO));
	}
	Root->SetArrayField(TEXT("logErrorsAndWarnings"), LogArr);

	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Root, Writer);
	return Output;
}

FString FOutpostPlaytestBotReport::ToMarkdownString() const
{
	const double EffectiveNetSec = (NetPlaytimeSeconds > 0.0 || BotPauseOverheadSeconds > 0.0)
		? NetPlaytimeSeconds
		: TotalPlaytimeSeconds;
	FString Md;
	Md += TEXT("# Spiel-Bot-Bericht (Auftrag Q2)\n\n");
	Md += FString::Printf(TEXT("- **Ergebnis:** `%s`\n"), *Verdict);
	Md += FString::Printf(TEXT("- **Gesamtzeit (ohne Bot-Pausen):** %.1f s (%s) | Brutto: %.1f s (%s) | Bot-Pausen/Laden: %.1f s | Nebenquests: %.1f s (%d erledigt)\n"),
		EffectiveNetSec,
		*FormatDurationMMSS(EffectiveNetSec),
		TotalPlaytimeSeconds,
		*FormatDurationMMSS(TotalPlaytimeSeconds),
		BotPauseOverheadSeconds,
		SideQuestPlaytimeSeconds,
		CompletedSideQuests);
	Md += FString::Printf(TEXT("- **Jam-15-Minuten-Regel (>= 15:00 mit Anfang & Ende):** **%s**\n"),
		bMeetsJam15MinRule ? TEXT("erfüllt (>= 15:00)") : TEXT("nicht erreicht (unter 15:00 oder nicht durchgespielt)"));
	Md += FString::Printf(TEXT("- **Boss-Ziele:** The Porter (>= 2:00): **%s** | Die Brutmutter (>= 3:00): **%s**\n"),
		bMeetsPorter2MinGoal ? TEXT("erreicht") : TEXT("nicht erreicht"),
		bMeetsBroodMother3MinGoal ? TEXT("erreicht") : TEXT("nicht erreicht"));
	Md += FString::Printf(TEXT("- **Variante:** `%s` | **Seed:** `%d` (effektiv `%d`, Slot `%d`) | **Ping:** `%d ms`\n"),
		*FOutpostPlaytestBotConfig::VariantToString(Config.Variant),
		Config.Seed,
		FOutpostPlaytestBot::ComputeEffectiveSeed(Config.Seed, Config.PlayerSlotIndex),
		Config.PlayerSlotIndex,
		Config.SimulatedPingMs);
	Md += FString::Printf(TEXT("- **Quests erledigt:** %d / %d | **Tode:** %d | **Hänger (> %.0f s):** %d | **Protokoll:** %d Fehler, %d Warnungen\n"),
		CompletedQuests, TotalQuests, Deaths.Num(), Config.StuckAlertThresholdSeconds, StuckSpots.Num(), TotalLogErrors, TotalLogWarnings);
	Md += FString::Printf(TEXT("- **Profilwerte:** Tempo %.2f | Ziel-Trefferquote %.0f %% (gemessen %.1f %%) | Drehtempo %.0f deg/s | Reaktion %.2f s | Ausweichchance %.0f %%\n"),
		Config.MoveSpeedScale,
		Config.TargetHitRate * 100.f,
		Ammo.GetMeasuredHitRate() * 100.f,
		Config.TurnSpeedDegPerSec,
		Config.ReactionDelaySeconds,
		Config.DodgeChance * 100.f);
	if (!StuckScreenshotPath.IsEmpty())
	{
		Md += FString::Printf(TEXT("- **Hänger-Bild:** `%s`\n"), *StuckScreenshotPath);
	}
	Md += FString::Printf(TEXT("- **Zeitraum (UTC):** %s bis %s\n\n"), *StartedAtUtc, *FinishedAtUtc);

	Md += TEXT("## Bosskämpfe (Ziele: Porter >= 2:00, Brutmutter >= 3:00)\n\n");
	if (BossFights.IsEmpty())
	{
		Md += TEXT("Keine Bosskämpfe erreicht.\n\n");
	}
	else
	{
		Md += TEXT("| Boss | Ziel | Sieglauf (s) | Gesamt (s) | Versuche | Niederlagen | Test-Verlust | End-Munition | Ziel erreicht |\n");
		Md += TEXT("| --- | ---: | ---: | ---: | ---: | ---: | --- | --- | --- |\n");
		for (const FOutpostBotBossFightRecord& B : BossFights)
		{
			Md += FString::Printf(TEXT("| %s (`%s`) | %s | %.1f (%s) | %.1f | %d | %d | %s | %d / %d | **%s** |\n"),
				*B.DisplayName,
				*B.BossId,
				*FormatDurationMMSS(B.TargetMinSeconds),
				B.WinningAttemptSeconds,
				*FormatDurationMMSS(B.WinningAttemptSeconds),
				B.TotalFightSeconds,
				B.Attempts,
				B.Losses,
				B.bIntentionalLossTested ? TEXT("ja") : TEXT("nein"),
				B.EndMagazine,
				B.EndReserve,
				B.bMeetsDurationGoal ? TEXT("JA") : TEXT("NEIN"));
		}
		Md += TEXT("\n");
	}

	Md += TEXT("## Munition & Kampf\n\n");
	Md += FString::Printf(TEXT("- Schüsse abgegeben: **%d** | Treffer: **%d** (gemessen: **%.1f %%**) | Schwachstellen: **%d** | Abschüsse: **%d**\n"),
		Ammo.ShotsFired, Ammo.ShotsHit, Ammo.GetMeasuredHitRate() * 100.f, Ammo.ShotsWeakspot, Ammo.ShotsKill);
	Md += FString::Printf(TEXT("- Nachladevorgänge: **%d** | Leere Magazine: **%d** | Waffenwechsel: **%d** | Ausweichrollen: **%d** | E-Drücke: **%d**\n"),
		Ammo.ReloadsStarted, Ammo.EmptyMagEvents, Ammo.WeaponSwaps, Ammo.DodgesTriggered, Ammo.InteractPresses);
	Md += FString::Printf(TEXT("- Endstand aktive Waffe (#%d): Magazin **%d**, Reserve **%d**\n\n"),
		Ammo.EndingWeaponIndex, Ammo.EndingMagazine, Ammo.EndingReserve);

	if (!CombatEndAmmo.IsEmpty())
	{
		Md += TEXT("### Munition am Ende jedes Kampfes\n\n");
		Md += TEXT("| Zeit (s) | Quest / Ziel | Kampf | Waffe | Magazin | Reserve | Schüsse | Nachladen |\n");
		Md += TEXT("| ---: | --- | --- | --- | ---: | ---: | ---: | ---: |\n");
		for (const FOutpostBotCombatAmmoRecord& C : CombatEndAmmo)
		{
			Md += FString::Printf(TEXT("| %.1f | `%s` / `%s` | %s | `%s` (#%d) | %d | %d | %d | %d |\n"),
				C.TimeSeconds,
				*C.QuestId.ToString(),
				*C.ObjectiveId.ToString(),
				*C.ContextLabel,
				*C.ActiveWeaponId,
				C.ActiveWeaponIndex,
				C.Magazine,
				C.Reserve,
				C.ShotsFiredInFight,
				C.ReloadsInFight);
		}
		Md += TEXT("\n");
	}

	if (!Quests.IsEmpty())
	{
		Md += TEXT("## Zeit je Quest\n\n");
		Md += TEXT("| Quest | Netto (s) | Brutto (s) | Status | Tode | Laden |\n");
		Md += TEXT("| --- | ---: | ---: | --- | ---: | ---: |\n");
		for (const FOutpostBotQuestRecord& Q : Quests)
		{
			Md += FString::Printf(TEXT("| `%s` (%s) | %.1f (%s) | %.1f | %s | %d | %d |\n"),
				*Q.QuestId.ToString(),
				*Q.TitleEn,
				Q.NetDurationSeconds,
				*FormatDurationMMSS(Q.NetDurationSeconds),
				Q.GrossDurationSeconds,
				Q.bCompleted ? TEXT("erledigt") : TEXT("offen"),
				Q.DeathsDuring,
				Q.ReloadsDuring);
		}
		Md += TEXT("\n");
	}

	Md += TEXT("## Zeit je Questziel\n\n");
	Md += TEXT("| Quest | Ziel | Typ | Dauer (s) | Status | Tode | Schüsse | Nachladen | Hänger |\n");
	Md += TEXT("| --- | --- | --- | ---: | --- | ---: | ---: | ---: | ---: |\n");
	for (const FOutpostBotObjectiveRecord& Rec : Objectives)
	{
		Md += FString::Printf(TEXT("| `%s` | `%s` | %s | %.1f | %s | %d | %d | %d | %d |\n"),
			*Rec.QuestId.ToString(),
			*Rec.ObjectiveId.ToString(),
			*Rec.ObjectiveType,
			Rec.DurationSeconds,
			Rec.bCompleted ? TEXT("erledigt") : TEXT("offen"),
			Rec.DeathsDuring,
			Rec.ShotsFiredDuring,
			Rec.ReloadsDuring,
			Rec.StuckCountDuring);
	}
	Md += TEXT("\n");

	Md += TEXT("## Tode\n\n");
	if (Deaths.IsEmpty())
	{
		Md += TEXT("Keine Tode im Durchlauf.\n\n");
	}
	else
	{
		Md += TEXT("| Zeit (s) | Quest / Ziel | Ort (cm) | Ursache |\n");
		Md += TEXT("| ---: | --- | --- | --- |\n");
		for (const FOutpostBotDeathRecord& D : Deaths)
		{
			Md += FString::Printf(TEXT("| %.1f | `%s` / `%s` | (%.0f, %.0f, %.0f) | %s |\n"),
				D.TimeSeconds,
				*D.QuestId.ToString(),
				*D.ObjectiveId.ToString(),
				D.LocationCm.X, D.LocationCm.Y, D.LocationCm.Z,
				*D.Cause);
		}
		Md += TEXT("\n");
	}

	Md += FString::Printf(TEXT("## Hänger (> %.0f Sekunden ohne Fortschritt)\n\n"), Config.StuckAlertThresholdSeconds);
	if (StuckSpots.IsEmpty())
	{
		Md += TEXT("Keine Hänger über dem Schwellwert.\n\n");
	}
	else
	{
		Md += TEXT("| Start (s) | Dauer (s) | Quest / Ziel | Spieler-Ort (cm) | Ziel-Ort (cm) | Fortschritt | Grund |\n");
		Md += TEXT("| ---: | ---: | --- | --- | --- | --- | --- |\n");
		for (const FOutpostBotStuckRecord& S : StuckSpots)
		{
			Md += FString::Printf(TEXT("| %.1f | %.1f | `%s` / `%s` | (%.0f, %.0f, %.0f) | (%.0f, %.0f, %.0f) | %d/%d | %s |\n"),
				S.StartTimeSeconds,
				S.DurationSeconds,
				*S.QuestId.ToString(),
				*S.ObjectiveId.ToString(),
				S.PlayerLocationCm.X, S.PlayerLocationCm.Y, S.PlayerLocationCm.Z,
				S.TargetLocationCm.X, S.TargetLocationCm.Y, S.TargetLocationCm.Z,
				S.ProgressCurrent, S.ProgressRequired,
				*S.Reason);
		}
		Md += TEXT("\n");
	}

	if (!Reloads.IsEmpty())
	{
		Md += TEXT("## Speichern & Neuladen\n\n");
		for (const FOutpostBotReloadRecord& R : Reloads)
		{
			Md += FString::Printf(TEXT("- Bei %.1f s (`%s` / `%s`, Ort (%.0f, %.0f, %.0f)): Speichern=%s, Neuladen=%s, Fortschritt erhalten=%s\n"),
				R.TimeSeconds,
				*R.QuestId.ToString(),
				*R.ObjectiveId.ToString(),
				R.LocationCm.X, R.LocationCm.Y, R.LocationCm.Z,
				R.bSaveSucceeded ? TEXT("ja") : TEXT("nein"),
				R.bReloadTriggered ? TEXT("ja") : TEXT("nein"),
				R.bProgressPreservedAfterReload ? TEXT("ja") : TEXT("nein"));
		}
		Md += TEXT("\n");
	}

	Md += FString::Printf(TEXT("## Protokoll-Fehler & Warnungen (%d Fehler, %d Warnungen)\n\n"), TotalLogErrors, TotalLogWarnings);
	if (LogErrorsAndWarnings.IsEmpty())
	{
		Md += TEXT("Keine Fehler oder Warnungen im Protokoll.\n\n");
	}
	else
	{
		Md += TEXT("| Zeit (s) | Stufe | Kategorie | Anzahl | Meldung |\n");
		Md += TEXT("| ---: | --- | --- | ---: | --- |\n");
		for (const FOutpostBotLogEntry& L : LogErrorsAndWarnings)
		{
			FString SafeMsg = L.Message;
			SafeMsg.ReplaceInline(TEXT("|"), TEXT("/"));
			SafeMsg.ReplaceInline(TEXT("\n"), TEXT(" "));
			SafeMsg.ReplaceInline(TEXT("\r"), TEXT(""));
			Md += FString::Printf(TEXT("| %.1f | %s | `%s` | %d | %s |\n"),
				L.FirstTimeSeconds,
				*L.Verbosity,
				*L.Category,
				L.Count,
				*SafeMsg);
		}
		Md += TEXT("\n");
	}

	return Md;
}

bool FOutpostPlaytestBotReport::WriteToFiles(const FString& PrimaryOutputPath, FString* OutJsonPath, FString* OutMarkdownPath) const
{
	if (PrimaryOutputPath.IsEmpty())
	{
		return false;
	}

	const FString Ext = FPaths::GetExtension(PrimaryOutputPath).ToLower();
	const FString JsonPath = (Ext == TEXT("json"))
		? PrimaryOutputPath
		: FPaths::ChangeExtension(PrimaryOutputPath, TEXT("json"));
	const FString MdPath = (Ext == TEXT("md"))
		? PrimaryOutputPath
		: FPaths::ChangeExtension(PrimaryOutputPath, TEXT("md"));

	const FString Dir = FPaths::GetPath(JsonPath);
	if (!Dir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
	}

	const bool bJsonOk = FFileHelper::SaveStringToFile(
		ToJsonString(),
		*JsonPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	const bool bMdOk = FFileHelper::SaveStringToFile(
		ToMarkdownString(),
		*MdPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	if (OutJsonPath)
	{
		*OutJsonPath = JsonPath;
	}
	if (OutMarkdownPath)
	{
		*OutMarkdownPath = MdPath;
	}
	return bJsonOk && bMdOk;
}

// ---------------------------------------------------------------------------
// FOutpostBotInputDriver
// ---------------------------------------------------------------------------

void FOutpostBotInputDriver::RefreshBindings(const UOutpostSettings* Settings)
{
	ActionToKey.Reset();
	const TArray<FOutpostActionBinding> Bindings = (Settings && !Settings->GetData().KeyBindings.IsEmpty())
		? Settings->GetData().KeyBindings
		: OutpostSettingsRules::BuildDefaultKeyBindings();
	for (const FOutpostActionBinding& B : Bindings)
	{
		if (B.IsBound() && !B.GetModifierFKey().IsValid())
		{
			ActionToKey.Add(FName(*B.ActionId), B.GetPrimaryFKey());
		}
	}
	bBindingsInitialized = true;
}

void FOutpostBotInputDriver::BeginFrame(FOutpostInputRouterCore& Core)
{
	if (PulsedActionsToRelease.IsEmpty())
	{
		return;
	}
	TArray<FName> ToRelease = PulsedActionsToRelease.Array();
	PulsedActionsToRelease.Reset();
	for (const FName ActionId : ToRelease)
	{
		if (const FKey* Key = ActionToKey.Find(ActionId))
		{
			Core.HandleKeyUp(*Key);
		}
		HeldActions.Remove(ActionId);
	}
}

void FOutpostBotInputDriver::SetActionHeld(FOutpostInputRouterCore& Core, FName ActionId, bool bHeld)
{
	if (!bBindingsInitialized)
	{
		RefreshBindings(nullptr);
	}
	const FKey* Key = ActionToKey.Find(ActionId);
	if (!Key || !Key->IsValid())
	{
		return;
	}
	const bool bCurrentlyHeld = HeldActions.Contains(ActionId);
	if (bHeld && !bCurrentlyHeld)
	{
		HeldActions.Add(ActionId);
		PulsedActionsToRelease.Remove(ActionId);
		Core.HandleKeyDown(*Key, false);
	}
	else if (!bHeld && bCurrentlyHeld)
	{
		HeldActions.Remove(ActionId);
		PulsedActionsToRelease.Remove(ActionId);
		Core.HandleKeyUp(*Key);
	}
}

void FOutpostBotInputDriver::PulseAction(FOutpostInputRouterCore& Core, FName ActionId)
{
	if (!bBindingsInitialized)
	{
		RefreshBindings(nullptr);
	}
	const FKey* Key = ActionToKey.Find(ActionId);
	if (!Key || !Key->IsValid())
	{
		return;
	}
	if (HeldActions.Contains(ActionId))
	{
		Core.HandleKeyUp(*Key);
		HeldActions.Remove(ActionId);
	}
	HeldActions.Add(ActionId);
	PulsedActionsToRelease.Add(ActionId);
	Core.HandleKeyDown(*Key, false);
}

FVector2f FOutpostBotInputDriver::InvertRadialDeadzone(const FVector2f& Desired, float Deadzone)
{
	const float Mag = Desired.Size();
	if (Mag <= 0.015f)
	{
		return FVector2f::ZeroVector;
	}
	const float ClampedMag = FMath::Clamp(Mag, 0.f, 1.f);
	const float RawMag = FMath::Clamp(Deadzone + ClampedMag * (1.f - Deadzone), 0.f, 1.f);
	return (Desired / Mag) * RawMag;
}

void FOutpostBotInputDriver::SetMoveStick(FOutpostInputRouterCore& Core, float Forward, float Right)
{
	// OutpostInputRouterCore: Gamepad_LeftX -> FilteredMoveStick.X (Right), Gamepad_LeftY -> FilteredMoveStick.Y (Forward).
	const FVector2f Desired(FMath::Clamp(Right, -1.f, 1.f), FMath::Clamp(Forward, -1.f, 1.f));
	const FVector2f Raw = InvertRadialDeadzone(Desired, Core.GetStickDeadzone());
	Core.HandleAnalogAxis(EKeys::Gamepad_LeftX, Raw.X);
	Core.HandleAnalogAxis(EKeys::Gamepad_LeftY, Raw.Y);
}

void FOutpostBotInputDriver::SetLookStick(FOutpostInputRouterCore& Core, float YawAxis, float PitchAxis, bool bInvertY)
{
	// OutpostCharacter::Tick uses SignedStickY = bInvertY ? -LookStick.Y : LookStick.Y.
	const float SignedPitch = bInvertY ? -PitchAxis : PitchAxis;
	const FVector2f Desired(FMath::Clamp(YawAxis, -1.f, 1.f), FMath::Clamp(SignedPitch, -1.f, 1.f));
	const FVector2f Raw = InvertRadialDeadzone(Desired, Core.GetStickDeadzone());
	Core.HandleAnalogAxis(EKeys::Gamepad_RightX, Raw.X);
	Core.HandleAnalogAxis(EKeys::Gamepad_RightY, Raw.Y);
}

FVector2f FOutpostBotInputDriver::ComputeLookStickAxes(
	float DeltaYawDeg,
	float DeltaPitchDeg,
	float DeltaSeconds,
	float TurnSpeedDegPerSec,
	float EffectiveStickDegPerSec)
{
	const float Dt = FMath::Max(0.005f, DeltaSeconds);
	const float MaxRate = FMath::Max(15.f, TurnSpeedDegPerSec);
	const float StickRate = FMath::Max(15.f, EffectiveStickDegPerSec);

	// Smooth proportional rate limited by human turn speed and avoiding single-frame overshoot.
	const float MaxStepYaw = FMath::Min(MaxRate, FMath::Abs(DeltaYawDeg) / Dt);
	const float MaxStepPitch = FMath::Min(MaxRate * 0.85f, FMath::Abs(DeltaPitchDeg) / Dt);

	const float DesiredYawRate = FMath::Sign(DeltaYawDeg) * FMath::Min(MaxStepYaw, FMath::Abs(DeltaYawDeg) * 9.f);
	const float DesiredPitchRate = FMath::Sign(DeltaPitchDeg) * FMath::Min(MaxStepPitch, FMath::Abs(DeltaPitchDeg) * 9.f);

	return FVector2f(
		FMath::Clamp(DesiredYawRate / StickRate, -1.f, 1.f),
		FMath::Clamp(DesiredPitchRate / StickRate, -1.f, 1.f));
}

void FOutpostBotInputDriver::ReleaseAll(FOutpostInputRouterCore& Core)
{
	PulsedActionsToRelease.Reset();
	for (const FName ActionId : HeldActions)
	{
		if (const FKey* Key = ActionToKey.Find(ActionId))
		{
			Core.HandleKeyUp(*Key);
		}
	}
	HeldActions.Reset();
	Core.HandleAnalogAxis(EKeys::Gamepad_LeftX, 0.f);
	Core.HandleAnalogAxis(EKeys::Gamepad_LeftY, 0.f);
	Core.HandleAnalogAxis(EKeys::Gamepad_RightX, 0.f);
	Core.HandleAnalogAxis(EKeys::Gamepad_RightY, 0.f);
}

// ---------------------------------------------------------------------------
// FOutpostPlaytestBot::FLogCaptureDevice
// ---------------------------------------------------------------------------

void FOutpostPlaytestBot::FLogCaptureDevice::Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category)
{
	if (!V || (Verbosity != ELogVerbosity::Error && Verbosity != ELogVerbosity::Fatal && Verbosity != ELogVerbosity::Warning))
	{
		return;
	}
	const bool bIsError = (Verbosity == ELogVerbosity::Error || Verbosity == ELogVerbosity::Fatal);
	const FString CatStr = Category.ToString();
	const FString MsgStr(V);
	const FString Key = FString::Printf(TEXT("%d|%s|%s"), bIsError ? 1 : 0, *CatStr, *MsgStr);
	const double Elapsed = ElapsedSecondsPtr ? *ElapsedSecondsPtr : 0.0;

	FScopeLock Lock(&Mutex);
	if (bIsError) { ++ErrorCount; }
	else { ++WarningCount; }

	if (const int32* ExistingIdx = KeyToIndex.Find(Key))
	{
		if (Entries.IsValidIndex(*ExistingIdx))
		{
			Entries[*ExistingIdx].Count++;
		}
		return;
	}
	if (Entries.Num() < 200)
	{
		FOutpostBotLogEntry Entry;
		Entry.FirstTimeSeconds = Elapsed;
		Entry.Verbosity = bIsError ? TEXT("Error") : TEXT("Warning");
		Entry.Category = CatStr;
		Entry.Message = MsgStr;
		Entry.Count = 1;
		const int32 Idx = Entries.Add(MoveTemp(Entry));
		KeyToIndex.Add(Key, Idx);
	}
}

void FOutpostPlaytestBot::FLogCaptureDevice::CopyAndClear(TArray<FOutpostBotLogEntry>& OutEntries, int32& OutErrors, int32& OutWarnings)
{
	FScopeLock Lock(&Mutex);
	OutEntries = Entries;
	OutErrors = ErrorCount;
	OutWarnings = WarningCount;
}

void FOutpostPlaytestBot::FLogCaptureDevice::Reset()
{
	FScopeLock Lock(&Mutex);
	Entries.Reset();
	KeyToIndex.Reset();
	ErrorCount = 0;
	WarningCount = 0;
}

// ---------------------------------------------------------------------------
// FOutpostPlaytestBot
// ---------------------------------------------------------------------------

FOutpostPlaytestBot::FOutpostPlaytestBot() = default;

FOutpostPlaytestBot::~FOutpostPlaytestBot()
{
	StopLogCapture();
}

void FOutpostPlaytestBot::StartLogCapture()
{
	if (!LogCapture.IsValid())
	{
		LogCapture = MakeUnique<FLogCaptureDevice>(&RunElapsedSeconds);
	}
	LogCapture->Reset();
	if (GLog && !bLogCaptureRegistered)
	{
		GLog->AddOutputDevice(LogCapture.Get());
		bLogCaptureRegistered = true;
	}
}

void FOutpostPlaytestBot::StopLogCapture()
{
	if (GLog && bLogCaptureRegistered && LogCapture.IsValid())
	{
		GLog->RemoveOutputDevice(LogCapture.Get());
	}
	bLogCaptureRegistered = false;
}

void FOutpostPlaytestBot::FlushCapturedLogsIntoReport()
{
	if (LogCapture.IsValid())
	{
		LogCapture->CopyAndClear(Report.LogErrorsAndWarnings, Report.TotalLogErrors, Report.TotalLogWarnings);
	}
}

int32 FOutpostPlaytestBot::ComputeEffectiveSeed(int32 BaseSeed, int32 SlotIndex)
{
	return BaseSeed + FMath::Max(0, SlotIndex) * 7919;
}

void FOutpostPlaytestBot::StartRun(const FOutpostPlaytestBotConfig& InConfig, UWorld* InitialWorld)
{
	Config = InConfig;
	ApplyCVarOverrides(Config);

	const int32 EffSeed = ComputeEffectiveSeed(Config.Seed, Config.PlayerSlotIndex);
	Rng.Initialize(EffSeed);

	Report = FOutpostPlaytestBotReport();
	Report.Config = Config;
	Report.StartedAtUtc = FDateTime::UtcNow().ToIso8601();

	Phase = EBotPhase::WaitingForWorld;
	bRunning = true;
	bFinished = false;
	bAppliedNetLag = false;
	bAppliedCoopParty = false;
	bLocalClientNavBuilt = false;
	bMidRunReloadDone = false;
	bMidRunReloadVerified = false;
	CompletedObjectivesCount = 0;
	ExpectedCompletedQuestsAfterReload = 0;
	ExpectedQuestAfterReload = NAME_None;
	ExpectedObjectiveAfterReload = NAME_None;
	ReloadGraceTimer = 0.f;

	RunElapsedSeconds = 0.0;
	BotPauseOverheadSeconds = 0.0;
	LastObjectiveProgressSeconds = 0.0;
	ClosingDialogWaitSeconds = 0.f;
	WorldReadyWaitSeconds = 0.f;
	bPendingQuitAfterScreenshot = false;
	PendingQuitDelaySeconds = 0.f;

	ActiveQuestId = NAME_None;
	ActiveObjectiveId = NAME_None;
	LastObservedProgressCurrent = -1;
	LastObservedCompletedQuests = -1;
	CurrentObjectiveRecordIndex = INDEX_NONE;
	CurrentQuestRecordIndex = INDEX_NONE;
	FightStartShotsFired = 0;
	FightStartReloads = 0;
	bWasInActiveCombat = false;

	QuestsWithDeathTested.Reset();
	QuestsWithReloadTested.Reset();
	BossesWithLossTested.Reset();
	CompletedSideQuestsInRun.Reset();
	bIntentionalDeathInProgress = false;
	bRespawningFromIntentionalDeath = false;
	IntentionalDeathTimer = 0.f;
	ActiveBossFightId.Reset();
	ActiveBossAttemptSeconds = 0.0;
	bActiveBossEngagedThisAttempt = false;
	ConversationChoiceThinkTimer = 0.f;
	LadderMountCooldown = 0.f;

	StartLogCapture();

	bWasAliveLastTick = true;
	LastWeaponIndex = INDEX_NONE;
	LastMagazine = -1;
	bWasReloadingLastTick = false;
	bWasDodgingLastTick = false;
	bPrimaryKnownDry = false;
	LastHitMarkAge = 999.f;

	StuckAnchorLocation = FVector::ZeroVector;
	bHasStuckAnchor = false;
	StallTimerSeconds = 0.f;
	ContinuousObjectiveStallSeconds = 0.f;
	bRecordedCurrentStall = false;
	RecoveryManeuverTimer = 0.f;
	RecoveryStrafeSign = (Config.PlayerSlotIndex % 2 == 0) ? 1.f : -1.f;
	InteractCooldownSeconds = 0.f;
	HesitationTimerSeconds = 0.f;

	CachedPathPoints.Reset();
	CachedPathIndex = 0;
	CachedPathGoal = FVector::ZeroVector;
	RepathTimerSeconds = 0.f;
	bLastPathValid = false;

	LastTargetEnemy.Reset();
	TargetReactionTimer = 0.f;
	BurstTimerSeconds = 0.f;
	bInBurstFire = false;
	bCurrentBurstOnTarget = true;
	BurstYawMissDeg = 0.f;
	BurstPitchMissDeg = 0.f;
	AimSwayPhase = Rng.FRandRange(0.f, UE_TWO_PI);
	StrafeSign = (Config.PlayerSlotIndex % 2 == 0) ? 1.f : -1.f;
	StrafeSwitchTimer = Rng.FRandRange(1.2f, 2.8f);
	SemiAutoPulseTimer = 0.f;
	DodgeReactionTimer = 0.f;
	bWaitingToDodge = false;

	if (InitialWorld)
	{
		InputDriver.RefreshBindings(UOutpostSettings::Get(InitialWorld));
		ApplyNetworkSimulation(InitialWorld);
	}

	UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot: gestartet — Variante=%s, Seed=%d (effektiv %d, Slot %d), HitRate=%.2f, Speed=%.2f, Lag=%dms"),
		*FOutpostPlaytestBotConfig::VariantToString(Config.Variant),
		Config.Seed,
		EffSeed,
		Config.PlayerSlotIndex,
		Config.TargetHitRate,
		Config.MoveSpeedScale,
		Config.SimulatedPingMs);
}

void FOutpostPlaytestBot::StopRun(UWorld* World, const FString& Reason)
{
	if (!bRunning)
	{
		return;
	}
	const FString VerdictStr = FString::Printf(TEXT("abgebrochen (%s)"), *Reason);
	FinishRun(World, false, VerdictStr, Reason);
}

void FOutpostPlaytestBot::HandleWorldCleanup(UWorld* World)
{
	if (!bRunning)
	{
		return;
	}
	if (UOutpostInputRouter* Router = World ? UOutpostInputRouter::Get(World) : nullptr)
	{
		InputDriver.ReleaseAll(Router->GetCore());
	}
	CachedPathPoints.Reset();
	CachedPathIndex = 0;
	bLastPathValid = false;
	bLocalClientNavBuilt = false;
	LastTargetEnemy.Reset();
	bHasStuckAnchor = false;
}

void FOutpostPlaytestBot::HandleWorldInitialized(UWorld* NewWorld)
{
	if (!bRunning || !NewWorld)
	{
		return;
	}
	bAppliedNetLag = false;
	bLocalClientNavBuilt = false;
	InputDriver.RefreshBindings(UOutpostSettings::Get(NewWorld));
	if (Phase == EBotPhase::WaitingAfterMidRunReload)
	{
		ReloadGraceTimer = 0.f;
	}
}

void FOutpostPlaytestBot::ApplyNetworkSimulation(UWorld* World)
{
	if (!World || Config.SimulatedPingMs <= 0 || bAppliedNetLag)
	{
		return;
	}
	if (UNetDriver* NetDriver = World->GetNetDriver())
	{
#if DO_ENABLE_NET_TEST
		FPacketSimulationSettings Sim = NetDriver->PacketSimulationSettings;
		Sim.PktLag = Config.SimulatedPingMs;
		Sim.PktLagVariance = Config.SimulatedPingVarianceMs;
		NetDriver->SetPacketSimulationSettings(Sim);
		bAppliedNetLag = true;
		UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot: Netz-Latenz aktiviert: PktLag=%d ms (+/- %d ms)"),
			Config.SimulatedPingMs, Config.SimulatedPingVarianceMs);
#else
		if (GEngine)
		{
			GEngine->Exec(World, *FString::Printf(TEXT("Net PktLag=%d"), Config.SimulatedPingMs));
			bAppliedNetLag = true;
		}
#endif
	}
}

void FOutpostPlaytestBot::EnsureClientNavMeshIfNeeded(UWorld* World)
{
	if (!World || bLocalClientNavBuilt || World->GetNetMode() != NM_Client)
	{
		return;
	}
	// On pure NM_Client, AOutpostArena::BuildNavigation skips NavMesh creation; build a local client-side NavMesh
	// over the graybox geometry so remote playtest bots navigate on the real NavMesh just like standalone/server bots.
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::GameMode);
		NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	}
	if (!NavSys)
	{
		return;
	}
	if (!NavSys->NavDataSet.IsEmpty())
	{
		bLocalClientNavBuilt = true;
		return;
	}

	FBox Bounds(ForceInit);
	if (const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World); Data && Data->IsLoaded())
	{
		for (const FOutpostGrayboxBox& Box : Data->Boxes())
		{
			const float MaxHalf = FMath::Max3(Box.Size.X, Box.Size.Y, Box.Size.Z) * 0.5f;
			Bounds += FBox(Box.Center - FVector(MaxHalf), Box.Center + FVector(MaxHalf));
		}
	}
	if (!Bounds.IsValid)
	{
		Bounds = FBox(FVector(-30000.f, -30000.f, -4000.f), FVector(30000.f, 30000.f, 4000.f));
	}
	else
	{
		Bounds = Bounds.ExpandBy(500.f);
	}

	const FTransform BoundsTransform(Bounds.GetCenter());
	ANavMeshBoundsVolume* Volume = World->SpawnActorDeferred<ANavMeshBoundsVolume>(
		ANavMeshBoundsVolume::StaticClass(),
		BoundsTransform,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Volume)
	{
		UBoxComponent* BoxComp = NewObject<UBoxComponent>(Volume);
		BoxComp->SetMobility(EComponentMobility::Static);
		BoxComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BoxComp->SetCanEverAffectNavigation(false);
		BoxComp->SetBoxExtent(Bounds.GetExtent(), false);
		BoxComp->SetupAttachment(Volume->GetRootComponent());
		BoxComp->RegisterComponent();
		Volume->FinishSpawning(BoundsTransform);

		NavSys->OnNavigationBoundsUpdated(Volume);
		NavSys->Tick(0.f);
		NavSys->Build();
		bLocalClientNavBuilt = true;
	}
}

void FOutpostPlaytestBot::DismissMenusIfNeeded(UWorld* World)
{
	if (!World || !Config.bAutoDismissMenu)
	{
		return;
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World); Menu && Menu->IsMenuOpen())
	{
		if (Menu->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			if (Config.Variant == EOutpostPlaytestVariant::Coop75ms && World->GetNetMode() != NM_Standalone)
			{
				Menu->CloseMenu();
			}
			else
			{
				Menu->PlayOfflineRequested();
			}
		}
		else if (Menu->GetScreen() == EOutpostMenuScreen::EscapeMenu)
		{
			Menu->CloseMenu();
		}
	}
}

APlayerController* FOutpostPlaytestBot::ResolveLocalController(UWorld* World) const
{
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			return PC;
		}
	}
	return World->GetFirstPlayerController();
}

AOutpostCharacter* FOutpostPlaytestBot::ResolveLocalCharacter(UWorld* World, APlayerController*& OutPC) const
{
	OutPC = ResolveLocalController(World);
	if (OutPC)
	{
		if (AOutpostCharacter* Char = Cast<AOutpostCharacter>(OutPC->GetPawn()))
		{
			return Char;
		}
	}
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		if (It->IsLocallyControlled())
		{
			return *It;
		}
	}
	return nullptr;
}

FString FOutpostPlaytestBot::ResolveLocalPlayerKey(UWorld* World, const APlayerController* PC, const AOutpostCharacter* Char) const
{
	if (Char)
	{
		const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
		if (!Key.IsEmpty())
		{
			return Key;
		}
	}
	if (PC)
	{
		const FString Key = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
		if (!Key.IsEmpty())
		{
			return Key;
		}
	}
	return TEXT("local");
}

bool FOutpostPlaytestBot::QueryActiveQuestSummary(UWorld* World, const FString& PlayerKey, FOutpostReplicatedQuestSummary& OutSummary) const
{
	if (!World)
	{
		return false;
	}
	if (const UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World))
	{
		if (QS->GetPlayerSummary(PlayerKey, OutSummary))
		{
			return true;
		}
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(World))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			OutSummary = *Rep;
			return true;
		}
	}
	return false;
}

FString FOutpostPlaytestBot::DiagnoseDeathCause(UWorld* World, const AOutpostCharacter* Char) const
{
	if (!World || !Char)
	{
		return TEXT("Unbekannt");
	}
	FVector DamageOrigin = FVector::ZeroVector;
	const bool bHasOrigin = Char->GetLastDamageOrigin(DamageOrigin);
	const FVector RefPos = bHasOrigin ? DamageOrigin : Char->GetActorLocation();

	const AOutpostEnemy* Closest = nullptr;
	float BestDistSq = FMath::Square(1800.f);
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), RefPos);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Closest = *It;
		}
	}
	if (Closest)
	{
		const float DistToPlayer = FVector::Dist(Closest->GetActorLocation(), Char->GetActorLocation());
		const FName Tag = Closest->GetQuestEnemyTag();
		return FString::Printf(TEXT("Gegner: %s (Tag: %s, Distanz %.0f cm)"),
			*Closest->Def().Id,
			Tag.IsNone() ? TEXT("-") : *Tag.ToString(),
			DistToPlayer);
	}
	if (bHasOrigin)
	{
		return FString::Printf(TEXT("Schadensquelle bei (%.0f, %.0f, %.0f)"), DamageOrigin.X, DamageOrigin.Y, DamageOrigin.Z);
	}
	return TEXT("Unbekannt / Umgebung");
}

void FOutpostPlaytestBot::RecordCombatEndAmmo(AOutpostCharacter* Char, FName QuestId, FName ObjectiveId, const FString& ContextLabel)
{
	if (!Char)
	{
		return;
	}
	FOutpostBotCombatAmmoRecord Rec;
	Rec.TimeSeconds = RunElapsedSeconds;
	Rec.QuestId = QuestId;
	Rec.ObjectiveId = ObjectiveId;
	Rec.ContextLabel = ContextLabel;
	Rec.ActiveWeaponIndex = Char->GetWeaponIndex();
	Rec.ActiveWeaponId = Char->Weapon().Id;
	Rec.Magazine = Char->GetMagazine();
	Rec.Reserve = Char->GetReserve();
	Rec.ShotsFiredInFight = FMath::Max(0, Report.Ammo.ShotsFired - FightStartShotsFired);
	Rec.ReloadsInFight = FMath::Max(0, Report.Ammo.ReloadsStarted - FightStartReloads);
	Report.CombatEndAmmo.Add(MoveTemp(Rec));
	FightStartShotsFired = Report.Ammo.ShotsFired;
	FightStartReloads = Report.Ammo.ReloadsStarted;
}

void FOutpostPlaytestBot::CloseCurrentQuestRecord(bool bCompleted)
{
	if (!Report.Quests.IsValidIndex(CurrentQuestRecordIndex))
	{
		return;
	}
	FOutpostBotQuestRecord& QRec = Report.Quests[CurrentQuestRecordIndex];
	QRec.EndSeconds = RunElapsedSeconds;
	QRec.GrossDurationSeconds = FMath::Max(0.0, QRec.EndSeconds - QRec.StartSeconds);
	QRec.bCompleted = bCompleted;
	QRec.bIntentionalDeathTested = QuestsWithDeathTested.Contains(QRec.QuestId);
	QRec.bReloadTested = QuestsWithReloadTested.Contains(QRec.QuestId);
	CurrentQuestRecordIndex = INDEX_NONE;
}

void FOutpostPlaytestBot::CloseCurrentObjectiveRecord(AOutpostCharacter* Char, bool bCompleted)
{
	if (!Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
	{
		return;
	}
	FOutpostBotObjectiveRecord& Rec = Report.Objectives[CurrentObjectiveRecordIndex];
	Rec.EndSeconds = RunElapsedSeconds;
	Rec.DurationSeconds = FMath::Max(0.0, Rec.EndSeconds - Rec.StartSeconds);
	Rec.bCompleted = bCompleted;
	if (bCompleted)
	{
		CompletedObjectivesCount++;
		if (Char && (Rec.ObjectiveType == TEXT("defeat_enemies") || Rec.ObjectiveType == TEXT("survive_time") || Rec.ShotsFiredDuring > 0))
		{
			RecordCombatEndAmmo(Char, Rec.QuestId, Rec.ObjectiveId, Rec.LabelEn.IsEmpty() ? Rec.ObjectiveId.ToString() : Rec.LabelEn);
		}
	}
	CurrentObjectiveRecordIndex = INDEX_NONE;
}

void FOutpostPlaytestBot::TrackObjectiveTransitions(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary)
{
	const bool bQuestChanged = (Summary.PrimaryQuestId != ActiveQuestId);
	const bool bObjectiveChanged = bQuestChanged || (Summary.PrimaryObjectiveId != ActiveObjectiveId);
	const bool bProgressChanged = (Summary.ProgressCurrent != LastObservedProgressCurrent)
		|| (Summary.CompletedQuestCount != LastObservedCompletedQuests);

	if (bObjectiveChanged || bProgressChanged)
	{
		LastObjectiveProgressSeconds = RunElapsedSeconds;
		StallTimerSeconds = 0.f;
		ContinuousObjectiveStallSeconds = 0.f;
		bRecordedCurrentStall = false;
	}

	if (bQuestChanged)
	{
		if (CurrentQuestRecordIndex != INDEX_NONE)
		{
			const bool bPrevCompleted = (Summary.CompletedQuestCount > LastObservedCompletedQuests) || Summary.bCampaignEnded;
			CloseCurrentQuestRecord(bPrevCompleted);
		}
		if (!Summary.PrimaryQuestId.IsNone())
		{
			int32 ExistingIdx = Report.Quests.IndexOfByPredicate([&](const FOutpostBotQuestRecord& Q)
			{
				return Q.QuestId == Summary.PrimaryQuestId;
			});
			if (ExistingIdx != INDEX_NONE)
			{
				CurrentQuestRecordIndex = ExistingIdx;
			}
			else
			{
				FOutpostBotQuestRecord QRec;
				QRec.QuestId = Summary.PrimaryQuestId;
				QRec.TitleEn = Summary.QuestTitleEn;
				QRec.StartSeconds = RunElapsedSeconds;
				QRec.EndSeconds = RunElapsedSeconds;
				CurrentQuestRecordIndex = Report.Quests.Add(MoveTemp(QRec));
			}
		}
	}

	if (bObjectiveChanged)
	{
		if (CurrentObjectiveRecordIndex != INDEX_NONE)
		{
			CloseCurrentObjectiveRecord(Char, true);
		}
		ActiveQuestId = Summary.PrimaryQuestId;
		ActiveObjectiveId = Summary.PrimaryObjectiveId;
		FightStartShotsFired = Report.Ammo.ShotsFired;
		FightStartReloads = Report.Ammo.ReloadsStarted;
		bWasInActiveCombat = false;

		if (!ActiveQuestId.IsNone() && !ActiveObjectiveId.IsNone())
		{
			FOutpostBotObjectiveRecord Rec;
			Rec.QuestId = ActiveQuestId;
			Rec.ObjectiveId = ActiveObjectiveId;
			Rec.LabelEn = Summary.ObjectiveLabelEn;
			Rec.StartSeconds = RunElapsedSeconds;
			Rec.EndSeconds = RunElapsedSeconds;
			if (const UOutpostQuestData* QData = UOutpostQuestData::Find(World))
			{
				if (const FOutpostQuestDef* QDef = QData->FindQuest(ActiveQuestId))
				{
					for (const FOutpostQuestObjectiveDef& Obj : QDef->Objectives)
					{
						if (Obj.Id == ActiveObjectiveId)
						{
							Rec.ObjectiveType = ObjectiveTypeToString(Obj.Type);
							break;
						}
					}
				}
			}
			CurrentObjectiveRecordIndex = Report.Objectives.Add(Rec);
			UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot [%.1fs]: neues Ziel %s / %s (%s)"),
				RunElapsedSeconds, *ActiveQuestId.ToString(), *ActiveObjectiveId.ToString(), *Rec.LabelEn);
		}
		CachedPathPoints.Reset();
		CachedPathIndex = 0;
		bLastPathValid = false;
	}

	LastObservedProgressCurrent = Summary.ProgressCurrent;
	LastObservedCompletedQuests = Summary.CompletedQuestCount;
	Report.CompletedQuests = Summary.CompletedQuestCount;
	Report.TotalQuests = FMath::Max(Report.TotalQuests, Summary.TotalQuestCount);
}

void FOutpostPlaytestBot::UpdateBossFightTracking(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary, float DeltaSeconds)
{
	if (!World)
	{
		return;
	}
	// Detect active boss (Porter or Brood Mother) via live boss actor or objective id.
	FString FoundBossId;
	FString FoundBossName;
	double TargetMinSec = 120.0;
	bool bBossLivingInWorld = false;

	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsAlive()) continue;
		const FName Tag = It->GetQuestEnemyTag();
		const UOutpostBossComponent* BossComp = It->GetBossComponent();
		if (Tag == FName(TEXT("Enemy.Miniboss.Porter")) || (BossComp && BossComp->GetBossKind() == EOutpostBossKind::Porter))
		{
			if (ActiveObjectiveId == FName(TEXT("h2_kill_porter")) || (Char && FVector::DistSquared(Char->GetActorLocation(), It->GetActorLocation()) <= FMath::Square(3200.f)))
			{
				FoundBossId = TEXT("porter");
				FoundBossName = TEXT("The Porter");
				TargetMinSec = 120.0;
				bBossLivingInWorld = true;
				break;
			}
		}
		else if (Tag == FName(TEXT("Enemy.Boss.BroodMother")) || (BossComp && BossComp->GetBossKind() == EOutpostBossKind::BroodMother))
		{
			if (ActiveObjectiveId == FName(TEXT("h8_kill_brood_mother")) || (Char && FVector::DistSquared(Char->GetActorLocation(), It->GetActorLocation()) <= FMath::Square(4200.f)))
			{
				FoundBossId = TEXT("broodmother");
				FoundBossName = TEXT("Die Brutmutter");
				TargetMinSec = 180.0;
				bBossLivingInWorld = true;
				break;
			}
		}
	}

	auto FindOrAddBossRecord = [&](const FString& BossId, const FString& DisplayName, double MinSec) -> FOutpostBotBossFightRecord&
	{
		for (FOutpostBotBossFightRecord& R : Report.BossFights)
		{
			if (R.BossId.Equals(BossId, ESearchCase::IgnoreCase))
			{
				return R;
			}
		}
		FOutpostBotBossFightRecord NewRec;
		NewRec.BossId = BossId;
		NewRec.DisplayName = DisplayName;
		NewRec.QuestId = Summary.PrimaryQuestId;
		NewRec.ObjectiveId = Summary.PrimaryObjectiveId;
		NewRec.TargetMinSeconds = MinSec;
		return Report.BossFights[Report.BossFights.Add(MoveTemp(NewRec))];
	};

	if (bBossLivingInWorld && !FoundBossId.IsEmpty())
	{
		FOutpostBotBossFightRecord& Rec = FindOrAddBossRecord(FoundBossId, FoundBossName, TargetMinSec);
		if (ActiveBossFightId != FoundBossId)
		{
			ActiveBossFightId = FoundBossId;
			ActiveBossAttemptSeconds = 0.0;
			bActiveBossEngagedThisAttempt = true;
			Rec.Attempts++;
		}
		if (Char && Char->IsAlive() && !bIntentionalDeathInProgress && !bRespawningFromIntentionalDeath)
		{
			ActiveBossAttemptSeconds += DeltaSeconds;
			Rec.TotalFightSeconds += DeltaSeconds;
		}
		if (Char)
		{
			Rec.EndMagazine = Char->GetMagazine();
			Rec.EndReserve = Char->GetReserve();
		}
	}
	else if (!ActiveBossFightId.IsEmpty() && bActiveBossEngagedThisAttempt)
	{
		// Boss no longer alive -> check whether we moved past the boss objective (victory!) vs. died/reset!
		const bool bBossObjectiveDone =
			(ActiveBossFightId == TEXT("porter") && ActiveObjectiveId != FName(TEXT("h2_kill_porter")))
			|| (ActiveBossFightId == TEXT("broodmother") && ActiveObjectiveId != FName(TEXT("h8_kill_brood_mother")));
		if (bBossObjectiveDone)
		{
			for (FOutpostBotBossFightRecord& Rec : Report.BossFights)
			{
				if (Rec.BossId == ActiveBossFightId)
				{
					Rec.WinningAttemptSeconds = ActiveBossAttemptSeconds;
					Rec.bCompleted = true;
					Rec.bMeetsDurationGoal = (Rec.WinningAttemptSeconds >= Rec.TargetMinSeconds);
					Rec.bIntentionalLossTested = BossesWithLossTested.Contains(Rec.BossId);
					if (Char)
					{
						Rec.EndMagazine = Char->GetMagazine();
						Rec.EndReserve = Char->GetReserve();
					}
					break;
				}
			}
			ActiveBossFightId.Reset();
			ActiveBossAttemptSeconds = 0.0;
			bActiveBossEngagedThisAttempt = false;
		}
	}
}

bool FOutpostPlaytestBot::HandleSafeConversation(UWorld* World, APlayerController* PC, const FString& PlayerKey, float DeltaSeconds)
{
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!DialogSys || !DialogSys->IsPlayerInSafeConversation(PlayerKey))
	{
		ConversationChoiceThinkTimer = 0.f;
		return false;
	}

	FOutpostDialogConversationSnapshot Snap;
	DialogSys->GetConversationSnapshotForPlayer(PlayerKey, Snap);
	if (!Snap.bInConversation)
	{
		return false;
	}

	// SafeConversation (I6a): listen like a real player (Auto runs automatically); when a silent gesture choice
	// appears (e.g. H2-14 Nod / Shake your head), pick one deterministically after a short human pause!
	if (Snap.bWaitingForChoice && !Snap.Choices.IsEmpty())
	{
		ConversationChoiceThinkTimer += DeltaSeconds;
		if (ConversationChoiceThinkTimer >= 1.2f)
		{
			ConversationChoiceThinkTimer = 0.f;
			const int32 ChoiceIdx = (Snap.Choices.Num() > 1) ? Rng.RandRange(0, Snap.Choices.Num() - 1) : 0;
			if (const AOutpostPlayerController* OutpostPC = Cast<AOutpostPlayerController>(PC))
			{
				if (UOutpostQuestControllerComponent* QC = OutpostPC->GetQuestControllerComponent())
				{
					QC->RequestSelectDialogChoice(ChoiceIdx);
					return true;
				}
			}
			DialogSys->SelectDialogChoiceForPlayer(PlayerKey, ChoiceIdx);
		}
	}
	else if (Snap.bWaitingForManualAdvance)
	{
		ConversationChoiceThinkTimer += DeltaSeconds;
		if (ConversationChoiceThinkTimer >= 0.8f)
		{
			ConversationChoiceThinkTimer = 0.f;
			if (const AOutpostPlayerController* OutpostPC = Cast<AOutpostPlayerController>(PC))
			{
				if (UOutpostQuestControllerComponent* QC = OutpostPC->GetQuestControllerComponent())
				{
					QC->RequestAdvanceDialog();
					return true;
				}
			}
			DialogSys->AdvanceLineForPlayer(PlayerKey);
		}
	}
	else
	{
		ConversationChoiceThinkTimer = 0.f;
	}
	return true;
}

bool FOutpostPlaytestBot::HandleLadderNavigation(
	UWorld* World,
	AOutpostCharacter* Char,
	UOutpostInputRouter* Router,
	const FVector& ObjectiveGoal,
	FVector& OutMoveGoal,
	bool& bOutClimbingControlHandled,
	FString& OutDiagHint)
{
	bOutClimbingControlHandled = false;
	if (!World || !Char || !Router)
	{
		return false;
	}
	LadderMountCooldown = FMath::Max(0.f, LadderMountCooldown - 0.05f);

	const FVector PlayerLoc = Char->GetActorLocation();
	const bool bNeedClimbUp = (ObjectiveGoal.Z > PlayerLoc.Z + 400.f);
	const bool bNeedClimbDown = (PlayerLoc.Z > ObjectiveGoal.Z + 400.f) && (PlayerLoc.Z > 800.f);

	// Already on a ladder -> drive real forward/back input via OutpostInputRouter until dismount!
	if (Char->IsClimbing())
	{
		const float ClimbAxis = (ObjectiveGoal.Z >= PlayerLoc.Z) ? 1.f : -1.f;
		InputDriver.SetMoveStick(Router->GetCore(), ClimbAxis, 0.f);
		InputDriver.SetActionHeld(Router->GetCore(), FName(TEXT("Sprint")), false);
		InputDriver.SetActionHeld(Router->GetCore(), FName(TEXT("Fire")), false);
		bOutClimbingControlHandled = true;
		OutMoveGoal = ObjectiveGoal;
		OutDiagHint = (ClimbAxis > 0.f) ? TEXT("leiter_hoch_klettern") : TEXT("leiter_runter_klettern");
		return true;
	}

	if (!bNeedClimbUp && !bNeedClimbDown)
	{
		return false;
	}

	const UOutpostLadderSubsystem* LadderSys = UOutpostLadderSubsystem::Find(World);
	if (!LadderSys || LadderSys->GetLadders().IsEmpty())
	{
		return false;
	}

	const FOutpostLadderDef* BestLadder = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOutpostLadderDef& Def : LadderSys->GetLadders())
	{
		if (!Def.IsValid()) continue;
		if (bNeedClimbUp && Def.TopPoint.Z >= ObjectiveGoal.Z - 500.f && Def.BottomPoint.Z <= PlayerLoc.Z + 350.f)
		{
			const float D2 = FVector::DistSquared2D(PlayerLoc, Def.BottomPoint);
			if (D2 < BestDistSq)
			{
				BestDistSq = D2;
				BestLadder = &Def;
			}
		}
		else if (bNeedClimbDown && Def.TopPoint.Z >= PlayerLoc.Z - 350.f && Def.BottomPoint.Z <= ObjectiveGoal.Z + 500.f)
		{
			const float D2 = FVector::DistSquared2D(PlayerLoc, Def.TopPoint);
			if (D2 < BestDistSq)
			{
				BestDistSq = D2;
				BestLadder = &Def;
			}
		}
	}
	if (!BestLadder)
	{
		return false;
	}

	if (Char->CanMountNearbyLadder() && LadderMountCooldown <= 0.f)
	{
		InputDriver.PulseAction(Router->GetCore(), FName(TEXT("Use")));
		Report.Ammo.InteractPresses++;
		LadderMountCooldown = 0.8f;
		OutDiagHint = TEXT("leiter_besteigen");
	}
	OutMoveGoal = bNeedClimbUp
		? (BestLadder->BottomPoint + BestLadder->ClimbOutNormal * 45.f)
		: BestLadder->TopPoint;
	return true;
}

void FOutpostPlaytestBot::UpdateTelemetry(UWorld* World, AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary, float DeltaSeconds)
{
	if (!Char)
	{
		return;
	}

	// 1. Death edge detection
	const bool bAlive = Char->IsAlive();
	if (bWasAliveLastTick && !bAlive)
	{
		FOutpostBotDeathRecord Death;
		Death.TimeSeconds = RunElapsedSeconds;
		Death.LocationCm = Char->GetActorLocation();
		Death.QuestId = ActiveQuestId;
		Death.ObjectiveId = ActiveObjectiveId;
		Death.Cause = DiagnoseDeathCause(World, Char);
		Death.bIntentionalTestDeath = bIntentionalDeathInProgress;
		Report.Deaths.Add(Death);
		if (Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
		{
			Report.Objectives[CurrentObjectiveRecordIndex].DeathsDuring++;
		}
		if (Report.Quests.IsValidIndex(CurrentQuestRecordIndex))
		{
			Report.Quests[CurrentQuestRecordIndex].DeathsDuring++;
		}
		if (!ActiveQuestId.IsNone())
		{
			QuestsWithDeathTested.Add(ActiveQuestId);
		}
		if (!ActiveBossFightId.IsEmpty())
		{
			BossesWithLossTested.Add(ActiveBossFightId);
			for (FOutpostBotBossFightRecord& BossRec : Report.BossFights)
			{
				if (BossRec.BossId == ActiveBossFightId)
				{
					BossRec.Losses++;
					if (bIntentionalDeathInProgress)
					{
						BossRec.bIntentionalLossTested = true;
					}
					break;
				}
			}
			// Reset attempt timer so the winning attempt duration measures only the actual winning fight!
			ActiveBossAttemptSeconds = 0.0;
			bActiveBossEngagedThisAttempt = false;
			ActiveBossFightId.Reset();
		}
		if (bIntentionalDeathInProgress)
		{
			bIntentionalDeathInProgress = false;
			bRespawningFromIntentionalDeath = true;
		}
		UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot [%.1fs]: Tod bei (%.0f, %.0f, %.0f) [TestTod=%d] — %s"),
			RunElapsedSeconds, Death.LocationCm.X, Death.LocationCm.Y, Death.LocationCm.Z, Death.bIntentionalTestDeath ? 1 : 0, *Death.Cause);
	}
	else if (!bWasAliveLastTick && bAlive)
	{
		bRespawningFromIntentionalDeath = false;
	}
	bWasAliveLastTick = bAlive;

	// 2. Shots fired & weapon swap detection (observed purely from public Character getters)
	const int32 CurWeapon = Char->GetWeaponIndex();
	const int32 CurMag = Char->GetMagazine();
	if (LastWeaponIndex != INDEX_NONE && CurWeapon != LastWeaponIndex)
	{
		Report.Ammo.WeaponSwaps++;
		LastMagazine = CurMag;
	}
	else if (LastMagazine >= 0 && CurMag < LastMagazine && bAlive)
	{
		const int32 Fired = LastMagazine - CurMag;
		Report.Ammo.ShotsFired += Fired;
		if (Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
		{
			Report.Objectives[CurrentObjectiveRecordIndex].ShotsFiredDuring += Fired;
		}
		if (CurMag == 0)
		{
			Report.Ammo.EmptyMagEvents++;
		}
	}
	LastWeaponIndex = CurWeapon;
	LastMagazine = CurMag;

	// 3. Hit / Weakspot / Kill observation via public HUD hitmark readout
	float HitAge = 999.f;
	const EOutpostHitMark Mark = Char->GetHitMark(HitAge);
	if (Mark != EOutpostHitMark::None && HitAge < LastHitMarkAge - 0.005f && HitAge < 0.25f)
	{
		Report.Ammo.ShotsHit++;
		if (Mark == EOutpostHitMark::Weakspot)
		{
			Report.Ammo.ShotsWeakspot++;
		}
		else if (Mark == EOutpostHitMark::Kill)
		{
			Report.Ammo.ShotsKill++;
		}
		// Landing real shots on enemies counts as live combat progress for stuck detection.
		StallTimerSeconds = FMath::Max(0.f, StallTimerSeconds - 3.f);
		ContinuousObjectiveStallSeconds = FMath::Max(0.f, ContinuousObjectiveStallSeconds - 2.f);
	}
	LastHitMarkAge = HitAge;

	// 4. Reload & Dodge edge detection
	const bool bReloading = Char->IsReloading();
	if (bReloading && !bWasReloadingLastTick)
	{
		Report.Ammo.ReloadsStarted++;
		if (Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
		{
			Report.Objectives[CurrentObjectiveRecordIndex].ReloadsDuring++;
		}
	}
	bWasReloadingLastTick = bReloading;

	const bool bDodging = Char->IsDodging();
	if (bDodging && !bWasDodgingLastTick)
	{
		Report.Ammo.DodgesTriggered++;
	}
	bWasDodgingLastTick = bDodging;

	Report.Ammo.EndingWeaponIndex = CurWeapon;
	Report.Ammo.EndingMagazine = CurMag;
	Report.Ammo.EndingReserve = Char->GetReserve();
}

void FOutpostPlaytestBot::UpdateStuckTracking(
	UWorld* World,
	const AOutpostCharacter* Char,
	const FOutpostReplicatedQuestSummary& Summary,
	const FVector& DesiredGoal,
	bool bExpectingStationaryWait,
	const FString& DiagnosticHint,
	float DeltaSeconds)
{
	if (!Char || !Char->IsAlive())
	{
		return;
	}
	const FVector Loc = Char->GetActorLocation();
	if (!bHasStuckAnchor)
	{
		StuckAnchorLocation = Loc;
		bHasStuckAnchor = true;
		StallTimerSeconds = 0.f;
		return;
	}

	if (bExpectingStationaryWait)
	{
		// Riding a moving elevator, waiting out a SurviveTime timer or wave warning is intentional waiting.
		StallTimerSeconds = 0.f;
		StuckAnchorLocation = Loc;
		bRecordedCurrentStall = false;
		return;
	}

	ContinuousObjectiveStallSeconds += DeltaSeconds;

	if (FVector::Dist(Loc, StuckAnchorLocation) >= 180.f)
	{
		StuckAnchorLocation = Loc;
		StallTimerSeconds = 0.f;
		bRecordedCurrentStall = false;
		return;
	}

	StallTimerSeconds += DeltaSeconds;

	// Attempt genuine human-like unstuck maneuver (backstep/strafe/jump via OutpostInputRouter — never teleport!)
	if (StallTimerSeconds >= 4.0f && RecoveryManeuverTimer <= 0.f)
	{
		RecoveryManeuverTimer = 1.6f;
		RecoveryStrafeSign = (Rng.GetFraction() < 0.5f) ? -1.f : 1.f;
		CachedPathPoints.Reset();
		RepathTimerSeconds = 0.f;
	}

	if (StallTimerSeconds >= Config.StuckAlertThresholdSeconds)
	{
		if (!bRecordedCurrentStall)
		{
			FOutpostBotStuckRecord Rec;
			Rec.StartTimeSeconds = FMath::Max(0.0, RunElapsedSeconds - StallTimerSeconds);
			Rec.DurationSeconds = StallTimerSeconds;
			Rec.PlayerLocationCm = Loc;
			Rec.TargetLocationCm = DesiredGoal;
			Rec.QuestId = Summary.PrimaryQuestId;
			Rec.ObjectiveId = Summary.PrimaryObjectiveId;
			Rec.ObjectiveLabel = Summary.ObjectiveLabelEn;
			Rec.ProgressCurrent = Summary.ProgressCurrent;
			Rec.ProgressRequired = Summary.ProgressRequired;
			Rec.Reason = DiagnosticHint.IsEmpty()
				? (bLastPathValid ? TEXT("bewegung_blockiert") : TEXT("kein_navmesh_pfad"))
				: DiagnosticHint;
			Report.StuckSpots.Add(Rec);
			bRecordedCurrentStall = true;
			if (Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
			{
				Report.Objectives[CurrentObjectiveRecordIndex].StuckCountDuring++;
			}
			UE_LOG(LogTemp, Warning, TEXT("outpost.PlaytestBot [%.1fs]: Hänger > %.0fs bei (%.0f, %.0f, %.0f), Ziel %s/%s (%s)"),
				RunElapsedSeconds, Config.StuckAlertThresholdSeconds,
				Loc.X, Loc.Y, Loc.Z,
				*Rec.QuestId.ToString(), *Rec.ObjectiveId.ToString(), *Rec.Reason);
		}
		else if (!Report.StuckSpots.IsEmpty())
		{
			Report.StuckSpots.Last().DurationSeconds = StallTimerSeconds;
		}
	}

	if (StallTimerSeconds >= Config.AbortOnStuckSeconds || ContinuousObjectiveStallSeconds >= Config.AbortOnStuckSeconds * 2.5f)
	{
		Report.StuckQuestId = Summary.PrimaryQuestId;
		Report.StuckObjectiveId = Summary.PrimaryObjectiveId;
		const FString VerdictStr = FString::Printf(TEXT("hängt bei %s / %s"),
			*Summary.PrimaryQuestId.ToString(),
			*Summary.PrimaryObjectiveId.ToString());
		FinishRun(World, false, VerdictStr, DiagnosticHint.IsEmpty() ? TEXT("keine Bewegung / kein Ziel-Fortschritt") : DiagnosticHint);
	}
}

bool FOutpostPlaytestBot::HasWeaponLineOfSight(UWorld* World, const AOutpostCharacter* Char, const AOutpostEnemy* Enemy) const
{
	if (!World || !Char || !Enemy)
	{
		return false;
	}
	const FVector Eye = Char->GetPawnViewLocation();
	const FVector AimPoint = Enemy->GetActorLocation() + FVector(0.f, 0.f, 55.f * Enemy->GetEffectiveScale());
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostBotLOS), false, Char);
	if (!World->LineTraceSingleByChannel(Hit, Eye, AimPoint, OUTPOST_WEAPON_TRACE, Query))
	{
		return true;
	}
	return Hit.GetActor() == Enemy;
}

AOutpostEnemy* FOutpostPlaytestBot::SelectCombatTarget(
	UWorld* World,
	const AOutpostCharacter* Char,
	const FOutpostQuestObjectiveDef* ObjDef,
	bool bWaveActive,
	const FVector& WaveBreachPoint,
	bool& bOutHasLineOfSight) const
{
	bOutHasLineOfSight = false;
	if (!World || !Char)
	{
		return nullptr;
	}

	const FVector PlayerLoc = Char->GetActorLocation();
	const float MaxEngageDistSq = FMath::Square(FMath::Max(3200.f, Char->Weapon().RangeMeters * 100.f * 0.9f));
	const FName WantedTag = (ObjDef && !ObjDef->EnemyTag.IsEmpty()) ? FName(*ObjDef->EnemyTag) : NAME_None;
	const FName ClearTag = (ObjDef && !ObjDef->RequiredClearEnemyTag.IsEmpty()) ? FName(*ObjDef->RequiredClearEnemyTag) : NAME_None;

	AOutpostEnemy* BestEnemy = nullptr;
	float BestScore = -TNumericLimits<float>::Max();
	bool bBestLOS = false;

	// Reuses the Schiessraum autopilot's living/non-invulnerable enemy scan, extended with
	// self-defense, Shepherd revive-beam priority, wave-breach priority, quest-tag matching and LOS.
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->IsAlive() || Enemy->IsInvulnerable())
		{
			continue;
		}
		const bool bIsRangeTarget = Enemy->IsRangeTarget();
		const bool bIsShootingRangeObj = ObjDef && ObjDef->Type == EOutpostObjectiveType::ShootingRange;
		if (bIsRangeTarget && !bIsShootingRangeObj)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(PlayerLoc, Enemy->GetActorLocation());
		const FName EnemyTag = Enemy->GetQuestEnemyTag();
		const bool bMatchesTag = (!WantedTag.IsNone() && EnemyTag == WantedTag)
			|| (!ClearTag.IsNone() && EnemyTag == ClearTag)
			|| (bIsRangeTarget && bIsShootingRangeObj);
		const bool bImmediateThreat = !bIsRangeTarget && DistSq <= FMath::Square(1200.f);
		const bool bIsDefeatObj = ObjDef && ObjDef->Type == EOutpostObjectiveType::DefeatEnemies;

		if (!bImmediateThreat && !bMatchesTag && !bWaveActive && !bIsDefeatObj)
		{
			continue;
		}
		if (!bMatchesTag && !bWaveActive && DistSq > MaxEngageDistSq)
		{
			continue;
		}

		const bool bLOS = (DistSq <= MaxEngageDistSq) && HasWeaponLineOfSight(World, Char, Enemy);
		const float Dist = FMath::Sqrt(DistSq);
		float Score = -Dist;
		if (bLOS) { Score += 2800.f; }
		if (bImmediateThreat) { Score += 2400.f; }
		if (Enemy->IsChannelingRevive()) { Score += 2200.f; } // Interrupt Shepherd revives first!
		if (bMatchesTag) { Score += 1600.f; }
		if (bWaveActive && !WaveBreachPoint.IsNearlyZero())
		{
			const float BreachDist = FVector::Dist(Enemy->GetActorLocation(), WaveBreachPoint);
			Score += FMath::Clamp(2500.f - BreachDist, 0.f, 2500.f);
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			BestEnemy = Enemy;
			bBestLOS = bLOS;
		}
	}

	bOutHasLineOfSight = bBestLOS;
	return BestEnemy;
}

bool FOutpostPlaytestBot::HandleLiftNavigation(
	UWorld* World,
	const AOutpostCharacter* Char,
	const FVector& ObjectiveGoal,
	FVector& OutMoveGoal,
	bool& bOutHoldInsideCabin,
	FString& OutDiagHint) const
{
	bOutHoldInsideCabin = false;
	if (!World || !Char)
	{
		return false;
	}
	const FVector PlayerLoc = Char->GetActorLocation();
	if (!OutpostLiftRules::IsPointInLowerNest(PlayerLoc) || ObjectiveGoal.Z <= -1000.f)
	{
		return false;
	}

	AOutpostLift* Lift = AOutpostLift::FindLift(World, Config.CoopPartyId);
	if (!Lift)
	{
		Lift = AOutpostLift::FindLift(World, 0);
	}
	if (!Lift || !Lift->IsBossDead())
	{
		return false;
	}

	const double ServerTime = World->GetTimeSeconds();
	const FVector CabinLoc = Lift->GetCabinLocationAtServerTime(ServerTime);
	const EOutpostLiftPhase LiftPhase = Lift->GetPhase();
	const bool bInside = OutpostLiftRules::IsPointInsideCabin(CabinLoc, PlayerLoc);

	if (LiftPhase == EOutpostLiftPhase::WaitingAtBottom)
	{
		if (bInside)
		{
			OutMoveGoal = CabinLoc;
			bOutHoldInsideCabin = true;
			OutDiagHint = TEXT("aufzug_abfahrt_abwarten");
			return true;
		}
		OutMoveGoal = CabinLoc;
		OutDiagHint = TEXT("aufzug_einsteigen");
		return true;
	}
	if (LiftPhase == EOutpostLiftPhase::MovingUp)
	{
		OutMoveGoal = CabinLoc;
		bOutHoldInsideCabin = true;
		OutDiagHint = TEXT("aufzug_fahrt_nach_oben");
		return true;
	}
	if (LiftPhase == EOutpostLiftPhase::ArrivedAtTop && bInside)
	{
		OutMoveGoal = OutpostLiftRules::ResolveSafeTopExitPosition(CabinLoc);
		OutDiagHint = TEXT("aufzug_oben_aussteigen");
		return true;
	}
	if (LiftPhase == EOutpostLiftPhase::ReturningDown)
	{
		OutMoveGoal = CabinLoc;
		bOutHoldInsideCabin = true;
		OutDiagHint = TEXT("aufzug_rueckfahrt_abwarten");
		return true;
	}
	return false;
}

void FOutpostPlaytestBot::UpdateNavPath(UWorld* World, const AOutpostCharacter* Char, const FVector& Goal, float DeltaSeconds)
{
	RepathTimerSeconds -= DeltaSeconds;
	const bool bGoalMoved = FVector::DistSquared(Goal, CachedPathGoal) > FMath::Square(250.f);
	if (!bGoalMoved && RepathTimerSeconds > 0.f && CachedPathPoints.IsValidIndex(CachedPathIndex))
	{
		return;
	}

	RepathTimerSeconds = 0.5f;
	CachedPathGoal = Goal;
	CachedPathPoints.Reset();
	CachedPathIndex = 0;
	bLastPathValid = false;

	if (!World || !Char)
	{
		return;
	}

	EnsureClientNavMeshIfNeeded(World);
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		return;
	}

	FVector NavGoal = Goal;
	FNavLocation Projected;
	if (NavSys->ProjectPointToNavigation(Goal, Projected, FVector(450.f, 450.f, 500.f)))
	{
		NavGoal = Projected.Location;
	}

	if (UNavigationPath* NavPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, Char->GetActorLocation(), NavGoal, const_cast<AOutpostCharacter*>(Char)))
	{
		if (NavPath->IsValid() && NavPath->PathPoints.Num() >= 2)
		{
			CachedPathPoints = NavPath->PathPoints;
			CachedPathIndex = 1;
			bLastPathValid = true;
		}
	}
}

FVector FOutpostPlaytestBot::ComputeSteeringDirection(UWorld* World, const AOutpostCharacter* Char, const FVector& FallbackGoal) const
{
	if (!Char)
	{
		return FVector::ForwardVector;
	}
	const FVector Loc = Char->GetActorLocation();
	FVector Waypoint = FallbackGoal;
	if (CachedPathPoints.IsValidIndex(CachedPathIndex))
	{
		Waypoint = CachedPathPoints[CachedPathIndex];
	}

	FVector DesiredDir = (Waypoint - Loc);
	DesiredDir.Z = 0.f;
	if (DesiredDir.SizeSquared() < KINDA_SMALL_NUMBER)
	{
		return Char->GetActorForwardVector().GetSafeNormal2D();
	}
	DesiredDir.Normalize();

	// Light 3-ray whisker obstacle avoidance so the bot glides cleanly around doorway corners and cover boxes.
	if (World)
	{
		const FVector Start = Loc + FVector(0.f, 0.f, 20.f);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostBotWhisker), false, Char);
		FHitResult CenterHit;
		if (World->LineTraceSingleByChannel(CenterHit, Start, Start + DesiredDir * 145.f, ECC_WorldStatic, Query))
		{
			const FVector LeftDir = DesiredDir.RotateAngleAxis(-42.f, FVector::UpVector);
			const FVector RightDir = DesiredDir.RotateAngleAxis(42.f, FVector::UpVector);
			FHitResult LeftHit, RightHit;
			const bool bLeftBlocked = World->LineTraceSingleByChannel(LeftHit, Start, Start + LeftDir * 175.f, ECC_WorldStatic, Query);
			const bool bRightBlocked = World->LineTraceSingleByChannel(RightHit, Start, Start + RightDir * 175.f, ECC_WorldStatic, Query);
			if (!bLeftBlocked && bRightBlocked)
			{
				return LeftDir;
			}
			if (!bRightBlocked && bLeftBlocked)
			{
				return RightDir;
			}
			return RecoveryStrafeSign > 0.f ? RightDir : LeftDir;
		}
	}
	return DesiredDir;
}

void FOutpostPlaytestBot::DriveAimAndCombat(
	UWorld* World,
	AOutpostCharacter* Char,
	UOutpostInputRouter* Router,
	const UOutpostSettings* Settings,
	AOutpostEnemy* Target,
	bool bTargetHasLOS,
	const FVector& MoveDirWorld,
	float DeltaSeconds)
{
	if (!Char || !Router)
	{
		return;
	}
	FOutpostInputRouterCore& Core = Router->GetCore();
	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	const FRotator CurrentView = PC ? PC->GetControlRotation() : Char->GetControlRotation();

	// Weapon management: switch to sidearm if primary is completely dry; switch back to Patience/primary once unlocked & loaded.
	if (Char->GetWeaponIndex() == 0)
	{
		bPrimaryKnownDry = (Char->GetMagazine() == 0 && Char->GetReserve() == 0);
	}
	if (!Char->IsAlive())
	{
		bPrimaryKnownDry = false;
	}
	if (Char->GetMagazine() == 0 && Char->GetReserve() == 0 && !Char->IsReloading())
	{
		InputDriver.PulseAction(Core, FName(TEXT("SwapWeapons")));
	}
	else if (Char->HasPatienceUnlocked() && Char->GetWeaponIndex() != 0 && !bPrimaryKnownDry && !Char->IsReloading())
	{
		InputDriver.PulseAction(Core, FName(TEXT("SwapWeapons")));
	}

	// Reload management via OutpostInputRouter ("Reload")
	const int32 MaxMag = FMath::Max(1, Char->GetEffectiveMagazineCapacity(Char->GetWeaponIndex()));
	const float AmmoFrac = static_cast<float>(Char->GetMagazine()) / static_cast<float>(MaxMag);
	const bool bNeedEmptyReload = Char->GetMagazine() == 0 && Char->GetReserve() != 0;
	const bool bNeedTacticalReload = !bTargetHasLOS && AmmoFrac <= Config.ReloadAtAmmoFraction && Char->GetMagazine() < MaxMag && Char->GetReserve() != 0;
	if (!Char->IsReloading() && (bNeedEmptyReload || bNeedTacticalReload))
	{
		InputDriver.SetActionHeld(Core, FName(TEXT("Fire")), false);
		InputDriver.SetActionHeld(Core, FName(TEXT("Aim")), false);
		InputDriver.PulseAction(Core, FName(TEXT("Reload")));
	}

	// Target reaction timer (human reaction delay when acquiring a new enemy)
	if (Target != LastTargetEnemy.Get())
	{
		LastTargetEnemy = Target;
		TargetReactionTimer = Config.ReactionDelaySeconds * Rng.FRandRange(0.8f, 1.25f);
		bInBurstFire = false;
		BurstTimerSeconds = 0.f;
	}
	else if (TargetReactionTimer > 0.f)
	{
		TargetReactionTimer = FMath::Max(0.f, TargetReactionTimer - DeltaSeconds);
	}

	AimSwayPhase += DeltaSeconds * 2.1f;

	FRotator DesiredView = CurrentView;
	bool bWantAim = false;
	bool bWantFire = false;

	if (Target && bTargetHasLOS)
	{
		const FVector Eye = Char->GetPawnViewLocation();
		const FVector PredictedEnemyLoc = Target->GetActorLocation()
			+ Target->GetVelocity() * Config.AimLeadSeconds
			+ FVector(0.f, 0.f, 52.f * Target->GetEffectiveScale());
		FRotator ExactRot = (PredictedEnemyLoc - Eye).Rotation();

		// Burst & deterministic human hit-rate shaping: each burst rolls hit vs. human miss offset from Rng.
		BurstTimerSeconds -= DeltaSeconds;
		if (BurstTimerSeconds <= 0.f)
		{
			bInBurstFire = !bInBurstFire;
			if (bInBurstFire)
			{
				BurstTimerSeconds = Rng.FRandRange(Config.BurstMinSeconds, Config.BurstMaxSeconds);
				bCurrentBurstOnTarget = (Rng.GetFraction() < Config.TargetHitRate);
				if (bCurrentBurstOnTarget)
				{
					BurstYawMissDeg = Rng.FRandRange(-Config.AimJitterDegrees, Config.AimJitterDegrees);
					BurstPitchMissDeg = Rng.FRandRange(-Config.AimJitterDegrees * 0.65f, Config.AimJitterDegrees * 0.65f);
				}
				else
				{
					const float SideSign = (Rng.GetFraction() < 0.5f) ? -1.f : 1.f;
					BurstYawMissDeg = SideSign * Rng.FRandRange(Config.MissOffsetDegrees * 0.65f, Config.MissOffsetDegrees * 1.35f);
					BurstPitchMissDeg = Rng.FRandRange(-Config.MissOffsetDegrees * 0.45f, Config.MissOffsetDegrees * 0.7f);
				}
			}
			else
			{
				BurstTimerSeconds = Config.BurstPauseSeconds * Rng.FRandRange(0.75f, 1.3f);
			}
		}

		const float SwayYaw = FMath::Sin(AimSwayPhase) * Config.AimJitterDegrees * 0.45f;
		const float SwayPitch = FMath::Cos(AimSwayPhase * 0.73f) * Config.AimJitterDegrees * 0.3f;
		DesiredView.Yaw = ExactRot.Yaw + BurstYawMissDeg + SwayYaw;
		DesiredView.Pitch = FMath::Clamp(ExactRot.Pitch + BurstPitchMissDeg + SwayPitch, -70.f, 70.f);

		const float DistToEnemy = FVector::Dist(Char->GetActorLocation(), Target->GetActorLocation());
		bWantAim = !Char->IsReloading() && !Char->IsDodging() && DistToEnemy > 680.f;

		const float YawErr = FMath::Abs(FRotator::NormalizeAxis(DesiredView.Yaw - CurrentView.Yaw));
		const float PitchErr = FMath::Abs(FRotator::NormalizeAxis(DesiredView.Pitch - CurrentView.Pitch));
		const bool bAligned = (YawErr <= Config.FireConeDegrees && PitchErr <= Config.FireConeDegrees);

		if (bAligned && TargetReactionTimer <= 0.f && bInBurstFire && !Char->IsReloading() && !Char->IsDodging() && Char->GetMagazine() > 0)
		{
			bWantFire = true;
		}
	}
	else
	{
		// Navigating without immediate LOS target: look smoothly along path direction.
		const FRotator MoveRot = MoveDirWorld.Rotation();
		DesiredView.Yaw = MoveRot.Yaw + FMath::Sin(AimSwayPhase * 0.5f) * 3.5f;
		DesiredView.Pitch = -2.f;
	}

	// Drive LookStick (Gamepad_RightX / Gamepad_RightY) through OutpostInputRouter using exact OutpostCharacter sensitivity math!
	bool bInvertY = false;
	float EffStickDegPerSec = 140.f;
	if (Settings)
	{
		const FOutpostSettingsData& SD = Settings->GetData();
		bInvertY = SD.bInvertMouseY;
		EffStickDegPerSec = OutpostSettingsRules::MouseSliderToScale(bWantAim ? SD.StickAimSensitivity : SD.StickSensitivity) * 140.f;
	}
	float Zoom = bWantAim ? (62.f / 90.f) : 1.f;
	if (PC && PC->PlayerCameraManager)
	{
		Zoom = FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle() / 90.f, 0.2f, 1.4f);
	}

	const float DeltaYaw = FRotator::NormalizeAxis(DesiredView.Yaw - CurrentView.Yaw);
	const float DeltaPitch = FRotator::NormalizeAxis(DesiredView.Pitch - CurrentView.Pitch);
	const FVector2f LookAxes = FOutpostBotInputDriver::ComputeLookStickAxes(
		DeltaYaw,
		DeltaPitch,
		DeltaSeconds,
		Config.TurnSpeedDegPerSec,
		EffStickDegPerSec * Zoom);
	InputDriver.SetLookStick(Core, LookAxes.X, LookAxes.Y, bInvertY);

	InputDriver.SetActionHeld(Core, FName(TEXT("Aim")), bWantAim);

	// Automatic weapons hold Fire; semi-automatic weapons pulse Fire cleanly at weapon cadence.
	if (bWantFire)
	{
		if (Char->Weapon().Automatic)
		{
			InputDriver.SetActionHeld(Core, FName(TEXT("Fire")), true);
		}
		else
		{
			SemiAutoPulseTimer -= DeltaSeconds;
			if (SemiAutoPulseTimer <= 0.f)
			{
				InputDriver.PulseAction(Core, FName(TEXT("Fire")));
				SemiAutoPulseTimer = FMath::Max(0.14f, Char->Weapon().ShotInterval() * 1.15f);
			}
		}
	}
	else
	{
		InputDriver.SetActionHeld(Core, FName(TEXT("Fire")), false);
	}
}

void FOutpostPlaytestBot::DriveMovementAndDodge(
	UWorld* World,
	AOutpostCharacter* Char,
	UOutpostInputRouter* Router,
	AOutpostEnemy* ThreatEnemy,
	const FVector& MoveDirWorld,
	float DistanceToGoal,
	bool bHoldPosition,
	bool bAllowSprint,
	float DeltaSeconds)
{
	if (!Char || !Router)
	{
		return;
	}
	FOutpostInputRouterCore& Core = Router->GetCore();
	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	const float ViewYaw = PC ? PC->GetControlRotation().Yaw : Char->GetControlRotation().Yaw;
	const FRotator YawRot(0.f, ViewYaw, 0.f);
	const FVector ForwardAxis = YawRot.Vector();
	const FVector RightAxis = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

	// Human hesitation (especially noticeable for PoorPlayer variant)
	if (HesitationTimerSeconds > 0.f)
	{
		HesitationTimerSeconds = FMath::Max(0.f, HesitationTimerSeconds - DeltaSeconds);
		InputDriver.SetMoveStick(Core, 0.f, 0.f);
		InputDriver.SetActionHeld(Core, FName(TEXT("Sprint")), false);
		return;
	}
	if (!ThreatEnemy && !bHoldPosition && Rng.GetFraction() < Config.HesitationChancePerSec * DeltaSeconds)
	{
		HesitationTimerSeconds = Rng.FRandRange(0.35f, 0.95f);
		InputDriver.SetMoveStick(Core, 0.f, 0.f);
		InputDriver.SetActionHeld(Core, FName(TEXT("Sprint")), false);
		return;
	}

	// Strafe direction switching (evolved from Schiessraum autopilot's combat strafing)
	StrafeSwitchTimer -= DeltaSeconds;
	if (StrafeSwitchTimer <= 0.f)
	{
		StrafeSign = -StrafeSign;
		StrafeSwitchTimer = Rng.FRandRange(1.1f, 2.6f);
	}

	FVector DesiredWorldMove = FVector::ZeroVector;
	bool bWantSprint = false;

	if (RecoveryManeuverTimer > 0.f)
	{
		RecoveryManeuverTimer = FMath::Max(0.f, RecoveryManeuverTimer - DeltaSeconds);
		// Genuine unstuck movement: step sideways & slightly back, plus occasional jump via OutpostInputRouter.
		DesiredWorldMove = (RightAxis * RecoveryStrafeSign - ForwardAxis * 0.45f).GetSafeNormal();
		if (RecoveryManeuverTimer > 1.25f && RecoveryManeuverTimer < 1.35f)
		{
			InputDriver.PulseAction(Core, FName(TEXT("Jump")));
		}
	}
	else if (bHoldPosition)
	{
		DesiredWorldMove = FVector::ZeroVector;
	}
	else if (ThreatEnemy)
	{
		const FVector ToEnemy = (ThreatEnemy->GetActorLocation() - Char->GetActorLocation());
		const float EnemyDist = ToEnemy.Size2D();
		const FVector EnemyDir = ToEnemy.GetSafeNormal2D();
		const FVector Tangent = FVector(-EnemyDir.Y, EnemyDir.X, 0.f) * StrafeSign;

		// Co-op flanking offset so two bots don't stack on top of one another.
		const float CoopFlankBias = (Config.CoopPartyId > 0) ? ((Config.PlayerSlotIndex % 2 == 0) ? 0.25f : -0.25f) : 0.f;

		if (EnemyDist < 560.f)
		{
			// Backpedal + strafe while kiting close enemies
			DesiredWorldMove = (-EnemyDir * 0.85f + Tangent * (0.65f + CoopFlankBias)).GetSafeNormal();
		}
		else if (EnemyDist > 2100.f)
		{
			// Close distance via NavMesh steering direction
			DesiredWorldMove = (MoveDirWorld + Tangent * 0.25f).GetSafeNormal();
			bWantSprint = bAllowSprint && EnemyDist > 2600.f;
		}
		else
		{
			// Optimal firefight range: weave laterally
			DesiredWorldMove = (Tangent * (0.8f + CoopFlankBias) + MoveDirWorld * 0.2f).GetSafeNormal();
		}

		// Reactive dodge via OutpostInputRouter ("Dodge") when an enemy closes in or just landed a hit!
		const bool bCloseDanger = (EnemyDist <= Config.DodgeTriggerDistanceCm)
			|| (Char->GetHurtAge() < 0.35f && EnemyDist <= Config.DodgeTriggerDistanceCm * 1.45f);
		if (bCloseDanger && Char->GetDodgeCharge() >= 0.99f && !Char->IsDodging())
		{
			if (!bWaitingToDodge)
			{
				bWaitingToDodge = true;
				DodgeReactionTimer = Config.ReactionDelaySeconds * Rng.FRandRange(0.45f, 1.0f);
			}
			else
			{
				DodgeReactionTimer -= DeltaSeconds;
				if (DodgeReactionTimer <= 0.f)
				{
					bWaitingToDodge = false;
					if (Rng.GetFraction() < Config.DodgeChance)
					{
						InputDriver.PulseAction(Core, FName(TEXT("Dodge")));
					}
				}
			}
		}
		else
		{
			bWaitingToDodge = false;
		}
	}
	else
	{
		DesiredWorldMove = MoveDirWorld;
		bWantSprint = bAllowSprint && DistanceToGoal > Config.SprintDistanceThresholdCm;
	}

	const float ForwardComp = FVector::DotProduct(DesiredWorldMove, ForwardAxis) * Config.MoveSpeedScale;
	const float RightComp = FVector::DotProduct(DesiredWorldMove, RightAxis) * Config.MoveSpeedScale;

	InputDriver.SetMoveStick(Core, ForwardComp, RightComp);
	InputDriver.SetActionHeld(Core, FName(TEXT("Sprint")), bWantSprint && ForwardComp > 0.55f);
}

bool FOutpostPlaytestBot::TryTriggerMidRunSaveReload(UWorld* World, const AOutpostCharacter* Char, const FOutpostReplicatedQuestSummary& Summary)
{
	if (!World || !Char || !Char->IsAlive() || Summary.PrimaryQuestId.IsNone())
	{
		return false;
	}
	const bool bWantPerQuestReload = Config.bTestReloadPerQuest
		&& !QuestsWithReloadTested.Contains(Summary.PrimaryQuestId)
		&& !bIntentionalDeathInProgress
		&& !bRespawningFromIntentionalDeath;
	const bool bWantSingleMidRunReload = Config.bSaveAndReloadMidRun
		&& !bMidRunReloadDone
		&& CompletedObjectivesCount >= Config.ReloadAfterCompletedObjectives;

	if (!bWantPerQuestReload && !bWantSingleMidRunReload)
	{
		return false;
	}
	// Never reload right inside a moving elevator or while climbing a ladder
	if (OutpostLiftRules::IsPointInLowerNest(Char->GetActorLocation()) || Char->IsClimbing())
	{
		return false;
	}
	if (const UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World))
	{
		const FString PKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
		if (DialogSys->IsPlayerInSafeConversation(PKey))
		{
			return false;
		}
	}

	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(World))
	{
		InputDriver.ReleaseAll(Router->GetCore());
	}

	FOutpostBotReloadRecord Rec;
	Rec.TimeSeconds = RunElapsedSeconds;
	Rec.QuestId = Summary.PrimaryQuestId;
	Rec.ObjectiveId = Summary.PrimaryObjectiveId;
	Rec.CompletedObjectivesBefore = CompletedObjectivesCount;
	Rec.LocationCm = Char->GetActorLocation();

	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World))
	{
		Rec.bSaveSucceeded = Save->SaveActiveProfile(true);
	}

	ExpectedCompletedQuestsAfterReload = Summary.CompletedQuestCount;
	ExpectedQuestAfterReload = Summary.PrimaryQuestId;
	ExpectedObjectiveAfterReload = Summary.PrimaryObjectiveId;

	if (MidRunReloadOverrideForTests)
	{
		Rec.bReloadTriggered = MidRunReloadOverrideForTests(World, Rec);
	}
	else
	{
		const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(World, false);
		const FName LevelToOpen = CurrentMap.IsEmpty() ? FName(TEXT("/Engine/Maps/Entry")) : FName(*CurrentMap);
		UGameplayStatics::OpenLevel(World, LevelToOpen, true);
		Rec.bReloadTriggered = true;
	}

	Report.Reloads.Add(Rec);
	QuestsWithReloadTested.Add(Summary.PrimaryQuestId);
	if (Report.Quests.IsValidIndex(CurrentQuestRecordIndex))
	{
		Report.Quests[CurrentQuestRecordIndex].ReloadsDuring++;
		Report.Quests[CurrentQuestRecordIndex].bReloadTested = true;
	}
	if (bWantSingleMidRunReload)
	{
		bMidRunReloadDone = true;
	}
	bMidRunReloadVerified = false;
	Phase = EBotPhase::WaitingAfterMidRunReload;
	ReloadGraceTimer = 0.f;

	UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot [%.1fs]: Speichern & Neuladen ausgelöst (Quest=%s, Ziel=%s, SaveOk=%d)"),
		RunElapsedSeconds, *Rec.QuestId.ToString(), *Rec.ObjectiveId.ToString(), Rec.bSaveSucceeded ? 1 : 0);
	return true;
}

void FOutpostPlaytestBot::Tick(UWorld* World, float DeltaSeconds)
{
	if (bPendingQuitAfterScreenshot)
	{
		PendingQuitDelaySeconds -= FMath::Max(0.f, DeltaSeconds);
		if (PendingQuitDelaySeconds <= 0.f)
		{
			bPendingQuitAfterScreenshot = false;
			FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (!bRunning || bFinished || !World || DeltaSeconds <= 0.f)
	{
		return;
	}
	if (!World->IsGameWorld())
	{
		return;
	}

	const float ClampedDt = FMath::Min(DeltaSeconds, 0.25f);
	RunElapsedSeconds += ClampedDt;

	if (RunElapsedSeconds >= Config.MaxRunDurationSeconds)
	{
		Report.StuckQuestId = ActiveQuestId;
		Report.StuckObjectiveId = ActiveObjectiveId;
		const FString VerdictStr = FString::Printf(TEXT("hängt bei %s / %s (Zeitlimit %.0f min)"),
			*ActiveQuestId.ToString(), *ActiveObjectiveId.ToString(), Config.MaxRunDurationSeconds / 60.f);
		FinishRun(World, false, VerdictStr, TEXT("maximale Laufzeit überschritten"));
		return;
	}

	ApplyNetworkSimulation(World);
	DismissMenusIfNeeded(World);

	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	const UOutpostSettings* Settings = UOutpostSettings::Get(World);
	if (Router)
	{
		InputDriver.BeginFrame(Router->GetCore());
	}

	APlayerController* PC = nullptr;
	AOutpostCharacter* Char = ResolveLocalCharacter(World, PC);
	if (!Char || !Router)
	{
		BotPauseOverheadSeconds += ClampedDt;
		WorldReadyWaitSeconds += ClampedDt;
		if (WorldReadyWaitSeconds > 45.f)
		{
			FinishRun(World, false, TEXT("abgebrochen (kein lokaler Spieler)"), TEXT("AOutpostCharacter oder UOutpostInputRouter nach 45s nicht bereit"));
		}
		return;
	}
	WorldReadyWaitSeconds = 0.f;

	const FString PlayerKey = ResolveLocalPlayerKey(World, PC, Char);

	// Ensure shared party for Co-op 75ms variant (on authority, enroll all connected players into CoopPartyId)
	if (Config.CoopPartyId > 0)
	{
		if (UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World))
		{
			if (World->GetNetMode() != NM_Client)
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					if (const APlayerController* AnyPC = It->Get())
					{
						const FString AnyKey = UOutpostQuestSubsystem::ResolvePlayerKey(AnyPC);
						if (!AnyKey.IsEmpty() && QS->GetPlayerParty(AnyKey) != Config.CoopPartyId)
						{
							QS->SetPlayerParty(AnyKey, Config.CoopPartyId);
						}
					}
				}
				bAppliedCoopParty = true;
			}
		}
	}

	FOutpostReplicatedQuestSummary Summary;
	if (!QueryActiveQuestSummary(World, PlayerKey, Summary))
	{
		BotPauseOverheadSeconds += ClampedDt;
		return;
	}

	// Verify mid-run / per-quest reload preservation once the newly loaded world has restored quest state
	if (Phase == EBotPhase::WaitingAfterMidRunReload)
	{
		BotPauseOverheadSeconds += ClampedDt;
		ReloadGraceTimer += ClampedDt;
		if (ReloadGraceTimer < 1.0f)
		{
			return;
		}
		if (!bMidRunReloadVerified && !Report.Reloads.IsEmpty())
		{
			const bool bPreserved = (Summary.CompletedQuestCount >= ExpectedCompletedQuestsAfterReload)
				&& (!Summary.PrimaryQuestId.IsNone() || Summary.bCampaignEnded);
			Report.Reloads.Last().bProgressPreservedAfterReload = bPreserved;
			bMidRunReloadVerified = true;
			UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot [%.1fs]: Neuladen abgeschlossen — Fortschritt erhalten=%d (Quests %d >= %d, aktiv=%s/%s)"),
				RunElapsedSeconds, bPreserved ? 1 : 0, Summary.CompletedQuestCount, ExpectedCompletedQuestsAfterReload,
				*Summary.PrimaryQuestId.ToString(), *Summary.PrimaryObjectiveId.ToString());
		}
		Phase = EBotPhase::Playing;
	}
	else if (Phase == EBotPhase::WaitingForWorld)
	{
		Phase = EBotPhase::Playing;
	}

	UpdateTelemetry(World, Char, Summary, ClampedDt);
	TrackObjectiveTransitions(World, Char, Summary);
	UpdateBossFightTracking(World, Char, Summary, ClampedDt);

	// Track honest net duration on active quest & objective (excluding bot pauses / forced test deaths & reloads)
	bool bActiveQuestIsSide = false;
	if (!Summary.PrimaryQuestId.IsNone())
	{
		if (const UOutpostQuestData* QData = UOutpostQuestData::Find(World))
		{
			if (const FOutpostQuestDef* QDef = QData->FindQuest(Summary.PrimaryQuestId))
			{
				bActiveQuestIsSide = !QDef->Category.IsEmpty() && !QDef->Category.Equals(TEXT("main"), ESearchCase::IgnoreCase);
			}
		}
	}
	const bool bIsBotOverheadTick = bIntentionalDeathInProgress || bRespawningFromIntentionalDeath;
	if (bIsBotOverheadTick)
	{
		BotPauseOverheadSeconds += ClampedDt;
	}
	else
	{
		if (bActiveQuestIsSide)
		{
			Report.SideQuestPlaytimeSeconds += ClampedDt;
		}
		if (Report.Quests.IsValidIndex(CurrentQuestRecordIndex))
		{
			Report.Quests[CurrentQuestRecordIndex].NetDurationSeconds += ClampedDt;
		}
		if (Report.Objectives.IsValidIndex(CurrentObjectiveRecordIndex))
		{
			Report.Objectives[CurrentObjectiveRecordIndex].NetDurationSeconds += ClampedDt;
		}
	}

	// 1. Victory check: campaign ended cleanly (including H9 closing dialog finished)!
	// When optional bIncludeSideQuests is ON, play each available side quest once afterwards while keeping
	// main-quest timing (NetPlaytimeSeconds) strictly separated from SideQuestPlaytimeSeconds.
	if (Summary.bCampaignEnded)
	{
		bool bStartedOrRunningSideQuest = false;
		if (Config.bIncludeSideQuests && World->GetNetMode() != NM_Client)
		{
			if (UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World))
			{
				if (const UOutpostQuestData* QData = UOutpostQuestData::Find(World))
				{
					// Record any newly finished side quests first.
					for (const FOutpostQuestDef& QDef : QData->Quests())
					{
						if (!QDef.Category.IsEmpty() && !QDef.Category.Equals(TEXT("main"), ESearchCase::IgnoreCase)
							&& QS->IsQuestCompletedForPlayer(PlayerKey, QDef.Id))
						{
							CompletedSideQuestsInRun.Add(QDef.Id);
						}
					}
					Report.CompletedSideQuests = CompletedSideQuestsInRun.Num();

					if (!Summary.PrimaryQuestId.IsNone() && bActiveQuestIsSide)
					{
						bStartedOrRunningSideQuest = true;
					}
					else
					{
						TArray<FName> AvailSide;
						QS->GetAvailableSideQuestIdsForPlayer(PlayerKey, AvailSide);
						for (FName SideId : AvailSide)
						{
							if (!CompletedSideQuestsInRun.Contains(SideId))
							{
								if (QS->AcceptSideQuestForPlayer(PlayerKey, SideId, false))
								{
									bStartedOrRunningSideQuest = true;
									break;
								}
							}
						}
					}
				}
			}
		}
		if (!bStartedOrRunningSideQuest)
		{
			FinishRun(World, true, TEXT("durchgespielt"), FString());
			return;
		}
	}

	// 2. Downed (I6b rescue drone): request the drone, engage autopilot and administer serum once in range
	//    so the playtest bot returns to the fight cleanly on its own!
	if (!Char->IsAlive())
	{
		bPrimaryKnownDry = false;
		InputDriver.ReleaseAll(Router->GetCore());
		if (Char->IsDowned())
		{
			FOutpostDeathUiState RescueUi;
			if (Char->BuildDeathUiState(RescueUi))
			{
				if (RescueUi.Phase == EOutpostDeathUiPhase::Downed)
				{
					Char->ServerRequestSendDrone();
				}
				else if (RescueUi.Phase == EOutpostDeathUiPhase::DroneFlight && !RescueUi.bAutopilotActive)
				{
					Char->ServerToggleDroneAutopilot();
				}
				Char->ServerSetDroneSerumHold(RescueUi.bDroneInSerumRange);
			}
		}
		return;
	}

	// 3. SafeConversation handling (I6a): listen like a real player and answer H2-14 gesture choices!
	if (HandleSafeConversation(World, PC, PlayerKey, ClampedDt))
	{
		InputDriver.ReleaseAll(Router->GetCore());
		UpdateStuckTracking(World, Char, Summary, Char->GetActorLocation(), true, TEXT("gespraech_zuhoeren"), ClampedDt);
		return;
	}

	// 4. Mid-run / per-quest Save & Reload check
	if (TryTriggerMidRunSaveReload(World, Char, Summary))
	{
		return;
	}

	// 5. Waiting for closing dialog after final objective (e.g. H9-01..H9-14)
	if (Summary.PrimaryQuestId.IsNone() || Summary.PrimaryObjectiveId.IsNone())
	{
		if (Summary.CompletedQuestCount == 0 && Summary.ActiveDialog.LineId.IsNone())
		{
			BotPauseOverheadSeconds += ClampedDt;
			return;
		}
		Phase = EBotPhase::ListeningClosingDialog;
		InputDriver.ReleaseAll(Router->GetCore());
		ClosingDialogWaitSeconds += ClampedDt;
		if (ClosingDialogWaitSeconds > 180.f)
		{
			Report.StuckQuestId = FName(TEXT("h9_report"));
			Report.StuckObjectiveId = FName(TEXT("closing_dialog"));
			FinishRun(World, false, TEXT("hängt bei Schlussdialog"), TEXT("Schlussdialog hat das Ende nach 180s nicht erreicht"));
		}
		return;
	}
	Phase = EBotPhase::Playing;
	ClosingDialogWaitSeconds = 0.f;

	// Resolve active objective definition purely from quests.json (zero hardcoded quest names)
	const FOutpostQuestObjectiveDef* ObjDef = nullptr;
	if (const UOutpostQuestData* QData = UOutpostQuestData::Find(World))
	{
		if (const FOutpostQuestDef* QDef = QData->FindQuest(Summary.PrimaryQuestId))
		{
			for (const FOutpostQuestObjectiveDef& O : QDef->Objectives)
			{
				if (O.Id == Summary.PrimaryObjectiveId)
				{
					ObjDef = &O;
					break;
				}
			}
		}
	}

	const AOutpostQuestState* QuestState = AOutpostQuestState::Find(World);
	const bool bWaveActive = QuestState && QuestState->GetWaveState().bActive;
	const bool bWaveWarning = QuestState && QuestState->GetWaveState().bWarningPhase;
	FVector WaveBreachPoint = FVector::ZeroVector;
	if (bWaveActive && ObjDef && !ObjDef->WaveId.IsNone())
	{
		if (const UOutpostQuestData* QData = UOutpostQuestData::Find(World))
		{
			if (const FOutpostWaveConfigDef* WaveCfg = QData->FindWave(ObjDef->WaveId))
			{
				WaveBreachPoint = WaveCfg->BreachPoint;
			}
		}
	}

	// Select combat target (reusing Schiessraum autopilot concept with quest/wave/LOS awareness)
	bool bTargetHasLOS = false;
	AOutpostEnemy* CombatTarget = SelectCombatTarget(World, Char, ObjDef, bWaveActive, WaveBreachPoint, bTargetHasLOS);

	// Track end-of-skirmish ammo whenever combat finishes outside objective completion too
	if (CombatTarget && bTargetHasLOS)
	{
		bWasInActiveCombat = true;
	}
	else if (bWasInActiveCombat && !CombatTarget)
	{
		bWasInActiveCombat = false;
		if (Report.Ammo.ShotsFired > FightStartShotsFired)
		{
			RecordCombatEndAmmo(Char, ActiveQuestId, ActiveObjectiveId, TEXT("Gefecht beendet"));
		}
	}

	// Full-campaign audit: intentional loss against each boss & 1 intentional death per quest (purely via stopping fire/dodge and walking in — no cheats!)
	const bool bNeedBossLoss = Config.bTestLoseEachBoss
		&& !ActiveBossFightId.IsEmpty()
		&& !BossesWithLossTested.Contains(ActiveBossFightId);
	const bool bNeedQuestDeath = Config.bTestDeathPerQuest
		&& !ActiveQuestId.IsNone()
		&& !QuestsWithDeathTested.Contains(ActiveQuestId)
		&& CombatTarget != nullptr;
	if (!bIntentionalDeathInProgress && (bNeedBossLoss || bNeedQuestDeath) && CombatTarget)
	{
		bIntentionalDeathInProgress = true;
		IntentionalDeathTimer = 0.f;
		UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot [%.1fs]: starte kontrollierten Test-Tod (Quest=%s, Boss=%s)"),
			RunElapsedSeconds, *ActiveQuestId.ToString(), ActiveBossFightId.IsEmpty() ? TEXT("-") : *ActiveBossFightId);
	}
	if (bIntentionalDeathInProgress)
	{
		IntentionalDeathTimer += ClampedDt;
		if (!CombatTarget || IntentionalDeathTimer > 35.f)
		{
			// Safety timeout so intentional death never hangs if an enemy cannot damage us here
			bIntentionalDeathInProgress = false;
			if (!ActiveBossFightId.IsEmpty()) { BossesWithLossTested.Add(ActiveBossFightId); }
			if (!ActiveQuestId.IsNone()) { QuestsWithDeathTested.Add(ActiveQuestId); }
		}
	}

	// Determine navigation goal
	FVector ObjectiveGoal = Summary.bHasTargetLocation ? Summary.TargetLocation : Char->GetActorLocation();
	FString DiagHint;
	bool bHoldPosition = false;
	bool bExpectStationaryWait = false;

	// Elevator & Ladder riding (data/geometry-driven: lower nest lift + clocktower ladder)
	FVector LiftMoveGoal = ObjectiveGoal;
	bool bHoldInLift = false;
	const bool bUsingLift = HandleLiftNavigation(World, Char, ObjectiveGoal, LiftMoveGoal, bHoldInLift, DiagHint);
	FVector LadderMoveGoal = ObjectiveGoal;
	bool bClimbingControlHandled = false;
	const bool bUsingLadder = !bUsingLift && HandleLadderNavigation(World, Char, Router, ObjectiveGoal, LadderMoveGoal, bClimbingControlHandled, DiagHint);

	if (bClimbingControlHandled)
	{
		UpdateStuckTracking(World, Char, Summary, ObjectiveGoal, false, DiagHint, ClampedDt);
		return;
	}
	if (bUsingLift)
	{
		ObjectiveGoal = LiftMoveGoal;
		bHoldPosition = bHoldInLift;
		bExpectStationaryWait = bHoldInLift;
	}
	else if (bUsingLadder)
	{
		ObjectiveGoal = LadderMoveGoal;
	}
	else if (bIntentionalDeathInProgress && CombatTarget)
	{
		ObjectiveGoal = CombatTarget->GetActorLocation();
		DiagHint = TEXT("kontrollierter_test_tod");
	}
	else if (ObjDef)
	{
		const float DistToObj = FVector::Dist(Char->GetActorLocation(), ObjectiveGoal);
		// Review b69f198 Finding 13: for CollectAndInstall parts (e.g. 350 cm gun parts, 400 cm clock spring),
		// use the active part's actual server pickup radius instead of the larger install radius!
		float EffectiveInteractRadiusCm = ObjDef->RadiusCm;
		if (ObjDef->Type == EOutpostObjectiveType::CollectAndInstall
			&& !ObjDef->Parts.IsEmpty()
			&& Summary.ProgressCurrent < ObjDef->Parts.Num())
		{
			float BestPartDistSq = TNumericLimits<float>::Max();
			for (const FOutpostQuestPartDef& Part : ObjDef->Parts)
			{
				const FVector PartLoc = UOutpostQuestData::ResolveLocation(World, Part.MarkerName, Part.Location);
				const float D2 = FVector::DistSquared(ObjectiveGoal, PartLoc);
				if (D2 < BestPartDistSq)
				{
					BestPartDistSq = D2;
					EffectiveInteractRadiusCm = Part.RadiusCm;
				}
			}
		}
		const float InteractRadius = FMath::Max(160.f, EffectiveInteractRadiusCm * 0.82f);

		if (ObjDef->Type == EOutpostObjectiveType::DefeatEnemies)
		{
			if (CombatTarget && !bTargetHasLOS)
			{
				// Navigate toward the living quest enemy until we get line of sight
				ObjectiveGoal = CombatTarget->GetActorLocation();
				DiagHint = TEXT("suche_sichtlinie_zum_gegner");
			}
			else if (!CombatTarget && bWaveWarning)
			{
				bExpectStationaryWait = true;
				DiagHint = TEXT("welle_vorwarnung");
			}
			else if (!CombatTarget)
			{
				DiagHint = TEXT("warte_auf_gegner_spawn");
			}
		}
		else if (ObjDef->Type == EOutpostObjectiveType::SurviveTime)
		{
			if (DistToObj <= ObjDef->RadiusCm * 0.72f)
			{
				bExpectStationaryWait = true;
				bHoldPosition = (CombatTarget == nullptr);
				DiagHint = TEXT("halte_stellung");
			}
		}
		else if (ObjDef->Type == EOutpostObjectiveType::Interact
			|| ObjDef->Type == EOutpostObjectiveType::TalkTo
			|| ObjDef->Type == EOutpostObjectiveType::CollectAndInstall
			|| ObjDef->Type == EOutpostObjectiveType::BranchChoice
			|| ObjDef->Type == EOutpostObjectiveType::ShootingRange)
		{
			bool bNeedsInteractPress = true;
			if (ObjDef->Type == EOutpostObjectiveType::BranchChoice && !ObjDef->Branches.IsEmpty())
			{
				bNeedsInteractPress = ObjDef->Branches[0].Kind.Equals(TEXT("interact"), ESearchCase::IgnoreCase);
			}
			else if (ObjDef->Type == EOutpostObjectiveType::ShootingRange)
			{
				if (const UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World); QS && QS->IsShootingRangeActiveForPlayer(PlayerKey))
				{
					bNeedsInteractPress = false;
					bHoldPosition = true;
					DiagHint = TEXT("schiessstand_aktiv");
				}
			}
			InteractCooldownSeconds = FMath::Max(0.f, InteractCooldownSeconds - ClampedDt);
			if (bNeedsInteractPress && DistToObj <= InteractRadius && (!CombatTarget || FVector::Dist(Char->GetActorLocation(), CombatTarget->GetActorLocation()) > 480.f))
			{
				bHoldPosition = true;
				if (InteractCooldownSeconds <= 0.f)
				{
					// Press genuine 'E' ("Use") through OutpostInputRouter!
					InputDriver.PulseAction(Router->GetCore(), FName(TEXT("Use")));
					Report.Ammo.InteractPresses++;
					InteractCooldownSeconds = FMath::Max(0.55f, Config.ReactionDelaySeconds * 2.5f);
					DiagHint = TEXT("interaktion_ohne_wirkung");
				}
			}
		}
	}

	// Advance cached NavMesh path
	UpdateNavPath(World, Char, ObjectiveGoal, ClampedDt);
	while (CachedPathPoints.IsValidIndex(CachedPathIndex))
	{
		const FVector& WP = CachedPathPoints[CachedPathIndex];
		if (FVector::Dist2D(Char->GetActorLocation(), WP) <= 140.f
			&& FMath::Abs(Char->GetActorLocation().Z - WP.Z) <= 220.f)
		{
			CachedPathIndex++;
		}
		else
		{
			break;
		}
	}

	const FVector MoveDirWorld = ComputeSteeringDirection(World, Char, ObjectiveGoal);
	const float DistToGoal = FVector::Dist(Char->GetActorLocation(), ObjectiveGoal);

	// Drive real aim/fire/reload via OutpostInputRouter (suppressed while running intentional test death / boss loss)
	if (bIntentionalDeathInProgress)
	{
		InputDriver.SetActionHeld(Router->GetCore(), FName(TEXT("Fire")), false);
		InputDriver.SetActionHeld(Router->GetCore(), FName(TEXT("Aim")), false);
	}
	else
	{
		DriveAimAndCombat(World, Char, Router, Settings, CombatTarget, bTargetHasLOS, MoveDirWorld, ClampedDt);
	}

	// Drive real movement/sprint/dodge via OutpostInputRouter (walk toward enemy without dodging during intentional test death)
	const bool bAllowSprint = !bUsingLift && !bUsingLadder && !bTargetHasLOS;
	AOutpostEnemy* ThreatForMovement = (!bIntentionalDeathInProgress && bTargetHasLOS) ? CombatTarget : nullptr;
	DriveMovementAndDodge(World, Char, Router, ThreatForMovement, MoveDirWorld, DistToGoal, bHoldPosition, bAllowSprint, ClampedDt);

	// Stuck tracking (> 20s logged with coordinates & objective; auto-abort if permanently jammed)
	UpdateStuckTracking(World, Char, Summary, ObjectiveGoal, bExpectStationaryWait, DiagHint, ClampedDt);
}

FString FOutpostPlaytestBot::ResolveDefaultReportPath() const
{
	if (!Config.ReportOutputPath.IsEmpty())
	{
		return Config.ReportOutputPath;
	}
	const FString Timestamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString FileName = FString::Printf(TEXT("playtest_%s_p%d_seed%d_%s.json"),
		*FOutpostPlaytestBotConfig::VariantToString(Config.Variant),
		Config.PlayerSlotIndex,
		Config.Seed,
		*Timestamp);
	return FPaths::ProjectSavedDir() / TEXT("PlaytestReports") / FileName;
}

void FOutpostPlaytestBot::FinishRun(UWorld* World, bool bCompletedCampaign, const FString& VerdictText, const FString& Reason)
{
	if (bFinished)
	{
		return;
	}
	APlayerController* FinalPC = nullptr;
	AOutpostCharacter* FinalChar = World ? ResolveLocalCharacter(World, FinalPC) : nullptr;
	if (World)
	{
		if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(World))
		{
			InputDriver.ReleaseAll(Router->GetCore());
		}
	}

	CloseCurrentObjectiveRecord(FinalChar, bCompletedCampaign);
	CloseCurrentQuestRecord(bCompletedCampaign);
	FlushCapturedLogsIntoReport();
	StopLogCapture();

	bRunning = false;
	bFinished = true;
	Phase = EBotPhase::Finished;

	Report.bCompletedCampaign = bCompletedCampaign;
	Report.Verdict = VerdictText;
	Report.AbortReason = Reason;
	Report.TotalPlaytimeSeconds = RunElapsedSeconds;
	Report.BotPauseOverheadSeconds = BotPauseOverheadSeconds;
	Report.EvaluateGoals();
	Report.FinishedAtUtc = FDateTime::UtcNow().ToIso8601();

	const FString OutPath = ResolveDefaultReportPath();

	// Requirement 4: on stuck abort, capture a real screenshot next to the report when rendering is available.
	bool bRequestedScreenshot = false;
	const bool bIsStuckAbort = !bCompletedCampaign && (!Report.StuckQuestId.IsNone() || VerdictText.Contains(TEXT("hängt")));
	if (bIsStuckAbort)
	{
		const FString ShotPath = FPaths::ChangeExtension(OutPath, TEXT("png"));
		const FString ShotDir = FPaths::GetPath(ShotPath);
		if (!ShotDir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*ShotDir, true);
		}
		if (FApp::CanEverRender())
		{
			FScreenshotRequest::RequestScreenshot(ShotPath, true, false);
			Report.StuckScreenshotPath = ShotPath;
			bRequestedScreenshot = true;
		}
		else
		{
			Report.StuckScreenshotPath = TEXT("(headless/-nullrhi: kein Bild verfuegbar)");
		}
	}

	FString WrittenJson, WrittenMd;
	const bool bSaved = Report.WriteToFiles(OutPath, &WrittenJson, &WrittenMd);

	UE_LOG(LogTemp, Display, TEXT("outpost.PlaytestBot: BEENDET — Urteil='%s', Netto=%.1fs (%s), Brutto=%.1fs, Jam15Min=%s, Porter2Min=%s, Brutmutter3Min=%s, Tode=%d, Hänger=%d, Fehler=%d, Warnungen=%d, Trefferquote=%.1f%%, Bericht=%s (ok=%d)"),
		*Report.Verdict,
		Report.NetPlaytimeSeconds,
		*FormatDurationMMSS(Report.NetPlaytimeSeconds),
		Report.TotalPlaytimeSeconds,
		Report.bMeetsJam15MinRule ? TEXT("JA") : TEXT("NEIN"),
		Report.bMeetsPorter2MinGoal ? TEXT("JA") : TEXT("NEIN"),
		Report.bMeetsBroodMother3MinGoal ? TEXT("JA") : TEXT("NEIN"),
		Report.Deaths.Num(),
		Report.StuckSpots.Num(),
		Report.TotalLogErrors,
		Report.TotalLogWarnings,
		Report.Ammo.GetMeasuredHitRate() * 100.f,
		*WrittenJson,
		bSaved ? 1 : 0);

	if (Config.bQuitOnFinish)
	{
		if (bRequestedScreenshot)
		{
			// Give the renderer a short moment to flush the screenshot to disk before exiting.
			bPendingQuitAfterScreenshot = true;
			PendingQuitDelaySeconds = 0.6f;
		}
		else
		{
			FGenericPlatformMisc::RequestExit(false);
		}
	}
}

FString FOutpostPlaytestBot::GetStatusSummary() const
{
	return FString::Printf(
		TEXT("running=%d variant=%s seed=%d elapsed=%.1fs (%s) quest=%s obj=%s deaths=%d shots=%d hits=%d(%.0f%%) reloads=%d stuck=%.1fs"),
		bRunning ? 1 : 0,
		*FOutpostPlaytestBotConfig::VariantToString(Config.Variant),
		Config.Seed,
		RunElapsedSeconds,
		*FormatDurationMMSS(RunElapsedSeconds),
		*ActiveQuestId.ToString(),
		*ActiveObjectiveId.ToString(),
		Report.Deaths.Num(),
		Report.Ammo.ShotsFired,
		Report.Ammo.ShotsHit,
		Report.Ammo.GetMeasuredHitRate() * 100.f,
		Report.Ammo.ReloadsStarted,
		StallTimerSeconds);
}

#endif // !UE_BUILD_SHIPPING

// ---------------------------------------------------------------------------
// UOutpostPlaytestBotSubsystem (disabled completely in Shipping)
// ---------------------------------------------------------------------------

bool UOutpostPlaytestBotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return Super::ShouldCreateSubsystem(Outer);
#endif
}

UOutpostPlaytestBotSubsystem* UOutpostPlaytestBotSubsystem::Find(const UObject* WorldContext)
{
#if UE_BUILD_SHIPPING
	return nullptr;
#else
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostPlaytestBotSubsystem>() : nullptr;
#endif
}

void UOutpostPlaytestBotSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	Bot = MakeUnique<FOutpostPlaytestBot>();

	PostWorldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(
		this, &UOutpostPlaytestBotSubsystem::HandlePostWorldInitialization);
	PreActorTickHandle = FWorldDelegates::OnWorldPreActorTick.AddUObject(
		this, &UOutpostPlaytestBotSubsystem::HandleWorldPreActorTick);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(
		this, &UOutpostPlaytestBotSubsystem::HandleWorldCleanup);

	// Auto-start when launched with -PlaytestBot (Editor, Packaged Development, GUI or -nullrhi headless)
	if (!IsRunningDedicatedServer() && FOutpostPlaytestBotConfig::ParseFromCommandLine(FCommandLine::Get(), PendingCliConfig))
	{
		bHasPendingCliStart = true;
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UWorld* World = GI->GetWorld(); World && World->IsGameWorld())
			{
				int32 ExplicitSlot = 0;
				if (World->GetNetMode() == NM_Client && !FParse::Value(FCommandLine::Get(), TEXT("BotSlot="), ExplicitSlot))
				{
					PendingCliConfig.PlayerSlotIndex = 1;
				}
				StartPlaytest(PendingCliConfig, World);
				bHasPendingCliStart = false;
			}
		}
	}
#endif
}

void UOutpostPlaytestBotSubsystem::Deinitialize()
{
#if !UE_BUILD_SHIPPING
	if (Bot && Bot->IsRunning())
	{
		UGameInstance* GI = GetGameInstance();
		Bot->StopRun(GI ? GI->GetWorld() : nullptr, TEXT("Anwendung beendet"));
	}
	if (PostWorldInitHandle.IsValid())
	{
		FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitHandle);
		PostWorldInitHandle.Reset();
	}
	if (PreActorTickHandle.IsValid())
	{
		FWorldDelegates::OnWorldPreActorTick.Remove(PreActorTickHandle);
		PreActorTickHandle.Reset();
	}
	if (WorldCleanupHandle.IsValid())
	{
		FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
		WorldCleanupHandle.Reset();
	}
	Bot.Reset();
#endif
	Super::Deinitialize();
}

#if !UE_BUILD_SHIPPING

bool UOutpostPlaytestBotSubsystem::StartPlaytest(const FOutpostPlaytestBotConfig& Config, UWorld* World)
{
	if (!Bot)
	{
		Bot = MakeUnique<FOutpostPlaytestBot>();
	}
	UWorld* TargetWorld = World ? World : (GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	Bot->StartRun(Config, TargetWorld);
	bHasPendingCliStart = false;
	return true;
}

void UOutpostPlaytestBotSubsystem::StopPlaytest(const FString& Reason)
{
	if (Bot && Bot->IsRunning())
	{
		UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
		Bot->StopRun(World, Reason);
	}
}

bool UOutpostPlaytestBotSubsystem::IsPlaytestRunning() const
{
	return Bot.IsValid() && Bot->IsRunning();
}

void UOutpostPlaytestBotSubsystem::HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues)
{
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	if (bHasPendingCliStart && Bot && !Bot->IsRunning())
	{
		int32 ExplicitSlot = 0;
		if (World->GetNetMode() == NM_Client && !FParse::Value(FCommandLine::Get(), TEXT("BotSlot="), ExplicitSlot))
		{
			PendingCliConfig.PlayerSlotIndex = 1;
		}
		Bot->StartRun(PendingCliConfig, World);
		bHasPendingCliStart = false;
	}
	else if (Bot && Bot->IsRunning())
	{
		Bot->HandleWorldInitialized(World);
	}
}

void UOutpostPlaytestBotSubsystem::HandleWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	if (TickType == LEVELTICK_PauseTick)
	{
		return;
	}
	if (bHasPendingCliStart && Bot && !Bot->IsRunning())
	{
		int32 ExplicitSlot = 0;
		if (World->GetNetMode() == NM_Client && !FParse::Value(FCommandLine::Get(), TEXT("BotSlot="), ExplicitSlot))
		{
			PendingCliConfig.PlayerSlotIndex = 1;
		}
		Bot->StartRun(PendingCliConfig, World);
		bHasPendingCliStart = false;
	}
	if (Bot && Bot->NeedsTick())
	{
		Bot->Tick(World, DeltaSeconds);
	}
}

void UOutpostPlaytestBotSubsystem::HandleWorldCleanup(UWorld* World, bool, bool)
{
	if (!World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	if (Bot && Bot->IsRunning())
	{
		Bot->HandleWorldCleanup(World);
	}
}

#endif // !UE_BUILD_SHIPPING
