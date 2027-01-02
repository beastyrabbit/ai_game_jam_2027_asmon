#include "OutpostAttack.h"

#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostShapes.h"

namespace
{
	// 12 overlapping radial wedges render a continuous, gap-free cone matching its true angular footprint.
	constexpr int32 TelegraphStripCount = 12;
	constexpr double PostImpactVisualSeconds = 0.25;
	constexpr double ServerRecordRetentionSeconds = 1.40;

	FLinearColor ColorFromArray(const TArray<float>& Rgb, const FLinearColor& Fallback)
	{
		return Rgb.Num() == 3 ? FLinearColor(Rgb[0], Rgb[1], Rgb[2]) : Fallback;
	}
}

// ============================================================================
// AOutpostAttackClientProxy
// ============================================================================

AOutpostAttackClientProxy::AOutpostAttackClientProxy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetReplicateMovement(false);
}

void AOutpostAttackClientProxy::ClientAnnounceAttackBatch_Implementation(const TArray<FOutpostAttackAnnouncement>& Batch)
{
	if (HasAuthority())
	{
		return;
	}
	if (UOutpostAttackSubsystem* Subsystem = UOutpostAttackSubsystem::Find(this))
	{
		for (const FOutpostAttackAnnouncement& Announcement : Batch)
		{
			Subsystem->ReceiveAttackAnnouncement(Announcement);
		}
	}
}

void AOutpostAttackClientProxy::ClientCancelAttacksFromSource_Implementation(AOutpostEnemy* SourceEnemy)
{
	if (HasAuthority())
	{
		return;
	}
	if (UOutpostAttackSubsystem* Subsystem = UOutpostAttackSubsystem::Find(this))
	{
		Subsystem->CancelAttacksForSource(SourceEnemy);
	}
}

void AOutpostAttackClientProxy::ServerReportAttackOutcome_Implementation(uint32 AttackId, bool bHit, FVector_NetQuantize ReportedLocation)
{
	if (!HasAuthority())
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	AOutpostCharacter* Victim = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
	if (!Victim)
	{
		return;
	}
	if (UOutpostAttackSubsystem* Subsystem = UOutpostAttackSubsystem::Find(this))
	{
		Subsystem->ReceiveClientAttackOutcome(Victim, AttackId, bHit, FVector(ReportedLocation));
	}
}

// ============================================================================
// AOutpostAttackTelegraphVisual
// ============================================================================

AOutpostAttackTelegraphVisual::AOutpostAttackTelegraphVisual()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
}

void AOutpostAttackTelegraphVisual::EnsureComponents()
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;
	const FLinearColor DefaultCol(0.95f, 0.35f, 0.1f);
	OuterDisc = OutpostShapes::Add(this, Root, OutpostShapes::EShape::Cylinder, FVector::ZeroVector, FVector(100.f, 100.f, 4.f), DefaultCol);
	OuterDisc->SetCastShadow(false);
	InnerFillDisc = OutpostShapes::Add(this, Root, OutpostShapes::EShape::Cylinder, FVector(0.f, 0.f, 2.f), FVector(100.f, 100.f, 6.f), DefaultCol);
	InnerFillDisc->SetCastShadow(false);
	SafeCoreDisc = OutpostShapes::Add(this, Root, OutpostShapes::EShape::Cylinder, FVector(0.f, 0.f, 4.f), FVector(100.f, 100.f, 8.f), FLinearColor(0.05f, 0.08f, 0.09f));
	SafeCoreDisc->SetCastShadow(false);

	Strips.Reserve(TelegraphStripCount);
	for (int32 i = 0; i < TelegraphStripCount; ++i)
	{
		UStaticMeshComponent* Strip = OutpostShapes::Add(this, Root, OutpostShapes::EShape::Cube, FVector::ZeroVector, FVector(100.f, 10.f, 6.f), DefaultCol);
		Strip->SetCastShadow(false);
		Strips.Add(Strip);
	}
	HideVisual();
}

void AOutpostAttackTelegraphVisual::Configure(const FOutpostAttackAnnouncement& Announcement)
{
	EnsureComponents();
	CachedAnnouncement = Announcement;

	// Align telegraph plane with static ground normal so markings conform to ramps and slopes instead of sinking.
	FVector Up = FVector(Announcement.GroundNormal).GetSafeNormal();
	if (Up.IsNearlyZero() || Up.Z < 0.25f)
	{
		Up = FVector::UpVector;
	}
	FVector Forward = FVector(Announcement.Direction).GetSafeNormal();
	Forward = (Forward - Up * FVector::DotProduct(Forward, Up)).GetSafeNormal();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::VectorPlaneProject(FVector::ForwardVector, Up).GetSafeNormal();
	}
	const FRotator AlignedRot = FRotationMatrix::MakeFromZX(Up, Forward).Rotator();
	SetActorLocationAndRotation(FVector(Announcement.Origin) + Up * 7.f, AlignedRot);
	SetActorHiddenInGame(false);
	UpdateProgress(0.f, false);
}

