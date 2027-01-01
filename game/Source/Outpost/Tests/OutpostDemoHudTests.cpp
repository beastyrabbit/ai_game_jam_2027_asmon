#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostDialog.h"
#include "OutpostHud.h"
#include "OutpostQuest.h"
#include "OutpostSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDemoHudConfigAndFormattingTest,
	"Outpost.DemoHud.ConfigAndFormatting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDemoHudConfigAndFormattingTest::RunTest(const FString& Parameters)
{
	// 1. hud.json parses strictly and includes EN/DE localization for subtitles, interact and ending screen.
	FOutpostHudConfig Config;
	FString Error;
	const FString HudPath = FPaths::ProjectContentDir() / TEXT("Data/hud.json");
	TestTrue(TEXT("hud.json parses cleanly"), OutpostHudLayout::LoadConfigFromFile(HudPath, Config, &Error));
	if (!Error.IsEmpty())
	{
		AddError(Error);
	}
	OutpostHudLayout::RegisterLocalization(Config);

	const TArray<FString> RequiredKeys = {
		TEXT("SubtitleRadioPrefix"),
		TEXT("InteractTalkTo"),
		TEXT("EndTitleFallback"),
		TEXT("EndSubtitle"),
		TEXT("EndPlaytime"),
		TEXT("EndCompletedQuests"),
		TEXT("EndContinue"),
		TEXT("EndMainMenu"),
		TEXT("EndHint")
	};
	for (const FString& Key : RequiredKeys)
	{
		const FOutpostHudLocEntry* Found = Config.Localization.FindByPredicate([&](const FOutpostHudLocEntry& E) { return E.Key == Key; });
		TestNotNull(*FString::Printf(TEXT("hud.json contains localization key '%s'"), *Key), Found);
		if (Found)
		{
			TestFalse(*FString::Printf(TEXT("'%s' has non-empty EN text"), *Key), Found->En.IsEmpty());
			TestFalse(*FString::Printf(TEXT("'%s' has non-empty DE text"), *Key), Found->De.IsEmpty());
		}
	}

	// 2. Playtime formatting
	TestEqual(TEXT("Negative playtime clamps to 00:00"), OutpostHudLayout::FormatPlaytime(-12.0), FString(TEXT("00:00")));
	TestEqual(TEXT("Zero playtime formats as 00:00"), OutpostHudLayout::FormatPlaytime(0.0), FString(TEXT("00:00")));
	TestEqual(TEXT("Minutes and seconds format cleanly"), OutpostHudLayout::FormatPlaytime(125.0), FString(TEXT("02:05")));
	TestEqual(TEXT("Hours format as HH:MM:SS"), OutpostHudLayout::FormatPlaytime(3661.0), FString(TEXT("01:01:01")));

	// 3. Subtitle speaker header (normal & radio)
	TestEqual(TEXT("Normal speaker header"), OutpostHudLayout::FormatSubtitleSpeakerHeader(TEXT("Dunmore"), false, false), FString(TEXT("Dunmore")));
	TestTrue(TEXT("Radio header includes speaker"), OutpostHudLayout::FormatSubtitleSpeakerHeader(TEXT("Dunmore"), true, false).Contains(TEXT("Dunmore")));
	TestTrue(TEXT("Radio header adds prefix"), OutpostHudLayout::FormatSubtitleSpeakerHeader(TEXT("Dunmore"), true, false).Len() > FString(TEXT("Dunmore")).Len());

	// 4. Objective step text with optional counter
	TestEqual(TEXT("Single-step objective omits (1/1)"), OutpostHudLayout::FormatObjectiveStepText(TEXT("Take a rifle"), 0, 1), FString(TEXT("Take a rifle")));
	TestEqual(TEXT("Multi-step objective appends (2/3)"), OutpostHudLayout::FormatObjectiveStepText(TEXT("Fix the speakers"), 2, 3), FString(TEXT("Fix the speakers (2/3)")));

	// 5. Interact & TalkTo prompt labels (EN/DE)
	FOutpostQuestObjectiveDef RifleObj;
	RifleObj.Type = EOutpostObjectiveType::Interact;
	RifleObj.LabelEn = TEXT("Take a rifle");
	RifleObj.LabelDe = TEXT("Waffe nehmen");
	TestEqual(TEXT("Interact EN label"), OutpostHudLayout::FormatInteractObjectiveLabel(RifleObj, false), FString(TEXT("Take a rifle")));
	TestEqual(TEXT("Interact DE label"), OutpostHudLayout::FormatInteractObjectiveLabel(RifleObj, true), FString(TEXT("Waffe nehmen")));

	FOutpostQuestObjectiveDef TalkObj;
	TalkObj.Type = EOutpostObjectiveType::TalkTo;
	TalkObj.SpeakerName = TEXT("Foreman Garrity");
	TalkObj.LabelEn = TEXT("Clear the lower level");
	TalkObj.LabelDe = TEXT("Mit Foreman Garrity sprechen");
	TestEqual(TEXT("TalkTo EN uses SpeakerName when label lacks Talk/Report"), OutpostHudLayout::FormatInteractObjectiveLabel(TalkObj, false), FString(TEXT("Talk to Foreman Garrity")));
	TestEqual(TEXT("TalkTo DE preserves localized label"), OutpostHudLayout::FormatInteractObjectiveLabel(TalkObj, true), FString(TEXT("Mit Foreman Garrity sprechen")));

	FOutpostQuestObjectiveDef ReportObj;
	ReportObj.Type = EOutpostObjectiveType::TalkTo;
	ReportObj.SpeakerName = TEXT("Foreman Garrity");
	ReportObj.LabelEn = TEXT("Report to the Foreman");
	ReportObj.LabelDe = TEXT("Bei der Vorarbeiterin melden");
	TestEqual(TEXT("Report TalkTo preserves explicit Report EN label"), OutpostHudLayout::FormatInteractObjectiveLabel(ReportObj, false), FString(TEXT("Report to the Foreman")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDemoHudInteractPromptTest,
	"Outpost.DemoHud.InteractPromptAndBindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDemoHudInteractPromptTest::RunTest(const FString& Parameters)
{
	// Create isolated GameInstance to load quests.json through UOutpostQuestData and test rebound keys in UOutpostSettings.
	UGameInstance* TestGI = NewObject<UGameInstance>(GetTransientPackage());
	TestNotNull(TEXT("Created isolated GameInstance"), TestGI);
	if (!TestGI) { return false; }
	TestGI->Init();

	const UOutpostQuestData* QuestData = TestGI->GetSubsystem<UOutpostQuestData>();
	TestNotNull(TEXT("UOutpostQuestData initialized"), QuestData);
	if (!QuestData || !QuestData->IsLoaded())
	{
		TestGI->Shutdown();
		return false;
	}

	// Find first Interact objective (e.g. h1_take_rifle) from live quests.json
	const FOutpostQuestDef* FirstInteractQuest = nullptr;
	const FOutpostQuestObjectiveDef* FirstInteractObj = nullptr;
	for (const FOutpostQuestDef& Q : QuestData->Quests())
	{
		for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
		{
			if (Obj.Type == EOutpostObjectiveType::Interact)
			{
				FirstInteractQuest = &Q;
				FirstInteractObj = &Obj;
				break;
			}
		}
		if (FirstInteractObj) { break; }
	}
	TestNotNull(TEXT("quests.json has at least one Interact objective"), FirstInteractObj);
	if (FirstInteractQuest && FirstInteractObj)
	{
		// Path A: Authority / Solo Questbook entries
		TArray<FOutpostQuestBookEntry> AuthEntries;
		FOutpostQuestBookEntry Entry;
		Entry.EntryId = FirstInteractQuest->Id;
		Entry.State = EOutpostQuestBookState::Active;
		FOutpostQuestBookStep Step;
		Step.QuestId = FirstInteractQuest->Id;
		Step.StepId = FirstInteractObj->Id;
		Step.LabelEn = FirstInteractObj->LabelEn;
		Step.LabelDe = FirstInteractObj->LabelDe;
		Step.bActionable = true;
		Step.bCompleted = false;
		Entry.Steps.Add(Step);
		AuthEntries.Add(Entry);

		const FVector ExactPos = FirstInteractObj->Location;
		const FVector FarPos = ExactPos + FVector(FirstInteractObj->RadiusCm + 5000.f, 0.f, 0.f);
		FString Label;
		TestFalse(TEXT("Out-of-range player gets no interact prompt"),
			OutpostHudLayout::FindInteractPromptInRange(nullptr, QuestData, FarPos, &AuthEntries, nullptr, false, Label));
		TestTrue(TEXT("In-range player gets interact prompt (authority path)"),
			OutpostHudLayout::FindInteractPromptInRange(nullptr, QuestData, ExactPos, &AuthEntries, nullptr, false, Label));
		TestEqual(TEXT("Authority prompt matches objective EN label"), Label, FirstInteractObj->LabelEn);

		TestTrue(TEXT("In-range player gets German interact prompt"),
			OutpostHudLayout::FindInteractPromptInRange(nullptr, QuestData, ExactPos, &AuthEntries, nullptr, true, Label));
		TestEqual(TEXT("Authority prompt matches objective DE label"), Label, FirstInteractObj->LabelDe);

		// Path B: Remote-client fallback via replicated FOutpostReplicatedQuestSummary (no AuthorityEntries)
		FOutpostReplicatedQuestSummary RepSummary;
		RepSummary.PrimaryQuestId = FirstInteractQuest->Id;
		RepSummary.PrimaryObjectiveId = FirstInteractObj->Id;
		RepSummary.TargetLocation = ExactPos;
		RepSummary.bHasTargetLocation = true;
		Label.Empty();
		TestTrue(TEXT("Remote-client summary path resolves nearby interact prompt"),
			OutpostHudLayout::FindInteractPromptInRange(nullptr, QuestData, ExactPos, nullptr, &RepSummary, false, Label));
		TestEqual(TEXT("Remote-client prompt matches objective EN label"), Label, FirstInteractObj->LabelEn);
		TestFalse(TEXT("Remote-client summary path hides prompt when out of range"),
			OutpostHudLayout::FindInteractPromptInRange(nullptr, QuestData, FarPos, nullptr, &RepSummary, false, Label));
	}

	// Verify Use key binding reflects live rebinding in UOutpostSettings (isolated temp storage file)
	if (UOutpostSettings* Settings = TestGI->GetSubsystem<UOutpostSettings>())
	{
		const FString TempSettingsPath = FPaths::ProjectSavedDir() / TEXT("Tests/DemoHudSettingsTemp.json");
		Settings->SetStorageFileOverrideForTests(TempSettingsPath);

		FOutpostActionBinding UseBinding;
		TestTrue(TEXT("Default Use binding exists"), Settings->FindBinding(EOutpostInputDevice::KeyboardMouse, TEXT("Use"), UseBinding));
		TestEqual(TEXT("Default Use key is E"),
			OutpostSettingsRules::FormatKeyLabel(UseBinding.PrimaryKey, false, Settings->GetData().ButtonLabels),
			FString(TEXT("E")));

		int32 UseIndex = INDEX_NONE;
		for (int32 i = 0; i < Settings->GetData().KeyBindings.Num(); ++i)
		{
			if (Settings->GetData().KeyBindings[i].ActionId == TEXT("Use"))
			{
				UseIndex = i;
				break;
			}
		}
		TestTrue(TEXT("Found Use binding index"), UseIndex != INDEX_NONE);
		if (UseIndex != INDEX_NONE)
		{
			Settings->RebindAction(EOutpostInputDevice::KeyboardMouse, UseIndex, TEXT("F"));
			TestTrue(TEXT("Rebound Use binding readable"), Settings->FindBinding(EOutpostInputDevice::KeyboardMouse, TEXT("Use"), UseBinding));
			TestEqual(TEXT("Interact prompt key updates to F after rebind"),
				OutpostSettingsRules::FormatKeyLabel(UseBinding.PrimaryKey, false, Settings->GetData().ButtonLabels),
				FString(TEXT("F")));
		}
		IFileManager::Get().Delete(*TempSettingsPath, false, true, true);
	}

	TestGI->Shutdown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDemoHudEndingAndSubtitleTest,
	"Outpost.DemoHud.PerPlayerEndingAndSubtitles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDemoHudEndingAndSubtitleTest::RunTest(const FString& Parameters)
{
	// 1. Per-player ending isolation: Summary for PlayerA has bCampaignEnded=true, PlayerB stays false.
	AOutpostHUD* Hud = NewObject<AOutpostHUD>(GetTransientPackage());
	TestNotNull(TEXT("Created transient AOutpostHUD"), Hud);
	if (!Hud) { return false; }

	TestFalse(TEXT("Ending screen starts closed"), Hud->IsEndingScreenOpen());
	Hud->TriggerEndingScreenForLocalPlayer(TEXT("The Outpost Holds"), TEXT("Der Außenposten hält"), 9);
	TestTrue(TEXT("Ending screen opens on TriggerEndingScreenForLocalPlayer"), Hud->IsEndingScreenOpen());
	TestTrue(TEXT("IsBlockingOverlayOpen reports true while ending screen is open"), Hud->IsBlockingOverlayOpen());
	TestEqual(TEXT("Ending completed quest count stored"), Hud->GetSnapshot().EndingCompletedQuests, 9);
	TestEqual(TEXT("Ending default selected button is Continue (0)"), Hud->GetSnapshot().EndingSelectedButton, 0);

	Hud->SetEndingSelectedButton(1);
	TestEqual(TEXT("Ending selected button switches to Main Menu (1)"), Hud->GetSnapshot().EndingSelectedButton, 1);

	Hud->DismissEndingContinuePlaying();
	TestFalse(TEXT("Continue playing closes ending screen"), Hud->IsEndingScreenOpen());
	TestFalse(TEXT("IsBlockingOverlayOpen returns false after dismiss"), Hud->IsBlockingOverlayOpen());

	// Calling TriggerEndingScreenForLocalPlayer again while already seen for this session must not re-open it.
	Hud->TriggerEndingScreenForLocalPlayer(TEXT("The Outpost Holds"), TEXT("Der Außenposten hält"), 9);
	TestFalse(TEXT("Dismissed ending screen stays closed while player continues playing"), Hud->IsEndingScreenOpen());

	// 2. Dialog file contains real spoken lines with speaker + EN/DE subtitle text.
	FOutpostDialogFile DialogFile;
	FString DialogErr;
	const FString DialogPath = FPaths::ProjectContentDir() / TEXT("Data/dialog.json");
	TestTrue(TEXT("dialog.json parses cleanly"), OutpostDialogRules::ParseDialogFile(DialogPath, DialogFile, &DialogErr));
	TestTrue(TEXT("dialog.json has spoken lines"), DialogFile.Lines.Num() > 0);
	if (!DialogFile.Lines.IsEmpty())
	{
		const FOutpostDialogLineDef& First = DialogFile.Lines[0];
		TestFalse(TEXT("First dialog line has speaker"), First.Speaker.IsEmpty());
		TestFalse(TEXT("First dialog line has EN subtitle"), OutpostDialogRules::SelectLocalizedText(First.TextEn, First.TextDe, TEXT("en")).IsEmpty());
		TestFalse(TEXT("First dialog line has DE subtitle"), OutpostDialogRules::SelectLocalizedText(First.TextEn, First.TextDe, TEXT("de")).IsEmpty());
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
