#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostMap.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMapConfigAndCoordsTest,
	"Outpost.Map.ConfigAndCoords",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMapConfigAndCoordsTest::RunTest(const FString&)
{
	const FString MapsDir = FPaths::ProjectContentDir() / TEXT("Data/Maps");
	const FString ConfigPath = MapsDir / TEXT("ebenen.json");

	FOutpostMapConfig Config;
	FString Err;
	if (!TestTrue(FString::Printf(TEXT("ebenen.json loaded (%s)"), *Err), Config.LoadFromFile(ConfigPath, &Err)))
	{
		return false;
	}

	// Expected minimap diameters (176 m outside, 88 m hall, 44 m nest)
	TestEqual(TEXT("outside minimap diameter 176 m"), Config.GetLayer(EOutpostMapLayer::Outside).MinimapDiameterCm, 17600.f);
	TestEqual(TEXT("hall minimap diameter 88 m"), Config.GetLayer(EOutpostMapLayer::Hall).MinimapDiameterCm, 8800.f);
	TestEqual(TEXT("nest minimap diameter 44 m"), Config.GetLayer(EOutpostMapLayer::Nest).MinimapDiameterCm, 4400.f);

	// All 20 walkable zones from ebenen.json must resolve and all 3 staged PNG textures must exist.
	int32 TotalZones = 0;
	for (int32 i = 0; i < static_cast<int32>(EOutpostMapLayer::Count); ++i)
	{
		const EOutpostMapLayer Layer = static_cast<EOutpostMapLayer>(i);
		const FOutpostMapLayerDef& Def = Config.GetLayer(Layer);
		TotalZones += Def.Zones.Num();
		const FString ImagePath = FOutpostMapConfig::ResolveImagePath(MapsDir, Def.ImageFile);
		TestTrue(FString::Printf(TEXT("map texture exists for %s at %s"), *Def.Key.ToString(), *ImagePath),
			IFileManager::Get().FileExists(*ImagePath));

		for (const FName Zone : Def.Zones)
		{
			EOutpostMapLayer Resolved = EOutpostMapLayer::Outside;
			TestTrue(FString::Printf(TEXT("zone %s resolves"), *Zone.ToString()), Config.ResolveZoneToLayer(Zone, Resolved));
			TestEqual(FString::Printf(TEXT("zone %s maps to %s"), *Zone.ToString(), *Def.Key.ToString()),
				static_cast<uint8>(Resolved), static_cast<uint8>(Layer));
		}
	}
	TestEqual(TEXT("ebenen.json covers all 20 floor/ramp zones"), TotalZones, 20);

	// Coordinates in ebenen.json are Unreal coordinates: (PosXY - originXY) / sizeXY without flipping Y.
	const FVector2f TestPos(-200.f, 1500.f);
	const FVector2f OutsideUv = Config.WorldCmToImageUV(TestPos, EOutpostMapLayer::Outside);
	TestTrue(TEXT("outside U matches (-200 - -10000) / 19000"), FMath::IsNearlyEqual(OutsideUv.X, 9800.f / 19000.f, 1e-4f));
	TestTrue(TEXT("outside V matches (1500 - -24000) / 33000 without Y flip"), FMath::IsNearlyEqual(OutsideUv.Y, 25500.f / 33000.f, 1e-4f));

	const FVector2f NestUv = Config.WorldCmToImageUV(TestPos, EOutpostMapLayer::Nest);
	TestTrue(TEXT("nest U matches (-200 - -10000) / 12000"), FMath::IsNearlyEqual(NestUv.X, 9800.f / 12000.f, 1e-4f));
	TestTrue(TEXT("nest V matches (1500 - -2000) / 8000 without Y flip"), FMath::IsNearlyEqual(NestUv.Y, 3500.f / 8000.f, 1e-4f));

	const FVector2f Roundtrip = Config.ImageUVToWorldCm(NestUv, EOutpostMapLayer::Nest);
	TestTrue(TEXT("UV roundtrip recovers exact Unreal XY"), Roundtrip.Equals(TestPos, 0.1f));

	// Continuous zoom bounds: planet view -> minimap diameter in both wheel directions.
	FOutpostMapViewState View;
	const FVector2f CanvasSize(1280.f, 720.f);
	const FOutpostMapLayerDef& HallDef = Config.GetLayer(EOutpostMapLayer::Hall);
	View.JumpToPlanet(CanvasSize, HallDef);
	const float PlanetSpan = View.SpanMeters(CanvasSize);
	TestTrue(TEXT("planet zoom spans > 10,000 km"), PlanetSpan > 10000000.f);

	View.ZoomAtCursor(1.f, FVector2f::ZeroVector, CanvasSize, HallDef);
	TestTrue(TEXT("wheel in reduces span"), View.SpanMeters(CanvasSize) < PlanetSpan);
	View.ZoomAtCursor(-1.f, FVector2f::ZeroVector, CanvasSize, HallDef);
	TestTrue(TEXT("wheel out returns to planet span"), FMath::IsNearlyEqual(View.SpanMeters(CanvasSize), PlanetSpan, PlanetSpan * 0.02f));

	View.JumpToPlayer(TestPos, CanvasSize, HallDef);
	TestTrue(TEXT("closest zoom matches hall minimap diameter (88 m)"), FMath::IsNearlyEqual(View.SpanMeters(CanvasSize), 88.f, 0.5f));

	// Enemy visibility filter: only alive, awake, same-layer, nearby enemies are shown.
	TestTrue(TEXT("awake near same-layer enemy shown"),
		OutpostMap::ShouldShowEnemyOnMap(true, true, EOutpostMapLayer::Hall, EOutpostMapLayer::Hall, 1200.f, 4400.f));
	TestFalse(TEXT("sleeping near enemy hidden for sneaking"),
		OutpostMap::ShouldShowEnemyOnMap(true, false, EOutpostMapLayer::Hall, EOutpostMapLayer::Hall, 500.f, 4400.f));
	TestFalse(TEXT("awake enemy on other layer hidden"),
		OutpostMap::ShouldShowEnemyOnMap(true, true, EOutpostMapLayer::Nest, EOutpostMapLayer::Hall, 500.f, 4400.f));
	TestFalse(TEXT("awake enemy out of range hidden"),
		OutpostMap::ShouldShowEnemyOnMap(true, true, EOutpostMapLayer::Hall, EOutpostMapLayer::Hall, 9000.f, 4400.f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostMapGrayboxFloorTransitionsTest,
	"Outpost.Map.GrayboxFloorTransitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostMapGrayboxFloorTransitionsTest::RunTest(const FString&)
{
	const FString ConfigPath = FPaths::ProjectContentDir() / TEXT("Data/Maps/ebenen.json");
	FOutpostMapConfig MapConfig;
	if (!TestTrue(TEXT("ebenen.json loaded"), MapConfig.LoadFromFile(ConfigPath)))
	{
		return false;
	}

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostMapTransitionTestWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.OwningGameInstance = GI;
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* ArenaActor = TestWorld->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	USceneComponent* Root = NewObject<USceneComponent>(ArenaActor, TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	ArenaActor->SetRootComponent(Root);
	Root->RegisterComponent();

	int32 StaticCount = 0;
	const bool bBuilt = OutpostGraybox::BuildStaticArena(ArenaActor, Root, StaticCount);
	TestTrue(TEXT("graybox arena built for map floor checks"), bBuilt && StaticCount > 0);

	// Mandatory clemency.md vertical column check at X = -200, Y = 1500:
	// +2400 -> roof (Outside), 0 -> hall (Hall), -2600 -> nest (Nest).
	EOutpostMapLayer Layer = EOutpostMapLayer::Outside;

	TestTrue(TEXT("X=-200, Y=1500, Z=+2400 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, 2400.f), MapConfig, Layer));
	TestEqual(TEXT("Z=+2400 resolves to Outside (aussen_dach)"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Outside));

	TestTrue(TEXT("X=-200, Y=1500, Z=0 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, 0.f), MapConfig, Layer));
	TestEqual(TEXT("Z=0 resolves to Hall (raum4_innenhof)"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Hall));

	TestTrue(TEXT("X=-200, Y=1500, Z=-2600 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, -2600.f), MapConfig, Layer));
	TestEqual(TEXT("Z=-2600 resolves to Nest (nest6_hoehle)"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Nest));

	// Mandatory same-elevation doorway check (Z = 0): Vorplatz -> Eingangshalle -> Vorplatz.
	TestTrue(TEXT("Vorplatz at Z=0 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-3800.f, -7200.f, 0.f), MapConfig, Layer));
	TestEqual(TEXT("Vorplatz at Z=0 resolves to Outside"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Outside));

	TestTrue(TEXT("Eingangshalle at Z=0 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-3800.f, -5200.f, 0.f), MapConfig, Layer));
	TestEqual(TEXT("Eingangshalle at Z=0 resolves to Hall without height change"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Hall));

	TestTrue(TEXT("Return to Vorplatz at Z=0 detects floor"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-3800.f, -7200.f, 0.f), MapConfig, Layer));
	TestEqual(TEXT("Return to Vorplatz switches back to Outside"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Outside));

	// Uncertain contact (mid-air) must return false and preserve previous layer.
	const EOutpostMapLayer PreviousLayer = Layer;
	EOutpostMapLayer AirborneLayer = PreviousLayer;
	TestFalse(TEXT("Mid-air contact returns false"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, 5000.f), MapConfig, AirborneLayer));
	TestEqual(TEXT("Mid-air preserves previous layer"), static_cast<uint8>(AirborneLayer), static_cast<uint8>(PreviousLayer));

	// Lift cabin (nest_aufzug) -> Nest, stepping out at top (raum4_innenhof) -> Hall, at bottom (nest6_hoehle) -> Nest.
	TestTrue(TEXT("Lift cabin floor detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(800.f, 1800.f, -2590.f), MapConfig, Layer));
	TestEqual(TEXT("Lift cabin resolves to Nest"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Nest));
	TestTrue(TEXT("Lift exit into courtyard hall detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, 0.f), MapConfig, Layer));
	TestEqual(TEXT("Lift top exit switches to Hall"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Hall));
	TestTrue(TEXT("Lift bottom exit into cave detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-200.f, 1500.f, -2600.f), MapConfig, Layer));
	TestEqual(TEXT("Lift bottom exit switches to Nest"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Nest));

	// Ramps / stairs across all three layers.
	TestTrue(TEXT("Exterior ramp (aussen_zufahrt) detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-3800.f, -13900.f, 410.f), MapConfig, Layer));
	TestEqual(TEXT("Exterior ramp resolves to Outside"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Outside));

	TestTrue(TEXT("Hall stairs/ramp (raum4a_aufgang) detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(781.f, -2915.f, 320.f), MapConfig, Layer));
	TestEqual(TEXT("Hall ramp resolves to Hall"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Hall));

	TestTrue(TEXT("Root shaft ramp (nest2_wurzelschacht) detected"),
		OutpostMap::DetectSupportLayerAtLocation(TestWorld, FVector(-7072.f, 9.f, -610.f), MapConfig, Layer));
	TestEqual(TEXT("Root shaft ramp resolves to Nest"), static_cast<uint8>(Layer), static_cast<uint8>(EOutpostMapLayer::Nest));

	// Jumping character (MOVE_Falling) must NOT change layer; DetectCharacterLayer returns false and preserves previous layer.
	ACharacter* JumpChar = TestWorld->SpawnActor<ACharacter>(FVector(-200.f, 1500.f, 200.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Jump test character spawned"), JumpChar) && JumpChar->GetCharacterMovement())
	{
		JumpChar->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		EOutpostMapLayer JumpLayer = EOutpostMapLayer::Hall;
		TestFalse(TEXT("Jumping character yields uncertain support"), OutpostMap::DetectCharacterLayer(JumpChar, MapConfig, JumpLayer));
		TestEqual(TEXT("Jumping preserves current layer"), static_cast<uint8>(JumpLayer), static_cast<uint8>(EOutpostMapLayer::Hall));
	}

	// Full map input focus toggle (M): shows cursor & activates input without pausing the world; closing restores game-only mode.
	APlayerController* TestPC = TestWorld->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	AOutpostHUD* TestHud = TestWorld->SpawnActor<AOutpostHUD>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Map input test PC"), TestPC) && TestNotNull(TEXT("Map input test HUD"), TestHud))
	{
		FString LocalPlayerErr;
		if (ULocalPlayer* TestLP = GI->CreateLocalPlayer(0, LocalPlayerErr, false))
		{
			TestLP->PlayerController = TestPC;
			TestPC->SetPlayer(TestLP);
		}
		TestHud->PlayerOwner = TestPC;
		TestFalse(TEXT("World map starts closed"), TestHud->IsWorldMapOpen());
		TestHud->SetWorldMapOpen(true);
		TestTrue(TEXT("World map opens"), TestHud->IsWorldMapOpen());
		TestTrue(TEXT("World map input is active"), TestHud->IsWorldMapInputActive());
		TestTrue(TEXT("Mouse cursor shown while world map open"), TestPC->bShowMouseCursor);
		TestFalse(TEXT("Game stays unpaused while world map open"), TestWorld->IsPaused());

		TestHud->SetWorldMapOpen(false);
		TestFalse(TEXT("World map closes cleanly"), TestHud->IsWorldMapOpen());
		TestFalse(TEXT("Mouse cursor hidden after closing map"), TestPC->bShowMouseCursor);
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

#endif
