#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostEvents.generated.h"

class AOutpostScene;
class USceneComponent;
class UStaticMeshComponent;

/** Replicated start timestamps (shared server world time) for all W2 scripted world motions. */
USTRUCT()
struct FOutpostWorldEventsState
{
	GENERATED_BODY()

	/** < 0 means not triggered yet; >= 0 is GetServerWorldTimeSeconds() at trigger time. */
	UPROPERTY() double HatchOpenStartTime = -1.0;
	UPROPERTY() double RaeumerPushStartTime = -1.0;
	UPROPERTY() double ClockStartTime = -1.0;
	UPROPERTY() double BellRingStartTime = -1.0;
	UPROPERTY() uint8 BellRingStrikes = 0;
	UPROPERTY() uint32 BellRingSeq = 0;
	UPROPERTY() double FloorBreakStartTime = -1.0;
};

struct FOutpostHatchKey
{
	float Seconds = 0.f;
	FVector PosCm = FVector::ZeroVector;
	float RollDeg = 0.f;
};

struct FOutpostLandingEffectAnchor
{
	FName Type = NAME_None; // steam | soot
	FVector PosCm = FVector::ZeroVector;
	float YawDeg = 0.f;
	bool bPersistent = false;
};

struct FOutpostRaeumerTrackConfig
{
	float RearXCm = -381.f;
	float FrontXCm = 171.f;
	float CenterZCm = 106.4f;
	float RadiusCm = 92.4f;
	float LoopCm = 1684.5663f;
	int32 LinksPerSide = 44;
};

struct FOutpostRaeumerLiftConfig
{
	float PivotXCm = 12.f;
	float PivotZCm = 130.f;
	float ArmLengthCm = 371.f;
	float MaxRad = 0.208f;
};

struct FOutpostRaeumerPaperConfig
{
	float AmplitudeRad = 0.082f;
	float BiasRad = 0.085f;
	float PeriodSeconds = 0.9166667f;
};

struct FOutpostClockConfig
{
	float MinuteDegPerSec = 0.1f;
	float HourDegPerSec = 0.0083333333f;
	float ClapperAmplitudeDeg = 24.f;
	float ClapperCycleSeconds = 1.68f;
};

struct FOutpostCollapseConfig
{
	TArray<FName> HideZones;
	TArray<FName> ShowSwitches;
	TArray<FName> DisableCollisionZones;
};

/** Pure, deterministic math and JSON parsers for all W2 scripted world events. */
namespace OutpostEventRules
{
	inline constexpr float RaeumerPushDurationSeconds = 5.0f;
	inline constexpr float FloorDebrisFallSeconds = 1.8f;

	/** Interpolates the 39 hatch.keys frames. bOutCollisionActive becomes true only at final rest pose. */
	void EvaluateHatchPose(
		const TArray<FOutpostHatchKey>& Keys,
		bool bTriggered,
		double ElapsedSeconds,
		FVector& OutPosCm,
		float& OutRollDeg,
		bool& bOutCollisionActive);

	/** Evaluates normalized push progress [0..1] and world offset along PushCm. */
	float EvaluateRaeumerPushProgress(bool bTriggered, double ElapsedSeconds, float DurationSeconds = RaeumerPushDurationSeconds);

	/** Computes local X, Z and Unreal Pitch (degrees) of one track link along the crawler loop per raeumer.md. */
	void EvaluateTrackLinkPose(
		const FOutpostRaeumerTrackConfig& Track,
		float StartDistanceCm,
		float TravelDistanceCm,
		float& OutLocalXCm,
		float& OutLocalZCm,
		float& OutUnrealPitchDeg);

	/** Computes hydraulic arm pitch (+deg) and upright blade local origin (X, Z) from lift angle in radians. */
	void EvaluateRaeumerLiftPose(
		const FOutpostRaeumerLiftConfig& Lift,
		float LiftRad,
		float& OutArmPitchDeg,
		float& OutBladeLocalXCm,
		float& OutBladeLocalZCm);

	/** Computes prayer-strip pendulum pitch (-deg) from shared server time and per-strip phaseRad. */
	float EvaluatePrayerStripPitchDeg(const FOutpostRaeumerPaperConfig& Paper, double ServerTimeSeconds, float PhaseRad);

	/** Computes bell clapper swing angle in degrees for 1..3 strikes (returns 0 once ringing finishes). */
	float EvaluateClapperAngleDeg(double ElapsedSeconds, int32 Strikes, float AmplitudeDeg, float CycleSeconds);

	/** Computes clock hand delta rotation around local Z in degrees since clock start (04:10 base). */
	float EvaluateClockHandDeltaDeg(bool bStarted, double ElapsedSeconds, float RateDegPerSec);

	/** Evaluates visual falling debris vertical drop offset and visibility during floor collapse (client-only cosmetic). */
	bool EvaluateCosmeticDebris(double ElapsedSeconds, int32 PieceIndex, FVector& OutRelativeOffsetCm, FRotator& OutRotation);

	/** Swept hazard box for the bulldozer + pushed A1 trunk at PushOffsetCm. */
	FBox ComputeRaeumerHazardBox(const FVector& MarkerPosCm, const FVector& PushOffsetCm);

