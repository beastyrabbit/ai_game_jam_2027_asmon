#include "OutpostQuality.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "JsonObjectConverter.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostEnemy.h"
#include "OutpostHud.h"
#include "OutpostMenu.h"
#include "OutpostQuestUi.h"
#include "OutpostSettings.h"
#include "RHIFeatureLevel.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "RenderTimer.h"

namespace
{
	constexpr int32 QualityTierCount = 4;

	FString SanitizeFileToken(const FString& Raw)
	{
		FString Out;
		Out.Reserve(Raw.Len());
		for (const TCHAR Ch : Raw)
		{
			if (FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('-'))
			{
				Out.AppendChar(FChar::ToLower(Ch));
			}
			else if (Ch == TEXT(' '))
			{
				Out.AppendChar(TEXT('_'));
			}
		}
		return Out.IsEmpty() ? TEXT("unknown") : Out;
	}

	int32 ScoreToTier(float Score, const TArray<float>& Thresholds)
	{
		if (Thresholds.Num() < 3)
		{
			if (Score >= 165.f) { return 3; }
			if (Score >= 85.f) { return 2; }
			if (Score >= 35.f) { return 1; }
			return 0;
		}
		if (Score >= Thresholds[2]) { return 3; }
		if (Score >= Thresholds[1]) { return 2; }
		if (Score >= Thresholds[0]) { return 1; }
		return 0;
	}

