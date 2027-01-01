#include "OutpostAttack.h"

#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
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
	constexpr int32 TelegraphStripCount = 5;
	constexpr double PostImpactVisualSeconds = 0.25;
	constexpr double ServerRecordRetentionSeconds = 1.25;

	FLinearColor ColorFromArray(const TArray<float>& Rgb, const FLinearColor& Fallback)
	{
		return Rgb.Num() == 3 ? FLinearColor(Rgb[0], Rgb[1], Rgb[2]) : Fallback;
	}
}

// ============================================================================
// AOutpostAttackRelay
// ============================================================================

AOutpostAttackRelay::AOutpostAttackRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
}

void AOutpostAttackRelay::MulticastAnnounceAttack_Implementation(const FOutpostAttackAnnouncement& Announcement)
{
	// Authority already registered the attack when StartAttackFromDef ran.
	if (HasAuthority())
	{
		return;
	}
	if (UOutpostAttackSubsystem* Subsystem = UOutpostAttackSubsystem::Find(this))
	{
		Subsystem->ReceiveAttackAnnouncement(Announcement);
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

void AOutpostAttackClientProxy::ServerReportAttackHit_Implementation(uint32 AttackId, FVector_NetQuantize ReportedLocation)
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
		Subsystem->ValidateAndApplyClientHit(Victim, AttackId, FVector(ReportedLocation));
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
	const FVector Dir2D = FVector(Announcement.Direction.X, Announcement.Direction.Y, 0.f).GetSafeNormal();
	const FRotator Facing = Dir2D.IsNearlyZero() ? FRotator::ZeroRotator : Dir2D.Rotation();
	SetActorLocationAndRotation(FVector(Announcement.Origin) + FVector(0.f, 0.f, 6.f), Facing);
	SetActorHiddenInGame(false);
	UpdateProgress(0.f, false);
}

void AOutpostAttackTelegraphVisual::UpdateProgress(float Progress, bool bImpacted)
{
	EnsureComponents();
	const float Clamped = FMath::Clamp(Progress, 0.f, 1.f);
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
		const float OuterScale = FMath::Max(10.f, CachedAnnouncement.Radius) / 50.f;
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
		const float OuterScale = FMath::Max(20.f, CachedAnnouncement.Radius) / 50.f;
		const float InnerScale = FMath::Clamp(CachedAnnouncement.InnerRadius / 50.f, 0.1f, OuterScale - 0.1f);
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
		const float Radius = FMath::Max(40.f, CachedAnnouncement.Radius);
		const float HalfAngle = FMath::Clamp(CachedAnnouncement.HalfAngleDegrees, 5.f, 175.f);
		const float FillLen = FMath::Max(30.f, Radius * FMath::Max(0.15f, Clamped));
		for (int32 i = 0; i < Strips.Num(); ++i)
		{
			const float Frac = Strips.Num() > 1 ? static_cast<float>(i) / static_cast<float>(Strips.Num() - 1) : 0.5f;
			const float AngleDeg = FMath::Lerp(-HalfAngle, HalfAngle, Frac);
			const bool bEdge = (i == 0 || i == Strips.Num() - 1);
			const float Len = bEdge ? Radius : FillLen;
			const float WidthCm = bEdge ? 14.f : FMath::Max(22.f, (Radius * FMath::DegreesToRadians(HalfAngle * 2.f)) / static_cast<float>(Strips.Num()));
			const FRotator Rot(0.f, AngleDeg, 0.f);
			const FVector Pos = Rot.Vector() * (Len * 0.5f) + FVector(0.f, 0.f, bEdge ? 3.f : 1.5f);
			Strips[i]->SetRelativeLocationAndRotation(Pos, Rot);
			Strips[i]->SetRelativeScale3D(FVector(Len / 100.f, WidthCm / 100.f, bEdge ? 0.07f : 0.04f));
			OutpostShapes::SetColor(Strips[i], bEdge ? HotColor : FMath::Lerp(DimColor, HotColor, Clamped));
			Strips[i]->SetVisibility(true);
		}
		break;
	}
	case EOutpostAttackShape::Line:
	{
		const float Length = FMath::Max(40.f, CachedAnnouncement.Length);
		const float Width = FMath::Max(16.f, CachedAnnouncement.HalfWidth * 2.f);
		const float FillWidth = FMath::Lerp(Width * 0.18f, Width, Clamped);
		if (Strips.Num() >= 3)
		{
			// Ground/footprint outer lane
			Strips[0]->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.f, 1.f), FRotator::ZeroRotator);
			Strips[0]->SetRelativeScale3D(FVector(Length / 100.f, Width / 100.f, 0.04f));
			OutpostShapes::SetColor(Strips[0], DimColor);
			Strips[0]->SetVisibility(true);

			// Charging center strip
			Strips[1]->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.f, 3.5f), FRotator::ZeroRotator);
			Strips[1]->SetRelativeScale3D(FVector(Length / 100.f, FillWidth / 100.f, 0.06f));
			OutpostShapes::SetColor(Strips[1], HotColor);
			Strips[1]->SetVisibility(true);

			// Elevated sightline telegraph for direct-fire shots (e.g. Shooter rifle glint/laser)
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
		EnsureRelaySpawned();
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
	ActiveAttacks.Reset();
	ClientProxies.Reset();
	VisualPool.Reset();
	Relay = nullptr;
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