void AOutpostAttackTelegraphVisual::UpdateProgress(float Progress, bool bImpacted)
{
	EnsureComponents();
	const float Clamped = FMath::Clamp(Progress, 0.f, 1.f);
	const OutpostAttackRules::FVisualFootprint Footprint = OutpostAttackRules::ComputeVisualFootprint(CachedAnnouncement);
	const FLinearColor BaseColor = CachedAnnouncement.Color;
	const FLinearColor DimColor = BaseColor * 0.35f;
	const FLinearColor HotColor = bImpacted ? FLinearColor(1.f, 0.96f, 0.80f) : FMath::Lerp(BaseColor * 0.7f, BaseColor * 1.45f, Clamped);

	OuterDisc->SetVisibility(false);
	InnerFillDisc->SetVisibility(false);
	SafeCoreDisc->SetVisibility(false);
	for (UStaticMeshComponent* Strip : Strips)
	{
		Strip->SetVisibility(false);
	}

	switch (CachedAnnouncement.Shape)
	{
	case EOutpostAttackShape::Circle:
	{
		const float OuterScale = Footprint.OuterRadius / 50.f;
		const float FillScale = FMath::Max(0.08f, OuterScale * FMath::Max(0.1f, Clamped));
		OuterDisc->SetRelativeLocation(FVector::ZeroVector);
		OuterDisc->SetRelativeScale3D(FVector(OuterScale, OuterScale, 0.03f));
		OutpostShapes::SetColor(OuterDisc, DimColor);
		OuterDisc->SetVisibility(true);

		InnerFillDisc->SetRelativeLocation(FVector(0.f, 0.f, 2.f));
		InnerFillDisc->SetRelativeScale3D(FVector(FillScale, FillScale, 0.05f));
		OutpostShapes::SetColor(InnerFillDisc, HotColor);
		InnerFillDisc->SetVisibility(true);
		break;
	}
	case EOutpostAttackShape::Ring:
	{
		const float OuterScale = Footprint.OuterRadius / 50.f;
		const float InnerScale = FMath::Clamp(Footprint.InnerSafeRadius / 50.f, 0.08f, OuterScale - 0.1f);
		const float FillScale = FMath::Lerp(InnerScale, OuterScale, Clamped);
		OuterDisc->SetRelativeLocation(FVector::ZeroVector);
		OuterDisc->SetRelativeScale3D(FVector(OuterScale, OuterScale, 0.03f));
		OutpostShapes::SetColor(OuterDisc, DimColor);
		OuterDisc->SetVisibility(true);

		InnerFillDisc->SetRelativeLocation(FVector(0.f, 0.f, 2.f));
		InnerFillDisc->SetRelativeScale3D(FVector(FillScale, FillScale, 0.05f));
		OutpostShapes::SetColor(InnerFillDisc, HotColor);
		InnerFillDisc->SetVisibility(true);

		SafeCoreDisc->SetRelativeLocation(FVector(0.f, 0.f, 4.5f));
		SafeCoreDisc->SetRelativeScale3D(FVector(InnerScale, InnerScale, 0.07f));
		OutpostShapes::SetColor(SafeCoreDisc, FLinearColor(0.05f, 0.09f, 0.11f));
		SafeCoreDisc->SetVisibility(true);
		break;
	}
	case EOutpostAttackShape::Cone:
	{
		// Continuous overlapping fan of radial wedges covering [-HalfAngle, +HalfAngle] with zero gaps.
		const float Radius = Footprint.OuterRadius;
		const float HalfAngle = Footprint.HalfAngleDegrees;
		const float FillRadius = FMath::Max(30.f, Radius * FMath::Max(0.15f, Clamped));
		const int32 WedgeCount = Strips.Num() / 2; // 6 outer footprint wedges + 6 inner charging wedges
		const float StepDeg = (HalfAngle * 2.f) / static_cast<float>(FMath::Max(1, WedgeCount));
		const float ChordWidthCm = FMath::Max(24.f, 2.f * Radius * FMath::Tan(FMath::DegreesToRadians(StepDeg * 0.5f)) * 1.18f);

		for (int32 i = 0; i < WedgeCount; ++i)
		{
			const float CenterAngle = -HalfAngle + StepDeg * (static_cast<float>(i) + 0.5f);
			const FRotator Rot(0.f, CenterAngle, 0.f);
			const FVector Dir = Rot.Vector();

			// Outer static boundary wedge (shows full hazard area immediately).
			UStaticMeshComponent* OuterWedge = Strips[i];
			OuterWedge->SetRelativeLocationAndRotation(Dir * (Radius * 0.5f) + FVector(0.f, 0.f, 1.f), Rot);
			OuterWedge->SetRelativeScale3D(FVector(Radius / 100.f, ChordWidthCm / 100.f, 0.03f));
			OutpostShapes::SetColor(OuterWedge, DimColor);
			OuterWedge->SetVisibility(true);

			// Inner expanding fill wedge (shows exact impact countdown).
			const float InnerChordCm = FMath::Max(16.f, 2.f * FillRadius * FMath::Tan(FMath::DegreesToRadians(StepDeg * 0.5f)) * 1.18f);
			UStaticMeshComponent* InnerWedge = Strips[WedgeCount + i];
			InnerWedge->SetRelativeLocationAndRotation(Dir * (FillRadius * 0.5f) + FVector(0.f, 0.f, 3.2f), Rot);
			InnerWedge->SetRelativeScale3D(FVector(FillRadius / 100.f, InnerChordCm / 100.f, 0.05f));
			OutpostShapes::SetColor(InnerWedge, HotColor);
			InnerWedge->SetVisibility(true);
		}
		break;
	}
	case EOutpostAttackShape::Line:
	{
		const float Length = Footprint.Length;
		const float Width = Footprint.HalfWidth * 2.f;
		const float FillWidth = FMath::Lerp(Width * 0.18f, Width, Clamped);
		if (Strips.Num() >= 3)
		{
			// Outer ground lane (exact visual footprint >= hitbox width).
			Strips[0]->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.f, 1.f), FRotator::ZeroRotator);
			Strips[0]->SetRelativeScale3D(FVector(Length / 100.f, Width / 100.f, 0.04f));
			OutpostShapes::SetColor(Strips[0], DimColor);
			Strips[0]->SetVisibility(true);

			// Charging center strip.
			Strips[1]->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.f, 3.5f), FRotator::ZeroRotator);
			Strips[1]->SetRelativeScale3D(FVector(Length / 100.f, FillWidth / 100.f, 0.06f));
			OutpostShapes::SetColor(Strips[1], HotColor);
			Strips[1]->SetVisibility(true);

			// Elevated sightline telegraph for direct-fire shots (e.g. Shooter rifle glint/laser).
			if (!CachedAnnouncement.bGroundTelegraph)
			{
				const float BeamThickness = bImpacted ? 0.16f : FMath::Lerp(0.03f, 0.08f, Clamped);
				Strips[2]->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.f, 92.f), FRotator::ZeroRotator);
				Strips[2]->SetRelativeScale3D(FVector(Length / 100.f, BeamThickness, BeamThickness));
				OutpostShapes::SetColor(Strips[2], HotColor);
				Strips[2]->SetVisibility(true);
			}
		}
		break;
	}
	default:
		break;
	}
}