	bool LooksLikeIntegratedAdapterName(const FString& AdapterName)
	{
		if (AdapterName.IsEmpty()) { return false; }
		return AdapterName.Contains(TEXT("Intel(R) UHD"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Intel(R) HD"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Intel(R) Iris"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Radeon(TM) Graphics"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Vega 8"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Vega 7"), ESearchCase::IgnoreCase)
			|| AdapterName.Contains(TEXT("Microsoft Basic Render"), ESearchCase::IgnoreCase);
	}
}

// ---------------------------------------------------------------------------
// FOutpostAutoScaleController
// ---------------------------------------------------------------------------

void FOutpostAutoScaleController::ResetForTier(int32 InBaseScreenPercentage, bool bInEnabled)
{
	bEnabled = bInEnabled;
	BaseScreenPercentage = FMath::Clamp(InBaseScreenPercentage, 50, 100);
	CurrentScreenPercentage = BaseScreenPercentage;
	OverTargetSeconds = 0.f;
	UnderTargetSeconds = 0.f;
	CooldownRemaining = 0.f;
	PendingCombatStep = 0;
}

bool FOutpostAutoScaleController::Update(
	float DeltaSeconds,
	float FrameTimeMs,
	float TargetFrameMs,
	bool bInCombat,
	bool bInMenuOrOverlay,
	const FOutpostQualityAutoScaleConfig& Config)
{
	if (!bEnabled || DeltaSeconds <= 0.f || FrameTimeMs <= 0.f || TargetFrameMs <= 0.f)
	{
		return false;
	}

	const float Dt = FMath::Clamp(DeltaSeconds, 0.f, 0.5f);
	if (CooldownRemaining > 0.f)
	{
		CooldownRemaining = FMath::Max(0.f, CooldownRemaining - Dt);
	}

	const int32 Step = FMath::Clamp(Config.StepPercent, 1, 25);
	const int32 MinPct = FMath::Clamp(Config.MinScreenPercentage, 40, BaseScreenPercentage);
	const int32 MaxPct = FMath::Clamp(FMath::Min(Config.MaxScreenPercentage, BaseScreenPercentage), MinPct, 100);
	const float OverLimitMs = TargetFrameMs * FMath::Max(1.05f, Config.OverTargetRatio);
	const float UnderLimitMs = TargetFrameMs * FMath::Clamp(Config.RecoverRatio, 0.4f, 0.95f);
	const float SustainOver = FMath::Max(1.f, Config.SustainOverSeconds);
	const float SustainRecover = FMath::Max(1.f, Config.SustainRecoverSeconds);

	// Finding #14: Cancel stale combat-deferred steps if frame times have already shifted in the opposite direction.
	if (PendingCombatStep < 0 && FrameTimeMs < UnderLimitMs && OverTargetSeconds <= 0.f)
	{
		PendingCombatStep = 0;
	}
	else if (PendingCombatStep > 0 && FrameTimeMs > OverLimitMs)
	{
		PendingCombatStep = 0;
	}

	// Apply any still-valid step that was deferred while in combat as soon as combat ends cleanly.
	if (PendingCombatStep != 0 && !bInCombat && !bInMenuOrOverlay)
	{
		const bool bStillValid = (PendingCombatStep < 0)
			? (OverTargetSeconds > 0.f && FrameTimeMs >= UnderLimitMs)
			: (UnderTargetSeconds > 0.f && FrameTimeMs <= OverLimitMs);
		const int32 StepDir = PendingCombatStep;
		PendingCombatStep = 0;
		if (bStillValid)
		{
			const int32 Desired = FMath::Clamp(CurrentScreenPercentage + StepDir * Step, MinPct, MaxPct);
			if (Desired != CurrentScreenPercentage)
			{
				CurrentScreenPercentage = Desired;
				OverTargetSeconds = 0.f;
				UnderTargetSeconds = 0.f;
				CooldownRemaining = FMath::Max(0.f, Config.CooldownSeconds);
				return true;
			}
		}
	}

	// Do not accumulate bad-frame or recovery time while menus/overlays are open or cooling down.
	if (bInMenuOrOverlay || CooldownRemaining > 0.f)
	{
		return false;
	}

	if (FrameTimeMs > OverLimitMs)
	{
		OverTargetSeconds = FMath::Min(SustainOver, OverTargetSeconds + Dt);
		UnderTargetSeconds = FMath::Max(0.f, UnderTargetSeconds - Dt * 2.f);
		if (PendingCombatStep > 0)
		{
			PendingCombatStep = 0;
		}
		if (OverTargetSeconds >= SustainOver && CurrentScreenPercentage > MinPct)
		{
			if (bInCombat)
			{
				// Never visibly jump resolution mid-combat; queue the step until combat ends.
				PendingCombatStep = -1;
				return false;
			}
			CurrentScreenPercentage = FMath::Max(MinPct, CurrentScreenPercentage - Step);
			OverTargetSeconds = 0.f;
			UnderTargetSeconds = 0.f;
			CooldownRemaining = FMath::Max(0.f, Config.CooldownSeconds);
			return true;
		}
	}
	else if (FrameTimeMs < UnderLimitMs)
	{
		// Always decay OverTargetSeconds during recovery (even at MaxPct during combat!) and cancel stale step-down (finding #14).
		OverTargetSeconds = FMath::Max(0.f, OverTargetSeconds - Dt * 2.f);
		if (PendingCombatStep < 0 && OverTargetSeconds <= 0.f)
		{
			PendingCombatStep = 0;
		}
		if (CurrentScreenPercentage < MaxPct)
		{
			UnderTargetSeconds = FMath::Min(SustainRecover, UnderTargetSeconds + Dt);
			if (UnderTargetSeconds >= SustainRecover)
			{
				if (bInCombat)
				{
					PendingCombatStep = 1;
					return false;
				}
				CurrentScreenPercentage = FMath::Min(MaxPct, CurrentScreenPercentage + Step);
				OverTargetSeconds = 0.f;
				UnderTargetSeconds = 0.f;
				CooldownRemaining = FMath::Max(0.f, Config.CooldownSeconds);
				return true;
			}
		}
	}
	else
	{
		// In the healthy hysteresis band: decay timers gently and drop any stale combat-deferred step once decayed.
		OverTargetSeconds = FMath::Max(0.f, OverTargetSeconds - Dt * 0.5f);
		UnderTargetSeconds = FMath::Max(0.f, UnderTargetSeconds - Dt * 0.5f);
		if (PendingCombatStep < 0 && OverTargetSeconds <= 0.f)
		{
			PendingCombatStep = 0;
		}
		if (PendingCombatStep > 0 && UnderTargetSeconds <= 0.f)
		{
			PendingCombatStep = 0;
		}
	}

	return false;
}

// ---------------------------------------------------------------------------
// FOutpostPerfMetricsTracker
// ---------------------------------------------------------------------------

void FOutpostPerfMetricsTracker::Reset()
{
	Samples.Reset();
	WriteIndex = 0;
	bWrapped = false;
}

void FOutpostPerfMetricsTracker::AddSample(float FrameMs, float GameMs, float RenderMs, float GpuMs)
{
	FOutpostPerfSample S;
	S.FrameMs = FMath::Clamp(FrameMs, 0.05f, 1000.f);
	S.GameMs = FMath::Clamp(GameMs, 0.f, 1000.f);
	S.RenderMs = FMath::Clamp(RenderMs, 0.f, 1000.f);
	S.GpuMs = FMath::Clamp(GpuMs, 0.f, 1000.f);

	if (Samples.Num() < MaxWindowSamples)
	{
		Samples.Add(S);
		WriteIndex = Samples.Num() % MaxWindowSamples;
	}
	else
	{
		Samples[WriteIndex] = S;
		WriteIndex = (WriteIndex + 1) % MaxWindowSamples;
		bWrapped = true;
	}
}

FOutpostPerfSummary FOutpostPerfMetricsTracker::ComputeSummary(
	const FString& LocationKey,
	int32 QualityTier,
	const FString& TierName,
	int32 ScreenPercentage,
	bool bAutoScaleActive,
	int64 ProcessMemoryMB,
	int64 VramUsedMB,
	int64 VramBudgetMB,
	int32 EnemyCount,
	const FString& RhiName,
	const FString& AdapterName) const
{
	FOutpostPerfSummary Out;
	Out.LocationKey = LocationKey.IsEmpty() ? TEXT("Unknown") : LocationKey;
	Out.QualityTier = QualityTier;
	Out.TierName = TierName;
	Out.ScreenPercentage = ScreenPercentage;
	Out.bAutoScaleActive = bAutoScaleActive;
	Out.ProcessMemoryMB = FMath::Max<int64>(0, ProcessMemoryMB);
	Out.VramUsedMB = FMath::Max<int64>(0, VramUsedMB);
	Out.VramBudgetMB = FMath::Max<int64>(0, VramBudgetMB);
	Out.EnemyCount = FMath::Max(0, EnemyCount);
	Out.RhiName = RhiName;
	Out.AdapterName = AdapterName;

	const int32 N = Samples.Num();
	Out.SampleCount = N;
	if (N <= 0)
	{
		return Out;
	}

	double SumFrame = 0.0;
	double SumGame = 0.0;
	double SumRender = 0.0;
	double SumGpu = 0.0;
	TArray<float> SortedFrames;
	SortedFrames.Reserve(N);

	for (const FOutpostPerfSample& S : Samples)
	{
		SumFrame += S.FrameMs;
		SumGame += S.GameMs;
		SumRender += S.RenderMs;
		SumGpu += S.GpuMs;
		SortedFrames.Add(S.FrameMs);
	}
	SortedFrames.Sort();

	Out.AvgFrameMs = static_cast<float>(SumFrame / N);
	Out.AvgGameMs = static_cast<float>(SumGame / N);
	Out.AvgRenderMs = static_cast<float>(SumRender / N);
	Out.AvgGpuMs = static_cast<float>(SumGpu / N);

	// Worst 1% average (1% low): mean of the slowest 1% frames (at least 1 frame)
	const int32 WorstCount = FMath::Max(1, FMath::CeilToInt(static_cast<float>(N) * 0.01f));
	double WorstSum = 0.0;
	for (int32 i = N - WorstCount; i < N; ++i)
	{
		WorstSum += SortedFrames[i];
	}
	Out.P99FrameMs = static_cast<float>(WorstSum / WorstCount);

	Out.AvgFps = Out.AvgFrameMs > 0.01f ? (1000.f / Out.AvgFrameMs) : 0.f;
	Out.OnePercentLowFps = Out.P99FrameMs > 0.01f ? (1000.f / Out.P99FrameMs) : 0.f;

	const float ShareDenom = FMath::Max(0.01f, Out.AvgGameMs + Out.AvgRenderMs + Out.AvgGpuMs);
	Out.GameSharePct = (Out.AvgGameMs / ShareDenom) * 100.f;
	Out.RenderSharePct = (Out.AvgRenderMs / ShareDenom) * 100.f;
	Out.GpuSharePct = (Out.AvgGpuMs / ShareDenom) * 100.f;
	return Out;
}

// ---------------------------------------------------------------------------
// OutpostQualityRules
// ---------------------------------------------------------------------------

namespace OutpostQualityRules
{
	FOutpostQualityConfig BuildFallbackConfig()
	{
		FOutpostQualityConfig Cfg;
		Cfg.Version = 1;

		auto MakeTier = [](int32 Idx, const TCHAR* Id, const TCHAR* En, const TCHAR* De, int32 BasePct, int32 PoolMb, bool bLumen, bool bVsm)
		{
			FOutpostQualityTierConfig T;
			T.Index = Idx;
			T.Id = Id;
			T.NameEn = En;
			T.NameDe = De;
			T.OverallScalability = Idx;
			T.UsesLumen = bLumen;
			T.UsesVirtualShadows = bVsm;
			T.AllowHardwareRayTracing = (Idx >= 3);
			T.BaseScreenPercentage = BasePct;
			T.TexturePoolMb = PoolMb;
			T.CVars.Add({ TEXT("r.DynamicGlobalIlluminationMethod"), bLumen ? TEXT("1") : TEXT("0") });
			T.CVars.Add({ TEXT("r.ReflectionMethod"), bLumen ? (Idx >= 2 ? TEXT("1") : TEXT("2")) : TEXT("0") });
			T.CVars.Add({ TEXT("r.Shadow.Virtual.Enable"), bVsm ? TEXT("1") : TEXT("0") });
			T.CVars.Add({ TEXT("r.AntiAliasingMethod"), TEXT("4") });
			T.CVars.Add({ TEXT("r.ScreenPercentage"), FString::FromInt(BasePct) });
			return T;
		};

		Cfg.Tiers.Add(MakeTier(0, TEXT("low"), TEXT("Low"), TEXT("Niedrig"), 65, 800, false, false));
		Cfg.Tiers.Add(MakeTier(1, TEXT("medium"), TEXT("Medium"), TEXT("Mittel"), 75, 1400, true, false));
		Cfg.Tiers.Add(MakeTier(2, TEXT("high"), TEXT("High"), TEXT("Hoch"), 85, 2200, true, true));
		Cfg.Tiers.Add(MakeTier(3, TEXT("very_high"), TEXT("Very high"), TEXT("Sehr hoch"), 100, 3200, true, true));
		return Cfg;
	}

	bool LoadConfigFromFile(const FString& FilePath, FOutpostQualityConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read quality config '%s'"), *FilePath); }
			return false;
		}
		FOutpostQualityConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid quality.json: %s"), *Reason.ToString()); }
			return false;
		}
		if (Parsed.Tiers.Num() != QualityTierCount)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("quality.json must define %d tiers (found %d)"), QualityTierCount, Parsed.Tiers.Num()); }
			return false;
		}
		for (int32 i = 0; i < Parsed.Tiers.Num(); ++i)
		{
			const FOutpostQualityTierConfig& T = Parsed.Tiers[i];
			if (T.Id.IsEmpty() || T.NameEn.IsEmpty() || T.CVars.IsEmpty())
			{
				if (OutError) { *OutError = FString::Printf(TEXT("quality.json tier %d missing id, nameEn or cvars"), i); }
				return false;
			}
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	const FOutpostQualityTierConfig& GetTierConfig(const FOutpostQualityConfig& Config, int32 TierIndex)
	{
		static const FOutpostQualityConfig Fallback = BuildFallbackConfig();
		const TArray<FOutpostQualityTierConfig>& List = (Config.Tiers.Num() == QualityTierCount) ? Config.Tiers : Fallback.Tiers;
		return List[FMath::Clamp(TierIndex, 0, List.Num() - 1)];
	}

	FOutpostHardwareSafetyDecision EvaluateHardwareSafety(
		const FOutpostHardwareProfile& Profile,
		const FOutpostQualityConfig& Config)
	{
		FOutpostHardwareSafetyDecision Out;
		Out.MaxSafeTier = 3;
		Out.SafeTexturePoolMB = Config.Benchmark.PoolMbHigh;
		Out.bForceDisableHardwareRayTracing = !Profile.bSupportsRayTracing;

		const bool bIntegrated = Profile.bIsIntegratedGpu || LooksLikeIntegratedAdapterName(Profile.AdapterName);
		const bool bNoSm6OrDx11 = Profile.bIsD3D11 || !Profile.bSupportsSM6 || Profile.bFailedAdvancedRhi;

		if (bNoSm6OrDx11)
		{
			// UE 5.9 fell back to DX12 SM5 or DX11 SM5: disable Lumen & VSM to guarantee stability.
			Out.bForceDisableLumen = true;
			Out.bForceDisableVirtualShadows = true;
			Out.bForceDisableHardwareRayTracing = true;
			Out.MaxSafeTier = FMath::Min(Out.MaxSafeTier, 1);
			Out.bHasNotice = true;
			Out.NoticeEn = Config.HardwareNotices.Dx11FallbackEn;
			Out.NoticeDe = Config.HardwareNotices.Dx11FallbackDe;
		}

		if (bIntegrated)
		{
			Out.bForceDisableLumen = true;
			Out.bForceDisableVirtualShadows = true;
			Out.bForceDisableHardwareRayTracing = true;
			Out.MaxSafeTier = FMath::Min(Out.MaxSafeTier, FMath::Clamp(Config.Benchmark.IntegratedMaxTier, 0, 1));
			Out.SafeTexturePoolMB = FMath::Min(Out.SafeTexturePoolMB, Config.Benchmark.PoolMbIntegrated);
			if (!Out.bHasNotice)
			{
				Out.bHasNotice = true;
				Out.NoticeEn = Config.HardwareNotices.IntegratedGpuEn;
				Out.NoticeDe = Config.HardwareNotices.IntegratedGpuDe;
			}
		}
		else if (Profile.DedicatedVideoMemoryMB > 0)
		{
			if (Profile.DedicatedVideoMemoryMB <= 6400)
			{
				// 4-6 GB VRAM cards: cap tier and texture pool cleanly, avoid VSM/HWRT OOM crashes.
				Out.bForceDisableVirtualShadows = true;
				Out.bForceDisableHardwareRayTracing = true;
				Out.MaxSafeTier = FMath::Min(Out.MaxSafeTier, FMath::Clamp(Config.Benchmark.Vram6GbMaxTier, 0, 2));
				Out.SafeTexturePoolMB = FMath::Min(Out.SafeTexturePoolMB, Config.Benchmark.PoolMb6Gb);
				if (!Out.bHasNotice)
				{
					Out.bHasNotice = true;
					Out.NoticeEn = Config.HardwareNotices.LowVramEn;
					Out.NoticeDe = Config.HardwareNotices.LowVramDe;
				}
			}
			else if (Profile.DedicatedVideoMemoryMB <= 8600)
			{
				Out.bForceDisableHardwareRayTracing = true;
				Out.MaxSafeTier = FMath::Min(Out.MaxSafeTier, FMath::Clamp(Config.Benchmark.Vram8GbMaxTier, 0, 3));
				Out.SafeTexturePoolMB = FMath::Min(Out.SafeTexturePoolMB, Config.Benchmark.PoolMb8Gb);
			}
		}

		if (!Profile.bSupportsRayTracing && !Out.bHasNotice && Out.MaxSafeTier >= 3)
		{
			Out.NoticeEn = Config.HardwareNotices.NoRayTracingEn;
			Out.NoticeDe = Config.HardwareNotices.NoRayTracingDe;
			Out.bHasNotice = true;
		}

		return Out;
	}

	int32 SelectTierFromBenchmark(
		float CpuScore,
		float GpuScore,
		const FOutpostHardwareProfile& Profile,
		const FOutpostQualityConfig& Config)
	{
		const FOutpostHardwareSafetyDecision Safety = EvaluateHardwareSafety(Profile, Config);
		if (CpuScore <= 0.f || GpuScore <= 0.f)
		{
			// Conservative default when benchmark could not measure (e.g. headless/NullRHI):
			// prefer Medium or lower if hardware caps it.
			return FMath::Min(1, Safety.MaxSafeTier);
		}
		const int32 CpuTier = ScoreToTier(CpuScore, Config.Benchmark.CpuThresholds);
		const int32 GpuTier = ScoreToTier(GpuScore, Config.Benchmark.GpuThresholds);
		// Conservative choice: when in doubt, pick the lower tier between CPU and GPU, then clamp by hardware safety.
		const int32 RawTier = FMath::Min(CpuTier, GpuTier);
		return FMath::Clamp(RawTier, 0, Safety.MaxSafeTier);
	}

	float ComputeTargetFrameMs(int32 FrameRateLimit, float DefaultTargetFrameMs)
	{
		if (FrameRateLimit > 0 && FrameRateLimit < 60)
		{
			return 1000.f / static_cast<float>(FMath::Max(20, FrameRateLimit));
		}
		return FMath::Clamp(DefaultTargetFrameMs, 6.f, 40.f);
	}

	bool ExportPerfSummaryToDir(
		const FOutpostPerfSummary& Summary,
		const FString& OutputDir,
		FString* OutJsonPath,
		FString* OutError)
	{
		IFileManager::Get().MakeDirectory(*OutputDir, true);
		const FString LocToken = SanitizeFileToken(Summary.LocationKey);
		const FString BaseName = FString::Printf(TEXT("perf_%s_tier%d"), *LocToken, Summary.QualityTier);
		const FString JsonPath = OutputDir / (BaseName + TEXT(".json"));
		const FString CsvPath = OutputDir / (BaseName + TEXT(".csv"));

		const FString JsonBody = FString::Printf(
			TEXT("{\n")
			TEXT("  \"location\": \"%s\",\n")
			TEXT("  \"tierIndex\": %d,\n")
			TEXT("  \"tierName\": \"%s\",\n")
			TEXT("  \"screenPercentage\": %d,\n")
			TEXT("  \"autoScaleReduced\": %s,\n")
			TEXT("  \"sampleCount\": %d,\n")
			TEXT("  \"avgFrameMs\": %.2f,\n")
			TEXT("  \"worst1PctFrameMs\": %.2f,\n")
			TEXT("  \"avgFps\": %.1f,\n")
			TEXT("  \"onePercentLowFps\": %.1f,\n")
			TEXT("  \"gameThreadMs\": %.2f,\n")
			TEXT("  \"renderThreadMs\": %.2f,\n")
			TEXT("  \"gpuMs\": %.2f,\n")
			TEXT("  \"gameSharePct\": %.1f,\n")
			TEXT("  \"renderSharePct\": %.1f,\n")
			TEXT("  \"gpuSharePct\": %.1f,\n")
			TEXT("  \"processMemoryMB\": %lld,\n")
			TEXT("  \"vramUsedMB\": %lld,\n")
			TEXT("  \"vramBudgetMB\": %lld,\n")
			TEXT("  \"enemyCount\": %d,\n")
			TEXT("  \"rhi\": \"%s\",\n")
			TEXT("  \"adapter\": \"%s\"\n")
			TEXT("}\n"),
			*Summary.LocationKey.ReplaceCharWithEscapedChar(),
			Summary.QualityTier,
			*Summary.TierName.ReplaceCharWithEscapedChar(),
			Summary.ScreenPercentage,
			Summary.bAutoScaleActive ? TEXT("true") : TEXT("false"),
			Summary.SampleCount,
			Summary.AvgFrameMs,
			Summary.P99FrameMs,
			Summary.AvgFps,
			Summary.OnePercentLowFps,
			Summary.AvgGameMs,
			Summary.AvgRenderMs,
			Summary.AvgGpuMs,
			Summary.GameSharePct,
			Summary.RenderSharePct,
			Summary.GpuSharePct,
			Summary.ProcessMemoryMB,
			Summary.VramUsedMB,
			Summary.VramBudgetMB,
			Summary.EnemyCount,
			*Summary.RhiName.ReplaceCharWithEscapedChar(),
			*Summary.AdapterName.ReplaceCharWithEscapedChar());

		const FString CsvBody = FString::Printf(
			TEXT("location,tier_index,tier_name,screen_pct,samples,avg_ms,p99_ms,avg_fps,low1_fps,game_ms,render_ms,gpu_ms,game_pct,render_pct,gpu_pct,ram_mb,vram_used_mb,vram_budget_mb,enemies\n")
			TEXT("%s,%d,%s,%d,%d,%.2f,%.2f,%.1f,%.1f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%lld,%lld,%lld,%d\n"),
			*LocToken,
			Summary.QualityTier,
			*SanitizeFileToken(Summary.TierName),
			Summary.ScreenPercentage,
			Summary.SampleCount,
			Summary.AvgFrameMs,
			Summary.P99FrameMs,
			Summary.AvgFps,
			Summary.OnePercentLowFps,
			Summary.AvgGameMs,
			Summary.AvgRenderMs,
			Summary.AvgGpuMs,
			Summary.GameSharePct,
			Summary.RenderSharePct,
			Summary.GpuSharePct,
			Summary.ProcessMemoryMB,
			Summary.VramUsedMB,
			Summary.VramBudgetMB,
			Summary.EnemyCount);

		if (!FFileHelper::SaveStringToFile(JsonBody, *JsonPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Failed writing perf JSON '%s'"), *JsonPath); }
			return false;
		}
		FFileHelper::SaveStringToFile(CsvBody, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		if (OutJsonPath) { *OutJsonPath = JsonPath; }
		return true;
	}
}

// ---------------------------------------------------------------------------
// UOutpostQualitySubsystem
// ---------------------------------------------------------------------------

UOutpostQualitySubsystem* UOutpostQualitySubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContext))
	{
		return GI->GetSubsystem<UOutpostQualitySubsystem>();
	}
	if (const UWorld* World = WorldContext->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UOutpostQualitySubsystem>();
		}
	}
	return nullptr;
}

void UOutpostQualitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSettings>();

	FString Err;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/quality.json");
	if (!OutpostQualityRules::LoadConfigFromFile(Path, Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost quality: %s (using built-in fallback)"), *Err);
		Config = OutpostQualityRules::BuildFallbackConfig();
	}

	ProbeHardwareProfile();
	SafetyDecision = OutpostQualityRules::EvaluateHardwareSafety(HardwareProfile, Config);
	ParseCommandLineOverrides();
	RegisterConsoleCommands();

	if (SafetyDecision.bHasNotice)
	{
		UE_LOG(LogTemp, Display, TEXT("outpost quality: %s [RHI=%s, Adapter=%s, VRAM=%lld MB, SM6=%d, RT=%d, iGPU=%d]"),
			*SafetyDecision.NoticeEn,
			*HardwareProfile.RhiName,
			*HardwareProfile.AdapterName,
			HardwareProfile.DedicatedVideoMemoryMB,
			HardwareProfile.bSupportsSM6 ? 1 : 0,
			HardwareProfile.bSupportsRayTracing ? 1 : 0,
			HardwareProfile.bIsIntegratedGpu ? 1 : 0);
	}

	UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr;
	const bool bAutoScaleEnabled = !bCliDisableAutoScale && (Settings ? Settings->GetData().bAutoResolutionScale : Config.AutoScale.EnabledByDefault);

	const bool bHasPriorUserChoice = Settings && (Settings->WasLoadedFromDisk()
		|| Settings->GetData().bHasUserChosenQuality
		|| Settings->GetData().bHasRunHardwareBenchmark);

	if (CliForcedQualityTier != INDEX_NONE)
	{
		ActiveTierIndex = FMath::Clamp(CliForcedQualityTier, 0, QualityTierCount - 1);
		if (Settings)
		{
			Settings->MutableData().QualityLevel = ActiveTierIndex;
		}
		ApplyQualityTier(ActiveTierIndex, true);
		SetAutoScaleEnabled(bAutoScaleEnabled);
		bInitialBenchmarkDone = true;
		bInitialBenchmarkPending = false;
	}
	else if (Settings && !bHasPriorUserChoice && !bCliDisableAutoBench && !IsRunningCommandlet())
	{
		// Start on a guaranteed-safe tier right away so the first frame & menu render immediately (never a black screen),
		// then complete the <= 5 s hardware benchmark on the first game tick.
		ActiveTierIndex = FMath::Min(1, SafetyDecision.MaxSafeTier);
		ApplyQualityTier(ActiveTierIndex, true);
		SetAutoScaleEnabled(bAutoScaleEnabled);
		bInitialBenchmarkPending = true;
	}
	else
	{
		const int32 SavedTier = Settings ? Settings->GetData().QualityLevel : 2;
		ActiveTierIndex = FMath::Clamp(SavedTier, 0, SafetyDecision.MaxSafeTier);
		ApplyQualityTier(ActiveTierIndex, true);
		SetAutoScaleEnabled(bAutoScaleEnabled);
		bInitialBenchmarkDone = true;
		bInitialBenchmarkPending = false;
	}
}

