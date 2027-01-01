#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostConversationUi.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostConversationRulesAndSkipTest,
	"Outpost.Conversation.AutoSkipLogGesturesAndAbort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostConversationRulesAndSkipTest::RunTest(const FString&)
{
	FOutpostConversationUiConfig Cfg;
	FString Err;
	TestTrue(TEXT("conversation_ui.json loads cleanly"),
		OutpostConversationRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/conversation_ui.json"), Cfg, &Err));
	if (!Err.IsEmpty()) { AddError(Err); }
	TestTrue(TEXT("Auto post-line pause is 0.5 s"), FMath::IsNearlyEqual(Cfg.AutoPostLinePauseSeconds, 0.5f, 0.01f));

	// 1. Cinematic conversation gate: ONLY safe zones, NEVER combat callouts, NEVER radio, NEVER Nest
	TestTrue(TEXT("Safe zone story conversation uses cinematic camera"),
		OutpostConversationRules::ShouldUseCinematicConversation(true, false, false, false));
	TestFalse(TEXT("Nest stays subtitle-only"), OutpostConversationRules::ShouldUseCinematicConversation(true, true, false, false));
	TestFalse(TEXT("Radio stays subtitle-only"), OutpostConversationRules::ShouldUseCinematicConversation(true, false, true, false));
	TestFalse(TEXT("Combat callout stays subtitle-only"), OutpostConversationRules::ShouldUseCinematicConversation(true, false, false, true));

	// 2. Auto duration = voice + 0.5s or text estimate + 0.5s
	TestTrue(TEXT("Voice 2.0 s + 0.5 s = 2.5 s"),
		FMath::IsNearlyEqual(OutpostConversationRules::ComputeAutoLineDurationSeconds(TEXT("Short"), 2.0f, 0.5f), 2.5f, 0.01f));
	TestTrue(TEXT("Text-only minimum >= 2.1 s (1.6 + 0.5)"),
		OutpostConversationRules::ComputeAutoLineDurationSeconds(TEXT("Hi."), 0.f, 0.5f) >= 2.09f);

	// 3. Skip with quest consequences + H2-14 Spare gestures (Nod / Shake your head)
	FOutpostConversationScene MainScene;
	MainScene.SceneId = FName(TEXT("H2_Main"));
	MainScene.bIsMainStory = true;
	MainScene.SkipSummaryEn = TEXT("Hobday's crew is safe.");
	{
		FOutpostConversationLine L1; L1.LineId = FName(TEXT("H2-10")); L1.SpeakerId = TEXT("hobday"); L1.TextEn = TEXT("You killed the Porter."); L1.VoiceDurationSeconds = 1.5f;
		FOutpostConversationLine L2; L2.LineId = FName(TEXT("H2-11")); L2.SpeakerId = TEXT("garrity"); L2.TextEn = TEXT("You the Keeper?"); L2.VoiceDurationSeconds = 1.2f;
		FOutpostConversationLine L3; L3.LineId = FName(TEXT("H2-14")); L3.SpeakerId = TEXT("lowe"); L3.TextEn = TEXT("Are you my relief?"); L3.Choices = OutpostConversationRules::BuildH214SpareGestures();
		FOutpostConversationLine L4; L4.LineId = FName(TEXT("H2-15")); L4.SpeakerId = TEXT("garrity"); L4.TextEn = TEXT("No. Back on the gate."); L4.VoiceDurationSeconds = 1.4f;
		MainScene.Lines = { L1, L2, L3, L4 };
	}

	UGameInstance* TestGI = NewObject<UGameInstance>(GEngine);
	TestGI->AddToRoot();
	TestGI->Init();
	UOutpostConversationSubsystem* Conv = TestGI->GetSubsystem<UOutpostConversationSubsystem>();
	if (TestNotNull(TEXT("Isolated UOutpostConversationSubsystem"), Conv))
	{
		TArray<FName> CompletedLines;
		FName ChosenGesture = NAME_None;
		bool bFinishedSeen = false;
		bool bFinishedNormally = false;
		bool bFinishedSkipped = false;
		bool bProtection = false;

		Conv->OnLineCompleted.AddLambda([&](FName Id, bool) { CompletedLines.Add(Id); });
		Conv->OnChoiceSelected.AddLambda([&](FName, FName, FName Tag) { ChosenGesture = Tag; });
		Conv->OnConversationFinished.AddLambda([&](FName, bool bOk, bool bSk) { bFinishedSeen = true; bFinishedNormally = bOk; bFinishedSkipped = bSk; });
		Conv->OnProtectionChanged.AddLambda([&](bool bProt) { bProtection = bProt; });

		TestTrue(TEXT("Conversation starts cleanly"), Conv->StartConversation(MainScene));
		TestTrue(TEXT("Player is damage-protected during safe-zone conversation"), bProtection && Conv->IsPlayerProtectedInConversation());

		// Skip jumps from H2-10 straight to H2-14 (the gesture choice), firing BOTH H2-10 and H2-11 for quest consequences!
		Conv->HandleSkip();
		TestEqual(TEXT("Skip stopped at choice line H2-14"), Conv->GetStateMachine().GetCurrentLine()->LineId, FName(TEXT("H2-14")));
		TestTrue(TEXT("H2-10 fired on skip"), CompletedLines.Contains(FName(TEXT("H2-10"))));
		TestTrue(TEXT("H2-11 fired on skip"), CompletedLines.Contains(FName(TEXT("H2-11"))));
		TestEqual(TEXT("Log recorded skipped lines + current line (3 entries)"), Conv->GetStateMachine().LogEntries.Num(), 3);

		// Auto MUST pause at choices even after 10 seconds
		Conv->Tick(10.0f);
		TestEqual(TEXT("Auto paused at H2-14 gesture choice"), Conv->GetStateMachine().GetCurrentLine()->LineId, FName(TEXT("H2-14")));

		// Pick "Nod" gesture -> advances to H2-15
		Conv->HandleSelectChoice(0);
		TestEqual(TEXT("Spare gesture 'gesture_nod' emitted"), ChosenGesture, FName(TEXT("gesture_nod")));
		TestEqual(TEXT("Advanced to H2-15 after gesture"), Conv->GetStateMachine().GetCurrentLine()->LineId, FName(TEXT("H2-15")));

		// Auto finishes H2-15 after voice (1.4 s) + 0.5 s = 1.9 s
		Conv->Tick(2.1f);
		TestTrue(TEXT("Scene finished cleanly"), bFinishedSeen && bFinishedNormally && bFinishedSkipped);
		TestFalse(TEXT("Player damage protection cleared on end"), bProtection || Conv->IsPlayerProtectedInConversation());
		TestTrue(TEXT("H2-15 fired on completion"), CompletedLines.Contains(FName(TEXT("H2-15"))));
		TestEqual(TEXT("Skip summary displayed after skipping main scene"), Conv->GetActiveSkipSummary(), MainScene.SkipSummaryEn);

		// Fail-safe abort test: starting and aborting clears active state & protection without hanging
		TestTrue(TEXT("Second scene starts"), Conv->StartConversation(MainScene));
		Conv->AbortConversation(TEXT("UnitTestDisconnect"));
		TestFalse(TEXT("Conversation cleared after abort"), Conv->IsConversationActive());
		TestFalse(TEXT("Protection cleared after abort"), Conv->IsPlayerProtectedInConversation());
	}
	TestGI->Shutdown();
	TestGI->RemoveFromRoot();
	return true;
}

#endif
