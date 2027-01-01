/*
 * ============================================================================
 * OutpostTraffic — Datenformat fuer Militaerstrasse & fahrende Trucks (Auftrag S1)
 * ============================================================================
 * Datei: game/Content/Data/traffic.json
 * Optionale Auslagerung ohne Code-Aenderung:
 *   - "roadFile":    z. B. "Data/military_road.json" (3D-Pflanzen, jam/pflanzen)
 *   - "vehicleFile": z. B. "Data/truck_spec.json"    (3D-Welt, jam/welt)
 *   Sind roadFile / vehicleFile leer, gelten die eingebetteten Bloecke "road" / "vehicle".
 *
 * 1. Fahrspur ("road", alle Masse in Unreal-Zentimetern, Z = oben):
 *    {
 *      "id": "military_road_north",
 *      "widthCm": 720.0,                       // Gesamtbreite der Fahrbahn in cm (2 Spuren)
 *      "oneWayWithTurnaround": true,           // true: centerLineCm = Zufahrt, Hin-/Rueckspur + Wendeplatz werden erzeugt
 *                                              // false: centerLineCm ist bereits die komplette Rundstrecke
 *      "centerLineCm": [ [x, y, z], ... ],     // Mindestens 2 Punkte in cm (Start fernab -> Nordtor)
 *      "stops": [
 *        { "id": "north_gate_unload", "label": "North Gate", "posCm": [x, y, z], "dwellSeconds": 22.0 }
 *      ],
 *      "turnaround": {
 *        "centerCm": [x, y, z],                // Mittelpunkt des Wendeplatzes in cm
 *        "radiusCm": 750.0                     // Wenderadius in cm
 *      }
 *    }
 *
 * 2. Fahrzeug ("vehicle", lokale Koordinaten: +X vorn, +Y rechts, +Z oben, Boden bei Z = 0):
 *    {
 *      "id": "military_supply_truck_6x6",
 *      "bodyMeshAsset": "/Game/...",           // Leer oder fehlend -> geometrischer Platzhalter
 *      "wheelMeshAsset": "/Game/...",          // Leer oder fehlend -> Zylinder-Platzhalter
 *      "chassisLengthCm": 680.0,
 *      "chassisWidthCm": 250.0,
 *      "chassisHeightCm": 275.0,
 *      "wheelbaseCm": 390.0,                   // Radstand fuer Vorderachslenkung (Ackermann)
 *      "maxSteerAngleDeg": 32.0,
 *      "cargoBedCenterCm": [-120.0, 0.0, 145.0],
 *      "cargoBedSizeCm": [360.0, 225.0, 24.0], // Begehbare Ladeflaeche
 *      "driverSeatsCm": [ [145.0, -55.0, 155.0], [145.0, 55.0, 155.0] ],
 *      "headlights": [                         // Hoechstens 2 echte SpotLights je Truck
 *        { "id": "HL_Left", "localPosCm": [335, -86, 112], "localPitchDeg": -6, "localYawDeg": -2,
 *          "intensity": 16000, "attenuationRadiusCm": 2800, "innerConeDeg": 18, "outerConeDeg": 42,
 *          "colorRgb": [1.0, 0.90, 0.72] }
 *      ],
 *      "wheels": [                             // Genau 6 Radpunkte mit Radius (FL, FR, ML, MR, RL, RR)
 *        { "id": "FL", "localPosCm": [210, -112, 56], "radiusCm": 56.0, "steers": true, "rightSide": false }
 *      ]
 *    }
 *
 * 3. Fahrplan ("schedule"):
 *    maxConcurrentTrucks (<= 2), cadenceSeconds, gateStopDurationSeconds,
 *    cruiseSpeedCmPerSec, gateApproachSpeedCmPerSec, reverseSpeedCmPerSec,
 *    obstacleStopDistanceCm (~600), obstacleCheckCorridorHalfWidthCm (~210),
 *    blockedWaitBeforeReverseSeconds (20), gateCombatCheckRadiusCm,
 *    gateCombatHoldOffsetCm, headlightShadowMaxDistanceCm, hornCueId.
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
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogOutpostTraffic, Log, All);

/** Configurable timing, speed, safety stop and combat rules from traffic.json. */
struct FOutpostTrafficScheduleConfig
{
	int32 MaxConcurrentTrucks = 2;
	double CadenceSeconds = 240.0;
	float GateStopDurationSeconds = 22.f;
	float CruiseSpeedCmPerSec = 580.f;
	float GateApproachSpeedCmPerSec = 240.f;
	float ReverseSpeedCmPerSec = 150.f;
	float ObstacleStopDistanceCm = 600.f;
	float ObstacleCheckCorridorHalfWidthCm = 210.f;
	double BlockedWaitBeforeReverseSeconds = 20.0;
	float GateCombatCheckRadiusCm = 3500.f;
	float GateCombatHoldOffsetCm = 1800.f;
	float HeadlightShadowMaxDistanceCm = 3200.f;
	FName HornCueId = FName(TEXT("world_bulldozer"));
};

