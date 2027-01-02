#include "OutpostMap.h"

#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostGraybox.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr float PlanetWidthMeters = 28800000.f;
	constexpr float PlanetHeightMeters = 14400000.f;

	bool ReadVec2Field(const FJsonObject& Obj, const TCHAR* Field, FVector2f& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr || Arr->Num() != 2)
		{
			return false;
		}
		double X = 0.0, Y = 0.0;
		if (!(*Arr)[0].IsValid() || !(*Arr)[1].IsValid()
			|| !(*Arr)[0]->TryGetNumber(X) || !(*Arr)[1]->TryGetNumber(Y)
			|| !FMath::IsFinite(X) || !FMath::IsFinite(Y))
		{
			return false;
		}
		Out = FVector2f(static_cast<float>(X), static_cast<float>(Y));
		return true;
	}

	bool ParseLayerObject(const FJsonObject& Root, const TCHAR* KeyName, EOutpostMapLayer Layer, FOutpostMapLayerDef& OutDef)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Root.TryGetObjectField(KeyName, Obj) || !Obj || !Obj->IsValid())
		{
			return false;
		}
		FString Image;
		FVector2f Origin;
		FVector2f Size;
		double Diameter = 0.0;
		TArray<FString> ZoneStrings;
		if (!(*Obj)->TryGetStringField(TEXT("image"), Image) || Image.IsEmpty()
			|| !ReadVec2Field(**Obj, TEXT("originXYcm"), Origin)
			|| !ReadVec2Field(**Obj, TEXT("sizeXYcm"), Size)
			|| Size.X <= 0.f || Size.Y <= 0.f
			|| !(*Obj)->TryGetNumberField(TEXT("minimapDiameterCm"), Diameter)
			|| Diameter <= 0.0
			|| !(*Obj)->TryGetStringArrayField(TEXT("zones"), ZoneStrings)
			|| ZoneStrings.IsEmpty())
		{
			return false;
		}
		OutDef.Layer = Layer;
		OutDef.Key = FName(KeyName);
		OutDef.ImageFile = Image;
		OutDef.OriginXYCm = Origin;
		OutDef.SizeXYCm = Size;
		OutDef.MinimapDiameterCm = static_cast<float>(Diameter);
		OutDef.Zones.Reset(ZoneStrings.Num());
		for (const FString& Z : ZoneStrings)
		{
			if (!Z.IsEmpty())
			{
				OutDef.Zones.Add(FName(*Z));
			}
		}
		return !OutDef.Zones.IsEmpty();
	}

	// Deterministic LCG matching spielerkarte.html (seed 73) for continent & island silhouettes.
	struct FMapRng
	{
		uint32 Seed = 73u;
		float Next()
		{
			Seed = static_cast<uint32>(Seed * 1664525u + 1013904223u);
			return static_cast<float>(Seed) / 4294967296.f;
		}
	};

	void SubdivideCoastSegment(FMapRng& Rng, FVector2f A, FVector2f B, int32 Depth, float Jitter, TArray<FVector2f>& Out)
	{
		if (Depth <= 0)
		{
			Out.Add(B);
			return;
		}
		const float Dx = B.X - A.X;
		const float Dy = B.Y - A.Y;
		const float F = (Rng.Next() - 0.5f) * Jitter;
		const FVector2f Mid(
			FMath::RoundToFloat((A.X + B.X) * 0.5f + Dy * F),
			FMath::RoundToFloat((A.Y + B.Y) * 0.5f - Dx * F));
		SubdivideCoastSegment(Rng, A, Mid, Depth - 1, Jitter, Out);
		SubdivideCoastSegment(Rng, Mid, B, Depth - 1, Jitter, Out);
	}

	TArray<FVector2f> BuildCoastPolygon(FMapRng& Rng, const TArray<FVector2f>& ControlPoints, float Jitter)
	{
		TArray<FVector2f> Result;
		if (ControlPoints.Num() < 3)
		{
			return Result;
		}
		Result.Reserve(ControlPoints.Num() * 8);
		Result.Add(ControlPoints[0]);
		const int32 N = ControlPoints.Num();
		for (int32 i = 0; i < N; ++i)
		{
			SubdivideCoastSegment(Rng, ControlPoints[i], ControlPoints[(i + 1) % N], 3, Jitter, Result);
		}
		if (Result.Num() > 1 && Result.Last().Equals(Result[0], 0.1f))
		{
			Result.Pop();
		}
		return Result;
	}

	float MapSignedArea2D(const TArray<FVector2f>& Pts)
	{
		float Area = 0.f;
		const int32 N = Pts.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2f& A = Pts[i];
			const FVector2f& B = Pts[(i + 1) % N];
			Area += A.X * B.Y - B.X * A.Y;
		}
		return Area * 0.5f;
	}

	float MapCross2D(const FVector2f& O, const FVector2f& A, const FVector2f& B)
	{
		return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X);
	}

	bool MapPointInTri2D(const FVector2f& P, const FVector2f& A, const FVector2f& B, const FVector2f& C)
	{
		return MapCross2D(A, B, P) >= -1e-4f && MapCross2D(B, C, P) >= -1e-4f && MapCross2D(C, A, P) >= -1e-4f;
	}

	void TriangulateContourPolygon(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, TArray<FVector2f> Poly)
	{
		if (Poly.Num() < 3)
		{
			return;
		}
		if (MapSignedArea2D(Poly) < 0.f)
		{
			Algo::Reverse(Poly);
		}
		const uint16 Base = static_cast<uint16>(OutVerts.Num());
		OutVerts.Append(Poly);

		TArray<int32> Rem;
		Rem.Reserve(Poly.Num());
		for (int32 i = 0; i < Poly.Num(); ++i)
		{
			Rem.Add(i);
		}

		int32 Guard = Poly.Num() * Poly.Num();
		while (Rem.Num() > 3 && Guard-- > 0)
		{
			bool bClipped = false;
			const int32 N = Rem.Num();
			for (int32 i = 0; i < N; ++i)
			{
				const int32 P = Rem[(i + N - 1) % N];
				const int32 C = Rem[i];
				const int32 Q = Rem[(i + 1) % N];
				if (MapCross2D(Poly[P], Poly[C], Poly[Q]) <= 1e-4f)
				{
					continue;
				}
				bool bInside = false;
				for (int32 j = 0; j < N; ++j)
				{
					const int32 T = Rem[j];
					if (T == P || T == C || T == Q)
					{
						continue;
					}
					if (MapPointInTri2D(Poly[T], Poly[P], Poly[C], Poly[Q]))
					{
						bInside = true;
						break;
					}
				}
				if (!bInside)
				{
					OutIndices.Add(Base + static_cast<uint16>(P));
					OutIndices.Add(Base + static_cast<uint16>(C));
					OutIndices.Add(Base + static_cast<uint16>(Q));
					Rem.RemoveAt(i);
					bClipped = true;
					break;
				}
			}
			if (!bClipped)
			{
				break;
			}
		}
		if (Rem.Num() == 3)
		{
			OutIndices.Add(Base + static_cast<uint16>(Rem[0]));
			OutIndices.Add(Base + static_cast<uint16>(Rem[1]));
			OutIndices.Add(Base + static_cast<uint16>(Rem[2]));
		}
	}

	struct FPosUvVertex
	{
		FVector2f Pos;
		FVector2f UV;
	};

	/** Sutherland-Hodgman polygon clip against one UV half-plane, using tiny stack buffers (0 heap allocations). */
	int32 ClipPolyAgainstUvEdge(const FPosUvVertex* InVerts, int32 InCount, FPosUvVertex* OutVerts, int32 MaxOut, int32 Axis, float Limit, bool bKeepGreaterOrEqual)
	{
		if (InCount <= 0)
		{
			return 0;
		}
		auto Eval = [Axis, Limit, bKeepGreaterOrEqual](const FPosUvVertex& V) -> float
		{
			const float Val = Axis == 0 ? V.UV.X : V.UV.Y;
			return bKeepGreaterOrEqual ? (Val - Limit) : (Limit - Val);
		};

		int32 OutCount = 0;
		FPosUvVertex Prev = InVerts[InCount - 1];
		float PrevDist = Eval(Prev);
		for (int32 i = 0; i < InCount; ++i)
		{
			const FPosUvVertex Curr = InVerts[i];
			const float CurrDist = Eval(Curr);
			const bool bCurrIn = CurrDist >= 0.f;
			const bool bPrevIn = PrevDist >= 0.f;

			if (bCurrIn != bPrevIn && OutCount < MaxOut)
			{
				const float Denom = PrevDist - CurrDist;
				const float T = FMath::Abs(Denom) > 1e-6f ? FMath::Clamp(PrevDist / Denom, 0.f, 1.f) : 0.f;
				FPosUvVertex Inter;
				Inter.Pos = FMath::Lerp(Prev.Pos, Curr.Pos, T);
				Inter.UV = FMath::Lerp(Prev.UV, Curr.UV, T);
				OutVerts[OutCount++] = Inter;
			}
			if (bCurrIn && OutCount < MaxOut)
			{
				OutVerts[OutCount++] = Curr;
			}
			Prev = Curr;
			PrevDist = CurrDist;
		}
		return OutCount;
	}

	/** Clips a triangle against UV [0..1]x[0..1] and appends resulting fan triangles to Slate vertex buffers. */
	void AppendUvClippedTriangle(
		TArray<FSlateVertex>& OutVerts,
		TArray<SlateIndex>& OutIndices,
		const FSlateRenderTransform& Transform,
		const FPosUvVertex& V0,
		const FPosUvVertex& V1,
		const FPosUvVertex& V2,
		const FColor& Tint)
	{
		FPosUvVertex BufA[12];
		FPosUvVertex BufB[12];
		BufA[0] = V0;
		BufA[1] = V1;
		BufA[2] = V2;

		int32 Count = ClipPolyAgainstUvEdge(BufA, 3, BufB, 12, 0, 0.f, true);
		Count = ClipPolyAgainstUvEdge(BufB, Count, BufA, 12, 0, 1.f, false);
		Count = ClipPolyAgainstUvEdge(BufA, Count, BufB, 12, 1, 0.f, true);
		Count = ClipPolyAgainstUvEdge(BufB, Count, BufA, 12, 1, 1.f, false);
		if (Count < 3)
		{
			return;
		}

		const SlateIndex Base = static_cast<SlateIndex>(OutVerts.Num());
		for (int32 i = 0; i < Count; ++i)
		{
			OutVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, BufA[i].Pos, BufA[i].UV, Tint));
		}
		for (int32 i = 1; i + 1 < Count; ++i)
		{
			OutIndices.Add(Base);
			OutIndices.Add(Base + static_cast<SlateIndex>(i));
			OutIndices.Add(Base + static_cast<SlateIndex>(i + 1));
		}
	}
}

