#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostGameMode.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostMenu.h"
#include "OutpostPlaytestBot.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostSave.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotConfigAndSeedTest,
	"Outpost.PlaytestBot.DeterministicConfigAndCliParsing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotConfigAndSeedTest::RunTest(const FString&)
{
	// 1. Preset relationships: PoorPlayer is genuinely weaker than Normal
	const FOutpostPlaytestBotConfig Normal = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Normal, 4242, 0);
	const FOutpostPlaytestBotConfig Poor = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::PoorPlayer, 4242, 0);
	const FOutpostPlaytestBotConfig Reload = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::MidRunSaveReload, 4242, 0);
	const FOutpostPlaytestBotConfig Coop0 = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Coop75ms, 4242, 0);
	const FOutpostPlaytestBotConfig Coop1 = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Coop75ms, 4242, 1);

	TestTrue(TEXT("PoorPlayer hit rate < Normal"), Poor.TargetHitRate < Normal.TargetHitRate);
	TestTrue(TEXT("PoorPlayer move speed < Normal"), Poor.MoveSpeedScale < Normal.MoveSpeedScale);
	TestTrue(TEXT("PoorPlayer turn speed < Normal"), Poor.TurnSpeedDegPerSec < Normal.TurnSpeedDegPerSec);
	TestTrue(TEXT("PoorPlayer reaction slower than Normal"), Poor.ReactionDelaySeconds > Normal.ReactionDelaySeconds);
	TestTrue(TEXT("PoorPlayer dodge chance < Normal"), Poor.DodgeChance < Normal.DodgeChance);

	TestTrue(TEXT("MidRunSaveReload enables mid-run reload"), Reload.bSaveAndReloadMidRun);
	TestTrue(TEXT("MidRunSaveReload target objective count > 0"), Reload.ReloadAfterCompletedObjectives > 0);

	TestEqual(TEXT("Coop75ms simulated ping = 75ms"), Coop0.SimulatedPingMs, 75);
	TestTrue(TEXT("Coop75ms assigns shared party > 0"), Coop0.CoopPartyId > 0);
	TestEqual(TEXT("Coop75ms both slots share party"), Coop0.CoopPartyId, Coop1.CoopPartyId);
	TestNotEqual(TEXT("Coop75ms slots get distinct deterministic seeds"),
		FOutpostPlaytestBot::ComputeEffectiveSeed(Coop0.Seed, Coop0.PlayerSlotIndex),
		FOutpostPlaytestBot::ComputeEffectiveSeed(Coop1.Seed, Coop1.PlayerSlotIndex));

	// 2. CLI parsing for all variants and overrides
	FOutpostPlaytestBotConfig CliCfg;
	TestFalse(TEXT("Unrelated CLI does not activate bot"),
		FOutpostPlaytestBotConfig::ParseFromCommandLine(TEXT("-windowed -ResX=1280"), CliCfg));

	const TCHAR* FullCmd = TEXT("-nullrhi -PlaytestBot -BotVariant=schlecht -BotSeed=98765 -BotHitRate=0.33 -BotSpeed=0.81 -BotTurnSpeed=95 -BotLagMs=75 -BotStuckSeconds=25 -BotReloadAfter=6 -BotSlot=1 -BotReport=\"/tmp/test_bot.json\" -BotQuitOnFinish");
	TestTrue(TEXT("CLI activates playtest bot"), FOutpostPlaytestBotConfig::ParseFromCommandLine(FullCmd, CliCfg));
	TestEqual(TEXT("CLI variant alias schlecht -> PoorPlayer"), CliCfg.Variant, EOutpostPlaytestVariant::PoorPlayer);
	TestEqual(TEXT("CLI seed parsed"), CliCfg.Seed, 98765);
	TestEqual(TEXT("CLI slot parsed"), CliCfg.PlayerSlotIndex, 1);
	TestTrue(TEXT("CLI hitRate parsed"), FMath::IsNearlyEqual(CliCfg.TargetHitRate, 0.33f, 0.001f));
	TestTrue(TEXT("CLI speed parsed"), FMath::IsNearlyEqual(CliCfg.MoveSpeedScale, 0.81f, 0.001f));
	TestTrue(TEXT("CLI turnSpeed parsed"), FMath::IsNearlyEqual(CliCfg.TurnSpeedDegPerSec, 95.f, 0.1f));
	TestEqual(TEXT("CLI lagMs parsed"), CliCfg.SimulatedPingMs, 75);
	TestTrue(TEXT("CLI stuckSeconds parsed"), FMath::IsNearlyEqual(CliCfg.StuckAlertThresholdSeconds, 25.f, 0.1f));
	TestTrue(TEXT("CLI reloadAfter enables mid-run reload"), CliCfg.bSaveAndReloadMidRun);
	TestEqual(TEXT("CLI reloadAfter count"), CliCfg.ReloadAfterCompletedObjectives, 6);
	TestTrue(TEXT("CLI quitOnFinish parsed"), CliCfg.bQuitOnFinish);
	TestEqual(TEXT("CLI report path unquoted"), CliCfg.ReportOutputPath, FString(TEXT("/tmp/test_bot.json")));

	// 3. Variant aliases
	EOutpostPlaytestVariant ParsedVar = EOutpostPlaytestVariant::Normal;
	TestTrue(TEXT("alias 'speichern'"), FOutpostPlaytestBotConfig::ParseVariantName(TEXT("speichern"), ParsedVar));
	TestEqual(TEXT("speichern -> MidRunSaveReload"), ParsedVar, EOutpostPlaytestVariant::MidRunSaveReload);
	TestTrue(TEXT("alias 'zu_zweit'"), FOutpostPlaytestBotConfig::ParseVariantName(TEXT("zu_zweit"), ParsedVar));
	TestEqual(TEXT("zu_zweit -> Coop75ms"), ParsedVar, EOutpostPlaytestVariant::Coop75ms);

	// 4. Deterministic FRandomStream repeatability
	FRandomStream StreamA(FOutpostPlaytestBot::ComputeEffectiveSeed(20270101, 0));
	FRandomStream StreamB(FOutpostPlaytestBot::ComputeEffectiveSeed(20270101, 0));
	FRandomStream StreamC(FOutpostPlaytestBot::ComputeEffectiveSeed(20270102, 0));
	bool bAnyDiffFromC = false;
	for (int32 i = 0; i < 16; ++i)
	{
		const float VA = StreamA.FRandRange(-10.f, 10.f);
		const float VB = StreamB.FRandRange(-10.f, 10.f);
		const float VC = StreamC.FRandRange(-10.f, 10.f);
		TestEqual(TEXT("identical seed yields identical draw"), VA, VB);
		if (!FMath::IsNearlyEqual(VA, VC, 0.0001f))
		{
			bAnyDiffFromC = true;
		}
	}
	TestTrue(TEXT("different seed diverges"), bAnyDiffFromC);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotInputDriverTest,
	"Outpost.PlaytestBot.InputRouterGenuineControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotInputDriverTest::RunTest(const FString&)
{
	FOutpostInputRouterCore Core;
	FOutpostBotInputDriver Driver;
	Driver.RefreshBindings(nullptr);

	int32 FirePressed = 0, FireReleased = 0;
	int32 ReloadPressed = 0, DodgePressed = 0, UsePressed = 0, SprintPressed = 0;
	Core.BindAction(FName(TEXT("Fire")), [&](bool bP) { if (bP) ++FirePressed; else ++FireReleased; });
	Core.BindActionPressed(FName(TEXT("Reload")), [&]() { ++ReloadPressed; });
	Core.BindActionPressed(FName(TEXT("Dodge")), [&]() { ++DodgePressed; });
	Core.BindActionPressed(FName(TEXT("Use")), [&]() { ++UsePressed; });
	Core.BindActionPressed(FName(TEXT("Sprint")), [&]() { ++SprintPressed; });

	// 1. MoveStick feeds CombinedMoveInput with X=Forward, Y=Right (matching OutpostInputRouter & ExtractMoveAxes)
	Driver.SetMoveStick(Core, 0.85f, 0.f);
	const FVector2f MoveFwd = Core.GetCombinedMoveInput();
	TestTrue(TEXT("MoveStick forward drives CombinedMove.X > 0.75"), MoveFwd.X > 0.75f);
	TestTrue(TEXT("MoveStick forward keeps CombinedMove.Y ~ 0"), FMath::IsNearlyZero(MoveFwd.Y, 0.05f));

	Driver.SetMoveStick(Core, 0.f, -0.7f);
	const FVector2f MoveLeft = Core.GetCombinedMoveInput();
	TestTrue(TEXT("MoveStick left drives CombinedMove.Y < -0.6"), MoveLeft.Y < -0.6f);

	// 2. LookStick respects deadzone inversion and Y-inversion
	const FVector2f LookAxes = FOutpostBotInputDriver::ComputeLookStickAxes(25.f, -12.f, 0.05f, 135.f, 140.f);
	TestTrue(TEXT("LookStick positive yaw request -> positive X"), LookAxes.X > 0.3f);
	TestTrue(TEXT("LookStick negative pitch request -> negative Y"), LookAxes.Y < -0.2f);
	Driver.SetLookStick(Core, LookAxes.X, LookAxes.Y, false);
	TestTrue(TEXT("Router LookStick.X active"), Core.GetLookStick().X > 0.25f);
	TestTrue(TEXT("Router LookStick.Y active"), Core.GetLookStick().Y < -0.15f);
	Driver.SetLookStick(Core, LookAxes.X, LookAxes.Y, true);
	TestTrue(TEXT("Router LookStick.Y flips with bInvertY"), Core.GetLookStick().Y > 0.15f);

	// 3. Held actions and single-frame pulsed actions
	Driver.SetActionHeld(Core, FName(TEXT("Fire")), true);
	Driver.SetActionHeld(Core, FName(TEXT("Fire")), true); // idempotent while held
	Driver.SetActionHeld(Core, FName(TEXT("Sprint")), true);
	TestEqual(TEXT("Fire pressed once"), FirePressed, 1);
	TestEqual(TEXT("Sprint pressed once"), SprintPressed, 1);

	Driver.PulseAction(Core, FName(TEXT("Use")));
	Driver.PulseAction(Core, FName(TEXT("Reload")));
	Driver.PulseAction(Core, FName(TEXT("Dodge")));
	TestEqual(TEXT("Use (E) triggered via router"), UsePressed, 1);
	TestEqual(TEXT("Reload (R) triggered via router"), ReloadPressed, 1);
	TestEqual(TEXT("Dodge (LeftAlt) triggered via router"), DodgePressed, 1);

	// Next frame BeginFrame releases pulsed keys so they can fire again
	Driver.BeginFrame(Core);
	TestFalse(TEXT("Use released after BeginFrame"), Core.IsActionActive(FName(TEXT("Use"))));
	TestTrue(TEXT("Held Fire stays active across BeginFrame"), Core.IsActionActive(FName(TEXT("Fire"))));
	Driver.PulseAction(Core, FName(TEXT("Use")));
	TestEqual(TEXT("Second Use pulse fires cleanly"), UsePressed, 2);

	// 4. ReleaseAll clears every key and zeroes both sticks
	Driver.ReleaseAll(Core);
	TestEqual(TEXT("Fire released by ReleaseAll"), FireReleased, 1);
	TestFalse(TEXT("Fire inactive"), Core.IsActionActive(FName(TEXT("Fire"))));
	TestFalse(TEXT("Sprint inactive"), Core.IsActionActive(FName(TEXT("Sprint"))));
	TestTrue(TEXT("MoveStick zeroed"), Core.GetCombinedMoveInput().IsNearlyZero());
	TestTrue(TEXT("LookStick zeroed"), Core.GetLookStick().IsNearlyZero());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotReportTest,
	"Outpost.PlaytestBot.ReportSerializationAndFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotReportTest::RunTest(const FString&)
{
	FOutpostPlaytestBotReport Report;
	Report.Config = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::MidRunSaveReload, 20270101, 0);
	Report.Verdict = TEXT("durchgespielt");
	Report.bCompletedCampaign = true;
	Report.TotalPlaytimeSeconds = 985.5;
	Report.bMeetsJam15MinRule = true;
	Report.StartedAtUtc = TEXT("2027-01-01T12:00:00Z");
	Report.FinishedAtUtc = TEXT("2027-01-01T12:16:25Z");
	Report.CompletedQuests = 8;
	Report.TotalQuests = 8;

	Report.Ammo.ShotsFired = 420;
	Report.Ammo.ShotsHit = 205;
	Report.Ammo.ShotsWeakspot = 41;
	Report.Ammo.ShotsKill = 64;
	Report.Ammo.ReloadsStarted = 16;
	Report.Ammo.DodgesTriggered = 22;
	Report.Ammo.InteractPresses = 14;
	Report.Ammo.EndingMagazine = 24;
	Report.Ammo.EndingReserve = 120;

	FOutpostBotObjectiveRecord Obj;
	Obj.QuestId = FName(TEXT("h1_impact"));
	Obj.ObjectiveId = FName(TEXT("h1_take_rifle"));
	Obj.LabelEn = TEXT("Take a rifle");
	Obj.ObjectiveType = TEXT("interact");
	Obj.StartSeconds = 0.0;
	Obj.EndSeconds = 12.4;
	Obj.DurationSeconds = 12.4;
	Obj.bCompleted = true;
	Report.Objectives.Add(Obj);

	FOutpostBotDeathRecord Death;
	Death.TimeSeconds = 410.2;
	Death.LocationCm = FVector(-5400.f, 120.f, 0.f);
	Death.QuestId = FName(TEXT("h2_lower_level"));
	Death.ObjectiveId = FName(TEXT("h2_kill_porter"));
	Death.Cause = TEXT("Gegner: runner_old (Tag: Enemy.Miniboss.Porter, Distanz 180 cm)");
	Report.Deaths.Add(Death);

	FOutpostBotStuckRecord Stuck;
	Stuck.StartTimeSeconds = 512.0;
	Stuck.DurationSeconds = 23.5;
	Stuck.PlayerLocationCm = FVector(3120.f, -1180.f, 0.f);
	Stuck.TargetLocationCm = FVector(3160.f, -1200.f, 0.f);
	Stuck.QuestId = FName(TEXT("h2b_clock"));
	Stuck.ObjectiveId = FName(TEXT("h2b_clock_spring"));
	Stuck.ObjectiveLabel = TEXT("Install clock spring");
	Stuck.ProgressCurrent = 1;
	Stuck.ProgressRequired = 1;
	Stuck.Reason = TEXT("bewegung_blockiert");
	Report.StuckSpots.Add(Stuck);

	FOutpostBotReloadRecord Reload;
	Reload.TimeSeconds = 490.0;
	Reload.QuestId = FName(TEXT("h2b_east_gun"));
	Reload.ObjectiveId = FName(TEXT("h2b_gun_parts_install"));
	Reload.CompletedObjectivesBefore = 8;
	Reload.LocationCm = FVector(1200.f, -500.f, 0.f);
	Reload.bSaveSucceeded = true;
	Reload.bReloadTriggered = true;
	Reload.bProgressPreservedAfterReload = true;
	Report.Reloads.Add(Reload);

	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostBotReport_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	const FString BasePath = TempDir / TEXT("report.json");
	FString JsonPath, MdPath;
	TestTrue(TEXT("Report files written cleanly"), Report.WriteToFiles(BasePath, &JsonPath, &MdPath));

	FString JsonContent, MdContent;
	TestTrue(TEXT("JSON file readable"), FFileHelper::LoadFileToString(JsonContent, *JsonPath));
	TestTrue(TEXT("Markdown file readable"), FFileHelper::LoadFileToString(MdContent, *MdPath));

	TSharedPtr<FJsonObject> Parsed;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
	if (TestTrue(TEXT("JSON deserializes validly"), FJsonSerializer::Deserialize(Reader, Parsed) && Parsed.IsValid()))
	{
		TestEqual(TEXT("JSON verdict matches"), Parsed->GetStringField(TEXT("verdict")), FString(TEXT("durchgespielt")));
		TestTrue(TEXT("JSON Jam 15-min flag true"), Parsed->GetBoolField(TEXT("meetsJam15MinRule")));
		TestEqual(TEXT("JSON objectives count"), Parsed->GetArrayField(TEXT("objectives")).Num(), 1);
		TestEqual(TEXT("JSON deaths count"), Parsed->GetArrayField(TEXT("deaths")).Num(), 1);
		TestEqual(TEXT("JSON stuckSpots count"), Parsed->GetArrayField(TEXT("stuckSpots")).Num(), 1);
		TestEqual(TEXT("JSON reloads count"), Parsed->GetArrayField(TEXT("reloads")).Num(), 1);
	}

	TestTrue(TEXT("Markdown includes verdict"), MdContent.Contains(TEXT("durchgespielt")));
	TestTrue(TEXT("Markdown includes Jam 15-min pass"), MdContent.Contains(TEXT("erfüllt (>= 15:00)")));
	TestTrue(TEXT("Markdown includes death cause"), MdContent.Contains(TEXT("Enemy.Miniboss.Porter")));
	TestTrue(TEXT("Markdown includes stuck coordinates"), MdContent.Contains(TEXT("3120")));

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotHeadlessWorldTest,
	"Outpost.PlaytestBot.HeadlessWorldRealInputSmoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotHeadlessWorldTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	if (!TestNotNull(TEXT("Valid UWorld"), World))
	{
		return false;
	}

	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostBotSmoke_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World))
	{
		Save->SetStorageDirectoryOverrideForTests(TempDir / TEXT("Save"));
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
		Save->DeleteProfile(EOutpostProfileMode::Offline);
	}

	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.1f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	UOutpostPlaytestBotSubsystem* BotSub = UOutpostPlaytestBotSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSubsystem present"), QuestSys)
		|| !TestNotNull(TEXT("InputRouter present"), Router)
		|| !TestNotNull(TEXT("PlaytestBotSubsystem present"), BotSub))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostPlayerController* PC = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21400.f, 900.f), FRotator::ZeroRotator, SpawnParams);
	if (PC && Char)
	{
		PC->Possess(Char);
		const FString Key = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
		QuestSys->RegisterOrRestorePlayer(Key, 0);
	}

	FOutpostPlaytestBotConfig Cfg = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Normal, 20270101, 0);
	Cfg.ReportOutputPath = TempDir / TEXT("smoke_report.json");
	Cfg.bQuitOnFinish = false;

	TestTrue(TEXT("StartPlaytest succeeds"), BotSub->StartPlaytest(Cfg, World));
	TestTrue(TEXT("Bot is running"), BotSub->IsPlaytestRunning());

	bool bObservedRouterMovementOrLook = false;
	for (int32 Step = 0; Step < 20; ++Step)
	{
		WorldWrapper.TickTestWorld(0.05f);
		if (!Router->GetCombinedMoveInput().IsNearlyZero() || !Router->GetLookStick().IsNearlyZero() || Router->IsActionActive(FName(TEXT("Use"))))
		{
			bObservedRouterMovementOrLook = true;
		}
	}

	TestTrue(TEXT("Bot actively drives real OutpostInputRouter inputs"), bObservedRouterMovementOrLook);
	TestTrue(TEXT("Bot recorded active quest objective from quests.json"), BotSub->GetBot()->GetReport().Objectives.Num() >= 1);

	BotSub->StopPlaytest(TEXT("smoke_test_done"));
	TestFalse(TEXT("Bot stopped cleanly"), BotSub->IsPlaytestRunning());
	TestTrue(TEXT("Router inputs released on stop"), Router->GetCombinedMoveInput().IsNearlyZero() && Router->GetLookStick().IsNearlyZero());
	TestTrue(TEXT("JSON report exists on disk"), IFileManager::Get().FileExists(*(TempDir / TEXT("smoke_report.json"))));
	TestTrue(TEXT("Markdown report exists on disk"), IFileManager::Get().FileExists(*(TempDir / TEXT("smoke_report.md"))));

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotMidRunReloadTest,
	"Outpost.PlaytestBot.MidRunSaveReloadFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotMidRunReloadTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostBotReload_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World))
	{
		Save->SetStorageDirectoryOverrideForTests(TempDir / TEXT("Save"));
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
		Save->DeleteProfile(EOutpostProfileMode::Offline);
	}

	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.1f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostPlaytestBotSubsystem* BotSub = UOutpostPlaytestBotSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSubsystem present"), QuestSys) || !TestNotNull(TEXT("BotSub present"), BotSub))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
		return false;
	}

	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
	{
		Menu->CloseMenu();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostPlayerController* PC = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21200.f, 820.f), FRotator::ZeroRotator, SpawnParams);
	if (PC && PS && Char)
	{
		if (UOutpostInventoryComponent* Inv = PS->GetInventory())
		{
			Inv->InitializeLoadout(TEXT("local"), false);
		}
		PC->PlayerState = PS;
		Char->SetPlayerState(PS);
		PC->Possess(Char);
		if (UOutpostQuestControllerComponent* QCtrl = PC->GetQuestControllerComponent())
		{
			QCtrl->BindRouterInput();
		}
		QuestSys->RegisterOrRestorePlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), 0);
	}

	FOutpostPlaytestBotConfig Cfg = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::MidRunSaveReload, 20270101, 0);
	Cfg.ReloadAfterCompletedObjectives = 1;
	Cfg.ReportOutputPath = TempDir / TEXT("reload_report.json");
	Cfg.bQuitOnFinish = false;

	BotSub->StartPlaytest(Cfg, World);
	bool bReloadHookFired = false;
	BotSub->GetBot()->MidRunReloadOverrideForTests = [&bReloadHookFired, QuestSys](UWorld* W, const FOutpostBotReloadRecord& Rec) -> bool
	{
		bReloadHookFired = Rec.bSaveSucceeded;
		if (!Rec.bSaveSucceeded)
		{
			return false;
		}
		// Perform a genuine save-wipe & disk reload so progress preservation is truly verified (Review b69f198 Finding 14).
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(W))
		{
			QuestSys->ResetAllProgress();
			if (Save->LoadProfile(EOutpostProfileMode::Offline))
			{
				QuestSys->LoadPlayerProgressFromSaveSubsystem(TEXT("local"), false);
			}
		}
		return true;
	};

	// Let the bot press genuine E via OutpostInputRouter at the rifle rack, receive & equip the carbine,
	// complete objective 1 (h1_take_rifle), and trigger genuine mid-run save + disk reload!
	for (int32 Step = 0; Step < 60 && !bReloadHookFired; ++Step)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Mid-run save/reload triggered after genuine objective completion"), bReloadHookFired);

	// Verify real carbine grant happened via H1 rifle rack before reload.
	if (PS && PS->GetInventory())
	{
		const FOutpostItemInstance* EquippedMain = PS->GetInventory()->ResolveMainWeaponForSet(0);
		TestTrue(TEXT("Bot truly received and equipped karabiner from H1 rifle rack"),
			EquippedMain != nullptr && EquippedMain->DefId == FName(TEXT("karabiner")));
	}

	// Simulate post-reload world initialization & grace ticks
	BotSub->GetBot()->HandleWorldCleanup(World);
	BotSub->GetBot()->HandleWorldInitialized(World);
	for (int32 Step = 0; Step < 25; ++Step)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}

	const FOutpostPlaytestBotReport& Rep = BotSub->GetBot()->GetReport();
	TestEqual(TEXT("One mid-run reload record captured"), Rep.Reloads.Num(), 1);
	if (Rep.Reloads.Num() == 1)
	{
		TestTrue(TEXT("Save succeeded"), Rep.Reloads[0].bSaveSucceeded);
		TestTrue(TEXT("Reload triggered"), Rep.Reloads[0].bReloadTriggered);
		TestTrue(TEXT("Progress preserved after reload"), Rep.Reloads[0].bProgressPreservedAfterReload);
	}

	BotSub->StopPlaytest(TEXT("reload_test_done"));
	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPlaytestBotFullCampaignAuditTest,
	"Outpost.PlaytestBot.FullCampaignAuditGoalsLogsAndConversation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPlaytestBotFullCampaignAuditTest::RunTest(const FString&)
{
	// 1. Default honest hit rate is 45% (0.45f) and FullCampaignAudit ('volltest' / 'audit') enables all 3 stress checks
	const FOutpostPlaytestBotConfig Normal = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Normal, 20270101, 0);
	const FOutpostPlaytestBotConfig Audit = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::FullCampaignAudit, 20270101, 0);
	TestTrue(TEXT("Normal default hit rate is 45% (0.45)"), FMath::IsNearlyEqual(Normal.TargetHitRate, 0.45f, 0.001f));
	TestTrue(TEXT("FullCampaignAudit hit rate is 45% (0.45)"), FMath::IsNearlyEqual(Audit.TargetHitRate, 0.45f, 0.001f));
	TestTrue(TEXT("FullCampaignAudit enables death per quest"), Audit.bTestDeathPerQuest);
	TestTrue(TEXT("FullCampaignAudit enables reload per quest"), Audit.bTestReloadPerQuest);
	TestTrue(TEXT("FullCampaignAudit enables intentional loss per boss"), Audit.bTestLoseEachBoss);

	FOutpostPlaytestBotConfig ParsedAudit;
	TestTrue(TEXT("CLI -BotVariant=volltest parsed"),
		FOutpostPlaytestBotConfig::ParseFromCommandLine(TEXT("-PlaytestBot -BotVariant=volltest -BotHitRate=0.45 -BotQuitOnFinish"), ParsedAudit));
	TestEqual(TEXT("volltest maps to FullCampaignAudit"), ParsedAudit.Variant, EOutpostPlaytestVariant::FullCampaignAudit);
	TestTrue(TEXT("volltest sets bTestDeathPerQuest"), ParsedAudit.bTestDeathPerQuest);
	TestTrue(TEXT("volltest sets bTestReloadPerQuest"), ParsedAudit.bTestReloadPerQuest);
	TestTrue(TEXT("volltest sets bTestLoseEachBoss"), ParsedAudit.bTestLoseEachBoss);

	FOutpostPlaytestBotConfig ParsedFlags;
	TestTrue(TEXT("CLI individual flags parsed"),
		FOutpostPlaytestBotConfig::ParseFromCommandLine(TEXT("-PlaytestBot -BotDeathPerQuest -BotReloadPerQuest -BotLoseEachBoss"), ParsedFlags));
	TestTrue(TEXT("individual -BotDeathPerQuest"), ParsedFlags.bTestDeathPerQuest);
	TestTrue(TEXT("individual -BotReloadPerQuest"), ParsedFlags.bTestReloadPerQuest);
	TestTrue(TEXT("individual -BotLoseEachBoss"), ParsedFlags.bTestLoseEachBoss);

	// 2. Honest goal evaluation (never inflate net playtime by counting bot pauses!)
	{
		FOutpostPlaytestBotReport Rep;
		Rep.Config = Audit;
		Rep.bCompletedCampaign = true;
		Rep.TotalPlaytimeSeconds = 1000.0;
		Rep.BotPauseOverheadSeconds = 150.0; // Net = 850s (< 900s!)
		FOutpostBotBossFightRecord Porter;
		Porter.BossId = TEXT("porter");
		Porter.DisplayName = TEXT("The Porter");
		Porter.TargetMinSeconds = 120.0;
		Porter.WinningAttemptSeconds = 105.0; // < 2:00
		Porter.bCompleted = true;
		Rep.BossFights.Add(Porter);
		FOutpostBotBossFightRecord Brood;
		Brood.BossId = TEXT("broodmother");
		Brood.DisplayName = TEXT("Die Brutmutter");
		Brood.TargetMinSeconds = 180.0;
		Brood.WinningAttemptSeconds = 195.0; // >= 3:00
		Brood.bCompleted = true;
		Rep.BossFights.Add(Brood);

		Rep.EvaluateGoals();
		TestTrue(TEXT("NetPlaytimeSeconds excludes bot pauses (1000 - 150 = 850)"), FMath::IsNearlyEqual(Rep.NetPlaytimeSeconds, 850.0, 0.01));
		TestFalse(TEXT("Jam 15-min rule FAILS when net playtime < 900s even if gross >= 900s"), Rep.bMeetsJam15MinRule);
		TestFalse(TEXT("Porter 2-min goal FAILS at 105s"), Rep.bMeetsPorter2MinGoal);
		TestTrue(TEXT("Brood Mother 3-min goal PASSES at 195s"), Rep.bMeetsBroodMother3MinGoal);

		// Raise net playtime to 960s and Porter to 132s -> all 3 goals pass, JSON & Markdown include all fields
		Rep.TotalPlaytimeSeconds = 1110.0; // Net = 960s
		Rep.BossFights[0].WinningAttemptSeconds = 132.0;
		Rep.Quests.Add({ FName(TEXT("h1_impact")), TEXT("Impact"), 0.0, 140.0, 140.0, 125.0, true, 1, 1, true, true });
		Rep.CombatEndAmmo.Add({ 138.0, FName(TEXT("h1_impact")), FName(TEXT("h1_clear_squad")), TEXT("Clear squad"), 0, TEXT("assault_rifle"), 18, 180, 42, 2 });
		Rep.LogErrorsAndWarnings.Add({ 50.0, TEXT("Warning"), TEXT("LogTemp"), TEXT("Test warning sample"), 2 });
		Rep.TotalLogWarnings = 2;
		Rep.StuckScreenshotPath = TEXT("/tmp/sample_stuck.png");
		Rep.Verdict = TEXT("durchgespielt");
		Rep.EvaluateGoals();

		TestTrue(TEXT("Jam 15-min rule PASSES at 960s net + completed campaign"), Rep.bMeetsJam15MinRule);
		TestTrue(TEXT("Porter 2-min goal PASSES at 132s"), Rep.bMeetsPorter2MinGoal);

		const FString JsonStr = Rep.ToJsonString();
		const FString MdStr = Rep.ToMarkdownString();
		TSharedPtr<FJsonObject> Parsed;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
		if (TestTrue(TEXT("Extended report JSON parses cleanly"), FJsonSerializer::Deserialize(Reader, Parsed) && Parsed.IsValid()))
		{
			TestTrue(TEXT("JSON netPlaytimeSeconds == 960"), FMath::IsNearlyEqual(Parsed->GetNumberField(TEXT("netPlaytimeSeconds")), 960.0, 0.1));
			TestTrue(TEXT("JSON meetsPorter2MinGoal true"), Parsed->GetBoolField(TEXT("meetsPorter2MinGoal")));
			TestTrue(TEXT("JSON meetsBroodMother3MinGoal true"), Parsed->GetBoolField(TEXT("meetsBroodMother3MinGoal")));
			TestEqual(TEXT("JSON quests array count"), Parsed->GetArrayField(TEXT("quests")).Num(), 1);
			TestEqual(TEXT("JSON bossFights array count"), Parsed->GetArrayField(TEXT("bossFights")).Num(), 2);
			TestEqual(TEXT("JSON combatEndAmmo array count"), Parsed->GetArrayField(TEXT("combatEndAmmo")).Num(), 1);
			TestEqual(TEXT("JSON logErrorsAndWarnings count"), Parsed->GetArrayField(TEXT("logErrorsAndWarnings")).Num(), 1);
		}
		TestTrue(TEXT("Markdown shows Bosskämpfe section"), MdStr.Contains(TEXT("## Bosskämpfe")));
		TestTrue(TEXT("Markdown shows Zeit je Quest section"), MdStr.Contains(TEXT("## Zeit je Quest")));
		TestTrue(TEXT("Markdown shows Munition am Ende jedes Kampfes"), MdStr.Contains(TEXT("Munition am Ende jedes Kampfes")));
		TestTrue(TEXT("Markdown shows Protokoll-Fehler & Warnungen"), MdStr.Contains(TEXT("## Protokoll-Fehler & Warnungen")));
	}

	// 3. Live headless world: bot captures Warning/Error logs, answers H2-14 SafeConversation gesture, and aborts cleanly with StuckScreenshotPath on stall!
	{
		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(TEXT("Create test world for bot conversation/log/stuck test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		UWorld* World = WorldWrapper.GetTestWorld();
		const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostBotAudit_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
		WorldWrapper.BeginPlayInTestWorld();
		WorldWrapper.TickTestWorld(0.05f);

		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
		UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
		UOutpostPlaytestBotSubsystem* BotSub = UOutpostPlaytestBotSubsystem::Find(World);
		if (TestNotNull(TEXT("QuestSys"), QuestSys) && TestNotNull(TEXT("DialogSys"), DialogSys) && TestNotNull(TEXT("BotSub"), BotSub))
		{
			QuestSys->SetAutoSaveEnabled(false);
			if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
			{
				Menu->CloseMenu();
			}

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AOutpostPlayerController* PC = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-6260.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
			FString Key = TEXT("local");
			if (PC && Char)
			{
				PC->Possess(Char);
				Key = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
				QuestSys->RegisterOrRestorePlayer(Key, 0);
			}

			FOutpostPlaytestBotConfig Cfg = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Normal, 20270101, 0);
			Cfg.ReportOutputPath = TempDir / TEXT("audit_smoke.json");
			Cfg.StuckAlertThresholdSeconds = 2.f;
			Cfg.AbortOnStuckSeconds = 4.f;
			Cfg.bQuitOnFinish = false;

			BotSub->StartPlaytest(Cfg, World);
			// Emit a real Warning while bot is running -> FLogCaptureDevice must capture it!
			UE_LOG(LogTemp, Warning, TEXT("OutpostPlaytestBotTest_UniqueWarningSentinel"));

			// Trigger H2.LastDoor and fast-forward to H2-14 waiting for Spare's gesture -> bot must pick a gesture like a player!
			DialogSys->ResetDialogState();
			DialogSys->TriggerDialogForPlayer(Key, TEXT("Dialog.H2.LastDoor"));
			DialogSys->SkipToNextChoiceOrEndForPlayer(Key);
			FOutpostDialogConversationSnapshot SnapBefore;
			DialogSys->GetConversationSnapshotForPlayer(Key, SnapBefore);
			TestTrue(TEXT("H2-14 waiting for gesture choice before bot ticks"), SnapBefore.bWaitingForChoice);

			for (int32 s = 0; s < 35; ++s)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			FOutpostDialogConversationSnapshot SnapAfter;
			DialogSys->GetConversationSnapshotForPlayer(Key, SnapAfter);
			TestFalse(TEXT("Bot answered H2-14 gesture choice like a player"), SnapAfter.bWaitingForChoice);

			// End conversation, keep player frozen (no movement) -> bot aborts cleanly at AbortOnStuckSeconds with StuckScreenshotPath & log capture!
			DialogSys->EndConversationCleanlyForPlayer(Key, FName(TEXT("test_done")));
			for (int32 s = 0; s < 120 && BotSub->IsPlaytestRunning(); ++s)
			{
				WorldWrapper.TickTestWorld(0.1f);
			}
			TestFalse(TEXT("Bot auto-aborted on stall (no endless loop)"), BotSub->IsPlaytestRunning());
			const FOutpostPlaytestBotReport& FinalRep = BotSub->GetBot()->GetReport();
			TestTrue(TEXT("Verdict starts with 'hängt bei'"), FinalRep.Verdict.StartsWith(TEXT("hängt bei")));
			TestFalse(TEXT("StuckScreenshotPath populated on stuck abort"), FinalRep.StuckScreenshotPath.IsEmpty());
			TestTrue(TEXT("Captured warning sentinel in LogErrorsAndWarnings"),
				FinalRep.LogErrorsAndWarnings.ContainsByPredicate([](const FOutpostBotLogEntry& E)
				{
					return E.Message.Contains(TEXT("OutpostPlaytestBotTest_UniqueWarningSentinel"));
				}));
		}
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING
