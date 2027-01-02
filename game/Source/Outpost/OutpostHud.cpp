#include "OutpostHud.h"

#include "Algo/Reverse.h"
#include "Brushes/SlateColorBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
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
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Layout/Clipping.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostBoss.h"
#include "OutpostCompanionDrone.h"
#include "OutpostConversationUi.h"
#include "OutpostData.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostEndingUi.h"
#include "OutpostEnemy.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostMovement.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostQuestUi.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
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

#if UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarHudPlaceholders(
	TEXT("outpost.HudPlaceholders"),
	0,
	TEXT("1: shows placeholder skills and statuses (disabled by default in Shipping builds)"));
#else
static TAutoConsoleVariable<int32> CVarHudPlaceholders(
	TEXT("outpost.HudPlaceholders"),
	1,
	TEXT("1: shows placeholder skills and statuses in development builds"));
#endif

namespace
{
	const FString HudLocalizationNamespace = TEXT("Outpost.Hud");

	constexpr float RefHealthBaselineY = 1004.f;
	constexpr float RefSkillsY = 972.f;
	constexpr float RefQuestTopY = 262.f;
	constexpr float LowHealthFraction = 0.35f;
	constexpr float HurtArcDuration = 0.55f;
	constexpr float HurtVignetteDuration = 0.35f;
	constexpr float EstimatedDodgeCooldownSeconds = 1.6f;

	float ComputeSkillsTotalWidth(const FOutpostHudSizesConfig& Sizes)
	{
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

	FString FormatMapDistance(float Meters)
	{
		if (Meters >= 1000.f)
		{
			const float Km = Meters * 0.001f;
			return Km >= 100.f
				? FString::Printf(TEXT("%.0f km"), Km)
				: FString::Printf(TEXT("%.1f km"), Km);
		}
		return FString::Printf(TEXT("%d m"), FMath::Max(1, FMath::RoundToInt(Meters)));
	}

	float ComputeMapFade(float SpanMeters, float A, float B)
	{
		if (SpanMeters <= 0.f || A <= 0.f || B <= 0.f || FMath::IsNearlyEqual(A, B))
		{
			return 0.f;
		}
		return FMath::Clamp(FMath::Loge(SpanMeters / A) / FMath::Loge(B / A), 0.f, 1.f);
	}

	struct FOutpostVectorMesh
	{
		FVector2f ViewSize = FVector2f(1.f, 1.f);
		TArray<FVector2f> Vertices;
		TArray<uint16> Indices;
		TArray<FVector2f> CutoutVertices;
		TArray<uint16> CutoutIndices;
	};

	float HudSignedPolygonArea(const TArray<FVector2f>& Pts)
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

	float HudCross2D(const FVector2f& O, const FVector2f& A, const FVector2f& B)
	{
		return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X);
	}

	bool HudPointInTriangle2D(const FVector2f& P, const FVector2f& A, const FVector2f& B, const FVector2f& C)
	{
		return HudCross2D(A, B, P) >= -1e-4f && HudCross2D(B, C, P) >= -1e-4f && HudCross2D(C, A, P) >= -1e-4f;
	}

	void AppendPolygonTriangulated(TArray<FVector2f>& OutVerts, TArray<uint16>& OutIndices, TArray<FVector2f> Polygon)
	{
		if (Polygon.Num() < 3)
		{
			return;
		}
		if (HudSignedPolygonArea(Polygon) < 0.f)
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
				if (HudCross2D(Polygon[PrevIdx], Polygon[CurrIdx], Polygon[NextIdx]) <= 1e-4f)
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
					if (HudPointInTriangle2D(Polygon[TestIdx], Polygon[PrevIdx], Polygon[CurrIdx], Polygon[NextIdx]))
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

	void BuildWeaponSilhouettes(TMap<FName, FOutpostVectorMesh>& OutMap)
	{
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

	void BuildIcons(TMap<FName, FOutpostVectorMesh>& OutMap)
	{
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
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.58f,0.04f},{0.16f,0.55f},{0.46f,0.55f},{0.36f,0.96f},{0.84f,0.42f},{0.54f,0.42f}
			});
			OutMap.Add(TEXT("surge"), MoveTemp(M));
		}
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
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.04f},{0.61f,0.39f},{0.96f,0.50f},{0.61f,0.61f},
				{0.50f,0.96f},{0.39f,0.61f},{0.04f,0.50f},{0.39f,0.39f}
			});
			OutMap.Add(TEXT("spark"), MoveTemp(M));
		}
		{
			FOutpostVectorMesh M;
			AppendRectMesh(M.Vertices, M.Indices, 0.37f, 0.10f, 0.26f, 0.80f);
			AppendRectMesh(M.Vertices, M.Indices, 0.10f, 0.37f, 0.80f, 0.26f);
			OutMap.Add(TEXT("mend"), MoveTemp(M));
		}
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
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.06f},{0.74f,0.44f},{0.82f,0.64f},{0.76f,0.82f},{0.62f,0.93f},
				{0.38f,0.93f},{0.24f,0.82f},{0.18f,0.64f},{0.26f,0.44f}
			});
			OutMap.Add(TEXT("oil"), M);
			OutMap.Add(TEXT("drop"), MoveTemp(M));
		}
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.38f,0.08f},{0.62f,0.08f},{0.62f,0.46f},{0.80f,0.46f},{0.50f,0.78f},{0.20f,0.46f},{0.38f,0.46f}
			});
			AppendRectMesh(M.Vertices, M.Indices, 0.12f, 0.82f, 0.76f, 0.11f);
			OutMap.Add(TEXT("stomp"), MoveTemp(M));
		}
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
		{
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.52f,0.05f},{0.72f,0.34f},{0.82f,0.58f},{0.76f,0.82f},{0.58f,0.95f},
				{0.36f,0.95f},{0.20f,0.78f},{0.18f,0.54f},{0.34f,0.32f},{0.42f,0.46f}
			});
			OutMap.Add(TEXT("flame"), MoveTemp(M));
		}
		{
			FOutpostVectorMesh M;
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.14f, 0.56f), FVector2f(0.42f, 0.84f), 0.16f);
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.38f, 0.84f), FVector2f(0.88f, 0.20f), 0.16f);
			OutMap.Add(TEXT("check"), MoveTemp(M));
		}
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.50f, 0.16f), 0.11f, 10);
			AppendRectMesh(M.Vertices, M.Indices, 0.38f, 0.30f, 0.24f, 0.34f);
			AppendRectMesh(M.Vertices, M.Indices, 0.38f, 0.64f, 0.10f, 0.32f);
			AppendRectMesh(M.Vertices, M.Indices, 0.52f, 0.64f, 0.10f, 0.32f);
			OutMap.Add(TEXT("stance_stand"), MoveTemp(M));
		}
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
		{
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.84f, 0.66f), 0.11f, 10);
			AppendRectMesh(M.Vertices, M.Indices, 0.14f, 0.68f, 0.58f, 0.16f);
			AppendThickSegmentMesh(M.Vertices, M.Indices, FVector2f(0.64f, 0.72f), FVector2f(0.86f, 0.86f), 0.10f);
			OutMap.Add(TEXT("stance_prone"), MoveTemp(M));
		}
		// Active/toggleable gadget icons for "Linie" (N goggles / G device) & stairs badge for cross-layer targets
		{
			// Night goggles (two ringed lenses + bridge + side straps, matching clean.js)
			FOutpostVectorMesh M;
			AppendRectMesh(M.Vertices, M.Indices, 0.02f, 0.38f, 0.11f, 0.22f);
			AppendRectMesh(M.Vertices, M.Indices, 0.87f, 0.38f, 0.11f, 0.22f);
			AppendRectMesh(M.Vertices, M.Indices, 0.42f, 0.40f, 0.16f, 0.14f);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.30f, 0.50f), 0.23f, 14);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.70f, 0.50f), 0.23f, 14);
			AppendCircleMesh(M.CutoutVertices, M.CutoutIndices, FVector2f(0.30f, 0.50f), 0.11f, 12);
			AppendCircleMesh(M.CutoutVertices, M.CutoutIndices, FVector2f(0.70f, 0.50f), 0.11f, 12);
			OutMap.Add(TEXT("gadget_goggles"), MoveTemp(M));
		}
		{
			// Camp lantern (handle + hood + glass chamber + base, matching clean.js)
			FOutpostVectorMesh M;
			AppendRectMesh(M.Vertices, M.Indices, 0.37f, 0.06f, 0.26f, 0.09f);
			AppendPolygonTriangulated(M.Vertices, M.Indices, { {0.26f,0.22f},{0.74f,0.22f},{0.82f,0.38f},{0.18f,0.38f} });
			AppendRectMesh(M.Vertices, M.Indices, 0.25f, 0.40f, 0.50f, 0.38f);
			AppendRectMesh(M.CutoutVertices, M.CutoutIndices, 0.35f, 0.48f, 0.30f, 0.22f);
			AppendRectMesh(M.Vertices, M.Indices, 0.20f, 0.80f, 0.60f, 0.14f);
			OutMap.Add(TEXT("gadget_lantern"), MoveTemp(M));
		}
		{
			// Recruit dummy (head + torso + crossed arms + base post)
			FOutpostVectorMesh M;
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.50f, 0.22f), 0.14f, 12);
			AppendRectMesh(M.Vertices, M.Indices, 0.20f, 0.40f, 0.60f, 0.13f);
			AppendRectMesh(M.Vertices, M.Indices, 0.38f, 0.40f, 0.24f, 0.40f);
			AppendRectMesh(M.Vertices, M.Indices, 0.26f, 0.82f, 0.48f, 0.12f);
			OutMap.Add(TEXT("gadget_doll"), MoveTemp(M));
		}
		{
			// Field radio beacon (body + antenna + signal ticks)
			FOutpostVectorMesh M;
			AppendRectMesh(M.Vertices, M.Indices, 0.26f, 0.36f, 0.48f, 0.56f);
			AppendRectMesh(M.CutoutVertices, M.CutoutIndices, 0.34f, 0.44f, 0.32f, 0.18f);
			AppendRectMesh(M.Vertices, M.Indices, 0.62f, 0.08f, 0.07f, 0.28f);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.655f, 0.08f), 0.06f, 8);
			OutMap.Add(TEXT("gadget_radio"), MoveTemp(M));
		}
		{
			// Companion drone icon (central chassis diamond + 4 field-drive pods)
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.50f,0.22f},{0.74f,0.50f},{0.50f,0.78f},{0.26f,0.50f}
			});
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.20f, 0.24f), 0.11f, 10);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.80f, 0.24f), 0.11f, 10);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.20f, 0.76f), 0.11f, 10);
			AppendCircleMesh(M.Vertices, M.Indices, FVector2f(0.80f, 0.76f), 0.11f, 10);
			OutMap.Add(TEXT("gadget_drone"), MoveTemp(M));
		}
		{
			// Stairs icon for quest targets located on a different map layer
			FOutpostVectorMesh M;
			AppendPolygonTriangulated(M.Vertices, M.Indices, {
				{0.10f,0.90f},{0.10f,0.68f},{0.36f,0.68f},{0.36f,0.44f},
				{0.62f,0.44f},{0.62f,0.20f},{0.90f,0.20f},{0.90f,0.90f}
			});
			OutMap.Add(TEXT("stairs"), MoveTemp(M));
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

		const float Aspect = M.Viewport.X / M.Viewport.Y;
		const float Wide16x9Width = M.Viewport.Y * (16.f / 9.f);
		const float UltrawideExtraMargin = Aspect > (16.f / 9.f + 0.05f)
			? (M.Viewport.X - Wide16x9Width) * 0.22f
			: 0.f;

		const float SkillsUnscaledW = ComputeSkillsTotalWidth(Config.Sizes);
		const float MinBottomGapUnscaled = 28.f;
		const float TotalBottomWithMargins =
			2.f * Config.SafeMarginX + Config.Sizes.HealthWidth + SkillsUnscaledW + Config.Sizes.AmmoWidth + 2.f * MinBottomGapUnscaled;
		const float AvailableBottomW = FMath::Max(120.f, M.Viewport.X - 2.f * UltrawideExtraMargin);
		if (TotalBottomWithMargins * Scale > AvailableBottomW)
		{
			Scale = AvailableBottomW / FMath::Max(1.f, TotalBottomWithMargins);
		}
		const float MaxHeightScale = (M.Viewport.Y * 0.24f) / FMath::Max(1.f, Config.Sizes.MinimapRadius * 2.f + 60.f);
		Scale = FMath::Min(Scale, FMath::Max(0.25f, MaxHeightScale * 1.45f));

		M.Scale = Scale;
		M.SafeLeft = FMath::Max(16.f, Config.SafeMarginX * Scale + UltrawideExtraMargin);
		M.SafeRight = M.Viewport.X - M.SafeLeft;
		M.SafeTop = FMath::Max(16.f, Config.SafeMarginY * Scale);
		M.SafeBottom = M.Viewport.Y - FMath::Max(16.f, 44.f * Scale);
		M.BaseLineY = M.Viewport.Y - (RefHeight - RefHealthBaselineY) * Scale;

		const float ClearW = M.Viewport.X * 0.40f;
		const float ClearH = M.Viewport.Y * 0.50f;
		M.CenterClearZone = { (M.Viewport.X - ClearW) * 0.5f, (M.Viewport.Y - ClearH) * 0.5f, ClearW, ClearH };

		const float HealthW = Config.Sizes.HealthWidth * Scale;
		const float HealthTop = M.BaseLineY - 58.f * Scale;
		const float HealthBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 42.f * Scale);
		M.HealthBlock = { M.SafeLeft, HealthTop, HealthW, FMath::Max(1.f, HealthBottom - HealthTop) };

		const float SkillsW = SkillsUnscaledW * Scale;
		const float SkillsTop = M.BaseLineY - (RefHealthBaselineY - RefSkillsY + 18.f) * Scale;
		const float SkillsBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 34.f * Scale);
		M.SkillsBlock = { (M.Viewport.X - SkillsW) * 0.5f, SkillsTop, SkillsW, FMath::Max(1.f, SkillsBottom - SkillsTop) };

		const float AmmoW = Config.Sizes.AmmoWidth * Scale;
		const float AmmoTop = M.BaseLineY - 96.f * Scale;
		const float AmmoBottom = FMath::Min(M.SafeBottom, M.BaseLineY + 46.f * Scale);
		M.AmmoBlock = { M.SafeRight - AmmoW, AmmoTop, AmmoW, FMath::Max(1.f, AmmoBottom - AmmoTop) };

		const float MapDiameter = Config.Sizes.MinimapRadius * 2.f * Scale;
		M.MinimapBlock = { M.SafeRight - MapDiameter, M.SafeTop, MapDiameter, MapDiameter };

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

	FString FormatPlaytime(double Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
		const int32 Hours = Total / 3600;
		const int32 Mins = (Total % 3600) / 60;
		const int32 Secs = Total % 60;
		if (Hours > 0)
		{
			return FString::Printf(TEXT("%02d:%02d:%02d"), Hours, Mins, Secs);
		}
		return FString::Printf(TEXT("%02d:%02d"), Mins, Secs);
	}

	FString FormatSubtitleSpeakerHeader(const FString& Speaker, bool bRadio, bool bGerman)
	{
		const FString RadioLabel = GetLocalizedText(
			TEXT("SubtitleRadioPrefix"),
			bGerman ? TEXT("FUNK") : TEXT("RADIO")).ToString();
		if (Speaker.IsEmpty())
		{
			return bRadio ? RadioLabel : FString();
		}
		return bRadio ? FString::Printf(TEXT("%s · %s"), *RadioLabel, *Speaker) : Speaker;
	}

	FString FormatObjectiveStepText(const FString& BaseLabel, int32 ProgressCurrent, int32 ProgressRequired)
	{
		if (ProgressRequired > 1)
		{
			return FString::Printf(TEXT("%s (%d/%d)"), *BaseLabel, ProgressCurrent, ProgressRequired);
		}
		return BaseLabel;
	}

	FString FormatInteractObjectiveLabel(const FOutpostQuestObjectiveDef& ObjDef, bool bGerman)
	{
		if (ObjDef.Type == EOutpostObjectiveType::TalkTo)
		{
			if (bGerman)
			{
				if (!ObjDef.LabelDe.IsEmpty())
				{
					return ObjDef.LabelDe;
				}
				if (!ObjDef.SpeakerName.IsEmpty())
				{
					return FString::Printf(TEXT("Mit %s sprechen"), *ObjDef.SpeakerName);
				}
			}
			else
			{
				const bool bLooksLikeTalkPrompt = ObjDef.LabelEn.Contains(TEXT("Talk"), ESearchCase::IgnoreCase)
					|| ObjDef.LabelEn.Contains(TEXT("Speak"), ESearchCase::IgnoreCase)
					|| ObjDef.LabelEn.Contains(TEXT("Report"), ESearchCase::IgnoreCase)
					|| ObjDef.LabelEn.Contains(TEXT("Ask"), ESearchCase::IgnoreCase);
				if (bLooksLikeTalkPrompt && !ObjDef.LabelEn.IsEmpty())
				{
					return ObjDef.LabelEn;
				}
				if (!ObjDef.SpeakerName.IsEmpty())
				{
					return FString::Printf(TEXT("Talk to %s"), *ObjDef.SpeakerName);
				}
			}
		}
		return (bGerman && !ObjDef.LabelDe.IsEmpty()) ? ObjDef.LabelDe : ObjDef.LabelEn;
	}

	FString ResolveBossDisplayName(EOutpostBossKind Kind, bool bGerman)
	{
		if (Kind == EOutpostBossKind::Porter)
		{
			return bGerman ? TEXT("Der Porter") : TEXT("The Porter");
		}
		if (Kind == EOutpostBossKind::BroodMother)
		{
			return bGerman ? TEXT("Die Brutmutter") : TEXT("Brood Mother");
		}
		return FString();
	}

	FString ResolveWeaponDisplayName(const FString& WeaponId, const FString& FallbackName, bool bGerman)
	{
		if (WeaponId.Equals(TEXT("assault_rifle"), ESearchCase::IgnoreCase))
		{
			return bGerman ? TEXT("Sturmgewehr") : TEXT("Assault Rifle");
		}
		if (WeaponId.Equals(TEXT("service_pistol"), ESearchCase::IgnoreCase))
		{
			return bGerman ? TEXT("Dienstpistole") : TEXT("Service Pistol");
		}
		if (WeaponId.Equals(TEXT("patience"), ESearchCase::IgnoreCase))
		{
			return TEXT("Patience");
		}
		if (WeaponId.Equals(TEXT("maschinenpistole"), ESearchCase::IgnoreCase))
		{
			return bGerman ? TEXT("Hush-MP") : TEXT("Hush SMG");
		}
		if (WeaponId.Equals(TEXT("scharfschuetze"), ESearchCase::IgnoreCase))
		{
			return TEXT("Long Apology");
		}
		if (WeaponId.Equals(TEXT("schrotflinte"), ESearchCase::IgnoreCase))
		{
			return bGerman ? TEXT("Türöffner") : TEXT("Door Opener");
		}
		return FallbackName;
	}

	bool ResolveBossAnnouncement(
		EOutpostBossKind Kind,
		EOutpostBossAction Action,
		bool bGerman,
		FString& OutTitle,
		FString& OutDetail)
	{
		OutTitle.Empty();
		OutDetail.Empty();
		if (Kind == EOutpostBossKind::None)
		{
			return false;
		}
		switch (Action)
		{
		case EOutpostBossAction::ChargeWindup:
		case EOutpostBossAction::Charging:
			OutTitle = bGerman ? TEXT("ANSTURM") : TEXT("CHARGE");
			OutDetail = bGerman ? TEXT("Aus der Bahn!") : TEXT("Clear its lane!");
			return true;
		case EOutpostBossAction::StuckInPillar:
			OutTitle = bGerman ? TEXT("IM PFEILER FEST") : TEXT("STUCK IN PILLAR");
			OutDetail = bGerman ? TEXT("Ungeschützten Rücken treffen!") : TEXT("Strike the exposed back!");
			return true;
		case EOutpostBossAction::ScreamWindup:
			OutTitle = bGerman ? TEXT("BRUTSCHREI") : TEXT("BROOD SCREAM");
			OutDetail = bGerman ? TEXT("Hinter die Felsen in Deckung!") : TEXT("Get behind cover rocks!");
			return true;
		case EOutpostBossAction::AttackWindup:
			OutTitle = bGerman ? TEXT("SCHWERER SCHLAG") : TEXT("HEAVY STRIKE");
			OutDetail = bGerman ? TEXT("Ausweichen!") : TEXT("Dodge clear!");
			return true;
		case EOutpostBossAction::CeilingFall:
			OutTitle = bGerman ? TEXT("ABSTIEG") : TEXT("DESCENDING");
			OutDetail = bGerman ? TEXT("Sie kommt herunter!") : TEXT("She is coming down!");
			return true;
		default:
			return false;
		}
	}

	bool FormatWaveStatusText(
		const FOutpostReplicatedWaveState& Wave,
		bool bGerman,
		FString& OutMainText,
		FString& OutSubText,
		bool& bOutWarning,
		bool& bOutFailed)
	{
		OutMainText.Empty();
		OutSubText.Empty();
		bOutWarning = false;
		bOutFailed = false;

		if (Wave.bWarningPhase)
		{
			bOutWarning = true;
			const int32 Secs = FMath::Max(1, FMath::CeilToInt(Wave.WarningRemainingSeconds));
			OutMainText = bGerman
				? FString::Printf(TEXT("WELLE NAHT · %ds"), Secs)
				: FString::Printf(TEXT("WAVE APPROACHING · %ds"), Secs);
			return true;
		}
		if (Wave.bFailed && Wave.RetryRemainingSeconds > 0.f)
		{
			bOutFailed = true;
			const int32 Secs = FMath::Max(1, FMath::CeilToInt(Wave.RetryRemainingSeconds));
			OutMainText = bGerman
				? FString::Printf(TEXT("DURCHBRUCH — NEUSTART IN %ds"), Secs)
				: FString::Printf(TEXT("BREACH — RETRY IN %ds"), Secs);
			return true;
		}
		if (Wave.bActive)
		{
			const int32 StageNum = FMath::Max(1, Wave.CurrentStageIndex + 1);
			const int32 TotalStages = FMath::Max(StageNum, Wave.TotalStages);
			const int32 Remaining = FMath::Max(0, Wave.RemainingEnemies);
			OutMainText = bGerman
				? FString::Printf(TEXT("WELLE %d / %d · %d ÜBRIG"), StageNum, TotalStages, Remaining)
				: FString::Printf(TEXT("WAVE %d / %d · %d LEFT"), StageNum, TotalStages, Remaining);
			if (Wave.BreachCount > 0 && Wave.MaxBreaches > 0)
			{
				OutSubText = bGerman
					? FString::Printf(TEXT("DURCHBRUCH %d / %d"), Wave.BreachCount, Wave.MaxBreaches)
					: FString::Printf(TEXT("BREACH %d / %d"), Wave.BreachCount, Wave.MaxBreaches);
			}
			return true;
		}
		return false;
	}

	FName GetOnboardingHintId(EOutpostOnboardingHint Hint)
	{
		switch (Hint)
		{
		case EOutpostOnboardingHint::Move:        return FName(TEXT("hint_move"));
		case EOutpostOnboardingHint::Pickup:      return FName(TEXT("hint_pickup"));
		case EOutpostOnboardingHint::Aim:         return FName(TEXT("hint_aim"));
		case EOutpostOnboardingHint::Dodge:       return FName(TEXT("hint_dodge"));
		case EOutpostOnboardingHint::SwapWeapon:  return FName(TEXT("hint_swap"));
		case EOutpostOnboardingHint::Repair:      return FName(TEXT("hint_repair"));
		case EOutpostOnboardingHint::Ladder:      return FName(TEXT("hint_ladder"));
		case EOutpostOnboardingHint::SupplyCrate: return FName(TEXT("hint_crate"));
		case EOutpostOnboardingHint::Serum:       return FName(TEXT("hint_serum"));
		default:                                  return NAME_None;
		}
	}

	bool FormatOnboardingHint(
		EOutpostOnboardingHint Hint,
		bool bUsingGamepad,
		bool bGerman,
		const UOutpostSettings* OptionalSettings,
		FString& OutKeyCap,
		FString& OutActionText)
	{
		OutKeyCap.Empty();
		OutActionText.Empty();
		if (Hint == EOutpostOnboardingHint::None) { return false; }

		const EOutpostInputDevice Dev = bUsingGamepad ? EOutpostInputDevice::Controller : EOutpostInputDevice::KeyboardMouse;
		const EOutpostButtonLabelStyle Style = OptionalSettings ? OptionalSettings->GetData().ButtonLabels : EOutpostButtonLabelStyle::Automatic;
		auto KeyFor = [&](const TCHAR* ActionId, const TCHAR* KbFallback, const TCHAR* PadFallback) -> FString
		{
			if (OptionalSettings)
			{
				FOutpostActionBinding B;
				if (OptionalSettings->FindBinding(Dev, ActionId, B) && B.IsBound())
				{
					return OutpostSettingsRules::FormatKeyLabel(B.PrimaryKey, bUsingGamepad, Style);
				}
			}
			return FString(bUsingGamepad ? PadFallback : KbFallback);
		};
		auto UseKey = [&]() -> FString
		{
			const FString K = KeyFor(TEXT("Use"), TEXT("E"), TEXT("X"));
			if (!bUsingGamepad) { return K; }
			return bGerman ? FString::Printf(TEXT("%s halten"), *K) : FString::Printf(TEXT("Hold %s"), *K);
		};

		switch (Hint)
		{
		case EOutpostOnboardingHint::Move:
			OutKeyCap = bUsingGamepad ? (bGerman ? TEXT("Linker Stick") : TEXT("Left Stick")) : TEXT("WASD");
			OutActionText = bGerman ? TEXT("Bewegen") : TEXT("Move");
			return true;
		case EOutpostOnboardingHint::Pickup:
			OutKeyCap = UseKey();
			OutActionText = bGerman ? TEXT("Aufheben & benutzen") : TEXT("Pick up & interact");
			return true;
		case EOutpostOnboardingHint::Aim:
			OutKeyCap = KeyFor(TEXT("Aim"), TEXT("RMB"), TEXT("LT"));
			OutActionText = bGerman ? TEXT("Zielen") : TEXT("Aim down sights");
			return true;
		case EOutpostOnboardingHint::Dodge:
			OutKeyCap = KeyFor(TEXT("Dodge"), TEXT("Alt"), TEXT("B"));
			OutActionText = bGerman ? TEXT("Angriffen ausweichen") : TEXT("Dodge attacks");
			return true;
		case EOutpostOnboardingHint::SwapWeapon:
			OutKeyCap = KeyFor(TEXT("SwapWeapons"), TEXT("Q"), TEXT("Y"));
			OutActionText = bGerman ? TEXT("Waffe wechseln") : TEXT("Switch weapons");
			return true;
		case EOutpostOnboardingHint::Repair:
			OutKeyCap = UseKey();
			OutActionText = bGerman ? TEXT("Anlage reparieren") : TEXT("Repair station");
			return true;
		case EOutpostOnboardingHint::Ladder:
		{
			const FString JumpK = KeyFor(TEXT("Jump"), TEXT("Space"), TEXT("A"));
			OutKeyCap = FString::Printf(TEXT("%s / %s"), *UseKey(), *JumpK);
			OutActionText = bGerman ? TEXT("Leiter steigen & loslassen") : TEXT("Climb & let go of ladders");
			return true;
		}
		case EOutpostOnboardingHint::SupplyCrate:
			OutKeyCap = UseKey();
			OutActionText = bGerman ? TEXT("Nachschubkiste für Munition & Vorräte") : TEXT("Open supply crate for ammo & supplies");
			return true;
		case EOutpostOnboardingHint::Serum:
		{
			const FString SerumK = bUsingGamepad ? TEXT("A") : KeyFor(TEXT("Use"), TEXT("E"), TEXT("A"));
			OutKeyCap = bGerman ? FString::Printf(TEXT("%s halten"), *SerumK) : FString::Printf(TEXT("Hold %s"), *SerumK);
			OutActionText = bGerman ? TEXT("Drohne zum Körper fliegen & Serum geben") : TEXT("Fly drone to body & inject serum");
			return true;
		}
		default:
			return false;
		}
	}

	bool FindSupplyCratePromptInRange(
		const UOutpostQuestData* QuestData,
		const UOutpostQuestSubsystem* OptionalAuthorityQuestSys,
		const FVector& PlayerLocation,
		bool bGerman,
		FString& OutActionLabel,
		const FString& OptionalPlayerKey,
		const FOutpostReplicatedQuestSummary* OptionalLocalSummary,
		const AOutpostQuestState* OptionalQuestState)
	{
		OutActionLabel.Empty();
		if (!QuestData || !QuestData->IsLoaded())
		{
			return false;
		}
		// HW1 Nachtrag P6: Never read an empty client UOutpostQuestSubsystem; remote clients must use replicated QuestState & LocalSummary.
		const UOutpostQuestSubsystem* AuthQuestSys = (OptionalAuthorityQuestSys
			&& OptionalAuthorityQuestSys->GetWorld()
			&& OptionalAuthorityQuestSys->GetWorld()->GetNetMode() != NM_Client)
			? OptionalAuthorityQuestSys
			: nullptr;

		float BestDistSq = TNumericLimits<float>::Max();
		bool bFound = false;
		for (const FOutpostSupplyCrateDef& Crate : QuestData->SupplyCrates())
		{
			bool bOpen = false;
			if (AuthQuestSys)
			{
				bOpen = AuthQuestSys->IsSupplyCrateOpen(Crate.Id);
			}
			else if (OptionalQuestState)
			{
				bOpen = OptionalQuestState->HasCoreWorldEvent(Crate.OpenEvent);
			}

			bool bClaimed = false;
			if (AuthQuestSys && !OptionalPlayerKey.IsEmpty())
			{
				bClaimed = AuthQuestSys->HasPlayerClaimedSupplyCrate(OptionalPlayerKey, Crate.Id);
			}
			else if (OptionalLocalSummary)
			{
				bClaimed = OptionalLocalSummary->ClaimedSupplyCrateIds.Contains(Crate.Id);
			}

			// HW1 P6: Closed -> "öffnen"/"Open"; open & unclaimed -> "nehmen"/"Take"; claimed -> no prompt.
			if (bOpen && bClaimed)
			{
				continue;
			}

			const float Radius = FMath::Max(160.f, Crate.RadiusCm);
			const float DistSq = FVector::DistSquared(PlayerLocation, Crate.Location);
			if (DistSq <= FMath::Square(Radius) && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				bFound = true;
				const FString CrateLabel = (bGerman && !Crate.LabelDe.IsEmpty()) ? Crate.LabelDe : Crate.LabelEn;
				if (!bOpen)
				{
					OutActionLabel = CrateLabel.IsEmpty()
						? (bGerman ? TEXT("Nachschubkiste öffnen") : TEXT("Open supply crate"))
						: (bGerman ? FString::Printf(TEXT("%s öffnen"), *CrateLabel) : FString::Printf(TEXT("Open %s"), *CrateLabel));
				}
				else
				{
					OutActionLabel = CrateLabel.IsEmpty()
						? (bGerman ? TEXT("Nachschub nehmen") : TEXT("Take supplies"))
						: (bGerman ? FString::Printf(TEXT("%s nehmen"), *CrateLabel) : FString::Printf(TEXT("Take %s"), *CrateLabel));
				}
			}
		}
		return bFound;
	}

	static FString PickLocalizedPartLabel(const FOutpostQuestPartDef& Part, bool bGerman)
	{
		return (bGerman && !Part.LabelDe.IsEmpty()) ? Part.LabelDe : Part.LabelEn;
	}

	static bool TryCheckObjectiveInteractRange(
		const UObject* WorldContext,
		const FOutpostQuestObjectiveDef& ObjDef,
		const FVector& PlayerLocation,
		const TArray<FOutpostQuestTargetInfo>* OptionalRemainingTargets,
		int32 ProgressCurrent,
		const FVector* OptionalReplicatedTargetLoc,
		bool bGerman,
		float& InOutBestDistSq,
		FString& InOutBestLabel)
	{
		bool bMatched = false;
		if (ObjDef.Type == EOutpostObjectiveType::Interact || ObjDef.Type == EOutpostObjectiveType::TalkTo)
		{
			const FVector TargetLoc = OptionalReplicatedTargetLoc
				? *OptionalReplicatedTargetLoc
				: UOutpostQuestData::ResolveLocation(WorldContext, ObjDef.MarkerName, ObjDef.Location);
			const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, TargetLoc));
			const float RadiusSq = FMath::Square(FMath::Max(1.f, ObjDef.RadiusCm));
			if (DistSq <= RadiusSq && DistSq < InOutBestDistSq)
			{
				const FString Label = FormatInteractObjectiveLabel(ObjDef, bGerman);
				if (!Label.IsEmpty())
				{
					InOutBestDistSq = DistSq;
					InOutBestLabel = Label;
					bMatched = true;
				}
			}
		}
		else if (ObjDef.Type == EOutpostObjectiveType::CollectAndInstall)
		{
			const bool bAllPartsCollected = ObjDef.Parts.Num() > 0 && ProgressCurrent >= ObjDef.Parts.Num();
			if (!bAllPartsCollected)
			{
				for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
				{
					const FVector PartLoc = UOutpostQuestData::ResolveLocation(WorldContext, Part.MarkerName, Part.Location);
					// When authority targets are provided, skip parts that have already been collected.
					if (OptionalRemainingTargets && !OptionalRemainingTargets->IsEmpty())
					{
						bool bStillOpen = false;
						for (const FOutpostQuestTargetInfo& Tgt : *OptionalRemainingTargets)
						{
							if (FVector::DistSquared(Tgt.LocationCm, PartLoc) <= 2500.f)
							{
								bStillOpen = true;
								break;
							}
						}
						if (!bStillOpen)
						{
							continue;
						}
					}
					const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, PartLoc));
					const float RadiusSq = FMath::Square(FMath::Max(1.f, Part.RadiusCm));
					if (DistSq <= RadiusSq && DistSq < InOutBestDistSq)
					{
						const FString Label = PickLocalizedPartLabel(Part, bGerman);
						if (!Label.IsEmpty())
						{
							InOutBestDistSq = DistSq;
							InOutBestLabel = Label;
							bMatched = true;
						}
					}
				}
			}
			else
			{
				const FVector InstallLoc = UOutpostQuestData::ResolveLocation(WorldContext, ObjDef.MarkerName, ObjDef.Location);
				const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, InstallLoc));
				const float RadiusSq = FMath::Square(FMath::Max(1.f, ObjDef.RadiusCm));
				if (DistSq <= RadiusSq && DistSq < InOutBestDistSq)
				{
					const FString Label = FormatInteractObjectiveLabel(ObjDef, bGerman);
					if (!Label.IsEmpty())
					{
						InOutBestDistSq = DistSq;
						InOutBestLabel = Label;
						bMatched = true;
					}
				}
			}
		}
		else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice)
		{
			for (const FOutpostQuestBranchDef& Branch : ObjDef.Branches)
			{
				if (!Branch.Kind.Equals(TEXT("interact"), ESearchCase::IgnoreCase))
				{
					continue;
				}
				const FVector BranchLoc = UOutpostQuestData::ResolveLocation(WorldContext, Branch.MarkerName, Branch.Location);
				const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, BranchLoc));
				const float RadiusSq = FMath::Square(FMath::Max(1.f, Branch.RadiusCm));
				if (DistSq <= RadiusSq && DistSq < InOutBestDistSq)
				{
					const FString Label = (bGerman && !Branch.LabelDe.IsEmpty()) ? Branch.LabelDe : Branch.LabelEn;
					if (!Label.IsEmpty())
					{
						InOutBestDistSq = DistSq;
						InOutBestLabel = Label;
						bMatched = true;
					}
				}
			}
		}
		else if (ObjDef.Type == EOutpostObjectiveType::ShootingRange)
		{
			const FVector TargetLoc = UOutpostQuestData::ResolveLocation(WorldContext, ObjDef.MarkerName, ObjDef.Location);
			const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, TargetLoc));
			const float RadiusSq = FMath::Square(FMath::Max(1.f, ObjDef.RadiusCm));
			if (DistSq <= RadiusSq && DistSq < InOutBestDistSq)
			{
				const FString Label = FormatInteractObjectiveLabel(ObjDef, bGerman);
				if (!Label.IsEmpty())
				{
					InOutBestDistSq = DistSq;
					InOutBestLabel = Label;
					bMatched = true;
				}
			}
		}
		return bMatched;
	}

	bool FindInteractPromptInRange(
		const UObject* WorldContext,
		const UOutpostQuestData* QuestData,
		const FVector& PlayerLocation,
		const TArray<FOutpostQuestBookEntry>* OptionalAuthorityEntries,
		const FOutpostReplicatedQuestSummary* OptionalSummary,
		bool bGerman,
		FString& OutActionLabel)
	{
		OutActionLabel.Empty();
		if (!QuestData || !QuestData->IsLoaded())
		{
			return false;
		}

		float BestDistSq = TNumericLimits<float>::Max();
		bool bFound = false;
		const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(WorldContext);
		const FString PromptPlayerKey = OptionalSummary ? OptionalSummary->PlayerKey : FString();
		const bool bSideSuppressed = QuestSys && !PromptPlayerKey.IsEmpty()
			&& QuestSys->IsSideQuestContextSuppressedForPlayer(PromptPlayerKey);
		const bool bRangeActive = QuestSys && !PromptPlayerKey.IsEmpty()
			&& QuestSys->IsShootingRangeActiveForPlayer(PromptPlayerKey);

		// Primary path (authority / solo): check main quests before side quests so main prompts always win.
		if (OptionalAuthorityEntries && !OptionalAuthorityEntries->IsEmpty())
		{
			for (int32 Pass = 0; Pass < 2 && !bFound; ++Pass)
			{
				const bool bWantMain = (Pass == 0);
				if (!bWantMain && bSideSuppressed)
				{
					break;
				}
				for (const FOutpostQuestBookEntry& Entry : *OptionalAuthorityEntries)
				{
					if (Entry.State != EOutpostQuestBookState::Active)
					{
						continue;
					}
					const bool bEntryIsMain = Entry.Category.IsNone() || Entry.Category == FName(TEXT("main"));
					if (bEntryIsMain != bWantMain)
					{
						continue;
					}
					for (const FOutpostQuestBookStep& Step : Entry.Steps)
					{
						if (!Step.bActionable || Step.bCompleted)
						{
							continue;
						}
						const FOutpostQuestDef* QDef = QuestData->FindQuest(Step.QuestId);
						if (!QDef)
						{
							continue;
						}
						for (const FOutpostQuestObjectiveDef& ObjDef : QDef->Objectives)
						{
							if (ObjDef.Id == Step.StepId)
							{
								if (ObjDef.Type == EOutpostObjectiveType::ShootingRange && bRangeActive)
								{
									break;
								}
								if (TryCheckObjectiveInteractRange(
									WorldContext, ObjDef, PlayerLocation, &Step.Targets,
									Step.ProgressCurrent, nullptr, bGerman, BestDistSq, OutActionLabel))
								{
									bFound = true;
								}
								break;
							}
						}
					}
				}
			}
			if (!bFound && QuestSys && !PromptPlayerKey.IsEmpty()
				&& QuestSys->FindNearbySideQuestOfferPrompt(PromptPlayerKey, PlayerLocation, bGerman, OutActionLabel))
			{
				bFound = true;
			}
			return bFound;
		}

		// Remote-client path: use authoritative replicated ActionableInteractTargets (KO1-6 & Stand8 P2:
		// strictly enforce Main (0) > Active Side (1) > Side Offer (2), breaking ties within a tier by distance).
		if (OptionalSummary)
		{
			if (!OptionalSummary->ActionableInteractTargets.IsEmpty())
			{
				uint8 BestTier = 255;
				for (const FOutpostReplicatedInteractTarget& Tgt : OptionalSummary->ActionableInteractTargets)
				{
					const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, Tgt.LocationCm));
					const float RadiusSq = FMath::Square(FMath::Max(1.f, Tgt.RadiusCm));
					if (DistSq > RadiusSq)
					{
						continue;
					}
					const bool bBetterPriority = (Tgt.PriorityTier < BestTier)
						|| (Tgt.PriorityTier == BestTier && DistSq < BestDistSq);
					if (bBetterPriority)
					{
						const FString Label = (bGerman && !Tgt.LabelDe.IsEmpty()) ? Tgt.LabelDe : Tgt.LabelEn;
						if (!Label.IsEmpty())
						{
							BestTier = Tgt.PriorityTier;
							BestDistSq = DistSq;
							OutActionLabel = Label;
							bFound = true;
						}
					}
				}
				return bFound;
			}

			// Legacy fallback for synthetic summaries in unit tests without ActionableInteractTargets.
			if (!OptionalSummary->PrimaryQuestId.IsNone() && !OptionalSummary->PrimaryObjectiveId.IsNone())
			{
				if (const FOutpostQuestDef* QDef = QuestData->FindQuest(OptionalSummary->PrimaryQuestId))
				{
					for (const FOutpostQuestObjectiveDef& ObjDef : QDef->Objectives)
					{
						if (ObjDef.Id == OptionalSummary->PrimaryObjectiveId)
						{
							const FVector* RepLoc = OptionalSummary->bHasTargetLocation ? &OptionalSummary->TargetLocation : nullptr;
							if (TryCheckObjectiveInteractRange(
								WorldContext, ObjDef, PlayerLocation, nullptr,
								OptionalSummary->ProgressCurrent, RepLoc, bGerman, BestDistSq, OutActionLabel))
							{
								bFound = true;
							}
							break;
						}
					}
				}
			}

			// Also check tracked quests/groups in case the player walks up to another tracked interactable.
			for (const FOutpostTrackedQuestRef& Ref : OptionalSummary->TrackedQuests)
			{
				if (!Ref.bHasTarget)
				{
					continue;
				}
				TArray<const FOutpostQuestDef*> CandidateDefs;
				if (const FOutpostQuestDef* Direct = QuestData->FindQuest(Ref.EntryId))
				{
					CandidateDefs.Add(Direct);
				}
				else if (const FOutpostQuestGroupDef* Group = QuestData->FindGroup(Ref.EntryId))
				{
					for (FName MemberId : Group->MemberQuestIds)
					{
						if (const FOutpostQuestDef* Member = QuestData->FindQuest(MemberId))
						{
							CandidateDefs.Add(Member);
						}
					}
				}
				for (const FOutpostQuestDef* QDef : CandidateDefs)
				{
					for (const FOutpostQuestObjectiveDef& ObjDef : QDef->Objectives)
					{
						if (ObjDef.Type != EOutpostObjectiveType::Interact
							&& ObjDef.Type != EOutpostObjectiveType::TalkTo
							&& ObjDef.Type != EOutpostObjectiveType::CollectAndInstall
							&& ObjDef.Type != EOutpostObjectiveType::BranchChoice
							&& ObjDef.Type != EOutpostObjectiveType::ShootingRange)
						{
							continue;
						}
						// Match objective whose label or target location corresponds to the replicated tracked ref.
						const FVector ObjLoc = UOutpostQuestData::ResolveLocation(WorldContext, ObjDef.MarkerName, ObjDef.Location);
						const bool bNearTrackedTarget = FVector::DistSquared(ObjLoc, Ref.PrimaryTarget.LocationCm) <= 10000.f;
						const bool bLabelMatch = !Ref.ActiveStepEn.IsEmpty() && ObjDef.LabelEn.Equals(Ref.ActiveStepEn, ESearchCase::IgnoreCase);
						if (!bNearTrackedTarget && !bLabelMatch && ObjDef.Type != EOutpostObjectiveType::CollectAndInstall)
						{
							continue;
						}
						if (TryCheckObjectiveInteractRange(
							WorldContext, ObjDef, PlayerLocation, nullptr,
							Ref.ProgressCurrent, nullptr, bGerman, BestDistSq, OutActionLabel))
						{
							bFound = true;
						}
					}
				}
			}
		}

		if (!bFound && QuestSys && !PromptPlayerKey.IsEmpty()
			&& QuestSys->FindNearbySideQuestOfferPrompt(PromptPlayerKey, PlayerLocation, bGerman, OutActionLabel))
		{
			bFound = true;
		}

		return bFound;
	}

	EInteractPromptKind ResolveInteractPromptKind(
		bool bIsClimbing,
		bool bCanMountNearbyLadder,
		bool bHasQuestPrompt,
		bool bHasSupplyCratePrompt,
		bool bHasDroneWorkbenchPrompt)
	{
		// Review 28441c8 Finding 2 & Stand8 P3: mirror ExecuteInteractOnServer strictly — ladder > quest > crate > drone workbench!
		if (bIsClimbing)
		{
			return EInteractPromptKind::LadderLetGo;
		}
		if (bCanMountNearbyLadder)
		{
			return EInteractPromptKind::LadderMount;
		}
		if (bHasQuestPrompt)
		{
			return EInteractPromptKind::QuestAction;
		}
		if (bHasSupplyCratePrompt)
		{
			return EInteractPromptKind::SupplyCrate;
		}
		if (bHasDroneWorkbenchPrompt)
		{
			return EInteractPromptKind::DroneWorkbench;
		}
		return EInteractPromptKind::None;
	}
}

