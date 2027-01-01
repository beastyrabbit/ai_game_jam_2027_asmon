#include "OutpostHud.h"

#include "Brushes/SlateColorBrush.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostMovement.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/SLeafWidget.h"

static TAutoConsoleVariable<float> CVarShotEvery(
	TEXT("outpost.ShotEvery"),
	0.f,
	TEXT("Saves a screenshot every so many seconds, for tests"));

static TAutoConsoleVariable<int32> CVarHudDebug(
	TEXT("outpost.HudDebug"),
	0,
	TEXT("1: shows FPS, ping, mouse speed, kills and control hints in the HUD"));

static TAutoConsoleVariable<float> CVarHudScale(
	TEXT("outpost.HudScale"),
	0.f,
	TEXT("HUD size in percent (50..150). 0 uses scalePercent from Content/Data/hud.json"));

static TAutoConsoleVariable<FString> CVarHudAmmoMode(
	TEXT("outpost.HudAmmoMode"),
	FString(),
	TEXT("Overrides ammo display mode: both, number, or bars. Empty uses hud.json"));

static TAutoConsoleVariable<FString> CVarHudLang(
	TEXT("outpost.HudLang"),
	FString(),
	TEXT("Switches UI culture at runtime (e.g. en or de). Empty keeps active culture"));

static TAutoConsoleVariable<float> CVarHudTestDamage(
	TEXT("outpost.HudTestDamage"),
	-1.f,
	TEXT("If >= 0, forces the damage direction arc at the given clockwise angle in degrees for testing"));

namespace
{
	const FString HudLocalizationNamespace = TEXT("Outpost.Hud");

	// Reference-resolution constants mirrored from the approved "Linie" design.
	constexpr float RefHealthBaselineY = 1004.f;
	constexpr float RefSkillsY = 972.f;
	constexpr float RefQuestTopY = 262.f;
	constexpr float LowHealthFraction = 0.35f;
	constexpr float HurtArcDuration = 0.55f;
	constexpr float HurtVignetteDuration = 0.35f;
	constexpr float EstimatedDodgeCooldownSeconds = 1.6f;

	float ComputeSkillsTotalWidth(const FOutpostHudSizesConfig& Sizes)
	{
		// 9 slots with 3 group breaks (after slots 3, 5 and 8).
		return 9.f * Sizes.SkillStep + 3.f * Sizes.SkillGroupGap;
	}

	EOutpostHudAmmoMode ParseAmmoMode(const FString& Value, EOutpostHudAmmoMode Fallback)
	{
		if (Value.Equals(TEXT("number"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("zahl"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudAmmoMode::Number;
		}
		if (Value.Equals(TEXT("bars"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("striche"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudAmmoMode::Bars;
		}
		if (Value.Equals(TEXT("both"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("beides"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudAmmoMode::Both;
		}
		return Fallback;
	}

	EOutpostHudVariant ParseVariant(const FString& Value)
	{
		if (Value.Equals(TEXT("bar"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("leiste"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudVariant::Bar;
		}
		return EOutpostHudVariant::Line;
	}

	EOutpostHudSkillState ParseSkillState(const FString& Value)
	{
		if (Value.Equals(TEXT("next"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudSkillState::Next;
		}
		if (Value.Equals(TEXT("cd"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("cooldown"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudSkillState::Cooldown;
		}
		if (Value.Equals(TEXT("done"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudSkillState::Done;
		}
		if (Value.Equals(TEXT("lock"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("locked"), ESearchCase::IgnoreCase))
		{
			return EOutpostHudSkillState::Locked;
		}
		return EOutpostHudSkillState::Ready;
	}

	/** Pre-triangulated 2D polygon mesh in normalized coordinates (either [0..1] or SVG viewbox space). */
	struct FOutpostVectorMesh
	{
		FVector2f ViewSize = FVector2f(1.f, 1.f);
		TArray<FVector2f> Vertices;
		TArray<uint16> Indices;
		// Cutout sub-polygons drawn in shadow tone to preserve even-odd holes cleanly.
		TArray<FVector2f> CutoutVertices;
		TArray<uint16> CutoutIndices;
	};

	float SignedPolygonArea(const TArray<FVector2f>& Pts)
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

	float Cross2D(const FVector2f& O, const FVector2f& A, const FVector2f& B)
	{
		return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X);
	}

	bool PointInTriangle2D(const FVector2f& P, const FVector2f& A, const FVector2f& B, const FVector2f& C)
	{
		const float C1 = Cross2D(A, B, P);
		const float C2 = Cross2D(B, C, P);
		const float C3 = Cross2D(C, A, P);
		return C1 >= -1e-4f && C2 >= -1e-4f && C3 >= -1e-4f;
	}

	/** Ear-clipping triangulation for simple (possibly concave) 2D polygons. Runs once at widget init. */
	void AppendPolygonTriangulated(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, TArray<FVector2f> Polygon)
	{
		if (Polygon.Num() < 3)
		{
			return;
		}
		// Enforce positive signed area (CCW in screen Y-down coordinates => Cross2D > 0 for convex ear).
		if (SignedPolygonArea(Polygon) < 0.f)
		{
			Algo::Reverse(Polygon);
		}
		const uint16 BaseVertex = static_cast<uint16>(OutVerts.Num());
		OutVerts.Append(Polygon);

		TArray<int32> Remaining;
		Remaining.Reserve(Polygon.Num());
		for (int32 i = 0; i < Polygon.Num(); ++i)
		{
			Remaining.Add(i);
		}

		int32 Guard = Polygon.Num() * Polygon.Num();
		while (Remaining.Num() > 3 && Guard-- > 0)
		{
			bool bClipped = false;
			const int32 Count = Remaining.Num();
			for (int32 i = 0; i < Count; ++i)
			{
				const int32 PrevIdx = Remaining[(i + Count - 1) % Count];
				const int32 CurrIdx = Remaining[i];
				const int32 NextIdx = Remaining[(i + 1) % Count];
				const FVector2f& A = Polygon[PrevIdx];
				const FVector2f& B = Polygon[CurrIdx];
				const FVector2f& C = Polygon[NextIdx];
				if (Cross2D(A, B, C) <= 1e-4f)
				{
					continue;
				}
				bool bContainsAny = false;
				for (int32 j = 0; j < Count; ++j)
				{
					const int32 TestIdx = Remaining[j];
					if (TestIdx == PrevIdx || TestIdx == CurrIdx || TestIdx == NextIdx)
					{
						continue;
					}
					if (PointInTriangle2D(Polygon[TestIdx], A, B, C))
					{
						bContainsAny = true;
						break;
					}
				}
				if (!bContainsAny)
				{
					OutIndices.Add(BaseVertex + static_cast<uint16>(PrevIdx));
					OutIndices.Add(BaseVertex + static_cast<uint16>(CurrIdx));
					OutIndices.Add(BaseVertex + static_cast<uint16>(NextIdx));
					Remaining.RemoveAt(i);
					bClipped = true;
					break;
				}
			}
			if (!bClipped)
			{
				break;
			}
		}
		if (Remaining.Num() == 3)
		{
			OutIndices.Add(BaseVertex + static_cast<uint16>(Remaining[0]));
			OutIndices.Add(BaseVertex + static_cast<uint16>(Remaining[1]));
			OutIndices.Add(BaseVertex + static_cast<uint16>(Remaining[2]));
		}
	}

	void AppendRectMesh(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, float X, float Y, float W, float H)
	{
		const uint16 Base = static_cast<uint16>(OutVerts.Num());
		OutVerts.Add(FVector2f(X, Y));
		OutVerts.Add(FVector2f(X + W, Y));
		OutVerts.Add(FVector2f(X + W, Y + H));
		OutVerts.Add(FVector2f(X, Y + H));
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 1); OutIndices.Add(Base + 2);
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 2); OutIndices.Add(Base + 3);
	}

	void AppendCircleMesh(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, FVector2f Center, float Radius, int32 Segments)
	{
		const uint16 CenterIdx = static_cast<uint16>(OutVerts.Num());
		OutVerts.Add(Center);
		for (int32 i = 0; i < Segments; ++i)
		{
			const float Angle = (2.f * PI * i) / Segments;
			OutVerts.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
		for (int32 i = 0; i < Segments; ++i)
		{
			const uint16 Next = static_cast<uint16>((i + 1) % Segments);
			OutIndices.Add(CenterIdx);
			OutIndices.Add(CenterIdx + 1 + static_cast<uint16>(i));
			OutIndices.Add(CenterIdx + 1 + Next);
		}
	}

	void AppendThickSegmentMesh(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, FVector2f A, FVector2f B, float Thickness)
	{
		const FVector2f Delta = B - A;
		const float Len = Delta.Size();
		if (Len <= 1e-4f)
		{
			return;
		}
		const FVector2f Normal(-Delta.Y / Len, Delta.X / Len);
		const FVector2f Half = Normal * (Thickness * 0.5f);
		const uint16 Base = static_cast<uint16>(OutVerts.Num());
		OutVerts.Add(A - Half);
		OutVerts.Add(B - Half);
		OutVerts.Add(B + Half);
		OutVerts.Add(A + Half);
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 1); OutIndices.Add(Base + 2);
		OutIndices.Add(Base + 0); OutIndices.Add(Base + 2); OutIndices.Add(Base + 3);
	}

	/** Builds weapon silhouettes matching the exact polygons in the approved "Linie" reference. */
	void BuildWeaponSilhouettes(TMap<FName, FOutpostVectorMesh>& OutMap)
	{
		// Carbine (240 x 72)
		{
			FOutpostVectorMesh Mesh;
			Mesh.ViewSize = FVector2f(240.f, 72.f);
			AppendPolygonTriangulated(Mesh.Vertices, Mesh.Indices, {
				{0,24},{40,20},{62,20},{70,6},{128,6},{136,20},{176,20},{176,24},{214,24},{214,20},
				{238,20},{238,36},{214,36},{214,32},{200,32},{196,42},{132,42},{126,66},{104,66},
				{110,42},{88,42},{78,64},{60,64},{68,42},{44,40},{30,50},{0,50}
			});
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {80,12},{76,20},{126,20},{122,12} });
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 146.f, 27.f, 12.f, 7.f);
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 164.f, 27.f, 12.f, 7.f);
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 182.f, 28.f, 10.f, 6.f);
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {9,30},{9,43},{27,43},{35,28} });
			OutMap.Add(TEXT("carbine"), MoveTemp(Mesh));
		}

		// Heavy (240 x 84)
		{
			FOutpostVectorMesh Mesh;
			Mesh.ViewSize = FVector2f(240.f, 84.f);
			AppendPolygonTriangulated(Mesh.Vertices, Mesh.Indices, {
				{0,22},{18,18},{60,18},{66,9},{96,9},{102,18},{160,20},{178,24},{178,23},{200,23},
				{206,16},{236,16},{240,21},{240,43},{236,48},{206,48},{200,41},{178,41},{176,50},
				{150,50},{146,57},{136,57},{134,50},{118,50},{118,80},{72,80},{72,50},{54,50},
				{46,70},{30,70},{36,50},{18,50},{0,56}
			});
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {71,14},{68,18},{94,18},{91,14} });
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 212.f, 22.f, 5.f, 20.f);
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 221.f, 22.f, 5.f, 20.f);
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {112,26},{116,34},{128,34},{124,26} });
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {131,27},{135,35},{147,35},{143,27} });
			AppendPolygonTriangulated(Mesh.CutoutVertices, Mesh.CutoutIndices, { {150,28},{154,36},{164,36},{160,28} });
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 78.f, 58.f, 34.f, 4.f);
			OutMap.Add(TEXT("heavy"), MoveTemp(Mesh));
		}

		// Pistol (96 x 60)
		{
			FOutpostVectorMesh Mesh;
			Mesh.ViewSize = FVector2f(96.f, 60.f);
			AppendPolygonTriangulated(Mesh.Vertices, Mesh.Indices, {
				{0,9},{58,6},{94,6},{94,24},{54,24},{50,31},{40,31},{33,57},{10,57},{17,27},{0,25}
			});
			AppendRectMesh(Mesh.CutoutVertices, Mesh.CutoutIndices, 60.f, 12.f, 26.f, 4.f);
			OutMap.Add(TEXT("pistol"), MoveTemp(Mesh));
		}
	}

	/** Builds crisp geometric vector icons in normalized [0..1] space for skills, statuses and postures. */
	void BuildIcons(TMap<FName, FOutpostVectorMesh>& OutMap)
	{
		// blast: 8-point starburst
		{
			FOutpostVectorMesh M;
			TArray<FVector2f> Pts;
			for (int32 i = 0; i < 16; ++i)
			{
				const float A = (2.f * PI * i) / 16.f - PI * 0.5f;
				const float R = (i % 2 == 0) ? 0.48f : 0.21f;
				Pts.Add(FVector2f(0.5f + FMath::Cos(A) * R, 0.5f + FMath::Sin(A) * R));
			}
			AppendPolygonTriangulated(M.Vertices, M.Indices, Pts);
			OutMap.Add(TEXT("blast"), MoveTemp(M));
		}

		// surge: lightning bolt
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.58f,0.04f},{0.16f,0.55f},{0.46f,0.55f},{0.36f,0.96f},{0.84f,0.42f},{0.54f,0.42f}
			});
			OutMap.Add(TEXT("surge"), MoveTemp(M));
		}

		// salvo: 3 staggered diagonal bolts
		{
			FOutpostVectorMesh M;
			for (int32 i = 0; i < 3; ++i)
			{
				const float Ox = 0.08f + i * 0.22f;
				const float Oy = 0.28f - i * 0.10f;
				AppendPolygonTriangulated(M.Vertices, M.Indices, {
					{Ox + 0.34f, Oy},{Ox + 0.40f, Oy + 0.14f},{Ox + 0.10f, Oy + 0.46f},{Ox, Oy + 0.36f}
				});
			}
			OutMap.Add(TEXT("salvo"), MoveTemp(M));
		}

		// spark: 4-point star
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.04f},{0.61f,0.39f},{0.96f,0.50f},{0.61f,0.61f},
				{0.50f,0.96f},{0.39f,0.61f},{0.04f,0.50f},{0.39f,0.39f}
			});
			OutMap.Add(TEXT("spark"), MoveTemp(M));
		}

		// mend: bold cross
		{
			FOutpostVectorMesh M;
			AppendRectMesh(M.Vertices, M.Indices, 0.37f, 0.10f, 0.26f, 0.80f);
			AppendRectMesh(M.Vertices, M.Indices, 0.10f, 0.37f, 0.80f, 0.26f);
			OutMap.Add(TEXT("mend"), MoveTemp(M));
		}

		// plate: heraldic shield
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.06f},{0.88f,0.20f},{0.84f,0.58f},{0.50f,0.94f},{0.16f,0.58f},{0.12f,0.20f}
			});
			AppendPolygonTriangulated(M.CutoutVertices, M.CutoutIndices, {
				{0.50f,0.22f},{0.72f,0.31f},{0.69f,0.54f},{0.50f,0.77f},{0.31f,0.54f},{0.28f,0.31f}
			});
			OutMap.Add(TEXT("plate"), MoveTemp(M));
		}

		// oil / drop: droplet
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.06f},{0.74f,0.44f},{0.82f,0.64f},{0.76f,0.82f},{0.62f,0.93f},
				{0.38f,0.93f},{0.24f,0.82f},{0.18f,0.64f},{0.26f,0.44f}
			});
			OutMap.Add(TEXT("oil"), M);
			OutMap.Add(TEXT("drop"), MoveTemp(M));
		}

		// stomp: downward impact arrow + shock arc
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.38f,0.08f},{0.62f,0.08f},{0.62f,0.46f},{0.80f,0.46f},{0.50f,0.78f},{0.20f,0.46f},{0.38f,0.46f}
			});
			AppendRectMesh(M.Vertices, M.Indices, 0.12f, 0.82f, 0.76f, 0.11f);
			OutMap.Add(TEXT("stomp"), MoveTemp(M));
		}

		// sun: central disc + 8 rays
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.5f, 0.5f), 0.22f, 14);
			for (int32 i = 0; i < 8; ++i)
			{
				const float A = (2.f * PI * i) / 8.f;
				const FVector2f Dir(FMath::Cos(A), FMath::Sin(A));
				AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.5f, 0.5f) + Dir * 0.30f, FVector2f(0.5f, 0.5f) + Dir * 0.48f, 0.08f);
			}
			OutMap.Add(TEXT("sun"), MoveTemp(M));
		}

		// flame: stylized fire tongue
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.52f,0.05f},{0.72f,0.34f},{0.82f,0.58f},{0.76f,0.82f},{0.58f,0.95f},
				{0.36f,0.95f},{0.20f,0.78f},{0.18f,0.54f},{0.34f,0.32f},{0.42f,0.46f}
			});
			OutMap.Add(TEXT("flame"), MoveTemp(M));
		}

		// check: tick mark for completed combo step
		{
			FOutpostVectorMesh M;
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.14f, 0.56f), FVector2f(0.42f, 0.84f), 0.16f);
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.38f, 0.84f), FVector2f(0.88f, 0.20f), 0.16f);
			OutMap.Add(TEXT("check"), MoveTemp(M));
		}

		// Stance: Standing
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.50f, 0.16f), 0.11f, 10);
			AppendRectMesh(M.Vertices, M.Indices, 0.38f, 0.30f, 0.24f, 0.34f);
			AppendRectMesh(M.Vertices, M.Indices, 0.38f, 0.64f, 0.10f, 0.32f);
			AppendRectMesh(M.Vertices, M.Indices, 0.52f, 0.64f, 0.10f, 0.32f);
			OutMap.Add(TEXT("stance_stand"), MoveTemp(M));
		}

		// Stance: Crouching
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.46f, 0.32f), 0.11f, 10);
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.34f,0.46f},{0.58f,0.46f},{0.68f,0.70f},{0.52f,0.74f},{0.32f,0.68f}
			});
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.60f, 0.68f), FVector2f(0.72f, 0.92f), 0.12f);
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.42f, 0.68f), FVector2f(0.30f, 0.92f), 0.12f);
			OutMap.Add(TEXT("stance_crouch"), MoveTemp(M));
		}

		// Stance: Prone
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.84f, 0.66f), 0.11f, 10);
			AppendRectMesh(M.Vertices, M.Indices, 0.14f, 0.68f, 0.58f, 0.16f);
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.64f, 0.72f), FVector2f(0.86f, 0.86f), 0.10f);
			OutMap.Add(TEXT("stance_prone"), MoveTemp(M));
		}
	}
}