void UOutpostQualitySubsystem::Deinitialize()
{
	if (bPerfAutoRecordByLocation && PerfTracker.GetSampleCount() > 0)
	{
		DumpPerfForCurrentLocation(CliPerfLocationOverride);
	}
	UnregisterConsoleCommands();
	Super::Deinitialize();
}

bool UOutpostQualitySubsystem::IsTickable() const
{
	return !IsTemplate() && GetGameInstance() != nullptr;
}

TStatId UOutpostQualitySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostQualitySubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostQualitySubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

void UOutpostQualitySubsystem::ProbeHardwareProfile()
{
	HardwareProfile = FOutpostHardwareProfile();
	const FPlatformMemoryStats MemStats = FPlatformMemory::GetStats();
	HardwareProfile.TotalSystemRamMB = static_cast<int64>(MemStats.TotalPhysical / (1024ull * 1024ull));

	if (GDynamicRHI != nullptr)
	{
		HardwareProfile.AdapterName = GRHIAdapterName;
		HardwareProfile.RhiName = GDynamicRHI->GetName();
		HardwareProfile.bIsD3D11 = (RHIGetInterfaceType() == ERHIInterfaceType::D3D11);
		HardwareProfile.bSupportsSM6 = (GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM6);
#if PLATFORM_WINDOWS
		HardwareProfile.bFailedAdvancedRhi = GDynamicRHIFailedToInitializeAdvancedPlatform;
#else
		HardwareProfile.bFailedAdvancedRhi = false;
#endif
		HardwareProfile.bSupportsRayTracing = GRHISupportsRayTracing;
		HardwareProfile.bIsIntegratedGpu = GRHIDeviceIsIntegrated || LooksLikeIntegratedAdapterName(GRHIAdapterName);

		FTextureMemoryStats TexStats;
		RHIGetTextureMemoryStats(TexStats);
		int64 VramBytes = static_cast<int64>(GRHIGlobals.GpuInfo.DedicatedVideoMemory);
		if (VramBytes <= 0 && TexStats.DedicatedVideoMemory > 0)
		{
			VramBytes = TexStats.DedicatedVideoMemory;
		}
		if (VramBytes <= 0 && TexStats.TotalGraphicsMemory > 0)
		{
			VramBytes = TexStats.TotalGraphicsMemory;
		}
		HardwareProfile.DedicatedVideoMemoryMB = VramBytes > 0 ? (VramBytes / (1024ll * 1024ll)) : 0;
	}
	else
	{
		HardwareProfile.RhiName = TEXT("NullRHI");
		HardwareProfile.bSupportsSM6 = false;
		HardwareProfile.bSupportsRayTracing = false;
	}
}

