#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutpostScene.generated.h"

class AOutpostQuestState;
class UHierarchicalInstancedStaticMeshComponent;
class ULocalFogVolumeComponent;
class ULocalLightComponent;
class UPointLightComponent;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FOutpostGrayboxBox;

/** Replicated state of the central courtyard (only one of the three lists is loaded at a time). */
UENUM()
enum class EOutpostCourtyardState : uint8
{
	Ruine = 0,
	Vorposten = 1,
	Fertig = 2,
};

/** Replicated visibility override for a named scene switch (e.g. uhrfeder, zeichen, bolzen, uhrlicht, bruch). */
USTRUCT()
struct FOutpostSceneSwitchState
{
	GENERATED_BODY()

	UPROPERTY() FName SwitchName = NAME_None;
	UPROPERTY() bool bVisible = true;
};

/** One placement entry parsed from szene.json, hoehle.json, raeumer.json, zustaende/<state>.json or A1.json. */
struct FOutpostSceneInstance
{
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator; // Pitch, Yaw, Roll in degrees (Unreal order)
	FVector Scale = FVector::OneVector;
	FName Zone = NAME_None;
	FName SwitchName = NAME_None;
	FName MaterialOverride = NAME_None;
	bool bUseUCX = false;
	bool bHasHiddenField = false;
	bool bHidden = false;
	bool bHasOpenCm = false;
	FVector OpenCm = FVector::ZeroVector;
	int32 MinLOD = 0;
	int32 ParentIndex = INDEX_NONE;
	float StartDistanceCm = 0.f;
	float PhaseRad = 0.f;
	float OscillateRollDeg = 0.f;
	bool bHasStartDistance = false;
	bool bHasPhaseRad = false;
};

struct FOutpostSceneMotionDef
{
	FName Mesh = NAME_None;
	FVector PivotCm = FVector::ZeroVector;
	float DegreesPerSecond = 0.f;
	float PeriodSeconds = 0.f;
};

struct FOutpostSceneAssemblyRef
{
	FString Source;
	FVector PosCm = FVector::ZeroVector;
	float Yaw = 0.f;
};

struct FOutpostSceneA1Fixed
{
	bool bValid = false;
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	float Roll = 0.f;
	float CutRadiusCm = 0.f;
};

struct FOutpostSceneLightDef
{
	FVector PosCm = FVector::ZeroVector;
	FVector AimCm = FVector::ZeroVector;
	FLinearColor ColorLinear = FLinearColor::White;
	float PowerW = 0.f;
	float RangeCm = 0.f;
	float DiameterCm = 0.f;

	// W3 per-lamp point/spot light fields (optional; absent in legacy entries).
	FName Kind = NAME_None;        // "point", "spot", or empty (legacy powerW)
	FName Source = NAME_None;      // e.g. "Kerze", "Wandfuge", "Feldlicht", "Fahrlicht"
	FName SwitchName = NAME_None;  // optional switch name (e.g. "uhrlicht")
	float IntensityCd = 0.f;       // Candela intensity for kind == "point" (inverse-squared falloff)
	float MaxDrawCm = 0.f;         // MaxDrawDistance in cm with soft fade
	int32 OwnerIndex = INDEX_NONE; // 0-based index into File.Instances
	bool bHasHiddenField = false;
	bool bHidden = false;
	float ConeRadians = 0.f;       // Full opening angle in radians for kind == "spot"
	float Blend = 0.f;             // Spot soft edge blend [0..1]

	bool IsW3PointLight() const { return Kind == TEXT("point") && IntensityCd > 0.f; }
	bool IsSpotLight() const { return Kind == TEXT("spot"); }
};

struct FOutpostSceneClockFaceDef
{
	int32 DialIndex = INDEX_NONE;
	int32 MinuteIndex = INDEX_NONE;
	int32 HourIndex = INDEX_NONE;
};

/** K1 data-driven world event parsed from World/core.json (no hardcoded event names). */
struct FOutpostCoreEventDef
{
	FName Name = NAME_None;
	TArray<FName> Hide;
	TArray<FName> Show;
	TArray<FName> ExternalHide;
	TArray<FName> ExternalShow;
};

/** K1 courtyard phase switch set parsed from World/core.json (e.g. vorposten, fertig). */
struct FOutpostCorePhaseDef
{
	FName PhaseName = NAME_None;
	TArray<FName> Hide;
	TArray<FName> Show;
};

/** K1 turret/mechanism articulation parsed from World/core.json. */
struct FOutpostCoreArticulationDef
{
	FName Station = NAME_None;
	int32 YawIndex = INDEX_NONE;
	int32 PitchIndex = INDEX_NONE;
	FVector2D YawLimitsDeg = FVector2D(-65.0, 65.0);
	FVector2D PitchLimitsDeg = FVector2D(-8.0, 20.0);
	FName Unlock = NAME_None;
};

/** One linear keyframe on a K1 timed-track event (e.g. h8_brood_release: 17 keys, cm & UE deg, no physics/collision). */
struct FOutpostTimedTrackKey
{
	float TimeSec = 0.f;
	FVector PosCm = FVector::ZeroVector;
	float Pitch = 0.f;
	float Yaw = 0.f;
	float Roll = 0.f;
};

/** One falling/animated piece track parsed from World/core.json events.<name>.tracks[]. */
struct FOutpostTimedTrackDef
{
	int32 SourceIndex = INDEX_NONE;   // index in brut/hoehle.json
	int32 InstanceIndex = INDEX_NONE; // index in merged bastion/szene.json (flying piece)
	int32 GroundIndex = INDEX_NONE;   // index in merged bastion/szene.json (settled ground pile)
	TArray<FOutpostTimedTrackKey> Keys;
};

/** Switch & intact-arch visibility state for reset / release / after phases of a timed-track event. */
struct FOutpostTimedEventPhaseDef
{
	bool bIntact = true;
	TArray<FName> Show;
	TArray<FName> Hide;
};

/** Data-driven timed-track event (e.g. h8_brood_release) parsed from World/core.json. */
struct FOutpostTimedTrackEventDef
{
	FName Name = NAME_None;
	float DurationSec = 0.f;
	TArray<int32> CaveIndices;      // indices in brut/hoehle.json (e.g. 133..136)
	TArray<int32> CaveLightIndices; // light indices in brut/hoehle.json (e.g. 50..73)
	FOutpostTimedEventPhaseDef ResetState;
	FOutpostTimedEventPhaseDef ReleaseState;
	FOutpostTimedEventPhaseDef AfterState;
	TArray<FOutpostTimedTrackDef> Tracks;
};

enum class EOutpostTimedTrackPhase : uint8
{
	Reset = 0,
	Release = 1,
	After = 2,
};

/** Pure sampled result matching art-source/world/ring_state.py::sample(event, seconds). */
struct FOutpostTimedTrackSampleResult
{
	EOutpostTimedTrackPhase Phase = EOutpostTimedTrackPhase::Reset;
	bool bIntact = true;
	TArray<FName> ShowSwitches;
	TArray<FName> HideSwitches;
	TMap<int32, bool> InstanceVisibility; // merged bastion/szene.json index -> visible
	TMap<int32, FTransform> FlyingPoses;  // flying instanceIndex -> interpolated world transform
};