namespace OutpostHudLayout
{
	FOutpostHudLayoutMetrics ComputeLayoutMetrics(const FVector2f& ViewportSize, const FOutpostHudConfig& Config, float ScalePercentOverride)
	{
		FOutpostHudLayoutMetrics M;
		M.Viewport = FVector2f(FMath::Max(320.f, ViewportSize.X), FMath::Max(240.f, ViewportSize.Y));

		const float RefHeight = FMath::Max(360.f, Config.ReferenceHeight);
		const float RequestedPct = ScalePercentOverride > 0.f ? ScalePercentOverride : Config.ScalePercent;
		const float ClampedPct = FMath::Clamp(RequestedPct, MinScalePercent, MaxScalePercent);
		float Scale = (M.Viewport.Y / RefHeight) * (ClampedPct / 100.f);

		// Keep ultrawide (21:9) comfortably inset from far screen edges while preserving safe margins on 16:9.
		const float Aspect = M.Viewport.X / M.Viewport.Y;
		const float Wide16x9Width = M.Viewport.Y * (16.f / 9.f);
		const float UltrawideExtraMargin = Aspect > (16.f / 9.f + 0.05f)
			? (M.Viewport.X - Wide16x9Width) * 0.22f
			: 0.f;

		// Ensure the three bottom blocks (health, skills, ammo) plus safe margins never overlap even at 150% HUD scale.
		const float SkillsUnscaledW = ComputeSkillsTotalWidth(Config.Sizes);
		const float MinBottomGapUnscaled = 28.f;
		const float TotalBottomWithMargins =
			2.f * Config.SafeMarginX + Config.Sizes.HealthWidth + SkillsUnscaledW + Config.Sizes.AmmoWidth + 2.f * MinBottomGapUnscaled;
		const float AvailableBottomW = FMath::Max(120.f, M.Viewport.X - 2.f * UltrawideExtraMargin);
		if (TotalBottomWithMargins * Scale > AvailableBottomW)
		{
			Scale = AvailableBottomW / FMath::Max(1.f, TotalBottomWithMargins);
		}
		// Keep top-right minimap + quest + bottom ammo well clear of the central combat sightline.
		const float MaxHeightScale = (M.Viewport.Y * 0.24f) / FMath::Max(1.f, Config.Sizes.MinimapRadius * 2.f + 60.f);
		Scale = FMath::Min(Scale, FMath::Max(0.25f, MaxHeightScale * 1.45f));

		M.Scale = Scale;
		M.SafeLeft = FMath::Max(16.f, Config.SafeMarginX * Scale + UltrawideExtraMargin);
		M.SafeRight = M.Viewport.X - M.SafeLeft;
		M.SafeTop = FMath::Max(16.f, Config.SafeMarginY * Scale);
		M.SafeBottom = M.Viewport.Y - FMath::Max(16.f, 44.f * Scale);
		M.BaseLineY = M.Viewport.Y - (RefHeight - RefHealthBaselineY) * Scale;

		// Central free zone (at least middle 40% width x 50% height around reticle stays clear of HUD chrome).
		const float ClearW = M.Viewport.X * 0.40f;
		const float ClearH = M.Viewport.Y * 0.50f;
		M.CenterClearZone = { (M.Viewport.X - ClearW) * 0.5f, (M.Viewport.Y - ClearH) * 0.5f, ClearW, ClearH };

		// Bottom-left: status icons + health line + dodge bars + posture
		const float HealthW = Config.Sizes.HealthWidth * Scale;
		const float HealthTop = M.BaseLineY - 58.f * Scale;
		const float HealthBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 42.f * Scale);
		M.HealthBlock = { M.SafeLeft, HealthTop, HealthW, FMath::Max(1.f, HealthBottom - HealthTop) };

