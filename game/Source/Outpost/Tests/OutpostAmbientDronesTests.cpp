#include "CoreMinimal.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostAmbientDrones.h"
#include "OutpostEnemyRules.h"
#include "OutpostRescue.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAmbientDronesPlanAndLateJoinTest,
	"Outpost.AmbientDrones.PlanDeterminismLateJoinAndHorizon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAmbientDronesPlanAndLateJoinTest::RunTest(const FString&)
{
	using namespace OutpostAmbientDroneRules;

	// 1. Exact UTF-8 seed string & order-independent CRC32 selection (drohnen.md)
	const FString Seed = BuildPlanSeedString(TEXT("clemency_post_relief"), 7, FName(TEXT("post_relief_wall")), 3, TEXT("rumpf"));
	TestEqual(TEXT("Exact UTF-8 slash-delimited seed format"), Seed, FString(TEXT("clemency_post_relief/7/post_relief_wall/3/rumpf")));

	const TArray<FName> UnsortedA = { FName(TEXT("D15_Towline")), FName(TEXT("D03_Lamplighter")), FName(TEXT("D12_Watchbill")), FName(TEXT("D04_PennyPost")) };
	const TArray<FName> UnsortedB = { FName(TEXT("D04_PennyPost")), FName(TEXT("D12_Watchbill")), FName(TEXT("D15_Towline")), FName(TEXT("D03_Lamplighter")) };
	const FName PickA = SelectDeterministicId(TEXT("clemency_post_relief"), 7, FName(TEXT("post_relief_wall")), 3, TEXT("rumpf"), UnsortedA);
	const FName PickB = SelectDeterministicId(TEXT("clemency_post_relief"), 7, FName(TEXT("post_relief_wall")), 3, TEXT("rumpf"), UnsortedB);
	TestEqual(TEXT("CRC32 selection is identical regardless of input list order"), PickA, PickB);
	TestFalse(TEXT("CRC32 selection returns a valid ID"), PickA.IsNone());

	// 2. Horizon giant cadence: CRC32 % 10 == 0 on route "horizont", window 0, 25 s duration, ~1 in 10 days
	int32 QualifyingDays = 0;
	int32 FirstQualifyingDay = -1;
	int32 FirstNonQualifyingDay = -1;
	for (int32 Day = 1; Day <= 100; ++Day)
	{
		if (IsHorizonGiantAllowedForDay(TEXT("clemency_post_relief"), Day))
		{
			++QualifyingDays;
			if (FirstQualifyingDay < 0) { FirstQualifyingDay = Day; }
		}
		else if (FirstNonQualifyingDay < 0)
		{
			FirstNonQualifyingDay = Day;
		}
	}
	TestTrue(TEXT("Horizon giant appears across 100 game days near 1-in-10 rate"), QualifyingDays >= 3 && QualifyingDays <= 22);
	TestTrue(TEXT("Found both qualifying and non-qualifying horizon days"), FirstQualifyingDay > 0 && FirstNonQualifyingDay > 0);

	const FOutpostAmbientRouteDef* HorizonRoute = FindRouteDef(FName(TEXT("horizont")));
	TestNotNull(TEXT("Horizon route exists"), HorizonRoute);
	if (HorizonRoute)
	{
		TArray<FOutpostAmbientDroneFlightState> HorizonFlights;
		BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), FirstQualifyingDay, *HorizonRoute, 0, 30.0, 2, HorizonFlights);
		TestEqual(TEXT("Qualifying day window 0 spawns exactly 1 horizon giant"), HorizonFlights.Num(), 1);
		if (HorizonFlights.Num() == 1)
		{
			TestEqual(TEXT("Horizon giant lasts 25 seconds"), HorizonFlights[0].DurationSeconds, 25.0f);
			TestTrue(TEXT("Horizon giant is far silhouette only"), HorizonFlights[0].bIsFar && HorizonFlights[0].bIsHorizonGiant);
		}

		TArray<FOutpostAmbientDroneFlightState> Window1Flights;
		BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), FirstQualifyingDay, *HorizonRoute, 1, 270.0, 2, Window1Flights);
		TestEqual(TEXT("Horizon giant never spawns in window > 0 (max once per day)"), Window1Flights.Num(), 0);

		TArray<FOutpostAmbientDroneFlightState> NonQualFlights;
		BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), FirstNonQualifyingDay, *HorizonRoute, 0, 30.0, 2, NonQualFlights);
		TestEqual(TEXT("Non-qualifying day spawns 0 horizon giants"), NonQualFlights.Num(), 0);
	}

	// 3. Late join parity + outbound loaded / return empty cargo on Gratitude Road crane route
	const FOutpostAmbientRouteDef* CraneRoute = FindRouteDef(FName(TEXT("gratitude_road_crane")));
	TestNotNull(TEXT("Gratitude Road crane route exists"), CraneRoute);
	if (CraneRoute)
	{
		TArray<FOutpostAmbientDroneFlightState> ClientAPlan;
		TArray<FOutpostAmbientDroneFlightState> ClientBLateJoinPlan;
		BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), 4, *CraneRoute, 1, 300.0, 2, ClientAPlan);
		BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), 4, *CraneRoute, 1, 300.0, 2, ClientBLateJoinPlan);

		TestEqual(TEXT("Crane route spawns two-drone pair in settled stage 2"), ClientAPlan.Num(), 2);
		TestEqual(TEXT("Late joiner receives identical flight count"), ClientBLateJoinPlan.Num(), ClientAPlan.Num());

		if (ClientAPlan.Num() == 2)
		{
			TestEqual(TEXT("Same hull ID across clients"), ClientAPlan[0].HullId, ClientBLateJoinPlan[0].HullId);
			TestEqual(TEXT("Same cargo ID across clients"), ClientAPlan[0].CargoId, ClientBLateJoinPlan[0].CargoId);
			TestEqual(TEXT("Same paint ID across clients"), ClientAPlan[0].PaintId, ClientBLateJoinPlan[0].PaintId);
			TestTrue(TEXT("Pair has distinct lateral & time stagger"),
				!FMath::IsNearlyEqual(ClientAPlan[0].LateralOffsetCm, ClientAPlan[1].LateralOffsetCm)
				&& !FMath::IsNearlyEqual(ClientAPlan[0].TimeOffsetSeconds, ClientAPlan[1].TimeOffsetSeconds));

			// Outbound at t = 337.5 s (25% progress) -> loaded with cargo
			const FOutpostAmbientFlightSample SampleAOutbound = EvaluateFlightTransform(ClientAPlan[0], 337.5);
			const FOutpostAmbientFlightSample SampleBOutbound = EvaluateFlightTransform(ClientBLateJoinPlan[0], 337.5);
			TestTrue(TEXT("Outbound sample visible"), SampleAOutbound.bVisible && SampleBOutbound.bVisible);
			TestTrue(TEXT("Outbound flight carries visible cargo"), SampleAOutbound.bShowingCargo);
			TestTrue(TEXT("Late joiner matches exact position (< 0.01 cm)"),
				FVector::Dist(SampleAOutbound.Location, SampleBOutbound.Location) < 0.01);
			TestTrue(TEXT("Flight stays well above minimum cruise clearance (no dive)"),
				SampleAOutbound.Location.Z >= MinFlightClearanceZCm);

			// Return trip at t = 412.5 s (75% progress) -> empty harness!
			const FOutpostAmbientFlightSample SampleReturn = EvaluateFlightTransform(ClientAPlan[0], 412.5);
			TestTrue(TEXT("Return sample visible"), SampleReturn.bVisible);
			TestFalse(TEXT("Return leg flies empty without cargo"), SampleReturn.bShowingCargo);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAmbientDronesBudgetsAndVisualIsolationTest,
	"Outpost.AmbientDrones.BudgetsSuppressionAndVisualIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAmbientDronesBudgetsAndVisualIsolationTest::RunTest(const FString&)
{
	using namespace OutpostAmbientDroneRules;

	// 1. Visibility budgets (drohnen.md "Freie Sicht")
	const FOutpostAmbientTrafficBudget Locked = EvaluateTrafficBudget(0, false, false, false, 2);
	TestEqual(TEXT("Stage 0 (Ruine) allows 0 near"), Locked.MaxNear, 0);
	TestEqual(TEXT("Stage 0 (Ruine) allows 0 far"), Locked.MaxFar, 0);

	const FOutpostAmbientTrafficBudget FirstUnlock = EvaluateTrafficBudget(1, false, false, false, 2);
	TestEqual(TEXT("Stage 1 first flights stay single near"), FirstUnlock.MaxNear, 1);
	TestEqual(TEXT("Stage 1 first flights allow 2 far"), FirstUnlock.MaxFar, 2);

	const FOutpostAmbientTrafficBudget CalmSettled = EvaluateTrafficBudget(2, false, false, false, 2);
	TestEqual(TEXT("Calm settled area allows 3 near"), CalmSettled.MaxNear, 3);
	TestTrue(TEXT("Calm settled area allows 6..10 far"), CalmSettled.MaxFar >= 6 && CalmSettled.MaxFar <= 10);

	const FOutpostAmbientTrafficBudget NormalCombat = EvaluateTrafficBudget(2, false, false, true, 2);
	TestEqual(TEXT("Normal combat caps near to 1"), NormalCombat.MaxNear, 1);
	TestEqual(TEXT("Normal combat caps far to 1"), NormalCombat.MaxFar, 1);
	TestFalse(TEXT("Normal combat suppresses horizon giant"), NormalCombat.bAllowHorizonGiant);

	const FOutpostAmbientTrafficBudget InNest = EvaluateTrafficBudget(2, false, true, false, 2);
	TestEqual(TEXT("Nest strictly forbids near traffic"), InNest.MaxNear, 0);
	TestEqual(TEXT("Nest strictly forbids far traffic"), InNest.MaxFar, 0);

	const FOutpostAmbientTrafficBudget Suppressed = EvaluateTrafficBudget(2, true, false, false, 2);
	TestEqual(TEXT("Wave/Boss/Roof suppression forbids near traffic"), Suppressed.MaxNear, 0);
	TestEqual(TEXT("Wave/Boss/Roof suppression forbids far traffic"), Suppressed.MaxFar, 0);

	// 2. Live world test: zero collision, enemy ignore tags, 2 steady amber lights, no serum/rescue bleed, clean suppression & day rollover
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostAmbientDroneSubsystem* Ambient = UOutpostAmbientDroneSubsystem::Find(World);
	if (!TestNotNull(TEXT("Ambient drone subsystem created"), Ambient))
	{
		return false;
	}

	// Step at t = 135 s (Post Relief wall at +0s, Crane at +60s, Ridge at +120s -> all 3 routes active!)
	Ambient->StepTrafficForTest(135.0, 2, 2, false, false, false, 2);
	TArray<AOutpostAmbientDroneVisual*> Visuals;
	Ambient->GetActiveVisualDrones(Visuals);
	TestTrue(TEXT("Settled stage 2 spawns active ambient visual drones"), Visuals.Num() >= 3);
	TestTrue(TEXT("Relay actor spawned with replicated plan"), AOutpostAmbientDroneRelay::Find(World) != nullptr);

	for (AOutpostAmbientDroneVisual* Drone : Visuals)
	{
		TestFalse(TEXT("Ambient visual drone has actor collision disabled"), Drone->GetActorEnableCollision());
		TestFalse(TEXT("Ambient visual drone cannot be damaged"), Drone->CanBeDamaged());
		TestTrue(TEXT("Ambient visual drone carries RescueDroneTag so enemies/bosses ignore it"),
			Drone->Tags.Contains(OutpostEnemyRules::RescueDroneTag));
		TestFalse(TEXT("Enemies ignore ambient drone as combat target"),
			OutpostEnemyRules::IsStandingCombatTarget(true, Drone->Tags));
		TestNull(TEXT("Ambient drone is strictly separate from AOutpostRescueDrone (no serum flow)"),
			Cast<AOutpostRescueDrone>(Drone));
		TestEqual(TEXT("Ambient drone has exactly 2 steady amber lights"), Drone->GetAmberLightCount(), 2);

		TArray<UPrimitiveComponent*> Prims;
		Drone->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* P : Prims)
		{
			TestEqual(TEXT("Every primitive component has NoCollision"), P->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		}
		TArray<UPointLightComponent*> Lights;
		Drone->GetComponents<UPointLightComponent>(Lights);
		for (UPointLightComponent* L : Lights)
		{
			TestFalse(TEXT("Ambient amber light casts no shadows"), L->CastShadows != 0);
			const FLinearColor LinearColor = L->GetLightColor();
			TestTrue(TEXT("Light color is amber (never red)"), LinearColor.R > 0.70f && LinearColor.G > 0.45f && LinearColor.B < 0.35f);
		}
	}

	// Day rollover at t = 140 s (day 2 -> day 3): active day-2 flights finish cleanly without popping out!
	const int32 PlanVersionBeforeDayChange = Ambient->GetCurrentPlanSnapshot().PlanVersion;
	Ambient->StepTrafficForTest(140.0, 3, 2, false, false, false, 2);
	TestTrue(TEXT("Day change increments plan version"), Ambient->GetCurrentPlanSnapshot().PlanVersion > PlanVersionBeforeDayChange);
	TestTrue(TEXT("Active flights from previous day continue cleanly instead of vanishing mid-air"), Ambient->GetActiveVisualDroneCount() >= 3);

	// Normal combat immediately caps to <= 2 total (1 near + 1 far)
	Ambient->StepTrafficForTest(142.0, 3, 2, false, false, true, 2);
	TestTrue(TEXT("Normal combat caps visible ambient drones to <= 2 (1 near + 1 far)"), Ambient->GetActiveVisualDroneCount() <= 2);

	// Entering Nest suppresses all ambient drones to 0
	Ambient->StepTrafficForTest(144.0, 3, 2, false, true, false, 2);
	TestEqual(TEXT("Nest suppresses all ambient drones to 0"), Ambient->GetActiveVisualDroneCount(), 0);

	// Global suppression (wave / boss / roof ending) clears active plan & visuals to 0
	Ambient->StepTrafficForTest(146.0, 3, 2, true, false, false, 2);
	TestEqual(TEXT("Global suppression clears visuals to 0"), Ambient->GetActiveVisualDroneCount(), 0);
	TestEqual(TEXT("Global suppression clears active plan flights to 0"), Ambient->GetCurrentPlanSnapshot().ActiveFlights.Num(), 0);

	WorldWrapper.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAmbientDronesSkyCatalogTest,
	"Outpost.AmbientDrones.SkyCatalogHimmelJsonTowlineAndOffsets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAmbientDronesSkyCatalogTest::RunTest(const FString&)
{
	using namespace OutpostAmbientDroneRules;

	// 1. Parse real Content/Data/himmel.json (jam/drohnen fefda57)
	FOutpostSkyCatalog Catalog;
	FString Err;
	const FString HimmelPath = FPaths::ProjectContentDir() / TEXT("Data/himmel.json");
	if (!TestTrue(FString::Printf(TEXT("himmel.json parsed cleanly (%s)"), *Err), ParseSkyCatalogFile(HimmelPath, Catalog, &Err)))
	{
		return false;
	}
	TestEqual(TEXT("himmel.json material is M_DCH_Sky"), Catalog.MaterialName, FString(TEXT("M_DCH_Sky")));
	TestEqual(TEXT("himmel.json color attribute is SkyColor"), Catalog.ColorAttribute, FString(TEXT("SkyColor")));
	TestFalse(TEXT("himmel.json casts zero shadows"), Catalog.bCastShadows);
	TestEqual(TEXT("himmel.json has all 11 far sky forms"), Catalog.Meshes.Num(), 11);

	// 2. Every single ID from all three fleet lists (including D15_Towline and D23_Loom) resolves cleanly by (Id, Cargo)
	const FName StandardIds[] = {
		FName(TEXT("D03_Lamplighter")),
		FName(TEXT("D04_PennyPost")),
		FName(TEXT("D09_Longhand")),
		FName(TEXT("D10_Skim")),
		FName(TEXT("D12_Watchbill")),
		FName(TEXT("D23_Loom")),
		FName(TEXT("H01_Portal18m")),
		FName(TEXT("H02_Wing32m")),
	};
	for (FName Id : StandardIds)
	{
		const FOutpostSkyMeshEntry* Entry = FindSkyMeshEntry(Catalog, Id, NAME_None, true);
		TestNotNull(*FString::Printf(TEXT("Sky entry exists for %s"), *Id.ToString()), Entry);
		if (Entry)
		{
			TestEqual(*FString::Printf(TEXT("%s has 2 lights_cm"), *Id.ToString()), Entry->LightsCm.Num(), 2);
		}
	}

	// 3. D15_Towline composite key (Id, Cargo): outbound = cargo_ore_pod (SM_TW_Sky), return = empty (SM_TW_Sky_Empty)
	const FOutpostSkyMeshEntry* TowlineLoaded = FindSkyMeshEntry(Catalog, FName(TEXT("D15_Towline")), FName(TEXT("cargo_ore_pod")), true);
	const FOutpostSkyMeshEntry* TowlineEmpty = FindSkyMeshEntry(Catalog, FName(TEXT("D15_Towline")), FName(TEXT("cargo_ore_pod")), false);
	if (TestNotNull(TEXT("D15_Towline loaded entry found"), TowlineLoaded)
		&& TestNotNull(TEXT("D15_Towline empty entry found"), TowlineEmpty))
	{
		TestEqual(TEXT("Towline outbound mesh is Towline/SM_TW_Sky.fbx"), TowlineLoaded->RelativeMeshPath, FString(TEXT("Towline/SM_TW_Sky.fbx")));
		TestEqual(TEXT("Towline return mesh is Towline/SM_TW_Sky_Empty.fbx"), TowlineEmpty->RelativeMeshPath, FString(TEXT("Towline/SM_TW_Sky_Empty.fbx")));
		TestTrue(TEXT("Towline offset_cm matches (-10.25, 0, -193.75)"),
			TowlineLoaded->OffsetCm.Equals(FVector(-10.25f, 0.f, -193.75f), 0.01f));
		// Lights must include offset_cm when attached to the flight-path root!
		const FVector Light0 = ComputeSkyLightActorRelativePos(*TowlineLoaded, 0);
		const FVector Light1 = ComputeSkyLightActorRelativePos(*TowlineLoaded, 1);
		TestTrue(TEXT("Towline Light 0 == lights_cm[0] + offset_cm"), Light0.Equals(FVector(154.75f, -12.f, 59.25f), 0.01f));
		TestTrue(TEXT("Towline Light 1 == lights_cm[1] + offset_cm"), Light1.Equals(FVector(154.75f, 12.f, 59.25f), 0.01f));
	}

	// 4. Horizon giants carry built-in cargo & exact offset_cm + lights_cm
	if (const FOutpostSkyMeshEntry* H01 = FindSkyMeshEntry(Catalog, FName(TEXT("H01_Portal18m")), NAME_None, true))
	{
		TestEqual(TEXT("H01 built-in cargo is bridge"), H01->Cargo, FName(TEXT("bridge")));
		TestTrue(TEXT("H01 Light 0 includes offset_cm (0, -856, -79)"),
			ComputeSkyLightActorRelativePos(*H01, 0).Equals(FVector(0.f, -856.f, -79.f), 0.01f));
	}
	if (const FOutpostSkyMeshEntry* H02 = FindSkyMeshEntry(Catalog, FName(TEXT("H02_Wing32m")), NAME_None, true))
	{
		TestEqual(TEXT("H02 built-in cargo is containers"), H02->Cargo, FName(TEXT("containers")));
		TestTrue(TEXT("H02 Light 0 includes offset_cm (-272.25, -1450, 169)"),
			ComputeSkyLightActorRelativePos(*H02, 0).Equals(FVector(-272.25f, -1450.f, 169.f), 0.01f));
	}

	// 5. Scheduled D15_Towline flights ALWAYS pick cargo_ore_pod deterministically across clients (no cargo_crate/cargo_pipes yet)
	const FOutpostAmbientRouteDef* CraneRoute = FindRouteDef(FName(TEXT("gratitude_road_crane")));
	if (TestNotNull(TEXT("Crane route exists"), CraneRoute))
	{
		int32 TowlineHits = 0;
		for (int32 Day = 1; Day <= 30; ++Day)
		{
			TArray<FOutpostAmbientDroneFlightState> FlightsA, FlightsB;
			BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), Day, *CraneRoute, 0, 60.0, 2, FlightsA);
			BuildScheduledFlightsForWindow(TEXT("clemency_post_relief"), Day, *CraneRoute, 0, 60.0, 2, FlightsB);
			for (int32 i = 0; i < FlightsA.Num(); ++i)
			{
				if (FlightsA[i].HullId == FName(TEXT("D15_Towline")))
				{
					++TowlineHits;
					TestEqual(TEXT("Towline always selects cargo_ore_pod"), FlightsA[i].CargoId, FName(TEXT("cargo_ore_pod")));
					TestEqual(TEXT("Towline cargo identical across clients"), FlightsA[i].CargoId, FlightsB[i].CargoId);
				}
			}
		}
		TestTrue(TEXT("Observed D15_Towline flights across 30 days"), TowlineHits > 0);
	}

	// 6. Missing himmel.json returns false cleanly so placeholders remain active without error
	FOutpostSkyCatalog MissingCatalog;
	TestFalse(TEXT("Missing himmel.json fails gracefully"), ParseSkyCatalogFile(FPaths::ProjectContentDir() / TEXT("Data/does_not_exist_himmel.json"), MissingCatalog));
	TestFalse(TEXT("Missing catalog keeps bLoaded == false"), MissingCatalog.bLoaded);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
