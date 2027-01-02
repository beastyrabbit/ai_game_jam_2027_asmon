#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostHud.h"
#include "OutpostInputRouter.h"
#include "OutpostQuest.h"
#include "OutpostQuestUi.h"
#include "OutpostSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * Case-insensitive whole-word detector for the forbidden word "demo" in user-visible game texts.
	 * Rejects standalone "demo" / "Demo" / "DEMO" (including hyphen/punctuation boundaries like "Demo-Ende"),
	 * while allowing unrelated words such as "demolish" or "demonstrate".
	 */
	bool ContainsForbiddenDemoWord(const FString& Text, FString* OutContext = nullptr)
	{
		const int32 Len = Text.Len();
		for (int32 i = 0; i + 4 <= Len; ++i)
		{
			if (FChar::ToLower(Text[i]) == TEXT('d')
				&& FChar::ToLower(Text[i + 1]) == TEXT('e')
				&& FChar::ToLower(Text[i + 2]) == TEXT('m')
				&& FChar::ToLower(Text[i + 3]) == TEXT('o'))
			{
				const bool bLeftWord = (i > 0) && FChar::IsAlnum(Text[i - 1]);
				const bool bRightWord = (i + 4 < Len) && FChar::IsAlnum(Text[i + 4]);
				if (!bLeftWord && !bRightWord)
				{
					if (OutContext)
					{
						const int32 Start = FMath::Max(0, i - 24);
						const int32 Count = FMath::Min(Len - Start, 56);
						*OutContext = Text.Mid(Start, Count).Replace(TEXT("\n"), TEXT(" ")).Replace(TEXT("\r"), TEXT(""));
					}
					return true;
				}
			}
		}
		return false;
	}

	bool IsGitLfsPointerBytes(const TArray<uint8>& Bytes)
	{
		static const ANSICHAR Prefix[] = "version https://git-lfs.github.com";
		constexpr int32 PrefixLen = 34;
		return Bytes.Num() >= PrefixLen && FMemory::Memcmp(Bytes.GetData(), Prefix, PrefixLen) == 0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestUiConfigAndAssetsTest,
	"Outpost.QuestUi.ConfigAndAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestUiConfigAndAssetsTest::RunTest(const FString& Parameters)
{
	FOutpostQuestUiConfig Config;
	FString Error;
	const FString ConfigPath = FPaths::ProjectContentDir() / TEXT("Data/quest_ui.json");
	TestTrue(TEXT("quest_ui.json parses strictly with zero unknown keys"), OutpostQuestUiRules::LoadConfigFromFile(ConfigPath, Config, &Error));
	if (!Error.IsEmpty())
	{
		AddError(Error);
	}
	OutpostQuestUiRules::RegisterLocalization(Config);

	TestTrue(TEXT("At least 4 regions configured"), Config.Regions.Num() >= 4);
	TestEqual(TEXT("3 unknown areas configured (Gratitude Road, Mount Courtesy, The Restful Mire)"), Config.UnknownAreas.Num(), 3);
	for (const FOutpostUnknownAreaDef& Area : Config.UnknownAreas)
	{
		TestFalse(TEXT("Unknown area has non-empty name"), Area.NameEn.IsEmpty());
		TestTrue(*FString::Printf(TEXT("Unknown area '%s' polygon has >= 3 vertices"), *Area.NameEn), Area.PolygonM.Num() >= 3);
	}

	// Verify every place and portrait image exists, is not a Git LFS stub, and decompresses into real RGBA pixels.
	TSet<FString> CheckedPaths;
	auto VerifyImageList = [&](const TArray<FOutpostQuestUiImageEntry>& List)
	{
		for (const FOutpostQuestUiImageEntry& E : List)
		{
			if (CheckedPaths.Contains(E.ImagePath)) { continue; }
			CheckedPaths.Add(E.ImagePath);
			const FString FullPath = FPaths::ProjectContentDir() / E.ImagePath;
			TArray<uint8> Bytes;
			TestTrue(*FString::Printf(TEXT("Image file readable: %s"), *E.ImagePath), FFileHelper::LoadFileToArray(Bytes, *FullPath));
			TestFalse(*FString::Printf(TEXT("Image is real binary, not a Git LFS pointer: %s"), *E.ImagePath), IsGitLfsPointerBytes(Bytes));

			FImage Decoded;
			TestTrue(*FString::Printf(TEXT("Image decompresses cleanly: %s"), *E.ImagePath), FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Decoded));
			TestTrue(*FString::Printf(TEXT("Decoded image has valid dimensions: %s"), *E.ImagePath), Decoded.SizeX > 16 && Decoded.SizeY > 16);
		}
	};
	VerifyImageList(Config.PlaceImages);
	VerifyImageList(Config.PortraitImages);
	TestTrue(TEXT("Verified all 7 unique QuestUi image files"), CheckedPaths.Num() >= 7);

	// Verify EN/DE localization entries
	TestTrue(TEXT("Localization table populated"), Config.Localization.Num() >= 15);
	for (const FOutpostQuestUiLocEntry& Loc : Config.Localization)
	{
		TestFalse(*FString::Printf(TEXT("QuestUi loc key '%s' has EN"), *Loc.Key), Loc.En.IsEmpty());
		TestFalse(*FString::Printf(TEXT("QuestUi loc key '%s' has DE"), *Loc.Key), Loc.De.IsEmpty());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestUiRegionBannerAndTargetsTest,
	"Outpost.QuestUi.RegionBannerAndMapTargets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestUiRegionBannerAndTargetsTest::RunTest(const FString& Parameters)
{
	FOutpostQuestUiConfig Config;
	FString Err;
	OutpostQuestUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/quest_ui.json"), Config, &Err);

	// 1. 3-second region banner: deferred while in combat, appears immediately after combat ends.
	FOutpostRegionBannerState Banner;
	Banner.NotifyRegion(FName(TEXT("PostRelief")), true /*bInCombat*/, Config, false);
	TestFalse(TEXT("Region banner stays hidden while in combat"), Banner.IsVisible());
	TestEqual(TEXT("Pending zone recorded while in combat"), Banner.PendingZone, FName(TEXT("PostRelief")));

	Banner.Tick(1.0f, true /*still in combat*/, Config, false);
	TestFalse(TEXT("Region banner stays deferred as long as combat continues"), Banner.IsVisible());

	Banner.Tick(0.1f, false /*combat ended*/, Config, false);
	TestTrue(TEXT("Region banner appears once combat ends"), Banner.IsVisible());
	TestEqual(TEXT("Region title resolved"), Banner.ActiveTitle, FString(TEXT("Post Relief")));
	TestEqual(TEXT("Soldier nickname resolved"), Banner.ActiveSoldierNick, FString(TEXT("home")));
	TestEqual(TEXT("Banner starts fade-in at alpha 0 on release frame"), Banner.GetAlpha(), 0.f);

	Banner.Tick(0.2f, false, Config, false);
	TestTrue(TEXT("Banner alpha is positive during fade-in"), Banner.GetAlpha() > 0.f);

	Banner.Tick(3.0f, false, Config, false);
	TestFalse(TEXT("Region banner disappears after 3 seconds"), Banner.IsVisible());

	// Re-reporting the same zone does not re-trigger the banner.
	Banner.NotifyRegion(FName(TEXT("PostRelief")), false, Config, false);
	TestFalse(TEXT("Same zone does not re-announce"), Banner.IsVisible());

	// Entering a new zone out of combat announces immediately.
	Banner.NotifyRegion(FName(TEXT("Hall")), false, Config, true /*German*/);
	TestTrue(TEXT("New zone announces immediately out of combat"), Banner.IsVisible());
	TestEqual(TEXT("German region title resolved"), Banner.ActiveTitle, FString(TEXT("Post Relief · Halle")));
	TestEqual(TEXT("German soldier nickname resolved"), Banner.ActiveSoldierNick, FString(TEXT("drinnen")));

	// 2. Map target resolution: same-layer point, search circle, and cross-layer stairs transition.
	const FVector2f PlayerXY(0.f, -500.f);

	FOutpostQuestTargetInfo SameLayerPoint;
	SameLayerPoint.Kind = EOutpostQuestTargetKind::Point;
	SameLayerPoint.LocationCm = FVector(1200.f, -500.f, 0.f);
	SameLayerPoint.MapLayer = FName(TEXT("outside"));
	const FOutpostResolvedMapTarget ResPoint = OutpostQuestUiRules::ResolveTargetForLayer(SameLayerPoint, EOutpostMapLayer::Outside, PlayerXY);
	TestFalse(TEXT("Same-layer point sets bOnOtherLayer=false"), ResPoint.bOnOtherLayer);
	TestFalse(TEXT("Point target sets bIsSearchCircle=false"), ResPoint.bIsSearchCircle);
	TestEqual(TEXT("Same-layer distance in meters"), FMath::RoundToInt(ResPoint.DistanceMeters), 12);

	FOutpostQuestTargetInfo SearchCircle;
	SearchCircle.Kind = EOutpostQuestTargetKind::SearchCircle;
	SearchCircle.LocationCm = FVector(500.f, 500.f, 0.f);
	SearchCircle.SearchRadiusCm = 1400.f;
	SearchCircle.MapLayer = FName(TEXT("outside"));
	const FOutpostResolvedMapTarget ResCircle = OutpostQuestUiRules::ResolveTargetForLayer(SearchCircle, EOutpostMapLayer::Outside, PlayerXY);
	TestFalse(TEXT("Same-layer search circle sets bOnOtherLayer=false"), ResCircle.bOnOtherLayer);
	TestTrue(TEXT("Search circle sets bIsSearchCircle=true"), ResCircle.bIsSearchCircle);
	TestEqual(TEXT("Search circle radius preserved"), ResCircle.DisplaySearchRadiusCm, 1400.f);

	// Cross-layer transitions must use real graybox.json passages by layer, direction & target (never hardcoded -1800, 1200).
	// A) Outside (Vorplatz) -> Hall: selects Nordtor (-3800, -6200)
	FOutpostQuestTargetInfo CrossOutsideToHall;
	CrossOutsideToHall.Kind = EOutpostQuestTargetKind::Point;
	CrossOutsideToHall.LocationCm = FVector(-3500.f, -4000.f, 0.f);
	CrossOutsideToHall.MapLayer = FName(TEXT("hall"));
	const FOutpostResolvedMapTarget ResVorplatzHall = OutpostQuestUiRules::ResolveTargetForLayer(
		CrossOutsideToHall, EOutpostMapLayer::Outside, FVector2f(-3800.f, -8400.f));
	TestTrue(TEXT("Outside->Hall sets bOnOtherLayer=true"), ResVorplatzHall.bOnOtherLayer);
	TestTrue(TEXT("Vorplatz->Hall chooses Nordtor (-3800,-6200)"), ResVorplatzHall.DisplayXYCm.Equals(FVector2f(-3800.f, -6200.f), 5.f));

	// B) Outside (East courtyard) -> Hall: selects sperre_osttor (2250, 0)
	CrossOutsideToHall.LocationCm = FVector(1000.f, -500.f, 0.f);
	const FOutpostResolvedMapTarget ResOstHall = OutpostQuestUiRules::ResolveTargetForLayer(
		CrossOutsideToHall, EOutpostMapLayer::Outside, FVector2f(6100.f, -700.f));
	TestTrue(TEXT("East Outside->Hall chooses sperre_osttor (2250,0)"), ResOstHall.DisplayXYCm.Equals(FVector2f(2250.f, 0.f), 5.f));

	// C) Hall -> Nest: selects descent bodenplatte_porter (-4600, 0), NOT old (-1800, 1200)
	FOutpostQuestTargetInfo NestTarget;
	NestTarget.Kind = EOutpostQuestTargetKind::Point;
	NestTarget.LocationCm = FVector(-2200.f, 1800.f, -2600.f);
	NestTarget.MapLayer = FName(TEXT("nest"));
	const FOutpostResolvedMapTarget ResHallToNest = OutpostQuestUiRules::ResolveTargetForLayer(
		NestTarget, EOutpostMapLayer::Hall, FVector2f(-3200.f, 0.f));
	TestTrue(TEXT("Hall->Nest sets bOnOtherLayer=true"), ResHallToNest.bOnOtherLayer);
	TestTrue(TEXT("Hall->Nest routes to descent (-4600,0)"), ResHallToNest.DisplayXYCm.Equals(FVector2f(-4600.f, 0.f), 5.f));

	// D) Nest -> Hall & Nest -> Outside: both exit via the lift behind the eggs (800, 1800)
	FOutpostQuestTargetInfo HallReturnTarget;
	HallReturnTarget.Kind = EOutpostQuestTargetKind::Point;
	HallReturnTarget.LocationCm = FVector(-4600.f, 2000.f, 0.f);
	HallReturnTarget.MapLayer = FName(TEXT("hall"));
	const FOutpostResolvedMapTarget ResNestToHall = OutpostQuestUiRules::ResolveTargetForLayer(
		HallReturnTarget, EOutpostMapLayer::Nest, FVector2f(-2200.f, 1800.f));
	TestTrue(TEXT("Nest->Hall routes to lift (800,1800)"), ResNestToHall.DisplayXYCm.Equals(FVector2f(800.f, 1800.f), 5.f));

	FOutpostQuestTargetInfo RoofTarget;
	RoofTarget.Kind = EOutpostQuestTargetKind::Point;
	RoofTarget.LocationCm = FVector(0.f, 2100.f, 2400.f); // H9 Dach
	RoofTarget.MapLayer = FName(TEXT("outside"));
	const FOutpostResolvedMapTarget ResNestToRoof = OutpostQuestUiRules::ResolveTargetForLayer(
		RoofTarget, EOutpostMapLayer::Nest, FVector2f(-2200.f, 1800.f));
	TestTrue(TEXT("Nest->Outside(Roof) first routes to lift (800,1800)"), ResNestToRoof.DisplayXYCm.Equals(FVector2f(800.f, 1800.f), 5.f));

	// E) Hall -> H9 Dach (high roof Z >= 1200): routes to sperre_dach (1569.78, 1569.78)
	const FOutpostResolvedMapTarget ResHallToRoof = OutpostQuestUiRules::ResolveTargetForLayer(
		RoofTarget, EOutpostMapLayer::Hall, FVector2f(1100.f, 500.f));
	TestTrue(TEXT("Hall->H9 Dach routes to sperre_dach (1569.78,1569.78)"), ResHallToRoof.DisplayXYCm.Equals(FVector2f(1569.78f, 1569.78f), 10.f));

	// 3. Region zone key resolution
	TestEqual(TEXT("North Outside resolves to SoftLanding"), OutpostQuestUiRules::ResolveRegionZoneKey(EOutpostMapLayer::Outside, FVector2f(0.f, -18000.f)), FName(TEXT("SoftLanding")));
	TestEqual(TEXT("Courtyard Outside resolves to PostRelief"), OutpostQuestUiRules::ResolveRegionZoneKey(EOutpostMapLayer::Outside, FVector2f(0.f, 0.f)), FName(TEXT("PostRelief")));
	TestEqual(TEXT("Hall layer resolves to Hall"), OutpostQuestUiRules::ResolveRegionZoneKey(EOutpostMapLayer::Hall, FVector2f(0.f, 0.f)), FName(TEXT("Hall")));
	TestEqual(TEXT("Nest layer resolves to Nest"), OutpostQuestUiRules::ResolveRegionZoneKey(EOutpostMapLayer::Nest, FVector2f(0.f, 0.f)), FName(TEXT("Nest")));

	// 4. Remote-client fallback synthesis from replicated TrackedQuestRef
	FOutpostTrackedQuestRef RepRef;
	RepRef.TrackSlot = 1;
	RepRef.EntryId = FName(TEXT("h1_erste_stellung"));
	RepRef.bIsMain = true;
	RepRef.TitleEn = TEXT("First Position");
	RepRef.TitleDe = TEXT("Erste Stellung");
	RepRef.ActiveStepEn = TEXT("Take a rifle");
	RepRef.ProgressCurrent = 0;
	RepRef.ProgressRequired = 1;
	RepRef.bHasTarget = true;
	RepRef.PrimaryTarget = SameLayerPoint;
	const FOutpostQuestBookEntry Fallback = OutpostQuestUiRules::MakeClientFallbackEntry(RepRef);
	TestEqual(TEXT("Fallback EntryId preserved"), Fallback.EntryId, RepRef.EntryId);
	TestEqual(TEXT("Fallback TrackSlot preserved"), Fallback.TrackSlot, 1);
	TestEqual(TEXT("Fallback synthesizes active step"), Fallback.Steps.Num(), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestUiGadgetsVisibilityTest,
	"Outpost.QuestUi.GadgetsVisibilityRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestUiGadgetsVisibilityTest::RunTest(const FString& Parameters)
{
	// Active/toggleable goggles & devices appear below health bar in "Linie".
	TestTrue(TEXT("Night goggles (nachtsicht) visible in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("nachtsicht"))));
	TestEqual(TEXT("Night goggles icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("nachtsicht"))), FName(TEXT("gadget_goggles")));

	TestTrue(TEXT("Camp lantern (laterne) visible in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("laterne"))));
	TestEqual(TEXT("Camp lantern icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("laterne"))), FName(TEXT("gadget_lantern")));

	TestTrue(TEXT("Recruit dummy (puppe) visible in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("puppe"))));
	TestEqual(TEXT("Recruit dummy icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("puppe"))), FName(TEXT("gadget_doll")));

	TestTrue(TEXT("Field beacon (funk) visible in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("funk"))));
	TestEqual(TEXT("Field beacon icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("funk"))), FName(TEXT("gadget_radio")));

	// Passive spore goggles ("staubbrille") MUST NOT appear in the combat HUD.
	TestFalse(TEXT("Passive spore goggles (staubbrille) hidden in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("staubbrille"))));
	TestEqual(TEXT("Passive spore goggles has no HUD icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("staubbrille"))), NAME_None);
	TestFalse(TEXT("Empty slot hidden in HUD"), OutpostHudLayout::ShouldShowGadgetInHud(NAME_None));
	TestFalse(TEXT("Unrelated weapon hidden in gadget slot"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("karabiner"))));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQuestUiTrackReplaceAndControllerTest,
	"Outpost.QuestUi.TrackReplaceAndControllerViewSplit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQuestUiTrackReplaceAndControllerTest::RunTest(const FString& Parameters)
{
	// 1. Track max-3 replacement candidate preview: replaces lowest side quest, never a main quest.
	const TArray<FName> TrackedMixed = { FName(TEXT("h1")), FName(TEXT("s1")), FName(TEXT("s2")) };
	auto IsMainMixed = [](FName Id) { return Id.ToString().StartsWith(TEXT("h")); };
	FName Replaced = NAME_None;
	TestTrue(TEXT("Tracking 4th quest when mixed identifies lowest side quest as replace candidate"),
		OutpostQuestRules::FindTrackReplaceCandidate(TrackedMixed, FName(TEXT("s3")), IsMainMixed, Replaced));
	TestEqual(TEXT("Lowest tracked side quest s2 is replaced"), Replaced, FName(TEXT("s2")));

	const TArray<FName> TrackedAllMain = { FName(TEXT("h1")), FName(TEXT("h2")), FName(TEXT("h3")) };
	Replaced = NAME_None;
	TestFalse(TEXT("Tracking 4th quest when all 3 slots hold main quests has no replace candidate"),
		OutpostQuestRules::FindTrackReplaceCandidate(TrackedAllMain, FName(TEXT("s1")), IsMainMixed, Replaced));

	// 2. Controller View split in FOutpostInputRouterCore: short tap -> Map, long hold -> Quests (no collision).
	FOutpostInputRouterCore Router;
	int32 MapPressCount = 0;
	int32 QuestsPressCount = 0;
	Router.BindActionPressed(FName(TEXT("Map")), [&]() { ++MapPressCount; });
	Router.BindActionPressed(FName(TEXT("Quests")), [&]() { ++QuestsPressCount; });

	// Short tap on View (< 0.35s) opens Map only
	Router.HandleKeyDown(EKeys::Gamepad_Special_Left, false);
	Router.Tick(0.10f);
	Router.HandleKeyUp(EKeys::Gamepad_Special_Left);
	TestEqual(TEXT("Controller View short tap triggers Map"), MapPressCount, 1);
	TestEqual(TEXT("Controller View short tap does NOT trigger Quests"), QuestsPressCount, 0);

	// Long hold on View (>= 0.35s) opens Quests only
	Router.HandleKeyDown(EKeys::Gamepad_Special_Left, false);
	Router.Tick(0.40f);
	Router.HandleKeyUp(EKeys::Gamepad_Special_Left);
	TestEqual(TEXT("Controller View long hold does NOT trigger Map"), MapPressCount, 1);
	TestEqual(TEXT("Controller View long hold triggers Quests"), QuestsPressCount, 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostJamNoDemoWordingTest,
	"Outpost.JamRules.NoForbiddenDemoWording",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostJamNoDemoWordingTest::RunTest(const FString& Parameters)
{
	// Self-test of detector so a broken regex/loop can never silently pass.
	TestTrue(TEXT("Detector catches standalone 'Demo'"), ContainsForbiddenDemoWord(TEXT("Demo complete — Post Relief stands.")));
	TestTrue(TEXT("Detector catches lowercase 'demo'"), ContainsForbiddenDemoWord(TEXT("Play this demo now")));
	TestTrue(TEXT("Detector catches hyphenated 'Demo-Ende'"), ContainsForbiddenDemoWord(TEXT("Demo-Ende")));
	TestFalse(TEXT("Detector allows 'End of chapter one'"), ContainsForbiddenDemoWord(TEXT("End of chapter one — Post Relief stands.")));
	TestFalse(TEXT("Detector allows unrelated word 'demolish'"), ContainsForbiddenDemoWord(TEXT("Do not demolish the wall")));

	// 1. Scan all user-visible data & credit files under Content/Data/
	const TArray<FString> VisibleDataFiles = {
		TEXT("Data/hud.json"),
		TEXT("Data/menu.json"),
		TEXT("Data/inventory_ui.json"),
		TEXT("Data/quest_ui.json"),
		TEXT("Data/credits.txt"),
		TEXT("Data/items.json"),
		TEXT("Data/quests.json"),
		TEXT("Data/dialog.json"),
		TEXT("Data/sounds.json"),
		TEXT("Data/quality.json"),
		TEXT("Data/death_ui.json"),
		TEXT("Data/conversation_ui.json"),
		TEXT("Data/ending_ui.json"),
		TEXT("Data/drones.json"),
		TEXT("Data/drone_bench_ui.json")
	};
	for (const FString& RelPath : VisibleDataFiles)
	{
		const FString FullPath = FPaths::ProjectContentDir() / RelPath;
		if (!IFileManager::Get().FileExists(*FullPath))
		{
			AddError(FString::Printf(TEXT("Expected visible game text file missing: %s"), *RelPath));
			continue;
		}
		FString Content;
		TestTrue(*FString::Printf(TEXT("Readable: %s"), *RelPath), FFileHelper::LoadFileToString(Content, *FullPath));
		FString MatchSnippet;
		if (ContainsForbiddenDemoWord(Content, &MatchSnippet))
		{
			AddError(FString::Printf(TEXT("Forbidden word 'demo' found in visible game file '%s': ...%s..."), *RelPath, *MatchSnippet));
		}
	}

	// 2. Scan all visible Content filenames recursively for "demo"
	TArray<FString> AllContentFiles;
	IFileManager::Get().FindFilesRecursive(AllContentFiles, *FPaths::ProjectContentDir(), TEXT("*"), true, false);
	for (const FString& AbsFile : AllContentFiles)
	{
		const FString BaseName = FPaths::GetCleanFilename(AbsFile);
		if (BaseName.Contains(TEXT("demo"), ESearchCase::IgnoreCase))
		{
			AddError(FString::Printf(TEXT("Forbidden word 'demo' found in visible Content filename: %s"), *BaseName));
		}
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
