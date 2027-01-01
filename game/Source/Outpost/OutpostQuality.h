#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostQuality.generated.h"

USTRUCT()
struct FOutpostQualityCVarEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FString Value;
};

USTRUCT()
struct FOutpostQualityBenchmarkConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 WorkScale = 5;
	UPROPERTY() float MaxDurationSeconds = 5.0f;
	/** [0]=Medium min, [1]=High min, [2]=VeryHigh min */
	UPROPERTY() TArray<float> GpuThresholds = { 35.f, 85.f, 165.f };
	UPROPERTY() TArray<float> CpuThresholds = { 45.f, 95.f, 165.f };
	UPROPERTY() int32 IntegratedMaxTier = 0;
	UPROPERTY() int32 Vram6GbMaxTier = 1;
	UPROPERTY() int32 Vram8GbMaxTier = 2;
	UPROPERTY() int32 PoolMbIntegrated = 750;
	UPROPERTY() int32 PoolMb6Gb = 1400;
	UPROPERTY() int32 PoolMb8Gb = 2200;
	UPROPERTY() int32 PoolMbHigh = 3200;
};

USTRUCT()
struct FOutpostQualityAutoScaleConfig
{
	GENERATED_BODY()

	UPROPERTY() bool EnabledByDefault = true;
	UPROPERTY() float DefaultTargetFrameMs = 16.67f;
	UPROPERTY() float OverTargetRatio = 1.20f;
	UPROPERTY() float SustainOverSeconds = 20.0f;
	UPROPERTY() float RecoverRatio = 0.80f;
	UPROPERTY() float SustainRecoverSeconds = 15.0f;
	UPROPERTY() int32 StepPercent = 5;
	UPROPERTY() int32 MinScreenPercentage = 55;
	UPROPERTY() int32 MaxScreenPercentage = 100;
	UPROPERTY() float CooldownSeconds = 8.0f;
};

USTRUCT()
struct FOutpostQualityHardwareNoticesConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Dx11FallbackEn = TEXT("DirectX 12 / Shader Model 6 unavailable — compatible graphics mode active (Lumen disabled).");
	UPROPERTY() FString Dx11FallbackDe = TEXT("DirectX 12 / Shader Model 6 nicht verfügbar — kompatibler Grafikmodus aktiv (Lumen aus).");
	UPROPERTY() FString NoRayTracingEn = TEXT("Hardware ray tracing unavailable — using software lighting for stability.");
	UPROPERTY() FString NoRayTracingDe = TEXT("Hardware-Raytracing nicht verfügbar — Software-Beleuchtung für Stabilität aktiv.");
	UPROPERTY() FString LowVramEn = TEXT("Limited video memory detected — texture pool and detail tier capped to prevent crashes.");
	UPROPERTY() FString LowVramDe = TEXT("Begrenzter Grafikspeicher erkannt — Texturpool und Detailstufe sicher begrenzt.");
	UPROPERTY() FString IntegratedGpuEn = TEXT("Integrated graphics detected — Low preset and safe memory limits applied.");
	UPROPERTY() FString IntegratedGpuDe = TEXT("Integrierte Grafik erkannt — Stufe Niedrig und sichere Speichergrenzen aktiv.");
};

USTRUCT()
struct FOutpostQualityTierConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Index = 0;
	UPROPERTY() FString Id;
	UPROPERTY() FString NameEn;
	UPROPERTY() FString NameDe;
	UPROPERTY() FString SummaryEn;
	UPROPERTY() FString SummaryDe;
	UPROPERTY() int32 OverallScalability = 0;
	UPROPERTY() bool UsesLumen = false;
	UPROPERTY() bool UsesVirtualShadows = false;
	UPROPERTY() bool AllowHardwareRayTracing = false;
	UPROPERTY() int32 BaseScreenPercentage = 75;
	UPROPERTY() int32 TexturePoolMb = 1400;
	UPROPERTY() TArray<FOutpostQualityCVarEntry> CVars;
};

USTRUCT()
struct FOutpostQualityConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() FOutpostQualityBenchmarkConfig Benchmark;
	UPROPERTY() FOutpostQualityAutoScaleConfig AutoScale;
	UPROPERTY() FOutpostQualityHardwareNoticesConfig HardwareNotices;
	UPROPERTY() TArray<FOutpostQualityTierConfig> Tiers;
};

/** Hardware capabilities snapshot probed from Unreal Engine 5.9 RHI globals. */
struct FOutpostHardwareProfile
{
	FString AdapterName;
	FString RhiName;
	bool bIsD3D11 = false;
	bool bSupportsSM6 = true;
	bool bFailedAdvancedRhi = false;
	bool bSupportsRayTracing = false;
	bool bIsIntegratedGpu = false;
	int64 DedicatedVideoMemoryMB = 0;
	int64 TotalSystemRamMB = 0;
};

