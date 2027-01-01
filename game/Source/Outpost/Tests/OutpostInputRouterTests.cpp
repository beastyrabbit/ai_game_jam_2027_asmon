#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "OutpostInputRouter.h"
#include "OutpostSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInputRouterChordsAndTapHoldTest,
	"Outpost.InputRouter.ChordsTapHoldSticksAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInputRouterChordsAndTapHoldTest::RunTest(const FString&)
{
	FOutpostInputRouterCore Router;

	int32 ReloadPressCount = 0;
	int32 UsePressCount = 0;
	int32 UseReleaseCount = 0;
	int32 Ability4PressCount = 0;
	int32 Ability4ReleaseCount = 0;
	int32 GogglesPressCount = 0;
	int32 ShowAllPressCount = 0;
	int32 ShowAllReleaseCount = 0;
	int32 MapPressCount = 0;
	int32 QuestsPressCount = 0;
	int32 FirePressCount = 0;
	int32 FireReleaseCount = 0;
	int32 ResetEventCount = 0;

	Router.BindActionPressed(TEXT("Reload"), [&]() { ++ReloadPressCount; });
	Router.BindAction(TEXT("Use"), [&](bool bP) { if (bP) ++UsePressCount; else ++UseReleaseCount; });
	Router.BindAction(TEXT("Ability4"), [&](bool bP) { if (bP) ++Ability4PressCount; else ++Ability4ReleaseCount; });
	Router.BindActionPressed(TEXT("Goggles"), [&]() { ++GogglesPressCount; });
	Router.BindAction(TEXT("ShowEverything"), [&](bool bP) { if (bP) ++ShowAllPressCount; else ++ShowAllReleaseCount; });
	Router.BindActionPressed(TEXT("Map"), [&]() { ++MapPressCount; });
	Router.BindActionPressed(TEXT("Quests"), [&]() { ++QuestsPressCount; });
	Router.BindAction(TEXT("Fire"), [&](bool bP) { if (bP) ++FirePressCount; else ++FireReleaseCount; });
	Router.OnResetGameplayInput.AddLambda([&]() { ++ResetEventCount; });

	// 1. Chord preference (LB + X): fires Ability4, does NOT fire Reload, and STILL releases Ability4 if LB is released BEFORE X!
	Router.HandleKeyDown(EKeys::Gamepad_LeftShoulder);
	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Left);
	TestEqual(TEXT("LB+X triggers Ability4 press"), Ability4PressCount, 1);
	TestEqual(TEXT("LB+X does NOT trigger Reload"), ReloadPressCount, 0);
	TestTrue(TEXT("Ability4 is active while held"), Router.IsActionActive(TEXT("Ability4")));

	// Release modifier LB first -> Ability4 remains bound to X until X releases.
	Router.HandleKeyUp(EKeys::Gamepad_LeftShoulder);
	TestEqual(TEXT("releasing LB before X does not lose Ability4 release"), Ability4ReleaseCount, 0);
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Left);
	TestEqual(TEXT("releasing X closes Ability4 cleanly"), Ability4ReleaseCount, 1);
	TestEqual(TEXT("releasing X after LB+X still does NOT trigger Reload"), ReloadPressCount, 0);
	TestFalse(TEXT("Ability4 no longer active"), Router.IsActionActive(TEXT("Ability4")));

	// 2. Tap vs. Hold on Controller X (short = Reload, long >= 0.35 s = Use)
	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Left);
	Router.Tick(0.12f);
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Left);
	TestEqual(TEXT("short X tap triggers Reload"), ReloadPressCount, 1);
	TestEqual(TEXT("short X tap does NOT trigger Use"), UsePressCount, 0);

	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Left);
	Router.Tick(0.20f);
	TestEqual(TEXT("0.20 s hold has not fired Use yet"), UsePressCount, 0);
	Router.Tick(0.20f);
	TestEqual(TEXT("0.40 s hold triggers Use"), UsePressCount, 1);
	TestEqual(TEXT("long X hold does NOT trigger Reload"), ReloadPressCount, 1);
	TestTrue(TEXT("Use active while held"), Router.IsActionActive(TEXT("Use")));
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Left);
	TestEqual(TEXT("releasing X after hold releases Use"), UseReleaseCount, 1);
	TestEqual(TEXT("releasing X after hold still does NOT trigger Reload"), ReloadPressCount, 1);

	// 3. Tap vs. Hold on D-Pad Up (Goggles / ShowEverything) and View (Map / Quests)
	Router.HandleKeyDown(EKeys::Gamepad_DPad_Up);
	Router.Tick(0.10f);
	Router.HandleKeyUp(EKeys::Gamepad_DPad_Up);
	TestEqual(TEXT("short D-Pad Up triggers Goggles"), GogglesPressCount, 1);
	TestEqual(TEXT("short D-Pad Up does NOT trigger ShowEverything"), ShowAllPressCount, 0);

	Router.HandleKeyDown(EKeys::Gamepad_DPad_Up);
	Router.Tick(0.40f);
	TestEqual(TEXT("long D-Pad Up triggers ShowEverything"), ShowAllPressCount, 1);
	Router.HandleKeyUp(EKeys::Gamepad_DPad_Up);
	TestEqual(TEXT("releasing D-Pad Up ends ShowEverything"), ShowAllReleaseCount, 1);

	Router.HandleKeyDown(EKeys::Gamepad_Special_Left);
	Router.Tick(0.10f);
	Router.HandleKeyUp(EKeys::Gamepad_Special_Left);
	TestEqual(TEXT("short View triggers Map"), MapPressCount, 1);
	TestEqual(TEXT("short View does NOT trigger Quests"), QuestsPressCount, 0);

	Router.HandleKeyDown(EKeys::Gamepad_Special_Left);
	Router.Tick(0.40f);
	TestEqual(TEXT("long View triggers Quests"), QuestsPressCount, 1);
	Router.HandleKeyUp(EKeys::Gamepad_Special_Left);

	// 4. Separate MoveStick (Left) and LookStick (Right) with radial deadzone
	Router.HandleAnalogAxis(EKeys::Gamepad_LeftX, 0.05f);
	Router.HandleAnalogAxis(EKeys::Gamepad_LeftY, 0.05f);
	TestTrue(TEXT("MoveStick inside deadzone is zero"), Router.GetMoveStick().IsNearlyZero());

	Router.HandleAnalogAxis(EKeys::Gamepad_LeftY, 0.9f);
	Router.HandleAnalogAxis(EKeys::Gamepad_RightX, -0.8f);
	TestTrue(TEXT("MoveStick Y active independently"), Router.GetMoveStick().Y > 0.7f);
	TestTrue(TEXT("MoveStick X stays zero"), FMath::IsNearlyZero(Router.GetMoveStick().X, 0.01f));
	TestTrue(TEXT("LookStick X active independently"), Router.GetLookStick().X < -0.6f);
	TestTrue(TEXT("LookStick Y stays zero"), FMath::IsNearlyZero(Router.GetLookStick().Y, 0.01f));

	// 5. ResetAllInputs (menu open / UIOnly) releases Fire, clears Move/Look sticks, and fires OnResetGameplayInput
	Router.HandleKeyDown(EKeys::LeftMouseButton);
	Router.HandleKeyDown(EKeys::W);
	TestEqual(TEXT("Fire pressed"), FirePressCount, 1);
	TestTrue(TEXT("Fire active"), Router.IsActionActive(TEXT("Fire")));
	TestTrue(TEXT("Combined move forward > 0.9"), Router.GetCombinedMoveInput().X > 0.9f);

	Router.ResetAllInputs();
	TestEqual(TEXT("ResetAllInputs fires Fire release"), FireReleaseCount, 1);
	TestFalse(TEXT("Fire inactive after reset"), Router.IsActionActive(TEXT("Fire")));
	TestTrue(TEXT("MoveStick zeroed after reset"), Router.GetMoveStick().IsNearlyZero());
	TestTrue(TEXT("LookStick zeroed after reset"), Router.GetLookStick().IsNearlyZero());
	TestTrue(TEXT("CombinedMoveInput zeroed after reset"), Router.GetCombinedMoveInput().IsNearlyZero());
	TestEqual(TEXT("OnResetGameplayInput broadcast once"), ResetEventCount, 1);

	// 6. Live rebinding via SetBindings works immediately (rebind Fire from LMB to K)
	TArray<FOutpostActionBinding> CustomKeys = OutpostSettingsRules::BuildDefaultKeyBindings();
	const int32 FireIdx = CustomKeys.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("Fire"); });
	if (TestTrue(TEXT("found Fire binding"), FireIdx != INDEX_NONE))
	{
		OutpostSettingsRules::RebindActionInList(CustomKeys, FireIdx, TEXT("K"));
		Router.SetBindings(CustomKeys, OutpostSettingsRules::BuildDefaultGamepadBindings());
		Router.HandleKeyDown(EKeys::LeftMouseButton);
		TestEqual(TEXT("old LMB no longer fires after rebind"), FirePressCount, 1);
		Router.HandleKeyDown(EKeys::K);
		TestEqual(TEXT("new key K fires immediately after rebind"), FirePressCount, 2);
		Router.HandleKeyUp(EKeys::K);
		TestEqual(TEXT("new key K releases cleanly"), FireReleaseCount, 2);
	}

	return true;
}

#endif
