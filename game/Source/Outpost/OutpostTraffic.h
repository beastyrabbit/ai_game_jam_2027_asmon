/*
 * ============================================================================
 * OutpostTraffic — Einspurige Militaerstrasse & fahrender Truck (Auftrag S1)
 * ============================================================================
 * Liest beide gelieferten Produktiv-Formate direkt (mit identischem Fallback in
 * game/Content/Data/traffic.json, falls core_install.py / plant_install.py noch
 * nicht gelaufen sind):
 *
 * 1. Fahrspur (3D-Pflanzen, jam/pflanzen c6d927a):
 *    Primaer: Content/Data/Plants/Zufahrt.json -> route (alternativ "roadFile"
 *    oder eingebetteter "route"-Block in traffic.json).
 *    - route.samples: 293 Punkte { cm:[x,y,z], yaw, pitch, gear (+1/-1), holdS }
 *      (Ursprung des Fahrzeugs, Nordtor -> Landedeck -> 5-Zuege-Wende -> Nordtor)
 *    - route.stops: [{ index, seconds }], route.widthCm (400), route.truckCm ([905,304,361])
 *    - route.turn: { cm, radiusCm: 740, steeringDeg }, route.spawnIntervalS: 240
 *    - route.previewOnlyIndices: [77..83] + zugehoerige 2 Lichter (ownerIndex in previewOnlyIndices)
 *      werden bei echtem Verkehr weggelassen (OutpostTrafficRules::ShouldSkipPreview*).
 *    - Einspurig: immer hoechstens EIN fahrender Truck gleichzeitig; Abfahrt alle 240 s,
 *      sofern die Strecke frei ist.
 *
 * 2. Fahrzeug (3D-Welt, jam/welt 668e8f3):
 *    Primaer: Content/Data/World/core.json -> outlook.vehicle (alternativ "vehicleFile",
 *    Zufahrt.json -> route.vehicle oder eingebetteter "vehicle"-Block in traffic.json).
 *    - body: "SM_Outlook_Lastwagen", wheel: "SM_Outlook_Rad" (6x), +X vorn, Y Achse
 *    - wheels: [{ cm, radiusCm: 74.3, yaw (180|0), spinSign (-1|+1), steerable }]
 *    - maxSteerDeg: 35, seats.{driver, passenger}, lights (2x role:"head" + 2x role:"tail")
 *    - Rad-Kinematik:
 *        SteerNode: Yaw   = wheel.yaw + (wheel.steerable ? SteerDeg : 0)
 *        SpinNode:  Pitch = (Radweg / wheel.radiusCm) * (180 / PI) * wheel.spinSign
 *        Bei Rueckwaertsfahrt (gear == -1 oder 20-s-Ausweichrueckwaerts) zaehlt der Weg negativ.
 * ============================================================================
 */

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostTraffic.generated.h"

class AOutpostTrafficRelay;
class AOutpostTrafficTruck;
class UBoxComponent;
class UPointLightComponent;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogOutpostTraffic, Log, All);

/** Configurable timing, speed, safety stop and combat rules from traffic.json. */
struct FOutpostTrafficScheduleConfig
{
	/** Single-lane military road (jam/pflanzen c6d927a): strictly 1 truck on the route at a time. */
	int32 MaxConcurrentTrucks = 1;
	double CadenceSeconds = 240.0;
	float GateStopDurationSeconds = 22.f;
	float CruiseSpeedCmPerSec = 520.f;
	float GateApproachSpeedCmPerSec = 220.f;
	float TurnSpeedCmPerSec = 160.f;
	float ReverseSpeedCmPerSec = 150.f;
	float ObstacleStopDistanceCm = 600.f;
	float ObstacleCheckCorridorHalfWidthCm = 220.f;
	double BlockedWaitBeforeReverseSeconds = 20.0;
	float GateCombatCheckRadiusCm = 3500.f;
	float GateCombatHoldOffsetCm = 1800.f;
	float HeadlightShadowMaxDistanceCm = 3200.f;
	FName HornCueId = FName(TEXT("world_bulldozer"));
};

