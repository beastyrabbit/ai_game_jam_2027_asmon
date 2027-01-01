#include "OutpostEnemy.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarEnemiesFrozen(TEXT("outpost.EnemiesFrozen"), 0, TEXT("1: enemies stand still and do not attack, for trying out weapons"));

bool AOutpostEnemy::AreFrozen()
{
	return CVarEnemiesFrozen.GetValueOnGameThread() != 0;
}

AOutpostEnemy::AOutpostEnemy()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(20.f);
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(48.f, 60.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0, 600, 0);
	Move->MaxAcceleration = 3200.f;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(GetCapsuleComponent());
}

void AOutpostEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostEnemy, State);
}

const FOutpostEnemyDef& AOutpostEnemy::Def() const
{
	return UOutpostData::Get(this).Enemies()[State.DefIndex];
}

FLinearColor AOutpostEnemy::Color(const TArray<float>& Rgb) const
{
	return Rgb.Num() == 3 ? FLinearColor(Rgb[0], Rgb[1], Rgb[2]) : FLinearColor::Gray;
}

void AOutpostEnemy::BeginPlay()
{
	Super::BeginPlay();
	BuildParts();
	ResetParts();
	if (State.bDead)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

void AOutpostEnemy::BuildParts()
{
	using namespace OutpostShapes;
	const FLinearColor Grey = FLinearColor::Gray;
	auto Make = [&](EShape Shape, const FVector& Location, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* PartMesh = Add(this, Visual, Shape, Location, Size, Grey, Rotation);
		PartMeshes.Add(PartMesh);
		Parts.Add({PartMesh, PartMesh->GetRelativeTransform()});
	};
	Make(EShape::Sphere, FVector(0, 0, 0), FVector(130, 75, 62));
	Make(EShape::Sphere, FVector(72, 0, 14), FVector(52, 46, 42));
	Make(EShape::Sphere, FVector(-8, -30, 16), FVector(104, 34, 48));
	Make(EShape::Sphere, FVector(-8, 30, 16), FVector(104, 34, 48));
	Make(EShape::Sphere, FVector(-20, 0, 30), FVector(92, 58, 34));
	Make(EShape::Cone, FVector(36, -42, -30), FVector(20, 20, 66), FRotator(0, 0, 160));
	Make(EShape::Cone, FVector(36, 42, -30), FVector(20, 20, 66), FRotator(0, 0, -160));
	Make(EShape::Cone, FVector(-36, -42, -30), FVector(20, 20, 66), FRotator(0, 0, 160));
	Make(EShape::Cone, FVector(-36, 42, -30), FVector(20, 20, 66), FRotator(0, 0, -160));
	check(Parts.Num() == PartCount);
}

void AOutpostEnemy::ResetParts()
{
	const FOutpostEnemyDef& D = Def();
	Visual->SetRelativeScale3D(FVector(D.Scale));
	Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Flinch = FVector::ZeroVector;
	Windup = 0.f;
	PredictedHealth = State.Health;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		UStaticMeshComponent* PartMesh = Parts[i].Mesh;
		PartMesh->SetSimulatePhysics(false);
		PartMesh->AttachToComponent(Visual, FAttachmentTransformRules::KeepRelativeTransform);
		PartMesh->SetRelativeTransform(Parts[i].Home);
		PartMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		PartMesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
		PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		PartMesh->SetVisibility(true);
		const bool bFlesh = i == HeadPart || i == BodyPart;
		OutpostShapes::SetColor(PartMesh, i == HeadPart ? Color(D.FleshColor) : bFlesh ? Color(D.FleshColor) * 0.35f : Color(D.PlateColor));
	}
}

int32 AOutpostEnemy::FindPart(const UPrimitiveComponent* Component) const
{
	return Parts.IndexOfByPredicate([Component](const FPart& P) { return P.Mesh == Component; });
}

