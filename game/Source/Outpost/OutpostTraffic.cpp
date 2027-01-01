#include "OutpostTraffic.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostGameMode.h"
#include "OutpostNpc.h"
#include "OutpostQuality.h"
#include "OutpostQuest.h"
#include "OutpostShapes.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY(LogOutpostTraffic);

namespace
{
	TAutoConsoleVariable<int32> CVarTrafficEnable(
		TEXT("outpost.Traffic.Enable"),
		1,
		TEXT("1 (default): enable S1 military road truck traffic in phase Fertig; 0: disable all road traffic"));

	TAutoConsoleVariable<int32> CVarTrafficForceFertig(
		TEXT("outpost.Traffic.ForceFertig"),
		0,
		TEXT("0 (default): require EOutpostCourtyardState::Fertig; 1: force Fertig unlock for visual inspection"));

	bool TryReadVector3(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, FVector& OutVec)
	{
		if (!Obj.IsValid())
		{
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(FieldName, Arr) || !Arr || Arr->Num() < 3)
		{
			return false;
		}
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!(*Arr)[0]->TryGetNumber(X) || !(*Arr)[1]->TryGetNumber(Y) || !(*Arr)[2]->TryGetNumber(Z))
		{
			return false;
		}
		OutVec = FVector(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z));
		return true;
	}

	bool TryReadVector3FromValue(const TSharedPtr<FJsonValue>& Val, FVector& OutVec)
	{
		if (!Val.IsValid())
		{
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Val->TryGetArray(Arr) || !Arr || Arr->Num() < 3)
		{
			return false;
		}
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!(*Arr)[0]->TryGetNumber(X) || !(*Arr)[1]->TryGetNumber(Y) || !(*Arr)[2]->TryGetNumber(Z))
		{
			return false;
		}
		OutVec = FVector(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z));
		return true;
	}

	bool TryParseJsonFileObject(const FString& FilePath, TSharedPtr<FJsonObject>& OutRoot, FString& OutWarning)
	{
		if (!IFileManager::Get().FileExists(*FilePath))
		{
			OutWarning = FString::Printf(TEXT("Traffic data file missing: %s"), *FilePath);
			return false;
		}
		FString Raw;
		if (!FFileHelper::LoadFileToString(Raw, *FilePath))
		{
			OutWarning = FString::Printf(TEXT("Failed to read traffic data file: %s"), *FilePath);
			return false;
		}
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
		if (!FJsonSerializer::Deserialize(Reader, OutRoot) || !OutRoot.IsValid())
		{
			OutWarning = FString::Printf(TEXT("Invalid JSON in traffic data file: %s"), *FilePath);
			return false;
		}
		return true;
	}

	bool ParseRoadObject(const TSharedPtr<FJsonObject>& RoadObj, FOutpostTrafficRoadDef& OutRoad, FString& OutWarning)
	{
		if (!RoadObj.IsValid())
		{
			OutWarning = TEXT("Traffic config missing 'road' object.");
			return false;
		}

		FString IdStr;
		if (RoadObj->TryGetStringField(TEXT("id"), IdStr) && !IdStr.IsEmpty())
		{
			OutRoad.Id = FName(*IdStr);
		}
		double Num = 0.0;
		if (RoadObj->TryGetNumberField(TEXT("widthCm"), Num) && Num > 100.0)
		{
			OutRoad.WidthCm = static_cast<float>(Num);
		}
		bool bOneWay = true;
		if (RoadObj->TryGetBoolField(TEXT("oneWayWithTurnaround"), bOneWay))
		{
			OutRoad.bOneWayWithTurnaround = bOneWay;
		}

		OutRoad.CenterLineCm.Reset();
		const TArray<TSharedPtr<FJsonValue>>* LineArr = nullptr;
		if (!RoadObj->TryGetArrayField(TEXT("centerLineCm"), LineArr) || !LineArr || LineArr->Num() < 2)
		{
			OutWarning = TEXT("Traffic road 'centerLineCm' must contain at least 2 points in cm.");
			return false;
		}
		for (const TSharedPtr<FJsonValue>& PtVal : *LineArr)
		{
			FVector Pt;
			if (TryReadVector3FromValue(PtVal, Pt))
			{
				OutRoad.CenterLineCm.Add(Pt);
			}
		}
		if (OutRoad.CenterLineCm.Num() < 2)
		{
			OutWarning = TEXT("Traffic road 'centerLineCm' had fewer than 2 valid 3D points.");
			return false;
		}

		OutRoad.Stops.Reset();
		const TArray<TSharedPtr<FJsonValue>>* StopsArr = nullptr;
		if (RoadObj->TryGetArrayField(TEXT("stops"), StopsArr) && StopsArr)
		{
			for (const TSharedPtr<FJsonValue>& StopVal : *StopsArr)
			{
				const TSharedPtr<FJsonObject>* StopObj = nullptr;
				if (!StopVal.IsValid() || !StopVal->TryGetObject(StopObj) || !StopObj || !StopObj->IsValid())
				{
					continue;
				}
				FOutpostTrafficStopDef Stop;
				FString SId;
				if ((*StopObj)->TryGetStringField(TEXT("id"), SId) && !SId.IsEmpty())
				{
					Stop.Id = FName(*SId);
				}
				(*StopObj)->TryGetStringField(TEXT("label"), Stop.Label);
				TryReadVector3(*StopObj, TEXT("posCm"), Stop.PosCm);
				double Dwell = 22.0;
				if ((*StopObj)->TryGetNumberField(TEXT("dwellSeconds"), Dwell) && Dwell >= 0.0)
				{
					Stop.DwellSeconds = static_cast<float>(Dwell);
				}
				OutRoad.Stops.Add(MoveTemp(Stop));
			}
		}

		const TSharedPtr<FJsonObject>* TurnObj = nullptr;
		if (RoadObj->TryGetObjectField(TEXT("turnaround"), TurnObj) && TurnObj && TurnObj->IsValid())
		{
			TryReadVector3(*TurnObj, TEXT("centerCm"), OutRoad.Turnaround.CenterCm);
			double Rad = 800.0;
			if ((*TurnObj)->TryGetNumberField(TEXT("radiusCm"), Rad) && Rad >= 200.0)
			{
				OutRoad.Turnaround.RadiusCm = static_cast<float>(Rad);
			}
		}
		else
		{
			const FVector Last = OutRoad.CenterLineCm.Last();
			const FVector Prev = OutRoad.CenterLineCm[OutRoad.CenterLineCm.Num() - 2];
			const FVector Dir = (Last - Prev).GetSafeNormal2D();
			OutRoad.Turnaround.RadiusCm = FMath::Max(OutRoad.WidthCm * 0.9f, 550.f);
			OutRoad.Turnaround.CenterCm = Last + Dir * OutRoad.Turnaround.RadiusCm;
		}
		return true;
	}

	/**
	 * Parses World/core.json -> outlook.vehicle (and outlook/szene.json -> vehicle) format from jam/welt 668e8f3:
	 * body, wheel, forward, axle, wheels[{cm, radiusCm, yaw, spinSign, steerable}], maxSteerDeg,
	 * seats.{driver, passenger}, lights[{cm, kind, role, colorLinear, intensityCd, diameterCm, rangeCm, maxDrawCm}].
	 */
	bool ParseOutlookVehicleObject(const TSharedPtr<FJsonObject>& VehObj, FOutpostTrafficVehicleDef& OutVeh, FString& OutWarning)
	{
		if (!VehObj.IsValid())
		{
			OutWarning = TEXT("Traffic config missing 'vehicle' object.");
			return false;
		}

		OutVeh = FOutpostTrafficVehicleDef();

		FString Str;
		if (VehObj->TryGetStringField(TEXT("body"), Str) && !Str.IsEmpty()) { OutVeh.BodyMeshName = Str; }
		if (VehObj->TryGetStringField(TEXT("wheel"), Str) && !Str.IsEmpty()) { OutVeh.WheelMeshName = Str; }
		if (VehObj->TryGetStringField(TEXT("forward"), Str) && !Str.IsEmpty()) { OutVeh.ForwardAxis = Str; }
		if (VehObj->TryGetStringField(TEXT("axle"), Str) && !Str.IsEmpty()) { OutVeh.AxleAxis = Str; }

		double Num = 0.0;
		if (VehObj->TryGetNumberField(TEXT("maxSteerDeg"), Num) && Num > 1.0)
		{
			OutVeh.MaxSteerDeg = FMath::Clamp(static_cast<float>(Num), 5.f, 50.f);
		}

		// Wheels: [{ "cm": [x,y,z], "radiusCm": 74.3, "yaw": 180|0, "spinSign": -1|1, "steerable": true|false }]
		OutVeh.Wheels.Reset();
		const TArray<TSharedPtr<FJsonValue>>* WheelsArr = nullptr;
		if (VehObj->TryGetArrayField(TEXT("wheels"), WheelsArr) && WheelsArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *WheelsArr)
			{
				const TSharedPtr<FJsonObject>* WObj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(WObj) || !WObj || !WObj->IsValid())
				{
					continue;
				}
				FOutpostTrafficWheelDef W;
				TryReadVector3(*WObj, TEXT("cm"), W.LocalPosCm);
				if ((*WObj)->TryGetNumberField(TEXT("radiusCm"), Num) && Num > 5.0)
				{
					W.RadiusCm = static_cast<float>(Num);
				}
				if ((*WObj)->TryGetNumberField(TEXT("yaw"), Num))
				{
					W.MountYawDeg = static_cast<float>(Num);
				}
				if ((*WObj)->TryGetNumberField(TEXT("spinSign"), Num) && FMath::Abs(Num) > 0.01)
				{
					W.SpinSign = Num >= 0.0 ? 1.f : -1.f;
				}
				bool bSteer = false;
				if ((*WObj)->TryGetBoolField(TEXT("steerable"), bSteer))
				{
					W.bSteerable = bSteer;
				}
				OutVeh.Wheels.Add(W);
			}
		}

		if (OutVeh.Wheels.IsEmpty())
		{
			OutWarning = TEXT("Traffic vehicle spec has 0 wheel definitions.");
			return false;
		}

		// Derive effective wheelbase (front steerable X minus mean rear non-steerable X)
		float FrontXSum = 0.f; int32 FrontCount = 0;
		float RearXSum = 0.f; int32 RearCount = 0;
		float MaxAbsY = 117.7f;
		for (const FOutpostTrafficWheelDef& W : OutVeh.Wheels)
		{
			MaxAbsY = FMath::Max(MaxAbsY, FMath::Abs(W.LocalPosCm.Y));
			if (W.bSteerable)
			{
				FrontXSum += W.LocalPosCm.X;
				++FrontCount;
			}
			else
			{
				RearXSum += W.LocalPosCm.X;
				++RearCount;
			}
		}
		if (FrontCount > 0 && RearCount > 0)
		{
			const float FrontX = FrontXSum / static_cast<float>(FrontCount);
			const float RearX = RearXSum / static_cast<float>(RearCount);
			if (FrontX - RearX > 60.f)
			{
				OutVeh.WheelbaseCm = FrontX - RearX;
			}
		}
		OutVeh.ChassisWidthCm = FMath::Max(304.f, MaxAbsY * 2.f + 68.f);

		// Seats: seats.driver & seats.passenger
		const TSharedPtr<FJsonObject>* SeatsObj = nullptr;
		if (VehObj->TryGetObjectField(TEXT("seats"), SeatsObj) && SeatsObj && SeatsObj->IsValid())
		{
			auto ReadSeat = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, FOutpostTrafficSeatDef& OutSeat)
			{
				const TSharedPtr<FJsonObject>* SObj = nullptr;
				if (Parent->TryGetObjectField(Key, SObj) && SObj && SObj->IsValid())
				{
					if (TryReadVector3(*SObj, TEXT("cm"), OutSeat.LocalPosCm))
					{
						double Yaw = 0.0;
						if ((*SObj)->TryGetNumberField(TEXT("yaw"), Yaw))
						{
							OutSeat.YawDeg = static_cast<float>(Yaw);
						}
						OutSeat.bValid = true;
					}
				}
			};
			ReadSeat(*SeatsObj, TEXT("driver"), OutVeh.DriverSeat);
			ReadSeat(*SeatsObj, TEXT("passenger"), OutVeh.PassengerSeat);
		}

		// Lights: role "head" (<= 2 real headlights) & role "tail" (<= 2 near-only red taillights)
		OutVeh.Lights.Reset();
		float MinLightX = -455.2f;
		float MaxLightX = 446.9f;
		const TArray<TSharedPtr<FJsonValue>>* LightsArr = nullptr;
		if (VehObj->TryGetArrayField(TEXT("lights"), LightsArr) && LightsArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *LightsArr)
			{
				const TSharedPtr<FJsonObject>* LObj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(LObj) || !LObj || !LObj->IsValid())
				{
					continue;
				}
				FOutpostTrafficLightDef L;
				TryReadVector3(*LObj, TEXT("cm"), L.LocalPosCm);
				MinLightX = FMath::Min(MinLightX, L.LocalPosCm.X);
				MaxLightX = FMath::Max(MaxLightX, L.LocalPosCm.X);
				(*LObj)->TryGetStringField(TEXT("kind"), L.Kind);
				FString RoleStr;
				if ((*LObj)->TryGetStringField(TEXT("role"), RoleStr) && !RoleStr.IsEmpty())
				{
					L.Role = FName(*RoleStr);
				}
				FVector Col;
				if (TryReadVector3(*LObj, TEXT("colorLinear"), Col))
				{
					L.ColorLinear = FLinearColor(Col.X, Col.Y, Col.Z, 1.f);
				}
				if ((*LObj)->TryGetNumberField(TEXT("intensityCd"), Num) && Num > 0.0) { L.IntensityCd = static_cast<float>(Num); }
				if ((*LObj)->TryGetNumberField(TEXT("diameterCm"), Num) && Num > 0.0) { L.DiameterCm = static_cast<float>(Num); }
				if ((*LObj)->TryGetNumberField(TEXT("rangeCm"), Num) && Num > 10.0) { L.RangeCm = static_cast<float>(Num); }
				if ((*LObj)->TryGetNumberField(TEXT("maxDrawCm"), Num) && Num > 10.0) { L.MaxDrawCm = static_cast<float>(Num); }
				OutVeh.Lights.Add(MoveTemp(L));
			}
		}
		if (MaxLightX - MinLightX > 200.f)
		{
			OutVeh.ChassisLengthCm = MaxLightX - MinLightX + 10.f;
		}
		return true;
	}

	/** Extracts "outlook.vehicle" (core.json) or top-level "vehicle" (szene.json) from a parsed JSON root. */
	TSharedPtr<FJsonObject> ExtractVehicleObjectFromRoot(const TSharedPtr<FJsonObject>& Root)
	{
		if (!Root.IsValid())
		{
			return nullptr;
		}
		const TSharedPtr<FJsonObject>* OutlookObj = nullptr;
		if (Root->TryGetObjectField(TEXT("outlook"), OutlookObj) && OutlookObj && OutlookObj->IsValid())
		{
			const TSharedPtr<FJsonObject>* VehObj = nullptr;
			if ((*OutlookObj)->TryGetObjectField(TEXT("vehicle"), VehObj) && VehObj && VehObj->IsValid())
			{
				return *VehObj;
			}
		}
		const TSharedPtr<FJsonObject>* TopVehObj = nullptr;
		if (Root->TryGetObjectField(TEXT("vehicle"), TopVehObj) && TopVehObj && TopVehObj->IsValid())
		{
			return *TopVehObj;
		}
		// Direct vehicle object if caller passed a standalone vehicle JSON
		if (Root->HasField(TEXT("wheels")))
		{
			return Root;
		}
		return nullptr;
	}

	FVector EvalCubicHermite(const FVector& P0, const FVector& M0, const FVector& P1, const FVector& M1, float T)
	{
		const float T2 = T * T;
		const float T3 = T2 * T;
		const float H00 = 2.f * T3 - 3.f * T2 + 1.f;
		const float H10 = T3 - 2.f * T2 + T;
		const float H01 = -2.f * T3 + 3.f * T2;
		const float H11 = T3 - T2;
		return P0 * H00 + M0 * H10 + P1 * H01 + M1 * H11;
	}

	FVector EvalCubicHermiteDeriv(const FVector& P0, const FVector& M0, const FVector& P1, const FVector& M1, float T)
	{
		const float T2 = T * T;
		const float D00 = 6.f * T2 - 6.f * T;
		const float D10 = 3.f * T2 - 4.f * T + 1.f;
		const float D01 = -6.f * T2 + 6.f * T;
		const float D11 = 3.f * T2 - 2.f * T;
		return P0 * D00 + M0 * D10 + P1 * D01 + M1 * D11;
	}

	FVector ComputeRightNormal2D(const FVector& Tangent)
	{
		const FVector Fwd = Tangent.GetSafeNormal2D();
		if (Fwd.IsNearlyZero())
		{
			return FVector(0.f, 1.f, 0.f);
		}
		return FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal2D();
	}

	void SubdividePolyline(const TArray<FVector>& Input, float MaxSegLenCm, TArray<FVector>& OutPoints)
	{
		OutPoints.Reset();
		if (Input.IsEmpty())
		{
			return;
		}
		OutPoints.Add(Input[0]);
		for (int32 i = 1; i < Input.Num(); ++i)
		{
			const FVector A = Input[i - 1];
			const FVector B = Input[i];
			const float Len = FVector::Dist(A, B);
			if (Len < 1.f)
			{
				continue;
			}
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / FMath::Max(50.f, MaxSegLenCm)));
			for (int32 s = 1; s <= Steps; ++s)
			{
				const float Alpha = static_cast<float>(s) / static_cast<float>(Steps);
				OutPoints.Add(FMath::Lerp(A, B, Alpha));
			}
		}
	}

	void ConfigureColliderResponses(UPrimitiveComponent* Prim, bool bWalkableTop)
	{
		if (!Prim)
		{
			return;
		}
		Prim->SetSimulatePhysics(false);
		Prim->SetEnableGravity(false);
		Prim->SetGenerateOverlapEvents(false);
		Prim->SetCanEverAffectNavigation(false);
		Prim->CanCharacterStepUpOn = bWalkableTop ? ECB_Yes : ECB_No;
		Prim->SetCollisionObjectType(ECC_WorldDynamic);
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Prim->SetCollisionResponseToAllChannels(ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Prim->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
	}
}