/** Safety clamps and user-facing notice derived from FOutpostHardwareProfile. */
struct FOutpostHardwareSafetyDecision
{
	int32 MaxSafeTier = 3;
	bool bForceDisableLumen = false;
	bool bForceDisableVirtualShadows = false;
	bool bForceDisableHardwareRayTracing = true;
	int32 SafeTexturePoolMB = 2200;
	bool bHasNotice = false;
	FString NoticeEn;
	FString NoticeDe;
};

/** Pure state machine for smooth, combat-safe automatic resolution scaling (self-protection). */
struct FOutpostAutoScaleController
{
	bool bEnabled = true;
	int32 BaseScreenPercentage = 85;
	int32 CurrentScreenPercentage = 85;
	float OverTargetSeconds = 0.f;
	float UnderTargetSeconds = 0.f;
	float CooldownRemaining = 0.f;
	/** Deferred step (+1 or -1) queued while the player is in combat so resolution never jumps mid-fight. */
	int32 PendingCombatStep = 0;

	void ResetForTier(int32 InBaseScreenPercentage, bool bInEnabled);

	/**
	 * Advances the protection controller by DeltaSeconds.
	 * Returns true ONLY when CurrentScreenPercentage actually changed and should be applied to r.ScreenPercentage.
	 */
	bool Update(
		float DeltaSeconds,
		float FrameTimeMs,
		float TargetFrameMs,
		bool bInCombat,
		bool bInMenuOrOverlay,
		const FOutpostQualityAutoScaleConfig& Config);
};

/** One per-frame performance sample for the non-Shipping HUD readout and per-location export. */
struct FOutpostPerfSample
{
	float FrameMs = 0.f;
	float GameMs = 0.f;
	float RenderMs = 0.f;
	float GpuMs = 0.f;
};

/** Aggregated performance snapshot displayed on the HUD (non-Shipping) and exported per location. */
struct FOutpostPerfSummary
{
	FString LocationKey = TEXT("Unknown");
	int32 QualityTier = 2;
	FString TierName = TEXT("High");
	int32 ScreenPercentage = 85;
	bool bAutoScaleActive = false;
	int32 SampleCount = 0;
	float AvgFrameMs = 0.f;
	float P99FrameMs = 0.f;
	float AvgFps = 0.f;
	float OnePercentLowFps = 0.f;
	float AvgGameMs = 0.f;
	float AvgRenderMs = 0.f;
	float AvgGpuMs = 0.f;
	float GameSharePct = 0.f;
	float RenderSharePct = 0.f;
	float GpuSharePct = 0.f;
	int64 ProcessMemoryMB = 0;
	int64 VramUsedMB = 0;
	int64 VramBudgetMB = 0;
	int32 EnemyCount = 0;
	FString RhiName;
	FString AdapterName;
};

/** Rolling buffer & percentile calculator for FOutpostPerfSample. */
struct FOutpostPerfMetricsTracker
{
	static constexpr int32 MaxWindowSamples = 600;

	TArray<FOutpostPerfSample> Samples;
	int32 WriteIndex = 0;
	bool bWrapped = false;

	void Reset();
	void AddSample(float FrameMs, float GameMs, float RenderMs, float GpuMs);
	int32 GetSampleCount() const { return bWrapped ? MaxWindowSamples : Samples.Num(); }

	FOutpostPerfSummary ComputeSummary(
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
		const FString& AdapterName) const;
};

/** Pure, unit-testable quality, hardware-safety, auto-scale and perf-export rules. */
namespace OutpostQualityRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostQualityConfig& OutConfig, FString* OutError = nullptr);
	FOutpostQualityConfig BuildFallbackConfig();
	const FOutpostQualityTierConfig& GetTierConfig(const FOutpostQualityConfig& Config, int32 TierIndex);

	FOutpostHardwareSafetyDecision EvaluateHardwareSafety(
		const FOutpostHardwareProfile& Profile,
		const FOutpostQualityConfig& Config);

	/** Conservatively maps CPU & GPU benchmark scores to a tier 0..3 (picks lower of CPU/GPU, clamped by hardware safety). */
	int32 SelectTierFromBenchmark(
		float CpuScore,
		float GpuScore,
		const FOutpostHardwareProfile& Profile,
		const FOutpostQualityConfig& Config);

	/** Computes target frame time in ms from the player's FPS limit setting (e.g. 30 -> 33.33 ms, 60+ -> default 16.67 ms). */
	float ComputeTargetFrameMs(int32 FrameRateLimit, float DefaultTargetFrameMs);

	/** Writes both JSON summary and CSV line for one location to OutputDir (creates dir if needed). */
	bool ExportPerfSummaryToDir(
		const FOutpostPerfSummary& Summary,
		const FString& OutputDir,
		FString* OutJsonPath = nullptr,
		FString* OutError = nullptr);
}