FOutpostMapConfig::FOutpostMapConfig()
{
	InitDefaults();
}

void FOutpostMapConfig::InitDefaults()
{
	// Outside
	FOutpostMapLayerDef& Outside = Layers[static_cast<int32>(EOutpostMapLayer::Outside)];
	Outside.Layer = EOutpostMapLayer::Outside;
	Outside.Key = TEXT("outside");
	Outside.ImageFile = TEXT("post-relief.webp");
	Outside.OriginXYCm = FVector2f(-10000.f, -24000.f);
	Outside.SizeXYCm = FVector2f(19000.f, 33000.f);
	Outside.MinimapDiameterCm = 17600.f;
	Outside.HomeCenterCm = FVector2f(-500.f, -7400.f);
	Outside.HomeSpanCm = 36000.f;
	Outside.Zones = {
		TEXT("aussen_dach"), TEXT("aussen_deck"), TEXT("aussen_hof"),
		TEXT("aussen_uhrturm"), TEXT("aussen_zufahrt"), TEXT("vorplatz")
	};

	// Hall
	FOutpostMapLayerDef& Hall = Layers[static_cast<int32>(EOutpostMapLayer::Hall)];
	Hall.Layer = EOutpostMapLayer::Hall;
	Hall.Key = TEXT("hall");
	Hall.ImageFile = TEXT("halle.webp");
	Hall.OriginXYCm = FVector2f(-10000.f, -24000.f);
	Hall.SizeXYCm = FVector2f(19000.f, 33000.f);
	Hall.MinimapDiameterCm = 8800.f;
	Hall.HomeCenterCm = FVector2f(-1500.f, -1600.f);
	Hall.HomeSpanCm = 12500.f;
	Hall.Zones = {
		TEXT("raum1_eingangshalle"), TEXT("raum2_licht"), TEXT("raum3_gang"),
		TEXT("raum4_innenhof"), TEXT("raum4a_aufgang"), TEXT("raum4b_durchgang"),
		TEXT("raum5_porter"), TEXT("raum6_quartier"), TEXT("rueckweg")
	};

	// Nest
	FOutpostMapLayerDef& Nest = Layers[static_cast<int32>(EOutpostMapLayer::Nest)];
	Nest.Layer = EOutpostMapLayer::Nest;
	Nest.Key = TEXT("nest");
	Nest.ImageFile = TEXT("under-relief.webp");
	Nest.OriginXYCm = FVector2f(-10000.f, -2000.f);
	Nest.SizeXYCm = FVector2f(12000.f, 8000.f);
	Nest.MinimapDiameterCm = 4400.f;
	Nest.HomeCenterCm = FVector2f(-3600.f, 1800.f);
	Nest.HomeSpanCm = 12000.f;
	Nest.Zones = {
		TEXT("nest1_schleuse"), TEXT("nest2_wurzelschacht"),
		TEXT("nest5_wandbild"), TEXT("nest6_hoehle"), TEXT("nest_aufzug")
	};

	RebuildZoneIndex();
}