/** Data-driven rising smoke plume parsed from World/core.json effects.<name> (baseCm/topCm/radiusCm). */
struct FOutpostCoreSmokeEffectDef
{
	FName Name = NAME_None;
	FVector BaseCm = FVector::ZeroVector;
	FVector TopCm = FVector::ZeroVector;
	float RadiusCm = 200.f;
};

/** Data-driven moving switch effect parsed from World/core.json effects.<switchName> (speedCmS/durationSec). */
struct FOutpostCoreMovingSwitchEffectDef
{
	FName SwitchName = NAME_None;
	float SpeedCmS = 0.f;
	float DurationSec = 0.f;
};

/** Merged contents of World/core.json across all installed core kits (e.g. service, altar, passage, outlook, ringfall, props). */
struct FOutpostCoreConfig
{
	TMap<FName, FOutpostCoreEventDef> Events;
	TMap<FName, FOutpostTimedTrackEventDef> TimedTrackEvents;
	TMap<FName, FOutpostCorePhaseDef> Phases;
	TArray<FOutpostCoreArticulationDef> Articulations;
	TArray<FOutpostCoreSmokeEffectDef> SmokeEffects;
	TMap<FName, FOutpostCoreMovingSwitchEffectDef> MovingSwitchEffects;
	bool bHasFallbackCm = false;
	FVector FallbackCm = FVector::ZeroVector;
};

struct FOutpostSceneFile
{
	FString SectionName;
	bool bUseFbxCollisionByDefault = false;
	TArray<FOutpostSceneInstance> Instances;
	TArray<FName> ReplaceCollisionZones;
	TSet<FName> NonBlockingMeshes;
	TMap<FName, TArray<float>> LodDistanceCm;
	TMap<FName, FOutpostSceneMotionDef> MotionByMesh;
	TArray<FOutpostSceneAssemblyRef> Assemblies;
	FOutpostSceneA1Fixed A1Fixed;
	TArray<FOutpostSceneLightDef> Lights;
	TArray<FOutpostSceneClockFaceDef> ClockFaces;
};

struct FOutpostPlantPartDef
{
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	FVector Scale = FVector::OneVector;
};

struct FOutpostPlantSpeciesDef
{
	FName SpeciesName = NAME_None;
	float HeightCm = 100.f;
	FName FarMesh = NAME_None;
	TArray<FOutpostPlantPartDef> Parts;
};

struct FOutpostPlantCatalog
{
	TMap<FName, FOutpostPlantSpeciesDef> Species;
};

/** One member inside a Kernflecken.json patch template. */
struct FOutpostKernPatchMember
{
	FName Mesh = NAME_None;
	float EastCm = 0.f;
	float SouthCm = 0.f;
	int32 ScalePermille = 1000;
	float YawDeg = 0.f;
	int32 MinTier = 0;
};

/** One template entry in Kernflecken.json (members + optional far silhouette SM_Insel_*). */
struct FOutpostKernPatchTemplate
{
	int32 RangeIndex = 0;
	FName FarMesh = NAME_None;
	TArray<FOutpostKernPatchMember> Members;
};

/** One ground patch placement row in Kernflecken.json (with groundCm & memberDeltaCm from stage_scene.py). */
struct FOutpostKernPatchRow
{
	float EastCm = 0.f;
	float SouthCm = 0.f;
	int32 TemplateIndex = INDEX_NONE;
	float YawDeg = 0.f;
	float GroundCm = 0.f;
	TArray<float> MemberDeltaCm;
};

/** Compact dynamic ground-cover dataset from Plants/Kernflecken.json. */
struct FOutpostKernPatchesFile
{
	TArray<FVector> RangeM; // (tier0, tier1, tier2) in meters
	TArray<FVector> FarM;   // (tier0, tier1, tier2) in meters; 0 disables far mesh
	TArray<FOutpostKernPatchTemplate> Templates;
	TArray<FOutpostKernPatchRow> Rows;

	static float GetTierMeters(const FVector& TierVec, int32 QualityTier)
	{
		if (QualityTier <= 0) { return static_cast<float>(TierVec.X); }
		if (QualityTier == 1) { return static_cast<float>(TierVec.Y); }
		return static_cast<float>(TierVec.Z);
	}
};

/** Local child part (canopy piece or attachment socket) in Baumgruppen.json forms. */
struct FOutpostKernTreePart
{
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	FVector Scale = FVector::OneVector;
};

/** Per-LOD canopy selection & attachment triangle budget in Baumgruppen.json. */
struct FOutpostKernTreeLevel
{
	TMap<FName, int32> CanopyLodByMesh;
	TSet<int32> OmitIndices;
	int32 AttachmentBudget = 0;
};

/** Tree attachment (Aufsitzer) socket table & distance/budget rules from Baumgruppen.json. */
struct FOutpostKernTreeGrowth
{
	TArray<FOutpostKernTreePart> Sockets;
	FVector DistanceCm = FVector(90.0, 340.0, 900.0); // near, middle, far
	int32 MaxLod0 = 1;
	int32 TriangleLimit = 0;
	TMap<FName, TArray<int32>> Costs;
};

/** One tree form definition in Baumgruppen.json (wood + canopy + levels + growth). */
struct FOutpostKernTreeForm
{
	TArray<FName> Wood;
	TArray<FOutpostKernTreePart> Canopy;
	TArray<FOutpostKernTreeLevel> Levels;
	FOutpostKernTreeGrowth Growth;
};

/** One tree/grove placement in Baumgruppen.json. */
struct FOutpostKernTreeInstance
{
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	FVector Scale = FVector::OneVector;
	FName Zone = NAME_None;
	TArray<int32> SocketIndices;
};

/** Dynamic tree & attachment dataset from Plants/Baumgruppen.json. */
struct FOutpostKernTreesFile
{
	TArray<FOutpostKernTreeInstance> Instances;
	TMap<FName, FOutpostKernTreeForm> Forms;
	TArray<float> LodDistanceCm;
};

/** Soft mist band parsed from Plants/Nebel.json. */
struct FOutpostFogBandDef
{
	FVector PosCm = FVector::ZeroVector;
	FVector RadiusCm = FVector(500.f, 500.f, 500.f);
	FLinearColor ColorLinear = FLinearColor(0.5f, 0.35f, 0.25f, 1.f);
	float PeakOpacity = 0.1f;
};

/** One evaluated dynamic Kernwald instance ready for HISM batching. */
struct FOutpostKernEvaluatedInstance
{
	FName Mesh = NAME_None;
	FTransform Transform = FTransform::Identity;
	int32 MinLOD = 0;
	bool bCastShadow = false;
	uint8 Priority = 1; // 0 = trees/wood/canopy, 1 = near ground patches, 2 = far islands
};

/** Ordered fallback degradation stages when frame time exceeds target (preserves trunks & paths). */
UENUM()
enum class EOutpostKernDegradeStage : uint8
{
	None = 0,
	DropAttachmentsAndTrimFog = 1,
	ShortenFarSilhouettes = 2,
	LowerGroundPatchTier = 3,
	TightenTreeLods = 4
};