// ============================================================================
// OutpostTrafficRules
// ============================================================================

namespace OutpostTrafficRules
{
	FString ResolveWorldMeshAssetPath(const FString& MeshNameOrPath)
	{
		if (MeshNameOrPath.IsEmpty())
		{
			return FString();
		}
		if (MeshNameOrPath.StartsWith(TEXT("/Game/")) || MeshNameOrPath.StartsWith(TEXT("/Engine/")))
		{
			return MeshNameOrPath;
		}
		// Matches OutpostScene.cpp:580 convention for World kit static meshes
		return FString::Printf(TEXT("/Game/World/Meshes/%s.%s"), *MeshNameOrPath, *MeshNameOrPath);
	}

	bool LoadVehicleSpecFromFile(const FString& FilePath, FOutpostTrafficVehicleDef& OutVehicle, FString* OutWarning)
	{
		FString Warn;
		TSharedPtr<FJsonObject> Root;
		if (!TryParseJsonFileObject(FilePath, Root, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}
		TSharedPtr<FJsonObject> VehObj = ExtractVehicleObjectFromRoot(Root);
		if (!VehObj.IsValid())
		{
			if (OutWarning)
			{
				*OutWarning = FString::Printf(TEXT("No outlook.vehicle or vehicle block in: %s"), *FilePath);
			}
			return false;
		}
		if (!ParseOutlookVehicleObject(VehObj, OutVehicle, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}
		return true;
	}

	bool LoadConfigFromFile(const FString& FilePath, FOutpostTrafficConfig& OutConfig, FString* OutWarning)
	{
		OutConfig = FOutpostTrafficConfig();
		FString Warn;
		TSharedPtr<FJsonObject> Root;
		if (!TryParseJsonFileObject(FilePath, Root, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}

		double Num = 0.0;
		if (Root->TryGetNumberField(TEXT("version"), Num)) { OutConfig.Version = static_cast<int32>(Num); }
		Root->TryGetStringField(TEXT("mapKey"), OutConfig.MapKey);
		if (OutConfig.MapKey.IsEmpty()) { OutConfig.MapKey = TEXT("clemency_post_relief"); }
		Root->TryGetStringField(TEXT("roadFile"), OutConfig.RoadFile);
		Root->TryGetStringField(TEXT("coreVehicleFile"), OutConfig.CoreVehicleFile);
		Root->TryGetStringField(TEXT("vehicleFile"), OutConfig.VehicleFile);

		const TSharedPtr<FJsonObject>* SchedObj = nullptr;
		if (Root->TryGetObjectField(TEXT("schedule"), SchedObj) && SchedObj && SchedObj->IsValid())
		{
			if ((*SchedObj)->TryGetNumberField(TEXT("maxConcurrentTrucks"), Num))
			{
				OutConfig.Schedule.MaxConcurrentTrucks = FMath::Clamp(static_cast<int32>(Num), 1, HardMaxConcurrentTrucks);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("cadenceSeconds"), Num) && Num >= 10.0)
			{
				OutConfig.Schedule.CadenceSeconds = Num;
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("gateStopDurationSeconds"), Num) && Num >= 0.0)
			{
				OutConfig.Schedule.GateStopDurationSeconds = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("cruiseSpeedCmPerSec"), Num) && Num >= 50.0)
			{
				OutConfig.Schedule.CruiseSpeedCmPerSec = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("gateApproachSpeedCmPerSec"), Num) && Num >= 40.0)
			{
				OutConfig.Schedule.GateApproachSpeedCmPerSec = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("reverseSpeedCmPerSec"), Num) && Num >= 30.0)
			{
				OutConfig.Schedule.ReverseSpeedCmPerSec = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("obstacleStopDistanceCm"), Num) && Num >= 150.0)
			{
				OutConfig.Schedule.ObstacleStopDistanceCm = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("obstacleCheckCorridorHalfWidthCm"), Num) && Num >= 80.0)
			{
				OutConfig.Schedule.ObstacleCheckCorridorHalfWidthCm = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("blockedWaitBeforeReverseSeconds"), Num) && Num >= 1.0)
			{
				OutConfig.Schedule.BlockedWaitBeforeReverseSeconds = Num;
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("gateCombatCheckRadiusCm"), Num) && Num >= 300.0)
			{
				OutConfig.Schedule.GateCombatCheckRadiusCm = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("gateCombatHoldOffsetCm"), Num) && Num >= 200.0)
			{
				OutConfig.Schedule.GateCombatHoldOffsetCm = static_cast<float>(Num);
			}
			if ((*SchedObj)->TryGetNumberField(TEXT("headlightShadowMaxDistanceCm"), Num) && Num >= 0.0)
			{
				OutConfig.Schedule.HeadlightShadowMaxDistanceCm = static_cast<float>(Num);
			}
			FString HornStr;
			if ((*SchedObj)->TryGetStringField(TEXT("hornCueId"), HornStr) && !HornStr.IsEmpty())
			{
				OutConfig.Schedule.HornCueId = FName(*HornStr);
			}
		}

		// 1. Load road from optional external roadFile (3D-Pflanzen) or inline "road" block.
		TSharedPtr<FJsonObject> RoadObj;
		if (!OutConfig.RoadFile.IsEmpty())
		{
			const FString ExternalRoadPath = FPaths::IsRelative(OutConfig.RoadFile)
				? (FPaths::ProjectContentDir() / OutConfig.RoadFile)
				: OutConfig.RoadFile;
			if (!TryParseJsonFileObject(ExternalRoadPath, RoadObj, Warn))
			{
				if (OutWarning) { *OutWarning = Warn; }
				return false;
			}
			const TSharedPtr<FJsonObject>* NestedRoad = nullptr;
			if (RoadObj->TryGetObjectField(TEXT("road"), NestedRoad) && NestedRoad && NestedRoad->IsValid())
			{
				RoadObj = *NestedRoad;
			}
		}
		else
		{
			const TSharedPtr<FJsonObject>* InlineRoad = nullptr;
			if (Root->TryGetObjectField(TEXT("road"), InlineRoad) && InlineRoad)
			{
				RoadObj = *InlineRoad;
			}
		}
		if (!ParseRoadObject(RoadObj, OutConfig.Road, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}

		// 2. Load vehicle (jam/welt 668e8f3 format):
		//    Priority A: explicit vehicleFile (fails with warning if explicitly set and missing!)
		//    Priority B: World/core.json -> outlook.vehicle (if present on disk after core_install.py)
		//    Priority C: inline "vehicle" fallback block in traffic.json (exact same outlook.vehicle schema)
		bool bVehicleLoaded = false;
		if (!OutConfig.VehicleFile.IsEmpty())
		{
			const FString ExternalVehPath = FPaths::IsRelative(OutConfig.VehicleFile)
				? (FPaths::ProjectContentDir() / OutConfig.VehicleFile)
				: OutConfig.VehicleFile;
			if (!LoadVehicleSpecFromFile(ExternalVehPath, OutConfig.Vehicle, &Warn))
			{
				if (OutWarning) { *OutWarning = Warn; }
				return false;
			}
			bVehicleLoaded = true;
		}

		if (!bVehicleLoaded && !OutConfig.CoreVehicleFile.IsEmpty())
		{
			const FString CorePath = FPaths::IsRelative(OutConfig.CoreVehicleFile)
				? (FPaths::ProjectContentDir() / OutConfig.CoreVehicleFile)
				: OutConfig.CoreVehicleFile;
			if (IFileManager::Get().FileExists(*CorePath))
			{
				FString CoreWarn;
				if (LoadVehicleSpecFromFile(CorePath, OutConfig.Vehicle, &CoreWarn))
				{
					bVehicleLoaded = true;
				}
				else
				{
					UE_LOG(LogOutpostTraffic, Warning, TEXT("World/core.json present but outlook.vehicle unreadable (%s); checking inline fallback."), *CoreWarn);
				}
			}
		}

		if (!bVehicleLoaded)
		{
			const TSharedPtr<FJsonObject>* InlineVeh = nullptr;
			if (Root->TryGetObjectField(TEXT("vehicle"), InlineVeh) && InlineVeh && InlineVeh->IsValid())
			{
				if (!ParseOutlookVehicleObject(*InlineVeh, OutConfig.Vehicle, Warn))
				{
					if (OutWarning) { *OutWarning = Warn; }
					return false;
				}
				bVehicleLoaded = true;
			}
		}

		if (!bVehicleLoaded)
		{
			if (OutWarning) { *OutWarning = TEXT("Traffic config has no valid outlook.vehicle or inline vehicle spec."); }
			return false;
		}

		return true;
	}

	bool BuildCompiledPath(
		const FOutpostTrafficRoadDef& Road,
		const FOutpostTrafficScheduleConfig& Schedule,
		FOutpostTrafficCompiledPath& OutPath,
		FString* OutWarning)
	{
		OutPath = FOutpostTrafficCompiledPath();
		if (Road.CenterLineCm.Num() < 2)
		{
			if (OutWarning) { *OutWarning = TEXT("Cannot compile traffic road: fewer than 2 centerline points."); }
			return false;
		}

		const float LaneHalfSpacing = FMath::Clamp(Road.WidthCm * 0.25f, 150.f, 380.f);
		OutPath.LaneHalfSpacingCm = LaneHalfSpacing;

		TArray<FVector> RawLoop;
		int32 InboundEndRawIdx = 0;
		int32 OutboundStartRawIdx = 0;

		if (Road.bOneWayWithTurnaround)
		{
			const int32 N = Road.CenterLineCm.Num();
			TArray<FVector> Tangents;
			Tangents.SetNum(N);
			for (int32 i = 0; i < N; ++i)
			{
				const FVector Prev = Road.CenterLineCm[FMath::Max(0, i - 1)];
				const FVector Next = Road.CenterLineCm[FMath::Min(N - 1, i + 1)];
				Tangents[i] = (Next - Prev).GetSafeNormal2D();
				if (Tangents[i].IsNearlyZero())
				{
					Tangents[i] = FVector(0.f, 1.f, 0.f);
				}
			}

			// 1. Inbound right-hand lane
			for (int32 i = 0; i < N; ++i)
			{
				const FVector R = ComputeRightNormal2D(Tangents[i]);
				RawLoop.Add(Road.CenterLineCm[i] + R * LaneHalfSpacing);
			}
			InboundEndRawIdx = RawLoop.Num() - 1;

			// 2. Smooth 180-degree bulb turnaround around Turnaround.CenterCm with RadiusCm
			const FVector EndTangent = Tangents.Last();
			const FVector EndRight = ComputeRightNormal2D(EndTangent);
			const FVector InEnd = RawLoop.Last();
			const FVector OutStart = Road.CenterLineCm.Last() - EndRight * LaneHalfSpacing;
			const float Radius = FMath::Max(Road.Turnaround.RadiusCm, LaneHalfSpacing * 1.4f);

			FVector TurnCenter = Road.Turnaround.CenterCm;
			if (FVector::Dist2D(TurnCenter, Road.CenterLineCm.Last()) < 10.f)
			{
				TurnCenter = Road.CenterLineCm.Last() + EndTangent * Radius;
			}
			TurnCenter.Z = Road.CenterLineCm.Last().Z;

			const FVector Apex = TurnCenter + EndTangent * Radius;
			const FVector RightSide = TurnCenter + EndRight * Radius;
			const FVector LeftSide = TurnCenter - EndRight * Radius;

			const float Handle = Radius * 1.15f;
			const FVector LoopPts[5] = { InEnd, RightSide, Apex, LeftSide, OutStart };
			const FVector LoopTans[5] = {
				EndTangent * Handle,
				EndTangent * Handle,
				-EndRight * Handle,
				-EndTangent * Handle,
				-EndTangent * Handle
			};
			constexpr int32 ArcSubSteps = 5;
			for (int32 Seg = 0; Seg < 4; ++Seg)
			{
				for (int32 s = 1; s <= ArcSubSteps; ++s)
				{
					const float T = static_cast<float>(s) / static_cast<float>(ArcSubSteps);
					FVector P = EvalCubicHermite(LoopPts[Seg], LoopTans[Seg], LoopPts[Seg + 1], LoopTans[Seg + 1], T);
					P.Z = Road.CenterLineCm.Last().Z;
					RawLoop.Add(P);
				}
			}
			OutboundStartRawIdx = RawLoop.Num() - 1;

			// 3. Outbound return lane
			for (int32 i = N - 2; i >= 0; --i)
			{
				const FVector R = ComputeRightNormal2D(Tangents[i]);
				RawLoop.Add(Road.CenterLineCm[i] - R * LaneHalfSpacing);
			}
		}
		else
		{
			RawLoop = Road.CenterLineCm;
			InboundEndRawIdx = RawLoop.Num() / 2;
			OutboundStartRawIdx = InboundEndRawIdx;
		}

		const FVector InboundEndPos = RawLoop[FMath::Clamp(InboundEndRawIdx, 0, RawLoop.Num() - 1)];
		const FVector OutboundStartPos = RawLoop[FMath::Clamp(OutboundStartRawIdx, 0, RawLoop.Num() - 1)];
		SubdividePolyline(RawLoop, 220.f, OutPath.PointsCm);
		if (OutPath.PointsCm.Num() < 2)
		{
			if (OutWarning) { *OutWarning = TEXT("Compiled traffic path collapsed to fewer than 2 points."); }
			return false;
		}

		const int32 M = OutPath.PointsCm.Num();
		OutPath.CumulativeDistCm.SetNum(M);
		OutPath.Tangents.SetNum(M);
		OutPath.CurvatureRadPerCm.SetNum(M);
		OutPath.ScheduleTimeAtPoint.SetNum(M);

		OutPath.CumulativeDistCm[0] = 0.f;
		for (int32 i = 1; i < M; ++i)
		{
			OutPath.CumulativeDistCm[i] = OutPath.CumulativeDistCm[i - 1] + FVector::Dist(OutPath.PointsCm[i - 1], OutPath.PointsCm[i]);
		}
		OutPath.TotalLengthCm = OutPath.CumulativeDistCm.Last();
		if (OutPath.TotalLengthCm < 200.f)
		{
			if (OutWarning) { *OutWarning = TEXT("Compiled traffic road is too short (< 2 m)."); }
			return false;
		}

		for (int32 i = 0; i < M; ++i)
		{
			const FVector A = OutPath.PointsCm[FMath::Max(0, i - 1)];
			const FVector B = OutPath.PointsCm[FMath::Min(M - 1, i + 1)];
			FVector T = (B - A).GetSafeNormal();
			if (T.IsNearlyZero()) { T = FVector::ForwardVector; }
			OutPath.Tangents[i] = T;
		}

		for (int32 i = 0; i < M; ++i)
		{
			const int32 PrevI = FMath::Max(0, i - 1);
			const int32 NextI = FMath::Min(M - 1, i + 1);
			const float Ds = OutPath.CumulativeDistCm[NextI] - OutPath.CumulativeDistCm[PrevI];
			if (Ds > 1.f)
			{
				const FVector T0 = OutPath.Tangents[PrevI].GetSafeNormal2D();
				const FVector T1 = OutPath.Tangents[NextI].GetSafeNormal2D();
				const float CrossZ = T0.X * T1.Y - T0.Y * T1.X;
				const float Dot = FMath::Clamp(T0.X * T1.X + T0.Y * T1.Y, -1.f, 1.f);
				const float SignedAngle = FMath::Atan2(CrossZ, Dot);
				OutPath.CurvatureRadPerCm[i] = SignedAngle / Ds;
			}
			else
			{
				OutPath.CurvatureRadPerCm[i] = 0.f;
			}
		}

		auto FindClosestIndexInRange = [&](const FVector& Target, int32 MinIdx, int32 MaxIdx) -> int32
		{
			int32 Best = FMath::Clamp(MinIdx, 0, M - 1);
			float BestDistSq = FLT_MAX;
			for (int32 i = FMath::Clamp(MinIdx, 0, M - 1); i <= FMath::Clamp(MaxIdx, 0, M - 1); ++i)
			{
				const float D2 = FVector::DistSquared2D(OutPath.PointsCm[i], Target);
				if (D2 < BestDistSq)
				{
					BestDistSq = D2;
					Best = i;
				}
			}
			return Best;
		};

		const int32 InboundIdx = FindClosestIndexInRange(InboundEndPos, 0, M - 1);
		const int32 OutboundIdx = FindClosestIndexInRange(OutboundStartPos, InboundIdx, M - 1);
		OutPath.InboundEndDistanceCm = OutPath.CumulativeDistCm[InboundIdx];
		OutPath.OutboundStartDistanceCm = OutPath.CumulativeDistCm[OutboundIdx];

		OutPath.GateDwellSeconds = Schedule.GateStopDurationSeconds;
		if (!Road.Stops.IsEmpty())
		{
			const int32 StopIdx = FindClosestIndexInRange(Road.Stops[0].PosCm, 0, InboundIdx);
			OutPath.GateStopDistanceCm = OutPath.CumulativeDistCm[StopIdx];
			OutPath.GateStopPosCm = OutPath.PointsCm[StopIdx];
			if (Road.Stops[0].DwellSeconds >= 0.f)
			{
				OutPath.GateDwellSeconds = Road.Stops[0].DwellSeconds;
			}
		}
		else
		{
			OutPath.GateStopDistanceCm = OutPath.InboundEndDistanceCm;
			OutPath.GateStopPosCm = OutPath.PointsCm[InboundIdx];
		}

		const float CruiseV = FMath::Max(50.f, Schedule.CruiseSpeedCmPerSec);
		const float GateV = FMath::Clamp(Schedule.GateApproachSpeedCmPerSec, 40.f, CruiseV);
		constexpr float SlowZoneCm = 1600.f;

		auto SegmentSpeedAtDist = [&](float DistCm) -> float
		{
			if (DistCm >= OutPath.InboundEndDistanceCm - 200.f && DistCm <= OutPath.OutboundStartDistanceCm + 400.f)
			{
				return GateV;
			}
			const float DistToStop = FMath::Abs(DistCm - OutPath.GateStopDistanceCm);
			if (DistToStop < SlowZoneCm)
			{
				const float Alpha = FMath::Clamp(DistToStop / SlowZoneCm, 0.f, 1.f);
				return FMath::Lerp(GateV, CruiseV, FMath::SmoothStep(0.f, 1.f, Alpha));
			}
			return CruiseV;
		};

		OutPath.ScheduleTimeAtPoint[0] = 0.0;
		bool bInsertedDwell = false;
		double TimeAcc = 0.0;
		for (int32 i = 1; i < M; ++i)
		{
			const float D0 = OutPath.CumulativeDistCm[i - 1];
			const float D1 = OutPath.CumulativeDistCm[i];
			const float SegLen = D1 - D0;
			const float MidD = 0.5f * (D0 + D1);
			const float V = SegmentSpeedAtDist(MidD);
			TimeAcc += static_cast<double>(SegLen / FMath::Max(30.f, V));
			if (!bInsertedDwell && D1 >= OutPath.GateStopDistanceCm - 1.f)
			{
				bInsertedDwell = true;
				OutPath.GateStopArriveTimeSeconds = TimeAcc;
				TimeAcc += static_cast<double>(OutPath.GateDwellSeconds);
				OutPath.GateStopDepartTimeSeconds = TimeAcc;
			}
			OutPath.ScheduleTimeAtPoint[i] = TimeAcc;
		}
		if (!bInsertedDwell)
		{
			OutPath.GateStopArriveTimeSeconds = TimeAcc;
			OutPath.GateStopDepartTimeSeconds = TimeAcc;
		}
		OutPath.TotalTripDurationSeconds = TimeAcc;
		OutPath.bValid = true;
		return true;
	}

	int32 MakeDeterministicTruckId(const FString& MapKey, int32 SlotIndex)
	{
		const FString Seed = FString::Printf(TEXT("%s/military_road/%d"), *MapKey, SlotIndex);
		const FTCHARToUTF8 Utf8(*Seed);
		const uint32 Hash = FCrc::MemCrc32(Utf8.Get(), Utf8.Length(), 0);
		const int32 Positive = static_cast<int32>(Hash & 0x7FFFFFFFu);
		return Positive == 0 ? 1 : Positive;
	}

	void SamplePathAtDistance(
		const FOutpostTrafficCompiledPath& Path,
		float DistanceCm,
		FVector& OutLocationCm,
		FVector& OutTangent,
		float& OutCurvatureRadPerCm)
	{
		if (!Path.bValid || Path.PointsCm.Num() < 2)
		{
			OutLocationCm = FVector::ZeroVector;
			OutTangent = FVector::ForwardVector;
			OutCurvatureRadPerCm = 0.f;
			return;
		}

		const float ClampedDist = FMath::Clamp(DistanceCm, 0.f, Path.TotalLengthCm);
		const int32 M = Path.PointsCm.Num();
		int32 Lo = 0;
		int32 Hi = M - 1;
		while (Lo + 1 < Hi)
		{
			const int32 Mid = (Lo + Hi) / 2;
			if (Path.CumulativeDistCm[Mid] <= ClampedDist)
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}

		const float D0 = Path.CumulativeDistCm[Lo];
		const float D1 = Path.CumulativeDistCm[Hi];
		const float Alpha = (D1 > D0 + KINDA_SMALL_NUMBER) ? FMath::Clamp((ClampedDist - D0) / (D1 - D0), 0.f, 1.f) : 0.f;
		OutLocationCm = FMath::Lerp(Path.PointsCm[Lo], Path.PointsCm[Hi], Alpha);
		OutTangent = FMath::Lerp(Path.Tangents[Lo], Path.Tangents[Hi], Alpha).GetSafeNormal();
		if (OutTangent.IsNearlyZero())
		{
			OutTangent = FVector::ForwardVector;
		}
		OutCurvatureRadPerCm = FMath::Lerp(Path.CurvatureRadPerCm[Lo], Path.CurvatureRadPerCm[Hi], Alpha);
	}

	void EvaluateUndisturbedSchedule(
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		double EffectiveElapsedSeconds,
		float& OutDistanceCm,
		float& OutSpeedCmPerSec,
		bool& bOutAtGateStop,
		bool& bOutFinished)
	{
		OutDistanceCm = 0.f;
		OutSpeedCmPerSec = 0.f;
		bOutAtGateStop = false;
		bOutFinished = false;

		if (!Path.bValid || Path.PointsCm.Num() < 2)
		{
			bOutFinished = true;
			return;
		}
		if (EffectiveElapsedSeconds < 0.0)
		{
			OutDistanceCm = 0.f;
			OutSpeedCmPerSec = 0.f;
			return;
		}
		if (EffectiveElapsedSeconds >= Path.TotalTripDurationSeconds)
		{
			OutDistanceCm = Path.TotalLengthCm;
			OutSpeedCmPerSec = 0.f;
			bOutFinished = true;
			return;
		}

		if (Path.GateDwellSeconds > 0.f
			&& EffectiveElapsedSeconds >= Path.GateStopArriveTimeSeconds
			&& EffectiveElapsedSeconds <= Path.GateStopDepartTimeSeconds)
		{
			OutDistanceCm = Path.GateStopDistanceCm;
			OutSpeedCmPerSec = 0.f;
			bOutAtGateStop = true;
			return;
		}

		const int32 M = Path.PointsCm.Num();
		int32 Lo = 0;
		int32 Hi = M - 1;
		while (Lo + 1 < Hi)
		{
			const int32 Mid = (Lo + Hi) / 2;
			if (Path.ScheduleTimeAtPoint[Mid] <= EffectiveElapsedSeconds)
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}

		const double T0 = Path.ScheduleTimeAtPoint[Lo];
		const double T1 = Path.ScheduleTimeAtPoint[Hi];
		const double Dt = T1 - T0;
		if (Dt > 1e-5)
		{
			const bool bContainsGateDwell = Path.GateDwellSeconds > 0.f
				&& T0 < Path.GateStopArriveTimeSeconds
				&& T1 >= Path.GateStopDepartTimeSeconds;
			const double EffectiveT1 = bContainsGateDwell ? Path.GateStopArriveTimeSeconds : T1;
			const double EffDt = FMath::Max(1e-4, EffectiveT1 - T0);
			const float Alpha = static_cast<float>(FMath::Clamp((EffectiveElapsedSeconds - T0) / EffDt, 0.0, 1.0));
			OutDistanceCm = FMath::Lerp(Path.CumulativeDistCm[Lo], Path.CumulativeDistCm[Hi], Alpha);
			OutSpeedCmPerSec = static_cast<float>((Path.CumulativeDistCm[Hi] - Path.CumulativeDistCm[Lo]) / EffDt);
		}
		else
		{
			OutDistanceCm = Path.CumulativeDistCm[Lo];
			OutSpeedCmPerSec = Schedule.CruiseSpeedCmPerSec;
		}
	}

	float ComputeWheelPitchDegrees(float SignedWheelTravelCm, float WheelRadiusCm, float SpinSign)
	{
		const float SafeRadius = FMath::Max(5.f, WheelRadiusCm);
		const float SafeSign = SpinSign >= 0.f ? 1.f : -1.f;
		// Exact kern-einbau.md formula: PitchDeg = (SignedTravel / RadiusCm) * (180 / PI) * SpinSign
		return (SignedWheelTravelCm / SafeRadius) * (180.f / PI) * SafeSign;
	}

	float ComputeWheelCurveArcScale(float CurvatureRadPerCm, float WheelLateralYCm)
	{
		// Inner wheel on curve travels shorter distance, outer wheel travels longer distance.
		return FMath::Clamp(1.f - CurvatureRadPerCm * WheelLateralYCm, 0.35f, 1.65f);
	}

	float ComputeWheelSteerAngleDegrees(float CurvatureRadPerCm, float WheelbaseCm, float WheelLateralYCm, float MaxSteerDeg)
	{
		const float SafeWheelbase = FMath::Max(50.f, WheelbaseCm);
		const float Denom = FMath::Max(0.25f, 1.f - CurvatureRadPerCm * WheelLateralYCm);
		const float RawDeg = FMath::RadiansToDegrees(FMath::Atan2(SafeWheelbase * CurvatureRadPerCm, Denom));
		return FMath::Clamp(RawDeg, -MaxSteerDeg, MaxSteerDeg);
	}

	FOutpostTrafficTruckSample EvaluateTruckAtServerTime(
		const FOutpostTrafficTruckState& Truck,
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		const FOutpostTrafficVehicleDef& Vehicle,
		double ServerNow)
	{
		FOutpostTrafficTruckSample Out;
		if (!Path.bValid)
		{
			Out.bFinished = true;
			return Out;
		}

		// Case 1: Gate-combat turnaround (stop outside gate combat zone -> smooth 180-deg U-turn -> outbound lane)
		if (Truck.bAbortingForGateCombat)
		{
			Out.bIsGateCombatTurnaround = true;
			const double EffectiveNow = Truck.bStoppedForObstacle ? Truck.StopStartedServerTimeSeconds : ServerNow;
			const double AbortElapsed = FMath::Max(0.0, (EffectiveNow - Truck.AbortStartedServerTimeSeconds) - Truck.AbortPausedSeconds);

			FVector InPos, InTan;
			float InCurv = 0.f;
			SamplePathAtDistance(Path, Truck.AbortStartDistanceCm, InPos, InTan, InCurv);

			const float DistFromGateEnd = FMath::Max(0.f, Path.InboundEndDistanceCm - Truck.AbortStartDistanceCm);
			const float OutboundMirrorDist = FMath::Clamp(Path.OutboundStartDistanceCm + DistFromGateEnd, Path.OutboundStartDistanceCm, Path.TotalLengthCm);
			FVector OutPos, OutTan;
			float OutCurv = 0.f;
			SamplePathAtDistance(Path, OutboundMirrorDist, OutPos, OutTan, OutCurv);

			if (AbortElapsed < static_cast<double>(GateCombatPauseSeconds))
			{
				Out.bActive = true;
				Out.bStopped = true;
				Out.LocationCm = InPos;
				Out.ForwardDir = InTan;
				Out.Rotation = InTan.Rotation();
				Out.PathDistanceCm = Truck.AbortStartDistanceCm;
				Out.SignedTravelDistanceCm = Truck.AbortStartDistanceCm;
				Out.SpeedCmPerSec = 0.f;
				Out.CurvatureRadPerCm = 0.f;
				Out.FrontSteerAngleDeg = 0.f;
				return Out;
			}

			const double TurnElapsed = AbortElapsed - static_cast<double>(GateCombatPauseSeconds);
			const float UTurnArcRadius = FMath::Max(160.f, 0.5f * FVector::Dist2D(InPos, OutPos));
			const float UTurnArcLen = PI * UTurnArcRadius;

			if (TurnElapsed < static_cast<double>(GateCombatUTurnDurationSeconds))
			{
				const float Alpha = static_cast<float>(FMath::Clamp(TurnElapsed / static_cast<double>(GateCombatUTurnDurationSeconds), 0.0, 1.0));
				const float SmoothT = FMath::SmoothStep(0.f, 1.f, Alpha);
				const float Handle = UTurnArcRadius * 1.35f;
				const FVector Pos = EvalCubicHermite(InPos, InTan * Handle, OutPos, OutTan * Handle, SmoothT);
				const FVector Deriv = EvalCubicHermiteDeriv(InPos, InTan * Handle, OutPos, OutTan * Handle, SmoothT);
				const FVector Fwd = Deriv.IsNearlyZero() ? OutTan : Deriv.GetSafeNormal();

				const float TurnSign = (FVector::CrossProduct(InTan, (OutPos - InPos).GetSafeNormal2D()).Z >= 0.f) ? 1.f : -1.f;
				const float TurnCurv = TurnSign / UTurnArcRadius;

				Out.bActive = true;
				Out.bStopped = Truck.bStoppedForObstacle;
				Out.LocationCm = Pos;
				Out.ForwardDir = Fwd;
				Out.Rotation = Fwd.Rotation();
				Out.PathDistanceCm = FMath::Lerp(Truck.AbortStartDistanceCm, OutboundMirrorDist, SmoothT);
				Out.SignedTravelDistanceCm = Truck.AbortStartDistanceCm + UTurnArcLen * SmoothT;
				Out.SpeedCmPerSec = Truck.bStoppedForObstacle ? 0.f : (UTurnArcLen / GateCombatUTurnDurationSeconds);
				Out.CurvatureRadPerCm = TurnCurv;
				Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(TurnCurv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
				return Out;
			}

			const double OutDriveSec = TurnElapsed - static_cast<double>(GateCombatUTurnDurationSeconds);
			const float OutDist = OutboundMirrorDist + static_cast<float>(OutDriveSec) * Schedule.CruiseSpeedCmPerSec;
			if (OutDist >= Path.TotalLengthCm)
			{
				Out.bFinished = true;
				return Out;
			}
			FVector Pos, Tan;
			float Curv = 0.f;
			SamplePathAtDistance(Path, OutDist, Pos, Tan, Curv);
			Out.bActive = true;
			Out.bStopped = Truck.bStoppedForObstacle;
			Out.LocationCm = Pos;
			Out.ForwardDir = Tan;
			Out.Rotation = Tan.Rotation();
			Out.PathDistanceCm = OutDist;
			Out.SignedTravelDistanceCm = Truck.AbortStartDistanceCm + UTurnArcLen + (OutDist - OutboundMirrorDist);
			Out.SpeedCmPerSec = Truck.bStoppedForObstacle ? 0.f : Schedule.CruiseSpeedCmPerSec;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 2: Slow reverse out after >= 20 s obstacle block
		if (Truck.bReversingOut)
		{
			Out.bIsReversing = true;
			const double EffectiveNow = Truck.bStoppedForObstacle ? Truck.StopStartedServerTimeSeconds : ServerNow;
			const double RevElapsed = FMath::Max(0.0, (EffectiveNow - Truck.ReverseStartedServerTimeSeconds) - Truck.ReversePausedSeconds);
			const float Dist = Truck.ReverseStartDistanceCm - static_cast<float>(RevElapsed) * Schedule.ReverseSpeedCmPerSec;
			if (Dist <= 0.f)
			{
				Out.bFinished = true;
				return Out;
			}
			FVector Pos, Tan;
			float Curv = 0.f;
			SamplePathAtDistance(Path, Dist, Pos, Tan, Curv);
			Out.bActive = true;
			Out.bStopped = Truck.bStoppedForObstacle;
			Out.LocationCm = Pos;
			Out.ForwardDir = Tan;
			Out.Rotation = Tan.Rotation();
			Out.PathDistanceCm = Dist;
			Out.SignedTravelDistanceCm = Dist;
			Out.SpeedCmPerSec = Truck.bStoppedForObstacle ? 0.f : -Schedule.ReverseSpeedCmPerSec;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 3: Stopped for obstacle (hold exact distance, zero speed)
		if (Truck.bStoppedForObstacle)
		{
			FVector Pos, Tan;
			float Curv = 0.f;
			SamplePathAtDistance(Path, Truck.StoppedAtDistanceCm, Pos, Tan, Curv);
			Out.bActive = true;
			Out.bStopped = true;
			Out.LocationCm = Pos;
			Out.ForwardDir = Tan;
			Out.Rotation = Tan.Rotation();
			Out.PathDistanceCm = Truck.StoppedAtDistanceCm;
			Out.SignedTravelDistanceCm = Truck.StoppedAtDistanceCm;
			Out.SpeedCmPerSec = 0.f;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 4: Undisturbed deterministic server-time schedule
		const double EffectiveElapsed = (ServerNow - Truck.ScheduledStartTimeSeconds) - Truck.AccumulatedDelaySeconds;
		if (EffectiveElapsed < 0.0)
		{
			Out.bActive = false;
			return Out;
		}
		float Dist = 0.f;
		float Speed = 0.f;
		bool bAtGateStop = false;
		bool bFinished = false;
		EvaluateUndisturbedSchedule(Path, Schedule, EffectiveElapsed, Dist, Speed, bAtGateStop, bFinished);
		if (bFinished)
		{
			Out.bFinished = true;
			return Out;
		}

		FVector Pos, Tan;
		float Curv = 0.f;
		SamplePathAtDistance(Path, Dist, Pos, Tan, Curv);
		Out.bActive = true;
		Out.bAtGateStop = bAtGateStop;
		Out.bStopped = bAtGateStop;
		Out.LocationCm = Pos;
		Out.ForwardDir = Tan;
		Out.Rotation = Tan.Rotation();
		Out.PathDistanceCm = Dist;
		Out.SignedTravelDistanceCm = Dist;
		Out.SpeedCmPerSec = Speed;
		Out.CurvatureRadPerCm = Curv;
		Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
		return Out;
	}

	bool IsPointOnCargoBed(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& PointWorldCm,
		const FOutpostTrafficVehicleDef& Vehicle)
	{
		const FTransform TruckTransform(TruckRotation, TruckLocationCm);
		const FVector Local = TruckTransform.InverseTransformPosition(PointWorldCm);
		const FVector HalfBed = Vehicle.CargoBedSizeCm * 0.5f;
		const float MinX = Vehicle.CargoBedCenterCm.X - HalfBed.X - 25.f;
		const float MaxX = Vehicle.CargoBedCenterCm.X + HalfBed.X + 25.f;
		const float MinY = Vehicle.CargoBedCenterCm.Y - HalfBed.Y - 25.f;
		const float MaxY = Vehicle.CargoBedCenterCm.Y + HalfBed.Y + 25.f;
		const float BedTopZ = Vehicle.CargoBedCenterCm.Z + HalfBed.Z;
		return Local.X >= MinX && Local.X <= MaxX
			&& Local.Y >= MinY && Local.Y <= MaxY
			&& Local.Z >= BedTopZ - 35.f && Local.Z <= BedTopZ + 220.f;
	}

	bool IsActorInObstacleCorridor(
		const FVector& TruckLocationCm,
		const FRotator& TruckRotation,
		const FVector& ActorLocationCm,
		bool bCheckBehind,
		float StopDistanceCm,
		float CorridorHalfWidthCm,
		float ChassisHalfLengthCm,
		const FOutpostTrafficVehicleDef& Vehicle)
	{
		// Players riding safely on top of the cargo bed never block the truck!
		if (IsPointOnCargoBed(TruckLocationCm, TruckRotation, ActorLocationCm, Vehicle))
		{
			return false;
		}
		const FTransform TruckTransform(TruckRotation, TruckLocationCm);
		const FVector Local = TruckTransform.InverseTransformPosition(ActorLocationCm);

		if (Local.Z < -120.f || Local.Z > Vehicle.ChassisHeightCm + 90.f)
		{
			return false;
		}
		if (FMath::Abs(Local.Y) > CorridorHalfWidthCm)
		{
			return false;
		}

		if (!bCheckBehind)
		{
			return Local.X >= (ChassisHalfLengthCm - 60.f) && Local.X <= (ChassisHalfLengthCm + StopDistanceCm);
		}
		else
		{
			return Local.X <= -(ChassisHalfLengthCm - 60.f) && Local.X >= -(ChassisHalfLengthCm + StopDistanceCm);
		}
	}

	bool ShouldCastHeadlightShadows(float DistanceToViewerCm, float ShadowMaxDistanceCm, int32 QualityTierIndex)
	{
		if (QualityTierIndex < 2 || ShadowMaxDistanceCm <= 0.f)
		{
			return false;
		}
		return DistanceToViewerCm <= ShadowMaxDistanceCm;
	}
}

// ============================================================================
// AOutpostTrafficRelay
// ============================================================================

AOutpostTrafficRelay::AOutpostTrafficRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(4.f);
	SetActorEnableCollision(false);
}

void AOutpostTrafficRelay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostTrafficRelay, PlanSnapshot);
}