void FOutpostMapConfig::RebuildZoneIndex()
{
	ZoneToLayerMap.Reset();
	for (int32 i = 0; i < static_cast<int32>(EOutpostMapLayer::Count); ++i)
	{
		for (const FName Zone : Layers[i].Zones)
		{
			ZoneToLayerMap.Add(Zone, Layers[i].Layer);
		}
	}
}

bool FOutpostMapConfig::LoadFromFile(const FString& FilePath, FString* OutError)
{
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		if (OutError)
		{
			*OutError = FString::Printf(TEXT("Cannot read map config '%s'"), *FilePath);
		}
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError)
		{
			*OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *FilePath);
		}
		return false;
	}

	FOutpostMapLayerDef ParsedOutside = Layers[static_cast<int32>(EOutpostMapLayer::Outside)];
	FOutpostMapLayerDef ParsedHall = Layers[static_cast<int32>(EOutpostMapLayer::Hall)];
	FOutpostMapLayerDef ParsedNest = Layers[static_cast<int32>(EOutpostMapLayer::Nest)];
	if (!ParseLayerObject(*Root, TEXT("outside"), EOutpostMapLayer::Outside, ParsedOutside)
		|| !ParseLayerObject(*Root, TEXT("hall"), EOutpostMapLayer::Hall, ParsedHall)
		|| !ParseLayerObject(*Root, TEXT("nest"), EOutpostMapLayer::Nest, ParsedNest))
	{
		if (OutError)
		{
			*OutError = FString::Printf(TEXT("Missing or invalid layer fields in '%s'"), *FilePath);
		}
		return false;
	}

	Layers[static_cast<int32>(EOutpostMapLayer::Outside)] = MoveTemp(ParsedOutside);
	Layers[static_cast<int32>(EOutpostMapLayer::Hall)] = MoveTemp(ParsedHall);
	Layers[static_cast<int32>(EOutpostMapLayer::Nest)] = MoveTemp(ParsedNest);
	RebuildZoneIndex();
	bLoaded = true;
	return true;
}