		// Bottom-center: skills 1..9
		const float SkillsW = SkillsUnscaledW * Scale;
		const float SkillsTop = M.BaseLineY - (RefHealthBaselineY - RefSkillsY + 18.f) * Scale;
		const float SkillsBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 34.f * Scale);
		M.SkillsBlock = { (M.Viewport.X - SkillsW) * 0.5f, SkillsTop, SkillsW, FMath::Max(1.f, SkillsBottom - SkillsTop) };

		// Bottom-right: weapon silhouette + ammo number/bars + weapon sets + spare magazines
		const float AmmoW = Config.Sizes.AmmoWidth * Scale;
		const float AmmoTop = M.BaseLineY - 96.f * Scale;
		const float AmmoBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 46.f * Scale);
		M.AmmoBlock = { M.SafeRight - AmmoW, AmmoTop, AmmoW, FMath::Max(1.f, AmmoBottom - AmmoTop) };

		// Top-right: circular minimap
		const float MapDiameter = Config.Sizes.MinimapRadius * 2.f * Scale;
		M.MinimapBlock = { M.SafeRight - MapDiameter, M.SafeTop, MapDiameter, MapDiameter };

		// Right below minimap: quest objective
		const float QuestTop = FMath::Max(M.MinimapBlock.Bottom() + 24.f * Scale, RefQuestTopY * Scale);
		const float QuestW = FMath::Min(360.f * Scale, (M.SafeRight - M.CenterClearZone.Right()) - 12.f * Scale);
		const float SafeQuestW = FMath::Max(120.f * Scale, QuestW);
		M.QuestBlock = { M.SafeRight - SafeQuestW, QuestTop, SafeQuestW, 64.f * Scale };

		return M;
	}

	void RegisterLocalization(const FOutpostHudConfig& Config)
	{
		if (Config.Localization.IsEmpty())
		{
			return;
		}
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostHudLocEntry& Entry : Config.Localization)
		{
			if (Entry.Key.IsEmpty() || Entry.En.IsEmpty())
			{
				continue;
			}
			FPolyglotTextData Data(ELocalizedTextSourceCategory::Game, HudLocalizationNamespace, Entry.Key, Entry.En, TEXT("en"));
			if (!Entry.De.IsEmpty())
			{
				Data.AddLocalizedString(TEXT("de"), Entry.De);
			}
			Entries.Add(MoveTemp(Data));
		}
		if (!Entries.IsEmpty())
		{
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries, true);
		}
	}

	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish)
	{
		FText Found;
		if (!Key.IsEmpty() && FText::FindTextInLiveTable_Advanced(FTextKey(HudLocalizationNamespace), FTextKey(Key), Found))
		{
			return Found;
		}
		return FText::FromString(FallbackEnglish);
	}

	bool LoadConfigFromFile(const FString& FilePath, FOutpostHudConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read HUD config file '%s'"), *FilePath);
			}
			return false;
		}
		FOutpostHudConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, true, &Reason))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Invalid HUD config '%s': %s"), *FilePath, *Reason.ToString());
			}
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}
}

/**
 * Pure-Slate HUD renderer for the "Linie" combat interface.
 * Allocates fonts, brushes, vector silhouettes and scratch vertex buffers once, keeping OnPaint free of per-frame heap churn.
 */
class SOutpostHudWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostHudWidget) {}
		SLATE_ARGUMENT(const FOutpostHudConfig*, Config)
		SLATE_ARGUMENT(const FOutpostHudSnapshot*, Snapshot)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		ConfigPtr = InArgs._Config;
		SnapshotPtr = InArgs._Snapshot;
		SetVisibility(EVisibility::HitTestInvisible);

		BuildWeaponSilhouettes(WeaponMeshes);
		BuildIcons(IconMeshes);
		LoadFontAsset();

		// Pre-allocate scratch buffers once to avoid per-frame allocations inside OnPaint.
		ScratchVerts.Reserve(2048);
		ScratchIndices.Reserve(4096);
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		if (!ConfigPtr || !SnapshotPtr || !SnapshotPtr->bValid)
		{
			return LayerId;
		}
		if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}

		const FOutpostHudConfig& Cfg = *ConfigPtr;
		const FOutpostHudSnapshot& Snap = *SnapshotPtr;
		const FVector2f ViewSize = AllottedGeometry.GetLocalSize();
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f)
		{
			return LayerId;
		}

		const FOutpostHudLayoutMetrics M = OutpostHudLayout::ComputeLayoutMetrics(ViewSize, Cfg, Snap.ScalePercent);
		EnsureFontsForScale(M.Scale, Cfg);

		const FLinearColor Ink = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Ink, FLinearColor(1.f, 0.973f, 0.918f, 1.f));
		const FLinearColor Accent = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Accent, FLinearColor(1.f, 0.761f, 0.278f, 1.f));
		const FLinearColor Danger = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Danger, FLinearColor(1.f, 0.384f, 0.282f, 1.f));
		const FLinearColor Shadow = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Shadow, FLinearColor(0.043f, 0.039f, 0.035f, 1.f));

		const FSlateRenderTransform& RenderTransform = AllottedGeometry.GetAccumulatedRenderTransform();
		const FSlateResourceHandle WhiteHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);

		// Batch 1: Soft bottom legibility shade + damage vignette (custom verts, 0 allocations).
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendBottomShade(RenderTransform, ViewSize, Cfg.Sizes.BottomShadeHeight * M.Scale, Shadow);
		if (Snap.HurtAge < HurtVignetteDuration)
		{
			const float Alpha = 0.22f * (1.f - Snap.HurtAge / HurtVignetteDuration);
			AppendRectVerts(RenderTransform, 0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(Danger.R, Danger.G, Danger.B, Alpha));
		}
		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Batch 2: All clean flat vector shapes (bars, silhouettes, icons, minimap, reticle, damage arc).
		ScratchVerts.Reset();
		ScratchIndices.Reset();

		DrawHealthAndPostureGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawSkillsGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawAmmoAndWeaponGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawReticleAndDamageArcGeometry(RenderTransform, ViewSize, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawMinimapAndQuestGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);

		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Batch 3: All crisp outlined text labels (no text boxes, Libre Franklin + monospaced counters).
		DrawHealthAndPostureText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Accent, Danger);
		DrawSkillsText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Accent, Danger);
		DrawAmmoAndWeaponText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Danger);
		DrawReticleWarningsText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Danger);
		DrawQuestText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink);

		if (Snap.bShowDebug)
		{
			DrawDebugOverlayText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink);
		}

		return LayerId + 1;
	}