void UOutpostQualitySubsystem::ParseCommandLineOverrides()
{
	const TCHAR* CmdLine = FCommandLine::Get();
	int32 ParsedTier = INDEX_NONE;
	if (FParse::Value(CmdLine, TEXT("-OutpostQuality="), ParsedTier))
	{
		CliForcedQualityTier = FMath::Clamp(ParsedTier, 0, QualityTierCount - 1);
	}
	if (FParse::Param(CmdLine, TEXT("OutpostNoAutoBench")))
	{
		bCliDisableAutoBench = true;
	}
	if (FParse::Param(CmdLine, TEXT("OutpostNoAutoScale")))
	{
		bCliDisableAutoScale = true;
	}
#if !UE_BUILD_SHIPPING
	if (FParse::Param(CmdLine, TEXT("OutpostPerfOverlay")))
	{
		bPerfOverlayEnabled = true;
	}
#endif
	if (FParse::Param(CmdLine, TEXT("OutpostPerfLog")))
	{
		bPerfAutoRecordByLocation = true;
	}
	FParse::Value(CmdLine, TEXT("-OutpostPerfLocation="), CliPerfLocationOverride);
}

void UOutpostQualitySubsystem::RegisterConsoleCommands()
{
	IConsoleManager& CM = IConsoleManager::Get();
	auto AddCmd = [&](const TCHAR* Name, const TCHAR* Help, FConsoleCommandWithArgsDelegate Delegate)
	{
		if (CM.FindConsoleObject(Name) != nullptr)
		{
			return;
		}
		if (IConsoleObject* Obj = CM.RegisterConsoleCommand(Name, Help, MoveTemp(Delegate), ECVF_Default))
		{
			RegisteredCommands.Add(Obj);
		}
	};

#if !UE_BUILD_SHIPPING
	AddCmd(TEXT("outpost.PerfOverlay"), TEXT("Toggle non-Shipping performance readout (0/1)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			if (!Args.IsEmpty())
			{
				bPerfOverlayEnabled = FCString::Atoi(*Args[0]) != 0;
			}
			else
			{
				bPerfOverlayEnabled = !bPerfOverlayEnabled;
			}
		}));
