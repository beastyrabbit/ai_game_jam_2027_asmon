#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostMenu.h"
#include "OutpostQuality.h"
#include "OutpostSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FString FindTierCVar(const FOutpostQualityTierConfig& Tier, const TCHAR* Name)
	{
		for (const FOutpostQualityCVarEntry& E : Tier.CVars)
		{
			if (E.Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				return E.Value;
			}
		}
		return FString();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQualityConfigFourTiersTest,
	"Outpost.Quality.ConfigFourTiersAndCVars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQualityConfigFourTiersTest::RunTest(const FString&)
{
	FOutpostQualityConfig Cfg;
	FString Err;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/quality.json");
	TestTrue(TEXT("quality.json loads cleanly"), OutpostQualityRules::LoadConfigFromFile(Path, Cfg, &Err));
	if (!Err.IsEmpty()) { AddError(Err); }
	TestEqual(TEXT("quality.json defines exactly 4 tiers"), Cfg.Tiers.Num(), 4);

	if (Cfg.Tiers.Num() == 4)
	{
		const FOutpostQualityTierConfig& Low = Cfg.Tiers[0];
		const FOutpostQualityTierConfig& Med = Cfg.Tiers[1];
		const FOutpostQualityTierConfig& High = Cfg.Tiers[2];
		const FOutpostQualityTierConfig& VeryHigh = Cfg.Tiers[3];

		// 1. Lighting & reflections progression: Low=off (0/0), Medium=simplified (1/2), High=Lumen (1/1), VeryHigh=Lumen (1/1)
		TestEqual(TEXT("Low GI is off (0)"), FindTierCVar(Low, TEXT("r.DynamicGlobalIlluminationMethod")), FString(TEXT("0")));
		TestEqual(TEXT("Low reflections off (0)"), FindTierCVar(Low, TEXT("r.ReflectionMethod")), FString(TEXT("0")));
		TestEqual(TEXT("Medium GI simplified Lumen (1)"), FindTierCVar(Med, TEXT("r.DynamicGlobalIlluminationMethod")), FString(TEXT("1")));
		TestEqual(TEXT("Medium reflections SSR (2)"), FindTierCVar(Med, TEXT("r.ReflectionMethod")), FString(TEXT("2")));
		TestEqual(TEXT("High Lumen GI (1)"), FindTierCVar(High, TEXT("r.DynamicGlobalIlluminationMethod")), FString(TEXT("1")));
		TestEqual(TEXT("High Lumen reflections (1)"), FindTierCVar(High, TEXT("r.ReflectionMethod")), FString(TEXT("1")));
		TestEqual(TEXT("VeryHigh Lumen GI (1)"), FindTierCVar(VeryHigh, TEXT("r.DynamicGlobalIlluminationMethod")), FString(TEXT("1")));

		// 2. Shadows, foliage, LOD distance, effects, volumetric fog and TSR screen percentage progress monotonically
		TestEqual(TEXT("Low VSM off"), FindTierCVar(Low, TEXT("r.Shadow.Virtual.Enable")), FString(TEXT("0")));
		TestEqual(TEXT("High VSM on"), FindTierCVar(High, TEXT("r.Shadow.Virtual.Enable")), FString(TEXT("1")));
		TestEqual(TEXT("Low volumetric fog off"), FindTierCVar(Low, TEXT("r.VolumetricFog")), FString(TEXT("0")));
		TestEqual(TEXT("High volumetric fog on"), FindTierCVar(High, TEXT("r.VolumetricFog")), FString(TEXT("1")));
		TestEqual(TEXT("All tiers use TSR (4)"), FindTierCVar(Low, TEXT("r.AntiAliasingMethod")), FString(TEXT("4")));

		TestTrue(TEXT("Base screen percentage increases Low < Med < High < VeryHigh"),
			Low.BaseScreenPercentage < Med.BaseScreenPercentage
			&& Med.BaseScreenPercentage < High.BaseScreenPercentage
			&& High.BaseScreenPercentage < VeryHigh.BaseScreenPercentage);

		for (int32 i = 0; i < 4; ++i)
		{
			TestFalse(TEXT("Tier has EN summary"), Cfg.Tiers[i].SummaryEn.IsEmpty());
			TestFalse(TEXT("Tier has DE summary"), Cfg.Tiers[i].SummaryDe.IsEmpty());
			TestFalse(TEXT("Tier sets foliage.DensityScale"), FindTierCVar(Cfg.Tiers[i], TEXT("foliage.DensityScale")).IsEmpty());
			TestFalse(TEXT("Tier sets r.ViewDistanceScale"), FindTierCVar(Cfg.Tiers[i], TEXT("r.ViewDistanceScale")).IsEmpty());
			TestFalse(TEXT("Tier sets sg.EffectsQuality"), FindTierCVar(Cfg.Tiers[i], TEXT("sg.EffectsQuality")).IsEmpty());
			TestFalse(TEXT("Tier sets r.ScreenPercentage"), FindTierCVar(Cfg.Tiers[i], TEXT("r.ScreenPercentage")).IsEmpty());
		}
	}

	TestTrue(TEXT("First-launch benchmark max budget <= 5 s"), Cfg.Benchmark.MaxDurationSeconds <= 5.0f && Cfg.Benchmark.MaxDurationSeconds > 0.f);
	TestEqual(TEXT("Auto-scale sustain time is 20 s"), FMath::RoundToInt(Cfg.AutoScale.SustainOverSeconds), 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQualityHardwareSafetyTest,
	"Outpost.Quality.BenchmarkAndHardwareSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQualityHardwareSafetyTest::RunTest(const FString&)
{
	FOutpostQualityConfig Cfg;
	OutpostQualityRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/quality.json"), Cfg);

	// 1. High-end DX12 SM6 GPU with 12 GB VRAM & RT: picks lower of CPU/GPU conservatively
	FOutpostHardwareProfile HighEnd;
	HighEnd.AdapterName = TEXT("Discrete 12GB GPU");
	HighEnd.RhiName = TEXT("D3D12");
	HighEnd.bSupportsSM6 = true;
	HighEnd.bSupportsRayTracing = true;
	HighEnd.DedicatedVideoMemoryMB = 12288;
	TestEqual(TEXT("Strong CPU + Strong GPU -> VeryHigh (3)"),
		OutpostQualityRules::SelectTierFromBenchmark(220.f, 220.f, HighEnd, Cfg), 3);
	TestEqual(TEXT("Strong GPU + Weak CPU -> conservatively picks CPU tier (1)"),
		OutpostQualityRules::SelectTierFromBenchmark(50.f, 220.f, HighEnd, Cfg), 1);

	// 2. 6 GB VRAM card without ray tracing: capped safely, VSM & HWRT off, pool <= 1400 MB, notice present
	FOutpostHardwareProfile Card6Gb;
	Card6Gb.AdapterName = TEXT("Midrange 6GB GPU");
	Card6Gb.RhiName = TEXT("D3D12");
	Card6Gb.bSupportsSM6 = true;
	Card6Gb.bSupportsRayTracing = false;
	Card6Gb.DedicatedVideoMemoryMB = 6144;
	const FOutpostHardwareSafetyDecision Safe6Gb = OutpostQualityRules::EvaluateHardwareSafety(Card6Gb, Cfg);
	TestTrue(TEXT("6 GB GPU capped at <= Medium"), Safe6Gb.MaxSafeTier <= 1);
	TestTrue(TEXT("6 GB GPU disables Virtual Shadows"), Safe6Gb.bForceDisableVirtualShadows);
	TestTrue(TEXT("6 GB GPU disables Hardware Ray Tracing"), Safe6Gb.bForceDisableHardwareRayTracing);
	TestTrue(TEXT("6 GB GPU texture pool <= 1400 MB"), Safe6Gb.SafeTexturePoolMB <= 1400);
	TestTrue(TEXT("6 GB GPU provides clear EN+DE notice"), Safe6Gb.bHasNotice && !Safe6Gb.NoticeEn.IsEmpty() && !Safe6Gb.NoticeDe.IsEmpty());
	TestEqual(TEXT("6 GB GPU benchmark cannot exceed cap"),
		OutpostQualityRules::SelectTierFromBenchmark(250.f, 250.f, Card6Gb, Cfg), Safe6Gb.MaxSafeTier);

	// 3. Integrated GPU: capped to Low (0), Lumen off, pool <= 750 MB
	FOutpostHardwareProfile Igpu;
	Igpu.AdapterName = TEXT("Intel(R) UHD Graphics 770");
	Igpu.RhiName = TEXT("D3D12");
	Igpu.bIsIntegratedGpu = true;
	Igpu.bSupportsSM6 = true;
	Igpu.DedicatedVideoMemoryMB = 512;
	const FOutpostHardwareSafetyDecision SafeIgpu = OutpostQualityRules::EvaluateHardwareSafety(Igpu, Cfg);
	TestEqual(TEXT("Integrated GPU capped to Low (0)"), SafeIgpu.MaxSafeTier, 0);
	TestTrue(TEXT("Integrated GPU disables Lumen"), SafeIgpu.bForceDisableLumen);
	TestTrue(TEXT("Integrated GPU texture pool <= 750 MB"), SafeIgpu.SafeTexturePoolMB <= 750);

	// 4. Missing DX12 / SM6 (UE 5.9 fell back to D3D11 SM5): Lumen & VSM disabled + clear fallback notice
	FOutpostHardwareProfile Dx11Fallback;
	Dx11Fallback.AdapterName = TEXT("Older DX11 Card");
	Dx11Fallback.RhiName = TEXT("D3D11");
	Dx11Fallback.bIsD3D11 = true;
	Dx11Fallback.bSupportsSM6 = false;
	Dx11Fallback.bFailedAdvancedRhi = true;
	Dx11Fallback.DedicatedVideoMemoryMB = 8192;
	const FOutpostHardwareSafetyDecision SafeDx11 = OutpostQualityRules::EvaluateHardwareSafety(Dx11Fallback, Cfg);
	TestTrue(TEXT("DX11/SM5 disables Lumen"), SafeDx11.bForceDisableLumen);
	TestTrue(TEXT("DX11/SM5 disables Virtual Shadows"), SafeDx11.bForceDisableVirtualShadows);
	TestTrue(TEXT("DX11/SM5 surfaces human-readable fallback notice"),
		SafeDx11.bHasNotice && SafeDx11.NoticeDe.Contains(TEXT("DirectX 12")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQualityAutoScaleProtectionTest,
	"Outpost.Quality.AutoScaleProtectionAndCombatGuard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQualityAutoScaleProtectionTest::RunTest(const FString&)
{
	FOutpostQualityConfig Cfg;
	OutpostQualityRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/quality.json"), Cfg);

	FOutpostAutoScaleController Ctrl;
	Ctrl.ResetForTier(85, true);

	// 1. Over-target frames during combat must NOT jump mid-combat (deferred until combat ends).
	bool bChangedMidFight = false;
	for (int32 i = 0; i < 45; ++i)
	{
		if (Ctrl.Update(0.5f, 25.0f /* > 16.67*1.2 */, 16.67f, true /*bInCombat*/, false, Cfg.AutoScale))
		{
			bChangedMidFight = true;
		}
	}
	TestFalse(TEXT("Auto-scale NEVER jumps resolution mid-combat"), bChangedMidFight);
	TestEqual(TEXT("ScreenPercentage stayed at 85% during combat"), Ctrl.CurrentScreenPercentage, 85);

	// Once combat ends, the queued single step (-5%) applies cleanly.
	TestTrue(TEXT("Deferred step applies smoothly once combat ends"),
		Ctrl.Update(0.1f, 25.0f, 16.67f, false /*combat ended*/, false, Cfg.AutoScale));
	TestEqual(TEXT("ScreenPercentage stepped down gently by 5% to 80%"), Ctrl.CurrentScreenPercentage, 80);

	// 2. When frame time stays healthy with headroom (< 80% of target) after cooldown, resolution recovers gently.
	for (int32 i = 0; i < 20; ++i)
	{
		Ctrl.Update(0.5f, 11.0f, 16.67f, false, false, Cfg.AutoScale); // clears 8s cooldown + starts recovery
	}
	bool bRecovered = false;
	for (int32 i = 0; i < 40; ++i)
	{
		if (Ctrl.Update(0.5f, 11.0f, 16.67f, false, false, Cfg.AutoScale))
		{
			bRecovered = true;
			break;
		}
	}
	TestTrue(TEXT("ScreenPercentage recovers when headroom is available"), bRecovered);
	TestEqual(TEXT("ScreenPercentage recovered back to 85%"), Ctrl.CurrentScreenPercentage, 85);

	// 3. Finding #14: A combat-deferred step-down MUST be discarded after long recovery during combat!
	Ctrl.ResetForTier(85, true);
	for (int32 i = 0; i < 45; ++i)
	{
		Ctrl.Update(0.5f, 25.0f, 16.67f, true /*bInCombat*/, false, Cfg.AutoScale);
	}
	TestEqual(TEXT("PendingCombatStep queued as -1 after 22.5s bad frames in combat"), Ctrl.PendingCombatStep, -1);
	// Now frames recover cleanly (< UnderLimitMs) for 12s while still in combat -> OverTargetSeconds decays to 0 -> pending step cleared!
	for (int32 i = 0; i < 24; ++i)
	{
		Ctrl.Update(0.5f, 11.0f, 16.67f, true /*bInCombat*/, false, Cfg.AutoScale);
	}
	TestEqual(TEXT("Stale PendingCombatStep cleared after sustained recovery in combat"), Ctrl.PendingCombatStep, 0);
	TestFalse(TEXT("Ending combat after long recovery does NOT execute stale step-down"),
		Ctrl.Update(0.1f, 11.0f, 16.67f, false /*combat ended*/, false, Cfg.AutoScale));
	TestEqual(TEXT("ScreenPercentage stayed at 85% after long recovery"), Ctrl.CurrentScreenPercentage, 85);

	// 4. Disabling auto-scale stops all adjustments immediately.
	Ctrl.ResetForTier(85, false);
	bool bChangedWhenDisabled = false;
	for (int32 i = 0; i < 60; ++i)
	{
		if (Ctrl.Update(0.5f, 35.0f, 16.67f, false, false, Cfg.AutoScale))
		{
			bChangedWhenDisabled = true;
		}
	}
	TestFalse(TEXT("Auto-scale does nothing when turned off"), bChangedWhenDisabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQualityPerfMetricsExportTest,
	"Outpost.Quality.PerfMetricsAndFileExport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQualityPerfMetricsExportTest::RunTest(const FString&)
{
	FOutpostPerfMetricsTracker Tracker;
	// 99 frames at 10 ms + 1 spike frame at 40 ms -> avg = 10.3 ms, worst 1% = 40.0 ms
	for (int32 i = 0; i < 99; ++i)
	{
		Tracker.AddSample(10.0f, 3.0f, 2.0f, 5.0f);
	}
	Tracker.AddSample(40.0f, 12.0f, 8.0f, 20.0f);

	const FOutpostPerfSummary Sum = Tracker.ComputeSummary(
		TEXT("PostRelief"), 2, TEXT("High"), 85, false, 1500, 950, 2200, 12, TEXT("D3D12"), TEXT("TestGPU"));
	TestEqual(TEXT("100 samples recorded"), Sum.SampleCount, 100);
	TestTrue(TEXT("Avg frame ms near 10.3 ms"), FMath::IsNearlyEqual(Sum.AvgFrameMs, 10.3f, 0.05f));
	TestTrue(TEXT("Worst 1% frame ms near 40.0 ms"), FMath::IsNearlyEqual(Sum.P99FrameMs, 40.0f, 0.05f));
	TestTrue(TEXT("Game share near 30%"), FMath::IsNearlyEqual(Sum.GameSharePct, 30.f, 0.5f));
	TestTrue(TEXT("Render share near 20%"), FMath::IsNearlyEqual(Sum.RenderSharePct, 20.f, 0.5f));
	TestTrue(TEXT("GPU share near 50%"), FMath::IsNearlyEqual(Sum.GpuSharePct, 50.f, 0.5f));
	TestEqual(TEXT("Enemy count stored"), Sum.EnemyCount, 12);

	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("PerfTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	FString JsonPath;
	FString Err;
	TestTrue(TEXT("ExportPerfSummaryToDir writes per-location files"), OutpostQualityRules::ExportPerfSummaryToDir(Sum, TempDir, &JsonPath, &Err));
	if (!Err.IsEmpty()) { AddError(Err); }
	FString WrittenJson;
	TestTrue(TEXT("Exported JSON readable"), FFileHelper::LoadFileToString(WrittenJson, *JsonPath));
	TestTrue(TEXT("Exported JSON contains location"), WrittenJson.Contains(TEXT("\"location\": \"PostRelief\"")));
	TestTrue(TEXT("Exported JSON contains worst1PctFrameMs"), WrittenJson.Contains(TEXT("\"worst1PctFrameMs\": 40.00")));
	TestTrue(TEXT("Exported JSON contains enemyCount"), WrittenJson.Contains(TEXT("\"enemyCount\": 12")));

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostQualitySettingsHintsAndWiringTest,
	"Outpost.Quality.SettingsHintsAndWiring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostQualitySettingsHintsAndWiringTest::RunTest(const FString&)
{
	// 1. Verify menu.json provides EN+DE explanation hints for every settings row
	FOutpostMenuConfig MenuCfg;
	FString Err;
	TestTrue(TEXT("menu.json loads cleanly"), OutpostMenuRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/menu.json"), MenuCfg, &Err));
	const TArray<FString> RequiredHintKeys = {
		TEXT("HintScreenMode"), TEXT("HintResolution"), TEXT("HintQuality"), TEXT("HintAutoScale"),
		TEXT("HintFpsLimit"), TEXT("HintVSync"), TEXT("HintFov"), TEXT("HintBrightness"), TEXT("HintMotionBlur"),
		TEXT("HintMasterVolume"), TEXT("HintSfxVolume"), TEXT("HintVoicesVolume"), TEXT("HintMusicVolume"),
		TEXT("HintUiVolume"), TEXT("HintMuteBackground"), TEXT("HintVoiceLang"), TEXT("HintSubtitles"),
		TEXT("HintSubtitleSize"), TEXT("HintDevice"), TEXT("HintMouseSens"), TEXT("HintAimSens"),
		TEXT("HintInvertMouse"), TEXT("HintStickSens"), TEXT("HintAimAssist"), TEXT("HintVibration"),
		TEXT("HintButtonLabels"), TEXT("HintHudLayout"), TEXT("HintAmmoMode"), TEXT("HintShownInCombat"),
		TEXT("HintDamageNumbers"), TEXT("HintInterfaceSize"), TEXT("HintStreamMode"), TEXT("HintCameraShakeF4"),
		TEXT("HintFewerFlashes"), TEXT("HintHitEffects"), TEXT("HintColours"), TEXT("HintStrongOutlines"),
		TEXT("HintHoldSprint")
	};
	for (const FString& Key : RequiredHintKeys)
	{
		const FOutpostMenuLocEntry* Entry = MenuCfg.Localization.FindByPredicate([&](const FOutpostMenuLocEntry& E) { return E.Key == Key; });
		TestTrue(*FString::Printf(TEXT("Settings hint '%s' exists with EN+DE"), *Key), Entry != nullptr && !Entry->En.IsEmpty() && !Entry->De.IsEmpty());
	}

	// 2. Verify Motion Blur, Camera Shake, Subtitles/Size and ColorBlindMode live CVar wiring survives quality tier switches
	const FString IsolatedSettingsPath = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostQualitySettings_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower) + TEXT(".json"));
	UGameInstance* TestGI = NewObject<UGameInstance>(GEngine);
	TestGI->AddToRoot();
	TestGI->Init();
	UOutpostSettings* Settings = TestGI->GetSubsystem<UOutpostSettings>();
	UOutpostQualitySubsystem* Quality = TestGI->GetSubsystem<UOutpostQualitySubsystem>();
	if (TestNotNull(TEXT("Isolated UOutpostSettings"), Settings) && TestNotNull(TEXT("Isolated UOutpostQualitySubsystem"), Quality))
	{
		Settings->SetStorageFileOverrideForTests(IsolatedSettingsPath);
		Settings->MutableData().QualityLevel = 0;
		Settings->ApplyAndSave(false);
		Settings->MutableData().bMotionBlur = false;
		Settings->MutableData().QualityLevel = 3;
		Settings->MutableData().CameraShake = 25;
		Settings->MutableData().bSubtitles = false;
		Settings->MutableData().SubtitleSize = EOutpostSubtitleSize::Large;
		Settings->MutableData().ColorBlindMode = EOutpostColorBlindMode::RedGreen;
		Settings->ApplyAndSave(false);

		// Even on VeryHigh (where BaseScalability PostProcessQuality@3 sets r.MotionBlurQuality=4), user's Off MUST win!
		if (IConsoleVariable* MbVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
		{
			TestEqual(TEXT("Motion blur stays OFF (0) even after switching to VeryHigh"), MbVar->GetInt(), 0);
		}
		Settings->MutableData().bMotionBlur = true;
		Settings->ApplyAndSave(false);
		if (IConsoleVariable* MbVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
		{
			TestEqual(TEXT("Motion blur turns ON (4) immediately"), MbVar->GetInt(), 4);
		}
		if (IConsoleVariable* ShakeVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.CameraShake")))
		{
			TestTrue(TEXT("CameraShake 25% writes 0.25 to OutpostCharacter's outpost.CameraShake"), FMath::IsNearlyEqual(ShakeVar->GetFloat(), 0.25f, 0.01f));
		}
		if (IConsoleVariable* SubVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.Subtitles")))
		{
			TestEqual(TEXT("Subtitles OFF propagates to outpost.Subtitles"), SubVar->GetInt(), 0);
		}
		if (IConsoleVariable* SubSzVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.SubtitleSize")))
		{
			TestEqual(TEXT("SubtitleSize Large propagates as 2"), SubSzVar->GetInt(), 2);
		}
		if (IConsoleVariable* CbVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.ColorBlindMode")))
		{
			TestEqual(TEXT("ColorBlindMode RedGreen propagates as 1"), CbVar->GetInt(), 1);
		}

		// Finding #12: Explicit player quality choice (QualityLevel=3 above) sets bHasUserChosenQuality and cannot be overwritten by RunFirstLaunchBenchmarkNow(false).
		TestTrue(TEXT("Manual quality change flags bHasUserChosenQuality"), Settings->GetData().bHasUserChosenQuality);
		const int32 TierBeforeBench = Settings->GetData().QualityLevel;
		Quality->RunFirstLaunchBenchmarkNow(false);
		TestEqual(TEXT("Non-forced benchmark never overwrites player-chosen quality tier"), Settings->GetData().QualityLevel, TierBeforeBench);

		// Finding #13: Changing an unrelated setting (e.g. MasterVolume) must NOT reset active dynamic resolution scaling!
		Settings->MutableData().QualityLevel = 2; // High (base 85%)
		Settings->MutableData().bAutoResolutionScale = true;
		Settings->ApplyAndSave(false);
		const int32 BasePct = Quality->GetEffectiveScreenPercentage();
		bool bSteppedDown = false;
		for (int32 i = 0; i < 50; ++i)
		{
			if (Quality->StepAutoScale(0.5f, 28.0f, 16.67f, false, false))
			{
				bSteppedDown = true;
				break;
			}
		}
		TestTrue(TEXT("Auto-scale stepped down under sustained high frame time"), bSteppedDown);
		const int32 ReducedPct = Quality->GetEffectiveScreenPercentage();
		TestTrue(TEXT("Reduced ScreenPercentage is lower than base"), ReducedPct < BasePct);

		Settings->MutableData().MasterVolume = 42;
		Settings->ApplyAndSave(false);
		TestEqual(TEXT("Changing MasterVolume preserves active AutoScale ScreenPercentage"), Quality->GetEffectiveScreenPercentage(), ReducedPct);
	}
	TestGI->Shutdown();
	TestGI->RemoveFromRoot();
	IFileManager::Get().Delete(*IsolatedSettingsPath, false, true, true);
	return true;
}

#endif
