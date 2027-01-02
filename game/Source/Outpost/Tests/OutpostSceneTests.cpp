#if WITH_DEV_AUTOMATION_TESTS

#include "Components/LocalLightComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostBoss.h"
#include "OutpostGraybox.h"
#include "OutpostQuest.h"
#include "OutpostScene.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

namespace
{
	int32 CountRawJsonInstances(const FString& FilePath)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FilePath))
		{
			return -1;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return -1;
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		return (Root->TryGetArrayField(TEXT("instances"), Arr) && Arr) ? Arr->Num() : -1;
	}

	FString MakePlacementSignature(const FOutpostSceneInstance& Inst)
	{
		return FString::Printf(TEXT("%s|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f"),
			*Inst.Mesh.ToString(),
			Inst.PosCm.X, Inst.PosCm.Y, Inst.PosCm.Z,
			Inst.Rotation.Pitch, Inst.Rotation.Yaw, Inst.Rotation.Roll);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneCountsAndModelsTest,
	"Outpost.Scene.CountsAndModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSceneCountsAndModelsTest::RunTest(const FString&)
{
	const FString WorldDir = FPaths::ProjectContentDir() / TEXT("Data/World");
	const FString PlantsDir = FPaths::ProjectContentDir() / TEXT("Data/Plants");

	// Load full plant catalog (38 base + 102 variants = 140 species).
	FOutpostPlantCatalog PlantCatalog;
	FString PlantErr;
	if (!TestTrue(FString::Printf(TEXT("Plant catalog loaded (%s)"), *PlantErr),
		OutpostSceneRules::ParsePlantCatalog(PlantsDir / TEXT("plants.json"), PlantsDir / TEXT("variants.json"), PlantCatalog, &PlantErr)))
	{
		return false;
	}
	TestEqual(TEXT("Plant catalog contains 140 species (38 base + 102 variants)"), PlantCatalog.Species.Num(), 140);

	// Load authoritative world mesh catalog (160 meshes, 331 collision hulls) and plant/A1 collision metadata (74 entries).
	TMap<FName, int32> WorldMeshCollisions;
	TestTrue(TEXT("World meshes.json catalog loaded"),
		OutpostSceneRules::ParseCollisionCounts(WorldDir / TEXT("meshes.json"), WorldMeshCollisions));
	TestEqual(TEXT("World catalog contains 160 game meshes"), WorldMeshCollisions.Num(), 160);
	int32 TotalWorldHulls = 0;
	for (const TPair<FName, int32>& Pair : WorldMeshCollisions)
	{
		TotalWorldHulls += Pair.Value;
	}
	TestEqual(TEXT("World catalog sums to 331 expected collision hulls"), TotalWorldHulls, 331);

	TMap<FName, int32> PlantMeshCollisions;
	TestTrue(TEXT("Plant/A1 models.json metadata loaded"),
		OutpostSceneRules::ParseCollisionCounts(PlantsDir / TEXT("models.json"), PlantMeshCollisions));
	TestTrue(TEXT("A1 trunk carries 7 UCX hulls"), PlantMeshCollisions.FindRef(TEXT("SM_A1_Stamm")) == 7);
	TestTrue(TEXT("A1 canopy carries 1 UCX hull"), PlantMeshCollisions.FindRef(TEXT("SM_A1_Teller")) == 1);
	TestTrue(TEXT("A1 branch carries 3 UCX hulls"), PlantMeshCollisions.FindRef(TEXT("SM_A1_Ast")) == 3);
	TestTrue(TEXT("Tree root SM_P_Stelze carries 3 UCX hulls"), PlantMeshCollisions.FindRef(TEXT("SM_P_Stelze")) == 3);

	// Verify every world scene list matches the raw JSON instance count and references real meshes in the catalogs.
	struct FSceneExpectation
	{
		const TCHAR* RelPath;
		bool bFbxCollision;
		int32 MinExpected;
	};
	const FSceneExpectation Scenes[] = {
		{ TEXT("landing/szene.json"), false, 1000 },
		{ TEXT("bastion/szene.json"), false, 1000 },
		{ TEXT("descent/szene.json"), false, 500 },
		{ TEXT("zustaende/ruine.json"), true, 500 },
		{ TEXT("zustaende/vorposten.json"), true, 200 },
		{ TEXT("zustaende/fertig.json"), true, 400 },
		{ TEXT("brut/hoehle.json"), true, 300 },
		{ TEXT("raeumer/raeumer.json"), true, 50 },
	};

	FOutpostSceneFile LandingFile;
	FOutpostSceneFile BastionFile;

	for (const FSceneExpectation& Spec : Scenes)
	{
		const FString FullPath = WorldDir / Spec.RelPath;
		const int32 RawCount = CountRawJsonInstances(FullPath);
		TestTrue(FString::Printf(TEXT("%s raw instance count readable (%d)"), Spec.RelPath, RawCount), RawCount >= Spec.MinExpected);

		FOutpostSceneFile Parsed;
		FString Err;
		TestTrue(FString::Printf(TEXT("%s parsed cleanly (%s)"), Spec.RelPath, *Err),
			OutpostSceneRules::ParseSceneFile(FullPath, Spec.bFbxCollision, Parsed, &Err));
		TestEqual(FString::Printf(TEXT("%s parsed count matches JSON file"), Spec.RelPath), Parsed.Instances.Num(), RawCount);

		int32 MissingModelEntries = 0;
		for (const FOutpostSceneInstance& Inst : Parsed.Instances)
		{
			if (Inst.Mesh.IsNone())
			{
				MissingModelEntries++;
				continue;
			}
			if (const FOutpostPlantSpeciesDef* Species = PlantCatalog.Species.Find(Inst.Mesh))
			{
				if (Species->Parts.IsEmpty())
				{
					MissingModelEntries++;
					continue;
				}
				for (const FOutpostPlantPartDef& Part : Species->Parts)
				{
					if (!PlantMeshCollisions.Contains(Part.Mesh))
					{
						MissingModelEntries++;
						break;
					}
				}
			}
			else if (!WorldMeshCollisions.Contains(Inst.Mesh) && !PlantMeshCollisions.Contains(Inst.Mesh))
			{
				MissingModelEntries++;
			}
		}
		TestEqual(FString::Printf(TEXT("%s has zero entries without real catalog model"), Spec.RelPath), MissingModelEntries, 0);

		if (FCString::Strcmp(Spec.RelPath, TEXT("landing/szene.json")) == 0)
		{
			LandingFile = MoveTemp(Parsed);
		}
		else if (FCString::Strcmp(Spec.RelPath, TEXT("bastion/szene.json")) == 0)
		{
			BastionFile = MoveTemp(Parsed);
		}
	}

	// Verify A1.json and kern.json counts match their source files.
	TArray<FOutpostSceneInstance> A1Parts;
	TestTrue(TEXT("A1/A1.json parsed"), OutpostSceneRules::ParseA1File(PlantsDir / TEXT("A1/A1.json"), A1Parts));
	TestEqual(TEXT("A1/A1.json has 8 parts"), A1Parts.Num(), 8);

	FOutpostSceneFile KernFile;
	const int32 RawKernCount = CountRawJsonInstances(PlantsDir / TEXT("kern.json"));
	TestTrue(TEXT("kern.json parsed"), OutpostSceneRules::ParseSceneFile(PlantsDir / TEXT("kern.json"), false, KernFile));
	TestEqual(TEXT("kern.json parsed count matches file"), KernFile.Instances.Num(), RawKernCount);

	// Mandatory check: zero duplicate placements between landing/szene.json and bastion/szene.json.
	TSet<FString> LandingSignatures;
	LandingSignatures.Reserve(LandingFile.Instances.Num());
	for (const FOutpostSceneInstance& Inst : LandingFile.Instances)
	{
		LandingSignatures.Add(MakePlacementSignature(Inst));
	}
	int32 DuplicateCount = 0;
	for (const FOutpostSceneInstance& Inst : BastionFile.Instances)
	{
		if (LandingSignatures.Contains(MakePlacementSignature(Inst)))
		{
			DuplicateCount++;
		}
	}
	TestEqual(TEXT("Zero duplicate placements between landing and bastion"), DuplicateCount, 0);

	// Landing replaceCollision must contain aussen_kapsel and a1Fixed must reference SM_A1_Grube.
	TestTrue(TEXT("landing replaceCollision contains aussen_kapsel"), LandingFile.ReplaceCollisionZones.Contains(TEXT("aussen_kapsel")));
	TestTrue(TEXT("landing a1Fixed valid and names SM_A1_Grube"),
		LandingFile.A1Fixed.bValid && LandingFile.A1Fixed.Mesh == TEXT("SM_A1_Grube"));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneRulesAndFallbackTest,
	"Outpost.Scene.RulesLodDoorsAndFallback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSceneRulesAndFallbackTest::RunTest(const FString&)
{
	// LOD rules: count exceeded lodDistanceCm thresholds, respect minLOD, clamp to max available LOD.
	const TArray<float> Dists = { 1500.f, 4000.f };
	TestEqual(TEXT("0 cm with minLOD=0 -> LOD0"), OutpostSceneRules::ComputeEffectiveLod(0.f, Dists, 0, 2), 0);
	TestEqual(TEXT("0 cm with minLOD=1 skips LOD0 -> LOD1"), OutpostSceneRules::ComputeEffectiveLod(0.f, Dists, 1, 2), 1);
	TestEqual(TEXT("2000 cm with minLOD=0 -> LOD1"), OutpostSceneRules::ComputeEffectiveLod(2000.f, Dists, 0, 2), 1);
	TestEqual(TEXT("6000 cm with minLOD=0 -> LOD2"), OutpostSceneRules::ComputeEffectiveLod(6000.f, Dists, 0, 2), 2);
	TestEqual(TEXT("99999 cm clamped to max LOD 2"), OutpostSceneRules::ComputeEffectiveLod(99999.f, Dists, 0, 2), 2);

	// Courtyard SM_Hoch_Tuer and cave SM_Brut_Ei mapping to their graybox gates.
	TestEqual(TEXT("East door maps to sperre_osttor"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(2235.f, 0.f, 0.f)), FName(TEXT("sperre_osttor")));
	TestEqual(TEXT("South door maps to sperre_suedtor"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(0.f, 2235.f, 0.f)), FName(TEXT("sperre_suedtor")));
	TestEqual(TEXT("Roof door maps to sperre_dach"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(1580.384f, 1580.384f, 600.f)), FName(TEXT("sperre_dach")));
	TestEqual(TEXT("Cave SM_Brut_Ei maps to nest_letzte_eier"),
		OutpostSceneRules::ResolveSceneDoorGateId(TEXT("SM_Brut_Ei"), TEXT("nest6_hoehle"), FVector(210.f, 1800.f, -2600.f), false, false),
		FName(TEXT("nest_letzte_eier")));

	// Pit cutout geometry around A1Fixed [-6388, -12320, 276.078], cutRadiusCm=220 on tilted aussen_zufahrt floor.
	FOutpostGrayboxBox AccessFloor;
	AccessFloor.Zone = TEXT("aussen_zufahrt");
	AccessFloor.Kind = TEXT("floor");
	AccessFloor.Center = FVector(-5800.f, -13901.95f, 375.08f);
	AccessFloor.Size = FVector(10231.32f, 3200.f, 50.f);
	AccessFloor.Yaw = -90.f;
	AccessFloor.Pitch = 4.4846f;
	TArray<FOutpostGrayboxBox> CutPieces;
	TestTrue(TEXT("A1Fixed pit carves 4 seamless floor strips from aussen_zufahrt"),
		OutpostSceneRules::SplitBoxAroundCutout(AccessFloor, FVector(-6388.f, -12320.f, 276.078f), 220.f, CutPieces));
	TestEqual(TEXT("Pit cutout produces 4 surrounding pieces"), CutPieces.Num(), 4);
	// Verify the pit center itself lies outside every generated strip.
	for (const FOutpostGrayboxBox& Piece : CutPieces)
	{
		const FTransform PieceT(FRotator(Piece.Pitch, Piece.Yaw, 0.f), Piece.Center);
		const FVector LocalPit = PieceT.InverseTransformPosition(FVector(-6388.f, -12320.f, 276.078f));
		const bool bInsidePiece = FMath::Abs(LocalPit.X) < Piece.Size.X * 0.5f - 1.f
			&& FMath::Abs(LocalPit.Y) < Piece.Size.Y * 0.5f - 1.f;
		TestFalse(TEXT("Pit center is clear of carved floor strip"), bInsidePiece);
	}

	// kern.json must default to off until distant foliage LOD merging is active.
	IConsoleVariable* KernCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.LoadKernPlants"));
	TestTrue(TEXT("outpost.LoadKernPlants defaults to 0"), KernCVar && KernCVar->GetInt() == 0);

	// Deterministic ring & spindle angles from shared server time.
	TestTrue(TEXT("Inner ring at 45s (-4 deg/s) -> -180 deg"),
		FMath::IsNearlyEqual(OutpostSceneRules::ComputeOrbitAngleDegrees(45.0, -4.f), -180.f, 0.01f));
	TestTrue(TEXT("Outer ring at 70s (+2.5714285 deg/s) -> +180 deg"),
		FMath::IsNearlyEqual(OutpostSceneRules::ComputeOrbitAngleDegrees(70.0, 2.57142857f), 180.f, 0.01f));
	TestTrue(TEXT("Spindle at 180s (-0.5 deg/s) -> -90 deg"),
		FMath::IsNearlyEqual(OutpostSceneRules::ComputeOrbitAngleDegrees(180.0, -0.5f), -90.f, 0.01f));

	// Courtyard state parsing.
	EOutpostCourtyardState ParsedState = EOutpostCourtyardState::Ruine;
	TestTrue(TEXT("parse vorposten"), OutpostSceneRules::ParseCourtyardState(TEXT("vorposten"), ParsedState) && ParsedState == EOutpostCourtyardState::Vorposten);
	TestTrue(TEXT("parse fertig"), OutpostSceneRules::ParseCourtyardState(TEXT("fertig"), ParsedState) && ParsedState == EOutpostCourtyardState::Fertig);
	TestTrue(TEXT("parse ruine"), OutpostSceneRules::ParseCourtyardState(TEXT("ruine"), ParsedState) && ParsedState == EOutpostCourtyardState::Ruine);

	// Fallback & courtyard state switch in a real test world (keeps graybox visible if meshes are not yet imported).
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneFallbackTestWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create scene test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* ArenaRoot = TestWorld->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	USceneComponent* Root = NewObject<USceneComponent>(ArenaRoot, TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	ArenaRoot->SetRootComponent(Root);
	Root->RegisterComponent();

	TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>> ZoneMeshes;
	int32 BuiltCount = 0;
	TestTrue(TEXT("Graybox built with zone index"), OutpostGraybox::BuildStaticArena(ArenaRoot, Root, BuiltCount, &ZoneMeshes));

	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("OutpostScene spawned"), Scene))
	{
		Scene->InitializeScene(&ZoneMeshes, EOutpostCourtyardState::Ruine);
		TestEqual(TEXT("Initial courtyard state is Ruine"), static_cast<uint8>(Scene->GetCourtyardState()), static_cast<uint8>(EOutpostCourtyardState::Ruine));

		// Switch courtyard state through Vorposten -> Fertig cleanly without crashes.
		Scene->SetCourtyardState(EOutpostCourtyardState::Vorposten);
		TestEqual(TEXT("Switched courtyard state to Vorposten"), static_cast<uint8>(Scene->GetCourtyardState()), static_cast<uint8>(EOutpostCourtyardState::Vorposten));
		Scene->SetCourtyardState(EOutpostCourtyardState::Fertig);
		TestEqual(TEXT("Switched courtyard state to Fertig"), static_cast<uint8>(Scene->GetCourtyardState()), static_cast<uint8>(EOutpostCourtyardState::Fertig));

		// Pit cutout must produce 4 carved floor strips around SM_A1_Grube.
		TestEqual(TEXT("Scene carved 4 floor strips around A1 pit"), Scene->GetPitCutoutPieceCount(), 4);

		// When no imported meshes are present yet, graybox fallback blocks must remain visible.
		if (Scene->GetLoadedMeshCount() == 0)
		{
			const TArray<TObjectPtr<UStaticMeshComponent>>* DeckBoxes = ZoneMeshes.Find(TEXT("aussen_deck"));
			TestTrue(TEXT("Deck graybox fallback remains visible when mesh assets are missing"),
				DeckBoxes && !DeckBoxes->IsEmpty() && (*DeckBoxes)[0] && (*DeckBoxes)[0]->IsVisible());
		}
		else
		{
			// If world assets are imported, verify all 160 world mesh packages actually exist on disk.
			TestTrue(TEXT("Zero missing mesh assets when world bundle is imported"), Scene->GetMissingMeshCount() == 0);
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostScenePointLightsW3Test,
	"Outpost.Scene.PointLightsW3",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostScenePointLightsW3Test::RunTest(const FString&)
{
	// 1. Parse JSON with W3 point lights (60 cm candle, switched hidden clock light, movable Raeumer light),
	//    legacy powerW light (range 80 cm -> 2000 cm), and spot light cone. Missing fields must not invalidate the file.
	const FString TempJsonPath = FPaths::ProjectSavedDir() / TEXT("AutomationTemp/w3_lights_test.json");
	const FString SampleJson = TEXT(R"JSON({
		"instances": [
			{ "mesh": "SM_Raeumer_Wanne", "cm": [0, 0, 0] },
			{ "mesh": "SM_Bastion_Uhr", "cm": [4761, -819, 5628], "switch": "uhrlicht", "hidden": true }
		],
		"lights": [
			{
				"source": "Kerze",
				"kind": "point",
				"ownerIndex": 0,
				"cm": [100, 200, 120],
				"colorLinear": [1.0, 0.325, 0.064],
				"intensityCd": 1.15,
				"diameterCm": 2.4,
				"rangeCm": 60,
				"maxDrawCm": 850
			},
			{
				"source": "Lichtrippe",
				"cm": [1200, -1200, 240],
				"aimCm": [1100, -1100, 130],
				"colorLinear": [0.29, 1.0, 0.76],
				"powerW": 125,
				"rangeCm": 80,
				"diameterCm": 130
			},
			{
				"source": "Feldlicht",
				"kind": "point",
				"ownerIndex": 1,
				"cm": [4761, -819, 5628],
				"colorLinear": [1.0, 0.52, 0.157],
				"intensityCd": 84,
				"diameterCm": 23,
				"rangeCm": 295,
				"maxDrawCm": 2450,
				"switch": "uhrlicht",
				"hidden": true
			},
			{
				"source": "Fahrlicht",
				"kind": "point",
				"ownerIndex": 0,
				"cm": [309, 152, 253],
				"colorLinear": [1.0, 0.52, 0.157],
				"intensityCd": 68,
				"diameterCm": 13,
				"rangeCm": 268,
				"maxDrawCm": 2200
			},
			{
				"cm": [-2100, 1740, -890],
				"aimCm": [-2300, 1700, -2600],
				"powerW": 28400,
				"diameterCm": 50,
				"colorLinear": [0.49, 0.89, 1.0],
				"kind": "spot",
				"coneRadians": 0.42,
				"blend": 0.71,
				"rangeCm": 2136
			}
		]
	})JSON");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(TempJsonPath), true);
	TestTrue(TEXT("W3 sample scene JSON written"), FFileHelper::SaveStringToFile(SampleJson, *TempJsonPath));

	FOutpostSceneFile Parsed;
	FString Err;
	const bool bParsed = OutpostSceneRules::ParseSceneFile(TempJsonPath, false, Parsed, &Err);
	IFileManager::Get().Delete(*TempJsonPath, false, true);
	if (!TestTrue(FString::Printf(TEXT("W3 sample scene parsed cleanly (%s)"), *Err), bParsed))
	{
		return false;
	}
	if (!TestEqual(TEXT("Parsed 5 lights"), Parsed.Lights.Num(), 5))
	{
		return false;
	}

	// Verify parsed fields
	TestTrue(TEXT("Light 0 is W3 point light"), Parsed.Lights[0].IsW3PointLight());
	TestTrue(TEXT("Light 0 intensityCd == 1.15"), FMath::IsNearlyEqual(Parsed.Lights[0].IntensityCd, 1.15f, 0.001f));
	TestTrue(TEXT("Light 0 rangeCm == 60"), FMath::IsNearlyEqual(Parsed.Lights[0].RangeCm, 60.f, 0.001f));
	TestTrue(TEXT("Light 0 diameterCm == 2.4"), FMath::IsNearlyEqual(Parsed.Lights[0].DiameterCm, 2.4f, 0.001f));
	TestTrue(TEXT("Light 0 maxDrawCm == 850"), FMath::IsNearlyEqual(Parsed.Lights[0].MaxDrawCm, 850.f, 0.001f));
	TestEqual(TEXT("Light 0 source == Kerze"), Parsed.Lights[0].Source, FName(TEXT("Kerze")));
	TestFalse(TEXT("Light 1 is legacy (not W3 point)"), Parsed.Lights[1].IsW3PointLight());
	TestEqual(TEXT("Light 2 switch == uhrlicht"), Parsed.Lights[2].SwitchName, FName(TEXT("uhrlicht")));
	TestTrue(TEXT("Light 2 hidden == true"), Parsed.Lights[2].bHasHiddenField && Parsed.Lights[2].bHidden);
	TestTrue(TEXT("Light 4 is spot light"), Parsed.Lights[4].IsSpotLight());

	// 2. Spawn lights in a real test world and verify UE component properties, switch toggle, movable Raeumer attachment & graybox lights off.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneW3LightsTestWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create W3 lights test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("OutpostScene spawned for W3 test"), Scene))
	{
		// Create a movable Raeumer part at ownerIndex 0 so we verify attachment & movement.
		UStaticMeshComponent* RaeumerChassis = NewObject<UStaticMeshComponent>(Scene, TEXT("TestRaeumerChassis"));
		RaeumerChassis->SetMobility(EComponentMobility::Movable);
		RaeumerChassis->SetupAttachment(Scene->GetRootComponent());
		const FTransform RaeumerOrigin(FRotator::ZeroRotator, FVector(1000.f, -500.f, 0.f), FVector::OneVector);
		RaeumerChassis->SetWorldTransform(RaeumerOrigin);
		RaeumerChassis->RegisterComponent();

		TMap<int32, UStaticMeshComponent*> OwnerComps;
		OwnerComps.Add(0, RaeumerChassis);

		Scene->SpawnSectionLightsForTests(Parsed, RaeumerOrigin, OwnerComps);
		const TArray<TObjectPtr<ULocalLightComponent>>& Lights = Scene->GetBaseLightsForTests();
		if (TestEqual(TEXT("Spawned all 5 lights"), Lights.Num(), 5))
		{
			// 2a. W3 point light with 60 cm range keeps exact 60 cm, Candela units, inverse-squared falloff, SourceRadius = 1.2 cm, no shadows.
			UPointLightComponent* CandleLight = Cast<UPointLightComponent>(Lights[0].Get());
			if (TestNotNull(TEXT("Candle is UPointLightComponent"), CandleLight))
			{
				TestTrue(TEXT("Candle keeps exact 60 cm AttenuationRadius"), FMath::IsNearlyEqual(CandleLight->AttenuationRadius, 60.f, 0.01f));
				TestEqual(TEXT("Candle uses Candelas units"), static_cast<uint8>(CandleLight->IntensityUnits), static_cast<uint8>(ELightUnits::Candelas));
				TestTrue(TEXT("Candle uses inverse-squared falloff"), static_cast<bool>(CandleLight->bUseInverseSquaredFalloff));
				TestTrue(TEXT("Candle keeps exact 1.15 cd intensity"), FMath::IsNearlyEqual(CandleLight->Intensity, 1.15f, 0.01f));
				TestTrue(TEXT("Candle SourceRadius == diameterCm / 2 (1.2 cm)"), FMath::IsNearlyEqual(CandleLight->SourceRadius, 1.2f, 0.01f));
				TestTrue(TEXT("Candle MaxDrawDistance == 850 cm"), FMath::IsNearlyEqual(CandleLight->MaxDrawDistance, 850.f, 0.1f));
				TestFalse(TEXT("Candle casts no realtime shadows"), static_cast<bool>(CandleLight->CastShadows));
			}

			// 2b. Legacy light without kind behaves identically to before (non-inverse-squared, range<=100 -> 2000 cm, intensity>=2).
			UPointLightComponent* LegacyLight = Cast<UPointLightComponent>(Lights[1].Get());
			if (TestNotNull(TEXT("Legacy entry is UPointLightComponent"), LegacyLight))
			{
				TestFalse(TEXT("Legacy light keeps non-inverse-squared falloff"), static_cast<bool>(LegacyLight->bUseInverseSquaredFalloff));
				TestTrue(TEXT("Legacy range<=100 expands to 2000 cm"), FMath::IsNearlyEqual(LegacyLight->AttenuationRadius, 2000.f, 0.1f));
				TestTrue(TEXT("Legacy intensity stays >= 2.0"), LegacyLight->Intensity >= 2.f - 0.01f);
			}

			// 2c. Switched hidden clock light starts OFF, turns ON with ApplySwitchState("uhrlicht", true), OFF on false.
			ULocalLightComponent* ClockLight = Lights[2].Get();
			if (TestNotNull(TEXT("Clock switch light exists"), ClockLight))
			{
				TestFalse(TEXT("Clock light starts hidden (switch off)"), ClockLight->IsVisible());
				Scene->ApplySwitchState(TEXT("uhrlicht"), true);
				TestTrue(TEXT("Clock light turns visible when switch uhrlicht=true"), ClockLight->IsVisible());
				Scene->ApplySwitchState(TEXT("uhrlicht"), false);
				TestFalse(TEXT("Clock light turns off again when switch uhrlicht=false"), ClockLight->IsVisible());
			}

			// 2d. Light on movable Raeumer chassis preserves initial world pos and moves rigidly with the Raeumer!
			UPointLightComponent* Headlight = Cast<UPointLightComponent>(Lights[3].Get());
			if (TestNotNull(TEXT("Raeumer headlight exists"), Headlight))
			{
				const FVector InitialWorldPos = Headlight->GetComponentLocation();
				const FVector ExpectedInitial = RaeumerOrigin.TransformPosition(FVector(309.f, 152.f, 253.f));
				TestTrue(TEXT("Headlight starts at Raeumer world position (marker applied once)"),
					InitialWorldPos.Equals(ExpectedInitial, 0.5f));

				const FVector DeltaMove(1000.f, -250.f, 0.f);
				FTransform MovedOrigin = RaeumerOrigin;
				MovedOrigin.AddToTranslation(DeltaMove);
				RaeumerChassis->SetWorldTransform(MovedOrigin);

				const FVector MovedWorldPos = Headlight->GetComponentLocation();
				TestTrue(TEXT("Headlight moved rigidly with Raeumer chassis"),
					MovedWorldPos.Equals(ExpectedInitial + DeltaMove, 0.5f));
			}

			// 2e. Spot light cone uses half of coneRadians in degrees.
			USpotLightComponent* SpotLight = Cast<USpotLightComponent>(Lights[4].Get());
			if (TestNotNull(TEXT("Spot entry spawns USpotLightComponent"), SpotLight))
			{
				const float ExpectedHalfDeg = FMath::RadiansToDegrees(0.42f) * 0.5f;
				TestTrue(TEXT("Spot OuterConeAngle matches half coneRadians"),
					FMath::IsNearlyEqual(SpotLight->OuterConeAngle, ExpectedHalfDeg, 0.1f));
				TestTrue(TEXT("Spot AttenuationRadius matches 2136 cm"),
					FMath::IsNearlyEqual(SpotLight->AttenuationRadius, 2136.f, 0.1f));
			}
		}

		// 3. Independent candle flicker across two positions sharing a holder, bounded in [0.88, 1.12].
		const float PhaseA = OutpostSceneRules::ComputeCandlePhaseRad(FVector(1456.9f, 1312.7f, 107.8f));
		const float PhaseB = OutpostSceneRules::ComputeCandlePhaseRad(FVector(1458.3f, 1333.3f, 119.9f));
		TestFalse(TEXT("Two candles on same holder get distinct flicker phases"), FMath::IsNearlyEqual(PhaseA, PhaseB, 0.01f));
		const float FlickerA = OutpostSceneRules::ComputeCandleFlickerFactor(3.75, PhaseA);
		const float FlickerB = OutpostSceneRules::ComputeCandleFlickerFactor(3.75, PhaseB);
		TestTrue(TEXT("Candle flicker stays bounded in [0.88, 1.12]"), FlickerA >= 0.88f && FlickerA <= 1.12f && FlickerB >= 0.88f && FlickerB <= 1.12f);

		// 4. Graybox placeholder room lights turn OFF when real world is visible, and back ON in graybox mode.
		UPointLightComponent* GrayPlaceholder = NewObject<UPointLightComponent>(Scene, TEXT("TestGrayboxLight"));
		GrayPlaceholder->SetMobility(EComponentMobility::Movable);
		GrayPlaceholder->SetupAttachment(Scene->GetRootComponent());
		GrayPlaceholder->RegisterComponent();
		TArray<TObjectPtr<UPointLightComponent>> GrayList;
		GrayList.Add(GrayPlaceholder);

		IConsoleVariable* ModeCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("outpost.VisualMode"));
		const FString OldMode = ModeCVar ? ModeCVar->GetString() : TEXT("real");
		if (ModeCVar) { ModeCVar->Set(TEXT("real")); }
		Scene->SetGrayboxLightsForTests(&GrayList, 160);
		TestFalse(TEXT("Graybox placeholder room lights are OFF when real world is visible"), GrayPlaceholder->IsVisible());
		if (ModeCVar) { ModeCVar->Set(TEXT("graybox")); }
		Scene->RefreshVisualMode();
		TestTrue(TEXT("Graybox placeholder room lights turn ON in graybox mode"), GrayPlaceholder->IsVisible());
		if (ModeCVar) { ModeCVar->Set(*OldMode); }
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneCoreEventsK1Test,
	"Outpost.Scene.CoreEventsK1",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSceneCoreEventsK1Test::RunTest(const FString&)
{
	// 1. Parse multi-kit World/core.json dynamically (including a custom future event proving zero hardcoded list).
	const FString TempCorePath = FPaths::ProjectSavedDir() / TEXT("AutomationTemp/k1_core_test.json");
	const FString CoreJson = TEXT(R"JSON({
		"service": {
			"events": {
				"gun_breech": { "hide": ["gun_breech"], "show": [] },
				"h2b_gun_parts_install": { "show": ["east_parts"], "hide": [] },
				"h2b_gun_defend": { "show": ["east_live"], "hide": [] },
				"h2b_clock_spring": { "show": ["spring_in"], "hide": [], "externalHide": ["uhrfeder"], "externalShow": ["uhrlicht"] },
				"h2b_speaker_north": { "hide": ["h2b_speaker_north_off"], "show": ["h2b_speaker_north_on"] },
				"supply_0": { "hide": ["supply_0_closed"], "show": ["supply_0_open"] },
				"supply_0_Munition": { "hide": ["supply_0_Munition"], "show": [] },
				"future_custom_event": { "hide": ["custom_off"], "show": ["custom_on"] }
			},
			"phases": {
				"vorposten": { "show": ["centre", "east_mount"], "hide": ["south"] },
				"fertig": { "hide": ["centre", "east_mount"], "show": ["south"] }
			},
			"articulation": [
				{ "station": "east", "yawIndex": 0, "pitchIndex": 1, "yawLimits": [-65, 65], "pitchLimits": [-8, 20], "unlock": "h2b_gun_defend" }
			],
			"fallbackCm": [3160, -1200, 0]
		}
	})JSON");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(TempCorePath), true);
	TestTrue(TEXT("K1 core.json written"), FFileHelper::SaveStringToFile(CoreJson, *TempCorePath));

	FOutpostCoreConfig CoreCfg;
	FString Err;
	const bool bParsed = OutpostSceneRules::ParseCoreFile(TempCorePath, CoreCfg, &Err);
	IFileManager::Get().Delete(*TempCorePath, false, true);
	if (!TestTrue(FString::Printf(TEXT("K1 core.json parsed cleanly (%s)"), *Err), bParsed))
	{
		return false;
	}
	TestEqual(TEXT("Parsed 8 events including future_custom_event"), CoreCfg.Events.Num(), 8);
	TestEqual(TEXT("Parsed 2 phases (vorposten, fertig)"), CoreCfg.Phases.Num(), 2);
	TestEqual(TEXT("Parsed 1 articulation station"), CoreCfg.Articulations.Num(), 1);
	TestTrue(TEXT("Parsed fallbackCm [3160, -1200, 0]"), CoreCfg.bHasFallbackCm && CoreCfg.FallbackCm.Equals(FVector(3160.f, -1200.f, 0.f), 0.1f));

	// Build a minimal scene matching turret yaw(0)->pitch(1)->lamp(2, switch=east_live), speaker off(3)/on-flag(4, oscillateRollDeg=6), supply closed(5)/open(6), clock spring(7).
	FOutpostSceneFile SceneFile;
	auto AddInst = [&](const TCHAR* Mesh, const FVector& Pos, int32 ParentIdx, const TCHAR* Sw, bool bHid, float OscDeg = 0.f)
	{
		FOutpostSceneInstance I;
		I.Mesh = FName(Mesh);
		I.PosCm = Pos;
		I.ParentIndex = ParentIdx;
		if (Sw && *Sw) { I.SwitchName = FName(Sw); }
		I.bHasHiddenField = true;
		I.bHidden = bHid;
		I.OscillateRollDeg = OscDeg;
		SceneFile.Instances.Add(I);
	};
	AddInst(TEXT("SM_Service_Drehkranz"), FVector(6100.f, -700.f, 242.f), INDEX_NONE, nullptr, false);
	AddInst(TEXT("SM_Service_Wiege"), FVector(6100.f, -700.f, 321.f), 0, nullptr, false);
	AddInst(TEXT("SM_Service_Leuchte"), FVector(6137.f, -647.f, 283.f), 0, TEXT("east_live"), true);
	AddInst(TEXT("SM_Service_Trichter"), FVector(-4600.f, -8700.f, 214.f), INDEX_NONE, TEXT("h2b_speaker_north_off"), false);
	AddInst(TEXT("SM_Service_Fahne"), FVector(-4600.f, -8750.f, 304.f), INDEX_NONE, TEXT("h2b_speaker_north_on"), true, 6.f);
	AddInst(TEXT("SM_Service_Deckel"), FVector(-3700.f, -6533.f, 53.5f), INDEX_NONE, TEXT("supply_0_closed"), false);
	AddInst(TEXT("SM_Service_Deckel"), FVector(-3700.f, -6533.f, 53.5f), INDEX_NONE, TEXT("supply_0_open"), true);
	AddInst(TEXT("SM_Service_Federhaus"), FVector(3160.f, -1200.f, 100.f), INDEX_NONE, TEXT("uhrfeder"), false);
	AddInst(TEXT("SM_Service_Stuetze"), FVector(0.f, 0.f, 0.f), INDEX_NONE, TEXT("centre"), false);
	AddInst(TEXT("SM_Service_Stuetze"), FVector(0.f, 100.f, 0.f), INDEX_NONE, TEXT("south"), true);

	FOutpostSceneLightDef LampLight;
	LampLight.Kind = TEXT("point");
	LampLight.Source = TEXT("SM_Service_Leuchte");
	LampLight.OwnerIndex = 2;
	LampLight.PosCm = FVector(6148.f, -647.f, 283.f);
	LampLight.IntensityCd = 14.f;
	LampLight.DiameterCm = 14.f;
	LampLight.RangeCm = 215.f;
	LampLight.MaxDrawCm = 1290.f;
	LampLight.SwitchName = TEXT("east_live");
	LampLight.bHasHiddenField = true;
	LampLight.bHidden = true;
	SceneFile.Lights.Add(LampLight);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneK1TestWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create K1 test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	auto BuildTestScene = [&](TMap<int32, UStaticMeshComponent*>& OutComps) -> AOutpostScene*
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostScene* S = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		OutComps.Reset();
		for (int32 i = 0; i < SceneFile.Instances.Num(); ++i)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(S);
			C->SetMobility(EComponentMobility::Movable);
			C->SetupAttachment(S->GetRootComponent());
			C->SetWorldLocation(SceneFile.Instances[i].PosCm);
			C->RegisterComponent();
			OutComps.Add(i, C);
		}
		S->RegisterCoreSetupForTests(CoreCfg, SceneFile, OutComps);
		return S;
	};

	TMap<int32, UStaticMeshComponent*> CompsA;
	AOutpostScene* SceneA = BuildTestScene(CompsA);
	if (TestNotNull(TEXT("SceneA created"), SceneA))
	{
		// Turret must start locked; lamp and its W3 light must start hidden.
		TestFalse(TEXT("East turret locked before h2b_gun_defend"), SceneA->IsArticulationUnlocked(TEXT("east")));
		TestFalse(TEXT("SetArticulationAngles rejected while locked"), SceneA->SetArticulationAngles(TEXT("east"), 30.f, 10.f, true));
		TestFalse(TEXT("Lamp model starts hidden"), CompsA[2]->IsVisible());
		TestFalse(TEXT("Lamp W3 light starts hidden"), SceneA->GetBaseLightsForTests()[0]->IsVisible());

		// Unknown event must return false without error/blocking.
		TestFalse(TEXT("Unknown event returns false safely"), SceneA->ApplyCoreEvent(TEXT("nonexistent_event"), true));

		// Trigger events dynamically: gun defend, speaker north, supply_0, clock spring, and custom future event.
		TestTrue(TEXT("h2b_gun_defend applied"), SceneA->ApplyCoreEvent(TEXT("h2b_gun_defend"), true));
		TestTrue(TEXT("Lamp model visible after h2b_gun_defend"), CompsA[2]->IsVisible());
		TestTrue(TEXT("Lamp W3 light visible together with model"), SceneA->GetBaseLightsForTests()[0]->IsVisible());
		TestTrue(TEXT("East turret unlocked after h2b_gun_defend"), SceneA->IsArticulationUnlocked(TEXT("east")));

		// Articulation clamping & parentIndex child rotation (Yaw=120 clamped to 65, Pitch=40 clamped to 20).
		const FVector LampPosBefore = CompsA[2]->GetComponentLocation();
		TestTrue(TEXT("SetArticulationAngles succeeds once unlocked"), SceneA->SetArticulationAngles(TEXT("east"), 120.f, 40.f, true));
		const float ActualYaw = CompsA[0]->GetRelativeRotation().Yaw;
		const float ActualPitch = CompsA[1]->GetRelativeRotation().Pitch;
		TestTrue(TEXT("Yaw clamped to 65 deg"), FMath::IsNearlyEqual(ActualYaw, 65.f, 0.5f));
		TestTrue(TEXT("Pitch clamped to 20 deg"), FMath::IsNearlyEqual(ActualPitch, 20.f, 0.5f));
		TestFalse(TEXT("Child lamp moved with parentIndex turret yaw"), CompsA[2]->GetComponentLocation().Equals(LampPosBefore, 1.f));

		TestTrue(TEXT("h2b_speaker_north applied"), SceneA->ApplyCoreEvent(TEXT("h2b_speaker_north"), true));
		TestFalse(TEXT("Old speaker off hidden"), CompsA[3]->IsVisible());
		TestTrue(TEXT("New speaker flag visible"), CompsA[4]->IsVisible());

		TestTrue(TEXT("supply_0 applied"), SceneA->ApplyCoreEvent(TEXT("supply_0"), true));
		TestFalse(TEXT("Supply closed lid hidden"), CompsA[5]->IsVisible());
		TestTrue(TEXT("Supply open lid visible"), CompsA[6]->IsVisible());

		TestTrue(TEXT("h2b_clock_spring hides external uhrfeder"), SceneA->ApplyCoreEvent(TEXT("h2b_clock_spring"), true));
		TestFalse(TEXT("External uhrfeder hidden by h2b_clock_spring"), CompsA[7]->IsVisible());

		TestTrue(TEXT("Arbitrary future_custom_event accepted dynamically"), SceneA->ApplyCoreEvent(TEXT("future_custom_event"), true));

		// Oscillation rule bounded within [-Amplitude, +Amplitude].
		const float OscAngle = OutpostSceneRules::ComputeOscillateRollDegrees(1.23, 6.f, 0.5f);
		TestTrue(TEXT("OscillateRollDeg bounded in [-6, 6]"), OscAngle >= -6.f && OscAngle <= 6.f);

		// Late joiner / save-reload immediate state restoration (SceneB) matches SceneA without replaying!
		TMap<int32, UStaticMeshComponent*> CompsB;
		AOutpostScene* SceneB = BuildTestScene(CompsB);
		if (TestNotNull(TEXT("SceneB (late joiner / reload) created"), SceneB))
		{
			const TArray<FName> SavedEvents = SceneA->GetAppliedCoreEvents().Array();
			SceneB->ApplyCoreStateImmediate(SavedEvents, EOutpostCourtyardState::Fertig);
			TestEqual(TEXT("Late joiner lamp visibility matches"), CompsB[2]->IsVisible(), CompsA[2]->IsVisible());
			TestEqual(TEXT("Late joiner lamp light matches"), SceneB->GetBaseLightsForTests()[0]->IsVisible(), SceneA->GetBaseLightsForTests()[0]->IsVisible());
			TestEqual(TEXT("Late joiner speaker flag matches"), CompsB[4]->IsVisible(), CompsA[4]->IsVisible());
			TestEqual(TEXT("Late joiner supply lid matches"), CompsB[6]->IsVisible(), CompsA[6]->IsVisible());
			TestEqual(TEXT("Late joiner turret unlock matches"), SceneB->IsArticulationUnlocked(TEXT("east")), SceneA->IsArticulationUnlocked(TEXT("east")));
			TestFalse(TEXT("Fertig phase hides centre switch"), CompsB[8]->IsVisible());
			TestTrue(TEXT("Fertig phase shows south switch"), CompsB[9]->IsVisible());
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneKernForestTest,
	"Outpost.Scene.KernForestDynamic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FOutpostSceneKernForestTest::RunTest(const FString& Parameters)
{
	const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("KernForestTest");
	IFileManager::Get().MakeDirectory(*TempDir, true);

	// 1. Kernflecken.json: local east/south rotation around yawDeg, groundCm + memberDeltaCm, scale/1000, tier filter, near/far/hidden switching.
	const FString PatchesPath = TempDir / TEXT("Kernflecken.json");
	const FString PatchesJson = TEXT(R"JSON({
		"rangeM": [[10, 15, 21], [18, 26, 36]],
		"farM": [[0, 0, 0], [90, 155, 260]],
		"templates": [
			{
				"rangeIndex": 0,
				"members": [
					["fern_020", 100, 0, 500, 30, 0],
					["fern_021", 0, 200, 1000, 15, 2]
				]
			},
			{
				"rangeIndex": 1,
				"farMesh": "SM_Insel_1",
				"members": [
					["SM_Fleck_moss_01", 50, 0, 750, 0, 0]
				]
			}
		],
		"rows": [
			[1000, 2000, 0, 90, 500.0, [10.0, -5.0]],
			[4000, 2000, 1, 45, 300.0, [2.0]]
		]
	})JSON");
	TestTrue(TEXT("Kernflecken.json written"), FFileHelper::SaveStringToFile(PatchesJson, *PatchesPath));

	FOutpostKernPatchesFile Patches;
	FString Err;
	const bool bPatchesOk = OutpostSceneRules::ParseKernPatchesFile(PatchesPath, Patches, &Err);
	IFileManager::Get().Delete(*PatchesPath, false, true);
	if (!TestTrue(FString::Printf(TEXT("Kernflecken parsed (%s)"), *Err), bPatchesOk))
	{
		return false;
	}
	TestEqual(TEXT("Auto-prefixed SM_Fleck_fern_020"), Patches.Templates[0].Members[0].Mesh, FName(TEXT("SM_Fleck_fern_020")));
	TestEqual(TEXT("Kept SM_Fleck_moss_01 prefix"), Patches.Templates[1].Members[0].Mesh, FName(TEXT("SM_Fleck_moss_01")));

	// Camera at [1000, 2000, 600]:
	// - Row 0 is at 0 m (<= 15 m at Tier 1): member 0 (minTier 0) emitted, member 1 (minTier 2) skipped!
	//   With yaw=90 deg, local (100, 0) rotates to (0, +100) -> world (1000, 2100, 510), yaw = 120, scale = 0.5.
	// - Row 1 is at 30 m (> 26 m rangeM[1][1] and <= 155 m farM[1][1]): farMesh SM_Insel_1 with minLOD = 2 - 1 = 1!
	TArray<FOutpostKernEvaluatedInstance> EvalTier1;
	OutpostSceneRules::EvaluateKernPatches(Patches, FVector(1000.f, 2000.f, 600.f), 1, EvalTier1);
	if (TestEqual(TEXT("Tier 1 yields 1 near member + 1 far island"), EvalTier1.Num(), 2))
	{
		TestEqual(TEXT("Near mesh name"), EvalTier1[0].Mesh, FName(TEXT("SM_Fleck_fern_020")));
		TestTrue(TEXT("Near rotated world pos (1000, 2100, 510)"), EvalTier1[0].Transform.GetLocation().Equals(FVector(1000.f, 2100.f, 510.f), 0.1f));
		TestTrue(TEXT("Near yaw = 120 deg"), FMath::IsNearlyEqual(static_cast<float>(EvalTier1[0].Transform.GetRotation().Rotator().Yaw), 120.f, 0.2f));
		TestTrue(TEXT("Near uniform scale = 0.5"), EvalTier1[0].Transform.GetScale3D().Equals(FVector(0.5f), 0.001f));
		TestEqual(TEXT("Far silhouette mesh"), EvalTier1[1].Mesh, FName(TEXT("SM_Insel_1")));
		TestEqual(TEXT("Far silhouette minLOD = 2 - tier"), EvalTier1[1].MinLOD, 1);
	}

	// Tier 2 at same camera: Row 0 emits BOTH members (minTier 0 and 2), Row 1 (30 m <= 36 m) switches from far to near!
	TArray<FOutpostKernEvaluatedInstance> EvalTier2;
	OutpostSceneRules::EvaluateKernPatches(Patches, FVector(1000.f, 2000.f, 600.f), 2, EvalTier2);
	TestEqual(TEXT("Tier 2 yields 2 members for Row 0 + 1 near member for Row 1"), EvalTier2.Num(), 3);

	// Far beyond farM (500 m away): nothing emitted.
	TArray<FOutpostKernEvaluatedInstance> EvalFar;
	OutpostSceneRules::EvaluateKernPatches(Patches, FVector(60000.f, 2000.f, 600.f), 2, EvalFar);
	TestEqual(TEXT("Beyond farM emits zero patches"), EvalFar.Num(), 0);

	// 2. Baumgruppen.json: mirrored tree composition, canopy omit/LOD, attachment distance & budget selection.
	const FString TreesPath = TempDir / TEXT("Baumgruppen.json");
	const FString TreesJson = TEXT(R"JSON({
		"lodDistanceCm": [1500, 3300, 6500, 9500],
		"forms": {
			"Hohl": {
				"wood": ["SM_Hohl_Stamm"],
				"canopy": [
					{ "mesh": "SM_Wald_Krone0", "cm": [100, 0, 200], "yaw": 15, "pitch": 5, "roll": 3, "scale": [1, 1, 1] },
					{ "mesh": "SM_Wald_Krone0", "cm": [0, 100, 200], "yaw": 0, "pitch": 0, "roll": 0, "scale": [1, 1, 1] }
				],
				"levels": [
					{ "canopy": { "SM_Wald_Krone0": 0 }, "omit": [1], "attachmentBudget": 2000 },
					{ "canopy": { "SM_Wald_Krone0": 1 }, "omit": [1], "attachmentBudget": 500 },
					{ "canopy": { "SM_Wald_Krone0": 2 }, "omit": [1], "attachmentBudget": 0 },
					{ "canopy": { "SM_Wald_Krone0": 3 }, "omit": [1], "attachmentBudget": 0 }
				],
				"growth": {
					"distance_cm": [100, 400, 900],
					"max_lod0": 1,
					"triangle_limit": 2000,
					"costs": {
						"SM_Auf_Perlenbart": [1500, 600, 200, 50]
					},
					"sockets": [
						{ "mesh": "SM_Auf_Perlenbart", "cm": [10, 0, 50], "yaw": 0, "pitch": 0, "roll": 0, "scale": [1, 1, 1] },
						{ "mesh": "SM_Auf_Perlenbart", "cm": [20, 0, 50], "yaw": 0, "pitch": 0, "roll": 0, "scale": [1, 1, 1] }
					]
				}
			}
		},
		"instances": [
			{ "mesh": "Hohl", "cm": [0, 0, 0], "yaw": 0, "pitch": 0, "roll": 0, "scale": [-1, 1, 1], "sockets": [0, 1] }
		]
	})JSON");
	TestTrue(TEXT("Baumgruppen.json written"), FFileHelper::SaveStringToFile(TreesJson, *TreesPath));

	FOutpostKernTreesFile Trees;
	const bool bTreesOk = OutpostSceneRules::ParseKernTreesFile(TreesPath, Trees, &Err);
	IFileManager::Get().Delete(*TreesPath, false, true);
	if (!TestTrue(FString::Printf(TEXT("Baumgruppen parsed (%s)"), *Err), bTreesOk))
	{
		return false;
	}

	// Camera near socket 0 in mirrored tree (local [10, 0, 50] maps to world [-10, 0, 50] because scale.X = -1):
	// Expect: 1 wood (LOD0), 1 canopy (index 1 omitted, index 0 mirrored to [-100, 0, 200], yaw=-15, pitch=-5, roll=3),
	// and 2 attachments within 2000 tri budget: closest socket gets LOD0 (1500 tris, 500 left), second falls back to LOD2 (200 tris <= 500)!
	TArray<FOutpostKernEvaluatedInstance> EvalTrees;
	OutpostSceneRules::EvaluateKernTrees(Trees, FVector(-10.f, 0.f, 50.f), EvalTrees);
	if (TestEqual(TEXT("Mirrored tree emits wood + 1 canopy + 2 budgeted attachments"), EvalTrees.Num(), 4))
	{
		TestEqual(TEXT("Wood mesh"), EvalTrees[0].Mesh, FName(TEXT("SM_Hohl_Stamm")));
		TestEqual(TEXT("Wood LOD0"), EvalTrees[0].MinLOD, 0);
		TestEqual(TEXT("Canopy mesh"), EvalTrees[1].Mesh, FName(TEXT("SM_Wald_Krone0")));
		TestTrue(TEXT("Mirrored canopy X=-100"), EvalTrees[1].Transform.GetLocation().Equals(FVector(-100.f, 0.f, 200.f), 0.1f));
		const FRotator CanopyRot = EvalTrees[1].Transform.GetRotation().Rotator();
		TestTrue(TEXT("Mirrored canopy yaw=-15, pitch=-5, roll=3"),
			FMath::IsNearlyEqual(static_cast<float>(CanopyRot.Yaw), -15.f, 0.2f)
			&& FMath::IsNearlyEqual(static_cast<float>(CanopyRot.Pitch), -5.f, 0.2f)
			&& FMath::IsNearlyEqual(static_cast<float>(CanopyRot.Roll), 3.f, 0.2f));
		TestEqual(TEXT("Nearest attachment gets LOD0"), EvalTrees[2].MinLOD, 0);
		TestEqual(TEXT("Second attachment downgrades to LOD2 under 500 tri remaining budget"), EvalTrees[3].MinLOD, 2);
	}

	// 3. Nebel.json: parse & spawn LocalFogVolumeComponent exactly once (no double loading).
	const FString FogPath = TempDir / TEXT("Nebel.json");
	const FString FogJson = TEXT(R"JSON([
		{ "cm": [9200, 35443, -1513], "radiusCm": [7000, 2000, 250], "peakOpacity": 0.12, "colorLinear": [0.527, 0.357, 0.2465] },
		{ "cm": [1000, 2000, -100], "radiusCm": [1000, 1000, 500], "peakOpacity": 0.08, "colorLinear": [0.5, 0.35, 0.25] }
	])JSON");
	TestTrue(TEXT("Nebel.json written"), FFileHelper::SaveStringToFile(FogJson, *FogPath));

	TArray<FOutpostFogBandDef> FogBands;
	const bool bFogOk = OutpostSceneRules::ParseFogBandsFile(FogPath, FogBands, &Err);
	IFileManager::Get().Delete(*FogPath, false, true);
	if (!TestTrue(FString::Printf(TEXT("Nebel.json parsed (%s)"), *Err), bFogOk))
	{
		return false;
	}
	TestEqual(TEXT("Parsed 2 fog bands"), FogBands.Num(), 2);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneKernFogTestWorld"));
	if (TestNotNull(TEXT("KernFog test world created"), TestWorld))
	{
		TestWorld->SetGameInstance(GI);
		FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
		WC.SetCurrentWorld(TestWorld);
		TestWorld->InitializeActorsForPlay(FURL());

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Scene spawned for Nebel test"), Scene))
		{
			Scene->BuildKernFogBandsForTests(FogBands);
			Scene->BuildKernFogBandsForTests(FogBands); // Calling twice must NEVER duplicate mist bands!
			TestEqual(TEXT("Exactly 2 LocalFogVolumeComponents (no double load)"), Scene->GetKernFogBandCount(), 2);
			if (Scene->GetKernFogComponentsForTests().Num() == 2)
			{
				ULocalFogVolumeComponent* F0 = Scene->GetKernFogComponentsForTests()[0];
				TestTrue(TEXT("Fog band 0 scale = radiusCm / 500"), F0->GetComponentScale().Equals(FVector(14.f, 4.f, 0.5f), 0.01f));
				TestTrue(TEXT("Fog band 0 RadialFogExtinction matches peakOpacity"), FMath::IsNearlyEqual(F0->RadialFogExtinction, 0.12f, 0.001f));
			}
		}

		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	}
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneKernwaldFiveRoutesTest,
	"Outpost.Scene.KernwaldFiveRoutesSpatialDegradeAndPaths",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FOutpostSceneKernwaldFiveRoutesTest::RunTest(const FString&)
{
	// 1. Verify OutpostQuality -> Kernwald tier mapping (0->0, 1->1, 2/3->2).
	TestEqual(TEXT("Quality Low (0) -> Kern 0"), OutpostSceneRules::MapOutpostQualityTierToKernTier(0), 0);
	TestEqual(TEXT("Quality Medium (1) -> Kern 1"), OutpostSceneRules::MapOutpostQualityTierToKernTier(1), 1);
	TestEqual(TEXT("Quality High (2) -> Kern 2"), OutpostSceneRules::MapOutpostQualityTierToKernTier(2), 2);
	TestEqual(TEXT("Quality VeryHigh (3) -> Kern 2"), OutpostSceneRules::MapOutpostQualityTierToKernTier(3), 2);

	// 2. Load real Plants/Kernflecken.json + Baumgruppen.json if present; otherwise build a rich 5-route test forest.
	const FString PlantsDir = FPaths::ProjectContentDir() / TEXT("Data/Plants");
	FOutpostKernPatchesFile Patches;
	FOutpostKernTreesFile Trees;
	const bool bLoadedRealData = FPaths::FileExists(PlantsDir / TEXT("Kernflecken.json"))
		&& FPaths::FileExists(PlantsDir / TEXT("Baumgruppen.json"))
		&& OutpostSceneRules::ParseKernPatchesFile(PlantsDir / TEXT("Kernflecken.json"), Patches)
		&& OutpostSceneRules::ParseKernTreesFile(PlantsDir / TEXT("Baumgruppen.json"), Trees);

	// Exact 5 routes from origin/jam/pflanzen:art-source/plants/core.py (converted Blender meters (East, North) -> Unreal cm (East*100, -North*100)).
	struct FKernTestRoute
	{
		const TCHAR* Name;
		TArray<FVector2D> PointsCm;
	};
	const TArray<FKernTestRoute> FiveRoutes = {
		{ TEXT("Weg1_Nordtor"),      { FVector2D(-3800, -23000), FVector2D(-3800, -8800) } },
		{ TEXT("Weg2_WestNord"),     { FVector2D(-3800, -13600), FVector2D(-13000, -17300), FVector2D(-17100, -25300) } },
		{ TEXT("Weg3_WestMitte"),    { FVector2D(-3800, -13600), FVector2D(-8800, -20100), FVector2D(-17100, -25300) } },
		{ TEXT("Weg4_KernwaldSued"), { FVector2D(0, 6600), FVector2D(-4000, 13200), FVector2D(-1200, 21400), FVector2D(-6900, 27500), FVector2D(-3600, 35000), FVector2D(200, 42000), FVector2D(8500, 46000) } },
		{ TEXT("Weg5_Ostweg"),       { FVector2D(6600, 0), FVector2D(15200, 2800) } },
	};

	if (!bLoadedRealData)
	{
		// Deterministic multi-tier synthetic forest spanning all 5 routes (tests spatial grid, near/far switch, attachments & degradation).
		Patches.RangeM = { FVector(16.0, 26.0, 40.0), FVector(22.0, 38.0, 58.0) };
		Patches.FarM = { FVector(0.0, 0.0, 0.0), FVector(90.0, 150.0, 240.0) };
		{
			FOutpostKernPatchTemplate T0;
			T0.RangeIndex = 0;
			T0.Members.Add({ FName(TEXT("SM_Fleck_Moss")), 0.f, 0.f, 900, 0.f, 0 });
			T0.Members.Add({ FName(TEXT("SM_Fleck_Fern")), 60.f, 30.f, 800, 45.f, 1 });
			T0.Members.Add({ FName(TEXT("SM_Fleck_Blossom")), -50.f, 40.f, 700, 90.f, 2 });
			Patches.Templates.Add(T0);

			FOutpostKernPatchTemplate T1;
			T1.RangeIndex = 1;
			T1.FarMesh = FName(TEXT("SM_Insel_1"));
			T1.Members.Add({ FName(TEXT("SM_Fleck_Bush")), 0.f, 0.f, 1000, 0.f, 0 });
			T1.Members.Add({ FName(TEXT("SM_Fleck_Sail")), 80.f, -40.f, 950, 20.f, 1 });
			T1.Members.Add({ FName(TEXT("SM_Fleck_Reed")), -70.f, -50.f, 850, 150.f, 2 });
			Patches.Templates.Add(T1);
		}
		for (int32 r = 0; r < FiveRoutes.Num(); ++r)
		{
			const TArray<FVector2D>& Pts = FiveRoutes[r].PointsCm;
			for (int32 s = 0; s + 1 < Pts.Num(); ++s)
			{
				for (int32 k = 0; k < 6; ++k)
				{
					const double Alpha = static_cast<double>(k) / 5.0;
					const FVector2D Base = FMath::Lerp(Pts[s], Pts[s + 1], Alpha);
					for (int32 Side = -1; Side <= 1; Side += 2)
					{
						FOutpostKernPatchRow Row;
						Row.EastCm = static_cast<float>(Base.X) + Side * 900.f;
						Row.SouthCm = static_cast<float>(Base.Y) + ((k % 3) - 1) * 700.f;
						Row.TemplateIndex = (r + k + (Side > 0 ? 1 : 0)) % 2;
						Row.YawDeg = static_cast<float>((k * 37 + r * 53) % 360);
						Row.GroundCm = -200.f;
						Row.MemberDeltaCm = { 0.f, -2.f, 4.f };
						Patches.Rows.Add(Row);
					}
				}
			}
		}

		Trees.LodDistanceCm = { 1500.f, 3300.f, 6500.f, 9500.f };
		FOutpostKernTreeForm Form;
		Form.Wood.Add(FName(TEXT("SM_Hohl_Stamm")));
		Form.Canopy.Add({ FName(TEXT("SM_Wald_Krone0")), FVector(0.f, 0.f, 400.f), 0.f, 0.f, 0.f, FVector::OneVector });
		for (int32 L = 0; L < 4; ++L)
		{
			FOutpostKernTreeLevel Lvl;
			Lvl.CanopyLodByMesh.Add(FName(TEXT("SM_Wald_Krone0")), FMath::Min(L, 2));
			Lvl.AttachmentBudget = (L == 0) ? 2000 : (L == 1 ? 800 : 0);
			Form.Levels.Add(Lvl);
		}
		Form.Growth.Sockets.Add({ FName(TEXT("SM_Auf_Perlenbart")), FVector(50.f, 0.f, 120.f), 0.f, 0.f, 0.f, FVector::OneVector });
		Form.Growth.Costs.Add(FName(TEXT("SM_Auf_Perlenbart")), { 600, 300, 120 });
		Trees.Forms.Add(FName(TEXT("Hohl")), Form);
		for (const FKernTestRoute& Route : FiveRoutes)
		{
			FOutpostKernTreeInstance Tree;
			Tree.Mesh = FName(TEXT("Hohl"));
			Tree.PosCm = FVector(Route.PointsCm[0].X + 1200.f, Route.PointsCm[0].Y, -200.f);
			Tree.Scale = FVector::OneVector;
			Tree.SocketIndices = { 0 };
			Trees.Instances.Add(Tree);
		}
	}

	// Build 40 m x 40 m spatial grid and verify every row is indexed strictly once (no duplicates, none missing).
	FOutpostKernPatchSpatialGrid Grid;
	Grid.BuildFrom(Patches, 4000.f);
	TestEqual(TEXT("Spatial grid indexed exact patch row count"), Grid.IndexedRowCount, Patches.Rows.Num());
	int32 TotalIndexedEntries = 0;
	for (const TPair<FIntPoint, TArray<int32>>& Cell : Grid.Cells)
	{
		TotalIndexedEntries += Cell.Value.Num();
	}
	TestEqual(TEXT("No duplicate or missing rows across spatial grid cells"), TotalIndexedEntries, Patches.Rows.Num());

	// 3. Fly camera along all 5 routes across all 3 quality tiers (0=Niedrig, 1=Mittel, 2=Hoch):
	//    Verify Spatial == BruteForce (no duplicates, none missing), tier monotonicity, and log visible counts per tier!
	for (int32 Tier = 0; Tier <= 2; ++Tier)
	{
		int32 MinPlants = MAX_int32;
		int32 MaxPlants = 0;
		int64 SumPlants = 0;
		int32 SampleCount = 0;

		for (const FKernTestRoute& Route : FiveRoutes)
		{
			for (int32 s = 0; s + 1 < Route.PointsCm.Num(); ++s)
			{
				for (int32 Step = 0; Step < 3; ++Step)
				{
					const double Alpha = static_cast<double>(Step) / 2.0;
					const FVector2D Pos2D = FMath::Lerp(Route.PointsCm[s], Route.PointsCm[s + 1], Alpha);
					const FVector CamPos(Pos2D.X, Pos2D.Y, 160.f);

					TArray<FOutpostKernEvaluatedInstance> SpatialInsts;
					TArray<FOutpostKernEvaluatedInstance> BruteInsts;
					FOutpostKernEvalStats Stats;
					OutpostSceneRules::EvaluateKernTreesWithDegrade(Trees, CamPos, EOutpostKernDegradeStage::None, SpatialInsts, &Stats);
					const int32 TreeInstCount = SpatialInsts.Num();
					OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, CamPos, Tier, EOutpostKernDegradeStage::None, SpatialInsts, &Stats);
					OutpostSceneRules::EvaluateKernPatches(Patches, CamPos, Tier, BruteInsts);

					const int32 SpatialPatchInstCount = SpatialInsts.Num() - TreeInstCount;
					TestEqual(
						FString::Printf(TEXT("Spatial grid matches brute-force on %s tier=%d (no missing/duplicate groups)"), Route.Name, Tier),
						SpatialPatchInstCount, BruteInsts.Num());

					const int32 VisiblePlants = Stats.TotalVisiblePlants();
					MinPlants = FMath::Min(MinPlants, VisiblePlants);
					MaxPlants = FMath::Max(MaxPlants, VisiblePlants);
					SumPlants += VisiblePlants;
					SampleCount++;
				}
			}
		}

		const float AvgPlants = SampleCount > 0 ? static_cast<float>(SumPlants) / static_cast<float>(SampleCount) : 0.f;
		UE_LOG(LogTemp, Display, TEXT("outpost scene K2 [5-Routes Report] Tier %d (%s): samples=%d visiblePlants min=%d avg=%.1f max=%d (data=%s)"),
			Tier,
			Tier == 0 ? TEXT("Niedrig") : (Tier == 1 ? TEXT("Mittel") : TEXT("Hoch")),
			SampleCount, MinPlants, AvgPlants, MaxPlants,
			bLoadedRealData ? TEXT("real-json") : TEXT("synthetic-5routes"));
		TestTrue(TEXT("Five-route flight produced valid samples"), SampleCount >= 20 && MaxPlants > 0);
	}

	// Verify tier monotonicity at the start of Route 4 (Kernwald main route).
	const FVector ProbeCam(FiveRoutes[3].PointsCm[0].X, FiveRoutes[3].PointsCm[0].Y, 160.f);
	TArray<FOutpostKernEvaluatedInstance> Tier0Out, Tier1Out, Tier2Out;
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, ProbeCam, 0, EOutpostKernDegradeStage::None, Tier0Out);
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, ProbeCam, 1, EOutpostKernDegradeStage::None, Tier1Out);
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, ProbeCam, 2, EOutpostKernDegradeStage::None, Tier2Out);
	TestTrue(TEXT("Tier monotonicity: Tier0 <= Tier1 <= Tier2"), Tier0Out.Num() <= Tier1Out.Num() && Tier1Out.Num() <= Tier2Out.Num());

	// 4. Verify ordered fallback degradation (0 -> 1 drops attachments, 2 shortens far, 3 lowers patch tier, 4 tightens tree LODs while keeping trunks).
	FOutpostKernEvalStats Deg0, Deg1, Deg3;
	TArray<FOutpostKernEvaluatedInstance> OutD0, OutD1, OutD3;
	const FVector TreeCam = Trees.Instances.IsEmpty() ? ProbeCam : (Trees.Instances[0].PosCm + FVector(120.f, 0.f, 150.f));
	OutpostSceneRules::EvaluateKernTreesWithDegrade(Trees, TreeCam, EOutpostKernDegradeStage::None, OutD0, &Deg0);
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, TreeCam, 2, EOutpostKernDegradeStage::None, OutD0, &Deg0);
	OutpostSceneRules::EvaluateKernTreesWithDegrade(Trees, TreeCam, EOutpostKernDegradeStage::DropAttachmentsAndTrimFog, OutD1, &Deg1);
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, TreeCam, 2, EOutpostKernDegradeStage::DropAttachmentsAndTrimFog, OutD1, &Deg1);
	OutpostSceneRules::EvaluateKernTreesWithDegrade(Trees, TreeCam, EOutpostKernDegradeStage::LowerGroundPatchTier, OutD3, &Deg3);
	OutpostSceneRules::EvaluateKernPatchesSpatial(Patches, Grid, TreeCam, 2, EOutpostKernDegradeStage::LowerGroundPatchTier, OutD3, &Deg3);

	TestEqual(TEXT("Degrade stage 1 drops tree attachments to 0"), Deg1.VisibleAttachments, 0);
	TestEqual(TEXT("Degrade stage 1 keeps all tree trunks"), Deg1.VisibleTrees, Deg0.VisibleTrees);
	TestEqual(TEXT("Degrade stage 3 disables far silhouettes"), Deg3.VisibleFarGroups, 0);
	TestTrue(TEXT("Degrade stage 3 lowers total instance count vs stage 0"), OutD3.Num() <= OutD0.Num());

	// Verify automatic hysteresis stepping (3s over budget -> degrade; 8s under budget -> recover).
	float OverSec = 0.f, UnderSec = 0.f;
	EOutpostKernDegradeStage AutoStage = EOutpostKernDegradeStage::None;
	for (int32 i = 0; i < 4; ++i)
	{
		AutoStage = OutpostSceneRules::StepKernDegradeStage(AutoStage, 1.0f, 24.f, 16.67f, true, OverSec, UnderSec);
	}
	TestEqual(TEXT("Sustained over-budget frame time degrades to stage 1"), static_cast<uint8>(AutoStage), static_cast<uint8>(EOutpostKernDegradeStage::DropAttachmentsAndTrimFog));
	for (int32 i = 0; i < 9; ++i)
	{
		AutoStage = OutpostSceneRules::StepKernDegradeStage(AutoStage, 1.0f, 11.f, 16.67f, false, OverSec, UnderSec);
	}
	TestEqual(TEXT("Sustained healthy frame time recovers back to stage 0"), static_cast<uint8>(AutoStage), static_cast<uint8>(EOutpostKernDegradeStage::None));

	// 5. Verify staggered multi-frame HISM bucket update queue on AOutpostScene (does not flush all buckets in 1 frame when bFlushAll=false).
	{
		FTestConsoleVariable MaxBucketsCVar(TEXT("outpost.KernMaxBucketUpdatesPerFrame"));
		MaxBucketsCVar.Set(TEXT("1"));

		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->AddToRoot();
		GI->Init();
		UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneKernStaggerWorld"));
		if (TestNotNull(TEXT("Stagger test world created"), TestWorld))
		{
			TestWorld->SetGameInstance(GI);
			FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
			WC.SetCurrentWorld(TestWorld);
			TestWorld->InitializeActorsForPlay(FURL());

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (TestNotNull(TEXT("Scene spawned for staggered update check"), Scene))
			{
				Scene->SetKernForestForTests(Trees, Patches);
				Scene->StepKernForestUpdateForTests(ProbeCam, 2, /*bFlushAll=*/false);
				const int32 RemainingAfterFrame1 = Scene->GetPendingKernBucketUpdateCount();
				TestTrue(TEXT("Staggered update leaves remaining buckets for subsequent frames"), RemainingAfterFrame1 > 0);
				for (int32 Frame = 0; Frame < 64 && Scene->GetPendingKernBucketUpdateCount() > 0; ++Frame)
				{
					Scene->FlushKernPendingUpdatesForTests(false);
				}
				TestEqual(TEXT("All staggered bucket updates drained cleanly across frames"), Scene->GetPendingKernBucketUpdateCount(), 0);
			}

			GEngine->DestroyWorldContext(TestWorld);
			TestWorld->DestroyWorld(false);
		}
		GI->Shutdown();
		GI->RemoveFromRoot();
	}

	// 6. Verify optional Wege.json path parts: collision ONLY where explicitly requested (collision:true or useUCX:true).
	const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("KernPathsTest");
	IFileManager::Get().MakeDirectory(*TempDir, true);
	const FString WegePath = TempDir / TEXT("Wege.json");
	const FString WegeJson = TEXT(R"JSON({
		"instances": [
			{ "mesh": "SM_Weg_Steg", "cm": [-3800, -15000, -100], "yaw": 0, "scale": [1, 1, 1], "collision": true },
			{ "mesh": "SM_Weg_Kies", "cm": [-3800, -14000, -100], "yaw": 0, "scale": [1, 1, 1] },
			{ "mesh": "SM_Weg_Bruecke", "cm": [-3800, -13000, -100], "yaw": 0, "scale": [1, 1, 1], "useUCX": true }
		]
	})JSON");
	TestTrue(TEXT("Wege.json written"), FFileHelper::SaveStringToFile(WegeJson, *WegePath));
	FOutpostSceneFile ParsedPaths;
	FString PathErr;
	const bool bPathsOk = OutpostSceneRules::ParseKernPathsFile(WegePath, ParsedPaths, &PathErr);
	IFileManager::Get().Delete(*WegePath, false, true);
	if (TestTrue(FString::Printf(TEXT("Wege.json parsed (%s)"), *PathErr), bPathsOk) && TestEqual(TEXT("3 path parts parsed"), ParsedPaths.Instances.Num(), 3))
	{
		TestFalse(TEXT("Path file defaults bUseFbxCollisionByDefault to false"), ParsedPaths.bUseFbxCollisionByDefault);
		TestTrue(TEXT("SM_Weg_Steg (collision:true) has blocking collision"), ParsedPaths.Instances[0].bUseUCX);
		TestFalse(TEXT("SM_Weg_Kies (no collision flag) has NO collision"), ParsedPaths.Instances[1].bUseUCX);
		TestTrue(TEXT("SM_Weg_Bruecke (useUCX:true) has blocking collision"), ParsedPaths.Instances[2].bUseUCX);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneKernwaldVergeLodTest,
	"Outpost.Scene.KernwaldVergeLodAndBackwardCompat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSceneKernwaldVergeLodTest::RunTest(const FString&)
{
	const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("KernVergeTest");
	IFileManager::Get().MakeDirectory(*TempDir, true);

	// 1. Backward compatibility: Wege.json WITHOUT "verge" parses cleanly with 0 verge tufts.
	const FString NoVergePath = TempDir / TEXT("Wege_NoVerge.json");
	const FString NoVergeJson = TEXT(R"JSON({
		"instances": [
			{ "mesh": "SM_Weg_Kies", "cm": [0, 0, 0], "yaw": 0, "scale": [1, 1, 1] }
		]
	})JSON");
	TestTrue(TEXT("Write legacy Wege.json without verge"), FFileHelper::SaveStringToFile(NoVergeJson, *NoVergePath));
	FOutpostSceneFile LegacyPaths;
	FOutpostKernVergeData LegacyVerge;
	FString Err;
	TestTrue(TEXT("Legacy Wege.json without verge parses cleanly"),
		OutpostSceneRules::ParseKernPathsFile(NoVergePath, LegacyPaths, &Err, &LegacyVerge));
	TestEqual(TEXT("Legacy Wege.json still yields 1 path instance"), LegacyPaths.Instances.Num(), 1);
	TestFalse(TEXT("Legacy Wege.json marks bHasVergeArray = false"), LegacyVerge.bHasVergeArray);
	TestEqual(TEXT("Legacy Wege.json yields 0 verge tufts"), LegacyVerge.Tufts.Num(), 0);
	IFileManager::Get().Delete(*NoVergePath, false, true);

	// 2. New jam/pflanzen 183cb813 format: Wege.json WITH "verge" grass tufts & "vergeLodM" thresholds
	//    Tier 0: [6, 14, 32] m | Tier 1: [9, 23, 48] m | Tier 2: [12, 32, 72] m
	const FString VergePath = TempDir / TEXT("Wege_WithVerge.json");
	const FString VergeJson = TEXT(R"JSON({
		"instances": [
			{ "mesh": "SM_Weg_Kies", "cm": [0, 0, 0], "yaw": 0, "scale": [1, 1, 1], "useUCX": false }
		],
		"verge": [
			{ "mesh": "SM_Saum_0", "cm": [500, 0, 5000],  "yaw": 15, "pitch": 1, "roll": -1, "scale": [1.0, 1.0, 1.0], "zone": "wegsaum", "useUCX": false },
			{ "mesh": "SM_Saum_1", "cm": [1100, 0, 0],    "yaw": 45, "pitch": 0, "roll": 0,  "scale": [0.9, 0.9, 0.9], "zone": "wegsaum", "useUCX": false },
			{ "mesh": "SM_Saum_2", "cm": [2000, 0, 0],    "yaw": 90, "pitch": 0, "roll": 0,  "scale": [1.1, 1.1, 1.1], "zone": "wegsaum", "useUCX": false },
			{ "mesh": "SM_Saum_3", "cm": [3500, 0, 0],    "yaw": 0,  "pitch": 0, "roll": 0,  "scale": [1.0, 1.0, 1.0], "zone": "wegsaum", "useUCX": false },
			{ "mesh": "SM_Saum_0", "cm": [6000, 0, 0],    "yaw": 0,  "pitch": 0, "roll": 0,  "scale": [1.0, 1.0, 1.0], "zone": "wegsaum", "useUCX": false },
			{ "mesh": "SM_Saum_1", "cm": [7500, 0, 0],    "yaw": 0,  "pitch": 0, "roll": 0,  "scale": [1.0, 1.0, 1.0], "zone": "wegsaum", "useUCX": false }
		],
		"vergeLodM": [[6, 14, 32], [9, 23, 48], [12, 32, 72]]
	})JSON");
	TestTrue(TEXT("Write Wege.json with verge + vergeLodM"), FFileHelper::SaveStringToFile(VergeJson, *VergePath));

	FOutpostSceneFile Paths;
	FOutpostKernVergeData Verge;
	TestTrue(TEXT("Wege.json with verge parses cleanly"),
		OutpostSceneRules::ParseKernPathsFile(VergePath, Paths, &Err, &Verge));
	IFileManager::Get().Delete(*VergePath, false, true);

	TestTrue(TEXT("bHasVergeArray is true"), Verge.bHasVergeArray);
	TestEqual(TEXT("6 verge tufts parsed"), Verge.Tufts.Num(), 6);
	TestTrue(TEXT("Tier 0 thresholds are (6, 14, 32) m"), Verge.GetThresholdsM(0).Equals(FVector(6.0, 14.0, 32.0), 0.01));
	TestTrue(TEXT("Tier 1 thresholds are (9, 23, 48) m"), Verge.GetThresholdsM(1).Equals(FVector(9.0, 23.0, 48.0), 0.01));
	TestTrue(TEXT("Tier 2 thresholds are (12, 32, 72) m"), Verge.GetThresholdsM(2).Equals(FVector(12.0, 32.0, 72.0), 0.01));

	// 3. Verify horizontal distance comparison & culling beyond 32 / 48 / 72 m (tuft 0 is at 5 m horizontally, 50 m vertically -> MUST still be LOD 0!)
	FOutpostKernVergeSpatialGrid Grid;
	Grid.BuildFrom(Verge, 2000.f);
	const FVector Cam(0.f, 0.f, 0.f);

	// Tier 0 ([6, 14, 32] m): 5m->LOD0, 11m->LOD1, 20m->LOD2; 35m/60m/75m culled!
	TArray<FOutpostKernEvaluatedInstance> EvalT0;
	FOutpostKernEvalStats StatsT0;
	OutpostSceneRules::EvaluateKernVergeSpatial(Verge, Grid, Cam, 0, EOutpostKernDegradeStage::None, EvalT0, &StatsT0);
	TestEqual(TEXT("Tier 0 shows exactly 3 tufts (<= 32 m), culls 35/60/75 m"), EvalT0.Num(), 3);
	TestEqual(TEXT("Tier 0 stats VisibleVergeTufts matches"), StatsT0.VisibleVergeTufts, 3);
	auto FindLodAtX = [](const TArray<FOutpostKernEvaluatedInstance>& Arr, double TargetX) -> int32
	{
		for (const FOutpostKernEvaluatedInstance& E : Arr)
		{
			if (FMath::Abs(E.Transform.GetLocation().X - TargetX) < 10.0)
			{
				return E.MinLOD;
			}
		}
		return -1;
	};
	TestEqual(TEXT("Tier 0: 5 m horizontal (even with +50 m Z) is LOD 0"), FindLodAtX(EvalT0, 500.0), 0);
	TestEqual(TEXT("Tier 0: 11 m horizontal is LOD 1"), FindLodAtX(EvalT0, 1100.0), 1);
	TestEqual(TEXT("Tier 0: 20 m horizontal is LOD 2"), FindLodAtX(EvalT0, 2000.0), 2);
	TestEqual(TEXT("Tier 0: 35 m (> 32 m) is culled"), FindLodAtX(EvalT0, 3500.0), -1);

	// Tier 1 ([9, 23, 48] m): 5m->LOD0, 11m->LOD1, 20m->LOD1, 35m->LOD2; 60m/75m culled!
	TArray<FOutpostKernEvaluatedInstance> EvalT1;
	OutpostSceneRules::EvaluateKernVergeSpatial(Verge, Grid, Cam, 1, EOutpostKernDegradeStage::None, EvalT1, nullptr);
	TestEqual(TEXT("Tier 1 shows exactly 4 tufts (<= 48 m), culls 60/75 m"), EvalT1.Num(), 4);
	TestEqual(TEXT("Tier 1: 11 m is LOD 1"), FindLodAtX(EvalT1, 1100.0), 1);
	TestEqual(TEXT("Tier 1: 20 m is LOD 1"), FindLodAtX(EvalT1, 2000.0), 1);
	TestEqual(TEXT("Tier 1: 35 m is LOD 2"), FindLodAtX(EvalT1, 3500.0), 2);
	TestEqual(TEXT("Tier 1: 60 m (> 48 m) is culled"), FindLodAtX(EvalT1, 6000.0), -1);

	// Tier 2 ([12, 32, 72] m): 5m->LOD0, 11m->LOD0, 20m->LOD1, 35m->LOD2, 60m->LOD2; 75m culled!
	TArray<FOutpostKernEvaluatedInstance> EvalT2;
	OutpostSceneRules::EvaluateKernVergeSpatial(Verge, Grid, Cam, 2, EOutpostKernDegradeStage::None, EvalT2, nullptr);
	TestEqual(TEXT("Tier 2 shows exactly 5 tufts (<= 72 m), culls 75 m"), EvalT2.Num(), 5);
	TestEqual(TEXT("Tier 2: 11 m is LOD 0"), FindLodAtX(EvalT2, 1100.0), 0);
	TestEqual(TEXT("Tier 2: 20 m is LOD 1"), FindLodAtX(EvalT2, 2000.0), 1);
	TestEqual(TEXT("Tier 2: 35 m is LOD 2"), FindLodAtX(EvalT2, 3500.0), 2);
	TestEqual(TEXT("Tier 2: 60 m is LOD 2"), FindLodAtX(EvalT2, 6000.0), 2);
	TestEqual(TEXT("Tier 2: 75 m (> 72 m) is culled"), FindLodAtX(EvalT2, 7500.0), -1);

	// 4. Verify spatial grid matches brute-force scan with 0 duplicates & 0 misses
	FOutpostKernVergeSpatialGrid EmptyGrid;
	TArray<FOutpostKernEvaluatedInstance> EvalBrute;
	OutpostSceneRules::EvaluateKernVergeSpatial(Verge, EmptyGrid, Cam, 2, EOutpostKernDegradeStage::None, EvalBrute, nullptr);
	TestEqual(TEXT("Spatial grid and brute-force verge evaluation emit identical count"), EvalT2.Num(), EvalBrute.Num());

	// 5. Verify jam/pflanzen@4f88ccb "shrubs" + "shrubLodM" (pfadsaum & hang):
	//    - Missing "shrubs" keeps old behavior cleanly (0 shrubs)
	//    - Horizontal 3-threshold LOD (0 -> 1 -> 2 -> culled beyond 3rd threshold)
	//    - Single-LOD models (MaxAvailableLod == 0) ALWAYS stay at LOD0 until culled beyond 3rd threshold!
	{
		FOutpostKernVergeData LegacyShrubs;
		TestTrue(TEXT("Legacy Wege.json without shrubs parses cleanly"),
			FFileHelper::SaveStringToFile(NoVergeJson, *NoVergePath)
			&& OutpostSceneRules::ParseKernPathsFile(NoVergePath, LegacyPaths, &Err, &LegacyVerge, &LegacyShrubs));
		IFileManager::Get().Delete(*NoVergePath, false, true);
		TestFalse(TEXT("Legacy Wege.json marks shrubs bHasVergeArray = false"), LegacyShrubs.bHasVergeArray);
		TestEqual(TEXT("Legacy Wege.json yields 0 shrubs"), LegacyShrubs.Tufts.Num(), 0);

		const FString ShrubsPath = TempDir / TEXT("Wege_WithShrubs.json");
		const FString ShrubsJson = TEXT(R"JSON({
			"instances": [
				{ "mesh": "SM_Weg_Wild_0", "cm": [0, 0, 0], "yaw": 0, "scale": [1, 1, 1], "zone": "pfad", "useUCX": false }
			],
			"shrubs": [
				{ "mesh": "SM_Fleck_Farn",  "cm": [500, 0, 6000],  "yaw": 10, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "pfadsaum", "useUCX": false },
				{ "mesh": "SM_Fleck_Farn",  "cm": [1500, 0, 0],    "yaw": 20, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "pfadsaum", "useUCX": false },
				{ "mesh": "SM_Fleck_Farn",  "cm": [5000, 0, 0],    "yaw": 30, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "hang",     "useUCX": false },
				{ "mesh": "SM_Fleck_Moos",  "cm": [5000, 100, 0],  "yaw": 40, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "hang",     "useUCX": false },
				{ "mesh": "SM_Fleck_Farn",  "cm": [9000, 0, 0],    "yaw": 50, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "hang",     "useUCX": false },
				{ "mesh": "SM_Fleck_Farn",  "cm": [17000, 0, 0],   "yaw": 60, "pitch": 0, "roll": 0, "scale": [1, 1, 1], "zone": "hang",     "useUCX": false }
			],
			"shrubLodM": [[7, 21, 75], [10, 32, 118], [14, 45, 165]]
		})JSON");
		TestTrue(TEXT("Write Wege.json with shrubs + shrubLodM"), FFileHelper::SaveStringToFile(ShrubsJson, *ShrubsPath));

		FOutpostSceneFile ShrubPaths;
		FOutpostKernVergeData ParsedVerge;
		FOutpostKernVergeData ParsedShrubs;
		TestTrue(TEXT("Wege.json with shrubs parses cleanly"),
			OutpostSceneRules::ParseKernPathsFile(ShrubsPath, ShrubPaths, &Err, &ParsedVerge, &ParsedShrubs));
		IFileManager::Get().Delete(*ShrubsPath, false, true);

		TestTrue(TEXT("ParsedShrubs bHasVergeArray == true"), ParsedShrubs.bHasVergeArray);
		TestEqual(TEXT("6 shrubs parsed"), ParsedShrubs.Tufts.Num(), 6);
		TestTrue(TEXT("Shrub Tier 0 thresholds are (7, 21, 75) m"), ParsedShrubs.GetThresholdsM(0).Equals(FVector(7.0, 21.0, 75.0), 0.01));
		TestTrue(TEXT("Shrub Tier 1 thresholds are (10, 32, 118) m"), ParsedShrubs.GetThresholdsM(1).Equals(FVector(10.0, 32.0, 118.0), 0.01));
		TestTrue(TEXT("Shrub Tier 2 thresholds are (14, 45, 165) m"), ParsedShrubs.GetThresholdsM(2).Equals(FVector(14.0, 45.0, 165.0), 0.01));

		FOutpostKernVergeSpatialGrid ShrubGrid;
		ShrubGrid.BuildFrom(ParsedShrubs, 2000.f);
		// SM_Fleck_Farn has 3 LODs (MaxLod=2), SM_Fleck_Moos has only 1 LOD (MaxLod=0 -> must stay LOD0 at 50 m!).
		TMap<FName, int32> MeshMaxLod;
		MeshMaxLod.Add(FName(TEXT("SM_Fleck_Farn")), 2);
		MeshMaxLod.Add(FName(TEXT("SM_Fleck_Moos")), 0);

		TArray<FOutpostKernEvaluatedInstance> ShrubEvalT0;
		FOutpostKernEvalStats ShrubStatsT0;
		OutpostSceneRules::EvaluateKernShrubsSpatial(ParsedShrubs, ShrubGrid, Cam, 0, EOutpostKernDegradeStage::None, ShrubEvalT0, &ShrubStatsT0, &MeshMaxLod);
		TestEqual(TEXT("Shrub Tier 0 shows 4 shrubs <= 75 m, culls 90 m & 170 m"), ShrubEvalT0.Num(), 4);
		TestEqual(TEXT("Shrub Tier 0 stats VisibleShrubs matches"), ShrubStatsT0.VisibleShrubs, 4);

		auto FindShrubLod = [](const TArray<FOutpostKernEvaluatedInstance>& Arr, FName Mesh, double TargetX) -> int32
		{
			for (const FOutpostKernEvaluatedInstance& E : Arr)
			{
				if (E.Mesh == Mesh && FMath::Abs(E.Transform.GetLocation().X - TargetX) < 10.0)
				{
					return E.MinLOD;
				}
			}
			return -1;
		};
		TestEqual(TEXT("Shrub Tier 0: 5 m horizontal (even with +60 m Z) is LOD 0"), FindShrubLod(ShrubEvalT0, FName(TEXT("SM_Fleck_Farn")), 500.0), 0);
		TestEqual(TEXT("Shrub Tier 0: 15 m (7..21 m) is LOD 1"), FindShrubLod(ShrubEvalT0, FName(TEXT("SM_Fleck_Farn")), 1500.0), 1);
		TestEqual(TEXT("Shrub Tier 0: 50 m (21..75 m) multi-LOD is LOD 2"), FindShrubLod(ShrubEvalT0, FName(TEXT("SM_Fleck_Farn")), 5000.0), 2);
		TestEqual(TEXT("Shrub Tier 0: 50 m single-LOD model stays at LOD 0"), FindShrubLod(ShrubEvalT0, FName(TEXT("SM_Fleck_Moos")), 5000.0), 0);
		TestEqual(TEXT("Shrub Tier 0: 90 m (> 75 m) is culled"), FindShrubLod(ShrubEvalT0, FName(TEXT("SM_Fleck_Farn")), 9000.0), -1);

		// Tier 2 ([14, 45, 165] m): 90 m is LOD 2, 170 m is culled!
		TArray<FOutpostKernEvaluatedInstance> ShrubEvalT2;
		OutpostSceneRules::EvaluateKernShrubsSpatial(ParsedShrubs, ShrubGrid, Cam, 2, EOutpostKernDegradeStage::None, ShrubEvalT2, nullptr, &MeshMaxLod);
		TestEqual(TEXT("Shrub Tier 2 shows 5 shrubs <= 165 m, culls 170 m"), ShrubEvalT2.Num(), 5);
		TestEqual(TEXT("Shrub Tier 2: 90 m is LOD 2"), FindShrubLod(ShrubEvalT2, FName(TEXT("SM_Fleck_Farn")), 9000.0), 2);
		TestEqual(TEXT("Shrub Tier 2: 170 m (> 165 m) is culled"), FindShrubLod(ShrubEvalT2, FName(TEXT("SM_Fleck_Farn")), 17000.0), -1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneH8BroodReleaseRingfallTest,
	"Outpost.Scene.H8BroodReleaseRingfall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FOutpostSceneH8BroodReleaseRingfallTest::RunTest(const FString&)
{
	// 1. Parse combined core.json having BOTH kit-level "service" AND top-level "events.h8_brood_release" (core_install.py 6bbc6b9).
	const FString TempCorePath = FPaths::ProjectIntermediateDir() / TEXT("H8RingfallTest/core.json");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(TempCorePath), true);

	// Build 12 tracks x 17 keys matching ringfall/szene.json schema (staggered end times 1.542 .. 1.590 s).
	FString TracksJson;
	for (int32 ti = 0; ti < 12; ++ti)
	{
		if (ti > 0) { TracksJson += TEXT(","); }
		const float EndTime = 1.542f + static_cast<float>(ti) * 0.004f; // 1.542 .. 1.586 (<= 1.59)
		FString KeysJson;
		for (int32 ki = 0; ki < 17; ++ki)
		{
			if (ki > 0) { KeysJson += TEXT(","); }
			const float Frac = static_cast<float>(ki) / 16.f;
			const float T = EndTime * Frac;
			const float X = -1500.f + static_cast<float>(ti * 50) + 600.f * Frac;
			const float Y = 1800.f - 400.f * Frac;
			const float Z = -1500.f - 1000.f * Frac;
			KeysJson += FString::Printf(TEXT("{\"timeSec\":%.4f,\"cm\":[%.2f,%.2f,%.2f],\"pitch\":%.2f,\"yaw\":%.2f,\"roll\":%.2f}"),
				T, X, Y, Z, 60.f * Frac, -20.f + 90.f * Frac, 140.f * Frac);
		}
		TracksJson += FString::Printf(TEXT("{\"sourceIndex\":%d,\"instanceIndex\":%d,\"groundIndex\":%d,\"keys\":[%s]}"),
			133 + (ti % 4), 100 + ti, 200 + ti, *KeysJson);
	}

	const FString CoreJson = FString::Printf(TEXT(R"JSON({
		"service": {
			"events": {
				"gun_breech": { "hide": ["gun_breech"], "show": [] }
			}
		},
		"events": {
			"h8_brood_release": {
				"durationSec": 1.59,
				"caveIndices": [133, 134, 135, 136],
				"caveLightIndices": [50, 51, 52, 53],
				"reset":   { "intact": true,  "show": [], "hide": ["ring_falling", "ring_ground", "ring_torn"] },
				"release": { "intact": false, "show": ["ring_falling", "ring_torn"], "hide": ["ring_ground"] },
				"after":   { "intact": false, "show": ["ring_ground", "ring_torn"], "hide": ["ring_falling"] },
				"tracks": [%s]
			}
		}
	})JSON"), *TracksJson);

	TestTrue(TEXT("core.json with service + h8_brood_release written"), FFileHelper::SaveStringToFile(CoreJson, *TempCorePath));
	FOutpostCoreConfig Cfg;
	FString Err;
	const bool bParsed = OutpostSceneRules::ParseCoreFile(TempCorePath, Cfg, &Err);
	IFileManager::Get().Delete(*TempCorePath, false, true);
	if (!TestTrue(FString::Printf(TEXT("core.json parsed (%s)"), *Err), bParsed))
	{
		return false;
	}
	TestTrue(TEXT("Kit-level service event still parsed alongside top-level events"), Cfg.Events.Contains(TEXT("gun_breech")));
	const FOutpostTimedTrackEventDef* Ev = Cfg.TimedTrackEvents.Find(TEXT("h8_brood_release"));
	if (!TestNotNull(TEXT("h8_brood_release timed track event parsed"), Ev))
	{
		return false;
	}
	TestEqual(TEXT("12 tracks parsed"), Ev->Tracks.Num(), 12);
	TestEqual(TEXT("17 keys on track 0"), Ev->Tracks[0].Keys.Num(), 17);
	TestEqual(TEXT("4 caveIndices parsed"), Ev->CaveIndices.Num(), 4);
	TestEqual(TEXT("4 caveLightIndices parsed"), Ev->CaveLightIndices.Num(), 4);

	// 2. Pure sampler verification against ring_state.py rules (reset, start, mid-flight linear lerp, staggered swap, after).
	FOutpostTimedTrackSampleResult SReset, SMid, SStagger, SAfter;
	OutpostSceneRules::SampleTimedTrackEvent(*Ev, -0.25f, SReset);
	TestEqual(TEXT("t=-0.25 is Reset"), static_cast<uint8>(SReset.Phase), static_cast<uint8>(EOutpostTimedTrackPhase::Reset));
	TestTrue(TEXT("Reset keeps arch intact"), SReset.bIntact);
	TestFalse(TEXT("Reset hides flying piece 0"), SReset.InstanceVisibility.FindRef(100));
	TestFalse(TEXT("Reset hides ground pile 0"), SReset.InstanceVisibility.FindRef(200));

	OutpostSceneRules::SampleTimedTrackEvent(*Ev, Ev->Tracks[0].Keys[8].TimeSec, SMid);
	TestEqual(TEXT("t=mid is Release"), static_cast<uint8>(SMid.Phase), static_cast<uint8>(EOutpostTimedTrackPhase::Release));
	TestFalse(TEXT("Release hides intact arch"), SMid.bIntact);
	TestTrue(TEXT("Mid-flight shows flying piece 0"), SMid.InstanceVisibility.FindRef(100));
	TestFalse(TEXT("Mid-flight hides ground pile 0"), SMid.InstanceVisibility.FindRef(200));
	if (const FTransform* Pose0 = SMid.FlyingPoses.Find(100))
	{
		TestTrue(TEXT("Mid-flight track 0 matches exact keyframe 8 pos"),
			Pose0->GetLocation().Equals(FVector(-1200.f, 1600.f, -2000.f), 0.5f));
	}

	// At t=1.550s, track 0 (ends 1.542s) has already swapped to groundIndex, while track 11 (ends 1.586s) is still flying!
	OutpostSceneRules::SampleTimedTrackEvent(*Ev, 1.550f, SStagger);
	TestFalse(TEXT("Track 0 stopped flying at 1.550s"), SStagger.InstanceVisibility.FindRef(100));
	TestTrue(TEXT("Track 0 swapped to ground pile at 1.550s"), SStagger.InstanceVisibility.FindRef(200));
	TestTrue(TEXT("Track 11 still flying at 1.550s"), SStagger.InstanceVisibility.FindRef(111));
	TestFalse(TEXT("Track 11 ground pile still hidden at 1.550s"), SStagger.InstanceVisibility.FindRef(211));

	OutpostSceneRules::SampleTimedTrackEvent(*Ev, 1.59f, SAfter);
	TestEqual(TEXT("t=1.59 is After"), static_cast<uint8>(SAfter.Phase), static_cast<uint8>(EOutpostTimedTrackPhase::After));
	TestFalse(TEXT("After keeps arch hidden"), SAfter.bIntact);
	TestFalse(TEXT("After hides all flying pieces"), SAfter.InstanceVisibility.FindRef(111));
	TestTrue(TEXT("After shows all ground piles"), SAfter.InstanceVisibility.FindRef(211));

	// 3. Actor runtime test: live release, mid-flight late join, immediate after (reload), and reset from mid-flight & after.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostSceneRingfallTestWorld"));
	if (TestNotNull(TEXT("Ringfall test world created"), TestWorld))
	{
		TestWorld->SetGameInstance(GI);
		FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
		WC.SetCurrentWorld(TestWorld);
		TestWorld->InitializeActorsForPlay(FURL());

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Scene spawned for ringfall test"), Scene))
		{
			TMap<int32, UStaticMeshComponent*> BastionComps, CaveComps;
			TMap<int32, ULocalLightComponent*> CaveLights;
			TMap<FName, TArray<UStaticMeshComponent*>> SwitchComps;

			auto MakeComp = [&](bool bBlocking) -> UStaticMeshComponent*
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Scene);
				C->SetMobility(EComponentMobility::Movable);
				C->SetupAttachment(Scene->GetRootComponent());
				C->SetCollisionEnabled(bBlocking ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				C->RegisterComponent();
				return C;
			};
			for (int32 ti = 0; ti < 12; ++ti)
			{
				BastionComps.Add(100 + ti, MakeComp(false));
				BastionComps.Add(200 + ti, MakeComp(false));
			}
			for (int32 ci = 133; ci <= 136; ++ci)
			{
				CaveComps.Add(ci, MakeComp(true));
			}
			for (int32 li = 50; li <= 53; ++li)
			{
				UPointLightComponent* L = NewObject<UPointLightComponent>(Scene);
				L->SetMobility(EComponentMobility::Movable);
				L->SetupAttachment(Scene->GetRootComponent());
				L->RegisterComponent();
				CaveLights.Add(li, L);
			}
			UStaticMeshComponent* TornComp = MakeComp(false);
			SwitchComps.FindOrAdd(TEXT("ring_torn")).Add(TornComp);

			Scene->RegisterTimedTrackSetupForTests(Cfg, BastionComps, CaveComps, CaveLights, SwitchComps);

			// Apply mid-flight state (t = 0.771s): intact arch + collision + 4 lights OFF, torn ON, flying pieces ON with NoCollision & no physics.
			TestTrue(TEXT("ApplyTimedTrackEventAtElapsed(0.771)"), Scene->ApplyTimedTrackEventAtElapsed(TEXT("h8_brood_release"), 0.771f));
			TestFalse(TEXT("Cave arch 133 hidden during release"), CaveComps[133]->IsVisible());
			TestEqual(TEXT("Cave arch 133 collision disabled during release"), CaveComps[133]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			TestFalse(TEXT("Cave light 50 off during release"), CaveLights[50]->IsVisible());
			TestTrue(TEXT("ring_torn visible during release"), TornComp->IsVisible());
			TestTrue(TEXT("Flying piece 0 visible during release"), BastionComps[100]->IsVisible());
			TestEqual(TEXT("Flying piece 0 has NoCollision"), BastionComps[100]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			TestFalse(TEXT("Flying piece 0 has no physics simulation"), BastionComps[100]->IsSimulatingPhysics());

			// Reset from mid-flight: restores arch + collision + lights, hides torn/flying/ground.
			TestTrue(TEXT("ResetTimedTrackEvent from mid-flight"), Scene->ResetTimedTrackEvent(TEXT("h8_brood_release")));
			TestEqual(TEXT("Phase back to Reset"), static_cast<uint8>(Scene->GetTimedTrackPhase(TEXT("h8_brood_release"))), static_cast<uint8>(EOutpostTimedTrackPhase::Reset));
			TestTrue(TEXT("Cave arch 133 restored visible"), CaveComps[133]->IsVisible());
			TestEqual(TEXT("Cave arch 133 collision restored"), CaveComps[133]->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
			TestTrue(TEXT("Cave light 50 restored on"), CaveLights[50]->IsVisible());
			TestFalse(TEXT("ring_torn hidden on reset"), TornComp->IsVisible());
			TestFalse(TEXT("Flying piece 0 hidden on reset"), BastionComps[100]->IsVisible());

			// Immediate save-reload / late-joiner 'after' state via ApplyCoreEvent(..., true):
			TestTrue(TEXT("ApplyCoreEvent(h8_brood_release, true) enters After"), Scene->ApplyCoreEvent(TEXT("h8_brood_release"), true));
			TestEqual(TEXT("Phase is After"), static_cast<uint8>(Scene->GetTimedTrackPhase(TEXT("h8_brood_release"))), static_cast<uint8>(EOutpostTimedTrackPhase::After));
			TestFalse(TEXT("Flying pieces hidden in After"), BastionComps[100]->IsVisible());
			TestTrue(TEXT("Ground piles visible in After"), BastionComps[200]->IsVisible());
			TestEqual(TEXT("Ground pile has NoCollision"), BastionComps[200]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			TestTrue(TEXT("ring_torn visible in After"), TornComp->IsVisible());

			// Reset from After also restores clean start state!
			TestTrue(TEXT("ResetTimedTrackEvent from After"), Scene->ResetTimedTrackEvent(TEXT("h8_brood_release")));
			TestTrue(TEXT("Cave arch 133 restored from After"), CaveComps[133]->IsVisible());
			TestFalse(TEXT("Ground pile 0 hidden after reset"), BastionComps[200]->IsVisible());
		}

		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	}
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostScenePropsEffectsTest,
	"Outpost.Scene.CorePropsAndEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FOutpostScenePropsEffectsTest::RunTest(const FString& Parameters)
{
	const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("CorePropsTest");
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString CorePath = TempDir / TEXT("core.json");
	const FString CoreJson = TEXT(R"JSON({
		"props": {
			"events": {
				"a2_welded": { "hide": ["a2_gear"], "show": ["a2_plate"] },
				"egg_group_0": { "show": ["shell_0"], "hide": [] },
				"overflight": { "show": ["streaks"], "hide": [] }
			},
			"phases": {
				"fertig": { "show": ["stores"], "hide": [] }
			},
			"effects": {
				"smoke": { "baseCm": [38000, -6400, 6866], "topCm": [38000, -6400, 14000], "radiusCm": 200 },
				"streaks": { "speedCmS": 22000, "durationSec": 2 }
			}
		}
	})JSON");
	TestTrue(TEXT("Write props core.json"), FFileHelper::SaveStringToFile(CoreJson, *CorePath));

	FOutpostCoreConfig Cfg;
	FString Err;
	TestTrue(TEXT("ParseCoreFile parses props dynamically"), OutpostSceneRules::ParseCoreFile(CorePath, Cfg, &Err));
	TestTrue(TEXT("a2_welded parsed"), Cfg.Events.Contains(TEXT("a2_welded")));
	TestTrue(TEXT("egg_group_0 parsed"), Cfg.Events.Contains(TEXT("egg_group_0")));
	TestTrue(TEXT("overflight parsed"), Cfg.Events.Contains(TEXT("overflight")));
	TestEqual(TEXT("Smoke effect parsed"), Cfg.SmokeEffects.Num(), 1);
	TestTrue(TEXT("Moving streaks effect parsed"), Cfg.MovingSwitchEffects.Contains(TEXT("streaks")));
	if (const FOutpostCoreMovingSwitchEffectDef* Mov = Cfg.MovingSwitchEffects.Find(TEXT("streaks")))
	{
		TestTrue(TEXT("streaks speedCmS == 22000"), FMath::IsNearlyEqual(Mov->SpeedCmS, 22000.f, 0.1f));
		TestTrue(TEXT("streaks durationSec == 2"), FMath::IsNearlyEqual(Mov->DurationSec, 2.f, 0.01f));
	}

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();
	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostCorePropsTestWorld"));
	WorldCtx.SetCurrentWorld(TestWorld);
	WorldCtx.OwningGameInstance = GI;
	TestWorld->SetGameInstance(GI);
	TestWorld->InitializeActorsForPlay(FURL());

	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>();
	if (TestNotNull(TEXT("Scene spawned"), Scene))
	{
		FOutpostSceneFile SceneFile;
		auto AddInst = [&](FName Sw, bool bHidden, bool bUcx, FVector Pos, float Yaw) -> int32
		{
			FOutpostSceneInstance I;
			I.SwitchName = Sw;
			I.bHasHiddenField = true;
			I.bHidden = bHidden;
			I.bUseUCX = bUcx;
			I.PosCm = Pos;
			I.Rotation = FRotator(0.f, Yaw, 0.f);
			return SceneFile.Instances.Add(I);
		};
		const int32 IdxGear = AddInst(TEXT("a2_gear"), false, true, FVector(0.f, 0.f, 0.f), 0.f);
		const int32 IdxPlate = AddInst(TEXT("a2_plate"), true, false, FVector(0.f, 0.f, 0.f), 0.f);
		const int32 IdxStores = AddInst(TEXT("stores"), true, true, FVector(100.f, 0.f, 0.f), 0.f);
		const int32 IdxStreak = AddInst(TEXT("streaks"), true, false, FVector(0.f, 0.f, 1000.f), 0.f);

		FOutpostSceneLightDef StreakLight;
		StreakLight.Kind = TEXT("point");
		StreakLight.SwitchName = TEXT("streaks");
		StreakLight.bHasHiddenField = true;
		StreakLight.bHidden = true;
		StreakLight.PosCm = FVector(10.f, 0.f, 1000.f);
		StreakLight.IntensityCd = 48.f;
		StreakLight.RangeCm = 239.f;
		StreakLight.MaxDrawCm = 1434.f;
		StreakLight.OwnerIndex = IdxStreak;
		SceneFile.Lights.Add(StreakLight);

		TMap<int32, UStaticMeshComponent*> Comps;
		for (int32 i = 0; i < SceneFile.Instances.Num(); ++i)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Scene);
			C->SetMobility(EComponentMobility::Movable);
			C->SetWorldLocationAndRotation(SceneFile.Instances[i].PosCm, SceneFile.Instances[i].Rotation);
			C->SetupAttachment(Scene->GetRootComponent());
			C->RegisterComponent();
			Comps.Add(i, C);
		}
		Scene->RegisterCoreSetupForTests(Cfg, SceneFile, Comps);
		Scene->SpawnSectionLightsForTests(SceneFile, FTransform::Identity, Comps);
		TestEqual(TEXT("Smoke plume registered from effects.smoke"), Scene->GetSmokePlumeCountForTest(), 1);

		// 1. a2_welded switches model + collision together.
		TestTrue(TEXT("a2_gear starts visible"), Comps[IdxGear]->IsVisible());
		TestEqual(TEXT("a2_gear starts with collision"), Comps[IdxGear]->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
		TestTrue(TEXT("ApplyCoreEvent(a2_welded)"), Scene->ApplyCoreEvent(TEXT("a2_welded"), true));
		TestFalse(TEXT("a2_gear hidden after a2_welded"), Comps[IdxGear]->IsVisible());
		TestEqual(TEXT("a2_gear collision removed after a2_welded"), Comps[IdxGear]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestTrue(TEXT("a2_plate visible after a2_welded"), Comps[IdxPlate]->IsVisible());

		// 2. Phase fertig shows stores (model + collision); returning to ruine hides stores again.
		Scene->ApplyCoreStateImmediate({}, EOutpostCourtyardState::Fertig);
		TestTrue(TEXT("stores visible in Fertig"), Comps[IdxStores]->IsVisible());
		TestEqual(TEXT("stores collision enabled in Fertig"), Comps[IdxStores]->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
		Scene->ApplyCoreStateImmediate({}, EOutpostCourtyardState::Ruine);
		TestFalse(TEXT("stores hidden again in Ruine"), Comps[IdxStores]->IsVisible());
		TestEqual(TEXT("stores collision disabled in Ruine"), Comps[IdxStores]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);

		// 3. overflight shows streaks + light, moves along local +X at 22000 cm/s, then hides and resets after 2s for replay.
		TestTrue(TEXT("ApplyCoreEvent(overflight, false) starts flight"), Scene->ApplyCoreEvent(TEXT("overflight"), false));
		TestTrue(TEXT("streaks active"), Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		TestTrue(TEXT("streak mesh visible"), Comps[IdxStreak]->IsVisible());
		TestTrue(TEXT("streak light visible"), Scene->GetBaseLightsForTests()[0]->IsVisible());

		Scene->StepMovingSwitchEffectsForTest(1.0f);
		TestTrue(TEXT("streak moved +22000 cm along local +X at t=1s"),
			FMath::IsNearlyEqual(Comps[IdxStreak]->GetComponentLocation().X, 22000.f, 5.f));
		TestTrue(TEXT("streak light moved +22000 cm with streak at t=1s"),
			FMath::IsNearlyEqual(Scene->GetBaseLightsForTests()[0]->GetComponentLocation().X, 22010.f, 5.f));

		Scene->StepMovingSwitchEffectsForTest(1.1f);
		TestFalse(TEXT("streaks inactive after 2s"), Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		TestFalse(TEXT("streak mesh hidden after 2s"), Comps[IdxStreak]->IsVisible());
		TestFalse(TEXT("streak light hidden after 2s"), Scene->GetBaseLightsForTests()[0]->IsVisible());
		TestTrue(TEXT("streak mesh reset to origin for repeat"),
			FMath::IsNearlyEqual(Comps[IdxStreak]->GetComponentLocation().X, 0.f, 1.f));
		TestTrue(TEXT("streak light reset to origin for repeat"),
			FMath::IsNearlyEqual(Scene->GetBaseLightsForTests()[0]->GetComponentLocation().X, 10.f, 1.f));

		// Repeat overflight works identically from origin.
		TestTrue(TEXT("Second overflight starts cleanly"), Scene->ApplyCoreEvent(TEXT("overflight"), false));
		TestTrue(TEXT("streaks active on second flight"), Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		Scene->StepMovingSwitchEffectsForTest(0.5f);
		TestTrue(TEXT("streak at +11000 cm on repeat at t=0.5s"),
			FMath::IsNearlyEqual(Comps[IdxStreak]->GetComponentLocation().X, 11000.f, 5.f));
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneH8BroodReleaseCrossSystemSyncTest,
	"Outpost.Scene.H8BroodReleaseCrossSystemSyncAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSceneH8BroodReleaseCrossSystemSyncTest::RunTest(const FString&)
{
	// End-to-end seam test verifying AOutpostBroodReleaseState <-> UOutpostQuestSubsystem <-> AOutpostQuestState <-> AOutpostScene:
	// 1) Single event name "h8_brood_release" fires strictly once.
	// 2) Boss encounter reset reverts BOTH quest state AND OutpostScene back to Reset (arch/lights restored).
	// 3) Re-triggering after reset cleanly enters Release/After again.
	FOutpostCoreConfig Cfg;
	FOutpostTimedTrackEventDef& Ev = Cfg.TimedTrackEvents.Add(OutpostBossRules::BroodReleaseWorldEventName);
	Ev.Name = OutpostBossRules::BroodReleaseWorldEventName;
	Ev.DurationSec = 1.59f;
	Ev.CaveIndices = { 133 };
	Ev.CaveLightIndices = { 50 };
	Ev.ResetState.bIntact = true;
	Ev.ResetState.Hide = { TEXT("ring_torn") };
	Ev.ReleaseState.bIntact = false;
	Ev.ReleaseState.Show = { TEXT("ring_torn") };
	Ev.AfterState.bIntact = false;
	Ev.AfterState.Show = { TEXT("ring_torn") };
	FOutpostTimedTrackDef Track;
	Track.SourceIndex = 133;
	Track.InstanceIndex = 100;
	Track.GroundIndex = 200;
	FOutpostTimedTrackKey K0; K0.TimeSec = 0.0f;  K0.PosCm = FVector(-1500.f, 1800.f, -1500.f);
	FOutpostTimedTrackKey K1; K1.TimeSec = 1.59f; K1.PosCm = FVector(-1500.f, 1800.f, -2600.f);
	Track.Keys = { K0, K1 };
	Ev.Tracks.Add(Track);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostH8SeamTestWorld"));
	if (TestNotNull(TEXT("H8 seam test world created"), TestWorld))
	{
		TestWorld->SetGameInstance(GI);
		FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
		WC.SetCurrentWorld(TestWorld);
		TestWorld->InitializeActorsForPlay(FURL());

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		AOutpostBroodReleaseState* Release = AOutpostBroodReleaseState::FindOrSpawn(TestWorld);
		UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(TestWorld);

		if (TestNotNull(TEXT("Scene spawned"), Scene)
			&& TestNotNull(TEXT("BroodReleaseState spawned"), Release)
			&& TestNotNull(TEXT("QuestSubsystem available"), QuestSys))
		{
			TMap<int32, UStaticMeshComponent*> BastionComps, CaveComps;
			TMap<int32, ULocalLightComponent*> CaveLights;
			TMap<FName, TArray<UStaticMeshComponent*>> SwitchComps;

			auto MakeComp = [&](bool bBlocking) -> UStaticMeshComponent*
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Scene);
				C->SetMobility(EComponentMobility::Movable);
				C->SetupAttachment(Scene->GetRootComponent());
				C->SetCollisionEnabled(bBlocking ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				C->RegisterComponent();
				return C;
			};
			BastionComps.Add(100, MakeComp(false));
			BastionComps.Add(200, MakeComp(false));
			CaveComps.Add(133, MakeComp(true));
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Scene);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetupAttachment(Scene->GetRootComponent());
			Light->RegisterComponent();
			CaveLights.Add(50, Light);
			SwitchComps.FindOrAdd(TEXT("ring_torn")).Add(MakeComp(false));

			Scene->RegisterTimedTrackSetupForTests(Cfg, BastionComps, CaveComps, CaveLights, SwitchComps);
			TestTrue(TEXT("Scene reports active timed-track meshes for h8_brood_release"),
				Scene->HasActiveTimedTrackMeshes(OutpostBossRules::BroodReleaseWorldEventName));

			// 1. Trigger once via Boss release actor -> propagates to QuestSubsystem AND OutpostScene!
			TestTrue(TEXT("First TriggerReleaseOnServer succeeds"), Release->TriggerReleaseOnServer(false));
			TestFalse(TEXT("Second TriggerReleaseOnServer is idempotent (fires strictly once)"), Release->TriggerReleaseOnServer(false));
			TestEqual(TEXT("ServerTriggerCount == 1"), Release->GetServerTriggerCount(), 1);
			TestTrue(TEXT("QuestSubsystem recorded h8_brood_release"), QuestSys->HasCoreWorldEvent(OutpostBossRules::BroodReleaseWorldEventName));
			TestTrue(TEXT("OutpostScene applied h8_brood_release"), Scene->HasCoreEventBeenApplied(OutpostBossRules::BroodReleaseWorldEventName));
			TestFalse(TEXT("Cave arch hidden after release"), CaveComps[133]->IsVisible());
			TestFalse(TEXT("Cave light off after release"), Light->IsVisible());

			// 2. Boss wipe reset reverts ALL THREE systems cleanly back to intact start state!
			Release->ResetReleaseOnServer();
			TestFalse(TEXT("BroodReleaseState reverted to intact"), Release->IsReleased());
			TestFalse(TEXT("QuestSubsystem removed h8_brood_release on reset"), QuestSys->HasCoreWorldEvent(OutpostBossRules::BroodReleaseWorldEventName));
			TestFalse(TEXT("OutpostScene cleared h8_brood_release on reset"), Scene->HasCoreEventBeenApplied(OutpostBossRules::BroodReleaseWorldEventName));
			TestEqual(TEXT("OutpostScene timed track phase reverted to Reset"),
				static_cast<uint8>(Scene->GetTimedTrackPhase(OutpostBossRules::BroodReleaseWorldEventName)),
				static_cast<uint8>(EOutpostTimedTrackPhase::Reset));
			TestTrue(TEXT("Cave arch restored visible after reset"), CaveComps[133]->IsVisible());
			TestTrue(TEXT("Cave light restored on after reset"), Light->IsVisible());

			// 3. Second victory after reset fires cleanly again!
			TestTrue(TEXT("TriggerReleaseOnServer succeeds again after reset"), Release->TriggerReleaseOnServer(true));
			TestTrue(TEXT("QuestSubsystem re-recorded h8_brood_release"), QuestSys->HasCoreWorldEvent(OutpostBossRules::BroodReleaseWorldEventName));
			TestEqual(TEXT("OutpostScene entered After immediately on instant trigger"),
				static_cast<uint8>(Scene->GetTimedTrackPhase(OutpostBossRules::BroodReleaseWorldEventName)),
				static_cast<uint8>(EOutpostTimedTrackPhase::After));
		}

		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	}
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSceneResetAllSwitchesStopsMovingEffectsTest,
	"Outpost.Scene.ResetAllSwitchesStopsMovingSwitchEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FOutpostSceneResetAllSwitchesStopsMovingEffectsTest::RunTest(const FString&)
{
	const FString TempDir = FPaths::ProjectIntermediateDir() / TEXT("ResetMovingSwitchTest");
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString CorePath = TempDir / TEXT("core.json");
	const FString CoreJson = TEXT(R"JSON({
		"props": {
			"events": {
				"overflight": { "show": ["streaks"], "hide": [] }
			},
			"effects": {
				"streaks": { "speedCmS": 22000, "durationSec": 2 }
			}
		}
	})JSON");
	TestTrue(TEXT("Write core.json for moving switch reset test"), FFileHelper::SaveStringToFile(CoreJson, *CorePath));

	FOutpostCoreConfig Cfg;
	FString Err;
	TestTrue(TEXT("ParseCoreFile parses moving switch effect"), OutpostSceneRules::ParseCoreFile(CorePath, Cfg, &Err));

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();
	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostResetMovingSwitchWorld"));
	WorldCtx.SetCurrentWorld(TestWorld);
	WorldCtx.OwningGameInstance = GI;
	TestWorld->SetGameInstance(GI);
	TestWorld->InitializeActorsForPlay(FURL());

	AOutpostScene* Scene = TestWorld->SpawnActor<AOutpostScene>();
	if (TestNotNull(TEXT("Scene spawned"), Scene))
	{
		FOutpostSceneFile SceneFile;
		FOutpostSceneInstance StreakInst;
		StreakInst.SwitchName = TEXT("streaks");
		StreakInst.bHasHiddenField = true;
		StreakInst.bHidden = true;
		StreakInst.bUseUCX = false;
		StreakInst.PosCm = FVector(0.f, 0.f, 1000.f);
		StreakInst.Rotation = FRotator::ZeroRotator;
		const int32 IdxStreak = SceneFile.Instances.Add(StreakInst);

		FOutpostSceneLightDef StreakLight;
		StreakLight.Kind = TEXT("point");
		StreakLight.SwitchName = TEXT("streaks");
		StreakLight.bHasHiddenField = true;
		StreakLight.bHidden = true;
		StreakLight.PosCm = FVector(10.f, 0.f, 1000.f);
		StreakLight.IntensityCd = 48.f;
		StreakLight.RangeCm = 239.f;
		StreakLight.MaxDrawCm = 1434.f;
		StreakLight.OwnerIndex = IdxStreak;
		SceneFile.Lights.Add(StreakLight);

		UStaticMeshComponent* StreakComp = NewObject<UStaticMeshComponent>(Scene);
		StreakComp->SetMobility(EComponentMobility::Movable);
		StreakComp->SetWorldLocationAndRotation(StreakInst.PosCm, StreakInst.Rotation);
		StreakComp->SetupAttachment(Scene->GetRootComponent());
		StreakComp->RegisterComponent();

		TMap<int32, UStaticMeshComponent*> Comps;
		Comps.Add(IdxStreak, StreakComp);
		Scene->RegisterCoreSetupForTests(Cfg, SceneFile, Comps);
		Scene->SpawnSectionLightsForTests(SceneFile, FTransform::Identity, Comps);

		// Start moving switch effect and advance mid-flight (t=0.5s -> +11000 cm).
		TestTrue(TEXT("Start overflight moving switch"), Scene->ApplyCoreEvent(TEXT("overflight"), false));
		TestTrue(TEXT("streaks active before reset"), Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		Scene->StepMovingSwitchEffectsForTest(0.5f);
		TestTrue(TEXT("streak mesh displaced to +11000 cm before reset"),
			FMath::IsNearlyEqual(StreakComp->GetComponentLocation().X, 11000.f, 5.f));
		TestTrue(TEXT("streak light displaced to +11010 cm before reset"),
			FMath::IsNearlyEqual(Scene->GetBaseLightsForTests()[0]->GetComponentLocation().X, 11010.f, 5.f));

		// ResetAllSwitchesToInitial MUST stop the moving switch effect and rewind mesh + light to BaseLocation!
		Scene->ResetAllSwitchesToInitial();
		TestFalse(TEXT("streaks inactive immediately after ResetAllSwitchesToInitial"),
			Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		TestTrue(TEXT("streak mesh rewound to X=0 after reset"),
			FMath::IsNearlyEqual(StreakComp->GetComponentLocation().X, 0.f, 1.f));
		TestTrue(TEXT("streak light rewound to X=10 after reset"),
			FMath::IsNearlyEqual(Scene->GetBaseLightsForTests()[0]->GetComponentLocation().X, 10.f, 1.f));
		TestFalse(TEXT("streak mesh hidden after reset"), StreakComp->IsVisible());
		TestFalse(TEXT("streak light hidden after reset"), Scene->GetBaseLightsForTests()[0]->IsVisible());

		// Subsequent ticks MUST NOT keep moving the reset switch!
		Scene->StepMovingSwitchEffectsForTest(0.5f);
		Scene->StepMovingSwitchEffectsForTest(2.0f);
		TestFalse(TEXT("streaks stays inactive on subsequent ticks"),
			Scene->IsMovingSwitchEffectActiveForTest(TEXT("streaks")));
		TestTrue(TEXT("streak mesh stays at X=0 on subsequent ticks"),
			FMath::IsNearlyEqual(StreakComp->GetComponentLocation().X, 0.f, 1.f));
		TestTrue(TEXT("streak light stays at X=10 on subsequent ticks"),
			FMath::IsNearlyEqual(Scene->GetBaseLightsForTests()[0]->GetComponentLocation().X, 10.f, 1.f));
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return !HasAnyErrors();
}

#endif