private:
	void LoadFontAsset()
	{
		if (!ConfigPtr)
		{
			return;
		}
		const FString FullPath = FPaths::ProjectContentDir() / ConfigPtr->FontFile;
		if (IFileManager::Get().FileExists(*FullPath))
		{
			CompositeFont = MakeShared<FStandaloneCompositeFont>(
				FName(TEXT("LibreFranklin")),
				FullPath,
				EFontHinting::Default,
				EFontLoadingPolicy::LazyLoad);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost hud: font file '%s' missing, falling back to Slate default font"), *FullPath);
		}
	}

	FSlateFontInfo MakeFont(float UnscaledSize, float Scale, bool bMonospaced, const FLinearColor& OutlineColor, int32 OutlinePx) const
	{
		const float PtSize = FMath::Max(7.f, UnscaledSize * Scale * 0.75f);
		const FFontOutlineSettings Outline(FMath::Max(1, FMath::RoundToInt(OutlinePx * Scale)), OutlineColor);
		FSlateFontInfo Info = CompositeFont.IsValid()
			? FSlateFontInfo(CompositeFont, PtSize, FName(TEXT("LibreFranklin")), Outline)
			: FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), PtSize, Outline);
		if (bMonospaced)
		{
			Info.bForceMonospaced = true;
			Info.MonospacedWidth = 0.62f;
		}
		return Info;
	}

	void EnsureFontsForScale(float Scale, const FOutpostHudConfig& Cfg) const
	{
		const float Quantized = FMath::RoundToFloat(Scale * 50.f) / 50.f;
		if (FMath::IsNearlyEqual(CachedFontScale, Quantized))
		{
			return;
		}
		CachedFontScale = Quantized;
		FLinearColor OutlineCol = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Shadow, FLinearColor(0.043f, 0.039f, 0.035f, 1.f));
		OutlineCol.A = 0.55f;

		FontAmmoBig = MakeFont(62.f, Quantized, true, OutlineCol, 2);
		FontHealthLow = MakeFont(34.f, Quantized, true, OutlineCol, 2);
		FontSkillCd = MakeFont(25.f, Quantized, true, OutlineCol, 2);
		FontQuestMain = MakeFont(22.f, Quantized, false, OutlineCol, 2);
		FontQuestSub = MakeFont(19.f, Quantized, false, OutlineCol, 1);
		FontKey = MakeFont(18.f, Quantized, false, OutlineCol, 1);
		FontSmall = MakeFont(16.f, Quantized, false, OutlineCol, 1);
	}

	void FlushCustomVerts(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FSlateResourceHandle& Handle) const
	{
		if (ScratchVerts.IsEmpty() || ScratchIndices.IsEmpty())
		{
			return;
		}
		FSlateDrawElement::MakeCustomVerts(
			OutDrawElements,
			LayerId,
			Handle,
			ScratchVerts,
			ScratchIndices,
			nullptr,
			0,
			0,
			ESlateDrawEffect::None);
	}

	static FColor ToVertColor(const FLinearColor& Color, float AlphaMult = 1.f)
	{
		FLinearColor Adjusted = Color;
		Adjusted.A = FMath::Clamp(Color.A * AlphaMult, 0.f, 1.f);
		return Adjusted.ToFColor(true);
	}

	void AppendRectVerts(const FSlateRenderTransform& Transform, float X, float Y, float W, float H, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		if (W <= 0.1f || H <= 0.1f || Color.A * AlphaMult <= 0.001f)
		{
			return;
		}
		const FColor C = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + W, Y + H), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y + H), FVector2f::ZeroVector, C));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendBottomShade(const FSlateRenderTransform& Transform, const FVector2f& ViewSize, float Height, const FLinearColor& Shadow) const
	{
		const float TopY = FMath::Max(0.f, ViewSize.Y - Height);
		const float MidY = TopY + Height * 0.55f;
		const FColor C0 = ToVertColor(Shadow, 0.0f);
		const FColor C1 = ToVertColor(Shadow, 0.25f);
		const FColor C2 = ToVertColor(Shadow, 0.72f);

		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.f, TopY), FVector2f::ZeroVector, C0));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(ViewSize.X, TopY), FVector2f::ZeroVector, C0));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.f, MidY), FVector2f::ZeroVector, C1));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(ViewSize.X, MidY), FVector2f::ZeroVector, C1));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.f, ViewSize.Y), FVector2f::ZeroVector, C2));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(ViewSize.X, ViewSize.Y), FVector2f::ZeroVector, C2));

		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 3);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 3); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3); ScratchIndices.Add(Base + 5);
		ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 5); ScratchIndices.Add(Base + 4);
	}

	void AppendTriangleVerts(const FSlateRenderTransform& Transform, FVector2f A, FVector2f B, FVector2f C, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, C, FVector2f::ZeroVector, Col));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
	}

	void AppendQuadSegment(const FSlateRenderTransform& Transform, FVector2f A, FVector2f B, float Thickness, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		const FVector2f D = B - A;
		const float Len = D.Size();
		if (Len <= 0.1f)
		{
			return;
		}
		const FVector2f N(-D.Y / Len, D.X / Len);
		const FVector2f H = N * (Thickness * 0.5f);
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A - H, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B - H, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B + H, FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A + H, FVector2f::ZeroVector, Col));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendDiscVerts(const FSlateRenderTransform& Transform, FVector2f Center, float Radius, int32 Segments, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		if (Radius <= 0.2f || Segments < 3)
		{
			return;
		}
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex CenterIdx = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center, FVector2f::ZeroVector, Col));
		for (int32 i = 0; i < Segments; ++i)
		{
			const float A = (2.f * PI * i) / Segments;
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius, FVector2f::ZeroVector, Col));
		}
		for (int32 i = 0; i < Segments; ++i)
		{
			const SlateIndex Next = static_cast<SlateIndex>((i + 1) % Segments);
			ScratchIndices.Add(CenterIdx);
			ScratchIndices.Add(CenterIdx + 1 + static_cast<SlateIndex>(i));
			ScratchIndices.Add(CenterIdx + 1 + Next);
		}
	}

	void AppendArcVerts(
		const FSlateRenderTransform& Transform,
		FVector2f Center,
		float Radius,
		float Thickness,
		float StartDeg,
		float EndDeg,
		int32 Segments,
		const FLinearColor& Color,
		float AlphaMult = 1.f) const
	{
		if (Segments < 2 || Thickness <= 0.1f)
		{
			return;
		}
		const float InnerR = FMath::Max(0.5f, Radius - Thickness * 0.5f);
		const float OuterR = Radius + Thickness * 0.5f;
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float T = static_cast<float>(i) / Segments;
			// 0 deg = top (screen -Y), clockwise.
			const float Rad = FMath::DegreesToRadians(FMath::Lerp(StartDeg, EndDeg, T) - 90.f);
			const FVector2f Dir(FMath::Cos(Rad), FMath::Sin(Rad));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + Dir * InnerR, FVector2f::ZeroVector, Col));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + Dir * OuterR, FVector2f::ZeroVector, Col));
		}
		for (int32 i = 0; i < Segments; ++i)
		{
			const SlateIndex V = Base + static_cast<SlateIndex>(i * 2);
			ScratchIndices.Add(V + 0); ScratchIndices.Add(V + 1); ScratchIndices.Add(V + 3);
			ScratchIndices.Add(V + 0); ScratchIndices.Add(V + 3); ScratchIndices.Add(V + 2);
		}
	}

	void AppendDiamondVerts(const FSlateRenderTransform& Transform, FVector2f Center, float HalfSize, const FLinearColor& Color, float AlphaMult = 1.f) const
	{
		const FColor Col = ToVertColor(Color, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(0.f, -HalfSize), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(HalfSize, 0.f), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(0.f, HalfSize), FVector2f::ZeroVector, Col));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(-HalfSize, 0.f), FVector2f::ZeroVector, Col));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	void AppendVectorMesh(
		const FSlateRenderTransform& Transform,
		const FOutpostVectorMesh& Mesh,
		FVector2f Origin,
		float ScaleX,
		float ScaleY,
		const FLinearColor& Fill,
		float Alpha,
		const FLinearColor& Shadow) const
	{
		// Soft drop-outline via small offset dark silhouette behind the vector shape.
		const FColor ShadowCol = ToVertColor(Shadow, 0.45f * Alpha);
		const float OffsetPx = FMath::Clamp(FMath::Abs(ScaleY) * Mesh.ViewSize.Y * 0.03f, 1.f, 2.5f);
		const FVector2f ClampedShadow(OffsetPx, OffsetPx);
		{
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.Vertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform,
					Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY) + ClampedShadow,
					FVector2f::ZeroVector,
					ShadowCol));
			}
			for (uint16 Idx : Mesh.Indices)
			{
				ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
			}
		}

		// Main shape
		const FColor FillCol = ToVertColor(Fill, Alpha);
		{
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.Vertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform,
					Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY),
					FVector2f::ZeroVector,
					FillCol));
			}
			for (uint16 Idx : Mesh.Indices)
			{
				ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
			}
		}

		// Cutout details (carry handle opening, vents, shield inner cutout)
		if (!Mesh.CutoutVertices.IsEmpty())
		{
			const FColor CutCol = ToVertColor(Shadow, 0.85f * Alpha);
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.CutoutVertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform,
					Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY),
					FVector2f::ZeroVector,
					CutCol));
			}
			for (uint16 Idx : Mesh.CutoutIndices)
			{
				ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
			}
		}
	}

	void DrawTextAligned(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FString& Text,
		const FSlateFontInfo& Font,
		FVector2f Anchor,
		float AlignX,
		float AlignY,
		const FLinearColor& Color,
		float AlphaMult = 1.f) const
	{
		if (Text.IsEmpty() || Color.A * AlphaMult <= 0.001f)
		{
			return;
		}
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2f Size(Measure->Measure(Text, Font));
		const FVector2f TopLeft(Anchor.X - Size.X * AlignX, Anchor.Y - Size.Y * AlignY);
		FLinearColor Tint = Color;
		Tint.A *= AlphaMult;
		FSlateDrawElement::MakeText(
			OutDrawElements,
			LayerId,
			Geom.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
			Text,
			Font,
			ESlateDrawEffect::None,
			Tint);
	}

	void DrawHealthAndPostureGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		const float Y = M.BaseLineY;
		const float W = Cfg.Sizes.HealthWidth * S;
		const float H = Cfg.Sizes.HealthHeight * S;
		const float HpFrac = FMath::Clamp(Snap.Health / FMath::Max(1.f, Snap.MaxHealth), 0.f, 1.f);
		const float GhostFrac = FMath::Clamp(Snap.GhostHealth / FMath::Max(1.f, Snap.MaxHealth), 0.f, 1.f);

		// Health line (no frame, only thin shadow backplate + faint track + ghost trail + live fill)
		AppendRectVerts(Transform, X - 2.f * S, Y - 2.f * S, W + 4.f * S, H + 4.f * S, Shadow, 0.45f);
		AppendRectVerts(Transform, X, Y, W, H, Ink, 0.22f);
		if (GhostFrac > HpFrac)
		{
			AppendRectVerts(Transform, X, Y, W * GhostFrac, H, Danger, 0.92f);
		}
		AppendRectVerts(Transform, X, Y, W * HpFrac, H, Snap.bLowHealth ? Danger : Ink, 1.f);

		// Dodge bars beneath health
		const float DodgeY = Y + 20.f * S;
		const float DodgeW = Cfg.Sizes.DodgeWidth * S;
		const float DodgeH = Cfg.Sizes.DodgeHeight * S;
		const float DodgeGap = Cfg.Sizes.DodgeGap * S;
		for (int32 i = 0; i < 2; ++i)
		{
			const float Dx = X + i * (DodgeW + DodgeGap);
			const float Charge = FMath::Clamp(Snap.DodgeCharges[i], 0.f, 1.f);
			AppendRectVerts(Transform, Dx - 1.f * S, DodgeY - 1.f * S, DodgeW + 2.f * S, DodgeH + 2.f * S, Shadow, 0.45f);
			AppendRectVerts(Transform, Dx, DodgeY, DodgeW, DodgeH, Ink, 0.25f);
			AppendRectVerts(Transform, Dx, DodgeY, DodgeW * Charge, DodgeH, Charge >= 0.999f ? Ink : Accent, 1.f);
		}

		// Posture icon (standing / crouching / prone) next to dodge bars
		const FName StanceIcon = Snap.Stance == EOutpostHudStance::Prone
			? TEXT("stance_prone")
			: (Snap.Stance == EOutpostHudStance::Crouching ? TEXT("stance_crouch") : TEXT("stance_stand"));
		if (const FOutpostVectorMesh* Mesh = IconMeshes.Find(StanceIcon))
		{
			const float StanceX = X + 2.f * (DodgeW + DodgeGap) + 14.f * S;
			const float StanceSize = 22.f * S;
			const bool bLowPosture = Snap.Stance != EOutpostHudStance::Standing;
			AppendVectorMesh(
				Transform,
				*Mesh,
				FVector2f(StanceX, DodgeY - 9.f * S),
				StanceSize,
				StanceSize,
				bLowPosture ? Accent : Ink,
				bLowPosture ? 0.95f : 0.65f,
				Shadow);
		}

		// Statuses above health line (symbol + up/down arrow)
		const float StatusY = Y - 52.f * S;
		const float StatusSize = Cfg.Sizes.StatusIconSize * S;
		const float StatusStep = Cfg.Sizes.StatusStep * S;
		for (int32 i = 0; i < Snap.Statuses.Num(); ++i)
		{
			const FOutpostHudStatusSnapshot& St = Snap.Statuses[i];
			const float Sx = X + i * StatusStep;
			const FLinearColor Col = St.bGood ? Ink : Danger;
			if (const FOutpostVectorMesh* Mesh = IconMeshes.Find(St.Icon))
			{
				AppendVectorMesh(Transform, *Mesh, FVector2f(Sx, StatusY), StatusSize, StatusSize, Col, 1.f, Shadow);
			}
			const float Ax = Sx + StatusSize + 3.f * S;
			const float Ay = StatusY + 2.f * S;
			if (St.bGood)
			{
				AppendTriangleVerts(Transform, FVector2f(Ax, Ay + 7.f * S), FVector2f(Ax + 6.f * S, Ay), FVector2f(Ax + 12.f * S, Ay + 7.f * S), Col, 1.f);
			}
			else
			{
				AppendTriangleVerts(Transform, FVector2f(Ax, Ay), FVector2f(Ax + 12.f * S, Ay), FVector2f(Ax + 6.f * S, Ay + 7.f * S), Col, 1.f);
			}
		}
	}

	void DrawHealthAndPostureText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		const float Y = M.BaseLineY;
		const float W = Cfg.Sizes.HealthWidth * S;

		// Only show numeric health in red when health is low (matches "Linie" template).
		if (Snap.bLowHealth)
		{
			const FString HpStr = FString::FromInt(FMath::Max(0, FMath::RoundToInt(Snap.Health)));
			DrawTextAligned(Geom, OutDrawElements, LayerId, HpStr, FontHealthLow, FVector2f(X + W, Y - 10.f * S), 1.f, 1.f, Danger, 1.f);
		}

		// Posture text next to stance icon
		const float DodgeW = Cfg.Sizes.DodgeWidth * S;
		const float DodgeGap = Cfg.Sizes.DodgeGap * S;
		const float StanceTextX = X + 2.f * (DodgeW + DodgeGap) + 42.f * S;
		const FString StanceKey = Snap.Stance == EOutpostHudStance::Prone
			? TEXT("StanceProne")
			: (Snap.Stance == EOutpostHudStance::Crouching ? TEXT("StanceCrouch") : TEXT("StanceStand"));
		const FString StanceFallback = Snap.Stance == EOutpostHudStance::Prone
			? TEXT("Prone")
			: (Snap.Stance == EOutpostHudStance::Crouching ? TEXT("Crouch") : TEXT("Stand"));
		const bool bLowPosture = Snap.Stance != EOutpostHudStance::Standing;
		DrawTextAligned(
			Geom,
			OutDrawElements,
			LayerId,
			OutpostHudLayout::GetLocalizedText(StanceKey, StanceFallback).ToString(),
			FontSmall,
			FVector2f(StanceTextX, Y + 22.f * S),
			0.f,
			0.5f,
			bLowPosture ? Accent : Ink,
			bLowPosture ? 0.95f : 0.65f);

		// Status countdown when < 10 s
		const float StatusY = Y - 52.f * S;
		const float StatusSize = Cfg.Sizes.StatusIconSize * S;
		const float StatusStep = Cfg.Sizes.StatusStep * S;
		for (int32 i = 0; i < Snap.Statuses.Num(); ++i)
		{
			const FOutpostHudStatusSnapshot& St = Snap.Statuses[i];
			if (St.RemainingSeconds > 0.f && St.RemainingSeconds < 10.f)
			{
				const float Sx = X + i * StatusStep;
				DrawTextAligned(
					Geom,
					OutDrawElements,
					LayerId,
					FString::FromInt(FMath::CeilToInt(St.RemainingSeconds)),
					FontKey,
					FVector2f(Sx + StatusSize + 9.f * S, StatusY + StatusSize),
					0.5f,
					1.f,
					Ink,
					1.f);
			}
		}
	}

	void DrawSkillsGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float Step = Cfg.Sizes.SkillStep * S;
		const float IconSize = Cfg.Sizes.SkillIconSize * S;
		const float GroupGap = Cfg.Sizes.SkillGroupGap * S;
		const float Y = M.BaseLineY - (RefHealthBaselineY - RefSkillsY) * S;
		float X = M.SkillsBlock.Left;

		for (const FOutpostHudSkillSnapshot& Sk : Snap.Skills)
		{
			const bool bNext = Sk.State == EOutpostHudSkillState::Next;
			const bool bMuted = Sk.State == EOutpostHudSkillState::Cooldown || Sk.State == EOutpostHudSkillState::Locked || Sk.State == EOutpostHudSkillState::Done;
			const bool bUrgentHeal = Sk.Slot == 5 && Snap.bLowHealth;
			const FLinearColor Col = bNext ? Accent : (bUrgentHeal ? Danger : Ink);
			const float DrawSize = bNext ? IconSize * 1.16f : IconSize;
			const float Cx = X + Step * 0.5f;
			const float Alpha = bMuted ? (Sk.State == EOutpostHudSkillState::Cooldown ? 0.18f : 0.34f) : 1.f;

			if (const FOutpostVectorMesh* Mesh = IconMeshes.Find(Sk.Icon))
			{
				AppendVectorMesh(
					Transform,
					*Mesh,
					FVector2f(Cx - DrawSize * 0.5f, Y + (IconSize - DrawSize) * 0.5f),
					DrawSize,
					DrawSize,
					Col,
					Alpha,
					Shadow);
			}

			if (Sk.State == EOutpostHudSkillState::Done)
			{
				if (const FOutpostVectorMesh* CheckMesh = IconMeshes.Find(TEXT("check")))
				{
					AppendVectorMesh(Transform, *CheckMesh, FVector2f(Cx + IconSize * 0.16f, Y + IconSize * 0.5f), 17.f * S, 17.f * S, Accent, 1.f, Shadow);
				}
			}

			if (bNext || bUrgentHeal)
			{
				AppendRectVerts(Transform, Cx - Step * 0.36f, Y - 13.f * S, Step * 0.72f, 4.f * S, Col, 1.f);
			}

			// Charge pips above skill slot (e.g. slot 4)
			if (Sk.MaxCharges > 0)
			{
				for (int32 c = 0; c < Sk.MaxCharges; ++c)
				{
					const float Px = Cx + (c - (Sk.MaxCharges - 1) * 0.5f) * 12.f * S;
					const float Py = Y - 9.f * S;
					const bool bFilled = c < Sk.Charges;
					if (bFilled)
					{
						AppendDiscVerts(Transform, FVector2f(Px, Py), 4.5f * S, 10, Shadow, 0.55f);
						AppendDiscVerts(Transform, FVector2f(Px, Py), 3.6f * S, 10, Accent, 1.f);
					}
					else
					{
						AppendArcVerts(Transform, FVector2f(Px, Py), 3.f * S, 1.5f * S, 0.f, 360.f, 10, Ink, 0.6f);
					}
				}
			}

			X += Step + ((Sk.Slot == 3 || Sk.Slot == 5 || Sk.Slot == 8) ? GroupGap : 0.f);
		}
	}

	void DrawSkillsText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		const float Step = Cfg.Sizes.SkillStep * S;
		const float IconSize = Cfg.Sizes.SkillIconSize * S;
		const float GroupGap = Cfg.Sizes.SkillGroupGap * S;
		const float Y = M.BaseLineY - (RefHealthBaselineY - RefSkillsY) * S;
		float X = M.SkillsBlock.Left;

		for (const FOutpostHudSkillSnapshot& Sk : Snap.Skills)
		{
			const bool bNext = Sk.State == EOutpostHudSkillState::Next;
			const float Cx = X + Step * 0.5f;

			if (Sk.State == EOutpostHudSkillState::Cooldown && Sk.CooldownSeconds > 0.f)
			{
				DrawTextAligned(
					Geom,
					OutDrawElements,
					LayerId,
					FString::FromInt(FMath::CeilToInt(Sk.CooldownSeconds)),
					FontSkillCd,
					FVector2f(Cx, Y + IconSize * 0.52f),
					0.5f,
					0.5f,
					Ink,
					1.f);
			}

			DrawTextAligned(
				Geom,
				OutDrawElements,
				LayerId,
				Sk.KeyLabel,
				FontKey,
				FVector2f(Cx, Y + IconSize + 16.f * S),
				0.5f,
				0.5f,
				bNext ? Accent : Ink,
				bNext ? 1.f : 0.72f);

			X += Step + ((Sk.Slot == 3 || Sk.Slot == 5 || Sk.Slot == 8) ? GroupGap : 0.f);
		}
	}

	void DrawWeaponSilhouette(
		const FSlateRenderTransform& Transform,
		FName SilhouetteName,
		float RightEdgeX,
		float TopY,
		float TargetWidth,
		const FLinearColor& Color,
		float Alpha,
		const FLinearColor& Shadow) const
	{
		const FOutpostVectorMesh* Mesh = WeaponMeshes.Find(SilhouetteName);
		if (!Mesh)
		{
			Mesh = WeaponMeshes.Find(TEXT("carbine"));
		}
		if (!Mesh)
		{
			return;
		}
		// Mirrored horizontally around RightEdgeX so the weapon muzzle faces toward screen center (matches "Linie").
		const float Scale = TargetWidth / FMath::Max(1.f, Mesh->ViewSize.X);
		AppendVectorMesh(Transform, *Mesh, FVector2f(RightEdgeX, TopY), -Scale, Scale, Color, Alpha, Shadow);
	}

	void DrawAmmoAndWeaponGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float Xr = M.SafeRight;
		const float W = Cfg.Sizes.AmmoWidth * S;
		const float X = Xr - W;
		const float Y = M.BaseLineY;

		const bool bShowIndividual = Snap.AmmoMode != EOutpostHudAmmoMode::Number
			&& OutpostHudLayout::UseIndividualAmmoBars(Snap.MagazineCapacity, Cfg.Sizes.AmmoIndividualMax);
		const float BarH = bShowIndividual ? Cfg.Sizes.AmmoBarHeight * S : Cfg.Sizes.AmmoContinuousHeight * S;
		const float BarY = bShowIndividual ? (Y - 6.f * S) : Y;
		const FLinearColor FillCol = Snap.bLowAmmo ? Danger : Ink;

		// Backplate shadow
		AppendRectVerts(Transform, X - 2.f * S, BarY - 2.f * S, W + 4.f * S, BarH + 4.f * S, Shadow, 0.45f);

		if (bShowIndividual)
		{
			const int32 Cap = FMath::Max(1, Snap.MagazineCapacity);
			const float Step = W / static_cast<float>(Cap);
			const float Gap = (Cap > 12 ? 4.f : 6.f) * S;
			const float BarW = FMath::Max(1.5f * S, Step - Gap);
			for (int32 i = 0; i < Cap; ++i)
			{
				const bool bOn = i < Snap.Magazine;
				// Empties right-to-left (anchored at right edge, matching clean.js dir = -1).
				const float Bx = X + W - (i + 1) * Step + Gap * 0.5f;
				AppendRectVerts(Transform, Bx, BarY, BarW, BarH, bOn ? FillCol : Ink, bOn ? 1.f : 0.20f);
			}
		}
		else
		{
			const float Frac = FMath::Clamp(static_cast<float>(Snap.Magazine) / FMath::Max(1, Snap.MagazineCapacity), 0.f, 1.f);
			AppendRectVerts(Transform, X, BarY, W, BarH, Ink, 0.22f);
			AppendRectVerts(Transform, X + W * (1.f - Frac), BarY, W * Frac, BarH, FillCol, 1.f);
			// Quarter ticks for >40-round magazines or continuous bar in number-only mode
			if (Snap.AmmoMode != EOutpostHudAmmoMode::Number)
			{
				for (float Q : { 0.25f, 0.50f, 0.75f })
				{
					AppendRectVerts(Transform, X + W * Q - 1.5f * S, BarY, 3.f * S, BarH, Shadow, 0.85f);
				}
			}
		}

		// Active weapon silhouette (top right, facing center)
		const bool bHeavy = Snap.ActiveSilhouette == TEXT("heavy");
		DrawWeaponSilhouette(Transform, Snap.ActiveSilhouette, Xr, Y - (bHeavy ? 92.f : 84.f) * S, Cfg.Sizes.WeaponWidth * S, Ink, 1.f, Shadow);

		// Weapon sets below ammo line: Q + secondary weapon, X + pistol
		DrawWeaponSilhouette(Transform, Snap.SecondSilhouette, X + 98.f * S, Y + 22.f * S, Cfg.Sizes.SecondWeaponWidth * S, Ink, 0.75f, Shadow);
		DrawWeaponSilhouette(Transform, Snap.PistolSilhouette, X + 184.f * S, Y + 23.f * S, Cfg.Sizes.PistolWidth * S, Ink, 0.75f, Shadow);

		// Reserve magazine bars on bottom right (when reserve is finite)
		if (Snap.Reserve >= 0)
		{
			const int32 ShownMags = FMath::Clamp(Snap.SpareMagazines, 0, 8);
			for (int32 i = 0; i < ShownMags; ++i)
			{
				const float Rx = Xr - (i + 1) * 20.f * S;
				AppendRectVerts(Transform, Rx - 1.f * S, Y + 21.f * S, 16.f * S, 20.f * S, Shadow, 0.45f);
				AppendRectVerts(Transform, Rx, Y + 22.f * S, 14.f * S, 18.f * S, Ink, 0.85f);
			}
		}
	}

	void DrawAmmoAndWeaponText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		const float Xr = M.SafeRight;
		const float W = Cfg.Sizes.AmmoWidth * S;
		const float X = Xr - W;
		const float Y = M.BaseLineY;

		// Large monospaced ammo counter left of active weapon silhouette
		if (Snap.AmmoMode != EOutpostHudAmmoMode::Bars)
		{
			DrawTextAligned(
				Geom,
				OutDrawElements,
				LayerId,
				FString::FromInt(FMath::Max(0, Snap.Magazine)),
				FontAmmoBig,
				FVector2f(Xr - 228.f * S, Y - 18.f * S),
				1.f,
				1.f,
				Snap.bLowAmmo ? Danger : Ink,
				1.f);
		}

		// Set key labels Q and X
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("Q"), FontKey, FVector2f(X, Y + 34.f * S), 0.f, 0.5f, Ink, 0.80f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("X"), FontKey, FVector2f(X + 128.f * S, Y + 34.f * S), 0.f, 0.5f, Ink, 0.80f);

		// Reserve indicator when unlimited (shooting range)
		if (Snap.Reserve < 0)
		{
			const FString InfText = OutpostHudLayout::GetLocalizedText(TEXT("Unlimited"), TEXT("INF")).ToString();
			DrawTextAligned(Geom, OutDrawElements, LayerId, InfText, FontSmall, FVector2f(Xr, Y + 32.f * S), 1.f, 0.5f, Ink, 0.85f);
		}
	}

	void DrawReticleAndDamageArcGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const FVector2f Center = ViewSize * 0.5f;

		// Dynamic reticle spread ticks with thin dark outline
		const float HalfFovRad = FMath::DegreesToRadians(FMath::Clamp(Snap.FovDegrees, 30.f, 140.f) * 0.5f);
		const float SpreadGap = FMath::Max(
			9.f * S,
			(FMath::Tan(FMath::DegreesToRadians(FMath::Max(0.f, Snap.SpreadDegrees))) / FMath::Max(0.05f, FMath::Tan(HalfFovRad))) * Center.X);
		const float TickLen = 10.f * S;
		const float InnerT = 2.5f * S;
		const float OuterT = 5.0f * S;

		const FVector2f Dirs[4] = { {0.f, -1.f}, {1.f, 0.f}, {0.f, 1.f}, {-1.f, 0.f} };
		for (const FVector2f& D : Dirs)
		{
			const FVector2f U = Center + D * SpreadGap;
			const FVector2f V = Center + D * (SpreadGap + TickLen);
			AppendQuadSegment(Transform, U - D * (1.f * S), V + D * (1.f * S), OuterT, Shadow, 0.60f);
			AppendQuadSegment(Transform, U, V, InnerT, Ink, 1.f);
		}

		// Hit / Weakspot / Kill diagonal X marker
		const float HitLife = Snap.HitMark == EOutpostHitMark::Kill ? 0.32f : 0.16f;
		if (Snap.HitMark != EOutpostHitMark::None && Snap.HitMarkAge < HitLife)
		{
			const float Alpha = FMath::Clamp(1.f - Snap.HitMarkAge / HitLife, 0.f, 1.f);
			const FLinearColor MarkCol = Snap.HitMark == EOutpostHitMark::Kill
				? Danger
				: (Snap.HitMark == EOutpostHitMark::Weakspot ? Accent : Ink);
			const float Inner = (Snap.HitMark == EOutpostHitMark::Kill ? 11.f : 7.f) * S;
			const float Outer = Inner + (Snap.HitMark == EOutpostHitMark::Kill ? 17.f : 10.f) * S;
			const float Thick = (Snap.HitMark == EOutpostHitMark::Kill ? 3.2f : 2.5f) * S;
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector2f Diag(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f);
				const FVector2f P0 = Center + Diag * Inner;
				const FVector2f P1 = Center + Diag * Outer;
				AppendQuadSegment(Transform, P0, P1, Thick + 2.5f * S, Shadow, 0.55f * Alpha);
				AppendQuadSegment(Transform, P0, P1, Thick, MarkCol, Alpha);
			}
		}

		// Reload progress bar under reticle
		if (Snap.bReloading)
		{
			const float BarW = 140.f * S;
			const float BarH = 5.f * S;
			const float Bx = Center.X - BarW * 0.5f;
			const float By = Center.Y + 46.f * S;
			AppendRectVerts(Transform, Bx - 1.5f * S, By - 1.5f * S, BarW + 3.f * S, BarH + 3.f * S, Shadow, 0.55f);
			AppendRectVerts(Transform, Bx, By, BarW, BarH, Ink, 0.22f);
			AppendRectVerts(Transform, Bx, By, BarW * FMath::Clamp(Snap.ReloadShare, 0.f, 1.f), BarH, Accent, 1.f);
		}

		// Directional damage arc (red arc at radius 190, +/-11 deg)
		if (Snap.bHasDamageDirection && Snap.HurtAge < HurtArcDuration)
		{
			const float Alpha = FMath::Clamp(1.f - Snap.HurtAge / HurtArcDuration, 0.f, 1.f);
			const float Radius = Cfg.Sizes.DamageArcRadius * S;
			AppendArcVerts(Transform, Center, Radius, 10.f * S, Snap.DamageAngleDegrees - 12.f, Snap.DamageAngleDegrees + 12.f, 10, Shadow, 0.50f * Alpha);
			AppendArcVerts(Transform, Center, Radius, 6.f * S, Snap.DamageAngleDegrees - 11.f, Snap.DamageAngleDegrees + 11.f, 10, Danger, Alpha);
		}
	}

	void DrawReticleWarningsText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Danger) const
	{
		if (!Snap.bLowAmmo || Snap.bReloading)
		{
			return;
		}
		const float S = M.Scale;
		const FVector2f Center = ViewSize * 0.5f;
		const FString Label = Snap.Magazine > 0
			? OutpostHudLayout::GetLocalizedText(TEXT("Reload"), TEXT("Reload")).ToString()
			: OutpostHudLayout::GetLocalizedText(TEXT("Empty"), TEXT("Empty")).ToString();
		DrawTextAligned(Geom, OutDrawElements, LayerId, Label, FontQuestMain, FVector2f(Center.X, Center.Y + 58.f * S), 0.5f, 0.5f, Danger, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("R"), FontKey, FVector2f(Center.X, Center.Y + 82.f * S), 0.5f, 0.5f, Ink, 0.95f);
	}

	void DrawMinimapAndQuestGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float R = Cfg.Sizes.MinimapRadius * S;
		const FVector2f Center(M.MinimapBlock.Left + R, M.MinimapBlock.Top + R);

		// Circular placeholder minimap disc + crisp white border + subtle range rings/crosshair
		AppendDiscVerts(Transform, Center, R, 36, Shadow, 0.42f);
		AppendArcVerts(Transform, Center, R * 0.55f, 1.f * S, 0.f, 360.f, 28, Ink, 0.14f);
		AppendQuadSegment(Transform, Center + FVector2f(-R * 0.85f, 0.f), Center + FVector2f(R * 0.85f, 0.f), 1.f * S, Ink, 0.12f);
		AppendQuadSegment(Transform, Center + FVector2f(0.f, -R * 0.85f), Center + FVector2f(0.f, R * 0.85f), 1.f * S, Ink, 0.12f);
		AppendArcVerts(Transform, Center, R, 2.f * S, 0.f, 360.f, 36, Ink, 0.80f);

		// North tick rotated by player yaw (in UE, +X is north/forward at Yaw 0 -> screen up is -Y).
		const float NorthRad = FMath::DegreesToRadians(-Snap.PlayerYawDegrees - 90.f);
		const FVector2f NorthDir(FMath::Cos(NorthRad), FMath::Sin(NorthRad));
		AppendQuadSegment(Transform, Center + NorthDir * (R - 6.f * S), Center + NorthDir * (R + 8.f * S), 3.f * S, Ink, 0.95f);

		// Live enemy blips & objective diamond inside circle
		const float InnerRadius = R * 0.84f;
		for (const FOutpostHudMinimapBlip& Blip : Snap.MinimapBlips)
		{
			FVector2f Offset = Blip.NormalizedOffset;
			const float LenSq = Offset.SizeSquared();
			if (LenSq > 1.f)
			{
				Offset /= FMath::Sqrt(LenSq);
			}
			// Screen space: X right, Y up means -Y on screen.
			const FVector2f Pos = Center + FVector2f(Offset.X * InnerRadius, -Offset.Y * InnerRadius);
			if (Blip.bIsObjective)
			{
				AppendDiamondVerts(Transform, Pos, 7.5f * S, Shadow, 0.55f);
				AppendDiamondVerts(Transform, Pos, 6.0f * S, Accent, 1.f);
			}
			else
			{
				const float DotR = (Blip.bIsElite ? 5.2f : 3.8f) * S;
				AppendDiscVerts(Transform, Pos, DotR + 1.2f * S, 10, Shadow, 0.55f);
				AppendDiscVerts(Transform, Pos, DotR, 10, Danger, 0.95f);
			}
		}

		// Player arrow at minimap center (always points up)
		AppendTriangleVerts(
			Transform,
			Center + FVector2f(0.f, -9.f * S),
			Center + FVector2f(6.5f * S, 7.f * S),
			Center + FVector2f(-6.5f * S, 7.f * S),
			Shadow,
			0.55f);
		AppendTriangleVerts(
			Transform,
			Center + FVector2f(0.f, -7.5f * S),
			Center + FVector2f(5.f * S, 5.5f * S),
			Center + FVector2f(-5.f * S, 5.5f * S),
			Ink,
			1.f);

		// Quest objective gold diamond on the right edge under minimap
		const FVector2f QuestDiamondCenter(M.SafeRight - 8.f * S, M.QuestBlock.Top + 10.f * S);
		AppendDiamondVerts(Transform, QuestDiamondCenter, 9.5f * S, Shadow, 0.50f);
		AppendDiamondVerts(Transform, QuestDiamondCenter, 7.5f * S, Accent, 1.f);
	}

	void DrawQuestText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink) const
	{
		const float S = M.Scale;
		const float MainRightX = M.SafeRight - 26.f * S;
		DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.QuestMain.ToString(), FontQuestMain, FVector2f(MainRightX, M.QuestBlock.Top + 10.f * S), 1.f, 0.5f, Ink, 1.f);

		FString SubLine = Snap.QuestSub.ToString();
		if (Snap.bHasObjective && Snap.ObjectiveDistanceMeters >= 1.f)
		{
			SubLine = FString::Printf(TEXT("%s  (%d m)"), *SubLine, FMath::RoundToInt(Snap.ObjectiveDistanceMeters));
		}
		DrawTextAligned(Geom, OutDrawElements, LayerId, SubLine, FontQuestSub, FVector2f(M.SafeRight, M.QuestBlock.Top + 38.f * S), 1.f, 0.5f, Ink, 0.85f);
	}

	void DrawDebugOverlayText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		const float Y = M.SafeTop;

		const FText StatsFmt = OutpostHudLayout::GetLocalizedText(TEXT("DebugStats"), TEXT("{0} FPS   {1} ms   Mouse {2}"));
		const FString Stats = FText::Format(
			StatsFmt,
			FText::AsNumber(FMath::RoundToInt(Snap.SmoothedFps)),
			FText::AsNumber(FMath::RoundToInt(Snap.PingMs)),
			FText::FromString(FString::Printf(TEXT("%.2f"), Snap.MouseSensitivity))).ToString();

		const FText KillsFmt = OutpostHudLayout::GetLocalizedText(TEXT("DebugKills"), TEXT("Kills: {0}"));
		const FString KillsLine = FText::Format(KillsFmt, FText::AsNumber(Snap.Kills)).ToString();

		const FString Ctrl1 = OutpostHudLayout::GetLocalizedText(
			TEXT("DebugControls1"),
			TEXT("WASD move  Shift sprint  Space jump  Ctrl crouch  Y/Z prone  Alt/Thumb dodge  LMB fire  RMB aim  R reload  Q/X weapon")).ToString();
		const FString Ctrl2 = OutpostHudLayout::GetLocalizedText(
			TEXT("DebugControls2"),
			TEXT("PgUp/PgDn mouse speed  F1 V-Sync  F2 Blur  F3 Hit FX  F10 Quit")).ToString();

		DrawTextAligned(Geom, OutDrawElements, LayerId, Stats + TEXT("   |   ") + KillsLine, FontSmall, FVector2f(X, Y), 0.f, 0.f, Ink, 0.92f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Ctrl1, FontSmall, FVector2f(X, Y + 22.f * S), 0.f, 0.f, Ink, 0.80f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Ctrl2, FontSmall, FVector2f(X, Y + 42.f * S), 0.f, 0.f, Ink, 0.80f);
	}

	const FOutpostHudConfig* ConfigPtr = nullptr;
	const FOutpostHudSnapshot* SnapshotPtr = nullptr;

	TSharedPtr<FStandaloneCompositeFont> CompositeFont;
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
	TMap<FName, FOutpostVectorMesh> WeaponMeshes;
	TMap<FName, FOutpostVectorMesh> IconMeshes;

	mutable float CachedFontScale = -1.f;
	mutable FSlateFontInfo FontAmmoBig;
	mutable FSlateFontInfo FontHealthLow;
	mutable FSlateFontInfo FontSkillCd;
	mutable FSlateFontInfo FontQuestMain;
	mutable FSlateFontInfo FontQuestSub;
	mutable FSlateFontInfo FontKey;
	mutable FSlateFontInfo FontSmall;

	mutable TArray<FSlateVertex> ScratchVerts;
	mutable TArray<SlateIndex> ScratchIndices;
};

