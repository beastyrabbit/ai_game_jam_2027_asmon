#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostEvents.h"
#include "OutpostGameMode.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostLadder.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostMovement.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "OutpostTraffic.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestDataValidationTest,
	"Outpost.Quest.DataValidation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestDataValidationTest::RunTest(const FString& Parameters)
{
	// 1. Parse dialog.json and verify all 141 verbatim story lines + unchecked German subtitles.
	const FString DialogPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("dialog.json");
	FOutpostDialogFile DialogFile;
	FString DialogError;
	if (!TestTrue(FString::Printf(TEXT("dialog.json parses cleanly (%s)"), *DialogError),
		OutpostDialogRules::ParseDialogFile(DialogPath, DialogFile, &DialogError)))
	{
		return false;
	}
	int32 CoreDialogLineCount = 0;
	for (const FOutpostDialogLineDef& Line : DialogFile.Lines)
	{
		if (!Line.Part.Equals(TEXT("side"), ESearchCase::IgnoreCase))
		{
			CoreDialogLineCount++;
		}
		TestFalse(FString::Printf(TEXT("Dialog %s has non-empty English text"), *Line.Id.ToString()), Line.TextEn.IsEmpty());
		TestFalse(FString::Printf(TEXT("Dialog %s has non-empty German subtitle"), *Line.Id.ToString()), Line.TextDe.IsEmpty());
		TestEqual(FString::Printf(TEXT("Dialog %s German subtitle marked ungeprueft"), *Line.Id.ToString()),
			Line.DeStatus, FString(TEXT("ungeprüft")));
	}
	TestEqual(TEXT("dialog.json contains all 141 core lines from sprechzeilen.md"), CoreDialogLineCount, 141);

	// Verify WAV reader against an existing sound asset and text-length fallback for missing voice files.
	const FString ExistingWav = FPaths::ProjectContentDir() / TEXT("Sounds") / TEXT("rifle.wav");
	float WavSeconds = 0.f;
	TestTrue(TEXT("TryReadWavDurationSeconds reads existing rifle.wav"), OutpostDialogRules::TryReadWavDurationSeconds(ExistingWav, WavSeconds));
	TestTrue(TEXT("rifle.wav duration > 0"), WavSeconds > 0.f);
	float MissingSeconds = 0.f;
	TestFalse(TEXT("TryReadWavDurationSeconds returns false for missing voice file"),
		OutpostDialogRules::TryReadWavDurationSeconds(FPaths::ProjectContentDir() / TEXT("Sounds/Dialog/NonExistent.wav"), MissingSeconds));

	const float ShortDur = OutpostDialogRules::ComputeTextDurationSeconds(TEXT("Count."), 2.6f, 1.6f, 9.0f);
	const float LongDur = OutpostDialogRules::ComputeTextDurationSeconds(
		TEXT("Planet's called Clemency. It's ours. It's been ours for centuries. Somebody forgot."), 2.6f, 1.6f, 9.0f);
	TestTrue(TEXT("Longer dialog line gets longer text-based display duration"), LongDur > ShortDur);

	// 2. Parse quests.json and cross-validate against graybox.json and dialog.json in a real Game world.
	const FString QuestPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("quests.json");
	FOutpostQuestFile QuestFile;
	FString QuestError;
	if (!TestTrue(FString::Printf(TEXT("quests.json parses cleanly (%s)"), *QuestError),
		OutpostQuestRules::ParseQuestFile(QuestPath, QuestFile, &QuestError)))
	{
		return false;
	}

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for cross-validation"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(World);
	const UOutpostDialogData* Dialog = UOutpostDialogData::Find(World);
	TArray<FString> ValidationErrors;
	const bool bValid = OutpostQuestRules::ValidateQuestFile(QuestFile, Graybox, Dialog, ValidationErrors);
	for (const FString& Err : ValidationErrors)
	{
		AddError(FString::Printf(TEXT("Quest validation error: %s"), *Err));
	}
	TestTrue(TEXT("quests.json passes full DAG, gate, wave and dialog cross-validation"), bValid);

	// Verify all six required objective types exist in quests.json.
	TSet<EOutpostObjectiveType> FoundTypes;
	for (const FOutpostQuestDef& Q : QuestFile.Quests)
	{
		for (const FOutpostQuestObjectiveDef& O : Q.Objectives)
		{
			FoundTypes.Add(O.Type);
		}
	}
	TestTrue(TEXT("Objective type ReachLocation covered"), FoundTypes.Contains(EOutpostObjectiveType::ReachLocation));
	TestTrue(TEXT("Objective type Interact covered"), FoundTypes.Contains(EOutpostObjectiveType::Interact));
	TestTrue(TEXT("Objective type DefeatEnemies covered"), FoundTypes.Contains(EOutpostObjectiveType::DefeatEnemies));
	TestTrue(TEXT("Objective type CollectAndInstall covered"), FoundTypes.Contains(EOutpostObjectiveType::CollectAndInstall));
	TestTrue(TEXT("Objective type SurviveTime covered"), FoundTypes.Contains(EOutpostObjectiveType::SurviveTime));
	TestTrue(TEXT("Objective type TalkTo covered"), FoundTypes.Contains(EOutpostObjectiveType::TalkTo));

	// Verify spitter and shepherd have dedicated enemy definitions (not falling back to runner_old).
	if (const UOutpostData* CoreData = UOutpostData::Find(World))
	{
		const bool bHasSpitter = CoreData->Enemies().ContainsByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("spitter"); });
		const bool bHasShepherd = CoreData->Enemies().ContainsByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("shepherd"); });
		TestTrue(TEXT("enemies.json defines dedicated spitter"), bHasSpitter);
		TestTrue(TEXT("enemies.json defines dedicated shepherd"), bHasShepherd);
	}

	// Verify H2b clock install target is back up on the western walkway (ladder exists in a387c79) with ground fallbackCm preserved.
	if (const FOutpostQuestDef* ClockQuest = QuestFile.Quests.FindByPredicate([](const FOutpostQuestDef& Q) { return Q.Id == TEXT("h2b_clock"); }))
	{
		const FOutpostQuestObjectiveDef* SpringObj = ClockQuest->Objectives.FindByPredicate(
			[](const FOutpostQuestObjectiveDef& O) { return O.Id == TEXT("h2b_clock_spring"); });
		TestTrue(TEXT("h2b_clock_spring primary install point is up on the walkway (>= 5500 cm)"),
			SpringObj && SpringObj->Location.Z >= 5500.f);
		TestTrue(TEXT("h2b_clock_spring keeps ground fallbackCm at ladder base"),
			SpringObj && SpringObj->bHasFallbackLocation && SpringObj->FallbackLocation.Z <= 150.f);
	}

	// Verify wave player scaling math.
	TestEqual(TEXT("Wave count for 1 player"), OutpostQuestRules::ComputeScaledWaveCount(6, 3, 1), 6);
	TestEqual(TEXT("Wave count for 2 players"), OutpostQuestRules::ComputeScaledWaveCount(6, 3, 2), 9);
	TestEqual(TEXT("Wave count for 6 players"), OutpostQuestRules::ComputeScaledWaveCount(6, 3, 6), 21);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDialogRulesTest,
	"Outpost.Dialog.RulesAndSubtitles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostDialogRulesTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable LangCVar(TEXT("outpost.DialogLang"));
	LangCVar.Set(TEXT("de"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostDialogSubsystem exists"), Dialog))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	Dialog->ResetDialogState();

	// Track OnLineFinished notifications across both natural timeout and skip.
	TArray<FName> FinishedLines;
	FDelegateHandle FinishHandle = Dialog->OnLineFinished().AddLambda(
		[&FinishedLines](FName LineId, bool /*bSkipped*/) { FinishedLines.Add(LineId); });

	// Trigger a multi-line quest sequence (H1-01..H1-04).
	const int32 Accepted = Dialog->TriggerDialog(TEXT("Dialog.H1.Chant"));
	TestEqual(TEXT("Dialog.H1.Chant queues all 4 lines"), Accepted, 4);

	FOutpostDialogActiveSubtitle Sub;
	TestTrue(TEXT("First line is active immediately"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("First line is H1-01"), Sub.LineId, FName(TEXT("H1-01")));
	TestTrue(TEXT("German subtitle selected when outpost.DialogLang=de"),
		Dialog->GetActiveSubtitleFormatted().Contains(TEXT("Was ist Rost?")));

	// Callouts MUST be rejected while a quest line is active.
	TestEqual(TEXT("Callout R-03 blocked during active quest dialog"), Dialog->TriggerDialog(TEXT("Dialog.Callout.LowHealth")), 0);

	// Advance the dialog subsystem via real Tick() past H1-01's duration to verify automatic line progression.
	const float FirstDuration = Sub.DurationSeconds;
	for (float Elapsed = 0.f; Elapsed <= FirstDuration + 0.5f; Elapsed += 0.25f)
	{
		Dialog->Tick(0.25f);
	}
	TestTrue(TEXT("Second line active automatically after ticking first line duration"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("Second line is H1-02 after natural timeout"), Sub.LineId, FName(TEXT("H1-02")));
	TestTrue(TEXT("OnLineFinished fired for H1-01 on natural timeout"), FinishedLines.Contains(FName(TEXT("H1-01"))));

	// Skipping advances cleanly through the remaining sequence without blocking anything.
	Dialog->SkipCurrentLine();
	TestTrue(TEXT("Third line active after skip"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("Third line is H1-03"), Sub.LineId, FName(TEXT("H1-03")));
	Dialog->SkipCurrentLine();
	Dialog->SkipCurrentLine();
	TestFalse(TEXT("Dialog idle after skipping final queued line"), Dialog->HasActiveSubtitle());
	TestTrue(TEXT("HasLineFinished reports H1-04 done"), Dialog->HasLineFinished(FName(TEXT("H1-04"))));

	// Switch to English subtitles.
	LangCVar.Set(TEXT("en"));

	// Now a callout succeeds and enforces the 60s minimum spacing.
	TestEqual(TEXT("Callout R-03 accepted when idle"), Dialog->TriggerDialog(TEXT("Dialog.Callout.LowHealth")), 1);
	TestTrue(TEXT("Callout R-03 active"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("Active line is R-03"), Sub.LineId, FName(TEXT("R-03")));
	TestTrue(TEXT("English subtitle selected when outpost.DialogLang=en"),
		Dialog->GetActiveSubtitleFormatted().Contains(TEXT("Keep moving, Spare.")));

	// Second callout immediately afterwards must be suppressed by global 60s cooldown.
	TestEqual(TEXT("Second callout blocked within 60s window"), Dialog->TriggerDialog(TEXT("Dialog.Callout.Quiet")), 0);

	// Higher-priority quest line preempts the active callout immediately.
	TestEqual(TEXT("Quest line H2-07 preempts active callout"), Dialog->TriggerDialog(TEXT("H2-07")), 1);
	TestTrue(TEXT("H2-07 took over immediately"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("Active line is now H2-07"), Sub.LineId, FName(TEXT("H2-07")));

	// Tick the real test world past H2-07 and past the 60s callout cooldown so world time actually advances.
	for (int32 i = 0; i < 280; ++i)
	{
		WorldWrapper.TickTestWorld(0.25f);
	}
	TestFalse(TEXT("Dialog returned to idle naturally via Tick"), Dialog->HasActiveSubtitle());
	TestEqual(TEXT("Callout accepted again after ticking past 60s cooldown"), Dialog->TriggerDialog(TEXT("Dialog.Callout.Quiet")), 1);
	Dialog->SkipCurrentLine();

	// Per-player dialog isolation (Findings 10 & 16): PlayerA skipping MUST NOT skip PlayerB's dialog.
	TestEqual(TEXT("PlayerA receives H1.Chant"), Dialog->TriggerDialogForPlayer(TEXT("PlayerA"), TEXT("Dialog.H1.Chant")), 4);
	TestEqual(TEXT("PlayerB receives H1.Chant independently"), Dialog->TriggerDialogForPlayer(TEXT("PlayerB"), TEXT("Dialog.H1.Chant")), 4);
	Dialog->SkipCurrentLineForPlayer(TEXT("PlayerA"));
	FOutpostDialogActiveSubtitle SubA, SubB;
	TestTrue(TEXT("PlayerA moved to H1-02"), Dialog->GetCurrentSubtitleForPlayer(TEXT("PlayerA"), SubA) && SubA.LineId == FName(TEXT("H1-02")));
	TestTrue(TEXT("PlayerB still on H1-01 after PlayerA skipped"), Dialog->GetCurrentSubtitleForPlayer(TEXT("PlayerB"), SubB) && SubB.LineId == FName(TEXT("H1-01")));
	Dialog->ResetDialogState();

	// Late joiner check: an already-expired replicated dialog broadcast must be discarded.
	const AGameStateBase* GS = World->GetGameState();
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	Dialog->ApplyReplicatedDialog(
		FName(TEXT("H1-05")), TEXT("Foreman"), TEXT("Expired"), TEXT("Abgelaufen"),
		OutpostDialogRules::PriorityQuest, false, 3.0f, ServerNow - 2.0, 999);
	TestFalse(TEXT("Expired replicated dialog discarded for late joiner"), Dialog->HasActiveSubtitle());

	Dialog->ApplyReplicatedDialog(
		FName(TEXT("H1-05")), TEXT("Foreman"), TEXT("Still live"), TEXT("Noch aktiv"),
		OutpostDialogRules::PriorityQuest, false, 4.0f, ServerNow + 3.0, 1000);
	TestTrue(TEXT("Non-expired replicated dialog shown to late joiner"), Dialog->HasActiveSubtitle());
	Dialog->OnLineFinished().Remove(FinishHandle);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestCoreEndToEndTest,
	"Outpost.Quest.CoreEndToEnd",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestCoreEndToEndTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys)
		|| !TestNotNull(TEXT("UOutpostDialogSubsystem exists"), DialogSys)
		|| !TestNotNull(TEXT("UOutpostQuestData exists"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FString IsolatedSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestTests") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	if (SaveSys)
	{
		SaveSys->SetStorageDirectoryOverrideForTests(IsolatedSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}

	// Pass 1: Full core campaign playthrough (H1 -> H2 -> H2b default order -> H7 with failure+retry+win -> H8 -> H9 ending).
	QuestSys->ResetAllProgress();
	const FOutpostPlaythroughReport Pass1 = QuestSys->RunAutomatedPlaythrough(TEXT("AutoRunner1"), TArray<FName>(), true);
	if (!TestTrue(FString::Printf(TEXT("Core automated playthrough completed cleanly (stuck=%s/%s reason=%s)"),
		*Pass1.StuckQuestId.ToString(), *Pass1.StuckObjectiveId.ToString(), *Pass1.FailureReason), Pass1.bSuccess))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	TestEqual(TEXT("Completed all main quests defined in quests.json"), Pass1.CompletedQuestOrder.Num(), QuestData->CountMainQuests());
	TestTrue(TEXT("Campaign ending/credits state reached"), QuestSys->GetEndingState().bEnded);
	TestEqual(TEXT("Courtyard transitioned to Fertig"), AOutpostScene::GetCourtyardState(World), EOutpostCourtyardState::Fertig);
	TestTrue(TEXT("Wave succeeded after retry (AttemptNumber >= 2)"), QuestSys->GetWaveState().bWon && QuestSys->GetWaveState().AttemptNumber >= 2);

	// Verify key world switches, gates and scripted W2 events were triggered by quests.json.
	TestTrue(TEXT("Scene switch 'zeichen' enabled"), AOutpostScene::IsSceneSwitchActive(World, TEXT("zeichen")));
	TestTrue(TEXT("Scene switch 'bolzen' enabled"), AOutpostScene::IsSceneSwitchActive(World, TEXT("bolzen")));
	TestTrue(TEXT("Scene switch 'uhrlicht' enabled"), AOutpostScene::IsSceneSwitchActive(World, TEXT("uhrlicht")));
	TestTrue(TEXT("Scene switch 'bruch' enabled"), AOutpostScene::IsSceneSwitchActive(World, TEXT("bruch")));

	const AOutpostGate* OstGate = AOutpostGate::FindGate(World, TEXT("sperre_osttor"));
	const AOutpostGate* FloorGate = AOutpostGate::FindGate(World, TEXT("bodenplatte_porter"));
	const AOutpostGate* RoofGate = AOutpostGate::FindGate(World, TEXT("sperre_dach"));
	TestTrue(TEXT("sperre_osttor opened after H2"), OstGate && OstGate->IsOpen());
	TestTrue(TEXT("bodenplatte_porter opened at start of H8"), FloorGate && FloorGate->IsOpen());
	TestTrue(TEXT("sperre_dach opened after Brood Mother"), RoofGate && RoofGate->IsOpen());

	auto HasWorldEvent = [QuestSys](FName Name, int32 ExpectedCount = -1) -> bool
	{
		for (const FOutpostTriggeredWorldEvent& Ev : QuestSys->GetTriggeredWorldEvents())
		{
			if (Ev.EventName == Name && (ExpectedCount < 0 || Ev.Count == ExpectedCount))
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("Event luke_oeffnen triggered"), HasWorldEvent(TEXT("luke_oeffnen")));
	TestTrue(TEXT("Event raeumer_schieben triggered"), HasWorldEvent(TEXT("raeumer_schieben")));
	TestTrue(TEXT("Event uhr_starten triggered"), HasWorldEvent(TEXT("uhr_starten")));
	TestTrue(TEXT("Event glocke_schlagen(1) triggered"), HasWorldEvent(TEXT("glocke_schlagen"), 1));
	TestTrue(TEXT("Event glocke_schlagen(2) triggered"), HasWorldEvent(TEXT("glocke_schlagen"), 2));
	TestTrue(TEXT("Event glocke_schlagen(3) triggered"), HasWorldEvent(TEXT("glocke_schlagen"), 3));
	TestTrue(TEXT("Event boden_brechen triggered"), HasWorldEvent(TEXT("boden_brechen")));

	TestTrue(TEXT("Dialog played across the campaign"), DialogSys->GetPlayedLineHistory().Num() >= 10);

	// Pass 2: Verify H2b free order (reverse order: speakers -> clock -> east gun) also completes cleanly.
	if (SaveSys)
	{
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}
	QuestSys->ResetAllProgress();
	const TArray<FName> AltOrder = { FName(TEXT("h2b_speakers")), FName(TEXT("h2b_clock")), FName(TEXT("h2b_east_gun")) };
	const FOutpostPlaythroughReport Pass2 = QuestSys->RunAutomatedPlaythrough(TEXT("AutoRunner2"), AltOrder, false);
	TestTrue(FString::Printf(TEXT("Alternate H2b order playthrough completed cleanly (%s)"), *Pass2.FailureReason), Pass2.bSuccess);
	const int32 SpeakersPos = Pass2.CompletedQuestOrder.IndexOfByKey(FName(TEXT("h2b_speakers")));
	const int32 ClockPos = Pass2.CompletedQuestOrder.IndexOfByKey(FName(TEXT("h2b_clock")));
	const int32 GunPos = Pass2.CompletedQuestOrder.IndexOfByKey(FName(TEXT("h2b_east_gun")));
	TestTrue(TEXT("Alternate order respected (speakers before clock before east gun)"),
		SpeakersPos != INDEX_NONE && ClockPos != INDEX_NONE && GunPos != INDEX_NONE && SpeakersPos < ClockPos && ClockPos < GunPos);

	// Pass 3: Verify JumpToQuest works cleanly for every quest in quests.json.
	for (const FOutpostQuestDef& Def : QuestData->Quests())
	{
		TestTrue(FString::Printf(TEXT("JumpToQuest('%s') succeeds"), *Def.Id.ToString()),
			QuestSys->JumpToQuest(Def.Id, TEXT("JumpTester"), false));
		TestTrue(FString::Printf(TEXT("Quest '%s' is active after JumpToQuest"), *Def.Id.ToString()),
			QuestSys->IsQuestActiveForPlayer(TEXT("JumpTester"), Def.Id));
	}

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*IsolatedSaveDir, false, true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestMultiplayerTest,
	"Outpost.Quest.MultiplayerAndPersistence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestMultiplayerTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	QuestSys->ResetAllProgress();

	// 0. PlayerController interact component (normal E / controller input path) with server-side distance validation.
	FActorSpawnParameters CtrlParams;
	CtrlParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerController* PC = World->SpawnActor<AOutpostPlayerController>(AOutpostPlayerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, CtrlParams);
	AOutpostCharacter* InputChar = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, CtrlParams);
	if (TestNotNull(TEXT("AOutpostPlayerController spawned"), PC) && TestNotNull(TEXT("AOutpostCharacter spawned for interact check"), InputChar))
	{
		PC->Possess(InputChar);
		const FString InputKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(InputChar);
		QuestSys->RegisterOrRestorePlayer(InputKey, 0);
		UOutpostQuestControllerComponent* QuestComp = PC->GetQuestControllerComponent();
		TestNotNull(TEXT("UOutpostQuestControllerComponent attached"), QuestComp);
		if (QuestComp)
		{
			TestFalse(TEXT("Interact rejected when player is far away from rifle rack"), QuestComp->ExecuteInteractOnServer());
			InputChar->SetActorLocation(FVector(-3800.f, -21200.f, 880.f), false, nullptr, ETeleportType::TeleportPhysics);
			TestTrue(TEXT("Interact succeeds on server when player stands at Soft Landing rifle rack"), QuestComp->ExecuteInteractOnServer());
		}
		PC->UnPossess();
		InputChar->Destroy();
		PC->Destroy();
	}

	QuestSys->ResetAllProgress();

	// 0b. PartyId 0 means SOLO: two solo players must NOT share quest progress.
	QuestSys->RegisterOrRestorePlayer(TEXT("SoloOne"), 0);
	QuestSys->RegisterOrRestorePlayer(TEXT("SoloTwo"), 0);
	const FVector RifleLoc(-3800.f, -21200.f, 800.f);
	TestTrue(TEXT("SoloOne interacts with rifle rack"), QuestSys->NotifyPlayerInteractByKey(TEXT("SoloOne"), RifleLoc));
	FOutpostReplicatedQuestSummary SumSolo1, SumSolo2;
	TestTrue(TEXT("SoloOne summary exists"), QuestSys->GetPlayerSummary(TEXT("SoloOne"), SumSolo1));
	TestTrue(TEXT("SoloTwo summary exists"), QuestSys->GetPlayerSummary(TEXT("SoloTwo"), SumSolo2));
	TestNotEqual(TEXT("Party 0 players stay independent (solo)"), SumSolo1.PrimaryObjectiveId, SumSolo2.PrimaryObjectiveId);

	QuestSys->ResetAllProgress();

	// Register PlayerA & PlayerB in Party 1, PlayerC in separate Party 2.
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerA"), 1);
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerB"), 1);
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerC"), 2);

	// 1. Party-shared interaction: PlayerA takes rifle -> both PlayerA and PlayerB advance, PlayerC unaffected and unblocked.
	TestTrue(TEXT("PlayerA interacts with rifle rack"), QuestSys->NotifyPlayerInteractByKey(TEXT("PlayerA"), RifleLoc));

	FOutpostReplicatedQuestSummary SumA, SumB, SumC;
	TestTrue(TEXT("Summary A exists"), QuestSys->GetPlayerSummary(TEXT("PlayerA"), SumA));
	TestTrue(TEXT("Summary B exists"), QuestSys->GetPlayerSummary(TEXT("PlayerB"), SumB));
	TestTrue(TEXT("Summary C exists"), QuestSys->GetPlayerSummary(TEXT("PlayerC"), SumC));
	TestEqual(TEXT("PlayerB advanced to same objective as party mate PlayerA"), SumB.PrimaryObjectiveId, SumA.PrimaryObjectiveId);
	TestNotEqual(TEXT("PlayerC in separate party keeps own objective"), SumC.PrimaryObjectiveId, SumA.PrimaryObjectiveId);

	// PlayerC is NOT blocked by PlayerA having already interacted.
	TestTrue(TEXT("PlayerC can still interact independently without being blocked"),
		QuestSys->NotifyPlayerInteractByKey(TEXT("PlayerC"), RifleLoc));

	// 2. Disconnect & reconnect: PlayerA disconnects and reconnects -> progress is preserved.
	const FName ObjBeforeDisconnect = SumA.PrimaryObjectiveId;
	QuestSys->NotifyPlayerDisconnected(TEXT("PlayerA"));
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerA"), 1);
	FOutpostReplicatedQuestSummary SumAAfter;
	TestTrue(TEXT("Summary A restored after reconnect"), QuestSys->GetPlayerSummary(TEXT("PlayerA"), SumAAfter));
	TestEqual(TEXT("Objective preserved across disconnect/reconnect"), SumAAfter.PrimaryObjectiveId, ObjBeforeDisconnect);

	// 3. Replicated world state for late joiners.
	const AOutpostQuestState* RepState = AOutpostQuestState::Find(World);
	TestNotNull(TEXT("Replicated AOutpostQuestState actor exists"), RepState);
	if (RepState)
	{
		TestNotNull(TEXT("Late joiner can read PlayerA summary from replicated state"), RepState->FindPlayerSummary(TEXT("PlayerA")));
	}

	// 4. Pointer-free save/load JSON roundtrip (ready for OutpostSave.*).
	QuestSys->JumpToQuest(TEXT("h2b_clock"), TEXT("SavePlayer"), false);
	FOutpostPlayerQuestSaveData Exported;
	TestTrue(TEXT("ExportPlayerQuestSave succeeds"), QuestSys->ExportPlayerQuestSave(TEXT("SavePlayer"), Exported));

	FString SerializedJson;
	TestTrue(TEXT("FOutpostPlayerQuestSaveData serializes cleanly to JSON"),
		FJsonObjectConverter::UStructToJsonObjectString(Exported, SerializedJson));

	FOutpostPlayerQuestSaveData Deserialized;
	TestTrue(TEXT("FOutpostPlayerQuestSaveData deserializes cleanly from JSON"),
		FJsonObjectConverter::JsonObjectStringToUStruct(SerializedJson, &Deserialized));

	QuestSys->ResetAllProgress();
	TestTrue(TEXT("ImportPlayerQuestSave restores state"), QuestSys->ImportPlayerQuestSave(Deserialized, true));
	TestTrue(TEXT("Restored player has h1_impact completed"), QuestSys->IsQuestCompletedForPlayer(TEXT("SavePlayer"), TEXT("h1_impact")));
	TestTrue(TEXT("Restored player has h2_lower_level completed"), QuestSys->IsQuestCompletedForPlayer(TEXT("SavePlayer"), TEXT("h2_lower_level")));
	TestTrue(TEXT("Restored player has h2b_clock active"), QuestSys->IsQuestActiveForPlayer(TEXT("SavePlayer"), TEXT("h2b_clock")));
	TestEqual(TEXT("Restored world courtyard state matches Vorposten"),
		AOutpostScene::GetCourtyardState(World), EOutpostCourtyardState::Vorposten);

	// 5. Per-player H9 ending (waits for H9-14 and never ends campaign for other players).
	QuestSys->ResetAllProgress();
	QuestSys->JumpToQuest(TEXT("h9_report"), TEXT("FinisherP1"), false);
	QuestSys->RegisterOrRestorePlayer(TEXT("EarlyP2"), 0);
	TestTrue(TEXT("FinisherP1 finishes h9_courtyard_walk"), QuestSys->CompleteCurrentObjectiveForPlayer(TEXT("FinisherP1")));
	TestTrue(TEXT("FinisherP1 talks to Foreman on roof"), QuestSys->CompleteCurrentObjectiveForPlayer(TEXT("FinisherP1")));
	TestTrue(TEXT("Ending waits for closing dialog H9-14 before activating"), QuestSys->HasPlayerPendingEnding(TEXT("FinisherP1")));
	TestFalse(TEXT("Ending is NOT active before H9-14 finishes"), QuestSys->HasPlayerReachedEnding(TEXT("FinisherP1")));
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
	{
		FOutpostDialogActiveSubtitle P1Sub;
		for (int32 g = 0; g < 30 && Dialog->GetCurrentSubtitleForPlayer(TEXT("FinisherP1"), P1Sub); ++g)
		{
			Dialog->SkipCurrentLineForPlayer(TEXT("FinisherP1"));
		}
	}
	TestTrue(TEXT("FinisherP1 reached ending after H9-14"), QuestSys->HasPlayerReachedEnding(TEXT("FinisherP1")));
	TestFalse(TEXT("EarlyP2 still on H1 did NOT get FinisherP1's ending"), QuestSys->HasPlayerReachedEnding(TEXT("EarlyP2")));
	FOutpostPlayerEndingInfo EndInfo;
	TestTrue(TEXT("GetPlayerEndingInfo returns I5 ending readout"), QuestSys->GetPlayerEndingInfo(TEXT("FinisherP1"), EndInfo));
	TestTrue(TEXT("EndingInfo marks bEndingReached"), EndInfo.bEndingReached && !EndInfo.TitleEn.IsEmpty());
	TestTrue(TEXT("EndingInfo reports completed quest count"), EndInfo.CompletedQuestCount > 0 && EndInfo.TotalQuestCount >= EndInfo.CompletedQuestCount);

	// 6. Late encounter respawn without regressing courtyard state (Fertig stays Fertig while late player gets fresh Porter).
	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Fertig);
	FActorSpawnParameters LateParams;
	LateParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* LateChar = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-5400.f, 0.f, 100.f), FRotator::ZeroRotator, LateParams);
	if (TestNotNull(TEXT("Late player spawned"), LateChar))
	{
		const FString LateKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(LateChar);
		QuestSys->JumpToQuest(TEXT("h2_lower_level"), LateKey, false);
		AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Fertig);
		// h2_lower_level objectives: 0=h2_talk_garrity, 1=h2_clear_rooms -> 2=h2_kill_porter is now active!
		QuestSys->CompleteCurrentObjectiveForPlayer(LateKey); // talk_garrity
		QuestSys->CompleteCurrentObjectiveForPlayer(LateKey); // clear_rooms -> spawns Porter
		FOutpostReplicatedQuestSummary PorterSum;
		TestTrue(TEXT("h2_kill_porter is the active objective"), QuestSys->GetPlayerSummary(LateKey, PorterSum) && PorterSum.PrimaryObjectiveId == FName(TEXT("h2_kill_porter")));
		// Destroy Porter to simulate someone else having already killed it before LateChar got credit.
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			It->Destroy();
		}
		for (int32 t = 0; t < 8; ++t)
		{
			QuestSys->Tick(0.25f);
		}
		bool bPorterRespawned = false;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Miniboss.Porter")))
			{
				bPorterRespawned = true;
				break;
			}
		}
		TestTrue(TEXT("Missing Porter encounter respawned for late player with open objective"), bPorterRespawned);
		TestEqual(TEXT("Courtyard did not regress from Fertig during late player's H2"),
			AOutpostScene::GetCourtyardState(World), EOutpostCourtyardState::Fertig);
		LateChar->Destroy();
	}

	// 7. 40 connected players must NOT cause runaway wave enemy scaling OR exceed maxConcurrentEnemies (36) when spawned.
	QuestSys->ResetAllProgress();
	for (int32 p = 0; p < 40; ++p)
	{
		QuestSys->RegisterOrRestorePlayer(FString::Printf(TEXT("Crowd_%02d"), p), 0);
	}
	QuestSys->JumpToQuest(TEXT("h7_great_wave"), TEXT("Crowd_00"), false);
	const int32 WaveCountWith40 = QuestSys->GetWaveState().RemainingEnemies;
	TestTrue(FString::Printf(TEXT("Wave enemy count capped reasonably even with 40 players (%d <= 40)"), WaveCountWith40),
		WaveCountWith40 > 0 && WaveCountWith40 <= 40);
	// Advance past warning and actually spawn enemies to verify real live concurrent enemy cap <= 36.
	int32 PeakLivingWaveEnemies = 0;
	for (int32 t = 0; t < 80; ++t)
	{
		QuestSys->Tick(0.25f);
		int32 LivingNow = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive()) LivingNow++;
		}
		PeakLivingWaveEnemies = FMath::Max(PeakLivingWaveEnemies, LivingNow);
	}
	TestTrue(FString::Printf(TEXT("Actual spawned concurrent enemies capped <= 36 (peak=%d)"), PeakLivingWaveEnemies),
		PeakLivingWaveEnemies > 0 && PeakLivingWaveEnemies <= 36);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestSaveAndRestoreTest,
	"Outpost.Quest.SaveAndWorldRestore",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestSaveAndRestoreTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys)
		|| !TestNotNull(TEXT("UOutpostSaveSubsystem exists"), SaveSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestTests") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
	SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
	SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	SaveSys->DeleteProfile(EOutpostProfileMode::Online);

	QuestSys->SetAutoSaveEnabled(true);
	QuestSys->ResetAllProgress();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* PlayerChar = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(),
		FVector(-3800.f, -6200.f, 100.f),
		FRotator(0.f, 90.f, 0.f),
		SpawnParams);
	if (!TestNotNull(TEXT("Spawned test player character"), PlayerChar))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}
	const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(PlayerChar);

	// 1. Verify we do NOT save to disk on individual kills, only when an objective completes, and weapon soul is counted without auto level-up.
	TestTrue(TEXT("Jump to h2_lower_level"), QuestSys->JumpToQuest(TEXT("h2_lower_level"), PlayerKey, false));
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey));
	const int32 SavesBeforeKills = QuestSys->GetDiskSaveCount();
	const FName ActiveWeaponId(*PlayerChar->Weapon().Id);
	const int32 SoulBeforeKills = SaveSys->GetWeaponSoul(ActiveWeaponId);

	// Verify an arbitrary unrelated runner outside H2 does NOT advance h2_clear_rooms, while Enemy.H2.LowerLevel does.
	AOutpostEnemy* StrayRunner = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(5000.f, 5000.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned stray runner far away"), StrayRunner))
	{
		StrayRunner->Activate(0, FVector(5000.f, 5000.f, 100.f));
		StrayRunner->RecordDamageContributor(PlayerChar);
		StrayRunner->ApplyHit(0, StrayRunner->GetMaxHealth() + 50.f, FVector::ForwardVector, 10.f);
	}
	FOutpostReplicatedQuestSummary SumAfterStray;
	TestTrue(TEXT("Summary exists after stray kill"), QuestSys->GetPlayerSummary(PlayerKey, SumAfterStray));
	TestEqual(TEXT("Stray runner elsewhere on map did NOT count toward h2_clear_rooms"), SumAfterStray.ProgressCurrent, 0);

	for (int32 k = 0; k < 3; ++k)
	{
		AOutpostEnemy* Runner = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-2000.f, -3500.f, 100.f), FRotator::ZeroRotator, SpawnParams);
		if (TestNotNull(TEXT("Spawned lower-level enemy for kill check"), Runner))
		{
			Runner->Activate(0, FVector(-2000.f, -3500.f, 100.f));
			Runner->SetQuestEnemyTag(TEXT("Enemy.H2.LowerLevel"));
			Runner->RecordDamageContributor(PlayerChar);
			Runner->ApplyHit(0, Runner->GetMaxHealth() + 50.f, FVector::ForwardVector, 10.f);
		}
	}
	FOutpostReplicatedQuestSummary SumAfterLower;
	TestTrue(TEXT("Summary exists after lower-level kills"), QuestSys->GetPlayerSummary(PlayerKey, SumAfterLower));
	TestEqual(TEXT("Tagged lower-level enemies counted toward h2_clear_rooms"), SumAfterLower.ProgressCurrent, 3);
	TestEqual(TEXT("No disk save triggered by partial enemy kills"), QuestSys->GetDiskSaveCount(), SavesBeforeKills);
	TestEqual(TEXT("OutpostQuest does NOT double-count weapon soul directly into OutpostSave"),
		SaveSys->GetWeaponSoul(ActiveWeaponId), SoulBeforeKills);

	// 1b. Verify kill soul goes strictly once via AOutpostPlayerState::NotifyEnemyKilled -> UOutpostInventoryComponent
	//     and forwards quests.json soulValue overrides (25 for The Porter, 100 for Brood Mother).
	AOutpostPlayerState* TestPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned AOutpostPlayerState for single-source soul check"), TestPS))
	{
		UOutpostInventoryComponent* Inv = TestPS->GetInventory();
		if (TestNotNull(TEXT("PlayerState has UOutpostInventoryComponent"), Inv))
		{
			Inv->InitializeLoadout(TEXT("local"), false);
			PlayerChar->SetPlayerState(TestPS);

			// Verify unified identity: PlayerKey matches PlayerState inventory owner ("local" in solo offline).
			TestEqual(TEXT("Solo offline PlayerKey matches PlayerState inventory owner 'local'"),
				UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(PlayerChar), FString(TEXT("local")));

			// Review b69f198 Finding 14: Spare starts with sidearm pistol only (no starter main weapon until H1 rifle rack).
			auto ResolveActiveWeapon = [Inv]() -> const FOutpostItemInstance*
			{
				const FOutpostItemInstance* Main = Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
				return Main ? Main : Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet());
			};
			const FOutpostItemInstance* StarterWep = ResolveActiveWeapon();
			if (TestNotNull(TEXT("Active starter weapon (pistol) exists in inventory"), StarterWep))
			{
				const int32 InvSoulBefore = StarterWep->Soul;

				// Kill Porter (quests.json soulValue = 25) -> inventory weapon soul increases by exact 25 once.
				AOutpostEnemy* Porter = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-5400.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
				if (TestNotNull(TEXT("Spawned Porter for soul check"), Porter))
				{
					Porter->Activate(1, FVector(-5400.f, 0.f, 100.f));
					Porter->SetSoulValue(25);
					Porter->RecordDamageContributor(PlayerChar);
					Porter->ApplyHit(0, Porter->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f);
				}
				const FOutpostItemInstance* AfterPorter = ResolveActiveWeapon();
				TestEqual(TEXT("Porter kill granted exact 25 soul once through inventory"),
					AfterPorter ? AfterPorter->Soul : -1, InvSoulBefore + 25);

				// Kill Brood Mother (quests.json soulValue = 100) -> inventory weapon soul increases by exact 100 once.
				AOutpostEnemy* Brood = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-2200.f, 1800.f, -2500.f), FRotator::ZeroRotator, SpawnParams);
				if (TestNotNull(TEXT("Spawned Brood Mother for soul check"), Brood))
				{
					Brood->Activate(1, FVector(-2200.f, 1800.f, -2500.f));
					Brood->SetSoulValue(100);
					Brood->RecordDamageContributor(PlayerChar);
					Brood->ApplyHit(0, Brood->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f);
				}
				const FOutpostItemInstance* AfterBrood = ResolveActiveWeapon();
				TestEqual(TEXT("Brood Mother kill granted exact 100 soul once through inventory"),
					AfterBrood ? AfterBrood->Soul : -1, InvSoulBefore + 125);
			}

			// Verify online identity unification: when inventory owner is an authenticated 40-char session hash, ResolvePlayerKey returns it verbatim.
			const FString FakeOnlineHash = TEXT("0123456789abcdef0123456789abcdef01234567");
			Inv->InitializeLoadout(FakeOnlineHash, false);
			TestEqual(TEXT("Online authenticated PlayerKey matches session IdentityHash"),
				UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(PlayerChar), FakeOnlineHash);

			PlayerChar->SetPlayerState(nullptr);
		}
		TestPS->Destroy();
	}

	// 2. Verify one-time world events use UOutpostSaveSubsystem::SetFlag/HasFlag.
	TestFalse(TEXT("raeumer_schieben flag initially unset"), SaveSys->HasFlag(TEXT("Event:raeumer_schieben")));
	OutpostQuestRules::DispatchNamedWorldEvent(World, TEXT("raeumer_schieben"), 0);
	TestTrue(TEXT("raeumer_schieben flag recorded after trigger"), SaveSys->HasFlag(TEXT("Event:raeumer_schieben")));
	const int32 EventsAfterFirst = QuestSys->GetTriggeredWorldEvents().Num();
	OutpostQuestRules::DispatchNamedWorldEvent(World, TEXT("raeumer_schieben"), 0);
	TestEqual(TEXT("Second raeumer_schieben trigger suppressed by HasFlag"), QuestSys->GetTriggeredWorldEvents().Num(), EventsAfterFirst);

	// 3. Verify saving at H8 (with H1, H2, H2b trio, H7 completed, clock running, floor breached) restores ALL world state cleanly on load.
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), PlayerKey, false));
	OutpostQuestRules::DispatchNamedWorldEvent(World, TEXT("uhr_starten"), 0);
	OutpostQuestRules::DispatchNamedWorldEvent(World, TEXT("boden_brechen"), 0);
	const FVector SavedLoc(-5400.f, 0.f, -100.f);
	PlayerChar->SetActorLocation(SavedLoc, false, nullptr, ETeleportType::TeleportPhysics);
	PlayerChar->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	TestTrue(TEXT("Save progress at H8 to UOutpostSaveSubsystem"), QuestSys->SavePlayerProgressToSaveSubsystem(PlayerKey));

	// Wipe in-memory world state completely back to arrival (Ruine, all post-H2 gates closed).
	QuestSys->ResetAllProgress();
	TestEqual(TEXT("Courtyard reset to Ruine before load"), AOutpostScene::GetCourtyardState(World), EOutpostCourtyardState::Ruine);
	const AOutpostGate* FloorBeforeLoad = AOutpostGate::FindGate(World, TEXT("bodenplatte_porter"));
	TestTrue(TEXT("bodenplatte_porter closed before load"), FloorBeforeLoad && !FloorBeforeLoad->IsOpen());

	// Reload offline profile from disk and restore quest + world state.
	TestTrue(TEXT("Offline profile reloads cleanly from disk"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
	TestTrue(TEXT("LoadPlayerProgressFromSaveSubsystem restores H8 state"), QuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, true));

	TestTrue(TEXT("H1 completed after load"), QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h1_impact")));
	TestTrue(TEXT("H2 completed after load"), QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h2_lower_level")));
	TestTrue(TEXT("H2b clock completed after load"), QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h2b_clock")));
	TestTrue(TEXT("H7 completed after load"), QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h7_great_wave")));
	TestTrue(TEXT("H8 active after load"), QuestSys->IsQuestActiveForPlayer(PlayerKey, TEXT("h8_down_into_nest")));

	// Verify gates, courtyard, clock and floor breach match the restored progress.
	const AOutpostGate* OstAfterLoad = AOutpostGate::FindGate(World, TEXT("sperre_osttor"));
	const AOutpostGate* FloorAfterLoad = AOutpostGate::FindGate(World, TEXT("bodenplatte_porter"));
	const AOutpostGate* RoofAfterLoad = AOutpostGate::FindGate(World, TEXT("sperre_dach"));
	TestTrue(TEXT("sperre_osttor open after H8 load"), OstAfterLoad && OstAfterLoad->IsOpen());
	TestTrue(TEXT("bodenplatte_porter open after H8 load"), FloorAfterLoad && FloorAfterLoad->IsOpen());
	TestTrue(TEXT("sperre_dach still closed before Brood Mother"), RoofAfterLoad && !RoofAfterLoad->IsOpen());
	TestEqual(TEXT("Courtyard restored to Vorposten"), AOutpostScene::GetCourtyardState(World), EOutpostCourtyardState::Vorposten);
	TestTrue(TEXT("Clock light switch restored"), AOutpostScene::IsSceneSwitchActive(World, TEXT("uhrlicht")));
	TestTrue(TEXT("Floor breach switch restored"), AOutpostScene::IsSceneSwitchActive(World, TEXT("bruch")));

	bool bSawClockRestore = false, bSawBreachRestore = false;
	for (const FOutpostTriggeredWorldEvent& Ev : QuestSys->GetTriggeredWorldEvents())
	{
		if (Ev.EventName == TEXT("uhr_starten")) bSawClockRestore = true;
		if (Ev.EventName == TEXT("boden_brechen")) bSawBreachRestore = true;
	}
	TestTrue(TEXT("Clock event uhr_starten restored on load"), bSawClockRestore);
	TestTrue(TEXT("Floor breach event boden_brechen restored on load"), bSawBreachRestore);
	TestTrue(TEXT("Saved world place recorded"), SaveSys->GetWorldPlace().bHasSavedPosition);

	// 4. Verify Offline and Online profiles remain strictly separated.
	SaveSys->SetActiveProfile(EOutpostProfileMode::Online);
	TestTrue(TEXT("Online profile starts empty while Offline has H8 progress"),
		SaveSys->GetQuestProgress().CompletedQuests.IsEmpty());
	SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
	TestFalse(TEXT("Switching back to Offline retains H8 progress"),
		SaveSys->GetQuestProgress().CompletedQuests.IsEmpty());

	// 5. Verify loading mid-wave (Stage 2, after Patience) rebuilds the wave cleanly at Stage 2 checkpoint,
	//    AND verify SaveActiveProfile(true) (QuitToMenu / QuitGame path) automatically pulls live quest progress via OnBeforeSave().
	//    h7_great_wave objectives: 0=h7_hold_gate, 1=h7_take_patience -> 2=h7_hold_south_wall (Stage 2)!
	TestTrue(TEXT("Jump to h7_great_wave"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), PlayerKey, false));
	TestTrue(TEXT("Complete h7_hold_gate"), QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey));
	TestTrue(TEXT("Complete h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey));
	FOutpostReplicatedQuestSummary MidWaveSum;
	TestTrue(TEXT("h7_hold_south_wall is active before save"),
		QuestSys->GetPlayerSummary(PlayerKey, MidWaveSum) && MidWaveSum.PrimaryObjectiveId == FName(TEXT("h7_hold_south_wall")));
	// Save through central SaveActiveProfile(true) without calling SavePlayerProgressToSaveSubsystem directly.
	TestTrue(TEXT("SaveActiveProfile(true) pulls live quest state via OnBeforeSave"), SaveSys->SaveActiveProfile(true));

	// Finding 1: Destroy the world completely and reload into a BRAND-NEW world (real SyncArena + SpawnAllGates + OnArenaGatesReady)!
	PlayerChar->Destroy();
	WorldWrapper.DestroyTestWorld(false);

	FTestWorldWrapper FreshWorldWrapper;
	if (!TestTrue(TEXT("Create brand-new Game world for real cold reload"), FreshWorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}
	FreshWorldWrapper.BeginPlayInTestWorld();
	FreshWorldWrapper.TickTestWorld(0.05f);
	UWorld* FreshWorld = FreshWorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* FreshQuestSys = UOutpostQuestSubsystem::Find(FreshWorld);
	UOutpostSaveSubsystem* FreshSaveSys = UOutpostSaveSubsystem::Find(FreshWorld);
	if (TestNotNull(TEXT("FreshQuestSys exists"), FreshQuestSys) && TestNotNull(TEXT("FreshSaveSys exists"), FreshSaveSys))
	{
		FreshSaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		TestTrue(TEXT("Reload profile from disk in fresh world"), FreshSaveSys->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Load mid-wave progress into fresh world"), FreshQuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, false));
		FreshWorldWrapper.TickTestWorld(0.05f);
		const AOutpostGate* FreshOstGate = AOutpostGate::FindGate(FreshWorld, TEXT("sperre_osttor"));
		TestTrue(TEXT("sperre_osttor stays open after cold reload in fresh world"), FreshOstGate && FreshOstGate->IsOpen());
		TestTrue(TEXT("Wave rebuilt active after cold reload mid-wave"), FreshQuestSys->GetWaveState().bActive);
		TestEqual(TEXT("Wave checkpoint resumed at Stage 2 (after Patience)"), FreshQuestSys->GetWaveState().CurrentStageIndex, 2);
	}
	FreshWorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	WorldWrapper.ForwardErrorMessages(this);
	FreshWorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReviewRegressionsTest,
	"Outpost.Quest.ReviewRegressions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReviewRegressionsTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 880.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Test character spawned"), Player))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);

	// 1. Finding 2: Early kill of an Enemy.H1.SquadFight before h1_find_squad completes must NOT softlock H1.
	QuestSys->ResetAllProgress();
	QuestSys->RegisterOrRestorePlayer(Key, 0);
	TestTrue(TEXT("Complete h1_take_rifle"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h1_first_monster"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	// Kill one early SquadFight enemy while h1_find_squad is still active.
	AOutpostEnemy* EarlyMob = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-3800.f, -8200.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Spawned early H1 squad enemy"), EarlyMob))
	{
		EarlyMob->Activate(0, FVector(-3800.f, -8200.f, 100.f));
		EarlyMob->SetQuestEnemyTag(TEXT("Enemy.H1.SquadFight"));
		EarlyMob->RecordDamageContributor(Player);
		EarlyMob->ApplyHit(0, EarlyMob->GetMaxHealth() + 50.f, FVector::ForwardVector, 10.f);
	}
	TestTrue(TEXT("Complete h1_find_squad"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	FOutpostReplicatedQuestSummary SumH1;
	TestTrue(TEXT("Summary exists on h1_clear_forecourt"), QuestSys->GetPlayerSummary(Key, SumH1));
	TestEqual(TEXT("Early SquadFight kill credited immediately when h1_clear_forecourt activates"), SumH1.ProgressCurrent, 1);

	// 2. Finding 4: Wave failure AFTER Patience handover (Stage 2) must retry cleanly and NOT deadlock on Patience pause.
	//    h7_great_wave objectives: 0=h7_hold_gate, 1=h7_take_patience -> 2=h7_hold_south_wall (Stage 2).
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Jump to h7_great_wave"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), Key, false));
	TestTrue(TEXT("Complete h7_hold_gate"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("OutpostCharacter received Patience unlock from quest system"), Player->HasPatienceUnlocked());
	Player->SetActorLocation(FVector(-3800.f, -4500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);

	// Wait out Stage 2 warning phase, then force fail in Stage 2 (3rd assault).
	for (int32 i = 0; i < 60 && QuestSys->GetWaveState().bWarningPhase; ++i)
	{
		QuestSys->Tick(0.25f);
	}
	TestEqual(TEXT("Active wave is in Stage 2 before forced failure"), QuestSys->GetWaveState().CurrentStageIndex, 2);
	TestTrue(TEXT("Force fail wave in Stage 2 after Patience"), QuestSys->ForceFailActiveWave());
	for (int32 i = 0; i < 60 && QuestSys->GetWaveState().bFailed; ++i)
	{
		QuestSys->Tick(0.25f);
	}
	TestTrue(TEXT("Wave restarted cleanly after Stage 2 failure"), QuestSys->GetWaveState().bActive && !QuestSys->GetWaveState().bFailed);
	TestEqual(TEXT("Retry resumed at Stage 2 checkpoint without re-waiting on Patience"), QuestSys->GetWaveState().CurrentStageIndex, 2);

	// Kill all Stage 2 retry enemies (with Patience unlocked) and verify wave wins + H7 advances to h7_bring_calder_rifle.
	for (int32 t = 0; t < 400 && QuestSys->GetWaveState().bActive && !QuestSys->GetWaveState().bWon; ++t)
	{
		QuestSys->Tick(0.25f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive())
			{
				It->RecordDamageContributor(Player);
				It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Player);
			}
		}
	}
	TestTrue(TEXT("H7 wave won after post-Patience failure and retry"), QuestSys->GetWaveState().bWon);
	FOutpostReplicatedQuestSummary PostWaveSum;
	TestTrue(TEXT("After Stage 2 win, h7_bring_calder_rifle is active"),
		QuestSys->GetPlayerSummary(Key, PostWaveSum) && PostWaveSum.PrimaryObjectiveId == FName(TEXT("h7_bring_calder_rifle")));

	// 3. Findings 6, 11 & 12: Brood Mother stat overrides apply, 70% HP broodling spawn is safe, lift unlocks on death, and safe respawn checkpoint resolves.
	//    h8_down_into_nest objectives: 0=h8_enter_nest, 1=h8_reach_cave -> 2=h8_kill_brood_mother!
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	FTransform H8Respawn;
	TestTrue(TEXT("ResolveSafeRespawnTransform returns H8 nest checkpoint"), QuestSys->ResolveSafeRespawnTransform(Key, H8Respawn));
	TestTrue(TEXT("H8 respawn checkpoint is underground in nest"), H8Respawn.GetLocation().Z < -100.f);
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave (spawns Brood Mother)"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	AOutpostEnemy* BroodMother = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			BroodMother = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Brood Mother spawned"), BroodMother))
	{
		TestTrue(TEXT("Brood Mother effective scale override active"), BroodMother->GetEffectiveScale() >= 2.5f);
		TestTrue(TEXT("Brood Mother max health override active"), BroodMother->GetMaxHealth() >= 2000.f);
		TestTrue(TEXT("Brood Mother attack damage override active"), BroodMother->GetEffectiveAttackDamage() >= 25.f);
		TestTrue(TEXT("Brood Mother attack range override active"), BroodMother->GetEffectiveAttackRange() >= 250.f);

		// Drop HP below 70% and tick so deferred health trigger spawns broodlings safely.
		BroodMother->RecordDamageContributor(Player);
		BroodMother->ApplyHit(0, BroodMother->GetMaxHealth() * 0.35f, FVector::ForwardVector, 10.f, Player);
		QuestSys->Tick(0.1f);
		TestTrue(TEXT("Brood Mother still alive after 70% health trigger"), BroodMother->IsAlive());

		// Kill Brood Mother and verify Finding 6: AOutpostLift::TriggerBroodmotherDead unlocked the lift on ceiling-fall impact!
		BroodMother->ApplyHit(0, BroodMother->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Player);
		for (int32 FallStep = 0; FallStep < 120 && !BroodMother->IsStateDead() && BroodMother->StepFallingBossIfNeeded(0.05f); ++FallStep)
		{
		}
		QuestSys->Tick(0.1f);
		if (const AOutpostLift* Lift = AOutpostLift::FindLift(World, 0))
		{
			TestTrue(TEXT("Lift unlocked after Brood Mother death (Finding 6)"), Lift->IsBossDead());
		}
	}

	Player->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestbookAndTrackingTest,
	"Outpost.Quest.QuestbookAndTracking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestbookAndTrackingTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	// 1. Pure max-3 tracking rules: replace lowest side quest, NEVER main quest, preview candidate beforehand.
	{
		auto IsMain = [](FName Id) { return Id.ToString().StartsWith(TEXT("H")); };
		TArray<FName> Tracked;
		FName Evicted = NAME_None;
		TestTrue(TEXT("Track main quest H2b -> slot 1"), OutpostQuestRules::ApplyTrackRequest(Tracked, TEXT("H2b"), true, IsMain, &Evicted));
		TestTrue(TEXT("Track side quest N2 -> slot 2"), OutpostQuestRules::ApplyTrackRequest(Tracked, TEXT("N2"), true, IsMain, &Evicted));
		TestTrue(TEXT("Track side quest N16 -> slot 3"), OutpostQuestRules::ApplyTrackRequest(Tracked, TEXT("N16"), true, IsMain, &Evicted));
		TestEqual(TEXT("Max 3 tracked slots filled"), Tracked.Num(), 3);

		FName Candidate = NAME_None;
		TestTrue(TEXT("FindTrackReplaceCandidate identifies lowest side quest N16 before click"),
			OutpostQuestRules::FindTrackReplaceCandidate(Tracked, TEXT("N4"), IsMain, Candidate));
		TestEqual(TEXT("Replace candidate is N16"), Candidate, FName(TEXT("N16")));

		TestTrue(TEXT("Tracking N4 replaces lowest side quest N16, keeps main quest H2b"),
			OutpostQuestRules::ApplyTrackRequest(Tracked, TEXT("N4"), true, IsMain, &Evicted));
		TestEqual(TEXT("Evicted quest is N16"), Evicted, FName(TEXT("N16")));
		TestEqual(TEXT("Main quest stays at slot 1"), Tracked[0], FName(TEXT("H2b")));
		TestEqual(TEXT("N2 stays at slot 2"), Tracked[1], FName(TEXT("N2")));
		TestEqual(TEXT("N4 takes slot 3"), Tracked[2], FName(TEXT("N4")));

		// If all 3 slots are main quests, tracking a side quest must NEVER replace any main quest.
		TArray<FName> AllMain = { FName(TEXT("H1")), FName(TEXT("H2")), FName(TEXT("H7")) };
		TestFalse(TEXT("No replace candidate when all 3 slots hold main quests"),
			OutpostQuestRules::FindTrackReplaceCandidate(AllMain, TEXT("N2"), IsMain, Candidate));
		TestFalse(TEXT("ApplyTrackRequest refuses to evict a main quest"),
			OutpostQuestRules::ApplyTrackRequest(AllMain, TEXT("N2"), true, IsMain, &Evicted));
		TestEqual(TEXT("All 3 main quests remain untouched"), AllMain.Num(), 3);
	}

	// 2. Live world test: H2b grouped as single quest "Somebody Lives Here" (placeholder), targets/layers, delegate, RPC and save persistence.
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys)
		|| !TestNotNull(TEXT("UOutpostSaveSubsystem exists"), SaveSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestTests") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
	SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
	SaveSys->DeleteProfile(EOutpostProfileMode::Offline);

	QuestSys->SetAutoSaveEnabled(true);
	QuestSys->ResetAllProgress();

	int32 ChangeEvents = 0;
	FDelegateHandle ChangeHandle = QuestSys->OnQuestbookChanged().AddLambda(
		[&ChangeEvents](const FString&) { ChangeEvents++; });

	const FString PlayerKey = TEXT("QuestbookTester");
	TestTrue(TEXT("Jump to h2b_east_gun (activates all 3 H2b members)"), QuestSys->JumpToQuest(TEXT("h2b_east_gun"), PlayerKey, false));

	TArray<FOutpostQuestBookEntry> Entries;
	QuestSys->GetQuestbookEntries(PlayerKey, Entries);

	const FOutpostQuestBookEntry* H2bGroup = Entries.FindByPredicate(
		[](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("h2b_outpost_repairs")); });
	if (TestNotNull(TEXT("H2b trio appears as a single grouped Questbook entry"), H2bGroup))
	{
		TestTrue(TEXT("H2b entry flagged bIsGroup"), H2bGroup->bIsGroup);
		TestTrue(TEXT("H2b entry flagged bAnyOrder"), H2bGroup->bAnyOrder);
		TestEqual(TEXT("H2b group title is Somebody Lives Here"), H2bGroup->TitleEn, FString(TEXT("Somebody Lives Here")));
		TestEqual(TEXT("H2b title marked platzhalter"), H2bGroup->TitleStatus, FString(TEXT("platzhalter")));
		TestEqual(TEXT("H2b group takes exactly TrackSlot 1"), H2bGroup->TrackSlot, 1);
		TestEqual(TEXT("H2b group lists all 3 member quests"), H2bGroup->MemberQuestIds.Num(), 3);
		TestTrue(TEXT("H2b group has combined steps with valid map layers"), H2bGroup->Steps.Num() >= 5);
		for (const FOutpostQuestBookStep& Step : H2bGroup->Steps)
		{
			TestFalse(TEXT("Each step has at least one target"), Step.Targets.IsEmpty());
			for (const FOutpostQuestTargetInfo& T : Step.Targets)
			{
				TestTrue(TEXT("Each target specifies a valid ebenen.json mapLayer"), OutpostQuestRules::IsValidMapLayer(T.MapLayer));
				if (T.Kind == EOutpostQuestTargetKind::SearchCircle)
				{
					TestTrue(TEXT("SearchCircle target has positive SearchRadiusCm"), T.SearchRadiusCm > 0.f);
				}
			}
		}
	}

	// Verify tracked count is 1 (not 3!) and matches replicated AOutpostQuestState for HUD/Minimap/Map.
	TArray<FOutpostTrackedQuestRef> Tracked;
	QuestSys->GetTrackedQuests(PlayerKey, Tracked);
	TestEqual(TEXT("H2b group counts as exactly 1 tracked quest"), Tracked.Num(), 1);
	if (Tracked.Num() == 1)
	{
		TestEqual(TEXT("Tracked slot is 1"), Tracked[0].TrackSlot, 1);
		TestEqual(TEXT("Tracked entry is h2b_outpost_repairs"), Tracked[0].EntryId, FName(TEXT("h2b_outpost_repairs")));
	}
	if (const AOutpostQuestState* RepState = AOutpostQuestState::Find(World))
	{
		const FOutpostReplicatedQuestSummary* RepSum = RepState->FindPlayerSummary(PlayerKey);
		TestNotNull(TEXT("Replicated summary exists for QuestbookTester"), RepSum);
		if (RepSum)
		{
			TestEqual(TEXT("Replicated TrackedQuests matches slot count 1"), RepSum->TrackedQuests.Num(), 1);
			if (RepSum->TrackedQuests.Num() == 1)
			{
				TestEqual(TEXT("Replicated TrackSlot matches 1"), RepSum->TrackedQuests[0].TrackSlot, 1);
				TestEqual(TEXT("Replicated EntryId matches h2b_outpost_repairs"), RepSum->TrackedQuests[0].EntryId, FName(TEXT("h2b_outpost_repairs")));
			}
		}
	}

	// Finding 13: Verify intentional empty tracking stays empty across Save/Load, and member IDs canonicalize to group ID.
	TestTrue(TEXT("Untrack H2b via member quest ID canonicalizes to group"), QuestSys->RequestSetQuestTracked(PlayerKey, TEXT("h2b_east_gun"), false));
	TestEqual(TEXT("TrackSlot becomes 0 after untrack"), QuestSys->GetTrackSlotForEntry(PlayerKey, TEXT("h2b_outpost_repairs")), 0);
	TestTrue(TEXT("Save intentionally empty tracking list"), SaveSys->SaveActiveProfile(true));
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Reload profile with empty tracking"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
	TestTrue(TEXT("Restore questbook with intentionally empty tracking"), QuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, false));
	TestEqual(TEXT("Intentionally empty tracking list stayed empty after reload (Finding 13)"),
		QuestSys->GetTrackSlotForEntry(PlayerKey, TEXT("h2b_outpost_repairs")), 0);

	// Re-track and verify non-empty tracking persists too.
	const int32 ChangesBefore = ChangeEvents;
	TestTrue(TEXT("Re-track H2b group"), QuestSys->RequestSetQuestTracked(PlayerKey, TEXT("h2b_outpost_repairs"), true));
	TestTrue(TEXT("OnQuestbookChanged fired on track"), ChangeEvents > ChangesBefore);
	TestEqual(TEXT("TrackSlot restored to 1"), QuestSys->GetTrackSlotForEntry(PlayerKey, TEXT("h2b_outpost_repairs")), 1);
	TestTrue(TEXT("Save tracked state via SaveActiveProfile"), SaveSys->SaveActiveProfile(true));

	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Reload profile from disk"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
	TestTrue(TEXT("Restore questbook & tracking from save"), QuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, false));
	TestEqual(TEXT("Tracked slot 1 for H2b group survived save/load"),
		QuestSys->GetTrackSlotForEntry(PlayerKey, TEXT("h2b_outpost_repairs")), 1);

	QuestSys->OnQuestbookChanged().Remove(ChangeHandle);
	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestSaveAndFreshReloadEveryStepTest,
	"Outpost.Quest.SaveAndFreshReloadEveryStep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestSaveAndFreshReloadEveryStepTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestEveryStep") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString PlayerKey = TEXT("local");

	// Clear save dir once before starting H1.
	{
		FTestWorldWrapper InitWorld;
		if (!TestTrue(TEXT("Create init world"), InitWorld.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		InitWorld.BeginPlayInTestWorld();
		if (UOutpostSaveSubsystem* InitSave = UOutpostSaveSubsystem::Find(InitWorld.GetTestWorld()))
		{
			InitSave->SetStorageDirectoryOverrideForTests(TestSaveDir);
			InitSave->SetActiveProfile(EOutpostProfileMode::Offline);
			InitSave->DeleteProfile(EOutpostProfileMode::Offline);
		}
		InitWorld.DestroyTestWorld(false);
	}

	bool bCampaignFinished = false;
	bool bTestedPendingEndingReload = false;
	int32 ReloadCycles = 0;

	// Loop: boot a BRAND-NEW world on every single objective (real SyncArena + SpawnAllGates + OnArenaGatesReady + LoadProfile),
	// perform ONE real objective using real gameplay actions, save to disk, destroy the world completely, and repeat until H9 ending!
	for (int32 StepGuard = 0; StepGuard < 48; ++StepGuard)
	{
		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(FString::Printf(TEXT("Cycle %d: create fresh Game world"), StepGuard),
			WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
			return false;
		}
		WorldWrapper.BeginPlayInTestWorld();
		WorldWrapper.TickTestWorld(0.05f);

		UWorld* World = WorldWrapper.GetTestWorld();
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
		UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
		UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
		const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
		if (!TestNotNull(TEXT("QuestSys exists"), QuestSys)
			|| !TestNotNull(TEXT("SaveSys exists"), SaveSys)
			|| !TestNotNull(TEXT("DialogSys exists"), DialogSys)
			|| !TestNotNull(TEXT("QuestData loaded"), QuestData))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
			return false;
		}

		SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		QuestSys->SetAutoSaveEnabled(true);

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(
			AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
		AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(
			AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
		if (!TestNotNull(TEXT("Spawned fresh player"), Player) || !TestNotNull(TEXT("Spawned PlayerState"), PS))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
			return false;
		}
		if (UOutpostInventoryComponent* Inv = PS->GetInventory())
		{
			Inv->InitializeLoadout(PlayerKey, false);
		}
		Player->SetPlayerState(PS);

		if (StepGuard == 0)
		{
			QuestSys->RegisterOrRestorePlayer(PlayerKey, 0);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("Cycle %d: LoadProfile from disk"), StepGuard), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
			TestTrue(FString::Printf(TEXT("Cycle %d: LoadPlayerProgressFromSaveSubsystem"), StepGuard),
				QuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, true));
			WorldWrapper.TickTestWorld(0.05f);
			ReloadCycles++;
		}

		// Verify key world invariants match restored progress after cold reload.
		if (QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h2_lower_level")))
		{
			const AOutpostGate* OstGate = AOutpostGate::FindGate(World, TEXT("sperre_osttor"));
			TestTrue(FString::Printf(TEXT("Cycle %d: sperre_osttor open after H2 reload"), StepGuard), OstGate && OstGate->IsOpen());
		}
		if (QuestSys->IsQuestCompletedForPlayer(PlayerKey, TEXT("h8_down_into_nest")))
		{
			const AOutpostGate* RoofGate = AOutpostGate::FindGate(World, TEXT("sperre_dach"));
			TestTrue(FString::Printf(TEXT("Cycle %d: sperre_dach open after H8 reload"), StepGuard), RoofGate && RoofGate->IsOpen());
			if (const AOutpostLift* Lift = AOutpostLift::FindLift(World, 0))
			{
				TestTrue(FString::Printf(TEXT("Cycle %d: lift unlocked after H8 reload"), StepGuard), Lift->IsBossDead());
			}
		}

		// Check if campaign already finished or is waiting on H9 closing dialog after reload (Finding 2!).
		if (QuestSys->HasPlayerReachedEnding(PlayerKey))
		{
			FOutpostPlayerEndingInfo EndInfo;
			TestTrue(TEXT("Final ending info readable after cold reload"), QuestSys->GetPlayerEndingInfo(PlayerKey, EndInfo));
			TestTrue(TEXT("Ending info confirms bEndingReached"), EndInfo.bEndingReached && EndInfo.CompletedQuestCount == QuestData->CountMainQuests());
			bCampaignFinished = true;
			WorldWrapper.DestroyTestWorld(false);
			break;
		}
		if (QuestSys->HasPlayerPendingEnding(PlayerKey))
		{
			// Finding 2: Even after a cold reload during H9 closing dialog, the closing dialog restarted cleanly!
			FOutpostDialogActiveSubtitle PersonalSub;
			TestTrue(TEXT("Closing dialog restarted cleanly after cold reload while ending pending"),
				DialogSys->GetCurrentSubtitleForPlayer(PlayerKey, PersonalSub));
			for (int32 g = 0; g < 32 && QuestSys->HasPlayerPendingEnding(PlayerKey) && DialogSys->GetCurrentSubtitleForPlayer(PlayerKey, PersonalSub); ++g)
			{
				DialogSys->SkipCurrentLineForPlayer(PlayerKey);
			}
			TestTrue(TEXT("H9 ending reached cleanly after closing dialog finished"), QuestSys->HasPlayerReachedEnding(PlayerKey));
			TestTrue(TEXT("Save reached ending state"), SaveSys->SaveActiveProfile(true));
			WorldWrapper.DestroyTestWorld(false);
			continue; // One more fresh reload cycle to verify reached ending persists without re-waiting!
		}

		// Pick the next actionable objective and complete it using REAL gameplay actions (never CompleteCurrentObjectiveForPlayer!).
		FOutpostReplicatedQuestSummary Sum;
		if (!TestTrue(FString::Printf(TEXT("Cycle %d: active quest summary exists"), StepGuard),
			QuestSys->GetPlayerSummary(PlayerKey, Sum) && !Sum.PrimaryQuestId.IsNone()))
		{
			WorldWrapper.DestroyTestWorld(false);
			break;
		}
		const FOutpostQuestDef* QDef = QuestData->FindQuest(Sum.PrimaryQuestId);
		const FOutpostQuestObjectiveDef* ObjDef = QDef ? QDef->Objectives.FindByPredicate(
			[&Sum](const FOutpostQuestObjectiveDef& O) { return O.Id == Sum.PrimaryObjectiveId; }) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("Cycle %d: objective '%s.%s' definition found"), StepGuard, *Sum.PrimaryQuestId.ToString(), *Sum.PrimaryObjectiveId.ToString()), ObjDef))
		{
			WorldWrapper.DestroyTestWorld(false);
			break;
		}

		const FName ActiveQuestId = QDef->Id;
		const FName ActiveObjId = ObjDef->Id;
		auto MoveTo = [Player](const FVector& Pos)
		{
			Player->SetActorLocation(Pos + FVector(0.f, 0.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
		};

		switch (ObjDef->Type)
		{
		case EOutpostObjectiveType::ReachLocation:
		{
			MoveTo(UOutpostQuestData::ResolveLocation(World, ObjDef->MarkerName, ObjDef->Location));
			WorldWrapper.TickTestWorld(0.1f);
			break;
		}
		case EOutpostObjectiveType::Interact:
		case EOutpostObjectiveType::TalkTo:
		{
			const FVector Loc = UOutpostQuestData::ResolveLocation(World, ObjDef->MarkerName, ObjDef->Location);
			MoveTo(Loc);
			TestTrue(FString::Printf(TEXT("Cycle %d: interact/talk '%s'"), StepGuard, *ActiveObjId.ToString()),
				QuestSys->NotifyPlayerInteract(Player, NAME_None));
			break;
		}
		case EOutpostObjectiveType::CollectAndInstall:
		{
			for (const FOutpostQuestPartDef& Part : ObjDef->Parts)
			{
				const FVector PartLoc = UOutpostQuestData::ResolveLocation(World, Part.MarkerName, Part.Location);
				MoveTo(PartLoc);
				QuestSys->NotifyPlayerInteract(Player, NAME_None);
			}
			const FVector InstallLoc = UOutpostQuestData::ResolveLocation(World, ObjDef->MarkerName, ObjDef->Location);
			MoveTo(InstallLoc);
			TestTrue(FString::Printf(TEXT("Cycle %d: install '%s'"), StepGuard, *ActiveObjId.ToString()),
				QuestSys->NotifyPlayerInteract(Player, NAME_None));
			break;
		}
		case EOutpostObjectiveType::SurviveTime:
		{
			const FVector Loc = UOutpostQuestData::ResolveLocation(World, ObjDef->MarkerName, ObjDef->Location);
			MoveTo(Loc);
			// Verify Finding 16a: H2b gun defenders exist after fresh reload during SurviveTime!
			if (!ObjDef->EncounterSpawns.IsEmpty())
			{
				WorldWrapper.TickTestWorld(1.2f);
				bool bAnyDefender = false;
				for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
				{
					if (It->IsAlive()) { bAnyDefender = true; break; }
				}
				TestTrue(FString::Printf(TEXT("Cycle %d: survive defenders present after reload for '%s'"), StepGuard, *ActiveObjId.ToString()), bAnyDefender);
			}
			const int32 SubTicks = FMath::CeilToInt(ObjDef->DurationSeconds / 0.25f) + 2;
			for (int32 t = 0; t < SubTicks; ++t)
			{
				WorldWrapper.TickTestWorld(0.25f);
				// Defend against spawned gun-defense enemies so the test player does not stand AFK and die mid-timer.
				for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
				{
					if (It->IsAlive())
					{
						It->RecordDamageContributor(Player);
						It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Player);
					}
				}
			}
			break;
		}
		case EOutpostObjectiveType::DefeatEnemies:
		{
			const FVector Loc = UOutpostQuestData::ResolveLocation(World, ObjDef->MarkerName, ObjDef->Location);
			MoveTo(Loc);
			if (!ObjDef->WaveId.IsNone())
			{
				for (int32 t = 0; t < 500; ++t)
				{
					WorldWrapper.TickTestWorld(0.25f);
					for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
					{
						if (It->IsAlive())
						{
							It->RecordDamageContributor(Player);
							It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Player);
						}
					}
					FOutpostReplicatedQuestSummary CheckSum;
					if (!QuestSys->GetPlayerSummary(PlayerKey, CheckSum) || CheckSum.PrimaryObjectiveId != ActiveObjId)
					{
						break;
					}
				}
			}
			else
			{
				// Visit any required proximity triggers (e.g. h2_prox_courtyard_fight, h2_prox_porter_door).
				auto VisitRequiredProximityTriggers = [&]()
				{
					for (const FOutpostProximityTriggerDef& Prox : ObjDef->ProximityTriggers)
					{
						if (ObjDef->RequiredProximityTriggers.Contains(Prox.Id))
						{
							const FVector ProxLoc = UOutpostQuestData::ResolveLocation(World, Prox.MarkerName, Prox.Location);
							MoveTo(ProxLoc);
							WorldWrapper.TickTestWorld(0.25f);
						}
					}
				};
				VisitRequiredProximityTriggers();
				MoveTo(Loc);
				// Allow real encounter respawn and boss ceiling-drop transitions (~5s) to finish before killing!
				for (int32 k = 0; k < 60; ++k)
				{
					WorldWrapper.TickTestWorld(0.25f);
					bool bAnyAliveMatching = false;
					for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
					{
						const FName ETag = It->GetQuestEnemyTag();
						const bool bMatchesObjTag = ObjDef->EnemyTag.IsEmpty() || ETag == FName(*ObjDef->EnemyTag);
						const bool bMatchesClearTag = !ObjDef->RequiredClearEnemyTag.IsEmpty() && ETag == FName(*ObjDef->RequiredClearEnemyTag);
						if (It->IsAlive() && (bMatchesObjTag || bMatchesClearTag))
						{
							bAnyAliveMatching = true;
							It->RecordDamageContributor(Player);
							It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Player);
						}
					}
					// Once enemies are cleared, revisit required proximity triggers that gate on requireZeroLivingTag (e.g. h2_prox_porter_door).
					if (!bAnyAliveMatching && !ObjDef->RequiredProximityTriggers.IsEmpty())
					{
						VisitRequiredProximityTriggers();
					}
					FOutpostReplicatedQuestSummary CheckSum;
					if (!QuestSys->GetPlayerSummary(PlayerKey, CheckSum) || CheckSum.PrimaryObjectiveId != ActiveObjId)
					{
						break;
					}
				}
			}
			break;
		}
		}

		// Verify this objective actually advanced before saving & tearing down the world!
		FOutpostReplicatedQuestSummary AfterSum;
		const bool bStillSameObj = QuestSys->GetPlayerSummary(PlayerKey, AfterSum)
			&& AfterSum.PrimaryQuestId == ActiveQuestId
			&& AfterSum.PrimaryObjectiveId == ActiveObjId
			&& !QuestSys->HasPlayerPendingEnding(PlayerKey)
			&& !QuestSys->HasPlayerReachedEnding(PlayerKey);
		if (!TestFalse(FString::Printf(TEXT("Cycle %d: objective '%s.%s' completed cleanly after cold reload"),
			StepGuard, *ActiveQuestId.ToString(), *ActiveObjId.ToString()), bStillSameObj))
		{
			WorldWrapper.DestroyTestWorld(false);
			break;
		}

		if (QuestSys->HasPlayerPendingEnding(PlayerKey) && !bTestedPendingEndingReload)
		{
			bTestedPendingEndingReload = true; // Save WHILE ending is pending to prove Finding 2 survives a cold restart!
		}

		TestTrue(FString::Printf(TEXT("Cycle %d: SaveActiveProfile(true) after '%s.%s'"),
			StepGuard, *ActiveQuestId.ToString(), *ActiveObjId.ToString()), SaveSys->SaveActiveProfile(true));
		WorldWrapper.DestroyTestWorld(false);
	}

	TestTrue(TEXT("Full H1->H9 campaign completed across cold world reloads after EVERY single objective"), bCampaignFinished);
	TestTrue(TEXT("Executed at least 20 full save + fresh-world reload cycles"), ReloadCycles >= 20);
	TestTrue(TEXT("Verified cold reload while H9 closing dialog was pending (Finding 2)"), bTestedPendingEndingReload);

	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReviewRound3Test,
	"Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReviewRound3Test::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestR3") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (SaveSys)
	{
		SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}

	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	UOutpostMenuSubsystem* MenuSys = UOutpostMenuSubsystem::Get(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("DialogSys"), DialogSys)
		|| !TestNotNull(TEXT("MenuSys"), MenuSys)
		|| !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}

	// 1. Solo Main Menu pause: H1, dialogs and playtime MUST NOT start while Main Menu is open!
	MenuSys->OpenMainMenu();
	QuestSys->RegisterOrRestorePlayer(TEXT("SoloMenuPlayer"), 0);
	WorldWrapper.TickTestWorld(0.5f);
	WorldWrapper.TickTestWorld(0.5f);

	FOutpostReplicatedQuestSummary MenuSum;
	TestFalse(TEXT("H1 does NOT start behind solo Main Menu"),
		QuestSys->GetPlayerSummary(TEXT("SoloMenuPlayer"), MenuSum) && !MenuSum.PrimaryQuestId.IsNone());

	// Press "Spielen" (close Main Menu) -> H1 starts cleanly and playtime advances!
	MenuSys->CloseMenu();
	WorldWrapper.TickTestWorld(0.25f);
	TestTrue(TEXT("H1 starts once solo player leaves Main Menu"),
		QuestSys->GetPlayerSummary(TEXT("SoloMenuPlayer"), MenuSum) && MenuSum.PrimaryQuestId == FName(TEXT("h1_impact")));
	const float PlaytimeAfterStart = MenuSum.PlaytimeSeconds;

	// Re-open Main Menu -> playtime and dialogs pause again cleanly!
	MenuSys->OpenMainMenu();
	WorldWrapper.TickTestWorld(0.5f);
	WorldWrapper.TickTestWorld(0.5f);
	FOutpostReplicatedQuestSummary PausedSum;
	QuestSys->GetPlayerSummary(TEXT("SoloMenuPlayer"), PausedSum);
	TestTrue(TEXT("Playtime paused while back in solo Main Menu"),
		FMath::IsNearlyEqual(PausedSum.PlaytimeSeconds, PlaytimeAfterStart, 0.01f));
	MenuSys->CloseMenu();
	WorldWrapper.TickTestWorld(0.1f);

	// 2. Pistol-only starter loadout + H1 Carbine & H7 Patience real inventory grant/equip even when bag is 100% FULL!
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21200.f, 800.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("PlayerState"), PS) && TestNotNull(TEXT("Character"), Char))
	{
		Char->SetPlayerState(PS);
		if (SaveSys)
		{
			SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
		}
		UOutpostInventoryComponent* Inv = PS->GetInventory();
		Inv->InitializeLoadout(TEXT("local"), true);

		TestNull(TEXT("Spare starts WITHOUT main rifle equipped"), Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main));
		TestTrue(TEXT("Spare starts WITH starter pistol equipped"),
			Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm) != nullptr
			&& Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm)->DefId == FName(TEXT("pistole")));

		// Fill the bag until normal ServerGrantItem fails (items.json maxTotalItems = 600).
		for (int32 i = 0; i < 700; ++i)
		{
			if (Inv->ServerGrantItem(TEXT("helm-leicht"), 1, 0, 1, false) == 0)
			{
				break;
			}
		}
		TestEqual(TEXT("Normal grant rejected when bag is full"), Inv->ServerGrantItem(TEXT("helm-leicht"), 1, 0, 1, false), int64(0));

		const FString HeroKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
		QuestSys->RegisterOrRestorePlayer(HeroKey, 0);
		Char->SetActorLocation(FVector(-3800.f, -21200.f, 800.f), false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("H1 weapon rack interact succeeds even with full bag"),
			QuestSys->NotifyPlayerInteract(Char, NAME_None));

		const FOutpostItemInstance* EquippedCarbine = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
		TestTrue(TEXT("H1 rifle rack granted AND equipped karabiner"),
			EquippedCarbine != nullptr && EquippedCarbine->DefId == FName(TEXT("karabiner")));
		TestTrue(TEXT("Inventory has zero duplicates after H1 quest weapon"), Inv->VerifyNoDuplicates());
		TestTrue(TEXT("Inventory has zero overlaps after H1 quest weapon"), Inv->VerifyNoOverlaps());

		// Advance to H7 Patience handover with full bag -> Patience equips in dedicated WeaponSet2Main while karabiner stays equipped in WeaponSet1Main!
		QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), HeroKey, false);
		QuestSys->CompleteCurrentObjectiveForPlayer(HeroKey); // h7_hold_gate -> h7_take_patience
		Char->SetActorLocation(FVector(1400.f, 1400.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("H7 Patience handover succeeds even with full bag"),
			QuestSys->NotifyPlayerInteract(Char, NAME_None));

		const FOutpostItemInstance* EquippedPatience = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main);
		TestTrue(TEXT("H7 shrine granted AND equipped patience in WeaponSet2Main"),
			EquippedPatience != nullptr && EquippedPatience->DefId == FName(TEXT("patience")));
		TestTrue(TEXT("Patience unlocked flag set on character"), Char->HasPatienceUnlocked());
		TestTrue(TEXT("Wave resumed AFTER Patience grant & equip"),
			QuestSys->GetWaveState().bActive && !QuestSys->GetWaveState().bWaitingForResume);

		const FOutpostItemInstance* KeptCarbine = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
		const bool bCarbineStayedEquipped = (KeptCarbine != nullptr && KeptCarbine->DefId == FName(TEXT("karabiner")));
		const int64 KeptCarbineId = bCarbineStayedEquipped ? KeptCarbine->InstanceId : 0;
		bool bCarbineHasIronSight = false;
		if (bCarbineStayedEquipped)
		{
			for (const FOutpostAttachedPart& Att : KeptCarbine->Attachments)
			{
				if (Att.Slot == EOutpostWeaponAttachSlot::Sight && Att.PartDefId == FName(TEXT("visier-eisen")))
				{
					bCarbineHasIronSight = true;
				}
			}
		}
		TestTrue(TEXT("Existing karabiner stays equipped in WeaponSet1Main alongside Patience"), bCarbineStayedEquipped);
		TestTrue(TEXT("Equipped karabiner keeps visier-eisen before save"), bCarbineHasIronSight);
		TestTrue(TEXT("Inventory still has zero duplicates after Patience grant"), Inv->VerifyNoDuplicates());
		TestTrue(TEXT("Inventory still has zero overlaps after Patience grant"), Inv->VerifyNoOverlaps());

		// Review b69f198 Finding 1: save full bag + both equipped rifles and reload into a fresh inventory — SAME InstanceId and sight MUST survive!
		TestTrue(TEXT("Save full-bag inventory with Patience to profile"), Inv->SaveToProfile());
		if (SaveSys)
		{
			TestTrue(TEXT("Reload Offline profile from disk"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
		}
		AOutpostPlayerState* FreshPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
		if (TestNotNull(TEXT("Spawned fresh PlayerState for reload verification"), FreshPS))
		{
			UOutpostInventoryComponent* FreshInv = FreshPS->GetInventory();
			if (TestNotNull(TEXT("Fresh inventory component exists"), FreshInv))
			{
				FreshInv->InitializeLoadout(TEXT("local"), true);
				const FOutpostItemInstance* ReloadedPatience = FreshInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main);
				TestTrue(TEXT("Patience remains equipped in WeaponSet2Main after fresh reload"),
					ReloadedPatience != nullptr && ReloadedPatience->DefId == FName(TEXT("patience")));
				const FOutpostItemInstance* ReloadedCarbine = FreshInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
				const bool bSameId = (ReloadedCarbine != nullptr
					&& ReloadedCarbine->DefId == FName(TEXT("karabiner"))
					&& ReloadedCarbine->InstanceId == KeptCarbineId);
				bool bSameSight = false;
				if (bSameId)
				{
					for (const FOutpostAttachedPart& Att : ReloadedCarbine->Attachments)
					{
						if (Att.Slot == EOutpostWeaponAttachSlot::Sight && Att.PartDefId == FName(TEXT("visier-eisen")))
						{
							bSameSight = true;
						}
					}
				}
				TestTrue(TEXT("Equipped karabiner survives fresh reload with exact same InstanceId"), bSameId);
				TestTrue(TEXT("Equipped karabiner preserves visier-eisen sight across fresh reload"), bSameSight);
				TestTrue(TEXT("Reloaded full-bag inventory has zero duplicates"), FreshInv->VerifyNoDuplicates());
				TestTrue(TEXT("Reloaded full-bag inventory has zero overlaps"), FreshInv->VerifyNoOverlaps());
			}
			FreshPS->Destroy();
		}
	}

	// 3. Foreign flags (broodmother_dead, lift_arrived_top, custom) & counters MUST survive quest saves!
	if (SaveSys)
	{
		SaveSys->SetFlag(FName(TEXT("broodmother_dead")), true);
		SaveSys->SetFlag(FName(TEXT("lift_arrived_top")), true);
		SaveSys->SetFlag(FName(TEXT("custom_foreign_flag")), true);

		QuestSys->SavePlayerProgressToSaveSubsystem(TEXT("SoloMenuPlayer"));
		SaveSys->SaveActiveProfile(true); // Also exercises OnBeforeSave()

		TestTrue(TEXT("broodmother_dead preserved across quest save"), SaveSys->HasFlag(FName(TEXT("broodmother_dead"))));
		TestTrue(TEXT("lift_arrived_top preserved across quest save"), SaveSys->HasFlag(FName(TEXT("lift_arrived_top"))));
		TestTrue(TEXT("Arbitrary foreign flag preserved across quest save"), SaveSys->HasFlag(FName(TEXT("custom_foreign_flag"))));
	}

	// 4. World population counts in quests.json match raeume.md (H1 lane, H2 ~40 + Porter adds, H8 15 spiral)
	int32 H8SpiralCount = 0;
	if (const FOutpostQuestDef* H8 = QuestData->FindQuest(FName(TEXT("h8_down_into_nest"))))
	{
		for (const FOutpostQuestObjectiveDef& Obj : H8->Objectives)
		{
			for (const FOutpostQuestEffectDef& E : Obj.OnComplete)
			{
				if (E.Type == EOutpostEffectType::SpawnEnemies && E.EnemyTag == TEXT("Enemy.H8.Spiral"))
				{
					H8SpiralCount += E.IntValue;
				}
			}
			for (const FOutpostProximityTriggerDef& Prox : Obj.ProximityTriggers)
			{
				for (const FOutpostQuestEffectDef& E : Prox.Effects)
				{
					if (E.Type == EOutpostEffectType::SpawnEnemies && E.EnemyTag == TEXT("Enemy.H8.Spiral"))
					{
						H8SpiralCount += E.IntValue;
					}
				}
			}
		}
	}
	TestEqual(TEXT("H8 Wurzelschacht spiral defines exact 15 enemies (12 runner + 2 spitter + 1 shepherd)"), H8SpiralCount, 15);

	int32 H2LowerTotal = 0;
	if (const FOutpostQuestDef* H2 = QuestData->FindQuest(FName(TEXT("h2_lower_level"))))
	{
		for (const FOutpostQuestObjectiveDef& Obj : H2->Objectives)
		{
			for (const FOutpostQuestEffectDef& E : Obj.OnStart)
			{
				if (E.Type == EOutpostEffectType::SpawnEnemies) { H2LowerTotal += E.IntValue; }
			}
			for (const FOutpostQuestEffectDef& E : Obj.EncounterSpawns)
			{
				if (E.Type == EOutpostEffectType::SpawnEnemies) { H2LowerTotal += E.IntValue; }
			}
			for (const FOutpostProximityTriggerDef& Prox : Obj.ProximityTriggers)
			{
				for (const FOutpostQuestEffectDef& E : Prox.Effects)
				{
					if (E.Type == EOutpostEffectType::SpawnEnemies) { H2LowerTotal += E.IntValue; }
				}
			}
			for (const FOutpostHealthTriggerDef& Ht : Obj.HealthTriggers)
			{
				for (const FOutpostQuestEffectDef& E : Ht.Effects)
				{
					if (E.Type == EOutpostEffectType::SpawnEnemies) { H2LowerTotal += E.IntValue; }
				}
			}
		}
	}
	TestTrue(TEXT("H2 lower level defines around 40 normal enemies + Porter (>= 40)"), H2LowerTotal >= 40);

	// 5. Review 28441c8 Finding 1 + b69f198 Findings 2-6:
	//    - Title card bound strictly to confirmed H9-14 completion (normal slow playback > 90s never cuts off early).
	//    - Wait time is NEVER saved/restored (loading after 89s resets timer and restarts dialog cleanly).
	//    - At 90s genuine stall, recover dialog from the stalled line FIRST; only activate fallback if recovery also fails/stalls.
	//    - Per-player bEndingSeen across menu & load, ImportPlayerQuestSave isolation, and single/deferred item grant.
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();

	// 5a: Normal line progression resets the stall timer -> even > 95s of closing dialog NEVER cuts off before H9-14!
	const FString SlowKey = TEXT("SlowReaderEndingTester");
	TestTrue(TEXT("Jump to h9_report for slow-reader test"), QuestSys->JumpToQuest(TEXT("h9_report"), SlowKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost (slow reader)"), QuestSys->CompleteCurrentObjectiveForPlayer(SlowKey));
	TestTrue(TEXT("Complete h9_report_foreman (slow reader)"), QuestSys->CompleteCurrentObjectiveForPlayer(SlowKey));
	TestTrue(TEXT("Ending is pending after H9 report"), QuestSys->HasPlayerPendingEnding(SlowKey));
	// Pause auto-advance so we simulate a very slow listener spending 30s per line across 4 lines (= 120s total > 90s).
	DialogSys->SetAutoAdvanceForPlayer(SlowKey, false);
	for (int32 LineStep = 0; LineStep < 4; ++LineStep)
	{
		for (int32 i = 0; i < 120; ++i) { QuestSys->Tick(0.25f); } // 30s on this line
		TestFalse(TEXT("Active slow closing dialog does NOT trigger title prematurely (> 90s cumulative)"), QuestSys->HasPlayerReachedEnding(SlowKey));
		DialogSys->AdvanceLineForPlayer(SlowKey);
	}
	TestFalse(TEXT("Still waiting for confirmed H9-14 after 120s of progressing dialog"), QuestSys->HasPlayerReachedEnding(SlowKey));
	// Now finish through H9-14 normally via Skip (fires H9-14 completion identically to listening).
	DialogSys->SkipToNextChoiceOrEndForPlayer(SlowKey);
	TestTrue(TEXT("Confirmed H9-14 completion activates ending cleanly"), QuestSys->HasPlayerReachedEnding(SlowKey));

	// 5b: Truly stalled line (paused on H9-05 for 90s) -> Stage 1 recovers dialog FROM H9-05 (ending still NOT shown!),
	//     then recovered dialog plays to H9-14 and activates ending cleanly; if recovery ALSO stalls 90s, Stage 2 fallback activates!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString StalledKey = TEXT("StalledLineTester");
	TestTrue(TEXT("Jump to h9_report for stalled-line recovery test"), QuestSys->JumpToQuest(TEXT("h9_report"), StalledKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost (stalled test)"), QuestSys->CompleteCurrentObjectiveForPlayer(StalledKey));
	// Clear CourtyardWalk dialog (H9-01..H9-02) before talking to Foreman so RoofEnding (H9-03..H9-14) starts immediately.
	DialogSys->ResetDialogState();
	TestTrue(TEXT("Complete h9_report_foreman (stalled test)"), QuestSys->CompleteCurrentObjectiveForPlayer(StalledKey));
	// Advance twice so we are at H9-05, then stall it via Log-open pause.
	DialogSys->AdvanceLineForPlayer(StalledKey); // finishes H9-03 -> H9-04
	DialogSys->AdvanceLineForPlayer(StalledKey); // finishes H9-04 -> H9-05
	FOutpostDialogActiveSubtitle StalledSub;
	TestTrue(TEXT("Closing dialog line H9-05 is active"), DialogSys->GetCurrentSubtitleForPlayer(StalledKey, StalledSub));
	const FName StalledLineId = StalledSub.LineId;
	TestEqual(TEXT("Active line before stall is H9-05"), StalledLineId, FName(TEXT("H9-05")));
	DialogSys->SetConversationLogOpenForPlayer(StalledKey, true);
	for (int32 i = 0; i < 356; ++i) { QuestSys->Tick(0.25f); DialogSys->Tick(0.25f); } // 89.0s stalled on H9-05
	TestFalse(TEXT("Stalled line does NOT trigger recovery/ending before 90s"), QuestSys->HasPlayerReachedEnding(StalledKey));
	for (int32 i = 0; i < 6; ++i) { QuestSys->Tick(0.25f); } // +1.5s = 90.5s -> Stage 1 recovers from H9-05!
	TestFalse(TEXT("At 90s stall, Stage 1 recovers dialog instead of showing title immediately"), QuestSys->HasPlayerReachedEnding(StalledKey));
	FOutpostDialogConversationSnapshot RecoveredSnap;
	DialogSys->GetConversationSnapshotForPlayer(StalledKey, RecoveredSnap);
	TestEqual(TEXT("Stage 1 recovery resumed from stalled line H9-05 (not H9-03)"), RecoveredSnap.ActiveLine.LineId, FName(TEXT("H9-05")));
	TestFalse(TEXT("Stage 1 recovery cleared paused/log-open stall"), RecoveredSnap.bLogOpenPaused);
	TestTrue(TEXT("Stage 1 recovery enabled auto-advance"), RecoveredSnap.bAutoAdvance);
	// Auftrag F2 A.5: 1st recovery failing/stalling MUST trigger a 2nd recovery (NOT ending fallback yet);
	// only after BOTH recoveries fail (3rd 90s stall) does the last-resort fallback activate so nobody hangs!
	for (int32 i = 0; i < 360; ++i) { QuestSys->Tick(0.25f); } // exact 90.0s post-recovery-1 stall -> triggers recovery 2/2!
	TestFalse(TEXT("After 1st failed recovery, ending still waits for 2nd dialog recovery attempt"), QuestSys->HasPlayerReachedEnding(StalledKey));
	for (int32 i = 0; i < 356; ++i) { QuestSys->Tick(0.25f); } // 89.0s post-recovery-2 stall
	TestFalse(TEXT("Last-resort fallback waits full 90s after 2nd recovery"), QuestSys->HasPlayerReachedEnding(StalledKey));
	for (int32 i = 0; i < 6; ++i) { QuestSys->Tick(0.25f); } // +1.5s = 90.5s post-recovery-2 stall
	TestTrue(TEXT("Last-resort fallback activates ending after 2 failed recoveries (no permanent hang)"), QuestSys->HasPlayerReachedEnding(StalledKey));

	// 5c: Review 28441c8 Finding 1 — Save at 89s and reload MUST NOT trigger ending immediately (wait time NOT saved)!
	if (SaveSys)
	{
		QuestSys->ResetAllProgress();
		DialogSys->ResetDialogState();
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
		const FString TimerKey = TEXT("local");
		TestTrue(TEXT("Jump to h9_report for 89s reload test"), QuestSys->JumpToQuest(TEXT("h9_report"), TimerKey, false));
		TestTrue(TEXT("Complete h9_walk_outpost (89s reload)"), QuestSys->CompleteCurrentObjectiveForPlayer(TimerKey));
		TestTrue(TEXT("Complete h9_report_foreman (89s reload)"), QuestSys->CompleteCurrentObjectiveForPlayer(TimerKey));
		for (int32 i = 0; i < 356; ++i) { QuestSys->Tick(0.25f); } // 89.0s elapsed without DialogSys tick
		TestFalse(TEXT("Not ended at 89s before save"), QuestSys->HasPlayerReachedEnding(TimerKey));
		TestTrue(TEXT("Save while ending is pending at 89s"), QuestSys->SavePlayerProgressToSaveSubsystem(TimerKey));

		QuestSys->ResetAllProgress();
		DialogSys->ResetDialogState();
		TestTrue(TEXT("Reload pending ending save"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("LoadPlayerProgressFromSaveSubsystem restores pending ending"), QuestSys->LoadPlayerProgressFromSaveSubsystem(TimerKey, false));
		TestTrue(TEXT("Ending still pending after reload"), QuestSys->HasPlayerPendingEnding(TimerKey));
		// Even after 10s (would be 99s if wait time had been saved!), ending MUST NOT trigger prematurely.
		for (int32 i = 0; i < 40; ++i) { QuestSys->Tick(0.25f); }
		TestFalse(TEXT("Reloading at 89s does NOT fire ending immediately (wait time is not saved)"), QuestSys->HasPlayerReachedEnding(TimerKey));
		FOutpostDialogActiveSubtitle RestartedSub;
		TestTrue(TEXT("Closing dialog restarted cleanly after reload"), DialogSys->GetCurrentSubtitleForPlayer(TimerKey, RestartedSub));
		// Finishing the restarted closing dialog cleanly activates the ending via H9-14!
		DialogSys->SkipToNextChoiceOrEndForPlayer(TimerKey);
		TestTrue(TEXT("Restarted closing dialog reaches H9-14 and activates ending"), QuestSys->HasPlayerReachedEnding(TimerKey));

		// 5d (Finding 4): Per-player bEndingSeen persists across Main Menu toggle AND Save/Reload (ending never re-opens!).
		QuestSys->MarkEndingSeenForPlayer(TimerKey);
		TestTrue(TEXT("bEndingSeen set for player"), QuestSys->HasPlayerSeenEnding(TimerKey));
		MenuSys->OpenMainMenu();
		WorldWrapper.TickTestWorld(0.1f);
		FOutpostReplicatedQuestSummary MenuEndSum;
		TestTrue(TEXT("Summary readable in Main Menu"), QuestSys->GetPlayerSummary(TimerKey, MenuEndSum));
		TestTrue(TEXT("Main Menu does NOT clear bCampaignEnded (prevents HUD from resetting seen flag)"), MenuEndSum.bCampaignEnded);
		TestTrue(TEXT("Main Menu preserves bEndingSeen"), MenuEndSum.bEndingSeen);
		TestFalse(TEXT("bShouldShowEnding is false once seen"), MenuEndSum.bShouldShowEnding);
		MenuSys->CloseMenu();
		WorldWrapper.TickTestWorld(0.1f);
		TestTrue(TEXT("Save seen ending state"), QuestSys->SavePlayerProgressToSaveSubsystem(TimerKey));

		QuestSys->ResetAllProgress();
		TestTrue(TEXT("Reload seen ending save"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Restore seen ending from save"), QuestSys->LoadPlayerProgressFromSaveSubsystem(TimerKey, false));
		FOutpostReplicatedQuestSummary ReloadedEndSum;
		TestTrue(TEXT("Summary readable after reload"), QuestSys->GetPlayerSummary(TimerKey, ReloadedEndSum));
		TestTrue(TEXT("Campaign still marked ended after reload"), ReloadedEndSum.bCampaignEnded);
		TestTrue(TEXT("bEndingSeen preserved after reload"), ReloadedEndSum.bEndingSeen);
		TestFalse(TEXT("Ending does NOT re-trigger after reload"), ReloadedEndSum.bShouldShowEnding);
		TestFalse(TEXT("Global ReplicatedEnding.bEnded stays false when already seen"), QuestSys->GetEndingState().bEnded);
	}

	// 5e (Finding 2): ImportPlayerQuestSave restores ONLY its own player's ending and NEVER ends a party teammate's campaign!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	QuestSys->RegisterOrRestorePlayer(TEXT("CoopHost"), 1);
	QuestSys->RegisterOrRestorePlayer(TEXT("CoopMate"), 1);
	TestTrue(TEXT("Jump CoopHost to h9_report"), QuestSys->JumpToQuest(TEXT("h9_report"), TEXT("CoopHost"), false));
	QuestSys->RegisterOrRestorePlayer(TEXT("CoopMate"), 1);
	QuestSys->SetPlayerParty(TEXT("CoopHost"), 1);
	QuestSys->SetPlayerParty(TEXT("CoopMate"), 1);
	TestTrue(TEXT("Complete H9 objectives for CoopHost"), QuestSys->CompleteCurrentObjectiveForPlayer(TEXT("CoopHost")));
	TestTrue(TEXT("Complete H9 talk for CoopHost"), QuestSys->CompleteCurrentObjectiveForPlayer(TEXT("CoopHost")));
	DialogSys->SkipToNextChoiceOrEndForPlayer(TEXT("CoopHost"));
	TestTrue(TEXT("CoopHost reached ending via H9-14"), QuestSys->HasPlayerReachedEnding(TEXT("CoopHost")));
	TestFalse(TEXT("CoopMate did NOT reach ending"), QuestSys->HasPlayerReachedEnding(TEXT("CoopMate")));
	FOutpostPlayerQuestSaveData HostSave;
	TestTrue(TEXT("Export CoopHost save"), QuestSys->ExportPlayerQuestSave(TEXT("CoopHost"), HostSave));
	TestTrue(TEXT("Import CoopHost save with bReapplyWorldState=true"), QuestSys->ImportPlayerQuestSave(HostSave, true));
	TestTrue(TEXT("CoopHost ending restored"), QuestSys->HasPlayerReachedEnding(TEXT("CoopHost")));
	TestFalse(TEXT("Importing CoopHost save MUST NOT end CoopMate's game"), QuestSys->HasPlayerReachedEnding(TEXT("CoopMate")));

	// 5f (Finding 6): Quest item grant without character/inventory is queued (NOT falsely marked granted), delivered later exactly ONCE!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString DeferredKey = TEXT("DeferredGrantTester");
	QuestSys->RegisterOrRestorePlayer(DeferredKey, 0);
	// Advance H1 through h1_take_rifle while NO pawn/inventory exists for DeferredKey.
	TestTrue(TEXT("Complete h1_first_enemy without pawn"), QuestSys->CompleteCurrentObjectiveForPlayer(DeferredKey));
	TestTrue(TEXT("Complete h1_find_squad without pawn"), QuestSys->CompleteCurrentObjectiveForPlayer(DeferredKey));
	TestTrue(TEXT("Complete h1_take_rifle without pawn -> queues pending grant"), QuestSys->CompleteCurrentObjectiveForPlayer(DeferredKey));
	const FName RifleGrantKey(TEXT("h1_impact:h1_take_rifle:karabiner"));
	TestFalse(TEXT("Without inventory, karabiner is NOT falsely marked granted"), QuestSys->HasGrantedItemKey(DeferredKey, RifleGrantKey));
	TestEqual(TEXT("Missing inventory queued exactly 1 pending grant"), QuestSys->GetPendingItemGrantCount(DeferredKey), 1);

	// Now spawn pawn + PlayerState inventory for DeferredKey and tick -> delivered EXACTLY ONCE!
	FActorSpawnParameters DefParams;
	DefParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* DefChar = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, DefParams);
	AOutpostPlayerState* DefPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, DefParams);
	if (TestNotNull(TEXT("Deferred pawn spawned"), DefChar) && TestNotNull(TEXT("Deferred PlayerState spawned"), DefPS))
	{
		UOutpostInventoryComponent* DefInv = DefPS->GetInventory();
		if (TestNotNull(TEXT("Deferred inventory exists"), DefInv))
		{
			DefInv->InitializeLoadout(DeferredKey, false);
			DefChar->SetPlayerState(DefPS);
			QuestSys->Tick(0.1f);
			QuestSys->Tick(0.1f); // Second tick MUST NOT duplicate!
			TestEqual(TEXT("Pending grant cleared once inventory became available"), QuestSys->GetPendingItemGrantCount(DeferredKey), 0);
			TestTrue(TEXT("Karabiner now marked granted"), QuestSys->HasGrantedItemKey(DeferredKey, RifleGrantKey));
			int32 CarbineCount = 0;
			if (const FOutpostItemInstance* Main = DefInv->ResolveMainWeaponForSet(0); Main && Main->DefId == FName(TEXT("karabiner")))
			{
				CarbineCount++;
			}
			for (const FOutpostItemInstance& B : DefInv->GetBagItems())
			{
				if (B.DefId == FName(TEXT("karabiner"))) { CarbineCount++; }
			}
			TestEqual(TEXT("Deferred karabiner granted and equipped EXACTLY ONCE (zero duplicates)"), CarbineCount, 1);
			DefChar->SetPlayerState(nullptr);
		}
		DefPS->Destroy();
		DefChar->Destroy();
	}

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestCoopIdentityWaveAndPersonalDialogTest,
	"Outpost.Quest.CoopIdentityWaveAndPersonalDialog",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestCoopIdentityWaveAndPersonalDialogTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for Co-op review B tests"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("DialogSys"), DialogSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Finding 7: OwnerPlayerId replicates (COND_OwnerOnly) so client mirror resolves its own identity & summary (no foreign fallback).
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerState* ServerPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostPlayerState* ClientPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("ServerPS"), ServerPS) && TestNotNull(TEXT("ClientPS"), ClientPS))
	{
		const FString AuthHash = TEXT("fedcba9876543210fedcba9876543210fedcba98");
		UOutpostInventoryComponent* ServerInv = ServerPS->GetInventory();
		UOutpostInventoryComponent* ClientInv = ClientPS->GetInventory();
		if (TestNotNull(TEXT("ServerInv"), ServerInv) && TestNotNull(TEXT("ClientInv"), ClientInv))
		{
			ServerInv->InitializeLoadout(AuthHash, false);
			ClientInv->SetSimulateRemoteClientForTests(true, ServerInv);
			ClientInv->SyncClientMirrorFromServerForTests(*ServerInv);
			TestEqual(TEXT("Replicated OwnerPlayerId matches server authenticated hash on client"),
				ClientInv->GetOwnerPlayerId(), AuthHash);
		}
		ClientPS->Destroy();
		ServerPS->Destroy();
	}

	// 2. Finding 8: H7 in co-op does NOT stall when PlayerA takes Patience while PlayerB is still holding the gate!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString KeyA = TEXT("CoopPlayerA");
	const FString KeyB = TEXT("CoopPlayerB");
	TestTrue(TEXT("Jump CoopPlayerA to h7_great_wave"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), KeyA, false));
	QuestSys->RegisterOrRestorePlayer(KeyB, 1);
	QuestSys->SetPlayerParty(KeyA, 1);
	QuestSys->SetPlayerParty(KeyB, 1);

	// Put PlayerB onto h7_great_wave (still on objective 0: h7_hold_gate) while PlayerA advances to h7_take_patience.
	FOutpostPlayerQuestSaveData BaseH7Save;
	TestTrue(TEXT("Export fresh H7 state for PlayerB"), QuestSys->ExportPlayerQuestSave(KeyA, BaseH7Save));
	BaseH7Save.PlayerKey = KeyB;
	TestTrue(TEXT("Import fresh H7 state for PlayerB (still at h7_hold_gate)"), QuestSys->ImportPlayerQuestSave(BaseH7Save, false));

	// PlayerA completes h7_hold_gate so A is now at h7_take_patience while B is STILL at h7_hold_gate.
	TestTrue(TEXT("PlayerA completes h7_hold_gate"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyA));
	FOutpostReplicatedQuestSummary SumA, SumB;
	TestTrue(TEXT("Summary A exists"), QuestSys->GetPlayerSummary(KeyA, SumA));
	TestTrue(TEXT("Summary B exists"), QuestSys->GetPlayerSummary(KeyB, SumB));
	TestEqual(TEXT("PlayerA is at h7_take_patience"), SumA.PrimaryObjectiveId, FName(TEXT("h7_take_patience")));
	TestEqual(TEXT("PlayerB is still at h7_hold_gate"), SumB.PrimaryObjectiveId, FName(TEXT("h7_hold_gate")));

	// PlayerA takes Patience while PlayerB is still holding the gate -> must NOT abort Stage 0/1 or prematurely give B Patience tag!
	TestTrue(TEXT("PlayerA completes h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyA));
	const FGameplayTag PatienceTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Player.Weapon.Patience")), false);
	const FGameplayTagContainer* TagsA = QuestSys->FindPlayerTags(KeyA);
	const FGameplayTagContainer* TagsB = QuestSys->FindPlayerTags(KeyB);
	TestTrue(TEXT("PlayerA received Player.Weapon.Patience"), TagsA && TagsA->HasTag(PatienceTag));
	TestFalse(TEXT("PlayerB (still holding gate) did NOT prematurely receive Patience tag"), TagsB && TagsB->HasTag(PatienceTag));
	TestTrue(TEXT("Wave did NOT abort earlier stage while PlayerB still holds the gate"),
		QuestSys->GetWaveState().bActive && QuestSys->GetWaveState().CurrentStageIndex < 2);

	// Now advance and finish Stage 0 and Stage 1 -> PlayerB finishes h7_hold_gate and wave flows directly into Stage 2!
	for (int32 Guard = 0; Guard < 300 && QuestSys->GetWaveState().bActive && QuestSys->GetWaveState().CurrentStageIndex < 2; ++Guard)
	{
		QuestSys->Tick(0.25f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive())
			{
				It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f);
			}
		}
	}
	TestTrue(TEXT("Wave progressed seamlessly into Stage 2 once gate was held"),
		QuestSys->GetWaveState().bActive && QuestSys->GetWaveState().CurrentStageIndex == 2);
	TestTrue(TEXT("Summary B updated after gate held"), QuestSys->GetPlayerSummary(KeyB, SumB));
	TestEqual(TEXT("PlayerB moved cleanly to h7_take_patience (never stuck at h7_hold_gate)"),
		SumB.PrimaryObjectiveId, FName(TEXT("h7_take_patience")));

	// 3. Finding 9: Personal quest dialog lines replicate to owning player via PlayerSummaries and NEVER leak to other players.
	QuestSys->ResetAllProgress();
	QuestSys->RegisterOrRestorePlayer(TEXT("DialogOwner"), 0);
	QuestSys->RegisterOrRestorePlayer(TEXT("DialogBystander"), 0);
	// Clear auto-started h1_impact intro dialog (H1-01) so this test isolates personal quest line H1-05.
	DialogSys->ResetDialogState();
	DialogSys->TriggerDialogForPlayer(TEXT("DialogOwner"), TEXT("Dialog.H1.Rack"));
	QuestSys->Tick(0.05f);

	const AOutpostQuestState* RepState = AOutpostQuestState::Find(World);
	if (TestNotNull(TEXT("AOutpostQuestState exists"), RepState))
	{
		const FOutpostReplicatedQuestSummary* OwnerSum = RepState->FindPlayerSummary(TEXT("DialogOwner"));
		const FOutpostReplicatedQuestSummary* BystanderSum = RepState->FindPlayerSummary(TEXT("DialogBystander"));
		TestTrue(TEXT("DialogOwner summary carries personal quest line H1-05"),
			OwnerSum && OwnerSum->ActiveDialog.LineId == FName(TEXT("H1-05")) && OwnerSum->ActiveDialog.Serial != 0);
		TestTrue(TEXT("DialogBystander summary does NOT receive DialogOwner's personal quest line"),
			BystanderSum && BystanderSum->ActiveDialog.LineId.IsNone());
		TestTrue(TEXT("Global DialogState does NOT leak personal quest line H1-05"),
			RepState->GetDialogState().LineId != FName(TEXT("H1-05")));
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestK1CoreEventsTest,
	"Outpost.Quest.K1CoreEventsSupplyCratesAndClock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestK1CoreEventsTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for K1 core events"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostQuestK1") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (SaveSys)
	{
		SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}

	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Trigger every K1 core event (repairs, speakers, supply_0..3, plus an arbitrary future event proving zero hardcoded list),
	//    verify delegate receives bInstant=false live, then Save + Fresh Reload -> every event restored with bInstant=true!
	TArray<TPair<FName, bool>> LiveFired;
	FDelegateHandle LiveHandle = QuestSys->OnCoreWorldEvent().AddLambda([&LiveFired](FName EvName, bool bInstant)
	{
		LiveFired.Add({ EvName, bInstant });
	});

	const TArray<FName> ExpectedEvents = {
		FName(TEXT("gun_breech")), FName(TEXT("gun_feed")), FName(TEXT("gun_sight")),
		FName(TEXT("h2b_gun_parts_install")), FName(TEXT("h2b_gun_defend")),
		FName(TEXT("h2b_clock_spring")),
		FName(TEXT("h2b_speaker_north")), FName(TEXT("h2b_speaker_south")), FName(TEXT("h2b_speaker_shrine")),
		FName(TEXT("supply_0")), FName(TEXT("supply_1")), FName(TEXT("supply_2")), FName(TEXT("supply_3")),
		FName(TEXT("breach_0")), FName(TEXT("breach_1")), FName(TEXT("breach_2")), FName(TEXT("breach_3")),
		FName(TEXT("h7_take_patience")), FName(TEXT("h7_hold_south_wall")), FName(TEXT("calder_rifle")), FName(TEXT("h7_bring_calder_rifle")),
		FName(TEXT("broodmother_dead")),
		FName(TEXT("future_group_arbitrary_event"))
	};

	const FString PKey = TEXT("local");
	QuestSys->RegisterOrRestorePlayer(PKey, 0);
	for (FName Ev : ExpectedEvents)
	{
		TestTrue(FString::Printf(TEXT("TriggerCoreWorldEvent('%s') succeeds without blocking"), *Ev.ToString()),
			QuestSys->TriggerCoreWorldEvent(Ev, false));
		TestTrue(FString::Printf(TEXT("HasCoreWorldEvent('%s') is true"), *Ev.ToString()),
			QuestSys->HasCoreWorldEvent(Ev));
	}
	TestEqual(TEXT("All K1 core events fired live with bInstant=false"), LiveFired.Num(), ExpectedEvents.Num());
	for (const TPair<FName, bool>& Entry : LiveFired)
	{
		TestFalse(FString::Printf(TEXT("Live event '%s' fired with bInstant=false"), *Entry.Key.ToString()), Entry.Value);
	}

	// Verify late-joiner state on AOutpostQuestState carries all applied events immediately.
	if (const AOutpostQuestState* RepState = AOutpostQuestState::Find(World))
	{
		for (FName Ev : ExpectedEvents)
		{
			TestTrue(FString::Printf(TEXT("Replicated QuestState holds '%s' for late joiners"), *Ev.ToString()),
				RepState->HasCoreWorldEvent(Ev));
		}
	}

	// Save -> Reset -> Reload and verify every event restores with bInstant=true (no replay animation)!
	if (SaveSys)
	{
		TestTrue(TEXT("Save K1 core events to disk"), QuestSys->SavePlayerProgressToSaveSubsystem(PKey));
		QuestSys->ResetAllProgress();
		for (FName Ev : ExpectedEvents)
		{
			TestFalse(FString::Printf(TEXT("ResetAllProgress cleared '%s'"), *Ev.ToString()), QuestSys->HasCoreWorldEvent(Ev));
		}

		TArray<TPair<FName, bool>> RestoredFired;
		FDelegateHandle RestoreHandle = QuestSys->OnCoreWorldEvent().AddLambda([&RestoredFired](FName EvName, bool bInstant)
		{
			RestoredFired.Add({ EvName, bInstant });
		});
		TestTrue(TEXT("Reload profile from disk"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("LoadPlayerProgressFromSaveSubsystem restores all K1 core events"),
			QuestSys->LoadPlayerProgressFromSaveSubsystem(PKey, false));
		QuestSys->OnCoreWorldEvent().Remove(RestoreHandle);

		for (FName Ev : ExpectedEvents)
		{
			TestTrue(FString::Printf(TEXT("Core event '%s' restored after reload"), *Ev.ToString()), QuestSys->HasCoreWorldEvent(Ev));
			const bool bSawInstant = RestoredFired.ContainsByPredicate([Ev](const TPair<FName, bool>& P) { return P.Key == Ev && P.Value; });
			TestTrue(FString::Printf(TEXT("Core event '%s' restored with bInstant=true"), *Ev.ToString()), bSawInstant);
		}
	}
	QuestSys->OnCoreWorldEvent().Remove(LiveHandle);

	// 2. Verify clock install triggers BOTH up on the western walkway (3627.7, -1200, 5681) AND via ground fallbackCm (3160, -1200, 0).
	auto TestClockInstallAt = [&](const FVector& InstallTestPos, const TCHAR* Label)
	{
		QuestSys->ResetAllProgress();
		TestTrue(TEXT("Jump to h2b_clock"), QuestSys->JumpToQuest(TEXT("h2b_clock"), TEXT("ClockTester"), false));
		// Collect spring first
		TestTrue(TEXT("Collect clock_spring"), QuestSys->NotifyPlayerInteractByKey(TEXT("ClockTester"), FVector(-2100.f, -11300.f, 196.f), NAME_None));
		// Install at test position
		TestTrue(FString::Printf(TEXT("Install clock spring at %s"), Label),
			QuestSys->NotifyPlayerInteractByKey(TEXT("ClockTester"), InstallTestPos, NAME_None));
		TestTrue(FString::Printf(TEXT("h2b_clock completed at %s"), Label), QuestSys->IsQuestCompletedForPlayer(TEXT("ClockTester"), TEXT("h2b_clock")));
		TestTrue(FString::Printf(TEXT("h2b_clock_spring core event fired at %s"), Label), QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_clock_spring"))));
	};
	TestClockInstallAt(FVector(3627.7f, -1200.f, 5681.f), TEXT("upper walkway"));
	const bool bPrevGroundFallback = UOutpostQuestSubsystem::IsGroundFallbackInteractEnabled();
	UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(true);
	TestClockInstallAt(FVector(3160.f, -1200.f, 0.f), TEXT("ground fallbackCm"));
	UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(bPrevGroundFallback);

	// 3. Verify supply crates (supply_0..3): 1st interact opens lid ONLY (no claim), 2nd grants contents once per player,
	//    2nd player also gets one claim on the open crate, repeat claim rejected.
	QuestSys->ResetAllProgress();
	QuestSys->RegisterOrRestorePlayer(TEXT("CratePlayerA"), 0);
	QuestSys->RegisterOrRestorePlayer(TEXT("CratePlayerB"), 0);
	const FVector Supply0Pos(-3700.f, -6533.3f, 53.5f);
	TestFalse(TEXT("supply_0 starts closed"), QuestSys->IsSupplyCrateOpen(FName(TEXT("supply_0"))));
	TestTrue(TEXT("1st E opens supply_0 lid"), QuestSys->NotifyPlayerInteractByKey(TEXT("CratePlayerA"), Supply0Pos, NAME_None));
	TestTrue(TEXT("supply_0 lid is now open"), QuestSys->IsSupplyCrateOpen(FName(TEXT("supply_0"))));
	TestFalse(TEXT("Opening lid does NOT grant contents yet"), QuestSys->HasPlayerClaimedSupplyCrate(TEXT("CratePlayerA"), FName(TEXT("supply_0"))));
	TestTrue(TEXT("2nd E grants supply_0 contents to PlayerA"), QuestSys->NotifyPlayerInteractByKey(TEXT("CratePlayerA"), Supply0Pos, NAME_None));
	TestTrue(TEXT("PlayerA marked as having claimed supply_0"), QuestSys->HasPlayerClaimedSupplyCrate(TEXT("CratePlayerA"), FName(TEXT("supply_0"))));
	TestTrue(TEXT("supply_0_Munition core event fired"), QuestSys->HasCoreWorldEvent(FName(TEXT("supply_0_Munition"))));
	TestTrue(TEXT("supply_0_Verband core event fired"), QuestSys->HasCoreWorldEvent(FName(TEXT("supply_0_Verband"))));
	TestFalse(TEXT("3rd E by PlayerA rejected (counts once per player)"), QuestSys->NotifyPlayerInteractByKey(TEXT("CratePlayerA"), Supply0Pos, NAME_None));
	TestTrue(TEXT("PlayerB gets their own one-time claim from already-open supply_0"),
		QuestSys->NotifyPlayerInteractByKey(TEXT("CratePlayerB"), Supply0Pos, NAME_None));
	TestFalse(TEXT("PlayerB repeat claim rejected"), QuestSys->NotifyPlayerInteractByKey(TEXT("CratePlayerB"), Supply0Pos, NAME_None));

	// 4. Verify all 6 repair permutations of H2b complete cleanly and fire all 9 repair core events.
	const TArray<TArray<FName>> Permutations = {
		{ FName(TEXT("h2b_east_gun")), FName(TEXT("h2b_clock")), FName(TEXT("h2b_speakers")) },
		{ FName(TEXT("h2b_east_gun")), FName(TEXT("h2b_speakers")), FName(TEXT("h2b_clock")) },
		{ FName(TEXT("h2b_clock")), FName(TEXT("h2b_east_gun")), FName(TEXT("h2b_speakers")) },
		{ FName(TEXT("h2b_clock")), FName(TEXT("h2b_speakers")), FName(TEXT("h2b_east_gun")) },
		{ FName(TEXT("h2b_speakers")), FName(TEXT("h2b_east_gun")), FName(TEXT("h2b_clock")) },
		{ FName(TEXT("h2b_speakers")), FName(TEXT("h2b_clock")), FName(TEXT("h2b_east_gun")) },
	};
	for (int32 p = 0; p < Permutations.Num(); ++p)
	{
		QuestSys->ResetAllProgress();
		const FString PermKey = FString::Printf(TEXT("PermRunner_%d"), p);
		TestTrue(TEXT("Jump to h2b_east_gun to unlock all 3 parallel H2b quests"), QuestSys->JumpToQuest(TEXT("h2b_east_gun"), PermKey, false));
		for (FName QId : Permutations[p])
		{
			if (QId == FName(TEXT("h2b_east_gun")))
			{
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(-2300.f, -4400.f, 0.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(2300.f, -3300.f, 0.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(5500.f, -3700.f, 0.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(6100.f, -700.f, 120.f), NAME_None);
				QuestSys->CompleteCurrentObjectiveForPlayer(PermKey); // h2b_gun_defend
			}
			else if (QId == FName(TEXT("h2b_clock")))
			{
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(-2100.f, -11300.f, 196.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(3627.7f, -1200.f, 5681.f), NAME_None);
			}
			else if (QId == FName(TEXT("h2b_speakers")))
			{
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(-4600.f, -8700.f, 200.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(1400.f, 1400.f, 200.f), NAME_None);
				QuestSys->NotifyPlayerInteractByKey(PermKey, FVector(-700.f, 6500.f, 200.f), NAME_None);
			}
			TestTrue(FString::Printf(TEXT("Permutation %d completed '%s'"), p, *QId.ToString()),
				QuestSys->IsQuestCompletedForPlayer(PermKey, QId));
		}
		TestTrue(FString::Printf(TEXT("Permutation %d unlocked h7_great_wave"), p),
			QuestSys->IsQuestActiveForPlayer(PermKey, FName(TEXT("h7_great_wave"))));
		TestTrue(TEXT("All 9 H2b repair core events active"),
			QuestSys->HasCoreWorldEvent(FName(TEXT("gun_breech")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("gun_feed")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("gun_sight")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_gun_parts_install")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_gun_defend")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_clock_spring")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_speaker_north")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_speaker_south")))
			&& QuestSys->HasCoreWorldEvent(FName(TEXT("h2b_speaker_shrine"))));
	}

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDialogI6FlowGesturesAndHorizonTest,
	"Outpost.Dialog.I6ConversationAutoSkipGesturesAndHorizon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostDialogI6FlowGesturesAndHorizonTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for Auftrag I6"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("DialogSys"), DialogSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. I6a SafeConversation: Auto (0.5s post-line ring), Log pause, Skip stops at H2-14 gesture choice with summary & log,
	//    selecting Nod or Shake your head logs Spare's silent gesture and advances cleanly to H2-15 without altering story outcome.
	const FString PKey = TEXT("I6Tester");
	QuestSys->RegisterOrRestorePlayer(PKey, 0);
	DialogSys->ResetDialogState();

	TArray<FName> RecordedGestures;
	FDelegateHandle GestureHandle = DialogSys->OnPlayerDialogGesture().AddLambda(
		[&RecordedGestures](const FString&, FName, FName, FName GestureAnim)
		{
			RecordedGestures.Add(GestureAnim);
		});

	const int32 QueuedH2 = DialogSys->TriggerDialogForPlayer(PKey, TEXT("Dialog.H2.LastDoor"));
	TestEqual(TEXT("Dialog.H2.LastDoor queued all 9 lines (H2-08..H2-16)"), QueuedH2, 9);
	TestTrue(TEXT("H2.LastDoor marks player in SafeConversation"), DialogSys->IsPlayerInSafeConversation(PKey));

	FOutpostDialogConversationSnapshot Snap;
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestTrue(TEXT("Auto defaults ON"), Snap.bAutoAdvance);
	TestTrue(TEXT("Active line starts at H2-08"), Snap.ActiveLine.LineId == FName(TEXT("H2-08")));

	// Verify Log open freezes timers cleanly.
	const float RemBeforeLog = Snap.ActiveLine.RemainingSeconds;
	DialogSys->SetConversationLogOpenForPlayer(PKey, true);
	DialogSys->Tick(1.5f);
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestTrue(TEXT("Log open pauses conversation timer"), FMath::IsNearlyEqual(Snap.ActiveLine.RemainingSeconds, RemBeforeLog, 0.01f));
	DialogSys->SetConversationLogOpenForPlayer(PKey, false);

	// Let H2-08 finish speaking -> enters 0.5s Auto post-line ring before advancing to H2-09.
	DialogSys->Tick(Snap.ActiveLine.RemainingSeconds + 0.01f);
	DialogSys->Tick(0.25f);
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestEqual(TEXT("Still on H2-08 during 0.5s Auto pause ring"), Snap.ActiveLine.LineId, FName(TEXT("H2-08")));
	TestTrue(TEXT("AutoRingProgress advances in (0,1)"), Snap.AutoRingProgress > 0.1f && Snap.AutoRingProgress < 0.95f);
	DialogSys->Tick(0.30f);
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestEqual(TEXT("Advanced to H2-09 after 0.5s Auto pause"), Snap.ActiveLine.LineId, FName(TEXT("H2-09")));

	// Skip (X) jumps directly to H2-14 (the gesture choice), logs skipped lines, and returns 1-sentence summary.
	FString SkipSumEn, SkipSumDe;
	TestTrue(TEXT("SkipToNextChoiceOrEnd jumps to H2-14"), DialogSys->SkipToNextChoiceOrEndForPlayer(PKey, &SkipSumEn, &SkipSumDe));
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestEqual(TEXT("Skip stopped cleanly at H2-14 gesture choice"), Snap.ActiveLine.LineId, FName(TEXT("H2-14")));
	TestTrue(TEXT("Waiting for player gesture at H2-14"), Snap.bWaitingForChoice);
	TestEqual(TEXT("H2-14 offers exact 2 silent gestures (Nod / Shake your head)"), Snap.Choices.Num(), 2);
	TestFalse(TEXT("Skip produced English 1-sentence summary"), SkipSumEn.IsEmpty());
	TestFalse(TEXT("Skip produced German 1-sentence summary"), SkipSumDe.IsEmpty());

	// Even ticking further while Auto is ON MUST stay paused at H2-14 until Spare chooses a gesture!
	DialogSys->Tick(5.0f);
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestEqual(TEXT("Auto stays paused at H2-14 gesture choice"), Snap.ActiveLine.LineId, FName(TEXT("H2-14")));

	// Select gesture 0 ("Nod") -> fires OnPlayerDialogGesture, logs Spare's silent gesture, and advances to H2-15!
	TestTrue(TEXT("Select Nod gesture at H2-14"), DialogSys->SelectDialogChoiceForPlayer(PKey, 0));
	TestEqual(TEXT("Gesture delegate recorded 'nod'"), RecordedGestures.Num(), 1);
	TestTrue(TEXT("Gesture anim is 'nod'"), RecordedGestures.Num() == 1 && RecordedGestures[0] == FName(TEXT("nod")));
	DialogSys->GetConversationSnapshotForPlayer(PKey, Snap);
	TestEqual(TEXT("After Nod, dialogue continues to H2-15"), Snap.ActiveLine.LineId, FName(TEXT("H2-15")));
	const bool bLoggedSpareGesture = Snap.LogEntries.ContainsByPredicate([](const FOutpostDialogLogEntry& E)
	{
		return E.bIsPlayerGesture && E.Speaker == TEXT("Spare") && E.GestureAnim == FName(TEXT("nod"));
	});
	TestTrue(TEXT("Conversation log records Spare's silent gesture"), bLoggedSpareGesture);
	// Cleanly end remaining lines (H2-15, H2-16)
	DialogSys->EndConversationCleanlyForPlayer(PKey, FName(TEXT("test_cleanup")));
	TestFalse(TEXT("Conversation ended cleanly with no hang"), DialogSys->IsPlayerInSafeConversation(PKey));

	// Verify Nest lines (H8) stay SubtitleOnly (never SafeConversation).
	DialogSys->TriggerDialogForPlayer(PKey, TEXT("Dialog.H8.Shaft"));
	TestFalse(TEXT("Nest dialog H8 stays SubtitleOnly (not SafeConversation)"), DialogSys->IsPlayerInSafeConversation(PKey));
	DialogSys->EndConversationCleanlyForPlayer(PKey, FName(TEXT("test_cleanup")));

	// 2. I6c Ending Horizon Beacons (LISTENING): after H9-11 and BEFORE H9-12, trigger h9_forbearance, h9_deep_kindness,
	//    h9_safe_arrival (with ringOffsets [0, 0.38, 0.76]) in exact order!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString ListenKey = TEXT("HorizonListener");
	TestTrue(TEXT("Jump to h9_report for horizon listening test"), QuestSys->JumpToQuest(TEXT("h9_report"), ListenKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost"), QuestSys->CompleteCurrentObjectiveForPlayer(ListenKey));

	TArray<FName> SwitchOrder;
	TArray<float> CapturedRings;
	FDelegateHandle SwHandle = DialogSys->OnHorizonBeaconSwitch().AddLambda(
		[&SwitchOrder, &CapturedRings](FName SwName, int32, const TArray<float>& Rings)
		{
			SwitchOrder.Add(SwName);
			if (!Rings.IsEmpty()) { CapturedRings = Rings; }
		});

	TestTrue(TEXT("Complete h9_report_foreman (starts H9.RoofEnding)"), QuestSys->CompleteCurrentObjectiveForPlayer(ListenKey));
	TestTrue(TEXT("H9 ending is pending waiting for H9-14"), QuestSys->HasPlayerPendingEnding(ListenKey));

	// Advance H9-03..H9-11 naturally (fast-forward ticks with Auto ON) until H9-11 finishes and enters the 2.6s horizon beat.
	bool bSawAllThreeBeforeH912 = false;
	for (int32 Guard = 0; Guard < 600 && !QuestSys->HasPlayerReachedEnding(ListenKey); ++Guard)
	{
		DialogSys->Tick(0.25f);
		QuestSys->Tick(0.25f);
		if (SwitchOrder.Num() == 3 && !DialogSys->HasLineFinishedForPlayer(ListenKey, FName(TEXT("H9-12"))))
		{
			FOutpostDialogConversationSnapshot BeatSnap;
			DialogSys->GetConversationSnapshotForPlayer(ListenKey, BeatSnap);
			if (BeatSnap.bInPostFinishBeat || BeatSnap.ActiveLine.LineId != FName(TEXT("H9-12")))
			{
				bSawAllThreeBeforeH912 = true;
			}
		}
	}
	TestEqual(TEXT("Exact 3 horizon switches fired while listening"), SwitchOrder.Num(), 3);
	if (SwitchOrder.Num() == 3)
	{
		TestEqual(TEXT("1st horizon switch is h9_forbearance"), SwitchOrder[0], FName(TEXT("h9_forbearance")));
		TestEqual(TEXT("2nd horizon switch is h9_deep_kindness"), SwitchOrder[1], FName(TEXT("h9_deep_kindness")));
		TestEqual(TEXT("3rd horizon switch is h9_safe_arrival"), SwitchOrder[2], FName(TEXT("h9_safe_arrival")));
	}
	TestTrue(TEXT("All 3 horizon beacons lit BEFORE H9-12 began"), bSawAllThreeBeforeH912);
	TestEqual(TEXT("h9_safe_arrival carries 3 approach ring offsets"), CapturedRings.Num(), 3);
	if (CapturedRings.Num() == 3)
	{
		TestTrue(TEXT("Approach ring offsets match 0.0 / 0.38 / 0.76"),
			FMath::IsNearlyEqual(CapturedRings[0], 0.0f, 0.01f)
			&& FMath::IsNearlyEqual(CapturedRings[1], 0.38f, 0.01f)
			&& FMath::IsNearlyEqual(CapturedRings[2], 0.76f, 0.01f));
	}
	TestEqual(TEXT("Replicated EndingHorizonState shows LitCount == 3"), QuestSys->GetEndingHorizonState().LitCount, 3);
	TestTrue(TEXT("Ending activated cleanly after H9-14 while listening"), QuestSys->HasPlayerReachedEnding(ListenKey));

	// 3. I6c Ending Horizon Beacons (WITH SKIP): SkipToNextChoiceOrEnd MUST fire all 3 horizon switches in exact order
	//    AND activate the campaign ending identically to listening!
	SwitchOrder.Reset();
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString SkipKey = TEXT("HorizonSkipper");
	TestTrue(TEXT("Jump to h9_report for horizon skip test"), QuestSys->JumpToQuest(TEXT("h9_report"), SkipKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost (skip test)"), QuestSys->CompleteCurrentObjectiveForPlayer(SkipKey));
	TestTrue(TEXT("Complete h9_report_foreman (skip test)"), QuestSys->CompleteCurrentObjectiveForPlayer(SkipKey));

	FString H9SkipEn, H9SkipDe;
	TestTrue(TEXT("SkipToNextChoiceOrEnd skips H9.RoofEnding cleanly"), DialogSys->SkipToNextChoiceOrEndForPlayer(SkipKey, &H9SkipEn, &H9SkipDe));
	TestEqual(TEXT("Skip fired all 3 horizon switches identically to listening"), SwitchOrder.Num(), 3);
	if (SwitchOrder.Num() == 3)
	{
		TestEqual(TEXT("Skip 1st switch is h9_forbearance"), SwitchOrder[0], FName(TEXT("h9_forbearance")));
		TestEqual(TEXT("Skip 2nd switch is h9_deep_kindness"), SwitchOrder[1], FName(TEXT("h9_deep_kindness")));
		TestEqual(TEXT("Skip 3rd switch is h9_safe_arrival"), SwitchOrder[2], FName(TEXT("h9_safe_arrival")));
	}
	TestEqual(TEXT("Replicated EndingHorizonState shows LitCount == 3 after Skip"), QuestSys->GetEndingHorizonState().LitCount, 3);
	TestTrue(TEXT("Campaign ending activated identically after Skip"), QuestSys->HasPlayerReachedEnding(SkipKey));

	DialogSys->OnHorizonBeaconSwitch().Remove(SwHandle);
	DialogSys->OnPlayerDialogGesture().Remove(GestureHandle);
	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestSoloDeathAndReloadWalkthroughTest,
	"Outpost.Quest.SoloDeathAtEveryStepAndReloadWalkthrough",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestSoloDeathAndReloadWalkthroughTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for solo death+reload walkthrough"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostWalkthrough") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World);
	if (SaveSys)
	{
		SaveSys->SetStorageDirectoryOverrideForTests(TestSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
	}

	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("DialogSys"), DialogSys)
		|| !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("PS"), PS) || !TestNotNull(TEXT("Char"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
		return false;
	}
	const FString Key = TEXT("local");
	if (UOutpostInventoryComponent* Inv = PS->GetInventory())
	{
		Inv->InitializeLoadout(Key, false);
	}
	Char->SetPlayerState(PS);

	// Helper: bring a downed character back up via the real I6b rescue path (boss-wipe auto-revive OR rescue drone + autopilot + 1.5s amber serum).
	auto StandUpViaRealRescue = [&WorldWrapper](AOutpostCharacter* InChar) -> bool
	{
		if (!InChar)
		{
			return false;
		}
		if (!InChar->IsAlive())
		{
			// Allow queued boss-wipe FlushPendingBossResets (fixed entrance revive) to run first.
			for (int32 i = 0; i < 4 && !InChar->IsAlive(); ++i)
			{
				WorldWrapper.TickTestWorld(0.1f);
			}
		}
		if (!InChar->IsAlive())
		{
			InChar->ServerRequestSendDrone();
			WorldWrapper.TickTestWorld(0.05f);
			AOutpostRescueDrone* Drone = InChar->GetRescueRepState().ActiveDrone.Get();
			if (Drone)
			{
				InChar->ServerToggleDroneAutopilot();
				for (int32 i = 0; i < 600 && InChar->IsDowned(); ++i)
				{
					WorldWrapper.TickTestWorld(0.05f);
					if (Drone->IsWithinSerumRange())
					{
						break;
					}
				}
				InChar->ServerSetDroneSerumHold(true);
				for (int32 i = 0; i < 60 && InChar->IsDowned(); ++i)
				{
					WorldWrapper.TickTestWorld(0.05f);
				}
				InChar->ServerSetDroneSerumHold(false);
			}
		}
		// Tick out the 3-second revive spawn protection so subsequent tests can deal real lethal damage.
		for (int32 i = 0; i < 75 && InChar->IsSpawnProtected(); ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		return InChar->IsAlive();
	};

	// Helper: genuinely fight through Great Wave Stage 0 + Stage 1 until h7_hold_gate completes naturally and Patience pause starts.
	auto CompleteH7HoldGateGenuinely = [World, QuestSys, Char]() -> int32
	{
		int32 WaveKills = 0;
		for (int32 Guard = 0; Guard < 600 && !QuestSys->GetWaveState().bWaitingForResume; ++Guard)
		{
			QuestSys->Tick(0.25f);
			for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
			{
				AOutpostEnemy* E = *It;
				if (E && E->IsAlive() && !E->GetQuestEnemyTag().IsNone())
				{
					E->RecordDamageContributor(Char);
					E->ApplyHit(0, E->GetMaxHealth() + 500.f, FVector::ForwardVector, 10.f);
					if (!E->IsAlive())
					{
						WaveKills++;
					}
				}
			}
		}
		return WaveKills;
	};

	// 1. Review 28441c8 Finding 4: For EVERY quest in H1..H9, verify safe respawn checkpoint, perform a REAL death +
	//    real I6b stand-up, then save, reset, reload from disk and verify quest progress survives intact!
	for (const FOutpostQuestDef& QDef : QuestData->Quests())
	{
		DialogSys->ResetDialogState();
		TestTrue(FString::Printf(TEXT("Jump to %s for death+standup+reload check"), *QDef.Id.ToString()),
			QuestSys->JumpToQuest(QDef.Id, Key, false));
		FTransform SafeTf;
		TestTrue(FString::Printf(TEXT("ResolveSafeRespawnTransform succeeds for %s"), *QDef.Id.ToString()),
			QuestSys->ResolveSafeRespawnTransform(Key, SafeTf));
		TestFalse(FString::Printf(TEXT("Safe respawn for %s is finite"), *QDef.Id.ToString()), SafeTf.GetLocation().ContainsNaN());

		Char->SetConversationProtected(false);
		Char->SetActorLocation(SafeTf.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 i = 0; i < 75 && Char->IsSpawnProtected(); ++i)
		{
			WorldWrapper.TickTestWorld(0.05f);
		}
		Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
		TestFalse(FString::Printf(TEXT("Real death downs player during %s"), *QDef.Id.ToString()), Char->IsAlive());
		TestTrue(FString::Printf(TEXT("Real rescue stand-up revives player during %s"), *QDef.Id.ToString()),
			StandUpViaRealRescue(Char));
		TestTrue(FString::Printf(TEXT("Quest %s remains active after real death and stand-up"), *QDef.Id.ToString()),
			QuestSys->IsQuestActiveForPlayer(Key, QDef.Id));

		if (SaveSys)
		{
			SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
			TestTrue(FString::Printf(TEXT("Save progress after death+standup in %s"), *QDef.Id.ToString()),
				QuestSys->SavePlayerProgressToSaveSubsystem(Key));
			QuestSys->ResetAllProgress();
			DialogSys->ResetDialogState();
			TestTrue(FString::Printf(TEXT("Load profile from disk for %s"), *QDef.Id.ToString()),
				SaveSys->LoadProfile(EOutpostProfileMode::Offline));
			TestTrue(FString::Printf(TEXT("Restore quest progress after reload in %s"), *QDef.Id.ToString()),
				QuestSys->LoadPlayerProgressFromSaveSubsystem(Key, false));
			TestTrue(FString::Printf(TEXT("Quest %s still active after save+reload"), *QDef.Id.ToString()),
				QuestSys->IsQuestActiveForPlayer(Key, QDef.Id));
		}
	}

	// 2. Paper walkthrough Fix P1: Dying during H7 Patience pause (h7_take_patience) MUST NOT revert wave back to Stage 0!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	Char->SetConversationProtected(false);
	Char->SetActorLocation(FVector(-3800.f, -4500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Jump to h7_great_wave"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), Key, false));
	// Genuinely complete Stage 0 + Stage 1 of the Great Wave (no CompleteCurrentObjective shortcut!).
	const int32 WalkthroughWaveKills = CompleteH7HoldGateGenuinely();
	TestTrue(TEXT("Defeated real wave enemies to reach Patience pause"), WalkthroughWaveKills > 0);
	if (SaveSys)
	{
		TestTrue(TEXT("Save at h7_take_patience"), QuestSys->SavePlayerProgressToSaveSubsystem(Key));
		QuestSys->ResetAllProgress();
		TestTrue(TEXT("Reload h7_take_patience"), SaveSys->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Restore h7_take_patience with paused wave"), QuestSys->LoadPlayerProgressFromSaveSubsystem(Key, false));
	}
	TestTrue(TEXT("Wave is paused waiting for Patience"), QuestSys->GetWaveState().bActive && QuestSys->GetWaveState().bWaitingForResume);
	Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("Player is downed during Patience pause"), Char->IsAlive());
	QuestSys->Tick(0.25f);
	TestFalse(TEXT("Dying during Patience pause does NOT fail wave back to Stage 0"), QuestSys->GetWaveState().bFailed);
	TestTrue(TEXT("Wave stays cleanly paused waiting for Patience after death"), QuestSys->GetWaveState().bWaitingForResume);

	// 3. Paper walkthrough Fix P4: Leaving the game while downed saves the safe respawn checkpoint (never a lethal spot).
	if (SaveSys)
	{
		Char->SetActorLocation(FVector(-2200.f, 1800.f, -2600.f), false, nullptr, ETeleportType::TeleportPhysics);
		SaveSys->SaveActiveProfile(true);
		const FOutpostWorldPlaceSave& SavedPlace = SaveSys->GetWorldPlace();
		TestTrue(TEXT("Downed quit saved valid safe world place"), SavedPlace.bHasSavedPosition);
		TestTrue(TEXT("Downed quit saved H7 shrine checkpoint (Z >= 0), NOT cave Z=-2600"), SavedPlace.PositionCm.Z >= 0.f);
	}
	// Stand back up via real rescue drone before proceeding to H8.
	Char->SetActorLocation(FVector(1400.f, 1400.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Player stood back up alive via rescue drone"), StandUpViaRealRescue(Char));

	// 4. Paper walkthrough Fix P3: Solo death during Brood Mother resets boss cleanly without losing quest progress!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave (spawns Brood Mother)"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	Char->SetActorLocation(FVector(-2600.f, 1800.f, -2550.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.25f);

	AOutpostEnemy* BroodBefore = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			BroodBefore = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Brood Mother spawned in cave"), BroodBefore))
	{
		// Wound Brood Mother below 70% to fire first health trigger, then kill solo player.
		BroodBefore->ApplyHit(0, BroodBefore->GetMaxHealth() * 0.40f, FVector::ForwardVector, 10.f);
		QuestSys->Tick(0.1f);
		Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
		TestFalse(TEXT("Solo player downed during Brood Mother"), Char->IsAlive());
		QuestSys->Tick(0.25f);

		// Wounded boss should have been cleaned up for a fresh retry, while h8_kill_brood_mother stays active!
		int32 LivingBroodsAfterWipe = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
			{
				LivingBroodsAfterWipe++;
			}
		}
		TestEqual(TEXT("Wounded Brood Mother reset after solo wipe"), LivingBroodsAfterWipe, 0);
		TestTrue(TEXT("Quest progress preserved (h8_down_into_nest still active, prior steps not lost)"),
			QuestSys->IsQuestActiveForPlayer(Key, FName(TEXT("h8_down_into_nest"))));
	}
	for (int32 i = 0; i < 20 && !Char->IsAlive(); ++i)
	{
		WorldWrapper.TickTestWorld(0.1f);
	}
	// Review 28441c8 Finding 4: Verify Brood Mother wipe stands player up at fixed Brood Mother entrance (-4650, 1800, -2504), NOT Z > -600!
	TestTrue(TEXT("Solo player respawned alive at fixed Brood Mother entrance (Z ~ -2504)"),
		Char->IsAlive()
		&& FMath::IsNearlyEqual(Char->GetActorLocation().Z, -2504.f, 80.f)
		&& FVector::Dist2D(Char->GetActorLocation(), FVector(-4650.f, 1800.f, -2504.f)) < 300.f);

	// 5. Paper walkthrough Fix P5: Walking > 12 m away during H2-14 SafeConversation cleanly ends it so later dialogs never hang!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	QuestSys->RegisterOrRestorePlayer(Key, 0);
	Char->SetActorLocation(FVector(-6260.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	DialogSys->TriggerDialogForPlayer(Key, TEXT("Dialog.H2.LastDoor"));
	DialogSys->SkipToNextChoiceOrEndForPlayer(Key); // Stops at H2-14 waiting for choice
	TestTrue(TEXT("Player in SafeConversation waiting at H2-14"), DialogSys->IsPlayerInSafeConversation(Key));
	// Walk 25 m away -> Tick must cleanly abort SafeConversation without hanging!
	Char->SetActorLocation(FVector(-3760.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.1f);
	TestFalse(TEXT("Walking > 12 m away cleanly ended H2-14 SafeConversation"), DialogSys->IsPlayerInSafeConversation(Key));

	// Also verify a new distinct dialog trigger cleanly supersedes a stuck choice instead of blocking H9-14!
	Char->SetActorLocation(FVector(-6260.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	DialogSys->TriggerDialogForPlayer(Key, TEXT("Dialog.H2.LastDoor"));
	DialogSys->SkipToNextChoiceOrEndForPlayer(Key);
	DialogSys->TriggerDialogForPlayer(Key, TEXT("Dialog.H9.RoofEnding"));
	FOutpostDialogConversationSnapshot H9Snap;
	DialogSys->GetConversationSnapshotForPlayer(Key, H9Snap);
	TestEqual(TEXT("New H9.RoofEnding immediately superseded paused H2-14 choice"), H9Snap.ActiveLine.LineId, FName(TEXT("H9-03")));

	Char->SetPlayerState(nullptr);
	Char->Destroy();
	PS->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReviewRound4Findings1To3Test,
	"Outpost.Quest.ReviewRound4Findings1To3",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReviewRound4Findings1To3Test::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for Review a736475 Findings 1-3"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// Ensure graybox mode is active so main weapon reserve matches real world rules (8 * Mag: Patience 75/600).
	if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
	{
		GS->SetUseGraybox(true);
	}

	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -4500.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("PlayerState"), PS) || !TestNotNull(TEXT("Character"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Char->SetPlayerState(PS);
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
	if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char))
	{
		Inv->InitializeLoadout(Key, false);
	}
	QuestSys->RegisterOrRestorePlayer(Key, 0);

	// --- Finding 1a: Dying during H7 Patience pause preserves bWaitingForResume and does NOT revert to Stage 0 ---
	// Review 28441c8 Finding 4: Genuinely clear Great Wave Stage 0 + Stage 1 (no CompleteCurrentObjective shortcut!).
	TestTrue(TEXT("Jump to h7_great_wave"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), Key, false));
	int32 GenuineWaveKills = 0;
	for (int32 Guard = 0; Guard < 600 && !QuestSys->GetWaveState().bWaitingForResume; ++Guard)
	{
		QuestSys->Tick(0.25f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			AOutpostEnemy* E = *It;
			if (E && E->IsAlive() && !E->GetQuestEnemyTag().IsNone())
			{
				E->RecordDamageContributor(Char);
				E->ApplyHit(0, E->GetMaxHealth() + 500.f, FVector::ForwardVector, 10.f);
				if (!E->IsAlive())
				{
					GenuineWaveKills++;
				}
			}
		}
	}
	TestTrue(TEXT("Genuine Great Wave defense defeated wave enemies (> 0)"), GenuineWaveKills > 0);
	const int32 PauseStageBeforeDeath = QuestSys->GetWaveState().CurrentStageIndex;
	TestTrue(TEXT("Wave is paused waiting for Patience"), QuestSys->GetWaveState().bActive && QuestSys->GetWaveState().bWaitingForResume);

	Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("Player downed during Patience pause"), Char->IsAlive());
	for (int32 i = 0; i < 12; ++i)
	{
		QuestSys->Tick(0.5f);
	}
	TestTrue(TEXT("Finding 1a: Patience pause preserved after death"), QuestSys->GetWaveState().bWaitingForResume);
	TestFalse(TEXT("Finding 1a: Wave NOT marked failed during Patience pause"), QuestSys->GetWaveState().bFailed);
	TestEqual(TEXT("Finding 1a: StageIndex unchanged during Patience pause"), QuestSys->GetWaveState().CurrentStageIndex, PauseStageBeforeDeath);

	// Bring player back up.
	Char->CompleteReviveAtLocation(Char->GetActorLocation(), 1.0f, 0.f, true);
	TestTrue(TEXT("Player stood back up"), Char->IsAlive());

	// --- Finding 3: Patience arrives with 75/600 ammo immediately on handover (even when bPatienceUnlocked was false) ---
	TestFalse(TEXT("Patience starts locked before h7_take_patience"), Char->HasPatienceUnlocked());
	Char->SetActorLocation(FVector(1400.f, 1400.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Interact to take Patience at shrine"), QuestSys->NotifyPlayerInteract(Char, NAME_None));
	TestTrue(TEXT("Finding 3: Patience unlocked after handover"), Char->HasPatienceUnlocked());
	TestEqual(TEXT("Finding 3: Patience magazine is 75 (not 30 carbine fallback)"), Char->GetMagazine(), 75);
	if (const AOutpostGameState* GS = World->GetGameState<AOutpostGameState>(); GS && GS->IsUsingGraybox())
	{
		TestEqual(TEXT("Finding 3: Patience reserve is 600 (8 * 75, not 240)"), Char->GetReserve(), 600);
	}
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char))
	{
		const FOutpostItemInstance* MainWpn = Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		TestNotNull(TEXT("Finding 3: Patience equipped in main slot"), MainWpn);
		if (MainWpn)
		{
			TestEqual(TEXT("Finding 3: Main slot DefId is patience"), MainWpn->DefId, FName(TEXT("patience")));
			int32 InvMag = 0, InvRes = 0;
			TestTrue(TEXT("Finding 3: Inventory persisted Patience initial ammo"), Inv->GetItemAmmo(MainWpn->InstanceId, InvMag, InvRes));
			TestEqual(TEXT("Finding 3: Inventory Patience magazine == 75"), InvMag, 75);
		}
	}

	// --- Finding 1b: Failed wave waits until player stands back up before restarting ---
	Char->SetActorLocation(FVector(-3800.f, -4500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	// Tick out Stage 2 warning phase.
	for (int32 i = 0; i < 60 && QuestSys->GetWaveState().bWarningPhase; ++i)
	{
		QuestSys->Tick(0.25f);
	}
	TestEqual(TEXT("Wave reached Stage 2 after Patience"), QuestSys->GetWaveState().CurrentStageIndex, 2);

	// Down the player in Stage 2 -> wave fails, MUST stay in bFailed while player remains downed!
	Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("Player downed in Stage 2"), Char->IsAlive());
	QuestSys->Tick(0.25f);
	TestTrue(TEXT("Wave entered failed state after wipe"), QuestSys->GetWaveState().bFailed);
	// Tick 25 seconds (far longer than RetryDelaySeconds) while player is STILL downed -> MUST NOT restart yet!
	for (int32 i = 0; i < 50; ++i)
	{
		QuestSys->Tick(0.5f);
	}
	TestTrue(TEXT("Finding 1b: Wave did NOT restart while player is still downed"), QuestSys->GetWaveState().bFailed);

	// Now stand the player back up -> wave restarts cleanly at Stage 2 after retry delay!
	Char->CompleteReviveAtLocation(Char->GetActorLocation(), 1.0f, 0.f, true);
	TestTrue(TEXT("Player stood back up after Stage 2 wipe"), Char->IsAlive());
	for (int32 i = 0; i < 60 && QuestSys->GetWaveState().bFailed; ++i)
	{
		QuestSys->Tick(0.5f);
	}
	TestTrue(TEXT("Finding 1b: Wave restarted cleanly once player stood back up"),
		QuestSys->GetWaveState().bActive && !QuestSys->GetWaveState().bFailed);
	TestEqual(TEXT("Finding 1b: Restarted at Stage 2 checkpoint"), QuestSys->GetWaveState().CurrentStageIndex, 2);

	// --- Finding 2: Brood Mother hanging 1020 cm on cave ceiling is NEVER yanked to ground marker by Rescue ---
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave (spawns Brood Mother)"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Finding 2: Brood Mother spawned"), Brood))
	{
		const FVector CeilingLoc(-2200.f, 1800.f, -2600.f + OutpostBossRules::BroodCeilingHangHeightCm);
		Brood->SetActorLocation(CeilingLoc, false, nullptr, ETeleportType::TeleportPhysics);
		// Place player directly below on cave floor within TriggerRadius so TickEncounterRespawns calls RescueUnreachableObjectiveEnemies!
		Char->SetActorLocation(FVector(-2600.f, 1800.f, -2550.f), false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 i = 0; i < 10; ++i)
		{
			QuestSys->Tick(0.5f);
		}
		TestTrue(TEXT("Finding 2: Ceiling-hanging Brood Mother stayed at ceiling height (not yanked down to floor marker)"),
			Brood->GetActorLocation().Z >= CeilingLoc.Z - 150.f);
	}

	Char->SetPlayerState(nullptr);
	Char->Destroy();
	PS->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReviewRound4Findings4To6Test,
	"Outpost.Quest.ReviewRound4Findings4To6",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReviewRound4Findings4To6Test::RunTest(const FString& Parameters)
{
	const FString TestSaveDir = FPaths::ProjectSavedDir() / TEXT("OutpostTestSaves") / FGuid::NewGuid().ToString(EGuidFormats::Digits);

	// --- Finding 5: All quest/dialog gameplay tags are pre-registered in Config/DefaultGameplayTags.ini (zero runtime AddNativeGameplayTag) ---
	{
		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(TEXT("Create world for Finding 5 tag verification"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		UWorld* World = WorldWrapper.GetTestWorld();
		WorldWrapper.BeginPlayInTestWorld();
		WorldWrapper.TickTestWorld(0.05f);

		const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
		const UOutpostDialogData* DialogData = UOutpostDialogData::Find(World);
		if (TestNotNull(TEXT("QuestData"), QuestData) && TestNotNull(TEXT("DialogData"), DialogData))
		{
			auto CheckTag = [&](const FString& TagStr, const TCHAR* Context)
			{
				if (TagStr.IsEmpty()) return;
				const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
				TestTrue(FString::Printf(TEXT("Finding 5 [%s]: GameplayTag '%s' resolved from DefaultGameplayTags.ini"), Context, *TagStr),
					Tag.IsValid());
			};
			CheckTag(TEXT("Player.Weapon.Patience"), TEXT("Core"));
			CheckTag(TEXT("Outpost.Buff.SpeakersMusic"), TEXT("Core"));
			CheckTag(TEXT("World.H2.Cleared"), TEXT("Core"));
			CheckTag(TEXT("World.H8.BroodMotherDead"), TEXT("Core"));
			CheckTag(TEXT("Dialog.H9.RoofEnding"), TEXT("Core"));
			for (const FOutpostQuestDef& Q : QuestData->File().Quests)
			{
				CheckTag(Q.TagString, TEXT("Quest"));
				for (const FOutpostQuestEffectDef& E : Q.OnStart)
				{
					if (E.Type == EOutpostEffectType::AddWorldTag || E.Type == EOutpostEffectType::AddPlayerTag) CheckTag(E.Target, TEXT("QuestOnStart"));
				}
				for (const FOutpostQuestEffectDef& E : Q.OnComplete)
				{
					if (E.Type == EOutpostEffectType::AddWorldTag || E.Type == EOutpostEffectType::AddPlayerTag) CheckTag(E.Target, TEXT("QuestOnComplete"));
				}
			}
			for (const FOutpostDialogLineDef& L : DialogData->File().Lines)
			{
				CheckTag(L.Trigger, TEXT("Dialog"));
			}
		}

		// --- Finding 6: Clock ground fallback is OFF by default and ladder always takes priority on E ---
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
		if (TestNotNull(TEXT("QuestSys"), QuestSys))
		{
			QuestSys->SetAutoSaveEnabled(false);
			// Ensure default state: ground fallback OFF.
			UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(false);
			TestFalse(TEXT("Finding 6: Clock ground fallback is OFF by default"), UOutpostQuestSubsystem::IsGroundFallbackInteractEnabled());

			AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator);
			AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-2100.f, -11300.f, 196.f), FRotator::ZeroRotator);
			if (TestNotNull(TEXT("PS"), PS) && TestNotNull(TEXT("Char"), Char))
			{
				Char->SetPlayerState(PS);
				const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
				TestTrue(TEXT("Jump to h2b_clock"), QuestSys->JumpToQuest(TEXT("h2b_clock"), Key, false));
				// Pick up clock spring first.
				TestTrue(TEXT("Collect clock spring"), QuestSys->NotifyPlayerInteract(Char, NAME_None));

				// Move to ladder base [3160, -1200, 0] and press E -> MUST NOT invisibly repair the clock from the ground!
				Char->SetActorLocation(FVector(3160.f, -1200.f, 90.f), false, nullptr, ETeleportType::TeleportPhysics);
				TestFalse(TEXT("Finding 6: Pressing E at ladder base does NOT silently repair clock when fallback is OFF"),
					QuestSys->NotifyPlayerInteract(Char, NAME_None));
				TestFalse(TEXT("Finding 6: h2b_clock still active (not completed from ground)"),
					QuestSys->IsQuestCompletedForPlayer(Key, FName(TEXT("h2b_clock"))));

				// Register a climbable ladder right at the tower base and enable ground fallback -> ladder STILL has priority!
				if (UOutpostLadderSubsystem* LadderSys = UOutpostLadderSubsystem::Find(World))
				{
					FOutpostLadderDef TowerLadder;
					if (OutpostLadderRules::BuildFromEndpoints(1, FVector(3160.f, -1200.f, 0.f), FVector(3160.f, -1200.f, 5600.f), TowerLadder))
					{
						LadderSys->SetLaddersForTests({ TowerLadder });
					}
				}
				UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(true);
				if (Char->CanMountNearbyLadder())
				{
					TestFalse(TEXT("Finding 6: Climbable ladder takes priority over ground fallback interact"),
						QuestSys->NotifyPlayerInteract(Char, NAME_None));
				}
				UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(false);

				// Move up to the upper clock walkway [3627.7, -1200, 5681] (clear of ladder) -> clock repair succeeds!
				if (UOutpostLadderSubsystem* LadderSys = UOutpostLadderSubsystem::Find(World))
				{
					LadderSys->ClearLadders();
				}
				Char->SetActorLocation(FVector(3627.7f, -1200.f, 5681.f), false, nullptr, ETeleportType::TeleportPhysics);
				TestTrue(TEXT("Finding 6: Installing clock spring up on the walkway succeeds"),
					QuestSys->NotifyPlayerInteract(Char, NAME_None));
				TestTrue(TEXT("Finding 6: h2b_clock completed from upper walkway"),
					QuestSys->IsQuestCompletedForPlayer(Key, FName(TEXT("h2b_clock"))));

				Char->SetPlayerState(nullptr);
				Char->Destroy();
				PS->Destroy();
			}
		}
		WorldWrapper.DestroyTestWorld(false);
	}

	// --- Finding 4a: Save & fresh reload at h2_kill_porter restores BOTH The Porter AND his 3 adds ---
	{
		FOutpostPlayerQuestSaveData Snapshot;
		{
			FTestWorldWrapper W1;
			if (!TestTrue(TEXT("Create world 1 for H2 Porter save"), W1.CreateTestWorld(EWorldType::Game))) return false;
			W1.BeginPlayInTestWorld();
			W1.TickTestWorld(0.05f);
			UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(W1.GetTestWorld());
			const FString Key = TEXT("Finding4Porter");
			TestTrue(TEXT("Jump to h2_lower_level"), QS->JumpToQuest(TEXT("h2_lower_level"), Key, false));
			TestTrue(TEXT("Complete h2_talk_garrity"), QS->CompleteCurrentObjectiveForPlayer(Key));
			TestTrue(TEXT("Complete h2_clear_rooms -> active objective is h2_kill_porter"), QS->CompleteCurrentObjectiveForPlayer(Key));
			TestTrue(TEXT("Export save at h2_kill_porter"), QS->ExportPlayerQuestSave(Key, Snapshot));
			W1.DestroyTestWorld(false);
		}
		{
			FTestWorldWrapper W2;
			if (!TestTrue(TEXT("Create fresh world 2 for H2 Porter reload"), W2.CreateTestWorld(EWorldType::Game))) return false;
			UWorld* World2 = W2.GetTestWorld();
			W2.BeginPlayInTestWorld();
			W2.TickTestWorld(0.05f);
			UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World2);
			QS->SetAutoSaveEnabled(false);
			TestTrue(TEXT("Import H2 Porter save into fresh world"), QS->ImportPlayerQuestSave(Snapshot));

			int32 PorterCount = 0;
			int32 PorterAddCount = 0;
			for (TActorIterator<AOutpostEnemy> It(World2); It; ++It)
			{
				if (!It->IsAlive()) continue;
				if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.Miniboss.Porter"))) PorterCount++;
				if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.H2.PorterAdds"))) PorterAddCount++;
			}
			TestEqual(TEXT("Finding 4a: Porter restored after fresh reload"), PorterCount, 1);
			TestEqual(TEXT("HW1 P3: quests.json spawns 0 Porter adds on reload (bosses.json owns all 6 adds)"), PorterAddCount, 0);
			W2.DestroyTestWorld(false);
		}
	}

	// --- Finding 4b: Save & fresh reload at h8_reach_cave restores 4 runners + 1 spitter in the H8 shaft ---
	{
		FOutpostPlayerQuestSaveData Snapshot;
		{
			FTestWorldWrapper W1;
			if (!TestTrue(TEXT("Create world 1 for H8 shaft save"), W1.CreateTestWorld(EWorldType::Game))) return false;
			W1.BeginPlayInTestWorld();
			W1.TickTestWorld(0.05f);
			UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(W1.GetTestWorld());
			const FString Key = TEXT("Finding4Shaft");
			TestTrue(TEXT("Jump to h8_down_into_nest"), QS->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
			TestTrue(TEXT("Complete h8_enter_nest -> active objective is h8_reach_cave"), QS->CompleteCurrentObjectiveForPlayer(Key));
			TestTrue(TEXT("Export save at h8_reach_cave"), QS->ExportPlayerQuestSave(Key, Snapshot));
			W1.DestroyTestWorld(false);
		}
		{
			FTestWorldWrapper W2;
			if (!TestTrue(TEXT("Create fresh world 2 for H8 shaft reload"), W2.CreateTestWorld(EWorldType::Game))) return false;
			UWorld* World2 = W2.GetTestWorld();
			W2.BeginPlayInTestWorld();
			W2.TickTestWorld(0.05f);
			UOutpostQuestSubsystem* QS = UOutpostQuestSubsystem::Find(World2);
			QS->SetAutoSaveEnabled(false);
			TestTrue(TEXT("Import H8 shaft save into fresh world"), QS->ImportPlayerQuestSave(Snapshot));

			int32 SpiralRunners = 0;
			int32 SpiralSpitters = 0;
			for (TActorIterator<AOutpostEnemy> It(World2); It; ++It)
			{
				if (!It->IsAlive() || It->GetQuestEnemyTag() != FName(TEXT("Enemy.H8.Spiral"))) continue;
				if (It->Def().Id.Equals(TEXT("spitter"), ESearchCase::IgnoreCase)) SpiralSpitters++;
				else SpiralRunners++;
			}
			TestEqual(TEXT("Finding 4b: 4 runners restored in H8 shaft after fresh reload"), SpiralRunners, 4);
			TestEqual(TEXT("Finding 4b: 1 spitter restored in H8 shaft after fresh reload"), SpiralSpitters, 1);
			W2.DestroyTestWorld(false);
		}
	}

	IFileManager::Get().DeleteDirectory(*TestSaveDir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReviewRound4Findings7To9Test,
	"Outpost.Quest.ReviewRound4Findings7To9",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReviewRound4Findings7To9Test::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for Review a736475 Findings 7-9"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostAudio* Audio = UOutpostAudio::Get(World);
	if (!TestNotNull(TEXT("QuestData"), QuestData) || !TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("Audio"), Audio))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// --- Finding 7: H2b summaries no longer say "Pick one" / "Such dir eins aus"; all three are mandatory in any order ---
	for (const FOutpostQuestGroupDef& Group : QuestData->File().Groups)
	{
		if (Group.Id == FName(TEXT("h2b_outpost_repairs")))
		{
			TestFalse(TEXT("Finding 7: H2b group EN summary does NOT say 'Pick one'"),
				Group.SummaryEn.Contains(TEXT("Pick one"), ESearchCase::IgnoreCase));
			TestFalse(TEXT("Finding 7: H2b group DE summary does NOT say 'Such dir eins aus'"),
				Group.SummaryDe.Contains(TEXT("Such dir eins aus"), ESearchCase::IgnoreCase));
			TestTrue(TEXT("Finding 7: H2b group EN summary states all three must be repaired"),
				Group.SummaryEn.Contains(TEXT("all three"), ESearchCase::IgnoreCase));
			TestTrue(TEXT("Finding 7: H2b group DE summary states all three must be repaired"),
				Group.SummaryDe.Contains(TEXT("alle drei"), ESearchCase::IgnoreCase));
		}
	}
	for (const FOutpostQuestDef& Q : QuestData->File().Quests)
	{
		if (Q.Id == FName(TEXT("h2b_east_gun")) || Q.Id == FName(TEXT("h2b_clock")) || Q.Id == FName(TEXT("h2b_speakers")))
		{
			TestFalse(FString::Printf(TEXT("Finding 7: %s EN does NOT say 'Pick one'"), *Q.Id.ToString()),
				Q.SummaryEn.Contains(TEXT("Pick one"), ESearchCase::IgnoreCase));
			TestFalse(FString::Printf(TEXT("Finding 7: %s DE does NOT say 'Such dir eins aus'"), *Q.Id.ToString()),
				Q.SummaryDe.Contains(TEXT("Such dir eins aus"), ESearchCase::IgnoreCase));
		}
	}

	// --- Finding 8: Killing The Porter does NOT already open letzte_tuer; only h2_open_last_door opens it ---
	const FString Key = TEXT("Finding8Player");
	TestTrue(TEXT("Jump to h2_lower_level"), QuestSys->JumpToQuest(TEXT("h2_lower_level"), Key, false));
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h2_clear_rooms"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	// Ensure letzte_tuer is closed before killing Porter.
	AOutpostGate::SetGateOpenByName(World, FName(TEXT("letzte_tuer")), false);
	TestTrue(TEXT("Complete h2_kill_porter"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	// Verify h2_kill_porter.onComplete does NOT contain set_gate letzte_tuer, and the gate is STILL closed until h2_open_last_door!
	if (const FOutpostQuestDef* H2 = QuestData->FindQuest(FName(TEXT("h2_lower_level"))))
	{
		const FOutpostQuestObjectiveDef* KillPorterObj = H2->Objectives.FindByPredicate(
			[](const FOutpostQuestObjectiveDef& O) { return O.Id == FName(TEXT("h2_kill_porter")); });
		TestNotNull(TEXT("h2_kill_porter exists"), KillPorterObj);
		if (KillPorterObj)
		{
			const bool bPrematureDoorOpen = KillPorterObj->OnComplete.ContainsByPredicate(
				[](const FOutpostQuestEffectDef& E) { return E.Type == EOutpostEffectType::SetGate && E.Target == TEXT("letzte_tuer"); });
			TestFalse(TEXT("Finding 8: h2_kill_porter.onComplete does NOT prematurely open letzte_tuer"), bPrematureDoorOpen);
		}
	}
	bool bAnyLastDoorActor = false;
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		if (It->GetGateId() == FName(TEXT("letzte_tuer")))
		{
			bAnyLastDoorActor = true;
			TestFalse(TEXT("Finding 8: letzte_tuer is STILL CLOSED right after Porter dies"), It->IsOpen());
		}
	}
	TestTrue(TEXT("Complete h2_open_last_door"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	if (bAnyLastDoorActor)
	{
		for (TActorIterator<AOutpostGate> It(World); It; ++It)
		{
			if (It->GetGateId() == FName(TEXT("letzte_tuer")))
			{
				TestTrue(TEXT("Finding 8: letzte_tuer opens AFTER completing h2_open_last_door"), It->IsOpen());
			}
		}
	}

	// --- Finding 9: Every trigger_sound in quests.json resolves to an existing sounds.json cue (with existing WAVs on disk) or WAV file,
	//                and FailActiveWave produces a clear visible notice in WaveState + subtitle channel ---
	auto VerifySoundEffects = [&](const TArray<FOutpostQuestEffectDef>& Effects, const TCHAR* Context)
	{
		for (const FOutpostQuestEffectDef& E : Effects)
		{
			if (E.Type != EOutpostEffectType::TriggerSound || E.Target.IsEmpty()) continue;
			bool bFound = false;
			for (const FOutpostSoundCueConfig& Cue : Audio->GetConfig().Cues)
			{
				if (Cue.Id.Equals(E.Target, ESearchCase::IgnoreCase) && !Cue.Files.IsEmpty())
				{
					const FString FirstWav = FPaths::ProjectContentDir() / TEXT("Sounds") / Cue.Files[0];
					if (IFileManager::Get().FileExists(*FirstWav))
					{
						bFound = true;
						break;
					}
				}
			}
			if (!bFound)
			{
				const FString DirectWav = FPaths::ProjectContentDir() / TEXT("Sounds") / (E.Target + TEXT(".wav"));
				bFound = IFileManager::Get().FileExists(*DirectWav);
			}
			TestTrue(FString::Printf(TEXT("Finding 9 [%s]: trigger_sound '%s' resolves to an existing audio asset on disk"), Context, *E.Target), bFound);
		}
	};
	for (const FOutpostWaveConfigDef& W : QuestData->File().Waves)
	{
		VerifySoundEffects(W.OnFailEffects, TEXT("Wave.OnFail"));
		VerifySoundEffects(W.OnWinEffects, TEXT("Wave.OnWin"));
		for (const FOutpostWaveStageDef& S : W.Stages)
		{
			VerifySoundEffects(S.OnWarningEffects, TEXT("Stage.OnWarning"));
			VerifySoundEffects(S.OnStartEffects, TEXT("Stage.OnStart"));
			VerifySoundEffects(S.OnCompleteEffects, TEXT("Stage.OnComplete"));
		}
	}
	for (const FOutpostQuestDef& Q : QuestData->File().Quests)
	{
		VerifySoundEffects(Q.OnStart, TEXT("Quest.OnStart"));
		VerifySoundEffects(Q.OnComplete, TEXT("Quest.OnComplete"));
		for (const FOutpostQuestObjectiveDef& O : Q.Objectives)
		{
			VerifySoundEffects(O.OnStart, TEXT("Obj.OnStart"));
			VerifySoundEffects(O.OnComplete, TEXT("Obj.OnComplete"));
		}
	}

	// Verify FailActiveWave populates visible FailNoticeEn & FailNoticeDe in WaveState and clears them on retry.
	TestTrue(TEXT("Jump to h7_great_wave for fail notice check"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), Key, false));
	QuestSys->Tick(0.1f);
	TestTrue(TEXT("ForceFailActiveWave succeeds"), QuestSys->ForceFailActiveWave());
	TestTrue(TEXT("Finding 9: WaveState is failed"), QuestSys->GetWaveState().bFailed);
	TestFalse(TEXT("Finding 9: WaveState has visible EN fail notice"), QuestSys->GetWaveState().FailNoticeEn.IsEmpty());
	TestFalse(TEXT("Finding 9: WaveState has visible DE fail notice"), QuestSys->GetWaveState().FailNoticeDe.IsEmpty());
	if (const AOutpostQuestState* QSActor = AOutpostQuestState::Find(World))
	{
		TestEqual(TEXT("Finding 9: Replicated subtitle channel received visible Wave.Failed notice"),
			QSActor->GetDialogState().LineId, FName(TEXT("Wave.Failed")));
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPatienceAndH2bRepairBonusTest,
	"Outpost.Weapons.PatienceSlotMovementSoulAndH2bRepairBonus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPatienceAndH2bRepairBonusTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
	{
		AddError(TEXT("Failed to create test world"));
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
	{
		GS->SetUseGraybox(true);
	}

	const UOutpostData& GameData = UOutpostData::Get(World);
	const FOutpostWeaponDef* RifleDef = nullptr;
	const FOutpostWeaponDef* PatienceDef = nullptr;
	for (const FOutpostWeaponDef& W : GameData.Weapons())
	{
		if (W.Id == TEXT("assault_rifle")) { RifleDef = &W; }
		else if (W.Id == TEXT("patience")) { PatienceDef = &W; }
		else
		{
			TestEqual(FString::Printf(TEXT("Weapon '%s' keeps default MoveSpeedScale 1.0"), *W.Id), W.MoveSpeedScale, 1.f);
			TestEqual(FString::Printf(TEXT("Weapon '%s' keeps default TurnSpeedScale 1.0"), *W.Id), W.TurnSpeedScale, 1.f);
		}
	}
	if (!TestNotNull(TEXT("assault_rifle in weapons.json"), RifleDef) || !TestNotNull(TEXT("patience in weapons.json"), PatienceDef))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	TestEqual(TEXT("assault_rifle keeps 1.0 MoveSpeedScale"), RifleDef->MoveSpeedScale, 1.f);
	TestEqual(TEXT("assault_rifle keeps 1.0 TurnSpeedScale"), RifleDef->TurnSpeedScale, 1.f);
	TestEqual(TEXT("Patience magazine == 75"), PatienceDef->Magazine, 75);
	TestEqual(TEXT("Patience reserve == 600"), PatienceDef->Reserve, 600);
	TestTrue(TEXT("Patience MoveSpeedScale < 1.0"), PatienceDef->MoveSpeedScale > 0.5f && PatienceDef->MoveSpeedScale < 1.0f);
	TestTrue(TEXT("Patience TurnSpeedScale < 1.0"), PatienceDef->TurnSpeedScale > 0.5f && PatienceDef->TurnSpeedScale < 1.0f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -4500.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("PS"), PS) || !TestNotNull(TEXT("Char"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Char->SetPlayerState(PS);
	Char->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
	UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char);
	if (!TestNotNull(TEXT("Inventory"), Inv))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Inv->InitializeLoadout(Key, false);
	// Equip starter carbine into set 1 main slot first.
	const int64 CarbineId = Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 1, 0, true);
	TestTrue(TEXT("Carbine granted to WeaponSet1Main"), CarbineId > 0);
	Char->SyncAmmoWithInventory();

	const float CarbineMaxSpeed = Char->GetCharacterMovement()->GetMaxSpeed();
	TestEqual(TEXT("Carbine move speed scale == 1.0"), Char->GetActiveWeaponMoveSpeedScale(), 1.f);
	TestEqual(TEXT("Carbine turn speed scale == 1.0"), Char->GetActiveWeaponTurnSpeedScale(), 1.f);
	TestEqual(TEXT("Carbine base damage multiplier == 1.0"), Char->GetWeaponDamageMultiplierForSlot(0), 1.f);

	// Grant Patience: MUST occupy dedicated WeaponSet2Main, keep Carbine in WeaponSet1Main, start with Soul=100 & 75/600 ammo!
	Char->SetPatienceUnlocked(true);
	const int64 PatienceId = Inv->ServerGrantQuestItem(FName(TEXT("patience")), 7, -1, true);
	TestTrue(TEXT("Patience granted"), PatienceId > 0);
	Char->SyncAmmoWithInventory();

	const FOutpostItemInstance* Set1Main = Inv->ResolveMainWeaponForSet(0);
	const FOutpostItemInstance* Set2Main = Inv->ResolveMainWeaponForSet(1);
	TestNotNull(TEXT("Carbine remains preserved in WeaponSet1Main"), Set1Main);
	TestNotNull(TEXT("Patience placed in dedicated WeaponSet2Main"), Set2Main);
	if (Set1Main && Set2Main)
	{
		TestEqual(TEXT("Set 1 still holds karabiner"), Set1Main->DefId, FName(TEXT("karabiner")));
		TestEqual(TEXT("Set 2 holds patience"), Set2Main->DefId, FName(TEXT("patience")));
		TestEqual(TEXT("Patience starts with small soul (100, Common)"), Set2Main->Soul, 100);
		TestEqual(TEXT("Active weapon set switched to 1 (Patience)"), Inv->GetActiveWeaponSet(), 1);
	}
	TestEqual(TEXT("Active Patience magazine == 75"), Char->GetMagazine(), 75);
	TestEqual(TEXT("Active Patience reserve == 600"), Char->GetReserve(), 600);
	TestTrue(TEXT("Patience slows walk speed vs Carbine"), Char->GetCharacterMovement()->GetMaxSpeed() < CarbineMaxSpeed * 0.95f);
	TestTrue(TEXT("Patience slows turn speed vs Carbine"), Char->GetActiveWeaponTurnSpeedScale() < 0.95f);

	// Patience wakes up through kills (AddSoul -> RaiseSoul -> ChooseSoulBonus) and stat bonuses apply to Character!
	TestEqual(TEXT("Add kill soul to Patience to reach wake threshold"),
		static_cast<uint8>(Inv->AddSoul(PatienceId, 450)), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* AwakenedPatience = Inv->FindItemById(PatienceId);
	TestTrue(TEXT("Patience accumulated >= 550 soul and can raise tier"), AwakenedPatience && AwakenedPatience->Soul >= 550);
	TestEqual(TEXT("Raise Patience soul tier"),
		static_cast<uint8>(Inv->RequestRaiseSoul(PatienceId, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* PendingChoice = Inv->FindItemById(PatienceId);
	if (TestTrue(TEXT("Patience rolled awakening soul choices"), PendingChoice && PendingChoice->PendingSoulChoices.Num() > 0))
	{
		// Inject a deterministic dmg/reload check on top of the real soul choice flow.
		TestEqual(TEXT("Choose first soul bonus"),
			static_cast<uint8>(Inv->RequestChooseSoulBonus(PatienceId, 0, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));
		const FOutpostItemInstance* AfterChoice = Inv->FindItemById(PatienceId);
		TestTrue(TEXT("Patience now has AppliedSoulTier >= 1 and at least one bonus stat"),
			AfterChoice && AfterChoice->AppliedSoulTier >= 1 && !AfterChoice->BonusStats.IsEmpty());
	}

	// H2b repair bonuses (game-design.md:156):
	// - No lasting reload bonus outside the wave (keep accepted 7f5a804 gunfeel unchanged: 1.0x).
	// - Repaired states persist across save/load via WorldTag:Outpost.Repair.*.
	// - Reload speed becomes 1.25x ONLY while the military song plays during the Great Wave!
	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("H2bRepairBonus_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	IFileManager::Get().MakeDirectory(*TempDir, true);
	if (UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World))
	{
		SaveSys->SetStorageDirectoryOverrideForTests(TempDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
	}
	QuestSys->RegisterOrRestorePlayer(Key, 0);
	TestTrue(TEXT("Jump to h7_great_wave (after all three H2b repairs)"), QuestSys->JumpToQuest(TEXT("h7_great_wave"), Key, false));
	QuestSys->Tick(0.1f);
	// Outside active wave music -> strictly 1.0x (no 1.10x lasting reload bonus!).
	TestTrue(TEXT("Outside wave music, H2b repairs keep reload multiplier strictly 1.0x"),
		FMath::IsNearlyEqual(Char->GetReloadSpeedMultiplier(), 1.0f, 0.005f));
	// Save to disk, reset quest subsystem in memory, reload -> all 3 repair tags survive and multiplier remains 1.0x outside music!
	TestTrue(TEXT("Save H2b repair state"), QuestSys->SavePlayerProgressToSaveSubsystem(Key));
	QuestSys->ResetAllProgress();
	TestEqual(TEXT("After reset, reload multiplier is 1.0"), Char->GetReloadSpeedMultiplier(), 1.0f);
	TestTrue(TEXT("Reload H2b repair state from save"), QuestSys->LoadPlayerProgressFromSaveSubsystem(Key, false));
	TestTrue(TEXT("World tag Outpost.Repair.EastGun persisted"), QuestSys->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Outpost.Repair.EastGun")), false)));
	TestTrue(TEXT("World tag Outpost.Repair.Clock persisted"), QuestSys->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Outpost.Repair.Clock")), false)));
	TestTrue(TEXT("World tag Outpost.Repair.Speakers persisted"), QuestSys->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Outpost.Repair.Speakers")), false)));
	QuestSys->Tick(0.1f);
	TestTrue(TEXT("After reload outside wave music, reload multiplier stays 1.0x"),
		FMath::IsNearlyEqual(Char->GetReloadSpeedMultiplier(), 1.0f, 0.005f));
	// Advance into wave music phase (h7_hold_gate + h7_take_patience) -> Speakers music plays during active wave -> 1.25x!
	TestTrue(TEXT("Complete h7_hold_gate"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	QuestSys->Tick(0.1f);
	TestTrue(TEXT("During Great Wave with repaired speakers music, reload multiplier is 1.25x"),
		FMath::IsNearlyEqual(Char->GetReloadSpeedMultiplier(), 1.25f, 0.005f));

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestK1PropsA2EggsAndOverflightTest,
	"Outpost.Quest.K1PropsA2WeldedEggsAndOverflight",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestK1PropsA2EggsAndOverflightTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world for K1 props (24bbfc8)"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("NpcSys"), NpcSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	TArray<FName> LiveCoreEvents;
	TArray<FName> ResetCoreEvents;
	FDelegateHandle EvHandle = QuestSys->OnCoreWorldEvent().AddLambda([&LiveCoreEvents](FName Ev, bool)
	{
		LiveCoreEvents.Add(Ev);
	});
	FDelegateHandle ResetHandle = QuestSys->OnCoreWorldEventReset().AddLambda([&ResetCoreEvents](FName Ev)
	{
		ResetCoreEvents.Add(Ev);
	});

	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(6200.f, -4500.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("PS"), PS) || !TestNotNull(TEXT("Char"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Char->SetPlayerState(PS);
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
	QuestSys->RegisterOrRestorePlayer(Key, 0);

	// 1. overflight: fires live (e.g. on h2b_clock_spring & h9_report_foreman & repeatable backdrop), NEVER persisted in AppliedCoreWorldEvents or save!
	LiveCoreEvents.Reset();
	TestTrue(TEXT("Jump to h2b_clock"), QuestSys->JumpToQuest(TEXT("h2b_clock"), Key, false));
	TestTrue(TEXT("Collect clock spring"), QuestSys->NotifyPlayerInteractByKey(Key, FVector(-2100.f, -11300.f, 196.f), NAME_None));
	TestTrue(TEXT("Install clock spring on upper tower -> triggers transient overflight without blocking quest"),
		QuestSys->NotifyPlayerInteractByKey(Key, FVector(3627.7f, -1200.f, 5681.f), NAME_None));
	TestTrue(TEXT("h2b_clock completed even without core.json import"), QuestSys->IsQuestCompletedForPlayer(Key, FName(TEXT("h2b_clock"))));
	TestTrue(TEXT("K1 overflight fired live via OnCoreWorldEvent"), LiveCoreEvents.Contains(FName(TEXT("overflight"))));
	TestFalse(TEXT("K1 overflight is NOT stored in AppliedCoreWorldEvents"), QuestSys->HasCoreWorldEvent(FName(TEXT("overflight"))));

	// Verify overflight is repeatable (fires a second time cleanly) and absent from exported save!
	const int32 OverflightBefore = LiveCoreEvents.FilterByPredicate([](FName N) { return N == FName(TEXT("overflight")); }).Num();
	TestTrue(TEXT("TriggerTransientCoreWorldEvent('overflight') repeatable"), QuestSys->TriggerTransientCoreWorldEvent(FName(TEXT("overflight"))));
	const int32 OverflightAfter = LiveCoreEvents.FilterByPredicate([](FName N) { return N == FName(TEXT("overflight")); }).Num();
	TestEqual(TEXT("K1 overflight fired a second time cleanly"), OverflightAfter, OverflightBefore + 1);

	// 2. a2_welded: does NOT fire in Ruine, starts in Vorposten when player approaches welding spot [6227, -4482, 0],
	//    finishes even after player walks away, and persists into save & fresh reload.
	Char->SetActorLocation(FVector(6227.f, -4482.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Ruine);
	NpcSys->Tick(0.5f);
	TestFalse(TEXT("K1 a2_welded does NOT fire while courtyard is Ruine"), QuestSys->HasCoreWorldEvent(FName(TEXT("a2_welded"))));

	AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Vorposten);
	NpcSys->Tick(0.5f); // Player near [6227, -4482, 0] -> starts A2 work scene
	// Walk away far from the welding spot -> A2 must still finish cleanly (lebendige-welt.md)!
	Char->SetActorLocation(FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 i = 0; i < 30; ++i)
	{
		NpcSys->Tick(0.5f);
	}
	TestTrue(TEXT("K1 a2_welded fired after A2 work scene finished"), QuestSys->HasCoreWorldEvent(FName(TEXT("a2_welded"))));
	TestTrue(TEXT("K1 a2_welded broadcast via OnCoreWorldEvent"), LiveCoreEvents.Contains(FName(TEXT("a2_welded"))));

	FOutpostPlayerQuestSaveData Exported;
	TestTrue(TEXT("Export save"), QuestSys->ExportPlayerQuestSave(Key, Exported));
	TestTrue(TEXT("Exported save persists a2_welded"), Exported.AppliedCoreEventNames.Contains(FName(TEXT("a2_welded"))));
	TestFalse(TEXT("Exported save does NOT persist overflight"), Exported.AppliedCoreEventNames.Contains(FName(TEXT("overflight"))));

	// 3. egg_group_0..egg_group_3: destroying Brood Mother eggs triggers & persists egg_group_<idx>,
	//    and restarting the boss resets ALL egg_group_0..3 and fires OnCoreWorldEventReset!
	QuestSys->ResetAllProgress();
	LiveCoreEvents.Reset();
	ResetCoreEvents.Reset();
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave (spawns Brood Mother)"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (It->IsAlive() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Brood Mother spawned for egg_group test"), Brood))
	{
		if (UOutpostBossComponent* BossComp = Brood->GetBossComponent(); TestNotNull(TEXT("BossComp"), BossComp))
		{
			const int32 SpawnedEggs = BossComp->ForceSpawnBroodEggsForTest(4);
			TestTrue(TEXT("Brood Mother spawned egg clusters"), SpawnedEggs > 0);
			// Kill all spawned brood eggs so TickBroodEggs detects player egg destruction and fires egg_group_0..N!
			for (TActorIterator<AOutpostEnemy> EIt(World); EIt; ++EIt)
			{
				if (EIt->IsAlive() && EIt->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodEgg")))
				{
					EIt->ApplyHit(0, 10000.f, FVector::ForwardVector, 10.f);
				}
			}
			BossComp->TickBroodEggsAtTimeForTest(World->GetTimeSeconds() + 0.5);
			TestTrue(TEXT("K1 egg_group_0 fired & persisted after destroying egg cluster 0"),
				QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_0"))));

			// Also trigger egg_group_3 to verify all 4 are reset on boss restart.
			QuestSys->TriggerCoreWorldEvent(FName(TEXT("egg_group_3")), false);
			TestTrue(TEXT("egg_group_3 active before boss restart"), QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_3"))));

			// Restart boss encounter -> MUST reset egg_group_0..3 and notify listeners via OnCoreWorldEventReset!
			BossComp->ResetBossEncounter();
			TestFalse(TEXT("K1 egg_group_0 reset after Brood Mother restart"), QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_0"))));
			TestFalse(TEXT("K1 egg_group_3 reset after Brood Mother restart"), QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_3"))));
			TestTrue(TEXT("OnCoreWorldEventReset fired for egg_group_0"), ResetCoreEvents.Contains(FName(TEXT("egg_group_0"))));
			TestTrue(TEXT("OnCoreWorldEventReset fired for egg_group_3"), ResetCoreEvents.Contains(FName(TEXT("egg_group_3"))));
		}
	}

	// Verify fresh reload does NOT replay overflight, DOES restore a2_welded.
	{
		FTestWorldWrapper FreshWorld;
		if (TestTrue(TEXT("Create fresh world for K1 props reload check"), FreshWorld.CreateTestWorld(EWorldType::Game)))
		{
			FreshWorld.BeginPlayInTestWorld();
			FreshWorld.TickTestWorld(0.05f);
			UOutpostQuestSubsystem* FreshQS = UOutpostQuestSubsystem::Find(FreshWorld.GetTestWorld());
			FreshQS->SetAutoSaveEnabled(false);
			TArray<FName> RestoredEvents;
			FDelegateHandle FreshHandle = FreshQS->OnCoreWorldEvent().AddLambda([&RestoredEvents](FName Ev, bool)
			{
				RestoredEvents.Add(Ev);
			});
			TestTrue(TEXT("Import save into fresh world"), FreshQS->ImportPlayerQuestSave(Exported));
			TestTrue(TEXT("Fresh reload restored a2_welded"), FreshQS->HasCoreWorldEvent(FName(TEXT("a2_welded"))));
			TestFalse(TEXT("Fresh reload did NOT restore or replay overflight"),
				FreshQS->HasCoreWorldEvent(FName(TEXT("overflight"))) || RestoredEvents.Contains(FName(TEXT("overflight"))));
			FreshQS->OnCoreWorldEvent().Remove(FreshHandle);
			FreshWorld.DestroyTestWorld(false);
		}
	}

	QuestSys->OnCoreWorldEvent().Remove(EvHandle);
	QuestSys->OnCoreWorldEventReset().Remove(ResetHandle);
	Char->SetPlayerState(nullptr);
	Char->Destroy();
	PS->Destroy();
	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// 19. Review 28441c8 Findings 2 & 3: ImportPlayerQuestSave double-load exact
//     enemy counts (1+3 Porter, 4+1 H8 shaft) and full ResetAllProgress (release,
//     WorldEvents timestamps, normal switches, and simulated client visibility)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestReview28441c8ImportAndResetTest,
	"Outpost.Quest.Review28441c8ImportAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestReview28441c8ImportAndResetTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);
	UWorld* World = WorldWrapper.GetTestWorld();
	if (!TestNotNull(TEXT("World valid"), World))
	{
		return false;
	}

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSubsystem available"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	auto CountLivingByTag = [World](FName Tag) -> int32
	{
		int32 Count = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive() && It->GetQuestEnemyTag() == Tag)
			{
				Count++;
			}
		}
		return Count;
	};

	auto CountLivingByTagAndDef = [World](FName Tag, const FString& DefId) -> int32
	{
		int32 Count = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsAlive() && It->GetQuestEnemyTag() == Tag && It->Def().Id.Equals(DefId, ESearchCase::IgnoreCase))
			{
				Count++;
			}
		}
		return Count;
	};

	const FString Key = TEXT("ImportResetTester");

	// --- Finding 2a: ImportPlayerQuestSave at H2 Porter -> load exact same snapshot TWICE => exact 1 Porter + 3 adds! ---
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Jump to h2_lower_level"), QuestSys->JumpToQuest(TEXT("h2_lower_level"), Key, false));
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h2_clear_rooms"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	FOutpostPlayerQuestSaveData PorterSave;
	TestTrue(TEXT("Export Porter checkpoint save"), QuestSys->ExportPlayerQuestSave(Key, PorterSave));

	QuestSys->ResetAllProgress();
	TestEqual(TEXT("Zero Porters after reset"), CountLivingByTag(FName(TEXT("Enemy.Miniboss.Porter"))), 0);
	TestEqual(TEXT("Zero Porter adds after reset"), CountLivingByTag(FName(TEXT("Enemy.H2.PorterAdds"))), 0);

	TestTrue(TEXT("First ImportPlayerQuestSave at Porter"), QuestSys->ImportPlayerQuestSave(PorterSave, true));
	TestEqual(TEXT("Exact 1 Porter after first import"), CountLivingByTag(FName(TEXT("Enemy.Miniboss.Porter"))), 1);
	TestEqual(TEXT("HW1 P3: 0 quest-spawned Porter adds after first import (bosses.json owns adds)"), CountLivingByTag(FName(TEXT("Enemy.H2.PorterAdds"))), 0);

	TestTrue(TEXT("Second ImportPlayerQuestSave of SAME Porter snapshot"), QuestSys->ImportPlayerQuestSave(PorterSave, true));
	TestEqual(TEXT("Still exact 1 Porter after double import"), CountLivingByTag(FName(TEXT("Enemy.Miniboss.Porter"))), 1);
	TestEqual(TEXT("HW1 P3: still 0 quest-spawned Porter adds after double import"), CountLivingByTag(FName(TEXT("Enemy.H2.PorterAdds"))), 0);

	// --- Finding 2b: ImportPlayerQuestSave at H8 shaft -> load exact same snapshot TWICE => exact 4 runners + 1 spitter! ---
	QuestSys->ResetAllProgress();
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(TEXT("h8_down_into_nest"), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	FOutpostPlayerQuestSaveData ShaftSave;
	TestTrue(TEXT("Export H8 shaft checkpoint save"), QuestSys->ExportPlayerQuestSave(Key, ShaftSave));

	QuestSys->ResetAllProgress();
	TestEqual(TEXT("Zero H8 shaft enemies after reset"), CountLivingByTag(FName(TEXT("Enemy.H8.Spiral"))), 0);

	TestTrue(TEXT("First ImportPlayerQuestSave at H8 shaft"), QuestSys->ImportPlayerQuestSave(ShaftSave, true));
	TestEqual(TEXT("Exact 4 runners in H8 shaft after first import"),
		CountLivingByTagAndDef(FName(TEXT("Enemy.H8.Spiral")), TEXT("runner")), 4);
	TestEqual(TEXT("Exact 1 spitter in H8 shaft after first import"),
		CountLivingByTagAndDef(FName(TEXT("Enemy.H8.Spiral")), TEXT("spitter")), 1);

	TestTrue(TEXT("Second ImportPlayerQuestSave of SAME H8 shaft snapshot"), QuestSys->ImportPlayerQuestSave(ShaftSave, true));
	TestEqual(TEXT("Still exact 4 runners in H8 shaft after double import"),
		CountLivingByTagAndDef(FName(TEXT("Enemy.H8.Spiral")), TEXT("runner")), 4);
	TestEqual(TEXT("Still exact 1 spitter in H8 shaft after double import"),
		CountLivingByTagAndDef(FName(TEXT("Enemy.H8.Spiral")), TEXT("spitter")), 1);

	// --- Finding 3: ResetAllProgress resets BroodRelease, WorldEvents timestamps, normal switches, and client visibility! ---
	AOutpostGameState* GS = World->GetGameState<AOutpostGameState>();
	TestNotNull(TEXT("AOutpostGameState spawned"), GS);
	AOutpostBroodReleaseState* BroodRelease = AOutpostBroodReleaseState::FindOrSpawn(World);
	AOutpostScene* Scene = AOutpostScene::FindScene(World);
	if (!Scene)
	{
		Scene = World->SpawnActor<AOutpostScene>();
	}

	// Register a test normal switch component (initially hidden) on Scene so we verify visibility resets on server & client.
	UStaticMeshComponent* TestSwitchComp = NewObject<UStaticMeshComponent>(Scene);
	TestSwitchComp->SetMobility(EComponentMobility::Movable);
	TestSwitchComp->SetupAttachment(Scene->GetRootComponent());
	TestSwitchComp->RegisterComponent();
	TMap<int32, UStaticMeshComponent*> EmptyBastion;
	TMap<int32, UStaticMeshComponent*> EmptyCave;
	TMap<int32, ULocalLightComponent*> EmptyLights;
	TMap<FName, TArray<UStaticMeshComponent*>> TestSwitchMap;
	TestSwitchMap.FindOrAdd(FName(TEXT("uhrlicht"))).Add(TestSwitchComp);
	Scene->RegisterTimedTrackSetupForTests(FOutpostCoreConfig(), EmptyBastion, EmptyCave, EmptyLights, TestSwitchMap);
	TestFalse(TEXT("Test switch uhrlicht starts hidden"), TestSwitchComp->IsVisible());

	// Dirty all world state: BroodRelease, WorldEvents timestamps, and normal switches.
	TestTrue(TEXT("Trigger BroodRelease on server"), BroodRelease && BroodRelease->TriggerReleaseOnServer(false));
	TestTrue(TEXT("BroodRelease is released before reset"), BroodRelease && BroodRelease->IsReleased());

	const uint16 EpochBefore = GS ? GS->GetWorldResetEpoch() : 0;
	TestTrue(TEXT("Trigger luke_oeffnen"), AOutpostEvents::luke_oeffnen(World));
	TestTrue(TEXT("Trigger raeumer_schieben"), AOutpostEvents::raeumer_schieben(World));
	TestTrue(TEXT("Trigger uhr_starten"), AOutpostEvents::uhr_starten(World));
	TestTrue(TEXT("Trigger glocke_schlagen"), AOutpostEvents::glocke_schlagen(World, 2));
	TestTrue(TEXT("Trigger boden_brechen"), AOutpostEvents::boden_brechen(World));
	AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("zeichen")), true);
	AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("uhrlicht")), true);
	Scene->ApplySwitchState(FName(TEXT("uhrlicht")), true);
	TestTrue(TEXT("uhrlicht switch active before reset"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("uhrlicht"))));
	TestTrue(TEXT("zeichen switch active before reset"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("zeichen"))));
	TestTrue(TEXT("WorldEvents.HatchOpenStartTime set before reset"), GS && GS->GetWorldEventsState().HatchOpenStartTime >= 0.0);
	TestTrue(TEXT("WorldEvents.FloorBreakStartTime set before reset"), GS && GS->GetWorldEventsState().FloorBreakStartTime >= 0.0);

	// Now call ResetAllProgress() -> EVERYTHING must return to initial arrival state!
	QuestSys->ResetAllProgress();

	TestFalse(TEXT("BroodRelease reset to intact after ResetAllProgress"), BroodRelease && BroodRelease->IsReleased());
	if (TestNotNull(TEXT("GameState valid"), GS))
	{
		const FOutpostWorldEventsState& Ev = GS->GetWorldEventsState();
		TestTrue(TEXT("HatchOpenStartTime reset (< 0)"), Ev.HatchOpenStartTime < 0.0);
		TestTrue(TEXT("RaeumerPushStartTime reset (< 0)"), Ev.RaeumerPushStartTime < 0.0);
		TestTrue(TEXT("ClockStartTime reset (< 0)"), Ev.ClockStartTime < 0.0);
		TestTrue(TEXT("BellRingStartTime reset (< 0)"), Ev.BellRingStartTime < 0.0);
		TestEqual(TEXT("BellRingStrikes reset to 0"), static_cast<int32>(Ev.BellRingStrikes), 0);
		TestEqual(TEXT("BellRingSeq reset to 0"), static_cast<int32>(Ev.BellRingSeq), 0);
		TestTrue(TEXT("FloorBreakStartTime reset (< 0)"), Ev.FloorBreakStartTime < 0.0);
		TestTrue(TEXT("SwitchOverrides cleared after ResetAllProgress"), GS->GetSwitchOverrides().IsEmpty());
		TestTrue(TEXT("WorldResetEpoch incremented for client replication"), GS->GetWorldResetEpoch() > EpochBefore);
		TestFalse(TEXT("uhrlicht switch cleared"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("uhrlicht"))));
		TestFalse(TEXT("zeichen switch cleared"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("zeichen"))));
		TestFalse(TEXT("bruch switch cleared"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("bruch"))));
		TestFalse(TEXT("Scene local switch override cleared"), Scene->HasLocalSwitchOverride(FName(TEXT("uhrlicht"))));
		TestFalse(TEXT("Scene switch mesh restored to hidden on server"), TestSwitchComp->IsVisible());

		// Simulate client that previously had uhrlicht visible receiving replicated reset epoch + empty SwitchOverrides!
		Scene->ApplySwitchState(FName(TEXT("uhrlicht")), true);
		TestTrue(TEXT("Simulated client has uhrlicht override before OnRep"), Scene->HasLocalSwitchOverride(FName(TEXT("uhrlicht"))));
		GS->SimulateClientWorldResetRepForTests();
		TestFalse(TEXT("Simulated client cleared uhrlicht override after OnRep"), Scene->HasLocalSwitchOverride(FName(TEXT("uhrlicht"))));
		TestFalse(TEXT("Simulated client restored uhrlicht mesh hidden after OnRep"), TestSwitchComp->IsVisible());
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestEndingNormalPathTest,
	"Outpost.Quest.EndingNormalPathRequiresConfirmedH914",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestEndingNormalPathTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for normal H9-14 ending path"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("DialogSys"), DialogSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();

	const FString PlayerKey = TEXT("NormalEndingHero");
	TestTrue(TEXT("Jump to h9_report"), QuestSys->JumpToQuest(TEXT("h9_report"), PlayerKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost"), QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey));
	TestTrue(TEXT("Complete h9_report_foreman"), QuestSys->CompleteCurrentObjectiveForPlayer(PlayerKey));
	TestTrue(TEXT("Ending is pending after H9 report"), QuestSys->HasPlayerPendingEnding(PlayerKey));
	TestFalse(TEXT("Ending is NOT active before H9-14 finishes"), QuestSys->HasPlayerReachedEnding(PlayerKey));

	// Step line-by-line slowly through H9 closing dialog until H9-14 is active; never trigger early even past 90s cumulative!
	DialogSys->SetAutoAdvanceForPlayer(PlayerKey, false);
	bool bReachedH914 = false;
	for (int32 Guard = 0; Guard < 32; ++Guard)
	{
		FOutpostDialogConversationSnapshot Snap;
		DialogSys->GetConversationSnapshotForPlayer(PlayerKey, Snap);
		// Let any post-finish beat (e.g. 2.6s horizon beat after H9-11) complete cleanly so H9-12..H9-14 appear.
		for (int32 Beat = 0; Beat < 20 && Snap.bInPostFinishBeat; ++Beat)
		{
			DialogSys->Tick(0.25f);
			QuestSys->Tick(0.1f);
			DialogSys->GetConversationSnapshotForPlayer(PlayerKey, Snap);
		}
		if (Snap.ActiveLine.LineId.IsNone())
		{
			break;
		}
		if (Snap.ActiveLine.LineId == FName(TEXT("H9-14")))
		{
			bReachedH914 = true;
			TestFalse(TEXT("Ending still NOT active while H9-14 is speaking"), QuestSys->HasPlayerReachedEnding(PlayerKey));
			DialogSys->AdvanceLineForPlayer(PlayerKey);
			QuestSys->Tick(0.1f);
			break;
		}
		for (int32 t = 0; t < 40; ++t) { QuestSys->Tick(0.25f); } // 10s per line (> 110s total across H9-03..H9-13)
		TestFalse(FString::Printf(TEXT("Ending NOT active before H9-14 (at %s)"), *Snap.ActiveLine.LineId.ToString()),
			QuestSys->HasPlayerReachedEnding(PlayerKey));
		DialogSys->AdvanceLineForPlayer(PlayerKey);
	}

	TestTrue(TEXT("Reached closing line H9-14 on normal path"), bReachedH914);
	TestTrue(TEXT("Confirmed H9-14 completion activates ending cleanly"), QuestSys->HasPlayerReachedEnding(PlayerKey));
	TestFalse(TEXT("Pending ending flag cleared after confirmed H9-14"), QuestSys->HasPlayerPendingEnding(PlayerKey));

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestEndingTwoRecoveryFallbackTest,
	"Outpost.Quest.EndingFallbackOnlyAfterTwoFailedRecoveries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestEndingTwoRecoveryFallbackTest::RunTest(const FString&)
{
	struct FWarningCapture : public FOutputDevice
	{
		TArray<FString> Warnings;
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName&) override
		{
			if (Verbosity == ELogVerbosity::Warning && V)
			{
				Warnings.Add(FString(V));
			}
		}
		bool HasContaining(const TCHAR* Needle) const
		{
			for (const FString& W : Warnings)
			{
				if (W.Contains(Needle, ESearchCase::IgnoreCase))
				{
					return true;
				}
			}
			return false;
		}
	};

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for ending rescue fallback"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("DialogSys"), DialogSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	FWarningCapture Capture;
	if (GLog) { GLog->AddOutputDevice(&Capture); }

	// Case 1: Dialog restarts cleanly on attempts 1 and 2, yet stalls both times -> fallback ONLY after 2nd recovery stalls!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString StallKey = TEXT("TwoRecoveryStallHero");
	TestTrue(TEXT("Jump to h9_report (stall rescue)"), QuestSys->JumpToQuest(TEXT("h9_report"), StallKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost (stall rescue)"), QuestSys->CompleteCurrentObjectiveForPlayer(StallKey));
	TestTrue(TEXT("Complete h9_report_foreman (stall rescue)"), QuestSys->CompleteCurrentObjectiveForPlayer(StallKey));
	DialogSys->SetConversationLogOpenForPlayer(StallKey, true);

	for (int32 i = 0; i < 360; ++i) { QuestSys->Tick(0.25f); } // exact 90.0s -> Recovery 1/2
	if (GLog) { GLog->FlushThreadedLogs(); }
	TestFalse(TEXT("Case 1: 1st stall triggers recovery 1/2, NOT ending"), QuestSys->HasPlayerReachedEnding(StallKey));
	TestTrue(TEXT("Case 1: recovery 1/2 logged warning"), Capture.HasContaining(TEXT("recovery 1/2")));

	for (int32 i = 0; i < 360; ++i) { QuestSys->Tick(0.25f); } // exact +90.0s -> Recovery 2/2
	if (GLog) { GLog->FlushThreadedLogs(); }
	TestFalse(TEXT("Case 1: 2nd stall triggers recovery 2/2, STILL NOT ending"), QuestSys->HasPlayerReachedEnding(StallKey));
	TestTrue(TEXT("Case 1: recovery 2/2 logged warning"), Capture.HasContaining(TEXT("recovery 2/2")));

	for (int32 i = 0; i < 356; ++i) { QuestSys->Tick(0.25f); } // +89.0s -> still waiting
	TestFalse(TEXT("Case 1: waits full 90s after recovery 2/2"), QuestSys->HasPlayerReachedEnding(StallKey));

	for (int32 i = 0; i < 6; ++i) { QuestSys->Tick(0.25f); } // +1.5s -> last-resort fallback!
	if (GLog) { GLog->FlushThreadedLogs(); }
	TestTrue(TEXT("Case 1: last-resort ending activates after 2 failed recoveries"), QuestSys->HasPlayerReachedEnding(StallKey));
	TestTrue(TEXT("Case 1: last-resort fallback emitted warning log"), Capture.HasContaining(TEXT("last-resort ending fallback")));

	// Case 2: Unrecoverable dialog restart (RestartDialogFromLineForPlayer returns false) -> MUST NOT fire on 1st failure;
	//         fires last-resort fallback with warning ONLY on 2nd failed recovery attempt!
	Capture.Warnings.Reset();
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	const FString UnrecKey = TEXT("UnrecoverableDialogHero");
	FOutpostPlayerQuestSaveData PendingSave;
	PendingSave.PlayerKey = UnrecKey;
	PendingSave.bPendingEnding = true;
	PendingSave.bCampaignEnded = false;
	PendingSave.EndingId = FName(TEXT("demo_complete"));
	PendingSave.PendingEndingWaitLineId = FName(TEXT("MISSING_NONEXISTENT_LINE_ID"));
	PendingSave.EndingTitleEn = TEXT("Down Comes Heaven");
	PendingSave.EndingTitleDe = TEXT("Down Comes Heaven");
	TestTrue(TEXT("Case 2: import pending ending with unrecoverable dialog line"), QuestSys->ImportPlayerQuestSave(PendingSave, true));
	TestFalse(TEXT("Case 2: reload/import does NOT activate ending immediately when restart fails"),
		QuestSys->HasPlayerReachedEnding(UnrecKey));

	for (int32 i = 0; i < 360; ++i) { QuestSys->Tick(0.25f); } // exact 90.0s -> failed recovery 1/2
	if (GLog) { GLog->FlushThreadedLogs(); }
	TestFalse(TEXT("Case 2: 1st failed RestartDialogFromLineForPlayer does NOT activate ending"),
		QuestSys->HasPlayerReachedEnding(UnrecKey));
	TestTrue(TEXT("Case 2: 1st failed recovery logged retry warning"), Capture.HasContaining(TEXT("recovery 1/2 failed")));

	for (int32 i = 0; i < 356; ++i) { QuestSys->Tick(0.25f); } // +89.0s -> still waiting before 2nd retry
	TestFalse(TEXT("Case 2: still waiting before 2nd retry"), QuestSys->HasPlayerReachedEnding(UnrecKey));

	for (int32 i = 0; i < 6; ++i) { QuestSys->Tick(0.25f); } // +1.5s -> failed recovery 2/2 -> last-resort fallback!
	if (GLog) { GLog->FlushThreadedLogs(); }
	TestTrue(TEXT("Case 2: 2nd failed RestartDialogFromLineForPlayer activates last-resort ending fallback"),
		QuestSys->HasPlayerReachedEnding(UnrecKey));
	TestTrue(TEXT("Case 2: 2nd failed recovery emitted last-resort warning log"),
		Capture.HasContaining(TEXT("last-resort ending fallback")));

	if (GLog) { GLog->RemoveOutputDevice(&Capture); }
	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P1H2LowerLevelTest,
	"Outpost.Quest.HW1P1_H2LowerLevelCourtyardAndPorterPassage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P1H2LowerLevelTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P1 H2"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("DialogSys"), DialogSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-3800.f, -5500.f, 92.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero spawned"), Hero))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);

	auto CountTag = [World](FName Tag) -> int32
	{
		int32 N = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == Tag) { ++N; }
		}
		return N;
	};

	auto DrainDialogAndCheckLine = [&](FName WantedLineId) -> bool
	{
		bool bSaw = false;
		FOutpostDialogActiveSubtitle Sub;
		for (int32 Guard = 0; Guard < 32 && DialogSys->GetCurrentSubtitleForPlayer(Key, Sub); ++Guard)
		{
			if (Sub.LineId == WantedLineId) { bSaw = true; }
			DialogSys->SkipCurrentLineForPlayer(Key);
		}
		return bSaw;
	};

	// Start H2 -> complete h2_talk_garrity -> h2_clear_rooms active.
	TestTrue(TEXT("Jump to h2_lower_level"), QuestSys->JumpToQuest(FName(TEXT("h2_lower_level")), Key, false));
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	DrainDialogAndCheckLine(NAME_None);

	// 1. Kill 13 lower-level enemies while still in Room 1/2 -> MUST NOT finish h2_clear_rooms or spawn Porter!
	for (int32 k = 0; k < 13; ++k)
	{
		AOutpostEnemy* E = World->SpawnActor<AOutpostEnemy>(
			AOutpostEnemy::StaticClass(), FVector(-3800.f, -4400.f, 92.f), FRotator::ZeroRotator, SpawnParams);
		if (E)
		{
			E->Activate(0, FVector(-3800.f, -4400.f, 92.f));
			E->SetQuestEnemyTag(FName(TEXT("Enemy.H2.LowerLevel")));
			E->RecordDamageContributor(Hero);
			E->ApplyHit(0, E->GetMaxHealth() + 50.f, FVector::ForwardVector, 10.f, Hero);
		}
	}
	QuestSys->Tick(0.05f);
	FOutpostReplicatedQuestSummary Sum;
	TestTrue(TEXT("Summary after 13 Room1/2 kills"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("Still on h2_clear_rooms after 13 kills in Rooms 1-2"), Sum.PrimaryObjectiveId, FName(TEXT("h2_clear_rooms")));
	TestEqual(TEXT("Porter NOT spawned after Room 1-2 kills"), CountTag(FName(TEXT("Enemy.Miniboss.Porter"))), 0);
	TestFalse(TEXT("H2-05 PorterStart NOT triggered in Room 1-2"), DrainDialogAndCheckLine(FName(TEXT("H2-05"))));

	// 2. Wall isolation: Room 1 east edge MUST NOT trigger Room 2 light dialog.
	Hero->SetActorLocation(FVector(-3250.f, -3800.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestFalse(TEXT("H2-03 does NOT bleed through wall into Room 1"), DrainDialogAndCheckLine(FName(TEXT("H2-03"))));

	// Room 2 center triggers H2-03/H2-04, NOT Room 3 breaches or courtyard.
	Hero->SetActorLocation(FVector(-1800.f, -3800.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("H2-03 fires inside Room 2"), DrainDialogAndCheckLine(FName(TEXT("H2-03"))));
	TestFalse(TEXT("breach_0 does NOT fire from Room 2"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_0"))));
	TestFalse(TEXT("breach_3 does NOT fire from Room 2"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_3"))));
	TestEqual(TEXT("Courtyard NOT spawned from Room 2"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 0);

	// Room 2 east edge near doorway MUST NOT bleed into Room 3 breaches.
	Hero->SetActorLocation(FVector(-950.f, -3800.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestFalse(TEXT("breach_3 does NOT bleed across Room 2/3 boundary"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_3"))));
	TestFalse(TEXT("breach_0 does NOT bleed across Room 2/3 boundary"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_0"))));

	// Room 3 triggers breaches + narrow hall ambush, NOT Courtyard fight (even at closest Room 3 north niche!).
	Hero->SetActorLocation(FVector(-500.f, -3200.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestEqual(TEXT("Courtyard NOT triggered through wall from Room 3 closest niche"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 0);

	Hero->SetActorLocation(FVector(-500.f, -3800.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("breach_3 fired in Room 3"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_3"))));
	TestTrue(TEXT("breach_0 fired in Room 3"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_0"))));
	Hero->SetActorLocation(FVector(400.f, -3800.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("breach_1 fired in Room 3 narrow hall"), QuestSys->HasCoreWorldEvent(FName(TEXT("breach_1"))));
	TestEqual(TEXT("Courtyard NOT triggered through wall from Room 3"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 0);

	// HUD counter before Courtyard MUST still show 13 missing Courtyard enemies (12/25, never 12/12).
	TestTrue(TEXT("Summary before Courtyard"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("HUD ProgressRequired includes Courtyard enemies"), Sum.ProgressRequired, 25);
	TestEqual(TEXT("HUD ProgressCurrent before Courtyard shows 13 still missing"), Sum.ProgressCurrent, 12);

	// 3. Enter Room 4 along outer perimeter wall (R=2150, NOT ideal center) -> MUST trigger Courtyard fight!
	Hero->SetActorLocation(FVector(2150.f, 0.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestEqual(TEXT("Courtyard fight spawned 13 enemies from outer perimeter walk"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 13);

	// HW1 Nachtrag P2: EVERY Gallery enemy (Z > 300) MUST spawn on the solid Gallery ring (R in [1700, 2200]), never in thin air!
	int32 GalleryEnemyCount = 0;
	AOutpostEnemy* FallenTestEnemy = nullptr;
	AOutpostEnemy* StuckTestEnemy = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.H2.Courtyard")))
		{
			const FVector Loc = It->GetActorLocation();
			if (Loc.Z > 300.f)
			{
				GalleryEnemyCount++;
				const float RingRadius = FVector2D(Loc.X, Loc.Y).Size();
				TestTrue(*FString::Printf(TEXT("Gallery enemy spawns on solid ring [1700..2200] (got R=%.1f)"), RingRadius),
					RingRadius >= 1700.f && RingRadius <= 2200.f);
			}
			else if (!FallenTestEnemy)
			{
				FallenTestEnemy = *It;
			}
			else if (!StuckTestEnemy)
			{
				StuckTestEnemy = *It;
			}
		}
	}
	TestEqual(TEXT("All 6 Gallery enemies (4 runners + 2 shooters) verified on ring"), GalleryEnemyCount, 6);

	// HW1 Nachtrag P2: Enemy fallen below floor (Z=-600) AND enemy stuck 3x MUST be relocated to a reachable Courtyard spot!
	if (TestNotNull(TEXT("FallenTestEnemy"), FallenTestEnemy) && TestNotNull(TEXT("StuckTestEnemy"), StuckTestEnemy))
	{
		FallenTestEnemy->SetActorLocation(FVector(500.f, 500.f, -600.f), false, nullptr, ETeleportType::TeleportPhysics);
		StuckTestEnemy->SetActorLocation(FVector(1900.f, 0.f, 650.f), false, nullptr, ETeleportType::TeleportPhysics);
		StuckTestEnemy->SetStuckResetCountForTest(3);
		Hero->SetActorLocation(FVector(0.f, 0.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
		// Tick past EncounterRespawnTimer (>= 1.0 s) so RescueUnreachableObjectiveEnemies runs.
		for (int32 t = 0; t < 6; ++t)
		{
			QuestSys->Tick(0.25f);
		}
		TestTrue(TEXT("Fallen Courtyard enemy relocated back onto reachable Courtyard ground"),
			FallenTestEnemy->GetActorLocation().Z >= -50.f && FVector2D(FallenTestEnemy->GetActorLocation().X, FallenTestEnemy->GetActorLocation().Y).Size() <= 2200.f);
		TestTrue(TEXT("3x-stuck Courtyard enemy relocated to Courtyard and stuck counter reset"),
			StuckTestEnemy->GetStuckResetCount() == 0 && StuckTestEnemy->GetActorLocation().Z <= 250.f);
	}

	// Running ahead to Hof zum Porter while Courtyard enemies live MUST NOT complete h2_clear_rooms!
	Hero->SetActorLocation(FVector(-2200.f, 0.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("Summary while Courtyard enemies live"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("Still on h2_clear_rooms when rushing past Courtyard"), Sum.PrimaryObjectiveId, FName(TEXT("h2_clear_rooms")));
	TestEqual(TEXT("Porter NOT spawned while Courtyard enemies live"), CountTag(FName(TEXT("Enemy.Miniboss.Porter"))), 0);

	// 4. Kill 12 of 13 Courtyard enemies -> HUD MUST show exact 1 enemy remaining (24/25) and Porter MUST stay locked (zero tolerance)!
	Hero->SetActorLocation(FVector(1100.f, -1700.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	int32 KilledCourtyard = 0;
	AOutpostEnemy* LastCourtyardEnemy = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.H2.Courtyard")))
		{
			if (KilledCourtyard < 12)
			{
				It->RecordDamageContributor(Hero);
				It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Hero);
				KilledCourtyard++;
			}
			else
			{
				LastCourtyardEnemy = *It;
			}
		}
	}
	QuestSys->Tick(0.05f);
	TestEqual(TEXT("Exactly 1 Courtyard enemy remaining"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 1);
	TestTrue(TEXT("Summary with 1 Courtyard enemy remaining"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("HUD shows 24/25 (exact 1 missing enemy, zero tolerance)"), Sum.ProgressCurrent, 24);
	TestEqual(TEXT("HUD ProgressRequired stays 25"), Sum.ProgressRequired, 25);

	// Kill the last Courtyard enemy -> now 0 remain (25/25), Porter STILL waits until Hof zum Porter!
	if (TestNotNull(TEXT("LastCourtyardEnemy"), LastCourtyardEnemy))
	{
		LastCourtyardEnemy->RecordDamageContributor(Hero);
		LastCourtyardEnemy->ApplyHit(0, LastCourtyardEnemy->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Hero);
	}
	QuestSys->Tick(0.05f);
	TestEqual(TEXT("All Courtyard enemies dead"), CountTag(FName(TEXT("Enemy.H2.Courtyard"))), 0);
	TestTrue(TEXT("Summary after clearing Courtyard on east side"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("HUD shows 25/25 once all Courtyard enemies are dead"), Sum.ProgressCurrent, 25);
	TestEqual(TEXT("Still waits for passage to The Porter"), Sum.PrimaryObjectiveId, FName(TEXT("h2_clear_rooms")));
	TestEqual(TEXT("Porter NOT spawned before reaching Hof zum Porter"), CountTag(FName(TEXT("Enemy.Miniboss.Porter"))), 0);

	// Upper gallery above west side MUST NOT trigger ground passage.
	Hero->SetActorLocation(FVector(-1950.f, 0.f, 692.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("Summary on upper gallery west"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("Upper gallery does NOT trigger ground Hof zum Porter"), Sum.PrimaryObjectiveId, FName(TEXT("h2_clear_rooms")));

	// 5. Reach Hof zum Porter -> completes h2_clear_rooms, triggers PorterStart dialog & spawns Porter!
	Hero->SetActorLocation(FVector(-2200.f, 0.f, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("Summary at Hof zum Porter"), QuestSys->GetPlayerSummary(Key, Sum));
	TestEqual(TEXT("Advanced to h2_kill_porter at Hof zum Porter"), Sum.PrimaryObjectiveId, FName(TEXT("h2_kill_porter")));
	TestEqual(TEXT("Porter spawned ONLY at Hof zum Porter"), CountTag(FName(TEXT("Enemy.Miniboss.Porter"))), 1);
	TestTrue(TEXT("H2-05 PorterStart triggered at Hof zum Porter"), DrainDialogAndCheckLine(FName(TEXT("H2-05"))));

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P2LiftDoorsTest,
	"Outpost.Quest.HW1P2_LiftOwnsAllFourElevatorDoors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P2LiftDoorsTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P2"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Verify h8_down_into_nest.onComplete never directly sets any of the 4 elevator doors.
	const FOutpostQuestDef* H8 = QuestData->FindQuest(FName(TEXT("h8_down_into_nest")));
	if (TestNotNull(TEXT("H8 quest def exists"), H8))
	{
		const TArray<FString> LiftDoors = { TEXT("nest_sperre"), TEXT("nest_einstieg"), TEXT("porter_sperre"), TEXT("nest_ausstieg") };
		for (const FOutpostQuestEffectDef& Eff : H8->OnComplete)
		{
			if (Eff.Type == EOutpostEffectType::SetGate)
			{
				for (const FString& Door : LiftDoors)
				{
					TestFalse(*FString::Printf(TEXT("h8_down_into_nest.onComplete does NOT set_gate %s"), *Door),
						Eff.Target.Equals(Door, ESearchCase::IgnoreCase));
				}
			}
		}
	}

	// 2. Spawn gates + lift, complete H8 -> bottom opens (nest_sperre), top shaft barrier (porter_sperre) stays CLOSED!
	AOutpostGate::SpawnAllGates(World);
	AOutpostLift* Lift = World->SpawnActor<AOutpostLift>(AOutpostLift::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Lift spawned"), Lift))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Lift->InitializeLift(0, nullptr);

	const FString Key = TEXT("HW1P2Hero");
	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_kill_brood_mother"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	TestEqual(TEXT("Lift waiting at bottom after Brood Mother dies"), Lift->GetPhase(), EOutpostLiftPhase::WaitingAtBottom);
	const AOutpostGate* NestSperre = AOutpostGate::FindGate(World, FName(TEXT("nest_sperre")));
	const AOutpostGate* PorterSperre = AOutpostGate::FindGate(World, FName(TEXT("porter_sperre")));
	if (TestNotNull(TEXT("nest_sperre exists"), NestSperre) && TestNotNull(TEXT("porter_sperre exists"), PorterSperre))
	{
		TestTrue(TEXT("Bottom barrier nest_sperre opened by lift"), NestSperre->IsOpen());
		TestFalse(TEXT("Top shaft barrier porter_sperre stays CLOSED while cabin is at bottom"), PorterSperre->IsOpen());
	}

	// 3. Only when lift arrives at top does porter_sperre open (and nest_sperre closes).
	const double T0 = 100.0;
	TestTrue(TEXT("Lift starts trip up"), Lift->StartTripUp(T0));
	if (PorterSperre)
	{
		TestFalse(TEXT("porter_sperre remains CLOSED mid-trip"), PorterSperre->IsOpen());
	}
	Lift->StepLift(T0 + AOutpostLift::DefaultTravelDurationSeconds + 1.0, 0.1f);
	TestEqual(TEXT("Lift arrived at top after travel duration"), Lift->GetPhase(), EOutpostLiftPhase::ArrivedAtTop);
	if (PorterSperre && NestSperre)
	{
		TestTrue(TEXT("porter_sperre opens once cabin arrives at top"), PorterSperre->IsOpen());
		TestFalse(TEXT("nest_sperre closes once cabin is at top"), NestSperre->IsOpen());
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P3PorterAddsTest,
	"Outpost.Quest.HW1P3_PorterAddsOnlyFromBossesJson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P3PorterAddsTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P3"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	const UOutpostData* OutpostData = UOutpostData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("QuestData"), QuestData)
		|| !TestNotNull(TEXT("OutpostData"), OutpostData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Data check: h2_kill_porter in quests.json MUST NOT spawn any Enemy.H2.PorterAdds.
	const FOutpostQuestDef* H2 = QuestData->FindQuest(FName(TEXT("h2_lower_level")));
	if (TestNotNull(TEXT("H2 quest exists"), H2))
	{
		const FOutpostQuestObjectiveDef* KillPorter = H2->Objectives.FindByPredicate(
			[](const FOutpostQuestObjectiveDef& O) { return O.Id == FName(TEXT("h2_kill_porter")); });
		if (TestNotNull(TEXT("h2_kill_porter exists"), KillPorter))
		{
			auto CountQuestAddSpawns = [](const TArray<FOutpostQuestEffectDef>& Effects) -> int32
			{
				int32 N = 0;
				for (const FOutpostQuestEffectDef& E : Effects)
				{
					if (E.Type == EOutpostEffectType::SpawnEnemies && E.EnemyTag.Equals(TEXT("Enemy.H2.PorterAdds"), ESearchCase::IgnoreCase))
					{
						N += FMath::Max(1, E.IntValue);
					}
				}
				return N;
			};
			TestEqual(TEXT("h2_kill_porter.onStart spawns 0 quest adds"), CountQuestAddSpawns(KillPorter->OnStart), 0);
			TestEqual(TEXT("h2_kill_porter.encounterSpawns spawns 0 quest adds"), CountQuestAddSpawns(KillPorter->EncounterSpawns), 0);
			int32 HtAdds = 0;
			for (const FOutpostHealthTriggerDef& Ht : KillPorter->HealthTriggers)
			{
				HtAdds += CountQuestAddSpawns(Ht.Effects);
			}
			TestEqual(TEXT("h2_kill_porter.healthTriggers spawns 0 quest adds"), HtAdds, 0);
		}
	}

	// 2. Boss data check: bosses.json defines exactly 6 Porter adds (2 waves of 3).
	const FOutpostBossDef* PorterDef = OutpostData->FindBossById(TEXT("porter"));
	if (TestNotNull(TEXT("Porter boss def exists"), PorterDef))
	{
		int32 BossAddTotal = 0;
		for (const FOutpostBossAddWaveDef& W : PorterDef->AddWaves)
		{
			BossAddTotal += W.Count;
		}
		TestEqual(TEXT("bosses.json defines exact 6 Porter adds"), BossAddTotal, 6);
	}

	// 3. Live check: starting h2_kill_porter spawns 1 Porter and 0 Enemy.H2.PorterAdds;
	//    damaging Porter past 75% and 40% HP spawns exact 6 Enemy.Miniboss.PorterAdd (never 12).
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-4600.f, 0.f, 92.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero spawned in Porter arena"), Hero))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);
	TestTrue(TEXT("Jump to h2_lower_level"), QuestSys->JumpToQuest(FName(TEXT("h2_lower_level")), Key, false));
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h2_clear_rooms -> h2_kill_porter"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));

	AOutpostEnemy* Porter = nullptr;
	int32 QuestAddCount = 0;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (It->IsStateDead()) continue;
		if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.Miniboss.Porter"))) { Porter = *It; }
		if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.H2.PorterAdds"))) { ++QuestAddCount; }
	}
	TestNotNull(TEXT("Porter spawned"), Porter);
	TestEqual(TEXT("0 Enemy.H2.PorterAdds spawned by quests.json"), QuestAddCount, 0);

	if (Porter)
	{
		// Drive Porter HP below 40% (from behind) to trigger both bosses.json add waves (3 + 3 = 6), and tick quest + boss.
		Porter->RecordDamageContributor(Hero);
		const FVector BackHitDir = Porter->GetActorForwardVector();
		for (int32 Hit = 0; Hit < 30 && Porter->IsAlive() && Porter->GetHealthFraction() > 0.35f; ++Hit)
		{
			Porter->ApplyHit(9, Porter->GetMaxHealth() * 0.08f, BackHitDir, 0.f, Hero);
		}
		TestTrue(TEXT("Porter HP driven below 40% while still alive"), Porter->IsAlive() && Porter->GetHealthFraction() < 0.40f);
		for (int32 i = 0; i < 8; ++i)
		{
			WorldWrapper.TickTestWorld(0.1f);
		}
		int32 BossAddCount = 0;
		QuestAddCount = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (It->IsStateDead()) continue;
			if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.Miniboss.PorterAdd"))) { ++BossAddCount; }
			if (It->GetQuestEnemyTag() == FName(TEXT("Enemy.H2.PorterAdds"))) { ++QuestAddCount; }
		}
		TestEqual(TEXT("Exact 6 Porter adds spawned from bosses.json"), BossAddCount, 6);
		TestEqual(TEXT("Still 0 Enemy.H2.PorterAdds from quests.json after 50% HP"), QuestAddCount, 0);
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P4BossWipeOrderTest,
	"Outpost.Quest.HW1P4_BossWipeResetsQuestBeforeRevive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P4BossWipeOrderTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P4"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	UOutpostRescueSubsystem* RescueSys = UOutpostRescueSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("DialogSys"), DialogSys)
		|| !TestNotNull(TEXT("RescueSys"), RescueSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-2200.f, 1800.f, -2504.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero spawned in Brood Mother arena"), Hero))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);

	auto DrainDialogAndCheckLine = [&](FName WantedLineId) -> bool
	{
		bool bSaw = false;
		FOutpostDialogActiveSubtitle Sub;
		for (int32 Guard = 0; Guard < 32 && DialogSys->GetCurrentSubtitleForPlayer(Key, Sub); ++Guard)
		{
			if (Sub.LineId == WantedLineId) { bSaw = true; }
			DialogSys->SkipCurrentLineForPlayer(Key);
		}
		return bSaw;
	};

	TestTrue(TEXT("Jump to h8_down_into_nest"), QuestSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), Key, false));
	TestTrue(TEXT("Complete h8_enter_nest"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h8_reach_cave -> spawns Brood Mother"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	DrainDialogAndCheckLine(NAME_None);

	AOutpostEnemy* Brood = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother")))
		{
			Brood = *It;
			break;
		}
	}
	if (!TestNotNull(TEXT("Brood Mother spawned"), Brood))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Let spawn protection expire and let Brood Mother engage while Hero is in the cave.
	Hero->SetConversationProtected(false);
	for (int32 i = 0; i < 75 && Hero->IsSpawnProtected(); ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	WorldWrapper.TickTestWorld(0.1f);

	// Engage Brood Mother, trigger 70% HP quest healthTrigger (H8-10), fire egg_group_0, and spawn a stray egg helper.
	Brood->RecordDamageContributor(Hero);
	Brood->ApplyHit(0, Brood->GetMaxHealth() * 0.35f, FVector::ForwardVector, 0.f, Hero);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("70% HP quest healthTrigger fired H8-10 on first attempt"), DrainDialogAndCheckLine(FName(TEXT("H8-10"))));

	QuestSys->TriggerCoreWorldEvent(FName(TEXT("egg_group_0")), false);
	TestTrue(TEXT("egg_group_0 active before wipe"), QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_0"))));

	AOutpostEnemy* StrayEgg = World->SpawnActor<AOutpostEnemy>(
		AOutpostEnemy::StaticClass(), FVector(-2000.f, 1800.f, -2504.f), FRotator::ZeroRotator, SpawnParams);
	if (StrayEgg)
	{
		StrayEgg->Activate(0, FVector(-2000.f, 1800.f, -2504.f));
		StrayEgg->SetQuestEnemyTag(FName(TEXT("Enemy.Boss.BroodEgg")));
	}

	// Simulate lethal wipe inside Brood Mother arena via real TakeDamage, then tick ONLY RescueSys BEFORE QuestSys!
	// Before HW1 P4, RescueSys stood Hero back up first so QuestSys never saw LivingParticipants == 0,
	// leaving FiredHealthTriggers, egg_group_0 and stray eggs stuck.
	Hero->TakeDamage(10000.f, FDamageEvent(), nullptr, Brood);
	TestFalse(TEXT("Hero downed by lethal hit in Brood Mother arena"), Hero->IsAlive());
	RescueSys->ServerTickRescues(0.05f);

	TestTrue(TEXT("Hero stood back up after boss wipe"), Hero->IsAlive());
	TestFalse(TEXT("egg_group_0 reset BEFORE player stood up"), QuestSys->HasCoreWorldEvent(FName(TEXT("egg_group_0"))));
	int32 RemainingEggs = 0;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodEgg")))
		{
			++RemainingEggs;
		}
	}
	TestEqual(TEXT("Stray BroodEgg cleared on arena reset"), RemainingEggs, 0);

	// Re-damaging Brood Mother below 70% HP MUST fire H8-10 again (health trigger lock was reset; advance past 10s line cooldown).
	for (int32 i = 0; i < 45; ++i)
	{
		DialogSys->Tick(0.25f);
	}
	Brood->RecordDamageContributor(Hero);
	Brood->ApplyHit(0, Brood->GetMaxHealth() * 0.35f, FVector::ForwardVector, 0.f, Hero);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("70% HP quest healthTrigger H8-10 fires again on second attempt"), DrainDialogAndCheckLine(FName(TEXT("H8-10"))));

	// HW1 Nachtrag P3: Simultaneous death race — player goes down in the exact same moment the boss dies.
	// Neither the defeated boss nor the quest may reset, while the player MUST still stand back up!
	Hero->SetActorLocation(FVector(-2200.f, 1800.f, -2504.f), false, nullptr, ETeleportType::TeleportPhysics);
	Hero->SetConversationProtected(false);
	for (int32 i = 0; i < 75 && Hero->IsSpawnProtected(); ++i)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	WorldWrapper.TickTestWorld(0.1f);
	// Queue PendingBossResets by downing Hero while Brood Mother is alive & engaged, then immediately kill Brood Mother BEFORE FlushPendingBossResets ticks!
	Hero->TakeDamage(10000.f, FDamageEvent(), nullptr, Brood);
	TestFalse(TEXT("Hero downed during simultaneous boss kill"), Hero->IsAlive());
	Brood->RecordDamageContributor(Hero);
	Brood->ApplyHit(0, Brood->GetMaxHealth() + 5000.f, FVector::ForwardVector, 0.f, Hero);
	if (UOutpostBossComponent* BroodComp = Brood->GetBossComponent())
	{
		TestTrue(TEXT("Brood Mother entered CeilingFall or died before FlushPendingBossResets"),
			!Brood->IsAlive() || BroodComp->IsFallingToDeath() || BroodComp->IsVictoryLocked());
	}
	// Flush PendingBossResets -> MUST NOT resurrect/reset Brood Mother, MUST still stand Hero back up!
	RescueSys->ServerTickRescues(0.05f);
	TestTrue(TEXT("Hero still stood back up after simultaneous boss death"), Hero->IsAlive());
	if (UOutpostBossComponent* BroodComp = Brood->GetBossComponent())
	{
		TestTrue(TEXT("Defeated/falling Brood Mother was NOT reset by simultaneous wipe"),
			!Brood->IsAlive() || BroodComp->IsFallingToDeath() || BroodComp->IsVictoryLocked());
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P7H1StartTest,
	"Outpost.Quest.HW1P7_H1WeaponsDialogGarrityAndLowerLevelGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P7H1StartTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P7"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("DialogSys"), DialogSys)
		|| !TestNotNull(TEXT("NpcSys"), NpcSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	AOutpostGate::SpawnAllGates(World);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Spawn Hero at Soft Landing (-3800, -21200, 892)
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 892.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero spawned at Soft Landing"), Hero))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);
	QuestSys->RegisterOrRestorePlayer(Key);

	auto CollectQueuedAndActiveLineIds = [&]() -> TArray<FName>
	{
		TArray<FName> Ids;
		FOutpostDialogActiveSubtitle Sub;
		for (int32 Guard = 0; Guard < 32 && DialogSys->GetCurrentSubtitleForPlayer(Key, Sub); ++Guard)
		{
			Ids.Add(Sub.LineId);
			DialogSys->SkipCurrentLineForPlayer(Key);
		}
		return Ids;
	};

	// Drain initial H1-01..H1-05 (Chant + Rack)
	CollectQueuedAndActiveLineIds();

	// 1. At spawn (-3800, -21200, 892), NONE of the 3 weapon inspection lines (H1-06/07/08) fire!
	QuestSys->Tick(0.05f);
	const TArray<FName> AtSpawnLines = CollectQueuedAndActiveLineIds();
	TestFalse(TEXT("H1-06 does NOT fire at spawn"), AtSpawnLines.Contains(FName(TEXT("H1-06"))));
	TestFalse(TEXT("H1-07 does NOT fire at spawn"), AtSpawnLines.Contains(FName(TEXT("H1-07"))));
	TestFalse(TEXT("H1-08 does NOT fire at spawn"), AtSpawnLines.Contains(FName(TEXT("H1-08"))));

	// Standing in front of each weapon fires ONLY that weapon's line individually.
	Hero->SetActorLocation(FVector(-4020.f, -20980.f, 892.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	const TArray<FName> SniperLines = CollectQueuedAndActiveLineIds();
	TestTrue(TEXT("H1-06 fires in front of sniper"), SniperLines.Contains(FName(TEXT("H1-06"))));
	TestFalse(TEXT("H1-07 does NOT fire in front of sniper"), SniperLines.Contains(FName(TEXT("H1-07"))));
	TestFalse(TEXT("H1-08 does NOT fire in front of sniper"), SniperLines.Contains(FName(TEXT("H1-08"))));

	Hero->SetActorLocation(FVector(-3800.f, -20980.f, 892.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	const TArray<FName> RifleLines = CollectQueuedAndActiveLineIds();
	TestTrue(TEXT("H1-07 fires in front of rifle"), RifleLines.Contains(FName(TEXT("H1-07"))));
	TestFalse(TEXT("H1-08 does NOT fire in front of rifle"), RifleLines.Contains(FName(TEXT("H1-08"))));

	Hero->SetActorLocation(FVector(-3580.f, -20980.f, 892.f), false, nullptr, ETeleportType::TeleportPhysics);
	QuestSys->Tick(0.05f);
	const TArray<FName> SmgLines = CollectQueuedAndActiveLineIds();
	TestTrue(TEXT("H1-08 fires in front of SMG"), SmgLines.Contains(FName(TEXT("H1-08"))));

	// 2. Garrity is NOT at Nordtor yet during h1_take_rifle, and lower-level gate is CLOSED!
	NpcSys->Tick(0.5f);
	auto FindGarrity = [World]() -> AOutpostNpc*
	{
		for (TActorIterator<AOutpostNpc> It(World); It; ++It)
		{
			if (It->GetNpcId() == FName(TEXT("garrity"))) { return *It; }
		}
		return nullptr;
	};
	TestNull(TEXT("Garrity is NOT at Nordtor during h1_take_rifle"), FindGarrity());
	AOutpostGate* LowerGate = AOutpostGate::FindGate(World, FName(TEXT("sperre_untere_ebene")));
	if (TestNotNull(TEXT("sperre_untere_ebene gate exists"), LowerGate))
	{
		TestFalse(TEXT("Lower level gate stays CLOSED during H1"), LowerGate->IsOpen());
	}

	// 3. Take rifle -> H1-09..H1-14 play FIRST; first monster does NOT spawn while H1-09..H1-14 are running!
	TestTrue(TEXT("Complete h1_take_rifle"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	QuestSys->Tick(0.05f);
	auto CountFirstMonster = [World]() -> int32
	{
		int32 N = 0;
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.H1.FirstMonster"))) { ++N; }
		}
		return N;
	};
	TestEqual(TEXT("First monster does NOT spawn while H1-09..H1-14 are still running"), CountFirstMonster(), 0);
	TestNull(TEXT("Garrity still NOT at Nordtor during h1_first_monster"), FindGarrity());

	// Finish H1-09..H1-14 -> now first monster spawns cleanly with zero H1-09..H1-14 overlap!
	const TArray<FName> DropLines = CollectQueuedAndActiveLineIds();
	TestTrue(TEXT("H1-09 played after taking rifle"), DropLines.Contains(FName(TEXT("H1-09"))));
	TestTrue(TEXT("H1-14 played before drop"), DropLines.Contains(FName(TEXT("H1-14"))));
	QuestSys->Tick(0.05f);
	TestEqual(TEXT("First monster spawns right after H1-14 finishes"), CountFirstMonster(), 1);

	// 4. Advance to h1_clear_forecourt -> NOW Garrity appears at Nordtor; lower gate STILL closed until H2!
	TestTrue(TEXT("Complete h1_first_monster"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	NpcSys->Tick(0.5f);
	TestNull(TEXT("Garrity still NOT at Nordtor during h1_find_squad"), FindGarrity());
	TestTrue(TEXT("Complete h1_find_squad -> h1_clear_forecourt"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	NpcSys->Tick(0.5f);
	TestNotNull(TEXT("Garrity stands at Nordtor when story reaches squad fight"), FindGarrity());
	if (LowerGate)
	{
		TestFalse(TEXT("Lower level gate STILL closed before H2"), LowerGate->IsOpen());
	}

	// Finish H1 -> H2 starts -> talk to Garrity -> lower-level gate OPENS!
	TestTrue(TEXT("Complete h1_clear_forecourt"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h1_raise_sign -> H2 starts"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	if (LowerGate)
	{
		TestFalse(TEXT("Lower level gate closed until Garrity gives H2 order"), LowerGate->IsOpen());
	}
	TestTrue(TEXT("Complete h2_talk_garrity"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	if (LowerGate)
	{
		TestTrue(TEXT("Lower level gate opens for H2"), LowerGate->IsOpen());
	}

	// 5. HW1 Nachtrag P4 (H1 Coop): Player A skips H1-09..H1-14 and kills the first monster while Player B is STILL in H1-09..H1-14.
	//    When Player B finishes H1-14, the recorded early kill MUST be credited so Player B never hangs on h1_first_monster!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	AOutpostCharacter* HeroB = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Coop HeroB spawned"), HeroB))
	{
		const FString KeyB = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(HeroB);
		QuestSys->RegisterOrRestorePlayer(Key, 1);
		QuestSys->RegisterOrRestorePlayer(KeyB, 1);
		TestTrue(TEXT("HeroA completes h1_take_rifle"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
		TestTrue(TEXT("HeroB completes h1_take_rifle"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyB));
		// HeroA skips all H1-09..H1-14 lines so first monster spawns, while HeroB stays in H1-09..H1-14!
		CollectQueuedAndActiveLineIds();
		QuestSys->Tick(0.05f);
		TestEqual(TEXT("First monster spawned once HeroA finished H1-14"), CountFirstMonster(), 1);

		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.H1.FirstMonster")))
			{
				It->RecordDamageContributor(Hero);
				It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Hero);
			}
		}
		QuestSys->Tick(0.05f);

		// Now HeroB finishes H1-09..H1-14 -> TickDeferredObjectiveStarts MUST credit early kill and advance HeroB!
		FOutpostDialogActiveSubtitle SubB;
		for (int32 g = 0; g < 32 && DialogSys->GetCurrentSubtitleForPlayer(KeyB, SubB); ++g)
		{
			DialogSys->SkipCurrentLineForPlayer(KeyB);
		}
		QuestSys->Tick(0.05f);

		FOutpostReplicatedQuestSummary SumB;
		TestTrue(TEXT("HeroB summary valid after finishing H1-14"), QuestSys->GetPlayerSummary(KeyB, SumB));
		TestNotEqual(TEXT("HW1 N4: Coop HeroB does NOT hang on h1_first_monster"),
			SumB.PrimaryObjectiveId, FName(TEXT("h1_first_monster")));
	}

	// 6. HW1 Nachtrag P11: Player runs far ahead down the road BEFORE H1-14 finishes ->
	//    first monster spawns ahead on their path (NOT back at the landing deck) with a visible HUD target!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	if (HeroB) { HeroB->Destroy(); HeroB = nullptr; }
	QuestSys->RegisterOrRestorePlayer(Key, 0);
	TestTrue(TEXT("Complete h1_take_rifle for P11 run-ahead test"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	const FVector FarAheadPos(-3800.f, -14000.f, 92.f);
	Hero->SetActorLocationAndRotation(FarAheadPos, FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	CollectQueuedAndActiveLineIds(); // finishes H1-14 while player is far down the road!
	QuestSys->Tick(0.05f);
	AOutpostEnemy* FirstMonsterAhead = nullptr;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.H1.FirstMonster")))
		{
			FirstMonsterAhead = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("HW1 N11: First monster spawned after H1-14 while player ran ahead"), FirstMonsterAhead))
	{
		TestTrue(TEXT("HW1 N11: First monster spawned ahead on player's path (within 15 m, NOT back at deck)"),
			FVector::Dist2D(FarAheadPos, FirstMonsterAhead->GetActorLocation()) <= 1500.f);
		FOutpostReplicatedQuestSummary SumP11;
		TestTrue(TEXT("Summary readable for h1_first_monster"), QuestSys->GetPlayerSummary(Key, SumP11));
		TestFalse(TEXT("HW1 N11: h1_first_monster is visible in HUD (hideInHud == false)"), SumP11.bHideInHud);
		TestTrue(TEXT("HW1 N11: HUD target points directly at the live first monster"),
			SumP11.bHasTargetLocation && FVector::Dist2D(SumP11.TargetLocation, FirstMonsterAhead->GetActorLocation()) <= 50.f);
	}

	// 7. HW1 Nachtrag P12: Old save positioned behind closed sperre_untere_ebene (e.g. raum2_licht)
	//    MUST relocate cleanly in front of the closed barrier at Nordtor (Y < -6250)!
	if (UOutpostSaveSubsystem* SaveSys = UOutpostSaveSubsystem::Find(World))
	{
		const FString OldSaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames/OutpostHW1N12_") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
		SaveSys->SetStorageDirectoryOverrideForTests(OldSaveDir);
		SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
		SaveSys->SetWorldPlaceInMemory(FVector(-1800.f, -3800.f, 92.f), 0.f, FName(TEXT("raum2_licht")));
		if (LowerGate)
		{
			LowerGate->SetOpen(false);
		}
		if (AOutpostGameMode* GM = World->SpawnActor<AOutpostGameMode>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams))
		{
			FTransform SafeXform;
			GM->FindSafeSpawnTransform(Hero, 0, SafeXform);
			TestTrue(TEXT("HW1 N12: Old save behind closed sperre_untere_ebene spawns in front at Nordtor (Y < -6250)"),
				SafeXform.GetLocation().Y < -6250.f && FVector::Dist2D(SafeXform.GetLocation(), FVector(-3800.f, -6650.f, 95.f)) < 400.f);
			GM->Destroy();
		}
		IFileManager::Get().DeleteDirectory(*OldSaveDir, false, true);
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestHW1P8H7OrderAndAftermathTest,
	"Outpost.Quest.HW1P8_H7CalderDeathAfterPatienceSalvoAndSafeAftermath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostQuestHW1P8H7OrderAndAftermathTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P8"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	const UOutpostDialogData* DialogData = UOutpostDialogData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("DialogSys"), DialogSys)
		|| !TestNotNull(TEXT("QuestData"), QuestData)
		|| !TestNotNull(TEXT("DialogData"), DialogData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	// 1. Data check: H7-15..H7-27 (Dialog.H7.Aftermath) are SafeConversation, and h7_bring_calder_rifle is at the South Wall ("Calder").
	TArray<const FOutpostDialogLineDef*> AftermathLines;
	DialogData->FindLinesByTrigger(TEXT("Dialog.H7.Aftermath"), AftermathLines);
	TestEqual(TEXT("Dialog.H7.Aftermath has all 13 lines (H7-15..H7-27)"), AftermathLines.Num(), 13);
	for (const FOutpostDialogLineDef* L : AftermathLines)
	{
		TestEqual(FString::Printf(TEXT("%s uses SafeConversation mode"), *L->Id.ToString()),
			L->SceneMode, EOutpostDialogSceneMode::SafeConversation);
		TestFalse(FString::Printf(TEXT("%s has radio=false so it stays inside the same SafeConversation"), *L->Id.ToString()),
			L->bRadio);
	}
	const FOutpostQuestDef* H7 = QuestData->FindQuest(FName(TEXT("h7_great_wave")));
	if (TestNotNull(TEXT("H7 quest exists"), H7))
	{
		const FOutpostQuestObjectiveDef* BringObj = H7->Objectives.FindByPredicate(
			[](const FOutpostQuestObjectiveDef& O) { return O.Id == FName(TEXT("h7_bring_calder_rifle")); });
		if (TestNotNull(TEXT("h7_bring_calder_rifle exists"), BringObj))
		{
			TestEqual(TEXT("h7_bring_calder_rifle takes place at South Wall marker 'Calder'"), BringObj->MarkerName, FString(TEXT("Calder")));
			TestTrue(TEXT("h7_bring_calder_rifle Y coordinate is at South Wall (> 5000)"), BringObj->Location.Y > 5000.f);
		}
	}

	// 2. Runtime order check: Stage 2 resume does NOT fire H7-10..H7-13 yet; first kill with Patience fires H7-09 THEN H7-10..H7-13!
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(1400.f, 1400.f, 292.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(
		AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero"), Hero) || !TestNotNull(TEXT("PS"), PS))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Hero->SetPlayerState(PS);
	if (UOutpostInventoryComponent* Inv = PS->GetInventory())
	{
		Inv->InitializeLoadout(TEXT("HW1P8Hero"), false);
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);

	auto CollectLineIds = [&]() -> TArray<FName>
	{
		TArray<FName> Ids;
		FOutpostDialogActiveSubtitle Sub;
		for (int32 Guard = 0; Guard < 32 && DialogSys->GetCurrentSubtitleForPlayer(Key, Sub); ++Guard)
		{
			Ids.Add(Sub.LineId);
			DialogSys->SkipCurrentLineForPlayer(Key);
		}
		return Ids;
	};

	TestTrue(TEXT("Jump to h7_great_wave"), QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), Key, false));
	TestTrue(TEXT("Complete h7_hold_gate -> h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	CollectLineIds();

	// Take Patience -> resumes Stage 2; H7-10..H7-13 MUST NOT have fired during warning!
	TestTrue(TEXT("Complete h7_take_patience -> resumes Stage 2"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	QuestSys->Tick(0.25f);
	const TArray<FName> OnTakeLines = CollectLineIds();
	TestFalse(TEXT("H7-10 Calder death did NOT fire before first Patience salvo"), OnTakeLines.Contains(FName(TEXT("H7-10"))));
	TestFalse(TEXT("H7-13 did NOT fire before first Patience salvo"), OnTakeLines.Contains(FName(TEXT("H7-13"))));

	// Advance past Stage 2 warning until a Stage 3 wave enemy spawns.
	AOutpostEnemy* Stage3Enemy = nullptr;
	for (int32 t = 0; t < 40 && !Stage3Enemy; ++t)
	{
		QuestSys->Tick(0.25f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Wave.Stage3")))
			{
				Stage3Enemy = *It;
				break;
			}
		}
	}
	TestFalse(TEXT("H7-10 STILL has not fired before first Patience salvo"), CollectLineIds().Contains(FName(TEXT("H7-10"))));

	if (TestNotNull(TEXT("Stage 3 enemy spawned"), Stage3Enemy))
	{
		// HW1 Nachtrag P5: First SALVO fired with Patience (0 enemies killed!) MUST trigger H7-09 + H7-10..13
		// for ALL wave participants (including coop teammate HeroB)!
		AOutpostCharacter* HeroB = World->SpawnActor<AOutpostCharacter>(
			AOutpostCharacter::StaticClass(), FVector(-1300.f, 5700.f, 92.f), FRotator::ZeroRotator, SpawnParams);
		const FString KeyB = HeroB ? UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(HeroB) : FString();
		if (HeroB)
		{
			FOutpostPlayerQuestSaveData SnapForB;
			if (QuestSys->ExportPlayerQuestSave(Key, SnapForB))
			{
				SnapForB.PlayerKey = KeyB;
				QuestSys->ImportPlayerQuestSave(SnapForB, /*bApplyWorldState=*/false);
			}
			FOutpostDialogActiveSubtitle SubB;
			for (int32 g = 0; g < 32 && DialogSys->GetCurrentSubtitleForPlayer(KeyB, SubB); ++g)
			{
				DialogSys->SkipCurrentLineForPlayer(KeyB);
			}
		}

		Hero->SelectWeaponForTest(0); // Patience is equipped in slot 0 after h7_take_patience
		WorldWrapper.TickTestWorld(0.5f); // let weapon swap settle
		QuestSys->Tick(0.05f); // baseline Patience magazine observation
		const int32 MagBefore = Hero->GetMagazine();
		Hero->ServerShootForTest(0, Hero->GetActorLocation() + FVector(1000.f, 0.f, 0.f));
		TestTrue(TEXT("Patience fired a real salvo shot without killing any enemy"), Hero->GetMagazine() < MagBefore);
		QuestSys->Tick(0.05f);

		const TArray<FName> SalvoLines = CollectLineIds();
		const int32 Idx09 = SalvoLines.IndexOfByKey(FName(TEXT("H7-09")));
		const int32 Idx10 = SalvoLines.IndexOfByKey(FName(TEXT("H7-10")));
		const int32 Idx13 = SalvoLines.IndexOfByKey(FName(TEXT("H7-13")));
		TestTrue(TEXT("H7-09 fired on first Patience salvo (no kill needed)"), Idx09 != INDEX_NONE);
		TestTrue(TEXT("H7-10 fired after H7-09"), Idx10 != INDEX_NONE && Idx10 > Idx09);
		TestTrue(TEXT("H7-13 fired after H7-10"), Idx13 != INDEX_NONE && Idx13 > Idx10);
		if (HeroB)
		{
			TArray<FName> LinesB;
			FOutpostDialogActiveSubtitle SubB;
			for (int32 g = 0; g < 32 && DialogSys->GetCurrentSubtitleForPlayer(KeyB, SubB); ++g)
			{
				LinesB.Add(SubB.LineId);
				DialogSys->SkipCurrentLineForPlayer(KeyB);
			}
			TestTrue(TEXT("Coop teammate HeroB also receives H7-09 on Patience salvo"), LinesB.Contains(FName(TEXT("H7-09"))));
			TestTrue(TEXT("Coop teammate HeroB also receives H7-10..13 Calder death"), LinesB.Contains(FName(TEXT("H7-10"))) && LinesB.Contains(FName(TEXT("H7-13"))));
		}
	}

	// 3. Complete h7_hold_south_wall and h7_bring_calder_rifle -> Dialog.H7.Aftermath opens in SafeConversation mode!
	//    HW1 Nachtrag P10: Ovid, Garrity, AND Tully stay at the South Wall until H7-27 finishes,
	//    and radio static plays as an audio cue when H7-27 begins (without breaking SafeConversation!).
	UOutpostNpcSubsystem* NpcSys = UOutpostNpcSubsystem::Find(World);
	TestTrue(TEXT("Complete h7_hold_south_wall"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	CollectLineIds();
	TestTrue(TEXT("Complete h7_bring_calder_rifle -> triggers Dialog.H7.Aftermath"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("H7-15..H7-27 runs in calm SafeConversation mode"), DialogSys->IsPlayerInSafeConversation(Key));
	if (NpcSys)
	{
		AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Fertig);
		NpcSys->Tick(0.5f);
		auto IsNpcAtSouthWall = [World](FName WantedId) -> bool
		{
			for (TActorIterator<AOutpostNpc> It(World); It; ++It)
			{
				if (It->GetNpcId() == WantedId && It->GetActorLocation().Y > 5000.f)
				{
					return true;
				}
			}
			return false;
		};
		TestTrue(TEXT("HW1 N10: Ovid stays at South Wall during H7-15..H7-27"), IsNpcAtSouthWall(FName(TEXT("ovid"))));
		TestTrue(TEXT("HW1 N10: Garrity stays at South Wall during H7-15..H7-27"), IsNpcAtSouthWall(FName(TEXT("garrity"))));
		TestTrue(TEXT("HW1 N10: Tully stands with them at South Wall during H7-15..H7-27"), IsNpcAtSouthWall(FName(TEXT("tully"))));
	}
	// Advance through H7-15..H7-27 -> radio static audio event fires for H7-27!
	const TArray<FName> AftermathPlayed = CollectLineIds();
	TestTrue(TEXT("HW1 N10: H7-27 played in the same Aftermath conversation"), AftermathPlayed.Contains(FName(TEXT("H7-27"))));
	const bool bStaticPlayed = QuestSys->GetTriggeredWorldEvents().ContainsByPredicate(
		[](const FOutpostTriggeredWorldEvent& Ev) { return Ev.EventName == FName(TEXT("sound:h7_27_radio_static")); });
	TestTrue(TEXT("HW1 N10: Radio static audio cue played for H7-27"), bStaticPlayed);

	// 4. HW1 Nachtrag P5 fallback: If NOBODY fires Patience during Stage 2, H7-10..H7-13 MUST still fire before H7-14 (WITHOUT H7-09)!
	QuestSys->ResetAllProgress();
	DialogSys->ResetDialogState();
	TestTrue(TEXT("Jump to h7_great_wave for no-Patience fallback"), QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), Key, false));
	TestTrue(TEXT("Complete h7_hold_gate"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	TestTrue(TEXT("Complete h7_take_patience"), QuestSys->CompleteCurrentObjectiveForPlayer(Key));
	CollectLineIds();
	// Switch AWAY from Patience so player never fires Patience, then finish Stage 2 by clearing all Stage 3 wave enemies!
	Hero->SelectWeaponForTest(1);
	for (int32 t = 0; t < 200; ++t)
	{
		QuestSys->Tick(0.25f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(TEXT("Enemy.Wave.Stage3")))
			{
				It->RecordDamageContributor(Hero);
				It->ApplyHit(0, It->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, Hero);
			}
		}
		FOutpostReplicatedQuestSummary S;
		if (QuestSys->GetPlayerSummary(Key, S) && S.PrimaryObjectiveId == FName(TEXT("h7_bring_calder_rifle")))
		{
			break;
		}
	}
	const TArray<FName> FallbackLines = CollectLineIds();
	const int32 Fb10 = FallbackLines.IndexOfByKey(FName(TEXT("H7-10")));
	const int32 Fb13 = FallbackLines.IndexOfByKey(FName(TEXT("H7-13")));
	const int32 Fb14 = FallbackLines.IndexOfByKey(FName(TEXT("H7-14")));
	TestFalse(TEXT("No-Patience fallback omits H7-09"), FallbackLines.Contains(FName(TEXT("H7-09"))));
	TestTrue(TEXT("No-Patience fallback STILL plays H7-10..H7-13"), Fb10 != INDEX_NONE && Fb13 != INDEX_NONE && Fb13 > Fb10);
	TestTrue(TEXT("No-Patience fallback plays H7-10..H7-13 strictly BEFORE H7-14"), Fb14 == INDEX_NONE || Fb13 < Fb14);

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBossHW1P9FirstScreamH812Test,
	"Outpost.Boss.HW1P9_BroodFirstScreamTriggersH812",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostBossHW1P9FirstScreamH812Test::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P9"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	const UOutpostData* OutpostData = UOutpostData::Find(World);
	if (!TestNotNull(TEXT("DialogSys"), DialogSys) || !TestNotNull(TEXT("OutpostData"), OutpostData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FOutpostBossDef* BroodDef = OutpostData->FindBossById(TEXT("broodmother"));
	if (!TestNotNull(TEXT("Brood Mother boss def exists"), BroodDef))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	TestEqual(TEXT("Brood Mother defines 3 phases"), BroodDef->Phases.Num(), 3);
	TestTrue(TEXT("Phase 1 active"), BroodDef->Phases[0].Active);
	TestFalse(TEXT("Phase 2 stays inactive (game-design.md)"), BroodDef->Phases[1].Active);
	TestFalse(TEXT("Phase 3 stays inactive (game-design.md)"), BroodDef->Phases[2].Active);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(-2200.f, 1800.f, -2504.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostEnemy* Brood = World->SpawnActor<AOutpostEnemy>(
		AOutpostEnemy::StaticClass(), FVector(-2200.f, 1800.f, -2600.f), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero"), Hero) || !TestNotNull(TEXT("Brood"), Brood))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);
	const int32 BroodBossIdx = OutpostData->FindBossIndexById(TEXT("broodmother"));
	Brood->Activate(0, FVector(-2200.f, 1800.f, -2600.f));
	UOutpostBossComponent* BossComp = Brood->GetBossComponent();
	if (!TestNotNull(TEXT("BossComp"), BossComp) || !TestTrue(TEXT("Configure Brood Mother"), BossComp->ConfigureForBoss(BroodBossIdx)))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	auto DrainAndCheckH812 = [&]() -> bool
	{
		bool bSaw = false;
		FOutpostDialogActiveSubtitle Sub;
		for (int32 Guard = 0; Guard < 16 && DialogSys->GetCurrentSubtitleForPlayer(Key, Sub); ++Guard)
		{
			if (Sub.LineId == FName(TEXT("H8-12"))) { bSaw = true; }
			DialogSys->SkipCurrentLineForPlayer(Key);
		}
		return bSaw;
	};

	// 1. First scream triggers H8-12 ("Rocks! Get behind the rocks!").
	TestTrue(TEXT("Trigger first brood_scream"), BossComp->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector) != 0);
	TestTrue(TEXT("H8-12 warning callout fired on first scream"), DrainAndCheckH812());

	// 2. Second scream in same attempt does NOT repeat H8-12.
	TestTrue(TEXT("Trigger second brood_scream"), BossComp->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector) != 0);
	TestFalse(TEXT("H8-12 does NOT spam on second scream"), DrainAndCheckH812());

	// 3. After encounter reset, first scream of the retry fires H8-12 again (advance past 10s line cooldown).
	BossComp->ResetBossEncounter();
	for (int32 i = 0; i < 45; ++i)
	{
		DialogSys->Tick(0.25f);
	}
	TestTrue(TEXT("Trigger first brood_scream after reset"), BossComp->TriggerBroodAttackForTest(TEXT("brood_scream"), FVector::ForwardVector) != 0);
	TestTrue(TEXT("H8-12 fires again on first scream of fresh attempt"), DrainAndCheckH812());

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDialogHW1P10CalloutsTest,
	"Outpost.Dialog.HW1P10_CalloutsR01R02R04R05AndCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostDialogHW1P10CalloutsTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P10"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(World);
	UOutpostRescueSubsystem* RescueSys = UOutpostRescueSubsystem::Find(World);
	if (!TestNotNull(TEXT("DialogSys"), DialogSys) || !TestNotNull(TEXT("RescueSys"), RescueSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(
		AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(
		AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Hero"), Hero) || !TestNotNull(TEXT("PS"), PS))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Hero->SetPlayerState(PS);
	UOutpostInventoryComponent* Inv = PS->GetInventory();
	if (!TestNotNull(TEXT("Inventory"), Inv))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Hero);
	Inv->InitializeLoadout(Key, false);
	DialogSys->ResetDialogState();

	auto AdvancePastCalloutCooldown = [&]()
	{
		for (int32 i = 0; i < 250; ++i)
		{
			DialogSys->Tick(0.25f); // 62.5 s > 60 s global callout cooldown
		}
	};

	auto PopPlayerLine = [&]() -> FName
	{
		FOutpostDialogActiveSubtitle Sub;
		if (DialogSys->GetCurrentSubtitleForPlayer(Key, Sub) && Sub.IsActive())
		{
			const FName Id = Sub.LineId;
			if (Sub.bCallout)
			{
				DialogSys->SkipCurrentLine();
			}
			else
			{
				DialogSys->SkipCurrentLineForPlayer(Key);
			}
			return Id;
		}
		return NAME_None;
	};

	// 1. R-01: Player revived -> Wick says R-01; immediate second revive respects 60s cooldown (does not spam).
	RescueSys->CompleteReviveOnServer(Hero, FVector(0.f, 0.f, 100.f), true);
	TestEqual(TEXT("R-01 fires when player is revived"), PopPlayerLine(), FName(TEXT("R-01")));

	RescueSys->CompleteReviveOnServer(Hero, FVector(0.f, 0.f, 100.f), true);
	TestEqual(TEXT("R-01 suppressed within 60s callout cooldown"), PopPlayerLine(), NAME_None);

	// 2. R-02 (HW1 Nachtrag P7 real path): During H7 wave, when an enemy approaches Dunmore,
	//    he goes down briefly once, calls R-02, NEVER dies, and stands back up after a few seconds!
	AdvancePastCalloutCooldown();
	AOutpostNpc* Dunmore = World->SpawnActor<AOutpostNpc>(
		AOutpostNpc::StaticClass(), FVector(200.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostEnemy* WaveThreat = World->SpawnActor<AOutpostEnemy>(
		AOutpostEnemy::StaticClass(), FVector(500.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Dunmore spawned"), Dunmore) && TestNotNull(TEXT("Nearby wave enemy spawned"), WaveThreat))
	{
		FOutpostNpcDef DunmoreDef;
		DunmoreDef.Id = FName(TEXT("dunmore"));
		DunmoreDef.DisplayName = TEXT("Dunmore");
		Dunmore->InitializeWorker(DunmoreDef, nullptr);
		WaveThreat->Activate(0, FVector(500.f, 0.f, 100.f));

		FOutpostNpcLimitsDef Limits;
		TArray<FVector> PlayerLocs;
		// Calm world (bWaveActive=false) -> Dunmore does NOT drop.
		Dunmore->StepServerBrain(0.3f, Limits, PlayerLocs, /*bWaveActive=*/false);
		TestFalse(TEXT("Dunmore stays upright outside H7 wave"), Dunmore->IsDunmoreTemporarilyDowned());

		// Active H7 wave with nearby enemy -> Dunmore drops once, calls R-02, stays alive!
		Dunmore->StepServerBrain(0.3f, Limits, PlayerLocs, /*bWaveActive=*/true);
		TestTrue(TEXT("Dunmore drops briefly when wave enemy approaches"), Dunmore->IsDunmoreTemporarilyDowned());
		TestTrue(TEXT("Dunmore NEVER dies"), Dunmore->IsAlive());
		FOutpostDialogActiveSubtitle GlobalSub;
		TestTrue(TEXT("R-02 fires when Dunmore goes down in H7 wave"),
			DialogSys->GetCurrentSubtitle(GlobalSub) && GlobalSub.LineId == FName(TEXT("R-02")));
		DialogSys->SkipCurrentLine();

		// After recovery seconds -> Dunmore stands back up and does not trigger a second time in the same wave!
		for (int32 s = 0; s < 22; ++s)
		{
			Dunmore->StepServerBrain(0.25f, Limits, PlayerLocs, /*bWaveActive=*/true);
		}
		TestFalse(TEXT("Dunmore stood back up after a few seconds"), Dunmore->IsDunmoreTemporarilyDowned());
		TestTrue(TEXT("Dunmore still alive after standing up"), Dunmore->IsAlive());
		Dunmore->StepServerBrain(0.3f, Limits, PlayerLocs, /*bWaveActive=*/true);
		TestFalse(TEXT("Dunmore does not drop a second time in the same wave"), Dunmore->IsDunmoreTemporarilyDowned());
		WaveThreat->Destroy();
	}

	// 3. R-04: First weapon soul rise (>= 100 soul -> Common) triggers Ovid's R-04 (and respects quest line suppression!).
	AdvancePastCalloutCooldown();
	const TArray<FOutpostEquippedSlotEntry>& Equipped = Inv->GetEquippedItems();
	if (TestTrue(TEXT("Hero has equipped starter weapon"), !Equipped.IsEmpty()))
	{
		const int64 WepId = Equipped[0].Item.InstanceId;
		TestEqual(TEXT("Grant 100 soul for 1st weapon soul rise"),
			Inv->AddSoul(WepId, 100), EOutpostInventoryOpResult::Success);
		TestEqual(TEXT("R-04 fires on 1st weapon soul rise"), PopPlayerLine(), FName(TEXT("R-04")));

		// 4. R-05: Second weapon soul rise (>= 400 soul -> Uncommon) after cooldown triggers Ovid's R-05!
		AdvancePastCalloutCooldown();
		TestEqual(TEXT("Grant +300 soul for 2nd weapon soul rise"),
			Inv->AddSoul(WepId, 300), EOutpostInventoryOpResult::Success);
		TestEqual(TEXT("R-05 fires on 2nd weapon soul rise"), PopPlayerLine(), FName(TEXT("R-05")));
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPerfHW1P11BossListThrottledScansAndHudTest,
	"Outpost.Perf.HW1P11_BossListThrottledScansAndSingleHudPass",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostPerfHW1P11BossListThrottledScansAndHudTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create world for HW1 P11"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	if (!TestNotNull(TEXT("World valid"), World))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const UOutpostData* Data = UOutpostData::Find(World);
	const int32 PorterBossIdx = Data ? Data->FindBossIndexById(TEXT("porter")) : INDEX_NONE;
	if (!TestTrue(TEXT("Porter boss def exists"), PorterBossIdx != INDEX_NONE))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// 1. Active boss registry (replaces per-frame TActorIterator<AActor> in AmbientDrones & Traffic).
	TestEqual(TEXT("No registered bosses before spawn"), UOutpostBossComponent::GetRegisteredBossCount(World), 0);
	TestFalse(TEXT("HasAnyEngagedBoss false before spawn"), UOutpostBossComponent::HasAnyEngagedBoss(World));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Porter = World->SpawnActor<AOutpostEnemy>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned Porter enemy"), Porter))
	{
		Porter->Activate(0, FVector(0.f, 0.f, 100.f));
		UOutpostBossComponent* BossComp = Porter->GetBossComponent();
		if (TestNotNull(TEXT("Porter has boss component"), BossComp))
		{
			TestTrue(TEXT("Configure Porter boss component"), BossComp->ConfigureForBoss(PorterBossIdx));
			TestEqual(TEXT("Active boss registered in small boss list"), UOutpostBossComponent::GetRegisteredBossCount(World), 1);

			TArray<UOutpostBossComponent*> ActiveBosses;
			UOutpostBossComponent::GetActiveBosses(World, ActiveBosses);
			TestEqual(TEXT("GetActiveBosses returns exact 1 active boss"), ActiveBosses.Num(), 1);
			TestFalse(TEXT("Unengaged boss reports HasAnyEngagedBoss = false"), UOutpostBossComponent::HasAnyEngagedBoss(World));

			TestTrue(TEXT("Engage Porter"), BossComp->ForceStartChargeForTest(FVector::ForwardVector));
			TestTrue(TEXT("Engaged boss reports HasAnyEngagedBoss = true"), UOutpostBossComponent::HasAnyEngagedBoss(World));

			// 2. Single-pass HUD enemy scan: populates boss bar AND map markers in 1 AOutpostEnemy pass.
			APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(FVector(-400.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
			if (TestNotNull(TEXT("PC spawned"), PC) && TestNotNull(TEXT("Hero spawned"), Hero))
			{
				PC->Possess(Hero);
				FActorSpawnParameters HudParams = SpawnParams;
				HudParams.Owner = PC;
				AOutpostHUD* Hud = World->SpawnActor<AOutpostHUD>(FVector::ZeroVector, FRotator::ZeroRotator, HudParams);
				if (TestNotNull(TEXT("HUD spawned"), Hud))
				{
					Hud->PlayerOwner = PC;
					Hud->RefreshSnapshotForTest(0.016f);
					TestEqual(TEXT("HUD UpdateSnapshot iterates AOutpostEnemy in a single pass"), Hud->GetLastSnapshotEnemyScanPasses(), 1);
					TestTrue(TEXT("Single-pass HUD detects nearby active boss"), Hud->GetSnapshot().bHasBoss);
					TestEqual(TEXT("Single-pass HUD identifies The Porter"),
						static_cast<uint8>(Hud->GetSnapshot().BossKind), static_cast<uint8>(EOutpostBossKind::Porter));
				}
			}

			// HW1 Nachtrag P9: Killing the boss MUST remove it from the active boss list (and stay removed even on state rep),
			// while an encounter restart re-registers it!
			Porter->ApplyHit(0, Porter->GetMaxHealth() + 5000.f, FVector::ForwardVector, 0.f, Hero);
			TestFalse(TEXT("Porter is dead after lethal hit"), Porter->IsAlive());
			TestEqual(TEXT("Dead boss unregistered from active boss list"), UOutpostBossComponent::GetRegisteredBossCount(World), 0);
			TestFalse(TEXT("HasAnyEngagedBoss false after boss dies"), UOutpostBossComponent::HasAnyEngagedBoss(World));
			TArray<UOutpostBossComponent*> BossesWhileDead;
			UOutpostBossComponent::GetActiveBosses(World, BossesWhileDead);
			TestEqual(TEXT("GetActiveBosses omits dead boss"), BossesWhileDead.Num(), 0);

			BossComp->ResetBossEncounter();
			TestTrue(TEXT("ResetBossEncounter revives boss"), Porter->IsAlive());
			TestEqual(TEXT("Restarted boss is re-registered in active boss list"), UOutpostBossComponent::GetRegisteredBossCount(World), 1);
		}

		Porter->Destroy();
		TestEqual(TEXT("Destroyed boss removed from active boss list"), UOutpostBossComponent::GetRegisteredBossCount(World), 0);
		TestFalse(TEXT("HasAnyEngagedBoss false after boss destroyed"), UOutpostBossComponent::HasAnyEngagedBoss(World));
	}

	// 3. Boss-wipe scan throttled to at most 4x/sec at 60 FPS.
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->ResetAllProgress();
		const int32 BeforeWipeScans = QuestSys->GetBossWipeScanCount();
		for (int32 i = 0; i < 60; ++i)
		{
			QuestSys->Tick(1.f / 60.f);
		}
		const int32 WipeScansPerSec = QuestSys->GetBossWipeScanCount() - BeforeWipeScans;
		TestTrue(TEXT("Boss wipe scan runs 1..4 times per second at 60 FPS"), WipeScansPerSec >= 1 && WipeScansPerSec <= 4);
	}

	// 4. Patrol target scan throttled to at most 4x/sec at 60 FPS.
	AOutpostNpc* Patrol = World->SpawnActor<AOutpostNpc>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Patrol NPC spawned"), Patrol))
	{
		FOutpostPatrolSquadDef SquadDef;
		SquadDef.Id = FName(TEXT("perf_squad"));
		FOutpostPatrolMemberDef MemberDef;
		MemberDef.Id = FName(TEXT("perf_member"));
		MemberDef.Callsign = TEXT("Perf1");
		FOutpostPatrolRouteDef RouteDef;
		RouteDef.Id = FName(TEXT("perf_route"));
		RouteDef.SpawnPoint = FVector(0.f, 0.f, 100.f);
		FOutpostPatrolWaypointDef Wp0;
		Wp0.Pos = FVector(0.f, 0.f, 100.f);
		Wp0.RestSeconds = 1.f;
		FOutpostPatrolWaypointDef Wp1;
		Wp1.Pos = FVector(500.f, 0.f, 100.f);
		Wp1.RestSeconds = 1.f;
		RouteDef.Waypoints.Add(Wp0);
		RouteDef.Waypoints.Add(Wp1);
		Patrol->InitializePatrolSoldier(SquadDef, MemberDef, RouteDef, 0, 1);

		FOutpostNpcLimitsDef Limits;
		TArray<FVector> PlayerLocs;
		for (int32 i = 0; i < 60; ++i)
		{
			Patrol->StepServerBrain(1.f / 60.f, Limits, PlayerLocs, false);
		}
		const int32 PatrolScansPerSec = Patrol->GetPatrolTargetScanCount();
		TestTrue(TEXT("Patrol target scan runs 1..4 times per second at 60 FPS"), PatrolScansPerSec >= 1 && PatrolScansPerSec <= 4);
	}

	// 5. Traffic gate-combat scan throttled to at most 4x/sec at 60 FPS.
	if (UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World))
	{
		IConsoleVariable* ForceFertigVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.Traffic.ForceFertig"));
		const int32 PrevForceFertig = ForceFertigVar ? ForceFertigVar->GetInt() : 0;
		if (ForceFertigVar)
		{
			ForceFertigVar->Set(1, ECVF_SetByCode);
		}
		const int32 BeforeGateScans = Traffic->GetGateCombatScanCount();
		for (int32 i = 0; i < 60; ++i)
		{
			Traffic->Tick(1.f / 60.f);
		}
		const int32 GateScansPerSec = Traffic->GetGateCombatScanCount() - BeforeGateScans;
		if (ForceFertigVar)
		{
			ForceFertigVar->Set(PrevForceFertig, ECVF_SetByCode);
		}
		TestTrue(TEXT("Traffic gate-combat scan runs 1..4 times per second at 60 FPS"), GateScansPerSec >= 1 && GateScansPerSec <= 4);
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

#endif