void AOutpostAttackTelegraphVisual::HideVisual()
{
	if (OuterDisc) OuterDisc->SetVisibility(false);
	if (InnerFillDisc) InnerFillDisc->SetVisibility(false);
	if (SafeCoreDisc) SafeCoreDisc->SetVisibility(false);
	for (UStaticMeshComponent* Strip : Strips)
	{
		if (Strip)
		{
			Strip->SetVisibility(false);
		}
	}
	SetActorHiddenInGame(true);
}

// ============================================================================
// UOutpostAttackSubsystem
// ============================================================================

bool UOutpostAttackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UOutpostAttackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UOutpostAttackSubsystem::HandlePostLogin);
	LogoutHandle = FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &UOutpostAttackSubsystem::HandleLogout);
}

void UOutpostAttackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() != NM_Client)
	{
		for (FConstPlayerControllerIterator It = InWorld.GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				HandlePostLogin(InWorld.GetAuthGameMode(), PC);
			}
		}
	}
}

void UOutpostAttackSubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	FGameModeEvents::OnGameModeLogoutEvent().Remove(LogoutHandle);
	PostLoginHandle.Reset();
	LogoutHandle.Reset();
	PendingBroadcastBatch.Reset();
	ActiveAttacks.Reset();
	ClientProxies.Reset();
	VisualPool.Reset();
	Super::Deinitialize();
}

TStatId UOutpostAttackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostAttackSubsystem, STATGROUP_Tickables);
}

UOutpostAttackSubsystem* UOutpostAttackSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostAttackSubsystem>() : nullptr;
}

double UOutpostAttackSubsystem::GetSyncedServerTime() const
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

void UOutpostAttackSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	UWorld* World = GetWorld();
	if (!World || !NewPlayer || NewPlayer->GetWorld() != World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	if (TWeakObjectPtr<AOutpostAttackClientProxy>* Existing = ClientProxies.Find(NewPlayer); Existing && Existing->IsValid())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = NewPlayer;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AOutpostAttackClientProxy* Proxy = World->SpawnActor<AOutpostAttackClientProxy>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		ClientProxies.Add(NewPlayer, Proxy);
	}
}