/** One pose sample from Zufahrt.json -> route.samples[] (jam/pflanzen c6d927a). */
struct FOutpostTrafficRouteSampleDef
{
	FVector PosCm = FVector::ZeroVector;
	float YawDeg = 0.f;
	float PitchDeg = 0.f;
	/** +1 = forward relative to truck body, -1 = reverse (e.g. during 5-point turn at landing deck). */
	int32 Gear = 1;
	/** Pause duration in seconds at this sample (e.g. 3 s at gate, 2 s at deck, 1.5 s before gear reversal). */
	float HoldSeconds = 0.f;
};

/** One stop entry from Zufahrt.json -> route.stops[]. */
struct FOutpostTrafficRouteStopDef
{
	int32 SampleIndex = 0;
	float Seconds = 0.f;
};

/** Turnaround metadata from Zufahrt.json -> route.turn. */
struct FOutpostTrafficTurnDef
{
	FVector CenterCm = FVector(-3800.f, -19750.f, 800.f);
	float RadiusCm = 740.f;
	float SteeringDeg = 34.55f;
};

/** Complete single-lane route imported from Content/Data/Plants/Zufahrt.json -> route. */
struct FOutpostTrafficRouteDef
{
	int32 OwnerIndex = INDEX_NONE;
	float WidthCm = 400.f;
	FVector TruckDimensionsCm = FVector(905.f, 304.f, 361.f);
	FName SwitchName = FName(TEXT("convoy"));
	double SpawnIntervalSeconds = 240.0;
	FString Direction = TEXT("gate-deck-gate");
	FOutpostTrafficTurnDef Turn;
	TArray<FOutpostTrafficRouteSampleDef> Samples;
	TArray<FOutpostTrafficRouteStopDef> Stops;
	/** Static preview truck + 6 wheel indices to omit when live truck traffic is active. */
	TArray<int32> PreviewOnlyIndices;
	/** Static preview light indices (lights whose ownerIndex is in PreviewOnlyIndices) to omit. */
	TArray<int32> PreviewOnlyLightIndices;
};

/** One wheel entry matching World/core.json -> outlook.vehicle.wheels[] (jam/welt 668e8f3). */
struct FOutpostTrafficWheelDef
{
	FVector LocalPosCm = FVector::ZeroVector;
	float RadiusCm = 74.3f;
	float MountYawDeg = 0.f;
	float SpinSign = 1.f;
	bool bSteerable = false;
};

/** One seat entry matching World/core.json -> outlook.vehicle.seats.{driver,passenger}. */
struct FOutpostTrafficSeatDef
{
	FVector LocalPosCm = FVector::ZeroVector;
	float YawDeg = 0.f;
	bool bValid = false;
};

/** One vehicle light matching World/core.json -> outlook.vehicle.lights[] (role: "head" or "tail"). */
struct FOutpostTrafficLightDef
{
	FVector LocalPosCm = FVector::ZeroVector;
	FString Kind = TEXT("point");
	FName Role = FName(TEXT("head"));
	FLinearColor ColorLinear = FLinearColor(1.f, 0.45f, 0.12f, 1.f);
	float IntensityCd = 465.f;
	float DiameterCm = 29.f;
	float RangeCm = 1250.f;
	float MaxDrawCm = 7500.f;
};

/**
 * Complete truck definition matching World/core.json -> outlook.vehicle (jam/welt 668e8f3).
 * +X forward, +Y right, Z = 0 at road contact; body SM_Outlook_Lastwagen + 6x SM_Outlook_Rad.
 */
struct FOutpostTrafficVehicleDef
{
	FString BodyMeshName = TEXT("SM_Outlook_Lastwagen");
	FString WheelMeshName = TEXT("SM_Outlook_Rad");
	FString ForwardAxis = TEXT("+X");
	FString AxleAxis = TEXT("Y");
	float MaxSteerDeg = 35.f;
	TArray<FOutpostTrafficWheelDef> Wheels;
	FOutpostTrafficSeatDef DriverSeat;
	FOutpostTrafficSeatDef PassengerSeat;
	TArray<FOutpostTrafficLightDef> Lights;

	// Physical extents matched to SM_Outlook_Lastwagen (truckCm: 905 x 304 x 361)
	float ChassisLengthCm = 905.f;
	float ChassisWidthCm = 304.f;
	float ChassisHeightCm = 361.f;
	float WheelbaseCm = 509.5f;
	FVector CargoBedCenterCm = FVector(-190.f, 0.f, 175.f);
	FVector CargoBedSizeCm = FVector(460.f, 240.f, 24.f);
};

