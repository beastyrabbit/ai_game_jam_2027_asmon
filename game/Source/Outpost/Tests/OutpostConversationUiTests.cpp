#include "CoreMinimal.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostConversationUi.h"
#include "OutpostDialog.h"
#include "OutpostEnemyRules.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "Tests/AutomationCommon.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostConversationLiveQuestParityAndProtectionTest,
	"Outpost.Conversation.LiveDialogQuestParityAndDamageProtection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostConversationLiveQuestParityAndProtectionTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	UOutpostQuestSubsystem* Quests = UOutpostQuestSubsystem::Find(World);
	UOutpostConversationSubsystem* Conv = UOutpostConversationSubsystem::Get(World);
	if (!TestNotNull(TEXT("Dialog subsystem"), Dialog)
		|| !TestNotNull(TEXT("Quest subsystem"), Quests)
		|| !TestNotNull(TEXT("Conversation subsystem"), Conv))
	{
		return false;
	}

	// 1. Real damage protection on AOutpostCharacter while conversation is active
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned AOutpostCharacter"), Hero))
	{
		Hero->SetConversationProtected(true);
		TestTrue(TEXT("Conversation protection sets DialogProtectedTag for enemy AI"), Hero->Tags.Contains(OutpostEnemyRules::DialogProtectedTag));
		TestFalse(TEXT("Protected player in conversation is ignored as combat target"), OutpostEnemyRules::IsStandingCombatTarget(Hero->IsAlive(), Hero->Tags));
		const float HealthBefore = Hero->GetHealth();
		FDamageEvent DmgEv;
		const float TakenProtected = Hero->TakeDamage(35.f, DmgEv, nullptr, nullptr);
		TestEqual(TEXT("Zero damage taken while protected in conversation"), TakenProtected, 0.f);
		TestEqual(TEXT("Health unchanged while protected in conversation"), Hero->GetHealth(), HealthBefore);

		Hero->SetConversationProtected(false);
		TestFalse(TEXT("DialogProtectedTag removed when conversation ends"), Hero->Tags.Contains(OutpostEnemyRules::DialogProtectedTag));
		TestTrue(TEXT("Player becomes valid combat target again after conversation"), OutpostEnemyRules::IsStandingCombatTarget(Hero->IsAlive(), Hero->Tags));
		const float TakenAfter = Hero->TakeDamage(25.f, DmgEv, nullptr, nullptr);
		TestTrue(TEXT("Normal damage resumes once conversation ends"), TakenAfter > 0.f && Hero->GetHealth() < HealthBefore);
	}

	// 2. Compare real server dialog + quest progression: Listen vs Skip on Dialog.H2.LastDoor (includes H2-14 Spare gesture!)
	const FString KeyListen = TEXT("TestPlayerListen");
	const FString KeySkip = TEXT("TestPlayerSkip");
	const TArray<FName> ExpectedLines = {
		FName(TEXT("H2-08")), FName(TEXT("H2-09")), FName(TEXT("H2-10")), FName(TEXT("H2-11")),
		FName(TEXT("H2-12")), FName(TEXT("H2-13")), FName(TEXT("H2-14")), FName(TEXT("H2-15")), FName(TEXT("H2-16"))
	};

	// Track real server OnPlayerLineFinished & OnPlayerDialogGesture counts for both players
	TArray<FName> ServerFinishedListen;
	TArray<FName> ServerFinishedSkip;
	FName ListenGestureChoice = NAME_None;
	FName SkipGestureChoice = NAME_None;
	FDelegateHandle LineHandle = Dialog->OnPlayerLineFinished().AddLambda([&](const FString& PKey, FName LineId, bool)
	{
		if (PKey == KeyListen) { ServerFinishedListen.Add(LineId); }
		else if (PKey == KeySkip) { ServerFinishedSkip.Add(LineId); }
	});
	FDelegateHandle GestureHandle = Dialog->OnPlayerDialogGesture().AddLambda([&](const FString& PKey, FName LineId, FName ChoiceId, FName)
	{
		if (LineId == FName(TEXT("H2-14")))
		{
			if (PKey == KeyListen) { ListenGestureChoice = ChoiceId; }
			else if (PKey == KeySkip) { SkipGestureChoice = ChoiceId; }
		}
	});

	// Run A: Listen through every line via Auto + choose H2-14 gesture
	TestTrue(TEXT("Trigger Dialog.H2.LastDoor for Listen player"), Dialog->TriggerDialogForPlayer(KeyListen, TEXT("Dialog.H2.LastDoor")) == ExpectedLines.Num());
	TestTrue(TEXT("Conversation auto-attaches to Listen player's dialog channel"), Conv->TrySyncFromDialogChannel(World, KeyListen));
	for (int32 Step = 0; Step < 240 && Conv->IsConversationActive(); ++Step)
	{
		if (Conv->GetStateMachine().CurrentLineHasChoices())
		{
			Conv->HandleSelectChoice(0); // Nod gesture at H2-14
		}
		else
		{
			Conv->Tick(1.0f);
		}
	}
	TestFalse(TEXT("Listen conversation completed cleanly"), Conv->IsConversationActive());

	// Run B: Skip through the exact same sequence (skips to H2-14 gesture, picks Shake, skips remainder)
	TestTrue(TEXT("Trigger Dialog.H2.LastDoor for Skip player"), Dialog->TriggerDialogForPlayer(KeySkip, TEXT("Dialog.H2.LastDoor")) == ExpectedLines.Num());
	TestTrue(TEXT("Conversation auto-attaches to Skip player's dialog channel"), Conv->TrySyncFromDialogChannel(World, KeySkip));
	Conv->HandleSkip(); // Jumps to H2-14, completing H2-08..H2-13 on server
	TestTrue(TEXT("Skip stopped at H2-14 choice"), Conv->IsConversationActive() && Conv->GetStateMachine().GetCurrentLine()->LineId == FName(TEXT("H2-14")));
	Conv->HandleSelectChoice(1); // Shake your head gesture
	Conv->HandleSkip(); // Completes H2-15..H2-16 on server
	TestFalse(TEXT("Skip conversation completed cleanly"), Conv->IsConversationActive());

	Dialog->OnPlayerLineFinished().Remove(LineHandle);
	Dialog->OnPlayerDialogGesture().Remove(GestureHandle);

	TestFalse(TEXT("Listen player H2-14 gesture choice forwarded to Dialog subsystem"), ListenGestureChoice.IsNone());
	TestFalse(TEXT("Skip player H2-14 gesture choice forwarded to Dialog subsystem"), SkipGestureChoice.IsNone());
	TestNotEqual(TEXT("Listen (Nod) and Skip (Shake) forwarded distinct H2-14 choices"), ListenGestureChoice, SkipGestureChoice);

	// Parity check: both Listen and Skip finished ALL 9 lines identically on the server dialog channel!
	TestEqual(TEXT("Listen and Skip finished identical number of lines on server"), ServerFinishedListen.Num(), ServerFinishedSkip.Num());
	for (const FName LineId : ExpectedLines)
	{
		TestTrue(*FString::Printf(TEXT("Listen player finished %s on server"), *LineId.ToString()), Dialog->HasLineFinishedForPlayer(KeyListen, LineId));
		TestTrue(*FString::Printf(TEXT("Skip player finished %s on server"), *LineId.ToString()), Dialog->HasLineFinishedForPlayer(KeySkip, LineId));
	}

	// 3. Dead / destroyed speaker cleanly aborts an active conversation without blocking (finding #7)
	AActor* TempSpeaker = World->SpawnActor<AActor>(AActor::StaticClass(), FVector(120.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	FOutpostConversationScene SpeakerScene;
	SpeakerScene.SceneId = FName(TEXT("SpeakerDeathCheck"));
	SpeakerScene.AnchorActor = TempSpeaker;
	FOutpostConversationLine L;
	L.LineId = FName(TEXT("TestLine"));
	L.TextEn = TEXT("Still talking...");
	L.SpeakerActor = TempSpeaker;
	SpeakerScene.Lines.Add(L);
	TestTrue(TEXT("Start scene with live speaker"), Conv->StartConversation(SpeakerScene));
	TempSpeaker->Destroy();
	Conv->Tick(0.1f);
	TestFalse(TEXT("Destroyed speaker aborts conversation cleanly"), Conv->IsConversationActive());

	return true;
}

#endif
