#include "OutpostArena.h"

#include "AI/NavigationSystemBase.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "OutpostEvents.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostLadder.h"
#include "OutpostLift.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "OutpostShapes.h"

AOutpostArena::AOutpostArena()
{
	OutpostShapes::RequireAssets();
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// Static floors keep players from treating them as moving platforms, which would disturb network movement.
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AOutpostArena::Block(const FVector& Location, const FVector& Size, const FLinearColor& Color, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = OutpostShapes::Add(this, RootComponent, OutpostShapes::EShape::Cube, Location, Size, Color, Rotation);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AOutpostArena::BeginPlay()
{
	Super::BeginPlay();
	if (bUseGraybox)
	{
		if (OutpostGraybox::BuildStaticArena(this, RootComponent, BuiltBoxCount, &GrayboxZoneMeshes, &GrayboxLights))
		{
			if (UWorld* World = GetWorld())
			{
				FActorSpawnParameters SceneParams;
				SceneParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Scene = World->SpawnActor<AOutpostScene>(FVector::ZeroVector, FRotator::ZeroRotator, SceneParams);
				if (Scene)
				{
					const AOutpostGameState* GS = World->GetGameState<AOutpostGameState>();
					const EOutpostCourtyardState InitialCourtyard = GS ? GS->GetCourtyardState() : EOutpostCourtyardState::Ruine;
					Scene->InitializeScene(&GrayboxZoneMeshes, InitialCourtyard, &GrayboxLights);
				}
				Events = World->SpawnActor<AOutpostEvents>(FVector::ZeroVector, FRotator::ZeroRotator, SceneParams);
				if (Events)
				{
					Events->InitializeEvents(Scene);
				}
				if (UOutpostLadderSubsystem* Ladders = World->GetSubsystem<UOutpostLadderSubsystem>())
				{
					Ladders->LoadFromGraybox();
				}
				if (World->GetNetMode() != NM_Client)
				{
					// AOutpostLift is replicated (bReplicates=true): spawn ONLY on server/standalone so clients never create a duplicate!
					Lift = World->SpawnActor<AOutpostLift>(FVector::ZeroVector, FRotator::ZeroRotator, SceneParams);
					if (Lift)
					{
						Lift->InitializeLift(0, &GrayboxZoneMeshes);
						if (World->GetNetMode() == NM_Standalone)
						{
							if (const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this); Save && Save->HasFlag(TEXT("broodmother_dead")))
							{
								Lift->ActivateAfterBossDead();
							}
						}
					}
				}
				else
				{
					// On NM_Client, hide the static graybox cabin boxes so the replicated server AOutpostLift cabin takes over cleanly.
					if (const TArray<TObjectPtr<UStaticMeshComponent>>* StaticCabin = GrayboxZoneMeshes.Find(TEXT("nest_aufzug")))
					{
						for (UStaticMeshComponent* Comp : *StaticCabin)
						{
							if (Comp)
							{
								Comp->SetVisibility(false);
								Comp->SetHiddenInGame(true);
								Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
								Comp->SetCanEverAffectNavigation(false);
							}
						}
					}
				}
			}
			BuildNavigation(ComputeNavigationBounds());
			return;
		}
		bUseGraybox = false;
	}
	if (UOutpostLadderSubsystem* Ladders = GetWorld() ? GetWorld()->GetSubsystem<UOutpostLadderSubsystem>() : nullptr)
	{
		Ladders->ClearLadders();
	}
	const FLinearColor Ground(0.10f, 0.11f, 0.08f), Wall(0.30f, 0.29f, 0.26f), Marble(0.55f, 0.54f, 0.50f), Moss(0.10f, 0.17f, 0.07f);
	const float H = HalfSize;
	Block(FVector(0, 0, -50), FVector(H * 2, H * 2, 100), Ground);
	Block(FVector(H, 0, 300), FVector(100, H * 2, 700), Wall);
	Block(FVector(-H, 0, 300), FVector(100, H * 2, 700), Wall);
	Block(FVector(0, H, 300), FVector(H * 2, 100, 700), Wall);
	Block(FVector(0, -H, 300), FVector(H * 2, 100, 700), Wall);

	// Cover at chest height, pillars to lose sight of enemies, and a platform to shoot from.
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector Direction = FRotator(0, i * 60.f + 20.f, 0).Vector();
		Block(Direction * 1150.f + FVector(0, 0, 55), FVector(70, 260, 110), i % 2 ? Marble : Moss, FRotator(0, i * 60.f + 20.f, 0));
		Block(Direction * 2150.f + FVector(0, 0, 250), FVector(150, 150, 500), Marble, FRotator(0, i * 60.f, 0));
	}
	Block(FVector(-2300, 1500, 110), FVector(900, 700, 220), Marble);
	Block(FVector(-1560, 1500, 92), FVector(700, 300, 40), Wall, FRotator(-18.5f, 0, 0));

	BuildNavigation(ComputeNavigationBounds());

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	auto Register = [this](USceneComponent* Component)
	{
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetupAttachment(RootComponent);
		Component->RegisterComponent();
	};
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetRelativeRotation(FRotator(-38, 35, 0));
	Sun->SetIntensity(4.2f);
	Sun->SetLightColor(FLinearColor(1.f, 0.90f, 0.74f));
	Sun->SetAtmosphereSunLight(true);
	Register(Sun);
	Register(NewObject<USkyAtmosphereComponent>(this));
	USkyLightComponent* Sky = NewObject<USkyLightComponent>(this);
	Sky->SetRealTimeCapture(true);
	Sky->SetIntensity(2.5f);
	Register(Sky);
	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetFogDensity(0.012f);
	Register(Fog);
}