/** One unloading or waypoint stop along the military road. */
struct FOutpostTrafficStopDef
{
	FName Id = NAME_None;
	FString Label;
	FVector PosCm = FVector::ZeroVector;
	float DwellSeconds = 22.f;
};

/** Turnaround loop specification at the North Gate end of the road. */
struct FOutpostTrafficTurnaroundDef
{
	FVector CenterCm = FVector::ZeroVector;
	float RadiusCm = 750.f;
};

/** Complete road lane geometry imported from traffic.json or roadFile (3D-Pflanzen). */
struct FOutpostTrafficRoadDef
{
	FName Id = FName(TEXT("military_road_north"));
	float WidthCm = 720.f;
	bool bOneWayWithTurnaround = true;
	TArray<FVector> CenterLineCm;
	TArray<FOutpostTrafficStopDef> Stops;
	FOutpostTrafficTurnaroundDef Turnaround;
};

/** One wheel attachment point (6 wheels total: FL, FR, ML, MR, RL, RR) with radius in cm. */
struct FOutpostTrafficWheelDef
{
	FName Id = NAME_None;
	FVector LocalPosCm = FVector::ZeroVector;
	float RadiusCm = 56.f;
	bool bSteers = false;
	bool bRightSide = false;
};

/** One real headlight spotlight definition (strictly at most 2 per truck). */
struct FOutpostTrafficHeadlightDef
{
	FName Id = NAME_None;
	FVector LocalPosCm = FVector(335.f, 0.f, 112.f);
	float LocalPitchDeg = -6.f;
	float LocalYawDeg = 0.f;
	float Intensity = 16000.f;
	float AttenuationRadiusCm = 2800.f;
	float InnerConeDeg = 18.f;
	float OuterConeDeg = 42.f;
	FLinearColor Color = FLinearColor(1.f, 0.90f, 0.72f, 1.f);
};

/** Complete truck geometry and wheel/light spec imported from traffic.json or vehicleFile (3D-Welt). */
struct FOutpostTrafficVehicleDef
{
	FName Id = FName(TEXT("military_supply_truck_6x6"));
	FString BodyMeshAsset;
	FString WheelMeshAsset;
	float ChassisLengthCm = 680.f;
	float ChassisWidthCm = 250.f;
	float ChassisHeightCm = 275.f;
	float WheelbaseCm = 390.f;
	float MaxSteerAngleDeg = 32.f;
	FVector CargoBedCenterCm = FVector(-120.f, 0.f, 145.f);
	FVector CargoBedSizeCm = FVector(360.f, 225.f, 24.f);
	TArray<FVector> DriverSeatsCm;
	TArray<FOutpostTrafficHeadlightDef> Headlights;
	TArray<FOutpostTrafficWheelDef> Wheels;
};

/** Root traffic configuration loaded from Content/Data/traffic.json. */
struct FOutpostTrafficConfig
{
	int32 Version = 1;
	FString MapKey = TEXT("clemency_post_relief");
	FString RoadFile;
	FString VehicleFile;
	FOutpostTrafficScheduleConfig Schedule;
	FOutpostTrafficRoadDef Road;
	FOutpostTrafficVehicleDef Vehicle;
};

/** Precompiled continuous 2-lane + turnaround path with exact arc-length and schedule time lookup. */
struct FOutpostTrafficCompiledPath
{
	bool bValid = false;
	TArray<FVector> PointsCm;
	TArray<FVector> Tangents;
	TArray<float> CumulativeDistCm;
	TArray<float> CurvatureRadPerCm;
	TArray<double> ScheduleTimeAtPoint;

	float TotalLengthCm = 0.f;
	float InboundEndDistanceCm = 0.f;
	float OutboundStartDistanceCm = 0.f;
	float GateStopDistanceCm = 0.f;
	FVector GateStopPosCm = FVector::ZeroVector;
	float GateDwellSeconds = 22.f;
	double GateStopArriveTimeSeconds = 0.0;
	double GateStopDepartTimeSeconds = 0.0;
	double TotalTripDurationSeconds = 0.0;
	float LaneHalfSpacingCm = 180.f;
};