#endif

	AddCmd(TEXT("outpost.PerfDump"), TEXT("Write current performance summary JSON+CSV for the active location (optional location name arg)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			const FString LocArg = Args.IsEmpty() ? FString() : Args[0];
			FString WrittenPath;
			if (DumpPerfForCurrentLocation(LocArg, &WrittenPath))
			{
				UE_LOG(LogTemp, Display, TEXT("outpost perf: wrote '%s'"), *WrittenPath);
			}
		}));

	AddCmd(TEXT("outpost.PerfRecord"), TEXT("Enable or disable automatic per-location performance file recording (0/1)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			bPerfAutoRecordByLocation = Args.IsEmpty() ? !bPerfAutoRecordByLocation : (FCString::Atoi(*Args[0]) != 0);
		}));

	AddCmd(TEXT("outpost.QualityTier"), TEXT("Set graphics quality tier (0=Low, 1=Medium, 2=High, 3=VeryHigh)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			if (Args.IsEmpty()) { return; }
			const int32 Tier = FMath::Clamp(FCString::Atoi(*Args[0]), 0, QualityTierCount - 1);
			if (UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr)
			{
				Settings->MutableData().QualityLevel = Tier;
				Settings->ApplyAndSave(false);
			}
			else
			{
				ApplyQualityTier(Tier, true);
			}
		}));

	AddCmd(TEXT("outpost.AutoScale"), TEXT("Enable or disable dynamic resolution self-protection (0/1)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& Args)
		{
			const bool bEnable = Args.IsEmpty() ? !AutoScale.bEnabled : (FCString::Atoi(*Args[0]) != 0);
			if (UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr)
			{
				Settings->MutableData().bAutoResolutionScale = bEnable;
				Settings->ApplyAndSave(false);
			}
			else
			{
				SetAutoScaleEnabled(bEnable);
			}
		}));

	AddCmd(TEXT("outpost.Benchmark"), TEXT("Re-run the <= 5 s hardware benchmark and pick a safe graphics tier."),
		FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>&)
		{
			RunFirstLaunchBenchmarkNow(true);
		}));
}

void UOutpostQualitySubsystem::UnregisterConsoleCommands()
{
	IConsoleManager& CM = IConsoleManager::Get();
	for (IConsoleObject* Obj : RegisteredCommands)
	{
		if (Obj)
		{
			CM.UnregisterConsoleObject(Obj);
		}
	}
	RegisteredCommands.Reset();
}

void UOutpostQualitySubsystem::ApplyCVarChecked(const FString& Name, const FString& Value) const
{
	if (Name.IsEmpty()) { return; }
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(*Name))
	{
		// ECVF_SetByCode overrides ini/scalability defaults while still letting console commands (ECVF_SetByConsole) win in tests.
		Var->Set(*Value, ECVF_SetByCode);
	}
}

void UOutpostQualitySubsystem::ApplyScreenPercentageOnly(int32 NewPercent) const
{
	const int32 Clamped = FMath::Clamp(NewPercent, 50, 100);
	ApplyCVarChecked(TEXT("r.ScreenPercentage"), FString::FromInt(Clamped));
}

FString UOutpostQualitySubsystem::GetHardwareNoticeText(bool bGerman) const
{
	if (!SafetyDecision.bHasNotice)
	{
		return FString();
	}
	return (bGerman && !SafetyDecision.NoticeDe.IsEmpty()) ? SafetyDecision.NoticeDe : SafetyDecision.NoticeEn;
}

FString UOutpostQualitySubsystem::GetTierSummaryText(int32 TierIndex, bool bGerman) const
{
	const FOutpostQualityTierConfig& Tier = OutpostQualityRules::GetTierConfig(Config, TierIndex);
	return (bGerman && !Tier.SummaryDe.IsEmpty()) ? Tier.SummaryDe : Tier.SummaryEn;
}