const FOutpostMapLayerDef& FOutpostMapConfig::GetLayer(EOutpostMapLayer Layer) const
{
	const int32 Idx = FMath::Clamp(static_cast<int32>(Layer), 0, static_cast<int32>(EOutpostMapLayer::Count) - 1);
	return Layers[Idx];
}

bool FOutpostMapConfig::ResolveZoneToLayer(FName Zone, EOutpostMapLayer& OutLayer) const
{
	if (Zone.IsNone())
	{
		return false;
	}
	if (const EOutpostMapLayer* Exact = ZoneToLayerMap.Find(Zone))
	{
		OutLayer = *Exact;
		return true;
	}

	// Fallback for walkable doors/gates/capsules not listed among the 20 floor zones.
	const FString Lower = Zone.ToString().ToLower();
	if (Lower.StartsWith(TEXT("nest")) || Lower.StartsWith(TEXT("schleusentor")) || Lower.StartsWith(TEXT("wandbild")))
	{
		OutLayer = EOutpostMapLayer::Nest;
		return true;
	}
	if (Lower.StartsWith(TEXT("raum"))
		|| Lower.StartsWith(TEXT("rueckweg"))
		|| Lower == TEXT("bodenplatte_porter")
		|| Lower == TEXT("porter_sperre")
		|| Lower == TEXT("letzte_tuer")
		|| Lower == TEXT("tuer_rueckweg"))
	{
		OutLayer = EOutpostMapLayer::Hall;
		return true;
	}
	if (Lower.StartsWith(TEXT("aussen_"))
		|| Lower == TEXT("vorplatz")
		|| Lower.StartsWith(TEXT("tor_"))
		|| Lower.StartsWith(TEXT("sperre_")))
	{
		OutLayer = EOutpostMapLayer::Outside;
		return true;
	}
	return false;
}

