#include "OutpostShapes.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarHitEffects(TEXT("outpost.HitEffects"), 1, TEXT("1: full hit effects, 0: reduced, without fluid and torn off parts"));

namespace
{
	const TCHAR* ShapePaths[] = {
		TEXT("/Engine/BasicShapes/Cube.Cube"),
		TEXT("/Engine/BasicShapes/Sphere.Sphere"),
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
		TEXT("/Engine/BasicShapes/Cone.Cone"),
	};
	const TCHAR* MaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	AStaticMeshActor* SpawnPiece(UWorld* World, OutpostShapes::EShape Shape, const FTransform& Transform, const FLinearColor& Color, float Life)
	{
		AStaticMeshActor* Piece = World->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		UStaticMeshComponent* Mesh = Piece->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, ShapePaths[static_cast<int32>(Shape)]));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Piece->FinishSpawning(Transform);
		OutpostShapes::SetColor(Mesh, Color);
		Piece->SetLifeSpan(Life);
		return Piece;
	}
}

void OutpostShapes::RequireAssets()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(ShapePaths[0]);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(ShapePaths[1]);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(ShapePaths[2]);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(ShapePaths[3]);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(MaterialPath);
}

UStaticMeshComponent* OutpostShapes::Add(AActor* Owner, USceneComponent* Parent, EShape Shape, const FVector& Location, const FVector& SizeCm, const FLinearColor& Color, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Owner);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, ShapePaths[static_cast<int32>(Shape)]));
	Mesh->SetMobility(Parent->Mobility);
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeTransform(FTransform(Rotation, Location, SizeCm / 100.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();
	SetColor(Mesh, Color);
	return Mesh;
}

void OutpostShapes::SetColor(UPrimitiveComponent* Component, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
	if (!Material)
	{
		Material = Component->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, MaterialPath));
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void OutpostShapes::Splash(UWorld* World, const FVector& Location, const FVector& Direction, const FLinearColor& Color, int32 Count, float SizeCm)
{
	if (World->GetNetMode() == NM_DedicatedServer || CVarHitEffects.GetValueOnGameThread() == 0)
	{
		return;
	}
	for (int32 i = 0; i < Count; ++i)
	{
		const float Size = SizeCm * FMath::FRandRange(0.5f, 1.3f);
		AStaticMeshActor* Piece = SpawnPiece(World, EShape::Sphere, FTransform(FQuat::Identity, Location, FVector(Size / 100.f)), Color, FMath::FRandRange(0.5f, 1.1f));
		UStaticMeshComponent* Mesh = Piece->GetStaticMeshComponent();
		Mesh->SetCollisionObjectType(ECC_PhysicsBody);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Mesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		Mesh->SetSimulatePhysics(true);
		Mesh->SetPhysicsLinearVelocity(FMath::VRandCone(Direction, 0.7f) * FMath::FRandRange(150.f, 620.f) + FVector(0, 0, 160));
	}
}

void OutpostShapes::Tracer(UWorld* World, const FVector& From, const FVector& To)
{
	const FVector Delta = To - From;
	const float Length = Delta.Size();
	if (Length < 150.f)
	{
		return;
	}
	const FTransform Transform(Delta.Rotation(), From + Delta * 0.5f, FVector(Length / 100.f, 0.012f, 0.012f));
	SpawnPiece(World, EShape::Cube, Transform, FLinearColor(1.f, 0.85f, 0.45f), 0.03f);
}
