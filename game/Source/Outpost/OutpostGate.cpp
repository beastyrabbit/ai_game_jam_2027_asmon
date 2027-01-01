#include "OutpostGate.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostGraybox.h"
#include "OutpostScene.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

namespace
{
	bool ParseOpenStateArg(const FString& Arg, bool bCurrentOpen, bool& bOutOpen)
	{
		if (Arg.Equals(TEXT("1"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("open"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("auf"), ESearchCase::IgnoreCase))
		{
			bOutOpen = true;
			return true;
		}
		if (Arg.Equals(TEXT("0"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("close"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("false"), ESearchCase::IgnoreCase)
			|| Arg.Equals(TEXT("zu"), ESearchCase::IgnoreCase))
		{
			bOutOpen = false;
			return true;
		}
		if (Arg.Equals(TEXT("toggle"), ESearchCase::IgnoreCase))
		{
			bOutOpen = !bCurrentOpen;
			return true;
		}
		return false;
	}

	void LogAllGates(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AOutpostGate> It(World); It; ++It)
		{
			UE_LOG(LogTemp, Display, TEXT("outpost.Gate: %s = %s (%d boxes)"),
				*It->GetGateId().ToString(), It->IsOpen() ? TEXT("open") : TEXT("closed"), It->GetBoxCount());
			Count++;
		}
		if (Count == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("outpost.Gate: no gates in current room"));
		}
	}

	void CmdGate(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (Args.IsEmpty() || Args[0].Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			LogAllGates(World);
			return;
		}
		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Gate must be executed on the server"));
			return;
		}
		if (Args[0].Equals(TEXT("reset"), ESearchCase::IgnoreCase))
		{
			AOutpostGate::ResetGatesToArrival(World);
			return;
		}
		if (Args[0].Equals(TEXT("all"), ESearchCase::IgnoreCase))
		{
			bool bNewOpen = true;
			if (Args.Num() >= 2 && !ParseOpenStateArg(Args[1], false, bNewOpen))
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost.Gate all: expected 0|1|open|close"));
				return;
			}
			AOutpostGate::SetAllGatesOpen(World, bNewOpen);
			return;
		}

		const FName GateName(*Args[0]);
		AOutpostGate* Gate = AOutpostGate::FindGate(World, GateName);
		if (!Gate)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Gate: unknown gate '%s'"), *Args[0]);
			return;
		}
		bool bNewOpen = !Gate->IsOpen();
		if (Args.Num() >= 2 && !ParseOpenStateArg(Args[1], Gate->IsOpen(), bNewOpen))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Gate: invalid state '%s' (use 0|1|open|close|toggle)"), *Args[1]);
			return;
		}
		Gate->SetOpen(bNewOpen);
		UE_LOG(LogTemp, Display, TEXT("outpost.Gate: %s -> %s"), *GateName.ToString(), bNewOpen ? TEXT("open") : TEXT("closed"));
	}

	void CmdOuterGate(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
		if (!Data || !Data->IsLoaded())
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.OuterGate: graybox data is not loaded"));
			return;
		}
		if (Args.IsEmpty() || Args[0].Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			for (FName Zone : Data->Outside().OuterGates)
			{
				const AOutpostGate* Gate = AOutpostGate::FindGate(World, Zone);
				UE_LOG(LogTemp, Display, TEXT("outpost.OuterGate: %s = %s"),
					*Zone.ToString(), Gate ? (Gate->IsOpen() ? TEXT("open") : TEXT("closed")) : TEXT("missing"));
			}
			return;
		}
		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.OuterGate must be executed on the server"));
			return;
		}
		const FName GateName(*Args[0]);
		if (!Data->IsOuterGate(GateName))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.OuterGate: '%s' is not in outside.outerGates"), *Args[0]);
			return;
		}
		AOutpostGate* Gate = AOutpostGate::FindGate(World, GateName);
		if (!Gate)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.OuterGate: gate '%s' is not spawned"), *Args[0]);
			return;
		}
		bool bNewOpen = !Gate->IsOpen();
		if (Args.Num() >= 2 && !ParseOpenStateArg(Args[1], Gate->IsOpen(), bNewOpen))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.OuterGate: invalid state '%s'"), *Args[1]);
			return;
		}
		Gate->SetOpen(bNewOpen);
		UE_LOG(LogTemp, Display, TEXT("outpost.OuterGate: %s -> %s"), *GateName.ToString(), bNewOpen ? TEXT("open") : TEXT("closed"));
	}

	void CmdQuestH2(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestH2 must be executed on the server"));
			return;
		}
		bool bOpen = true;
		if (Args.Num() >= 1 && !ParseOpenStateArg(Args[0], false, bOpen))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestH2: expected 0|1|open|close"));
			return;
		}
		AOutpostGate::ApplyQuestH2(World, bOpen);
	}

	void CmdBossDead(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.BossDead must be executed on the server"));
			return;
		}
		bool bOpen = true;
		if (Args.Num() >= 1 && !ParseOpenStateArg(Args[0], false, bOpen))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.BossDead: expected 0|1|open|close"));
			return;
		}
		AOutpostGate::ApplyBossDead(World, bOpen);
	}

	FAutoConsoleCommandWithWorldAndArgs CommandGate(
		TEXT("outpost.Gate"),
		TEXT("Lists or switches graybox gates: outpost.Gate [list|reset|all|<name>] [0|1|open|close|toggle]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdGate));

	FAutoConsoleCommandWithWorldAndArgs CommandOuterGate(
		TEXT("outpost.OuterGate"),
		TEXT("Lists or switches outer gates from outside.outerGates: outpost.OuterGate [list|<name>] [0|1|open|close|toggle]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdOuterGate));

	FAutoConsoleCommandWithWorldAndArgs CommandQuestH2(
		TEXT("outpost.QuestH2"),
		TEXT("Opens (or closes with 0) all gates in outside.openAfterH2"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestH2));

	FAutoConsoleCommandWithWorldAndArgs CommandBossDead(
		TEXT("outpost.BossDead"),
		TEXT("Opens (or closes with 0) outside.roofGate"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdBossDead));
}

AOutpostGate::AOutpostGate()
{
	OutpostShapes::RequireAssets();
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// Static mobility keeps closed floor plates like bodenplatte_porter from behaving as moving platforms.
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AOutpostGate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostGate, GateId);
	DOREPLIFETIME(AOutpostGate, bOpen);
}

void AOutpostGate::InitializeGate(FName InGateId, bool bInitiallyOpen)
{
	GateId = InGateId;
	bOpen = bInitiallyOpen;
}

void AOutpostGate::BeginPlay()
{
	Super::BeginPlay();
	RefreshGate(true);
}

void AOutpostGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RetryCloseTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void AOutpostGate::SetOpen(bool bNewOpen)
{
	if (!HasAuthority())
	{
		return;
	}
	if (bNewOpen)
	{
		bPendingClose = false;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RetryCloseTimer);
		}
		if (bOpen)
		{
			return;
		}
		bOpen = true;
		if (HasActorBegunPlay())
		{
			RefreshGate(false);
		}
		ForceNetUpdate();
		return;
	}

	if (!bOpen && !bPendingClose)
	{
		return;
	}
	if (!HasActorBegunPlay())
	{
		bOpen = false;
		bPendingClose = false;
		return;
	}

	BuildGeometry();
	// Temporarily enable collision so FindTeleportSpot / TeleportTo avoids the closed gate itself.
	ApplyMeshState(true);
	if (!TryPushCharactersOut())
	{
		DeferCloseUntilClear();
		return;
	}

	bPendingClose = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RetryCloseTimer);
	}
	bOpen = false;
	ForceNetUpdate();
}