/**
 * Replicated state for one scheduled truck.
 * Uninterrupted motion is computed purely from ServerNow - ScheduledStartTimeSeconds;
 * the server replicates updates ONLY when a stop, horn, reverse, or gate-combat turnaround occurs.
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

	/** Currently holding for a player, companion or outpost resident (~6 m ahead or behind while reversing). */
	UPROPERTY() bool bStoppedForObstacle = false;
	UPROPERTY() double StopStartedServerTimeSeconds = 0.0;
	UPROPERTY() float StoppedAtDistanceCm = 0.f;

	/** Monotonic horn counter incremented once per obstacle stop episode (clients play horn once). */
	UPROPERTY() int32 HornEventCount = 0;

	/** Slowly reversing out after >= 20 s blocked (only when space behind is clear). */
	UPROPERTY() bool bReversingOut = false;
	UPROPERTY() double ReverseStartedServerTimeSeconds = 0.0;
	UPROPERTY() float ReverseStartDistanceCm = 0.f;
	UPROPERTY() double ReversePausedSeconds = 0.0;

	/** Stopped outside gate combat zone and executing U-turn back out onto the outbound lane. */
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
	/** True while combat is active at or near the North Gate (blocks new spawns, turns inbound trucks around). */
	UPROPERTY() bool bGateCombatActive = false;
	/** Active scheduled trucks (strictly <= 2). */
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
	float SignedTravelDistanceCm = 0.f;
	float FrontSteerAngleDeg = 0.f;
	bool bAtGateStop = false;
	bool bStopped = false;
	bool bIsReversing = false;
	bool bIsGateCombatTurnaround = false;
};

/** Pure, deterministic, unit-testable rules for S1 military road truck traffic. */
namespace OutpostTrafficRules
{
	inline constexpr int32 HardMaxConcurrentTrucks = 2;
	inline constexpr int32 HardMaxHeadlightsPerTruck = 2;
	inline constexpr float GateCombatPauseSeconds = 1.2f;
	inline constexpr float GateCombatUTurnDurationSeconds = 5.5f;

	/** Tag placed on every traffic truck (paired with RescueDroneTag so enemies/bosses strictly ignore it). */
	inline const FName TrafficTruckTag(TEXT("Outpost.TrafficTruck"));

	/** Loads traffic.json (plus optional external roadFile / vehicleFile). Returns false with diagnostic warning on error. */
	bool LoadConfigFromFile(const FString& FilePath, FOutpostTrafficConfig& OutConfig, FString* OutWarning = nullptr);

	/** Compiles road centerLineCm + width + stops + turnaround into a smooth 2-lane path with exact time lookup. */
	bool BuildCompiledPath(
		const FOutpostTrafficRoadDef& Road,
		const FOutpostTrafficScheduleConfig& Schedule,
		FOutpostTrafficCompiledPath& OutPath,
		FString* OutWarning = nullptr);

	/** Deterministic stable truck ID from MapKey and slot index via UTF-8 CRC32 (matches OutpostAmbientDrones pattern). */
	int32 MakeDeterministicTruckId(const FString& MapKey, int32 SlotIndex);

	/** Samples position, unit forward tangent and signed 2D curvature along the compiled path at DistanceCm. */
	void SamplePathAtDistance(
		const FOutpostTrafficCompiledPath& Path,
		float DistanceCm,
		FVector& OutLocationCm,
		FVector& OutTangent,
		float& OutCurvatureRadPerCm);

	/** Evaluates undisturbed scheduled distance & speed at EffectiveElapsedSec since trip start. */
	void EvaluateUndisturbedSchedule(
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		double EffectiveElapsedSeconds,
		float& OutDistanceCm,
		float& OutSpeedCmPerSec,
		bool& bOutAtGateStop,
		bool& bOutFinished);

	/** Computes exact deterministic truck pose, steering angle and travel distance at ServerNow (identical on all clients). */
	FOutpostTrafficTruckSample EvaluateTruckAtServerTime(
		const FOutpostTrafficTruckState& Truck,
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		const FOutpostTrafficVehicleDef& Vehicle,
		double ServerNow);

	/** Wheel spin pitch in degrees from signed travel distance and wheel radius in cm. */
	float ComputeWheelSpinDegrees(float SignedTravelDistanceCm, float WheelRadiusCm);

	/** Front-axle steering angle in degrees from Ackermann curvature and wheelbase, clamped to [-MaxDeg, +MaxDeg]. */
	float ComputeSteerAngleDegrees(float CurvatureRadPerCm, float WheelbaseCm, float MaxSteerAngleDeg);

	/**
	 * Checks whether an actor at ActorPosCm blocks the truck's travel corridor.
	 * Ignores actors standing safely on top of the cargo bed.
	 */
	bool IsActorInObstacleCorridor(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& ActorLocationCm,
		bool bCheckBehind,
		float StopDistanceCm,
		float CorridorHalfWidthCm,
		float ChassisHalfLengthCm,
		const FOutpostTrafficVehicleDef& Vehicle);