/** Root traffic configuration loaded from traffic.json + Plants/Zufahrt.json + World/core.json. */
struct FOutpostTrafficConfig
{
	int32 Version = 2;
	FString MapKey = TEXT("clemency_post_relief");
	FString ZufahrtFile = TEXT("Data/Plants/Zufahrt.json");
	FString RoadFile;
	FString CoreVehicleFile = TEXT("Data/World/core.json");
	FString VehicleFile;
	FOutpostTrafficScheduleConfig Schedule;
	FOutpostTrafficRouteDef Route;
	FOutpostTrafficVehicleDef Vehicle;
};

/** Precompiled sample-indexed schedule along Zufahrt.json -> route.samples with exact timing, hold windows and signed wheel travel. */
struct FOutpostTrafficCompiledPath
{
	bool bValid = false;
	TArray<FOutpostTrafficRouteSampleDef> Samples;
	/** Cumulative unsigned path length (always increasing, cm). */
	TArray<float> CumulativeDistCm;
	/** Cumulative signed wheel travel (increases when gear > 0, DECREASES when gear < 0 per zufahrt.md). */
	TArray<float> CumulativeSignedTravelCm;
	/** Signed curvature rad/cm per sample (accounting for gear sign for accurate Ackermann steering). */
	TArray<float> CurvatureRadPerCm;
	/** Arrival time at sample i before any holdS dwell at sample i. */
	TArray<double> ArriveTimeAtSample;
	/** Departure time from sample i after holdS dwell at sample i. */
	TArray<double> DepartTimeAtSample;

	float TotalLengthCm = 0.f;
	double TotalTripDurationSeconds = 0.0;
	/** Index where the return leg back toward the North Gate starts (after 5-point turn). */
	int32 ReturnLegStartIndex = 0;
	float ReturnLegStartDistanceCm = 0.f;
	FVector GatePosCm = FVector(-4000.f, -10200.f, 114.3f);
	FVector TurnCenterCm = FVector(-3800.f, -19750.f, 800.f);
};

/**
 * Replicated state for the single scheduled truck on the single-lane military road.
 * Uninterrupted motion is computed purely from ServerNow - ScheduledStartTimeSeconds;
 * the server replicates updates ONLY when a stop, horn, reverse, or gate-combat retreat occurs.
 */
USTRUCT()
struct FOutpostTrafficTruckState
{
	GENERATED_BODY()

	UPROPERTY() int32 TruckId = 0;
	UPROPERTY() int32 SlotIndex = 0;
	UPROPERTY() FName VariantId = NAME_None;
	UPROPERTY() double ScheduledStartTimeSeconds = 0.0;

	/** Accumulated delay from previous obstacle stops so undisturbed schedule math stays exact. */
	UPROPERTY() double AccumulatedDelaySeconds = 0.0;

	/** Currently holding for a player, companion or outpost resident (~6 m ahead in direction of motion). */
	UPROPERTY() bool bStoppedForObstacle = false;
	UPROPERTY() double StopStartedServerTimeSeconds = 0.0;
	UPROPERTY() float StoppedAtDistanceCm = 0.f;

	/** Monotonic horn counter incremented once per obstacle stop episode (clients play horn once). */
	UPROPERTY() int32 HornEventCount = 0;

	/** Slowly backing away along the single lane after >= 20 s blocked (only when clear behind). */
	UPROPERTY() bool bReversingOut = false;
	UPROPERTY() double ReverseStartedServerTimeSeconds = 0.0;
	UPROPERTY() float ReverseStartDistanceCm = 0.f;
	UPROPERTY() double ReversePausedSeconds = 0.0;

	/** Stopped outside gate combat zone while returning to North Gate and backing out cleanly toward the landing deck. */
	UPROPERTY() bool bAbortingForGateCombat = false;
	UPROPERTY() double AbortStartedServerTimeSeconds = 0.0;
	UPROPERTY() float AbortStartDistanceCm = 0.f;
	UPROPERTY() double AbortPausedSeconds = 0.0;
};

/** Replicated server traffic snapshot shared with all clients and late joiners. */
USTRUCT()
struct FOutpostTrafficPlanSnapshot
{
	GENERATED_BODY()