// ---------------------------------------------------------------------------
// FOutpostOnboardingHintController
// ---------------------------------------------------------------------------

void FOutpostOnboardingHintController::Reset()
{
	ActiveHint = EOutpostOnboardingHint::None;
	ElapsedSeconds = 0.f;
	CooldownRemaining = 0.f;
	SeenHintIds.Reset();
}

bool FOutpostOnboardingHintController::HasSeen(EOutpostOnboardingHint Hint, const UOutpostSettings* OptionalSettings) const
{
	const FName Id = OutpostHudLayout::GetOnboardingHintId(Hint);
	if (Id.IsNone()) { return true; }
	if (SeenHintIds.Contains(Id)) { return true; }
	return OptionalSettings && OptionalSettings->HasSeenControlHint(Id.ToString());
}

bool FOutpostOnboardingHintController::TryShowHint(EOutpostOnboardingHint Hint, bool bHintsEnabled, const UOutpostSettings* OptionalSettings)
{
	if (!bHintsEnabled || Hint == EOutpostOnboardingHint::None)
	{
		return false;
	}
	if (ActiveHint != EOutpostOnboardingHint::None || CooldownRemaining > 0.f)
	{
		return false;
	}
	if (HasSeen(Hint, OptionalSettings))
	{
		return false;
	}
	ActiveHint = Hint;
	ElapsedSeconds = 0.f;
	return true;
}

void FOutpostOnboardingHintController::DismissActiveHint(UOutpostSettings* OptionalSettings)
{
	if (ActiveHint == EOutpostOnboardingHint::None) { return; }
	const FName Id = OutpostHudLayout::GetOnboardingHintId(ActiveHint);
	if (!Id.IsNone())
	{
		SeenHintIds.Add(Id);
		if (OptionalSettings)
		{
			OptionalSettings->MarkControlHintSeen(Id.ToString());
		}
	}
	ActiveHint = EOutpostOnboardingHint::None;
	ElapsedSeconds = 0.f;
	CooldownRemaining = 1.25f;
}

void FOutpostOnboardingHintController::DismissIfMatches(EOutpostOnboardingHint Hint, UOutpostSettings* OptionalSettings)
{
	if (Hint == EOutpostOnboardingHint::None) { return; }
	const FName Id = OutpostHudLayout::GetOnboardingHintId(Hint);
	if (!Id.IsNone())
	{
		SeenHintIds.Add(Id);
		if (OptionalSettings)
		{
			OptionalSettings->MarkControlHintSeen(Id.ToString());
		}
	}
	if (ActiveHint == Hint)
	{
		ActiveHint = EOutpostOnboardingHint::None;
		ElapsedSeconds = 0.f;
		CooldownRemaining = 1.0f;
	}
}

void FOutpostOnboardingHintController::Tick(float DeltaSeconds, bool bHintsEnabled, UOutpostSettings* OptionalSettings)
{
	const float Dt = FMath::Clamp(DeltaSeconds, 0.f, 0.25f);
	if (!bHintsEnabled)
	{
		ActiveHint = EOutpostOnboardingHint::None;
		ElapsedSeconds = 0.f;
		return;
	}
	if (CooldownRemaining > 0.f)
	{
		CooldownRemaining = FMath::Max(0.f, CooldownRemaining - Dt);
	}
	if (ActiveHint != EOutpostOnboardingHint::None)
	{
		ElapsedSeconds += Dt;
		if (ElapsedSeconds >= FMath::Max(2.f, DisplayDurationSeconds))
		{
			DismissActiveHint(OptionalSettings);
		}
	}
}

float FOutpostOnboardingHintController::GetAlpha() const
{
	if (ActiveHint == EOutpostOnboardingHint::None) { return 0.f; }
	const float Dur = FMath::Max(2.f, DisplayDurationSeconds);
	if (ElapsedSeconds < 0.25f) { return FMath::Clamp(ElapsedSeconds / 0.25f, 0.f, 1.f); }
	if (ElapsedSeconds > Dur - 0.5f) { return FMath::Clamp((Dur - ElapsedSeconds) / 0.5f, 0.f, 1.f); }
	return 1.f;
}

/**
 * Pure-Slate HUD and World Map renderer.
 * Renders both the "Linie" combat HUD (with real orthographic minimap) and the interactive "M" full map overlay.
 */
class SOutpostHudWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostHudWidget) {}
		SLATE_ARGUMENT(const FOutpostHudConfig*, Config)
		SLATE_ARGUMENT(const FOutpostMapConfig*, MapConfig)
		SLATE_ARGUMENT(const FOutpostHudSnapshot*, Snapshot)
		SLATE_ARGUMENT(const FSlateBrush*, MapBrushes)
		SLATE_ARGUMENT(FOutpostMapViewState*, MapView)
		SLATE_ARGUMENT(TWeakObjectPtr<AOutpostHUD>, OwnerHud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		ConfigPtr = InArgs._Config;
		MapConfigPtr = InArgs._MapConfig;
		SnapshotPtr = InArgs._Snapshot;
		MapBrushesPtr = InArgs._MapBrushes;
		MapViewPtr = InArgs._MapView;
		OwnerHudPtr = InArgs._OwnerHud;
		SetVisibility(EVisibility::HitTestInvisible);

		BuildWeaponSilhouettes(WeaponMeshes);
		BuildIcons(IconMeshes);
		OutpostMap::BuildPlanetAndIslandContours(ContinentContours, IslandContour);
		LoadFontAsset();

		ScratchVerts.Reserve(4096);
		ScratchIndices.Reserve(8192);
	}

	virtual bool SupportsKeyboardFocus() const override
	{
		return SnapshotPtr && (SnapshotPtr->bWorldMapOpen || SnapshotPtr->bEndingScreenOpen);
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!SnapshotPtr || !SnapshotPtr->bWorldMapOpen || !MapConfigPtr || !MapViewPtr)
		{
			return FReply::Unhandled();
		}
		const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		const FOutpostHudRect CanvasRect = ComputeWorldMapCanvasRect(FVector2f(MyGeometry.GetLocalSize()));
		if (!CanvasRect.Contains(LocalPos))
		{
			return FReply::Handled();
		}
		const FVector2f RectCenter(CanvasRect.Left + CanvasRect.Width * 0.5f, CanvasRect.Top + CanvasRect.Height * 0.5f);
		const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(SnapshotPtr->ActiveMapLayer);
		MapViewPtr->ZoomAtCursor(MouseEvent.GetWheelDelta(), LocalPos - RectCenter, FVector2f(CanvasRect.Width, CanvasRect.Height), LayerDef);
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!SnapshotPtr)
		{
			return FReply::Unhandled();
		}
		if (SnapshotPtr->bEndingScreenOpen)
		{
			if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
				if (AOutpostHUD* Hud = OwnerHudPtr.Get())
				{
					if (CachedEndContinueRect.Contains(LocalPos))
					{
						Hud->DismissEndingContinuePlaying();
					}
					else if (CachedEndMenuRect.Contains(LocalPos))
					{
						Hud->EndingReturnToMainMenu();
					}
				}
			}
			return FReply::Handled();
		}
		if (!SnapshotPtr->bWorldMapOpen || !MapConfigPtr || !MapViewPtr)
		{
			return FReply::Unhandled();
		}
		if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Handled();
		}
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		const FOutpostHudRect PanelRect = ComputeWorldMapPanelRect(ViewSize);
		const FOutpostHudRect CanvasRect = ComputeWorldMapCanvasRect(ViewSize);
		const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(SnapshotPtr->ActiveMapLayer);
		const FVector2f CanvasSize(CanvasRect.Width, CanvasRect.Height);

		// Close button [X] in World Map window frame
		if (ComputeWorldMapCloseRect(ViewSize).Contains(LocalPos))
		{
			if (AOutpostHUD* Hud = OwnerHudPtr.Get())
			{
				Hud->SetWorldMapOpen(false);
			}
			return FReply::Handled();
		}

		// Tracked quest list click in right-hand World Map sidebar jumps view directly to that quest target
		for (int32 i = 0; i < CachedMapQuestRows.Num() && i < SnapshotPtr->TrackedQuests.Num(); ++i)
		{
			if (CachedMapQuestRows[i].Contains(LocalPos))
			{
				const FOutpostHudTrackedQuestSnapshot& Q = SnapshotPtr->TrackedQuests[i];
				if (Q.bHasTarget)
				{
					MapViewPtr->CenterCm = Q.DisplayXYCm;
					MapViewPtr->bInitialized = true;
					// Bring zoom into readable local detail if currently zoomed out to planet/island scale
					if (MapViewPtr->SpanMeters(CanvasSize) > 900.f)
					{
						MapViewPtr->JumpToOverview(CanvasSize, LayerDef);
						MapViewPtr->CenterCm = Q.DisplayXYCm;
					}
					MapViewPtr->ClampToBounds(CanvasSize, LayerDef);
				}
				return FReply::Handled();
			}
		}

		// Preset shortcut buttons in the map footer (Planet, Island, Overview, To Player)
		FOutpostHudRect ButtonRects[4];
		ComputeWorldMapButtonRects(ViewSize, ButtonRects);
		if (ButtonRects[0].Contains(LocalPos))
		{
			MapViewPtr->JumpToPlanet(CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (ButtonRects[1].Contains(LocalPos))
		{
			MapViewPtr->JumpToIsland(CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (ButtonRects[2].Contains(LocalPos))
		{
			MapViewPtr->JumpToOverview(CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (ButtonRects[3].Contains(LocalPos))
		{
			MapViewPtr->JumpToPlayer(SnapshotPtr->PlayerWorldXYCm, CanvasSize, LayerDef);
			return FReply::Handled();
		}

		// Click outside the map panel closes it
		if (!PanelRect.Contains(LocalPos))
		{
			if (AOutpostHUD* Hud = OwnerHudPtr.Get())
			{
				Hud->SetWorldMapOpen(false);
			}
			return FReply::Handled();
		}

		if (CanvasRect.Contains(LocalPos))
		{
			bDraggingMap = true;
			LastDragLocalPos = LocalPos;
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!bDraggingMap || !SnapshotPtr || !SnapshotPtr->bWorldMapOpen || !MapConfigPtr || !MapViewPtr)
		{
			return FReply::Unhandled();
		}
		const FVector2f LocalPos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		const FVector2f Delta = LocalPos - LastDragLocalPos;
		LastDragLocalPos = LocalPos;

		const FOutpostHudRect CanvasRect = ComputeWorldMapCanvasRect(FVector2f(MyGeometry.GetLocalSize()));
		const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(SnapshotPtr->ActiveMapLayer);
		MapViewPtr->PanByPixels(Delta, FVector2f(CanvasRect.Width, CanvasRect.Height), LayerDef);
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (bDraggingMap && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			bDraggingMap = false;
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Unhandled();
	}

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
	{
		if (!SnapshotPtr)
		{
			return FReply::Unhandled();
		}
		const FKey Key = InKeyEvent.GetKey();
		if (SnapshotPtr->bEndingScreenOpen)
		{
			if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(OwnerHudPtr.Get()))
			{
				if (!Menu->CanUiLayerReceiveInput(EOutpostUiLayer::EndingScreen))
				{
					return FReply::Unhandled();
				}
			}
			if (InKeyEvent.IsRepeat())
			{
				return FReply::Handled();
			}
			if (AOutpostHUD* Hud = OwnerHudPtr.Get())
			{
				if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
				{
					Hud->SetEndingSelectedButton(0);
				}
				else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right)
				{
					Hud->SetEndingSelectedButton(1);
				}
				else if (Key == EKeys::Tab)
				{
					Hud->SetEndingSelectedButton(SnapshotPtr->EndingSelectedButton == 0 ? 1 : 0);
				}
				else if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
				{
					if (SnapshotPtr->EndingSelectedButton == 1)
					{
						Hud->EndingReturnToMainMenu();
					}
					else
					{
						Hud->DismissEndingContinuePlaying();
					}
				}
				else if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
				{
					Hud->DismissEndingContinuePlaying();
				}
			}
			return FReply::Handled();
		}
		if (!SnapshotPtr->bWorldMapOpen || !MapConfigPtr || !MapViewPtr)
		{
			return FReply::Unhandled();
		}
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(OwnerHudPtr.Get()))
		{
			if (!Menu->CanUiLayerReceiveInput(EOutpostUiLayer::WorldMap))
			{
				return FReply::Unhandled();
			}
		}
		FKey BoundMapKey = EKeys::M;
		if (const UOutpostSettings* Settings = UOutpostSettings::Get(OwnerHudPtr.Get()))
		{
			const FKey K = Settings->GetPrimaryKeyForAction(EOutpostInputDevice::KeyboardMouse, TEXT("Map"));
			if (K.IsValid()) { BoundMapKey = K; }
		}
		if (Key == BoundMapKey || Key == EKeys::Escape
			|| Key == EKeys::Gamepad_FaceButton_Right
			|| Key == EKeys::Gamepad_Special_Left
			|| Key == EKeys::Gamepad_Special_Right)
		{
			if (InKeyEvent.IsRepeat())
			{
				return FReply::Handled();
			}
			if (AOutpostHUD* Hud = OwnerHudPtr.Get())
			{
				// Never close the map on the exact same key press / frame that just opened it.
				if (GFrameCounter == Hud->GetLastWorldMapToggleFrame())
				{
					return FReply::Handled();
				}
				bDraggingMap = false;
				Hud->SetWorldMapOpen(false);
			}
			return FReply::Handled();
		}
		const FOutpostHudRect CanvasRect = ComputeWorldMapCanvasRect(FVector2f(MyGeometry.GetLocalSize()));
		const FVector2f CanvasSize(CanvasRect.Width, CanvasRect.Height);
		const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(SnapshotPtr->ActiveMapLayer);

		if (Key == EKeys::Add || Key == EKeys::Equals || Key == EKeys::Gamepad_RightTrigger)
		{
			MapViewPtr->ZoomAtCursor(1.f, FVector2f::ZeroVector, CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (Key == EKeys::Subtract || Key == EKeys::Hyphen || Key == EKeys::Gamepad_LeftTrigger)
		{
			MapViewPtr->ZoomAtCursor(-1.f, FVector2f::ZeroVector, CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left) { MapViewPtr->PanByPixels(FVector2f(48.f, 0.f), CanvasSize, LayerDef); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right) { MapViewPtr->PanByPixels(FVector2f(-48.f, 0.f), CanvasSize, LayerDef); return FReply::Handled(); }
		if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up) { MapViewPtr->PanByPixels(FVector2f(0.f, 48.f), CanvasSize, LayerDef); return FReply::Handled(); }
		if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down) { MapViewPtr->PanByPixels(FVector2f(0.f, -48.f), CanvasSize, LayerDef); return FReply::Handled(); }
		// Controller & keyboard map shortcuts: Y=center on player, X=cycle zoom preset, LB/RB/A=focus tracked quest
		if (Key == EKeys::Gamepad_FaceButton_Top || Key == EKeys::Home)
		{
			MapViewPtr->JumpToPlayer(SnapshotPtr->PlayerWorldXYCm, CanvasSize, LayerDef);
			return FReply::Handled();
		}
		if (Key == EKeys::Gamepad_FaceButton_Left)
		{
			const float SpanM = MapViewPtr->SpanMeters(CanvasSize);
			if (SpanM < 600.f) { MapViewPtr->JumpToOverview(CanvasSize, LayerDef); }
			else if (SpanM < 4000.f) { MapViewPtr->JumpToIsland(CanvasSize, LayerDef); }
			else { MapViewPtr->JumpToPlanet(CanvasSize, LayerDef); }
			return FReply::Handled();
		}
		if ((Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Gamepad_FaceButton_Bottom)
			&& !SnapshotPtr->TrackedQuests.IsEmpty())
		{
			const int32 N = SnapshotPtr->TrackedQuests.Num();
			const int32 Step = (Key == EKeys::Gamepad_LeftShoulder) ? (N - 1) : 1;
			SelectedMapQuestIndex = (SelectedMapQuestIndex + Step) % N;
			const FOutpostHudTrackedQuestSnapshot& Q = SnapshotPtr->TrackedQuests[SelectedMapQuestIndex];
			if (Q.bHasTarget)
			{
				MapViewPtr->CenterCm = Q.DisplayXYCm;
				MapViewPtr->bInitialized = true;
				if (MapViewPtr->SpanMeters(CanvasSize) > 900.f)
				{
					MapViewPtr->JumpToOverview(CanvasSize, LayerDef);
					MapViewPtr->CenterCm = Q.DisplayXYCm;
				}
				MapViewPtr->ClampToBounds(CanvasSize, LayerDef);
			}
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		if (!SnapshotPtr)
		{
			return FReply::Unhandled();
		}
		const FKey Key = InAnalogInputEvent.GetKey();
		const float Val = InAnalogInputEvent.GetAnalogValue();
		if (SnapshotPtr->bEndingScreenOpen)
		{
			if (Key == EKeys::Gamepad_LeftX)
			{
				if (AOutpostHUD* Hud = OwnerHudPtr.Get())
				{
					if (Val < -0.55f) { Hud->SetEndingSelectedButton(0); }
					else if (Val > 0.55f) { Hud->SetEndingSelectedButton(1); }
				}
			}
			return FReply::Handled();
		}
		// Controller Left Stick pans the open World Map smoothly (M1 Group 3)
		if (SnapshotPtr->bWorldMapOpen && MapConfigPtr && MapViewPtr)
		{
			if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(OwnerHudPtr.Get()); Menu && !Menu->CanUiLayerReceiveInput(EOutpostUiLayer::WorldMap))
			{
				return FReply::Unhandled();
			}
			if ((Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY) && FMath::Abs(Val) >= 0.25f)
			{
				const FOutpostHudRect CanvasRect = ComputeWorldMapCanvasRect(FVector2f(MyGeometry.GetLocalSize()));
				const FVector2f CanvasSize(CanvasRect.Width, CanvasRect.Height);
				const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(SnapshotPtr->ActiveMapLayer);
				const float SpeedPx = 18.f;
				const FVector2f Delta = (Key == EKeys::Gamepad_LeftX)
					? FVector2f(-Val * SpeedPx, 0.f)
					: FVector2f(0.f, Val * SpeedPx);
				MapViewPtr->PanByPixels(Delta, CanvasSize, LayerDef);
				return FReply::Handled();
			}
		}
		return FReply::Unhandled();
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
		if (!ConfigPtr || !MapConfigPtr || !SnapshotPtr || !SnapshotPtr->bValid)
		{
			return LayerId;
		}
		if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}

		const FOutpostHudConfig& Cfg = *ConfigPtr;
		const FOutpostHudSnapshot& Snap = *SnapshotPtr;
		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f)
		{
			return LayerId;
		}

		const FOutpostHudLayoutMetrics M = OutpostHudLayout::ComputeLayoutMetrics(ViewSize, Cfg, Snap.ScalePercent);
		EnsureFontsForScale(M.Scale, Cfg, Snap.bStrongTextOutlines);

		const FLinearColor Ink = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Ink, FLinearColor(1.f, 0.973f, 0.918f, 1.f));
		FLinearColor Accent = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Accent, FLinearColor(1.f, 0.761f, 0.278f, 1.f));
		FLinearColor Danger = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Danger, FLinearColor(1.f, 0.384f, 0.282f, 1.f));
		const FLinearColor Shadow = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Shadow, FLinearColor(0.043f, 0.039f, 0.035f, 1.f));
		if (Snap.ColorBlindMode == 1)
		{
			// Red-green assistance: reinforce high-contrast gold vs vivid magenta-orange in addition to SlateRHI shader.
			Accent = FLinearColor(0.35f, 0.82f, 1.f, 1.f);
			Danger = FLinearColor(1.f, 0.56f, 0.14f, 1.f);
		}
		else if (Snap.ColorBlindMode == 2)
		{
			// Blue-yellow assistance: reinforce high-contrast cyan vs crimson-magenta in addition to SlateRHI shader.
			Accent = FLinearColor(0.32f, 0.94f, 0.88f, 1.f);
			Danger = FLinearColor(1.f, 0.26f, 0.52f, 1.f);
		}

		const FSlateRenderTransform& RenderTransform = AllottedGeometry.GetAccumulatedRenderTransform();
		const FSlateResourceHandle WhiteHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);

		// Hide combat HUD cleanly while Dialogue, EndingScreen, DeathScreen or Menu owns the screen (finding #5).
		if (Snap.bHideCombatHud)
		{
			if (Snap.bEndingScreenOpen)
			{
				LayerId = PaintEndingOverlay(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent, Shadow, WhiteHandle);
			}
			return LayerId;
		}

		// Batch 1: Soft bottom shade + hit vignette + minimap dark disc background
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendBottomShade(RenderTransform, ViewSize, Cfg.Sizes.BottomShadeHeight * M.Scale, Shadow);
		if (Snap.HurtAge < HurtVignetteDuration)
		{
			const float Alpha = 0.22f * (1.f - Snap.HurtAge / HurtVignetteDuration);
			AppendRectVerts(RenderTransform, 0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(Danger.R, Danger.G, Danger.B, Alpha));
		}
		if (!Snap.bWorldMapOpen)
		{
			const float R = Cfg.Sizes.MinimapRadius * M.Scale;
			const FVector2f MapCenter(M.MinimapBlock.Left + R, M.MinimapBlock.Top + R);
			AppendDiscVerts(RenderTransform, MapCenter, R, 36, FLinearColor(0.063f, 0.118f, 0.137f, 0.92f), 1.f);
		}
		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Batch 2: Real orthographic minimap texture slice (circular, UV-clipped to [0..1], no edge repeat)
		if (!Snap.bWorldMapOpen && Snap.bUsingGraybox)
		{
			const int32 LayerIdx = static_cast<int32>(Snap.ActiveMapLayer);
			if (MapBrushesPtr && LayerIdx >= 0 && LayerIdx < static_cast<int32>(EOutpostMapLayer::Count) && MapBrushesPtr[LayerIdx].GetResourceObject())
			{
				const FSlateResourceHandle MapHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(MapBrushesPtr[LayerIdx]);
				const float R = Cfg.Sizes.MinimapRadius * M.Scale;
				const FVector2f MapCenter(M.MinimapBlock.Left + R, M.MinimapBlock.Top + R);
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				OutpostMap::AppendClippedTexturedDisc(
					ScratchVerts,
					ScratchIndices,
					RenderTransform,
					MapCenter,
					R - 1.5f * M.Scale,
					36,
					Snap.PlayerWorldXYCm,
					Snap.MinimapDiameterCm,
					MapConfigPtr->GetLayer(Snap.ActiveMapLayer),
					FColor::White);
				FlushCustomVerts(OutDrawElements, LayerId, MapHandle);
				LayerId++;
			}
		}

		// Batch 3: All flat combat HUD vector shapes + minimap border/markers/player arrow
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		DrawHealthAndPostureGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawSkillsGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawAmmoAndWeaponGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		DrawReticleAndDamageArcGeometry(RenderTransform, ViewSize, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		if (!Snap.bWorldMapOpen)
		{
			DrawMinimapOverlayGeometry(RenderTransform, M, Cfg, Snap, Ink, Accent, Danger, Shadow);
		}
		if (!Snap.TrackedQuests.IsEmpty() || !Snap.QuestMain.IsEmpty())
		{
			DrawQuestDiamondGeometry(RenderTransform, M, Snap, Ink, Accent, Shadow);
		}
		if (Snap.bHasInteractPrompt && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawInteractPromptGeometry(RenderTransform, ViewSize, M, Snap, Ink, Accent, Shadow);
		}
		if (Snap.bHasOnboardingHint && Snap.OnboardingAlpha > 0.02f && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawOnboardingHintGeometry(RenderTransform, ViewSize, M, Snap, Ink, Accent, Shadow);
		}
		if (Snap.bHasSubtitle && Snap.bShowSubtitles && !Snap.bEndingScreenOpen)
		{
			DrawSubtitleGeometry(RenderTransform, ViewSize, M, Snap, Accent, Shadow);
		}
		if (!Snap.VisualAudioCues.IsEmpty() && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawVisualAudioCuesGeometry(RenderTransform, M, Snap, Ink, Accent, Danger, Shadow);
		}
		if ((Snap.bHasBoss || Snap.bHasWaveBanner) && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawBossAndWaveGeometry(RenderTransform, ViewSize, M, Snap, Ink, Accent, Danger, Shadow);
		}
		if ((!Snap.PartyMembers.IsEmpty() || Snap.bHasPendingPartyInvite || Snap.bHasPartyInvitePrompt) && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawPartyGeometry(RenderTransform, ViewSize, M, Snap, Ink, Accent, Danger, Shadow);
		}
#if !UE_BUILD_SHIPPING
		if (Snap.bShowPerfOverlay)
		{
			DrawPerfOverlayGeometry(RenderTransform, M, Shadow, Accent);
		}
#endif
		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Batch 4: Outlined combat HUD text
		DrawHealthAndPostureText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Accent, Danger);
		DrawSkillsText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Accent, Danger);
		DrawAmmoAndWeaponText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Danger);
		DrawReticleWarningsText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Danger);
		if (!Snap.bWorldMapOpen)
		{
			DrawMinimapOverlayText(AllottedGeometry, OutDrawElements, LayerId, M, Cfg, Snap, Ink, Shadow);
		}
		if (!Snap.TrackedQuests.IsEmpty() || !Snap.QuestMain.IsEmpty())
		{
			DrawQuestText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink, Accent, Shadow);
		}
		if (Snap.bHasInteractPrompt && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawInteractPromptText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent);
		}
		if (Snap.bHasOnboardingHint && Snap.OnboardingAlpha > 0.02f && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawOnboardingHintText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent);
		}
		if (Snap.bHasSubtitle && Snap.bShowSubtitles && !Snap.bEndingScreenOpen)
		{
			DrawSubtitleText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent);
		}
		if (!Snap.VisualAudioCues.IsEmpty() && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawVisualAudioCuesText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink, Accent, Danger);
		}
		if ((Snap.bHasBoss || Snap.bHasWaveBanner) && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawBossAndWaveText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent, Danger);
		}
		if ((!Snap.PartyMembers.IsEmpty() || Snap.bHasPendingPartyInvite || Snap.bHasPartyInvitePrompt) && !Snap.bWorldMapOpen && !Snap.bEndingScreenOpen)
		{
			DrawPartyText(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent, Danger);
		}