void AOutpostHUD::BeginPlay()
{
	Super::BeginPlay();

	const FString ConfigPath = FPaths::ProjectContentDir() / TEXT("Data/hud.json");
	FString LoadErr;
	if (!OutpostHudLayout::LoadConfigFromFile(ConfigPath, Config, &LoadErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost hud: %s (using built-in defaults)"), *LoadErr);
	}
	OutpostHudLayout::RegisterLocalization(Config);

	// Initialize static skill and status slots from config once (reused every frame).
	Snapshot.Skills.Reset();
	for (const FOutpostHudSkillConfig& Sk : Config.Skills)
	{
		FOutpostHudSkillSnapshot Entry;
		Entry.Slot = Sk.Slot;
		Entry.KeyLabel = Sk.KeyLabel.IsEmpty() ? FString::FromInt(Sk.Slot) : Sk.KeyLabel;
		Entry.Icon = FName(*Sk.Icon);
		Entry.State = ParseSkillState(Sk.State);
		Entry.CooldownSeconds = Sk.CooldownSeconds;
		Entry.Charges = Sk.Charges;
		Entry.MaxCharges = Sk.MaxCharges;
		Snapshot.Skills.Add(MoveTemp(Entry));
	}
	Snapshot.Skills.Sort([](const FOutpostHudSkillSnapshot& A, const FOutpostHudSkillSnapshot& B) { return A.Slot < B.Slot; });

	Snapshot.Statuses.Reset();
	for (const FOutpostHudStatusConfig& St : Config.Statuses)
	{
		FOutpostHudStatusSnapshot Entry;
		Entry.Icon = FName(*St.Icon);
		Entry.bGood = St.Good;
		Entry.RemainingSeconds = St.RemainingSeconds;
		Snapshot.Statuses.Add(MoveTemp(Entry));
	}

	EnsureSlateHudAttached();
}

void AOutpostHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveSlateHud();
	Super::EndPlay(EndPlayReason);
}

