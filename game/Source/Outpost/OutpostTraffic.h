/*
 * ============================================================================
 * OutpostTraffic — Datenformat fuer Militaerstrasse & fahrende Trucks (Auftrag S1)
 * ============================================================================
 * Steuerdatei: game/Content/Data/traffic.json
 *
 * 1. Fahrzeug (Format von 3D-Welt, jam/welt 668e8f3):
 *    Primaer gelesen aus Content/Data/World/core.json -> outlook.vehicle
 *    (erzeugt durch art-source/world/core_install.py aus outlook/szene.json -> vehicle).
 *    Fehlt World/core.json oder outlook.vehicle, greift optional "vehicleFile" oder
 *    der identisch aufgebaute Fallback-Block "vehicle" in traffic.json:
 *    {
 *      "body": "SM_Outlook_Lastwagen",         // /Game/World/Meshes/SM_Outlook_Lastwagen (Fallback: Platzhalter)
 *      "wheel": "SM_Outlook_Rad",              // /Game/World/Meshes/SM_Outlook_Rad (6x, ohne eigene Kollision)
 *      "forward": "+X",
 *      "axle": "Y",
 *      "wheels": [                             // 6 Radpunkte in lokalen cm (+X vorn, +Y rechts, Boden Z = 0)
 *        { "cm": [-309.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180, "spinSign": -1, "steerable": false },
 *        { "cm": [-309.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0, "spinSign":  1, "steerable": false },
 *        { "cm": [-134.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180, "spinSign": -1, "steerable": false },
 *        { "cm": [-134.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0, "spinSign":  1, "steerable": false },
 *        { "cm": [ 288.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180, "spinSign": -1, "steerable": true  },
 *        { "cm": [ 288.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0, "spinSign":  1, "steerable": true  }
 *      ],
 *      "maxSteerDeg": 35,                      // Vorderachse bis +/-35 Grad pro Rad
 *      "seats": {
 *        "driver":    { "cm": [202.0, -64.1, 202.5], "yaw": 0 },
 *        "passenger": { "cm": [202.0,  64.1, 202.5], "yaw": 0 }
 *      },
 *      "lights": [                             // 2 Scheinwerfer (role:"head", Echtlicht) + 2 Ruecklichter (role:"tail", nur nah)
 *        { "cm": [ 446.9, -97.1, 156.0], "kind": "point", "role": "head", "colorLinear": [1, 0.45, 0.12],  "intensityCd": 465, "diameterCm": 29, "rangeCm": 1250, "maxDrawCm": 7500 },
 *        { "cm": [-455.2, -97.4, 197.4], "kind": "point", "role": "tail", "colorLinear": [1, 0.018, 0.005], "intensityCd": 24,  "diameterCm": 16, "rangeCm": 360,  "maxDrawCm": 2160 }
 *      ]
 *    }
 *    Rad-Kinematik (kern-einbau.md):
 *      SteerNode: Yaw   = wheel.yaw + (wheel.steerable ? SteerDeg : 0)  (keine negative Skalierung)
 *      SpinNode:  Pitch = (WheelTravelCm / wheel.radiusCm) * (180 / PI) * wheel.spinSign
 *      In Kurven erhaelt jedes Rad seinen eigenen Bogenweg: factor = 1 - Curvature * wheel.cm.Y
 *
 * 2. Fahrspur ("road", vorlaeufiges Format bis 3D-Pflanzen auf jam/pflanzen liefert):
 *    Optional ueber "roadFile" auslagerbar, sonst eingebettet in traffic.json:
 *    {
 *      "id": "military_road_north",
 *      "widthCm": 760.0,                       // Gesamtbreite in cm (2 Spuren)
 *      "oneWayWithTurnaround": true,           // true: Zufahrt -> Hin-/Rueckspur + Wendeplatz; false: fertige Rundstrecke
 *      "centerLineCm": [ [x, y, z], ... ],     // Mindestens 2 Punkte in cm (Start fernab -> Nordtor)
 *      "stops": [
 *        { "id": "north_gate_unload", "label": "North Gate", "posCm": [x, y, z], "dwellSeconds": 22.0 }
 *      ],
 *      "turnaround": { "centerCm": [x, y, z], "radiusCm": 800.0 }
 *    }
 *
 * 3. Fahrplan ("schedule"):
 *    maxConcurrentTrucks (<= 2), cadenceSeconds, gateStopDurationSeconds,
 *    cruiseSpeedCmPerSec, gateApproachSpeedCmPerSec, reverseSpeedCmPerSec,
 *    obstacleStopDistanceCm (~600), obstacleCheckCorridorHalfWidthCm (~220),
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
class UPointLightComponent;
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
	float ObstacleCheckCorridorHalfWidthCm = 220.f;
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
	float RadiusCm = 800.f;
};

/** Complete road lane geometry imported from traffic.json or roadFile (3D-Pflanzen). */
struct FOutpostTrafficRoadDef
{
	FName Id = FName(TEXT("military_road_north"));
	float WidthCm = 760.f;
	bool bOneWayWithTurnaround = true;
	TArray<FVector> CenterLineCm;
	TArray<FOutpostTrafficStopDef> Stops;
	FOutpostTrafficTurnaroundDef Turnaround;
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
	FName Role = FName(TEXT("head")); // "head" or "tail"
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