#if !UE_BUILD_SHIPPING
		if (Snap.bShowPerfOverlay)
		{
			DrawPerfOverlayText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink, Accent);
		}
#endif
		if (Snap.bShowDebug)
		{
			DrawDebugOverlayText(AllottedGeometry, OutDrawElements, LayerId, M, Snap, Ink);
		}
		LayerId++;

		// Batch 5+: Interactive full map overlay ("M") while game keeps running underneath
		if (Snap.bWorldMapOpen && !Snap.bEndingScreenOpen && MapViewPtr)
		{
			LayerId = PaintWorldMapOverlay(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent, Danger, Shadow, WhiteHandle);
		}

		// Topmost: Per-player campaign ending summary overlay (bCampaignEnded)
		if (Snap.bEndingScreenOpen)
		{
			LayerId = PaintEndingOverlay(AllottedGeometry, OutDrawElements, LayerId, ViewSize, M, Snap, Ink, Accent, Shadow, WhiteHandle);
		}

		return LayerId;
	}

private:
	FOutpostHudRect ComputeWorldMapPanelRect(const FVector2f& ViewSize) const
	{
		const float W = FMath::Clamp(ViewSize.X * 0.84f, 520.f, ViewSize.X - 48.f);
		const float H = FMath::Clamp(ViewSize.Y * 0.82f, 380.f, ViewSize.Y - 48.f);
		return { (ViewSize.X - W) * 0.5f, (ViewSize.Y - H) * 0.5f, W, H };
	}

	float ComputeWorldMapSidebarWidth(const FVector2f& ViewSize, const FOutpostHudRect& Panel) const
	{
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		return FMath::Clamp(272.f * S, 180.f, Panel.Width * 0.30f);
	}

	FOutpostHudRect ComputeWorldMapCanvasRect(const FVector2f& ViewSize) const
	{
		const FOutpostHudRect Panel = ComputeWorldMapPanelRect(ViewSize);
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		const float HeaderH = 44.f * S;
		const float FooterH = 50.f * S;
		const float SideW = ComputeWorldMapSidebarWidth(ViewSize, Panel);
		return { Panel.Left + 2.f, Panel.Top + HeaderH, FMath::Max(64.f, Panel.Width - SideW - 4.f), FMath::Max(64.f, Panel.Height - HeaderH - FooterH) };
	}

	FOutpostHudRect ComputeWorldMapSidebarRect(const FVector2f& ViewSize) const
	{
		const FOutpostHudRect Panel = ComputeWorldMapPanelRect(ViewSize);
		const FOutpostHudRect Canvas = ComputeWorldMapCanvasRect(ViewSize);
		const float SideW = ComputeWorldMapSidebarWidth(ViewSize, Panel);
		return { Panel.Right() - SideW, Canvas.Top, SideW - 2.f, Canvas.Height };
	}

	FOutpostHudRect ComputeWorldMapCloseRect(const FVector2f& ViewSize) const
	{
		const FOutpostHudRect Panel = ComputeWorldMapPanelRect(ViewSize);
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		const float BtnSize = 28.f * S;
		return { Panel.Right() - BtnSize - 10.f * S, Panel.Top + (44.f * S - BtnSize) * 0.5f, BtnSize, BtnSize };
	}

	void ComputeWorldMapButtonRects(const FVector2f& ViewSize, FOutpostHudRect OutRects[4]) const
	{
		const FOutpostHudRect Panel = ComputeWorldMapPanelRect(ViewSize);
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		const float FooterH = 50.f * S;
		const float BtnH = 30.f * S;
		const float BtnW = 110.f * S;
		const float Gap = 10.f * S;
		const float Top = Panel.Bottom() - FooterH + (FooterH - BtnH) * 0.5f;
		float X = Panel.Left + 14.f * S;
		for (int32 i = 0; i < 4; ++i)
		{
			OutRects[i] = { X, Top, BtnW, BtnH };
			X += BtnW + Gap;
		}
	}

	void AppendDashedSegment(
		const FSlateRenderTransform& Transform,
		const FVector2f& A,
		const FVector2f& B,
		float Thickness,
		float DashLen,
		float GapLen,
		const FLinearColor& Color,
		float Alpha) const
	{
		const FVector2f Delta = B - A;
		const float Len = Delta.Size();
		if (Len < 1e-2f || DashLen <= 0.f) { return; }
		const FVector2f Dir = Delta / Len;
		const float Step = DashLen + FMath::Max(1.f, GapLen);
		for (float T = 0.f; T < Len; T += Step)
		{
			const float TEnd = FMath::Min(Len, T + DashLen);
			AppendQuadSegment(Transform, A + Dir * T, A + Dir * TEnd, Thickness, Color, Alpha);
		}
	}

	void AppendDashedCircle(
		const FSlateRenderTransform& Transform,
		const FVector2f& Center,
		float Radius,
		float Thickness,
		int32 DashCount,
		const FLinearColor& Color,
		float Alpha) const
	{
		if (Radius < 2.f || DashCount < 4) { return; }
		const float StepRad = (2.f * UE_PI) / static_cast<float>(DashCount);
		const float DashArc = StepRad * 0.56f;
		for (int32 i = 0; i < DashCount; ++i)
		{
			const float A0 = i * StepRad;
			const float A1 = A0 + DashArc;
			const FVector2f P0 = Center + FVector2f(FMath::Cos(A0), FMath::Sin(A0)) * Radius;
			const FVector2f P1 = Center + FVector2f(FMath::Cos(A1), FMath::Sin(A1)) * Radius;
			AppendQuadSegment(Transform, P0, P1, Thickness, Color, Alpha);
		}
	}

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
		// Keep 1280x720 legible (>= 10.5 pt minimum) while scaling cleanly to 4K & 21:9
		const float PtSize = FMath::Max(10.5f, UnscaledSize * Scale * 0.75f);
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

	void EnsureFontsForScale(float Scale, const FOutpostHudConfig& Cfg, bool bStrongOutlines) const
	{
		const float Quantized = FMath::RoundToFloat(Scale * 50.f) / 50.f;
		if (FMath::IsNearlyEqual(CachedFontScale, Quantized) && CachedStrongOutlines == bStrongOutlines)
		{
			return;
		}
		CachedFontScale = Quantized;
		CachedStrongOutlines = bStrongOutlines;
		FLinearColor OutlineCol = FOutpostHudColorConfig::ToLinearColor(Cfg.Colors.Shadow, FLinearColor(0.043f, 0.039f, 0.035f, 1.f));
		OutlineCol.A = bStrongOutlines ? 0.94f : 0.55f;
		const int32 BigOutline = bStrongOutlines ? 3 : 2;
		const int32 SmallOutline = bStrongOutlines ? 2 : 1;

		FontAmmoBig = MakeFont(62.f, Quantized, true, OutlineCol, BigOutline);
		FontHealthLow = MakeFont(34.f, Quantized, true, OutlineCol, BigOutline);
		FontSkillCd = MakeFont(25.f, Quantized, true, OutlineCol, BigOutline);
		FontQuestMain = MakeFont(22.f, Quantized, false, OutlineCol, BigOutline);
		FontQuestSub = MakeFont(19.f, Quantized, false, OutlineCol, SmallOutline);
		FontKey = MakeFont(18.f, Quantized, false, OutlineCol, SmallOutline);
		FontSmall = MakeFont(16.f, Quantized, false, OutlineCol, SmallOutline);
		FontSubtitleSmall = MakeFont(15.f, Quantized, false, OutlineCol, SmallOutline);
		FontSubtitleMedium = MakeFont(19.f, Quantized, false, OutlineCol, SmallOutline);
		FontSubtitleLarge = MakeFont(25.f, Quantized, false, OutlineCol, BigOutline);
	}

	const FSlateFontInfo& GetSubtitleFont(int32 SizeMode) const
	{
		if (SizeMode <= 0) { return FontSubtitleSmall; }
		if (SizeMode >= 2) { return FontSubtitleLarge; }
		return FontSubtitleMedium;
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

	void AppendRotatedPlayerArrow(const FSlateRenderTransform& Transform, FVector2f Center, float YawDeg, float ArrowScale, const FLinearColor& Fill, const FLinearColor& Shadow) const
	{
		// In Unreal +X = East (screen right) and +Y = South (screen down), so YawRad maps directly to screen rotation.
		const float Rad = FMath::DegreesToRadians(YawDeg);
		const float C = FMath::Cos(Rad);
		const float Sn = FMath::Sin(Rad);
		auto Rot = [&](float Lx, float Ly) -> FVector2f
		{
			return Center + FVector2f(Lx * C - Ly * Sn, Lx * Sn + Ly * C) * ArrowScale;
		};
		// Arrow silhouette matching spielerkarte.html: tip (13, 0), wings (-9, +-8), notch (-5, 0)
		const FVector2f Tip = Rot(11.f, 0.f);
		const FVector2f LeftWing = Rot(-8.f, -6.5f);
		const FVector2f Notch = Rot(-4.5f, 0.f);
		const FVector2f RightWing = Rot(-8.f, 6.5f);

		const FVector2f ShadowOff(1.5f, 1.5f);
		AppendTriangleVerts(Transform, Tip + ShadowOff, LeftWing + ShadowOff, Notch + ShadowOff, Shadow, 0.65f);
		AppendTriangleVerts(Transform, Tip + ShadowOff, Notch + ShadowOff, RightWing + ShadowOff, Shadow, 0.65f);

		AppendTriangleVerts(Transform, Tip, LeftWing, Notch, Fill, 1.f);
		AppendTriangleVerts(Transform, Tip, Notch, RightWing, Fill, 1.f);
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
		const FColor ShadowCol = ToVertColor(Shadow, 0.45f * Alpha);
		const float OffsetPx = FMath::Clamp(FMath::Abs(ScaleY) * Mesh.ViewSize.Y * 0.03f, 1.f, 2.5f);
		const FVector2f ClampedShadow(OffsetPx, OffsetPx);
		{
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.Vertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY) + ClampedShadow, FVector2f::ZeroVector, ShadowCol));
			}
			for (uint16 Idx : Mesh.Indices)
			{
				ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
			}
		}

		const FColor FillCol = ToVertColor(Fill, Alpha);
		{
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.Vertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY), FVector2f::ZeroVector, FillCol));
			}
			for (uint16 Idx : Mesh.Indices)
			{
				ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
			}
		}

		if (!Mesh.CutoutVertices.IsEmpty())
		{
			const FColor CutCol = ToVertColor(Shadow, 0.85f * Alpha);
			const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
			for (const FVector2f& V : Mesh.CutoutVertices)
			{
				ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, Origin + FVector2f(V.X * ScaleX, V.Y * ScaleY), FVector2f::ZeroVector, CutCol));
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

		AppendRectVerts(Transform, X - 2.f * S, Y - 2.f * S, W + 4.f * S, H + 4.f * S, Shadow, 0.45f);
		AppendRectVerts(Transform, X, Y, W, H, Ink, 0.22f);
		if (GhostFrac > HpFrac)
		{
			AppendRectVerts(Transform, X, Y, W * GhostFrac, H, Danger, 0.92f);
		}
		AppendRectVerts(Transform, X, Y, W * HpFrac, H, Snap.bLowHealth ? Danger : Ink, 1.f);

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

		const FName StanceIcon = Snap.Stance == EOutpostHudStance::Prone
			? TEXT("stance_prone")
			: (Snap.Stance == EOutpostHudStance::Crouching ? TEXT("stance_crouch") : TEXT("stance_stand"));
		if (const FOutpostVectorMesh* Mesh = IconMeshes.Find(StanceIcon))
		{
			const float StanceX = X + 2.f * (DodgeW + DodgeGap) + 14.f * S;
			const float StanceSize = 22.f * S;
			const bool bLowPosture = Snap.Stance != EOutpostHudStance::Standing;
			AppendVectorMesh(
				Transform, *Mesh, FVector2f(StanceX, DodgeY - 9.f * S), StanceSize, StanceSize,
				bLowPosture ? Accent : Ink, bLowPosture ? 0.95f : 0.65f, Shadow);
		}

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

		// Goggles (N / D-Pad Up) and Device (G / D-Pad Down) in "Linie", below health line (matching clean.js zusatz)
		const FOutpostHudGadgetSnapshot* Gadgets[2] = { &Snap.GogglesGadget, &Snap.DeviceGadget };
		const float GadgetBaseX = M.SafeLeft + 228.f * S;
		const float GadgetBaseY = M.BaseLineY + 40.f * S;
		for (int32 i = 0; i < 2; ++i)
		{
			const FOutpostHudGadgetSnapshot& G = *Gadgets[i];
			if (!G.bVisible) { continue; }
			const float Gx = GadgetBaseX + i * 92.f * S;
			const bool bCoolingDown = G.CooldownSeconds > 0.05f;
			const FLinearColor Col = G.bActive ? Accent : Ink;
			const float IconAlpha = bCoolingDown ? 0.30f : 0.90f;

			// Controller D-Pad up/down arrow indicator when gamepad is active
			if (Snap.bUsingGamepad)
			{
				const float Ay = GadgetBaseY - 13.f * S;
				if (i == 0)
				{
					AppendTriangleVerts(Transform, FVector2f(Gx, Ay + 11.f * S), FVector2f(Gx + 7.5f * S, Ay), FVector2f(Gx + 15.f * S, Ay + 11.f * S), Col, 0.95f);
				}
				else
				{
					AppendTriangleVerts(Transform, FVector2f(Gx, Ay), FVector2f(Gx + 15.f * S, Ay), FVector2f(Gx + 7.5f * S, Ay + 11.f * S), Col, 0.95f);
				}
			}

			if (const FOutpostVectorMesh* Mesh = IconMeshes.Find(G.IconName))
			{
				const float IconSize = 28.f * S;
				AppendVectorMesh(Transform, *Mesh, FVector2f(Gx + 24.f * S, GadgetBaseY - 21.f * S), IconSize, IconSize, Col, IconAlpha, Shadow);
			}
			// Active bar above icon (gold, matching clean.js)
			if (G.bActive)
			{
				AppendRectVerts(Transform, Gx + 25.f * S, GadgetBaseY - 25.f * S, 26.f * S, 3.f * S, Accent, 1.f);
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

		if (Snap.bLowHealth)
		{
			const FString HpStr = FString::FromInt(FMath::Max(0, FMath::RoundToInt(Snap.Health)));
			DrawTextAligned(Geom, OutDrawElements, LayerId, HpStr, FontHealthLow, FVector2f(X + W, Y - 10.f * S), 1.f, 1.f, Danger, 1.f);
		}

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
			Geom, OutDrawElements, LayerId,
			OutpostHudLayout::GetLocalizedText(StanceKey, StanceFallback).ToString(),
			FontSmall, FVector2f(StanceTextX, Y + 22.f * S), 0.f, 0.5f,
			bLowPosture ? Accent : Ink, bLowPosture ? 0.95f : 0.65f);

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
					Geom, OutDrawElements, LayerId,
					FString::FromInt(FMath::CeilToInt(St.RemainingSeconds)),
					FontKey, FVector2f(Sx + StatusSize + 9.f * S, StatusY + StatusSize), 0.5f, 1.f, Ink, 1.f);
			}
		}

		// Goggles (N) and Device (G) key labels & cooldown seconds below health line
		const FOutpostHudGadgetSnapshot* Gadgets[2] = { &Snap.GogglesGadget, &Snap.DeviceGadget };
		const float GadgetBaseX = M.SafeLeft + 228.f * S;
		const float GadgetBaseY = M.BaseLineY + 40.f * S;
		for (int32 i = 0; i < 2; ++i)
		{
			const FOutpostHudGadgetSnapshot& G = *Gadgets[i];
			if (!G.bVisible) { continue; }
			const float Gx = GadgetBaseX + i * 92.f * S;
			const FLinearColor Col = G.bActive ? Accent : Ink;
			if (!Snap.bUsingGamepad)
			{
				const FString KeyTxt = G.KeyLabel.IsEmpty() ? (i == 0 ? TEXT("N") : TEXT("G")) : G.KeyLabel;
				DrawTextAligned(Geom, OutDrawElements, LayerId, KeyTxt, FontKey, FVector2f(Gx, GadgetBaseY), 0.f, 1.f, Col, G.bActive ? 1.f : 0.80f);
			}
			if (G.CooldownSeconds > 0.05f)
			{
				DrawTextAligned(
					Geom, OutDrawElements, LayerId,
					FString::FromInt(FMath::CeilToInt(G.CooldownSeconds)),
					FontKey, FVector2f(Gx + 56.f * S, GadgetBaseY), 0.f, 1.f, Ink, 0.95f);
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
		if (Snap.Skills.IsEmpty())
		{
			return;
		}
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
				AppendVectorMesh(Transform, *Mesh, FVector2f(Cx - DrawSize * 0.5f, Y + (IconSize - DrawSize) * 0.5f), DrawSize, DrawSize, Col, Alpha, Shadow);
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
			if (Sk.MaxCharges > 0)
			{
				for (int32 c = 0; c < Sk.MaxCharges; ++c)
				{
					const float Px = Cx + (c - (Sk.MaxCharges - 1) * 0.5f) * 12.f * S;
					const float Py = Y - 9.f * S;
					if (c < Sk.Charges)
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
		if (Snap.Skills.IsEmpty())
		{
			return;
		}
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
				DrawTextAligned(Geom, OutDrawElements, LayerId, FString::FromInt(FMath::CeilToInt(Sk.CooldownSeconds)), FontSkillCd, FVector2f(Cx, Y + IconSize * 0.52f), 0.5f, 0.5f, Ink, 1.f);
			}
			DrawTextAligned(Geom, OutDrawElements, LayerId, Sk.KeyLabel, FontKey, FVector2f(Cx, Y + IconSize + 16.f * S), 0.5f, 0.5f, bNext ? Accent : Ink, bNext ? 1.f : 0.72f);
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
				const float Bx = X + W - (i + 1) * Step + Gap * 0.5f;
				AppendRectVerts(Transform, Bx, BarY, BarW, BarH, bOn ? FillCol : Ink, bOn ? 1.f : 0.20f);
			}
		}
		else
		{
			const float Frac = FMath::Clamp(static_cast<float>(Snap.Magazine) / FMath::Max(1, Snap.MagazineCapacity), 0.f, 1.f);
			AppendRectVerts(Transform, X, BarY, W, BarH, Ink, 0.22f);
			AppendRectVerts(Transform, X + W * (1.f - Frac), BarY, W * Frac, BarH, FillCol, 1.f);
			if (Snap.AmmoMode != EOutpostHudAmmoMode::Number)
			{
				for (float Q : { 0.25f, 0.50f, 0.75f })
				{
					AppendRectVerts(Transform, X + W * Q - 1.5f * S, BarY, 3.f * S, BarH, Shadow, 0.85f);
				}
			}
		}

		const bool bHeavy = Snap.ActiveSilhouette == TEXT("heavy");
		DrawWeaponSilhouette(Transform, Snap.ActiveSilhouette, Xr, Y - (bHeavy ? 92.f : 84.f) * S, Cfg.Sizes.WeaponWidth * S, Ink, 1.f, Shadow);
		DrawWeaponSilhouette(Transform, Snap.SecondSilhouette, X + 98.f * S, Y + 22.f * S, Cfg.Sizes.SecondWeaponWidth * S, Ink, 0.75f, Shadow);
		DrawWeaponSilhouette(Transform, Snap.PistolSilhouette, X + 184.f * S, Y + 23.f * S, Cfg.Sizes.PistolWidth * S, Ink, 0.75f, Shadow);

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

		if (Snap.AmmoMode != EOutpostHudAmmoMode::Bars)
		{
			DrawTextAligned(
				Geom, OutDrawElements, LayerId, FString::FromInt(FMath::Max(0, Snap.Magazine)),
				FontAmmoBig, FVector2f(Xr - 228.f * S, Y - 18.f * S), 1.f, 1.f, Snap.bLowAmmo ? Danger : Ink, 1.f);
		}
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("Q"), FontKey, FVector2f(X, Y + 34.f * S), 0.f, 0.5f, Ink, 0.80f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("X"), FontKey, FVector2f(X + 128.f * S, Y + 34.f * S), 0.f, 0.5f, Ink, 0.80f);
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
		if (Snap.bWorldMapOpen)
		{
			return;
		}
		const float S = M.Scale;
		const FVector2f Center = ViewSize * 0.5f;

		const float HalfFovRad = FMath::DegreesToRadians(FMath::Clamp(Snap.FovDegrees, 30.f, 140.f) * 0.5f);
		const float SpreadGap = FMath::Max(
			9.f * S,
			(FMath::Tan(FMath::DegreesToRadians(FMath::Max(0.f, Snap.SpreadDegrees))) / FMath::Max(0.05f, FMath::Tan(HalfFovRad))) * Center.X);
		const float TickLen = 10.f * S;
		const FVector2f Dirs[4] = { {0.f, -1.f}, {1.f, 0.f}, {0.f, 1.f}, {-1.f, 0.f} };
		for (const FVector2f& D : Dirs)
		{
			const FVector2f U = Center + D * SpreadGap;
			const FVector2f V = Center + D * (SpreadGap + TickLen);
			AppendQuadSegment(Transform, U - D * (1.f * S), V + D * (1.f * S), 5.f * S, Shadow, 0.60f);
			AppendQuadSegment(Transform, U, V, 2.5f * S, Ink, 1.f);
		}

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
		if (Snap.bWorldMapOpen || !Snap.bLowAmmo || Snap.bReloading)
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

	void DrawMinimapOverlayGeometry(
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
		const float HalfWorldCm = FMath::Max(100.f, Snap.MinimapDiameterCm * 0.5f);
		// Use the exact same pixel radius as AppendClippedTexturedDisc so markers match map features pixel-for-pixel.
		const float MapRadiusPx = R - 1.5f * S;
		const float ObjectiveClampPx = FMath::Max(8.f * S, MapRadiusPx - 4.f * S);

		// Outer ring & fixed North tick at top (North stays up, player arrow rotates — matches clemency.md).
		AppendArcVerts(Transform, Center, R + 1.f * S, 4.f * S, 0.f, 360.f, 36, Shadow, 0.65f);
		AppendArcVerts(Transform, Center, R, 2.f * S, 0.f, 360.f, 36, Ink, 0.82f);
		AppendRectVerts(Transform, Center.X - 1.5f * S, Center.Y - R - 8.f * S, 3.f * S, 16.f * S, Ink, 0.95f);

		// Entity markers in Unreal XY space (+X right, +Y down)
		const FLinearColor TeammateCol(0.49f, 0.91f, 0.88f, 1.f);
		for (const FOutpostMapEntityMarker& Marker : Snap.MapMarkers)
		{
			FVector2f Norm = (Marker.WorldXYCm - Snap.PlayerWorldXYCm) / HalfWorldCm;
			const float LenSq = Norm.SizeSquared();
			if (Marker.Kind != EOutpostMapMarkerKind::Objective && LenSq > 1.f)
			{
				continue;
			}
			FVector2f Pos;
			if (Marker.Kind == EOutpostMapMarkerKind::Objective && LenSq > 1.f)
			{
				Pos = Center + (Norm / FMath::Sqrt(LenSq)) * ObjectiveClampPx;
			}
			else
			{
				Pos = Center + Norm * MapRadiusPx;
			}
			if (Marker.Kind == EOutpostMapMarkerKind::Objective)
			{
				// Tracked quests are drawn below with shared 1..3 numbering & main/side styling
				if (!Snap.TrackedQuests.IsEmpty())
				{
					continue;
				}
				const float Alpha = Marker.bSameLayer ? 1.f : 0.6f;
				AppendDiamondVerts(Transform, Pos, 7.2f * S, Shadow, 0.55f * Alpha);
				AppendDiamondVerts(Transform, Pos, 5.6f * S, Accent, Alpha);
			}
			else if (Marker.Kind == EOutpostMapMarkerKind::Teammate)
			{
				AppendDiscVerts(Transform, Pos, 5.2f * S, 10, Shadow, 0.60f);
				AppendDiscVerts(Transform, Pos, 4.0f * S, 10, TeammateCol, 1.f);
			}
			else
			{
				const float DotR = (Marker.Kind == EOutpostMapMarkerKind::EliteAwakeEnemy ? 5.0f : 3.8f) * S;
				AppendDiscVerts(Transform, Pos, DotR + 1.2f * S, 10, Shadow, 0.55f);
				AppendDiscVerts(Transform, Pos, DotR, 10, Danger, 0.95f);
			}
		}

		// Numbered tracked quest targets (1..3, shared across Questbook, HUD, Minimap and World Map)
		for (const FOutpostHudTrackedQuestSnapshot& Q : Snap.TrackedQuests)
		{
			if (!Q.bHasTarget) { continue; }
			FVector2f Norm = (Q.DisplayXYCm - Snap.PlayerWorldXYCm) / HalfWorldCm;
			const float LenSq = Norm.SizeSquared();
			const FVector2f Pos = (LenSq > 1.f)
				? (Center + (Norm / FMath::Sqrt(LenSq)) * ObjectiveClampPx)
				: (Center + Norm * MapRadiusPx);
			if (Q.bIsMain)
			{
				AppendDiamondVerts(Transform, Pos, 10.5f * S, Shadow, 0.65f);
				AppendDiamondVerts(Transform, Pos, 8.6f * S, Accent, 1.f);
			}
			else
			{
				AppendDiamondVerts(Transform, Pos, 10.5f * S, Ink, 0.92f);
				AppendDiamondVerts(Transform, Pos, 8.4f * S, FLinearColor(0.08f, 0.08f, 0.07f, 1.f), 0.96f);
			}
		}

		// Rotated player arrow at minimap center
		AppendRotatedPlayerArrow(Transform, Center, Snap.PlayerYawDegrees, 0.95f * S, FLinearColor(1.f, 0.93f, 0.71f, 1.f), Shadow);
	}

	void DrawMinimapOverlayText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudConfig& Cfg,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Shadow) const
	{
		if (Snap.TrackedQuests.IsEmpty()) { return; }
		const float S = M.Scale;
		const float R = Cfg.Sizes.MinimapRadius * S;
		const FVector2f Center(M.MinimapBlock.Left + R, M.MinimapBlock.Top + R);
		const float HalfWorldCm = FMath::Max(100.f, Snap.MinimapDiameterCm * 0.5f);
		const float MapRadiusPx = R - 1.5f * S;
		const float ObjectiveClampPx = FMath::Max(8.f * S, MapRadiusPx - 4.f * S);

		for (const FOutpostHudTrackedQuestSnapshot& Q : Snap.TrackedQuests)
		{
			if (!Q.bHasTarget || Q.TrackSlot <= 0) { continue; }
			FVector2f Norm = (Q.DisplayXYCm - Snap.PlayerWorldXYCm) / HalfWorldCm;
			const float LenSq = Norm.SizeSquared();
			const FVector2f Pos = (LenSq > 1.f)
				? (Center + (Norm / FMath::Sqrt(LenSq)) * ObjectiveClampPx)
				: (Center + Norm * MapRadiusPx);
			DrawTextAligned(
				Geom, OutDrawElements, LayerId,
				FString::FromInt(Q.TrackSlot), FontSmall, Pos, 0.5f, 0.5f,
				Q.bIsMain ? Shadow : Ink, 1.f);
		}
	}

	void DrawQuestDiamondGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		if (!Snap.TrackedQuests.IsEmpty())
		{
			const float RowStep = 58.f * S;
			const FOutpostVectorMesh* StairsMesh = IconMeshes.Find(TEXT("stairs"));
			for (int32 i = 0; i < Snap.TrackedQuests.Num(); ++i)
			{
				const FOutpostHudTrackedQuestSnapshot& Q = Snap.TrackedQuests[i];
				const FVector2f Center(M.SafeRight - 10.f * S, M.QuestBlock.Top + 11.f * S + i * RowStep);
				if (Q.bIsMain)
				{
					AppendDiamondVerts(Transform, Center, 11.f * S, Shadow, 0.55f);
					AppendDiamondVerts(Transform, Center, 9.f * S, Accent, 1.f);
				}
				else
				{
					AppendDiamondVerts(Transform, Center, 11.f * S, Ink, 0.85f);
					AppendDiamondVerts(Transform, Center, 8.8f * S, FLinearColor(0.08f, 0.08f, 0.07f, 1.f), 0.95f);
				}
				if (Q.bOnOtherLayer && StairsMesh)
				{
					const float StSize = 14.f * S;
					AppendVectorMesh(Transform, *StairsMesh, FVector2f(M.SafeRight - 17.f * S, M.QuestBlock.Top + 26.f * S + i * RowStep), StSize, StSize, Ink, 0.85f, Shadow);
				}
			}
			return;
		}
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
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		if (!Snap.TrackedQuests.IsEmpty())
		{
			const float RowStep = 58.f * S;
			const float MainRightX = M.SafeRight - 28.f * S;
			for (int32 i = 0; i < Snap.TrackedQuests.Num(); ++i)
			{
				const FOutpostHudTrackedQuestSnapshot& Q = Snap.TrackedQuests[i];
				const float RowTop = M.QuestBlock.Top + i * RowStep;
				const FVector2f Center(M.SafeRight - 10.f * S, RowTop + 11.f * S);
				if (Q.TrackSlot > 0)
				{
					DrawTextAligned(
						Geom, OutDrawElements, LayerId,
						FString::FromInt(Q.TrackSlot), FontSmall, Center, 0.5f, 0.5f,
						Q.bIsMain ? Shadow : Ink, 1.f);
				}
				DrawTextAligned(
					Geom, OutDrawElements, LayerId,
					Q.Title.ToString(), FontQuestMain,
					FVector2f(MainRightX, RowTop + 10.f * S), 1.f, 0.5f,
					Ink, Q.bIsMain ? 1.f : 0.90f);

				FString SubLine = OutpostHudLayout::FormatObjectiveStepText(
					Q.ActiveStep.ToString(), Q.ProgressCurrent, Q.ProgressRequired);
				if (Q.bHasTarget && Q.DistanceMeters >= 1.f)
				{
					SubLine = SubLine.IsEmpty()
						? FString::Printf(TEXT("%d m"), FMath::RoundToInt(Q.DistanceMeters))
						: FString::Printf(TEXT("%s  (%d m)"), *SubLine, FMath::RoundToInt(Q.DistanceMeters));
				}
				if (!SubLine.IsEmpty())
				{
					DrawTextAligned(
						Geom, OutDrawElements, LayerId,
						SubLine, FontQuestSub,
						FVector2f(M.SafeRight, RowTop + 34.f * S), 1.f, 0.5f,
						Q.bIsMain ? Accent : Ink, 0.88f);
				}
			}
			return;
		}

		const float MainRightX = M.SafeRight - 26.f * S;
		DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.QuestMain.ToString(), FontQuestMain, FVector2f(MainRightX, M.QuestBlock.Top + 10.f * S), 1.f, 0.5f, Ink, 1.f);

		FString SubLine = Snap.QuestSub.ToString();
		if (Snap.bHasObjective && Snap.ObjectiveDistanceMeters >= 1.f)
		{
			SubLine = FString::Printf(TEXT("%s  (%d m)"), *SubLine, FMath::RoundToInt(Snap.ObjectiveDistanceMeters));
		}
		DrawTextAligned(Geom, OutDrawElements, LayerId, SubLine, FontQuestSub, FVector2f(M.SafeRight, M.QuestBlock.Top + 38.f * S), 1.f, 0.5f, Ink, 0.85f);
	}

	void WrapSubtitleLines(const FString& Text, const FSlateFontInfo& Font, float MaxWidthPx, TArray<FString>& OutLines) const
	{
		OutLines.Reset();
		if (Text.IsEmpty())
		{
			return;
		}
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		FString Current;
		for (const FString& Word : Words)
		{
			const FString Candidate = Current.IsEmpty() ? Word : (Current + TEXT(" ") + Word);
			if (!Current.IsEmpty() && Measure->Measure(Candidate, Font).X > MaxWidthPx)
			{
				OutLines.Add(Current);
				Current = Word;
				if (OutLines.Num() >= 3)
				{
					break;
				}
			}
			else
			{
				Current = Candidate;
			}
		}
		if (!Current.IsEmpty() && OutLines.Num() < 3)
		{
			OutLines.Add(Current);
		}
	}

	void ComputeSubtitleLayout(
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		FOutpostHudRect& OutBoxRect,
		FString& OutSpeakerHeader,
		TArray<FString>& OutLines,
		float& OutLineHeight) const
	{
		const float S = M.Scale;
		const float SizeMul = (Snap.SubtitleSizeMode <= 0) ? 0.85f : (Snap.SubtitleSizeMode >= 2 ? 1.28f : 1.0f);
		const FSlateFontInfo& SubFont = GetSubtitleFont(Snap.SubtitleSizeMode);
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
		OutSpeakerHeader = OutpostHudLayout::FormatSubtitleSpeakerHeader(Snap.SubtitleSpeaker, Snap.bSubtitleRadio, bGerman);

		const float MaxTextW = FMath::Clamp(ViewSize.X - 240.f * S, 360.f * S, 960.f * S);
		WrapSubtitleLines(Snap.SubtitleText, SubFont, MaxTextW, OutLines);

		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		OutLineHeight = FMath::Max(20.f * S * SizeMul, static_cast<float>(Measure->GetMaxCharacterHeight(SubFont)) + 6.f * S);

		float ContentW = OutSpeakerHeader.IsEmpty() ? 0.f : static_cast<float>(Measure->Measure(OutSpeakerHeader, FontKey).X);
		for (const FString& Line : OutLines)
		{
			ContentW = FMath::Max(ContentW, static_cast<float>(Measure->Measure(Line, SubFont).X));
		}

		const float PadX = 22.f * S;
		const float PadY = 10.f * S;
		const float HeaderH = OutSpeakerHeader.IsEmpty() ? 0.f : (22.f * S);
		const float BoxW = FMath::Clamp(ContentW + 2.f * PadX, 220.f * S, MaxTextW + 2.f * PadX);
		const float BoxH = PadY * 2.f + HeaderH + FMath::Max(1, OutLines.Num()) * OutLineHeight;
		const float BottomY = M.SkillsBlock.Top - 22.f * S;
		OutBoxRect = { (ViewSize.X - BoxW) * 0.5f, BottomY - BoxH, BoxW, BoxH };
	}

	void DrawSubtitleGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Accent,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		FOutpostHudRect Box;
		FString Header;
		TArray<FString> Lines;
		float LineH = 0.f;
		ComputeSubtitleLayout(ViewSize, M, Snap, Box, Header, Lines, LineH);

		AppendRectVerts(Transform, Box.Left, Box.Top, Box.Width, Box.Height, Shadow, Snap.bStrongTextOutlines ? 0.86f : 0.68f);
		if (Snap.bSubtitleRadio)
		{
			AppendRectVerts(Transform, Box.Left, Box.Top, 3.5f * S, Box.Height, Accent, 0.95f);
		}
		else
		{
			AppendRectVerts(Transform, Box.Left, Box.Top, Box.Width, 1.2f * S, Accent, 0.35f);
		}
	}

	void DrawSubtitleText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent) const
	{
		const float S = M.Scale;
		const FSlateFontInfo& SubFont = GetSubtitleFont(Snap.SubtitleSizeMode);
		FOutpostHudRect Box;
		FString Header;
		TArray<FString> Lines;
		float LineH = 0.f;
		ComputeSubtitleLayout(ViewSize, M, Snap, Box, Header, Lines, LineH);

		float CurY = Box.Top + 10.f * S;
		const float CenterX = Box.Left + Box.Width * 0.5f;
		if (!Header.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId, Header, FontKey, FVector2f(CenterX, CurY + 9.f * S), 0.5f, 0.5f, Accent, 1.f);
			CurY += 22.f * S;
		}
		for (const FString& Line : Lines)
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId, Line, SubFont, FVector2f(CenterX, CurY + LineH * 0.5f), 0.5f, 0.5f, Ink, 0.98f);
			CurY += LineH;
		}
	}