/** 2D spatial grid indexing Kernflecken.json rows into fixed cells (e.g. 40 m x 40 m) so walking never scans 44k rows. */
struct FOutpostKernPatchSpatialGrid
{
	float CellSizeCm = 4000.f;
	TMap<FIntPoint, TArray<int32>> Cells;
	FVector MaxVisibleRadiusCmPerTier = FVector::ZeroVector;
	int32 IndexedRowCount = 0;

	void Reset();
	void BuildFrom(const FOutpostKernPatchesFile& File, float InCellSizeCm = 4000.f);
	float GetMaxVisibleRadiusCm(int32 QualityTier) const;
	int32 QueryCandidateRows(const FVector& CameraPosCm, float MaxRadiusCm, TArray<int32>& OutRowIndices) const;
};

/** One roadside grass tuft parsed from the optional "verge" list in Plants/Wege.json (jam/pflanzen 183cb813). */
struct FOutpostKernVergeTuft
{
	FName Mesh = NAME_None;
	FVector PosCm = FVector::ZeroVector;
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	FVector Scale = FVector::OneVector;
	FName Zone = FName(TEXT("wegsaum"));
};

/** Optional roadside verge tufts / path-and-slope shrubs + per-tier horizontal LOD/cull thresholds (m) from Plants/Wege.json. */
struct FOutpostKernVergeData
{
	TArray<FOutpostKernVergeTuft> Tufts;
	/** Per quality tier (0=Low, 1=Medium, 2=High): (LOD0->1 m, LOD1->2 m, cull m). Default verge: [6,14,32], [9,23,48], [12,32,72]. */
	FVector LodThresholdsM[3] = {
		FVector(6.0, 14.0, 32.0),
		FVector(9.0, 23.0, 48.0),
		FVector(12.0, 32.0, 72.0)
	};
	bool bHasVergeArray = false;

	static FOutpostKernVergeData MakeShrubDefaults()
	{
		FOutpostKernVergeData D;
		// Default brush_lod from origin/jam/pflanzen@4f88ccb (trackside.py): [[7, 21, 75], [10, 32, 118], [14, 45, 165]]
		D.LodThresholdsM[0] = FVector(7.0, 21.0, 75.0);
		D.LodThresholdsM[1] = FVector(10.0, 32.0, 118.0);
		D.LodThresholdsM[2] = FVector(14.0, 45.0, 165.0);
		return D;
	}

	const FVector& GetThresholdsM(int32 QualityTier) const
	{
		return LodThresholdsM[FMath::Clamp(QualityTier, 0, 2)];
	}
};

/** 2D spatial grid indexing Wege.json "verge" grass tufts into 20 m x 20 m cells for O(local) culling & LOD selection. */
struct FOutpostKernVergeSpatialGrid
{
	float CellSizeCm = 2000.f;
	TMap<FIntPoint, TArray<int32>> Cells;
	int32 IndexedTuftCount = 0;

	void Reset();
	void BuildFrom(const FOutpostKernVergeData& Data, float InCellSizeCm = 2000.f);
	int32 QueryCandidateTufts(const FVector& CameraPosCm, float MaxRadiusCm, TArray<int32>& OutIndices) const;
};

/** Telemetry snapshot produced per Kernwald evaluation (used for performance logging & 5-route tests). */
struct FOutpostKernEvalStats
{
	int32 QualityTier = 1;
	EOutpostKernDegradeStage DegradeStage = EOutpostKernDegradeStage::None;
	int32 VisibleTrees = 0;
	int32 VisibleTreeParts = 0;
	int32 VisibleAttachments = 0;
	int32 VisibleNearGroups = 0;
	int32 VisibleNearPlants = 0;
	int32 VisibleFarGroups = 0;
	int32 VisibleVergeTufts = 0;
	int32 VisibleShrubs = 0;
	int32 SpatialCellsVisited = 0;
	int32 SpatialCandidateGroups = 0;

	int32 TotalVisiblePlants() const { return VisibleTrees + VisibleNearPlants + VisibleFarGroups + VisibleVergeTufts + VisibleShrubs; }
};

/** Pure, unit-testable scene parsing, transform, LOD and door-mapping helpers. */
namespace OutpostSceneRules
{
	/** Builds an Unreal transform applying local Scale first, then Pitch/Yaw/Roll rotation, then PosCm. */
	FTransform ComputeInstanceTransform(const FVector& PosCm, const FRotator& Rotation, const FVector& Scale);

	/** Composes a local assembly part transform relative to its parent assembly marker transform. */
	FTransform ComposeAssemblyTransform(const FTransform& MarkerWorldTransform, const FTransform& LocalPartTransform);

	/** Counts exceeded lodDistanceCm thresholds, clamps to [MinLOD, MaxAvailableLod]. */
	int32 ComputeEffectiveLod(float DistanceCm, const TArray<float>& LodDistancesCm, int32 MinLOD, int32 MaxAvailableLod = 2);

	/** Maps a courtyard SM_Hoch_Tuer world position to its gate barrier id (sperre_osttor, sperre_suedtor, sperre_dach). */
	FName ResolveCourtyardDoorGateId(const FVector& DoorPosCm);

	/** Maps any scene instance (courtyard doors, cave SM_Brut_Ei eggs, or gate-zoned doors) to its AOutpostGate id. */
	FName ResolveSceneDoorGateId(FName MeshName, FName Zone, const FVector& WorldPosCm, bool bIsCourtyard, bool bZoneIsGate);

	/** Deterministic local rotation angle in degrees from shared server world time. */
	float ComputeOrbitAngleDegrees(double ServerWorldTimeSeconds, float DegreesPerSecond);

	/** Deterministic per-candle phase in radians derived from world position (independent even on shared holders). */
	float ComputeCandlePhaseRad(const FVector& WorldPosCm);

	/** Gentle organic candle flicker multiplier in [0.88, 1.12] (client visual only, zero gameplay/network impact). */
	float ComputeCandleFlickerFactor(double TimeSeconds, float PhaseRad);

	/** Deterministic local roll oscillation angle in degrees for K1 oscillateRollDeg parts (e.g. flags/lamps during music). */
	float ComputeOscillateRollDegrees(double TimeSeconds, float AmplitudeDeg, float PhaseRad);

	/** Parses World/core.json (merged across all core kits; no hardcoded event names). */
	bool ParseCoreFile(const FString& FilePath, FOutpostCoreConfig& OutConfig, FString* OutError = nullptr);

	/** Maps a courtyard state enum to its lowercase JSON phase key ("ruine", "vorposten", "fertig"). */
	FName CourtyardStateToPhaseName(EOutpostCourtyardState State);

	/** Maps a mesh asset name (SM_*, SM_P_*, SM_F_*, SM_A1_*, SM_Totholz) to its UE /Game/World/... asset path. */
	FString ResolveMeshAssetPath(FName MeshName);

	/** Maps a combined modular plant species name (e.g. SM_Schirmbaum_1800) to /Game/World/Plants/Species/<Name>. */
	FString ResolveSpeciesAssetPath(FName SpeciesName);