void AOutpostHUD::EnsureSlateHudAttached()
{
	if (HudWidget.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UGameViewportClient* ViewportClient = World->GetGameViewport();
	ULocalPlayer* LocalPlayer = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
	if (!ViewportClient || !LocalPlayer)
	{
		return;
	}
	HudWidget = SNew(SOutpostHudWidget)
		.Config(&Config)
		.Snapshot(&Snapshot);
	ViewportClient->AddViewportWidgetForPlayer(LocalPlayer, HudWidget.ToSharedRef(), 10);
}

void AOutpostHUD::RemoveSlateHud()
{
	if (!HudWidget.IsValid())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UGameViewportClient* ViewportClient = World->GetGameViewport())
		{
			if (ULocalPlayer* LocalPlayer = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr)
			{
				ViewportClient->RemoveViewportWidgetForPlayer(LocalPlayer, HudWidget.ToSharedRef());
			}
		}
	}
	HudWidget.Reset();
}

void AOutpostHUD::DrawHUD()
{
	Super::DrawHUD();

	EnsureSlateHudAttached();

	if (CVarShotEvery.GetValueOnGameThread() > 0.f && GetWorld() && GetWorld()->GetTimeSeconds() > NextShotTime)
	{
		NextShotTime = GetWorld()->GetTimeSeconds() + CVarShotEvery.GetValueOnGameThread();
		FScreenshotRequest::RequestScreenshot(true);
	}

	const float DeltaSeconds = GetWorld() ? FMath::Max(0.0001f, GetWorld()->GetDeltaSeconds()) : (1.f / 60.f);
	UpdateSnapshot(DeltaSeconds);
}