void AOutpostGate::DeferCloseUntilClear()
{
	// Keep gate open until overlapping characters can be moved to a valid free spot.
	ApplyMeshState(false);
	bOpen = true;
	bPendingClose = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RetryCloseTimer, this, &AOutpostGate::RetryPendingClose, 0.25f, false);
	}
	ForceNetUpdate();
	UE_LOG(LogTemp, Warning, TEXT("AOutpostGate '%s': closing deferred because an overlapping character had no free teleport spot"), *GateId.ToString());
}

void AOutpostGate::RetryPendingClose()
{
	if (HasAuthority() && bPendingClose)
	{
		SetOpen(false);
	}
}

void AOutpostGate::OnRep_GateId()
{
	if (HasActorBegunPlay())
	{
		RefreshGate(true);
	}
}

void AOutpostGate::OnRep_Open()
{
	if (HasActorBegunPlay())
	{
		const FVector Loc = GetActorLocation();
		UOutpostAudio::PlayCue(this, bOpen ? FName(TEXT("world_door_open")) : FName(TEXT("world_door_close")), &Loc);
		RefreshGate(true);
	}
}

void AOutpostGate::BuildGeometry()
{
	if (GateId.IsNone() || !Meshes.IsEmpty())
	{
		return;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	if (Data && Data->IsLoaded() && Data->Lift().MovingZones.Contains(GateId))
	{
		// Moving elevator cabin doors (nest_einstieg, nest_ausstieg) are owned by AOutpostLift; never keep static blocking clones.
		bSuppressedByLift = true;
	}
	const TArray<FOutpostGrayboxBox>* Boxes = Data ? Data->FindGateBoxes(GateId) : nullptr;
	if (!Boxes)
	{
		UE_LOG(LogTemp, Warning, TEXT("AOutpostGate: no boxes found for gate '%s'"), *GateId.ToString());
		return;
	}

	UStaticMesh* CubeMesh = OutpostGraybox::LoadCubeMesh();
	TMap<FString, UMaterialInterface*> Materials;
	for (const FOutpostGrayboxBox& Box : *Boxes)
	{
		UMaterialInterface* Material = OutpostGraybox::GetKindMaterial(this, Box.Kind, Materials);
		UStaticMeshComponent* BoxMesh = OutpostGraybox::AddBoxComponent(this, RootComponent, Box, CubeMesh, Material);
		Meshes.Add(BoxMesh);
	}
}

void AOutpostGate::SetVisualsSuppressedByScene(bool bSuppressed)
{
	if (bVisualsSuppressedByScene == bSuppressed)
	{
		return;
	}
	bVisualsSuppressedByScene = bSuppressed;
	const bool bShowClosed = !bOpen && !bSuppressedByLift;
	for (UStaticMeshComponent* BoxMesh : Meshes)
	{
		if (BoxMesh)
		{
			BoxMesh->SetVisibility(bShowClosed && !bVisualsSuppressedByScene);
		}
	}
}

void AOutpostGate::SetSuppressedByLift(bool bSuppressed)
{
	if (bSuppressedByLift == bSuppressed)
	{
		return;
	}
	bSuppressedByLift = bSuppressed;
	ApplyMeshState(!bOpen);
}

void AOutpostGate::ApplyMeshState(bool bShowClosed)
{
	const bool bEffectiveClosed = bShowClosed && !bSuppressedByLift;
	const ECollisionEnabled::Type CollisionMode = bEffectiveClosed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	for (UStaticMeshComponent* BoxMesh : Meshes)
	{
		if (BoxMesh)
		{
			BoxMesh->SetCollisionEnabled(CollisionMode);
			BoxMesh->SetVisibility(bEffectiveClosed && !bVisualsSuppressedByScene);
		}
	}
	AOutpostScene::NotifyGateStateChanged(GetWorld(), GateId, !bEffectiveClosed);
	if (HasAuthority())
	{
		UNavigationSystemV1::UpdateActorAndComponentsInNavOctree(*this);
	}
}

void AOutpostGate::RefreshGate(bool bAllowPushOut)
{
	BuildGeometry();
	ApplyMeshState(!bOpen);
	if (!bOpen && bAllowPushOut)
	{
		if (!TryPushCharactersOut() && HasAuthority())
		{
			DeferCloseUntilClear();
		}
	}
}

bool AOutpostGate::TryPushCharactersOut()
{
	if (GateId.IsNone())
	{
		return true;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	const TArray<FOutpostGrayboxBox>* Boxes = Data ? Data->FindGateBoxes(GateId) : nullptr;
	if (!Boxes || Boxes->IsEmpty())
	{
		return true;
	}

	constexpr float ClearMarginCm = 12.f;
	bool bAllCleared = true;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Character = *It;
		if (!Character || !Character->GetActorEnableCollision())
		{
			continue;
		}
		if (!HasAuthority() && !Character->IsLocallyControlled())
		{
			continue;
		}
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		if (!Capsule)
		{
			continue;
		}
		const float Radius = Capsule->GetScaledCapsuleRadius();
		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			bool bMoved = false;
			for (const FOutpostGrayboxBox& Box : *Boxes)
			{
				const FTransform BoxTransform(FRotator(Box.Pitch, Box.Yaw, 0.f), Box.Center);
				const FVector Local = BoxTransform.InverseTransformPosition(Character->GetActorLocation());
				const float Hx = Box.Size.X * 0.5f;
				const float Hy = Box.Size.Y * 0.5f;
				const float Hz = Box.Size.Z * 0.5f;

				if (FMath::Abs(Local.X) >= Hx + Radius + 2.f
					|| FMath::Abs(Local.Y) >= Hy + Radius + 2.f
					|| FMath::Abs(Local.Z) >= Hz + HalfHeight + 2.f)
				{
					continue;
				}

				FVector PrimaryLocal = Local;
				FVector AlternateLocal = Local;
				if (Hz < Hx && Hz < Hy)
				{
					// Horizontal plate such as bodenplatte_porter: push upward onto the plate unless clearly underneath.
					const float SignZ = Local.Z >= -Hz * 0.5f ? 1.f : -1.f;
					PrimaryLocal.Z = SignZ * (Hz + HalfHeight + ClearMarginCm);
					AlternateLocal.Z = -SignZ * (Hz + HalfHeight + ClearMarginCm);
				}
				else
				{
					const float PenX = (Hx + Radius) - FMath::Abs(Local.X);
					const float PenY = (Hy + Radius) - FMath::Abs(Local.Y);
					if (PenX <= PenY)
					{
						const float SignX = Local.X >= 0.f ? 1.f : -1.f;
						PrimaryLocal.X = SignX * (Hx + Radius + ClearMarginCm);
						AlternateLocal.X = -SignX * (Hx + Radius + ClearMarginCm);
					}
					else
					{
						const float SignY = Local.Y >= 0.f ? 1.f : -1.f;
						PrimaryLocal.Y = SignY * (Hy + Radius + ClearMarginCm);
						AlternateLocal.Y = -SignY * (Hy + Radius + ClearMarginCm);
					}
				}

				const FVector PrimaryWorld = BoxTransform.TransformPosition(PrimaryLocal);
				const FVector AlternateWorld = BoxTransform.TransformPosition(AlternateLocal);
				const FRotator Rot = Character->GetActorRotation();

				auto TryLocalPushTeleport = [this, Character, Rot](const FVector& DesiredWorld, float MaxAdjustCm) -> bool
				{
					FVector Candidate = DesiredWorld;
					if (!GetWorld()->FindTeleportSpot(Character, Candidate, Rot))
					{
						return false;
					}
					// Reject far adjustments so FindTeleportSpot cannot warp a trapped character through thick walls.
					if (FVector::DistSquared(Candidate, DesiredWorld) > FMath::Square(MaxAdjustCm))
					{
						return false;
					}
					return Character->TeleportTo(Candidate, Rot, false, false);
				};

				const bool bTeleported = TryLocalPushTeleport(PrimaryWorld, 120.f)
					|| TryLocalPushTeleport(AlternateWorld, 120.f);
				if (!bTeleported)
				{
					bAllCleared = false;
				}
				else
				{
					bMoved = true;
				}
			}
			if (!bMoved)
			{
				break;
			}
		}
	}
	return bAllCleared;
}