	/** Reads model collision hull counts (mesh -> hull count) from a models.json / meshes.json metadata file. */
	bool ParseCollisionCounts(const FString& MetadataJsonPath, TMap<FName, int32>& OutCounts);

	/**
	 * Splits a tilted/axis-aligned floor box into up to 4 seamless surrounding pieces leaving a square
	 * cutout of half-extent CutRadiusCm around CutoutWorldPos. Returns false if the cutout does not intersect Box.
	 */
	bool SplitBoxAroundCutout(
		const FOutpostGrayboxBox& Box,
		const FVector& CutoutWorldPos,
		float CutRadiusCm,
		TArray<FOutpostGrayboxBox>& OutPieces);

	/** Parses a scene JSON file (landing/bastion/descent szene.json, zustaende/<state>.json, brut/hoehle.json, raeumer.json, kern.json). */
	bool ParseSceneFile(const FString& FilePath, bool bUseFbxCollisionByDefault, FOutpostSceneFile& OutFile, FString* OutError = nullptr);

	/** Parses A1/A1.json (array of 8 local tree part placements). */
	bool ParseA1File(const FString& FilePath, TArray<FOutpostSceneInstance>& OutInstances, FString* OutError = nullptr);

	/** Parses plants.json and optional variants.json into a combined catalog of all 140 modular plant species. */
	bool ParsePlantCatalog(const FString& PlantsJsonPath, const FString& VariantsJsonPath, FOutpostPlantCatalog& OutCatalog, FString* OutError = nullptr);

	/** Parses Plants/Kernflecken.json (patch templates, tier rangeM/farM tables, rows with groundCm & memberDeltaCm). */
	bool ParseKernPatchesFile(const FString& FilePath, FOutpostKernPatchesFile& OutFile, FString* OutError = nullptr);

	/** Parses Plants/Baumgruppen.json (tree placements, forms, levels, canopy and attachment growth rules). */
	bool ParseKernTreesFile(const FString& FilePath, FOutpostKernTreesFile& OutFile, FString* OutError = nullptr);

	/** Parses Plants/Nebel.json (21 soft ground mist bands). */
	bool ParseFogBandsFile(const FString& FilePath, TArray<FOutpostFogBandDef>& OutBands, FString* OutError = nullptr);

	/** Mirror-aware tree->child composition matching art-source/plants/hain/stage_scene.py::compose. */
	FTransform ComposeKernTreeChild(const FOutpostKernTreeInstance& Tree, const FOutpostKernTreePart& Child);

	/** Transforms a world camera point into tree-local centimetres (inverse of ComposeKernTreeChild). */
	FVector WorldToKernTreeLocal(const FOutpostKernTreeInstance& Tree, const FVector& WorldPosCm);

	/** Selects per-socket attachment LODs (-1 = hidden) matching art-source/plants/schirm/distance.py::choose. */
	void ChooseKernAttachments(
		const FOutpostKernTreeGrowth& Growth,
		const TArray<int32>& SocketIndices,
		const FVector& LocalCameraCm,
		int32 WoodLod,
		int32 AttachmentBudget,
		TArray<int32>& OutLevels);

	/** Evaluates all Baumgruppen.json trees, canopies and attachments for CameraPosCm. */
	void EvaluateKernTrees(
		const FOutpostKernTreesFile& File,
		const FVector& CameraPosCm,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances);

	/** Evaluates all Kernflecken.json patches for horizontal distance to CameraPosCm and QualityTier (0..2). */
	void EvaluateKernPatches(
		const FOutpostKernPatchesFile& File,
		const FVector& CameraPosCm,
		int32 QualityTier,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances);

	/** Maps UOutpostQualitySubsystem tier (0=Low, 1=Medium, 2=High, 3=VeryHigh) to Kernwald tier (0..2). */
	int32 MapOutpostQualityTierToKernTier(int32 QualityTierIndex);

	/** Advances frame-rate degradation stage with hysteresis (degrades after 3s over target, recovers after 8s under target). */
	EOutpostKernDegradeStage StepKernDegradeStage(
		EOutpostKernDegradeStage Current,
		float DeltaSeconds,
		float AvgFrameMs,
		float TargetFrameMs,
		bool bAutoScaleReduced,
		float& InOutOverBudgetSeconds,
		float& InOutUnderBudgetSeconds);

	/** Evaluates Baumgruppen.json trees respecting EOutpostKernDegradeStage (drops attachments first, tightens LODs last). */
	void EvaluateKernTreesWithDegrade(
		const FOutpostKernTreesFile& File,
		const FVector& CameraPosCm,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats = nullptr);

	/** Spatial-grid Kernflecken.json evaluation: queries only nearby cells, never duplicates or misses a group, respects DegradeStage. */
	void EvaluateKernPatchesSpatial(
		const FOutpostKernPatchesFile& File,
		const FOutpostKernPatchSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats = nullptr);

	/**
	 * Parses optional Kernwald path/walkway parts (Plants/Wege.json or World/wege.json); collision ONLY where useUCX/collision is true.
	 * Also reads optional "verge"/"vergeLodM" and "shrubs"/"shrubLodM" distance thresholds (m) when present; works identically without them.
	 */
	bool ParseKernPathsFile(
		const FString& FilePath,
		FOutpostSceneFile& OutFile,
		FString* OutError = nullptr,
		FOutpostKernVergeData* OutVergeData = nullptr,
		FOutpostKernVergeData* OutShrubData = nullptr);

	/** Evaluates roadside verge LOD (0, 1, 2) or -1 (culled beyond ThresholdsM.Z = 32/48/72 m) from horizontal distance in meters. */
	int32 ComputeVergeLod(double HorizontalDistM, const FVector& ThresholdsM);

	/** Evaluates path/slope shrub LOD (0, 1, 2 clamped to [0, MaxAvailableLod], or -1 beyond ThresholdsM.Z) from horizontal distance in meters. */
	int32 ComputeShrubLod(double HorizontalDistM, const FVector& ThresholdsM, int32 MaxAvailableLod = 2);

	/** Spatial-grid evaluation of Wege.json "verge" grass tufts with horizontal LOD & culling beyond 32/48/72 m per tier. */
	void EvaluateKernVergeSpatial(
		const FOutpostKernVergeData& Data,
		const FOutpostKernVergeSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats = nullptr);

	/**
	 * Spatial-grid evaluation of Wege.json "shrubs" (pfadsaum & hang, jam/pflanzen@4f88ccb) with horizontal LOD & culling.
	 * Models with only one LOD (MaxAvailableLod == 0) always stay at LOD0 until culled beyond ThresholdsM.Z.
	 */
	void EvaluateKernShrubsSpatial(
		const FOutpostKernVergeData& Data,
		const FOutpostKernVergeSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats = nullptr,
		const TMap<FName, int32>* MeshMaxLodMap = nullptr);

	/** Fast deterministic hash over an HISM bucket's transforms so unchanged buckets skip ClearInstances/AddInstances. */
	uint64 ComputeKernBucketHash(const TArray<FTransform>& Transforms);