void UOutpostAttackSubsystem::EnsureRelaySpawned()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || Relay)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Relay = World->SpawnActor<AOutpostAttackRelay>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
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

FVector UOutpostAttackSubsystem::ProjectToGround(const FVector& Point, const AActor* IgnoreActor) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Point;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostAttackGround), false, IgnoreActor);
	FHitResult Hit;
	const FVector Start = Point + FVector(0.f, 0.f, 120.f);
	const FVector End = Point - FVector(0.f, 0.f, 600.f);
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Query))
	{
		return Hit.ImpactPoint;
	}
	return Point;
}

bool UOutpostAttackSubsystem::HasAttackLineOfSight(const FOutpostAttackAnnouncement& Attack, const AOutpostCharacter* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !Target)
	{
		return false;
	}
	const FVector Start = FVector(Attack.Origin) + FVector(0.f, 0.f, Attack.bGroundTelegraph ? 45.f : 90.f);
	const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostAttackLOS), false, Attack.SourceEnemy.Get());
	Query.AddIgnoredActor(Target);
	return !World->LineTraceTestByChannel(Start, End, ECC_WorldStatic, Query);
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

	EnsureRelaySpawned();

	const double ServerNow = GetSyncedServerTime();
	const float EffectiveWarning = OutpostAttackRules::ComputeEffectiveWarningSeconds(Def);
	const FVector SafeDir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();

	FOutpostAttackAnnouncement Announcement;
	Announcement.AttackId = NextAttackId++;
	Announcement.Shape = ParsedShape;
	Announcement.Origin = ProjectToGround(Origin, SourceEnemy);
	Announcement.Direction = SafeDir;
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

	ReceiveAttackAnnouncement(Announcement);

	if (Relay)
	{
		Relay->MulticastAnnounceAttack(Announcement);
	}
	return Announcement.AttackId;
}