#if !UE_BUILD_SHIPPING
	void DrawPerfOverlayGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FLinearColor& Shadow,
		const FLinearColor& Accent) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		const float Y = M.SafeTop;
		const float W = 490.f * S;
		const float H = 104.f * S;
		AppendRectVerts(Transform, X, Y, W, H, Shadow, 0.78f);
		AppendRectVerts(Transform, X, Y, 3.f * S, H, Accent, 0.9f);
	}

	void DrawPerfOverlayText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent) const
	{
		const float S = M.Scale;
		const FOutpostPerfSummary& P = Snap.PerfSummary;
		const float X = M.SafeLeft + 12.f * S;
		float Y = M.SafeTop + 8.f * S;
		const float StepY = 23.f * S;

		const FString Line1 = FString::Printf(TEXT("TIER %d (%s)  TSR %d%%%s  |  %s  [%s]"),
			P.QualityTier, *P.TierName, P.ScreenPercentage, P.bAutoScaleActive ? TEXT(" AUTO") : TEXT(""), *P.LocationKey, *P.RhiName);
		const FString Line2 = FString::Printf(TEXT("Frame: %.2f ms (%.0f FPS)  |  Worst 1%%: %.2f ms (%.0f FPS)"),
			P.AvgFrameMs, P.AvgFps, P.P99FrameMs, P.OnePercentLowFps);
		const FString Line3 = FString::Printf(TEXT("Game: %.2f ms (%.0f%%)  Draw: %.2f ms (%.0f%%)  GPU: %.2f ms (%.0f%%)"),
			P.AvgGameMs, P.GameSharePct, P.AvgRenderMs, P.RenderSharePct, P.AvgGpuMs, P.GpuSharePct);
		const FString Line4 = FString::Printf(TEXT("RAM: %lld MB  |  VRAM: %lld / %lld MB  |  Enemies: %d"),
			P.ProcessMemoryMB, P.VramUsedMB, P.VramBudgetMB, P.EnemyCount);

		DrawTextAligned(Geom, OutDrawElements, LayerId, Line1, FontSmall, FVector2f(X, Y), 0.f, 0.f, Accent, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Line2, FontSmall, FVector2f(X, Y + StepY), 0.f, 0.f, Ink, 0.98f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Line3, FontSmall, FVector2f(X, Y + StepY * 2.f), 0.f, 0.f, Ink, 0.92f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Line4, FontSmall, FVector2f(X, Y + StepY * 3.f), 0.f, 0.f, Ink, 0.92f);
	}