AOutpostTrafficRelay* AOutpostTrafficRelay::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostTrafficRelay> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (AOutpostTrafficRelay* Relay = *It; IsValid(Relay))
		{
			return Relay;
		}
	}
	return nullptr;
}

void AOutpostTrafficRelay::SetPlanSnapshotOnServer(const FOutpostTrafficPlanSnapshot& InSnapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	PlanSnapshot = InSnapshot;
	ForceNetUpdate();
}

// ============================================================================
// AOutpostTrafficTruck
// ============================================================================

AOutpostTrafficTruck::AOutpostTrafficTruck()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	SetActorEnableCollision(true);

	// Enemies & bosses strictly ignore trucks (RescueDroneTag + TrafficTruckTag).
	Tags.AddUnique(OutpostEnemyRules::RescueDroneTag);
	Tags.AddUnique(OutpostTrafficRules::TrafficTruckTag);

	OutpostShapes::RequireAssets();

	TruckRoot = CreateDefaultSubobject<USceneComponent>(TEXT("TruckRoot"));
	SetRootComponent(TruckRoot);

	ChassisTiltRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ChassisTiltRoot"));
	ChassisTiltRoot->SetupAttachment(TruckRoot);

	ChassisCollider = CreateDefaultSubobject<UBoxComponent>(TEXT("ChassisCollider"));
	ChassisCollider->SetupAttachment(ChassisTiltRoot);
	ChassisCollider->SetBoxExtent(FVector(215.f, 145.f, 130.f), false);
	ChassisCollider->SetRelativeLocation(FVector(220.f, 0.f, 165.f));
	ConfigureColliderResponses(ChassisCollider, false);

	CargoBedCollider = CreateDefaultSubobject<UBoxComponent>(TEXT("CargoBedCollider"));
	CargoBedCollider->SetupAttachment(ChassisTiltRoot);
	CargoBedCollider->SetBoxExtent(FVector(230.f, 120.f, 12.f), false);
	CargoBedCollider->SetRelativeLocation(FVector(-190.f, 0.f, 175.f));
	ConfigureColliderResponses(CargoBedCollider, true);
}