FName AOutpostHUD::ResolveWeaponSilhouette(const FString& WeaponId) const
{
	if (WeaponId.Contains(TEXT("pistol"), ESearchCase::IgnoreCase) || WeaponId.Contains(TEXT("sidearm"), ESearchCase::IgnoreCase))
	{
		return TEXT("pistol");
	}
	if (WeaponId.Contains(TEXT("heavy"), ESearchCase::IgnoreCase)
		|| WeaponId.Contains(TEXT("shotgun"), ESearchCase::IgnoreCase)
		|| WeaponId.Contains(TEXT("lmg"), ESearchCase::IgnoreCase)
		|| WeaponId.Contains(TEXT("sniper"), ESearchCase::IgnoreCase))
	{
		return TEXT("heavy");
	}
	return TEXT("carbine");
}

float AOutpostHUD::EstimateDamageAngleDegrees(const AOutpostCharacter* Player) const
{
	if (!Player || !GetWorld())
	{
		return 0.f;
	}
	const FVector PlayerPos = Player->GetActorLocation();
	float BestDistSq = TNumericLimits<float>::Max();
	FVector BestEnemyPos = FVector::ZeroVector;
	bool bFound = false;

	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		const AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->IsAlive())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(PlayerPos, Enemy->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestEnemyPos = Enemy->GetActorLocation();
			bFound = true;
		}
	}
	if (!bFound)
	{
		return 0.f;
	}

	const FVector ToEnemy = (BestEnemyPos - PlayerPos).GetSafeNormal2D();
	const float ViewYawDeg = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Player->GetActorRotation().Yaw;
	const float EnemyYawDeg = FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X));
	// Relative angle clockwise from forward (0 = front, +90 = right, 180 = behind, -90 = left).
	return FMath::UnwindDegrees(EnemyYawDeg - ViewYawDeg);
}