	/** Parses a courtyard state string ("ruine", "vorposten", "fertig"). */
	bool ParseCourtyardState(const FString& Value, EOutpostCourtyardState& OutState);

	/** Returns the relative path under Content/Data/World/ for a courtyard state. */
	FString CourtyardStateJsonPath(EOutpostCourtyardState State);

	/** Deterministic linear pose/visibility sampler matching art-source/world/ring_state.py::sample(event, seconds). */
	void SampleTimedTrackEvent(
		const FOutpostTimedTrackEventDef& Event,
		float ElapsedSeconds,
		FOutpostTimedTrackSampleResult& OutSample);
}

/**
 * Loads the real modular world scenes (landing, bastion, descent, active courtyard state, cave, raeumer, A1, plants).
 * Instantiates repeated static parts via HISM batches, keeps graybox collision where required by einbau.md,
 * falls back visibly to graybox blocks when an imported mesh asset is missing, and runs collision-only on dedicated servers.
 */
UCLASS(NotBlueprintable)
class AOutpostScene : public AActor
{
	GENERATED_BODY()

public:
	AOutpostScene();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Builds the static world sections and initial courtyard state, linking against graybox zone components and placeholder lights. */
	void InitializeScene(
		const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* InGrayboxZoneMeshes,
		EOutpostCourtyardState InitialCourtyardState,
		const TArray<TObjectPtr<UPointLightComponent>>* InGrayboxLights = nullptr);

	/** Replaces the active courtyard state (Ruine / Vorposten / Fertig), including its collision, doors, lights and rotating rings. */
	void SetCourtyardState(EOutpostCourtyardState NewState);
	EOutpostCourtyardState GetCourtyardState() const { return ActiveCourtyardState; }

	/** Locally applies visibility/collision for all scene parts tagged with SwitchName (called from GameState replication). */
	void ApplySwitchState(FName SwitchName, bool bVisible);

	/** Resets all scene switches, lights, core events, and timed-track states back to their initial load-time arrival state. */
	void ResetAllSwitchesToInitial();

	/** Returns true when SwitchName is currently locally overridden to visible in this scene. */
	bool HasLocalSwitchOverride(FName SwitchName) const { return SwitchVisibilityState.Contains(SwitchName); }

	/** K1: Applies a data-driven event from World/core.json locally (models + lights + articulation unlocks). Warns & returns false if unknown. */
	bool ApplyCoreEvent(FName EventName, bool bImmediate = true);

	/** K1: Server-authoritative event trigger replicating all resulting hide/show/external switches to clients and late joiners. */
	static bool TriggerCoreEventOnServer(UWorld* World, FName EventName);

	/** K1: Restores courtyard state + all completed core events immediately without replaying animations (save load / late join). */
	void ApplyCoreStateImmediate(const TArray<FName>& CompletedEvents, EOutpostCourtyardState CourtyardState);

	/** K1 (H8 ringfall & generic timed-track events): triggers live server-time-driven playback or immediate 'after' state. */
	bool TriggerTimedTrackEvent(FName EventName, bool bImmediate, double OverrideStartServerTime = -1.0);

	/** K1: Resets a timed-track event from any state (release or after) back to 'reset', cancelling any running motion. */
	bool ResetTimedTrackEvent(FName EventName);

	/** K1: Applies a timed-track event at an explicit ElapsedSeconds relative to release (<0 reset, [0..dur) release, >=dur after). */
	bool ApplyTimedTrackEventAtElapsed(FName EventName, float ElapsedSeconds);

	/** K1: Server-authoritative trigger/reset replicating exact server start timestamp for mid-fall late joiners. */
	static bool TriggerTimedTrackEventOnServer(UWorld* World, FName EventName);
	static bool ResetTimedTrackEventOnServer(UWorld* World, FName EventName);

	EOutpostTimedTrackPhase GetTimedTrackPhase(FName EventName) const;

	/** True when this scene owns real imported/registered timed-track meshes for EventName (suppresses boss placeholder cubes). */
	bool HasActiveTimedTrackMeshes(FName EventName) const;

	/** K1: Rotates an unlocked articulation station (clamped to yawLimits/pitchLimits). Returns false if unknown or still locked. */
	bool SetArticulationAngles(FName Station, float YawDeg, float PitchDeg, bool bImmediate = true);
	bool IsArticulationUnlocked(FName Station) const;

	/** K1: Enables or disables local longitudinal roll swinging for parts carrying oscillateRollDeg (e.g. speaker flags/lamps). */
	void SetCoreOscillationActive(bool bActive);
	bool IsCoreOscillationActive() const { return bCoreOscillationActive; }

	const FOutpostCoreConfig& GetCoreConfig() const { return CoreConfig; }
	bool HasCoreEventBeenApplied(FName EventName) const { return AppliedCoreEvents.Contains(EventName); }
	const TSet<FName>& GetAppliedCoreEvents() const { return AppliedCoreEvents; }

	/** Server API for quest/world scripts: switches the replicated courtyard state for all clients (including late joiners). */
	static bool SetCourtyardStateOnServer(UWorld* World, EOutpostCourtyardState NewState);

	/** Returns the current replicated courtyard state for World. */
	static EOutpostCourtyardState GetCourtyardState(const UWorld* World);

	/** Server API for quest/world scripts: toggles a named scene switch (uhrfeder, zeichen, bolzen, uhrlicht, bruch, ...) with replication. */
	static bool SetSceneSwitchOnServer(UWorld* World, FName SwitchName, bool bVisible);

	/** Returns whether a named scene switch is currently overridden to visible (defaults to false if unknown). */
	static bool IsSceneSwitchActive(const UWorld* World, FName SwitchName);

	/** Finds the active AOutpostScene in World, if present. */
	static AOutpostScene* FindScene(UWorld* World);

