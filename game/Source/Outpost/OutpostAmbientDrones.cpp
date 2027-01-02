#include "OutpostAmbientDrones.h"

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostEndingUi.h"
#include "OutpostEnemyRules.h"
#include "OutpostGameMode.h"
#include "OutpostQuality.h"
#include "OutpostQuest.h"
#include "OutpostScene.h"
#include "OutpostShapes.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAmbientDronesEnable(
		TEXT("outpost.AmbientDrones.Enable"),
		1,
		TEXT("1 (default): enable deterministic ambient background drone traffic per drohnen.md; 0: disable all ambient drones"));

	TAutoConsoleVariable<int32> CVarAmbientDronesForceUnlock(
		TEXT("outpost.AmbientDrones.ForceUnlock"),
		0,
		TEXT("0 (default): follow story unlock stage (Ruine=0, Vorposten=1, Fertig=2); 1 or 2: force unlock stage for inspection"));

	TAutoConsoleVariable<int32> CVarAmbientDronesForceDay(
		TEXT("outpost.AmbientDrones.ForceDay"),
		-1,
		TEXT("-1 (default): derive game day from server time; >= 0: force specific game day (e.g. to inspect horizon giant)"));

	constexpr int32 MaxTotalActivePlanFlights = 18;

	const TArray<FName>& GetSortedNearHullIds()
	{
		static const TArray<FName> Ids = {
			FName(TEXT("D03_Lamplighter")),
			FName(TEXT("D04_PennyPost")),
			FName(TEXT("D12_Watchbill")),
			FName(TEXT("D15_Towline"))
		};
		return Ids;
	}

	const TArray<FName>& GetSortedFarHullIds()
	{
		static const TArray<FName> Ids = {
			FName(TEXT("D09_Longhand")),
			FName(TEXT("D10_Skim")),
			FName(TEXT("D15_Towline")),
			FName(TEXT("D23_Loom"))
		};
		return Ids;
	}

	const TArray<FName>& GetSortedHorizonHullIds()
	{
		static const TArray<FName> Ids = {
			FName(TEXT("H01_Portal18m")),
			FName(TEXT("H02_Wing32m"))
		};
		return Ids;
	}

	const TArray<FName>& GetSortedCargoIds()
	{
		static const TArray<FName> Ids = {
			FName(TEXT("cargo_crate")),
			FName(TEXT("cargo_ore_pod")),
			FName(TEXT("cargo_pipes"))
		};
		return Ids;
	}

	const TArray<FName>& GetSortedPaintIds()
	{
		static const TArray<FName> Ids = {
			FName(TEXT("paint_brass_post")),
			FName(TEXT("paint_olive_field")),
			FName(TEXT("paint_slate_cargo"))
		};
		return Ids;
	}

	int32 MakeStableFlightId(int32 GameDay, FName RouteId, int32 WindowIndex, int32 FormationSlot)
	{
		const FString Key = FString::Printf(TEXT("%d/%s/%d/%d"), GameDay, *RouteId.ToString(), WindowIndex, FormationSlot);
		const uint32 Hash = OutpostAmbientDroneRules::ComputePlanCrc32(Key);
		const int32 Positive = static_cast<int32>(Hash & 0x7FFFFFFFu);
		return Positive == 0 ? 1 : Positive;
	}
}

// ============================================================================
// OutpostAmbientDroneRules
// ============================================================================

namespace OutpostAmbientDroneRules
{
	FString BuildPlanSeedString(const FString& MapKey, int32 GameDay, FName RouteId, int32 WindowIndex, const TCHAR* Suffix)
	{
		return FString::Printf(
			TEXT("%s/%d/%s/%d/%s"),
			*MapKey,
			GameDay,
			*RouteId.ToString(),
			WindowIndex,
			Suffix ? Suffix : TEXT(""));
	}

	uint32 ComputePlanCrc32(const FString& SeedString)
	{
		const FTCHARToUTF8 Utf8(*SeedString);
		return FCrc::MemCrc32(Utf8.Get(), Utf8.Length(), 0);
	}

	FName SelectDeterministicId(
		const FString& MapKey,
		int32 GameDay,
		FName RouteId,
		int32 WindowIndex,
		const TCHAR* Suffix,
		const TArray<FName>& ValidIds)
	{
		if (ValidIds.IsEmpty())
		{
			return NAME_None;
		}
		TArray<FName> Sorted = ValidIds;
		Sorted.Sort([](const FName& A, const FName& B)
		{
			return A.LexicalLess(B);
		});
		const FString Seed = BuildPlanSeedString(MapKey, GameDay, RouteId, WindowIndex, Suffix);
		const uint32 Crc = ComputePlanCrc32(Seed);
		const int32 Index = static_cast<int32>(Crc % static_cast<uint32>(Sorted.Num()));
		return Sorted[Index];
	}

	bool IsHorizonGiantAllowedForDay(const FString& MapKey, int32 GameDay)
	{
		const FString Seed = BuildPlanSeedString(MapKey, GameDay, FName(TEXT("horizont")), 0, TEXT("horizont"));
		return (ComputePlanCrc32(Seed) % HorizonGiantDayModulus) == 0u;
	}

	const TArray<FOutpostAmbientRouteDef>& GetDefaultClemencyRoutes()
	{
		static const TArray<FOutpostAmbientRouteDef> Routes = []()
		{
			TArray<FOutpostAmbientRouteDef> R;

			// 1. Post Relief wall inspection / watch loop (after last door + A2; watch loop after Great Wave).
			// Coordinates derived from graybox.json: Nordtor [-3800,-6200,400], A2 [6500,-4600,0], Hof [1100,-1700,0].
			{
				FOutpostAmbientRouteDef Wall;
				Wall.RouteId = FName(TEXT("post_relief_wall"));
				Wall.MinUnlockStage = 1;
				Wall.bIsFar = false;
				Wall.bIsHorizonGiant = false;
				Wall.bHasOutboundCargoReturnEmpty = false;
				Wall.WindowPhaseOffsetSeconds = 0.f;
				Wall.FlightDurationSeconds = 155.f;
				Wall.Stage1FormationCount = 1;
				Wall.Stage2FormationCount = 1;
				Wall.FormationLateralSpacingCm = 360.f;
				Wall.FormationVerticalSpacingCm = 90.f;
				Wall.FormationTimeSpacingSeconds = 2.5f;
				Wall.Waypoints = {
					FVector(-3200.f, -5400.f, 920.f),
					FVector(-3800.f, -6400.f, 960.f),
					FVector(1600.f, -5800.f, 1020.f),
					FVector(5400.f, -4400.f, 980.f),
					FVector(2400.f, -900.f, 950.f),
					FVector(-3200.f, -5400.f, 920.f)
				};
				R.Add(MoveTemp(Wall));
			}

			// 2. Gratitude Road crane freight: picks up cargo near forecourt crane, follows road over ridge, returns empty.
			// Coordinates derived from graybox.json: Vorplatz [-3800,-8400,0], A1 [-5500,-11300,196], Soft Landing [-3800,-21200,800].
			{
				FOutpostAmbientRouteDef Crane;
				Crane.RouteId = FName(TEXT("gratitude_road_crane"));
				Crane.MinUnlockStage = 2;
				Crane.bIsFar = false;
				Crane.bIsHorizonGiant = false;
				Crane.bHasOutboundCargoReturnEmpty = true;
				Crane.WindowPhaseOffsetSeconds = 60.f;
				Crane.FlightDurationSeconds = 150.f;
				Crane.Stage1FormationCount = 0;
				Crane.Stage2FormationCount = 2; // Two-drone crane pair in settled areas per drohnen.md
				Crane.FormationLateralSpacingCm = 460.f;
				Crane.FormationVerticalSpacingCm = 120.f;
				Crane.FormationTimeSpacingSeconds = 3.2f;
				Crane.Waypoints = {
					FVector(-4600.f, -9200.f, 1180.f),
					FVector(-5800.f, -12800.f, 1300.f),
					FVector(-6200.f, -17000.f, 1400.f),
					FVector(-5400.f, -22800.f, 1520.f)
				};
				R.Add(MoveTemp(Crane));
			}

			// 3. High ridge distant ferry (far silhouette only, staggered threes in calm settled areas).
			{
				FOutpostAmbientRouteDef Ridge;
				Ridge.RouteId = FName(TEXT("ridge_ferry"));
				Ridge.MinUnlockStage = 1;
				Ridge.bIsFar = true;
				Ridge.bIsHorizonGiant = false;
				Ridge.bHasOutboundCargoReturnEmpty = false;
				Ridge.WindowPhaseOffsetSeconds = 120.f;
				Ridge.FlightDurationSeconds = 165.f;
				Ridge.Stage1FormationCount = 1;
				Ridge.Stage2FormationCount = 3; // Staggered trio over the ridge
				Ridge.FormationLateralSpacingCm = 750.f;
				Ridge.FormationVerticalSpacingCm = 180.f;
				Ridge.FormationTimeSpacingSeconds = 3.0f;
				Ridge.Waypoints = {
					FVector(-18500.f, -19500.f, 3050.f),
					FVector(-7500.f, -20500.f, 3180.f),
					FVector(6500.f, -19000.f, 3220.f),
					FVector(19000.f, -16500.f, 3100.f)
				};
				R.Add(MoveTemp(Ridge));
			}

			// 4. High clouds horizon giant: route "horizont", window 0, 1 in 10 game days, 25 s crossing, far silhouette only.
			{
				FOutpostAmbientRouteDef Horizon;
				Horizon.RouteId = FName(TEXT("horizont"));
				Horizon.MinUnlockStage = 1;
				Horizon.bIsFar = true;
				Horizon.bIsHorizonGiant = true;
				Horizon.bHasOutboundCargoReturnEmpty = false;
				Horizon.WindowPhaseOffsetSeconds = 30.f;
				Horizon.FlightDurationSeconds = HorizonGiantDurationSeconds;
				Horizon.Stage1FormationCount = 1;
				Horizon.Stage2FormationCount = 1;
				Horizon.FormationLateralSpacingCm = 0.f;
				Horizon.FormationVerticalSpacingCm = 0.f;
				Horizon.FormationTimeSpacingSeconds = 0.f;
				Horizon.Waypoints = {
					FVector(-42000.f, -38000.f, 6400.f),
					FVector(0.f, -40500.f, 6500.f),
					FVector(42000.f, -38000.f, 6400.f)
				};
				R.Add(MoveTemp(Horizon));
			}

			return R;
		}();
		return Routes;
	}