float AOutpostTrafficTruck::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	(void)DamageAmount;
	(void)DamageEvent;
	(void)EventInstigator;
	(void)DamageCauser;
	// Trucks take 0 damage; bullets bounce off ChassisCollider / CargoBedCollider.
	return 0.f;
}

void AOutpostTrafficTruck::ClearComponents()
{
	if (ImportedBodyMesh)
	{
		ImportedBodyMesh->DestroyComponent();
		ImportedBodyMesh = nullptr;
	}
	for (UStaticMeshComponent* M : PlaceholderMeshes)
	{
		if (M) { M->DestroyComponent(); }
	}
	PlaceholderMeshes.Reset();
	for (USceneComponent* S : WheelSpinNodes)
	{
		if (S) { S->DestroyComponent(); }
	}
	WheelSpinNodes.Reset();
	for (USceneComponent* R : WheelRoots)
	{
		if (R) { R->DestroyComponent(); }
	}
	WheelRoots.Reset();
	for (USpotLightComponent* L : Headlights)
	{
		if (L) { L->DestroyComponent(); }
	}
	Headlights.Reset();
	for (UPointLightComponent* T : Taillights)
	{
		if (T) { T->DestroyComponent(); }
	}
	Taillights.Reset();
	TaillightMaxDrawCm.Reset();
	PerWheelTravelCm.Reset();
}

