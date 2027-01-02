#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostHud.h"
#include "OutpostQuest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

namespace
{
	bool FindNullHudJson(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutPath)
	{
		if (!Value.IsValid() || Value->IsNull())
		{
			OutPath = Path;
			return true;
		}
		if (Value->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> Obj = Value->AsObject();
			if (Obj.IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
				{
					const FString Child = Path.IsEmpty() ? Pair.Key : (Path + TEXT(".") + Pair.Key);
					if (FindNullHudJson(Pair.Value, Child, OutPath))
					{
						return true;
					}
				}
			}
		}
		else if (Value->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
			for (int32 i = 0; i < Arr.Num(); ++i)
			{
				if (FindNullHudJson(Arr[i], FString::Printf(TEXT("%s[%d]"), *Path, i), OutPath))
				{
					return true;
				}
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostHudConfigAndLocTest,
	"Outpost.Hud.ConfigAndLocalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostHudConfigAndLocTest::RunTest(const FString&)
{
	const FString HudJsonPath = FPaths::ProjectContentDir() / TEXT("Data/hud.json");
	FString JsonText;
	if (!TestTrue(TEXT("hud.json readable"), FFileHelper::LoadFileToString(JsonText, *HudJsonPath)))
	{
		return false;
	}

	// Strict JSON check: reject null values and unknown keys.
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!TestTrue(TEXT("hud.json valid JSON syntax"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}
	FString NullPath;
	TestFalse(FString::Printf(TEXT("hud.json has no null values (found: %s)"), *NullPath),
		FindNullHudJson(MakeShared<FJsonValueObject>(Root), FString(), NullPath));

	FOutpostHudConfig Config;
	FText FailReason;
	TArray<FJsonImportDiagnostic> Diagnostics;
	const bool bStrictOk = FJsonObjectConverter::JsonObjectToUStruct(
		Root.ToSharedRef(),
		&Config,
		0,
		0,
		true,
		&FailReason,
		nullptr,
		&Diagnostics,
		EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
	TestTrue(FString::Printf(TEXT("hud.json strict parse ok (%s)"), *FailReason.ToString()), bStrictOk);
	TestEqual(TEXT("hud.json has zero unknown-key diagnostics"), Diagnostics.Num(), 0);

	TestEqual(TEXT("default variant is line"), Config.Variant, FString(TEXT("line")));
	TestEqual(TEXT("skills count is 9"), Config.Skills.Num(), 9);
	TestTrue(TEXT("localization table populated"), Config.Localization.Num() >= 10);

	// Bundled Libre Franklin font + SIL OFL license file must be present.
	const FString FontPath = FPaths::ProjectContentDir() / Config.FontFile;
	const FString LicensePath = FPaths::ProjectContentDir() / TEXT("Fonts/OFL.txt");
	TestTrue(FString::Printf(TEXT("Libre Franklin font exists at %s"), *FontPath), IFileManager::Get().FileExists(*FontPath));
	TestTrue(FString::Printf(TEXT("OFL license exists at %s"), *LicensePath), IFileManager::Get().FileExists(*LicensePath));

	// Localization roundtrip using UE's game localization preview + async wait (editor-safe).
	OutpostHudLayout::RegisterLocalization(Config);
	FTextLocalizationManager& LocMgr = FTextLocalizationManager::Get();

	LocMgr.EnableGameLocalizationPreview(TEXT("en"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("EN Reload"), OutpostHudLayout::GetLocalizedText(TEXT("Reload"), TEXT("?")).ToString(), FString(TEXT("Reload")));
	TestEqual(TEXT("EN StanceCrouch"), OutpostHudLayout::GetLocalizedText(TEXT("StanceCrouch"), TEXT("?")).ToString(), FString(TEXT("Crouch")));

	LocMgr.EnableGameLocalizationPreview(TEXT("de"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("DE Reload"), OutpostHudLayout::GetLocalizedText(TEXT("Reload"), TEXT("?")).ToString(), FString(TEXT("Nachladen")));
	TestEqual(TEXT("DE StanceCrouch"), OutpostHudLayout::GetLocalizedText(TEXT("StanceCrouch"), TEXT("?")).ToString(), FString(TEXT("Hocken")));
	TestEqual(TEXT("DE StanceProne"), OutpostHudLayout::GetLocalizedText(TEXT("StanceProne"), TEXT("?")).ToString(), FString(TEXT("Liegen")));

	LocMgr.DisableGameLocalizationPreview();
	LocMgr.WaitForAsyncTasks();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostHudLayoutResolutionsTest,
	"Outpost.Hud.LayoutResolutions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostHudLayoutResolutionsTest::RunTest(const FString&)
{
	FOutpostHudConfig Config;
	const FString HudJsonPath = FPaths::ProjectContentDir() / TEXT("Data/hud.json");
	OutpostHudLayout::LoadConfigFromFile(HudJsonPath, Config);

	const FVector2f Resolutions[] = {
		FVector2f(1280.f, 720.f),  // 720p 16:9 minimum legible target
		FVector2f(1920.f, 1080.f), // 1080p 16:9
		FVector2f(2560.f, 1440.f), // 1440p 16:9
		FVector2f(3840.f, 2160.f), // 4K 16:9
		FVector2f(2560.f, 1080.f), // 21:9 ultrawide
		FVector2f(3440.f, 1440.f), // 21:9 UWQHD
	};
	const float Scales[] = { 75.f, 100.f, 125.f };

	for (const FVector2f& Res : Resolutions)
	{
		for (float ScalePct : Scales)
		{
			const FOutpostHudLayoutMetrics M = OutpostHudLayout::ComputeLayoutMetrics(Res, Config, ScalePct);
			const FString Tag = FString::Printf(TEXT("%.0fx%.0f @ %.0f%%"), Res.X, Res.Y, ScalePct);

			// Safe margins respected on all sides
			TestTrue(Tag + TEXT(": health inside safe left/right"), M.HealthBlock.Left >= M.SafeLeft - 0.5f && M.HealthBlock.Right() <= M.SafeRight + 0.5f);
			TestTrue(Tag + TEXT(": ammo inside safe left/right"), M.AmmoBlock.Left >= M.SafeLeft - 0.5f && M.AmmoBlock.Right() <= M.SafeRight + 0.5f);
			TestTrue(Tag + TEXT(": minimap inside safe top/right"), M.MinimapBlock.Top >= M.SafeTop - 0.5f && M.MinimapBlock.Right() <= M.SafeRight + 0.5f);

			// No overlaps between HUD blocks
			TestFalse(Tag + TEXT(": health does not overlap skills"), M.HealthBlock.Overlaps(M.SkillsBlock));
			TestFalse(Tag + TEXT(": skills do not overlap ammo"), M.SkillsBlock.Overlaps(M.AmmoBlock));
			TestFalse(Tag + TEXT(": minimap does not overlap quest"), M.MinimapBlock.Overlaps(M.QuestBlock));

			// Center combat sightline remains completely clear
			TestFalse(Tag + TEXT(": health outside center clear zone"), M.HealthBlock.Overlaps(M.CenterClearZone));
			TestFalse(Tag + TEXT(": skills outside center clear zone"), M.SkillsBlock.Overlaps(M.CenterClearZone));
			TestFalse(Tag + TEXT(": ammo outside center clear zone"), M.AmmoBlock.Overlaps(M.CenterClearZone));
			TestFalse(Tag + TEXT(": minimap outside center clear zone"), M.MinimapBlock.Overlaps(M.CenterClearZone));
			TestFalse(Tag + TEXT(": quest outside center clear zone"), M.QuestBlock.Overlaps(M.CenterClearZone));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostHudRulesTest,
	"Outpost.Hud.RulesAmmoGhost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostHudRulesTest::RunTest(const FString&)
{
	// Ammo bar threshold: <= 40 uses individual round ticks, > 40 switches to continuous line.
	TestTrue(TEXT("12 rounds -> individual bars"), OutpostHudLayout::UseIndividualAmmoBars(12, 40));
	TestTrue(TEXT("30 rounds -> individual bars"), OutpostHudLayout::UseIndividualAmmoBars(30, 40));
	TestTrue(TEXT("40 rounds -> individual bars"), OutpostHudLayout::UseIndividualAmmoBars(40, 40));
	TestFalse(TEXT("41 rounds -> continuous line"), OutpostHudLayout::UseIndividualAmmoBars(41, 40));
	TestFalse(TEXT("120 rounds -> continuous line"), OutpostHudLayout::UseIndividualAmmoBars(120, 40));

	// Ghost health decays toward lower HP after damage, and snaps up immediately on heal/respawn.
	const float AfterDamage = OutpostHudLayout::StepGhostHealth(100.f, 60.f, 100.f, 0.5f);
	TestTrue(TEXT("ghost decays smoothly below 100"), AfterDamage < 100.f && AfterDamage > 60.f);
	const float Settled = OutpostHudLayout::StepGhostHealth(AfterDamage, 60.f, 100.f, 5.f);
	TestEqual(TEXT("ghost settles at current health"), Settled, 60.f);
	const float AfterRespawn = OutpostHudLayout::StepGhostHealth(20.f, 100.f, 100.f, 0.016f);
	TestEqual(TEXT("ghost snaps up immediately on heal/respawn"), AfterRespawn, 100.f);

	// Server-reported damage direction relative to player view yaw (0=ahead, +90=right, -90=left, +/-180=behind).
	const FVector PlayerPos(1000.f, 2000.f, 0.f);
	TestEqual(TEXT("Damage ahead -> 0 deg"),
		AOutpostCharacter::ComputeRelativeDamageAngleDegrees(PlayerPos, 0.f, PlayerPos + FVector(300.f, 0.f, 0.f)), 0.f, 0.1f);
	TestEqual(TEXT("Damage right -> +90 deg"),
		AOutpostCharacter::ComputeRelativeDamageAngleDegrees(PlayerPos, 0.f, PlayerPos + FVector(0.f, 300.f, 0.f)), 90.f, 0.1f);
	TestEqual(TEXT("Damage left -> -90 deg"),
		AOutpostCharacter::ComputeRelativeDamageAngleDegrees(PlayerPos, 0.f, PlayerPos + FVector(0.f, -300.f, 0.f)), -90.f, 0.1f);
	TestTrue(TEXT("Damage behind -> +/-180 deg"),
		FMath::IsNearlyEqual(FMath::Abs(AOutpostCharacter::ComputeRelativeDamageAngleDegrees(PlayerPos, 0.f, PlayerPos + FVector(-300.f, 0.f, 0.f))), 180.f, 0.1f));

	// M1 Group 1: Boss bar names & bright paper attack announcements (H2 Porter, H8 Brood Mother) in EN & DE
	TestEqual(TEXT("Porter EN name"), OutpostHudLayout::ResolveBossDisplayName(EOutpostBossKind::Porter, false), FString(TEXT("The Porter")));
	TestEqual(TEXT("Porter DE name"), OutpostHudLayout::ResolveBossDisplayName(EOutpostBossKind::Porter, true), FString(TEXT("Der Porter")));
	TestEqual(TEXT("Brood Mother EN name"), OutpostHudLayout::ResolveBossDisplayName(EOutpostBossKind::BroodMother, false), FString(TEXT("Brood Mother")));
	TestEqual(TEXT("Brood Mother DE name"), OutpostHudLayout::ResolveBossDisplayName(EOutpostBossKind::BroodMother, true), FString(TEXT("Die Brutmutter")));

	FString AnnTitle, AnnDetail;
	TestTrue(TEXT("Brood Mother Scream announces cover card EN"),
		OutpostHudLayout::ResolveBossAnnouncement(EOutpostBossKind::BroodMother, EOutpostBossAction::ScreamWindup, false, AnnTitle, AnnDetail));
	TestTrue(TEXT("Brood Mother Scream EN mentions cover"), AnnDetail.Contains(TEXT("cover")));
	TestTrue(TEXT("Porter StuckInPillar announces back weakspot DE"),
		OutpostHudLayout::ResolveBossAnnouncement(EOutpostBossKind::Porter, EOutpostBossAction::StuckInPillar, true, AnnTitle, AnnDetail));
	TestTrue(TEXT("Porter StuckInPillar DE mentions Rücken"), AnnDetail.Contains(TEXT("Rücken")));
	TestFalse(TEXT("Idle boss produces no announcement card"),
		OutpostHudLayout::ResolveBossAnnouncement(EOutpostBossKind::Porter, EOutpostBossAction::Idle, false, AnnTitle, AnnDetail));

	// M1 Group 1: H7 Wave HUD formatting (warning, active, breach, retry)
	FOutpostReplicatedWaveState Wave;
	FString WaveMain, WaveSub;
	bool bWarn = false, bFail = false;
	Wave.bWarningPhase = true;
	Wave.WarningRemainingSeconds = 7.2f;
	TestTrue(TEXT("Wave warning formats cleanly EN"), OutpostHudLayout::FormatWaveStatusText(Wave, false, WaveMain, WaveSub, bWarn, bFail));
	TestTrue(TEXT("Wave warning flag true"), bWarn && WaveMain.Contains(TEXT("8s")));

	Wave = FOutpostReplicatedWaveState();
	Wave.bActive = true;
	Wave.CurrentStageIndex = 1;
	Wave.TotalStages = 3;
	Wave.RemainingEnemies = 9;
	Wave.BreachCount = 1;
	Wave.MaxBreaches = 3;
	TestTrue(TEXT("Active wave formats cleanly DE"), OutpostHudLayout::FormatWaveStatusText(Wave, true, WaveMain, WaveSub, bWarn, bFail));
	TestTrue(TEXT("Active wave DE shows stage 2 / 3 and 9 übrig"), WaveMain.Contains(TEXT("2 / 3")) && WaveMain.Contains(TEXT("9")));
	TestTrue(TEXT("Active wave DE shows breach subline"), WaveSub.Contains(TEXT("1 / 3")));

	// M1 Group 2: All 9 first-minutes onboarding hints (EN + DE, KB/M + Gamepad, one-time, early dismiss, toggleable)
	const EOutpostOnboardingHint AllNineHints[] = {
		EOutpostOnboardingHint::Move,
		EOutpostOnboardingHint::Pickup,
		EOutpostOnboardingHint::Aim,
		EOutpostOnboardingHint::Dodge,
		EOutpostOnboardingHint::SwapWeapon,
		EOutpostOnboardingHint::Repair,
		EOutpostOnboardingHint::Ladder,
		EOutpostOnboardingHint::SupplyCrate,
		EOutpostOnboardingHint::Serum,
	};
	for (EOutpostOnboardingHint Hint : AllNineHints)
	{
		FString KeyKb, TextEn, KeyPad, TextDe;
		TestTrue(TEXT("Hint formats EN KB/M"), OutpostHudLayout::FormatOnboardingHint(Hint, false, false, nullptr, KeyKb, TextEn) && !KeyKb.IsEmpty() && !TextEn.IsEmpty());
		TestTrue(TEXT("Hint formats DE Controller"), OutpostHudLayout::FormatOnboardingHint(Hint, true, true, nullptr, KeyPad, TextDe) && !KeyPad.IsEmpty() && !TextDe.IsEmpty());
		TestNotEqual(TEXT("Gamepad key label differs from KB/M key label"), KeyKb, KeyPad);
	}

	FOutpostOnboardingHintController Hints;
	TestFalse(TEXT("Disabled hints never show"), Hints.TryShowHint(EOutpostOnboardingHint::Move, false));
	TestTrue(TEXT("Move hint shows once when enabled"), Hints.TryShowHint(EOutpostOnboardingHint::Move, true));
	Hints.Tick(0.5f, true);
	TestTrue(TEXT("Move hint alpha is visible"), Hints.GetAlpha() > 0.9f);
	Hints.DismissIfMatches(EOutpostOnboardingHint::Move);
	TestEqual(TEXT("Dismissed Move hint clears active hint"), Hints.ActiveHint, EOutpostOnboardingHint::None);
	for (int32 i = 0; i < 6; ++i) { Hints.Tick(0.25f, true); } // clear 1.0s cooldown (Tick clamps dt to 0.25s)
	TestFalse(TEXT("Seen Move hint never repeats"), Hints.TryShowHint(EOutpostOnboardingHint::Move, true));
	TestTrue(TEXT("Next unseen hint (Aim) shows after cooldown"), Hints.TryShowHint(EOutpostOnboardingHint::Aim, true));
	Hints.Tick(0.1f, false); // toggle off mid-display
	TestEqual(TEXT("Toggling hints OFF immediately clears active hint"), Hints.ActiveHint, EOutpostOnboardingHint::None);

	// Review 28441c8 Finding 2: HUD prompt priority strictly matches OutpostQuestController.cpp:94-100 (ladder wins over quest & crate)
	TestEqual(TEXT("Climbing ladder beats quest and crate prompts"),
		OutpostHudLayout::ResolveInteractPromptKind(true, true, true, true),
		OutpostHudLayout::EInteractPromptKind::LadderLetGo);
	TestEqual(TEXT("Mountable nearby ladder beats quest and crate prompts on shared E key"),
		OutpostHudLayout::ResolveInteractPromptKind(false, true, true, true),
		OutpostHudLayout::EInteractPromptKind::LadderMount);
	TestEqual(TEXT("Quest prompt shows when no ladder is in reach"),
		OutpostHudLayout::ResolveInteractPromptKind(false, false, true, true),
		OutpostHudLayout::EInteractPromptKind::QuestAction);
	TestEqual(TEXT("Supply crate shows when neither ladder nor quest is in reach"),
		OutpostHudLayout::ResolveInteractPromptKind(false, false, false, true),
		OutpostHudLayout::EInteractPromptKind::SupplyCrate);
	TestEqual(TEXT("No prompt when nothing is in reach"),
		OutpostHudLayout::ResolveInteractPromptKind(false, false, false, false),
		OutpostHudLayout::EInteractPromptKind::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostHudHW1P6SupplyCratePromptTest,
	"Outpost.Hud.HW1P6_SupplyCrateOpenTakeAndHidePrompt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostHudHW1P6SupplyCratePromptTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test world for HW1 P6"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = WorldWrapper.GetTestWorld();
	WorldWrapper.BeginPlayInTestWorld();
	WorldWrapper.TickTestWorld(0.05f);

	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestData"), QuestData)
		|| !TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestTrue(TEXT("SupplyCrates loaded"), !QuestData->SupplyCrates().IsEmpty()))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);

	const FOutpostSupplyCrateDef& Crate = QuestData->SupplyCrates()[0];
	const FString Key = TEXT("HW1P6CrateHero");
	QuestSys->RegisterOrRestorePlayer(Key);

	// 1. Closed crate -> shows "öffnen" (DE) / "Open" (EN).
	FString LabelDe, LabelEn;
	TestTrue(TEXT("Closed crate shows DE prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, true, LabelDe, Key));
	TestTrue(TEXT("Closed crate DE prompt contains 'öffnen'"), LabelDe.Contains(TEXT("öffnen")));
	TestTrue(TEXT("Closed crate shows EN prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, false, LabelEn, Key));
	TestTrue(TEXT("Closed crate EN prompt contains 'Open'"), LabelEn.Contains(TEXT("Open")));

	// 2. Open crate (1st interact opens lid only) -> shows "nehmen" (DE) / "Take" (EN).
	TestTrue(TEXT("First interact opens lid"), QuestSys->TryInteractSupplyCrateForPlayer(Key, Crate.Location, Crate.Id));
	TestTrue(TEXT("Crate is now open"), QuestSys->IsSupplyCrateOpen(Crate.Id));
	TestFalse(TEXT("Crate not yet claimed"), QuestSys->HasPlayerClaimedSupplyCrate(Key, Crate.Id));

	TestTrue(TEXT("Open unclaimed crate shows DE prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, true, LabelDe, Key));
	TestTrue(TEXT("Open unclaimed crate DE prompt contains 'nehmen'"), LabelDe.Contains(TEXT("nehmen")));
	TestTrue(TEXT("Open unclaimed crate shows EN prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, false, LabelEn, Key));
	TestTrue(TEXT("Open unclaimed crate EN prompt contains 'Take'"), LabelEn.Contains(TEXT("Take")));

	// 3. Claimed crate (2nd interact takes contents) -> NO prompt shown!
	TestTrue(TEXT("Second interact claims contents"), QuestSys->TryInteractSupplyCrateForPlayer(Key, Crate.Location, Crate.Id));
	TestTrue(TEXT("Crate is now claimed"), QuestSys->HasPlayerClaimedSupplyCrate(Key, Crate.Id));

	TestFalse(TEXT("Claimed crate hides DE prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, true, LabelDe, Key));
	TestTrue(TEXT("Claimed crate leaves DE label empty"), LabelDe.IsEmpty());
	TestFalse(TEXT("Claimed crate hides EN prompt"),
		OutpostHudLayout::FindSupplyCratePromptInRange(QuestData, QuestSys, Crate.Location, false, LabelEn, Key));

	// 4. Real AOutpostHUD snapshot path on simulated remote client (client QuestSubsystem ignored;
	//    replicated AOutpostQuestState + LocalSummary drive "öffnen" -> "nehmen" -> hidden!).
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(Crate.Location + FVector(0.f, 0.f, 92.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("PC"), PC) && TestNotNull(TEXT("Hero"), Hero))
	{
		PC->Possess(Hero);
		const FString RealKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
		QuestSys->ResetAllProgress();
		QuestSys->RegisterOrRestorePlayer(RealKey);
		QuestSys->Tick(0.05f);

		FActorSpawnParameters HudParams = SpawnParams;
		HudParams.Owner = PC;
		AOutpostHUD* Hud = World->SpawnActor<AOutpostHUD>(FVector::ZeroVector, FRotator::ZeroRotator, HudParams);
		if (TestNotNull(TEXT("Real AOutpostHUD spawned"), Hud))
		{
			Hud->PlayerOwner = PC;
			Hud->SetSimulateRemoteClientForTests(true);

			// Closed crate on remote client HUD -> shows prompt ("Open" / "öffnen")
			Hud->RefreshSnapshotForTest(0.016f);
			TestTrue(TEXT("Client HUD shows prompt at closed crate"), Hud->GetSnapshot().bHasInteractPrompt);
			TestTrue(TEXT("Client HUD closed crate prompt says Open/öffnen"),
				Hud->GetSnapshot().InteractActionText.Contains(TEXT("Open"))
				|| Hud->GetSnapshot().InteractActionText.Contains(TEXT("öffnen")));

			// 1st interact opens lid -> sync replicated state -> client HUD shows "Take" / "nehmen"
			TestTrue(TEXT("Server opens crate lid"), QuestSys->TryInteractSupplyCrateForPlayer(RealKey, Crate.Location, Crate.Id));
			QuestSys->Tick(0.05f);
			Hud->RefreshSnapshotForTest(0.016f);
			TestTrue(TEXT("Client HUD shows prompt at open unclaimed crate"), Hud->GetSnapshot().bHasInteractPrompt);
			TestTrue(TEXT("Client HUD open crate prompt says Take/nehmen"),
				Hud->GetSnapshot().InteractActionText.Contains(TEXT("Take"))
				|| Hud->GetSnapshot().InteractActionText.Contains(TEXT("nehmen")));

			// 2nd interact claims contents -> sync replicated state -> client HUD HIDES prompt!
			TestTrue(TEXT("Server claims crate contents"), QuestSys->TryInteractSupplyCrateForPlayer(RealKey, Crate.Location, Crate.Id));
			QuestSys->Tick(0.05f);
			Hud->RefreshSnapshotForTest(0.016f);
			TestFalse(TEXT("Client HUD hides prompt after crate is claimed"), Hud->GetSnapshot().bHasInteractPrompt);
		}
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

#endif