	const FOutpostAmbientRouteDef* FindRouteDef(FName RouteId)
	{
		for (const FOutpostAmbientRouteDef& Route : GetDefaultClemencyRoutes())
		{
			if (Route.RouteId == RouteId)
			{
				return &Route;
			}
		}
		return nullptr;
	}

	FOutpostAmbientTrafficBudget EvaluateTrafficBudget(
		uint8 UnlockStage,
		bool bTrafficSuppressedGlobally,
		bool bViewerInNest,
		bool bViewerInNormalCombat,
		int32 QualityTierIndex)
	{
		FOutpostAmbientTrafficBudget Budget;
		if (UnlockStage == 0 || bTrafficSuppressedGlobally || bViewerInNest)
		{
			return Budget; // Strictly 0 near / 0 far in Nest, wave, boss, roof ending, or before unlock.
		}

		if (bViewerInNormalCombat)
		{
			// drohnen.md: "Im normalen Kampf höchstens ein naher und ein ferner Flug."
			Budget.MaxNear = 1;
			Budget.MaxFar = 1;
			Budget.bAllowHorizonGiant = false;
			return Budget;
		}

		if (UnlockStage == 1)
		{
			// drohnen.md: "Die ersten Flüge nach der Befreiung bleiben einzeln."
			Budget.MaxNear = 1;
			Budget.MaxFar = 2;
			Budget.bAllowHorizonGiant = true;
		}
		else
		{
			// drohnen.md: "drei nahe und sechs bis zehn ferne Maschinen pro Sichtbereich"
			Budget.MaxNear = 3;
			Budget.MaxFar = 8;
			Budget.bAllowHorizonGiant = true;
		}

		// Quality tier cap (Low tier keeps visuals light without altering the shared server plan).
		if (QualityTierIndex <= 0)
		{
			Budget.MaxNear = FMath::Min(Budget.MaxNear, 1);
			Budget.MaxFar = FMath::Min(Budget.MaxFar, 2);
		}
		return Budget;
	}

