#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostDeathUi.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostSave.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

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

	// Check bundled menu images exist, are NOT Git LFS pointers, actually decode to non-zero pixels, and stay within 8 MB.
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
		TArray<uint8> Bytes;
		const bool bLoaded = FFileHelper::LoadFileToArray(Bytes, *Full);
		TestTrue(FString::Printf(TEXT("menu image readable: %s"), *Rel), bLoaded && Bytes.Num() > 0);
		if (!bLoaded || Bytes.IsEmpty())
		{
			continue;
		}
		TotalImageBytes += Bytes.Num();

		// Explicitly reject Git LFS pointer stubs using binary length + Memcmp (safe on arbitrary binary headers).
		static const ANSICHAR LfsPrefix[] = "version https://git-lfs.github.com";
		constexpr int32 LfsPrefixLen = sizeof(LfsPrefix) - 1;
		const bool bIsLfsStub = Bytes.Num() >= LfsPrefixLen && FMemory::Memcmp(Bytes.GetData(), LfsPrefix, LfsPrefixLen) == 0;
		TestFalse(FString::Printf(TEXT("menu image is not a Git LFS pointer: %s"), *Rel), bIsLfsStub);

		// Truly decode the image via UE 5.9 FImageUtils::DecompressImage.
		FImage Decoded;
		const bool bDecoded = FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Decoded);
		TestTrue(FString::Printf(TEXT("menu image decodes cleanly: %s"), *Rel),
			bDecoded && Decoded.SizeX > 0 && Decoded.SizeY > 0 && Decoded.RawData.Num() > 0);
	}
	TestTrue(FString::Printf(TEXT("total menu images (%lld bytes) <= 8 MB"), TotalImageBytes), TotalImageBytes <= 8ll * 1024ll * 1024ll);

	// Check bundled TTF fonts and OFL license files.
	TestTrue(TEXT("Rokkitt TTF exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / Config.DisplayFontFile)));
	TestTrue(TEXT("LibreFranklin TTF exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / Config.BodyFontFile)));
	TestTrue(TEXT("Rokkitt OFL license exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / TEXT("Fonts/OFL-Rokkitt.txt"))));
	TestTrue(TEXT("LibreFranklin OFL license exists"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / TEXT("Fonts/OFL.txt"))));

	// Check credits.txt parses cleanly and individually verifies mandatory Jam AI tools, fonts and third-party licenses.
	TArray<FOutpostCreditsSection> Credits;
	FString CreditsErr;
	const FString CreditsPath = FPaths::ProjectContentDir() / Config.CreditsFile;
	TestTrue(FString::Printf(TEXT("credits.txt loaded (%s)"), *CreditsErr), OutpostMenuRules::LoadCreditsFromFile(CreditsPath, Credits, &CreditsErr));
	TestTrue(TEXT("credits has multiple sections"), Credits.Num() >= 5);

	FString RawCredits;
	TestTrue(TEXT("credits.txt readable as raw UTF-8"), FFileHelper::LoadFileToString(RawCredits, *CreditsPath));
	const TCHAR* RequiredCreditsItems[] = {
		TEXT("Down Comes Heaven"),
		TEXT("Asmongold"),
		TEXT("Claude Opus 5.6"),
		TEXT("Claude Fable 5.2"),
		TEXT("Google Antigravity"),
		TEXT("Gemini 4 Neon"),
		TEXT("GPT 6.3 Astra"),
		TEXT("GPT 6.2 Sol"),
		TEXT("GPT Image 2"),
		TEXT("Sunburst"),
		TEXT("Council"),
		TEXT("YouTube"),
		TEXT("Context7"),
		TEXT("Grok Build"),
		TEXT("Grok 4.7"),
		TEXT("Grok Imagine"),
		TEXT("Rokkitt"),
		TEXT("Libre Franklin"),
		TEXT("Noto Sans"),
		TEXT("SIL Open Font License 1.1"),
		TEXT("SmallFlame01"),
		TEXT("polyhaven.com"),
		TEXT("ambientcg.com"),
		TEXT("Metal 063"),
		TEXT("CC0 1.0"),
		TEXT("BMad Method"),
		TEXT("three.js"),
		TEXT("Epic Games"),
	};
	for (const TCHAR* Token : RequiredCreditsItems)
	{
		TestTrue(FString::Printf(TEXT("credits.txt discloses '%s'"), Token), RawCredits.Contains(Token, ESearchCase::IgnoreCase));
	}
	// Pending-approval assets ("nach Freigabe") must NOT appear in credits.txt until shipped.
	TestFalse(TEXT("pending-approval Tree Stump 01 not prematurely in credits.txt"), RawCredits.Contains(TEXT("Tree Stump 01"), ESearchCase::IgnoreCase));
	TestFalse(TEXT("pending-approval Ground037 not prematurely in credits.txt"), RawCredits.Contains(TEXT("Ground037"), ESearchCase::IgnoreCase));

	// Check DefaultEngine.ini allows Motion Blur feature and does not hard-lock r.VSync or r.MotionBlurQuality under [SystemSettings].
	FString DefaultEngineIni;
	const FString IniPath = FPaths::ProjectConfigDir() / TEXT("DefaultEngine.ini");
	if (TestTrue(TEXT("DefaultEngine.ini readable"), FFileHelper::LoadFileToString(DefaultEngineIni, *IniPath)))
	{
		TestTrue(TEXT("DefaultEngine.ini enables r.DefaultFeature.MotionBlur=True so menu toggle works"),
			DefaultEngineIni.Contains(TEXT("r.DefaultFeature.MotionBlur=True")));
		TestFalse(TEXT("DefaultEngine.ini does not lock r.VSync=0"), DefaultEngineIni.Contains(TEXT("r.VSync=")));
		TestFalse(TEXT("DefaultEngine.ini does not lock r.MotionBlurQuality=0"), DefaultEngineIni.Contains(TEXT("r.MotionBlurQuality=")));
	}

	// Localization roundtrip EN <-> DE using UE's game localization preview + async wait (editor-safe, matching OutpostHudTests).
	OutpostMenuRules::RegisterLocalization(Config);
	FTextLocalizationManager& LocMgr = FTextLocalizationManager::Get();

	LocMgr.EnableGameLocalizationPreview(TEXT("en"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("EN Play"), OutpostMenuRules::GetLocalizedText(TEXT("Play"), TEXT("?")).ToString(), FString(TEXT("Play")));
	TestEqual(TEXT("EN Unstuck"), OutpostMenuRules::GetLocalizedText(TEXT("Unstuck"), TEXT("?")).ToString(), FString(TEXT("Unstuck")));

	LocMgr.EnableGameLocalizationPreview(TEXT("de"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("DE Play"), OutpostMenuRules::GetLocalizedText(TEXT("Play"), TEXT("?")).ToString(), FString(TEXT("Spielen")));
	TestEqual(TEXT("DE Unstuck"), OutpostMenuRules::GetLocalizedText(TEXT("Unstuck"), TEXT("?")).ToString(), FString(TEXT("Feststecken lösen")));

	LocMgr.DisableGameLocalizationPreview();
	LocMgr.WaitForAsyncTasks();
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
		FVector2f(1280.f, 720.f),  // 720p 16:9 minimum legible target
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

	// EnsureRequiredBindings preserves existing user keys when a newly added default action collides (Review finding #7).
	{
		TArray<FOutpostActionBinding> LegacyBindings;
		FOutpostActionBinding UserReload;
		UserReload.ActionId = TEXT("Reload");
		UserReload.LabelKey = TEXT("ActReload");
		UserReload.PrimaryKey = TEXT("E"); // User already bound E to Reload!
		LegacyBindings.Add(UserReload);

		TArray<FOutpostActionBinding> NewDefaults;
		FOutpostActionBinding DefReload = UserReload;
		DefReload.PrimaryKey = TEXT("R");
		FOutpostActionBinding DefUse;
		DefUse.ActionId = TEXT("Use");
		DefUse.LabelKey = TEXT("ActUse");
		DefUse.PrimaryKey = TEXT("E"); // New default collides with user's E!
		NewDefaults.Add(DefReload);
		NewDefaults.Add(DefUse);

		OutpostSettingsRules::EnsureRequiredBindings(LegacyBindings, NewDefaults);
		TestEqual(TEXT("EnsureRequiredBindings added missing Use action"), LegacyBindings.Num(), 2);
		TestEqual(TEXT("existing user Reload binding on E preserved"), LegacyBindings[0].PrimaryKey, FString(TEXT("E")));
		TestFalse(TEXT("colliding new Use default left unbound for UI highlight"), LegacyBindings[1].IsBound());
		TestEqual(TEXT("zero duplicate bindings created on migration"), OutpostSettingsRules::FindDuplicateBindingIndices(LegacyBindings).Num(), 0);
	}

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

	// 5. Updated controls from origin/main (menue.js + game-design.md): E Use, L Quests, M Map, Tab ShowEverything, V Perspective, F4 CameraShake, plus controller D-Pad/View.
	auto HasKey = [&](const TCHAR* ActId, const TCHAR* KeyName)
	{
		return Config.DefaultKeyBindings.ContainsByPredicate([&](const FOutpostActionBinding& B)
		{
			return B.ActionId == ActId && B.PrimaryKey == KeyName;
		});
	};
	auto HasPad = [&](const TCHAR* ActId, const TCHAR* KeyName)
	{
		return Config.DefaultGamepadBindings.ContainsByPredicate([&](const FOutpostActionBinding& B)
		{
			return B.ActionId == ActId && B.PrimaryKey == KeyName;
		});
	};
	TestTrue(TEXT("menu.json defines E for Use"), HasKey(TEXT("Use"), TEXT("E")));
	TestTrue(TEXT("menu.json defines L for Quests"), HasKey(TEXT("Quests"), TEXT("L")));
	TestTrue(TEXT("menu.json defines M for Map"), HasKey(TEXT("Map"), TEXT("M")));
	TestTrue(TEXT("menu.json defines Tab for ShowEverything"), HasKey(TEXT("ShowEverything"), TEXT("Tab")));
	TestTrue(TEXT("menu.json defines V for perspective test"), HasKey(TEXT("TogglePerspective"), TEXT("V")));
	TestTrue(TEXT("menu.json defines F4 for camera shake toggle"), HasKey(TEXT("ToggleCameraShake"), TEXT("F4")));
	TestTrue(TEXT("controller D-Pad Up -> Goggles (hold: show everything)"), HasPad(TEXT("Goggles"), TEXT("Gamepad_DPad_Up")));
	TestTrue(TEXT("controller D-Pad Down -> Device"), HasPad(TEXT("Device"), TEXT("Gamepad_DPad_Down")));
	TestTrue(TEXT("controller D-Pad Right -> Bag"), HasPad(TEXT("Bag"), TEXT("Gamepad_DPad_Right")));
	TestTrue(TEXT("controller View -> Map (hold: quests)"), HasPad(TEXT("Map"), TEXT("Gamepad_Special_Left")));

	// 6. World travel menu restoration strictly follows session state (Review finding #1).
	TestEqual(TEXT("PlayingOnline keeps menu closed after world load"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::PlayingOnline, true),
		EOutpostMenuScreen::Closed);
	TestEqual(TEXT("PlayingOffline keeps menu closed after world load"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::PlayingOffline, true),
		EOutpostMenuScreen::Closed);
	TestEqual(TEXT("Reconnecting restores ConnectionOverlay after world load"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::Reconnecting, true),
		EOutpostMenuScreen::ConnectionOverlay);
	TestEqual(TEXT("ReconnectTimedOut restores ConnectionOverlay after world load"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::ReconnectTimedOut, true),
		EOutpostMenuScreen::ConnectionOverlay);
	TestEqual(TEXT("SearchingServer restores MainMenu inline search"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::SearchingServer, false),
		EOutpostMenuScreen::MainMenu);
	TestEqual(TEXT("Idle opens MainMenu when auto-open allowed"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::Idle, true),
		EOutpostMenuScreen::MainMenu);
	TestEqual(TEXT("Idle stays Closed when auto-open suppressed"),
		OutpostMenuRules::ResolveDesiredScreenAfterWorldLoad(EOutpostSessionState::Idle, false),
		EOutpostMenuScreen::Closed);

	// 7. Provisional display mode confirmation (15 s auto-revert & confirm) + binding query API + OnBindingsChanged
	// Uses an isolated test UGameInstance and isolated temp storage file so real user settings are NEVER overwritten!
	const FString IsolatedSettingsPath = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostSettingsTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower) + TEXT(".json"));
	UGameInstance* TestGI = NewObject<UGameInstance>(GEngine);
	TestGI->AddToRoot();
	TestGI->Init();
	UOutpostSettings* SettingsObj = TestGI->GetSubsystem<UOutpostSettings>();
	if (TestNotNull(TEXT("isolated test UGameInstance provides UOutpostSettings"), SettingsObj))
	{
		SettingsObj->SetStorageFileOverrideForTests(IsolatedSettingsPath);
		SettingsObj->ConfigureDefaults(Config.DefaultKeyBindings, Config.DefaultGamepadBindings, { TEXT("en"), TEXT("de") });
		SettingsObj->MutableData().ScreenMode = 0;
		SettingsObj->MutableData().ResolutionX = 1920;
		SettingsObj->MutableData().ResolutionY = 1080;

		SettingsObj->ApplyVideoModeForConfirmation(1, 2560, 1440);
		TestTrue(TEXT("video confirm pending after mode change"), SettingsObj->HasPendingVideoModeConfirm());
		TestEqual(TEXT("pending resolution provisionally active"), SettingsObj->GetData().ResolutionX, 2560);
		TestEqual(TEXT("initial countdown is 15 s"), SettingsObj->GetPendingVideoModeSecondsRemaining(), 15);
		TestFalse(TEXT("10 s elapsed has not reverted yet"), SettingsObj->TickPendingVideoModeConfirm(10.f));
		TestEqual(TEXT("5 s remaining after 10 s"), SettingsObj->GetPendingVideoModeSecondsRemaining(), 5);
		TestTrue(TEXT("remaining 6 s triggers auto-revert"), SettingsObj->TickPendingVideoModeConfirm(6.f));
		TestFalse(TEXT("video confirm cleared after auto-revert"), SettingsObj->HasPendingVideoModeConfirm());
		TestEqual(TEXT("screen mode reverted to 0"), SettingsObj->GetData().ScreenMode, 0);
		TestEqual(TEXT("resolution reverted to 1920"), SettingsObj->GetData().ResolutionX, 1920);

		// Confirming keeps the new resolution and writes ONLY to IsolatedSettingsPath.
		SettingsObj->ApplyVideoModeForConfirmation(2, 1280, 720);
		TestTrue(TEXT("second video confirm pending"), SettingsObj->HasPendingVideoModeConfirm());
		SettingsObj->ConfirmPendingVideoMode();
		TestFalse(TEXT("video confirm cleared after Confirm"), SettingsObj->HasPendingVideoModeConfirm());
		TestEqual(TEXT("confirmed ScreenMode kept"), SettingsObj->GetData().ScreenMode, 2);
		TestEqual(TEXT("confirmed ResolutionX kept"), SettingsObj->GetData().ResolutionX, 1280);
		TestTrue(TEXT("isolated test settings file written"), IFileManager::Get().FileExists(*IsolatedSettingsPath));

		// Binding query API & OnBindingsChanged delegate.
		int32 BindChangeCount = 0;
		SettingsObj->OnBindingsChanged.AddLambda([&]() { ++BindChangeCount; });
		TestEqual(TEXT("GetPrimaryKeyForAction(Use) == E"), SettingsObj->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Use")), EKeys::E);
		TestTrue(TEXT("IsActionMatchingKey(Reload, R)"), SettingsObj->IsActionMatchingKey(TEXT("Reload"), EKeys::R));
		TestEqual(TEXT("GetBindingsForAction(Fire) returns KB+Pad"), SettingsObj->GetBindingsForAction(TEXT("Fire")).Num(), 2);
		const int32 UseIdx = SettingsObj->GetData().KeyBindings.IndexOfByPredicate([](const FOutpostActionBinding& B) { return B.ActionId == TEXT("Use"); });
		if (TestTrue(TEXT("found Use binding"), UseIdx != INDEX_NONE))
		{
			SettingsObj->RebindAction(EOutpostInputDevice::KeyboardMouse, UseIdx, TEXT("H"));
			TestEqual(TEXT("OnBindingsChanged fired on rebind"), BindChangeCount, 1);
			TestEqual(TEXT("GetPrimaryKeyForAction(Use) updated to H"), SettingsObj->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Use")), EKeys::H);
			TestTrue(TEXT("IsActionMatchingKey(Use, H) true after rebind"), SettingsObj->IsActionMatchingKey(TEXT("Use"), EKeys::H));
		}
	}
	TestGI->Shutdown();
	TestGI->RemoveFromRoot();
	IFileManager::Get().Delete(*IsolatedSettingsPath, false, true, true);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostUiFocusStackTest,
	"Outpost.Menu.UiFocusStackPriorityAndRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostUiFocusStackTest::RunTest(const FString&)
{
	FOutpostUiFocusStack Stack;
	TestTrue(TEXT("stack starts empty"), Stack.IsEmpty());
	TestEqual(TEXT("empty stack top is None"), Stack.Top(), EOutpostUiLayer::None);
	TestTrue(TEXT("inventory can open when stack empty"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::Inventory));
	TestTrue(TEXT("world map can open when stack empty"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::WorldMap));

	// 1. EndingScreen blocks Bag / Inventory, Questbook and WorldMap hotkeys (reviewer finding #1).
	Stack.Push(EOutpostUiLayer::EndingScreen);
	TestEqual(TEXT("top is EndingScreen"), Stack.Top(), EOutpostUiLayer::EndingScreen);
	TestTrue(TEXT("EndingScreen receives input"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::EndingScreen));
	TestFalse(TEXT("Inventory blocked while EndingScreen is open"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::Inventory));
	TestFalse(TEXT("Questbook blocked while EndingScreen is open"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::Questbook));
	TestFalse(TEXT("WorldMap blocked while EndingScreen is open"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::WorldMap));
	TestTrue(TEXT("MainOrEscapeMenu outranks EndingScreen"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::MainOrEscapeMenu));

	// 2. Main/Escape Menu over EndingScreen: menu takes focus, closing menu restores EndingScreen (finding #2).
	Stack.Push(EOutpostUiLayer::MainOrEscapeMenu);
	TestEqual(TEXT("MainOrEscapeMenu sits above EndingScreen"), Stack.Top(), EOutpostUiLayer::MainOrEscapeMenu);
	TestFalse(TEXT("EndingScreen blocked while MainOrEscapeMenu is open"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::EndingScreen));
	Stack.Remove(EOutpostUiLayer::MainOrEscapeMenu);
	TestEqual(TEXT("Closing MainOrEscapeMenu restores EndingScreen as top"), Stack.Top(), EOutpostUiLayer::EndingScreen);
	TestTrue(TEXT("EndingScreen regains input after menu closes"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::EndingScreen));

	// 3. Even if EndingScreen is pushed while MainMenu is already open, MainMenu stays on top until closed.
	Stack.Clear();
	Stack.Push(EOutpostUiLayer::MainOrEscapeMenu);
	Stack.Push(EOutpostUiLayer::EndingScreen);
	TestEqual(TEXT("MainOrEscapeMenu stays above late-pushed EndingScreen"), Stack.Top(), EOutpostUiLayer::MainOrEscapeMenu);
	Stack.Remove(EOutpostUiLayer::MainOrEscapeMenu);
	TestEqual(TEXT("EndingScreen becomes top once MainMenu closes"), Stack.Top(), EOutpostUiLayer::EndingScreen);
	Stack.Remove(EOutpostUiLayer::EndingScreen);
	TestTrue(TEXT("stack empty after closing EndingScreen"), Stack.IsEmpty());

	// 4. Gameplay windows (Inventory -> EscapeMenu -> restore Inventory).
	Stack.Push(EOutpostUiLayer::Inventory);
	TestEqual(TEXT("Inventory on top"), Stack.Top(), EOutpostUiLayer::Inventory);
	TestFalse(TEXT("WorldMap blocked while Inventory open"), Stack.CanOpenOrReceiveInput(EOutpostUiLayer::WorldMap));
	Stack.Push(EOutpostUiLayer::MainOrEscapeMenu);
	TestEqual(TEXT("EscapeMenu above Inventory"), Stack.Top(), EOutpostUiLayer::MainOrEscapeMenu);
	Stack.Remove(EOutpostUiLayer::MainOrEscapeMenu);
	TestEqual(TEXT("Inventory restored when EscapeMenu closes"), Stack.Top(), EOutpostUiLayer::Inventory);
	Stack.Remove(EOutpostUiLayer::Inventory);
	TestEqual(TEXT("None restored when all windows closed"), Stack.Top(), EOutpostUiLayer::None);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAllTextFilesAuditTest,
	"Outpost.JamRules.AllTextFilesCleanLocalizationAndNoDemo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAllTextFilesAuditTest::RunTest(const FString&)
{
	const FString DataDir = FPaths::ProjectContentDir() / TEXT("Data");
	TArray<FString> FoundFiles;
	IFileManager::Get().FindFilesRecursive(FoundFiles, *DataDir, TEXT("*.json"), true, false, false);
	IFileManager::Get().FindFilesRecursive(FoundFiles, *DataDir, TEXT("*.txt"), true, false, false);
	TestTrue(TEXT("Found Data/*.json and Data/*.txt files to audit"), FoundFiles.Num() >= 10);

	auto HasWholeWordCI = [](const FString& Text, const TCHAR* Word) -> bool
	{
		const int32 WordLen = FCString::Strlen(Word);
		int32 Pos = Text.Find(Word, ESearchCase::IgnoreCase, ESearchDir::FromStart, 0);
		while (Pos != INDEX_NONE)
		{
			const bool bLeftOk = (Pos == 0) || !FChar::IsAlnum(Text[Pos - 1]);
			const int32 End = Pos + WordLen;
			const bool bRightOk = (End >= Text.Len()) || !FChar::IsAlnum(Text[End]);
			if (bLeftOk && bRightOk) { return true; }
			Pos = Text.Find(Word, ESearchCase::IgnoreCase, ESearchDir::FromStart, Pos + 1);
		}
		return false;
	};

	auto ContainsGermanUmlaut = [](const FString& Text) -> bool
	{
		for (TCHAR Ch : Text)
		{
			if (Ch == TEXT('ä') || Ch == TEXT('ö') || Ch == TEXT('ü') || Ch == TEXT('ß')
				|| Ch == TEXT('Ä') || Ch == TEXT('Ö') || Ch == TEXT('Ü'))
			{
				return true;
			}
		}
		return false;
	};

	const TArray<FString> ForbiddenPlaceholders = {
		TEXT("TODO"), TEXT("TBD"), TEXT("FIXME"), TEXT("PLACEHOLDER"), TEXT("LOREM"), TEXT("IPSUM"), TEXT("XXX")
	};

	for (const FString& FullPath : FoundFiles)
	{
		const FString NameOnly = FPaths::GetCleanFilename(FullPath);
		TestFalse(FString::Printf(TEXT("Filename contains no forbidden word 'demo': %s"), *NameOnly),
			HasWholeWordCI(NameOnly, TEXT("demo")));

		FString Raw;
		if (!TestTrue(FString::Printf(TEXT("Readable text file: %s"), *NameOnly), FFileHelper::LoadFileToString(Raw, *FullPath)))
		{
			continue;
		}
		TestFalse(FString::Printf(TEXT("No forbidden word 'demo' in %s"), *NameOnly), HasWholeWordCI(Raw, TEXT("demo")));
		TestFalse(FString::Printf(TEXT("No [Team name] placeholder in %s"), *NameOnly), Raw.Contains(TEXT("[Team name]"), ESearchCase::IgnoreCase));
		for (const FString& Ph : ForbiddenPlaceholders)
		{
			TestFalse(FString::Printf(TEXT("No placeholder '%s' in %s"), *Ph, *NameOnly), HasWholeWordCI(Raw, *Ph));
		}

		if (!FullPath.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase))
		{
			continue;
		}

		TSharedPtr<FJsonValue> RootVal;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
		if (!TestTrue(FString::Printf(TEXT("Valid JSON syntax: %s"), *NameOnly), FJsonSerializer::Deserialize(Reader, RootVal) && RootVal.IsValid()))
		{
			continue;
		}
		TSharedPtr<FJsonObject> RootObj = (RootVal->Type == EJson::Object) ? RootVal->AsObject() : nullptr;
		if (!RootObj.IsValid())
		{
			continue;
		}

		// Audit every localization array: non-empty EN & DE, no German umlauts in EN, no untranslated English sentences in DE.
		const TArray<TSharedPtr<FJsonValue>>* LocArr = nullptr;
		if (RootObj->TryGetArrayField(TEXT("localization"), LocArr) && LocArr)
		{
			for (const TSharedPtr<FJsonValue>& EntryVal : *LocArr)
			{
				const TSharedPtr<FJsonObject>* Obj = nullptr;
				if (!EntryVal.IsValid() || !EntryVal->TryGetObject(Obj) || !Obj || !(*Obj).IsValid()) { continue; }
				FString Key, En, De;
				(*Obj)->TryGetStringField(TEXT("key"), Key);
				(*Obj)->TryGetStringField(TEXT("en"), En);
				(*Obj)->TryGetStringField(TEXT("de"), De);
				TestFalse(FString::Printf(TEXT("%s loc entry '%s' has non-empty EN"), *NameOnly, *Key), En.TrimStartAndEnd().IsEmpty());
				TestFalse(FString::Printf(TEXT("%s loc entry '%s' has non-empty DE"), *NameOnly, *Key), De.TrimStartAndEnd().IsEmpty());
				TestFalse(FString::Printf(TEXT("%s loc EN '%s' contains no German umlaut: %s"), *NameOnly, *Key, *En), ContainsGermanUmlaut(En));
				// Reject obvious untranslated English multi-word sentences in DE (excluding intentional proper nouns/loanwords).
				const bool bSuspiciousEnInDe = HasWholeWordCI(De, TEXT("press"))
					|| HasWholeWordCI(De, TEXT("click"))
					|| HasWholeWordCI(De, TEXT("continue"))
					|| HasWholeWordCI(De, TEXT("settings"))
					|| HasWholeWordCI(De, TEXT("credits"))
					|| HasWholeWordCI(De, TEXT("weapon"))
					|| HasWholeWordCI(De, TEXT("health"))
					|| HasWholeWordCI(De, TEXT("damage"));
				TestFalse(FString::Printf(TEXT("%s loc DE '%s' has no untranslated English UI words: %s"), *NameOnly, *Key, *De), bSuspiciousEnInDe);
			}
		}

		// Audit dialog.json: every line has both EN & DE.
		const TArray<TSharedPtr<FJsonValue>>* LinesArr = nullptr;
		if (NameOnly.Equals(TEXT("dialog.json"), ESearchCase::IgnoreCase) && RootObj->TryGetArrayField(TEXT("lines"), LinesArr) && LinesArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *LinesArr)
			{
				const TSharedPtr<FJsonObject>* Obj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !(*Obj).IsValid()) { continue; }
				FString Id, En, De;
				(*Obj)->TryGetStringField(TEXT("id"), Id);
				(*Obj)->TryGetStringField(TEXT("textEn"), En);
				(*Obj)->TryGetStringField(TEXT("textDe"), De);
				TestFalse(FString::Printf(TEXT("dialog.json line '%s' has EN text"), *Id), En.TrimStartAndEnd().IsEmpty());
				TestFalse(FString::Printf(TEXT("dialog.json line '%s' has DE text"), *Id), De.TrimStartAndEnd().IsEmpty());
				TestFalse(FString::Printf(TEXT("dialog.json EN '%s' has no German umlaut"), *Id), ContainsGermanUmlaut(En));
			}
		}
	}

	// Verify UI-layer EN/DE name resolvers prevent German weapons.json / enemies.json / bosses.json leaks in English UI!
	TestEqual(TEXT("English HUD shows Assault Rifle (not Sturmgewehr)"),
		OutpostHudLayout::ResolveWeaponDisplayName(TEXT("assault_rifle"), TEXT("Sturmgewehr"), false), FString(TEXT("Assault Rifle")));
	TestEqual(TEXT("German HUD shows Sturmgewehr"),
		OutpostHudLayout::ResolveWeaponDisplayName(TEXT("assault_rifle"), TEXT("Sturmgewehr"), true), FString(TEXT("Sturmgewehr")));
	TestEqual(TEXT("English HUD shows Service Pistol (not Dienstpistole)"),
		OutpostHudLayout::ResolveWeaponDisplayName(TEXT("service_pistol"), TEXT("Dienstpistole"), false), FString(TEXT("Service Pistol")));
	TestEqual(TEXT("English DeathUi shows Runner (not Läufer)"),
		OutpostDeathUiRules::ResolveAttackerDisplayName(FName(TEXT("runner")), TEXT("Läufer"), TEXT("Läufer"), false), FString(TEXT("Runner")));
	TestEqual(TEXT("German DeathUi shows Läufer"),
		OutpostDeathUiRules::ResolveAttackerDisplayName(FName(TEXT("runner")), TEXT("Runner"), TEXT(""), true), FString(TEXT("Läufer")));
	TestEqual(TEXT("English DeathUi shows Brood Mother (not Die Brutmutter)"),
		OutpostDeathUiRules::ResolveAttackerDisplayName(FName(TEXT("broodmother")), TEXT("Die Brutmutter"), TEXT("Die Brutmutter"), false), FString(TEXT("Brood Mother")));
	TestEqual(TEXT("German DeathUi shows Biss (not Bite)"),
		OutpostDeathUiRules::ResolveAttackDisplayName(FName(TEXT("bite")), TEXT("Bite"), TEXT(""), true), FString(TEXT("Biss")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSoloMainMenuHaltsSimulationTest,
	"Outpost.Menu.SoloMainMenuHaltsSimulationAndDefersLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSoloMainMenuHaltsSimulationTest::RunTest(const FString&)
{
	// 1. Pure rules: ONLY Standalone halts in Main Menu (including before first menu tick); multiplayer NEVER pauses!
	TestTrue(TEXT("Standalone before first tick holds simulation"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Standalone, EOutpostMenuScreen::Closed, EOutpostSessionState::Idle, false, true));
	TestTrue(TEXT("Standalone in MainMenu holds simulation"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Standalone, EOutpostMenuScreen::MainMenu, EOutpostSessionState::Idle, true, true));
	TestTrue(TEXT("Standalone in ConnectionOverlay while SearchingServer holds simulation"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Standalone, EOutpostMenuScreen::ConnectionOverlay, EOutpostSessionState::SearchingServer, true, true));
	TestFalse(TEXT("DedicatedServer NEVER pauses during ConnectionOverlay"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_DedicatedServer, EOutpostMenuScreen::ConnectionOverlay, EOutpostSessionState::SearchingServer, true, true));
	TestFalse(TEXT("Standalone in EscapeMenu does NOT pause (online rule)"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Standalone, EOutpostMenuScreen::EscapeMenu, EOutpostSessionState::PlayingOffline, true, true));
	TestFalse(TEXT("Standalone Closed PlayingOffline does NOT pause"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Standalone, EOutpostMenuScreen::Closed, EOutpostSessionState::PlayingOffline, true, true));
	TestFalse(TEXT("DedicatedServer NEVER pauses"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_DedicatedServer, EOutpostMenuScreen::MainMenu, EOutpostSessionState::Idle, false, true));
	TestFalse(TEXT("ListenServer NEVER pauses"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_ListenServer, EOutpostMenuScreen::MainMenu, EOutpostSessionState::Idle, false, true));
	TestFalse(TEXT("Client NEVER pauses"),
		OutpostMenuRules::ShouldPauseSimulationInMenu(NM_Client, EOutpostMenuScreen::MainMenu, EOutpostSessionState::Idle, false, true));

	// 2. Live Standalone world test: pre-first-tick load deferral + MainMenu pause + PlayOffline unpause + QuitToMenu re-pause
	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostSoloMenuTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("SoloMainMenuPauseTestWorld")));
	if (TestNotNull(TEXT("Created standalone test world"), World))
	{
		World->SetGameInstance(GI);
		FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
		WC.OwningGameInstance = GI;
		WC.SetCurrentWorld(World);
		World->SetGameMode(FURL());
		World->InitializeActorsForPlay(FURL());

		FActorSpawnParameters PcParams;
		PcParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APlayerController* PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity, PcParams);
		if (PC && !PC->PlayerState)
		{
			PC->InitPlayerState();
		}

		UOutpostSaveSubsystem* Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
		UOutpostSessionSubsystem* Session = GI->GetSubsystem<UOutpostSessionSubsystem>();
		UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>();
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
		if (Save)
		{
			Save->SetStorageDirectoryOverrideForTests(TempDir);
			Save->SetActiveProfile(EOutpostProfileMode::Offline);
		}
		if (TestNotNull(TEXT("Session exists"), Session) && TestNotNull(TEXT("Menu exists"), Menu) && TestNotNull(TEXT("QuestSys exists"), QuestSys))
		{
			Session->ConfigureForTests(TEXT(""), true);
			Menu->SetForceAutoOpenMainMenuForTests(true);

			// BEFORE first menu tick (CurrentScreen == Closed, bInitialMainMenuChecked == false):
			TestTrue(TEXT("Finding 1: IsSoloMainMenuSimulationHeld is true BEFORE first menu tick"), Menu->IsSoloMainMenuSimulationHeld(World));
			QuestSys->RegisterOrRestorePlayer(TEXT("local"));
			QuestSys->Tick(0.1f);
			TArray<FOutpostQuestBookEntry> EntriesBeforePlay;
			QuestSys->GetQuestbookEntries(TEXT("local"), EntriesBeforePlay);
			TestEqual(TEXT("Finding 1: QuestSubsystem holds startup (0 quests loaded before Play)"), EntriesBeforePlay.Num(), 0);

			// Opening Main Menu pauses the entire standalone world simulation
			Menu->OpenMainMenu();
			TestTrue(TEXT("Finding 1: Standalone world is paused while in Main Menu"), World->IsPaused());
			TestTrue(TEXT("Menu subsystem ticks even while world is paused"), Menu->IsTickableWhenPaused());

			// Choosing PlayOffline closes Main Menu, unpauses world, and flushes deferred player quest startup
			Session->PlayOffline();
			TestEqual(TEXT("Menu closed after PlayOffline"), Menu->GetScreen(), EOutpostMenuScreen::Closed);
			TestFalse(TEXT("Standalone world unpaused during solo gameplay"), World->IsPaused());
			QuestSys->Tick(0.1f);
			TArray<FOutpostQuestBookEntry> EntriesAfterPlay;
			QuestSys->GetQuestbookEntries(TEXT("local"), EntriesAfterPlay);
			TestTrue(TEXT("Quests start cleanly once player chooses PlayOffline"), EntriesAfterPlay.Num() > 0);

			// Returning from solo gameplay to Main Menu via QuitToMenu immediately re-pauses simulation so enemies cannot kill player!
			Session->QuitToMenu();
			TestEqual(TEXT("Main Menu reopened after QuitToMenu"), Menu->GetScreen(), EOutpostMenuScreen::MainMenu);
			TestTrue(TEXT("Finding 1: Standalone world is paused again after returning from solo game to Main Menu"), World->IsPaused());
		}

		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	GI->Shutdown();
	GI->RemoveFromRoot();
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMenuHW1P5NewGameTest,
	"Outpost.Menu.HW1P5_MainMenuContinueNewGameAndBackup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOutpostMenuHW1P5NewGameTest::RunTest(const FString&)
{
	// 1. Pure Main Menu action list rule: without save -> Play; with save -> Continue + New game.
	{
		TArray<FName> IdsNoSave;
		TArray<FString> LabelsNoSave;
		OutpostMenuRules::BuildMainMenuActions(false, IdsNoSave, LabelsNoSave);
		TestEqual(TEXT("Without save: 4 main menu entries"), IdsNoSave.Num(), 4);
		TestEqual(TEXT("Without save: first action is Play"), IdsNoSave[0], FName(TEXT("Play")));
		TestFalse(TEXT("Without save: no NewGame entry"), IdsNoSave.Contains(FName(TEXT("NewGame"))));

		TArray<FName> IdsWithSave;
		TArray<FString> LabelsWithSave;
		OutpostMenuRules::BuildMainMenuActions(true, IdsWithSave, LabelsWithSave);
		TestEqual(TEXT("With save: 5 main menu entries"), IdsWithSave.Num(), 5);
		TestEqual(TEXT("With save: first action is Play (Continue)"), IdsWithSave[0], FName(TEXT("Play")));
		TestEqual(TEXT("With save: second action is NewGame"), IdsWithSave[1], FName(TEXT("NewGame")));
		TestNotEqual(TEXT("With save: Continue label differs from Play"), LabelsWithSave[0], LabelsNoSave[0]);
	}

	// 2. Real gameplay path: mid-game player with inventory -> Main Menu (cached save check) -> New Game
	//    -> player back at H1 start, old save archived without overwrite, pick up weapon -> save -> fresh reload -> weapon persisted!
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("OutpostTestHW1P5_") + FGuid::NewGuid().ToString());
	FString FirstBackupPath;
	TArray<uint8> OriginalSaveBytes;
	{
		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(TEXT("Create Game world for New Game test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return false;
		}
		WorldWrapper.BeginPlayInTestWorld();
		UWorld* World = WorldWrapper.GetTestWorld();
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		UOutpostSaveSubsystem* Save = GI ? GI->GetSubsystem<UOutpostSaveSubsystem>() : nullptr;
		UOutpostSessionSubsystem* Session = GI ? GI->GetSubsystem<UOutpostSessionSubsystem>() : nullptr;
		UOutpostMenuSubsystem* Menu = GI ? GI->GetSubsystem<UOutpostMenuSubsystem>() : nullptr;
		if (TestNotNull(TEXT("Save"), Save) && TestNotNull(TEXT("Session"), Session) && TestNotNull(TEXT("Menu"), Menu))
		{
			Session->SetSuppressTravelAndExitForTests(true);
			Save->SetStorageDirectoryOverrideForTests(TempDir);
			TestFalse(TEXT("Fresh dir has no existing save"), Menu->HasExistingSaveForMainMenu());

			// Spawn mid-game player far from H1 start with real PlayerState & Inventory.
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			const FVector MidGamePos(1500.f, 2000.f, 100.f);
			AOutpostCharacter* Hero = World->SpawnActor<AOutpostCharacter>(MidGamePos, FRotator::ZeroRotator, SpawnParams);
			if (TestNotNull(TEXT("PC"), PC) && TestNotNull(TEXT("PS"), PS) && TestNotNull(TEXT("Hero"), Hero))
			{
				Hero->SetPlayerState(PS);
				PC->Possess(Hero);

				// Save a completed campaign profile (post-ending H9) + inventory.
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
				UOutpostInventoryComponent* Inv = PS->GetInventory();
				if (TestNotNull(TEXT("Inventory"), Inv))
				{
					Inv->InitializeLoadout(TEXT("local"), true);
				}
				FOutpostQuestProgressSave CompletedSave;
				CompletedSave.CompletedQuests.Add(FName(TEXT("h9_report")));
				CompletedSave.Flags.Add(FName(TEXT("EndingReached:local:core_ending")));
				Save->SetQuestProgressInMemory(CompletedSave);
				TestTrue(TEXT("Save post-ending offline profile"), Save->SaveActiveProfile(true));

				// Point 8: Opening Main Menu and querying HasExistingSaveForMainMenu 60 frames hits disk only ONCE.
				Menu->OpenMainMenu();
				const int32 ChecksAfterOpen = Menu->GetMainMenuSaveDiskCheckCountForTests();
				TestTrue(TEXT("MainMenu sees existing save"), Menu->HasExistingSaveForMainMenu());
				for (int32 Frame = 0; Frame < 60; ++Frame)
				{
					TestTrue(TEXT("Cached MainMenu save state stays true"), Menu->HasExistingSaveForMainMenu());
				}
				TestEqual(TEXT("60 MainMenu frames caused 0 extra disk reads"), Menu->GetMainMenuSaveDiskCheckCountForTests(), ChecksAfterOpen);

				TestTrue(TEXT("Read original save bytes"), FFileHelper::LoadFileToArray(OriginalSaveBytes, *Save->GetProfileFilePath(EOutpostProfileMode::Offline)));
				TestTrue(TEXT("Original save bytes non-empty"), OriginalSaveBytes.Num() > 0);

				// Start New Game -> old save archived, active progress fresh, player back at H1 start!
				TestTrue(TEXT("NewGameRequested succeeds"), Menu->NewGameRequested(&FirstBackupPath));
				TestFalse(TEXT("Archived backup path returned"), FirstBackupPath.IsEmpty());
				TestTrue(TEXT("Archived backup file exists on disk"), IFileManager::Get().FileExists(*FirstBackupPath));

				TArray<uint8> BackupBytes;
				TestTrue(TEXT("Read archived backup bytes"), FFileHelper::LoadFileToArray(BackupBytes, *FirstBackupPath));
				TestTrue(TEXT("Archived backup matches original save byte-for-byte"), BackupBytes == OriginalSaveBytes);

				TestEqual(TEXT("New game starts with 0 completed quests"), Save->GetQuestProgress().CompletedQuests.Num(), 0);
				TestEqual(TEXT("Main menu closed after NewGameRequested"), Menu->GetScreen(), EOutpostMenuScreen::Closed);
				TestTrue(TEXT("Player returned to H1 start (not mid-game position)"),
					FVector::Dist2D(Hero->GetActorLocation(), MidGamePos) > 1000.f);

				// Point 1: After New Game, pick up a weapon, save via real SaveActiveProfile(true) -> must persist!
				if (Inv)
				{
					const int64 GrantedWeaponId = Inv->ServerGrantItem(FName(TEXT("scharfschuetze")));
					TestTrue(TEXT("Granted weapon 'scharfschuetze' after New Game"), GrantedWeaponId > 0);
					TestTrue(TEXT("SaveActiveProfile(true) succeeds after New Game"), Save->SaveActiveProfile(true));
				}

				// Point 13: Error case (read-only) shows a short menu notice and leaves no stray lock file;
				// a second NewGame in the same second NEVER overwrites FirstBackupPath.
				Save->SetSimulateReadOnlyForTests(true);
				FString FailedBackupPath;
				TestFalse(TEXT("NewGameRequested fails cleanly on read-only storage"), Menu->NewGameRequested(&FailedBackupPath));
				TestFalse(TEXT("Menu shows short error notice on New Game failure"), Menu->GetLastStatusNoticeForTests().IsEmpty());
				Save->SetSimulateReadOnlyForTests(false);

				// Verify reload in a fresh world sees the weapon picked up after New Game!
			}
		}
		WorldWrapper.DestroyTestWorld(false);
	}

	// 3. Cold reload into a brand-new world -> verify weapon picked up after New Game is STILL in inventory,
	//    and a second NewGame creates a distinct backup without overwriting FirstBackupPath!
	{
		FTestWorldWrapper ReloadWorld;
		if (TestTrue(TEXT("Create fresh reload world"), ReloadWorld.CreateTestWorld(EWorldType::Game)))
		{
			ReloadWorld.BeginPlayInTestWorld();
			UWorld* World = ReloadWorld.GetTestWorld();
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			UOutpostSaveSubsystem* Save = GI ? GI->GetSubsystem<UOutpostSaveSubsystem>() : nullptr;
			UOutpostSessionSubsystem* Session = GI ? GI->GetSubsystem<UOutpostSessionSubsystem>() : nullptr;
			UOutpostMenuSubsystem* Menu = GI ? GI->GetSubsystem<UOutpostMenuSubsystem>() : nullptr;
			if (TestNotNull(TEXT("Reload Save"), Save) && TestNotNull(TEXT("Reload Session"), Session) && TestNotNull(TEXT("Reload Menu"), Menu))
			{
				Session->SetSuppressTravelAndExitForTests(true);
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Save->SetActiveProfile(EOutpostProfileMode::Offline);

				AOutpostPlayerState* ReloadPS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator);
				UOutpostInventoryComponent* ReloadInv = ReloadPS ? ReloadPS->GetInventory() : nullptr;
				if (TestNotNull(TEXT("Reload Inventory"), ReloadInv))
				{
					ReloadInv->InitializeLoadout(TEXT("local"), true);
					bool bFoundPickedUpWeapon = false;
					for (const FOutpostItemInstance& Item : ReloadInv->GetBagItems())
					{
						if (Item.DefId == FName(TEXT("scharfschuetze")))
						{
							bFoundPickedUpWeapon = true;
							break;
						}
					}
					TestTrue(TEXT("Point 1: Weapon picked up after New Game is still present after save & cold reload"), bFoundPickedUpWeapon);
				}

				// Point 13: Second NewGame creates a separate backup and never overwrites FirstBackupPath.
				FString SecondBackupPath;
				TestTrue(TEXT("Second NewGameRequested succeeds"), Menu->NewGameRequested(&SecondBackupPath));
				TestFalse(TEXT("Second backup path non-empty"), SecondBackupPath.IsEmpty());
				TestNotEqual(TEXT("Second backup path differs from first backup"), SecondBackupPath, FirstBackupPath);
				TArray<uint8> FirstBackupAfter;
				TestTrue(TEXT("First backup still readable"), FFileHelper::LoadFileToArray(FirstBackupAfter, *FirstBackupPath));
				TestTrue(TEXT("First backup untouched by second New Game"), FirstBackupAfter == OriginalSaveBytes);
			}
			ReloadWorld.DestroyTestWorld(false);
		}
	}

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return !HasAnyErrors();
}

#endif
