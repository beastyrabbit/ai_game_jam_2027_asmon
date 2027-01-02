#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "OutpostAmbientDrones.generated.h"

class AOutpostAmbientDroneRelay;
class AOutpostAmbientDroneVisual;
class UAnimSequence;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Visual silhouette kind for ambient traffic flights (placeholder uses SK_Rescue for near craft until dedicated drone meshes land). */
UENUM()
enum class EOutpostAmbientDroneVisualKind : uint8
{
	NearPlaceholder = 0,
	FarRing,
	HorizonPortal18m,
	HorizonWing32m
};

/** Replicated single scheduled ambient drone flight derived from the deterministic server flight plan. */
USTRUCT()
struct FOutpostAmbientDroneFlightState
{
	GENERATED_BODY()

	UPROPERTY() int32 FlightId = 0;
	UPROPERTY() FName RouteId = NAME_None;
	UPROPERTY() int32 GameDay = 1;
	UPROPERTY() int32 WindowIndex = 0;
	UPROPERTY() int32 FormationSlot = 0;
	UPROPERTY() FName HullId = NAME_None;
	UPROPERTY() FName CargoId = NAME_None;
	UPROPERTY() FName PaintId = NAME_None;
	UPROPERTY() double StartTimeSeconds = 0.0;
	UPROPERTY() float DurationSeconds = 120.f;
	UPROPERTY() bool bCarryingCargo = false;
	UPROPERTY() bool bReturnTripEmpty = false;
	UPROPERTY() bool bIsFar = false;
	UPROPERTY() bool bIsHorizonGiant = false;
	UPROPERTY() EOutpostAmbientDroneVisualKind VisualKind = EOutpostAmbientDroneVisualKind::NearPlaceholder;
	UPROPERTY() float LateralOffsetCm = 0.f;
	UPROPERTY() float VerticalOffsetCm = 0.f;
	UPROPERTY() float TimeOffsetSeconds = 0.f;
};

/** Replicated server flight plan snapshot shared identically with all connected clients and late joiners. */
USTRUCT()
struct FOutpostAmbientDronePlanSnapshot
{
	GENERATED_BODY()

	UPROPERTY() int32 PlanVersion = 1;
	UPROPERTY() FString MapKey = TEXT("clemency_post_relief");
	UPROPERTY() int32 GameDay = 1;
	/** 0 = locked (Ruine / pre-A2), 1 = first single flights (Vorposten), 2 = full fleet after Great Wave (Fertig). */
	UPROPERTY() uint8 UnlockStage = 0;
	/** True during Great Wave, active boss encounter, roof ending, or shooting range. */
	UPROPERTY() bool bTrafficSuppressedGlobally = false;
	UPROPERTY() TArray<FOutpostAmbientDroneFlightState> ActiveFlights;
};

/** One far-sky drone entry parsed from Content/Data/himmel.json (jam/drohnen fefda57). */
struct FOutpostSkyMeshEntry
{
	FName Id = NAME_None;
	/** Key component together with Id: empty/NAME_None for null, "cargo_ore_pod" or "empty" for D15_Towline, "bridge"/"containers" for giants. */
	FName Cargo = NAME_None;
	FString RelativeMeshPath;
	FVector SizeCm = FVector::ZeroVector;
	FVector OffsetCm = FVector::ZeroVector;
	FLinearColor PaintRgbLinear = FLinearColor(0.57f, 0.45f, 0.32f, 1.f);
	TArray<FVector> LightsCm;
	int32 Triangles = 0;
};

/** Parsed far-sky drone catalog (Content/Data/himmel.json: M_DCH_Sky, SkyColor, zero shadows/collision). */
struct FOutpostSkyCatalog
{
	int32 Schema = 1;
	FString MaterialName = TEXT("M_DCH_Sky");
	FString ColorAttribute = TEXT("SkyColor");
	FLinearColor LightRgbLinear = FLinearColor(0.910f, 0.659f, 0.220f, 1.f);
	bool bCastShadows = false;
	bool bLoaded = false;
	TArray<FOutpostSkyMeshEntry> Meshes;
};

/** Visibility budget result from drohnen.md ("Freie Sicht"). */
struct FOutpostAmbientTrafficBudget
{
	int32 MaxNear = 0;
	int32 MaxFar = 0;
	bool bAllowHorizonGiant = false;
};