#endif

	void ComputeInteractPromptLayout(
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		FOutpostHudRect& OutOuterRect,
		FOutpostHudRect& OutKeyRect,
		float& OutTextX) const
	{
		const float S = M.Scale;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FString KeyTxt = Snap.InteractKeyLabel.IsEmpty() ? TEXT("E") : Snap.InteractKeyLabel;
		const float KeyTextW = static_cast<float>(Measure->Measure(KeyTxt, FontKey).X);
		const float ActionTextW = static_cast<float>(Measure->Measure(Snap.InteractActionText, FontQuestMain).X);

		const float KeyBoxW = FMath::Max(32.f * S, KeyTextW + 18.f * S);
		const float KeyBoxH = 30.f * S;
		const float Gap = 14.f * S;
		const float PadX = 16.f * S;
		const float PadY = 8.f * S;
		const float TotalW = PadX * 2.f + KeyBoxW + Gap + ActionTextW;
		const float TotalH = KeyBoxH + PadY * 2.f;

		const float Left = (ViewSize.X - TotalW) * 0.5f;
		const float Top = FMath::Clamp(ViewSize.Y * 0.635f, ViewSize.Y * 0.56f, M.SkillsBlock.Top - 110.f * S);

		OutOuterRect = { Left, Top, TotalW, TotalH };
		OutKeyRect = { Left + PadX, Top + PadY, KeyBoxW, KeyBoxH };
		OutTextX = OutKeyRect.Right() + Gap;
	}

	void DrawInteractPromptGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		FOutpostHudRect Outer, KeyRect;
		float TextX = 0.f;
		ComputeInteractPromptLayout(ViewSize, M, Snap, Outer, KeyRect, TextX);

		AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, Outer.Height, Shadow, 0.72f);
		AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, 1.5f * S, Ink, 0.25f);
		AppendRectVerts(Transform, Outer.Left, Outer.Bottom() - 1.5f * S, Outer.Width, 1.5f * S, Ink, 0.25f);

		// Highlighted keycap badge (reflects live rebound key from UOutpostSettings)
		AppendRectVerts(Transform, KeyRect.Left - 1.5f * S, KeyRect.Top - 1.5f * S, KeyRect.Width + 3.f * S, KeyRect.Height + 3.f * S, Accent, 0.92f);
		AppendRectVerts(Transform, KeyRect.Left, KeyRect.Top, KeyRect.Width, KeyRect.Height, FLinearColor(0.08f, 0.075f, 0.068f, 1.f), 0.96f);
	}

	void DrawInteractPromptText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent) const
	{
		FOutpostHudRect Outer, KeyRect;
		float TextX = 0.f;
		ComputeInteractPromptLayout(ViewSize, M, Snap, Outer, KeyRect, TextX);

		const FString KeyTxt = Snap.InteractKeyLabel.IsEmpty() ? TEXT("E") : Snap.InteractKeyLabel;
		const float MidY = Outer.Top + Outer.Height * 0.5f;
		DrawTextAligned(Geom, OutDrawElements, LayerId, KeyTxt, FontKey, FVector2f(KeyRect.Left + KeyRect.Width * 0.5f, MidY), 0.5f, 0.5f, Accent, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.InteractActionText, FontQuestMain, FVector2f(TextX, MidY), 0.f, 0.5f, Ink, 1.f);
	}

	void ComputeOnboardingHintLayout(
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		FOutpostHudRect& OutOuter,
		FOutpostHudRect& OutKeyRect,
		float& OutTextX) const
	{
		const float S = M.Scale;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FString KeyTxt = Snap.OnboardingKeyLabel;
		const float KeyTextW = static_cast<float>(Measure->Measure(KeyTxt, FontKey).X);
		const float ActTextW = static_cast<float>(Measure->Measure(Snap.OnboardingActionText, FontSmall).X);

		const float PadX = 12.f * S;
		const float KeyBoxW = FMath::Max(34.f * S, KeyTextW + 16.f * S);
		const float KeyBoxH = 26.f * S;
		const float Gap = 10.f * S;
		const float TotalW = FMath::Min(ViewSize.X - 64.f * S, PadX + KeyBoxW + Gap + ActTextW + PadX);
		const float TotalH = 38.f * S;

		const float Left = (ViewSize.X - TotalW) * 0.5f;
		// Anchored cleanly below the center clear zone and above the bottom HUD skills/health bar (never overlaps InteractPrompt)
		const float Top = Snap.bHasInteractPrompt
			? (M.BaseLineY - 156.f * S)
			: (M.BaseLineY - 116.f * S);
		OutOuter = { Left, Top, TotalW, TotalH };
		OutKeyRect = { Left + PadX, Top + (TotalH - KeyBoxH) * 0.5f, KeyBoxW, KeyBoxH };
		OutTextX = OutKeyRect.Right() + Gap;
	}

	void DrawOnboardingHintGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float A = FMath::Clamp(Snap.OnboardingAlpha, 0.f, 1.f);
		FOutpostHudRect Outer, KeyRect;
		float TextX = 0.f;
		ComputeOnboardingHintLayout(ViewSize, M, Snap, Outer, KeyRect, TextX);

		AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, Outer.Height, Shadow, 0.78f * A);
		AppendRectVerts(Transform, Outer.Left, Outer.Top, 3.5f * S, Outer.Height, Accent, 0.95f * A);
		AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, 1.f * S, Ink, 0.20f * A);
		AppendRectVerts(Transform, Outer.Left, Outer.Bottom() - 1.f * S, Outer.Width, 1.f * S, Ink, 0.20f * A);
		AppendRectVerts(Transform, KeyRect.Left, KeyRect.Top, KeyRect.Width, KeyRect.Height, FLinearColor(0.11f, 0.10f, 0.088f, 1.f), 0.96f * A);
		AppendRectVerts(Transform, KeyRect.Left, KeyRect.Bottom() - 1.5f * S, KeyRect.Width, 1.5f * S, Accent, 0.90f * A);
	}

	void DrawOnboardingHintText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent) const
	{
		const float A = FMath::Clamp(Snap.OnboardingAlpha, 0.f, 1.f);
		FOutpostHudRect Outer, KeyRect;
		float TextX = 0.f;
		ComputeOnboardingHintLayout(ViewSize, M, Snap, Outer, KeyRect, TextX);
		const float MidY = Outer.Top + Outer.Height * 0.5f;
		DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.OnboardingKeyLabel, FontKey,
			FVector2f(KeyRect.Left + KeyRect.Width * 0.5f, MidY), 0.5f, 0.5f, Accent, A);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.OnboardingActionText, FontSmall,
			FVector2f(TextX, MidY), 0.f, 0.5f, Ink, A);
	}

	void DrawBossAndWaveGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		float CursorY = M.SafeTop + 6.f * S;
		const float Cx = ViewSize.X * 0.5f;

		if (Snap.bHasBoss)
		{
			const float BarW = FMath::Min(540.f * S, FMath::Max(260.f * S, ViewSize.X - 420.f * S));
			const float BarX = Cx - BarW * 0.5f;
			const float HeaderH = 26.f * S;
			const float TrackH = 12.f * S;
			const float TotalH = HeaderH + TrackH + 10.f * S;
			const float Frac = FMath::Clamp(Snap.BossHealth / FMath::Max(1.f, Snap.BossMaxHealth), 0.f, 1.f);

			// Clean boss frame above center clear zone
			AppendRectVerts(Transform, BarX - 12.f * S, CursorY, BarW + 24.f * S, TotalH, Shadow, 0.72f);
			AppendRectVerts(Transform, BarX - 12.f * S, CursorY, BarW + 24.f * S, 1.5f * S, Accent, 0.75f);
			AppendRectVerts(Transform, BarX, CursorY + HeaderH + 2.f * S, BarW, TrackH, FLinearColor(0.10f, 0.09f, 0.085f, 0.94f), 1.f);
			AppendRectVerts(Transform, BarX, CursorY + HeaderH + 2.f * S, BarW * Frac, TrackH, Danger, 0.96f);
			AppendRectVerts(Transform, BarX, CursorY + HeaderH + 2.f * S, BarW, 1.2f * S, Ink, 0.35f);
			AppendRectVerts(Transform, BarX, CursorY + HeaderH + 2.f * S + TrackH - 1.2f * S, BarW, 1.2f * S, Ink, 0.35f);
			CursorY += TotalH + 8.f * S;

			// Bright parchment paper announcement card for telegraphed boss attacks (interface/entscheidungen.md)
			if (Snap.bBossHasAnnouncement && !Snap.BossAnnouncementTitle.IsEmpty())
			{
				const float CardW = FMath::Min(440.f * S, BarW);
				const float CardH = 44.f * S;
				const float CardX = Cx - CardW * 0.5f;
				const FLinearColor PaperBg(0.953f, 0.914f, 0.827f, 0.96f);
				AppendRectVerts(Transform, CardX, CursorY, CardW, CardH, PaperBg, 1.f);
				AppendRectVerts(Transform, CardX, CursorY, 5.f * S, CardH, Danger, 1.f);
				AppendRectVerts(Transform, CardX + CardW - 5.f * S, CursorY, 5.f * S, CardH, Danger, 1.f);
				AppendRectVerts(Transform, CardX, CursorY, CardW, 1.5f * S, Shadow, 0.55f);
				AppendRectVerts(Transform, CardX, CursorY + CardH - 1.5f * S, CardW, 1.5f * S, Shadow, 0.55f);
				CursorY += CardH + 8.f * S;
			}
		}

		if (Snap.bHasWaveBanner && !Snap.WaveBannerText.IsEmpty())
		{
			const float PillW = FMath::Min(380.f * S, ViewSize.X - 360.f * S);
			const float PillH = Snap.WaveSubText.IsEmpty() ? (32.f * S) : (48.f * S);
			const float PillX = Cx - PillW * 0.5f;
			const FLinearColor Stripe = Snap.bWaveFailed ? Danger : (Snap.bWaveWarning ? Accent : Ink);
			AppendRectVerts(Transform, PillX, CursorY, PillW, PillH, Shadow, 0.72f);
			AppendRectVerts(Transform, PillX, CursorY, PillW, 2.f * S, Stripe, 0.92f);
			AppendRectVerts(Transform, PillX, CursorY + PillH - 1.5f * S, PillW, 1.5f * S, Ink, 0.22f);
		}
	}

	void DrawBossAndWaveText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		float CursorY = M.SafeTop + 6.f * S;
		const float Cx = ViewSize.X * 0.5f;

		if (Snap.bHasBoss)
		{
			const float BarW = FMath::Min(540.f * S, FMath::Max(260.f * S, ViewSize.X - 420.f * S));
			const float BarX = Cx - BarW * 0.5f;
			const float HeaderH = 26.f * S;
			const float TrackH = 12.f * S;
			const float TotalH = HeaderH + TrackH + 10.f * S;

			DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.BossName, FontQuestMain,
				FVector2f(BarX, CursorY + 4.f * S), 0.f, 0.f, Ink, 1.f);

			const FString PhaseTxt = FString::Printf(TEXT("PHASE %d"), FMath::Max(1, Snap.BossPhase));
			const int32 Pct = FMath::Clamp(FMath::RoundToInt((Snap.BossHealth / FMath::Max(1.f, Snap.BossMaxHealth)) * 100.f), 0, 100);
			const FString RightTxt = FString::Printf(TEXT("%s  ·  %d%%"), *PhaseTxt, Pct);
			DrawTextAligned(Geom, OutDrawElements, LayerId, RightTxt, FontSmall,
				FVector2f(BarX + BarW, CursorY + 6.f * S), 1.f, 0.f, Accent, 1.f);
			CursorY += TotalH + 8.f * S;

			if (Snap.bBossHasAnnouncement && !Snap.BossAnnouncementTitle.IsEmpty())
			{
				const float CardH = 44.f * S;
				const FLinearColor DarkInk(0.085f, 0.072f, 0.060f, 1.f);
				const FLinearColor CrimsonInk(0.58f, 0.11f, 0.08f, 1.f);
				DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.BossAnnouncementTitle, FontQuestMain,
					FVector2f(Cx, CursorY + 5.f * S), 0.5f, 0.f, CrimsonInk, 1.f);
				if (!Snap.BossAnnouncementDetail.IsEmpty())
				{
					DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.BossAnnouncementDetail, FontSmall,
						FVector2f(Cx, CursorY + 25.f * S), 0.5f, 0.f, DarkInk, 1.f);
				}
				CursorY += CardH + 8.f * S;
			}
		}

		if (Snap.bHasWaveBanner && !Snap.WaveBannerText.IsEmpty())
		{
			const FLinearColor MainCol = Snap.bWaveFailed ? Danger : (Snap.bWaveWarning ? Accent : Ink);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.WaveBannerText, FontQuestMain,
				FVector2f(Cx, CursorY + 6.f * S), 0.5f, 0.f, MainCol, 1.f);
			if (!Snap.WaveSubText.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId, Snap.WaveSubText, FontSmall,
					FVector2f(Cx, CursorY + 27.f * S), 0.5f, 0.f, Danger, 1.f);
			}
		}
	}

	static FString FormatAudioDirectionArrow(bool bHasDir, float RelAngleDeg)
	{
		if (!bHasDir) { return TEXT("•"); }
		const float A = FMath::UnwindDegrees(RelAngleDeg);
		if (A >= -45.f && A <= 45.f) { return TEXT("^"); }
		if (A > 45.f && A < 135.f) { return TEXT(">"); }
		if (A < -45.f && A > -135.f) { return TEXT("<"); }
		return TEXT("v");
	}

	void ComputePartyInvitePromptLayout(
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		bool bGerman,
		FOutpostHudRect& OutOuterRect,
		FOutpostHudRect& OutKeyRect,
		float& OutTextX,
		FString& OutActionText) const
	{
		const float S = M.Scale;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FString KeyTxt = Snap.PartyInviteKeyLabel.IsEmpty() ? TEXT("P") : Snap.PartyInviteKeyLabel;
		const FString TargetName = Snap.PartyInviteTargetName.IsEmpty() ? TEXT("Spare") : Snap.PartyInviteTargetName;
		OutActionText = bGerman
			? FString::Printf(TEXT("%s in Gruppe einladen"), *TargetName)
			: FString::Printf(TEXT("Invite %s to party"), *TargetName);
		const float KeyTextW = static_cast<float>(Measure->Measure(KeyTxt, FontKey).X);
		const float ActionTextW = static_cast<float>(Measure->Measure(OutActionText, FontQuestMain).X);

		const float KeyBoxW = FMath::Max(32.f * S, KeyTextW + 18.f * S);
		const float KeyBoxH = 30.f * S;
		const float Gap = 14.f * S;
		const float PadX = 16.f * S;
		const float PadY = 8.f * S;
		const float TotalW = PadX * 2.f + KeyBoxW + Gap + ActionTextW;
		const float TotalH = KeyBoxH + PadY * 2.f;

		const float Left = (ViewSize.X - TotalW) * 0.5f;
		const float BaseTop = FMath::Clamp(ViewSize.Y * 0.635f, ViewSize.Y * 0.56f, M.SkillsBlock.Top - 110.f * S);
		const float Top = Snap.bHasInteractPrompt ? (BaseTop + TotalH + 8.f * S) : BaseTop;

		OutOuterRect = { Left, Top, TotalW, TotalH };
		OutKeyRect = { Left + PadX, Top + PadY, KeyBoxW, KeyBoxH };
		OutTextX = OutKeyRect.Right() + Gap;
	}

	void DrawPartyGeometry(
		const FSlateRenderTransform& Transform,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		float Y = M.SafeTop;
		const float BarW = 210.f * S;
		const float BarH = 5.f * S;
		const float RowStep = 38.f * S;

		if (!Snap.PartyMembers.IsEmpty())
		{
			Y += 20.f * S;
			for (const FOutpostHudPartyMemberSnapshot& Member : Snap.PartyMembers)
			{
				const float Alpha = Member.bConnected ? 1.f : 0.42f;
				const float BarY = Y + 18.f * S;
				const float Pct = Member.bConnected
					? FMath::Clamp(Member.Health / FMath::Max(1.f, Member.MaxHealth), 0.f, 1.f)
					: 0.f;
				const bool bCrit = !Member.bAlive || Member.bDowned || Pct <= 0.30f;
				const FLinearColor FillCol = bCrit ? Danger : Ink;

				if (Member.bIsLeader)
				{
					AppendDiamondVerts(Transform, FVector2f(X + 5.f * S, Y + 7.f * S), 4.5f * S, Accent, Alpha);
				}
				AppendRectVerts(Transform, X, BarY, BarW, BarH, Shadow, 0.55f * Alpha);
				if (Pct > 0.001f)
				{
					AppendRectVerts(Transform, X, BarY, BarW * Pct, BarH, FillCol, 0.95f * Alpha);
				}
				Y += RowStep;
			}
			Y += 8.f * S;
		}

		if (Snap.bHasPendingPartyInvite)
		{
			const float BoxW = 340.f * S;
			const float BoxH = 54.f * S;
			AppendRectVerts(Transform, X, Y, BoxW, BoxH, Shadow, 0.78f);
			AppendRectVerts(Transform, X, Y, 3.5f * S, BoxH, Accent, 1.f);
		}

		if (Snap.bHasPartyInvitePrompt)
		{
			const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
			FOutpostHudRect Outer, KeyRect;
			float TextX = 0.f;
			FString ActionText;
			ComputePartyInvitePromptLayout(ViewSize, M, Snap, bGerman, Outer, KeyRect, TextX, ActionText);

			AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, Outer.Height, Shadow, 0.72f);
			AppendRectVerts(Transform, Outer.Left, Outer.Top, Outer.Width, 1.5f * S, Ink, 0.25f);
			AppendRectVerts(Transform, Outer.Left, Outer.Bottom() - 1.5f * S, Outer.Width, 1.5f * S, Ink, 0.25f);
			AppendRectVerts(Transform, KeyRect.Left - 1.5f * S, KeyRect.Top - 1.5f * S, KeyRect.Width + 3.f * S, KeyRect.Height + 3.f * S, Accent, 0.92f);
			AppendRectVerts(Transform, KeyRect.Left, KeyRect.Top, KeyRect.Width, KeyRect.Height, FLinearColor(0.08f, 0.075f, 0.068f, 1.f), 0.96f);
		}
	}

	void DrawPartyText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		const float X = M.SafeLeft;
		float Y = M.SafeTop;
		const float BarW = 210.f * S;
		const float RowStep = 38.f * S;
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));

		if (!Snap.PartyMembers.IsEmpty())
		{
			const FString Header = FString::Printf(
				TEXT("%s · %d/%d"),
				bGerman ? TEXT("GRUPPE") : TEXT("PARTY"),
				Snap.PartyMembers.Num() + 1,
				OutpostQuestRules::MaxPartySize);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Header, FontSmall, FVector2f(X, Y + 8.f * S), 0.f, 0.5f, Ink, 0.65f);
			Y += 20.f * S;

			for (const FOutpostHudPartyMemberSnapshot& Member : Snap.PartyMembers)
			{
				const float Alpha = Member.bConnected ? 0.95f : 0.45f;
				const float NameX = Member.bIsLeader ? (X + 14.f * S) : X;
				const float Pct = Member.bConnected
					? FMath::Clamp(Member.Health / FMath::Max(1.f, Member.MaxHealth), 0.f, 1.f)
					: 0.f;
				const bool bCrit = !Member.bAlive || Member.bDowned || Pct <= 0.30f;

				DrawTextAligned(Geom, OutDrawElements, LayerId, Member.DisplayName, FontSmall, FVector2f(NameX, Y + 7.f * S), 0.f, 0.5f, Ink, Alpha);

				FString StatusStr;
				if (!Member.bConnected)
				{
					StatusStr = bGerman ? TEXT("GETRENNT") : TEXT("OFFLINE");
				}
				else if (Member.bDowned || !Member.bAlive)
				{
					StatusStr = bGerman ? TEXT("AM BODEN") : TEXT("DOWNED");
				}
				else
				{
					StatusStr = FString::Printf(TEXT("%d"), FMath::Max(0, FMath::RoundToInt(Member.Health)));
				}
				DrawTextAligned(Geom, OutDrawElements, LayerId, StatusStr, FontKey, FVector2f(X + BarW, Y + 7.f * S), 1.f, 0.5f, bCrit ? Danger : Ink, Alpha);
				Y += RowStep;
			}
			Y += 8.f * S;
		}

		if (Snap.bHasPendingPartyInvite)
		{
			const int32 Secs = FMath::Max(1, FMath::CeilToInt(Snap.PendingInviteRemainingSeconds));
			const FString FromName = Snap.PendingInviteFromName.IsEmpty() ? TEXT("Spare") : Snap.PendingInviteFromName;
			const FString AcceptKey = Snap.PartyAcceptKeyLabel.IsEmpty() ? TEXT("J") : Snap.PartyAcceptKeyLabel;
			const FString DeclineKey = Snap.PartyDeclineKeyLabel.IsEmpty() ? TEXT("K") : Snap.PartyDeclineKeyLabel;
			const FString Line1 = bGerman
				? FString::Printf(TEXT("%s lädt dich ein (%ds)"), *FromName, Secs)
				: FString::Printf(TEXT("%s invites you (%ds)"), *FromName, Secs);
			const FString Line2 = bGerman
				? FString::Printf(TEXT("[%s] Annehmen   [%s] Ablehnen"), *AcceptKey, *DeclineKey)
				: FString::Printf(TEXT("[%s] Accept   [%s] Decline"), *AcceptKey, *DeclineKey);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Line1, FontSmall, FVector2f(X + 12.f * S, Y + 16.f * S), 0.f, 0.5f, Ink, 0.96f);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Line2, FontKey, FVector2f(X + 12.f * S, Y + 38.f * S), 0.f, 0.5f, Accent, 0.95f);
		}

		if (Snap.bHasPartyInvitePrompt)
		{
			FOutpostHudRect Outer, KeyRect;
			float TextX = 0.f;
			FString ActionText;
			ComputePartyInvitePromptLayout(ViewSize, M, Snap, bGerman, Outer, KeyRect, TextX, ActionText);

			const FString KeyTxt = Snap.PartyInviteKeyLabel.IsEmpty() ? TEXT("P") : Snap.PartyInviteKeyLabel;
			const float MidY = Outer.Top + Outer.Height * 0.5f;
			DrawTextAligned(Geom, OutDrawElements, LayerId, KeyTxt, FontKey, FVector2f(KeyRect.Left + KeyRect.Width * 0.5f, MidY), 0.5f, 0.5f, Accent, 1.f);
			DrawTextAligned(Geom, OutDrawElements, LayerId, ActionText, FontQuestMain, FVector2f(TextX, MidY), 0.f, 0.5f, Ink, 1.f);
		}
	}

	void DrawVisualAudioCuesGeometry(
		const FSlateRenderTransform& Transform,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow) const
	{
		const float S = M.Scale;
		const float RowH = 26.f * S;
		const float RowGap = 5.f * S;
		const float RowW = 248.f * S;
		const float BaseY = M.BaseLineY - 96.f * S;
		const int32 Count = FMath::Min(Snap.VisualAudioCues.Num(), 5);
		for (int32 i = 0; i < Count; ++i)
		{
			const FOutpostAudioVisualCue& Cue = Snap.VisualAudioCues[i];
			const float Alpha = Cue.GetAlpha();
			if (Alpha <= 0.01f) { continue; }
			const float Y = BaseY - (i + 1) * (RowH + RowGap);
			const FLinearColor Band = (Cue.Kind == EOutpostVisualCueKind::Danger)
				? Danger
				: (Cue.Kind == EOutpostVisualCueKind::World ? Accent : Ink);
			AppendRectVerts(Transform, M.SafeLeft, Y, RowW, RowH, Shadow, 0.62f * Alpha);
			AppendRectVerts(Transform, M.SafeLeft, Y, 3.5f * S, RowH, Band, 0.95f * Alpha);
		}
	}

	void DrawVisualAudioCuesText(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger) const
	{
		const float S = M.Scale;
		const float RowH = 26.f * S;
		const float RowGap = 5.f * S;
		const float BaseY = M.BaseLineY - 96.f * S;
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
		const int32 Count = FMath::Min(Snap.VisualAudioCues.Num(), 5);
		for (int32 i = 0; i < Count; ++i)
		{
			const FOutpostAudioVisualCue& Cue = Snap.VisualAudioCues[i];
			const float Alpha = Cue.GetAlpha();
			if (Alpha <= 0.01f) { continue; }
			const float Y = BaseY - (i + 1) * (RowH + RowGap) + RowH * 0.5f;
			const FLinearColor Band = (Cue.Kind == EOutpostVisualCueKind::Danger)
				? Danger
				: (Cue.Kind == EOutpostVisualCueKind::World ? Accent : Ink);
			const FString Arrow = FormatAudioDirectionArrow(Cue.bHasDirection, Cue.RelativeAngleDegrees);
			const FString Label = (bGerman && !Cue.LabelDe.IsEmpty()) ? Cue.LabelDe : Cue.LabelEn;
			DrawTextAligned(Geom, OutDrawElements, LayerId, Arrow, FontKey, FVector2f(M.SafeLeft + 16.f * S, Y), 0.5f, 0.5f, Band, Alpha);
			DrawTextAligned(Geom, OutDrawElements, LayerId, Label, FontSmall, FVector2f(M.SafeLeft + 30.f * S, Y), 0.f, 0.5f, Ink, 0.95f * Alpha);
		}
	}

	int32 PaintEndingOverlay(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const FSlateRenderTransform& Transform = Geom.GetAccumulatedRenderTransform();
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		const float CardW = FMath::Min(720.f * S, ViewSize.X - 64.f);
		const float CardH = 380.f * S;
		const float CX = (ViewSize.X - CardW) * 0.5f;
		const float CY = (ViewSize.Y - CardH) * 0.5f;

		const float BtnW = 240.f * S;
		const float BtnH = 48.f * S;
		const float BtnGap = 24.f * S;
		const float BtnX = CX + (CardW - (BtnW * 2.f + BtnGap)) * 0.5f;
		const float BtnY = CY + CardH - BtnH - 54.f * S;
		CachedEndContinueRect = { BtnX, BtnY, BtnW, BtnH };
		CachedEndMenuRect = { BtnX + BtnW + BtnGap, BtnY, BtnW, BtnH };

		const FLinearColor Border(0.435f, 0.400f, 0.345f, 1.f);
		const FLinearColor CardBg(0.055f, 0.051f, 0.047f, 0.97f);
		const FLinearColor BtnSelBg(0.26f, 0.20f, 0.10f, 1.f);
		const FLinearColor BtnBg(0.10f, 0.095f, 0.088f, 1.f);

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(Transform, 0.f, 0.f, ViewSize.X, ViewSize.Y, Shadow, 0.84f);
		AppendRectVerts(Transform, CX - 2.f * S, CY - 2.f * S, CardW + 4.f * S, CardH + 4.f * S, Accent, 0.95f);
		AppendRectVerts(Transform, CX, CY, CardW, CardH, CardBg, 1.f);

		const bool bSelContinue = Snap.EndingSelectedButton != 1;
		AppendRectVerts(Transform, CachedEndContinueRect.Left - 2.f * S, CachedEndContinueRect.Top - 2.f * S, BtnW + 4.f * S, BtnH + 4.f * S, bSelContinue ? Accent : Border, 1.f);
		AppendRectVerts(Transform, CachedEndContinueRect.Left, CachedEndContinueRect.Top, BtnW, BtnH, bSelContinue ? BtnSelBg : BtnBg, 1.f);

		AppendRectVerts(Transform, CachedEndMenuRect.Left - 2.f * S, CachedEndMenuRect.Top - 2.f * S, BtnW + 4.f * S, BtnH + 4.f * S, !bSelContinue ? Accent : Border, 1.f);
		AppendRectVerts(Transform, CachedEndMenuRect.Left, CachedEndMenuRect.Top, BtnW, BtnH, !bSelContinue ? BtnSelBg : BtnBg, 1.f);

		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		const FString Title = Snap.EndingTitle.IsEmpty()
			? OutpostHudLayout::GetLocalizedText(TEXT("EndTitleFallback"), TEXT("Down Comes Heaven")).ToString()
			: Snap.EndingTitle;
		const FString SubLine = OutpostHudLayout::GetLocalizedText(TEXT("EndSubtitle"), TEXT("End of chapter one — Post Relief stands.")).ToString();
		const FString TimeLine = FText::Format(
			OutpostHudLayout::GetLocalizedText(TEXT("EndPlaytime"), TEXT("Play time: {0}")),
			FText::FromString(Snap.EndingPlaytime)).ToString();
		const FString QuestsLine = FText::Format(
			OutpostHudLayout::GetLocalizedText(TEXT("EndCompletedQuests"), TEXT("Completed quests: {0}")),
			FText::AsNumber(Snap.EndingCompletedQuests)).ToString();
		const FString SideQuestsLine = Snap.EndingTotalSideQuests > 0
			? FString::Printf(TEXT("%s: %d/%d"),
				*OutpostHudLayout::GetLocalizedText(TEXT("EndCompletedSideQuests"), TEXT("Side quests")).ToString(),
				Snap.EndingCompletedSideQuests,
				Snap.EndingTotalSideQuests)
			: FString();
		const FString HintLine = OutpostHudLayout::GetLocalizedText(TEXT("EndHint"), TEXT("Enter / A: Confirm   Esc / B: Continue playing")).ToString();

		const float MidX = CX + CardW * 0.5f;
		DrawTextAligned(Geom, OutDrawElements, LayerId, Title, FontHealthLow, FVector2f(MidX, CY + 62.f * S), 0.5f, 0.5f, Accent, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, SubLine, FontQuestMain, FVector2f(MidX, CY + 122.f * S), 0.5f, 0.5f, Ink, 0.96f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TimeLine, FontQuestSub, FVector2f(MidX, CY + 174.f * S), 0.5f, 0.5f, Ink, 0.90f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, QuestsLine, FontQuestSub, FVector2f(MidX, CY + 210.f * S), 0.5f, 0.5f, Ink, 0.90f);
		if (!SideQuestsLine.IsEmpty())
		{
			DrawTextAligned(Geom, OutDrawElements, LayerId, SideQuestsLine, FontQuestSub, FVector2f(MidX, CY + 240.f * S), 0.5f, 0.5f, Ink, 0.85f);
		}

		DrawTextAligned(Geom, OutDrawElements, LayerId,
			OutpostHudLayout::GetLocalizedText(TEXT("EndContinue"), TEXT("Continue playing")).ToString(),
			FontQuestMain, FVector2f(CachedEndContinueRect.Left + BtnW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, bSelContinue ? Accent : Ink, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId,
			OutpostHudLayout::GetLocalizedText(TEXT("EndMainMenu"), TEXT("Main menu")).ToString(),
			FontQuestMain, FVector2f(CachedEndMenuRect.Left + BtnW * 0.5f, BtnY + BtnH * 0.5f), 0.5f, 0.5f, !bSelContinue ? Accent : Ink, 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, HintLine, FontSmall, FVector2f(MidX, CY + CardH - 22.f * S), 0.5f, 0.5f, Ink, 0.72f);

		return LayerId + 1;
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
			TEXT("WASD move  Shift sprint  Space jump  Ctrl crouch  Y/Z prone  Alt/Thumb dodge  LMB fire  RMB aim  R reload  Q/X weapon  M map")).ToString();
		const FString Ctrl2 = OutpostHudLayout::GetLocalizedText(
			TEXT("DebugControls2"),
			TEXT("PgUp/PgDn mouse speed  F1 V-Sync  F2 Blur  F3 Hit FX  F10 Quit")).ToString();

		DrawTextAligned(Geom, OutDrawElements, LayerId, Stats + TEXT("   |   ") + KillsLine, FontSmall, FVector2f(X, Y), 0.f, 0.f, Ink, 0.92f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Ctrl1, FontSmall, FVector2f(X, Y + 22.f * S), 0.f, 0.f, Ink, 0.80f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, Ctrl2, FontSmall, FVector2f(X, Y + 42.f * S), 0.f, 0.f, Ink, 0.80f);
	}

	void AppendContourMesh(
		const FSlateRenderTransform& Transform,
		const FOutpostMapContourMesh& Mesh,
		const FVector2f& CanvasCenterPx,
		const FVector2f& ViewCenterMeters,
		float Ppm,
		float UnitMeters,
		const FVector2f& OriginMeters,
		float Alpha) const
	{
		if (Alpha <= 0.01f)
		{
			return;
		}
		const FLinearColor LandFill(0.196f, 0.298f, 0.306f, 1.f);
		const FLinearColor CoastStroke(0.455f, 0.588f, 0.565f, 1.f);
		const FColor FillCol = ToVertColor(LandFill, Alpha);

		const float Scale = Ppm * UnitMeters;
		const FVector2f BasePx = CanvasCenterPx + (OriginMeters - ViewCenterMeters) * Ppm;

		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		for (const FVector2f& V : Mesh.Vertices)
		{
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, BasePx + V * Scale, FVector2f::ZeroVector, FillCol));
		}
		for (uint16 Idx : Mesh.Indices)
		{
			ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx));
		}

		for (const TArray<FVector2f>& Ring : Mesh.Outlines)
		{
			const int32 N = Ring.Num();
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2f A = BasePx + Ring[i] * Scale;
				const FVector2f B = BasePx + Ring[(i + 1) % N] * Scale;
				AppendQuadSegment(Transform, A, B, 1.3f, CoastStroke, Alpha);
			}
		}
	}

	int32 PaintWorldMapOverlay(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		const FOutpostHudLayoutMetrics& M,
		const FOutpostHudSnapshot& Snap,
		const FLinearColor& Ink,
		const FLinearColor& Accent,
		const FLinearColor& Danger,
		const FLinearColor& Shadow,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const FSlateRenderTransform& Transform = Geom.GetAccumulatedRenderTransform();
		const FOutpostHudRect Panel = ComputeWorldMapPanelRect(ViewSize);
		const FOutpostHudRect Canvas = ComputeWorldMapCanvasRect(ViewSize);
		const FOutpostHudRect Sidebar = ComputeWorldMapSidebarRect(ViewSize);
		const FOutpostHudRect CloseBtn = ComputeWorldMapCloseRect(ViewSize);
		const FVector2f CanvasMin(Canvas.Left, Canvas.Top);
		const FVector2f CanvasSize(Canvas.Width, Canvas.Height);
		const FVector2f CanvasCenter(Canvas.Left + Canvas.Width * 0.5f, Canvas.Top + Canvas.Height * 0.5f);

		const FOutpostMapLayerDef& LayerDef = MapConfigPtr->GetLayer(Snap.ActiveMapLayer);
		if (!MapViewPtr->bInitialized)
		{
			MapViewPtr->JumpToPlayer(Snap.PlayerWorldXYCm, CanvasSize, LayerDef);
		}
		else
		{
			MapViewPtr->ClampToBounds(CanvasSize, LayerDef);
		}

		const float Ppm = MapViewPtr->PixelsPerMeter();
		const float Ppc = MapViewPtr->PixelsPerCm();
		const float SpanM = MapViewPtr->SpanMeters(CanvasSize);
		const FVector2f ViewCenterM = MapViewPtr->CenterCm * 0.01f;
		const float S = FMath::Clamp(ViewSize.Y / 1080.f, 0.7f, 1.8f);
		const UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(OwnerHudPtr.Get());
		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));

		auto WorldCmToCanvasPx = [&](const FVector2f& WorldXYCm) -> FVector2f
		{
			return CanvasCenter + (WorldXYCm - MapViewPtr->CenterCm) * Ppc;
		};

		// Slim window frame (consistent with Character / Bag / Questbook windows) + right tracked-quests sidebar
		const FLinearColor FrameBorder(0.435f, 0.400f, 0.345f, 0.96f);
		const FLinearColor FrameBg(0.055f, 0.051f, 0.047f, 0.96f);
		const FLinearColor SideBg(0.075f, 0.071f, 0.064f, 0.97f);
		const FLinearColor RowBg(0.110f, 0.103f, 0.092f, 0.92f);

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(Transform, 0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(0.02f, 0.025f, 0.03f, 0.56f), 1.f);
		AppendRectVerts(Transform, Panel.Left - 2.f, Panel.Top - 2.f, Panel.Width + 4.f, Panel.Height + 4.f, FrameBorder, 1.f);
		AppendRectVerts(Transform, Panel.Left, Panel.Top, Panel.Width, Panel.Height, FrameBg, 1.f);
		AppendRectVerts(Transform, Canvas.Left, Canvas.Top, Canvas.Width, Canvas.Height, FLinearColor(0.055f, 0.118f, 0.145f, 1.f), 1.f);
		AppendRectVerts(Transform, Sidebar.Left, Sidebar.Top, Sidebar.Width, Sidebar.Height, SideBg, 1.f);
		AppendRectVerts(Transform, Sidebar.Left, Sidebar.Top, 1.5f, Sidebar.Height, FrameBorder, 0.85f);

		// Close [X] button in header
		AppendRectVerts(Transform, CloseBtn.Left - 1.f, CloseBtn.Top - 1.f, CloseBtn.Width + 2.f, CloseBtn.Height + 2.f, FrameBorder, 0.9f);
		AppendRectVerts(Transform, CloseBtn.Left, CloseBtn.Top, CloseBtn.Width, CloseBtn.Height, RowBg, 1.f);

		// Tracked quest list rows in right sidebar
		CachedMapQuestRows.Reset();
		const FOutpostVectorMesh* StairsMesh = IconMeshes.Find(TEXT("stairs"));
		float SideRowY = Sidebar.Top + 42.f * S;
		const float SideRowW = FMath::Max(40.f, Sidebar.Width - 20.f * S);
		const float SideRowH = 68.f * S;
		for (int32 i = 0; i < Snap.TrackedQuests.Num(); ++i)
		{
			const FOutpostHudTrackedQuestSnapshot& Q = Snap.TrackedQuests[i];
			const FOutpostHudRect RowRect = { Sidebar.Left + 10.f * S, SideRowY, SideRowW, SideRowH };
			CachedMapQuestRows.Add(RowRect);
			AppendRectVerts(Transform, RowRect.Left - 1.f, RowRect.Top - 1.f, RowRect.Width + 2.f, RowRect.Height + 2.f, Q.bIsMain ? Accent : FrameBorder, Q.bIsMain ? 0.55f : 0.65f);
			AppendRectVerts(Transform, RowRect.Left, RowRect.Top, RowRect.Width, RowRect.Height, RowBg, 1.f);

			const FVector2f DPos(RowRect.Left + 18.f * S, RowRect.Top + 20.f * S);
			if (Q.bIsMain)
			{
				AppendDiamondVerts(Transform, DPos, 10.f * S, Accent, 1.f);
			}
			else
			{
				AppendDiamondVerts(Transform, DPos, 10.f * S, Ink, 0.90f);
				AppendDiamondVerts(Transform, DPos, 7.8f * S, FrameBg, 1.f);
			}
			if (Q.bOnOtherLayer && StairsMesh)
			{
				AppendVectorMesh(Transform, *StairsMesh, FVector2f(RowRect.Right() - 22.f * S, RowRect.Top + 10.f * S), 14.f * S, 14.f * S, Ink, 0.85f, Shadow);
			}
			SideRowY += SideRowH + 8.f * S;
		}

		// Footer buttons
		FOutpostHudRect Buttons[4];
		ComputeWorldMapButtonRects(ViewSize, Buttons);
		for (int32 i = 0; i < 4; ++i)
		{
			AppendRectVerts(Transform, Buttons[i].Left - 1.f, Buttons[i].Top - 1.f, Buttons[i].Width + 2.f, Buttons[i].Height + 2.f, FrameBorder, 0.85f);
			AppendRectVerts(Transform, Buttons[i].Left, Buttons[i].Top, Buttons[i].Width, Buttons[i].Height, RowBg, 1.f);
		}
		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Clipped map viewport
		OutDrawElements.PushClip(FSlateClippingZone(Geom.ToPaintGeometry(CanvasSize, FSlateLayoutTransform(CanvasMin))));

		// Planet continents + Island Clemency contours (fade by zoom span, matching spielerkarte.html)
		const float ContinentAlpha = ComputeMapFade(SpanM, 1500000.f, 4500000.f);
		const float IslandAlpha = ComputeMapFade(SpanM, 1900.f, 6500.f);
		if (ContinentAlpha > 0.01f || IslandAlpha > 0.01f)
		{
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendContourMesh(Transform, ContinentContours, CanvasCenter, ViewCenterM, Ppm, 30000.f, FVector2f(-14400000.f, -8100000.f), ContinentAlpha);
			AppendContourMesh(Transform, IslandContour, CanvasCenter, ViewCenterM, Ppm, 12.5f, FVector2f(-7000.f, -2000.f), IslandAlpha);
			FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
			LayerId++;
		}

		// Real orthographic map texture (same image & coordinates as minimap, no edge pixel repeat)
		const float DetailAlpha = 1.f - ComputeMapFade(SpanM, 2100.f, 4500.f);
		const int32 LayerIdx = static_cast<int32>(Snap.ActiveMapLayer);
		if (DetailAlpha > 0.01f && MapBrushesPtr && LayerIdx >= 0 && LayerIdx < static_cast<int32>(EOutpostMapLayer::Count) && MapBrushesPtr[LayerIdx].GetResourceObject())
		{
			const FSlateResourceHandle MapHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(MapBrushesPtr[LayerIdx]);
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			OutpostMap::AppendClippedTexturedRect(
				ScratchVerts,
				ScratchIndices,
				Transform,
				CanvasMin,
				CanvasSize,
				MapViewPtr->CenterCm,
				Ppc,
				LayerDef,
				ToVertColor(FLinearColor::White, DetailAlpha));
			FlushCustomVerts(OutDrawElements, LayerId, MapHandle);
			LayerId++;
		}

		// Unknown areas (dashed outlines + subtle dark fill, Outside layer, matching questbuch/karte.js)
		const float UnknownAlpha = (Snap.ActiveMapLayer == EOutpostMapLayer::Outside && QuestUi)
			? FMath::Min(ComputeMapFade(SpanM, 240.f, 480.f), 1.f - ComputeMapFade(SpanM, 6500.f, 18000.f))
			: 0.f;

		// Live markers, unknown areas, search circles, numbered quest diamonds, player arrow, north arrow & scale bar
		ScratchVerts.Reset();
		ScratchIndices.Reset();

		if (UnknownAlpha > 0.03f && QuestUi)
		{
			const FLinearColor UnknownFill(0.035f, 0.042f, 0.048f, 1.f);
			const FLinearColor UnknownStroke(0.76f, 0.72f, 0.62f, 1.f);
			for (const FOutpostUnknownAreaDef& Area : QuestUi->GetConfig().UnknownAreas)
			{
				const int32 N = Area.PolygonM.Num();
				if (N < 3) { continue; }
				TArray<FVector2f> PolyPx;
				PolyPx.Reserve(N);
				for (const FOutpostQuestMapPointM& Pt : Area.PolygonM)
				{
					PolyPx.Add(WorldCmToCanvasPx(FVector2f(Pt.X * 100.f, Pt.Y * 100.f)));
				}
				TArray<FVector2f> TriVerts;
				TArray<uint16> TriIdx;
				AppendPolygonTriangulated(TriVerts, TriIdx, PolyPx);
				const FColor FillCol = ToVertColor(UnknownFill, 0.38f * UnknownAlpha);
				const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
				for (const FVector2f& V : TriVerts)
				{
					ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, V, FVector2f::ZeroVector, FillCol));
				}
				for (uint16 Idx : TriIdx) { ScratchIndices.Add(Base + static_cast<SlateIndex>(Idx)); }

				for (int32 i = 0; i < N; ++i)
				{
					AppendDashedSegment(Transform, PolyPx[i], PolyPx[(i + 1) % N], 1.8f * S, 9.f * S, 6.f * S, UnknownStroke, 0.72f * UnknownAlpha);
				}
			}
		}

		const FLinearColor TeammateCol(0.49f, 0.91f, 0.88f, 1.f);
		if (DetailAlpha > 0.01f)
		{
			// Search circles & numbered tracked quest diamonds (1..3)
			for (const FOutpostHudTrackedQuestSnapshot& Q : Snap.TrackedQuests)
			{
				if (!Q.bHasTarget) { continue; }
				const FVector2f Pos = WorldCmToCanvasPx(Q.DisplayXYCm);
				if (Q.bIsSearchCircle && !Q.bOnOtherLayer && Q.DisplaySearchRadiusCm > 50.f)
				{
					const float RadiusPx = FMath::Max(12.f * S, Q.DisplaySearchRadiusCm * Ppc);
					const FLinearColor CircleCol = Q.bIsMain ? Accent : Ink;
					AppendDiscVerts(Transform, Pos, RadiusPx, 36, CircleCol, 0.14f * DetailAlpha);
					AppendDashedCircle(Transform, Pos, RadiusPx, 2.2f * S, 24, CircleCol, 0.82f * DetailAlpha);
				}
				if (Canvas.Contains(Pos))
				{
					if (Q.bIsMain)
					{
						AppendDiamondVerts(Transform, Pos, 12.5f * S, Shadow, 0.65f * DetailAlpha);
						AppendDiamondVerts(Transform, Pos, 10.2f * S, Accent, DetailAlpha);
					}
					else
					{
						AppendDiamondVerts(Transform, Pos, 12.5f * S, Ink, 0.92f * DetailAlpha);
						AppendDiamondVerts(Transform, Pos, 10.0f * S, FrameBg, DetailAlpha);
					}
					if (Q.bOnOtherLayer && StairsMesh)
					{
						AppendVectorMesh(Transform, *StairsMesh, Pos + FVector2f(12.f * S, -7.f * S), 14.f * S, 14.f * S, Ink, 0.92f * DetailAlpha, Shadow);
					}
				}
			}

			for (const FOutpostMapEntityMarker& Marker : Snap.MapMarkers)
			{
				const FVector2f Pos = WorldCmToCanvasPx(Marker.WorldXYCm);
				if (!Canvas.Contains(Pos))
				{
					continue;
				}
				if (Marker.Kind == EOutpostMapMarkerKind::Objective)
				{
					if (!Snap.TrackedQuests.IsEmpty()) { continue; }
					const float A = DetailAlpha * (Marker.bSameLayer ? 1.f : 0.6f);
					AppendDiamondVerts(Transform, Pos, 9.f * S, Shadow, 0.6f * A);
					AppendDiamondVerts(Transform, Pos, 7.f * S, Accent, A);
				}
				else if (Marker.Kind == EOutpostMapMarkerKind::Teammate)
				{
					AppendDiscVerts(Transform, Pos, 6.2f * S, 12, Shadow, 0.65f * DetailAlpha);
					AppendDiscVerts(Transform, Pos, 4.8f * S, 12, TeammateCol, DetailAlpha);
				}
				else
				{
					const float R = (Marker.Kind == EOutpostMapMarkerKind::EliteAwakeEnemy ? 5.8f : 4.5f) * S;
					AppendDiscVerts(Transform, Pos, R + 1.3f * S, 12, Shadow, 0.60f * DetailAlpha);
					AppendDiscVerts(Transform, Pos, R, 12, Danger, DetailAlpha);
				}
			}

			const FVector2f PlayerPx = WorldCmToCanvasPx(Snap.PlayerWorldXYCm);
			if (Canvas.Contains(PlayerPx))
			{
				AppendRotatedPlayerArrow(Transform, PlayerPx, Snap.PlayerYawDegrees, 1.15f * S, FLinearColor(1.f, 0.93f, 0.71f, DetailAlpha), Shadow);
			}
			else
			{
				const FVector2f Delta = PlayerPx - CanvasCenter;
				const float Tx = FMath::Abs(Delta.X) > 1e-3f ? (Canvas.Width * 0.5f - 22.f * S) / FMath::Abs(Delta.X) : 1e9f;
				const float Ty = FMath::Abs(Delta.Y) > 1e-3f ? (Canvas.Height * 0.5f - 22.f * S) / FMath::Abs(Delta.Y) : 1e9f;
				const FVector2f EdgePos = CanvasCenter + Delta * FMath::Min(Tx, Ty);
				const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
				AppendRotatedPlayerArrow(Transform, EdgePos, AngleDeg, 0.85f * S, Accent, Shadow);
			}
		}

		// North arrow top-right inside map canvas
		const FVector2f NorthBase(Canvas.Right() - 28.f * S, Canvas.Top + 42.f * S);
		AppendTriangleVerts(Transform, NorthBase + FVector2f(0.f, -14.f * S), NorthBase + FVector2f(-8.f * S, 10.f * S), NorthBase + FVector2f(0.f, 5.f * S), FLinearColor(0.918f, 0.843f, 0.678f, 1.f), 1.f);
		AppendTriangleVerts(Transform, NorthBase + FVector2f(0.f, -14.f * S), NorthBase + FVector2f(0.f, 5.f * S), NorthBase + FVector2f(8.f * S, 10.f * S), FLinearColor(0.600f, 0.486f, 0.318f, 1.f), 1.f);

		// Scale bar bottom-left inside map canvas (1-2-5 rounding matching spielerkarte.html)
		const float MaxScaleMeters = (95.f * S) / FMath::Max(1e-7f, Ppm);
		const float UnitM = FMath::Pow(10.f, FMath::FloorToFloat(FMath::LogX(10.f, FMath::Max(1e-3f, MaxScaleMeters))));
		const float ScaleMeters = UnitM * (MaxScaleMeters / UnitM >= 5.f ? 5.f : (MaxScaleMeters / UnitM >= 2.f ? 2.f : 1.f));
		const float ScaleBarPx = FMath::Clamp(ScaleMeters * Ppm, 24.f * S, 140.f * S);
		const float RulerX = Canvas.Left + 18.f * S;
		const float RulerY = Canvas.Bottom() - 22.f * S;
		AppendRectVerts(Transform, RulerX - 8.f * S, RulerY - 26.f * S, ScaleBarPx + 16.f * S, 34.f * S, FLinearColor(0.035f, 0.086f, 0.102f, 0.78f), 1.f);
		AppendRectVerts(Transform, RulerX, RulerY, ScaleBarPx, 2.f * S, Ink, 0.92f);
		AppendRectVerts(Transform, RulerX, RulerY - 5.f * S, 1.5f * S, 7.f * S, Ink, 0.92f);
		AppendRectVerts(Transform, RulerX + ScaleBarPx - 1.5f * S, RulerY - 5.f * S, 1.5f * S, 7.f * S, Ink, 0.92f);

		FlushCustomVerts(OutDrawElements, LayerId, WhiteHandle);
		LayerId++;

		// Labels inside clipped map viewport (regions + local landmarks matching spielerkarte.html)
		auto DrawPlaceLabel = [&](const FString& Name, const FVector2f& WorldXYCm, float Alpha, bool bMarked, float DirY)
		{
			if (Alpha <= 0.05f)
			{
				return;
			}
			const FVector2f Pos = WorldCmToCanvasPx(WorldXYCm);
			if (!Canvas.Contains(Pos))
			{
				return;
			}
			DrawTextAligned(Geom, OutDrawElements, LayerId, Name, FontSmall, Pos + FVector2f(0.f, bMarked ? DirY * 18.f * S : 0.f), 0.5f, 0.5f, Ink, Alpha);
		};

		if (SpanM > 1400.f)
		{
			DrawPlaceLabel(TEXT("The Lenience"), FVector2f::ZeroVector, ComputeMapFade(SpanM, 1400.f, 3000.f), true, -1.f);
		}
		const float RegionAlpha = 1.f - ComputeMapFade(SpanM, 17000.f, 46000.f);
		if (RegionAlpha > 0.05f && SpanM > 900.f)
		{
			DrawPlaceLabel(TEXT("Plenty"), FVector2f(-470000.f, 135000.f), RegionAlpha, true, 1.f);
			DrawPlaceLabel(TEXT("Deep Kindness"), FVector2f(-465000.f, 545000.f), RegionAlpha, true, 1.f);
			DrawPlaceLabel(TEXT("Safe Arrival"), FVector2f(265000.f, 390000.f), RegionAlpha, true, 1.f);
			DrawPlaceLabel(TEXT("The Glass Wood"), FVector2f(70000.f, 650000.f), RegionAlpha, true, 1.f);
			DrawPlaceLabel(TEXT("Forbearance"), FVector2f(-110000.f, 300000.f), RegionAlpha, true, 1.f);
		}
		if (Snap.ActiveMapLayer == EOutpostMapLayer::Outside)
		{
			const float A = 1.f - ComputeMapFade(SpanM, 550.f, 1550.f);
			DrawPlaceLabel(TEXT("Soft Landing"), FVector2f(-3800.f, -21000.f), A, false, -1.f);
			DrawPlaceLabel(TEXT("Nordtor"), FVector2f(-3800.f, -8800.f), A, false, 1.f);
			DrawPlaceLabel(TEXT("Post Relief"), FVector2f::ZeroVector, 1.f - ComputeMapFade(SpanM, 700.f, 2000.f), true, -1.f);
			DrawPlaceLabel(TEXT("Uhrturm"), FVector2f(4200.f, -1200.f), 1.f - ComputeMapFade(SpanM, 235.f, 315.f), true, -1.f);
		}
		else if (Snap.ActiveMapLayer == EOutpostMapLayer::Hall)
		{
			DrawPlaceLabel(TEXT("Eingang"), FVector2f(-3800.f, -6300.f), 1.f - ComputeMapFade(SpanM, 190.f, 420.f), true, -1.f);
			DrawPlaceLabel(TEXT("Abstieg"), FVector2f(-4600.f, 0.f), 1.f - ComputeMapFade(SpanM, 130.f, 320.f), true, 1.f);
			DrawPlaceLabel(TEXT("Halle"), FVector2f(0.f, -2300.f), 1.f - ComputeMapFade(SpanM, 175.f, 420.f), true, -1.f);
		}
		else
		{
			DrawPlaceLabel(TEXT("Under Relief"), FVector2f(-2200.f, 3900.f), 1.f - ComputeMapFade(SpanM, 140.f, 650.f), false, 1.f);
			DrawPlaceLabel(TEXT("Aufzug"), FVector2f(800.f, 1800.f), 1.f - ComputeMapFade(SpanM, 130.f, 320.f), true, -1.f);
		}

		// Numbered tracked quest digits (1..3) inside map markers
		if (DetailAlpha > 0.01f)
		{
			for (const FOutpostHudTrackedQuestSnapshot& Q : Snap.TrackedQuests)
			{
				if (!Q.bHasTarget || Q.TrackSlot <= 0) { continue; }
				const FVector2f Pos = WorldCmToCanvasPx(Q.DisplayXYCm);
				if (!Canvas.Contains(Pos)) { continue; }
				DrawTextAligned(
					Geom, OutDrawElements, LayerId,
					FString::FromInt(Q.TrackSlot), FontKey, Pos, 0.5f, 0.5f,
					Q.bIsMain ? Shadow : Ink, DetailAlpha);
			}
		}

		// Unknown area labels + "Status: fine"
		if (UnknownAlpha > 0.05f && QuestUi)
		{
			const FString StatusFine = OutpostQuestUiRules::GetLocalizedText(TEXT("StatusFine"), TEXT("Status: fine")).ToString();
			for (const FOutpostUnknownAreaDef& Area : QuestUi->GetConfig().UnknownAreas)
			{
				const FVector2f CenterPx = WorldCmToCanvasPx(FVector2f(Area.LabelCenterM.X * 100.f, Area.LabelCenterM.Y * 100.f));
				if (!Canvas.Contains(CenterPx)) { continue; }
				const FString AreaName = (bGerman && !Area.NameDe.IsEmpty()) ? Area.NameDe : Area.NameEn;
				DrawTextAligned(Geom, OutDrawElements, LayerId, AreaName, FontQuestSub, CenterPx - FVector2f(0.f, 9.f * S), 0.5f, 0.5f, Ink, 0.85f * UnknownAlpha);
				DrawTextAligned(Geom, OutDrawElements, LayerId, StatusFine, FontSmall, CenterPx + FVector2f(0.f, 10.f * S), 0.5f, 0.5f, Ink, 0.65f * UnknownAlpha);
			}
		}

		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("N"), FontSmall, NorthBase + FVector2f(0.f, -24.f * S), 0.5f, 0.5f, FLinearColor(0.929f, 0.827f, 0.612f, 1.f), 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, FormatMapDistance(ScaleMeters), FontSmall, FVector2f(RulerX + ScaleBarPx * 0.5f, RulerY - 14.f * S), 0.5f, 0.5f, Ink, 0.95f);

		// Notice when panned away from mapped chapter bounds
		const FVector2f ImgMinPx = WorldCmToCanvasPx(LayerDef.OriginXYCm);
		const FVector2f ImgMaxPx = WorldCmToCanvasPx(LayerDef.OriginXYCm + LayerDef.SizeXYCm);
		const bool bAway = ImgMaxPx.X < Canvas.Left || ImgMinPx.X > Canvas.Right() || ImgMinPx.Y > Canvas.Bottom() || ImgMaxPx.Y < Canvas.Top;
		if (bAway && SpanM < 3000.f)
		{
			const FString Msg = OutpostHudLayout::GetLocalizedText(TEXT("MapNotBuilt"), TEXT("Not yet mapped")).ToString();
			DrawTextAligned(Geom, OutDrawElements, LayerId, Msg, FontSmall, CanvasCenter + FVector2f(0.f, 40.f * S), 0.5f, 0.5f, Ink, 0.8f);
		}

		OutDrawElements.PopClip();
		LayerId++;

		// Header, Close [X], Sidebar tracked quests & Footer text outside clip
		FString AreaTitle;
		if (SpanM > 150000.f) { AreaTitle = TEXT("Clemency"); }
		else if (SpanM > 3200.f) { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("MapIsland"), TEXT("Island")).ToString(); }
		else if (bAway) { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("MapNotBuilt"), TEXT("Not yet mapped")).ToString(); }
		else if (SpanM > 950.f) { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("RegionLenience"), TEXT("The Lenience")).ToString(); }
		else if (Snap.ActiveMapLayer == EOutpostMapLayer::Nest) { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("MapLayerNest"), TEXT("Under Relief")).ToString(); }
		else if (Snap.ActiveMapLayer == EOutpostMapLayer::Hall) { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("MapLayerHall"), TEXT("Post Relief · Hall")).ToString(); }
		else { AreaTitle = OutpostHudLayout::GetLocalizedText(TEXT("MapLayerOutside"), TEXT("Post Relief")).ToString(); }

		DrawTextAligned(Geom, OutDrawElements, LayerId, AreaTitle, FontQuestMain, FVector2f(Panel.Left + 16.f * S, Panel.Top + 22.f * S), 0.f, 0.5f, FLinearColor(1.f, 0.92f, 0.75f, 1.f), 1.f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, FormatMapDistance(SpanM), FontKey, FVector2f(CloseBtn.Left - 14.f * S, Panel.Top + 22.f * S), 1.f, 0.5f, Ink, 0.86f);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("X"), FontKey, FVector2f(CloseBtn.Left + CloseBtn.Width * 0.5f, CloseBtn.Top + CloseBtn.Height * 0.5f), 0.5f, 0.5f, Ink, 0.95f);

		// Right-hand tracked quests sidebar text
		const FString TrackedHeading = OutpostQuestUiRules::GetLocalizedText(TEXT("MapTrackedHeading"), TEXT("Tracked quests")).ToString();
		DrawTextAligned(Geom, OutDrawElements, LayerId, TrackedHeading, FontKey, FVector2f(Sidebar.Left + 12.f * S, Sidebar.Top + 20.f * S), 0.f, 0.5f, Accent, 0.95f);
		if (Snap.TrackedQuests.IsEmpty())
		{
			const FString NoneMsg = OutpostQuestUiRules::GetLocalizedText(TEXT("MapNoTracked"), TEXT("No tracked quests")).ToString();
			DrawTextAligned(Geom, OutDrawElements, LayerId, NoneMsg, FontSmall, FVector2f(Sidebar.Left + 12.f * S, Sidebar.Top + 54.f * S), 0.f, 0.5f, Ink, 0.65f);
		}
		else
		{
			for (int32 i = 0; i < CachedMapQuestRows.Num() && i < Snap.TrackedQuests.Num(); ++i)
			{
				const FOutpostHudRect& Row = CachedMapQuestRows[i];
				const FOutpostHudTrackedQuestSnapshot& Q = Snap.TrackedQuests[i];
				if (Q.TrackSlot > 0)
				{
					DrawTextAligned(
						Geom, OutDrawElements, LayerId,
						FString::FromInt(Q.TrackSlot), FontSmall,
						FVector2f(Row.Left + 18.f * S, Row.Top + 20.f * S), 0.5f, 0.5f,
						Q.bIsMain ? Shadow : Ink, 1.f);
				}
				DrawTextAligned(
					Geom, OutDrawElements, LayerId,
					Q.Title.ToString(), FontKey,
					FVector2f(Row.Left + 34.f * S, Row.Top + 20.f * S), 0.f, 0.5f,
					Ink, 0.98f);
				FString StepStr = OutpostHudLayout::FormatObjectiveStepText(Q.ActiveStep.ToString(), Q.ProgressCurrent, Q.ProgressRequired);
				if (Q.bHasTarget && Q.DistanceMeters >= 1.f)
				{
					StepStr = StepStr.IsEmpty()
						? FString::Printf(TEXT("%d m"), FMath::RoundToInt(Q.DistanceMeters))
						: FString::Printf(TEXT("%s (%d m)"), *StepStr, FMath::RoundToInt(Q.DistanceMeters));
				}
				if (!StepStr.IsEmpty())
				{
					DrawTextAligned(
						Geom, OutDrawElements, LayerId,
						StepStr, FontSmall,
						FVector2f(Row.Left + 12.f * S, Row.Top + 47.f * S), 0.f, 0.5f,
						Q.bIsMain ? Accent : Ink, 0.85f);
				}
			}
		}

		const FString BtnLabels[4] = {
			OutpostHudLayout::GetLocalizedText(TEXT("MapPlanet"), TEXT("Planet")).ToString(),
			OutpostHudLayout::GetLocalizedText(TEXT("MapIsland"), TEXT("Island")).ToString(),
			OutpostHudLayout::GetLocalizedText(TEXT("MapOverview"), TEXT("Overview")).ToString(),
			OutpostHudLayout::GetLocalizedText(TEXT("MapToPlayer"), TEXT("To Player")).ToString()
		};
		for (int32 i = 0; i < 4; ++i)
		{
			DrawTextAligned(
				Geom, OutDrawElements, LayerId, BtnLabels[i], FontSmall,
				FVector2f(Buttons[i].Left + Buttons[i].Width * 0.5f, Buttons[i].Top + Buttons[i].Height * 0.5f),
				0.5f, 0.5f, Ink, 0.95f);
		}
		const FString Hint = OutpostHudLayout::GetLocalizedText(TEXT("MapCloseHint"), TEXT("Wheel: Zoom   Drag: Pan   M / Esc: Close")).ToString();
		DrawTextAligned(Geom, OutDrawElements, LayerId, Hint, FontSmall, FVector2f(Panel.Right() - 18.f * S, Panel.Bottom() - 26.f * S), 1.f, 0.5f, Ink, 0.78f);

		return LayerId + 1;
	}

	const FOutpostHudConfig* ConfigPtr = nullptr;
	const FOutpostMapConfig* MapConfigPtr = nullptr;
	const FOutpostHudSnapshot* SnapshotPtr = nullptr;
	const FSlateBrush* MapBrushesPtr = nullptr;
	FOutpostMapViewState* MapViewPtr = nullptr;
	TWeakObjectPtr<AOutpostHUD> OwnerHudPtr;

	TSharedPtr<FStandaloneCompositeFont> CompositeFont;
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
	TMap<FName, FOutpostVectorMesh> WeaponMeshes;
	TMap<FName, FOutpostVectorMesh> IconMeshes;
	FOutpostMapContourMesh ContinentContours;
	FOutpostMapContourMesh IslandContour;

	bool bDraggingMap = false;
	int32 SelectedMapQuestIndex = 0;
	FVector2f LastDragLocalPos = FVector2f::ZeroVector;
	mutable FOutpostHudRect CachedEndContinueRect;
	mutable FOutpostHudRect CachedEndMenuRect;
	mutable TArray<FOutpostHudRect> CachedMapQuestRows;

	mutable float CachedFontScale = -1.f;
	mutable bool CachedStrongOutlines = false;
	mutable FSlateFontInfo FontAmmoBig;
	mutable FSlateFontInfo FontHealthLow;
	mutable FSlateFontInfo FontSkillCd;
	mutable FSlateFontInfo FontQuestMain;
	mutable FSlateFontInfo FontQuestSub;
	mutable FSlateFontInfo FontKey;
	mutable FSlateFontInfo FontSmall;
	mutable FSlateFontInfo FontSubtitleSmall;
	mutable FSlateFontInfo FontSubtitleMedium;
	mutable FSlateFontInfo FontSubtitleLarge;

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

	const FString MapConfigPath = FPaths::ProjectContentDir() / TEXT("Data/Maps/ebenen.json");
	FString MapErr;
	if (!MapConfig.LoadFromFile(MapConfigPath, &MapErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost map: %s (using built-in defaults)"), *MapErr);
	}
	LoadMapResources();
	PopulatePlaceholderSlots();
	EnsureSlateHudAttached();
	BindInputRouterActions();
}

void AOutpostHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindInputRouterActions();
	ApplyEndingInputLock(false);
	bEndingScreenOpen = false;
	Snapshot.bEndingScreenOpen = false;
	SetWorldMapOpen(false);
	RemoveSlateHud();
	LoadedMapTextures.Reset();
	Super::EndPlay(EndPlayReason);
}

void AOutpostHUD::BindInputRouterActions()
{
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		if (!RouterGogglesHandle.IsValid())
		{
			RouterGogglesHandle = Router->BindActionPressed(FName(TEXT("Goggles")), [this]() { ToggleGoggles(); });
		}
		if (!RouterDeviceHandle.IsValid())
		{
			RouterDeviceHandle = Router->BindActionPressed(FName(TEXT("Device")), [this]() { TriggerDevice(); });
		}
		if (!RouterMapHandle.IsValid())
		{
			// Controller View-tap (vs View-hold = Quests) and rebound keyboard Map toggle flow cleanly through UOutpostInputRouter.
			RouterMapHandle = Router->BindActionPressed(FName(TEXT("Map")), [this]()
			{
				if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
				{
					if (!Menu->CanUiLayerReceiveInput(EOutpostUiLayer::WorldMap))
					{
						return;
					}
				}
				if (!bEndingScreenOpen)
				{
					SetWorldMapOpen(!bWorldMapOpen);
				}
			});
		}
	}
}

void AOutpostHUD::UnbindInputRouterActions()
{
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		if (RouterGogglesHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("Goggles")), RouterGogglesHandle);
			RouterGogglesHandle.Reset();
		}
		if (RouterDeviceHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("Device")), RouterDeviceHandle);
			RouterDeviceHandle.Reset();
		}
		if (RouterMapHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("Map")), RouterMapHandle);
			RouterMapHandle.Reset();
		}
	}
}

TSharedPtr<SWidget> AOutpostHUD::GetFocusWidget() const
{
	return HudWidget;
}

void AOutpostHUD::ApplyEndingInputLock(bool bLock)
{
	if (bLock)
	{
		bEndingInputLockApplied = true;
		if (HudWidget.IsValid())
		{
			HudWidget->SetVisibility(EVisibility::Visible);
		}
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
		{
			Menu->PushUiLayer(EOutpostUiLayer::EndingScreen);
			return;
		}
		if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
		{
			Router->ResetAllGameplayInputs();
		}
		if (PlayerOwner)
		{
			PlayerOwner->FlushPressedKeys();
			PlayerOwner->SetIgnoreMoveInput(true);
			PlayerOwner->SetIgnoreLookInput(true);
			FInputModeUIOnly Mode;
			if (HudWidget.IsValid())
			{
				Mode.SetWidgetToFocus(HudWidget);
			}
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PlayerOwner->SetInputMode(Mode);
			PlayerOwner->SetShowMouseCursor(true);
		}
		if (HudWidget.IsValid() && FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().SetKeyboardFocus(HudWidget, EFocusCause::SetDirectly);
		}
	}
	else
	{
		bEndingInputLockApplied = false;
		if (HudWidget.IsValid() && !bWorldMapOpen)
		{
			HudWidget->SetVisibility(EVisibility::HitTestInvisible);
		}
		if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
		{
			Menu->PopUiLayer(EOutpostUiLayer::EndingScreen);
			return;
		}
		if (PlayerOwner)
		{
			PlayerOwner->SetIgnoreMoveInput(false);
			PlayerOwner->SetIgnoreLookInput(false);
			if (!bWorldMapOpen)
			{
				FInputModeGameOnly Mode;
				PlayerOwner->SetInputMode(Mode);
				PlayerOwner->SetShowMouseCursor(false);
			}
		}
	}
}

void AOutpostHUD::TriggerEndingScreenForLocalPlayer(const FString& TitleEn, const FString& TitleDe, int32 CompletedQuests)
{
	if (bEndingSeenForLocalPlayer)
	{
		return;
	}
	bEndingSeenForLocalPlayer = true;
	EndingTitleEn = TitleEn;
	EndingTitleDe = TitleDe;
	EndingCompletedQuests = FMath::Max(0, CompletedQuests);
	EndingSelectedButton = 0;

	if (bWorldMapOpen)
	{
		SetWorldMapOpen(false);
	}
	if (UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(this))
	{
		InvUi->CloseAllWindows();
	}
	if (UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(this))
	{
		QuestUi->CloseQuestbook();
	}

	// Prefer the full live I6c ending sequence (live roof -> 412->411 title -> scrolling credits -> final screen).
	if (UOutpostEndingSubsystem* EndingSub = UOutpostEndingSubsystem::Get(this))
	{
		EndingSub->BeginEndingFromCampaignComplete(ActivePlaySeconds, EndingCompletedQuests, EndingCompletedSideQuests, EndingTotalSideQuests);
		return;
	}

	bEndingScreenOpen = true;
	Snapshot.bEndingScreenOpen = true;
	Snapshot.EndingCompletedQuests = EndingCompletedQuests;
	Snapshot.EndingCompletedSideQuests = EndingCompletedSideQuests;
	Snapshot.EndingTotalSideQuests = EndingTotalSideQuests;
	Snapshot.EndingSelectedButton = 0;
	Snapshot.EndingPlaytime = OutpostHudLayout::FormatPlaytime(ActivePlaySeconds);
	const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
	Snapshot.EndingTitle = (bGerman && !EndingTitleDe.IsEmpty()) ? EndingTitleDe : EndingTitleEn;

	EnsureSlateHudAttached();
	if (!RouterMapHandle.IsValid())
	{
		BindInputRouterActions();
	}
	ApplyEndingInputLock(true);
}

void AOutpostHUD::DismissEndingContinuePlaying()
{
	if (!bEndingScreenOpen)
	{
		return;
	}
	bEndingScreenOpen = false;
	Snapshot.bEndingScreenOpen = false;
	ApplyEndingInputLock(false);
	if (AOutpostPlayerController* OPC = Cast<AOutpostPlayerController>(PlayerOwner))
	{
		if (UOutpostQuestControllerComponent* QC = OPC->GetQuestControllerComponent())
		{
			QC->RequestAcknowledgeEndingSeen();
		}
	}
}