int32 AOutpostGate::SpawnAllGates(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	DestroyAllGates(World);

	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	if (!Data || !Data->IsLoaded())
	{
		return 0;
	}

	int32 GateCount = 0;
	int32 GateBoxCount = 0;
	for (FName Zone : Data->GateZones())
	{
		AOutpostGate* Gate = World->SpawnActorDeferred<AOutpostGate>(
			AOutpostGate::StaticClass(),
			FTransform::Identity,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Gate)
		{
			Gate->InitializeGate(Zone, Data->IsOpenAtArrival(Zone));
			Gate->FinishSpawning(FTransform::Identity);
			GateCount++;
			GateBoxCount += Gate->GetBoxCount();
		}
	}

	UE_LOG(LogTemp, Display, TEXT("outpost: spawned %d graybox gates (%d boxes)"), GateCount, GateBoxCount);
	return GateBoxCount;
}

void AOutpostGate::DestroyAllGates(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	TArray<AOutpostGate*> Existing;
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		Existing.Add(*It);
	}
	for (AOutpostGate* Gate : Existing)
	{
		Gate->Destroy();
	}
}

AOutpostGate* AOutpostGate::FindGate(UWorld* World, FName InGateId)
{
	if (!World || InGateId.IsNone())
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		if (It->GetGateId() == InGateId)
		{
			return *It;
		}
	}
	return nullptr;
}