/** Sampled world-space pose and cargo visibility for a flight at a given server time. */
struct FOutpostAmbientFlightSample
{
	bool bVisible = false;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	bool bShowingCargo = false;
	float NormalizedProgress = 0.f;
};

/** Static route geometry for one ambient corridor (horizontal, smooth, clear of combat flight paths). */
struct FOutpostAmbientRouteDef
{
	FName RouteId = NAME_None;
	uint8 MinUnlockStage = 1;
	bool bIsFar = false;
	bool bIsHorizonGiant = false;
	bool bHasOutboundCargoReturnEmpty = false;
	float WindowPhaseOffsetSeconds = 0.f;
	float FlightDurationSeconds = 120.f;
	int32 Stage1FormationCount = 1;
	int32 Stage2FormationCount = 1;
	float FormationLateralSpacingCm = 420.f;
	float FormationVerticalSpacingCm = 110.f;
	float FormationTimeSpacingSeconds = 2.4f;
	TArray<FVector> Waypoints;
};

/** Pure deterministic scheduling, CRC32 selection, trajectory evaluation and traffic budget rules from drohnen.md. */
namespace OutpostAmbientDroneRules
{
	/** Flight window cadence per route: 4 game minutes (240 s) per drohnen.md. */
	inline constexpr double WindowDurationSeconds = 240.0;
	/** Horizon giant crosses once per qualifying day for at most 25 s (far silhouette only). */
	inline constexpr float HorizonGiantDurationSeconds = 25.0f;
	/** Horizon giant qualifies on 1 in 10 game days (CRC32 % 10 == 0). */
	inline constexpr uint32 HorizonGiantDayModulus = 10u;
	/** Duration of one simulated game day in seconds (used to advance GameDay cleanly on server). */
	inline constexpr double GameDayDurationSeconds = 1440.0;
	/** Minimum altitude (cm) above Clemency ground so ambient drones never dive near players. */
	inline constexpr float MinFlightClearanceZCm = 850.f;
	/** Below this Z coordinate the viewer is inside the Nest, where ambient drone traffic is strictly forbidden. */
	inline constexpr float NestSuppressionZCm = -150.f;
	/** Tag marking purely visual ambient background drones (in addition to OutpostEnemyRules::RescueDroneTag). */
	inline const FName AmbientDroneTag(TEXT("Outpost.AmbientDrone"));
	/** Warm amber marker light color matching drohnen.md ("Zwei ruhige Bernsteinlichter", strictly never red). */
	inline const FLinearColor AmberBeaconColor(0.910f, 0.659f, 0.220f, 1.f);

	/** Builds the exact UTF-8 seed string "{MapKey}/{GameDay}/{RouteId}/{WindowIndex}/{Suffix}" per drohnen.md. */
	FString BuildPlanSeedString(const FString& MapKey, int32 GameDay, FName RouteId, int32 WindowIndex, const TCHAR* Suffix);

	/** Computes standard CRC32 over the UTF-8 encoding of SeedString (independent of local date/time or array order). */
	uint32 ComputePlanCrc32(const FString& SeedString);

	/** Sorts ValidIds lexically by ID and selects index = CRC32 % Count deterministically. */
	FName SelectDeterministicId(
		const FString& MapKey,
		int32 GameDay,
		FName RouteId,
		int32 WindowIndex,
		const TCHAR* Suffix,
		const TArray<FName>& ValidIds);

	/** Evaluates route "horizont", window 0, suffix "horizont": allowed iff CRC32 % 10 == 0. */
	bool IsHorizonGiantAllowedForDay(const FString& MapKey, int32 GameDay);

	/** Returns the built-in Clemency ambient traffic corridors (Post Relief wall, Gratitude Road crane, ridge ferry, horizon). */
	const TArray<FOutpostAmbientRouteDef>& GetDefaultClemencyRoutes();

	/** Finds a route definition by RouteId. */
	const FOutpostAmbientRouteDef* FindRouteDef(FName RouteId);

	/** Computes the allowed near/far traffic counts based on unlock stage, combat, suppression and quality tier. */
	FOutpostAmbientTrafficBudget EvaluateTrafficBudget(
		uint8 UnlockStage,
		bool bTrafficSuppressedGlobally,
		bool bViewerInNest,
		bool bViewerInNormalCombat,
		int32 QualityTierIndex);

