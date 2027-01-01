#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostGraybox.h"
#include "OutpostScene.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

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

	// Verify every world scene list matches the raw JSON instance count and has zero empty/unresolved mesh names.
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
				}
			}
			else
			{
				const FString AssetPath = OutpostSceneRules::ResolveMeshAssetPath(Inst.Mesh);
				if (AssetPath.IsEmpty() || !Inst.Mesh.ToString().StartsWith(TEXT("SM_")))
				{
					MissingModelEntries++;
				}
			}
		}
		TestEqual(FString::Printf(TEXT("%s has zero entries without valid model"), Spec.RelPath), MissingModelEntries, 0);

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

	// Courtyard SM_Hoch_Tuer mapping to its three graybox gates.
	TestEqual(TEXT("East door maps to sperre_osttor"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(2235.f, 0.f, 0.f)), FName(TEXT("sperre_osttor")));
	TestEqual(TEXT("South door maps to sperre_suedtor"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(0.f, 2235.f, 0.f)), FName(TEXT("sperre_suedtor")));
	TestEqual(TEXT("Roof door maps to sperre_dach"),
		OutpostSceneRules::ResolveCourtyardDoorGateId(FVector(1580.384f, 1580.384f, 600.f)), FName(TEXT("sperre_dach")));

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

		// When no imported meshes are present yet, graybox fallback blocks must remain visible.
		if (Scene->GetLoadedMeshCount() == 0)
		{
			const TArray<TObjectPtr<UStaticMeshComponent>>* DeckBoxes = ZoneMeshes.Find(TEXT("aussen_deck"));
			TestTrue(TEXT("Deck graybox fallback remains visible when mesh assets are missing"),
				DeckBoxes && !DeckBoxes->IsEmpty() && (*DeckBoxes)[0] && (*DeckBoxes)[0]->IsVisible());
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

#endif
