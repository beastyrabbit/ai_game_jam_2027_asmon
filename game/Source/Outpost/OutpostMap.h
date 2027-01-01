#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingCommon.h"

class AActor;
class ACharacter;
class UWorld;

/** Walkable map layer automatically chosen from the floor zone beneath the local player. */
enum class EOutpostMapLayer : uint8
{
	Outside = 0,
	Hall = 1,
	Nest = 2,
	Count = 3,
};

/** One orthographic map layer definition loaded from Content/Data/Maps/ebenen.json. */
struct FOutpostMapLayerDef
{
	EOutpostMapLayer Layer = EOutpostMapLayer::Outside;
	FName Key = TEXT("outside");
	FString ImageFile;
	FVector2f OriginXYCm = FVector2f(-10000.f, -24000.f);
	FVector2f SizeXYCm = FVector2f(19000.f, 33000.f);
	float MinimapDiameterCm = 17600.f;
	TArray<FName> Zones;

	// Default overview camera framing in Unreal cm (matches spielerkarte.html).
	FVector2f HomeCenterCm = FVector2f(-500.f, -7400.f);
	float HomeSpanCm = 36000.f;
};

/** Named point of interest rendered on the world map depending on zoom span. */
struct FOutpostMapLabel
{
	FString Text;
	FVector2f WorldXYCm = FVector2f::ZeroVector;
	float FadeStartMeters = 0.f;
	float FadeEndMeters = 1000.f;
	bool bFadeInWhenZoomedOut = false;
	bool bMarked = true;
	float LabelDirY = -1.f;
};

/** Pre-triangulated deterministic coastlines (seed 73) matching spielerkarte.html. */
struct FOutpostMapContourMesh
{
	TArray<FVector2f> Vertices;
	TArray<uint16> Indices;
	TArray<TArray<FVector2f>> Outlines;
};

/** Loads Content/Data/Maps/ebenen.json and provides coordinate transforms and zone-to-layer lookup. */
class FOutpostMapConfig
{
public:
	FOutpostMapConfig();

	bool LoadFromFile(const FString& FilePath, FString* OutError = nullptr);
	bool IsLoaded() const { return bLoaded; }

	const FOutpostMapLayerDef& GetLayer(EOutpostMapLayer Layer) const;

	/** Resolves a graybox Box.Zone to a map layer. Returns false when unknown so callers keep the previous layer. */
	bool ResolveZoneToLayer(FName Zone, EOutpostMapLayer& OutLayer) const;

	/**
	 * Converts Unreal XY world position (cm) into normalized [0..1] image UV for Layer.
	 * Coordinates in ebenen.json are already Unreal coordinates; Y is NOT flipped a second time.
	 */
	FVector2f WorldCmToImageUV(const FVector2f& WorldXYCm, EOutpostMapLayer Layer) const;

	/** Inverse transform from image UV [0..1] back to Unreal XY cm. */
	FVector2f ImageUVToWorldCm(const FVector2f& UV, EOutpostMapLayer Layer) const;

	/** Resolves an image filename (e.g. post-relief.webp -> post-relief.png when PNG is staged for UE ImageWrapper). */
	static FString ResolveImagePath(const FString& MapsDirectory, const FString& ImageName);

private:
	void InitDefaults();
	void RebuildZoneIndex();

	bool bLoaded = false;
	FOutpostMapLayerDef Layers[static_cast<int32>(EOutpostMapLayer::Count)];
	TMap<FName, EOutpostMapLayer> ZoneToLayerMap;
};

/** Continuous zoom + pan camera state for the full map overlay (planet 28,800 km -> minimap diameter). */
struct FOutpostMapViewState
{
	// Center in Unreal XY cm (note: +X east, +Y south, matching ebenen.json and spielerkarte.html).
	FVector2f CenterCm = FVector2f(-500.f, -7400.f);
	// Log2 of pixels per meter, matching spielerkarte.html.
	float ZoomLog2 = 0.f;
	bool bInitialized = false;

	void ComputeZoomBounds(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef, float& OutLowerLog2, float& OutUpperLog2) const;
	float PixelsPerMeter() const { return FMath::Pow(2.f, ZoomLog2); }
	float PixelsPerCm() const { return PixelsPerMeter() * 0.01f; }
	float SpanMeters(const FVector2f& MapRectSize) const;

	void ClampToBounds(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
	void ZoomAtCursor(float WheelSteps, const FVector2f& CursorOffsetFromCenterPx, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
	void PanByPixels(const FVector2f& DeltaPx, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);

	void JumpToPlanet(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
	void JumpToIsland(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
	void JumpToOverview(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
	void JumpToPlayer(const FVector2f& PlayerXYCm, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef);
};

/** Entity marker rendered on both the minimap and full map when on the active layer. */
enum class EOutpostMapMarkerKind : uint8
{
	Teammate,
	AwakeEnemy,
	EliteAwakeEnemy,
	Objective,
};

struct FOutpostMapEntityMarker
{
	EOutpostMapMarkerKind Kind = EOutpostMapMarkerKind::AwakeEnemy;
	FVector2f WorldXYCm = FVector2f::ZeroVector;
	float YawDegrees = 0.f;
	bool bSameLayer = true;
};

namespace OutpostMap
{
	/** Evaluates the character's current walkable floor component to pick the map layer. Returns false if uncertain (e.g. airborne). */
	bool DetectCharacterLayer(const ACharacter* Character, const FOutpostMapConfig& Config, EOutpostMapLayer& OutLayer);

	/** Traces vertically down from a foot position (Unreal cm) to identify the graybox support zone and layer. */
	bool DetectSupportLayerAtLocation(const UWorld* World, const FVector& FootPositionCm, const FOutpostMapConfig& Config, EOutpostMapLayer& OutLayer, const AActor* IgnoreActor = nullptr);

	/** Pure filter rule: enemies appear on map/minimap only when alive, awake, on the same layer, and within near range. */
	bool ShouldShowEnemyOnMap(bool bAlive, bool bAwake, EOutpostMapLayer EnemyLayer, EOutpostMapLayer ActiveLayer, float Distance2DCm, float NearRangeCm);

	/** Builds the deterministic seed-73 continent and island coastlines matching spielerkarte.html once at startup. */
	void BuildPlanetAndIslandContours(FOutpostMapContourMesh& OutContinents, FOutpostMapContourMesh& OutIsland);

	/** Appends a circular map texture slice clipped strictly to UV [0..1] so edge pixels are never repeated outside image bounds. */
	void AppendClippedTexturedDisc(
		TArray<FSlateVertex>& OutVerts,
		TArray<SlateIndex>& OutIndices,
		const FSlateRenderTransform& Transform,
		const FVector2f& CenterPx,
		float RadiusPx,
		int32 Segments,
		const FVector2f& CenterWorldXYCm,
		float DiameterCm,
		const FOutpostMapLayerDef& LayerDef,
		const FColor& Tint);

	/** Appends an axis-aligned map texture quad clipped strictly to both the target rect and UV [0..1] (no edge pixel repeat). */
	void AppendClippedTexturedRect(
		TArray<FSlateVertex>& OutVerts,
		TArray<SlateIndex>& OutIndices,
		const FSlateRenderTransform& Transform,
		const FVector2f& RectMinPx,
		const FVector2f& RectSizePx,
		const FVector2f& ViewCenterWorldXYCm,
		float PixelsPerCm,
		const FOutpostMapLayerDef& LayerDef,
		const FColor& Tint);
}