	/** True when ActorLocationCm is standing on the truck's cargo bed footprint (safe ride-along / never counted as bumper block). */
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
 * Kinematic military supply truck with separate 6x6 wheels, <= 2 real SpotLight headlights,
 * bullet-blocking chassis (0 damage, ignored by enemies) and walkable cargo bed.
 * Strictly NO physics simulation. Falls back to clean OutpostShapes placeholder when 3D meshes are unset/missing.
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

	void ConfigureTruck(int32 InTruckId, const FOutpostTrafficVehicleDef& InVehicleDef);

	/** Applies deterministic kinematic pose, ground pitch/roll conformity, 6-wheel spin, front-axle steering and headlight shadow LOD. */
	void ApplyTrafficSample(
		const FOutpostTrafficTruckSample& Sample,
		float DeltaSeconds,
		const FOutpostTrafficScheduleConfig& Schedule,
		float ViewerDistanceCm,
		int32 QualityTierIndex);

	int32 GetTruckId() const { return BoundTruckId; }
	int32 GetWheelCount() const { return WheelRoots.Num(); }
	int32 GetHeadlightCount() const { return Headlights.Num(); }
	bool IsUsingPlaceholderBody() const { return bUsingPlaceholderBody; }
	float GetAppliedWheelSpinDeg() const { return LastAppliedWheelSpinDeg; }
	float GetAppliedFrontSteerDeg() const { return LastAppliedFrontSteerDeg; }
	bool AreHeadlightShadowsEnabled() const;
	UBoxComponent* GetCargoBedCollider() const { return CargoBedCollider; }
	UBoxComponent* GetChassisCollider() const { return ChassisCollider; }

	/** Returns local rotation of wheel index (for unit tests verifying spin and front-axle steering). */
	FRotator GetWheelRelativeRotation(int32 WheelIndex) const;

private:
	void ClearComponents();
	void BuildTruckVisuals(const FOutpostTrafficVehicleDef& Def);
	void BuildPlaceholderChassis(const FOutpostTrafficVehicleDef& Def);
	void BuildWheels(const FOutpostTrafficVehicleDef& Def);
	void BuildHeadlights(const FOutpostTrafficVehicleDef& Def);
	void EvaluateGroundPose(const FVector& TargetLoc, const FRotator& TargetRot, FVector& OutConformedLoc, FRotator& OutConformedRot) const;
	void KeepPlayersSafeDuringMotion(const FTransform& PrevTransform, const FTransform& NewTransform);

	UPROPERTY() TObjectPtr<USceneComponent> TruckRoot;
	UPROPERTY() TObjectPtr<USceneComponent> ChassisTiltRoot;
	UPROPERTY() TObjectPtr<UBoxComponent> ChassisCollider;
	UPROPERTY() TObjectPtr<UBoxComponent> CargoBedCollider;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ImportedBodyMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PlaceholderMeshes;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelRoots;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelSpinNodes;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Headlights;

	FOutpostTrafficVehicleDef CachedVehicleDef;
	int32 BoundTruckId = 0;
	bool bUsingPlaceholderBody = true;
	bool bHasPreviousTransform = false;
	FTransform PreviousActorTransform = FTransform::Identity;
	float LastAppliedWheelSpinDeg = 0.f;
	float LastAppliedFrontSteerDeg = 0.f;
};

/**
 * World subsystem driving server-authoritative military road truck traffic (phase "Fertig" only),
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

private:
	double ResolveServerTimeSeconds() const;
	bool ResolveTrafficUnlockedOnServer() const;
	bool ResolveGateCombatOnServer() const;
	bool HasBlockingActorForTruck(const FOutpostTrafficTruckSample& Sample, bool bCheckBehind) const;
	void UpdateServerPlan(double ServerNow, bool bUnlocked, bool bGateCombat);
	void SyncTruckActors(double ServerNow, const FOutpostTrafficPlanSnapshot& Plan, float DeltaSeconds, int32 QualityTierIndex);
	void DestroyAllTrucks();

	FOutpostTrafficConfig Config;
	FOutpostTrafficCompiledPath CompiledPath;
	bool bConfigValid = false;
	FString LastMissingDataWarning;

	UPROPERTY() TWeakObjectPtr<AOutpostTrafficRelay> RelayActor;
	UPROPERTY() TMap<int32, TObjectPtr<AOutpostTrafficTruck>> SpawnedTrucksById;

	FOutpostTrafficPlanSnapshot ServerPlan;
	TMap<int32, int32> LastPlayedHornCountByTruckId;
	int32 LastScheduledSlotIndex = -1;
	int32 TotalHornsPlayed = 0;
	bool bTestOverrideActive = false;
};