void AOutpostHUD::UpdateSnapshot(float DeltaSeconds)
{
	// Optional runtime language switch via CVar (e.g. outpost.HudLang de / en).
	const FString RequestedLang = CVarHudLang.GetValueOnGameThread();
	if (!RequestedLang.IsEmpty() && !RequestedLang.Equals(LastAppliedCulture, ESearchCase::IgnoreCase))
	{
		FInternationalization::Get().SetCurrentCulture(RequestedLang);
		LastAppliedCulture = RequestedLang;
	}

	const AOutpostCharacter* Player = Cast<AOutpostCharacter>(GetOwningPawn());
	if (!Player)
	{
		Snapshot.bValid = false;
		return;
	}

	Snapshot.bValid = true;
	Snapshot.bAlive = Player->IsAlive();
	Snapshot.Variant = ParseVariant(Config.Variant);
	Snapshot.AmmoMode = ParseAmmoMode(CVarHudAmmoMode.GetValueOnGameThread(), ParseAmmoMode(Config.AmmoDisplay, EOutpostHudAmmoMode::Both));
	const float ScaleOverride = CVarHudScale.GetValueOnGameThread();
	Snapshot.ScalePercent = ScaleOverride > 0.f ? ScaleOverride : Config.ScalePercent;

	// Health & red ghost-health trail (resets cleanly on heal/respawn).
	Snapshot.MaxHealth = 100.f;
	Snapshot.Health = FMath::Clamp(Player->GetHealth(), 0.f, Snapshot.MaxHealth);
	GhostHealth = OutpostHudLayout::StepGhostHealth(GhostHealth, Snapshot.Health, Snapshot.MaxHealth, DeltaSeconds);
	Snapshot.GhostHealth = GhostHealth;
	Snapshot.bLowHealth = Snapshot.Health <= Snapshot.MaxHealth * LowHealthFraction;

	// Posture (standing / crouching / prone)
	if (Player->IsProne())
	{
		Snapshot.Stance = EOutpostHudStance::Prone;
	}
	else if (Player->IsCrouched())
	{
		Snapshot.Stance = EOutpostHudStance::Crouching;
	}
	else
	{
		Snapshot.Stance = EOutpostHudStance::Standing;
	}

	// Dodge bars (derived read-only from UOutpostMovement::IsDodging & CanDodge without modifying movement code).
	const UOutpostMovement* MoveComp = Cast<UOutpostMovement>(Player->GetCharacterMovement());
	const bool bDodgingNow = Player->IsDodging();
	if (bWasDodging && !bDodgingNow)
	{
		DodgeCooldownRemaining = EstimatedDodgeCooldownSeconds;
	}
	bWasDodging = bDodgingNow;
	if (MoveComp && MoveComp->CanDodge())
	{
		DodgeCooldownRemaining = 0.f;
	}
	else if (DodgeCooldownRemaining > 0.f)
	{
		DodgeCooldownRemaining = FMath::Max(0.f, DodgeCooldownRemaining - DeltaSeconds);
	}
	const float DodgeReadyFrac = bDodgingNow
		? 0.f
		: (DodgeCooldownRemaining > 0.f ? FMath::Clamp(1.f - DodgeCooldownRemaining / EstimatedDodgeCooldownSeconds, 0.f, 0.99f) : 1.f);
	Snapshot.DodgeCharges[0] = DodgeReadyFrac;
	Snapshot.DodgeCharges[1] = 1.f;

	// Active weapon & sets
	const FOutpostWeaponDef& ActiveWeapon = Player->Weapon();
	Snapshot.ActiveSilhouette = ResolveWeaponSilhouette(ActiveWeapon.Id);
	Snapshot.SecondSilhouette = (Snapshot.ActiveSilhouette == TEXT("carbine")) ? TEXT("heavy") : TEXT("carbine");
	Snapshot.PistolSilhouette = TEXT("pistol");
	Snapshot.Magazine = FMath::Max(0, Player->GetMagazine());
	Snapshot.MagazineCapacity = FMath::Max(1, ActiveWeapon.Magazine);
	Snapshot.Reserve = Player->GetReserve();
	Snapshot.SpareMagazines = Snapshot.Reserve >= 0
		? FMath::CeilToInt(static_cast<float>(Snapshot.Reserve) / static_cast<float>(Snapshot.MagazineCapacity))
		: 0;
	Snapshot.bLowAmmo = Snapshot.Magazine <= FMath::Max(1, FMath::CeilToInt(Snapshot.MagazineCapacity * 0.25f));
	Snapshot.bReloading = Player->IsReloading();
	Snapshot.ReloadShare = Player->ReloadShare();
	Snapshot.WeaponName = FText::FromString(ActiveWeapon.Name);

	// Reticle, hit marker & damage direction
	Snapshot.SpreadDegrees = Player->CurrentSpread();
	Snapshot.FovDegrees = (PlayerOwner && PlayerOwner->PlayerCameraManager) ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.f;
	float HitAge = 100.f;
	Snapshot.HitMark = Player->GetHitMark(HitAge);
	Snapshot.HitMarkAge = HitAge;

	const float TestDamageAngle = CVarHudTestDamage.GetValueOnGameThread();
	if (TestDamageAngle >= 0.f)
	{
		Snapshot.HurtAge = 0.05f;
		Snapshot.DamageAngleDegrees = TestDamageAngle;
		Snapshot.bHasDamageDirection = true;
	}
	else
	{
		const float HurtAge = Player->GetHurtAge();
		if (HurtAge < LastSeenHurtAge && HurtAge < HurtArcDuration)
		{
			CachedDamageAngleDeg = EstimateDamageAngleDegrees(Player);
			bHasCachedDamageAngle = true;
		}
		LastSeenHurtAge = HurtAge;
		Snapshot.HurtAge = HurtAge;
		Snapshot.DamageAngleDegrees = CachedDamageAngleDeg;
		Snapshot.bHasDamageDirection = bHasCachedDamageAngle && HurtAge < HurtArcDuration;
	}

	// Quest objective & room context
	const AOutpostGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr;
	Snapshot.bUsingGraybox = !GameState || GameState->bUsingGraybox;
	if (Snapshot.bUsingGraybox)
	{
		Snapshot.QuestMain = OutpostHudLayout::GetLocalizedText(Config.Quest.MainKey, TEXT("Hold the courtyard"));
		Snapshot.QuestSub = OutpostHudLayout::GetLocalizedText(Config.Quest.SubKey, TEXT("Clear the approaching swarm"));
	}
	else
	{
		Snapshot.QuestMain = OutpostHudLayout::GetLocalizedText(TEXT("QuestRangeMain"), TEXT("Test weapons"));
		Snapshot.QuestSub = OutpostHudLayout::GetLocalizedText(TEXT("QuestRangeSub"), TEXT("Shooting range active"));
	}

	// Minimap blips (reuses array capacity, 0 allocations after warmup)
	Snapshot.MinimapBlips.Reset();
	const float ViewYawDeg = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Player->GetActorRotation().Yaw;
	Snapshot.PlayerYawDegrees = ViewYawDeg;
	const float YawRad = FMath::DegreesToRadians(ViewYawDeg);
	const FVector2f Forward2D(FMath::Cos(YawRad), FMath::Sin(YawRad));
	const FVector2f Right2D(-Forward2D.Y, Forward2D.X);
	const FVector PlayerPos = Player->GetActorLocation();
	const float MapRangeCm = FMath::Max(500.f, Config.Sizes.MinimapRangeCm);

	if (GetWorld())
	{
		for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
		{
			const AOutpostEnemy* Enemy = *It;
			if (!Enemy || !Enemy->IsAlive())
			{
				continue;
			}
			const FVector Delta = Enemy->GetActorLocation() - PlayerPos;
			const FVector2f Delta2D(static_cast<float>(Delta.X), static_cast<float>(Delta.Y));
			const float RelX = FVector2f::DotProduct(Delta2D, Right2D) / MapRangeCm;
			const float RelY = FVector2f::DotProduct(Delta2D, Forward2D) / MapRangeCm;
			if (RelX * RelX + RelY * RelY > 1.25f)
			{
				continue;
			}
			FOutpostHudMinimapBlip Blip;
			Blip.NormalizedOffset = FVector2f(RelX, RelY);
			Blip.bIsObjective = false;
			Blip.bIsElite = Enemy->Def().Scale > 1.15f;
			Snapshot.MinimapBlips.Add(Blip);
		}
	}

	// Objective blip (prefers graybox quest marker if loaded, otherwise hud.json targetWorldPos)
	FVector ObjectivePos = FVector::ZeroVector;
	bool bHaveObjective = false;
	if (Snapshot.bUsingGraybox)
	{
		if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(this))
		{
			float BestDistSq = TNumericLimits<float>::Max();
			for (const FOutpostGrayboxMarker& Marker : Graybox->Data().Markers)
			{
				if (Marker.Kind.Equals(TEXT("quest"), ESearchCase::IgnoreCase))
				{
					const float DistSq = FVector::DistSquared(PlayerPos, Marker.Pos);
					if (DistSq < BestDistSq)
					{
						BestDistSq = DistSq;
						ObjectivePos = Marker.Pos;
						bHaveObjective = true;
					}
				}
			}
		}
		if (!bHaveObjective && Config.Quest.TargetWorldPos.Num() >= 2)
		{
			ObjectivePos = FVector(
				Config.Quest.TargetWorldPos[0],
				Config.Quest.TargetWorldPos[1],
				Config.Quest.TargetWorldPos.Num() >= 3 ? Config.Quest.TargetWorldPos[2] : 0.f);
			bHaveObjective = true;
		}
	}
	Snapshot.bHasObjective = bHaveObjective;
	if (bHaveObjective)
	{
		const FVector Delta = ObjectivePos - PlayerPos;
		Snapshot.ObjectiveDistanceMeters = static_cast<float>(Delta.Size2D() / 100.0);
		const FVector2f Delta2D(static_cast<float>(Delta.X), static_cast<float>(Delta.Y));
		FOutpostHudMinimapBlip GoalBlip;
		GoalBlip.NormalizedOffset = FVector2f(
			FVector2f::DotProduct(Delta2D, Right2D) / MapRangeCm,
			FVector2f::DotProduct(Delta2D, Forward2D) / MapRangeCm);
		GoalBlip.bIsObjective = true;
		Snapshot.MinimapBlips.Add(GoalBlip);
	}
	else
	{
		Snapshot.ObjectiveDistanceMeters = 0.f;
	}

	// Debug overlay (only shown when outpost.HudDebug 1)
	Snapshot.bShowDebug = CVarHudDebug.GetValueOnGameThread() != 0;
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / DeltaSeconds, 0.05f);
	Snapshot.SmoothedFps = SmoothedFps;
	Snapshot.PingMs = (PlayerOwner && PlayerOwner->PlayerState) ? PlayerOwner->PlayerState->GetPingInMilliseconds() : 0.f;
	Snapshot.MouseSensitivity = Player->GetSensitivity();
	Snapshot.Kills = Player->GetKills();
}