void AOutpostHUD::EndingReturnToMainMenu()
{
	bEndingScreenOpen = false;
	Snapshot.bEndingScreenOpen = false;
	ApplyEndingInputLock(false);
	if (AOutpostPlayerController* OPC = Cast<AOutpostPlayerController>(PlayerOwner))
	{
		if (UOutpostQuestControllerComponent* QC = OPC->GetQuestControllerComponent())
		{
			QC->RequestAcknowledgeEndingSeen();
		}
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
	{
		Menu->ReturnToMainMenuRequested();
	}
}

void AOutpostHUD::SetEndingSelectedButton(int32 ButtonIndex)
{
	EndingSelectedButton = FMath::Clamp(ButtonIndex, 0, 1);
	Snapshot.EndingSelectedButton = EndingSelectedButton;
}

void AOutpostHUD::OpenWorldMapAtLocation(const FVector2f& WorldXYCm)
{
	PendingMapFocusXYCm = WorldXYCm;
	bHasPendingMapFocus = true;
	SetWorldMapOpen(true);
	WorldMapView.CenterCm = WorldXYCm;
	WorldMapView.bInitialized = true;
}

bool AOutpostHUD::TryHandleHudClick(const FVector2f& LocalPos, const FVector2f& ViewSize)
{
	if (!Snapshot.bValid || bEndingScreenOpen)
	{
		return false;
	}
	const FOutpostHudLayoutMetrics M = OutpostHudLayout::ComputeLayoutMetrics(ViewSize, Config, Snapshot.ScalePercent);
	if (!bWorldMapOpen && M.MinimapBlock.Contains(LocalPos))
	{
		if (UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(this))
		{
			QuestUi->CloseQuestbook();
		}
		OpenWorldMapAtLocation(Snapshot.PlayerWorldXYCm);
		return true;
	}
	// Clicking a tracked quest entry under the Minimap opens the Questbook directly on that quest
	if (!bWorldMapOpen && !Snapshot.TrackedQuests.IsEmpty())
	{
		const float S = M.Scale;
		const float RowStep = 58.f * S;
		for (int32 i = 0; i < Snapshot.TrackedQuests.Num(); ++i)
		{
			const FOutpostHudRect RowRect = { M.QuestBlock.Left, M.QuestBlock.Top + i * RowStep, M.QuestBlock.Width, 52.f * S };
			if (RowRect.Contains(LocalPos))
			{
				if (UOutpostQuestUiSubsystem* QuestUi = UOutpostQuestUiSubsystem::Get(this))
				{
					QuestUi->OpenQuestbookToEntry(Snapshot.TrackedQuests[i].EntryId);
				}
				return true;
			}
		}
	}
	return false;
}

void AOutpostHUD::ToggleGoggles()
{
	if (Snapshot.GogglesGadget.bVisible)
	{
		bGogglesActive = !bGogglesActive;
	}
}

void AOutpostHUD::TriggerDevice()
{
	if (!Snapshot.DeviceGadget.bVisible)
	{
		return;
	}
	if (!LastDeviceDefId.IsNone() && LastDeviceDefId.ToString().StartsWith(TEXT("drone_")))
	{
		if (AOutpostCharacter* Char = PlayerOwner ? Cast<AOutpostCharacter>(PlayerOwner->GetPawn()) : nullptr)
		{
			if (UOutpostCompanionDroneSubsystem* DroneSys = UOutpostCompanionDroneSubsystem::Find(this))
			{
				DroneSys->TriggerDeviceToggleForCharacter(Char);
			}
		}
		return;
	}
	if (DeviceCooldownSeconds <= 0.f)
	{
		if (LastDeviceDefId == FName(TEXT("laterne")))
		{
			bDeviceActive = !bDeviceActive;
		}
		else
		{
			bDeviceActive = false;
			DeviceCooldownSeconds = 30.f;
		}
	}
}

void AOutpostHUD::LoadMapResources()
{
	LoadedMapTextures.Reset();
	UWorld* World = GetWorld();
	if (World && World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FString MapsDir = FPaths::ProjectContentDir() / TEXT("Data/Maps");
	for (int32 i = 0; i < static_cast<int32>(EOutpostMapLayer::Count); ++i)
	{
		const EOutpostMapLayer Layer = static_cast<EOutpostMapLayer>(i);
		const FOutpostMapLayerDef& Def = MapConfig.GetLayer(Layer);
		const FString ImagePath = FOutpostMapConfig::ResolveImagePath(MapsDir, Def.ImageFile);
		UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(ImagePath);
		if (!Tex)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost map: failed to load map texture '%s'"), *ImagePath);
			continue;
		}
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
		Tex->SRGB = true;
		Tex->UpdateResource();
		LoadedMapTextures.Add(Tex);

		FSlateBrush& Brush = MapBrushes[i];
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.Tiling = ESlateBrushTileType::NoTile;
		Brush.SetResourceObject(Tex);
		Brush.SetImageSize(FVector2f(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY())));
	}
}

void AOutpostHUD::PopulatePlaceholderSlots()
{
	const bool bShowPlaceholders = CVarHudPlaceholders.GetValueOnGameThread() != 0;
	Snapshot.bShowPlaceholders = bShowPlaceholders;
	if (!bShowPlaceholders)
	{
		Snapshot.Skills.Reset();
		Snapshot.Statuses.Reset();
		bPlaceholdersPopulated = false;
		return;
	}
	if (bPlaceholdersPopulated)
	{
		return;
	}
	bPlaceholdersPopulated = true;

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
}

bool AOutpostHUD::IsWorldMapInputActive() const
{
	return bWorldMapOpen && (!HudWidget.IsValid() || (HudWidget->SupportsKeyboardFocus() && HudWidget->GetVisibility() == EVisibility::Visible));
}

void AOutpostHUD::SetWorldMapOpen(bool bOpen)
{
	if (bOpen)
	{
		if (bEndingScreenOpen)
		{
			return;
		}
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
		{
			if (!Menu->CanUiLayerReceiveInput(EOutpostUiLayer::WorldMap))
			{
				return;
			}
		}
	}
	if (bWorldMapOpen == bOpen)
	{
		return;
	}
	bWorldMapOpen = bOpen;
	Snapshot.bWorldMapOpen = bOpen;
	WorldMapToggleFrame = GFrameCounter;

	if (HudWidget.IsValid())
	{
		HudWidget->SetVisibility((bOpen || bEndingScreenOpen) ? EVisibility::Visible : EVisibility::HitTestInvisible);
	}

	if (bOpen)
	{
		// Open map at requested focus or player's current position while gameplay continues unpaused.
		if (bHasPendingMapFocus)
		{
			WorldMapView.CenterCm = PendingMapFocusXYCm;
			WorldMapView.bInitialized = true;
			bHasPendingMapFocus = false;
		}
		else
		{
			WorldMapView.bInitialized = false;
		}
	}

	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
	{
		if (bOpen)
		{
			Menu->PushUiLayer(EOutpostUiLayer::WorldMap);
		}
		else
		{
			Menu->PopUiLayer(EOutpostUiLayer::WorldMap);
		}
		return;
	}

	if (PlayerOwner)
	{
		if (bOpen)
		{
			if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
			{
				Router->ResetAllGameplayInputs();
			}
			FInputModeGameAndUI Mode;
			if (HudWidget.IsValid())
			{
				Mode.SetWidgetToFocus(HudWidget);
			}
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PlayerOwner->SetInputMode(Mode);
			PlayerOwner->SetShowMouseCursor(true);
		}
		else if (!bEndingScreenOpen)
		{
			FInputModeGameOnly Mode;
			PlayerOwner->SetInputMode(Mode);
			PlayerOwner->SetShowMouseCursor(false);
		}
	}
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
		.MapConfig(&MapConfig)
		.Snapshot(&Snapshot)
		.MapBrushes(MapBrushes)
		.MapView(&WorldMapView)
		.OwnerHud(this);
	ViewportClient->AddViewportWidgetForPlayer(LocalPlayer, HudWidget.ToSharedRef(), 10);
	AttachedViewport = ViewportClient;
	AttachedLocalPlayer = LocalPlayer;
}

void AOutpostHUD::RemoveSlateHud()
{
	if (!HudWidget.IsValid())
	{
		return;
	}
	UGameViewportClient* ViewportClient = AttachedViewport.Get();
	ULocalPlayer* LocalPlayer = AttachedLocalPlayer.Get();
	if (!ViewportClient)
	{
		if (UWorld* World = GetWorld())
		{
			ViewportClient = World->GetGameViewport();
		}
	}
	if (!LocalPlayer && PlayerOwner)
	{
		LocalPlayer = PlayerOwner->GetLocalPlayer();
	}
	if (ViewportClient && LocalPlayer)
	{
		ViewportClient->RemoveViewportWidgetForPlayer(LocalPlayer, HudWidget.ToSharedRef());
	}
	AttachedViewport.Reset();
	AttachedLocalPlayer.Reset();
	HudWidget.Reset();
}