void AOutpostTrafficTruck::ConfigureTruck(int32 InTruckId, const FOutpostTrafficVehicleDef& InVehicleDef)
{
	BoundTruckId = InTruckId;
	CachedVehicleDef = InVehicleDef;
	bHasPreviousTransform = false;
	bHasPreviousTravel = false;
	PreviousSignedTravelCm = 0.f;

	ClearComponents();
	PerWheelTravelCm.Init(0.f, InVehicleDef.Wheels.Num());

	if (ChassisCollider)
	{
		const float CabHalfLen = FMath::Max(120.f, InVehicleDef.ChassisLengthCm * 0.24f);
		const float ChassisHalfWidth = FMath::Max(70.f, InVehicleDef.ChassisWidthCm * 0.48f);
		const float CabHalfHeight = FMath::Max(70.f, InVehicleDef.ChassisHeightCm * 0.42f);
		ChassisCollider->SetBoxExtent(FVector(CabHalfLen, ChassisHalfWidth, CabHalfHeight), false);
		ChassisCollider->SetRelativeLocation(FVector(InVehicleDef.ChassisLengthCm * 0.23f, 0.f, CabHalfHeight + 45.f));
		ConfigureColliderResponses(ChassisCollider, false);
	}
	if (CargoBedCollider)
	{
		CargoBedCollider->SetBoxExtent(InVehicleDef.CargoBedSizeCm * 0.5f, false);
		CargoBedCollider->SetRelativeLocation(InVehicleDef.CargoBedCenterCm);
		ConfigureColliderResponses(CargoBedCollider, true);
	}

	BuildTruckVisuals(InVehicleDef);
	BuildWheels(InVehicleDef);
	BuildLights(InVehicleDef);
}

void AOutpostTrafficTruck::BuildTruckVisuals(const FOutpostTrafficVehicleDef& Def)
{
	bUsingPlaceholderBody = true;
	const FString BodyPath = OutpostTrafficRules::ResolveWorldMeshAssetPath(Def.BodyMeshName);
	if (!BodyPath.IsEmpty())
	{
		UStaticMesh* BodyMesh = LoadObject<UStaticMesh>(nullptr, *BodyPath);
		if (BodyMesh)
		{
			ImportedBodyMesh = NewObject<UStaticMeshComponent>(this);
			ImportedBodyMesh->SetStaticMesh(BodyMesh);
			ImportedBodyMesh->SetupAttachment(ChassisTiltRoot);
			// Body mesh uses its 4 UCX colliders for solid bullet impacts (no physics simulation!)
			ConfigureColliderResponses(ImportedBodyMesh, true);
			ImportedBodyMesh->RegisterComponent();
			bUsingPlaceholderBody = false;
			return;
		}
		UE_LOG(LogOutpostTraffic, Warning, TEXT("Truck body mesh '%s' (%s) not found; using placeholder chassis."), *Def.BodyMeshName, *BodyPath);
	}
	BuildPlaceholderChassis(Def);
}