void AOutpostEnemy::Activate(int32 DefIndex, const FVector& Location)
{
	const FOutpostEnemyState Old = State;
	State.Generation++;
	bAlerted = false;
	State.DefIndex = DefIndex;
	State.bDead = false;
	State.BrokenParts = 0;
	State.Health = UOutpostData::Get(this).Enemies()[DefIndex].Health;
	for (int32 i = 0; i < PartCount; ++i)
	{
		PartHealth[i] = i >= FirstLeg ? 45.f : 20.f;
	}
	const float Scale = Def().Scale;
	GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
	GetCharacterMovement()->MaxWalkSpeed = Def().Speed;
	SetActorLocation(Location + FVector(0, 0, 60.f * Scale + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
	OnRep_State(Old);
	ForceNetUpdate();
}

bool AOutpostEnemy::IsReusable() const
{
	return State.bDead && GetWorld()->GetTimeSeconds() - DeadSince > Def().CorpseSeconds;
}

bool AOutpostEnemy::ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback)
{
	if (State.bDead)
	{
		return false;
	}
	const FOutpostEnemyState Old = State;
	State.LastHitDirection = Direction;
	bAlerted = true;
	State.Health -= Damage;
	if (Part >= FirstPlate && PartHealth[Part] > 0.f)
	{
		PartHealth[Part] -= Damage;
		if (PartHealth[Part] <= 0.f)
		{
			State.BrokenParts |= 1 << Part;
			if (Part >= FirstLeg)
			{
				GetCharacterMovement()->MaxWalkSpeed *= 0.8f;
			}
		}
	}
	const double Now = GetWorld()->GetTimeSeconds();
	GetCharacterMovement()->AddImpulse(FVector(Direction.X, Direction.Y, 0) * Knockback / Def().Scale, true);
	StaggeredUntil = Now + (IsWeakspot(Part) ? 0.25 : 0.08);
	if (State.Health <= 0.f)
	{
		State.bDead = true;
		DeadSince = Now;
	}
	OnRep_State(Old);
	ForceNetUpdate();
	return State.bDead;
}

void AOutpostEnemy::OnRep_State(const FOutpostEnemyState& Old)
{
	if (Parts.IsEmpty())
	{
		return; // BeginPlay builds the parts from the current state.
	}
	if (State.Generation != Old.Generation)
	{
		const float Scale = Def().Scale;
		GetCapsuleComponent()->SetCapsuleSize(48.f * Scale, 60.f * Scale);
		ResetParts();
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
	}
	PredictedHealth = FMath::Min(PredictedHealth, State.Health);

	const FVector Direction = State.LastHitDirection;
	const uint16 NewlyBroken = State.BrokenParts & ~(State.Generation == Old.Generation ? Old.BrokenParts : 0);
	for (int32 i = 0; i < PartCount; ++i)
	{
		if (NewlyBroken & (1 << i))
		{
			ThrowPart(i, Direction, 420.f);
			const FVector Location = Parts[i].Mesh->GetComponentLocation();
			OutpostShapes::Splash(GetWorld(), Location, Direction, Color(Def().FleshColor), 5, 9.f);
			UOutpostAudio::Play(this, TEXT("crack"), &Location, 0.7f, 0.15f);
		}
	}
	if (State.bDead && (!Old.bDead || State.Generation != Old.Generation))
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		for (int32 i = 0; i < PartCount; ++i)
		{
			ThrowPart(i, Direction, i == BodyPart ? 300.f : FMath::FRandRange(180.f, 480.f));
		}
		OutpostShapes::Splash(GetWorld(), GetActorLocation(), Direction, Color(Def().FleshColor), 16, 13.f);
	}
	else if (!State.bDead && State.Generation != Old.Generation)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
}

void AOutpostEnemy::ThrowPart(int32 Part, const FVector& Direction, float Speed)
{
	UStaticMeshComponent* PartMesh = Parts[Part].Mesh;
	if (PartMesh->IsSimulatingPhysics() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (OutpostShapes::ReducedEffects() && Part != BodyPart)
	{
		if (State.bDead)
		{
			// The body falls in one piece.
			PartMesh->AttachToComponent(Parts[BodyPart].Mesh, FAttachmentTransformRules::KeepWorldTransform);
		}
		else
		{
			PartMesh->SetVisibility(false);
			PartMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return;
	}
	PartMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	PartMesh->SetCollisionObjectType(ECC_PhysicsBody);
	PartMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	PartMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	PartMesh->SetSimulatePhysics(true);
	PartMesh->SetPhysicsLinearVelocity(FMath::VRandCone(Direction, 0.5f) * Speed + FVector(0, 0, 190));
	PartMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 420.f);
}

bool AOutpostEnemy::ShowHit(int32 Part, const FVector& Point, const FVector& Direction, float Damage)
{
	OutpostShapes::Splash(GetWorld(), Point, -Direction, Color(Def().FleshColor), IsWeakspot(Part) ? 6 : 3, IsWeakspot(Part) ? 9.f : 6.f);
	UStaticMeshComponent* PartMesh = Parts[Part].Mesh;
	if (PartMesh->IsSimulatingPhysics())
	{
		// Bodies on the ground keep reacting to shots.
		PartMesh->AddImpulseAtLocation(Direction * 260.f * PartMesh->GetMass(), Point);
		return false;
	}
	Flinch = GetActorRotation().UnrotateVector(Direction) * (IsWeakspot(Part) ? 26.f : 15.f);
	const bool bWasAlive = PredictedHealth > 0.f;
	PredictedHealth -= Damage;
	return bWasAlive && PredictedHealth <= 0.f;
}

void AOutpostEnemy::MulticastHit_Implementation(uint8 Part, FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, APawn* Shooter)
{
	// The shooter has already seen this hit.
	if (GetNetMode() != NM_DedicatedServer && Parts.IsValidIndex(Part) && !(Shooter && Shooter->IsLocallyControlled()))
	{
		ShowHit(Part, Point, Direction, 0.f);
	}
}

void AOutpostEnemy::MulticastAttack_Implementation(AOutpostCharacter* Target)
{
	WindupLength = Windup = Def().AttackWindup;
	if (!Target || !Target->IsLocallyControlled())
	{
		return;
	}
	TWeakObjectPtr<AOutpostCharacter> WeakTarget = Target;
	const uint8 Generation = State.Generation;
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakTarget, Generation]
	{
		AOutpostCharacter* Player = WeakTarget.Get();
		if (Player && IsAlive() && State.Generation == Generation && !Player->IsDodging()
			&& FVector::Dist(Player->GetActorLocation(), GetActorLocation()) <= Def().AttackRange)
		{
			Player->ServerBitten(this);
		}
	}), WindupLength, false);
}