	/** Event animation handles exposed to AOutpostEvents (W2) so no duplicate meshes are spawned. */
	struct FClockHandHandle
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FQuat BaseQuat = FQuat::Identity;
		bool bIsMinute = true;
	};

	struct FRaeumerPartHandle
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FName MeshName = NAME_None;
		FTransform LocalTransform = FTransform::Identity;
		float StartDistanceCm = 0.f;
		float PhaseRad = 0.f;
	};

	struct FA1PartHandle
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FTransform BaseWorldTransform = FTransform::Identity;
	};

	UStaticMeshComponent* GetHatchComponent() const { return HatchComponent; }
	UStaticMeshComponent* GetClapperComponent() const { return ClapperComponent; }
	const FQuat& GetClapperBaseQuat() const { return ClapperBaseQuat; }
	const TArray<FClockHandHandle>& GetClockHands() const { return ClockHandHandles; }
	const FTransform& GetRaeumerMarkerTransform() const { return RaeumerMarkerTransform; }
	const TArray<FRaeumerPartHandle>& GetRaeumerParts() const { return RaeumerPartHandles; }
	const TArray<FA1PartHandle>& GetA1MovableParts() const { return A1MovablePartHandles; }

	/** Hides all scene components belonging to Zone (e.g. bodenplatte_porter on floor collapse) and optionally disables their collision. */
	void SetZoneSuppressed(FName Zone, bool bSuppressed, bool bDisableCollision);

	/** Synchronizes visible door meshes (and outer gate wings with openCm) to a gate barrier's open/closed state. */
	void SyncGateVisual(FName GateId, bool bOpen);

	/** Broadcast helper invoked by AOutpostGate whenever a barrier opens or closes. */
	static void NotifyGateStateChanged(UWorld* World, FName GateId, bool bOpen);

	/** Applies current visual mode (real vs. graybox comparison CVar). */
	void RefreshVisualMode();

	bool IsUsingRealVisuals() const { return bRealVisualsActive; }
	int32 GetLoadedMeshCount() const { return LoadedMeshCount; }
	int32 GetMissingMeshCount() const { return MissingMeshNames.Num(); }
	int32 GetHismBatchCount() const { return BaseHismComponents.Num() + CourtyardHismComponents.Num(); }
	int32 GetPitCutoutPieceCount() const { return PitCutoutPieces.Num(); }
	int32 GetTotalSceneLightCount() const { return BaseLights.Num() + CourtyardLights.Num(); }
	int32 GetVisibleSceneLightCount() const;
	int32 GetKernFogBandCount() const { return KernFogEntries.Num(); }
	bool IsKernForestDynamicActive() const { return bKernForestDynamicActive; }
	EOutpostKernDegradeStage GetActiveKernDegradeStage() const { return ActiveKernDegradeStage; }
	const FOutpostKernEvalStats& GetLastKernEvalStats() const { return LastKernEvalStats; }
	int32 GetPendingKernBucketUpdateCount() const { return PendingKernBucketUpdates.Num(); }
	int32 GetKernPathCollisionPartCount() const { return KernPathCollisionPartCount; }
	int32 GetKernPathVisualOnlyPartCount() const { return KernPathVisualOnlyPartCount; }
	int32 GetKernVergeTuftCount() const { return KernVergeData.Tufts.Num(); }
	int32 GetKernShrubCount() const { return KernShrubData.Tufts.Num(); }

	/** Test helpers (used by Outpost.Scene.PointLightsW3, CoreEventsK1 & KernForestDynamic without requiring imported .uassets). */
	void SpawnSectionLightsForTests(
		const FOutpostSceneFile& File,
		const FTransform& SectionTransform,
		const TMap<int32, UStaticMeshComponent*>& OwnerComponents);
	void SetGrayboxLightsForTests(const TArray<TObjectPtr<UPointLightComponent>>* InGrayboxLights, int32 FakeLoadedMeshCount);
	void RegisterCoreSetupForTests(
		const FOutpostCoreConfig& InConfig,
		const FOutpostSceneFile& File,
		const TMap<int32, UStaticMeshComponent*>& SpawnedComps);
	void RegisterTimedTrackSetupForTests(
		const FOutpostCoreConfig& InConfig,
		const TMap<int32, UStaticMeshComponent*>& BastionComps,
		const TMap<int32, UStaticMeshComponent*>& CaveComps,
		const TMap<int32, ULocalLightComponent*>& CaveLightComps,
		const TMap<FName, TArray<UStaticMeshComponent*>>& SwitchComps);
	void BuildKernFogBandsForTests(const TArray<FOutpostFogBandDef>& Bands);
	void SetKernForestForTests(const FOutpostKernTreesFile& InTrees, const FOutpostKernPatchesFile& InPatches);
	void StepKernForestUpdateForTests(const FVector& CameraPosCm, int32 QualityTier, bool bFlushAll);
	void FlushKernPendingUpdatesForTests(bool bFlushAll);
	const TArray<TObjectPtr<ULocalLightComponent>>& GetBaseLightsForTests() const { return BaseLights; }
	const TArray<TObjectPtr<ULocalFogVolumeComponent>>& GetKernFogComponentsForTests() const { return KernFogComponents; }
	void StepMovingSwitchEffectsForTest(float DeltaSeconds) { UpdateMovingSwitchEffects(DeltaSeconds); }
	bool IsMovingSwitchEffectActiveForTest(FName SwitchName) const;
	int32 GetSmokePlumeCountForTest() const { return SmokePlumes.Num(); }