void UOutpostQualitySubsystem::ApplyQualityTier(int32 TierIndex, bool bResetAutoScale)
{
	const int32 ClampedTier = FMath::Clamp(TierIndex, 0, QualityTierCount - 1);
	ActiveTierIndex = ClampedTier;
	const FOutpostQualityTierConfig& Tier = OutpostQualityRules::GetTierConfig(Config, ClampedTier);

	// 1. Apply Unreal's base scalability tier first (does not overwrite our explicit ECVF_SetByCode CVars below).
	if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
	{
		UserSettings->SetOverallScalabilityLevel(FMath::Clamp(Tier.OverallScalability, 0, 3));
		UserSettings->ApplyNonResolutionSettings();
	}

	// 2. Apply every CVar defined for this tier in quality.json.
	for (const FOutpostQualityCVarEntry& Entry : Tier.CVars)
	{
		ApplyCVarChecked(Entry.Name, Entry.Value);
	}

	// 3. Enforce hardware safety caps so DX11/SM5, no-RT, 6 GB VRAM and integrated GPUs never crash.
	if (SafetyDecision.bForceDisableLumen)
	{
		ApplyCVarChecked(TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("0"));
		ApplyCVarChecked(TEXT("r.ReflectionMethod"), TEXT("0"));
		ApplyCVarChecked(TEXT("r.Lumen.DiffuseIndirect.Allow"), TEXT("0"));
		ApplyCVarChecked(TEXT("r.Lumen.Reflections.Allow"), TEXT("0"));
		ApplyCVarChecked(TEXT("r.Lumen.HardwareRayTracing"), TEXT("0"));
	}
	if (SafetyDecision.bForceDisableVirtualShadows)
	{
		ApplyCVarChecked(TEXT("r.Shadow.Virtual.Enable"), TEXT("0"));
	}
	if (SafetyDecision.bForceDisableHardwareRayTracing || !Tier.AllowHardwareRayTracing)
	{
		ApplyCVarChecked(TEXT("r.Lumen.HardwareRayTracing"), TEXT("0"));
	}

	const int32 SafePool = FMath::Min(FMath::Max(400, Tier.TexturePoolMb), FMath::Max(400, SafetyDecision.SafeTexturePoolMB));
	ApplyCVarChecked(TEXT("r.Streaming.PoolSize"), FString::FromInt(SafePool));

	if (bResetAutoScale)
	{
		AutoScale.ResetForTier(Tier.BaseScreenPercentage, AutoScale.bEnabled);
	}
	ApplyScreenPercentageOnly(AutoScale.CurrentScreenPercentage);

	// 4. Re-apply user overrides (Motion Blur, Brightness, FOV) so scalability presets NEVER clobber Motion Blur!
	if (UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr)
	{
		Settings->ReapplyPostQualityUserOverrides();
	}
}

void UOutpostQualitySubsystem::SetAutoScaleEnabled(bool bEnabled)
{
	const bool bChanged = (AutoScale.bEnabled != bEnabled);
	AutoScale.bEnabled = bEnabled;
	if (!bEnabled)
	{
		const FOutpostQualityTierConfig& Tier = OutpostQualityRules::GetTierConfig(Config, ActiveTierIndex);
		AutoScale.ResetForTier(Tier.BaseScreenPercentage, false);
		ApplyScreenPercentageOnly(AutoScale.CurrentScreenPercentage);
	}
	else if (bChanged)
	{
		AutoScale.OverTargetSeconds = 0.f;
		AutoScale.UnderTargetSeconds = 0.f;
		AutoScale.PendingCombatStep = 0;
	}
}

void UOutpostQualitySubsystem::MarkUserChosenQuality()
{
	bInitialBenchmarkPending = false;
	bInitialBenchmarkDone = true;
}

bool UOutpostQualitySubsystem::StepAutoScale(float DeltaSeconds, float FrameTimeMs, float TargetFrameMs, bool bInCombat, bool bInMenuOrOverlay)
{
	if (AutoScale.Update(DeltaSeconds, FrameTimeMs, TargetFrameMs, bInCombat, bInMenuOrOverlay, Config.AutoScale))
	{
		ApplyScreenPercentageOnly(AutoScale.CurrentScreenPercentage);
		return true;
	}
	return false;
}

int32 UOutpostQualitySubsystem::RunFirstLaunchBenchmarkNow(bool bForceRerun)
{
	UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr;
	// Finding #12: Never overwrite an existing player-chosen or previously saved quality tier unless explicitly forced!
	if (!bForceRerun)
	{
		const bool bHasPriorUserChoice = Settings && (Settings->WasLoadedFromDisk()
			|| Settings->GetData().bHasUserChosenQuality
			|| Settings->GetData().bHasRunHardwareBenchmark);
		if (bInitialBenchmarkDone || bHasPriorUserChoice)
		{
			bInitialBenchmarkPending = false;
			bInitialBenchmarkDone = true;
			return ActiveTierIndex;
		}
	}
	bInitialBenchmarkPending = false;
	bInitialBenchmarkDone = true;

	float CpuScore = 0.f;
	float GpuScore = 0.f;
	const double StartSec = FPlatformTime::Seconds();

	if (!IsRunningCommandlet() && GDynamicRHI != nullptr && HardwareProfile.RhiName != TEXT("NullRHI"))
	{
		if (UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings())
		{
			// WorkScale 5 keeps the built-in UE 5.9 hardware benchmark well under 2 seconds (hard budget <= 5 s).
			const int32 WorkScale = FMath::Clamp(Config.Benchmark.WorkScale, 2, 10);
			UserSettings->RunHardwareBenchmark(WorkScale, 1.0f, 1.0f);
			CpuScore = UserSettings->GetLastCPUBenchmarkResult();
			GpuScore = UserSettings->GetLastGPUBenchmarkResult();
		}
	}

	const double ElapsedSec = FPlatformTime::Seconds() - StartSec;
	const int32 ChosenTier = OutpostQualityRules::SelectTierFromBenchmark(CpuScore, GpuScore, HardwareProfile, Config);
	UE_LOG(LogTemp, Display, TEXT("outpost quality: first-launch benchmark finished in %.2fs (CPU=%.1f, GPU=%.1f -> tier %d, cap=%d)"),
		ElapsedSec, CpuScore, GpuScore, ChosenTier, SafetyDecision.MaxSafeTier);

	if (Settings)
	{
		Settings->ApplyBenchmarkChosenQuality(ChosenTier);
	}
	else
	{
		ApplyQualityTier(ChosenTier, true);
	}
	return ChosenTier;
}

bool UOutpostQualitySubsystem::IsPerfOverlayVisible() const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return bPerfOverlayEnabled;
#endif
}

void UOutpostQualitySubsystem::SetPerfOverlayVisible(bool bVisible)
{
#if !UE_BUILD_SHIPPING
	bPerfOverlayEnabled = bVisible;
#else
	(void)bVisible;
#endif
}

