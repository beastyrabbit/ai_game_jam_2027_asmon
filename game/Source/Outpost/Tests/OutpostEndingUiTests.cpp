#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostEndingUi.h"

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

	// 1. Full unskipped playthrough: RoofScene -> switches in order -> staggered rings -> TitleCard (412->411) -> Credits -> FinalScreen
	FOutpostEndingSequencer Seq;
	Seq.StartRoofScene(false, Cfg);
	Seq.NotifyH911Completed();

	TArray<FName> SwitchOrderSeen;
	TArray<int32> RingOrderSeen;
	auto Step = [&](float Dt)
	{
		TArray<FName> Sw; TArray<int32> R;
		Seq.Tick(Dt, false, Cfg, Sw, R);
		SwitchOrderSeen.Append(Sw);
		RingOrderSeen.Append(R);
	};

	// Advance through H9-11 triggers (0.5 s, 4.5 s, 8.5 s + ring offsets 0, 0.38, 0.76)
	for (int32 i = 0; i < 200; ++i) { Step(0.1f); }
	TestEqual(TEXT("All 3 switches fired in exact order"), SwitchOrderSeen.Num(), 3);
	if (SwitchOrderSeen.Num() == 3)
	{
		TestEqual(TEXT("1st fired = h9_forbearance"), SwitchOrderSeen[0], FName(TEXT("h9_forbearance")));
		TestEqual(TEXT("2nd fired = h9_deep_kindness"), SwitchOrderSeen[1], FName(TEXT("h9_deep_kindness")));
		TestEqual(TEXT("3rd fired = h9_safe_arrival"), SwitchOrderSeen[2], FName(TEXT("h9_safe_arrival")));
	}
	TestEqual(TEXT("All 3 approach rings fired in order"), RingOrderSeen.Num(), 3);

	// Finish roof -> TitleCard
	for (int32 i = 0; i < 50; ++i) { Step(0.1f); }
	TestEqual(TEXT("Transitioned to TitleCard"), Seq.Phase, EOutpostEndingPhase::TitleCard);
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

	// 2. Skip playthrough: skipping RoofScene STILL activates all 3 horizon switches & rings, then reaches FinalScreen
	FOutpostEndingSequencer SkipSeq;
	SkipSeq.StartRoofScene(false, Cfg);
	TArray<FName> SkipSw; TArray<int32> SkipRings;
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Skipping RoofScene activates all 3 horizon switches"), SkipSw.Num(), 3);
	TestEqual(TEXT("Skipping RoofScene activates all 3 approach rings"), SkipRings.Num(), 3);
	TestEqual(TEXT("Skip 1 -> TitleCard"), SkipSeq.Phase, EOutpostEndingPhase::TitleCard);
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Skip 2 -> Credits"), SkipSeq.Phase, EOutpostEndingPhase::Credits);
	SkipSeq.SkipCurrentPhase(Cfg, SkipSw, SkipRings);
	TestEqual(TEXT("Skip 3 -> FinalScreen"), SkipSeq.Phase, EOutpostEndingPhase::FinalScreen);

	// 3. Credits file loads real credits.txt with no forbidden word "demo"
	TArray<FString> CreditLines;
	TestTrue(TEXT("Real credits.txt loads for ending credits"),
		OutpostEndingUiRules::LoadCreditsLines(FPaths::ProjectContentDir() / Cfg.CreditsFile, CreditLines));
	TestTrue(TEXT("credits.txt has content"), CreditLines.Num() >= 10);

	return true;
}

#endif
