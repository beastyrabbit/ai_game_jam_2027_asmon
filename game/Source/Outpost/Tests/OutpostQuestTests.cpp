#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "EngineUtils.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostEvents.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostQuest.h"
#include "OutpostScene.h"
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
	TestEqual(TEXT("dialog.json contains all 141 lines from sprechzeilen.md"), DialogFile.Lines.Num(), 141);
	for (const FOutpostDialogLineDef& Line : DialogFile.Lines)
	{
		TestFalse(FString::Printf(TEXT("Dialog %s has non-empty English text"), *Line.Id.ToString()), Line.TextEn.IsEmpty());
		TestFalse(FString::Printf(TEXT("Dialog %s has non-empty German subtitle"), *Line.Id.ToString()), Line.TextDe.IsEmpty());
		TestEqual(FString::Printf(TEXT("Dialog %s German subtitle marked ungeprueft"), *Line.Id.ToString()),
			Line.DeStatus, FString(TEXT("ungeprüft")));
	}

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

	// Skipping advances cleanly through the sequence without blocking anything.
	Dialog->SkipCurrentLine();
	TestTrue(TEXT("Second line active after skip"), Dialog->GetCurrentSubtitle(Sub));
	TestEqual(TEXT("Second line is H1-02"), Sub.LineId, FName(TEXT("H1-02")));
	Dialog->SkipCurrentLine();
	Dialog->SkipCurrentLine();
	Dialog->SkipCurrentLine();
	TestFalse(TEXT("Dialog idle after skipping final queued line"), Dialog->HasActiveSubtitle());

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
	if (!TestNotNull(TEXT("UOutpostQuestSubsystem exists"), QuestSys)
		|| !TestNotNull(TEXT("UOutpostDialogSubsystem exists"), DialogSys)
		|| !TestNotNull(TEXT("UOutpostQuestData exists"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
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

	TestEqual(TEXT("Completed all quests defined in quests.json"), Pass1.CompletedQuestOrder.Num(), QuestData->Quests().Num());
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

	// Register PlayerA & PlayerB in Party 1, PlayerC in separate Party 2.
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerA"), 1);
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerB"), 1);
	QuestSys->RegisterOrRestorePlayer(TEXT("PlayerC"), 2);

	// 1. Party-shared interaction: PlayerA takes rifle -> both PlayerA and PlayerB advance, PlayerC unaffected and unblocked.
	const FVector RifleLoc(-3800.f, -21200.f, 800.f);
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

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