void AOutpostTrafficTruck::BuildPlaceholderChassis(const FOutpostTrafficVehicleDef& Def)
{
	const FLinearColor OliveFrame(0.18f, 0.21f, 0.16f, 1.f);
	const FLinearColor CabOlive(0.24f, 0.27f, 0.20f, 1.f);
	const FLinearColor DarkSteel(0.10f, 0.11f, 0.11f, 1.f);
	const FLinearColor CanvasTarpaulin(0.35f, 0.31f, 0.24f, 1.f);
	const FLinearColor DarkOpaqueGlass(0.03f, 0.04f, 0.045f, 1.f);

	auto AddPart = [&](OutpostShapes::EShape Shape, const FVector& Loc, const FVector& Size, const FLinearColor& Col, const FRotator& Rot = FRotator::ZeroRotator)
	{
		if (UStaticMeshComponent* Comp = OutpostShapes::Add(this, ChassisTiltRoot, Shape, Loc, Size, Col, Rot))
		{
			Comp->SetSimulatePhysics(false);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCanEverAffectNavigation(false);
			PlaceholderMeshes.Add(Comp);
		}
	};

	// Heavy frame rails + front bumper (matched to SM_Outlook_Lastwagen ~9.1 m x 3.04 m)
	AddPart(OutpostShapes::EShape::Cube, FVector(0.f, 0.f, 108.f), FVector(Def.ChassisLengthCm * 0.96f, Def.ChassisWidthCm * 0.80f, 52.f), DarkSteel);
	AddPart(OutpostShapes::EShape::Cube, FVector(Def.ChassisLengthCm * 0.49f, 0.f, 104.f), FVector(34.f, Def.ChassisWidthCm * 0.94f, 40.f), DarkSteel);

	// Armored cab + hood + dark opaque windows (no driver figure needed in step 1)
	AddPart(OutpostShapes::EShape::Cube, FVector(215.f, 0.f, 225.f), FVector(230.f, Def.ChassisWidthCm * 0.86f, 180.f), CabOlive);
	AddPart(OutpostShapes::EShape::Cube, FVector(375.f, 0.f, 172.f), FVector(125.f, Def.ChassisWidthCm * 0.78f, 96.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, FVector(332.f, 0.f, 248.f), FVector(12.f, Def.ChassisWidthCm * 0.74f, 68.f), DarkOpaqueGlass);

	// Open military cargo bed floor + side walls (walkable top is CargoBedCollider)
	const FVector BedC = Def.CargoBedCenterCm;
	const FVector BedS = Def.CargoBedSizeCm;
	AddPart(OutpostShapes::EShape::Cube, BedC, BedS, OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(0.f, -(BedS.Y * 0.5f - 8.f), 46.f), FVector(BedS.X, 16.f, 72.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(0.f, (BedS.Y * 0.5f - 8.f), 46.f), FVector(BedS.X, 16.f, 72.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(BedS.X * 0.5f - 8.f, 0.f, 46.f), FVector(16.f, BedS.Y, 72.f), OliveFrame);

	// Supply crates strapped near front of cargo bed (leaving rear clear to ride along)
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(BedS.X * 0.24f, -50.f, 52.f), FVector(120.f, 96.f, 78.f), CanvasTarpaulin);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(BedS.X * 0.22f, 56.f, 42.f), FVector(105.f, 88.f, 60.f), DarkSteel);
}

void AOutpostTrafficTruck::BuildWheels(const FOutpostTrafficVehicleDef& Def)
{
	UStaticMesh* WheelMesh = nullptr;
	const FString WheelPath = OutpostTrafficRules::ResolveWorldMeshAssetPath(Def.WheelMeshName);
	if (!WheelPath.IsEmpty())
	{
		WheelMesh = LoadObject<UStaticMesh>(nullptr, *WheelPath);
		if (!WheelMesh)
		{
			UE_LOG(LogOutpostTraffic, Warning, TEXT("Truck wheel mesh '%s' (%s) not found; using placeholder wheels."), *Def.WheelMeshName, *WheelPath);
		}
	}

	const FLinearColor TireRubber(0.06f, 0.06f, 0.065f, 1.f);
	const FLinearColor WheelRim(0.24f, 0.25f, 0.21f, 1.f);

	for (int32 i = 0; i < Def.Wheels.Num(); ++i)
	{
		const FOutpostTrafficWheelDef& W = Def.Wheels[i];

		// Per kern-einbau.md: mount Yaw + steering Yaw on WheelRoot (NO negative scaling!)
		USceneComponent* SteerNode = NewObject<USceneComponent>(this);
		SteerNode->SetupAttachment(ChassisTiltRoot);
		SteerNode->SetRelativeLocation(W.LocalPosCm);
		SteerNode->SetRelativeRotation(FRotator(0.f, W.MountYawDeg, 0.f));
		SteerNode->RegisterComponent();
		WheelRoots.Add(SteerNode);

		// Local Y-axis roll (Pitch) on child WheelSpinNode: Pitch = (Travel / radiusCm) * (180/PI) * spinSign
		USceneComponent* SpinNode = NewObject<USceneComponent>(this);
		SpinNode->SetupAttachment(SteerNode);
		SpinNode->RegisterComponent();
		WheelSpinNodes.Add(SpinNode);

		if (WheelMesh)
		{
			UStaticMeshComponent* WM = NewObject<UStaticMeshComponent>(this);
			WM->SetStaticMesh(WheelMesh);
			WM->SetupAttachment(SpinNode);
			// Wheels carry NO collision per kern-einbau.md
			WM->SetSimulatePhysics(false);
			WM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			WM->SetCanEverAffectNavigation(false);
			WM->RegisterComponent();
			PlaceholderMeshes.Add(WM);
		}
		else
		{
			const float Diam = FMath::Max(20.f, W.RadiusCm * 2.f);
			if (UStaticMeshComponent* Tire = OutpostShapes::Add(
				this, SpinNode, OutpostShapes::EShape::Cylinder,
				FVector::ZeroVector, FVector(Diam, Diam, 46.f), TireRubber, FRotator(0.f, 0.f, 90.f)))
			{
				Tire->SetSimulatePhysics(false);
				Tire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Tire->SetCanEverAffectNavigation(false);
				PlaceholderMeshes.Add(Tire);
			}
			if (UStaticMeshComponent* Hub = OutpostShapes::Add(
				this, SpinNode, OutpostShapes::EShape::Cylinder,
				FVector::ZeroVector, FVector(Diam * 0.52f, Diam * 0.52f, 50.f), WheelRim, FRotator(0.f, 0.f, 90.f)))
			{
				Hub->SetSimulatePhysics(false);
				Hub->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Hub->SetCanEverAffectNavigation(false);
				PlaceholderMeshes.Add(Hub);
			}
		}
	}
}

void AOutpostTrafficTruck::BuildLights(const FOutpostTrafficVehicleDef& Def)
{
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	for (const FOutpostTrafficLightDef& L : Def.Lights)
	{
		if (L.Role == FName(TEXT("head")))
		{
			if (Headlights.Num() >= OutpostTrafficRules::HardMaxHeadlightsPerTruck)
			{
				continue;
			}
			// Real headlight SpotLight (<= 2 per truck, no shadows in the distance)
			USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
			Spot->SetupAttachment(ChassisTiltRoot);
			Spot->SetRelativeLocation(L.LocalPosCm);
			Spot->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
			Spot->SetIntensityUnits(ELightUnits::Candelas);
			Spot->SetIntensity(L.IntensityCd);
			Spot->SetSourceRadius(L.DiameterCm * 0.5f);
			Spot->SetAttenuationRadius(FMath::Max(L.RangeCm, 1250.f));
			Spot->SetInnerConeAngle(20.f);
			Spot->SetOuterConeAngle(46.f);
			Spot->SetLightColor(L.ColorLinear, false);
			Spot->SetCastShadows(false); // Enabled dynamically only when near viewer & quality >= High
			Spot->SetMaxDrawDistance(L.MaxDrawCm);
			Spot->SetMaxDistanceFadeRange(FMath::Min(1500.f, L.MaxDrawCm * 0.25f));
			Spot->SetVolumetricScatteringIntensity(0.25f);
			Spot->RegisterComponent();
			Headlights.Add(Spot);
		}
		else if (L.Role == FName(TEXT("tail")))
		{
			if (Taillights.Num() >= OutpostTrafficRules::HardMaxTaillightsPerTruck)
			{
				continue;
			}
			// Near-only red taillight PointLight (strictly no shadows, hidden beyond maxDrawCm)
			UPointLightComponent* Tail = NewObject<UPointLightComponent>(this);
			Tail->SetupAttachment(ChassisTiltRoot);
			Tail->SetRelativeLocation(L.LocalPosCm);
			Tail->SetIntensityUnits(ELightUnits::Candelas);
			Tail->SetIntensity(L.IntensityCd);
			Tail->SetSourceRadius(L.DiameterCm * 0.5f);
			Tail->SetAttenuationRadius(L.RangeCm);
			Tail->SetLightColor(L.ColorLinear, false);
			Tail->SetCastShadows(false);
			Tail->SetMaxDrawDistance(L.MaxDrawCm);
			Tail->SetMaxDistanceFadeRange(FMath::Min(500.f, L.MaxDrawCm * 0.25f));
			Tail->SetVolumetricScatteringIntensity(0.f);
			Tail->RegisterComponent();
			Taillights.Add(Tail);
			TaillightMaxDrawCm.Add(L.MaxDrawCm);
		}
	}
}

void AOutpostTrafficTruck::EvaluateGroundPose(
	const FVector& TargetLoc,
	const FRotator& TargetRot,
	FVector& OutConformedLoc,
	FRotator& OutConformedRot) const
{
	OutConformedLoc = TargetLoc;
	OutConformedRot = TargetRot;

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Fwd = TargetRot.Vector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal2D();
	const float HalfWheelbase = FMath::Max(100.f, CachedVehicleDef.WheelbaseCm * 0.5f);
	const float HalfTrack = FMath::Max(60.f, CachedVehicleDef.ChassisWidthCm * 0.40f);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostTrafficGround), false, this);
	auto TraceGroundZ = [&](const FVector& XYPos, float& OutZ) -> bool
	{
		FHitResult Hit;
		const FVector Start = XYPos + FVector(0.f, 0.f, 260.f);
		const FVector End = XYPos - FVector(0.f, 0.f, 420.f);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Query))
		{
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	};

	float FrontZ = 0.f, RearZ = 0.f, LeftZ = 0.f, RightZ = 0.f;
	const bool bFront = TraceGroundZ(TargetLoc + Fwd * HalfWheelbase, FrontZ);
	const bool bRear = TraceGroundZ(TargetLoc - Fwd * HalfWheelbase, RearZ);
	const bool bLeft = TraceGroundZ(TargetLoc - Right * HalfTrack, LeftZ);
	const bool bRight = TraceGroundZ(TargetLoc + Right * HalfTrack, RightZ);

	if (bFront && bRear)
	{
		OutConformedLoc.Z = 0.5f * (FrontZ + RearZ);
		const float PitchDeg = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(FrontZ - RearZ, HalfWheelbase * 2.f)), -20.f, 20.f);
		OutConformedRot.Pitch = PitchDeg;
	}
	if (bLeft && bRight)
	{
		const float RollDeg = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(LeftZ - RightZ, HalfTrack * 2.f)), -15.f, 15.f);
		OutConformedRot.Roll = RollDeg;
	}
}