	/** Safety exclusion box around the hatch final rest pose where collision turns on. */
	FBox ComputeHatchRestHazardBox(const FVector& HatchRestPosCm);

	/** Parses hatch keys, landing effects, and a1PushCm from Content/Data/World/landing/szene.json. */
	bool ParseLandingEventData(
		const FString& LandingJsonPath,
		TArray<FOutpostHatchKey>& OutHatchKeys,
		TArray<FOutpostLandingEffectAnchor>& OutEffects,
		FVector& OutA1PushCm,
		FString* OutError = nullptr);

	/** Parses track, lift and paper configs from Content/Data/World/raeumer/raeumer.json. */
	bool ParseRaeumerEventData(
		const FString& RaeumerJsonPath,
		FOutpostRaeumerTrackConfig& OutTrack,
		FOutpostRaeumerLiftConfig& OutLift,
		FOutpostRaeumerPaperConfig& OutPaper,
		FString* OutError = nullptr);

	/** Parses clock rates and clapper parameters from Content/Data/World/bastion/szene.json. */
	bool ParseClockEventData(
		const FString& BastionJsonPath,
		FOutpostClockConfig& OutClock,
		FString* OutError = nullptr);

	/** Parses collapse zones/switches from Content/Data/World/descent/szene.json. */
	bool ParseCollapseEventData(
		const FString& DescentJsonPath,
		FOutpostCollapseConfig& OutCollapse,
		FString* OutError = nullptr);
}

/**
 * Drives the W2 scripted world motions deterministically from replicated shared server timestamps:
 * luke_oeffnen, raeumer_schieben, uhr_starten, glocke_schlagen, boden_brechen.
 * Every client computes motion locally; late joiners immediately see the final state.
 */
UCLASS(NotBlueprintable)
class AOutpostEvents : public AActor
{
	GENERATED_BODY()

public:
	AOutpostEvents();

	virtual void Tick(float DeltaSeconds) override;

	/** Initializes JSON event definitions and binds to the active AOutpostScene. */
	void InitializeEvents(AOutpostScene* InScene);

	/** Re-applies the latest replicated FOutpostWorldEventsState (called on trigger and OnRep). */
	void SyncFromReplicatedState(const FOutpostWorldEventsState& State);

	/** Deterministic test helper: evaluates all events at an explicit shared server timestamp. */
	void EvaluateAtServerTimeForTests(double OverrideServerTime);

	/** Public server trigger API matching einbau.md / W2 naming. */
	static bool luke_oeffnen(UWorld* World);
	static bool raeumer_schieben(UWorld* World);
	static bool uhr_starten(UWorld* World);
	static bool glocke_schlagen(UWorld* World, int32 Strikes = 1);
	static bool boden_brechen(UWorld* World);

	static AOutpostEvents* FindEvents(UWorld* World);

	const TArray<FOutpostHatchKey>& GetHatchKeys() const { return HatchKeys; }
	const TArray<FOutpostLandingEffectAnchor>& GetLandingEffects() const { return LandingEffects; }
	const FVector& GetA1PushCm() const { return A1PushCm; }
	bool IsHatchAtRestCollision() const { return bHatchCollisionEnabled; }
	bool IsRaeumerPausedForSafety() const { return bRaeumerPausedForSafety; }
	float GetRaeumerAppliedProgress() const { return RaeumerAppliedProgress; }
	bool IsFloorCollapsed() const { return bFloorCollapseApplied; }
	int32 GetEffectAnchorCount() const { return EffectAnchorComponents.Num(); }

private:
	bool IsAuthoritativeServer() const;
	double GetSharedServerTime() const;
	void BuildEffectAnchors();
	void SpawnCosmeticDebris();
	void UpdateHatch(double ServerTime);
	void UpdateRaeumer(double ServerTime);
	void UpdateClockAndBell(double ServerTime);
	void UpdateFloorCollapse(double ServerTime);
	bool PushCharactersClearOfRaeumer(const FVector& PushOffsetCm);
	bool PushCharactersClearOfHatch(const FVector& HatchRestPosCm, const UStaticMeshComponent* HatchComp);

	TWeakObjectPtr<AOutpostScene> SceneRef;
	FOutpostWorldEventsState ReplicatedState;

	TArray<FOutpostHatchKey> HatchKeys;
	TArray<FOutpostLandingEffectAnchor> LandingEffects;
	FVector A1PushCm = FVector(-350.f, 0.f, 0.f);

	FOutpostRaeumerTrackConfig TrackCfg;
	FOutpostRaeumerLiftConfig LiftCfg;
	FOutpostRaeumerPaperConfig PaperCfg;
	FOutpostClockConfig ClockCfg;
	FOutpostCollapseConfig CollapseCfg;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> EffectAnchorComponents;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CosmeticDebrisComponents;

	bool bInitialized = false;
	bool bHatchCollisionEnabled = false;
	bool bRaeumerFinalPushCleared = false;
	bool bRaeumerPausedForSafety = false;
	float RaeumerAppliedProgress = 0.f;
	bool bFloorCollapseApplied = false;
	bool bNavRebuiltForCollapse = false;
};
