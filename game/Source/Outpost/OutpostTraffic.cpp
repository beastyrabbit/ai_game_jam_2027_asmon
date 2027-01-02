#include "OutpostTraffic.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/DamageEvents.h"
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
		TEXT("1 (default): enable S1 single-lane military road truck traffic in phase Fertig; 0: disable all road traffic"));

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

	/**
	 * Parses World/core.json -> outlook.vehicle (and Zufahrt.json -> route.vehicle) format from jam/welt 668e8f3:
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

		// Derive effective wheelbase (front steerable X minus mean rear non-steerable X = 509.5 cm on SM_Outlook_Lastwagen)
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
			OutVeh.ChassisLengthCm = MaxLightX - MinLightX + 3.f;
		}
		return true;
	}

	/**
	 * Parses Zufahrt.json -> route (jam/pflanzen c6d927a):
	 * samples[{cm, yaw, pitch, gear, holdS}], stops[{index, seconds}], widthCm, truckCm,
	 * turn{cm, radiusCm, steeringDeg}, spawnIntervalS, direction, previewOnlyIndices,
	 * plus identifies preview-only light indices from Root["lights"].
	 */
	bool ParseZufahrtRouteObject(
		const TSharedPtr<FJsonObject>& RouteObj,
		const TSharedPtr<FJsonObject>& OptionalFileRoot,
		FOutpostTrafficRouteDef& OutRoute,
		FOutpostTrafficVehicleDef* OutEmbeddedVehicle,
		FString& OutWarning)
	{
		if (!RouteObj.IsValid())
		{
			OutWarning = TEXT("Traffic config missing 'route' object.");
			return false;
		}

		OutRoute = FOutpostTrafficRouteDef();

		double Num = 0.0;
		if (RouteObj->TryGetNumberField(TEXT("ownerIndex"), Num)) { OutRoute.OwnerIndex = static_cast<int32>(Num); }
		if (RouteObj->TryGetNumberField(TEXT("widthCm"), Num) && Num > 100.0) { OutRoute.WidthCm = static_cast<float>(Num); }
		if (RouteObj->TryGetNumberField(TEXT("spawnIntervalS"), Num) && Num >= 10.0) { OutRoute.SpawnIntervalSeconds = Num; }

		FString Str;
		if (RouteObj->TryGetStringField(TEXT("switch"), Str) && !Str.IsEmpty()) { OutRoute.SwitchName = FName(*Str); }
		if (RouteObj->TryGetStringField(TEXT("direction"), Str) && !Str.IsEmpty()) { OutRoute.Direction = Str; }

		FVector TruckDims;
		if (TryReadVector3(RouteObj, TEXT("truckCm"), TruckDims) && TruckDims.X > 100.f)
		{
			OutRoute.TruckDimensionsCm = TruckDims;
		}

		const TSharedPtr<FJsonObject>* TurnObj = nullptr;
		if (RouteObj->TryGetObjectField(TEXT("turn"), TurnObj) && TurnObj && TurnObj->IsValid())
		{
			TryReadVector3(*TurnObj, TEXT("cm"), OutRoute.Turn.CenterCm);
			if ((*TurnObj)->TryGetNumberField(TEXT("radiusCm"), Num) && Num > 100.0) { OutRoute.Turn.RadiusCm = static_cast<float>(Num); }
			if ((*TurnObj)->TryGetNumberField(TEXT("steeringDeg"), Num) && Num > 1.0) { OutRoute.Turn.SteeringDeg = static_cast<float>(Num); }
		}

		// Parse route.samples[]
		OutRoute.Samples.Reset();
		const TArray<TSharedPtr<FJsonValue>>* SamplesArr = nullptr;
		if (!RouteObj->TryGetArrayField(TEXT("samples"), SamplesArr) || !SamplesArr || SamplesArr->Num() < 2)
		{
			OutWarning = TEXT("Zufahrt route 'samples' must contain at least 2 poses.");
			return false;
		}
		OutRoute.Samples.Reserve(SamplesArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *SamplesArr)
		{
			const TSharedPtr<FJsonObject>* SObj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(SObj) || !SObj || !SObj->IsValid())
			{
				continue;
			}
			FOutpostTrafficRouteSampleDef S;
			if (!TryReadVector3(*SObj, TEXT("cm"), S.PosCm))
			{
				continue;
			}
			if ((*SObj)->TryGetNumberField(TEXT("yaw"), Num)) { S.YawDeg = static_cast<float>(Num); }
			if ((*SObj)->TryGetNumberField(TEXT("pitch"), Num)) { S.PitchDeg = static_cast<float>(Num); }
			if ((*SObj)->TryGetNumberField(TEXT("gear"), Num)) { S.Gear = (Num < 0.0) ? -1 : 1; }
			if ((*SObj)->TryGetNumberField(TEXT("holdS"), Num) && Num >= 0.0) { S.HoldSeconds = static_cast<float>(Num); }
			OutRoute.Samples.Add(S);
		}
		if (OutRoute.Samples.Num() < 2)
		{
			OutWarning = TEXT("Zufahrt route 'samples' contained fewer than 2 valid poses.");
			return false;
		}

		// Parse route.stops[] and merge hold times onto sample entries
		OutRoute.Stops.Reset();
		const TArray<TSharedPtr<FJsonValue>>* StopsArr = nullptr;
		if (RouteObj->TryGetArrayField(TEXT("stops"), StopsArr) && StopsArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *StopsArr)
			{
				const TSharedPtr<FJsonObject>* StObj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(StObj) || !StObj || !StObj->IsValid())
				{
					continue;
				}
				FOutpostTrafficRouteStopDef Stop;
				if ((*StObj)->TryGetNumberField(TEXT("index"), Num)) { Stop.SampleIndex = static_cast<int32>(Num); }
				if ((*StObj)->TryGetNumberField(TEXT("seconds"), Num) && Num >= 0.0) { Stop.Seconds = static_cast<float>(Num); }
				OutRoute.Stops.Add(Stop);
				if (OutRoute.Samples.IsValidIndex(Stop.SampleIndex))
				{
					OutRoute.Samples[Stop.SampleIndex].HoldSeconds = FMath::Max(OutRoute.Samples[Stop.SampleIndex].HoldSeconds, Stop.Seconds);
				}
			}
		}

		// Parse route.previewOnlyIndices[] and match corresponding lights in Root["lights"]
		OutRoute.PreviewOnlyIndices.Reset();
		OutRoute.PreviewOnlyLightIndices.Reset();
		const TArray<TSharedPtr<FJsonValue>>* PreviewArr = nullptr;
		if (RouteObj->TryGetArrayField(TEXT("previewOnlyIndices"), PreviewArr) && PreviewArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *PreviewArr)
			{
				if (Val.IsValid() && Val->TryGetNumber(Num))
				{
					OutRoute.PreviewOnlyIndices.AddUnique(static_cast<int32>(Num));
				}
			}
		}
		if (OptionalFileRoot.IsValid() && !OutRoute.PreviewOnlyIndices.IsEmpty())
		{
			const TArray<TSharedPtr<FJsonValue>>* RootLights = nullptr;
			if (OptionalFileRoot->TryGetArrayField(TEXT("lights"), RootLights) && RootLights)
			{
				for (int32 LightIdx = 0; LightIdx < RootLights->Num(); ++LightIdx)
				{
					const TSharedPtr<FJsonObject>* LObj = nullptr;
					if ((*RootLights)[LightIdx].IsValid() && (*RootLights)[LightIdx]->TryGetObject(LObj) && LObj && LObj->IsValid())
					{
						double OwnerIdx = -1.0;
						if ((*LObj)->TryGetNumberField(TEXT("ownerIndex"), OwnerIdx))
						{
							if (OutRoute.PreviewOnlyIndices.Contains(static_cast<int32>(OwnerIdx)))
							{
								OutRoute.PreviewOnlyLightIndices.Add(LightIdx);
							}
						}
					}
				}
			}
		}

		// Optional embedded route.vehicle (identical outlook.vehicle copy in Zufahrt.json)
		if (OutEmbeddedVehicle)
		{
			const TSharedPtr<FJsonObject>* EmbVeh = nullptr;
			if (RouteObj->TryGetObjectField(TEXT("vehicle"), EmbVeh) && EmbVeh && EmbVeh->IsValid())
			{
				FString VehWarn;
				ParseOutlookVehicleObject(*EmbVeh, *OutEmbeddedVehicle, VehWarn);
			}
		}

		return true;
	}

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
		if (Root->HasField(TEXT("wheels")))
		{
			return Root;
		}
		return nullptr;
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
		return FString::Printf(TEXT("/Game/World/Meshes/%s.%s"), *MeshNameOrPath, *MeshNameOrPath);
	}

	bool ShouldSkipPreviewInstance(const FOutpostTrafficRouteDef& Route, int32 InstanceIndex)
	{
		return Route.PreviewOnlyIndices.Contains(InstanceIndex);
	}

	bool ShouldSkipPreviewLightByOwner(const FOutpostTrafficRouteDef& Route, int32 LightOwnerIndex)
	{
		return Route.PreviewOnlyIndices.Contains(LightOwnerIndex);
	}

	bool LoadZufahrtRouteFromFile(
		const FString& FilePath,
		FOutpostTrafficRouteDef& OutRoute,
		FOutpostTrafficVehicleDef* OutOptionalEmbeddedVehicle,
		FString* OutWarning)
	{
		FString Warn;
		TSharedPtr<FJsonObject> Root;
		if (!TryParseJsonFileObject(FilePath, Root, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}
		TSharedPtr<FJsonObject> RouteObj = Root;
		const TSharedPtr<FJsonObject>* NestedRoute = nullptr;
		if (Root->TryGetObjectField(TEXT("route"), NestedRoute) && NestedRoute && NestedRoute->IsValid())
		{
			RouteObj = *NestedRoute;
		}
		if (!ParseZufahrtRouteObject(RouteObj, Root, OutRoute, OutOptionalEmbeddedVehicle, Warn))
		{
			if (OutWarning) { *OutWarning = Warn; }
			return false;
		}
		return true;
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
		Root->TryGetStringField(TEXT("zufahrtFile"), OutConfig.ZufahrtFile);
		Root->TryGetStringField(TEXT("roadFile"), OutConfig.RoadFile);
		Root->TryGetStringField(TEXT("coreVehicleFile"), OutConfig.CoreVehicleFile);
		Root->TryGetStringField(TEXT("vehicleFile"), OutConfig.VehicleFile);

		const TSharedPtr<FJsonObject>* SchedObj = nullptr;
		if (Root->TryGetObjectField(TEXT("schedule"), SchedObj) && SchedObj && SchedObj->IsValid())
		{
			if ((*SchedObj)->TryGetNumberField(TEXT("maxConcurrentTrucks"), Num))
			{
				// Single-lane road (jam/pflanzen c6d927a): strictly capped at 1 active truck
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
			if ((*SchedObj)->TryGetNumberField(TEXT("turnSpeedCmPerSec"), Num) && Num >= 30.0)
			{
				OutConfig.Schedule.TurnSpeedCmPerSec = static_cast<float>(Num);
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

		// 1. Load route (jam/pflanzen c6d927a Zufahrt.json format):
		//    Priority A: explicit roadFile (fails with warning if explicitly set and missing)
		//    Priority B: Content/Data/Plants/Zufahrt.json (installed by plant_install.py)
		//    Priority C: inline "route" fallback in traffic.json
		bool bRouteLoaded = false;
		FOutpostTrafficVehicleDef EmbeddedRouteVehicle;
		bool bHasEmbeddedRouteVehicle = false;

		if (!OutConfig.RoadFile.IsEmpty())
		{
			const FString ExternalRoadPath = FPaths::IsRelative(OutConfig.RoadFile)
				? (FPaths::ProjectContentDir() / OutConfig.RoadFile)
				: OutConfig.RoadFile;
			if (!LoadZufahrtRouteFromFile(ExternalRoadPath, OutConfig.Route, &EmbeddedRouteVehicle, &Warn))
			{
				if (OutWarning) { *OutWarning = Warn; }
				return false;
			}
			bRouteLoaded = true;
			bHasEmbeddedRouteVehicle = !EmbeddedRouteVehicle.Wheels.IsEmpty();
		}

		if (!bRouteLoaded && !OutConfig.ZufahrtFile.IsEmpty())
		{
			const FString ZufahrtPath = FPaths::IsRelative(OutConfig.ZufahrtFile)
				? (FPaths::ProjectContentDir() / OutConfig.ZufahrtFile)
				: OutConfig.ZufahrtFile;
			if (IFileManager::Get().FileExists(*ZufahrtPath))
			{
				FString ZWarn;
				if (LoadZufahrtRouteFromFile(ZufahrtPath, OutConfig.Route, &EmbeddedRouteVehicle, &ZWarn))
				{
					bRouteLoaded = true;
					bHasEmbeddedRouteVehicle = !EmbeddedRouteVehicle.Wheels.IsEmpty();
				}
				else
				{
					UE_LOG(LogOutpostTraffic, Warning, TEXT("Zufahrt.json present but unreadable (%s); checking inline fallback."), *ZWarn);
				}
			}
		}

		if (!bRouteLoaded)
		{
			const TSharedPtr<FJsonObject>* InlineRoute = nullptr;
			if (Root->TryGetObjectField(TEXT("route"), InlineRoute) && InlineRoute && InlineRoute->IsValid())
			{
				if (!ParseZufahrtRouteObject(*InlineRoute, Root, OutConfig.Route, &EmbeddedRouteVehicle, Warn))
				{
					if (OutWarning) { *OutWarning = Warn; }
					return false;
				}
				bRouteLoaded = true;
				bHasEmbeddedRouteVehicle = !EmbeddedRouteVehicle.Wheels.IsEmpty();
			}
		}

		if (!bRouteLoaded)
		{
			if (OutWarning) { *OutWarning = TEXT("Traffic config has no valid Zufahrt.json or inline 'route' spec."); }
			return false;
		}

		if (OutConfig.Route.SpawnIntervalSeconds >= 10.0)
		{
			OutConfig.Schedule.CadenceSeconds = OutConfig.Route.SpawnIntervalSeconds;
		}

		// 2. Load vehicle (jam/welt 668e8f3 format):
		//    Priority A: explicit vehicleFile
		//    Priority B: Content/Data/World/core.json -> outlook.vehicle
		//    Priority C: Zufahrt.json -> route.vehicle
		//    Priority D: inline "vehicle" fallback in traffic.json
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
					UE_LOG(LogOutpostTraffic, Warning, TEXT("World/core.json present but outlook.vehicle unreadable (%s); checking fallbacks."), *CoreWarn);
				}
			}
		}

		if (!bVehicleLoaded && bHasEmbeddedRouteVehicle)
		{
			OutConfig.Vehicle = EmbeddedRouteVehicle;
			bVehicleLoaded = true;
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

		// Sync chassis extents from Zufahrt route.truckCm ([905, 304, 361]) when present
		if (OutConfig.Route.TruckDimensionsCm.X > 100.f)
		{
			OutConfig.Vehicle.ChassisLengthCm = OutConfig.Route.TruckDimensionsCm.X;
			OutConfig.Vehicle.ChassisWidthCm = OutConfig.Route.TruckDimensionsCm.Y;
			OutConfig.Vehicle.ChassisHeightCm = OutConfig.Route.TruckDimensionsCm.Z;
		}

		return true;
	}

	bool BuildCompiledPath(
		const FOutpostTrafficRouteDef& Route,
		const FOutpostTrafficScheduleConfig& Schedule,
		FOutpostTrafficCompiledPath& OutPath,
		FString* OutWarning)
	{
		OutPath = FOutpostTrafficCompiledPath();
		const int32 N = Route.Samples.Num();
		if (N < 2)
		{
			if (OutWarning) { *OutWarning = TEXT("Cannot compile Zufahrt route: fewer than 2 samples."); }
			return false;
		}

		OutPath.Samples = Route.Samples;
		OutPath.CumulativeDistCm.SetNum(N);
		OutPath.CumulativeSignedTravelCm.SetNum(N);
		OutPath.CurvatureRadPerCm.SetNum(N);
		OutPath.ArriveTimeAtSample.SetNum(N);
		OutPath.DepartTimeAtSample.SetNum(N);

		OutPath.GatePosCm = Route.Samples[0].PosCm;
		OutPath.TurnCenterCm = Route.Turn.CenterCm;

		OutPath.CumulativeDistCm[0] = 0.f;
		OutPath.CumulativeSignedTravelCm[0] = 0.f;
		for (int32 i = 1; i < N; ++i)
		{
			const float SegLen = FVector::Dist(Route.Samples[i - 1].PosCm, Route.Samples[i].PosCm);
			const int32 SegGear = Route.Samples[i].Gear < 0 ? -1 : 1;
			OutPath.CumulativeDistCm[i] = OutPath.CumulativeDistCm[i - 1] + SegLen;
			// Per zufahrt.md: reverse gear counts wheel travel NEGATIVE
			OutPath.CumulativeSignedTravelCm[i] = OutPath.CumulativeSignedTravelCm[i - 1] + SegLen * static_cast<float>(SegGear);
		}
		OutPath.TotalLengthCm = OutPath.CumulativeDistCm.Last();
		if (OutPath.TotalLengthCm < 200.f)
		{
			if (OutWarning) { *OutWarning = TEXT("Compiled Zufahrt route is too short (< 2 m)."); }
			return false;
		}

		// Compute signed Ackermann curvature per sample: Kappa = dYawRad / (SegLen * Gear)
		OutPath.CurvatureRadPerCm[0] = 0.f;
		for (int32 i = 1; i < N; ++i)
		{
			const float SegLen = OutPath.CumulativeDistCm[i] - OutPath.CumulativeDistCm[i - 1];
			if (SegLen > 1.f)
			{
				const float DeltaYawRad = FMath::DegreesToRadians(
					FMath::FindDeltaAngleDegrees(Route.Samples[i - 1].YawDeg, Route.Samples[i].YawDeg));
				const float GearSign = Route.Samples[i].Gear < 0 ? -1.f : 1.f;
				OutPath.CurvatureRadPerCm[i] = DeltaYawRad / (SegLen * GearSign);
			}
			else
			{
				OutPath.CurvatureRadPerCm[i] = 0.f;
			}
		}

		// Detect return-leg start (last sample in the turnaround where yaw settles to final return heading)
		const float FinalYaw = Route.Samples.Last().YawDeg;
		OutPath.ReturnLegStartIndex = N / 2;
		for (int32 i = N - 1; i >= 1; --i)
		{
			const float YawDiff = FMath::Abs(FMath::FindDeltaAngleDegrees(Route.Samples[i].YawDeg, FinalYaw));
			if (YawDiff > 2.0f || Route.Samples[i].Gear < 0)
			{
				OutPath.ReturnLegStartIndex = FMath::Min(N - 1, i + 1);
				break;
			}
		}
		OutPath.ReturnLegStartDistanceCm = OutPath.CumulativeDistCm[OutPath.ReturnLegStartIndex];

		// Precompute exact arrival/departure times with smooth slowdowns into stops & 5-point turn maneuvers
		const float CruiseV = FMath::Max(60.f, Schedule.CruiseSpeedCmPerSec);
		const float ApproachV = FMath::Clamp(Schedule.GateApproachSpeedCmPerSec, 40.f, CruiseV);
		const float TurnV = FMath::Clamp(Schedule.TurnSpeedCmPerSec, 40.f, ApproachV);

		double TimeAcc = 0.0;
		OutPath.ArriveTimeAtSample[0] = 0.0;
		TimeAcc += static_cast<double>(FMath::Max(0.f, Route.Samples[0].HoldSeconds));
		OutPath.DepartTimeAtSample[0] = TimeAcc;

		for (int32 i = 1; i < N; ++i)
		{
			const float SegLen = OutPath.CumulativeDistCm[i] - OutPath.CumulativeDistCm[i - 1];
			const bool bTurning = FMath::Abs(OutPath.CurvatureRadPerCm[i]) > 0.00025f || Route.Samples[i].Gear < 0;
			const bool bNearEnd = OutPath.CumulativeDistCm[i] < 1200.f
				|| (OutPath.TotalLengthCm - OutPath.CumulativeDistCm[i]) < 1200.f;
			const bool bNearStop = Route.Samples[i - 1].HoldSeconds > 0.f || Route.Samples[i].HoldSeconds > 0.f;

			float SegSpeed = CruiseV;
			if (bTurning) { SegSpeed = TurnV; }
			else if (bNearEnd || bNearStop) { SegSpeed = ApproachV; }

			TimeAcc += static_cast<double>(SegLen / FMath::Max(30.f, SegSpeed));
			OutPath.ArriveTimeAtSample[i] = TimeAcc;
			TimeAcc += static_cast<double>(FMath::Max(0.f, Route.Samples[i].HoldSeconds));
			OutPath.DepartTimeAtSample[i] = TimeAcc;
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
		FRotator& OutRotation,
		float& OutSignedTravelCm,
		float& OutCurvatureRadPerCm,
		int32& OutGear)
	{
		if (!Path.bValid || Path.Samples.Num() < 2)
		{
			OutLocationCm = FVector::ZeroVector;
			OutRotation = FRotator::ZeroRotator;
			OutSignedTravelCm = 0.f;
			OutCurvatureRadPerCm = 0.f;
			OutGear = 1;
			return;
		}

		const float ClampedDist = FMath::Clamp(DistanceCm, 0.f, Path.TotalLengthCm);
		const int32 N = Path.Samples.Num();
		int32 Lo = 0;
		int32 Hi = N - 1;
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

		const FOutpostTrafficRouteSampleDef& S0 = Path.Samples[Lo];
		const FOutpostTrafficRouteSampleDef& S1 = Path.Samples[Hi];

		OutLocationCm = FMath::Lerp(S0.PosCm, S1.PosCm, Alpha);
		const float InterpYaw = S0.YawDeg + FMath::FindDeltaAngleDegrees(S0.YawDeg, S1.YawDeg) * Alpha;
		const float InterpPitch = FMath::Lerp(S0.PitchDeg, S1.PitchDeg, Alpha);
		OutRotation = FRotator(InterpPitch, InterpYaw, 0.f);
		OutSignedTravelCm = FMath::Lerp(Path.CumulativeSignedTravelCm[Lo], Path.CumulativeSignedTravelCm[Hi], Alpha);
		OutCurvatureRadPerCm = Path.CurvatureRadPerCm[Hi];
		OutGear = S1.Gear < 0 ? -1 : 1;
	}

	void EvaluateUndisturbedSchedule(
		const FOutpostTrafficCompiledPath& Path,
		const FOutpostTrafficScheduleConfig& Schedule,
		double EffectiveElapsedSeconds,
		float& OutDistanceCm,
		float& OutSpeedCmPerSec,
		bool& bOutAtHoldStop,
		bool& bOutFinished)
	{
		OutDistanceCm = 0.f;
		OutSpeedCmPerSec = 0.f;
		bOutAtHoldStop = false;
		bOutFinished = false;

		if (!Path.bValid || Path.Samples.Num() < 2)
		{
			bOutFinished = true;
			return;
		}
		if (EffectiveElapsedSeconds < 0.0)
		{
			return;
		}
		if (EffectiveElapsedSeconds >= Path.TotalTripDurationSeconds)
		{
			OutDistanceCm = Path.TotalLengthCm;
			bOutFinished = true;
			return;
		}

		// Find active sample interval or hold window
		const int32 N = Path.Samples.Num();
		int32 Lo = 0;
		int32 Hi = N - 1;
		while (Lo + 1 < Hi)
		{
			const int32 Mid = (Lo + Hi) / 2;
			if (Path.ArriveTimeAtSample[Mid] <= EffectiveElapsedSeconds)
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}

		// Check if inside holdS dwell at sample Lo (complete stop before gear reversal / at gate / at deck!)
		if (EffectiveElapsedSeconds >= Path.ArriveTimeAtSample[Lo]
			&& EffectiveElapsedSeconds <= Path.DepartTimeAtSample[Lo]
			&& Path.DepartTimeAtSample[Lo] > Path.ArriveTimeAtSample[Lo] + 1e-4)
		{
			OutDistanceCm = Path.CumulativeDistCm[Lo];
			OutSpeedCmPerSec = 0.f;
			bOutAtHoldStop = true;
			return;
		}

		// Also check final sample's hold window
		if (EffectiveElapsedSeconds >= Path.ArriveTimeAtSample[Hi]
			&& EffectiveElapsedSeconds <= Path.DepartTimeAtSample[Hi]
			&& Path.DepartTimeAtSample[Hi] > Path.ArriveTimeAtSample[Hi] + 1e-4)
		{
			OutDistanceCm = Path.CumulativeDistCm[Hi];
			OutSpeedCmPerSec = 0.f;
			bOutAtHoldStop = true;
			return;
		}

		const double T0 = Path.DepartTimeAtSample[Lo];
		const double T1 = Path.ArriveTimeAtSample[Hi];
		const double Dt = T1 - T0;
		if (Dt > 1e-5)
		{
			const float Alpha = static_cast<float>(FMath::Clamp((EffectiveElapsedSeconds - T0) / Dt, 0.0, 1.0));
			OutDistanceCm = FMath::Lerp(Path.CumulativeDistCm[Lo], Path.CumulativeDistCm[Hi], Alpha);
			OutSpeedCmPerSec = static_cast<float>((Path.CumulativeDistCm[Hi] - Path.CumulativeDistCm[Lo]) / Dt);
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
		// Exact kern-einbau.md & zufahrt.md formula: PitchDeg = (SignedTravel / RadiusCm) * (180 / PI) * SpinSign
		return (SignedWheelTravelCm / SafeRadius) * (180.f / PI) * SafeSign;
	}

	float ComputeWheelCurveArcScale(float CurvatureRadPerCm, float WheelLateralYCm)
	{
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

		// Case 1: Gate-combat retreat on single-lane road (stop outside gate combat zone -> pause -> back up safely toward deck)
		if (Truck.bAbortingForGateCombat)
		{
			Out.bIsGateCombatTurnaround = true;
			const double EffectiveNow = Truck.bStoppedForObstacle ? Truck.StopStartedServerTimeSeconds : ServerNow;
			const double AbortElapsed = FMath::Max(0.0, (EffectiveNow - Truck.AbortStartedServerTimeSeconds) - Truck.AbortPausedSeconds);

			FVector StartLoc; FRotator StartRot; float StartSigned = 0.f; float StartCurv = 0.f; int32 StartGear = 1;
			SamplePathAtDistance(Path, Truck.AbortStartDistanceCm, StartLoc, StartRot, StartSigned, StartCurv, StartGear);

			if (AbortElapsed < static_cast<double>(GateCombatPauseSeconds))
			{
				Out.bActive = true;
				Out.bStopped = true;
				Out.LocationCm = StartLoc;
				Out.Rotation = StartRot;
				Out.ForwardDir = StartRot.Vector();
				Out.PathDistanceCm = Truck.AbortStartDistanceCm;
				Out.SignedTravelDistanceCm = StartSigned;
				Out.SpeedCmPerSec = 0.f;
				Out.Gear = StartGear;
				return Out;
			}

			const double RetreatSec = AbortElapsed - static_cast<double>(GateCombatPauseSeconds);
			const float BackedCm = static_cast<float>(RetreatSec) * Schedule.ReverseSpeedCmPerSec;
			const float Dist = Truck.AbortStartDistanceCm - BackedCm;
			if (Dist <= Path.ReturnLegStartDistanceCm)
			{
				Out.bFinished = true;
				return Out;
			}
			FVector Loc; FRotator Rot; float PathSigned = 0.f; float Curv = 0.f; int32 PathGear = 1;
			SamplePathAtDistance(Path, Dist, Loc, Rot, PathSigned, Curv, PathGear);

			Out.bActive = true;
			Out.bStopped = Truck.bStoppedForObstacle;
			Out.bIsReversing = true;
			Out.Gear = -1;
			Out.LocationCm = Loc;
			Out.Rotation = Rot;
			Out.ForwardDir = Rot.Vector();
			Out.PathDistanceCm = Dist;
			// Reverse retreat counts wheel travel negative!
			Out.SignedTravelDistanceCm = StartSigned - BackedCm;
			Out.SpeedCmPerSec = Truck.bStoppedForObstacle ? 0.f : -Schedule.ReverseSpeedCmPerSec;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 2: Slow reverse away along single-lane road after >= 20 s obstacle block
		if (Truck.bReversingOut)
		{
			Out.bIsReversing = true;
			const double EffectiveNow = Truck.bStoppedForObstacle ? Truck.StopStartedServerTimeSeconds : ServerNow;
			const double RevElapsed = FMath::Max(0.0, (EffectiveNow - Truck.ReverseStartedServerTimeSeconds) - Truck.ReversePausedSeconds);
			const float BackedCm = static_cast<float>(RevElapsed) * Schedule.ReverseSpeedCmPerSec;
			const float Dist = Truck.ReverseStartDistanceCm - BackedCm;
			if (Dist <= 0.f)
			{
				Out.bFinished = true;
				return Out;
			}
			FVector StartLoc; FRotator StartRot; float StartSigned = 0.f; float StartCurv = 0.f; int32 StartGear = 1;
			SamplePathAtDistance(Path, Truck.ReverseStartDistanceCm, StartLoc, StartRot, StartSigned, StartCurv, StartGear);

			FVector Loc; FRotator Rot; float PathSigned = 0.f; float Curv = 0.f; int32 PathGear = 1;
			SamplePathAtDistance(Path, Dist, Loc, Rot, PathSigned, Curv, PathGear);

			Out.bActive = true;
			Out.bStopped = Truck.bStoppedForObstacle;
			Out.Gear = -1;
			Out.LocationCm = Loc;
			Out.Rotation = Rot;
			Out.ForwardDir = Rot.Vector();
			Out.PathDistanceCm = Dist;
			Out.SignedTravelDistanceCm = StartSigned - BackedCm;
			Out.SpeedCmPerSec = Truck.bStoppedForObstacle ? 0.f : -Schedule.ReverseSpeedCmPerSec;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 3: Stopped for obstacle (hold exact distance, zero speed)
		if (Truck.bStoppedForObstacle)
		{
			FVector Loc; FRotator Rot; float SignedTravel = 0.f; float Curv = 0.f; int32 Gear = 1;
			SamplePathAtDistance(Path, Truck.StoppedAtDistanceCm, Loc, Rot, SignedTravel, Curv, Gear);
			Out.bActive = true;
			Out.bStopped = true;
			Out.Gear = Gear;
			Out.bIsReversing = (Gear < 0);
			Out.LocationCm = Loc;
			Out.Rotation = Rot;
			Out.ForwardDir = Rot.Vector();
			Out.PathDistanceCm = Truck.StoppedAtDistanceCm;
			Out.SignedTravelDistanceCm = SignedTravel;
			Out.SpeedCmPerSec = 0.f;
			Out.CurvatureRadPerCm = Curv;
			Out.FrontSteerAngleDeg = ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
			return Out;
		}

		// Case 4: Undisturbed deterministic server-time schedule along Zufahrt.json samples
		const double EffectiveElapsed = (ServerNow - Truck.ScheduledStartTimeSeconds) - Truck.AccumulatedDelaySeconds;
		if (EffectiveElapsed < 0.0)
		{
			Out.bActive = false;
			return Out;
		}
		float Dist = 0.f;
		float Speed = 0.f;
		bool bAtHold = false;
		bool bFinished = false;
		EvaluateUndisturbedSchedule(Path, Schedule, EffectiveElapsed, Dist, Speed, bAtHold, bFinished);
		if (bFinished)
		{
			Out.bFinished = true;
			return Out;
		}

		FVector Loc; FRotator Rot; float SignedTravel = 0.f; float Curv = 0.f; int32 Gear = 1;
		SamplePathAtDistance(Path, Dist, Loc, Rot, SignedTravel, Curv, Gear);

		Out.bActive = true;
		Out.bAtHoldStop = bAtHold;
		Out.bStopped = bAtHold;
		Out.Gear = Gear;
		Out.bIsReversing = (Gear < 0);
		Out.LocationCm = Loc;
		Out.Rotation = Rot;
		Out.ForwardDir = Rot.Vector();
		Out.PathDistanceCm = Dist;
		Out.SignedTravelDistanceCm = SignedTravel;
		Out.SpeedCmPerSec = bAtHold ? 0.f : (Speed * static_cast<float>(Gear));
		Out.CurvatureRadPerCm = Curv;
		Out.FrontSteerAngleDeg = bAtHold ? 0.f : ComputeWheelSteerAngleDegrees(Curv, Vehicle.WheelbaseCm, 0.f, Vehicle.MaxSteerDeg);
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
		const float CabHalfHeight = FMath::Max(70.f, InVehicleDef.ChassisHeightCm * 0.40f);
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

	AddPart(OutpostShapes::EShape::Cube, FVector(0.f, 0.f, 108.f), FVector(Def.ChassisLengthCm * 0.96f, Def.ChassisWidthCm * 0.80f, 52.f), DarkSteel);
	AddPart(OutpostShapes::EShape::Cube, FVector(Def.ChassisLengthCm * 0.49f, 0.f, 104.f), FVector(34.f, Def.ChassisWidthCm * 0.94f, 40.f), DarkSteel);
	AddPart(OutpostShapes::EShape::Cube, FVector(215.f, 0.f, 225.f), FVector(230.f, Def.ChassisWidthCm * 0.86f, 180.f), CabOlive);
	AddPart(OutpostShapes::EShape::Cube, FVector(375.f, 0.f, 172.f), FVector(125.f, Def.ChassisWidthCm * 0.78f, 96.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, FVector(332.f, 0.f, 248.f), FVector(12.f, Def.ChassisWidthCm * 0.74f, 68.f), DarkOpaqueGlass);

	const FVector BedC = Def.CargoBedCenterCm;
	const FVector BedS = Def.CargoBedSizeCm;
	AddPart(OutpostShapes::EShape::Cube, BedC, BedS, OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(0.f, -(BedS.Y * 0.5f - 8.f), 46.f), FVector(BedS.X, 16.f, 72.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(0.f, (BedS.Y * 0.5f - 8.f), 46.f), FVector(BedS.X, 16.f, 72.f), OliveFrame);
	AddPart(OutpostShapes::EShape::Cube, BedC + FVector(BedS.X * 0.5f - 8.f, 0.f, 46.f), FVector(16.f, BedS.Y, 72.f), OliveFrame);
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

		USceneComponent* SteerNode = NewObject<USceneComponent>(this);
		SteerNode->SetupAttachment(ChassisTiltRoot);
		SteerNode->SetRelativeLocation(W.LocalPosCm);
		SteerNode->SetRelativeRotation(FRotator(0.f, W.MountYawDeg, 0.f));
		SteerNode->RegisterComponent();
		WheelRoots.Add(SteerNode);

		USceneComponent* SpinNode = NewObject<USceneComponent>(this);
		SpinNode->SetupAttachment(SteerNode);
		SpinNode->RegisterComponent();
		WheelSpinNodes.Add(SpinNode);

		if (WheelMesh)
		{
			UStaticMeshComponent* WM = NewObject<UStaticMeshComponent>(this);
			WM->SetStaticMesh(WheelMesh);
			WM->SetupAttachment(SpinNode);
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
			Spot->SetCastShadows(false);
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
	// Route samples from Zufahrt.json already carry exact vehicle-origin Z and ramp pitch;
	// refine smoothly against ECC_WorldStatic ground when present (never snapping across cliffs).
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
		const FVector Start = XYPos + FVector(0.f, 0.f, 220.f);
		const FVector End = XYPos - FVector(0.f, 0.f, 280.f);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Query))
		{
			if (FMath::Abs(Hit.ImpactPoint.Z - TargetLoc.Z) <= 180.f)
			{
				OutZ = Hit.ImpactPoint.Z;
				return true;
			}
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
		OutConformedRot.Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(FrontZ - RearZ, HalfWheelbase * 2.f)), -20.f, 20.f);
	}
	if (bLeft && bRight)
	{
		OutConformedRot.Roll = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(LeftZ - RightZ, HalfTrack * 2.f)), -15.f, 15.f);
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
					const FVector SafeRear = NewTransform.TransformPosition(FVector(-(CachedVehicleDef.ChassisLengthCm * 0.55f + 85.f), 0.f, 100.f));
					Char->SetActorLocation(SafeRear, false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			continue;
		}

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

	SetActorLocationAndRotation(ConformedLoc, ConformedRot, false, nullptr, ETeleportType::None);
	PreviousActorTransform = NewTransform;
	bHasPreviousTransform = true;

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

	const bool bAllowShadows = OutpostTrafficRules::ShouldCastHeadlightShadows(
		ViewerDistanceCm, Schedule.HeadlightShadowMaxDistanceCm, QualityTierIndex);
	for (USpotLightComponent* Spot : Headlights)
	{
		if (Spot && (Spot->CastShadows != 0) != bAllowShadows)
		{
			Spot->SetCastShadows(bAllowShadows);
		}
	}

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
	if (!OutpostTrafficRules::BuildCompiledPath(Config.Route, Config.Schedule, CompiledPath, &Warn))
	{
		LastMissingDataWarning = Warn;
		UE_LOG(LogOutpostTraffic, Warning, TEXT("Military road traffic disabled (Zufahrt route invalid): %s"), *Warn);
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

	const FVector GatePos = CompiledPath.GatePosCm;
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
		// Safe hold threshold on the return leg toward the North Gate (outside gate combat zone)
		const float ReturnGateHoldDist = FMath::Max(
			CompiledPath.ReturnLegStartDistanceCm,
			CompiledPath.TotalLengthCm - Config.Schedule.GateCombatHoldOffsetCm);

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

			// Gate combat: truck returning toward North Gate stops outside the gate combat zone and backs out toward the deck
			if (bGateCombat && !Truck.bAbortingForGateCombat && !Truck.bReversingOut)
			{
				const bool bReturningToGate = Sample.PathDistanceCm >= CompiledPath.ReturnLegStartDistanceCm;
				if (bReturningToGate && Sample.PathDistanceCm >= ReturnGateHoldDist)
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

			// Obstacle safety stop (~6 m in direction of travel: behind when gear == -1 or reversing out, ahead otherwise)
			const bool bCheckBehind = Truck.bReversingOut || Truck.bAbortingForGateCombat || (Sample.Gear < 0);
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
					const bool bOppositeBlocked = HasBlockingActorForTruck(Sample, !bCheckBehind);
					if (!bOppositeBlocked && !bCheckBehind)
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

		// Single-lane Zufahrt rule (jam/pflanzen c6d927a): strictly at most 1 truck, departing every 240 s ONLY when route is clear!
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

	FVector ViewerLoc = CompiledPath.GatePosCm;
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