	/** Builds deterministic scheduled flights for a given (MapKey, GameDay, Route, WindowIndex). */
	void BuildScheduledFlightsForWindow(
		const FString& MapKey,
		int32 GameDay,
		const FOutpostAmbientRouteDef& Route,
		int32 WindowIndex,
		double WindowStartServerTime,
		uint8 UnlockStage,
		TArray<FOutpostAmbientDroneFlightState>& OutFlights);

	/** Evaluates exact world pose & cargo visibility at ServerTimeSeconds (identical on server, clients and late joiners). */
	FOutpostAmbientFlightSample EvaluateFlightTransform(const FOutpostAmbientDroneFlightState& Flight, double ServerTimeSeconds);

	/** Parses Content/Data/himmel.json (jam/drohnen fefda57). Returns false cleanly when missing so placeholders remain active. */
	bool ParseSkyCatalogFile(const FString& FilePath, FOutpostSkyCatalog& OutCatalog, FString* OutError = nullptr);

	/** Resolves the (Id, Cargo) catalog lookup cargo key (D15_Towline swaps cargo_ore_pod <-> empty; giants carry built-in cargo). */
	FName ResolveSkyCargoKey(FName HullId, FName FlightCargoId, bool bShowingCargo);

	/** Looks up the far-sky mesh entry by composite key (Id, Cargo). */
	const FOutpostSkyMeshEntry* FindSkyMeshEntry(const FOutpostSkyCatalog& Catalog, FName HullId, FName FlightCargoId, bool bShowingCargo);

	/** Converts a relative FBX path from himmel.json (e.g. "Towline/SM_TW_Sky.fbx") into candidate imported /Game/... asset paths. */
	void ResolveSkyAssetCandidatePaths(const FString& RelativeFbxPath, TArray<FString>& OutAssetPaths);

	/** Computes actor-relative light position: lights_cm[LightIndex] + offset_cm (per flotte.md). */
	FVector ComputeSkyLightActorRelativePos(const FOutpostSkyMeshEntry& Entry, int32 LightIndex);
}

/**
 * Lightweight replicated actor distributing the server's ambient drone flight plan to all clients and late joiners.
 * Spawns zero meshes or lights on its own; dedicated server pays zero visual cost.
 */
UCLASS()
class AOutpostAmbientDroneRelay : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAmbientDroneRelay();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static AOutpostAmbientDroneRelay* Find(const UWorld* World);

	void SetPlanSnapshotOnServer(const FOutpostAmbientDronePlanSnapshot& InSnapshot);
	const FOutpostAmbientDronePlanSnapshot& GetPlanSnapshot() const { return PlanSnapshot; }

private:
	UPROPERTY(Replicated)
	FOutpostAmbientDronePlanSnapshot PlanSnapshot;
};

/**
 * Purely client-local visual representation of one ambient background drone.
 * Strictly no collision, no aim assist, no health, no loot, no combat audio, no quest markers, no serum flow.
 * Uses /Game/Drone/SK_Rescue as temporary near placeholder with closed-ring fallback and two steady amber lights.
 */
UCLASS()
class AOutpostAmbientDroneVisual : public AActor
{
	GENERATED_BODY()

public:
	AOutpostAmbientDroneVisual();

	void ConfigureVisual(const FOutpostAmbientDroneFlightState& Flight, const FOutpostSkyCatalog* SkyCatalog = nullptr);
	void ApplySample(const FOutpostAmbientFlightSample& Sample, const FOutpostSkyCatalog* SkyCatalog = nullptr);