FVector2f FOutpostMapConfig::WorldCmToImageUV(const FVector2f& WorldXYCm, EOutpostMapLayer Layer) const
{
	const FOutpostMapLayerDef& Def = GetLayer(Layer);
	return FVector2f(
		(WorldXYCm.X - Def.OriginXYCm.X) / FMath::Max(1.f, Def.SizeXYCm.X),
		(WorldXYCm.Y - Def.OriginXYCm.Y) / FMath::Max(1.f, Def.SizeXYCm.Y));
}

FVector2f FOutpostMapConfig::ImageUVToWorldCm(const FVector2f& UV, EOutpostMapLayer Layer) const
{
	const FOutpostMapLayerDef& Def = GetLayer(Layer);
	return FVector2f(
		Def.OriginXYCm.X + UV.X * Def.SizeXYCm.X,
		Def.OriginXYCm.Y + UV.Y * Def.SizeXYCm.Y);
}

FString FOutpostMapConfig::ResolveImagePath(const FString& MapsDirectory, const FString& ImageName)
{
	// UE 5.9 ImageWrapper decodes PNG/JPEG/TGA natively but not WebP, so prefer a staged .png sibling when .webp is referenced.
	const FString BaseName = FPaths::GetBaseFilename(ImageName);
	const FString PngCandidate = MapsDirectory / (BaseName + TEXT(".png"));
	if (ImageName.EndsWith(TEXT(".webp"), ESearchCase::IgnoreCase) && IFileManager::Get().FileExists(*PngCandidate))
	{
		return PngCandidate;
	}
	const FString DirectCandidate = MapsDirectory / ImageName;
	if (IFileManager::Get().FileExists(*DirectCandidate))
	{
		return DirectCandidate;
	}
	return PngCandidate;
}

void FOutpostMapViewState::ComputeZoomBounds(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef, float& OutLowerLog2, float& OutUpperLog2) const
{
	const float W = FMath::Max(64.f, MapRectSize.X);
	const float H = FMath::Max(64.f, MapRectSize.Y);
	const float ShortSide = FMath::Min(W, H);
	const float NearMeters = FMath::Max(10.f, LayerDef.MinimapDiameterCm * 0.01f);
	OutLowerLog2 = FMath::Log2(FMath::Min(W / PlanetWidthMeters, H / PlanetHeightMeters) * 0.94f);
	OutUpperLog2 = FMath::Log2(ShortSide / NearMeters);
}

float FOutpostMapViewState::SpanMeters(const FVector2f& MapRectSize) const
{
	const float ShortSide = FMath::Min(FMath::Max(64.f, MapRectSize.X), FMath::Max(64.f, MapRectSize.Y));
	return ShortSide / FMath::Max(1e-7f, PixelsPerMeter());
}

void FOutpostMapViewState::ClampToBounds(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	float Lower = -20.f, Upper = 4.f;
	ComputeZoomBounds(MapRectSize, LayerDef, Lower, Upper);
	ZoomLog2 = FMath::Clamp(ZoomLog2, Lower, Upper);

	const float Ppm = PixelsPerMeter();
	const float BoundXm = FMath::Max(0.f, (PlanetWidthMeters * 0.5f) - MapRectSize.X / (2.f * FMath::Max(1e-7f, Ppm)));
	const float BoundYm = FMath::Max(0.f, (PlanetHeightMeters * 0.5f) - MapRectSize.Y / (2.f * FMath::Max(1e-7f, Ppm)));
	CenterCm.X = FMath::Clamp(CenterCm.X, -BoundXm * 100.f, BoundXm * 100.f);
	CenterCm.Y = FMath::Clamp(CenterCm.Y, -BoundYm * 100.f, BoundYm * 100.f);
}