	void BuildScheduledFlightsForWindow(
		const FString& MapKey,
		int32 GameDay,
		const FOutpostAmbientRouteDef& Route,
		int32 WindowIndex,
		double WindowStartServerTime,
		uint8 UnlockStage,
		TArray<FOutpostAmbientDroneFlightState>& OutFlights)
	{
		if (UnlockStage < Route.MinUnlockStage)
		{
			return;
		}

		if (Route.bIsHorizonGiant)
		{
			// Fixed rule: route "horizont", window 0, at most once per game day, CRC32 % 10 == 0.
			if (WindowIndex != 0 || !IsHorizonGiantAllowedForDay(MapKey, GameDay))
			{
				return;
			}
			const FName Hull = SelectDeterministicId(MapKey, GameDay, Route.RouteId, 0, TEXT("rumpf"), GetSortedHorizonHullIds());
			const FName Cargo = SelectDeterministicId(MapKey, GameDay, Route.RouteId, 0, TEXT("last"), GetSortedCargoIds());
			const FName Paint = SelectDeterministicId(MapKey, GameDay, Route.RouteId, 0, TEXT("lack"), GetSortedPaintIds());

			FOutpostAmbientDroneFlightState F;
			F.FlightId = MakeStableFlightId(GameDay, Route.RouteId, 0, 0);
			F.RouteId = Route.RouteId;
			F.GameDay = GameDay;
			F.WindowIndex = 0;
			F.FormationSlot = 0;
			F.HullId = Hull;
			F.CargoId = Cargo;
			F.PaintId = Paint;
			F.StartTimeSeconds = WindowStartServerTime;
			F.DurationSeconds = HorizonGiantDurationSeconds;
			F.bCarryingCargo = true;
			F.bReturnTripEmpty = false;
			F.bIsFar = true;
			F.bIsHorizonGiant = true;
			F.VisualKind = (Hull == FName(TEXT("H02_Wing32m")))
				? EOutpostAmbientDroneVisualKind::HorizonWing32m
				: EOutpostAmbientDroneVisualKind::HorizonPortal18m;
			OutFlights.Add(MoveTemp(F));
			return;
		}

		const int32 Count = (UnlockStage >= 2) ? Route.Stage2FormationCount : Route.Stage1FormationCount;
		if (Count <= 0)
		{
			return;
		}

		const TArray<FName>& HullPool = Route.bIsFar ? GetSortedFarHullIds() : GetSortedNearHullIds();
		const FName BaseHull = SelectDeterministicId(MapKey, GameDay, Route.RouteId, WindowIndex, TEXT("rumpf"), HullPool);
		// D15_Towline currently ships only cargo_ore_pod (outbound) and empty (return) in himmel.json;
		// pick cargo_ore_pod deterministically for Towline across all clients until cargo_crate/cargo_pipes exist.
		const FName BaseCargo = (BaseHull == FName(TEXT("D15_Towline")))
			? FName(TEXT("cargo_ore_pod"))
			: SelectDeterministicId(MapKey, GameDay, Route.RouteId, WindowIndex, TEXT("last"), GetSortedCargoIds());
		const FName BasePaint = SelectDeterministicId(MapKey, GameDay, Route.RouteId, WindowIndex, TEXT("lack"), GetSortedPaintIds());

		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			FOutpostAmbientDroneFlightState F;
			F.FlightId = MakeStableFlightId(GameDay, Route.RouteId, WindowIndex, Slot);
			F.RouteId = Route.RouteId;
			F.GameDay = GameDay;
			F.WindowIndex = WindowIndex;
			F.FormationSlot = Slot;
			F.HullId = BaseHull;
			F.CargoId = BaseCargo;
			F.PaintId = BasePaint;
			F.StartTimeSeconds = WindowStartServerTime;
			F.DurationSeconds = Route.FlightDurationSeconds;
			F.bCarryingCargo = Route.bHasOutboundCargoReturnEmpty || Route.bIsFar;
			F.bReturnTripEmpty = Route.bHasOutboundCargoReturnEmpty;
			F.bIsFar = Route.bIsFar;
			F.bIsHorizonGiant = false;
			F.VisualKind = Route.bIsFar
				? EOutpostAmbientDroneVisualKind::FarRing
				: EOutpostAmbientDroneVisualKind::NearPlaceholder;

			// Fixed deterministic side/height/time stagger for multi-drone groups.
			const float CenteredSlot = static_cast<float>(Slot) - 0.5f * static_cast<float>(Count - 1);
			F.LateralOffsetCm = CenteredSlot * Route.FormationLateralSpacingCm;
			F.VerticalOffsetCm = static_cast<float>(Slot % 2) * Route.FormationVerticalSpacingCm;
			F.TimeOffsetSeconds = static_cast<float>(Slot) * Route.FormationTimeSpacingSeconds;
			OutFlights.Add(MoveTemp(F));
		}
	}

	FOutpostAmbientFlightSample EvaluateFlightTransform(const FOutpostAmbientDroneFlightState& Flight, double ServerTimeSeconds)
	{
		FOutpostAmbientFlightSample Sample;
		const FOutpostAmbientRouteDef* Route = FindRouteDef(Flight.RouteId);
		if (!Route || Route->Waypoints.Num() < 2 || Flight.DurationSeconds <= 0.1f)
		{
			return Sample;
		}

		const double LocalElapsed = ServerTimeSeconds - (Flight.StartTimeSeconds + static_cast<double>(Flight.TimeOffsetSeconds));
		if (LocalElapsed < 0.0 || LocalElapsed > static_cast<double>(Flight.DurationSeconds))
		{
			return Sample;
		}

		const float RawAlpha = FMath::Clamp(static_cast<float>(LocalElapsed / static_cast<double>(Flight.DurationSeconds)), 0.f, 1.f);
		Sample.NormalizedProgress = RawAlpha;

		// For outbound-cargo / empty-return routes (Gratitude Road crane), first half is outbound loaded, second half returns empty.
		float PathAlpha = RawAlpha;
		bool bOnReturnLeg = false;
		if (Flight.bReturnTripEmpty)
		{
			if (RawAlpha <= 0.5f)
			{
				PathAlpha = RawAlpha * 2.f;
				bOnReturnLeg = false;
			}
			else
			{
				PathAlpha = FMath::Clamp((1.f - RawAlpha) * 2.f, 0.f, 1.f);
				bOnReturnLeg = true;
			}
		}

		// Compute cumulative polyline arc length for constant horizontal speed.
		const TArray<FVector>& Pts = Route->Waypoints;
		TArray<float> CumLen;
		CumLen.Reserve(Pts.Num());
		CumLen.Add(0.f);
		float TotalLen = 0.f;
		for (int32 i = 1; i < Pts.Num(); ++i)
		{
			TotalLen += static_cast<float>(FVector::Dist(Pts[i - 1], Pts[i]));
			CumLen.Add(TotalLen);
		}
		if (TotalLen <= KINDA_SMALL_NUMBER)
		{
			return Sample;
		}

		const float TargetDist = PathAlpha * TotalLen;
		int32 SegIdx = 0;
		for (int32 i = 1; i < CumLen.Num(); ++i)
		{
			if (TargetDist <= CumLen[i] || i == CumLen.Num() - 1)
			{
				SegIdx = i - 1;
				break;
			}
		}

		const float SegStart = CumLen[SegIdx];
		const float SegLen = FMath::Max(KINDA_SMALL_NUMBER, CumLen[SegIdx + 1] - SegStart);
		const float SegT = FMath::Clamp((TargetDist - SegStart) / SegLen, 0.f, 1.f);

		const FVector P0 = Pts[SegIdx];
		const FVector P1 = Pts[SegIdx + 1];
		FVector Pos = FMath::Lerp(P0, P1, SegT);

		FVector Forward = (bOnReturnLeg ? (P0 - P1) : (P1 - P0)).GetSafeNormal2D();
		if (Forward.IsNearlyZero())
		{
			Forward = FVector::ForwardVector;
		}
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

		Pos += Right * Flight.LateralOffsetCm;
		Pos.Z = FMath::Max(MinFlightClearanceZCm, Pos.Z + Flight.VerticalOffsetCm);

		// Subtle horizontal cruise bob (never a dive toward players).
		const float GentleHoverCm = Flight.bIsHorizonGiant ? 0.f : (14.f * FMath::Sin(static_cast<float>(LocalElapsed) * 0.9f + static_cast<float>(Flight.FormationSlot)));
		Pos.Z += GentleHoverCm;

		Sample.bVisible = true;
		Sample.Location = Pos;
		Sample.Rotation = Forward.Rotation();
		Sample.bShowingCargo = Flight.bCarryingCargo && !bOnReturnLeg;
		return Sample;
	}

	bool ParseSkyCatalogFile(const FString& FilePath, FOutpostSkyCatalog& OutCatalog, FString* OutError)
	{
		OutCatalog = FOutpostSkyCatalog();
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read sky catalog '%s'"), *FilePath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *FilePath); }
			return false;
		}

		auto ReadVec3 = [](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FVector& OutVec) -> bool
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr && Arr->Num() >= 3)
			{
				OutVec = FVector(
					static_cast<float>((*Arr)[0]->AsNumber()),
					static_cast<float>((*Arr)[1]->AsNumber()),
					static_cast<float>((*Arr)[2]->AsNumber()));
				return true;
			}
			return false;
		};
		auto ReadRgb = [](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FLinearColor& OutColor) -> bool
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr && Arr->Num() >= 3)
			{
				OutColor = FLinearColor(
					static_cast<float>((*Arr)[0]->AsNumber()),
					static_cast<float>((*Arr)[1]->AsNumber()),
					static_cast<float>((*Arr)[2]->AsNumber()),
					1.f);
				return true;
			}
			return false;
		};

		double SchemaNum = 1.0;
		if (Root->TryGetNumberField(TEXT("schema"), SchemaNum))
		{
			OutCatalog.Schema = static_cast<int32>(SchemaNum);
		}
		Root->TryGetStringField(TEXT("material"), OutCatalog.MaterialName);
		Root->TryGetStringField(TEXT("color_attribute"), OutCatalog.ColorAttribute);
		ReadRgb(Root, TEXT("light_rgb_linear"), OutCatalog.LightRgbLinear);
		bool bShadows = false;
		if (Root->TryGetBoolField(TEXT("cast_shadows"), bShadows))
		{
			OutCatalog.bCastShadows = bShadows;
		}

		const TArray<TSharedPtr<FJsonValue>>* MeshesArr = nullptr;
		if (!Root->TryGetArrayField(TEXT("meshes"), MeshesArr) || !MeshesArr || MeshesArr->IsEmpty())
		{
			if (OutError) { *OutError = TEXT("Sky catalog has no meshes array"); }
			return false;
		}

		for (const TSharedPtr<FJsonValue>& Val : *MeshesArr)
		{
			const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(ObjPtr) || !ObjPtr || !ObjPtr->IsValid())
			{
				continue;
			}
			const TSharedPtr<FJsonObject>& Obj = *ObjPtr;
			FString IdStr;
			if (!Obj->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
			{
				continue;
			}
			FOutpostSkyMeshEntry Entry;
			Entry.Id = FName(*IdStr);
			FString CargoStr;
			if (Obj->TryGetStringField(TEXT("cargo"), CargoStr) && !CargoStr.IsEmpty())
			{
				Entry.Cargo = FName(*CargoStr);
			}
			if (!Obj->TryGetStringField(TEXT("mesh"), Entry.RelativeMeshPath))
			{
				Obj->TryGetStringField(TEXT("file"), Entry.RelativeMeshPath);
			}
			ReadVec3(Obj, TEXT("size_cm"), Entry.SizeCm);
			ReadVec3(Obj, TEXT("offset_cm"), Entry.OffsetCm);
			ReadRgb(Obj, TEXT("paint_rgb_linear"), Entry.PaintRgbLinear);

			const TArray<TSharedPtr<FJsonValue>>* LightsArr = nullptr;
			if (Obj->TryGetArrayField(TEXT("lights_cm"), LightsArr) && LightsArr)
			{
				for (const TSharedPtr<FJsonValue>& LVal : *LightsArr)
				{
					const TArray<TSharedPtr<FJsonValue>>* PtArr = nullptr;
					if (LVal.IsValid() && LVal->TryGetArray(PtArr) && PtArr && PtArr->Num() >= 3)
					{
						Entry.LightsCm.Add(FVector(
							static_cast<float>((*PtArr)[0]->AsNumber()),
							static_cast<float>((*PtArr)[1]->AsNumber()),
							static_cast<float>((*PtArr)[2]->AsNumber())));
					}
				}
			}

			double Tris = 0.0;
			if (Obj->TryGetNumberField(TEXT("triangles"), Tris))
			{
				Entry.Triangles = static_cast<int32>(Tris);
			}
			OutCatalog.Meshes.Add(MoveTemp(Entry));
		}

		OutCatalog.bLoaded = !OutCatalog.Meshes.IsEmpty();
		return OutCatalog.bLoaded;
	}

	FName ResolveSkyCargoKey(FName HullId, FName FlightCargoId, bool bShowingCargo)
	{
		if (HullId == FName(TEXT("D15_Towline")))
		{
			if (!bShowingCargo)
			{
				return FName(TEXT("empty"));
			}
			// Until cargo_crate and cargo_pipes meshes exist, Towline outbound always uses cargo_ore_pod.
			return (FlightCargoId == FName(TEXT("cargo_ore_pod")) || FlightCargoId.IsNone())
				? FName(TEXT("cargo_ore_pod"))
				: FName(TEXT("cargo_ore_pod"));
		}
		if (HullId == FName(TEXT("H01_Portal18m")))
		{
			return FName(TEXT("bridge"));
		}
		if (HullId == FName(TEXT("H02_Wing32m")))
		{
			return FName(TEXT("containers"));
		}
		return NAME_None;
	}

	const FOutpostSkyMeshEntry* FindSkyMeshEntry(const FOutpostSkyCatalog& Catalog, FName HullId, FName FlightCargoId, bool bShowingCargo)
	{
		if (!Catalog.bLoaded || HullId.IsNone())
		{
			return nullptr;
		}
		const FName DesiredCargo = ResolveSkyCargoKey(HullId, FlightCargoId, bShowingCargo);
		for (const FOutpostSkyMeshEntry& Entry : Catalog.Meshes)
		{
			if (Entry.Id == HullId && Entry.Cargo == DesiredCargo)
			{
				return &Entry;
			}
		}
		// Fallback for entries whose cargo is null/NAME_None.
		for (const FOutpostSkyMeshEntry& Entry : Catalog.Meshes)
		{
			if (Entry.Id == HullId && Entry.Cargo.IsNone())
			{
				return &Entry;
			}
		}
		return nullptr;
	}

	void ResolveSkyAssetCandidatePaths(const FString& RelativeFbxPath, TArray<FString>& OutAssetPaths)
	{
		OutAssetPaths.Reset();
		if (RelativeFbxPath.IsEmpty())
		{
			return;
		}
		FString Clean = RelativeFbxPath;
		Clean.ReplaceInline(TEXT("\\"), TEXT("/"));
		while (Clean.StartsWith(TEXT("/")))
		{
			Clean.RightChopInline(1);
		}
		const FString BaseName = FPaths::GetBaseFilename(Clean);
		if (BaseName.IsEmpty())
		{
			return;
		}
		FString SubDir = FPaths::GetPath(Clean);
		auto AddUniquePath = [&OutAssetPaths](const FString& Path)
		{
			OutAssetPaths.AddUnique(Path);
		};
		if (!SubDir.IsEmpty())
		{
			AddUniquePath(FString::Printf(TEXT("/Game/Drone/%s/%s.%s"), *SubDir, *BaseName, *BaseName));
			AddUniquePath(FString::Printf(TEXT("/Game/Drones/%s/%s.%s"), *SubDir, *BaseName, *BaseName));
		}
		AddUniquePath(FString::Printf(TEXT("/Game/Drone/Sky/%s.%s"), *BaseName, *BaseName));
		AddUniquePath(FString::Printf(TEXT("/Game/Drones/Sky/%s.%s"), *BaseName, *BaseName));
		AddUniquePath(FString::Printf(TEXT("/Game/Drone/%s.%s"), *BaseName, *BaseName));
		AddUniquePath(FString::Printf(TEXT("/Game/Drones/%s.%s"), *BaseName, *BaseName));
	}

	FVector ComputeSkyLightActorRelativePos(const FOutpostSkyMeshEntry& Entry, int32 LightIndex)
	{
		if (!Entry.LightsCm.IsValidIndex(LightIndex))
		{
			return Entry.OffsetCm;
		}
		// flotte.md: offset_cm centers the mesh on the flight path and applies to lights_cm as well.
		return Entry.LightsCm[LightIndex] + Entry.OffsetCm;
	}
}