void AOutpostHUD::DrawHUD()
{
	Super::DrawHUD();

	EnsureSlateHudAttached();
	if (!RouterMapHandle.IsValid())
	{
		BindInputRouterActions();
	}

	if (CVarShotEvery.GetValueOnGameThread() > 0.f && GetWorld() && GetWorld()->GetTimeSeconds() > NextShotTime)
	{
		NextShotTime = GetWorld()->GetTimeSeconds() + CVarShotEvery.GetValueOnGameThread();
		FScreenshotRequest::RequestScreenshot(true);
	}

	const float DeltaSeconds = GetWorld() ? FMath::Max(0.0001f, GetWorld()->GetDeltaSeconds()) : (1.f / 60.f);
	UpdateSnapshot(DeltaSeconds);

	// Draw scope / dot sight overlay & short setting toggle notice from AOutpostCharacter (from jam/technik 7361612).
	if (Canvas && !Snapshot.bHideCombatHud)
	{
		if (const AOutpostCharacter* Player = Cast<AOutpostCharacter>(GetOwningPawn()))
		{
			const float W = Canvas->ClipX, H = Canvas->ClipY, X = W * 0.5f, Y = H * 0.5f, S = H / 1080.f;
			const float T = 2.f * S;
			const FLinearColor Amber(1.f, 0.62f, 0.12f), Red(0.9f, 0.16f, 0.1f);
			if (Player->IsLookingThroughSight())
			{
				const FString& Picture = Player->Sight().Picture;
				if (Picture == TEXT("scope"))
				{
					const float R = H * 0.46f, Strip = 3.f * S;
					for (float Line = 0.f; Line < H; Line += Strip)
					{
						const float Dy = FMath::Abs(Line + Strip / 2.f - Y);
						const float Open = Dy < R ? FMath::Sqrt(R * R - Dy * Dy) : 0.f;
						DrawRect(FLinearColor::Black, 0.f, Line, X - Open, Strip + 1.f);
						DrawRect(FLinearColor::Black, X + Open, Line, W - X - Open, Strip + 1.f);
					}
					DrawRect(FLinearColor(0, 0, 0, 0.85f), X - R, Y - T * 0.5f, R - 12.f * S, T);
					DrawRect(FLinearColor(0, 0, 0, 0.85f), X + 12.f * S, Y - T * 0.5f, R - 12.f * S, T);
					DrawRect(FLinearColor(0, 0, 0, 0.85f), X - T * 0.5f, Y + 12.f * S, T, R - 12.f * S);
					DrawRect(Red, X - T, Y - T, T * 2.f, T * 2.f);
				}
				else if (Picture == TEXT("dot"))
				{
					DrawRect(Red, X - 2.5f * S, Y - 2.5f * S, 5.f * S, 5.f * S);
					DrawRect(FLinearColor(0.9f, 0.16f, 0.1f, 0.3f), X - 5.f * S, Y - 5.f * S, 10.f * S, 10.f * S);
				}
			}
			if (const FString Notice = Player->GetNotice(); !Notice.IsEmpty())
			{
				if (UFont* Small = GEngine ? GEngine->GetMediumFont() : nullptr)
				{
					DrawText(Notice, Amber, X - 120.f * S, H * 0.3f, Small, 1.6f * S);
				}
			}
		}
	}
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

bool AOutpostHUD::ResolveActorLayer(const AActor* Actor, EOutpostMapLayer& OutLayer) const
{
	if (!Actor)
	{
		return false;
	}
	if (const ACharacter* Char = Cast<ACharacter>(Actor))
	{
		if (OutpostMap::DetectCharacterLayer(Char, MapConfig, OutLayer))
		{
			return true;
		}
	}
	return OutpostMap::DetectSupportLayerAtLocation(GetWorld(), Actor->GetActorLocation(), MapConfig, OutLayer, Actor);
}

void AOutpostHUD::UpdateSnapshot(float DeltaSeconds)
{
	LastSnapshotEnemyScanPasses = 0;
	const FString RequestedLang = CVarHudLang.GetValueOnGameThread();
	if (!RequestedLang.IsEmpty() && !RequestedLang.Equals(LastAppliedCulture, ESearchCase::IgnoreCase))
	{
		FInternationalization::Get().SetCurrentCulture(RequestedLang);
		LastAppliedCulture = RequestedLang;
	}

	PopulatePlaceholderSlots();

	const AOutpostCharacter* Player = Cast<AOutpostCharacter>(GetOwningPawn());
	if (!Player)
	{
		Snapshot.bValid = false;
		return;
	}

	Snapshot.bValid = true;
	Snapshot.bAlive = Player->IsAlive();
	Snapshot.bWorldMapOpen = bWorldMapOpen;
	FString VariantName = Config.Variant;
	if (IConsoleVariable* VariantVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.HudVariant")))
	{
		const FString OverrideVariant = VariantVar->GetString();
		if (!OverrideVariant.IsEmpty())
		{
			VariantName = OverrideVariant;
		}
	}
	Snapshot.Variant = ParseVariant(VariantName);
	Snapshot.AmmoMode = ParseAmmoMode(CVarHudAmmoMode.GetValueOnGameThread(), ParseAmmoMode(Config.AmmoDisplay, EOutpostHudAmmoMode::Both));
	const float ScaleOverride = CVarHudScale.GetValueOnGameThread();
	Snapshot.ScalePercent = ScaleOverride > 0.f ? ScaleOverride : Config.ScalePercent;

	// Health & red ghost-health trail (real GetMaxHealth from AOutpostCharacter)
	Snapshot.MaxHealth = FMath::Max(1.f, Player->GetMaxHealth());
	Snapshot.Health = FMath::Clamp(Player->GetHealth(), 0.f, Snapshot.MaxHealth);
	GhostHealth = OutpostHudLayout::StepGhostHealth(GhostHealth, Snapshot.Health, Snapshot.MaxHealth, DeltaSeconds);
	Snapshot.GhostHealth = GhostHealth;
	Snapshot.bLowHealth = Snapshot.Health <= Snapshot.MaxHealth * LowHealthFraction;

	// Posture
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

	// Real dodge charge from UOutpostMovement via AOutpostCharacter::GetDodgeCharge()
	const float RealDodgeCharge = FMath::Clamp(Player->GetDodgeCharge(), 0.f, 1.f);
	Snapshot.DodgeCharges[0] = RealDodgeCharge;
	Snapshot.DodgeCharges[1] = RealDodgeCharge;

	// Active weapon & sets from real GetWeaponIndex() and loaded weapon table
	const FOutpostWeaponDef& ActiveWeapon = Player->Weapon();
	const int32 ActiveWeaponIdx = Player->GetWeaponIndex();
	Snapshot.ActiveSilhouette = ResolveWeaponSilhouette(ActiveWeapon.Id);
	Snapshot.SecondSilhouette = (Snapshot.ActiveSilhouette == TEXT("carbine")) ? TEXT("heavy") : TEXT("carbine");
	Snapshot.PistolSilhouette = TEXT("pistol");
	if (const UOutpostData* Data = UOutpostData::Find(this))
	{
		const TArray<FOutpostWeaponDef>& Weapons = Data->Weapons();
		if (Weapons.Num() >= 2)
		{
			const int32 OtherIdx = (ActiveWeaponIdx == 0) ? 1 : 0;
			if (Weapons.IsValidIndex(OtherIdx))
			{
				Snapshot.SecondSilhouette = ResolveWeaponSilhouette(Weapons[OtherIdx].Id);
			}
			for (const FOutpostWeaponDef& Def : Weapons)
			{
				if (Def.Id.Contains(TEXT("pistol"), ESearchCase::IgnoreCase))
				{
					Snapshot.PistolSilhouette = ResolveWeaponSilhouette(Def.Id);
					break;
				}
			}
		}
	}
	Snapshot.Magazine = FMath::Max(0, Player->GetMagazine());
	Snapshot.MagazineCapacity = FMath::Max(1, Player->GetEffectiveMagazineCapacity(ActiveWeaponIdx));
	Snapshot.Reserve = Player->GetReserve();
	Snapshot.SpareMagazines = Snapshot.Reserve >= 0
		? FMath::CeilToInt(static_cast<float>(Snapshot.Reserve) / static_cast<float>(Snapshot.MagazineCapacity))
		: 0;
	Snapshot.bLowAmmo = Snapshot.Magazine <= FMath::Max(1, FMath::CeilToInt(Snapshot.MagazineCapacity * 0.25f));
	Snapshot.bReloading = Player->IsReloading();
	Snapshot.ReloadShare = Player->ReloadShare();
	const bool bWeaponGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
	Snapshot.WeaponName = FText::FromString(OutpostHudLayout::ResolveWeaponDisplayName(ActiveWeapon.Id, ActiveWeapon.Name, bWeaponGerman));

	// Reticle, hit marker & server-authoritative hurt direction (from ClientHurt)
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
		Snapshot.HurtAge = Player->GetHurtAge();
		FVector DamageOrigin = FVector::ZeroVector;
		if (Player->GetLastDamageOrigin(DamageOrigin) && Snapshot.HurtAge >= 0.f && Snapshot.HurtAge < HurtArcDuration)
		{
			const float ViewYaw = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Player->GetActorRotation().Yaw;
			Snapshot.DamageAngleDegrees = AOutpostCharacter::ComputeRelativeDamageAngleDegrees(
				Player->GetActorLocation(), ViewYaw, DamageOrigin);
			Snapshot.bHasDamageDirection = true;
		}
		else
		{
			Snapshot.DamageAngleDegrees = 0.f;
			Snapshot.bHasDamageDirection = false;
		}
	}

	// Automatic map layer detection from local floor support (hold previous layer if uncertain, e.g. jumping).
	const AOutpostGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr;
	Snapshot.bUsingGraybox = !GameState || GameState->IsUsingGraybox();

	EOutpostMapLayer DetectedLayer = ActiveMapLayer;
	if (OutpostMap::DetectCharacterLayer(Player, MapConfig, DetectedLayer))
	{
		ActiveMapLayer = DetectedLayer;
		bHasInitialLayer = true;
	}
	else if (!bHasInitialLayer && OutpostMap::DetectSupportLayerAtLocation(GetWorld(), Player->GetActorLocation(), MapConfig, DetectedLayer, Player))
	{
		ActiveMapLayer = DetectedLayer;
		bHasInitialLayer = true;
	}

	const FOutpostMapLayerDef& LayerDef = MapConfig.GetLayer(ActiveMapLayer);
	const FVector PlayerPos = Player->GetActorLocation();
	Snapshot.ActiveMapLayer = ActiveMapLayer;
	Snapshot.PlayerWorldXYCm = FVector2f(static_cast<float>(PlayerPos.X), static_cast<float>(PlayerPos.Y));
	Snapshot.PlayerYawDegrees = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Player->GetActorRotation().Yaw;
	Snapshot.MinimapDiameterCm = LayerDef.MinimapDiameterCm;

	// Track active session playtime (excluding main menu and open ending overlay)
	const UOutpostMenuSubsystem* MenuSub = UOutpostMenuSubsystem::Get(this);
	const bool bInMainMenu = MenuSub && MenuSub->GetScreen() == EOutpostMenuScreen::MainMenu;
	const EOutpostUiLayer TopLayer = MenuSub ? MenuSub->GetTopUiLayer() : EOutpostUiLayer::None;
	Snapshot.bHideCombatHud = (TopLayer == EOutpostUiLayer::Dialogue
		|| TopLayer == EOutpostUiLayer::EndingScreen
		|| TopLayer == EOutpostUiLayer::DeathScreen
		|| TopLayer == EOutpostUiLayer::MainOrEscapeMenu);
	if (!bInMainMenu && !bEndingScreenOpen)
	{
		ActivePlaySeconds += FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.25);
	}
	if (DeviceCooldownSeconds > 0.f)
	{
		DeviceCooldownSeconds = FMath::Max(0.f, DeviceCooldownSeconds - DeltaSeconds);
	}

	const FString LangCode = UOutpostDialogSubsystem::GetActiveLanguageCode();
	const bool bGerman = LangCode.StartsWith(TEXT("de"));
	Snapshot.bUsingGamepad = MenuSub && MenuSub->IsUsingGamepad();

	// 1. Live quest state & tracked quests (works identically in Dev AND Shipping — no placeholder gate!)
	Snapshot.TrackedQuests.Reset();
	Snapshot.QuestMain = FText::GetEmpty();
	Snapshot.QuestSub = FText::GetEmpty();
	Snapshot.bHasObjective = false;
	Snapshot.ObjectiveDistanceMeters = 0.f;

	FOutpostReplicatedQuestSummary LocalSummary;
	bool bHasLocalSummary = false;
	const FString LocalPlayerKey = PlayerOwner ? UOutpostQuestSubsystem::ResolvePlayerKey(PlayerOwner) : FString();
	TArray<FOutpostQuestBookEntry> AuthorityEntries;

	const bool bUseAuthorityQuestSub = !bSimulateRemoteClientForTests
		&& GetWorld()
		&& GetWorld()->GetNetMode() != NM_Client;
	if (bUseAuthorityQuestSub)
	{
		if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(GetWorld()))
		{
			if (!LocalPlayerKey.IsEmpty())
			{
				bHasLocalSummary = QuestSys->GetPlayerSummary(LocalPlayerKey, LocalSummary);
				QuestSys->GetQuestbookEntries(LocalPlayerKey, AuthorityEntries);
			}
		}
	}
	if (!bHasLocalSummary)
	{
		if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(GetWorld()))
		{
			if (const FOutpostReplicatedQuestSummary* Found = QuestState->FindPlayerSummary(LocalPlayerKey))
			{
				LocalSummary = *Found;
				bHasLocalSummary = true;
			}
			else if (LocalPlayerKey.IsEmpty() && QuestState->GetPlayerSummaries().Num() == 1)
			{
				LocalSummary = QuestState->GetPlayerSummaries()[0];
				bHasLocalSummary = true;
			}
		}
	}

	// Shared map & minimap markers (same layer only; enemies only when awake and near)
	// HW1 P11: single pass over AOutpostEnemy also finds the active boss for the top-center boss bar.
	Snapshot.MapMarkers.Reset();
	const float NearEnemyRangeCm = LayerDef.MinimapDiameterCm * 0.5f;
	float BestBossDistSq = FMath::Square(6500.f);
	const AOutpostEnemy* BestBossEnemy = nullptr;
	const UOutpostBossComponent* BestBossComp = nullptr;

	if (GetWorld())
	{
		// Teammates on the same layer
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			const AOutpostCharacter* Other = *It;
			if (!Other || Other == Player || !Other->IsAlive())
			{
				continue;
			}
			EOutpostMapLayer OtherLayer = ActiveMapLayer;
			if (Snapshot.bUsingGraybox && ResolveActorLayer(Other, OtherLayer) && OtherLayer != ActiveMapLayer)
			{
				continue;
			}
			FOutpostMapEntityMarker M;
			M.Kind = EOutpostMapMarkerKind::Teammate;
			M.WorldXYCm = FVector2f(static_cast<float>(Other->GetActorLocation().X), static_cast<float>(Other->GetActorLocation().Y));
			M.YawDegrees = Other->GetActorRotation().Yaw;
			M.bSameLayer = true;
			Snapshot.MapMarkers.Add(M);
		}

		// Single pass over enemies: capture active boss for HUD bar + awake nearby enemies for map/minimap
		LastSnapshotEnemyScanPasses++;
		for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
		{
			const AOutpostEnemy* Enemy = *It;
			if (!Enemy || !Enemy->IsAlive())
			{
				continue;
			}
			const FVector EnemyPos = Enemy->GetActorLocation();
			if (const UOutpostBossComponent* BossComp = Enemy->GetBossComponent(); BossComp && BossComp->IsActiveBoss())
			{
				const float BossDistSq = static_cast<float>(FVector::DistSquared(PlayerPos, EnemyPos));
				if ((BossComp->IsEncounterEngaged() || BossDistSq <= BestBossDistSq) && BossDistSq < BestBossDistSq)
				{
					BestBossDistSq = BossDistSq;
					BestBossEnemy = Enemy;
					BestBossComp = BossComp;
				}
			}
			if (!Enemy->IsAwake())
			{
				continue;
			}
			const float Dist2D = static_cast<float>(FVector::Dist2D(PlayerPos, EnemyPos));
			if (Dist2D > NearEnemyRangeCm)
			{
				continue;
			}
			EOutpostMapLayer EnemyLayer = ActiveMapLayer;
			if (Snapshot.bUsingGraybox)
			{
				if (!ResolveActorLayer(Enemy, EnemyLayer))
				{
					continue;
				}
			}
			if (!OutpostMap::ShouldShowEnemyOnMap(Enemy->IsAlive(), Enemy->IsAwake(), EnemyLayer, ActiveMapLayer, Dist2D, NearEnemyRangeCm))
			{
				continue;
			}
			FOutpostMapEntityMarker M;
			M.Kind = Enemy->Def().Scale > 1.15f ? EOutpostMapMarkerKind::EliteAwakeEnemy : EOutpostMapMarkerKind::AwakeEnemy;
			M.WorldXYCm = FVector2f(static_cast<float>(EnemyPos.X), static_cast<float>(EnemyPos.Y));
			M.YawDegrees = Enemy->GetActorRotation().Yaw;
			M.bSameLayer = true;
			Snapshot.MapMarkers.Add(M);
		}
	}

	if (!bLayerTransitionsBuilt)
	{
		if (const UOutpostGrayboxData* Gb = UOutpostGrayboxData::Find(this); Gb && Gb->IsLoaded())
		{
			OutpostQuestUiRules::BuildTransitionsFromGraybox(Gb, CachedLayerTransitions);
			bLayerTransitionsBuilt = true;
		}
	}
	const TArray<FOutpostLayerTransition>* TransitionsPtr = bLayerTransitionsBuilt ? &CachedLayerTransitions : nullptr;

	if (bHasLocalSummary)
	{
		if (!LocalSummary.bHideInHud)
		{
			for (const FOutpostTrackedQuestRef& Ref : LocalSummary.TrackedQuests)
			{
				FOutpostHudTrackedQuestSnapshot Item;
				Item.TrackSlot = Ref.TrackSlot;
				Item.EntryId = Ref.EntryId;
				Item.bIsMain = Ref.bIsMain;
				Item.Title = FText::FromString((bGerman && !Ref.TitleDe.IsEmpty()) ? Ref.TitleDe : Ref.TitleEn);
				Item.ActiveStep = FText::FromString((bGerman && !Ref.ActiveStepDe.IsEmpty()) ? Ref.ActiveStepDe : Ref.ActiveStepEn);
				Item.ProgressCurrent = Ref.ProgressCurrent;
				Item.ProgressRequired = Ref.ProgressRequired;
				Item.bHasTarget = Ref.bHasTarget;
				if (Ref.bHasTarget)
				{
					const FOutpostResolvedMapTarget Resolved = OutpostQuestUiRules::ResolveTargetForLayer(
						Ref.PrimaryTarget, ActiveMapLayer, Snapshot.PlayerWorldXYCm, TransitionsPtr);
					Item.DisplayXYCm = Resolved.DisplayXYCm;
					Item.DisplaySearchRadiusCm = Resolved.DisplaySearchRadiusCm;
					Item.bIsSearchCircle = Resolved.bIsSearchCircle;
					Item.bOnOtherLayer = Resolved.bOnOtherLayer;
					Item.DistanceMeters = Resolved.DistanceMeters;

					FOutpostMapEntityMarker Goal;
					Goal.Kind = EOutpostMapMarkerKind::Objective;
					Goal.WorldXYCm = Item.DisplayXYCm;
					Goal.bSameLayer = !Item.bOnOtherLayer;
					Snapshot.MapMarkers.Add(Goal);
				}
				Snapshot.TrackedQuests.Add(MoveTemp(Item));
			}

			if (!Snapshot.TrackedQuests.IsEmpty())
			{
				const FOutpostHudTrackedQuestSnapshot& First = Snapshot.TrackedQuests[0];
				Snapshot.QuestMain = First.Title;
				Snapshot.QuestSub = FText::FromString(OutpostHudLayout::FormatObjectiveStepText(
					First.ActiveStep.ToString(), First.ProgressCurrent, First.ProgressRequired));
				Snapshot.bHasObjective = First.bHasTarget;
				Snapshot.ObjectiveDistanceMeters = First.DistanceMeters;
			}
			else if (!LocalSummary.PrimaryQuestId.IsNone())
			{
				const FString MainTitle = (bGerman && !LocalSummary.QuestTitleDe.IsEmpty()) ? LocalSummary.QuestTitleDe : LocalSummary.QuestTitleEn;
				const FString StepTitle = (bGerman && !LocalSummary.ObjectiveLabelDe.IsEmpty()) ? LocalSummary.ObjectiveLabelDe : LocalSummary.ObjectiveLabelEn;
				Snapshot.QuestMain = FText::FromString(MainTitle);
				Snapshot.QuestSub = FText::FromString(OutpostHudLayout::FormatObjectiveStepText(
					StepTitle, LocalSummary.ProgressCurrent, LocalSummary.ProgressRequired));
				Snapshot.bHasObjective = LocalSummary.bHasTargetLocation;
				if (LocalSummary.bHasTargetLocation)
				{
					FOutpostQuestTargetInfo FallbackTarget;
					FallbackTarget.Kind = EOutpostQuestTargetKind::Point;
					FallbackTarget.LocationCm = LocalSummary.TargetLocation;
					FallbackTarget.MapLayer = LocalSummary.PrimaryMapLayer;
					const FOutpostResolvedMapTarget Resolved = OutpostQuestUiRules::ResolveTargetForLayer(
						FallbackTarget, ActiveMapLayer, Snapshot.PlayerWorldXYCm, TransitionsPtr);
					Snapshot.ObjectiveDistanceMeters = Resolved.DistanceMeters;
					FOutpostMapEntityMarker Goal;
					Goal.Kind = EOutpostMapMarkerKind::Objective;
					Goal.WorldXYCm = Resolved.DisplayXYCm;
					Goal.bSameLayer = !Resolved.bOnOtherLayer;
					Snapshot.MapMarkers.Add(Goal);
				}
			}
		}

		// 4. Per-player campaign ending overlay (strictly keyed to this player's authoritative Summary->bShouldShowEnding!)
		//    bShouldShowEnding already enforces bCampaignEnded && !bEndingSeen && !IsSoloMainMenuActive().
		if (LocalSummary.bShouldShowEnding || bEndingScreenOpen)
		{
			EndingCompletedSideQuests = LocalSummary.CompletedSideQuestCount;
			EndingTotalSideQuests = LocalSummary.TotalSideQuestCount;
			if (LocalSummary.bShouldShowEnding && !bEndingSeenForLocalPlayer && !bInMainMenu)
			{
				TriggerEndingScreenForLocalPlayer(LocalSummary.EndingTitleEn, LocalSummary.EndingTitleDe, LocalSummary.CompletedQuestCount);
			}
			else if (bEndingScreenOpen)
			{
				EndingCompletedQuests = FMath::Max(EndingCompletedQuests, LocalSummary.CompletedQuestCount);
				Snapshot.EndingCompletedQuests = EndingCompletedQuests;
				Snapshot.EndingCompletedSideQuests = EndingCompletedSideQuests;
				Snapshot.EndingTotalSideQuests = EndingTotalSideQuests;
				Snapshot.EndingTitle = (bGerman && !EndingTitleDe.IsEmpty()) ? EndingTitleDe : EndingTitleEn;
				Snapshot.EndingPlaytime = OutpostHudLayout::FormatPlaytime(ActivePlaySeconds);
			}
		}
		else if (!LocalSummary.bCampaignEnded && bEndingSeenForLocalPlayer)
		{
			// Quest progress was reset (e.g. outpost.QuestReset or new save) — allow ending to show again later.
			bEndingSeenForLocalPlayer = false;
			if (bEndingScreenOpen)
			{
				DismissEndingContinuePlaying();
			}
		}
	}
	Snapshot.bEndingScreenOpen = bEndingScreenOpen;
	Snapshot.EndingSelectedButton = EndingSelectedButton;

	// 2. Active dialog subtitle with speaker name (respecting live UOutpostSettings bSubtitles, SubtitleSize, StrongTextOutlines & ColorBlindMode)
	Snapshot.bShowSubtitles = true;
	Snapshot.SubtitleSizeMode = 1;
	Snapshot.bStrongTextOutlines = false;
	Snapshot.ColorBlindMode = 0;
	if (const UOutpostSettings* SettingsSub = UOutpostSettings::Get(this))
	{
		Snapshot.bShowSubtitles = SettingsSub->GetData().bSubtitles;
		Snapshot.SubtitleSizeMode = static_cast<int32>(SettingsSub->GetData().SubtitleSize);
		Snapshot.bStrongTextOutlines = SettingsSub->GetData().bStrongTextOutlines;
		Snapshot.ColorBlindMode = static_cast<int32>(SettingsSub->GetData().ColorBlindMode);
	}
	else
	{
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.Subtitles"))) { Snapshot.bShowSubtitles = V->GetInt() != 0; }
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.SubtitleSize"))) { Snapshot.SubtitleSizeMode = FMath::Clamp(V->GetInt(), 0, 2); }
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.StrongTextOutlines"))) { Snapshot.bStrongTextOutlines = V->GetInt() != 0; }
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.ColorBlindMode"))) { Snapshot.ColorBlindMode = FMath::Clamp(V->GetInt(), 0, 2); }
	}

	Snapshot.bHasSubtitle = false;
	Snapshot.SubtitleSpeaker.Empty();
	Snapshot.SubtitleText.Empty();
	Snapshot.bSubtitleRadio = false;
	if (Snapshot.bShowSubtitles)
	{
		if (const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(GetWorld()))
		{
			FOutpostDialogActiveSubtitle ActiveSub;
			const bool bGotSub = !LocalPlayerKey.IsEmpty()
				? Dialog->GetCurrentSubtitleForPlayer(LocalPlayerKey, ActiveSub)
				: Dialog->GetCurrentSubtitle(ActiveSub);
			if (bGotSub && ActiveSub.IsActive())
			{
				const FString LocText = OutpostDialogRules::SelectLocalizedText(ActiveSub.TextEn, ActiveSub.TextDe, LangCode);
				if (!LocText.IsEmpty())
				{
					Snapshot.bHasSubtitle = true;
					Snapshot.SubtitleSpeaker = ActiveSub.Speaker;
					Snapshot.SubtitleText = LocText;
					Snapshot.bSubtitleRadio = ActiveSub.bRadio;
				}
			}
		}
		if (!Snapshot.bHasSubtitle && bHasLocalSummary)
		{
			// Network client personal subtitle: strictly read LocalSummary.ActiveDialog for LocalPlayerKey (never another player's dialog!).
			const FOutpostReplicatedDialogState& PersonalDlg = LocalSummary.ActiveDialog;
			const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
			if (!PersonalDlg.LineId.IsNone() && PersonalDlg.ServerEndTimeSeconds > ServerNow + 0.1)
			{
				const FString LocText = OutpostDialogRules::SelectLocalizedText(PersonalDlg.TextEn, PersonalDlg.TextDe, LangCode);
				if (!LocText.IsEmpty())
				{
					Snapshot.bHasSubtitle = true;
					Snapshot.SubtitleSpeaker = PersonalDlg.Speaker;
					Snapshot.SubtitleText = LocText;
					Snapshot.bSubtitleRadio = PersonalDlg.bRadio;
				}
			}
		}
		if (!Snapshot.bHasSubtitle)
		{
			// Shared global dialog fallback ONLY for shared combat callouts (Priority <= 25), never personal quest lines of other players.
			if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(GetWorld()))
			{
				const FOutpostReplicatedDialogState& RepDlg = QuestState->GetDialogState();
				const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
				if (!RepDlg.LineId.IsNone() && RepDlg.Priority <= OutpostDialogRules::PriorityCallout && RepDlg.ServerEndTimeSeconds > ServerNow + 0.1)
				{
					const FString LocText = OutpostDialogRules::SelectLocalizedText(RepDlg.TextEn, RepDlg.TextDe, LangCode);
					if (!LocText.IsEmpty())
					{
						Snapshot.bHasSubtitle = true;
						Snapshot.SubtitleSpeaker = RepDlg.Speaker;
						Snapshot.SubtitleText = LocText;
						Snapshot.bSubtitleRadio = RepDlg.bRadio;
					}
				}
			}
		}
	}

	// 3. Nearby interact prompt ("E  Take a rifle" / Ladder / Supply crate) reflecting live UOutpostSettings key binding
	Snapshot.bHasInteractPrompt = false;
	Snapshot.InteractKeyLabel.Empty();
	Snapshot.InteractActionText.Empty();
	if (Snapshot.bAlive && !bEndingScreenOpen && !bWorldMapOpen && !bInMainMenu)
	{
		const UOutpostSettings* Settings = UOutpostSettings::Get(this);
		auto FormatActionKeyLabel = [Settings, bPad = Snapshot.bUsingGamepad, bGerman](const TCHAR* ActionId, const TCHAR* KbFallback, const TCHAR* PadFallback, bool bHoldOnGamepad) -> FString
		{
			FString Label = bPad ? PadFallback : KbFallback;
			if (Settings)
			{
				FOutpostActionBinding B;
				const EOutpostInputDevice Dev = bPad ? EOutpostInputDevice::Controller : EOutpostInputDevice::KeyboardMouse;
				if (Settings->FindBinding(Dev, ActionId, B) && B.IsBound())
				{
					Label = OutpostSettingsRules::FormatKeyLabel(B.PrimaryKey, bPad, Settings->GetData().ButtonLabels);
				}
			}
			if (bPad && bHoldOnGamepad)
			{
				return bGerman ? FString::Printf(TEXT("%s halten"), *Label) : FString::Printf(TEXT("Hold %s"), *Label);
			}
			return Label;
		};

		const UOutpostQuestData* QuestData = UOutpostQuestData::Find(this);
		FString QuestActionLabel;
		const bool bHasQuestAction = OutpostHudLayout::FindInteractPromptInRange(
			this,
			QuestData,
			PlayerPos,
			AuthorityEntries.IsEmpty() ? nullptr : &AuthorityEntries,
			bHasLocalSummary ? &LocalSummary : nullptr,
			bGerman,
			QuestActionLabel) && !QuestActionLabel.IsEmpty();

		FString SupplyCrateLabel;
		const bool bHasSupplyCrate = !bHasQuestAction && OutpostHudLayout::FindSupplyCratePromptInRange(
			QuestData,
			bUseAuthorityQuestSub ? UOutpostQuestSubsystem::Find(GetWorld()) : nullptr,
			PlayerPos,
			bGerman,
			SupplyCrateLabel,
			LocalPlayerKey,
			bHasLocalSummary ? &LocalSummary : nullptr,
			AOutpostQuestState::Find(GetWorld())) && !SupplyCrateLabel.IsEmpty();

		const UOutpostConversationSubsystem* ConvForPrompt = UOutpostConversationSubsystem::Get(GetWorld());
		const bool bInSafeConvForPrompt = (bHasLocalSummary && LocalSummary.bInSafeConversation)
			|| (ConvForPrompt && ConvForPrompt->IsConversationActive());
		const UOutpostDroneDatabase* DroneDbForPrompt = UOutpostDroneDatabase::Find(this);
		const bool bHasDroneWorkbench = !bHasQuestAction && !bHasSupplyCrate && !bInSafeConvForPrompt
			&& DroneDbForPrompt
			&& OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*DroneDbForPrompt, OutpostDroneBenchRules::ShouldShowFullDevCatalog())
			&& OutpostDroneBenchRules::IsNearDroneWorkbench(GetWorld(), PlayerPos);

		const OutpostHudLayout::EInteractPromptKind PromptKind = OutpostHudLayout::ResolveInteractPromptKind(
			Player && Player->IsClimbing(),
			Player && Player->CanMountNearbyLadder(),
			bHasQuestAction,
			bHasSupplyCrate,
			bHasDroneWorkbench);

		switch (PromptKind)
		{
		case OutpostHudLayout::EInteractPromptKind::LadderLetGo:
			Snapshot.bHasInteractPrompt = true;
			Snapshot.InteractKeyLabel = FormatActionKeyLabel(TEXT("Jump"), TEXT("Space"), TEXT("A"), false);
			Snapshot.InteractActionText = bGerman ? TEXT("Loslassen") : TEXT("Let go");
			break;
		case OutpostHudLayout::EInteractPromptKind::LadderMount:
			Snapshot.bHasInteractPrompt = true;
			Snapshot.InteractKeyLabel = FormatActionKeyLabel(TEXT("Use"), TEXT("E"), TEXT("X"), true);
			Snapshot.InteractActionText = bGerman ? TEXT("Leiter steigen") : TEXT("Climb ladder");
			break;
		case OutpostHudLayout::EInteractPromptKind::QuestAction:
			Snapshot.bHasInteractPrompt = true;
			Snapshot.InteractKeyLabel = FormatActionKeyLabel(TEXT("Use"), TEXT("E"), TEXT("X"), true);
			Snapshot.InteractActionText = QuestActionLabel;
			break;
		case OutpostHudLayout::EInteractPromptKind::SupplyCrate:
			Snapshot.bHasInteractPrompt = true;
			Snapshot.InteractKeyLabel = FormatActionKeyLabel(TEXT("Use"), TEXT("E"), TEXT("X"), true);
			Snapshot.InteractActionText = SupplyCrateLabel;
			break;
		case OutpostHudLayout::EInteractPromptKind::DroneWorkbench:
			Snapshot.bHasInteractPrompt = true;
			Snapshot.InteractKeyLabel = FormatActionKeyLabel(TEXT("Use"), TEXT("E"), TEXT("X"), true);
			Snapshot.InteractActionText = bGerman ? TEXT("Drohnen-Werkbank öffnen") : TEXT("Open drone workbench");
			break;
		default:
			break;
		}
	}

	// KO1-1 & KO1-N4/N5/N9: Populate party HUD ("Linie", safe filtered names & health), pending invite banner & 0.5s gaze invite prompt.
	Snapshot.PartyId = bHasLocalSummary ? LocalSummary.PartyId : 0;
	Snapshot.bIsPartyLeader = bHasLocalSummary && LocalSummary.bIsPartyLeader;
	Snapshot.PartyMembers.Reset();
	Snapshot.bHasPendingPartyInvite = bHasLocalSummary && LocalSummary.bHasPendingPartyInvite;
	Snapshot.PendingInviteId = bHasLocalSummary ? LocalSummary.PendingInviteId : 0;
	Snapshot.PendingInviteFromName = bHasLocalSummary
		? UOutpostQuestSubsystem::SanitizePlayerDisplayName(LocalSummary.PendingInviteFromName, 1)
		: FString();
	Snapshot.PendingInviteRemainingSeconds = bHasLocalSummary ? LocalSummary.PendingInviteRemainingSeconds : 0.f;
	Snapshot.bHasPartyInvitePrompt = false;
	Snapshot.PartyInviteKeyLabel.Empty();
	Snapshot.PartyInviteTargetName.Empty();
	ReadyInviteTargetPS.Reset();
	{
		const UOutpostSettings* PartySettings = UOutpostSettings::Get(this);
		const bool bStreamHideNames = PartySettings && PartySettings->GetData().bStreamMode;
		const EOutpostInputDevice PartyDev = Snapshot.bUsingGamepad ? EOutpostInputDevice::Controller : EOutpostInputDevice::KeyboardMouse;
		const EOutpostButtonLabelStyle LabelStyle = PartySettings ? PartySettings->GetData().ButtonLabels : EOutpostButtonLabelStyle::Automatic;
		auto FormatPartyKey = [PartySettings, PartyDev, bPad = Snapshot.bUsingGamepad, LabelStyle](const TCHAR* ActionId, const TCHAR* KbFallback, const TCHAR* PadFallback) -> FString
		{
			if (PartySettings)
			{
				FOutpostActionBinding B;
				if (PartySettings->FindBinding(PartyDev, ActionId, B) && B.IsBound())
				{
					const FString Formatted = OutpostSettingsRules::FormatActionBindingLabel(B, bPad, LabelStyle);
					if (!Formatted.IsEmpty())
					{
						return Formatted;
					}
				}
			}
			return bPad ? PadFallback : KbFallback;
		};
		Snapshot.PartyAcceptKeyLabel = FormatPartyKey(TEXT("PartyAccept"), TEXT("J"), TEXT("LB + Right"));
		Snapshot.PartyDeclineKeyLabel = FormatPartyKey(TEXT("PartyDecline"), TEXT("K"), TEXT("LB + Left"));

		if (bHasLocalSummary)
		{
			int32 StreamSlot = 1;
			for (const FOutpostReplicatedPartyMember& RepM : LocalSummary.PartyMembers)
			{
				if (RepM.bIsSelf)
				{
					continue;
				}
				FOutpostHudPartyMemberSnapshot Row;
				Row.DisplayName = bStreamHideNames
					? FString::Printf(TEXT("Spare %d"), StreamSlot++)
					: UOutpostQuestSubsystem::SanitizePlayerDisplayName(RepM.DisplayName, StreamSlot++);
				Row.Health = RepM.Health;
				Row.MaxHealth = RepM.MaxHealth;
				Row.bIsLeader = RepM.bIsLeader;
				Row.bAlive = RepM.bAlive;
				Row.bDowned = RepM.bDowned;
				Row.bConnected = RepM.bConnected;
				Snapshot.PartyMembers.Add(MoveTemp(Row));
			}
			if (bStreamHideNames && Snapshot.bHasPendingPartyInvite)
			{
				Snapshot.PendingInviteFromName = TEXT("Spare");
			}
		}

		// Look at a nearby solo player with unobstructed line of sight for >= 0.5 s to show dedicated PartyInvite prompt (never on E).
		APlayerController* LocalPC = GetOwningPlayerController();
		const UOutpostConversationSubsystem* ConvUi = UOutpostConversationSubsystem::Get(GetWorld());
		const bool bUiOrDialogOpen = bEndingScreenOpen || bWorldMapOpen || bInMainMenu
			|| (ConvUi && ConvUi->IsConversationActive())
			|| (MenuSub && (MenuSub->IsMenuOpen() || MenuSub->GetTopUiLayer() != EOutpostUiLayer::None));
		const int32 TotalPartySize = Snapshot.PartyId > 0 ? (Snapshot.PartyMembers.Num() + 1) : 1;
		const bool bCanInvite = (Snapshot.PartyId == 0) || (Snapshot.bIsPartyLeader && TotalPartySize < OutpostQuestRules::MaxPartySize);
		AOutpostPlayerState* BestOtherPS = nullptr;
		if (Snapshot.bAlive && !bUiOrDialogOpen && bCanInvite && LocalPC && Player && GetWorld())
		{
			const FVector EyeLoc = PlayerPos + FVector(0.f, 0.f, 60.f);
			const FVector ViewDir = LocalPC->GetControlRotation().Vector().GetSafeNormal();
			float BestDot = 0.90f;
			for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
			{
				const AOutpostCharacter* Other = *It;
				if (!Other || Other == Player || !Other->IsAlive())
				{
					continue;
				}
				AOutpostPlayerState* OtherPS = AOutpostPlayerState::FromPawn(Other);
				if (!OtherPS || OtherPS->GetPartyId() > 0)
				{
					continue;
				}
				const FVector TargetEye = Other->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				const FVector Delta = (Other->GetActorLocation() + FVector(0.f, 0.f, 40.f)) - EyeLoc;
				const float Dist = Delta.Size();
				if (Dist < 10.f || Dist > OutpostQuestRules::PartyInviteRangeCm)
				{
					continue;
				}
				const float Dot = FVector::DotProduct(ViewDir, Delta / Dist);
				if (Dot < BestDot)
				{
					continue;
				}
				FCollisionQueryParams LosParams(SCENE_QUERY_STAT(OutpostHudPartyInviteLOS), false);
				LosParams.AddIgnoredActor(Player);
				LosParams.AddIgnoredActor(Other);
				FHitResult LosHit;
				if (GetWorld()->LineTraceSingleByChannel(LosHit, EyeLoc, TargetEye, ECC_Visibility, LosParams))
				{
					continue;
				}
				BestDot = Dot;
				BestOtherPS = OtherPS;
			}
		}

		if (BestOtherPS)
		{
			if (LookedAtInviteTargetPS.Get() == BestOtherPS)
			{
				LookedAtInviteSeconds += FMath::Max(0.f, DeltaSeconds);
			}
			else
			{
				LookedAtInviteTargetPS = BestOtherPS;
				LookedAtInviteSeconds = 0.f;
			}
			if (LookedAtInviteSeconds >= OutpostQuestRules::PartyInviteLookAtSeconds)
			{
				ReadyInviteTargetPS = BestOtherPS;
				Snapshot.bHasPartyInvitePrompt = true;
				Snapshot.PartyInviteKeyLabel = FormatPartyKey(TEXT("PartyInvite"), TEXT("P"), TEXT("LB + Up"));
				Snapshot.PartyInviteTargetName = bStreamHideNames
					? TEXT("Spare")
					: UOutpostQuestSubsystem::SanitizePlayerDisplayName(
						BestOtherPS->GetPlayerName(),
						FMath::Max(1, BestOtherPS->GetPlayerId()));
			}
		}
		else
		{
			LookedAtInviteTargetPS.Reset();
			LookedAtInviteSeconds = 0.f;
		}
	}

	// 3b. Top-center Boss bar (H2 The Porter / H8 Brood Mother) + bright paper attack announcement card
	//     Populated from the single AOutpostEnemy pass above (HW1 P11).
	Snapshot.bHasBoss = false;
	Snapshot.BossKind = EOutpostBossKind::None;
	Snapshot.BossName.Empty();
	Snapshot.bBossHasAnnouncement = false;
	Snapshot.BossAnnouncementTitle.Empty();
	Snapshot.BossAnnouncementDetail.Empty();
	if (BestBossEnemy && BestBossComp)
	{
		Snapshot.bHasBoss = true;
		Snapshot.BossKind = BestBossComp->GetBossKind();
		Snapshot.BossName = OutpostHudLayout::ResolveBossDisplayName(Snapshot.BossKind, bGerman);
		Snapshot.BossHealth = BestBossEnemy->GetHealth();
		Snapshot.BossMaxHealth = FMath::Max(1.f, BestBossEnemy->GetMaxHealth());
		Snapshot.BossPhase = FMath::Max(1, static_cast<int32>(BestBossComp->GetBossState().ActivePhaseNumber));
		Snapshot.bBossHasAnnouncement = OutpostHudLayout::ResolveBossAnnouncement(
			Snapshot.BossKind,
			BestBossComp->GetBossAction(),
			bGerman,
			Snapshot.BossAnnouncementTitle,
			Snapshot.BossAnnouncementDetail);
	}

	// 3c. H7 Wave status banner (warning / active wave / breaches / retry countdown)
	Snapshot.bHasWaveBanner = false;
	Snapshot.WaveBannerText.Empty();
	Snapshot.WaveSubText.Empty();
	if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(GetWorld()))
	{
		Snapshot.bHasWaveBanner = OutpostHudLayout::FormatWaveStatusText(
			QuestState->GetWaveState(),
			bGerman,
			Snapshot.WaveBannerText,
			Snapshot.WaveSubText,
			Snapshot.bWaveWarning,
			Snapshot.bWaveFailed);
	}

	// 3d. One-time contextual onboarding hints for a new player's first minutes (non-blocking, toggleable, live device key)
	Snapshot.bHasOnboardingHint = false;
	Snapshot.OnboardingKeyLabel.Empty();
	Snapshot.OnboardingActionText.Empty();
	Snapshot.OnboardingAlpha = 0.f;
	{
		UOutpostSettings* SettingsMut = UOutpostSettings::Get(this);
		const bool bHintsEnabled = !SettingsMut || SettingsMut->AreControlHintsEnabled();
		const UOutpostInputRouter* Router = UOutpostInputRouter::Get(this);

		if (bHintsEnabled && Snapshot.bAlive && !Snapshot.bHideCombatHud && !bWorldMapOpen && !bEndingScreenOpen && !bInMainMenu && Player)
		{
			// Dismiss hints early as soon as the player naturally performs the action!
			const float Speed2D = Player->GetVelocity().Size2D();
			if (Speed2D > 45.f || (Router && Router->GetCombinedMoveInput().SizeSquared() > 0.04f))
			{
				bHasObservedInitialMove = true;
				OnboardingHints.DismissIfMatches(EOutpostOnboardingHint::Move, SettingsMut);
			}
			if (Player->IsLookingThroughSight() || (Router && Router->IsActionActive(FName(TEXT("Aim")))))
			{
				OnboardingHints.DismissIfMatches(EOutpostOnboardingHint::Aim, SettingsMut);
			}
			if (RealDodgeCharge < 0.95f || (Router && Router->IsActionActive(FName(TEXT("Dodge")))))
			{
				OnboardingHints.DismissIfMatches(EOutpostOnboardingHint::Dodge, SettingsMut);
			}
			if (LastObservedWeaponIndex != INDEX_NONE && LastObservedWeaponIndex != ActiveWeaponIdx)
			{
				OnboardingHints.DismissIfMatches(EOutpostOnboardingHint::SwapWeapon, SettingsMut);
			}
			LastObservedWeaponIndex = ActiveWeaponIdx;

			// Context triggers (prioritized: immediate world context -> combat reactions -> basic movement)
			const bool bNearLadder = Player->CanMountNearbyLadder() || Player->IsClimbing();
			const UOutpostQuestData* QuestData = UOutpostQuestData::Find(this);
			FString DummyCrateLabel;
			const bool bNearCrate = OutpostHudLayout::FindSupplyCratePromptInRange(
				QuestData,
				bUseAuthorityQuestSub ? UOutpostQuestSubsystem::Find(GetWorld()) : nullptr,
				PlayerPos,
				bGerman,
				DummyCrateLabel,
				LocalPlayerKey,
				bHasLocalSummary ? &LocalSummary : nullptr,
				AOutpostQuestState::Find(GetWorld()));
			const bool bNearRepair = Snapshot.bHasInteractPrompt && (
				Snapshot.InteractActionText.Contains(TEXT("Repair"), ESearchCase::IgnoreCase)
				|| Snapshot.InteractActionText.Contains(TEXT("Fix"), ESearchCase::IgnoreCase)
				|| Snapshot.InteractActionText.Contains(TEXT("Restart"), ESearchCase::IgnoreCase)
				|| Snapshot.InteractActionText.Contains(TEXT("reparieren"), ESearchCase::IgnoreCase)
				|| Snapshot.InteractActionText.Contains(TEXT("in Gang"), ESearchCase::IgnoreCase));

			if (bNearLadder)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::Ladder, bHintsEnabled, SettingsMut);
			}
			else if (bNearCrate)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::SupplyCrate, bHintsEnabled, SettingsMut);
			}
			else if (bNearRepair)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::Repair, bHintsEnabled, SettingsMut);
			}
			else if (Snapshot.bHasInteractPrompt)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::Pickup, bHintsEnabled, SettingsMut);
			}
			else if (Snapshot.HurtAge < 2.5f || Snapshot.bLowHealth)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::Dodge, bHintsEnabled, SettingsMut);
			}
			else if (!bHasObservedInitialMove)
			{
				OnboardingHints.TryShowHint(EOutpostOnboardingHint::Move, bHintsEnabled, SettingsMut);
			}
			else if (Snapshot.HitMarkAge < 5.f || Snapshot.Magazine < Snapshot.MagazineCapacity || Snapshot.bHasBoss || Snapshot.bHasWaveBanner)
			{
				if (!OnboardingHints.TryShowHint(EOutpostOnboardingHint::Aim, bHintsEnabled, SettingsMut))
				{
					OnboardingHints.TryShowHint(EOutpostOnboardingHint::SwapWeapon, bHintsEnabled, SettingsMut);
				}
			}

			OnboardingHints.Tick(DeltaSeconds, bHintsEnabled, SettingsMut);
			if (OnboardingHints.ActiveHint != EOutpostOnboardingHint::None)
			{
				if (OutpostHudLayout::FormatOnboardingHint(
					OnboardingHints.ActiveHint,
					Snapshot.bUsingGamepad,
					bGerman,
					SettingsMut,
					Snapshot.OnboardingKeyLabel,
					Snapshot.OnboardingActionText))
				{
					Snapshot.bHasOnboardingHint = true;
					Snapshot.OnboardingAlpha = OnboardingHints.GetAlpha();
				}
			}
		}
		else if (!bHintsEnabled)
		{
			OnboardingHints.Tick(DeltaSeconds, false, SettingsMut);
		}
	}

	// 5. Goggles (N / D-Up) and Device (G / D-Down) indicators in "Linie" — strictly hidden unless an active/usable item is equipped
	// ("nachtsicht", "laterne", "puppe", "funk"; passive "staubbrille" never appears in the HUD).
	Snapshot.GogglesGadget = FOutpostHudGadgetSnapshot();
	Snapshot.DeviceGadget = FOutpostHudGadgetSnapshot();
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(PlayerOwner))
	{
		const UOutpostSettings* Settings = UOutpostSettings::Get(this);
		auto ResolveKeyStr = [Settings, bPad = Snapshot.bUsingGamepad](const TCHAR* ActionName, const TCHAR* KbFallback, const TCHAR* PadFallback) -> FString
		{
			if (Settings)
			{
				FOutpostActionBinding B;
				const EOutpostInputDevice Dev = bPad ? EOutpostInputDevice::Controller : EOutpostInputDevice::KeyboardMouse;
				if (Settings->FindBinding(Dev, ActionName, B) && B.IsBound())
				{
					return OutpostSettingsRules::FormatKeyLabel(B.PrimaryKey, bPad, Settings->GetData().ButtonLabels);
				}
			}
			return FString(bPad ? PadFallback : KbFallback);
		};

		const FOutpostItemInstance* EquippedGoggles = Inv->GetEquippedItem(EOutpostEquipSlot::Goggles);
		const FName GogglesDefId = EquippedGoggles ? EquippedGoggles->DefId : NAME_None;
		if (GogglesDefId != LastGogglesDefId)
		{
			LastGogglesDefId = GogglesDefId;
			bGogglesActive = false;
		}
		if (OutpostHudLayout::ShouldShowGadgetInHud(GogglesDefId))
		{
			Snapshot.GogglesGadget.bVisible = true;
			Snapshot.GogglesGadget.bActive = bGogglesActive;
			Snapshot.GogglesGadget.CooldownSeconds = 0.f;
			Snapshot.GogglesGadget.IconName = OutpostHudLayout::ResolveGadgetIconName(GogglesDefId);
			Snapshot.GogglesGadget.KeyLabel = ResolveKeyStr(TEXT("Goggles"), TEXT("N"), TEXT("D-Up"));
		}

		const FOutpostItemInstance* EquippedDevice = Inv->GetEquippedItem(EOutpostEquipSlot::Device);
		const FName DeviceDefId = EquippedDevice ? EquippedDevice->DefId : NAME_None;
		if (DeviceDefId != LastDeviceDefId)
		{
			LastDeviceDefId = DeviceDefId;
			bDeviceActive = false;
			DeviceCooldownSeconds = 0.f;
		}
		if (OutpostHudLayout::ShouldShowGadgetInHud(DeviceDefId))
		{
			Snapshot.DeviceGadget.bVisible = true;
			Snapshot.DeviceGadget.bActive = bDeviceActive;
			Snapshot.DeviceGadget.CooldownSeconds = DeviceCooldownSeconds;
			if (!DeviceDefId.IsNone() && DeviceDefId.ToString().StartsWith(TEXT("drone_")))
			{
				if (const AOutpostCharacter* Char = PlayerOwner ? Cast<AOutpostCharacter>(PlayerOwner->GetPawn()) : nullptr)
				{
					if (const UOutpostCompanionDroneSubsystem* DroneSys = UOutpostCompanionDroneSubsystem::Find(this))
					{
						// Stand8 P5b: Remember local companion drone instead of scanning all drones every frame.
						AOutpostCompanionDrone* LiveDrone = CachedLocalCompanionDrone.Get();
						if (!IsValid(LiveDrone) || LiveDrone->GetOwnerCharacter() != Char)
						{
							CachedLocalCompanionDrone.Reset();
							CachedCompanionLookupTimer += FMath::Clamp(DeltaSeconds, 0.f, 1.f);
							if (CachedCompanionLookupTimer >= 0.25f)
							{
								CachedCompanionLookupTimer = 0.f;
								LiveDrone = DroneSys->FindCompanionForCharacter(Char);
								CachedLocalCompanionDrone = LiveDrone;
							}
							else
							{
								LiveDrone = nullptr;
							}
						}
						else
						{
							CachedCompanionLookupTimer = 0.25f;
						}
						Snapshot.DeviceGadget.bActive = LiveDrone != nullptr && LiveDrone->IsFeatureActive() && !LiveDrone->IsParked();
						Snapshot.DeviceGadget.CooldownSeconds = DroneSys->GetRemainingCooldownSeconds(Char);
					}
				}
			}
			else
			{
				CachedLocalCompanionDrone.Reset();
				CachedCompanionLookupTimer = 0.25f;
			}
			Snapshot.DeviceGadget.IconName = OutpostHudLayout::ResolveGadgetIconName(DeviceDefId);
			Snapshot.DeviceGadget.KeyLabel = ResolveKeyStr(TEXT("Device"), TEXT("G"), TEXT("D-Down"));
		}
	}
	if (const UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		Snapshot.bShowEverythingHeld = Router->IsActionActive(FName(TEXT("ShowEverything")));
	}
	else
	{
		Snapshot.bShowEverythingHeld = false;
	}

	// Accessibility visual cues for important sounds (enemy telegraphs, bell, incoming hits, low health)
	UOutpostAudio::GetActiveVisualCues(this, Snapshot.VisualAudioCues);

#if !UE_BUILD_SHIPPING
	Snapshot.bShowPerfOverlay = false;
	if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(this); Quality && Quality->IsPerfOverlayVisible())
	{
		Snapshot.bShowPerfOverlay = true;
		Snapshot.PerfSummary = Quality->GetCurrentPerfSummary();
	}
#endif

	// Debug readout (only shown when outpost.HudDebug 1)
	Snapshot.bShowDebug = CVarHudDebug.GetValueOnGameThread() != 0;
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / DeltaSeconds, 0.05f);
	Snapshot.SmoothedFps = SmoothedFps;
	Snapshot.PingMs = (PlayerOwner && PlayerOwner->PlayerState) ? PlayerOwner->PlayerState->GetPingInMilliseconds() : 0.f;
	Snapshot.MouseSensitivity = Player->GetSensitivity();
	Snapshot.Kills = Player->GetKills();
}