	int32 GetFlightId() const { return BoundFlightId; }
	bool IsShowingCargo() const { return bShowingCargoVisual; }
	bool IsUsingPlaceholderRescueMesh() const { return ImportedMesh != nullptr; }
	bool IsUsingSkyCatalogMesh() const { return SkyStaticMesh != nullptr; }
	int32 GetAmberLightCount() const { return AmberLights.Num(); }

private:
	void ClearVisualComponents();
	void BuildVisualsForKind(EOutpostAmbientDroneVisualKind Kind);
	bool TryAttachSkyCatalogMesh(const FOutpostAmbientDroneFlightState& Flight, const FOutpostSkyCatalog& SkyCatalog);
	UStaticMesh* TryLoadSkyStaticMesh(const FOutpostSkyMeshEntry& Entry) const;
	bool TryAttachRescuePlaceholderMesh();
	void BuildClosedRingFallback(float RingRadiusCm, float BodyScale);
	void BuildHorizonGiantSilhouette(bool bWing32m);
	void AttachTwoSteadyAmberLights(float HalfSpanCm, float ZOffsetCm, float Intensity, float AttenuationRadiusCm);
	void AttachTwoSteadyAmberLightsAtPositions(const TArray<FVector>& LocalPositions, const FLinearColor& Color, float DotRadiusCm, float Intensity, float AttenuationRadiusCm);
	void AttachCargoCrateVisual(float ZOffsetCm, const FVector& BoxSizeCm);

	UPROPERTY() TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SkyStaticMesh;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ImportedMesh;
	UPROPERTY() TObjectPtr<UAnimSequence> HoverAnim;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CargoMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GeneratedMeshes;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> AmberLights;

	int32 BoundFlightId = 0;
	FName BoundHullId = NAME_None;
	FName BoundCargoId = NAME_None;
	EOutpostAmbientDroneVisualKind BuiltKind = EOutpostAmbientDroneVisualKind::NearPlaceholder;
	bool bVisualsBuilt = false;
	bool bShowingCargoVisual = false;
	bool bSkyMeshIncludesBuiltInCargo = false;
};

/**
 * World subsystem running the shared deterministic ambient drone traffic plan (server)
 * and syncing purely visual, zero-collision placeholder traffic (clients / standalone).
 * Dedicated servers never spawn AOutpostAmbientDroneVisual actors.
 */
UCLASS()
class UOutpostAmbientDroneSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UOutpostAmbientDroneSubsystem* Find(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	/** Returns the authoritative (server) or replicated (client) current flight plan snapshot. */
	const FOutpostAmbientDronePlanSnapshot& GetCurrentPlanSnapshot() const;

	/** Forces a deterministic simulation step at an explicit server timestamp (primarily for automated tests). */
	void StepTrafficForTest(double ExplicitServerTimeSeconds, int32 ExplicitGameDay, uint8 ExplicitUnlockStage, bool bSuppressGlobally, bool bViewerInNest, bool bViewerInCombat, int32 QualityTierIndex = 2);

	int32 GetActiveVisualDroneCount() const { return VisualActorsByFlightId.Num(); }
	void GetActiveVisualDrones(TArray<AOutpostAmbientDroneVisual*>& OutVisuals) const;

	void SetMapKey(const FString& InMapKey) { MapKey = InMapKey; }
	const FString& GetMapKey() const { return MapKey; }

private:
	double ResolveServerTimeSeconds() const;
	uint8 ResolveUnlockStageOnServer() const;
	bool ResolveGlobalSuppressionOnServer() const;
	void ResolveLocalViewerContext(bool& bOutInNest, bool& bOutInNormalCombat, int32& OutQualityTier) const;

	void UpdateServerPlan(double ServerNow, int32 GameDay, uint8 UnlockStage, bool bSuppressGlobally);
	void SyncClientVisuals(double ServerNow, const FOutpostAmbientDronePlanSnapshot& Plan, bool bViewerInNest, bool bViewerInCombat, int32 QualityTier);
	void EnsureSkyCatalogLoaded();
	void DestroyAllVisuals();

	UPROPERTY() TWeakObjectPtr<AOutpostAmbientDroneRelay> RelayActor;
	UPROPERTY() TMap<int32, TObjectPtr<AOutpostAmbientDroneVisual>> VisualActorsByFlightId;

	FOutpostSkyCatalog SkyCatalog;
	bool bSkyCatalogAttempted = false;
	FString MapKey = TEXT("clemency_post_relief");
	FOutpostAmbientDronePlanSnapshot ServerPlan;
	TMap<FName, int32> LastScheduledWindowByRoute;
	int32 LastHorizonEvaluatedDay = -1;
	int32 LastPlanDay = -1;
	uint8 LastUnlockStage = 0;
	bool bLastSuppressedGlobally = false;
	double PlanStartWallServerTime = -1.0;
	bool bTestOverrideActive = false;
};