// ============================================================================
// AOutpostAmbientDroneRelay
// ============================================================================

AOutpostAmbientDroneRelay::AOutpostAmbientDroneRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(2.f);
	SetActorEnableCollision(false);
}

void AOutpostAmbientDroneRelay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostAmbientDroneRelay, PlanSnapshot);
}

AOutpostAmbientDroneRelay* AOutpostAmbientDroneRelay::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostAmbientDroneRelay> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (AOutpostAmbientDroneRelay* Relay = *It; IsValid(Relay))
		{
			return Relay;
		}
	}
	return nullptr;
}

void AOutpostAmbientDroneRelay::SetPlanSnapshotOnServer(const FOutpostAmbientDronePlanSnapshot& InSnapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	PlanSnapshot = InSnapshot;
	ForceNetUpdate();
}

// ============================================================================
// AOutpostAmbientDroneVisual
// ============================================================================

AOutpostAmbientDroneVisual::AOutpostAmbientDroneVisual()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetActorEnableCollision(false);
	SetCanBeDamaged(false);
	OutpostShapes::RequireAssets();

	// Shared contract: enemies & bosses completely ignore any actor carrying RescueDroneTag.
	Tags.AddUnique(OutpostEnemyRules::RescueDroneTag);
	Tags.AddUnique(OutpostAmbientDroneRules::AmbientDroneTag);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AmbientDroneRoot"));
	VisualRoot->SetMobility(EComponentMobility::Movable);
	RootComponent = VisualRoot;
}

void AOutpostAmbientDroneVisual::ClearVisualComponents()
{
	if (SkyStaticMesh)
	{
		SkyStaticMesh->DestroyComponent();
		SkyStaticMesh = nullptr;
	}
	if (ImportedMesh)
	{
		ImportedMesh->DestroyComponent();
		ImportedMesh = nullptr;
	}
	HoverAnim = nullptr;
	if (CargoMesh)
	{
		CargoMesh->DestroyComponent();
		CargoMesh = nullptr;
	}
	for (UStaticMeshComponent* Comp : GeneratedMeshes)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	GeneratedMeshes.Reset();
	for (UPointLightComponent* Light : AmberLights)
	{
		if (Light)
		{
			Light->DestroyComponent();
		}
	}
	AmberLights.Reset();
	bVisualsBuilt = false;
	bSkyMeshIncludesBuiltInCargo = false;
}