void UOutpostAttackSubsystem::ReceiveAttackAnnouncement(const FOutpostAttackAnnouncement& Announcement)
{
	for (const FActiveAttack& Existing : ActiveAttacks)
	{
		if (Existing.Data.AttackId == Announcement.AttackId)
		{
			return;
		}
	}

	FActiveAttack Entry;
	Entry.Data = Announcement;
	Entry.ExpireServerTime = Announcement.ImpactServerTime + ServerRecordRetentionSeconds;
	if (AOutpostAttackTelegraphVisual* Visual = AcquireVisual())
	{
		Visual->Configure(Announcement);
		Entry.Visual = Visual;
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
		const float CapsuleRadius = Player->GetCapsuleComponent()
			? Player->GetCapsuleComponent()->GetScaledCapsuleRadius()
			: OutpostAttackRules::DefaultPlayerCapsuleRadiusCm;
		const bool bHasLos = !Entry.Data.bRequireLineOfSight || HasAttackLineOfSight(Entry.Data, Player);
		const FVector ClientLocation = Player->GetActorLocation();
		const bool bHit = OutpostAttackRules::EvaluateClientHit(
			Entry.Data,
			ClientLocation,
			Player->IsAlive(),
			Player->IsDodging(),
			bHasLos,
			CapsuleRadius);
		if (!bHit)
		{
			continue;
		}
		if (World->GetNetMode() != NM_Client)
		{
			ValidateAndApplyClientHit(Player, Entry.Data.AttackId, ClientLocation);
		}
		else if (AOutpostAttackClientProxy* Proxy = FindLocalClientProxy())
		{
			Proxy->ServerReportAttackHit(Entry.Data.AttackId, ClientLocation);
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
	if (Attack.Shape == EOutpostAttackShape::Line)
	{
		const FVector Muzzle = Origin + FVector(0.f, 0.f, 92.f);
		const FVector End = Muzzle + Dir * Attack.Length;
		OutpostShapes::Tracer(World, Muzzle, End);
		OutpostShapes::Splash(World, Muzzle, Dir, Attack.Color, 5, 8.f);
		UOutpostAudio::Play(World, TEXT("rifle"), &Muzzle, 0.9f, 0.08f);
	}
	else
	{
		OutpostShapes::Splash(World, Origin + FVector(0.f, 0.f, 20.f), FVector::UpVector, Attack.Color, 10, 12.f);
		UOutpostAudio::Play(World, TEXT("crack"), &Origin, 0.8f, 0.12f);
	}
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
	const float CapsuleRadius = Victim->GetCapsuleComponent()
		? Victim->GetCapsuleComponent()->GetScaledCapsuleRadius()
		: OutpostAttackRules::DefaultPlayerCapsuleRadiusCm;
	const bool bAlreadyHit = Found->HitPlayers.Contains(Victim);
	const bool bServerLos = !Found->Data.bRequireLineOfSight || HasAttackLineOfSight(Found->Data, Victim);

	const bool bValid = OutpostAttackRules::ValidateServerHit(
		Found->Data,
		ServerNow,
		ReportedLocation,
		Victim->GetActorLocation(),
		Victim->IsAlive(),
		bAlreadyHit,
		bServerLos,
		CapsuleRadius);
	if (!bValid)
	{
		TotalRejectedHitCount++;
		return false;
	}

	Found->HitPlayers.Add(Victim);
	TotalConfirmedHitCount++;
	TotalConfirmedDamage += Found->Data.Damage;
	ApplyValidatedDamage(Victim, Found->Data);
	return true;
}

void UOutpostAttackSubsystem::ApplyValidatedDamage(AOutpostCharacter* Victim, const FOutpostAttackAnnouncement& Attack)
{
	if (!Victim || !Victim->IsAlive() || Attack.Damage <= 0.f)
	{
		return;
	}

	const float HealthBefore = Victim->GetHealth();
	FDamageEvent DamageEvent;
	Victim->TakeDamage(Attack.Damage, DamageEvent, nullptr, Attack.SourceEnemy.Get());

	// Bridge while AOutpostCharacter::TakeDamage is pending on jam/technik:
	// if TakeDamage left Health untouched and the caster satisfies ServerBitten's guard, forward to ServerBitten.
	if (FMath::IsNearlyEqual(Victim->GetHealth(), HealthBefore))
	{
		AOutpostEnemy* Source = Attack.SourceEnemy.Get();
		if (Source && Source->IsAlive() && !Source->IsInvulnerable())
		{
			if (const UWorld* World = GetWorld())
			{
				const float MaxBridgeDist = Source->Def().AttackRange + 350.f;
				if (FVector::Dist(Source->GetActorLocation(), Victim->GetActorLocation()) <= MaxBridgeDist
					&& Source->HasAttackLineOfSight(Victim))
				{
					Source->LastBiteTime = World->GetTimeSeconds();
					Victim->ServerBitten(Source);
				}
			}
		}
	}
}

void UOutpostAttackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (ActiveAttacks.IsEmpty())
	{
		return;
	}

	const double ServerNow = GetSyncedServerTime();
	for (int32 i = ActiveAttacks.Num() - 1; i >= 0; --i)
	{
		FActiveAttack& Entry = ActiveAttacks[i];
		const bool bImpacted = ServerNow >= Entry.Data.ImpactServerTime;
		const float Progress = OutpostAttackRules::ComputeTelegraphProgress(ServerNow, Entry.Data.StartServerTime, Entry.Data.ImpactServerTime);

		if (AOutpostAttackTelegraphVisual* Visual = Entry.Visual.Get())
		{
			if (ServerNow >= Entry.Data.ImpactServerTime + PostImpactVisualSeconds)
			{
				ReleaseVisual(Visual);
				Entry.Visual.Reset();
			}
			else
			{
				Visual->UpdateProgress(Progress, bImpacted);
			}
		}

		if (bImpacted && !Entry.bClientEvaluated)
		{
			Entry.bClientEvaluated = true;
			EvaluateLocalPlayerImpact(Entry);
		}
		if (bImpacted && !Entry.bImpactEffectsShown)
		{
			Entry.bImpactEffectsShown = true;
			PlayImpactFeedback(Entry.Data);
		}

		if (ServerNow >= Entry.ExpireServerTime)
		{
			ReleaseVisual(Entry.Visual.Get());
			ActiveAttacks.RemoveAtSwap(i);
		}
	}
}