private:
	struct FSingleComponentEntry
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FName Zone = NAME_None;
		FName SwitchName = NAME_None;
		bool bUseCollision = false;
		bool bLogicalVisible = true;
		bool bInitialLogicalVisible = true;
		bool bIsDoorVisual = false;
		int32 MinLOD = 0;
		TArray<float> LodDistances;
		int32 LastForcedLod = 0;
	};

	struct FHismComponentEntry
	{
		TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Mesh;
		FName Zone = NAME_None;
		bool bUseCollision = false;
	};

	struct FPlantLodEntry
	{
		FVector WorldPos = FVector::ZeroVector;
		FName Zone = NAME_None;
		int32 MinLOD = 0;
		TArray<float> LodDistances;
		TArray<TObjectPtr<UStaticMeshComponent>> NearVisuals;
		TArray<bool> NearHasCollision;
		TObjectPtr<UStaticMeshComponent> FarVisual;
		bool bShowingFar = false;
		bool bHasInitializedLod = false;
	};

	struct FDynamicDoorEntry
	{
		FName GateId = NAME_None;
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector ClosedPosCm = FVector::ZeroVector;
		FVector OpenPosCm = FVector::ZeroVector;
		bool bHasOpenPos = false;
		bool bUseCollision = false;
		bool bIsCourtyard = false;
	};

	struct FRotatingPartEntry
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FQuat BaseQuat = FQuat::Identity;
		float DegreesPerSecond = 0.f;
	};

	struct FOscillatingPartEntry
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FQuat BaseLocalQuat = FQuat::Identity;
		float AmplitudeDeg = 0.f;
		float PhaseRad = 0.f;
		FName SwitchName = NAME_None;
	};

	struct FArticulationRuntimeEntry
	{
		FOutpostCoreArticulationDef Def;
		TObjectPtr<UStaticMeshComponent> YawMesh;
		TObjectPtr<UStaticMeshComponent> PitchMesh;
		FQuat BaseYawLocalQuat = FQuat::Identity;
		FQuat BasePitchLocalQuat = FQuat::Identity;
		float CurrentYawDeg = 0.f;
		float CurrentPitchDeg = 0.f;
		float TargetYawDeg = 0.f;
		float TargetPitchDeg = 0.f;
		bool bUnlocked = false;
	};

	struct FSceneLightEntry
	{
		TObjectPtr<ULocalLightComponent> Light;
		FName SwitchName = NAME_None;
		FName Source = NAME_None;
		FName Zone = NAME_None;
		bool bIsW3Point = false;
		bool bIsSpot = false;
		bool bIsCandle = false;
		bool bIsWallSeam = false;
		bool bLogicalVisible = true;
		bool bInitialLogicalVisible = true;
		float BaseIntensity = 0.f;
		float BaseMaxDrawCm = 0.f;
		float FlickerPhaseRad = 0.f;
	};

	struct FKernFogEntry
	{
		TObjectPtr<ULocalFogVolumeComponent> Fog;
		float BasePeakOpacity = 0.1f;
	};

	struct FKernHismKey
	{
		FName Mesh = NAME_None;
		int32 MinLOD = 0;
		bool bCastShadow = false;

		bool operator==(const FKernHismKey& Other) const
		{
			return Mesh == Other.Mesh && MinLOD == Other.MinLOD && bCastShadow == Other.bCastShadow;
		}
	};

	friend uint32 GetTypeHash(const FKernHismKey& K)
	{
		uint32 H = GetTypeHash(K.Mesh);
		H = HashCombine(H, ::GetTypeHash(K.MinLOD));
		H = HashCombine(H, ::GetTypeHash(K.bCastShadow));
		return H;
	}

	struct FBatchGroupKey
	{
		FName Mesh = NAME_None;
		FName MaterialOverride = NAME_None;
		FName Zone = NAME_None;
		int32 MinLOD = 0;
		int32 CullStartCm = 0;
		int32 CullEndCm = 0;
		bool bBlockingCollision = false;
		bool bCastShadow = true;
		bool bIsSpeciesMesh = false;

		bool operator==(const FBatchGroupKey& Other) const
		{
			return Mesh == Other.Mesh
				&& MaterialOverride == Other.MaterialOverride
				&& Zone == Other.Zone
				&& MinLOD == Other.MinLOD
				&& CullStartCm == Other.CullStartCm
				&& CullEndCm == Other.CullEndCm
				&& bBlockingCollision == Other.bBlockingCollision
				&& bCastShadow == Other.bCastShadow
				&& bIsSpeciesMesh == Other.bIsSpeciesMesh;
		}
	};

	friend uint32 GetTypeHash(const FBatchGroupKey& K)
	{
		uint32 H = GetTypeHash(K.Mesh);
		H = HashCombine(H, GetTypeHash(K.MaterialOverride));
		H = HashCombine(H, GetTypeHash(K.Zone));
		H = HashCombine(H, ::GetTypeHash(K.MinLOD));
		H = HashCombine(H, ::GetTypeHash(K.CullStartCm));
		H = HashCombine(H, ::GetTypeHash(K.CullEndCm));
		H = HashCombine(H, ::GetTypeHash(K.bBlockingCollision));
		H = HashCombine(H, ::GetTypeHash(K.bCastShadow));
		H = HashCombine(H, ::GetTypeHash(K.bIsSpeciesMesh));
		return H;
	}

	UStaticMesh* LoadMeshCached(FName MeshName);
	UStaticMesh* LoadSpeciesMeshCached(FName SpeciesName);
	bool HasMetadataCollision(FName MeshName) const;
	bool SpeciesHasCollision(const FOutpostPlantSpeciesDef& Species) const;
	bool IsDedicatedServerMode() const;
	bool IsGateDoorZone(FName Zone) const;
	bool ShouldRealCollisionBeActive(FName Zone, bool bUseCollision) const;

	void BuildBaseWorldSections();
	void BuildCourtyardSection(EOutpostCourtyardState State);
	void ClearCourtyardSection();
	void CarvePitOpeningInGraybox(const FOutpostSceneA1Fixed& A1Fixed);

	void BuildSectionFromFile(
		const FOutpostSceneFile& File,
		bool bIsCourtyard,
		const FTransform& SectionTransform,
		FName ForcedDoorPrefixZone,
		TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& OutHisms,
		TArray<FHismComponentEntry>& OutHismEntries,
		TArray<TObjectPtr<UStaticMeshComponent>>& OutSingles,
		TArray<FSingleComponentEntry>& OutSingleEntries,
		TArray<TObjectPtr<ULocalLightComponent>>& OutLights,
		TArray<FSceneLightEntry>& OutLightEntries);

	void SpawnSectionLights(
		const FOutpostSceneFile& File,
		const FTransform& SectionTransform,
		const TMap<int32, UStaticMeshComponent*>& SpawnedByIndex,
		TArray<TObjectPtr<ULocalLightComponent>>& OutLights,
		TArray<FSceneLightEntry>& OutLightEntries,
		bool bRecordCaveLightIndices = false);

	void UpdateSceneLightStates();
	void UpdateCandleFlicker();
	void ApplyCorePhaseForCourtyardState(EOutpostCourtyardState State);
	void RebuildCoreSmokeEffects();
	void UpdateCoreSmokeEffects(float DeltaSeconds);
	void StartMovingSwitchEffect(FName SwitchName);
	void ResetMovingSwitchEffect(FName SwitchName, bool bHideSwitch);
	void UpdateMovingSwitchEffects(float DeltaSeconds);
	void BindCoreArticulations(const TMap<int32, UStaticMeshComponent*>& SpawnedByIndex);
	void BindCoreQuestStateListener();
	void RefreshArticulationUnlocks();
	void UpdateCoreArticulations(float DeltaSeconds);
	void UpdateOscillatingParts();
	void UpdateTimedTrackEvents();
	double GetSharedServerTimeSeconds() const;

	void AppendModularPlant(
		const FOutpostPlantSpeciesDef& Species,
		const FTransform& PlantWorldTransform,
		const FOutpostSceneInstance& SourceInstance,
		const TArray<float>* LodDistances,
		bool bIsDedicatedServer,
		TMap<FBatchGroupKey, TArray<FTransform>>& InOutBatches,
		TArray<TObjectPtr<UStaticMeshComponent>>& OutSingles,
		bool& bOutAnyLoaded,
		bool& bOutAnyMissing);

	void FlushHismBatches(
		const TMap<FBatchGroupKey, TArray<FTransform>>& Batches,
		bool bIsDedicatedServer,
		TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& OutHisms,
		TArray<FHismComponentEntry>& OutHismEntries);

	void ApplyGrayboxVisibilityAndCollision();
	void SyncAllGatesFromWorld();
	void UpdateOrbitingParts();
	void UpdateDynamicLods(float DeltaSeconds);
	void BuildKernFogBands(const TArray<FOutpostFogBandDef>& Bands);
	void UpdateKernFogBands();
	int32 ResolveEffectiveKernQualityTier() const;
	void UpdateKernDegradeStage(float DeltaSeconds);
	void QueueKernForestEvaluation(const FVector& ViewLoc, int32 QualityTier, EOutpostKernDegradeStage DegradeStage, bool bFlushAll);
	void FlushPendingKernBucketUpdates(bool bFlushAll);
	void UpdateDynamicKernForest(float DeltaSeconds, bool bForceUpdate = false);

	const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* GrayboxZoneMeshesPtr = nullptr;
	const TArray<TObjectPtr<UPointLightComponent>>* GrayboxLightsPtr = nullptr;

	FOutpostPlantCatalog PlantCatalog;
	TMap<FName, int32> PlantCollisionCounts;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMesh>> MeshCache;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMesh>> SpeciesMeshCache;

	TSet<FName> MissingMeshNames;

	// Zones covered by loaded real meshes (only hidden/replaced when all their meshes resolved cleanly).
	TSet<FName> CoveredKeepCollisionZones;
	TSet<FName> ReplacedCollisionZones;
	TSet<FName> ZonesWithMissingMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> BaseHismComponents;

	TArray<FHismComponentEntry> BaseHismEntries;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BaseSingleComponents;

	TArray<FSingleComponentEntry> BaseSingleEntries;

	UPROPERTY()
	TArray<TObjectPtr<ULocalLightComponent>> BaseLights;

	TArray<FSceneLightEntry> BaseLightEntries;

	UPROPERTY()
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> CourtyardHismComponents;

	TArray<FHismComponentEntry> CourtyardHismEntries;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CourtyardSingleComponents;

	TArray<FSingleComponentEntry> CourtyardSingleEntries;

	UPROPERTY()
	TArray<TObjectPtr<ULocalLightComponent>> CourtyardLights;

	TArray<FSceneLightEntry> CourtyardLightEntries;

	// Graybox floor box carved around A1Fixed pit opening (cutRadiusCm) and its 4 seamless replacement pieces.
	TObjectPtr<UStaticMeshComponent> PitCutoutOriginalBox;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PitCutoutPieces;

	TArray<FPlantLodEntry> ModularPlantLods;
	float LodUpdateAccumulator = 0.f;

	// Dynamic Kernwald forest (Baumgruppen.json + Kernflecken.json + spatial grid + staggered HISM updates) & central Nebel.json mist bands
	struct FKernPendingBucketUpdate
	{
		FKernHismKey Key;
		TArray<FTransform> Transforms;
		uint64 Hash = 0;
		uint8 Priority = 1;
		bool bClearOnly = false;
	};

	FOutpostKernTreesFile KernTreesData;
	FOutpostKernPatchesFile KernPatchesData;
	FOutpostKernPatchSpatialGrid KernPatchesGrid;
	FOutpostKernVergeData KernVergeData;
	FOutpostKernVergeSpatialGrid KernVergeGrid;
	FOutpostKernVergeData KernShrubData;
	FOutpostKernVergeSpatialGrid KernShrubGrid;
	TMap<FName, int32> KernShrubMeshMaxLodMap;
	FOutpostKernEvalStats LastKernEvalStats;
	bool bKernForestDynamicActive = false;
	bool bKernForestDirty = false;
	bool bKernFogLoaded = false;
	float KernForestUpdateAccumulator = 0.f;
	FVector LastKernCameraPos = FVector(1e9, 1e9, 1e9);
	int32 LastKernQualityTier = -1;
	EOutpostKernDegradeStage ActiveKernDegradeStage = EOutpostKernDegradeStage::None;
	EOutpostKernDegradeStage LastAppliedKernDegradeStage = EOutpostKernDegradeStage::None;
	float KernDegradeOverBudgetSeconds = 0.f;
	float KernDegradeUnderBudgetSeconds = 0.f;
	int32 LastKernFogEnabledCVar = 1;
	float LastKernFogDensityScaleCVar = 1.f;
	int32 KernPathCollisionPartCount = 0;
	int32 KernPathVisualOnlyPartCount = 0;

	UPROPERTY()
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> KernDynamicHismComponents;

	TMap<FKernHismKey, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> KernDynamicHisms;
	TMap<FKernHismKey, uint64> KernDynamicBucketHashes;
	TArray<FKernPendingBucketUpdate> PendingKernBucketUpdates;

	UPROPERTY()
	TArray<TObjectPtr<ULocalFogVolumeComponent>> KernFogComponents;

	TArray<FKernFogEntry> KernFogEntries;

	struct FTimedTrackRuntimeState
	{
		EOutpostTimedTrackPhase Phase = EOutpostTimedTrackPhase::Reset;
		double StartServerTime = -1.0;
		bool bPlaying = false;
	};

	struct FMovingSwitchCompAnchor
	{
		TObjectPtr<UStaticMeshComponent> Comp;
		FVector BaseLocation = FVector::ZeroVector;
		FVector ForwardAxis = FVector::ForwardVector;
	};

	struct FMovingSwitchLightAnchor
	{
		TObjectPtr<ULocalLightComponent> Light;
		FVector BaseLocation = FVector::ZeroVector;
		FVector ForwardAxis = FVector::ForwardVector;
	};

	struct FMovingSwitchRuntimeState
	{
		bool bActive = false;
		float ElapsedSec = 0.f;
		float SpeedCmS = 0.f;
		float DurationSec = 0.f;
		TArray<FMovingSwitchCompAnchor> Comps;
		TArray<FMovingSwitchLightAnchor> Lights;
	};

	struct FSmokePlumeEntry
	{
		FOutpostCoreSmokeEffectDef Def;
		TArray<TObjectPtr<UStaticMeshComponent>> Puffs;
		float ElapsedSec = 0.f;
	};

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CoreSmokeComponents;

	TArray<FSmokePlumeEntry> SmokePlumes;
	TMap<FName, FMovingSwitchRuntimeState> MovingSwitchStates;

	TArray<FDynamicDoorEntry> DoorEntries;
	TArray<FRotatingPartEntry> CourtyardRotatingParts;
	TArray<FOscillatingPartEntry> OscillatingParts;
	TArray<FArticulationRuntimeEntry> Articulations;
	FOutpostCoreConfig CoreConfig;
	TSet<FName> AppliedCoreEvents;
	TMap<FName, bool> SwitchVisibilityState;
	TMap<int32, TObjectPtr<UStaticMeshComponent>> BastionTimedTrackComps; // bastion/szene.json index -> flying or ground piece (NoCollision)
	TMap<int32, int32> CaveTimedTrackSingleEntryByFileIndex;              // brut/hoehle.json index -> index in BaseSingleEntries
	TMap<int32, int32> CaveLightEntryByFileIndex;                         // brut/hoehle.json light index -> index in BaseLightEntries
	TMap<FName, FTimedTrackRuntimeState> TimedTrackStates;
	TWeakObjectPtr<AOutpostQuestState> BoundCoreQuestState;
	FDelegateHandle CoreQuestEventHandle;
	FDelegateHandle CoreQuestEventResetHandle;
	bool bCoreOscillationActive = false;

	// Event animation handles (W2)
	TObjectPtr<UStaticMeshComponent> HatchComponent;
	TObjectPtr<UStaticMeshComponent> ClapperComponent;
	FQuat ClapperBaseQuat = FQuat::Identity;
	TArray<FClockHandHandle> ClockHandHandles;
	FTransform RaeumerMarkerTransform = FTransform::Identity;
	TArray<FRaeumerPartHandle> RaeumerPartHandles;
	TArray<FA1PartHandle> A1MovablePartHandles;

	EOutpostCourtyardState ActiveCourtyardState = EOutpostCourtyardState::Ruine;
	bool bInitialized = false;
	bool bRealVisualsActive = true;
	FString LastVisualModeCVar;
	float LastPointLightScaleCVar = 1.f;
	float LastLegacyLightScaleCVar = 1.f;
	float LastMaxDrawScaleCVar = 1.f;
	int32 LastEnablePointLightsCVar = 1;
	int32 LastEnableWallSeamLightsCVar = 1;
	int32 LoadedMeshCount = 0;
};