void AOutpostTrafficTruck::KeepPlayersSafeDuringMotion(const FTransform& PrevTransform, const FTransform& NewTransform)
{
	UWorld* World = GetWorld();
	if (!World || !bHasPreviousTransform)
	{
		return;
	}
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (!Char || !Char->IsAlive())
		{
			continue;
		}
		const FVector CharLoc = Char->GetActorLocation();
		if (FVector::DistSquared2D(CharLoc, NewTransform.GetLocation()) > FMath::Square(CachedVehicleDef.ChassisLengthCm))
		{
			continue;
		}

		const bool bOnBed = OutpostTrafficRules::IsPointOnCargoBed(
			PrevTransform.GetLocation(), PrevTransform.Rotator(), CharLoc, CachedVehicleDef);
		if (bOnBed)
		{
			const UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement();
			const bool bAlreadyBasedOnTruck = MoveComp && MoveComp->GetMovementBase() == CargoBedCollider;
			if (!bAlreadyBasedOnTruck)
			{
				const FVector LocalPrev = PrevTransform.InverseTransformPosition(CharLoc);
				const FVector TargetWorld = NewTransform.TransformPosition(LocalPrev);
				FHitResult SweepHit;
				Char->SetActorLocation(TargetWorld, true, &SweepHit, ETeleportType::None);
				if (SweepHit.bBlockingHit)
				{
					// Safe slide-off behind the tailgate without injury
					const FVector SafeRear = NewTransform.TransformPosition(FVector(-(CachedVehicleDef.ChassisLengthCm * 0.55f + 85.f), 0.f, 100.f));
					Char->SetActorLocation(SafeRear, false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			continue;
		}

		// Extra safety: if a player ever clips sideways into the chassis volume, slide them safely outside without damage.
		const FVector LocalNew = NewTransform.InverseTransformPosition(CharLoc);
		const float HalfL = CachedVehicleDef.ChassisLengthCm * 0.5f + 35.f;
		const float HalfW = CachedVehicleDef.ChassisWidthCm * 0.5f + 42.f;
		if (FMath::Abs(LocalNew.X) < HalfL && FMath::Abs(LocalNew.Y) < HalfW && LocalNew.Z < CachedVehicleDef.ChassisHeightCm)
		{
			const float SideSign = LocalNew.Y >= 0.f ? 1.f : -1.f;
			const FVector SafeSide = NewTransform.TransformPosition(FVector(LocalNew.X, SideSign * (HalfW + 30.f), FMath::Max(LocalNew.Z, 95.f)));
			Char->SetActorLocation(SafeSide, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AOutpostTrafficTruck::ApplyTrafficSample(
	const FOutpostTrafficTruckSample& Sample,
	float DeltaSeconds,
	const FOutpostTrafficScheduleConfig& Schedule,
	float ViewerDistanceCm,
	int32 QualityTierIndex)
{
	(void)DeltaSeconds;

	FVector ConformedLoc;
	FRotator ConformedRot;
	EvaluateGroundPose(Sample.LocationCm, Sample.Rotation, ConformedLoc, ConformedRot);

	const FTransform NewTransform(ConformedRot, ConformedLoc);
	if (bHasPreviousTransform)
	{
		KeepPlayersSafeDuringMotion(PreviousActorTransform, NewTransform);
	}

	// Pure kinematic placement (bSweep = false so the truck NEVER imparts physics impulses or pushes pawns)
	SetActorLocationAndRotation(ConformedLoc, ConformedRot, false, nullptr, ETeleportType::None);
	PreviousActorTransform = NewTransform;
	bHasPreviousTransform = true;

	// Track per-wheel travel distance (individual inner/outer arc on curves per kern-einbau.md)
	if (PerWheelTravelCm.Num() != CachedVehicleDef.Wheels.Num())
	{
		PerWheelTravelCm.Init(Sample.SignedTravelDistanceCm, CachedVehicleDef.Wheels.Num());
		bHasPreviousTravel = true;
		PreviousSignedTravelCm = Sample.SignedTravelDistanceCm;
	}
	else if (!bHasPreviousTravel)
	{
		for (float& WT : PerWheelTravelCm)
		{
			WT = Sample.SignedTravelDistanceCm;
		}
		bHasPreviousTravel = true;
		PreviousSignedTravelCm = Sample.SignedTravelDistanceCm;
	}
	else
	{
		const float DeltaTravelCm = Sample.SignedTravelDistanceCm - PreviousSignedTravelCm;
		PreviousSignedTravelCm = Sample.SignedTravelDistanceCm;
		for (int32 i = 0; i < CachedVehicleDef.Wheels.Num(); ++i)
		{
			const float ArcScale = OutpostTrafficRules::ComputeWheelCurveArcScale(
				Sample.CurvatureRadPerCm, CachedVehicleDef.Wheels[i].LocalPosCm.Y);
			PerWheelTravelCm[i] += DeltaTravelCm * ArcScale;
		}
	}

	// Apply exact kern-einbau.md wheel rotation:
	//   SteerNode Yaw = wheel.yaw + (steerable ? WheelSteerDeg : 0)
	//   SpinNode Pitch = (WheelTravelCm / radiusCm) * (180 / PI) * spinSign
	LastAppliedFrontSteerDeg = Sample.FrontSteerAngleDeg;
	for (int32 i = 0; i < CachedVehicleDef.Wheels.Num() && i < WheelRoots.Num() && i < WheelSpinNodes.Num(); ++i)
	{
		const FOutpostTrafficWheelDef& W = CachedVehicleDef.Wheels[i];
		const float WheelSteerDeg = W.bSteerable
			? OutpostTrafficRules::ComputeWheelSteerAngleDegrees(
				Sample.CurvatureRadPerCm, CachedVehicleDef.WheelbaseCm, W.LocalPosCm.Y, CachedVehicleDef.MaxSteerDeg)
			: 0.f;
		if (WheelRoots[i])
		{
			WheelRoots[i]->SetRelativeRotation(FRotator(0.f, W.MountYawDeg + WheelSteerDeg, 0.f));
		}
		const float PitchDeg = OutpostTrafficRules::ComputeWheelPitchDegrees(PerWheelTravelCm[i], W.RadiusCm, W.SpinSign);
		if (WheelSpinNodes[i])
		{
			WheelSpinNodes[i]->SetRelativeRotation(FRotator(PitchDeg, 0.f, 0.f));
		}
	}

	// Headlight shadow LOD: strictly OFF in the distance and on Low/Medium quality
	const bool bAllowShadows = OutpostTrafficRules::ShouldCastHeadlightShadows(
		ViewerDistanceCm, Schedule.HeadlightShadowMaxDistanceCm, QualityTierIndex);
	for (USpotLightComponent* Spot : Headlights)
	{
		if (Spot && (Spot->CastShadows != 0) != bAllowShadows)
		{
			Spot->SetCastShadows(bAllowShadows);
		}
	}

	// Taillight near-only visibility LOD (strictly OFF beyond maxDrawCm = 2160 cm)
	for (int32 i = 0; i < Taillights.Num(); ++i)
	{
		if (UPointLightComponent* Tail = Taillights[i])
		{
			const float MaxDist = TaillightMaxDrawCm.IsValidIndex(i) ? TaillightMaxDrawCm[i] : 2160.f;
			const bool bShowTail = ViewerDistanceCm <= MaxDist;
			if (Tail->IsVisible() != bShowTail)
			{
				Tail->SetVisibility(bShowTail);
			}
		}
	}
}

bool AOutpostTrafficTruck::AreHeadlightShadowsEnabled() const
{
	for (const USpotLightComponent* Spot : Headlights)
	{
		if (Spot && Spot->CastShadows != 0)
		{
			return true;
		}
	}
	return false;
}

bool AOutpostTrafficTruck::AreTaillightsVisible() const
{
	for (const UPointLightComponent* Tail : Taillights)
	{
		if (Tail && Tail->IsVisible())
		{
			return true;
		}
	}
	return false;
}

FRotator AOutpostTrafficTruck::GetWheelRelativeRotation(int32 WheelIndex) const
{
	const float Yaw = WheelRoots.IsValidIndex(WheelIndex) && WheelRoots[WheelIndex]
		? WheelRoots[WheelIndex]->GetRelativeRotation().Yaw
		: 0.f;
	const float Pitch = WheelSpinNodes.IsValidIndex(WheelIndex) && WheelSpinNodes[WheelIndex]
		? WheelSpinNodes[WheelIndex]->GetRelativeRotation().Pitch
		: 0.f;
	return FRotator(Pitch, Yaw, 0.f);
}

// ============================================================================
// UOutpostTrafficSubsystem
// ============================================================================

UOutpostTrafficSubsystem* UOutpostTrafficSubsystem::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	if (const UWorld* World = WorldContext->GetWorld())
	{
		return World->GetSubsystem<UOutpostTrafficSubsystem>();
	}
	return nullptr;
}

bool UOutpostTrafficSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UOutpostTrafficSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString DefaultPath = FPaths::ProjectContentDir() / TEXT("Data/traffic.json");
	LoadTrafficConfig(DefaultPath);
}

void UOutpostTrafficSubsystem::Deinitialize()
{
	DestroyAllTrucks();
	RelayActor.Reset();
	LastPlayedHornCountByTruckId.Reset();
	Super::Deinitialize();
}

bool UOutpostTrafficSubsystem::LoadTrafficConfig(const FString& ConfigPath)
{
	DestroyAllTrucks();
	ServerPlan.ActiveTrucks.Reset();
	LastScheduledSlotIndex = -1;
	LastMissingDataWarning.Empty();
	bConfigValid = false;
	CompiledPath = FOutpostTrafficCompiledPath();

	FString Warn;
	if (!OutpostTrafficRules::LoadConfigFromFile(ConfigPath, Config, &Warn))
	{
		LastMissingDataWarning = Warn;
		UE_LOG(LogOutpostTraffic, Warning, TEXT("Military road traffic disabled: %s"), *Warn);
		return false;
	}
	if (!OutpostTrafficRules::BuildCompiledPath(Config.Road, Config.Schedule, CompiledPath, &Warn))
	{
		LastMissingDataWarning = Warn;
		UE_LOG(LogOutpostTraffic, Warning, TEXT("Military road traffic disabled (road path invalid): %s"), *Warn);
		return false;
	}

	ServerPlan.MapKey = Config.MapKey;
	bConfigValid = true;
	return true;
}

TStatId UOutpostTrafficSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostTrafficSubsystem, STATGROUP_Tickables);
}

bool UOutpostTrafficSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return !IsTemplate() && World && World->IsGameWorld() && bConfigValid && CompiledPath.bValid;
}

const FOutpostTrafficPlanSnapshot& UOutpostTrafficSubsystem::GetCurrentPlanSnapshot() const
{
	if (const UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Client)
	{
		if (const AOutpostTrafficRelay* Relay = RelayActor.IsValid() ? RelayActor.Get() : AOutpostTrafficRelay::Find(World))
		{
			return Relay->GetPlanSnapshot();
		}
	}
	return ServerPlan;
}

void UOutpostTrafficSubsystem::GetActiveTrucks(TArray<AOutpostTrafficTruck*>& OutTrucks) const
{
	OutTrucks.Reset();
	for (const auto& Pair : SpawnedTrucksById)
	{
		if (AOutpostTrafficTruck* Truck = Pair.Value.Get(); IsValid(Truck))
		{
			OutTrucks.Add(Truck);
		}
	}
}

double UOutpostTrafficSubsystem::ResolveServerTimeSeconds() const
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

bool UOutpostTrafficSubsystem::ResolveTrafficUnlockedOnServer() const
{
	if (CVarTrafficForceFertig.GetValueOnGameThread() > 0)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (const AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
	{
		return GS->IsUsingGraybox() && GS->GetCourtyardState() == EOutpostCourtyardState::Fertig;
	}
	return false;
}

bool UOutpostTrafficSubsystem::ResolveGateCombatOnServer() const
{
	const UWorld* World = GetWorld();
	if (!World || !CompiledPath.bValid)
	{
		return false;
	}

	if (const UOutpostQuestSubsystem* Quests = UOutpostQuestSubsystem::Find(World))
	{
		const FOutpostReplicatedWaveState& Wave = Quests->GetWaveState();
		if (Wave.bActive || Wave.bWarningPhase)
		{
			return true;
		}
	}

	const FVector GatePos = CompiledPath.GateStopPosCm;
	const float GateRadSq = FMath::Square(Config.Schedule.GateCombatCheckRadiusCm);

	for (TActorIterator<AOutpostEnemy> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AOutpostEnemy* Enemy = *It;
		if (IsValid(Enemy) && Enemy->IsAlive())
		{
			if (FVector::DistSquared2D(Enemy->GetActorLocation(), GatePos) <= GateRadSq)
			{
				return true;
			}
		}
	}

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

	for (TActorIterator<AOutpostCharacter> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AOutpostCharacter* Player = *It;
		if (IsValid(Player) && Player->IsAlive())
		{
			if (FVector::DistSquared2D(Player->GetActorLocation(), GatePos) <= GateRadSq)
			{
				const bool bUnderAttack = Player->GetAttackerCount() > 0
					|| (Player->GetHurtAge() >= 0.f && Player->GetHurtAge() < 5.0f);
				if (bUnderAttack)
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool UOutpostTrafficSubsystem::HasBlockingActorForTruck(const FOutpostTrafficTruckSample& Sample, bool bCheckBehind) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float HalfLen = Config.Vehicle.ChassisLengthCm * 0.5f;
	const float StopDist = Config.Schedule.ObstacleStopDistanceCm;
	const float HalfWidth = Config.Schedule.ObstacleCheckCorridorHalfWidthCm;

	for (TActorIterator<AOutpostCharacter> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AOutpostCharacter* Player = *It;
		if (!IsValid(Player) || !Player->IsAlive())
		{
			continue;
		}
		if (OutpostTrafficRules::IsActorInObstacleCorridor(
			Sample.LocationCm, Sample.Rotation, Player->GetActorLocation(),
			bCheckBehind, StopDist, HalfWidth, HalfLen, Config.Vehicle))
		{
			return true;
		}
	}

	for (TActorIterator<AOutpostNpc> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AOutpostNpc* Npc = *It;
		if (!IsValid(Npc) || !Npc->IsAlive())
		{
			continue;
		}
		if (OutpostTrafficRules::IsActorInObstacleCorridor(
			Sample.LocationCm, Sample.Rotation, Npc->GetActorLocation(),
			bCheckBehind, StopDist, HalfWidth, HalfLen, Config.Vehicle))
		{
			return true;
		}
	}

	return false;
}

void UOutpostTrafficSubsystem::UpdateServerPlan(double ServerNow, bool bUnlocked, bool bGateCombat)
{
	if (!bConfigValid || !CompiledPath.bValid)
	{
		return;
	}

	bool bChanged = false;

	if (ServerPlan.bTrafficUnlocked != bUnlocked
		|| ServerPlan.bGateCombatActive != bGateCombat
		|| ServerPlan.MapKey != Config.MapKey)
	{
		ServerPlan.MapKey = Config.MapKey;
		ServerPlan.bTrafficUnlocked = bUnlocked;
		ServerPlan.bGateCombatActive = bGateCombat;
		bChanged = true;
	}

	if (!bUnlocked)
	{
		if (!ServerPlan.ActiveTrucks.IsEmpty())
		{
			ServerPlan.ActiveTrucks.Reset();
			LastScheduledSlotIndex = -1;
			bChanged = true;
		}
	}
	else
	{
		const float SafeHoldDist = FMath::Max(0.f, CompiledPath.GateStopDistanceCm - Config.Schedule.GateCombatHoldOffsetCm);

		for (int32 i = ServerPlan.ActiveTrucks.Num() - 1; i >= 0; --i)
		{
			FOutpostTrafficTruckState& Truck = ServerPlan.ActiveTrucks[i];
			const FOutpostTrafficTruckSample Sample = OutpostTrafficRules::EvaluateTruckAtServerTime(
				Truck, CompiledPath, Config.Schedule, Config.Vehicle, ServerNow);

			if (Sample.bFinished)
			{
				ServerPlan.ActiveTrucks.RemoveAt(i);
				bChanged = true;
				continue;
			}

			// Gate combat: inbound truck stops outside the gate combat zone and turns around
			if (bGateCombat && !Truck.bAbortingForGateCombat && !Truck.bReversingOut)
			{
				const bool bStillInbound = Sample.PathDistanceCm < CompiledPath.OutboundStartDistanceCm;
				if (bStillInbound && Sample.PathDistanceCm >= SafeHoldDist)
				{
					Truck.bAbortingForGateCombat = true;
					Truck.AbortStartedServerTimeSeconds = ServerNow;
					Truck.AbortStartDistanceCm = Sample.PathDistanceCm;
					Truck.AbortPausedSeconds = 0.0;
					Truck.bStoppedForObstacle = false;
					bChanged = true;
					continue;
				}
			}

			// Obstacle safety stop for players, companions and residents (~6 m ahead, or behind while reversing)
			const bool bCheckBehind = Truck.bReversingOut;
			const bool bBlocked = HasBlockingActorForTruck(Sample, bCheckBehind);

			if (!Truck.bStoppedForObstacle && bBlocked)
			{
				Truck.bStoppedForObstacle = true;
				Truck.StopStartedServerTimeSeconds = ServerNow;
				Truck.StoppedAtDistanceCm = Sample.PathDistanceCm;
				++Truck.HornEventCount;
				bChanged = true;
			}
			else if (Truck.bStoppedForObstacle && !bBlocked)
			{
				const double PauseDur = FMath::Max(0.0, ServerNow - Truck.StopStartedServerTimeSeconds);
				if (Truck.bReversingOut)
				{
					Truck.ReversePausedSeconds += PauseDur;
				}
				else if (Truck.bAbortingForGateCombat)
				{
					Truck.AbortPausedSeconds += PauseDur;
				}
				else
				{
					Truck.AccumulatedDelaySeconds += PauseDur;
				}
				Truck.bStoppedForObstacle = false;
				bChanged = true;
			}
			else if (Truck.bStoppedForObstacle && bBlocked && !Truck.bReversingOut && !Truck.bAbortingForGateCombat)
			{
				const double BlockedDur = ServerNow - Truck.StopStartedServerTimeSeconds;
				if (BlockedDur >= Config.Schedule.BlockedWaitBeforeReverseSeconds)
				{
					// After 20 s blocked: reverse slowly if behind is clear, else keep waiting safely
					const bool bBehindBlocked = HasBlockingActorForTruck(Sample, true);
					if (!bBehindBlocked)
					{
						Truck.bReversingOut = true;
						Truck.bStoppedForObstacle = false;
						Truck.ReverseStartedServerTimeSeconds = ServerNow;
						Truck.ReverseStartDistanceCm = Truck.StoppedAtDistanceCm;
						Truck.ReversePausedSeconds = 0.0;
						bChanged = true;
					}
				}
			}
		}

		// Schedule new truck strictly from server-time cadence (no spawns during gate combat, max <= 2 concurrent)
		const int32 MaxTrucks = FMath::Clamp(Config.Schedule.MaxConcurrentTrucks, 1, OutpostTrafficRules::HardMaxConcurrentTrucks);
		if (!bGateCombat && ServerPlan.ActiveTrucks.Num() < MaxTrucks && Config.Schedule.CadenceSeconds > 1.0)
		{
			const int32 SlotIdx = FMath::FloorToInt(FMath::Max(0.0, ServerNow) / Config.Schedule.CadenceSeconds);
			if (SlotIdx != LastScheduledSlotIndex)
			{
				LastScheduledSlotIndex = SlotIdx;
				const double SlotStart = static_cast<double>(SlotIdx) * Config.Schedule.CadenceSeconds;
				const double ElapsedInSlot = ServerNow - SlotStart;
				if (ElapsedInSlot >= 0.0 && ElapsedInSlot < CompiledPath.TotalTripDurationSeconds - 2.0)
				{
					const int32 TruckId = OutpostTrafficRules::MakeDeterministicTruckId(Config.MapKey, SlotIdx);
					const bool bAlreadyActive = ServerPlan.ActiveTrucks.ContainsByPredicate([&](const FOutpostTrafficTruckState& Existing)
					{
						return Existing.TruckId == TruckId;
					});
					if (!bAlreadyActive)
					{
						FOutpostTrafficTruckState NewTruck;
						NewTruck.TruckId = TruckId;
						NewTruck.SlotIndex = SlotIdx;
						NewTruck.VariantId = FName(*Config.Vehicle.BodyMeshName);
						NewTruck.ScheduledStartTimeSeconds = SlotStart;
						ServerPlan.ActiveTrucks.Add(MoveTemp(NewTruck));
						bChanged = true;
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
				RelayActor = AOutpostTrafficRelay::Find(World);
				if (!RelayActor.IsValid())
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					RelayActor = World->SpawnActor<AOutpostTrafficRelay>(AOutpostTrafficRelay::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
				}
			}
			if (AOutpostTrafficRelay* Relay = RelayActor.Get())
			{
				Relay->SetPlanSnapshotOnServer(ServerPlan);
			}
		}
	}
}

void UOutpostTrafficSubsystem::SyncTruckActors(
	double ServerNow,
	const FOutpostTrafficPlanSnapshot& Plan,
	float DeltaSeconds,
	int32 QualityTierIndex)
{
	UWorld* World = GetWorld();
	if (!World || !bConfigValid || !CompiledPath.bValid)
	{
		return;
	}

	if (!Plan.bTrafficUnlocked || Plan.ActiveTrucks.IsEmpty())
	{
		DestroyAllTrucks();
		return;
	}

	FVector ViewerLoc = CompiledPath.GateStopPosCm;
	bool bHasViewer = false;
	if (const UGameInstance* GI = World->GetGameInstance())
	{
		if (const APlayerController* PC = GI->GetFirstLocalPlayerController(World))
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				ViewerLoc = Pawn->GetActorLocation();
				bHasViewer = true;
			}
		}
	}

	TSet<int32> KeptIds;
	const int32 Cap = FMath::Clamp(Config.Schedule.MaxConcurrentTrucks, 1, OutpostTrafficRules::HardMaxConcurrentTrucks);

	for (const FOutpostTrafficTruckState& Truck : Plan.ActiveTrucks)
	{
		if (KeptIds.Num() >= Cap)
		{
			break;
		}
		const FOutpostTrafficTruckSample Sample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Truck, CompiledPath, Config.Schedule, Config.Vehicle, ServerNow);
		if (!Sample.bActive || Sample.bFinished)
		{
			continue;
		}

		KeptIds.Add(Truck.TruckId);

		int32& LastHorn = LastPlayedHornCountByTruckId.FindOrAdd(Truck.TruckId, 0);
		if (Truck.HornEventCount > LastHorn)
		{
			LastHorn = Truck.HornEventCount;
			++TotalHornsPlayed;
			if (World->GetNetMode() != NM_DedicatedServer && !Config.Schedule.HornCueId.IsNone())
			{
				UOutpostAudio::PlayCue(World, Config.Schedule.HornCueId, &Sample.LocationCm, 0.85f);
			}
		}

		AOutpostTrafficTruck* Actor = nullptr;
		if (TObjectPtr<AOutpostTrafficTruck>* Found = SpawnedTrucksById.Find(Truck.TruckId))
		{
			Actor = Found->Get();
		}
		if (!IsValid(Actor))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Actor = World->SpawnActor<AOutpostTrafficTruck>(AOutpostTrafficTruck::StaticClass(), Sample.LocationCm, Sample.Rotation, Params);
			if (Actor)
			{
				Actor->ConfigureTruck(Truck.TruckId, Config.Vehicle);
				SpawnedTrucksById.Add(Truck.TruckId, Actor);
			}
		}
		if (IsValid(Actor))
		{
			const float ViewerDist = bHasViewer ? FVector::Dist(ViewerLoc, Sample.LocationCm) : 0.f;
			Actor->ApplyTrafficSample(Sample, DeltaSeconds, Config.Schedule, ViewerDist, QualityTierIndex);
		}
	}

	TArray<int32> ToRemove;
	for (const auto& Pair : SpawnedTrucksById)
	{
		if (!KeptIds.Contains(Pair.Key) || !IsValid(Pair.Value.Get()))
		{
			ToRemove.Add(Pair.Key);
		}
	}
	for (const int32 Id : ToRemove)
	{
		if (TObjectPtr<AOutpostTrafficTruck>* Found = SpawnedTrucksById.Find(Id))
		{
			if (AOutpostTrafficTruck* A = Found->Get(); IsValid(A))
			{
				A->Destroy();
			}
		}
		SpawnedTrucksById.Remove(Id);
		LastPlayedHornCountByTruckId.Remove(Id);
	}
}

void UOutpostTrafficSubsystem::DestroyAllTrucks()
{
	for (const auto& Pair : SpawnedTrucksById)
	{
		if (AOutpostTrafficTruck* A = Pair.Value.Get(); IsValid(A))
		{
			A->Destroy();
		}
	}
	SpawnedTrucksById.Reset();
}

void UOutpostTrafficSubsystem::Tick(float DeltaTime)
{
	if (bTestOverrideActive || !bConfigValid || !CompiledPath.bValid)
	{
		return;
	}
	if (CVarTrafficEnable.GetValueOnGameThread() == 0)
	{
		DestroyAllTrucks();
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const double ServerNow = ResolveServerTimeSeconds();
	if (World->GetNetMode() != NM_Client)
	{
		const bool bUnlocked = ResolveTrafficUnlockedOnServer();
		const bool bGateCombat = bUnlocked && ResolveGateCombatOnServer();
		UpdateServerPlan(ServerNow, bUnlocked, bGateCombat);
	}
	else if (!RelayActor.IsValid())
	{
		RelayActor = AOutpostTrafficRelay::Find(World);
	}

	int32 QualityTier = 2;
	if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(World))
	{
		QualityTier = Quality->GetActiveTierIndex();
	}
	SyncTruckActors(ServerNow, GetCurrentPlanSnapshot(), DeltaTime, QualityTier);
}

void UOutpostTrafficSubsystem::StepTrafficForTest(
	double ExplicitServerTimeSeconds,
	bool bExplicitFertigUnlocked,
	bool bExplicitGateCombat,
	int32 QualityTierIndex)
{
	bTestOverrideActive = true;
	if (!bConfigValid || !CompiledPath.bValid)
	{
		DestroyAllTrucks();
		return;
	}
	UpdateServerPlan(ExplicitServerTimeSeconds, bExplicitFertigUnlocked, bExplicitGateCombat);
	SyncTruckActors(ExplicitServerTimeSeconds, GetCurrentPlanSnapshot(), 0.05f, QualityTierIndex);
}

void UOutpostTrafficSubsystem::SyncClientFromSnapshotForTest(
	double ExplicitServerTimeSeconds,
	const FOutpostTrafficPlanSnapshot& ExternalSnapshot,
	int32 QualityTierIndex)
{
	bTestOverrideActive = true;
	if (!bConfigValid || !CompiledPath.bValid)
	{
		DestroyAllTrucks();
		return;
	}
	SyncTruckActors(ExplicitServerTimeSeconds, ExternalSnapshot, 0.05f, QualityTierIndex);
}