void AOutpostEnemy::Think(float DeltaSeconds)
{
	if (AreFrozen())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	AOutpostCharacter* Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		// An alerted enemy keeps following until the player has sneaked well away.
		const float Notice = It->NoticeRadius() * (bAlerted ? 3.f : 1.f);
		if (It->IsAlive() && Distance < Best && Distance < FMath::Square(Notice))
		{
			Best = Distance;
			Target = *It;
		}
	}
	bAlerted = Target != nullptr;
	if (!Target || Now < StaggeredUntil)
	{
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FVector Forward = ToTarget.GetSafeNormal2D();
	if (ToTarget.Size() < Def().AttackRange * 0.85f)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Forward.Rotation(), DeltaSeconds, 10.f));
		if (Now >= NextAttack)
		{
			NextAttack = Now + Def().AttackInterval;
			LastBiteTime = Now + Def().AttackWindup;
			MulticastAttack(Target);
		}
		return;
	}
	if (Now < LastBiteTime)
	{
		return;
	}

	FVector Move = Forward;
	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		const FVector Away = GetActorLocation() - It->GetActorLocation();
		const float Distance = Away.Size2D();
		if (*It != this && It->IsAlive() && Distance > 1.f && Distance < 170.f)
		{
			Move += Away.GetSafeNormal2D() * (1.f - Distance / 170.f) * 1.4f;
		}
	}
	// Walk around obstacles until the real map brings a navigation mesh.
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostEnemyAvoid), false, this);
	const FVector Start = GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(Wall, Start, Start + Forward * 260.f, ECC_WorldStatic, Query) && Wall.ImpactNormal.Z < 0.5f)
	{
		const FVector Side = FVector::CrossProduct(Wall.ImpactNormal, FVector::UpVector);
		Move += Side * (GetUniqueID() % 2 ? 2.2f : -2.2f);
	}
	AddMovementInput(Move.GetSafeNormal2D());
}

void AOutpostEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State.bDead)
	{
		return;
	}
	if (HasAuthority())
	{
		Think(DeltaSeconds);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	Flinch = FMath::VInterpTo(Flinch, FVector::ZeroVector, DeltaSeconds, 14.f);
	Windup = FMath::Max(0.f, Windup - DeltaSeconds);
	// Pulls back while winding up, then lunges, so the bite can be read and dodged.
	const float Pull = WindupLength > 0.f && Windup > 0.f ? (Windup / WindupLength > 0.25f ? -22.f : 46.f) : 0.f;
	const float Speed = GetVelocity().Size2D();
	RunPhase += DeltaSeconds * Speed * 0.035f;
	const float Bob = FMath::Abs(FMath::Sin(RunPhase)) * FMath::Min(Speed / 100.f, 5.f);
	Visual->SetRelativeLocation(FMath::VInterpTo(Visual->GetRelativeLocation(), Flinch + FVector(Pull, 0, Bob), DeltaSeconds, 30.f));
	Visual->SetRelativeRotation(FRotator(Flinch.X * 0.9f, 0, Flinch.Y * 1.2f));
	for (int32 i = FirstLeg; i < PartCount; ++i)
	{
		if (!Parts[i].Mesh->IsSimulatingPhysics())
		{
			const float Swing = FMath::Sin(RunPhase * 2.f + (i % 2 ? 0.f : PI) + (i > FirstLeg + 1 ? HALF_PI : 0.f)) * FMath::Min(Speed / 14.f, 34.f);
			Parts[i].Mesh->SetRelativeRotation(FQuat(FRotator(Swing, 0, 0)) * Parts[i].Home.GetRotation());
		}
	}
}