bool AOutpostGate::SetGateOpenByName(UWorld* World, FName InGateId, bool bNewOpen)
{
	if (AOutpostGate* Gate = FindGate(World, InGateId))
	{
		Gate->SetOpen(bNewOpen);
		return true;
	}
	return false;
}

void AOutpostGate::ApplyQuestH2(UWorld* World, bool bNewOpen)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	int32 Changed = 0;
	for (FName Zone : Data->Outside().OpenAfterH2)
	{
		if (SetGateOpenByName(World, Zone, bNewOpen))
		{
			Changed++;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.QuestH2: set %d gates to %s"), Changed, bNewOpen ? TEXT("open") : TEXT("closed"));
}

void AOutpostGate::ApplyBossDead(UWorld* World, bool bNewOpen)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	const FName RoofGate = Data->Outside().RoofGate;
	const bool bChanged = SetGateOpenByName(World, RoofGate, bNewOpen);
	UE_LOG(LogTemp, Display, TEXT("outpost.BossDead: %s -> %s (%s)"),
		*RoofGate.ToString(), bNewOpen ? TEXT("open") : TEXT("closed"), bChanged ? TEXT("ok") : TEXT("not found"));
}

void AOutpostGate::ResetGatesToArrival(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		It->SetOpen(Data->IsOpenAtArrival(It->GetGateId()));
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Gate: reset all gates to arrival state"));
}

void AOutpostGate::SetAllGatesOpen(UWorld* World, bool bNewOpen)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		It->SetOpen(bNewOpen);
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Gate: set all gates to %s"), bNewOpen ? TEXT("open") : TEXT("closed"));
}