void UOutpostAttackSubsystem::HandleLogout(AGameModeBase* GameMode, AController* Exiting)
{
	APlayerController* PC = Cast<APlayerController>(Exiting);
	if (!PC)
	{
		return;
	}
	if (TWeakObjectPtr<AOutpostAttackClientProxy>* Found = ClientProxies.Find(PC))
	{
		if (AOutpostAttackClientProxy* Proxy = Found->Get())
		{
			Proxy->Destroy();
		}
		ClientProxies.Remove(PC);
	}
}

AOutpostAttackClientProxy* UOutpostAttackSubsystem::FindLocalClientProxy() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostAttackClientProxy> It(World); It; ++It)
	{
		const APlayerController* OwnerPC = Cast<APlayerController>(It->GetOwner());
		if (OwnerPC && OwnerPC->IsLocalController())
		{
			return *It;
		}
	}
	return nullptr;
}

AOutpostAttackTelegraphVisual* UOutpostAttackSubsystem::AcquireVisual()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (AOutpostAttackTelegraphVisual* Candidate : VisualPool)
	{
		if (Candidate && Candidate->IsHidden())
		{
			return Candidate;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostAttackTelegraphVisual* Created = World->SpawnActor<AOutpostAttackTelegraphVisual>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Created)
	{
		VisualPool.Add(Created);
	}
	return Created;
}

void UOutpostAttackSubsystem::ReleaseVisual(AOutpostAttackTelegraphVisual* Visual)
{
	if (Visual)
	{
		Visual->HideVisual();
	}
}

FVector UOutpostAttackSubsystem::ProjectToGround(const FVector& Point, FVector& OutGroundNormal, const AActor* IgnoreActor) const
{
	OutGroundNormal = FVector::UpVector;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Point;
	}
	// Query ECC_WorldStatic object type exclusively so player/enemy capsules and physics debris are NEVER hit.
	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostAttackGround), false, IgnoreActor);
	FHitResult Hit;
	const FVector Start = Point + FVector(0.f, 0.f, 160.f);
	const FVector End = Point - FVector(0.f, 0.f, 650.f);
	if (World->LineTraceSingleByObjectType(Hit, Start, End, StaticObjects, Query))
	{
		if (Hit.ImpactNormal.Z > 0.25f)
		{
			OutGroundNormal = Hit.ImpactNormal.GetSafeNormal();
		}
		return Hit.ImpactPoint;
	}
	return Point;
}

FVector UOutpostAttackSubsystem::ProjectToGround(const FVector& Point, const AActor* IgnoreActor) const
{
	FVector UnusedNormal;
	return ProjectToGround(Point, UnusedNormal, IgnoreActor);
}

bool UOutpostAttackSubsystem::HasAttackLineOfSight(const FOutpostAttackAnnouncement& Attack, const AOutpostCharacter* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !Target)
	{
		return false;
	}
	const FVector Start = FVector(Attack.Origin) + FVector(0.f, 0.f, Attack.bGroundTelegraph ? 45.f : 92.f);
	const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostAttackLOS), false, Attack.SourceEnemy.Get());
	Query.AddIgnoredActor(Target);
	FHitResult DummyHit;
	return !World->LineTraceSingleByObjectType(DummyHit, Start, End, StaticObjects, Query);
}

uint32 UOutpostAttackSubsystem::StartAttack(AOutpostEnemy* SourceEnemy, const FString& AttackDefId, const FVector& Origin, const FVector& Direction)
{
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data)
	{
		return 0;
	}
	const FOutpostAttackDef* Def = Data->FindAttack(AttackDefId);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost: unknown attack id '%s'"), *AttackDefId);
		return 0;
	}
	return StartAttackFromDef(SourceEnemy, *Def, Origin, Direction);
}