	UPROPERTY() int32 PlanVersion = 1;
	UPROPERTY() FString MapKey = TEXT("clemency_post_relief");
	/** True ONLY in phase "Fertig" (after the Great Wave). */
	UPROPERTY() bool bTrafficUnlocked = false;
	/** True while combat is active at or near the North Gate (blocks new spawns, turns returning truck back outside gate). */
	UPROPERTY() bool bGateCombatActive = false;
	/** Active scheduled truck(s) — strictly <= 1 on the single-lane Zufahrt road. */
	UPROPERTY() TArray<FOutpostTrafficTruckState> ActiveTrucks;
};

/** Deterministic sampled world pose & kinematics for one truck at a given server timestamp. */
struct FOutpostTrafficTruckSample
{
	bool bActive = false;
	bool bFinished = false;
	FVector LocationCm = FVector::ZeroVector;
	FVector ForwardDir = FVector::ForwardVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float PathDistanceCm = 0.f;
	float SpeedCmPerSec = 0.f;
	/** Signed wheel travel distance in cm (increases forward, decreases in reverse gear or reverse retreat). */
	float SignedTravelDistanceCm = 0.f;
	float CurvatureRadPerCm = 0.f;
	float FrontSteerAngleDeg = 0.f;
	/** Active gear sign (+1 forward, -1 reverse). */
	int32 Gear = 1;
	bool bAtHoldStop = false;
	bool bStopped = false;
	bool bIsReversing = false;
	bool bIsGateCombatTurnaround = false;
};

/** Pure, deterministic, unit-testable rules for S1 military road truck traffic. */
namespace OutpostTrafficRules
{
	/** Single-lane Zufahrt (jam/pflanzen c6d927a): strictly 1 active truck at a time. */
	inline constexpr int32 HardMaxConcurrentTrucks = 1;
	inline constexpr int32 HardMaxHeadlightsPerTruck = 2;
	inline constexpr int32 HardMaxTaillightsPerTruck = 2;
	inline constexpr float GateCombatPauseSeconds = 1.5f;
	inline constexpr float MidRouteSpawnPlayerExclusionRadiusCm = 2500.f;

	/** Tag placed on every traffic truck (paired with RescueDroneTag so enemies/bosses strictly ignore it). */
	inline const FName TrafficTruckTag(TEXT("Outpost.TrafficTruck"));

	/** Resolves a world static mesh name (e.g. "SM_Outlook_Lastwagen") to its /Game/World/Meshes/ object path. */
	FString ResolveWorldMeshAssetPath(const FString& MeshNameOrPath);

	/** Verifies that both body and wheel 3D static mesh assets exist and load cleanly (no placeholder fallback). */
	bool HasRequiredVehicleModels(const FOutpostTrafficVehicleDef& Vehicle, FString* OutWarning = nullptr);

	/** Loads traffic.json (+ Plants/Zufahrt.json route + World/core.json outlook.vehicle when present). */
	bool LoadConfigFromFile(const FString& FilePath, FOutpostTrafficConfig& OutConfig, FString* OutWarning = nullptr);

	/** Parses Zufahrt.json -> route directly (samples, stops, width, turn, spawnIntervalS, previewOnlyIndices & lights). */
	bool LoadZufahrtRouteFromFile(
		const FString& FilePath,
		FOutpostTrafficRouteDef& OutRoute,
		FOutpostTrafficVehicleDef* OutOptionalEmbeddedVehicle = nullptr,
		FString* OutWarning = nullptr);

	/** Parses World/core.json -> outlook.vehicle (or outlook/szene.json -> vehicle) directly into OutVehicle. */
	bool LoadVehicleSpecFromFile(const FString& FilePath, FOutpostTrafficVehicleDef& OutVehicle, FString* OutWarning = nullptr);

	/** Helper for OutpostScene / Zufahrt.json loader: returns true for static preview truck/wheel instances to omit once live traffic runs. */
	bool ShouldSkipPreviewInstance(const FOutpostTrafficRouteDef& Route, int32 InstanceIndex);

	/** Helper for OutpostScene / Zufahrt.json loader: returns true for static preview lights (ownerIndex in previewOnlyIndices) to omit. */
	bool ShouldSkipPreviewLightByOwner(const FOutpostTrafficRouteDef& Route, int32 LightOwnerIndex);

	/** Compiles Zufahrt.json route.samples into an exact arc-length, signed-wheel-travel & schedule-time table. */
	bool BuildCompiledPath(
		const FOutpostTrafficRouteDef& Route,
		const FOutpostTrafficScheduleConfig& Schedule,
		FOutpostTrafficCompiledPath& OutPath,
		FString* OutWarning = nullptr);