void AOutpostAmbientDroneVisual::ConfigureVisual(const FOutpostAmbientDroneFlightState& Flight, const FOutpostSkyCatalog* SkyCatalog)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	BoundFlightId = Flight.FlightId;
	const bool bNeedRebuild = !bVisualsBuilt
		|| BuiltKind != Flight.VisualKind
		|| BoundHullId != Flight.HullId
		|| BoundCargoId != Flight.CargoId;
	if (bNeedRebuild)
	{
		ClearVisualComponents();
		BoundHullId = Flight.HullId;
		BoundCargoId = Flight.CargoId;
		BuiltKind = Flight.VisualKind;

		const bool bAttachedSkyMesh = SkyCatalog && SkyCatalog->bLoaded && TryAttachSkyCatalogMesh(Flight, *SkyCatalog);
		if (!bAttachedSkyMesh)
		{
			BuildVisualsForKind(Flight.VisualKind);
		}
		bVisualsBuilt = true;
	}
	if (CargoMesh)
	{
		CargoMesh->SetVisibility(Flight.bCarryingCargo);
		bShowingCargoVisual = Flight.bCarryingCargo;
	}
}

UStaticMesh* AOutpostAmbientDroneVisual::TryLoadSkyStaticMesh(const FOutpostSkyMeshEntry& Entry) const
{
	TArray<FString> Candidates;
	OutpostAmbientDroneRules::ResolveSkyAssetCandidatePaths(Entry.RelativeMeshPath, Candidates);
	for (const FString& ObjectPath : Candidates)
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
		if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath))
			{
				return Mesh;
			}
		}
	}
	return nullptr;
}

bool AOutpostAmbientDroneVisual::TryAttachSkyCatalogMesh(const FOutpostAmbientDroneFlightState& Flight, const FOutpostSkyCatalog& SkyCatalog)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const FOutpostSkyMeshEntry* Entry = OutpostAmbientDroneRules::FindSkyMeshEntry(
		SkyCatalog,
		Flight.HullId,
		Flight.CargoId,
		Flight.bCarryingCargo);
	if (!Entry)
	{
		return false;
	}
	UStaticMesh* LoadedMesh = TryLoadSkyStaticMesh(*Entry);
	if (!LoadedMesh)
	{
		return false;
	}

	SkyStaticMesh = NewObject<UStaticMeshComponent>(this, TEXT("SkyCatalogMesh"));
	SkyStaticMesh->SetupAttachment(VisualRoot);
	SkyStaticMesh->SetRelativeLocation(Entry->OffsetCm);
	SkyStaticMesh->SetStaticMesh(LoadedMesh);
	SkyStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyStaticMesh->SetGenerateOverlapEvents(false);
	SkyStaticMesh->SetCanEverAffectNavigation(false);
	SkyStaticMesh->SetCastShadow(SkyCatalog.bCastShadows);

	// Apply shared M_DCH_Sky vertex-color ("SkyColor") material if available and not already bound on the imported mesh.
	if (!SkyCatalog.MaterialName.IsEmpty())
	{
		const FString MatCandidates[] = {
			FString::Printf(TEXT("/Game/Drone/Sky/%s.%s"), *SkyCatalog.MaterialName, *SkyCatalog.MaterialName),
			FString::Printf(TEXT("/Game/Drones/Sky/%s.%s"), *SkyCatalog.MaterialName, *SkyCatalog.MaterialName),
			FString::Printf(TEXT("/Game/Drone/Shared/%s.%s"), *SkyCatalog.MaterialName, *SkyCatalog.MaterialName),
			FString::Printf(TEXT("/Game/Drones/Shared/%s.%s"), *SkyCatalog.MaterialName, *SkyCatalog.MaterialName),
		};
		UMaterialInterface* SkyMat = nullptr;
		for (const FString& MatPath : MatCandidates)
		{
			const FString Pkg = FPackageName::ObjectPathToPackageName(MatPath);
			if (!Pkg.IsEmpty() && FPackageName::DoesPackageExist(Pkg))
			{
				SkyMat = LoadObject<UMaterialInterface>(nullptr, *MatPath);
				if (SkyMat)
				{
					break;
				}
			}
		}
		if (SkyMat)
		{
			const int32 NumMats = FMath::Max(1, SkyStaticMesh->GetNumMaterials());
			for (int32 m = 0; m < NumMats; ++m)
			{
				SkyStaticMesh->SetMaterial(m, SkyMat);
			}
		}
	}
	SkyStaticMesh->RegisterComponent();

	// Place the 2 amber marker lights at lights_cm[i] + offset_cm (never casting shadows).
	TArray<FVector> LightPositions;
	for (int32 i = 0; i < Entry->LightsCm.Num() && i < 2; ++i)
	{
		LightPositions.Add(OutpostAmbientDroneRules::ComputeSkyLightActorRelativePos(*Entry, i));
	}
	const float MaxExtentCm = FMath::Max3(Entry->SizeCm.X, Entry->SizeCm.Y, Entry->SizeCm.Z);
	const float DotRadiusCm = FMath::Clamp(MaxExtentCm * 0.025f, 8.f, 52.f);
	const float Intensity = Flight.bIsHorizonGiant ? 20000.f : (Flight.bIsFar ? 4200.f : 1600.f);
	const float AttenuationCm = Flight.bIsHorizonGiant ? 4000.f : (Flight.bIsFar ? 950.f : 360.f);
	AttachTwoSteadyAmberLightsAtPositions(LightPositions, SkyCatalog.LightRgbLinear, DotRadiusCm, Intensity, AttenuationCm);

	// D15_Towline, H01_Portal18m and H02_Wing32m already contain their cargo in the sky mesh.
	bSkyMeshIncludesBuiltInCargo = (Flight.HullId == FName(TEXT("D15_Towline")) || Flight.bIsHorizonGiant);
	bShowingCargoVisual = Flight.bCarryingCargo;
	return true;
}

void AOutpostAmbientDroneVisual::BuildVisualsForKind(EOutpostAmbientDroneVisualKind Kind)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	switch (Kind)
	{
	case EOutpostAmbientDroneVisualKind::NearPlaceholder:
		if (!TryAttachRescuePlaceholderMesh())
		{
			BuildClosedRingFallback(58.f, 1.0f);
		}
		AttachTwoSteadyAmberLights(46.f, -8.f, 1400.f, 340.f);
		AttachCargoCrateVisual(-58.f, FVector(52.f, 44.f, 36.f));
		break;

	case EOutpostAmbientDroneVisualKind::FarRing:
		BuildClosedRingFallback(125.f, 1.65f);
		AttachTwoSteadyAmberLights(110.f, -14.f, 4200.f, 950.f);
		AttachCargoCrateVisual(-110.f, FVector(110.f, 80.f, 65.f));
		break;

	case EOutpostAmbientDroneVisualKind::HorizonPortal18m:
		BuildHorizonGiantSilhouette(false);
		AttachTwoSteadyAmberLights(840.f, -60.f, 18000.f, 3600.f);
		break;

	case EOutpostAmbientDroneVisualKind::HorizonWing32m:
		BuildHorizonGiantSilhouette(true);
		AttachTwoSteadyAmberLights(1480.f, -45.f, 22000.f, 4200.f);
		break;
	}

	// Enforce zero collision on every primitive component so ambient drones can never block anything.
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (Prim)
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Prim->SetGenerateOverlapEvents(false);
			Prim->SetCanEverAffectNavigation(false);
			Prim->SetCastShadow(false);
		}
	}
}

bool AOutpostAmbientDroneVisual::TryAttachRescuePlaceholderMesh()
{
	USkeletalMesh* RescueMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Drone/SK_Rescue.SK_Rescue"));
	if (!RescueMesh)
	{
		return false;
	}
	ImportedMesh = NewObject<USkeletalMeshComponent>(this, TEXT("PlaceholderRescueMesh"));
	ImportedMesh->SetupAttachment(VisualRoot);
	ImportedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImportedMesh->SetGenerateOverlapEvents(false);
	ImportedMesh->SetCanEverAffectNavigation(false);
	ImportedMesh->SetCastShadow(false);
	ImportedMesh->SetSkeletalMesh(RescueMesh);
	ImportedMesh->RegisterComponent();

	HoverAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Drone/AS_Rescue_Hover.AS_Rescue_Hover"));
	if (HoverAnim)
	{
		ImportedMesh->PlayAnimation(HoverAnim, true);
	}
	return true;
}

