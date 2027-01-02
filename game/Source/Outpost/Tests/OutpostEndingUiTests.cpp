#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostDialog.h"
#include "OutpostEndingUi.h"
#include "OutpostMenu.h"
#include "OutpostNpc.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEndingRoofHorizonAndSkipTest,
	"Outpost.Ending.RoofHorizonRingsCreditsAndSkip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEndingRoofHorizonAndSkipTest::RunTest(const FString&)
{
	FOutpostEndingUiConfig Cfg;
	FString Err;
	TestTrue(TEXT("ending_ui.json loads cleanly"),
		OutpostEndingUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/ending_ui.json"), Cfg, &Err));
	if (!Err.IsEmpty()) { AddError(Err); }

	// Verify exact switch order and ring delays from 28cf390 ende.json / dach.md
	TestEqual(TEXT("3 horizon switches"), Cfg.SwitchOrder.Num(), 3);
	if (Cfg.SwitchOrder.Num() == 3)
	{
		TestEqual(TEXT("Switch 1 = h9_forbearance"), Cfg.SwitchOrder[0], FString(TEXT("h9_forbearance")));
		TestEqual(TEXT("Switch 2 = h9_deep_kindness"), Cfg.SwitchOrder[1], FString(TEXT("h9_deep_kindness")));
		TestEqual(TEXT("Switch 3 = h9_safe_arrival"), Cfg.SwitchOrder[2], FString(TEXT("h9_safe_arrival")));
	}
	TestEqual(TEXT("3 approach rings configured"), Cfg.RingDelays.Num(), 3);
	if (Cfg.RingDelays.Num() == 3)
	{
		TestTrue(TEXT("Ring 1 delay = 0.0 s"), FMath::IsNearlyEqual(Cfg.RingDelays[0].DelaySeconds, 0.0f, 0.01f));
		TestTrue(TEXT("Ring 2 delay = 0.38 s"), FMath::IsNearlyEqual(Cfg.RingDelays[1].DelaySeconds, 0.38f, 0.01f));
		TestTrue(TEXT("Ring 3 delay = 0.76 s"), FMath::IsNearlyEqual(Cfg.RingDelays[2].DelaySeconds, 0.76f, 0.01f));
	}
	TestEqual(TEXT("6 cast roof positions"), Cfg.Cast.Num(), 6);
	TestEqual(TEXT("Posts start at 412"), Cfg.PostsStartCount, 412);
	TestEqual(TEXT("Posts end at 411"), Cfg.PostsEndCount, 411);

	// 1. Full unskipped playthrough: RoofScene waits for H9-11 (no competing 5s/90s UI timer!), then fires switches & rings, then waits for H9-14/quest unlock!
	FOutpostEndingSequencer Seq;
	Seq.StartRoofScene(false, Cfg);

	TArray<FName> SwitchOrderSeen;
	TArray<int32> RingOrderSeen;
	auto Step = [&](float Dt)
	{
		TArray<FName> Sw; TArray<int32> R;
		Seq.Tick(Dt, false, Cfg, Sw, R);
		SwitchOrderSeen.Append(Sw);
		RingOrderSeen.Append(R);
	};

	// Finding A3: Ticking 35 seconds before H9-11 must NOT auto-fire switches or auto-jump to TitleCard!
	for (int32 i = 0; i < 350; ++i) { Step(0.1f); }
	TestEqual(TEXT("No horizon switches fire before H9-11 finishes"), SwitchOrderSeen.Num(), 0);
	TestEqual(TEXT("RoofScene does not auto-skip to TitleCard on a competing UI timer"), Seq.Phase, EOutpostEndingPhase::RoofScene);

	// Now H9-11 completes -> switches fire in strict order (0.5 s, 4.5 s, 8.5 s + ring offsets 0, 0.38, 0.76)
	Seq.NotifyH911Completed();
	for (int32 i = 0; i < 150; ++i) { Step(0.1f); }
	TestEqual(TEXT("All 3 switches fired in exact order"), SwitchOrderSeen.Num(), 3);
	if (SwitchOrderSeen.Num() == 3)
	{
		TestEqual(TEXT("1st fired = h9_forbearance"), SwitchOrderSeen[0], FName(TEXT("h9_forbearance")));
		TestEqual(TEXT("2nd fired = h9_deep_kindness"), SwitchOrderSeen[1], FName(TEXT("h9_deep_kindness")));
		TestEqual(TEXT("3rd fired = h9_safe_arrival"), SwitchOrderSeen[2], FName(TEXT("h9_safe_arrival")));
	}
	TestEqual(TEXT("All 3 approach rings fired in order"), RingOrderSeen.Num(), 3);
	TestTrue(TEXT("AreAllHorizonTargetsActivated is true"), Seq.AreAllHorizonTargetsActivated(Cfg));
	// Still stays in RoofScene while H9-12..H9-14 play until authoritative quest completion unlocks TitleCard!
	TestEqual(TEXT("Stays in RoofScene until H9-14 / quest unlock"), Seq.Phase, EOutpostEndingPhase::RoofScene);

	// Authoritative unlock (H9-14 finished or Quest subsystem's single 90 s failsafe) -> TitleCard
	{
		TArray<FName> Sw; TArray<int32> R;
		Seq.NotifyCampaignEndingUnlocked(Cfg, Sw, R);
	}
	TestEqual(TEXT("Transitioned to TitleCard on campaign unlock"), Seq.Phase, EOutpostEndingPhase::TitleCard);
	TestEqual(TEXT("TitleCard starts at 412"), Seq.DisplayedPostsCount, 412);
	Step(3.0f);
	TestEqual(TEXT("TitleCard counts down to 411"), Seq.DisplayedPostsCount, 411);
	Step(5.0f);
	TestEqual(TEXT("Transitioned to Credits"), Seq.Phase, EOutpostEndingPhase::Credits);

	// Credits with Reduced Motion: must NOT auto-scroll
	const float ScrollBefore = Seq.CreditsScrollPx;
	{
		TArray<FName> Sw; TArray<int32> R;
		Seq.Tick(2.0f, true /*bReducedMotion*/, Cfg, Sw, R);
	}
	TestEqual(TEXT("Credits do not auto-scroll under Reduced Motion"), Seq.CreditsScrollPx, ScrollBefore);

	// Normal scroll finishes into FinalScreen
	Seq.CreditsTotalHeightPx = 420.f;
	Seq.bFastForwardHeld = true;
	for (int32 i = 0; i < 150 && Seq.Phase == EOutpostEndingPhase::Credits; ++i) { Step(0.1f); }
	TestEqual(TEXT("Transitioned to FinalScreen"), Seq.Phase, EOutpostEndingPhase::FinalScreen);

	// 2. Skip playthrough (a736475 Finding 2): SkipCurrentPhase during RoofScene BEFORE bShouldShowEnding MUST NOT shortcut to TitleCard!
	FOutpostEndingSequencer SkipSeq;
	SkipSeq.StartRoofScene(false, Cfg);
	TArray<FName> SkipSw; TArray<int32> SkipRings;
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Finding 2: Skipping RoofScene before bShouldShowEnding stays in RoofScene (no shortcut to TitleCard)"),
		SkipSeq.Phase, EOutpostEndingPhase::RoofScene);
	TestEqual(TEXT("Finding 2: Premature roof skip does not prematurely unlock switches before H9-11"), SkipSw.Num(), 0);

	// Once authoritative quest completion (bShouldShowEnding) unlocks the ending, TitleCard -> Credits -> FinalScreen can be skipped cleanly!
	SkipSeq.NotifyCampaignEndingUnlocked(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Campaign unlock activates all 3 horizon switches"), SkipSw.Num(), 3);
	TestEqual(TEXT("Campaign unlock activates all 3 approach rings"), SkipRings.Num(), 3);
	TestEqual(TEXT("Campaign unlock enters TitleCard"), SkipSeq.Phase, EOutpostEndingPhase::TitleCard);
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Skip TitleCard -> Credits"), SkipSeq.Phase, EOutpostEndingPhase::Credits);
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Skip Credits -> FinalScreen"), SkipSeq.Phase, EOutpostEndingPhase::FinalScreen);

	// 2b. Finding #9: Second ending playthrough on the same sequencer must fire all 3 horizon lights & rings again
	Seq.StartRoofScene(false, Cfg);
	Seq.NotifyH911Completed();
	TArray<FName> SecondSwitches;
	TArray<int32> SecondRings;
	for (int32 i = 0; i < 200; ++i)
	{
		TArray<FName> Sw; TArray<int32> R;
		Seq.Tick(0.1f, false, Cfg, Sw, R);
		SecondSwitches.Append(Sw);
		SecondRings.Append(R);
	}
	TestEqual(TEXT("Second playthrough triggers all 3 horizon switches again"), SecondSwitches.Num(), 3);
	TestEqual(TEXT("Second playthrough triggers all 3 approach rings again"), SecondRings.Num(), 3);

	// 3. Finding #10: Credits parsed via OutpostMenuRules::ParseCreditsText — no '#' comments, mandatory notices intact, wrapping never truncates
	TArray<FOutpostEndingCreditRow> CreditRows;
	TestTrue(TEXT("Real credits.txt parses cleanly into ending credit rows"),
		OutpostEndingUiRules::LoadCreditsRows(FPaths::ProjectContentDir() / Cfg.CreditsFile, CreditRows));
	TestTrue(TEXT("credits.txt yields >= 15 parsed rows"), CreditRows.Num() >= 15);
	bool bHasUnrealNotice = false;
	bool bHasPolyHaven = false;
	bool bHasCC0 = false;
	bool bHasCommentLeak = false;
	for (const FOutpostEndingCreditRow& Row : CreditRows)
	{
		if (Row.Text.TrimStart().StartsWith(TEXT("#"))) { bHasCommentLeak = true; }
		if (Row.Text.Contains(TEXT("Unreal")) && Row.Text.Contains(TEXT("Epic Games"))) { bHasUnrealNotice = true; }
		if (Row.Text.Contains(TEXT("polyhaven.com"))) { bHasPolyHaven = true; }
		if (Row.Text.Contains(TEXT("CC0"))) { bHasCC0 = true; }
	}
	TestFalse(TEXT("Ending credits strip all '#' comment lines"), bHasCommentLeak);
	TestTrue(TEXT("Ending credits include mandatory Unreal Engine notice"), bHasUnrealNotice);
	TestTrue(TEXT("Ending credits include Poly Haven attribution"), bHasPolyHaven);
	TestTrue(TEXT("Ending credits include CC0 license reference"), bHasCC0);

	// Word-wrap test: long license line wraps cleanly to narrow width without dropping any words
	const FString LongLicense = TEXT("Down Comes Heaven uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of Epic Games, Inc.");
	TArray<FString> Wrapped;
	OutpostEndingUiRules::WrapTextToWidth(LongLicense, 240.f,
		[](const FString& S) -> float { return static_cast<float>(S.Len()) * 9.f; },
		Wrapped);
	TestTrue(TEXT("Long license line wraps across multiple lines"), Wrapped.Num() >= 3);
	FString Rejoined;
	for (const FString& W : Wrapped)
	{
		TestTrue(TEXT("Every wrapped line fits MaxWidthPx"), static_cast<float>(W.Len()) * 9.f <= 240.01f);
		if (!Rejoined.IsEmpty()) { Rejoined += TEXT(" "); }
		Rejoined += W;
	}
	TestEqual(TEXT("Wrapped license text preserves all words without truncation"), Rejoined, LongLicense);

	// 4. Finding #11: Every configured credit slide resolves to an existing, decodable image file on disk
	TestEqual(TEXT("6 credit slides configured"), Cfg.CreditSlides.Num(), 6);
	for (int32 i = 0; i < Cfg.CreditSlides.Num(); ++i)
	{
		const FOutpostEndingSlideDef& Sl = Cfg.CreditSlides[i];
		FString Resolved = FPaths::ProjectContentDir() / Sl.ImagePath;
		if (!IFileManager::Get().FileExists(*Resolved) && !Sl.FallbackPath.IsEmpty())
		{
			Resolved = FPaths::ProjectContentDir() / Sl.FallbackPath;
		}
		TestTrue(FString::Printf(TEXT("Credit slide %d resolves to existing file: %s"), i, *Resolved),
			IFileManager::Get().FileExists(*Resolved));
		TArray<uint8> Bytes;
		if (TestTrue(FString::Printf(TEXT("Credit slide %d reads bytes"), i), FFileHelper::LoadFileToArray(Bytes, *Resolved)))
		{
			FImage Decoded;
			const bool bOk = FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Decoded);
			TestTrue(FString::Printf(TEXT("Credit slide %d decodes cleanly"), i),
				bOk && Decoded.SizeX > 0 && Decoded.SizeY > 0 && Decoded.RawData.Num() > 0);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostEndingLiveH907CastAndHorizonTest,
	"Outpost.Ending.LiveH907CastHorizonBeforeH912",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostEndingLiveH907CastAndHorizonTest::RunTest(const FString&)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("EndingLiveH907TestWorld")));
	if (!TestNotNull(TEXT("Created test world"), World))
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		return false;
	}
	World->SetGameInstance(GI);
	FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
	WC.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	UOutpostEndingSubsystem* Ending = GI->GetSubsystem<UOutpostEndingSubsystem>();
	if (TestNotNull(TEXT("Dialog subsystem exists"), Dialog) && TestNotNull(TEXT("Ending subsystem exists"), Ending))
	{
		// Spawn the 5 cast NPCs (Garrity, Ovid, Wick, Tully, Hobday) at origin to verify Config.Cast roof placement
		const TArray<FString> NpcNames = { TEXT("garrity"), TEXT("ovid"), TEXT("wick"), TEXT("tully"), TEXT("hobday") };
		TMap<FString, AOutpostNpc*> SpawnedNpcs;
		for (const FString& NpcName : NpcNames)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AOutpostNpc* Npc = World->SpawnActor<AOutpostNpc>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
			{
				FOutpostNpcDef Def;
				Def.Id = FName(*NpcName);
				Def.DisplayName = NpcName;
				Npc->InitializeWorker(Def, nullptr);
				SpawnedNpcs.Add(NpcName, Npc);
			}
		}

		TArray<FName> LiveSwitches;
		TArray<int32> LiveRings;
		Ending->OnHorizonSwitchActivated.AddLambda([&](FName Sw) { LiveSwitches.Add(Sw); });
		Ending->OnApproachRingActivated.AddLambda([&](int32 Idx, FName, FName) { LiveRings.Add(Idx); });

		const FString PKey = TEXT("TestEndingPlayer");
		const int32 Accepted = Dialog->TriggerDialogForPlayer(PKey, TEXT("Dialog.H9.RoofEnding"));
		TestTrue(TEXT("Dialog.H9.RoofEnding queued lines"), Accepted >= 10);

		// H9-03..H9-06 must NOT start RoofScene yet
		Ending->SyncLiveDialogAndQuest(World, PKey);
		TestEqual(TEXT("RoofScene does not start prematurely on H9-03"), Ending->GetPhase(), EOutpostEndingPhase::None);

		// Skip H9-03..H9-06 -> reaches H9-07 ("Foreman! Command answered!")
		for (int32 s = 0; s < 4; ++s) { Dialog->SkipCurrentLineForPlayer(PKey); }
		FOutpostDialogActiveSubtitle Sub;
		TestTrue(TEXT("Active line is H9-07"), Dialog->GetCurrentSubtitleForPlayer(PKey, Sub) && Sub.LineId == FName(TEXT("H9-07")));

		Ending->SyncLiveDialogAndQuest(World, PKey);
		TestEqual(TEXT("Finding A2: RoofScene begins immediately on H9-07"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);

		// Verify Garrity was placed on roof Z = 2400 (+92 capsule) with talk Yaw (-44 deg)
		if (AOutpostNpc** GarrityPtr = SpawnedNpcs.Find(TEXT("garrity")); TestTrue(TEXT("Garrity spawned"), GarrityPtr && *GarrityPtr))
		{
			const FVector Loc = (*GarrityPtr)->GetActorLocation();
			TestTrue(TEXT("Garrity placed on roof X=-220"), FMath::IsNearlyEqual(Loc.X, -220.f, 5.f));
			TestTrue(TEXT("Garrity placed on roof Y=2297"), FMath::IsNearlyEqual(Loc.Y, 2297.f, 5.f));
			TestTrue(TEXT("Garrity placed on roof Z=2400+92"), FMath::IsNearlyEqual(Loc.Z, 2492.f, 10.f));
		}

		// Finding 2 (a736475): Pressing Esc/B (SkipCurrentPhase) at H9-07 must skip ONLY via the dialog system (H9-07 -> H9-08), NEVER jump to TitleCard!
		Ending->SkipCurrentPhase();
		Ending->SyncLiveDialogAndQuest(World, PKey);
		TestEqual(TEXT("Finding 2: Esc/B at H9-07 stays in RoofScene (does NOT jump to TitleCard before bShouldShowEnding)"),
			Ending->GetPhase(), EOutpostEndingPhase::RoofScene);
		TestTrue(TEXT("Finding 2: Esc/B at H9-07 advances dialog system to H9-08"),
			Dialog->GetCurrentSubtitleForPlayer(PKey, Sub) && Sub.LineId == FName(TEXT("H9-08")));

		// Advance through remaining H9-08..H9-10 via dialog system -> still 0 switches before H9-11 finishes!
		for (int32 s = 0; s < 3; ++s)
		{
			Ending->SkipCurrentPhase();
			Ending->SyncLiveDialogAndQuest(World, PKey);
		}
		TestTrue(TEXT("Active line is now H9-11"), Dialog->GetCurrentSubtitleForPlayer(PKey, Sub) && Sub.LineId == FName(TEXT("H9-11")));
		TestEqual(TEXT("0 horizon switches before H9-11 ends"), LiveSwitches.Num(), 0);
		TestEqual(TEXT("Still in RoofScene at H9-11"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);

		// Finish H9-11 naturally -> server enters the SINGLE 2.6 s horizon beat (no double pause!) and holds H9-12 until all 3 switches & 3 rings illuminate.
		Dialog->AdvanceLineForPlayer(PKey, FName(TEXT("H9-11")), Sub.Serial);
		Ending->SyncLiveDialogAndQuest(World, PKey);
		FString RoofSpk, RoofTxt;
		TestFalse(TEXT("H9-12 subtitle waits during server's single H9-11 horizon beat"), Ending->GetActiveRoofSubtitle(RoofSpk, RoofTxt));

		// Garrity rotated to EndYaw = 90 deg (facing South horizon)
		if (AOutpostNpc** GarrityPtr = SpawnedNpcs.Find(TEXT("garrity")); GarrityPtr && *GarrityPtr)
		{
			TestTrue(TEXT("Garrity faces South horizon EndYaw=90 after H9-11"),
				FMath::IsNearlyEqual(FRotator::NormalizeAxis((*GarrityPtr)->GetActorRotation().Yaw), 90.f, 2.f));
		}

		// Tick 3.0 seconds on server Dialog + Ending UI -> single 2.6 s pause finishes once, lighting all 3 switches & 3 rings and starting H9-12!
		for (int32 t = 0; t < 30; ++t)
		{
			Dialog->Tick(0.1f);
			Ending->Tick(0.1f);
			Ending->SyncLiveDialogAndQuest(World, PKey);
		}
		TestEqual(TEXT("All 3 horizon switches illuminated after H9-11"), LiveSwitches.Num(), 3);
		TestEqual(TEXT("All 3 approach rings illuminated after H9-11"), LiveRings.Num(), 3);
		TestTrue(TEXT("H9-12 subtitle resumes after single server horizon beat"), Ending->GetActiveRoofSubtitle(RoofSpk, RoofTxt));
		TestTrue(TEXT("Active line is now H9-12 after single pause"),
			Dialog->GetCurrentSubtitleForPlayer(PKey, Sub) && Sub.LineId == FName(TEXT("H9-12")));
		TestEqual(TEXT("Still in RoofScene while H9-12..H9-14 finish"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);

		// Skipping at H9-12 via Esc/B advances dialog to H9-13 and still waits for authoritative bShouldShowEnding
		Ending->SkipCurrentPhase();
		Ending->SyncLiveDialogAndQuest(World, PKey);
		TestEqual(TEXT("Finding 2: Esc/B at H9-12 stays in RoofScene before bShouldShowEnding"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);
		TestTrue(TEXT("Finding 2: Esc/B at H9-12 advances dialog system to H9-13"),
			Dialog->GetCurrentSubtitleForPlayer(PKey, Sub) && Sub.LineId == FName(TEXT("H9-13")));

		// Now authoritative quest completion unlocks TitleCard
		Ending->BeginEndingFromCampaignComplete(420.0, 9);
		TestEqual(TEXT("TitleCard starts after campaign unlock"), Ending->GetPhase(), EOutpostEndingPhase::TitleCard);
		Ending->KeepPlaying();
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

#endif