/**
 * Manages the four data-driven graphics tiers (quality.json), first-launch hardware benchmark (<= 5 s),
 * hardware safety guards (DX11/SM5 fallback, no-RT, 6 GB VRAM, integrated GPU), combat-safe automatic
 * resolution scaling, and non-Shipping performance telemetry & per-location file dumps.
 */
UCLASS()
class UOutpostQualitySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostQualitySubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	const FOutpostQualityConfig& GetConfig() const { return Config; }
	const FOutpostHardwareProfile& GetHardwareProfile() const { return HardwareProfile; }
	const FOutpostHardwareSafetyDecision& GetHardwareSafety() const { return SafetyDecision; }

	int32 GetActiveTierIndex() const { return ActiveTierIndex; }
	int32 GetEffectiveScreenPercentage() const { return AutoScale.CurrentScreenPercentage; }
	bool IsAutoScaleReduced() const { return AutoScale.bEnabled && AutoScale.CurrentScreenPercentage < AutoScale.BaseScreenPercentage; }

	/** Returns localized hardware fallback/safety notice if applicable, otherwise empty string. */
	FString GetHardwareNoticeText(bool bGerman) const;

	/** Returns localized 1-line summary of what a quality tier visibly changes. */
	FString GetTierSummaryText(int32 TierIndex, bool bGerman) const;

	/** Applies one of the four quality tiers (0..3) from quality.json, respecting hardware safety and user overrides. */
	void ApplyQualityTier(int32 TierIndex, bool bResetAutoScale = true);

	/** Updates whether automatic resolution protection is enabled (called by UOutpostSettings). */
	void SetAutoScaleEnabled(bool bEnabled);

	/** Cancels any pending first-launch benchmark because the player explicitly selected a quality tier (finding #12). */
	void MarkUserChosenQuality();

	/** Steps dynamic resolution self-protection with explicit frame metrics (used by runtime Tick and automated tests). */
	bool StepAutoScale(float DeltaSeconds, float FrameTimeMs, float TargetFrameMs, bool bInCombat, bool bInMenuOrOverlay);

	/** Runs the <= 5 s hardware benchmark and applies the conservative tier immediately. */
	int32 RunFirstLaunchBenchmarkNow(bool bForceRerun = false);

	/** Non-Shipping performance readout & per-location dump (always false/no-op in Shipping). */
	bool IsPerfOverlayVisible() const;
	void SetPerfOverlayVisible(bool bVisible);
	FOutpostPerfSummary GetCurrentPerfSummary() const;
	bool DumpPerfForCurrentLocation(const FString& OverrideLocation = FString(), FString* OutJsonPath = nullptr);

private:
	void ProbeHardwareProfile();
	void ParseCommandLineOverrides();
	void RegisterConsoleCommands();
	void UnregisterConsoleCommands();
	void ApplyCVarChecked(const FString& Name, const FString& Value) const;
	void ApplyScreenPercentageOnly(int32 NewPercent) const;
	void SamplePerformanceFrame(UWorld* World, float DeltaTime);
	bool DetectPlayerInCombat(UWorld* World) const;
	FString DetectCurrentLocationKey(UWorld* World) const;
	int32 CountLivingEnemies(UWorld* World) const;

	FOutpostQualityConfig Config;
	FOutpostHardwareProfile HardwareProfile;
	FOutpostHardwareSafetyDecision SafetyDecision;
	FOutpostAutoScaleController AutoScale;
	FOutpostPerfMetricsTracker PerfTracker;

	int32 ActiveTierIndex = 2;
	bool bInitialBenchmarkPending = false;
	bool bInitialBenchmarkDone = false;
	bool bCliDisableAutoBench = false;
	bool bCliDisableAutoScale = false;
	int32 CliForcedQualityTier = INDEX_NONE;

	bool bPerfOverlayEnabled = false;
	bool bPerfAutoRecordByLocation = false;
	FString CliPerfLocationOverride;
	FString LastRecordedLocationKey;
	FString LastPerfDumpPath;
	float PerfRecordElapsedSec = 0.f;

	TArray<IConsoleObject*> RegisteredCommands;
};
