#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostMenu.h"
#include "OutpostSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool FindNullMenuJson(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutPath)
	{
		if (!Value.IsValid() || Value->IsNull())
		{
			OutPath = Path;
			return true;
		}
		if (Value->Type == EJson::Object)
		{
			if (const TSharedPtr<FJsonObject> Obj = Value->AsObject(); Obj.IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
				{
					const FString Child = Path.IsEmpty() ? Pair.Key : (Path + TEXT(".") + Pair.Key);
					if (FindNullMenuJson(Pair.Value, Child, OutPath))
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
				if (FindNullMenuJson(Arr[i], FString::Printf(TEXT("%s[%d]"), *Path, i), OutPath))
				{
					return true;
				}
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuConfigAssetsAndLocTest,
	"Outpost.Menu.ConfigAssetsAndLocalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuConfigAssetsAndLocTest::RunTest(const FString&)
{
	const FString MenuJsonPath = FPaths::ProjectContentDir() / TEXT("Data/menu.json");
	FString JsonText;
	if (!TestTrue(TEXT("menu.json readable"), FFileHelper::LoadFileToString(JsonText, *MenuJsonPath)))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!TestTrue(TEXT("menu.json valid JSON syntax"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}

	FString NullPath;
	TestFalse(FString::Printf(TEXT("menu.json has no null values (found: %s)"), *NullPath),
		FindNullMenuJson(MakeShared<FJsonValueObject>(Root), FString(), NullPath));

	FOutpostMenuConfig Config;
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
	TestTrue(FString::Printf(TEXT("menu.json strict parse ok (%s)"), *FailReason.ToString()), bStrictOk);
	TestEqual(TEXT("menu.json has zero unknown-key diagnostics"), Diagnostics.Num(), 0);

	// Check bundled menu images exist and stay within the 8 MB image budget.
	const FString ImageFiles[] = {
		Config.Images.MainBackground,
		Config.Images.TitleLogo,
		Config.Images.TagIntact,
		Config.Images.TagSeam,
		Config.Images.Emblem,
	};
	int64 TotalImageBytes = 0;
	for (const FString& Rel : ImageFiles)
	{
		const FString Full = FPaths::ProjectContentDir() / Rel;
		const int64 Size = IFileManager::Get().FileSize(*Full);
		TestTrue(FString::Printf(TEXT("menu image exists: %s"), *Rel), Size > 0);
		if (Size > 0)
		{
			TotalImageBytes += Size;
		}
	}
	TestTrue(FString::Printf(TEXT("total menu images (%lld bytes) <= 8 MB"), TotalImageBytes), TotalImageBytes <= 8ll * 1024ll * 1024ll);

	// Check bundled TTF fonts and OFL license files.
	TestTrue(TEXT("Rokkitt TTF exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / Config.DisplayFontFile)));
	TestTrue(TEXT("LibreFranklin TTF exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / Config.BodyFontFile)));
	TestTrue(TEXT("Rokkitt OFL license exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / TEXT("Fonts/OFL-Rokkitt.txt"))));
	TestTrue(TEXT("LibreFranklin OFL license exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / TEXT("Fonts/OFL.txt"))));

	// Check credits.txt parses cleanly and includes mandatory Jam AI + license disclosures.
	TArray<FOutpostCreditsSection> Credits;
	FString CreditsErr;
	const FString CreditsPath = FPaths::ProjectContentDir() / Config.CreditsFile;
	TestTrue(FString::Printf(TEXT("credits.txt loaded (%s)"), *CreditsErr), OutpostMenuRules::LoadCreditsFromFile(CreditsPath, Credits, &CreditsErr));
	TestTrue(TEXT("credits has multiple sections"), Credits.Num() >= 4);
	bool bHasAiSection = false;
	bool bHasFontsOrAssets = false;
	for (const FOutpostCreditsSection& Sec : Credits)
	{
		if (Sec.Title.Contains(TEXT("AI"), ESearchCase::IgnoreCase) && !Sec.Entries.IsEmpty())
		{
			bHasAiSection = true;
		}
		if ((Sec.Title.Contains(TEXT("Font"), ESearchCase::IgnoreCase) || Sec.Title.Contains(TEXT("Asset"), ESearchCase::IgnoreCase)) && !Sec.Entries.IsEmpty())
		{
			bHasFontsOrAssets = true;
		}
	}
	TestTrue(TEXT("credits includes AI tools section"), bHasAiSection);
	TestTrue(TEXT("credits includes fonts/assets licenses section"), bHasFontsOrAssets);

	// Localization roundtrip EN <-> DE.
	OutpostMenuRules::RegisterLocalization(Config);
	const FString SavedCulture = FInternationalization::Get().GetCurrentCulture()->GetName();

	FInternationalization::Get().SetCurrentCulture(TEXT("en"));
	TestEqual(TEXT("EN Play"), OutpostMenuRules::GetLocalizedText(TEXT("Play"), TEXT("?")).ToString(), FString(TEXT("Play")));
	TestEqual(TEXT("EN Unstuck"), OutpostMenuRules::GetLocalizedText(TEXT("Unstuck"), TEXT("?")).ToString(), FString(TEXT("Unstuck")));

	FInternationalization::Get().SetCurrentCulture(TEXT("de"));
	TestEqual(TEXT("DE Play"), OutpostMenuRules::GetLocalizedText(TEXT("Play"), TEXT("?")).ToString(), FString(TEXT("Spielen")));
	TestEqual(TEXT("DE Unstuck"), OutpostMenuRules::GetLocalizedText(TEXT("Unstuck"), TEXT("?")).ToString(), FString(TEXT("Feststecken lösen")));

	FInternationalization::Get().SetCurrentCulture(SavedCulture);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuLayoutResolutionsTest,
	"Outpost.Menu.LayoutResolutions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuLayoutResolutionsTest::RunTest(const FString&)
{
	FOutpostMenuConfig Config;
	OutpostMenuRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/menu.json"), Config);

	const FVector2f Resolutions[] = {
		FVector2f(1920.f, 1080.f), // 1080p 16:9
		FVector2f(2560.f, 1440.f), // 1440p 16:9
		FVector2f(3840.f, 2160.f), // 4K 16:9
		FVector2f(2560.f, 1080.f), // 21:9 ultrawide
		FVector2f(3440.f, 1440.f), // 21:9 UWQHD
	};

	for (const FVector2f& Res : Resolutions)
	{
		const FOutpostMenuLayoutMetrics M = OutpostMenuRules::ComputeLayoutMetrics(Res, Config);
		const FString Tag = FString::Printf(TEXT("%.0fx%.0f"), Res.X, Res.Y);

		TestTrue(Tag + TEXT(": title inside viewport"), M.TitleRect.Left >= 0.f && M.TitleRect.Right() <= Res.X && M.TitleRect.Top >= 0.f);
		TestTrue(Tag + TEXT(": main list inside viewport"), M.MainListRect.Left >= 0.f && M.MainListRect.Bottom() <= Res.Y);
		TestTrue(Tag + TEXT(": panel inside viewport"), M.PanelRect.Left >= 0.f && M.PanelRect.Right() <= Res.X && M.PanelRect.Bottom() <= Res.Y);
		TestTrue(Tag + TEXT(": footer inside viewport"), M.FooterRect.Left >= 0.f && M.FooterRect.Bottom() <= Res.Y);

		TestFalse(Tag + TEXT(": main list does not overlap panel"), M.MainListRect.Overlaps(M.PanelRect));
		TestFalse(Tag + TEXT(": escape list does not overlap panel"), M.EscapeListRect.Overlaps(M.PanelRect));
		TestFalse(Tag + TEXT(": footer does not overlap panel"), M.FooterRect.Overlaps(M.PanelRect));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuPendulumTest,
	"Outpost.Menu.PendulumAndReducedMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuPendulumTest::RunTest(const FString&)
{
	FOutpostMenuConfig Config;
	OutpostMenuRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/menu.json"), Config);

	// 1. Reduced motion freezes tags completely (neither wind nor mouse nudge moves them).
	FOutpostDogTagPendulum Still;
	Still.Initialize(Config.Pendulum);
	const float RestA0 = Still.Tags[0].TagAngle;
	const float RestA1 = Still.Tags[1].TagAngle;
	Still.NudgeByPointerDeltaX(20.f, true);
	for (int32 i = 0; i < 60; ++i)
	{
		Still.Step(1.f / 60.f, true);
	}
	TestEqual(TEXT("reduced motion keeps tag 0 still"), Still.Tags[0].TagAngle, RestA0);
	TestEqual(TEXT("reduced motion keeps tag 1 still"), Still.Tags[1].TagAngle, RestA1);

	// 2. Normal mode swings with wind, reacts to mouse nudge, and enforces collision separation.
	FOutpostDogTagPendulum Live;
	Live.Initialize(Config.Pendulum);
	Live.NudgeByPointerDeltaX(24.f, false);
	TestTrue(TEXT("mouse nudge imparts velocity"), FMath::Abs(Live.Tags[0].TagVel) > 0.1f);
	for (int32 i = 0; i < 180; ++i)
	{
		Live.Step(1.f / 60.f, false);
		const float Separation = Live.Tags[0].TagAngle - Live.Tags[1].TagAngle;
		TestTrue(TEXT("front and rear tags never pass through each other"), Separation >= Config.Pendulum.CollisionOffset - 0.001f);
	}
	TestTrue(TEXT("pendulum moved from initial rest"), !FMath::IsNearlyEqual(Live.Tags[0].TagAngle, RestA0, 1e-4f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuSettingsAndConflictsTest,
	"Outpost.Menu.SettingsPersistenceAndConflicts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuSettingsAndConflictsTest::RunTest(const FString&)
{
	FOutpostSettingsData Data;
	Data.KeyBindings = OutpostSettingsRules::BuildDefaultKeyBindings();
	Data.GamepadBindings = OutpostSettingsRules::BuildDefaultGamepadBindings();
	Data.ResolutionX = 2560;
	Data.ResolutionY = 1440;
	Data.QualityLevel = 3;
	Data.MasterVolume = 65;
	Data.TextLanguage = TEXT("de");
	Data.HudVariant = TEXT("bar");
	Data.HudAmmoMode = TEXT("number");
	Data.InterfaceSizePercent = 115;
	Data.bFewerFlashes = true;
	Data.ColorBlindMode = EOutpostColorBlindMode::RedGreen;

	// Rebind "Reload" onto "Q" (currently SwapWeapons) -> must detect conflict and clear SwapWeapons.
	const int32 ReloadIdx = Data.KeyBindings.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("Reload"); });
	const int32 SwapIdx = Data.KeyBindings.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("SwapWeapons"); });
	if (!TestTrue(TEXT("found Reload and SwapWeapons defaults"), ReloadIdx != INDEX_NONE && SwapIdx != INDEX_NONE))
	{
		return false;
	}
	const FOutpostBindingConflict KeyConflict = OutpostSettingsRules::RebindActionInList(Data.KeyBindings, ReloadIdx, TEXT("Q"));
	TestTrue(TEXT("rebind detected conflict"), KeyConflict.bHadConflict);
	TestEqual(TEXT("conflict points to SwapWeapons"), KeyConflict.ConflictingActionId, FString(TEXT("SwapWeapons")));
	TestEqual(TEXT("Reload now bound to Q"), Data.KeyBindings[ReloadIdx].PrimaryKey, FString(TEXT("Q")));
	TestFalse(TEXT("SwapWeapons cleared on conflict"), Data.KeyBindings[SwapIdx].IsBound());
	TestEqual(TEXT("no duplicate keybindings remain"), OutpostSettingsRules::FindDuplicateBindingIndices(Data.KeyBindings).Num(), 0);

	// Controller chord conflict: rebind Ability5 onto LB + X (currently Ability4).
	const int32 Ab4Idx = Data.GamepadBindings.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("Ability4"); });
	const int32 Ab5Idx = Data.GamepadBindings.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("Ability5"); });
	if (TestTrue(TEXT("found Ability4 and Ability5 controller defaults"), Ab4Idx != INDEX_NONE && Ab5Idx != INDEX_NONE))
	{
		const FOutpostBindingConflict PadConflict = OutpostSettingsRules::RebindActionInList(
			Data.GamepadBindings, Ab5Idx, TEXT("Gamepad_FaceButton_Left"), TEXT("Gamepad_LeftShoulder"));
		TestTrue(TEXT("controller chord conflict detected"), PadConflict.bHadConflict);
		TestEqual(TEXT("controller conflict points to Ability4"), PadConflict.ConflictingActionId, FString(TEXT("Ability4")));
		TestFalse(TEXT("Ability4 cleared on chord conflict"), Data.GamepadBindings[Ab4Idx].IsBound());
	}

	// Persistence roundtrip (survives restart).
	const FString TempPath = FPaths::ProjectSavedDir() / TEXT("Config/OutpostSettings_AutoTest.json");
	FString Err;
	TestTrue(FString::Printf(TEXT("save settings JSON (%s)"), *Err), OutpostSettingsRules::SaveDataToFile(Data, TempPath, &Err));

	FOutpostSettingsData Loaded;
	TestTrue(FString::Printf(TEXT("load settings JSON (%s)"), *Err), OutpostSettingsRules::LoadDataFromFile(TempPath, Loaded, &Err));
	IFileManager::Get().Delete(*TempPath, false, true, true);

	TestEqual(TEXT("persisted ResolutionX"), Loaded.ResolutionX, 2560);
	TestEqual(TEXT("persisted QualityLevel"), Loaded.QualityLevel, 3);
	TestEqual(TEXT("persisted MasterVolume"), Loaded.MasterVolume, 65);
	TestEqual(TEXT("persisted TextLanguage"), Loaded.TextLanguage, FString(TEXT("de")));
	TestEqual(TEXT("persisted HudVariant"), Loaded.HudVariant, FString(TEXT("bar")));
	TestEqual(TEXT("persisted HudAmmoMode"), Loaded.HudAmmoMode, FString(TEXT("number")));
	TestEqual(TEXT("persisted InterfaceSizePercent"), Loaded.InterfaceSizePercent, 115);
	TestEqual(TEXT("persisted bFewerFlashes"), Loaded.bFewerFlashes, true);
	TestEqual(TEXT("persisted Reload key"), Loaded.KeyBindings[ReloadIdx].PrimaryKey, FString(TEXT("Q")));

	// Reset only Interface tab; Display and Comfort must stay untouched.
	OutpostSettingsRules::ResetTab(Loaded, EOutpostSettingsTab::Interface, OutpostSettingsRules::BuildDefaultKeyBindings(), OutpostSettingsRules::BuildDefaultGamepadBindings());
	TestEqual(TEXT("Interface reset HudVariant"), Loaded.HudVariant, FString(TEXT("line")));
	TestEqual(TEXT("Interface reset InterfaceSizePercent"), Loaded.InterfaceSizePercent, 100);
	TestEqual(TEXT("Display unaffected by Interface reset"), Loaded.ResolutionX, 2560);
	TestEqual(TEXT("Comfort unaffected by Interface reset"), Loaded.bFewerFlashes, true);

	// OS culture auto-detection and slider mappings.
	const TArray<FString> Supported = { TEXT("en"), TEXT("de") };
	TestEqual(TEXT("de-DE resolves to de"), OutpostSettingsRules::ResolveInitialLanguage(TEXT("de-DE"), Supported), FString(TEXT("de")));
	TestEqual(TEXT("en-US resolves to en"), OutpostSettingsRules::ResolveInitialLanguage(TEXT("en-US"), Supported), FString(TEXT("en")));
	TestEqual(TEXT("unsupported sv-SE falls back to en"), OutpostSettingsRules::ResolveInitialLanguage(TEXT("sv-SE"), Supported), FString(TEXT("en")));
	TestTrue(TEXT("mouse slider 45 maps near 1.0"), FMath::IsNearlyEqual(OutpostSettingsRules::MouseSliderToScale(45), 1.0f, 0.01f));
	TestTrue(TEXT("brightness slider 50 maps to 2.2 gamma"), FMath::IsNearlyEqual(OutpostSettingsRules::BrightnessSliderToGamma(50), 2.2f, 0.01f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuUnstuckRulesTest,
	"Outpost.Menu.UnstuckServerValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuUnstuckRulesTest::RunTest(const FString&)
{
	int32 Remaining = 0;

	// Alive player with elapsed cooldown is allowed.
	TestEqual(TEXT("unstuck allowed after cooldown"),
		OutpostMenuRules::EvaluateUnstuckRequest(true, 100.0, 20.0, 60.f, Remaining),
		EOutpostUnstuckDenyReason::Allowed);
	TestEqual(TEXT("remaining cooldown is 0"), Remaining, 0);

	// Alive player inside cooldown is denied with remaining seconds.
	TestEqual(TEXT("unstuck blocked during cooldown"),
		OutpostMenuRules::EvaluateUnstuckRequest(true, 100.0, 75.5, 60.f, Remaining),
		EOutpostUnstuckDenyReason::Cooldown);
	TestEqual(TEXT("remaining cooldown rounded up"), Remaining, 36);

	// Downed player is denied.
	TestEqual(TEXT("unstuck blocked while downed"),
		OutpostMenuRules::EvaluateUnstuckRequest(false, 200.0, 0.0, 60.f, Remaining),
		EOutpostUnstuckDenyReason::Dead);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuSessionOverlayTest,
	"Outpost.Menu.SessionOverlayAndNewControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMenuSessionOverlayTest::RunTest(const FString&)
{
	FOutpostMenuConfig Config;
	OutpostMenuRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/menu.json"), Config);
	OutpostMenuRules::RegisterLocalization(Config);

	// 1. SearchingServer shows inline search with Cancel button and never exposes server address/key.
	const FOutpostSessionOverlayModel SearchModel = OutpostMenuRules::BuildSessionOverlayModel(
		EOutpostSessionState::SearchingServer, 0.f, FText::FromString(TEXT("Checking server...")));
	TestTrue(TEXT("searching shows inline block"), SearchModel.bShowSearchingInline);
	TestTrue(TEXT("searching offers Cancel"), SearchModel.bShowCancelButton);
	TestFalse(TEXT("searching does not open reconnect overlay"), SearchModel.bShowConnectionOverlay);
	TestFalse(TEXT("searching does not close menu yet"), SearchModel.bShouldCloseMenu);

	// 2. Reconnecting shows countdown in seconds and Cancel, without offering offline fallback prematurely.
	const FOutpostSessionOverlayModel ReconnModel = OutpostMenuRules::BuildSessionOverlayModel(
		EOutpostSessionState::Reconnecting, 18.2f, FText::FromString(TEXT("Connection lost. Reconnecting...")));
	TestTrue(TEXT("reconnecting opens overlay"), ReconnModel.bShowConnectionOverlay);
	TestTrue(TEXT("reconnecting offers Cancel"), ReconnModel.bShowCancelButton);
	TestFalse(TEXT("reconnecting does not offer offline yet"), ReconnModel.bShowPlayOfflineButton);
	TestEqual(TEXT("reconnect seconds rounded up"), ReconnModel.ReconnectSecondsRemaining, 19);
	TestTrue(TEXT("reconnect detail includes countdown seconds"), ReconnModel.DetailText.Contains(TEXT("19")));

	// 3. ReconnectTimedOut offers Continue offline and Main menu.
	const FOutpostSessionOverlayModel TimedOutModel = OutpostMenuRules::BuildSessionOverlayModel(
		EOutpostSessionState::ReconnectTimedOut, 0.f, FText::FromString(TEXT("Server unreachable. Continue offline?")));
	TestTrue(TEXT("timed out keeps overlay open"), TimedOutModel.bShowConnectionOverlay);
	TestTrue(TEXT("timed out offers PlayOffline"), TimedOutModel.bShowPlayOfflineButton);
	TestTrue(TEXT("timed out offers Main menu"), TimedOutModel.bShowMainMenuButton);
	TestFalse(TEXT("timed out hides Cancel"), TimedOutModel.bShowCancelButton);

	// 4. PlayingOnline and PlayingOffline close the menu cleanly.
	TestTrue(TEXT("PlayingOnline closes menu"),
		OutpostMenuRules::BuildSessionOverlayModel(EOutpostSessionState::PlayingOnline, 0.f, FText::GetEmpty()).bShouldCloseMenu);
	TestTrue(TEXT("PlayingOffline closes menu"),
		OutpostMenuRules::BuildSessionOverlayModel(EOutpostSessionState::PlayingOffline, 0.f, FText::GetEmpty()).bShouldCloseMenu);

	// 5. Updated controls: V (perspective test) and F4 (camera shake toggle) exist in menu.json defaults.
	const bool bHasV = Config.DefaultKeyBindings.ContainsByPredicate([](const FOutpostActionBinding& B)
	{
		return B.ActionId == TEXT("TogglePerspective") && B.PrimaryKey == TEXT("V");
	});
	const bool bHasF4 = Config.DefaultKeyBindings.ContainsByPredicate([](const FOutpostActionBinding& B)
	{
		return B.ActionId == TEXT("ToggleCameraShake") && B.PrimaryKey == TEXT("F4");
	});
	TestTrue(TEXT("menu.json defines V for perspective test"), bHasV);
	TestTrue(TEXT("menu.json defines F4 for camera shake toggle"), bHasF4);

	return true;
}

#endif
