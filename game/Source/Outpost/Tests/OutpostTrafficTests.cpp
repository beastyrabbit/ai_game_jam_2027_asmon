#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostEnemyRules.h"
#include "OutpostNpc.h"
#include "OutpostShapes.h"
#include "OutpostTraffic.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/**
	 * Self-contained RAII fixture creating temporary Zufahrt.json, core.json (backed by always-present
	 * Engine static meshes) and traffic.json so traffic simulation tests exercise the real production
	 * loader & model checks without relying on unimported /Game/World/Meshes/ or placeholder geometry.
	 */
	struct FOutpostTrafficTestFixture
	{
		FString Dir;
		FString ZufahrtPath;
		FString CorePath;
		FString TrafficPath;

		explicit FOutpostTrafficTestFixture(
			const TCHAR* Tag,
			const TCHAR* BodyMesh = TEXT("/Engine/BasicShapes/Cube.Cube"),
			const TCHAR* WheelMesh = TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
			bool bWriteZufahrt = true,
			bool bWriteCore = true)
		{
			Dir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / FString::Printf(TEXT("TrafficTest_%s"), Tag);
			IFileManager::Get().MakeDirectory(*Dir, true);
			ZufahrtPath = Dir / TEXT("Zufahrt.json");
			CorePath = Dir / TEXT("core.json");
			TrafficPath = Dir / TEXT("traffic.json");

			if (bWriteZufahrt)
			{
				const FString ZufahrtJson = TEXT(R"({
					"lights": [
						{ "ownerIndex": 30, "kind": "point" },
						{ "ownerIndex": 77, "kind": "point" },
						{ "ownerIndex": 77, "kind": "point" }
					],
					"route": {
						"ownerIndex": 77,
						"widthCm": 400.0,
						"truckCm": [905.0, 304.0, 361.0],
						"switch": "convoy",
						"spawnIntervalS": 240.0,
						"direction": "gate-deck-gate",
						"turn": { "cm": [-3800.0, -19750.0, 800.0], "radiusCm": 740.0, "steeringDeg": 34.5479 },
						"previewOnlyIndices": [77, 78, 79, 80, 81, 82, 83],
						"stops": [
							{ "index": 0, "seconds": 3.0 },
							{ "index": 6, "seconds": 2.0 },
							{ "index": 8, "seconds": 1.5 },
							{ "index": 10, "seconds": 1.5 },
							{ "index": 12, "seconds": 1.5 },
							{ "index": 14, "seconds": 1.5 },
							{ "index": 16, "seconds": 1.5 },
							{ "index": 22, "seconds": 3.0 }
						],
						"samples": [
							{ "cm": [-4000.0, -10200.0, 114.3], "yaw": -90.0, "pitch": 4.4846, "gear": 1, "holdS": 3.0 },
							{ "cm": [-4000.0, -11800.0, 239.9], "yaw": -90.0, "pitch": 4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -13500.0, 373.3], "yaw": -90.0, "pitch": 4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -15500.0, 530.3], "yaw": -90.0, "pitch": 4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -17500.0, 687.3], "yaw": -90.0, "pitch": 4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -19500.0, 801.4], "yaw": -90.0, "pitch": 0.0, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -19971.5, 801.4], "yaw": -90.0, "pitch": 0.0, "gear": 1, "holdS": 2.0 },
							{ "cm": [-3890.0, -20190.0, 801.4], "yaw": -72.0, "pitch": 0.0, "gear": 1, "holdS": 0.0 },
							{ "cm": [-3728.48, -20364.16, 801.4], "yaw": -54.0, "pitch": 0.0, "gear": 1, "holdS": 1.5 },
							{ "cm": [-3880.0, -20170.0, 801.4], "yaw": -36.0, "pitch": 0.0, "gear": -1, "holdS": 0.0 },
							{ "cm": [-4018.01, -19984.59, 801.4], "yaw": -18.0, "pitch": 0.0, "gear": -1, "holdS": 1.5 },
							{ "cm": [-3790.0, -19915.0, 801.4], "yaw": 0.0, "pitch": 0.0, "gear": 1, "holdS": 0.0 },
							{ "cm": [-3560.67, -19847.69, 801.4], "yaw": 18.0, "pitch": 0.0, "gear": 1, "holdS": 1.5 },
							{ "cm": [-3785.0, -19925.0, 801.4], "yaw": 36.0, "pitch": 0.0, "gear": -1, "holdS": 0.0 },
							{ "cm": [-4011.13, -20005.76, 801.4], "yaw": 54.0, "pitch": 0.0, "gear": -1, "holdS": 1.5 },
							{ "cm": [-4005.0, -19770.0, 801.4], "yaw": 72.0, "pitch": 0.0, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -19528.5, 801.4], "yaw": 90.0, "pitch": 0.0, "gear": 1, "holdS": 1.5 },
							{ "cm": [-4000.0, -17500.0, 687.3], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -15500.0, 530.3], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -13500.0, 373.3], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -11800.0, 239.9], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -10800.0, 161.4], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 0.0 },
							{ "cm": [-4000.0, -10200.0, 114.3], "yaw": 90.0, "pitch": -4.4846, "gear": 1, "holdS": 3.0 }
						]
					}
				})");
				FFileHelper::SaveStringToFile(ZufahrtJson, *ZufahrtPath);
			}

			if (bWriteCore)
			{
				FString CoreJson = TEXT(R"({
					"outlook": {
						"vehicle": {
							"body": "__BODY__",
							"wheel": "__WHEEL__",
							"forward": "+X",
							"axle": "Y",
							"wheels": [
								{ "cm": [-309.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180.0, "spinSign": -1.0, "steerable": false },
								{ "cm": [-309.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0.0, "spinSign":  1.0, "steerable": false },
								{ "cm": [-134.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180.0, "spinSign": -1.0, "steerable": false },
								{ "cm": [-134.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0.0, "spinSign":  1.0, "steerable": false },
								{ "cm": [ 288.0, -117.7, 74.3], "radiusCm": 74.3, "yaw": 180.0, "spinSign": -1.0, "steerable": true },
								{ "cm": [ 288.0,  117.7, 74.3], "radiusCm": 74.3, "yaw":   0.0, "spinSign":  1.0, "steerable": true }
							],
							"maxSteerDeg": 35.0,
							"seats": {
								"driver":    { "cm": [202.0, -64.1, 202.5], "yaw": 0.0 },
								"passenger": { "cm": [202.0,  64.1, 202.5], "yaw": 0.0 }
							},
							"lights": [
								{ "cm": [ 446.9, -97.1, 156.0], "kind": "point", "role": "head", "colorLinear": [1.0, 0.45, 0.12],  "intensityCd": 465.0, "diameterCm": 29.0, "rangeCm": 1250.0, "maxDrawCm": 7500.0 },
								{ "cm": [ 446.9,  97.1, 156.0], "kind": "point", "role": "head", "colorLinear": [1.0, 0.45, 0.12],  "intensityCd": 465.0, "diameterCm": 29.0, "rangeCm": 1250.0, "maxDrawCm": 7500.0 },
								{ "cm": [-455.2, -97.4, 197.4], "kind": "point", "role": "tail", "colorLinear": [1.0, 0.018, 0.005], "intensityCd": 24.0,  "diameterCm": 16.0, "rangeCm": 360.0,  "maxDrawCm": 2160.0 },
								{ "cm": [-455.2,  97.4, 197.4], "kind": "point", "role": "tail", "colorLinear": [1.0, 0.018, 0.005], "intensityCd": 24.0,  "diameterCm": 16.0, "rangeCm": 360.0,  "maxDrawCm": 2160.0 }
							]
						}
					}
				})");
				CoreJson.ReplaceInline(TEXT("__BODY__"), BodyMesh);
				CoreJson.ReplaceInline(TEXT("__WHEEL__"), WheelMesh);
				FFileHelper::SaveStringToFile(CoreJson, *CorePath);
			}

			// Include inline "route" and "vehicle" blocks alongside zufahrtFile/coreVehicleFile
			// so missing-file tests verify that external files are strictly required (never silently bypassed).
			const FString EscZufahrt = ZufahrtPath.Replace(TEXT("\\"), TEXT("/"));
			const FString EscCore = CorePath.Replace(TEXT("\\"), TEXT("/"));
			FString TrafficJson = TEXT(R"({
				"version": 2,
				"mapKey": "clemency_post_relief",
				"zufahrtFile": "__ZUFAHRT__",
				"roadFile": "",
				"coreVehicleFile": "__CORE__",
				"vehicleFile": "",
				"schedule": {
					"maxConcurrentTrucks": 1,
					"cadenceSeconds": 240.0,
					"gateStopDurationSeconds": 22.0,
					"cruiseSpeedCmPerSec": 520.0,
					"gateApproachSpeedCmPerSec": 220.0,
					"turnSpeedCmPerSec": 160.0,
					"reverseSpeedCmPerSec": 150.0,
					"obstacleStopDistanceCm": 600.0,
					"obstacleCheckCorridorHalfWidthCm": 220.0,
					"blockedWaitBeforeReverseSeconds": 20.0,
					"gateCombatCheckRadiusCm": 3500.0,
					"gateCombatHoldOffsetCm": 1800.0,
					"headlightShadowMaxDistanceCm": 3200.0,
					"hornCueId": "world_bulldozer"
				},
				"route": {
					"samples": [
						{ "cm": [0, 0, 0], "yaw": 0, "pitch": 0, "gear": 1, "holdS": 0 },
						{ "cm": [1000, 0, 0], "yaw": 0, "pitch": 0, "gear": 1, "holdS": 0 }
					]
				},
				"vehicle": {
					"body": "SM_InlineShouldNeverLoad",
					"wheel": "SM_InlineShouldNeverLoad",
					"wheels": [{ "cm": [0, 0, 74.3], "radiusCm": 74.3, "yaw": 0, "spinSign": 1, "steerable": false }]
				}
			})");
			TrafficJson.ReplaceInline(TEXT("__ZUFAHRT__"), *EscZufahrt);
			TrafficJson.ReplaceInline(TEXT("__CORE__"), *EscCore);
			FFileHelper::SaveStringToFile(TrafficJson, *TrafficPath);
		}

		~FOutpostTrafficTestFixture()
		{
			IFileManager::Get().DeleteDirectory(*Dir, false, true);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficConfigAndRulesTest,
	"Outpost.Traffic.ConfigZufahrtOutlookVehicleAndRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficConfigAndRulesTest::RunTest(const FString&)
{
	// 1. Load complete Zufahrt.json + core.json + traffic.json fixture & verify schemas
	FOutpostTrafficTestFixture Fixture(TEXT("Config"), TEXT("SM_Outlook_Lastwagen"), TEXT("SM_Outlook_Rad"));
	FOutpostTrafficConfig Cfg;
	FString Warn;
	if (!TestTrue(TEXT("traffic.json with Zufahrt.json and core.json loads cleanly"),
		OutpostTrafficRules::LoadConfigFromFile(Fixture.TrafficPath, Cfg, &Warn)))
	{
		AddError(Warn);
		return false;
	}
	TestEqual(TEXT("Single-lane route enforces max 1 concurrent truck"), Cfg.Schedule.MaxConcurrentTrucks, 1);
	TestTrue(TEXT("Departure cadence is 240 s"), FMath::IsNearlyEqual(Cfg.Schedule.CadenceSeconds, 240.0, 0.1));
	TestEqual(TEXT("Body mesh is SM_Outlook_Lastwagen"), Cfg.Vehicle.BodyMeshName, FString(TEXT("SM_Outlook_Lastwagen")));
	TestEqual(TEXT("Wheel mesh is SM_Outlook_Rad"), Cfg.Vehicle.WheelMeshName, FString(TEXT("SM_Outlook_Rad")));
	TestEqual(TEXT("Exactly 6 wheels defined"), Cfg.Vehicle.Wheels.Num(), 6);
	TestTrue(TEXT("Wheel radius is 74.3 cm"), FMath::IsNearlyEqual(Cfg.Vehicle.Wheels[0].RadiusCm, 74.3f, 0.05f));
	TestTrue(TEXT("Front maxSteerDeg is 35 deg"), FMath::IsNearlyEqual(Cfg.Vehicle.MaxSteerDeg, 35.f, 0.05f));
	TestTrue(TEXT("Driver seat parsed"), Cfg.Vehicle.DriverSeat.bValid);
	TestTrue(TEXT("Passenger seat parsed"), Cfg.Vehicle.PassengerSeat.bValid);
	TestEqual(TEXT("Preview-only indices list contains 7 static preview entries"), Cfg.Route.PreviewOnlyIndices.Num(), 7);
	TestTrue(TEXT("ShouldSkipPreviewInstance skips ownerIndex 77"), OutpostTrafficRules::ShouldSkipPreviewInstance(Cfg.Route, 77));
	TestTrue(TEXT("ShouldSkipPreviewLightByOwner skips preview truck lights"), OutpostTrafficRules::ShouldSkipPreviewLightByOwner(Cfg.Route, 77));
	TestFalse(TEXT("ShouldSkipPreviewInstance keeps real road mast index 30"), OutpostTrafficRules::ShouldSkipPreviewInstance(Cfg.Route, 30));

	int32 HeadCount = 0, TailCount = 0;
	for (const FOutpostTrafficLightDef& L : Cfg.Vehicle.Lights)
	{
		if (L.Role == FName(TEXT("head"))) { ++HeadCount; }
		else if (L.Role == FName(TEXT("tail"))) { ++TailCount; }
	}
	TestEqual(TEXT("Exactly 2 headlights (role: head)"), HeadCount, 2);
	TestEqual(TEXT("Exactly 2 taillights (role: tail)"), TailCount, 2);

	// 1b. Missing Zufahrt.json or missing core.json MUST fail cleanly (never silently fall back to inline route/vehicle!)
	{
		FOutpostTrafficTestFixture MissingRouteFix(TEXT("MissingRoute"), TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), /*bWriteZufahrt=*/false, /*bWriteCore=*/true);
		FOutpostTrafficConfig MissingRouteCfg;
		FString MissingRouteWarn;
		TestFalse(TEXT("Missing Zufahrt.json fails cleanly instead of falling back to inline route"),
			OutpostTrafficRules::LoadConfigFromFile(MissingRouteFix.TrafficPath, MissingRouteCfg, &MissingRouteWarn));
		TestFalse(TEXT("Missing Zufahrt.json reports warning"), MissingRouteWarn.IsEmpty());

		FOutpostTrafficTestFixture MissingVehFix(TEXT("MissingVeh"), TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), /*bWriteZufahrt=*/true, /*bWriteCore=*/false);
		FOutpostTrafficConfig MissingVehCfg;
		FString MissingVehWarn;
		TestFalse(TEXT("Missing core.json fails cleanly instead of falling back to inline vehicle"),
			OutpostTrafficRules::LoadConfigFromFile(MissingVehFix.TrafficPath, MissingVehCfg, &MissingVehWarn));
		TestFalse(TEXT("Missing core.json reports warning"), MissingVehWarn.IsEmpty());
	}

	// 1c. Missing 3D models MUST fail HasRequiredVehicleModels (no placeholder truck allowed!)
	{
		FOutpostTrafficVehicleDef MissingBodyVeh = Cfg.Vehicle;
		MissingBodyVeh.BodyMeshName = TEXT("SM_DefinitelyMissingTruckBody");
		MissingBodyVeh.WheelMeshName = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		FString ModelWarn;
		TestFalse(TEXT("Missing body 3D mesh fails HasRequiredVehicleModels"),
			OutpostTrafficRules::HasRequiredVehicleModels(MissingBodyVeh, &ModelWarn));
		TestFalse(TEXT("Missing body mesh reports diagnostic warning"), ModelWarn.IsEmpty());

		FOutpostTrafficVehicleDef MissingWheelVeh = Cfg.Vehicle;
		MissingWheelVeh.BodyMeshName = TEXT("/Engine/BasicShapes/Cube.Cube");
		MissingWheelVeh.WheelMeshName = TEXT("SM_DefinitelyMissingTruckWheel");
		ModelWarn.Empty();
		TestFalse(TEXT("Missing wheel 3D mesh fails HasRequiredVehicleModels"),
			OutpostTrafficRules::HasRequiredVehicleModels(MissingWheelVeh, &ModelWarn));
		TestFalse(TEXT("Missing wheel mesh reports diagnostic warning"), ModelWarn.IsEmpty());
	}

	// 2. Verify Zufahrt.json (with lights + previewOnlyIndices) and World/core.json -> outlook.vehicle readers
	const FString TempZufahrtPath = FPaths::ProjectSavedDir() / TEXT("OutpostTrafficTest_Zufahrt.json");
	const FString TempZufahrtJson = TEXT(R"({
		"lights": [
			{ "ownerIndex": 30, "kind": "point" },
			{ "ownerIndex": 77, "kind": "point" },
			{ "ownerIndex": 77, "kind": "point" }
		],
		"route": {
			"ownerIndex": 77,
			"widthCm": 400,
			"truckCm": [905, 304, 361],
			"switch": "convoy",
			"spawnIntervalS": 240,
			"direction": "gate-deck-gate",
			"turn": { "cm": [-3800, -19750, 800], "radiusCm": 740, "steeringDeg": 34.55 },
			"previewOnlyIndices": [77, 78, 79, 80, 81, 82, 83],
			"stops": [{ "index": 0, "seconds": 3 }, { "index": 2, "seconds": 1.5 }],
			"samples": [
				{ "cm": [-4000, -10200, 114.3], "yaw": -90.0, "pitch": 4.48, "gear": 1, "holdS": 3 },
				{ "cm": [-4000, -15000, 480.0], "yaw": -90.0, "pitch": 4.48, "gear": 1, "holdS": 0 },
				{ "cm": [-3728, -20364, 801.4], "yaw": -54.0, "pitch": 0.0,  "gear": 1, "holdS": 1.5 },
				{ "cm": [-4018, -19984, 801.4], "yaw": -18.0, "pitch": 0.0,  "gear": -1, "holdS": 1.5 },
				{ "cm": [-4000, -10200, 114.3], "yaw":  90.0, "pitch": -4.48, "gear": 1, "holdS": 3 }
			]
		}
	})");
	FFileHelper::SaveStringToFile(TempZufahrtJson, *TempZufahrtPath);
	FOutpostTrafficRouteDef ParsedZufahrt;
	TestTrue(TEXT("LoadZufahrtRouteFromFile reads Zufahrt.json cleanly"),
		OutpostTrafficRules::LoadZufahrtRouteFromFile(TempZufahrtPath, ParsedZufahrt, nullptr, &Warn));
	TestEqual(TEXT("Parsed 5 route samples"), ParsedZufahrt.Samples.Num(), 5);
	TestEqual(TEXT("Matched exactly 2 preview-only light indices"), ParsedZufahrt.PreviewOnlyLightIndices.Num(), 2);
	IFileManager::Get().Delete(*TempZufahrtPath);

	// 3. Compile route path and check holdS pauses, reverse gear negative wheel travel & completion
	FOutpostTrafficCompiledPath Path;
	if (!TestTrue(TEXT("BuildCompiledPath succeeds"), OutpostTrafficRules::BuildCompiledPath(Cfg.Route, Cfg.Schedule, Path, &Warn)))
	{
		AddError(Warn);
		return false;
	}
	TestTrue(TEXT("Compiled single-lane route has full round-trip length"), Path.TotalLengthCm > 18000.f);
	TestTrue(TEXT("Hold window exists at sample 0 (3 s)"), Path.DepartTimeAtSample[0] >= 2.9);

	float Dist = 0.f, Speed = 0.f;
	bool bAtHold = false, bFinished = false;
	OutpostTrafficRules::EvaluateUndisturbedSchedule(Path, Cfg.Schedule, 1.0, Dist, Speed, bAtHold, bFinished);
	TestTrue(TEXT("Truck holds stationary during sample 0 holdS"), bAtHold && FMath::IsNearlyZero(Speed));

	// Check reverse gear segment in 5-point turn decrements CumulativeSignedTravelCm!
	bool bFoundReverseSegment = false;
	for (int32 i = 1; i < Path.Samples.Num(); ++i)
	{
		if (Path.Samples[i].Gear < 0)
		{
			bFoundReverseSegment = true;
			TestTrue(TEXT("Reverse gear (-1) counts signed wheel travel NEGATIVE per zufahrt.md"),
				Path.CumulativeSignedTravelCm[i] < Path.CumulativeSignedTravelCm[i - 1]);
			break;
		}
	}
	TestTrue(TEXT("Route contains 5-point turn reverse gear segment"), bFoundReverseSegment);

	OutpostTrafficRules::EvaluateUndisturbedSchedule(Path, Cfg.Schedule, Path.TotalTripDurationSeconds + 1.0, Dist, Speed, bAtHold, bFinished);
	TestTrue(TEXT("Truck finishes cleanly after full trip"), bFinished);

	// 4. Exact kern-einbau.md wheel pitch, curve arc scale, Ackermann steering & shadow LOD rules
	TestTrue(TEXT("Right wheel (spinSign +1) rolls +180 deg after pi*R travel"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(74.3f * PI, 74.3f, 1.f), 180.f, 0.05f));
	TestTrue(TEXT("Left wheel (spinSign -1) rolls -180 deg after pi*R travel"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(74.3f * PI, 74.3f, -1.f), -180.f, 0.05f));
	TestTrue(TEXT("Reverse travel (-pi*R) flips wheel pitch sign cleanly"),
		FMath::IsNearlyEqual(OutpostTrafficRules::ComputeWheelPitchDegrees(-74.3f * PI, 74.3f, 1.f), -180.f, 0.05f));
	TestTrue(TEXT("Steer angle clamps to <= 35 deg on tight curves"),
		FMath::Abs(OutpostTrafficRules::ComputeWheelSteerAngleDegrees(0.01f, 509.5f, 117.7f, 35.f)) <= 35.01f);
	TestTrue(TEXT("Curve inner wheel travels shorter arc than outer wheel"),
		OutpostTrafficRules::ComputeWheelCurveArcScale(0.001f, 117.7f) < OutpostTrafficRules::ComputeWheelCurveArcScale(0.001f, -117.7f));
	TestTrue(TEXT("Headlight shadows enabled near on High quality"), OutpostTrafficRules::ShouldCastHeadlightShadows(1200.f, 3200.f, 2));
	TestFalse(TEXT("Headlight shadows disabled in distance"), OutpostTrafficRules::ShouldCastHeadlightShadows(4500.f, 3200.f, 2));
	TestFalse(TEXT("Headlight shadows disabled on Low quality"), OutpostTrafficRules::ShouldCastHeadlightShadows(500.f, 3200.f, 0));

	// 5. Missing/invalid files fail gracefully with warnings
	FOutpostTrafficConfig BadCfg;
	FString BadWarn;
	TestFalse(TEXT("Missing traffic.json returns false"),
		OutpostTrafficRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/does_not_exist_traffic.json"), BadCfg, &BadWarn));
	TestFalse(TEXT("Missing file reports diagnostic warning"), BadWarn.IsEmpty());

	FOutpostTrafficRouteDef EmptyRoute;
	FOutpostTrafficCompiledPath BadPath;
	BadWarn.Empty();
	TestFalse(TEXT("Empty route samples rejected cleanly"),
		OutpostTrafficRules::BuildCompiledPath(EmptyRoute, Cfg.Schedule, BadPath, &BadWarn));
	TestFalse(TEXT("Empty route reports diagnostic warning"), BadWarn.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficSyncLateJoinAndPhaseGateTest,
	"Outpost.Traffic.TwoClientsSyncLateJoinAndPhaseGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficSyncLateJoinAndPhaseGateTest::RunTest(const FString&)
{
	FTestWorldWrapper ServerWorldWrap;
	FTestWorldWrapper ClientAWrap;
	FTestWorldWrapper ClientBWrap;
	FTestWorldWrapper LateJoinWrap;
	if (!TestTrue(TEXT("Create Server world"), ServerWorldWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Client A world"), ClientAWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Client B world"), ClientBWrap.CreateTestWorld(EWorldType::Game))
		|| !TestTrue(TEXT("Create Late-Join world"), LateJoinWrap.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	ServerWorldWrap.BeginPlayInTestWorld();
	ClientAWrap.BeginPlayInTestWorld();
	ClientBWrap.BeginPlayInTestWorld();
	LateJoinWrap.BeginPlayInTestWorld();

	UOutpostTrafficSubsystem* ServerSys = UOutpostTrafficSubsystem::Find(ServerWorldWrap.GetTestWorld());
	UOutpostTrafficSubsystem* ClientASys = UOutpostTrafficSubsystem::Find(ClientAWrap.GetTestWorld());
	UOutpostTrafficSubsystem* ClientBSys = UOutpostTrafficSubsystem::Find(ClientBWrap.GetTestWorld());
	UOutpostTrafficSubsystem* LateJoinSys = UOutpostTrafficSubsystem::Find(LateJoinWrap.GetTestWorld());
	if (!TestNotNull(TEXT("Server TrafficSubsystem"), ServerSys)
		|| !TestNotNull(TEXT("ClientA TrafficSubsystem"), ClientASys)
		|| !TestNotNull(TEXT("ClientB TrafficSubsystem"), ClientBSys)
		|| !TestNotNull(TEXT("LateJoin TrafficSubsystem"), LateJoinSys))
	{
		return false;
	}

	FOutpostTrafficTestFixture Fixture(TEXT("Sync"));
	if (!TestTrue(TEXT("Server loads complete traffic fixture"), ServerSys->LoadTrafficConfig(Fixture.TrafficPath))
		|| !TestTrue(TEXT("ClientA loads complete traffic fixture"), ClientASys->LoadTrafficConfig(Fixture.TrafficPath))
		|| !TestTrue(TEXT("ClientB loads complete traffic fixture"), ClientBSys->LoadTrafficConfig(Fixture.TrafficPath))
		|| !TestTrue(TEXT("LateJoin loads complete traffic fixture"), LateJoinSys->LoadTrafficConfig(Fixture.TrafficPath)))
	{
		return false;
	}

	// 1. No traffic before phase "Fertig" (Ruine / Vorposten)
	ServerSys->StepTrafficForTest(12.0, /*bExplicitFertigUnlocked=*/false, false);
	TestEqual(TEXT("Zero trucks before phase Fertig"), ServerSys->GetActiveTruckCount(), 0);
	TestEqual(TEXT("Zero trucks in server plan before Fertig"), ServerSys->GetCurrentPlanSnapshot().ActiveTrucks.Num(), 0);

	// 2. Unlock in phase "Fertig" -> single truck spawns on single-lane road, Relay actor created
	ServerSys->StepTrafficForTest(15.0, /*bExplicitFertigUnlocked=*/true, false);
	TestEqual(TEXT("Exactly one truck spawns on single-lane road in Fertig"), ServerSys->GetActiveTruckCount(), 1);
	TestNotNull(TEXT("AOutpostTrafficRelay spawned on server"), AOutpostTrafficRelay::Find(ServerWorldWrap.GetTestWorld()));

	const FOutpostTrafficPlanSnapshot Snapshot = ServerSys->GetCurrentPlanSnapshot();
	TestEqual(TEXT("Single-lane snapshot carries strictly <= 1 truck"), Snapshot.ActiveTrucks.Num(), 1);

	// 3. Same server time on two independent clients -> IDENTICAL location, rotation & wheel angles
	//    EVEN WHEN Client A has an elevated ECC_WorldStatic block directly under the truck (route Z/Pitch wins over local traces!)
	{
		const FOutpostTrafficTruckSample RefSample20 = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Snapshot.ActiveTrucks[0], ClientASys->GetCompiledPath(), ClientASys->GetConfig().Schedule, ClientASys->GetConfig().Vehicle, 20.0);
		FActorSpawnParameters BlockParams;
		BlockParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* FakeBump = ClientAWrap.GetTestWorld()->SpawnActor<AStaticMeshActor>(
			AStaticMeshActor::StaticClass(), RefSample20.LocationCm + FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, BlockParams))
		{
			if (UStaticMeshComponent* Comp = FakeBump->GetStaticMeshComponent())
			{
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Comp->SetWorldScale3D(FVector(12.f, 12.f, 1.5f));
				Comp->SetCollisionObjectType(ECC_WorldStatic);
				Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Comp->SetCollisionResponseToAllChannels(ECR_Block);
			}
		}
	}
	ClientASys->SyncClientFromSnapshotForTest(20.0, Snapshot, 2);
	ClientBSys->SyncClientFromSnapshotForTest(20.0, Snapshot, 2);

	TArray<AOutpostTrafficTruck*> TrucksA, TrucksB;
	ClientASys->GetActiveTrucks(TrucksA);
	ClientBSys->GetActiveTrucks(TrucksB);
	if (TestEqual(TEXT("Client A has 1 truck"), TrucksA.Num(), 1)
		&& TestEqual(TEXT("Client B has 1 truck"), TrucksB.Num(), 1))
	{
		AOutpostTrafficTruck* TA = TrucksA[0];
		AOutpostTrafficTruck* TB = TrucksB[0];
		const FOutpostTrafficTruckSample Expected20 = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Snapshot.ActiveTrucks[0], ClientASys->GetCompiledPath(), ClientASys->GetConfig().Schedule, ClientASys->GetConfig().Vehicle, 20.0);
		TestEqual(TEXT("Both clients show identical TruckId"), TA->GetTruckId(), TB->GetTruckId());
		TestTrue(TEXT("Client A height and position come strictly from route (unaffected by local WorldStatic block)"),
			FVector::Dist(TA->GetActorLocation(), Expected20.LocationCm) < 0.05f);
		TestTrue(TEXT("Client A pitch/yaw/roll come strictly from route (unaffected by local WorldStatic block)"),
			TA->GetActorRotation().Equals(Expected20.Rotation, 0.05f));
		TestTrue(TEXT("Client A and Client B have identical world position at same server time"),
			FVector::Dist(TA->GetActorLocation(), TB->GetActorLocation()) < 0.05f);
		TestTrue(TEXT("Client A and Client B have identical rotation at same server time"),
			TA->GetActorRotation().Equals(TB->GetActorRotation(), 0.05f));

		// 4. Physical, combat & lighting invariants
		TestEqual(TEXT("Truck has 6 separate wheel nodes"), TA->GetWheelCount(), 6);
		TestEqual(TEXT("Truck has 2 real headlights (<= 2)"), TA->GetHeadlightCount(), 2);
		TestEqual(TEXT("Truck has 2 near-only taillights"), TA->GetTaillightCount(), 2);
		TestFalse(TEXT("Truck cannot be damaged"), TA->CanBeDamaged());
		FDamageEvent Dmg;
		TestEqual(TEXT("Truck TakeDamage returns 0"), TA->TakeDamage(80.f, Dmg, nullptr, nullptr), 0.f);
		TestTrue(TEXT("Truck carries RescueDroneTag so enemies ignore it"), TA->Tags.Contains(OutpostEnemyRules::RescueDroneTag));
		TestFalse(TEXT("Enemies ignore truck as combat target"), OutpostEnemyRules::IsStandingCombatTarget(true, TA->Tags));

		TArray<UPrimitiveComponent*> Prims;
		TA->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* P : Prims)
		{
			TestFalse(TEXT("No primitive simulates physics"), P->IsSimulatingPhysics());
		}
		if (TestNotNull(TEXT("ChassisCollider present"), TA->GetChassisCollider()))
		{
			TestEqual(TEXT("Bullets bounce off ChassisCollider"),
				TA->GetChassisCollider()->GetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE), ECR_Block);
		}
		if (TestNotNull(TEXT("CargoBedCollider present"), TA->GetCargoBedCollider()))
		{
			TestEqual(TEXT("Bullets bounce off CargoBedCollider"),
				TA->GetCargoBedCollider()->GetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE), ECR_Block);
			TestEqual(TEXT("Cargo bed supports player step-up"), TA->GetCargoBedCollider()->CanCharacterStepUpOn, TEnumAsByte<ECanBeCharacterBase>(ECB_Yes));
		}

		// Left vs right wheels spin with opposite local pitch signs per kern-einbau.md (spinSign -1 vs +1)
		const FRotator LeftFront = TA->GetWheelRelativeRotation(4);
		const FRotator RightFront = TA->GetWheelRelativeRotation(5);
		TestTrue(TEXT("Left and right front wheels have opposite local pitch signs"),
			LeftFront.Pitch * RightFront.Pitch < 0.f);

		// Headlight shadows & taillights disable cleanly in the distance
		const FOutpostTrafficTruckSample Sample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Snapshot.ActiveTrucks[0], ClientASys->GetCompiledPath(), ClientASys->GetConfig().Schedule, ClientASys->GetConfig().Vehicle, 20.0);
		TA->ApplyTrafficSample(Sample, 0.05f, ClientASys->GetConfig().Schedule, 5000.f, 2);
		TestFalse(TEXT("Headlights disable shadows in the distance"), TA->AreHeadlightShadowsEnabled());
		TestFalse(TEXT("Taillights hide in the distance (near-only)"), TA->AreTaillightsVisible());
		TA->ApplyTrafficSample(Sample, 0.05f, ClientASys->GetConfig().Schedule, 800.f, 2);
		TestTrue(TEXT("Headlights enable shadows when near on High"), TA->AreHeadlightShadowsEnabled());
		TestTrue(TEXT("Taillights visible when near"), TA->AreTaillightsVisible());
	}

	// 5. Late joiner at t = 35.0 s immediately lands at exact same spot as Client A
	ClientASys->SyncClientFromSnapshotForTest(35.0, Snapshot, 2);
	LateJoinSys->SyncClientFromSnapshotForTest(35.0, Snapshot, 2);
	TArray<AOutpostTrafficTruck*> LateTrucks;
	ClientASys->GetActiveTrucks(TrucksA);
	LateJoinSys->GetActiveTrucks(LateTrucks);
	if (TestEqual(TEXT("Late joiner spawns active truck"), LateTrucks.Num(), 1) && TrucksA.Num() == 1)
	{
		TestTrue(TEXT("Late joiner truck matches existing client position exactly"),
			FVector::Dist(TrucksA[0]->GetActorLocation(), LateTrucks[0]->GetActorLocation()) < 0.05f);
	}

	ServerWorldWrap.DestroyTestWorld(true);
	ClientAWrap.DestroyTestWorld(true);
	ClientBWrap.DestroyTestWorld(true);
	LateJoinWrap.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficSafetyCombatAndMissingFilesTest,
	"Outpost.Traffic.ObstacleStopHornReverseGateCombatAndMissingFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficSafetyCombatAndMissingFilesTest::RunTest(const FString&)
{
	// Part A: Player standing ~6 m ahead -> stop, honk once, 0 damage, after 20 s reverse (or wait if behind blocked)
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create obstacle test world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)) { return false; }

		FOutpostTrafficTestFixture Fixture(TEXT("Obstacle"));
		if (!TestTrue(TEXT("Load traffic fixture for obstacle test"), Traffic->LoadTrafficConfig(Fixture.TrafficPath)))
		{
			return false;
		}

		Traffic->StepTrafficForTest(10.0, true, false);
		TArray<AOutpostTrafficTruck*> Trucks;
		Traffic->GetActiveTrucks(Trucks);
		if (!TestEqual(TEXT("Truck active at t=10s"), Trucks.Num(), 1)) { return false; }

		AOutpostTrafficTruck* Truck = Trucks[0];
		const FVector TruckLoc = Truck->GetActorLocation();
		const FVector TruckFwd = Truck->GetActorForwardVector();

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float HalfLen = Traffic->GetConfig().Vehicle.ChassisLengthCm * 0.5f;
		const FVector BlockerPos = TruckLoc + TruckFwd * (HalfLen + 380.f) + FVector(0.f, 0.f, 92.f);
		AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), BlockerPos, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("Spawned blocking player"), Player)) { return false; }
		const float InitialHealth = Player->GetHealth();

		Traffic->StepTrafficForTest(10.5, true, false);
		const FOutpostTrafficPlanSnapshot SnapStop1 = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Truck stops for player ~6 m ahead"),
			SnapStop1.ActiveTrucks.Num() == 1 && SnapStop1.ActiveTrucks[0].bStoppedForObstacle);
		TestEqual(TEXT("Truck honks once on obstacle stop"), SnapStop1.ActiveTrucks[0].HornEventCount, 1);
		TestEqual(TEXT("Subsystem recorded 1 horn cue"), Traffic->GetTotalHornsPlayed(), 1);
		const float StoppedDist = SnapStop1.ActiveTrucks[0].StoppedAtDistanceCm;

		Traffic->StepTrafficForTest(20.5, true, false);
		const FOutpostTrafficPlanSnapshot SnapStop2 = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Truck holds safely while player remains in front"), SnapStop2.ActiveTrucks[0].bStoppedForObstacle);
		TestEqual(TEXT("Truck does not spam horn while waiting"), SnapStop2.ActiveTrucks[0].HornEventCount, 1);
		TestTrue(TEXT("Truck did not move forward into player"),
			FMath::IsNearlyEqual(SnapStop2.ActiveTrucks[0].StoppedAtDistanceCm, StoppedDist, 1.f));
		TestEqual(TEXT("Blocking player took zero damage"), Player->GetHealth(), InitialHealth);

		// Spawn NPC behind the truck at t=31.5 s (> 20 s blocked): behind is ALSO blocked -> keeps waiting safely!
		const FVector RearBlockerPos = TruckLoc - TruckFwd * (HalfLen + 350.f) + FVector(0.f, 0.f, 92.f);
		AOutpostNpc* RearNpc = World->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), RearBlockerPos, FRotator::ZeroRotator, Params);
		TestNotNull(TEXT("Spawned rear blocking NPC"), RearNpc);
		Traffic->StepTrafficForTest(31.5, true, false);
		TestFalse(TEXT("Truck keeps waiting safely instead of reversing into rear NPC"),
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0].bReversingOut);

		// Clear rear NPC -> after >= 20 s blocked with clear rear, truck reverses slowly back along the single lane!
		RearNpc->Destroy();
		Traffic->StepTrafficForTest(32.0, true, false);
		TestTrue(TEXT("Truck begins slow reverse after >= 20 s blocked once rear is clear"),
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0].bReversingOut);
		Traffic->StepTrafficForTest(36.0, true, false);
		const FOutpostTrafficTruckSample RevSample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Traffic->GetCurrentPlanSnapshot().ActiveTrucks[0],
			Traffic->GetCompiledPath(), Traffic->GetConfig().Schedule, Traffic->GetConfig().Vehicle, 36.0);
		TestTrue(TEXT("Reversing truck moves smoothly backwards"), RevSample.PathDistanceCm < StoppedDist - 100.f);

		TestFalse(TEXT("Player riding on cargo bed does not trigger obstacle stop"),
			OutpostTrafficRules::IsActorInObstacleCorridor(
				TruckLoc, Truck->GetActorRotation(),
				TruckLoc + Truck->GetActorRotation().RotateVector(Traffic->GetConfig().Vehicle.CargoBedCenterCm + FVector(0.f, 0.f, 95.f)),
				false, 600.f, 220.f, HalfLen, Traffic->GetConfig().Vehicle));

		WorldWrap.DestroyTestWorld(true);
	}

	// Part B: Gate combat -> no new truck spawns; returning truck stops outside gate combat zone and retreats back up ramp
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create gate combat test world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)) { return false; }

		FOutpostTrafficTestFixture Fixture(TEXT("GateCombat"));
		if (!TestTrue(TEXT("Load traffic fixture for gate combat test"), Traffic->LoadTrafficConfig(Fixture.TrafficPath)))
		{
			return false;
		}

		// No new truck spawns if gate combat is already active
		Traffic->StepTrafficForTest(5.0, true, /*bExplicitGateCombat=*/true);
		TestEqual(TEXT("No new truck spawns during gate combat"), Traffic->GetActiveTruckCount(), 0);

		// Start truck calmly in slot 1 (t = 245 s), let it complete turnaround and return toward North Gate while gate combat erupts
		Traffic->StepTrafficForTest(245.0, true, false);
		TestEqual(TEXT("Truck spawned when gate is calm"), Traffic->GetActiveTruckCount(), 1);

		const float ReturnGateHoldDist = FMath::Max(
			Traffic->GetCompiledPath().ReturnLegStartDistanceCm,
			Traffic->GetCompiledPath().TotalLengthCm - Traffic->GetConfig().Schedule.GateCombatHoldOffsetCm);

		bool bSawAbort = false;
		const double MaxTrip = Traffic->GetCompiledPath().TotalTripDurationSeconds;
		for (double T = 246.0; T <= 240.0 + MaxTrip + 5.0; T += 1.0)
		{
			Traffic->StepTrafficForTest(T, true, /*bExplicitGateCombat=*/true);
			const FOutpostTrafficPlanSnapshot Snap = Traffic->GetCurrentPlanSnapshot();
			if (!Snap.ActiveTrucks.IsEmpty() && Snap.ActiveTrucks[0].bAbortingForGateCombat)
			{
				bSawAbort = true;
				TestTrue(TEXT("Returning truck stopped outside gate combat zone before reaching North Gate"),
					Snap.ActiveTrucks[0].AbortStartDistanceCm <= ReturnGateHoldDist + 650.f);
				break;
			}
		}
		TestTrue(TEXT("Returning truck stops outside gate combat zone and retreats back up ramp"), bSawAbort);

		// Missing config file disables traffic gracefully with warning and 0 crashes
		TestFalse(TEXT("Loading missing traffic file fails gracefully"),
			Traffic->LoadTrafficConfig(FPaths::ProjectContentDir() / TEXT("Data/missing_road_file.json")));
		TestFalse(TEXT("Traffic disabled when data file missing"), Traffic->IsTrafficEnabled());
		TestFalse(TEXT("Missing data warning recorded"), Traffic->GetLastMissingDataWarning().IsEmpty());
		Traffic->StepTrafficForTest(300.0, true, false);
		TestEqual(TEXT("Zero trucks spawned when data file missing"), Traffic->GetActiveTruckCount(), 0);

		// Missing 3D model disables traffic completely (NO placeholder truck!)
		FOutpostTrafficTestFixture MissingModelFix(TEXT("MissingModel"), TEXT("SM_MissingTruckBody"), TEXT("SM_MissingTruckWheel"));
		TestFalse(TEXT("Loading config with missing 3D models disables traffic cleanly"),
			Traffic->LoadTrafficConfig(MissingModelFix.TrafficPath));
		TestFalse(TEXT("Traffic disabled when 3D model is missing"), Traffic->IsTrafficEnabled());
		TestFalse(TEXT("Missing 3D model warning recorded"), Traffic->GetLastMissingDataWarning().IsEmpty());
		Traffic->StepTrafficForTest(305.0, true, false);
		TestEqual(TEXT("Zero trucks (and zero placeholders) spawned when 3D model is missing"), Traffic->GetActiveTruckCount(), 0);

		WorldWrap.DestroyTestWorld(true);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostTrafficSweptVolumeLateralAndNoDisplaceTest,
	"Outpost.Traffic.SweptVolumeLateralOverlapNoDisplaceAndSpawnSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostTrafficSweptVolumeLateralAndNoDisplaceTest::RunTest(const FString&)
{
	FOutpostTrafficTestFixture Fixture(TEXT("SweptSafety"));
	FOutpostTrafficConfig Cfg;
	FString Warn;
	if (!TestTrue(TEXT("Load fixture config for swept-volume unit checks"),
		OutpostTrafficRules::LoadConfigFromFile(Fixture.TrafficPath, Cfg, &Warn)))
	{
		AddError(Warn);
		return false;
	}

	// 1. Pure swept-volume, Z-bound, and lateral overlap rules
	{
		const FVector TruckStart(0.f, 0.f, 500.f);
		const FVector TruckEnd(1200.f, 0.f, 500.f);
		const FRotator TruckRot = FRotator::ZeroRotator;

		// Player directly in swept motion path at road height -> MUST block!
		TestTrue(TEXT("Swept volume catches player standing between start and end poses"),
			OutpostTrafficRules::IsActorInSweptTruckVolume(
				TruckStart, TruckRot, TruckEnd, TruckRot,
				FVector(600.f, 0.f, 592.f), 36.f, 92.f, 40.f, Cfg.Vehicle, true));

		// Player standing UNDER the elevated ramp (feet at 0, head at 184 << ramp Z=500) -> MUST NOT match (lower Z bound)!
		TestFalse(TEXT("Lower Z bound excludes player standing under elevated road"),
			OutpostTrafficRules::IsActorInSweptTruckVolume(
				TruckStart, TruckRot, TruckEnd, TruckRot,
				FVector(600.f, 0.f, 92.f), 36.f, 92.f, 40.f, Cfg.Vehicle, true));

		// Player standing HIGH ABOVE the truck (feet at 1000 >> 500+361) -> MUST NOT match (upper Z bound)!
		TestFalse(TEXT("Upper Z bound excludes player standing high above road"),
			OutpostTrafficRules::IsActorInSweptTruckVolume(
				TruckStart, TruckRot, TruckEnd, TruckRot,
				FVector(600.f, 0.f, 1092.f), 36.f, 92.f, 40.f, Cfg.Vehicle, true));

		// Lateral overlap along mid-chassis flank (Local.X = 0, Local.Y = 175) -> MUST stop truck!
		TestTrue(TEXT("Obstacle corridor detects lateral flank overlap along mid-chassis"),
			OutpostTrafficRules::IsActorInObstacleCorridor(
				TruckStart, TruckRot, FVector(0.f, 175.f, 592.f),
				false, 600.f, 220.f, Cfg.Vehicle.ChassisLengthCm * 0.5f, Cfg.Vehicle, 36.f, 92.f));

		// Player safely off to the side of the road (Local.Y = 340) -> clear!
		TestFalse(TEXT("Player well clear beside road does not trigger lateral stop"),
			OutpostTrafficRules::IsActorInObstacleCorridor(
				TruckStart, TruckRot, FVector(0.f, 340.f, 592.f),
				false, 600.f, 220.f, Cfg.Vehicle.ChassisLengthCm * 0.5f, Cfg.Vehicle, 36.f, 92.f));

		// Player under elevated road does not trigger obstacle corridor either!
		TestFalse(TEXT("Player under elevated road does not trigger obstacle corridor"),
			OutpostTrafficRules::IsActorInObstacleCorridor(
				TruckStart, TruckRot, FVector(0.f, 0.f, 92.f),
				false, 600.f, 220.f, Cfg.Vehicle.ChassisLengthCm * 0.5f, Cfg.Vehicle, 36.f, 92.f));
	}

	// 2. World test: player under elevated ramp is NEVER teleported or displaced while truck drives overhead
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create under-ramp world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)
			|| !TestTrue(TEXT("Load traffic fixture"), Traffic->LoadTrafficConfig(Fixture.TrafficPath)))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		// Sample 3 is on the elevated ramp at [-4000, -15500, 530.3]. Spawn player directly UNDERNEATH at Z = 92.0!
		const FVector UnderRampLoc(-4000.f, -15500.f, 92.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostCharacter* UnderPlayer = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), UnderRampLoc, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("Spawned player under elevated ramp"), UnderPlayer))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		// Drive the truck from Sample 0 across the entire ramp directly over UnderPlayer!
		for (double T = 0.0; T <= 25.0; T += 0.5)
		{
			Traffic->StepTrafficForTest(T, true, false);
		}
		TestTrue(TEXT("Player under elevated road was NEVER teleported or pushed"),
			FVector::Dist(UnderPlayer->GetActorLocation(), UnderRampLoc) < 0.05f);
		TestEqual(TEXT("Truck did not false-stop for player under elevated road"),
			Traffic->GetTotalHornsPlayed(), 0);

		WorldWrap.DestroyTestWorld(true);
	}

	// 3. World test: swept volume holds truck at previous pose on large step & lateral flank stops truck without displacing player
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create swept-stop world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)
			|| !TestTrue(TEXT("Load traffic fixture"), Traffic->LoadTrafficConfig(Fixture.TrafficPath)))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		Traffic->StepTrafficForTest(10.0, true, false);
		TArray<AOutpostTrafficTruck*> Trucks;
		Traffic->GetActiveTrucks(Trucks);
		if (!TestEqual(TEXT("Truck active at t=10s"), Trucks.Num(), 1))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}
		const FOutpostTrafficPlanSnapshot SnapAt10 = Traffic->GetCurrentPlanSnapshot();
		const FOutpostTrafficTruckSample SampleAt10 = OutpostTrafficRules::EvaluateTruckAtServerTime(
			SnapAt10.ActiveTrucks[0], Traffic->GetCompiledPath(), Traffic->GetConfig().Schedule, Traffic->GetConfig().Vehicle, 10.0);

		// Place a player 550 cm ahead along travel direction and jump 3.0 s (~1560 cm!) in one step:
		// Swept volume MUST catch the player and hold the truck at SampleAt10 (NOT jump past or onto the player)!
		const FVector SweptBlockerLoc = SampleAt10.LocationCm + SampleAt10.ForwardDir * 550.f + FVector(0.f, 0.f, 92.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostCharacter* SweptPlayer = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), SweptBlockerLoc, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("Spawned swept blocker player"), SweptPlayer))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		Traffic->StepTrafficForTest(13.0, true, false);
		const FOutpostTrafficPlanSnapshot SnapSweptStop = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Truck stopped by swept-volume check on large tick"),
			SnapSweptStop.ActiveTrucks.Num() == 1 && SnapSweptStop.ActiveTrucks[0].bStoppedForObstacle);
		TestTrue(TEXT("Truck held at previous safe distance before player (never swept through)"),
			FMath::IsNearlyEqual(SnapSweptStop.ActiveTrucks[0].StoppedAtDistanceCm, SampleAt10.PathDistanceCm, 1.f));
		TestTrue(TEXT("Swept blocker player was NEVER pushed or teleported"),
			FVector::Dist(SweptPlayer->GetActorLocation(), SweptBlockerLoc) < 0.05f);

		// Move player to lateral flank right beside the middle of the truck -> truck stays stopped, NEVER reverses into them, NEVER moves them!
		const FVector RightDir = FVector::CrossProduct(FVector::UpVector, SampleAt10.ForwardDir).GetSafeNormal();
		const FVector FlankLoc = SampleAt10.LocationCm + RightDir * 175.f + FVector(0.f, 0.f, 92.f);
		SweptPlayer->SetActorLocation(FlankLoc, false, nullptr, ETeleportType::TeleportPhysics);
		Traffic->StepTrafficForTest(40.0, true, false);
		const FOutpostTrafficPlanSnapshot SnapFlank = Traffic->GetCurrentPlanSnapshot();
		TestTrue(TEXT("Lateral flank overlap keeps truck stopped"),
			SnapFlank.ActiveTrucks.Num() == 1 && SnapFlank.ActiveTrucks[0].bStoppedForObstacle);
		TestFalse(TEXT("Truck does not reverse while player overlaps side flank"),
			SnapFlank.ActiveTrucks[0].bReversingOut);
		TestTrue(TEXT("Player beside flank was NEVER pushed or teleported"),
			FVector::Dist(SweptPlayer->GetActorLocation(), FlankLoc) < 0.05f);

		WorldWrap.DestroyTestWorld(true);
	}

	// 4. World test: spawn volume waits at Sample 0 when occupied, and NEVER spawns mid-route beside players
	{
		FTestWorldWrapper WorldWrap;
		if (!TestTrue(TEXT("Create spawn-safety world"), WorldWrap.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		WorldWrap.BeginPlayInTestWorld();
		UWorld* World = WorldWrap.GetTestWorld();
		UOutpostTrafficSubsystem* Traffic = UOutpostTrafficSubsystem::Find(World);
		if (!TestNotNull(TEXT("TrafficSubsystem"), Traffic)
			|| !TestTrue(TEXT("Load traffic fixture"), Traffic->LoadTrafficConfig(Fixture.TrafficPath)))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		// 4a. Player standing directly in Sample 0 spawn volume at t=0.0 -> truck waits (0 trucks), spawns at Sample 0 once clear!
		const FVector OriginPos = Traffic->GetCompiledPath().Samples[0].PosCm;
		const FVector SpawnBlockerLoc = OriginPos + FVector(0.f, 0.f, 92.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostCharacter* SpawnBlocker = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), SpawnBlockerLoc, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("Spawned Sample 0 blocker"), SpawnBlocker))
		{
			WorldWrap.DestroyTestWorld(true);
			return false;
		}

		Traffic->StepTrafficForTest(0.0, true, false);
		TestEqual(TEXT("Truck waits instead of spawning on top of player at Sample 0"), Traffic->GetActiveTruckCount(), 0);
		TestTrue(TEXT("Player at Sample 0 was NEVER moved"), FVector::Dist(SpawnBlocker->GetActorLocation(), SpawnBlockerLoc) < 0.05f);

		// Clear Sample 0 at t=6.0 -> truck departs cleanly from Sample 0 (Distance == 0 cm, never jumping to t=6s mid-route!)
		SpawnBlocker->Destroy();
		Traffic->StepTrafficForTest(6.0, true, false);
		TestEqual(TEXT("Truck departs cleanly once Sample 0 clears"), Traffic->GetActiveTruckCount(), 1);
		const FOutpostTrafficPlanSnapshot SnapOriginClear = Traffic->GetCurrentPlanSnapshot();
		const FOutpostTrafficTruckSample OriginSample = OutpostTrafficRules::EvaluateTruckAtServerTime(
			SnapOriginClear.ActiveTrucks[0], Traffic->GetCompiledPath(), Traffic->GetConfig().Schedule, Traffic->GetConfig().Vehicle, 6.0);
		TestTrue(TEXT("Delayed departure starts cleanly at Sample 0 (Distance == 0)"),
			FMath::IsNearlyZero(OriginSample.PathDistanceCm, 1.f));

		// 4b. Unlock mid-slot (t=255.0 = 15 s into slot 1) while a player stands beside the mid-route pose -> NEVER pops in mid-route!
		Traffic->StepTrafficForTest(200.0, false, false); // Reset active truck
		FOutpostTrafficTruckState Hypothetical;
		Hypothetical.ScheduledStartTimeSeconds = 240.0;
		const FOutpostTrafficTruckSample MidRoutePose = OutpostTrafficRules::EvaluateTruckAtServerTime(
			Hypothetical, Traffic->GetCompiledPath(), Traffic->GetConfig().Schedule, Traffic->GetConfig().Vehicle, 255.0);
		const FVector BesideMidRoute = MidRoutePose.LocationCm + FVector(450.f, 0.f, 92.f);
		AOutpostCharacter* MidPlayer = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), BesideMidRoute, FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Spawned player beside mid-route pose"), MidPlayer))
		{
			Traffic->StepTrafficForTest(255.0, true, false);
			TestEqual(TEXT("Truck NEVER materializes mid-route beside a player"), Traffic->GetActiveTruckCount(), 0);
			TestTrue(TEXT("Player beside mid-route pose untouched"), FVector::Dist(MidPlayer->GetActorLocation(), BesideMidRoute) < 0.05f);
		}

		WorldWrap.DestroyTestWorld(true);
	}

	// 5. CVar outpost.Traffic.ForceFertig visibility check (present outside Shipping, absent in Shipping)
	IConsoleVariable* ForceFertigVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.Traffic.ForceFertig"));
#if UE_BUILD_SHIPPING
	TestTrue(TEXT("outpost.Traffic.ForceFertig is compiled out in Shipping"), ForceFertigVar == nullptr);
#else
	TestNotNull(TEXT("outpost.Traffic.ForceFertig is available in non-Shipping builds"), ForceFertigVar);
#endif

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