uint32 UOutpostAttackSubsystem::StartAttackFromDef(AOutpostEnemy* SourceEnemy, const FOutpostAttackDef& Def, const FVector& Origin, const FVector& Direction)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	EOutpostAttackShape ParsedShape = EOutpostAttackShape::Circle;
	if (!OutpostAttackRules::ParseShape(Def.Shape, ParsedShape))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost: invalid attack shape '%s' for '%s'"), *Def.Shape, *Def.Id);
		return 0;
	}

	const double ServerNow = GetSyncedServerTime();
	const float EffectiveWarning = OutpostAttackRules::ComputeEffectiveWarningSeconds(Def);
	const FVector SafeDir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	FVector GroundNormal = FVector::UpVector;
	const FVector GroundOrigin = ProjectToGround(Origin, GroundNormal, SourceEnemy);

	FOutpostAttackAnnouncement Announcement;
	Announcement.AttackId = NextAttackId++;
	Announcement.AttackDefId = FName(*Def.Id);
	Announcement.Shape = ParsedShape;
	Announcement.Origin = GroundOrigin;
	Announcement.Direction = SafeDir;
	Announcement.GroundNormal = GroundNormal;
	Announcement.StartServerTime = ServerNow;
	Announcement.ImpactServerTime = ServerNow + static_cast<double>(EffectiveWarning);
	Announcement.Radius = Def.Radius;
	Announcement.InnerRadius = Def.InnerRadius;
	Announcement.HalfAngleDegrees = Def.HalfAngleDegrees;
	Announcement.Length = Def.Length;
	Announcement.HalfWidth = Def.HalfWidth;
	Announcement.VerticalHalfHeight = Def.VerticalHalfHeight;
	Announcement.Damage = Def.Damage;
	Announcement.bGroundTelegraph = Def.GroundTelegraph;
	Announcement.bRequireLineOfSight = Def.RequireLineOfSight;
	Announcement.Color = ColorFromArray(Def.Color, FLinearColor(0.95f, 0.35f, 0.1f));
	Announcement.SourceEnemy = SourceEnemy;

	ReceiveAttackAnnouncement(Announcement, ServerNow);
	PendingBroadcastBatch.Add(Announcement);
	return Announcement.AttackId;
}

int32 UOutpostAttackSubsystem::CancelAttacksForSource(const AOutpostEnemy* SourceEnemy)
{
	if (!SourceEnemy)
	{
		return 0;
	}
	// A1: Never mutate ActiveAttacks while UOutpostAttackSubsystem::Tick is iterating over it (e.g. fatal boss hit triggering boss reset).
	if (bIsTickingAttacks)
	{
		DeferredCancelSources.AddUnique(SourceEnemy);
		return 0;
	}
	return CancelAttacksForSourceImmediate(SourceEnemy);
}

int32 UOutpostAttackSubsystem::CancelAttacksForSourceImmediate(const AOutpostEnemy* SourceEnemy)
{
	if (!SourceEnemy)
	{
		return 0;
	}
	int32 CancelledCount = 0;
	for (int32 i = PendingBroadcastBatch.Num() - 1; i >= 0; --i)
	{
		if (PendingBroadcastBatch[i].SourceEnemy.Get() == SourceEnemy)
		{
			PendingBroadcastBatch.RemoveAtSwap(i);
			CancelledCount++;
		}
	}
	for (int32 i = ActiveAttacks.Num() - 1; i >= 0; --i)
	{
		if (ActiveAttacks[i].Data.SourceEnemy.Get() == SourceEnemy)
		{
			if (AOutpostAttackTelegraphVisual* Visual = ActiveAttacks[i].Visual.Get())
			{
				ReleaseVisual(Visual);
			}
			ActiveAttacks.RemoveAtSwap(i);
			CancelledCount++;
		}
	}

	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_Client && CancelledCount > 0)
	{
		AOutpostEnemy* MutableSource = const_cast<AOutpostEnemy*>(SourceEnemy);
		for (auto It = ClientProxies.CreateIterator(); It; ++It)
		{
			APlayerController* PC = It.Key().Get();
			AOutpostAttackClientProxy* Proxy = It.Value().Get();
			if (!PC || !Proxy)
			{
				It.RemoveCurrent();
				continue;
			}
			if (!PC->IsLocalController())
			{
				Proxy->ClientCancelAttacksFromSource(MutableSource);
			}
		}
	}
	return CancelledCount;
}

void UOutpostAttackSubsystem::FlushPendingAttackBatches()
{
	if (PendingBroadcastBatch.IsEmpty())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		PendingBroadcastBatch.Reset();
		return;
	}

	// Relevance-filtered, per-tick batched delivery: at most one RPC per nearby client per tick.
	TArray<FOutpostAttackAnnouncement> PlayerBatch;
	for (auto It = ClientProxies.CreateIterator(); It; ++It)
	{
		APlayerController* PC = It.Key().Get();
		AOutpostAttackClientProxy* Proxy = It.Value().Get();
		if (!PC || !Proxy)
		{
			It.RemoveCurrent();
			continue;
		}
		if (PC->IsLocalController())
		{
			// Local listen-server / standalone player already received the announcement via ReceiveAttackAnnouncement.
			continue;
		}
		APawn* Pawn = PC->GetPawn();
		const FVector ViewerLoc = Pawn ? Pawn->GetActorLocation() : PC->GetFocalLocation();
		PlayerBatch.Reset();
		for (const FOutpostAttackAnnouncement& Ann : PendingBroadcastBatch)
		{
			if (OutpostAttackRules::IsAttackRelevantToViewer(Ann, ViewerLoc))
			{
				PlayerBatch.Add(Ann);
				if (AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(Pawn))
				{
					if (FActiveAttack* Active = ActiveAttacks.FindByPredicate([Id = Ann.AttackId](const FActiveAttack& A) { return A.Data.AttackId == Id; }))
					{
						Active->RelevantPlayers.Add(OutpostChar);
					}
				}
			}
		}
		if (!PlayerBatch.IsEmpty())
		{
			Proxy->ClientAnnounceAttackBatch(PlayerBatch);
			TotalBatchesSentCount++;
		}
	}
	PendingBroadcastBatch.Reset();
}