bool UOutpostQualitySubsystem::DetectPlayerInCombat(UWorld* World) const
{
	if (!World || !World->IsGameWorld())
	{
		return false;
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	const AOutpostCharacter* Player = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || !Player->IsAlive())
	{
		return false;
	}
	if (Player->GetHurtAge() >= 0.f && Player->GetHurtAge() < 6.0f)
	{
		return true;
	}
	const FVector PlayerLoc = Player->GetActorLocation();
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		const AOutpostEnemy* Enemy = *It;
		if (Enemy && Enemy->IsAlive() && Enemy->IsAwake() && FVector::DistSquared(PlayerLoc, Enemy->GetActorLocation()) <= FMath::Square(3500.f))
		{
			return true;
		}
	}
	return false;
}

FString UOutpostQualitySubsystem::DetectCurrentLocationKey(UWorld* World) const
{
	if (!CliPerfLocationOverride.IsEmpty())
	{
		return CliPerfLocationOverride;
	}
	if (!World || !World->IsGameWorld())
	{
		return TEXT("Menu");
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	if (const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr)
	{
		const FOutpostHudSnapshot& Snap = Hud->GetSnapshot();
		if (!Snap.bUsingGraybox)
		{
			return TEXT("Range");
		}
		const FName Zone = OutpostQuestUiRules::ResolveRegionZoneKey(Snap.ActiveMapLayer, Snap.PlayerWorldXYCm);
		return Zone.IsNone() ? TEXT("PostRelief") : Zone.ToString();
	}
	return TEXT("World");
}

int32 UOutpostQualitySubsystem::CountLivingEnemies(UWorld* World) const
{
	if (!World || !World->IsGameWorld())
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		if (const AOutpostEnemy* Enemy = *It; Enemy && Enemy->IsAlive())
		{
			++Count;
		}
	}
	return Count;
}

void UOutpostQualitySubsystem::SamplePerformanceFrame(UWorld* World, float DeltaTime)
{
	const float FrameMs = FMath::Clamp(DeltaTime * 1000.f, 0.1f, 500.f);
	const float GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	const float RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	const float GpuMs = (GDynamicRHI != nullptr) ? FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)) : 0.f;
	PerfTracker.AddSample(FrameMs, GameMs, RenderMs, GpuMs);

	if (bPerfAutoRecordByLocation)
	{
		const FString CurrentLoc = DetectCurrentLocationKey(World);
		if (!LastRecordedLocationKey.IsEmpty() && LastRecordedLocationKey != CurrentLoc && PerfTracker.GetSampleCount() >= 30)
		{
			DumpPerfForCurrentLocation(LastRecordedLocationKey);
			PerfTracker.Reset();
		}
		LastRecordedLocationKey = CurrentLoc;
		PerfRecordElapsedSec += DeltaTime;
		if (PerfRecordElapsedSec >= 10.f && PerfTracker.GetSampleCount() >= 30)
		{
			PerfRecordElapsedSec = 0.f;
			DumpPerfForCurrentLocation(CurrentLoc);
		}
	}
}

FOutpostPerfSummary UOutpostQualitySubsystem::GetCurrentPerfSummary() const
{
	UWorld* World = GetTickableGameObjectWorld();
	const FPlatformMemoryStats MemStats = FPlatformMemory::GetStats();
	const int64 ProcessMB = static_cast<int64>(MemStats.UsedPhysical / (1024ull * 1024ull));

	int64 VramUsedMB = 0;
	int64 VramBudgetMB = HardwareProfile.DedicatedVideoMemoryMB;
	if (GDynamicRHI != nullptr)
	{
		FTextureMemoryStats TexStats;
		RHIGetTextureMemoryStats(TexStats);
		VramUsedMB = static_cast<int64>((TexStats.StreamingMemorySize + TexStats.NonStreamingMemorySize) / (1024ull * 1024ull));
		if (TexStats.TexturePoolSize > 0)
		{
			VramBudgetMB = TexStats.TexturePoolSize / (1024ll * 1024ll);
		}
	}

	const FOutpostQualityTierConfig& Tier = OutpostQualityRules::GetTierConfig(Config, ActiveTierIndex);
	return PerfTracker.ComputeSummary(
		DetectCurrentLocationKey(World),
		ActiveTierIndex,
		Tier.NameEn,
		AutoScale.CurrentScreenPercentage,
		IsAutoScaleReduced(),
		ProcessMB,
		VramUsedMB,
		VramBudgetMB,
		CountLivingEnemies(World),
		HardwareProfile.RhiName,
		HardwareProfile.AdapterName);
}

bool UOutpostQualitySubsystem::DumpPerfForCurrentLocation(const FString& OverrideLocation, FString* OutJsonPath)
{
	FOutpostPerfSummary Summary = GetCurrentPerfSummary();
	if (!OverrideLocation.IsEmpty())
	{
		Summary.LocationKey = OverrideLocation;
	}
	const FString OutputDir = FPaths::ProjectSavedDir() / TEXT("Perf");
	FString Err;
	const bool bOk = OutpostQualityRules::ExportPerfSummaryToDir(Summary, OutputDir, &LastPerfDumpPath, &Err);
	if (!bOk)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost perf: %s"), *Err);
	}
	else if (OutJsonPath)
	{
		*OutJsonPath = LastPerfDumpPath;
	}
	return bOk;
}

void UOutpostQualitySubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	// Run first-launch hardware benchmark once the viewport exists (menu is already visible, never a black screen).
	if (bInitialBenchmarkPending && World->GetGameViewport() != nullptr)
	{
		RunFirstLaunchBenchmarkNow(false);
		return;
	}

	SamplePerformanceFrame(World, DeltaTime);

	// Automatic resolution self-protection (20 s over target -> step down smoothly; never jump mid-combat).
	const UOutpostSettings* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSettings>() : nullptr;
	const int32 FpsLimit = Settings ? Settings->GetData().FrameRateLimit : 60;
	const float TargetMs = OutpostQualityRules::ComputeTargetFrameMs(FpsLimit, Config.AutoScale.DefaultTargetFrameMs);

	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	const bool bInMenu = Menu && (Menu->IsMenuOpen() || Menu->GetTopUiLayer() != EOutpostUiLayer::None);
	const bool bInCombat = !bInMenu && DetectPlayerInCombat(World);

	if (AutoScale.Update(DeltaTime, DeltaTime * 1000.f, TargetMs, bInCombat, bInMenu, Config.AutoScale))
	{
		ApplyScreenPercentageOnly(AutoScale.CurrentScreenPercentage);
		UE_LOG(LogTemp, Display, TEXT("outpost quality: auto-scale adjusted r.ScreenPercentage -> %d%% (base %d%%)"),
			AutoScale.CurrentScreenPercentage, AutoScale.BaseScreenPercentage);
	}
}