void FOutpostMapViewState::ZoomAtCursor(float WheelSteps, const FVector2f& CursorOffsetFromCenterPx, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	if (!bInitialized)
	{
		JumpToOverview(MapRectSize, LayerDef);
	}
	float Lower = -20.f, Upper = 4.f;
	ComputeZoomBounds(MapRectSize, LayerDef, Lower, Upper);

	const float OldZoom = ZoomLog2;
	const float OldPpm = FMath::Pow(2.f, OldZoom);
	FVector2f AnchorPx = CursorOffsetFromCenterPx;

	// From orbit, snap onto The Lenience pin when the user zooms near it (matches spielerkarte.html).
	const float ShortSide = FMath::Min(FMath::Max(64.f, MapRectSize.X), FMath::Max(64.f, MapRectSize.Y));
	if (WheelSteps > 0.f && (ShortSide / FMath::Max(1e-7f, OldPpm)) > 1800.f)
	{
		const FVector2f PinOffsetPx = -CenterCm * 0.01f * OldPpm;
		const FVector2f DeltaToPin = AnchorPx - PinOffsetPx;
		if (DeltaToPin.Size() < 18.f || (FMath::Abs(DeltaToPin.X) < 58.f && FMath::Abs(DeltaToPin.Y + 22.f) < 16.f))
		{
			AnchorPx = PinOffsetPx;
		}
	}

	const float NextZoom = FMath::Clamp(OldZoom + FMath::Clamp(WheelSteps * 0.65f, -1.3f, 1.3f), Lower, Upper);
	const float DeltaInvScale = FMath::Pow(2.f, -OldZoom) - FMath::Pow(2.f, -NextZoom);
	CenterCm += AnchorPx * DeltaInvScale * 100.f;
	ZoomLog2 = NextZoom;
	ClampToBounds(MapRectSize, LayerDef);
}

void FOutpostMapViewState::PanByPixels(const FVector2f& DeltaPx, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	const float Ppc = FMath::Max(1e-9f, PixelsPerCm());
	CenterCm -= DeltaPx / Ppc;
	ClampToBounds(MapRectSize, LayerDef);
}

void FOutpostMapViewState::JumpToPlanet(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	float Lower = -20.f, Upper = 4.f;
	ComputeZoomBounds(MapRectSize, LayerDef, Lower, Upper);
	CenterCm = FVector2f::ZeroVector;
	ZoomLog2 = Lower;
	bInitialized = true;
	ClampToBounds(MapRectSize, LayerDef);
}

void FOutpostMapViewState::JumpToIsland(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	CenterCm = FVector2f(-100000.f, 300000.f);
	const float W = FMath::Max(64.f, MapRectSize.X);
	const float H = FMath::Max(64.f, MapRectSize.Y);
	ZoomLog2 = FMath::Log2(0.91f * FMath::Min(W / 12000.f, H / 10000.f));
	bInitialized = true;
	ClampToBounds(MapRectSize, LayerDef);
}

void FOutpostMapViewState::JumpToOverview(const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	const float ShortSide = FMath::Min(FMath::Max(64.f, MapRectSize.X), FMath::Max(64.f, MapRectSize.Y));
	CenterCm = LayerDef.HomeCenterCm;
	ZoomLog2 = FMath::Log2(ShortSide / FMath::Max(10.f, LayerDef.HomeSpanCm * 0.01f));
	bInitialized = true;
	ClampToBounds(MapRectSize, LayerDef);
}

void FOutpostMapViewState::JumpToPlayer(const FVector2f& PlayerXYCm, const FVector2f& MapRectSize, const FOutpostMapLayerDef& LayerDef)
{
	float Lower = -20.f, Upper = 4.f;
	ComputeZoomBounds(MapRectSize, LayerDef, Lower, Upper);
	CenterCm = PlayerXYCm;
	ZoomLog2 = Upper;
	bInitialized = true;
	ClampToBounds(MapRectSize, LayerDef);
}

namespace OutpostMap
{
	bool DetectCharacterLayer(const ACharacter* Character, const FOutpostMapConfig& Config, EOutpostMapLayer& OutLayer)
	{
		if (!Character)
		{
			return false;
		}
		if (const UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			// Only switch layers on confirmed ground support; keep the current view while jumping or falling.
			if (!Move->IsMovingOnGround())
			{
				return false;
			}
			if (Move->CurrentFloor.bBlockingHit && Move->CurrentFloor.IsWalkableFloor())
			{
				const FName Zone = OutpostGraybox::FindComponentZone(Move->CurrentFloor.HitResult.GetComponent());
				if (Config.ResolveZoneToLayer(Zone, OutLayer))
				{
					return true;
				}
			}
		}
		return false;
	}