void UOutpostAttackSubsystem::ReceiveAttackAnnouncement(const FOutpostAttackAnnouncement& Announcement, double OptionalReceiveTimeOverride)
{
	for (const FActiveAttack& Existing : ActiveAttacks)
	{
		if (Existing.Data.AttackId == Announcement.AttackId)
		{
			return;
		}
	}

	const double ReceiveTime = OptionalReceiveTimeOverride >= 0.0 ? OptionalReceiveTimeOverride : GetSyncedServerTime();

	FActiveAttack Entry;
	Entry.Data = Announcement;
	Entry.LocalReceiveServerTime = ReceiveTime;
	Entry.ExpireServerTime = Announcement.ImpactServerTime + ServerRecordRetentionSeconds;
	if (AOutpostAttackTelegraphVisual* Visual = AcquireVisual())
	{
		Visual->Configure(Announcement);
		Entry.Visual = Visual;
	}
	// Audible telegraph from any angle (spitter gurgle, shooter bolt rack, shepherd wave) + accessibility visual cue
	const FName TelegraphHint = Announcement.SourceEnemy
		? FName(*Announcement.SourceEnemy->Def().Id)
		: (Announcement.Shape == EOutpostAttackShape::Line
			? FName(TEXT("shooter_rifle_shot"))
			: (Announcement.Shape == EOutpostAttackShape::Cone ? FName(TEXT("shepherd_staff_wave")) : FName(TEXT("spitter_acid_pool"))));
	UOutpostAudio::PlayAttackTelegraph(GetWorld(), TelegraphHint, FVector(Announcement.Origin));
	// C9: Trigger client/listen-server attack animation (e.g. Spit for spitter & spitter_caustic) on batch receipt.
	if (GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer
		&& ::IsValid(Announcement.SourceEnemy.Get()) && Announcement.SourceEnemy->IsAlive() && Announcement.SourceEnemy->HasDataAttacks())
	{
		Announcement.SourceEnemy->NotifyClientDataAttackStarted();
	}
	ActiveAttacks.Add(MoveTemp(Entry));
	TotalAnnouncedCount++;
}

void UOutpostAttackSubsystem::EvaluateLocalPlayerImpact(FActiveAttack& Entry)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player || !Player->IsLocallyControlled())
		{
			continue;
		}
		const FVector ClientLocation = Player->GetActorLocation();
		const bool bTargetable = AOutpostEnemy::IsTargetableCombatPlayer(Player) && !OutpostEnemyRules::HasDamageProtectionTag(Player->Tags);
		const bool bHasLos = !Entry.Data.bRequireLineOfSight || HasAttackLineOfSight(Entry.Data, Player);
		// Client decides using player center (MarginCm = 0) and rejects late arrivals with < 0.6 s visible warning.
		const bool bHit = OutpostAttackRules::EvaluateClientHit(
			Entry.Data,
			ClientLocation,
			bTargetable,
			Player->IsDodging(),
			bHasLos,
			Entry.LocalReceiveServerTime);

		// Always acknowledge either hit OR dodge so the server knows this client responded.
		if (World->GetNetMode() != NM_Client)
		{
			ReceiveClientAttackOutcome(Player, Entry.Data.AttackId, bHit, ClientLocation);
		}
		else if (AOutpostAttackClientProxy* Proxy = FindLocalClientProxy())
		{
			Proxy->ServerReportAttackOutcome(Entry.Data.AttackId, bHit, ClientLocation);
		}
	}
}

void UOutpostAttackSubsystem::PlayImpactFeedback(const FOutpostAttackAnnouncement& Attack)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FVector Origin(Attack.Origin);
	const FVector Dir(Attack.Direction);
	const FName ImpactHint = Attack.SourceEnemy
		? FName(*Attack.SourceEnemy->Def().Id)
		: (Attack.Shape == EOutpostAttackShape::Line
			? FName(TEXT("shooter_rifle_shot"))
			: (Attack.Shape == EOutpostAttackShape::Cone ? FName(TEXT("shepherd_staff_wave")) : FName(TEXT("spitter_acid_pool"))));
	if (Attack.Shape == EOutpostAttackShape::Line)
	{
		const FVector Muzzle = Origin + FVector(0.f, 0.f, 92.f);
		const FVector End = Muzzle + Dir * Attack.Length;
		OutpostShapes::Tracer(World, Muzzle, End);
		OutpostShapes::Splash(World, Muzzle, Dir, Attack.Color, 5, 8.f);
		UOutpostAudio::PlayWeaponShot(World, TEXT("enemy_shooter_fire"), FName(TEXT("shooter_rifle")), EOutpostShotSourceKind::Enemy, &Muzzle, 0.95f);
	}
	else
	{
		OutpostShapes::Splash(World, Origin + FVector(0.f, 0.f, 20.f), FVector::UpVector, Attack.Color, 10, 12.f);
		UOutpostAudio::PlayAttackImpact(World, ImpactHint, Origin);
	}
}