	// Derived physical extents (computed from lights & wheels so placeholder & colliders match SM_Outlook_Lastwagen)
	float ChassisLengthCm = 910.f;
	float ChassisWidthCm = 304.f;
	float ChassisHeightCm = 320.f;
	float WheelbaseCm = 509.5f;
	FVector CargoBedCenterCm = FVector(-190.f, 0.f, 175.f);
	FVector CargoBedSizeCm = FVector(460.f, 240.f, 24.f);
};

/** Root traffic configuration loaded from Content/Data/traffic.json (+ World/core.json outlook.vehicle). */
struct FOutpostTrafficConfig
{
	int32 Version = 1;
	FString MapKey = TEXT("clemency_post_relief");
	FString RoadFile;
	FString CoreVehicleFile = TEXT("Data/World/core.json");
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
	float LaneHalfSpacingCm = 190.f;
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
	float CurvatureRadPerCm = 0.f;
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
	inline constexpr int32 HardMaxTaillightsPerTruck = 2;
	inline constexpr float GateCombatPauseSeconds = 1.2f;
	inline constexpr float GateCombatUTurnDurationSeconds = 5.5f;

	/** Tag placed on every traffic truck (paired with RescueDroneTag so enemies/bosses strictly ignore it). */
	inline const FName TrafficTruckTag(TEXT("Outpost.TrafficTruck"));

	/** Resolves a world static mesh name (e.g. "SM_Outlook_Lastwagen") to its /Game/World/Meshes/ object path. */
	FString ResolveWorldMeshAssetPath(const FString& MeshNameOrPath);

	/** Loads traffic.json (+ World/core.json outlook.vehicle if present, or vehicleFile / inline fallback). */
	bool LoadConfigFromFile(const FString& FilePath, FOutpostTrafficConfig& OutConfig, FString* OutWarning = nullptr);

	/** Parses an outlook.vehicle JSON object (from World/core.json or outlook/szene.json) directly into OutVehicle. */
	bool LoadVehicleSpecFromFile(const FString& FilePath, FOutpostTrafficVehicleDef& OutVehicle, FString* OutWarning = nullptr);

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

	/**
	 * Exact wheel local pitch in degrees per kern-einbau.md:
	 * PitchDeg = (SignedWheelTravelCm / RadiusCm) * (180 / PI) * SpinSign.
	 */
	float ComputeWheelPitchDegrees(float SignedWheelTravelCm, float WheelRadiusCm, float SpinSign);

	/**
	 * Individual wheel path scale on a curve of curvature Kappa (rad/cm) at lateral offset LateralYCm:
	 * inner wheel travels shorter arc, outer wheel travels longer arc (kern-einbau.md).
	 */
	float ComputeWheelCurveArcScale(float CurvatureRadPerCm, float WheelLateralYCm);

	/** Front-axle Ackermann steering angle in degrees for a wheel at LateralYCm, clamped to [-MaxSteerDeg, +MaxSteerDeg]. */
	float ComputeWheelSteerAngleDegrees(float CurvatureRadPerCm, float WheelbaseCm, float WheelLateralYCm, float MaxSteerDeg);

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
 * Kinematic military supply truck matching World/core.json -> outlook.vehicle (SM_Outlook_Lastwagen + 6x SM_Outlook_Rad),
 * <= 2 real headlight SpotLights (no distant shadows), <= 2 near-only red taillight PointLights (no shadows),
 * bullet-blocking chassis (0 damage, ignored by enemies) and walkable cargo bed.
 * Strictly NO physics simulation. Falls back to clean OutpostShapes placeholder when 3D meshes are not yet imported.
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

	/** Applies deterministic kinematic pose, ground pitch/roll conformity, 6-wheel spin, front-axle steering and light LOD. */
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
	bool IsUsingPlaceholderBody() const { return bUsingPlaceholderBody; }
	float GetAppliedFrontSteerDeg() const { return LastAppliedFrontSteerDeg; }
	bool AreHeadlightShadowsEnabled() const;
	bool AreTaillightsVisible() const;
	UBoxComponent* GetCargoBedCollider() const { return CargoBedCollider; }
	UBoxComponent* GetChassisCollider() const { return ChassisCollider; }

	/** Returns wheel node rotation: Pitch = rolling SpinNode pitch, Yaw = SteerNode yaw (mountYaw + steerDeg). */
	FRotator GetWheelRelativeRotation(int32 WheelIndex) const;

private:
	void ClearComponents();
	void BuildTruckVisuals(const FOutpostTrafficVehicleDef& Def);
	void BuildPlaceholderChassis(const FOutpostTrafficVehicleDef& Def);
	void BuildWheels(const FOutpostTrafficVehicleDef& Def);
	void BuildLights(const FOutpostTrafficVehicleDef& Def);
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
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Taillights;

	TArray<float> TaillightMaxDrawCm;
	TArray<float> PerWheelTravelCm;

	FOutpostTrafficVehicleDef CachedVehicleDef;
	int32 BoundTruckId = 0;
	bool bUsingPlaceholderBody = true;
	bool bHasPreviousTransform = false;
	bool bHasPreviousTravel = false;
	float PreviousSignedTravelCm = 0.f;
	FTransform PreviousActorTransform = FTransform::Identity;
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