	bool DetectSupportLayerAtLocation(const UWorld* World, const FVector& FootPositionCm, const FOutpostMapConfig& Config, EOutpostMapLayer& OutLayer, const AActor* IgnoreActor)
	{
		if (!World)
		{
			return false;
		}
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostMapSupport), false);
		if (IgnoreActor)
		{
			Query.AddIgnoredActor(IgnoreActor);
		}
		const FVector Start = FootPositionCm + FVector(0.f, 0.f, 45.f);
		const FVector End = FootPositionCm - FVector(0.f, 0.f, 120.f);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query))
		{
			return false;
		}
		const FName Zone = OutpostGraybox::FindComponentZone(Hit.GetComponent());
		return Config.ResolveZoneToLayer(Zone, OutLayer);
	}

	bool ShouldShowEnemyOnMap(bool bAlive, bool bAwake, EOutpostMapLayer EnemyLayer, EOutpostMapLayer ActiveLayer, float Distance2DCm, float NearRangeCm)
	{
		return bAlive
			&& bAwake
			&& EnemyLayer == ActiveLayer
			&& Distance2DCm <= FMath::Max(0.f, NearRangeCm);
	}

	void BuildPlanetAndIslandContours(FOutpostMapContourMesh& OutContinents, FOutpostMapContourMesh& OutIsland)
	{
		OutContinents = FOutpostMapContourMesh();
		OutIsland = FOutpostMapContourMesh();

		// Island Clemency coastline (seed 73, jitter 0.34, matches spielerkarte.html)
		{
			FMapRng Rng;
			const TArray<FVector2f> IslandControl = {
				{69,222},{112,161},{189,139},{244,72},{310,106},{396,64},{447,93},{568,42},{638,60},{695,140},
				{811,123},{854,188},{917,255},{856,330},{907,400},{882,519},{821,570},{777,546},{747,623},{794,692},
				{691,748},{609,731},{523,765},{440,728},{358,747},{287,682},{199,677},{113,646},{64,547},{102,471},
				{66,398},{130,331},{95,283}
			};
			TArray<FVector2f> Poly = BuildCoastPolygon(Rng, IslandControl, 0.34f);
			OutIsland.Outlines.Add(Poly);
			TriangulateContourPolygon(OutIsland.Vertices, OutIsland.Indices, MoveTemp(Poly));
		}

		// Eight planet continents (fresh seed 73, jitter 0.71, matches spielerkarte.html)
		{
			FMapRng Rng;
			const TArray<TArray<FVector2f>> Shores = {
				{{31,117},{96,53},{159,87},{229,50},{279,82},{327,103},{354,167},{280,193},{268,260},{235,279},{210,231},{167,213},{147,171},{78,167}},
				{{280,278},{341,239},{397,286},{357,334},{365,397},{298,465},{270,416},{253,342},{225,317}},
				{{434,131},{478,87},{568,113},{642,63},{748,79},{786,120},{895,129},{910,190},{814,179},{778,212},{713,237},{685,295},{626,240},{602,178},{561,213},{495,180},{490,149}},
				{{532,326},{565,301},{619,333},{662,395},{594,458},{529,415},{477,420},{446,375}},
				{{758,347},{820,284},{881,327},{931,390},{903,452},{844,422},{802,441},{799,399}},
				{{107,311},{152,286},{166,305},{134,335},{89,341}},
				{{377,87},{417,59},{442,77},{413,104}},
				{{706,368},{727,358},{736,401},{708,396}}
			};
			for (const TArray<FVector2f>& Control : Shores)
			{
				TArray<FVector2f> Poly = BuildCoastPolygon(Rng, Control, 0.71f);
				OutContinents.Outlines.Add(Poly);
				TriangulateContourPolygon(OutContinents.Vertices, OutContinents.Indices, MoveTemp(Poly));
			}
		}
	}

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
		const FColor& Tint)
	{
		if (RadiusPx <= 0.5f || Segments < 6 || DiameterCm <= 1.f)
		{
			return;
		}
		const float HalfWorldCm = DiameterCm * 0.5f;
		const float InvSizeX = 1.f / FMath::Max(1.f, LayerDef.SizeXYCm.X);
		const float InvSizeY = 1.f / FMath::Max(1.f, LayerDef.SizeXYCm.Y);

		auto WorldToUv = [&](const FVector2f& WorldXY) -> FVector2f
		{
			return FVector2f((WorldXY.X - LayerDef.OriginXYCm.X) * InvSizeX, (WorldXY.Y - LayerDef.OriginXYCm.Y) * InvSizeY);
		};

		FPosUvVertex CenterV;
		CenterV.Pos = CenterPx;
		CenterV.UV = WorldToUv(CenterWorldXYCm);

		for (int32 i = 0; i < Segments; ++i)
		{
			const float A0 = (2.f * PI * i) / Segments;
			const float A1 = (2.f * PI * (i + 1)) / Segments;
			const FVector2f D0(FMath::Cos(A0), FMath::Sin(A0));
			const FVector2f D1(FMath::Cos(A1), FMath::Sin(A1));

			FPosUvVertex P0;
			P0.Pos = CenterPx + D0 * RadiusPx;
			P0.UV = WorldToUv(CenterWorldXYCm + D0 * HalfWorldCm);

			FPosUvVertex P1;
			P1.Pos = CenterPx + D1 * RadiusPx;
			P1.UV = WorldToUv(CenterWorldXYCm + D1 * HalfWorldCm);

			AppendUvClippedTriangle(OutVerts, OutIndices, Transform, CenterV, P0, P1, Tint);
		}
	}

	void AppendClippedTexturedRect(
		TArray<FSlateVertex>& OutVerts,
		TArray<SlateIndex>& OutIndices,
		const FSlateRenderTransform& Transform,
		const FVector2f& RectMinPx,
		const FVector2f& RectSizePx,
		const FVector2f& ViewCenterWorldXYCm,
		float PixelsPerCm,
		const FOutpostMapLayerDef& LayerDef,
		const FColor& Tint)
	{
		if (RectSizePx.X <= 1.f || RectSizePx.Y <= 1.f || PixelsPerCm <= 1e-9f)
		{
			return;
		}
		const FVector2f RectCenterPx = RectMinPx + RectSizePx * 0.5f;
		const FVector2f ImgMinPx = RectCenterPx + (LayerDef.OriginXYCm - ViewCenterWorldXYCm) * PixelsPerCm;
		const FVector2f ImgMaxPx = RectCenterPx + (LayerDef.OriginXYCm + LayerDef.SizeXYCm - ViewCenterWorldXYCm) * PixelsPerCm;
		const FVector2f RectMaxPx = RectMinPx + RectSizePx;

		// Intersect image bounds with visible map rectangle so pixels outside [0..1] are never sampled.
		const float X0 = FMath::Max(RectMinPx.X, ImgMinPx.X);
		const float Y0 = FMath::Max(RectMinPx.Y, ImgMinPx.Y);
		const float X1 = FMath::Min(RectMaxPx.X, ImgMaxPx.X);
		const float Y1 = FMath::Min(RectMaxPx.Y, ImgMaxPx.Y);
		if (X1 <= X0 + 0.5f || Y1 <= Y0 + 0.5f)
		{
			return;
		}

		const float ImgW = FMath::Max(1e-4f, ImgMaxPx.X - ImgMinPx.X);
		const float ImgH = FMath::Max(1e-4f, ImgMaxPx.Y - ImgMinPx.Y);
		const float U0 = FMath::Clamp((X0 - ImgMinPx.X) / ImgW, 0.f, 1.f);
		const float V0 = FMath::Clamp((Y0 - ImgMinPx.Y) / ImgH, 0.f, 1.f);
		const float U1 = FMath::Clamp((X1 - ImgMinPx.X) / ImgW, 0.f, 1.f);
		const float V1 = FMath::Clamp((Y1 - ImgMinPx.Y) / ImgH, 0.f, 1.f);

		const SlateIndex Base = static_cast<SlateIndex>(OutVerts.Num());
		OutVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X0, Y0), FVector2f(U0, V0), Tint));
		OutVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X1, Y0), FVector2f(U1, V0), Tint));
		OutVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X1, Y1), FVector2f(U1, V1), Tint));
		OutVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X0, Y1), FVector2f(U0, V1), Tint));
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 1); OutIndices.Add(Base + 2);
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 2); OutIndices.Add(Base + 3);
	}
}