bool UOutpostAttackSubsystem::ReceiveClientAttackOutcome(AOutpostCharacter* Player, uint32 AttackId, bool bClientSaysHit, const FVector& ReportedLocation)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || !Player)
	{
		TotalRejectedHitCount++;
		return false;
	}
	FActiveAttack* Found = ActiveAttacks.FindByPredicate([AttackId](const FActiveAttack& A)
	{
		return A.Data.AttackId == AttackId;
	});
	if (!Found)
	{
		TotalRejectedHitCount++;
		return false;
	}
	if (!bClientSaysHit)
	{
		if (!Found->AcknowledgedPlayers.Contains(Player))
		{
			Found->AcknowledgedPlayers.Add(Player);
			TotalDodgedAckCount++;
		}
		return false;
	}
	return ValidateAndApplyClientHit(Player, AttackId, ReportedLocation);
}

bool UOutpostAttackSubsystem::ValidateAndApplyClientHit(AOutpostCharacter* Victim, uint32 AttackId, const FVector& ReportedLocation)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || !Victim)
	{
		TotalRejectedHitCount++;
		return false;
	}

	FActiveAttack* Found = ActiveAttacks.FindByPredicate([AttackId](const FActiveAttack& A)
	{
		return A.Data.AttackId == AttackId;
	});
	if (!Found)
	{
		TotalRejectedHitCount++;
		return false;
	}

	const double ServerNow = GetSyncedServerTime();
	const bool bAlreadyHit = Found->HitPlayers.Contains(Victim);
	const bool bTargetable = AOutpostEnemy::IsTargetableCombatPlayer(Victim) && !OutpostEnemyRules::HasDamageProtectionTag(Victim->Tags);
	const bool bServerLos = !Found->Data.bRequireLineOfSight || HasAttackLineOfSight(Found->Data, Victim);

	const bool bValid = OutpostAttackRules::ValidateServerHit(
		Found->Data,
		ServerNow,
		ReportedLocation,
		Victim->GetActorLocation(),
		bTargetable,
		bAlreadyHit,
		bServerLos);
	if (!bValid)
	{
		TotalRejectedHitCount++;
		return false;
	}

	Found->AcknowledgedPlayers.Add(Victim);
	Found->HitPlayers.Add(Victim);
	TotalConfirmedHitCount++;
	const float HealthBefore = Victim->GetHealth();
	ApplyValidatedDamage(Victim, Found->Data);
	TotalConfirmedDamage += FMath::Max(0.f, HealthBefore - Victim->GetHealth());
	return true;
}

void UOutpostAttackSubsystem::ResolveSilentClientFallback(FActiveAttack& Entry)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || Entry.bServerFallbackResolved)
	{
		return;
	}
	Entry.bServerFallbackResolved = true;

	auto CheckPlayer = [this, &Entry](AOutpostCharacter* Player)
	{
		if (!Player || !AOutpostEnemy::IsTargetableCombatPlayer(Player) || OutpostEnemyRules::HasDamageProtectionTag(Player->Tags))
		{
			return;
		}
		if (Entry.AcknowledgedPlayers.Contains(Player) || Entry.HitPlayers.Contains(Player))
		{
			return;
		}
		const bool bServerLos = !Entry.Data.bRequireLineOfSight || HasAttackLineOfSight(Entry.Data, Player);
		if (OutpostAttackRules::EvaluateServerFallbackHit(Entry.Data, Player->GetActorLocation(), Player->IsAlive(), Player->IsDodging(), bServerLos))
		{
			Entry.AcknowledgedPlayers.Add(Player);
			Entry.HitPlayers.Add(Player);
			TotalFallbackHitCount++;
			TotalConfirmedHitCount++;
			const float HealthBefore = Player->GetHealth();
			ApplyValidatedDamage(Player, Entry.Data);
			TotalConfirmedDamage += FMath::Max(0.f, HealthBefore - Player->GetHealth());
		}
	};

	if (!Entry.RelevantPlayers.IsEmpty())
	{
		for (const TWeakObjectPtr<AOutpostCharacter>& WeakPlayer : Entry.RelevantPlayers)
		{
			CheckPlayer(WeakPlayer.Get());
		}
	}
	else
	{
		for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
		{
			CheckPlayer(*It);
		}
	}
}

