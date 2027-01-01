#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "OutpostCharacter.h"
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

	Router.HandleAnalogAxis(EKeys::Gamepad_LeftX, 0.0f);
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

	// 7. Reentrant ResetAllInputs() inside a hold callback (e.g. View-hold opening Questbook) must not mutate PendingTapHolds during iteration!
	int32 QuestsHoldCount = 0;
	int32 ShowAllHoldCount = 0;
	Router.BindAction(TEXT("Quests"), [&](bool bPressed)
	{
		if (bPressed)
		{
			++QuestsHoldCount;
			// Simulates Questbook opening and calling UOutpostMenuSubsystem::OnResetGameplayInput -> Core.ResetAllInputs()
			Router.ResetAllInputs();
		}
	});
	Router.BindAction(TEXT("ShowEverything"), [&](bool bPressed)
	{
		if (bPressed) { ++ShowAllHoldCount; }
	});
	Router.HandleKeyDown(EKeys::Gamepad_Special_Left); // View -> Map (tap) / Quests (hold)
	Router.HandleKeyDown(EKeys::Gamepad_DPad_Up);      // DPad Up -> Goggles (tap) / ShowEverything (hold)
	Router.Tick(0.45f);
	TestEqual(TEXT("View hold triggered Quests safely despite reentrant ResetAllInputs"), QuestsHoldCount, 1);
	TestEqual(TEXT("Remaining due holds in same tick aborted cleanly after ResetAllInputs"), ShowAllHoldCount, 0);
	TestFalse(TEXT("No active Quests action left after reentrant reset"), Router.IsActionActive(TEXT("Quests")));
	TestFalse(TEXT("No active ShowEverything action left after reentrant reset"), Router.IsActionActive(TEXT("ShowEverything")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterMoveForwardFollowsViewTest,
	"Outpost.Character.MoveForwardFollowsView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterMoveForwardFollowsViewTest::RunTest(const FString&)
{
	FOutpostInputRouterCore Router;

	// W must move strictly in view forward direction (not right!), D strictly to view right (not forward!).
	Router.HandleKeyDown(EKeys::W);
	const FVector2f MoveW = Router.GetCombinedMoveInput();
	float FwdW = 0.f, RightW = 0.f;
	AOutpostCharacter::ExtractMoveAxes(MoveW, FwdW, RightW);
	TestTrue(TEXT("W produces positive forward input"), FwdW > 0.95f);
	TestTrue(TEXT("W produces zero right input"), FMath::IsNearlyZero(RightW, 0.01f));

	const FVector DirW_Yaw0 = AOutpostCharacter::ComputeWorldMoveDirection(MoveW, 0.f);
	TestTrue(TEXT("W at yaw 0 moves along +X (view forward)"), DirW_Yaw0.Equals(FVector(1.f, 0.f, 0.f), 0.01f));
	const FVector DirW_Yaw90 = AOutpostCharacter::ComputeWorldMoveDirection(MoveW, 90.f);
	TestTrue(TEXT("W at yaw 90 moves along +Y (view forward)"), DirW_Yaw90.Equals(FVector(0.f, 1.f, 0.f), 0.01f));
	Router.HandleKeyUp(EKeys::W);

	Router.HandleKeyDown(EKeys::D);
	const FVector2f MoveD = Router.GetCombinedMoveInput();
	float FwdD = 0.f, RightD = 0.f;
	AOutpostCharacter::ExtractMoveAxes(MoveD, FwdD, RightD);
	TestTrue(TEXT("D produces zero forward input"), FMath::IsNearlyZero(FwdD, 0.01f));
	TestTrue(TEXT("D produces positive right input"), RightD > 0.95f);

	const FVector DirD_Yaw0 = AOutpostCharacter::ComputeWorldMoveDirection(MoveD, 0.f);
	TestTrue(TEXT("D at yaw 0 moves along +Y (view right)"), DirD_Yaw0.Equals(FVector(0.f, 1.f, 0.f), 0.01f));
	const FVector DirD_Yaw90 = AOutpostCharacter::ComputeWorldMoveDirection(MoveD, 90.f);
	TestTrue(TEXT("D at yaw 90 moves along -X (view right)"), DirD_Yaw90.Equals(FVector(-1.f, 0.f, 0.f), 0.01f));
	Router.HandleKeyUp(EKeys::D);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInputRouterControllerSprintCrouchAndReverseChordTest,
	"Outpost.InputRouter.ControllerSprintCrouchAndReverseChord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInputRouterControllerSprintCrouchAndReverseChordTest::RunTest(const FString&)
{
	FOutpostInputRouterCore Router;

	int32 ReloadCount = 0;
	int32 UseCount = 0;
	int32 Ability4Count = 0;
	int32 SprintPressCount = 0;
	int32 DodgeCount = 0;
	int32 CrouchPressCount = 0;
	int32 CrouchReleaseCount = 0;

	Router.BindActionPressed(TEXT("Reload"), [&]() { ++ReloadCount; });
	Router.BindActionPressed(TEXT("Use"), [&]() { ++UseCount; });
	Router.BindActionPressed(TEXT("Ability4"), [&]() { ++Ability4Count; });
	Router.BindActionPressed(TEXT("Sprint"), [&]() { ++SprintPressCount; });
	Router.BindActionPressed(TEXT("Dodge"), [&]() { ++DodgeCount; });
	Router.BindAction(TEXT("Crouch"), [&](bool bP) { if (bP) ++CrouchPressCount; else ++CrouchReleaseCount; });

	// 1. Reverse chord order (X pressed BEFORE LB): MUST fire ONLY Ability4 and NEVER fire Reload or Use on release!
	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Left);  // X down first -> pending tap/hold
	Router.Tick(0.05f);
	Router.HandleKeyDown(EKeys::Gamepad_LeftShoulder);     // LB down second -> symmetric chord Ability4
	TestEqual(TEXT("X then LB triggers Ability4"), Ability4Count, 1);
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Left);    // X released -> must NOT fire Reload or Use!
	Router.HandleKeyUp(EKeys::Gamepad_LeftShoulder);
	TestEqual(TEXT("X then LB NEVER fires Reload"), ReloadCount, 0);
	TestEqual(TEXT("X then LB NEVER fires Use"), UseCount, 0);

	// 2. Controller Sprint on L3 (Gamepad_LeftThumbstick)
	Router.HandleKeyDown(EKeys::Gamepad_LeftThumbstick);
	TestEqual(TEXT("L3 triggers Sprint"), SprintPressCount, 1);
	TestTrue(TEXT("Sprint active while L3 held"), Router.IsActionActive(TEXT("Sprint")));
	Router.HandleKeyUp(EKeys::Gamepad_LeftThumbstick);
	TestFalse(TEXT("Sprint inactive after L3 released"), Router.IsActionActive(TEXT("Sprint")));

	// 3. Controller B (FaceButton_Right): short tap = Dodge, held >= 0.22s = Crouch (enables slide out of sprint)
	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Right);
	Router.Tick(0.08f);
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Right);
	TestEqual(TEXT("short B tap triggers Dodge"), DodgeCount, 1);
	TestEqual(TEXT("short B tap does NOT trigger Crouch"), CrouchPressCount, 0);

	Router.HandleKeyDown(EKeys::Gamepad_FaceButton_Right);
	Router.Tick(0.25f);
	TestEqual(TEXT("held B triggers Crouch"), CrouchPressCount, 1);
	TestTrue(TEXT("Crouch active while B held"), Router.IsActionActive(TEXT("Crouch")));
	Router.HandleKeyUp(EKeys::Gamepad_FaceButton_Right);
	TestEqual(TEXT("releasing held B releases Crouch"), CrouchReleaseCount, 1);
	TestEqual(TEXT("held B does NOT fire extra Dodge on release"), DodgeCount, 1);

	return true;
}

#endif