	/** Deterministic stable truck ID from MapKey and slot index via UTF-8 CRC32 (matches OutpostAmbientDrones pattern). */
	int32 MakeDeterministicTruckId(const FString& MapKey, int32 SlotIndex);

	/** Samples exact position, orientation (yaw/pitch), gear, signed wheel travel & curvature along the compiled samples at DistanceCm. */
	void SamplePathAtDistance(
		const FOutpostTrafficCompiledPath& Path,
		float DistanceCm,
		FVector& OutLocationCm,
		FRotator& OutRotation,
		float& OutSignedTravelCm,
		float& OutCurvatureRadPerCm,
		int32& OutGear);

	/** Evaluates undisturbed scheduled distance, speed & hold state at EffectiveElapsedSec since departure. */
	void EvaluateUndisturbedSchedule(
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		double EffectiveElapsedSeconds,
		float& OutDistanceCm,
		float& OutSpeedCmPerSec,
		bool& bOutAtHoldStop,
		bool& bOutFinished);

	/** Computes exact deterministic truck pose, steering angle and signed wheel travel at ServerNow (identical on all clients). */
	FOutpostTrafficTruckSample EvaluateTruckAtServerTime(
		const FOutpostTrafficTruckState& Truck,
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		const FOutpostTrafficVehicleDef& Vehicle,
		double ServerNow);

	/**
	 * Exact wheel local pitch in degrees per kern-einbau.md & zufahrt.md:
	 * PitchDeg = (SignedWheelTravelCm / RadiusCm) * (180 / PI) * SpinSign.
	 * Reverse motion decrements SignedWheelTravelCm (counts negative).
	 */
	float ComputeWheelPitchDegrees(float SignedWheelTravelCm, float WheelRadiusCm, float SpinSign);

	/** Individual wheel curve arc scale on curvature Kappa (rad/cm) at lateral offset WheelLateralYCm. */
	float ComputeWheelCurveArcScale(float CurvatureRadPerCm, float WheelLateralYCm);

	/** Front-axle Ackermann steering angle in degrees for a wheel at LateralYCm, clamped to [-MaxSteerDeg, +MaxSteerDeg]. */
	float ComputeWheelSteerAngleDegrees(float CurvatureRadPerCm, float WheelbaseCm, float WheelLateralYCm, float MaxSteerDeg);

	/**
	 * Checks whether a character capsule at ActorLocationCm intersects the truck's body volume
	 * with explicit lower and upper Z bounds (never matching actors under an elevated road or high above).
	 */
	bool IsActorInTruckVolume(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& ActorLocationCm,
		float ActorRadiusCm,
		float ActorHalfHeightCm,
		float SafetyMarginCm,
		const FOutpostTrafficVehicleDef& Vehicle,
		bool bIgnoreCargoBedRiders = true);

	/**
	 * Checks whether a character capsule intersects the swept volume of a truck moving from
	 * StartLocationCm/StartRotation to EndLocationCm/EndRotation (with lower and upper Z bounds).
	 */
	bool IsActorInSweptTruckVolume(
		const FVector& StartLocationCm,
		const FRotator& StartRotation,
		const FVector& EndLocationCm,
		const FRotator& EndRotation,
		const FVector& ActorLocationCm,
		float ActorRadiusCm,
		float ActorHalfHeightCm,
		float SafetyMarginCm,
		const FOutpostTrafficVehicleDef& Vehicle,
		bool bIgnoreCargoBedRiders = true);

	/**
	 * True when a player is near a candidate mid-route spawn pose (preventing trucks from materializing
	 * mid-route beside players while respecting lower and upper Z bounds).
	 */
	bool IsActorNearMidRouteSpawn(
		const FVector& SpawnLocationCm,
		const FRotator& SpawnRotation,
		const FVector& ActorLocationCm,
		float ActorHalfHeightCm,
		float ExclusionRadiusCm,
		const FOutpostTrafficVehicleDef& Vehicle);

	/**
	 * Checks whether an actor at ActorPosCm blocks the truck's travel corridor OR overlaps its side flank.
	 * Enforces explicit lower and upper Z bounds and ignores actors standing safely on top of the cargo bed.
	 */
	bool IsActorInObstacleCorridor(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& ActorLocationCm,
		bool bCheckBehind,
		float StopDistanceCm,
		float CorridorHalfWidthCm,
		float ChassisHalfLengthCm,
		const FOutpostTrafficVehicleDef& Vehicle,
		float ActorRadiusCm = 36.f,
		float ActorHalfHeightCm = 92.f);