void UOutpostAttackSubsystem::ApplyValidatedDamage(AOutpostCharacter* Victim, const FOutpostAttackAnnouncement& Attack)
{
	if (!Victim || !AOutpostEnemy::IsTargetableCombatPlayer(Victim) || OutpostEnemyRules::HasDamageProtectionTag(Victim->Tags) || Attack.Damage <= 0.f)
	{
		return;
	}

	// Unified rolling burst-damage cap across all announced boss attacks and enemy bites combined (max 60 in 1.5 s).
	const double Now = GetSyncedServerTime();
	TArray<OutpostAttackRules::FRecentDamageEntry>& History = RecentDamageByPlayer.FindOrAdd(Victim);
	const float CappedDamage = OutpostAttackRules::ApplyRollingDamageCap(History, Now, Attack.Damage);
	if (CappedDamage <= 0.f)
	{
		return;
	}

	// C14: Record exact enemy + attack definition ID before TakeDamage so the I6b death screen names the true attack!
	const FName AttackerId = ::IsValid(Attack.SourceEnemy.Get()) ? FName(*Attack.SourceEnemy->Def().Id) : NAME_None;
	Victim->RecordIncomingHit(AttackerId, Attack.AttackDefId, CappedDamage);

	// AOutpostCharacter::TakeDamage deducts Health directly, triggers hurt/combat feedback,
	// and works even when SourceEnemy has already died.
	FDamageEvent DamageEvent;
	Victim->TakeDamage(CappedDamage, DamageEvent, nullptr, Attack.SourceEnemy.Get());
}

void UOutpostAttackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Flush relevance-filtered per-tick attack batches to nearby clients.
	FlushPendingAttackBatches();

	if (ActiveAttacks.IsEmpty())
	{
		return;
	}

	const UWorld* World = GetWorld();
	const bool bIsAuthority = World && World->GetNetMode() != NM_Client;
	const double ServerNow = GetSyncedServerTime();

	bIsTickingAttacks = true;
	for (int32 i = ActiveAttacks.Num() - 1; i >= 0; --i)
	{
		if (!ActiveAttacks.IsValidIndex(i))
		{
			continue;
		}
		const bool bImpacted = ServerNow >= ActiveAttacks[i].Data.ImpactServerTime;
		const float Progress = OutpostAttackRules::ComputeTelegraphProgress(
			ServerNow, ActiveAttacks[i].Data.StartServerTime, ActiveAttacks[i].Data.ImpactServerTime);

		if (AOutpostAttackTelegraphVisual* Visual = ActiveAttacks[i].Visual.Get())
		{
			if (ServerNow >= ActiveAttacks[i].Data.ImpactServerTime + PostImpactVisualSeconds)
			{
				ReleaseVisual(Visual);
				ActiveAttacks[i].Visual.Reset();
			}
			else
			{
				Visual->UpdateProgress(Progress, bImpacted);
			}
		}

		if (bImpacted && !ActiveAttacks[i].bClientEvaluated)
		{
			ActiveAttacks[i].bClientEvaluated = true;
			EvaluateLocalPlayerImpact(ActiveAttacks[i]);
		}
		if (ActiveAttacks.IsValidIndex(i) && bImpacted && !ActiveAttacks[i].bImpactEffectsShown)
		{
			ActiveAttacks[i].bImpactEffectsShown = true;
			PlayImpactFeedback(ActiveAttacks[i].Data);
		}
		if (ActiveAttacks.IsValidIndex(i) && bIsAuthority && !ActiveAttacks[i].bServerFallbackResolved
			&& ServerNow >= ActiveAttacks[i].Data.ImpactServerTime + OutpostAttackRules::ServerAckTimeoutSeconds)
		{
			ResolveSilentClientFallback(ActiveAttacks[i]);
		}

		if (ActiveAttacks.IsValidIndex(i) && ServerNow >= ActiveAttacks[i].ExpireServerTime)
		{
			ReleaseVisual(ActiveAttacks[i].Visual.Get());
			ActiveAttacks.RemoveAtSwap(i);
		}
	}
	bIsTickingAttacks = false;

	if (!DeferredCancelSources.IsEmpty())
	{
		TArray<TWeakObjectPtr<const AOutpostEnemy>> PendingCancels = MoveTemp(DeferredCancelSources);
		DeferredCancelSources.Reset();
		for (const TWeakObjectPtr<const AOutpostEnemy>& Src : PendingCancels)
		{
			if (const AOutpostEnemy* Enemy = Src.Get())
			{
				CancelAttacksForSourceImmediate(Enemy);
			}
		}
	}
}