void AOutpostArena::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Lift)
	{
		Lift->Destroy();
		Lift = nullptr;
	}
	if (Events)
	{
		Events->Destroy();
		Events = nullptr;
	}
	if (Scene)
	{
		Scene->Destroy();
		Scene = nullptr;
	}
	GrayboxZoneMeshes.Reset();
	GrayboxLights.Reset();
	if (NavBounds)
	{
		NavBounds->Destroy();
		NavBounds = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

FBox AOutpostArena::ComputeNavigationBounds() const
{
	if (bUseGraybox)
	{
		if (const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this); Data && Data->IsLoaded())
		{
			FBox Bounds(ForceInit);
			for (const FOutpostGrayboxBox& Box : Data->Boxes())
			{
				const float MaxHalf = Box.Size.GetAbsMax() * 0.5f;
				Bounds += FBox(Box.Center - FVector(MaxHalf), Box.Center + FVector(MaxHalf));
			}
			if (Bounds.IsValid)
			{
				return Bounds.ExpandBy(500.f);
			}
		}
	}
	return FBox(FVector(-HalfSize - 300.f, -HalfSize - 300.f, -200.f), FVector(HalfSize + 300.f, HalfSize + 300.f, 1000.f));
}

void AOutpostArena::BuildNavigation(const FBox& WorldBounds)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || !WorldBounds.IsValid)
	{
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::GameMode);
		NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	}
	if (!NavSys)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost: NavigationSystemV1 unavailable, skipping NavMesh build"));
		return;
	}

	if (NavBounds)
	{
		NavBounds->Destroy();
		NavBounds = nullptr;
	}

	const FTransform BoundsTransform(WorldBounds.GetCenter());
	ANavMeshBoundsVolume* Volume = World->SpawnActorDeferred<ANavMeshBoundsVolume>(
		ANavMeshBoundsVolume::StaticClass(),
		BoundsTransform,
		this,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Volume)
	{
		return;
	}

	UBoxComponent* BoxComp = NewObject<UBoxComponent>(Volume);
	BoxComp->SetMobility(EComponentMobility::Static);
	BoxComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoxComp->SetCanEverAffectNavigation(false);
	BoxComp->SetBoxExtent(WorldBounds.GetExtent(), false);
	BoxComp->SetupAttachment(Volume->GetRootComponent());
	BoxComp->RegisterComponent();
	Volume->FinishSpawning(BoundsTransform);

	NavBounds = Volume;
	NavSys->OnNavigationBoundsUpdated(Volume);
	NavSys->Tick(0.f);
	NavSys->Build();

	UE_LOG(LogTemp, Display, TEXT("outpost: triggered dynamic NavMesh build over bounds Min=(%.0f, %.0f, %.0f) Max=(%.0f, %.0f, %.0f)"),
		WorldBounds.Min.X, WorldBounds.Min.Y, WorldBounds.Min.Z,
		WorldBounds.Max.X, WorldBounds.Max.Y, WorldBounds.Max.Z);
}
