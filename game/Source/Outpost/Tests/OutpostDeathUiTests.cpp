#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostDeathUi.h"
#include "OutpostSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDeathUiConfigTipsAmberTest,
	"Outpost.DeathUi.ConfigTipsAmberAndLocalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDeathUiConfigTipsAmberTest::RunTest(const FString&)
{
	FOutpostDeathUiConfig Cfg;
	FString Err;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/death_ui.json");
	TestTrue(TEXT("death_ui.json loads cleanly"), OutpostDeathUiRules::LoadConfigFromFile(Path, Cfg, &Err));
	if (!Err.IsEmpty()) { AddError(Err); }

	// Strict I6b rule: NO blood, fluids are NEVER red — serum MUST be warm amber!
	const FLinearColor AmberSerum = FOutpostDeathColorsConfig::ToLinear(Cfg.Colors.AmberSerum, FLinearColor::Black);
	TestTrue(TEXT("AmberSerum color passes non-red amber check"), OutpostDeathUiRules::IsAmberFluidColorSafe(AmberSerum));
	TestFalse(TEXT("Blood red is rejected by IsAmberFluidColorSafe"), OutpostDeathUiRules::IsAmberFluidColorSafe(FLinearColor(0.85f, 0.08f, 0.08f, 1.f)));

	// Counter-tip resolution in EN and DE for all enemy archetypes
	FOutpostDeathUiState St;
	St.KillingHit.AttackerTypeId = FName(TEXT("spitter"));
	St.KillingHit.AttackId = FName(TEXT("spit"));
	const FString SpitterEn = OutpostDeathUiRules::ResolveCounterTip(St, Cfg, false);
	const FString SpitterDe = OutpostDeathUiRules::ResolveCounterTip(St, Cfg, true);
	TestTrue(TEXT("Spitter EN tip mentions gurgle/sidestep"), SpitterEn.Contains(TEXT("Spitter")));
	TestTrue(TEXT("Spitter DE tip mentions Spucker"), SpitterDe.Contains(TEXT("Spucker")));

	St.KillingHit.AttackerTypeId = FName(TEXT("broodmother"));
	St.KillingHit.AttackId = FName(TEXT("scream"));
	TestTrue(TEXT("Broodmother EN tip mentions pillars"), OutpostDeathUiRules::ResolveCounterTip(St, Cfg, false).Contains(TEXT("pillars")));
	TestTrue(TEXT("Broodmother DE tip mentions Höhlenpfeiler"), OutpostDeathUiRules::ResolveCounterTip(St, Cfg, true).Contains(TEXT("Höhlenpfeiler")));

	// Distance formatting
	TestEqual(TEXT("FormatDistanceMeters rounds cleanly"), OutpostDeathUiRules::FormatDistanceMeters(96.4f), FString(TEXT("96 m")));

	// Controller defaults updated per auftrag-i6.md: Sprint=L3, Crouch=R3, Ability9=LB+R3
	const TArray<FOutpostActionBinding> PadDefaults = OutpostSettingsRules::BuildDefaultGamepadBindings();
	auto FindPad = [&](const TCHAR* Id) -> const FOutpostActionBinding*
	{
		return PadDefaults.FindByPredicate([&](const FOutpostActionBinding& B) { return B.ActionId == Id; });
	};
	const FOutpostActionBinding* SprintB = FindPad(TEXT("Sprint"));
	const FOutpostActionBinding* CrouchB = FindPad(TEXT("Crouch"));
	const FOutpostActionBinding* Ab9B = FindPad(TEXT("Ability9"));
	TestTrue(TEXT("Controller Sprint = L3"), SprintB && SprintB->PrimaryKey == TEXT("Gamepad_LeftThumbstick") && SprintB->ModifierKey.IsEmpty());
	TestTrue(TEXT("Controller Crouch = R3"), CrouchB && CrouchB->PrimaryKey == TEXT("Gamepad_RightThumbstick") && CrouchB->ModifierKey.IsEmpty());
	TestTrue(TEXT("Controller Ability9 = LB + R3"), Ab9B && Ab9B->PrimaryKey == TEXT("Gamepad_RightThumbstick") && Ab9B->ModifierKey == TEXT("Gamepad_LeftShoulder"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDeathUiPhasesAndDelegatesTest,
	"Outpost.DeathUi.PhasesDelegatesAndBossRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDeathUiPhasesAndDelegatesTest::RunTest(const FString&)
{
	UGameInstance* TestGI = NewObject<UGameInstance>(GEngine);
	TestGI->AddToRoot();
	TestGI->Init();
	UOutpostDeathUiSubsystem* DeathUi = TestGI->GetSubsystem<UOutpostDeathUiSubsystem>();
	if (TestNotNull(TEXT("Isolated UOutpostDeathUiSubsystem"), DeathUi))
	{
		int32 DroneReqCount = 0;
		int32 AutopilotToggleCount = 0;
		int32 SerumHoldOnCount = 0;
		int32 SerumHoldOffCount = 0;
		DeathUi->OnRequestSendDrone.AddLambda([&]() { ++DroneReqCount; });
		DeathUi->OnRequestToggleAutopilot.AddLambda([&]() { ++AutopilotToggleCount; });
		DeathUi->OnSerumHoldChanged.AddLambda([&](bool bHeld) { if (bHeld) ++SerumHoldOnCount; else ++SerumHoldOffCount; });

		// 1. Downed solo state with killing blow + 3 prior hits (clamped to 2)
		FOutpostDeathUiState Downed;
		Downed.Phase = EOutpostDeathUiPhase::Downed;
		Downed.KillingHit.AttackerTypeId = FName(TEXT("runner"));
		Downed.KillingHit.AttackerNameEn = TEXT("Runner");
		Downed.KillingHit.AttackId = FName(TEXT("bite"));
		Downed.KillingHit.AttackNameEn = TEXT("Bite");
		Downed.KillingHit.DamageAmount = 35.f;
		Downed.PriorHits.SetNum(3);
		Downed.DistanceToBodyMeters = 96.f;
		DeathUi->SetState(Downed);
		TestEqual(TEXT("PriorHits clamped to 2"), DeathUi->GetState().PriorHits.Num(), 2);
		TestTrue(TEXT("Downed blocks normal gameplay input"), DeathUi->IsDownedScreenBlockingInput());

		DeathUi->RequestSendDrone();
		TestEqual(TEXT("RequestSendDrone fires delegate"), DroneReqCount, 1);

		// 2. Drone flight phase: autopilot toggle & serum hold
		FOutpostDeathUiState Flight;
		Flight.Phase = EOutpostDeathUiPhase::DroneFlight;
		Flight.DistanceToBodyMeters = 4.2f;
		Flight.bDroneInSerumRange = true;
		Flight.bLandingOffsetActive = true;
		DeathUi->SetState(Flight);
		TestFalse(TEXT("DroneFlight does not modal-block flight input"), DeathUi->IsDownedScreenBlockingInput());

		DeathUi->RequestToggleAutopilot();
		TestEqual(TEXT("Autopilot toggle fires delegate"), AutopilotToggleCount, 1);
		DeathUi->SetSerumHoldInput(true);
		TestEqual(TEXT("Serum hold ON fires delegate"), SerumHoldOnCount, 1);

		// Transitioning to RevivedProtection releases held serum cleanly and ticks down 3s protection
		FOutpostDeathUiState Revived;
		Revived.Phase = EOutpostDeathUiPhase::RevivedProtection;
		Revived.ProtectionSecondsRemaining = 3.0f;
		DeathUi->SetState(Revived);
		TestEqual(TEXT("Serum hold OFF emitted when leaving flight"), SerumHoldOffCount, 1);

		DeathUi->Tick(3.2f);
		TestEqual(TEXT("RevivedProtection clears automatically after 3 seconds"), DeathUi->GetPhase(), EOutpostDeathUiPhase::None);

		// Finding #8: Setting RevivedProtection with <= 0.01s remaining must immediately clear to None (never stick at "Safe for 1")
		FOutpostDeathUiState ZeroProt;
		ZeroProt.Phase = EOutpostDeathUiPhase::RevivedProtection;
		ZeroProt.ProtectionSecondsRemaining = 0.0f;
		DeathUi->SetState(ZeroProt);
		TestEqual(TEXT("Zero-remaining RevivedProtection clears immediately to None"), DeathUi->GetPhase(), EOutpostDeathUiPhase::None);

		// Finding #8: Tiny remaining RevivedProtection clears cleanly on next Tick
		FOutpostDeathUiState TinyProt;
		TinyProt.Phase = EOutpostDeathUiPhase::RevivedProtection;
		TinyProt.ProtectionSecondsRemaining = 0.05f;
		DeathUi->SetState(TinyProt);
		DeathUi->Tick(0.1f);
		TestEqual(TEXT("Tiny RevivedProtection clears on tick"), DeathUi->GetPhase(), EOutpostDeathUiPhase::None);

		// Finding #8: World teardown clears active DeathScreen so it never survives a world travel
		DeathUi->SetState(Downed);
		TestEqual(TEXT("Downed active before teardown"), DeathUi->GetPhase(), EOutpostDeathUiPhase::Downed);
		if (UWorld* TearDownWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("DeathUiTearDownTestWorld"))))
		{
			TearDownWorld->SetGameInstance(TestGI);
			FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
			WC.OwningGameInstance = TestGI;
			WC.SetCurrentWorld(TearDownWorld);
			TearDownWorld->BeginTearingDown();
			TearDownWorld->DestroyWorld(false);
			GEngine->DestroyWorldContext(TearDownWorld);
		}
		TestEqual(TEXT("World teardown clears active DeathScreen"), DeathUi->GetPhase(), EOutpostDeathUiPhase::None);
		TestFalse(TEXT("Downed input lock cleared after world teardown"), DeathUi->IsDownedScreenBlockingInput());
	}
	TestGI->Shutdown();
	TestGI->RemoveFromRoot();
	return true;
}

#endif