void AOutpostAmbientDroneVisual::BuildClosedRingFallback(float RingRadiusCm, float BodyScale)
{
	using namespace OutpostShapes;
	const FLinearColor HullColor(0.24f, 0.25f, 0.23f);
	const FLinearColor FrameColor(0.55f, 0.42f, 0.18f);

	// Central chassis
	GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Sphere, FVector::ZeroVector, FVector(48.f, 38.f, 22.f) * BodyScale, HullColor));
	// Closed octagram-like guard ring (readable silhouette at distance and in backlight per drohnen.md)
	constexpr int32 RingSegments = 8;
	for (int32 i = 0; i < RingSegments; ++i)
	{
		const float AngleRad = (static_cast<float>(i) / static_cast<float>(RingSegments)) * 2.f * PI;
		const FVector Pos(FMath::Cos(AngleRad) * RingRadiusCm, FMath::Sin(AngleRad) * RingRadiusCm, 4.f * BodyScale);
		const float YawDeg = FMath::RadiansToDegrees(AngleRad) + 90.f;
		const float SegLen = (2.f * PI * RingRadiusCm) / static_cast<float>(RingSegments) * 0.96f;
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, Pos, FVector(SegLen, 9.f * BodyScale, 8.f * BodyScale), FrameColor, FRotator(0.f, YawDeg, 0.f)));
	}
}

void AOutpostAmbientDroneVisual::BuildHorizonGiantSilhouette(bool bWing32m)
{
	using namespace OutpostShapes;
	const FLinearColor SilhouetteColor(0.18f, 0.19f, 0.18f);
	const FLinearColor ContainerColor(0.46f, 0.36f, 0.18f);

	if (bWing32m)
	{
		// 32 m wide flying wing carrying three containers (far silhouette only per drohnen.md).
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector::ZeroVector, FVector(520.f, 3200.f, 110.f), SilhouetteColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(-220.f, -550.f, -150.f), FVector(340.f, 220.f, 180.f), ContainerColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(-220.f, 0.f, -150.f), FVector(340.f, 220.f, 180.f), ContainerColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(-220.f, 550.f, -150.f), FVector(340.f, 220.f, 180.f), ContainerColor));
	}
	else
	{
		// 18 m wide cargo gantry portal carrying a bridge section (far silhouette only per drohnen.md).
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(0.f, 0.f, 140.f), FVector(460.f, 1800.f, 140.f), SilhouetteColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(0.f, -820.f, -60.f), FVector(320.f, 140.f, 380.f), SilhouetteColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(0.f, 820.f, -60.f), FVector(320.f, 140.f, 380.f), SilhouetteColor));
		GeneratedMeshes.Add(Add(this, VisualRoot, EShape::Cube, FVector(0.f, 0.f, -180.f), FVector(380.f, 1250.f, 210.f), ContainerColor));
	}
}

void AOutpostAmbientDroneVisual::AttachTwoSteadyAmberLights(float HalfSpanCm, float ZOffsetCm, float Intensity, float AttenuationRadiusCm)
{
	const TArray<FVector> Positions = {
		FVector(0.f, -HalfSpanCm, ZOffsetCm),
		FVector(0.f, HalfSpanCm, ZOffsetCm)
	};
	const float DotRadius = FMath::Clamp(HalfSpanCm * 0.14f, 9.f, 64.f);
	AttachTwoSteadyAmberLightsAtPositions(Positions, OutpostAmbientDroneRules::AmberBeaconColor, DotRadius, Intensity, AttenuationRadiusCm);
}

void AOutpostAmbientDroneVisual::AttachTwoSteadyAmberLightsAtPositions(
	const TArray<FVector>& LocalPositions,
	const FLinearColor& Color,
	float DotRadiusCm,
	float Intensity,
	float AttenuationRadiusCm)
{
	for (const FVector& LightPos : LocalPositions)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(VisualRoot);
		Light->SetRelativeLocation(LightPos);
		Light->SetLightColor(Color);
		Light->SetIntensity(Intensity);
		Light->SetAttenuationRadius(AttenuationRadiusCm);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		AmberLights.Add(Light);

		// Small emissive-like amber beacon sphere readable even in daylight / backlight (no collision, no shadows).
		if (UStaticMeshComponent* Dot = OutpostShapes::Add(this, VisualRoot, OutpostShapes::EShape::Sphere, LightPos, FVector(DotRadiusCm), Color))
		{
			Dot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Dot->SetGenerateOverlapEvents(false);
			Dot->SetCanEverAffectNavigation(false);
			Dot->SetCastShadow(false);
			GeneratedMeshes.Add(Dot);
		}
	}
}

void AOutpostAmbientDroneVisual::AttachCargoCrateVisual(float ZOffsetCm, const FVector& BoxSizeCm)
{
	const FLinearColor CargoColor(0.52f, 0.40f, 0.20f);
	CargoMesh = OutpostShapes::Add(this, VisualRoot, OutpostShapes::EShape::Cube, FVector(0.f, 0.f, ZOffsetCm), BoxSizeCm, CargoColor);
	if (CargoMesh)
	{
		CargoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CargoMesh->SetGenerateOverlapEvents(false);
		CargoMesh->SetCanEverAffectNavigation(false);
		CargoMesh->SetCastShadow(false);
		CargoMesh->SetVisibility(false);
	}
	bShowingCargoVisual = false;
}

void AOutpostAmbientDroneVisual::ApplySample(const FOutpostAmbientFlightSample& Sample, const FOutpostSkyCatalog* SkyCatalog)
{
	SetActorHiddenInGame(!Sample.bVisible);
	if (!Sample.bVisible)
	{
		return;
	}
	SetActorLocationAndRotation(Sample.Location, Sample.Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	// Swap D15_Towline outbound (SM_TW_Sky with ore pod) <-> return (SM_TW_Sky_Empty) cleanly at the turnaround point.
	if (SkyStaticMesh && SkyCatalog && SkyCatalog->bLoaded && BoundHullId == FName(TEXT("D15_Towline")) && Sample.bShowingCargo != bShowingCargoVisual)
	{
		if (const FOutpostSkyMeshEntry* NextEntry = OutpostAmbientDroneRules::FindSkyMeshEntry(*SkyCatalog, BoundHullId, BoundCargoId, Sample.bShowingCargo))
		{
			if (UStaticMesh* NextMesh = TryLoadSkyStaticMesh(*NextEntry))
			{
				SkyStaticMesh->SetStaticMesh(NextMesh);
				SkyStaticMesh->SetRelativeLocation(NextEntry->OffsetCm);
			}
		}
		bShowingCargoVisual = Sample.bShowingCargo;
	}
	else if (CargoMesh)
	{
		CargoMesh->SetVisibility(Sample.bShowingCargo);
		bShowingCargoVisual = Sample.bShowingCargo;
	}
}

// ============================================================================
// UOutpostAmbientDroneSubsystem
// ============================================================================

UOutpostAmbientDroneSubsystem* UOutpostAmbientDroneSubsystem::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UOutpostAmbientDroneSubsystem>() : nullptr;
}

bool UOutpostAmbientDroneSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->IsGameWorld();
	}
	return false;
}

void UOutpostAmbientDroneSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ServerPlan = FOutpostAmbientDronePlanSnapshot();
	ServerPlan.MapKey = MapKey;
	LastScheduledWindowByRoute.Reset();
	LastHorizonEvaluatedDay = -1;
	LastPlanDay = -1;
	LastUnlockStage = 0;
	bLastSuppressedGlobally = false;
	PlanStartWallServerTime = -1.0;
	bTestOverrideActive = false;
}

void UOutpostAmbientDroneSubsystem::Deinitialize()
{
	DestroyAllVisuals();
	RelayActor.Reset();
	Super::Deinitialize();
}

TStatId UOutpostAmbientDroneSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostAmbientDroneSubsystem, STATGROUP_Tickables);
}

bool UOutpostAmbientDroneSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return !IsTemplate() && World && World->IsGameWorld();
}