	/** True when PointWorldCm is standing on the truck's cargo bed footprint (safe ride-along / never counted as bumper block). */
	bool IsPointOnCargoBed(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& PointWorldCm,
		const FOutpostTrafficVehicleDef& Vehicle);

	/** True when a truck's headlights should cast shadows (disabled in the distance and on Low/Medium quality). */
	bool ShouldCastHeadlightShadows(float DistanceToViewerCm, float ShadowMaxDistanceCm, int32 QualityTierIndex);
}

/**
 * Lightweight always-relevant replicated relay carrying ONLY the truck schedule snapshot
 * and stop/reverse/abort deviations from server to all clients and late joiners.
 */
UCLASS()
class AOutpostTrafficRelay : public AActor
{
	GENERATED_BODY()

public:
	AOutpostTrafficRelay();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static AOutpostTrafficRelay* Find(const UWorld* World);

	void SetPlanSnapshotOnServer(const FOutpostTrafficPlanSnapshot& InSnapshot);
	const FOutpostTrafficPlanSnapshot& GetPlanSnapshot() const { return PlanSnapshot; }

private:
	UPROPERTY(Replicated)
	FOutpostTrafficPlanSnapshot PlanSnapshot;
};

/**
 * Kinematic military supply truck matching World/core.json -> outlook.vehicle (SM_Outlook_Lastwagen + 6x SM_Outlook_Rad),
 * <= 2 real headlight SpotLights (no distant shadows), <= 2 near-only red taillight PointLights (no shadows),
 * bullet-blocking chassis (0 damage, ignored by enemies) and walkable cargo bed.
 * Strictly NO physics simulation and NO placeholder geometry when 3D meshes are missing.
 */
UCLASS()
class AOutpostTrafficTruck : public AActor
{
	GENERATED_BODY()

public:
	AOutpostTrafficTruck();

	virtual float TakeDamage(
		float DamageAmount,
		struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator,
		AActor* DamageCauser) override;

	/** Configures meshes, wheels and lights; returns false without spawning placeholders if any required 3D model is missing. */
	bool ConfigureTruck(int32 InTruckId, const FOutpostTrafficVehicleDef& InVehicleDef);

	/** Applies deterministic route pose (Z/Yaw/Pitch from compiled route), 6-wheel spin, front-axle steering and light LOD. */
	void ApplyTrafficSample(
		const FOutpostTrafficTruckSample& Sample,
		float DeltaSeconds,
		const FOutpostTrafficScheduleConfig& Schedule,
		float ViewerDistanceCm,
		int32 QualityTierIndex);

	int32 GetTruckId() const { return BoundTruckId; }
	int32 GetWheelCount() const { return WheelRoots.Num(); }
	int32 GetHeadlightCount() const { return Headlights.Num(); }
	int32 GetTaillightCount() const { return Taillights.Num(); }
	float GetAppliedFrontSteerDeg() const { return LastAppliedFrontSteerDeg; }
	bool AreHeadlightShadowsEnabled() const;
	bool AreTaillightsVisible() const;
	UBoxComponent* GetCargoBedCollider() const { return CargoBedCollider; }
	UBoxComponent* GetChassisCollider() const { return ChassisCollider; }

	/** Returns wheel node rotation: Pitch = rolling SpinNode pitch, Yaw = SteerNode yaw (mountYaw + steerDeg). */
	FRotator GetWheelRelativeRotation(int32 WheelIndex) const;

private:
	void ClearComponents();
	bool BuildTruckVisuals(const FOutpostTrafficVehicleDef& Def);
	bool BuildWheels(const FOutpostTrafficVehicleDef& Def);
	void BuildLights(const FOutpostTrafficVehicleDef& Def);

	UPROPERTY() TObjectPtr<USceneComponent> TruckRoot;
	UPROPERTY() TObjectPtr<USceneComponent> ChassisTiltRoot;
	UPROPERTY() TObjectPtr<UBoxComponent> ChassisCollider;
	UPROPERTY() TObjectPtr<UBoxComponent> CargoBedCollider;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ImportedBodyMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelRoots;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelSpinNodes;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Headlights;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Taillights;

