#include "OutpostShapes.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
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

	/** Reuses a fixed number of pieces. Creating and deleting them for every shot causes stutter. */
	struct FPiecePool
	{
		TArray<TWeakObjectPtr<AStaticMeshActor>> Pieces;
		int32 Next = 0;

		AStaticMeshActor* Take(UWorld* World, OutpostShapes::EShape Shape, int32 Size)
		{
			Pieces.SetNum(Size);
			TWeakObjectPtr<AStaticMeshActor>& Slot = Pieces[Next];
			Next = (Next + 1) % Size;
			if (!Slot.IsValid() || Slot->GetWorld() != World)
			{
				AStaticMeshActor* Piece = World->SpawnActor<AStaticMeshActor>();
				UStaticMeshComponent* Mesh = Piece->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, ShapePaths[static_cast<int32>(Shape)]));
				Mesh->SetCastShadow(false);
				Mesh->SetCollisionObjectType(ECC_PhysicsBody);
				Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
				Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Slot = Piece;
			}
			return Slot.Get();
		}
	};

	FPiecePool SplashPool;
	FPiecePool TracerPool;

	void HideLater(UWorld* World, TArray<TWeakObjectPtr<AStaticMeshActor>>&& Pieces, float Seconds)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Pieces = MoveTemp(Pieces)]
		{
			for (const TWeakObjectPtr<AStaticMeshActor>& Piece : Pieces)
			{
				if (Piece.IsValid())
				{
					Piece->GetStaticMeshComponent()->SetSimulatePhysics(false);
					Piece->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Piece->SetActorHiddenInGame(true);
				}
			}
		}), Seconds, false);
	}
}

bool OutpostShapes::ReducedEffects()
{
	return CVarHitEffects.GetValueOnGameThread() == 0;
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
	if (World->GetNetMode() == NM_DedicatedServer || ReducedEffects())
	{
		return;
	}
	TArray<TWeakObjectPtr<AStaticMeshActor>> Pieces;
	for (int32 i = 0; i < Count; ++i)
	{
		const float Size = SizeCm * FMath::FRandRange(0.5f, 1.3f);
		AStaticMeshActor* Piece = SplashPool.Take(World, EShape::Sphere, 160);
		UStaticMeshComponent* Mesh = Piece->GetStaticMeshComponent();
		Mesh->SetSimulatePhysics(false);
		Mesh->SetWorldTransform(FTransform(FQuat::Identity, Location, FVector(Size / 100.f)), false, nullptr, ETeleportType::ResetPhysics);
		SetColor(Mesh, Color);
		Piece->SetActorHiddenInGame(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		Mesh->SetSimulatePhysics(true);
		Mesh->SetPhysicsLinearVelocity(FMath::VRandCone(Direction, 0.7f) * FMath::FRandRange(150.f, 620.f) + FVector(0, 0, 160));
		Pieces.Add(Piece);
	}
	HideLater(World, MoveTemp(Pieces), 0.9f);
}

void OutpostShapes::Tracer(UWorld* World, const FVector& From, const FVector& To)
{
	const FVector Delta = To - From;
	const float Length = Delta.Size();
	if (Length < 150.f)
	{
		return;
	}
	AStaticMeshActor* Piece = TracerPool.Take(World, EShape::Cube, 24);
	Piece->SetActorTransform(FTransform(Delta.Rotation(), From + Delta * 0.5f, FVector(Length / 100.f, 0.012f, 0.012f)));
	SetColor(Piece->GetStaticMeshComponent(), FLinearColor(1.f, 0.85f, 0.45f));
	Piece->SetActorHiddenInGame(false);
	HideLater(World, {Piece}, 0.03f);
}