const FOutpostAmbientDronePlanSnapshot& UOutpostAmbientDroneSubsystem::GetCurrentPlanSnapshot() const
{
	if (const UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Client)
	{
		if (const AOutpostAmbientDroneRelay* Relay = RelayActor.IsValid() ? RelayActor.Get() : AOutpostAmbientDroneRelay::Find(World))
		{
			return Relay->GetPlanSnapshot();
		}
	}
	return ServerPlan;
}

double UOutpostAmbientDroneSubsystem::ResolveServerTimeSeconds() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	if (const AGameStateBase* GS = World->GetGameState())
	{
		return GS->GetServerWorldTimeSeconds();
	}
	return World->GetTimeSeconds();
}

uint8 UOutpostAmbientDroneSubsystem::ResolveUnlockStageOnServer() const
{
	const int32 Forced = CVarAmbientDronesForceUnlock.GetValueOnGameThread();
	if (Forced > 0)
	{
		return static_cast<uint8>(FMath::Clamp(Forced, 1, 2));
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	if (const AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
	{
		if (!GS->IsUsingGraybox())
		{
			return 0; // Shooting range has no ambient drone traffic.
		}
		const EOutpostCourtyardState Courtyard = GS->GetCourtyardState();
		if (Courtyard == EOutpostCourtyardState::Fertig)
		{
			return 2; // Post-wave settled outpost: full route set.
		}
		if (Courtyard == EOutpostCourtyardState::Vorposten)
		{
			return 1; // After last door & A2: single inspection / distant flights.
		}
	}
	return 0;
}

bool UOutpostAmbientDroneSubsystem::ResolveGlobalSuppressionOnServer() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	if (const AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
	{
		if (!GS->IsUsingGraybox())
		{
			return true;
		}
	}
	// Suppress during Great Wave (warning or active combat).
	if (const UOutpostQuestSubsystem* Quests = UOutpostQuestSubsystem::Find(World))
	{
		const FOutpostReplicatedWaveState& Wave = Quests->GetWaveState();
		if (Wave.bActive || Wave.bWarningPhase)
		{
			return true;
		}
	}
	// Suppress during any active boss encounter.
	for (TActorIterator<AActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (const AActor* Actor = *It)
		{
			if (const UOutpostBossComponent* Boss = Actor->FindComponentByClass<UOutpostBossComponent>())
			{
				if (Boss->IsEncounterEngaged())
				{
					return true;
				}
			}
		}
	}
	// Suppress during H9 roof finale.
	if (const UOutpostEndingSubsystem* Ending = UOutpostEndingSubsystem::Get(World))
	{
		if (Ending->IsEndingActive())
		{
			return true;
		}
	}
	return false;
}

void UOutpostAmbientDroneSubsystem::ResolveLocalViewerContext(bool& bOutInNest, bool& bOutInNormalCombat, int32& OutQualityTier) const
{
	bOutInNest = false;
	bOutInNormalCombat = false;
	OutQualityTier = 2;

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(World))
	{
		OutQualityTier = Quality->GetActiveTierIndex();
	}
	const UGameInstance* GI = World->GetGameInstance();
	const APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (PC)
	{
		if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(PC->GetPawn()))
		{
			if (Char->GetActorLocation().Z <= OutpostAmbientDroneRules::NestSuppressionZCm)
			{
				bOutInNest = true;
			}
			const bool bRecentHurt = Char->GetHurtAge() >= 0.f && Char->GetHurtAge() < 5.0f;
			bOutInNormalCombat = bRecentHurt || Char->GetAttackerCount() > 0;
		}
	}
}

void UOutpostAmbientDroneSubsystem::UpdateServerPlan(double ServerNow, int32 GameDay, uint8 UnlockStage, bool bSuppressGlobally)
{
	if (PlanStartWallServerTime < 0.0)
	{
		PlanStartWallServerTime = ServerNow;
	}

	bool bChanged = false;

	// Remove finished flights cleanly (day/phase transitions let active flights finish rather than popping out).
	for (int32 i = ServerPlan.ActiveFlights.Num() - 1; i >= 0; --i)
	{
		const FOutpostAmbientDroneFlightState& F = ServerPlan.ActiveFlights[i];
		const double FlightEnd = F.StartTimeSeconds + static_cast<double>(F.TimeOffsetSeconds) + static_cast<double>(F.DurationSeconds);
		if (ServerNow > FlightEnd + 0.5)
		{
			ServerPlan.ActiveFlights.RemoveAt(i);
			bChanged = true;
		}
	}

	if (bSuppressGlobally)
	{
		if (!ServerPlan.ActiveFlights.IsEmpty())
		{
			ServerPlan.ActiveFlights.Reset();
			bChanged = true;
		}
	}

	if (ServerPlan.GameDay != GameDay || ServerPlan.UnlockStage != UnlockStage || ServerPlan.bTrafficSuppressedGlobally != bSuppressGlobally || ServerPlan.MapKey != MapKey)
	{
		ServerPlan.MapKey = MapKey;
		ServerPlan.GameDay = GameDay;
		ServerPlan.UnlockStage = UnlockStage;
		ServerPlan.bTrafficSuppressedGlobally = bSuppressGlobally;
		bChanged = true;
	}

	// Reset per-route window trackers on day change so the new day schedules cleanly from window 0.
	if (LastPlanDay != GameDay)
	{
		LastPlanDay = GameDay;
		LastScheduledWindowByRoute.Reset();
	}

	if (!bSuppressGlobally && UnlockStage > 0)
	{
		const double DayLocalSeconds = FMath::Fmod(FMath::Max(0.0, ServerNow), OutpostAmbientDroneRules::GameDayDurationSeconds);
		for (const FOutpostAmbientRouteDef& Route : OutpostAmbientDroneRules::GetDefaultClemencyRoutes())
		{
			if (UnlockStage < Route.MinUnlockStage)
			{
				continue;
			}

			if (Route.bIsHorizonGiant)
			{
				if (LastHorizonEvaluatedDay != GameDay && DayLocalSeconds >= static_cast<double>(Route.WindowPhaseOffsetSeconds))
				{
					LastHorizonEvaluatedDay = GameDay;
					if (ServerPlan.ActiveFlights.Num() < MaxTotalActivePlanFlights)
					{
						TArray<FOutpostAmbientDroneFlightState> NewFlights;
						const double WindowStart = ServerNow - (DayLocalSeconds - static_cast<double>(Route.WindowPhaseOffsetSeconds));
						OutpostAmbientDroneRules::BuildScheduledFlightsForWindow(MapKey, GameDay, Route, 0, WindowStart, UnlockStage, NewFlights);
						for (FOutpostAmbientDroneFlightState& NF : NewFlights)
						{
							const double EndT = NF.StartTimeSeconds + static_cast<double>(NF.DurationSeconds);
							if (ServerNow <= EndT)
							{
								ServerPlan.ActiveFlights.Add(MoveTemp(NF));
								bChanged = true;
							}
						}
					}
				}
				continue;
			}

			const double Shifted = DayLocalSeconds - static_cast<double>(Route.WindowPhaseOffsetSeconds);
			if (Shifted < 0.0)
			{
				continue;
			}
			const int32 WindowIdx = FMath::FloorToInt(Shifted / OutpostAmbientDroneRules::WindowDurationSeconds);
			const int32* PrevWin = LastScheduledWindowByRoute.Find(Route.RouteId);
			if (!PrevWin || *PrevWin != WindowIdx)
			{
				LastScheduledWindowByRoute.Add(Route.RouteId, WindowIdx);
				const double WindowStart = ServerNow - FMath::Fmod(Shifted, OutpostAmbientDroneRules::WindowDurationSeconds);
				TArray<FOutpostAmbientDroneFlightState> NewFlights;
				OutpostAmbientDroneRules::BuildScheduledFlightsForWindow(MapKey, GameDay, Route, WindowIdx, WindowStart, UnlockStage, NewFlights);
				for (FOutpostAmbientDroneFlightState& NF : NewFlights)
				{
					if (ServerPlan.ActiveFlights.Num() >= MaxTotalActivePlanFlights)
					{
						break;
					}
					const double EndT = NF.StartTimeSeconds + static_cast<double>(NF.TimeOffsetSeconds) + static_cast<double>(NF.DurationSeconds);
					if (ServerNow <= EndT)
					{
						const bool bAlreadyPresent = ServerPlan.ActiveFlights.ContainsByPredicate([&](const FOutpostAmbientDroneFlightState& Existing)
						{
							return Existing.FlightId == NF.FlightId;
						});
						if (!bAlreadyPresent)
						{
							ServerPlan.ActiveFlights.Add(MoveTemp(NF));
							bChanged = true;
						}
					}
				}
			}
		}
	}

	if (bChanged)
	{
		++ServerPlan.PlanVersion;
		UWorld* World = GetWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			if (!RelayActor.IsValid())
			{
				RelayActor = AOutpostAmbientDroneRelay::Find(World);
				if (!RelayActor.IsValid())
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					RelayActor = World->SpawnActor<AOutpostAmbientDroneRelay>(AOutpostAmbientDroneRelay::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
				}
			}
			if (AOutpostAmbientDroneRelay* Relay = RelayActor.Get())
			{
				Relay->SetPlanSnapshotOnServer(ServerPlan);
			}
		}
	}
}