	TArray<float> TaillightMaxDrawCm;
	TArray<float> PerWheelTravelCm;

	FOutpostTrafficVehicleDef CachedVehicleDef;
	int32 BoundTruckId = 0;
	bool bHasPreviousTravel = false;
	float PreviousSignedTravelCm = 0.f;
	float LastAppliedFrontSteerDeg = 0.f;
};

/**
 * World subsystem driving server-authoritative single-lane military road truck traffic (phase "Fertig" only),
 * obstacle/gate-combat safety stops, horn cues and identical client-side kinematic evaluation.
 */
UCLASS()
class UOutpostTrafficSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostTrafficSubsystem* Find(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	/** Loads or reloads traffic config from an explicit file path (used at Initialize and in missing-file tests). */
	bool LoadTrafficConfig(const FString& ConfigPath);

	bool IsTrafficEnabled() const { return bConfigValid && CompiledPath.bValid; }
	const FString& GetLastMissingDataWarning() const { return LastMissingDataWarning; }
	const FOutpostTrafficConfig& GetConfig() const { return Config; }
	const FOutpostTrafficCompiledPath& GetCompiledPath() const { return CompiledPath; }
	const FOutpostTrafficPlanSnapshot& GetCurrentPlanSnapshot() const;

	int32 GetActiveTruckCount() const { return SpawnedTrucksById.Num(); }
	void GetActiveTrucks(TArray<AOutpostTrafficTruck*>& OutTrucks) const;
	int32 GetTotalHornsPlayed() const { return TotalHornsPlayed; }

	/** Deterministic server + client simulation step for automated headless tests. */
	void StepTrafficForTest(
		double ExplicitServerTimeSeconds,
		bool bExplicitFertigUnlocked,
		bool bExplicitGateCombat,
		int32 QualityTierIndex = 2);

	/** Evaluates client-side visuals from an explicit replicated snapshot at ExplicitServerTimeSeconds (for 2-client / late-join tests). */
	void SyncClientFromSnapshotForTest(
		double ExplicitServerTimeSeconds,
		const FOutpostTrafficPlanSnapshot& ExternalSnapshot,
		int32 QualityTierIndex = 2);

	int32 GetGateCombatScanCount() const { return GateCombatScanCount; }

private:
	double ResolveServerTimeSeconds() const;
	bool ResolveTrafficUnlockedOnServer() const;
	bool ResolveGateCombatOnServer() const;
	bool HasBlockingActorForTruck(const FOutpostTrafficTruckSample& Sample, bool bCheckBehind) const;
	bool HasActorInSweptVolume(
		const FVector& StartLocationCm,
		const FRotator& StartRotation,
		const FVector& EndLocationCm,
		const FRotator& EndRotation,
		float SafetyMarginCm,
		bool bIgnoreCargoBedRiders) const;
	bool IsSpawnBlockedForSample(const FOutpostTrafficTruckSample& CandidateSample, bool bIsMidRouteSpawn) const;
	void UpdateServerPlan(double ServerNow, bool bUnlocked, bool bGateCombat);
	void SyncTruckActors(double ServerNow, const FOutpostTrafficPlanSnapshot& Plan, float DeltaSeconds, int32 QualityTierIndex);
	void DestroyAllTrucks();

	struct FLastCommittedTruckPose
	{
		FVector LocationCm = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		float PathDistanceCm = 0.f;
		double ServerTimeSeconds = 0.0;
	};

	FOutpostTrafficConfig Config;
	FOutpostTrafficCompiledPath CompiledPath;
	bool bConfigValid = false;
	FString LastMissingDataWarning;

	UPROPERTY() TWeakObjectPtr<AOutpostTrafficRelay> RelayActor;
	UPROPERTY() TMap<int32, TObjectPtr<AOutpostTrafficTruck>> SpawnedTrucksById;

	FOutpostTrafficPlanSnapshot ServerPlan;
	TMap<int32, int32> LastPlayedHornCountByTruckId;
	TMap<int32, FLastCommittedTruckPose> LastCommittedPoseByTruckId;
	int32 LastScheduledSlotIndex = -1;
	int32 PendingOriginSpawnSlotIndex = INDEX_NONE;
	int32 TotalHornsPlayed = 0;
	bool bTestOverrideActive = false;
	bool bCachedGateCombat = false;
	float GateCombatScanTimer = 0.f;
	int32 GateCombatScanCount = 0;
};