void UOutpostAmbientDroneSubsystem::EnsureSkyCatalogLoaded()
{
	if (bSkyCatalogAttempted)
	{
		return;
	}
	bSkyCatalogAttempted = true;
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FString PrimaryPath = FPaths::ProjectContentDir() / TEXT("Data/himmel.json");
	if (OutpostAmbientDroneRules::ParseSkyCatalogFile(PrimaryPath, SkyCatalog))
	{
		return;
	}
	const FString FallbackPath = FPaths::ProjectContentDir() / TEXT("Data/Drones/himmel.json");
	OutpostAmbientDroneRules::ParseSkyCatalogFile(FallbackPath, SkyCatalog);
}

void UOutpostAmbientDroneSubsystem::SyncClientVisuals(
	double ServerNow,
	const FOutpostAmbientDronePlanSnapshot& Plan,
	bool bViewerInNest,
	bool bViewerInCombat,
	int32 QualityTier)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		DestroyAllVisuals();
		return;
	}

	EnsureSkyCatalogLoaded();
	const FOutpostSkyCatalog* ActiveCatalog = SkyCatalog.bLoaded ? &SkyCatalog : nullptr;

	const FOutpostAmbientTrafficBudget Budget = OutpostAmbientDroneRules::EvaluateTrafficBudget(
		Plan.UnlockStage,
		Plan.bTrafficSuppressedGlobally,
		bViewerInNest,
		bViewerInCombat,
		QualityTier);

	if (Budget.MaxNear <= 0 && Budget.MaxFar <= 0)
	{
		DestroyAllVisuals();
		return;
	}

	TSet<int32> KeptFlightIds;
	int32 NearCount = 0;
	int32 FarCount = 0;

	for (const FOutpostAmbientDroneFlightState& Flight : Plan.ActiveFlights)
	{
		if (Flight.bIsHorizonGiant && !Budget.bAllowHorizonGiant)
		{
			continue;
		}
		if (Flight.bIsFar)
		{
			if (FarCount >= Budget.MaxFar)
			{
				continue;
			}
		}
		else
		{
			if (NearCount >= Budget.MaxNear)
			{
				continue;
			}
		}

		const FOutpostAmbientFlightSample Sample = OutpostAmbientDroneRules::EvaluateFlightTransform(Flight, ServerNow);
		if (!Sample.bVisible)
		{
			continue;
		}

		if (Flight.bIsFar) { ++FarCount; }
		else { ++NearCount; }

		KeptFlightIds.Add(Flight.FlightId);

		AOutpostAmbientDroneVisual* Visual = nullptr;
		if (TObjectPtr<AOutpostAmbientDroneVisual>* Existing = VisualActorsByFlightId.Find(Flight.FlightId))
		{
			Visual = Existing->Get();
		}
		if (!IsValid(Visual))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Visual = World->SpawnActor<AOutpostAmbientDroneVisual>(AOutpostAmbientDroneVisual::StaticClass(), Sample.Location, Sample.Rotation, Params);
			if (Visual)
			{
				VisualActorsByFlightId.Add(Flight.FlightId, Visual);
			}
		}
		if (IsValid(Visual))
		{
			Visual->ConfigureVisual(Flight, ActiveCatalog);
			Visual->ApplySample(Sample, ActiveCatalog);
		}
	}

	// Remove visuals for expired or suppressed flights.
	TArray<int32> ToRemove;
	for (const TPair<int32, TObjectPtr<AOutpostAmbientDroneVisual>>& Pair : VisualActorsByFlightId)
	{
		if (!KeptFlightIds.Contains(Pair.Key) || !IsValid(Pair.Value))
		{
			ToRemove.Add(Pair.Key);
		}
	}
	for (const int32 Id : ToRemove)
	{
		if (TObjectPtr<AOutpostAmbientDroneVisual>* Found = VisualActorsByFlightId.Find(Id))
		{
			if (IsValid(*Found))
			{
				(*Found)->Destroy();
			}
		}
		VisualActorsByFlightId.Remove(Id);
	}
}

void UOutpostAmbientDroneSubsystem::DestroyAllVisuals()
{
	for (TPair<int32, TObjectPtr<AOutpostAmbientDroneVisual>>& Pair : VisualActorsByFlightId)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->Destroy();
		}
	}
	VisualActorsByFlightId.Reset();
}

void UOutpostAmbientDroneSubsystem::Tick(float /*DeltaTime*/)
{
	if (bTestOverrideActive)
	{
		return;
	}
	if (CVarAmbientDronesEnable.GetValueOnGameThread() == 0)
	{
		DestroyAllVisuals();
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double ServerNow = ResolveServerTimeSeconds();
	const int32 ForcedDay = CVarAmbientDronesForceDay.GetValueOnGameThread();
	const int32 GameDay = (ForcedDay >= 0)
		? ForcedDay
		: (1 + FMath::FloorToInt(FMath::Max(0.0, ServerNow) / OutpostAmbientDroneRules::GameDayDurationSeconds));

	if (World->GetNetMode() != NM_Client)
	{
		const uint8 UnlockStage = ResolveUnlockStageOnServer();
		const bool bSuppress = ResolveGlobalSuppressionOnServer();
		UpdateServerPlan(ServerNow, GameDay, UnlockStage, bSuppress);
	}
	else if (!RelayActor.IsValid())
	{
		RelayActor = AOutpostAmbientDroneRelay::Find(World);
	}

	if (World->GetNetMode() != NM_DedicatedServer)
	{
		bool bInNest = false;
		bool bInCombat = false;
		int32 QualityTier = 2;
		ResolveLocalViewerContext(bInNest, bInCombat, QualityTier);
		SyncClientVisuals(ServerNow, GetCurrentPlanSnapshot(), bInNest, bInCombat, QualityTier);
	}
}

void UOutpostAmbientDroneSubsystem::StepTrafficForTest(
	double ExplicitServerTimeSeconds,
	int32 ExplicitGameDay,
	uint8 ExplicitUnlockStage,
	bool bSuppressGlobally,
	bool bViewerInNest,
	bool bViewerInCombat,
	int32 QualityTierIndex)
{
	bTestOverrideActive = true;
	UpdateServerPlan(ExplicitServerTimeSeconds, ExplicitGameDay, ExplicitUnlockStage, bSuppressGlobally);
	SyncClientVisuals(ExplicitServerTimeSeconds, ServerPlan, bViewerInNest, bViewerInCombat, QualityTierIndex);
}

void UOutpostAmbientDroneSubsystem::GetActiveVisualDrones(TArray<AOutpostAmbientDroneVisual*>& OutVisuals) const
{
	OutVisuals.Reset();
	for (const TPair<int32, TObjectPtr<AOutpostAmbientDroneVisual>>& Pair : VisualActorsByFlightId)
	{
		if (IsValid(Pair.Value))
		{
			OutVisuals.Add(Pair.Value);
		}
	}
}
