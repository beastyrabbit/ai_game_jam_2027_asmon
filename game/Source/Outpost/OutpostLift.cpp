#include "OutpostLift.h"

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostQuest.h"
#include "OutpostSave.h"

namespace
{
	const FName LiftZoneCabin(TEXT("nest_aufzug"));
	const FName LiftZoneBottomDoor(TEXT("nest_einstieg"));
	const FName LiftZoneTopDoor(TEXT("nest_ausstieg"));
	const FName LiftZoneBottomBarrier(TEXT("nest_sperre"));
	const FName LiftZoneTopBarrier(TEXT("porter_sperre"));
	const FName LiftZoneTopFloor(TEXT("raum5_porter"));
	const FName LiftFlagBossDead(TEXT("broodmother_dead"));
	const FName LiftFlagArrivedTop(TEXT("lift_arrived_top"));

	void CmdBroodmotherDead(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.BroodmotherDead must run on server"));
			return;
		}
		const int32 GroupId = (!Args.IsEmpty() && Args[0].IsNumeric()) ? FCString::Atoi(*Args[0]) : 0;
		const bool bOk = AOutpostLift::TriggerBroodmotherDead(World, GroupId);
		UE_LOG(LogTemp, Display, TEXT("outpost.BroodmotherDead (group=%d): %s"), GroupId, bOk ? TEXT("activated") : TEXT("no lift found"));
	}

	void CmdLift(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Lift must run on server"));
			return;
		}
		const FString Action = Args.IsEmpty() ? TEXT("status") : Args[0];
		const int32 GroupId = (Args.Num() >= 2 && Args[1].IsNumeric()) ? FCString::Atoi(*Args[1]) : 0;
		AOutpostLift* Lift = AOutpostLift::FindLift(World, GroupId);
		if (!Lift)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Lift: no lift for group %d"), GroupId);
			return;
		}
		if (Action.Equals(TEXT("activate"), ESearchCase::IgnoreCase))
		{
			AOutpostLift::TriggerBroodmotherDead(World, GroupId);
		}
		else if (Action.Equals(TEXT("depart"), ESearchCase::IgnoreCase) || Action.Equals(TEXT("up"), ESearchCase::IgnoreCase))
		{
			Lift->StartTripUp();
		}
		else if (Action.Equals(TEXT("return"), ESearchCase::IgnoreCase) || Action.Equals(TEXT("down"), ESearchCase::IgnoreCase))
		{
			Lift->StartReturnDown();
		}
		else if (Action.Equals(TEXT("reset"), ESearchCase::IgnoreCase))
		{
			Lift->ResetLift();
		}
		UE_LOG(LogTemp, Display, TEXT("outpost.Lift [group=%d]: phase=%d pos=(%.0f,%.0f,%.0f) floorZone=%s bottomOpen=%d topOpen=%d"),
			GroupId, static_cast<int32>(Lift->GetPhase()),
			Lift->GetActorLocation().X, Lift->GetActorLocation().Y, Lift->GetActorLocation().Z,
			*Lift->GetCurrentFloorZone().ToString(),
			Lift->AreBottomDoorsOpen() ? 1 : 0, Lift->AreTopDoorsOpen() ? 1 : 0);
	}

	FAutoConsoleCommandWithWorldAndArgs CommandBroodmotherDead(
		TEXT("outpost.BroodmotherDead"),
		TEXT("Triggers broodmother_dead on the server (opens roofGate, nest_letzte_eier, and activates the nest elevator)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdBroodmotherDead));

	FAutoConsoleCommandWithWorldAndArgs CommandLift(
		TEXT("outpost.Lift"),
		TEXT("Controls the nest elevator on the server: outpost.Lift <status|activate|depart|return|reset> [groupId]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdLift));
}

namespace OutpostLiftRules
{
	float ComputePathLength(const TArray<FVector>& Path)
	{
		float Total = 0.f;
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			Total += static_cast<float>(FVector::Dist(Path[i - 1], Path[i]));
		}
		return Total;
	}

	FVector EvaluatePathPosition(const TArray<FVector>& Path, double ElapsedSeconds, float DurationSeconds, bool bReverse)
	{
		if (Path.IsEmpty())
		{
			return FVector::ZeroVector;
		}
		if (Path.Num() == 1 || DurationSeconds <= KINDA_SMALL_NUMBER)
		{
			return bReverse ? Path[0] : Path.Last();
		}

		const float Alpha = static_cast<float>(FMath::Clamp(ElapsedSeconds / static_cast<double>(DurationSeconds), 0.0, 1.0));
		const float PathAlpha = bReverse ? (1.f - Alpha) : Alpha;
		const float TotalLen = ComputePathLength(Path);
		if (TotalLen <= KINDA_SMALL_NUMBER)
		{
			return Path[0];
		}

		float TargetDist = PathAlpha * TotalLen;
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			const float SegLen = static_cast<float>(FVector::Dist(Path[i - 1], Path[i]));
			if (TargetDist <= SegLen || i == Path.Num() - 1)
			{
				const float SegAlpha = SegLen > KINDA_SMALL_NUMBER ? FMath::Clamp(TargetDist / SegLen, 0.f, 1.f) : 1.f;
				return FMath::Lerp(Path[i - 1], Path[i], SegAlpha);
			}
			TargetDist -= SegLen;
		}
		return Path.Last();
	}

	void ResolveDoorStates(EOutpostLiftPhase Phase, bool& bOutBottomOpen, bool& bOutTopOpen)
	{
		// Safety invariant: ALL doors are strictly closed while moving up or returning down.
		bOutBottomOpen = (Phase == EOutpostLiftPhase::WaitingAtBottom);
		bOutTopOpen = (Phase == EOutpostLiftPhase::ArrivedAtTop);
	}

	FName ResolveFloorZoneForPhase(EOutpostLiftPhase Phase)
	{
		// clemency.md:68 — hand over the moving cabin floor to the destination floor (Hall / raum5_porter) upon arrival.
		return (Phase == EOutpostLiftPhase::ArrivedAtTop) ? LiftZoneTopFloor : LiftZoneCabin;
	}

	bool IsPointInsideCabin(const FVector& CabinOriginCm, const FVector& PointCm)
	{
		// Cabin interior is 5x5 m centered on CabinOriginCm (walls at +/-275 cm, half-thickness 25 cm -> clear +/-250 cm).
		const FVector Rel = PointCm - CabinOriginCm;
		return FMath::Abs(Rel.X) <= 245.f && FMath::Abs(Rel.Y) <= 245.f && Rel.Z >= -40.f && Rel.Z <= 460.f;
	}

	bool IsPointInLowerNest(const FVector& PointCm)
	{
		return PointCm.Z < -1200.f;
	}

	bool IsPointInLiftShaftOrNest(const TArray<FVector>& Path, const FVector& PointCm)
	{
		if (IsPointInLowerNest(PointCm))
		{
			return true;
		}
		if (Path.IsEmpty())
		{
			return false;
		}
		// Once clearly past porter_sperre into raum5_porter (north of Y = Top.Y - 340 at Porter floor height), the player has safely exited.
		const FVector& TopOrigin = Path.Last();
		if (PointCm.Z >= TopOrigin.Z - 120.f && PointCm.Y <= TopOrigin.Y - 340.f && FMath::Abs(PointCm.X - TopOrigin.X) < 1200.f)
		{
			return false;
		}
		// Inside the cabin at top or bottom station, or anywhere along the shaft segments (including mid-shaft at Z = -600!).
		if (IsPointInsideCabin(Path[0], PointCm) || IsPointInsideCabin(TopOrigin, PointCm))
		{
			return true;
		}
		constexpr float ShaftHalfRadiusCm = 420.f;
		const float ShaftRadiusSq = FMath::Square(ShaftHalfRadiusCm);
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			const FVector Closest = FMath::ClosestPointOnSegment(PointCm, Path[i - 1], Path[i]);
			if (FVector::DistSquared(PointCm, Closest) <= ShaftRadiusSq)
			{
				return true;
			}
		}
		return false;
	}

	bool IsPointNearBottomStation(const FVector& BottomCabinOriginCm, const FVector& PointCm)
	{
		return IsPointInLowerNest(PointCm) && FVector::DistSquared2D(BottomCabinOriginCm, PointCm) <= FMath::Square(3200.f);
	}

	bool ShouldCabinBlockGroup(int32 CabinGroupId, int32 PlayerGroupId)
	{
		return CabinGroupId == PlayerGroupId;
	}

	FVector ResolveSafeTopExitPosition(const FVector& TopCabinOriginCm)
	{
		// Porter hall opens immediately north (-Y) of TopCabinOriginCm (-4600, 2000, 0) past porter_sperre at Y=1660.
		return TopCabinOriginCm + FVector(0.f, -580.f, 95.f);
	}
}

AOutpostLift::AOutpostLift()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);

	// Movable root so UE's UCharacterMovementComponent::UpdateBasedMovement treats cabin floor as a dynamic base.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("LiftRoot"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	// Named default subobject gives the cabin floor a stable network identity across server and clients
	// so FBasedMovementInfo replicates cleanly when riding the moving elevator in multiplayer.
	FloorComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LiftFloor"));
	FloorComponent->SetupAttachment(RootComponent);
	FloorComponent->SetMobility(EComponentMobility::Movable);
	FloorComponent->SetCollisionProfileName(TEXT("BlockAll"));
	FloorComponent->SetCanEverAffectNavigation(false);
	FloorComponent->CanCharacterStepUpOn = ECB_Yes;
}

void AOutpostLift::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostLift, NetState);
}

void AOutpostLift::BeginPlay()
{
	Super::BeginPlay();
	// On remote clients, initialize movable cabin geometry automatically once the replicated server lift spawns.
	if (!bInitialized && GetWorld() && GetWorld()->GetNetMode() == NM_Client)
	{
		InitializeLift(NetState.GroupId, nullptr);
	}
}

double AOutpostLift::ResolveServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

void AOutpostLift::InitializeLift(
	int32 InGroupId,
	const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* GrayboxZoneMeshes)
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;
	NetState.GroupId = InGroupId;
	NetState.TripDuration = DefaultTravelDurationSeconds;

	if (const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this); Data && Data->IsLoaded())
	{
		LiftPath = Data->Lift().Path;
	}
	if (LiftPath.IsEmpty())
	{
		// Fallback matching graybox.json if called in a stripped unit test without loaded graybox.
		LiftPath = {
			FVector(800.f, 1800.f, -2600.f),
			FVector(800.f, 3500.f, -600.f),
			FVector(-4600.f, 3500.f, -600.f),
			FVector(-4600.f, 2000.f, 0.f),
		};
	}

	SetActorLocation(LiftPath[0], false, nullptr, ETeleportType::TeleportPhysics);
	BuildCabinGeometry(GrayboxZoneMeshes);
	UpdateFloorZoneTag(LiftZoneCabin);
	ApplyStateAtTime(ResolveServerTime());
}

void AOutpostLift::BuildCabinGeometry(const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* GrayboxZoneMeshes)
{
	// Hide & disable collision on the static graybox cabin boxes for Group 0 so the shaft is completely clear.
	if (GrayboxZoneMeshes)
	{
		if (const TArray<TObjectPtr<UStaticMeshComponent>>* StaticCabin = GrayboxZoneMeshes->Find(LiftZoneCabin))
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

	// Suppress the static gate clones for the two moving cabin doors (nest_einstieg, nest_ausstieg) without altering their IsOpen() state.
	if (UWorld* World = GetWorld())
	{
		if (AOutpostGate* BottomDoorGate = AOutpostGate::FindGate(World, LiftZoneBottomDoor))
		{
			BottomDoorGate->SetSuppressedByLift(true);
		}
		if (AOutpostGate* TopDoorGate = AOutpostGate::FindGate(World, LiftZoneTopDoor))
		{
			TopDoorGate->SetSuppressedByLift(true);
		}
	}

	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	UStaticMesh* CubeMesh = OutpostGraybox::LoadCubeMesh();
	if (!Data || !Data->IsLoaded() || !CubeMesh || LiftPath.IsEmpty())
	{
		return;
	}

	const FVector PathStart = LiftPath[0];
	TMap<FString, UMaterialInterface*> Materials;

	for (const FOutpostGrayboxBox& SrcBox : Data->Boxes())
	{
		const bool bIsCabin = (SrcBox.Zone == LiftZoneCabin);
		const bool bIsBottomDoor = (SrcBox.Zone == LiftZoneBottomDoor);
		const bool bIsTopDoor = (SrcBox.Zone == LiftZoneTopDoor);
		if (!bIsCabin && !bIsBottomDoor && !bIsTopDoor)
		{
			continue;
		}

		// Convert world graybox coordinates into cabin-local offset relative to path[0] (zero rotation).
		FOutpostGrayboxBox LocalBox = SrcBox;
		LocalBox.Center = SrcBox.Center - PathStart;

		UMaterialInterface* Mat = OutpostGraybox::GetKindMaterial(this, LocalBox.Kind, Materials);
		UStaticMeshComponent* Comp = nullptr;
		if (bIsCabin && SrcBox.Kind.Equals(TEXT("floor"), ESearchCase::IgnoreCase) && FloorComponent && FloorComponent->GetStaticMesh() == nullptr)
		{
			// Reuse the named default subobject LiftFloor so its net-stable identity is preserved.
			Comp = FloorComponent;
			Comp->SetStaticMesh(CubeMesh);
			Comp->SetRelativeTransform(FTransform(FRotator(LocalBox.Pitch, LocalBox.Yaw, 0.f), LocalBox.Center, LocalBox.Size / 100.f));
			Comp->SetCollisionProfileName(TEXT("BlockAll"));
			const FName ZoneTag = OutpostGraybox::MakeZoneTag(LocalBox.Zone);
			if (!ZoneTag.IsNone() && !Comp->ComponentTags.Contains(ZoneTag))
			{
				Comp->ComponentTags.Add(ZoneTag);
			}
			if (Mat)
			{
				Comp->SetMaterial(0, Mat);
			}
		}
		else
		{
			Comp = OutpostGraybox::AddBoxComponent(this, RootComponent, LocalBox, CubeMesh, Mat);
		}
		if (!Comp)
		{
			continue;
		}
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetCanEverAffectNavigation(false);
		Comp->CanCharacterStepUpOn = ECB_Yes;

		if (bIsCabin)
		{
			CabinStructureMeshes.Add(Comp);
			if (SrcBox.Kind.Equals(TEXT("floor"), ESearchCase::IgnoreCase) && !FloorComponent)
			{
				FloorComponent = Comp;
			}
		}
		else if (bIsBottomDoor)
		{
			BottomDoorMeshes.Add(Comp);
		}
		else if (bIsTopDoor)
		{
			TopDoorMeshes.Add(Comp);
		}
	}
}

void AOutpostLift::UpdateFloorZoneTag(FName NewZone)
{
	if (CurrentFloorZone == NewZone && FloorComponent)
	{
		return;
	}
	CurrentFloorZone = NewZone;
	if (!FloorComponent)
	{
		return;
	}
	const FString Prefix(TEXT("OutpostZone:"));
	FloorComponent->ComponentTags.RemoveAll([&Prefix](FName Tag)
	{
		return Tag.ToString().StartsWith(Prefix, ESearchCase::IgnoreCase);
	});
	const FName Tag = OutpostGraybox::MakeZoneTag(NewZone);
	if (!Tag.IsNone())
	{
		FloorComponent->ComponentTags.Add(Tag);
	}
}

bool AOutpostLift::AreBottomDoorsOpen() const
{
	bool bBottom = false, bTop = false;
	OutpostLiftRules::ResolveDoorStates(NetState.Phase, bBottom, bTop);
	return bBottom;
}

bool AOutpostLift::AreTopDoorsOpen() const
{
	bool bBottom = false, bTop = false;
	OutpostLiftRules::ResolveDoorStates(NetState.Phase, bBottom, bTop);
	return bTop;
}

FVector AOutpostLift::GetCabinLocationAtServerTime(double ServerTime) const
{
	if (LiftPath.IsEmpty())
	{
		return GetActorLocation();
	}
	switch (NetState.Phase)
	{
	case EOutpostLiftPhase::Locked:
	case EOutpostLiftPhase::WaitingAtBottom:
		return LiftPath[0];
	case EOutpostLiftPhase::ArrivedAtTop:
		return LiftPath.Last();
	case EOutpostLiftPhase::MovingUp:
		return OutpostLiftRules::EvaluatePathPosition(LiftPath, ServerTime - NetState.TripStartTime, NetState.TripDuration, false);
	case EOutpostLiftPhase::ReturningDown:
		return OutpostLiftRules::EvaluatePathPosition(LiftPath, ServerTime - NetState.TripStartTime, NetState.TripDuration, true);
	default:
		return LiftPath[0];
	}
}

FTransform AOutpostLift::GetSafeTopExitTransform() const
{
	const FVector TopOrigin = LiftPath.IsEmpty() ? FVector(-4600.f, 2000.f, 0.f) : LiftPath.Last();
	const FVector ExitPos = OutpostLiftRules::ResolveSafeTopExitPosition(TopOrigin);
	return FTransform(FRotator(0.f, -90.f, 0.f), ExitPos);
}

void AOutpostLift::ApplyDoorStates(bool bBottomOpen, bool bTopOpen)
{
	if (bHasAppliedInitialDoors && bBottomOpen == bLastBottomDoorOpen && bTopOpen == bLastTopDoorOpen)
	{
		return;
	}
	const bool bClosingBottom = bHasAppliedInitialDoors && bLastBottomDoorOpen && !bBottomOpen;
	const bool bClosingTop = bHasAppliedInitialDoors && bLastTopDoorOpen && !bTopOpen;

	bHasAppliedInitialDoors = true;
	bLastBottomDoorOpen = bBottomOpen;
	bLastTopDoorOpen = bTopOpen;

	if (HasAuthority() && (bClosingBottom || bClosingTop))
	{
		PushActorsClearOfCabinDoors(bClosingBottom);
	}

	auto SetDoorMeshList = [](TArray<TObjectPtr<UStaticMeshComponent>>& List, bool bOpen)
	{
		for (UStaticMeshComponent* Mesh : List)
		{
			if (Mesh)
			{
				Mesh->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
				Mesh->SetVisibility(!bOpen);
			}
		}
	};
	SetDoorMeshList(BottomDoorMeshes, bBottomOpen);
	SetDoorMeshList(TopDoorMeshes, bTopOpen);

	// Re-suppress any moving door gates spawned after the lift and re-apply current door/station barrier states.
	if (UWorld* World = GetWorld())
	{
		if (AOutpostGate* BottomDoorGate = AOutpostGate::FindGate(World, LiftZoneBottomDoor))
		{
			BottomDoorGate->SetSuppressedByLift(true);
		}
		if (AOutpostGate* TopDoorGate = AOutpostGate::FindGate(World, LiftZoneTopDoor))
		{
			TopDoorGate->SetSuppressedByLift(true);
		}
	}
	if (HasAuthority() && NetState.GroupId == 0)
	{
		if (UWorld* World = GetWorld())
		{
			AOutpostGate::SetGateOpenByName(World, LiftZoneBottomBarrier, bBottomOpen);
			AOutpostGate::SetGateOpenByName(World, LiftZoneTopBarrier, bTopOpen);
		}
	}
}

void AOutpostLift::ReapplyDoorAndGateStates()
{
	bHasAppliedInitialDoors = false;
	bool bBottomOpen = false, bTopOpen = false;
	OutpostLiftRules::ResolveDoorStates(NetState.Phase, bBottomOpen, bTopOpen);
	ApplyDoorStates(bBottomOpen, bTopOpen);
	if (HasAuthority() && NetState.GroupId == 0 && NetState.bBossDead)
	{
		if (UWorld* World = GetWorld())
		{
			AOutpostGate::ApplyBossDead(World, true);
			AOutpostGate::SetGateOpenByName(World, TEXT("nest_letzte_eier"), true);
		}
	}
}

void AOutpostLift::CarryUnbasedCabinPawns(const FVector& OldCabinPos, const FVector& NewCabinPos)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Delta = NewCabinPos - OldCabinPos;
	if (Delta.IsNearlyZero(0.01f))
	{
		return;
	}

	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (!Pawn || Pawn->IsActorBeingDestroyed() || Pawn->GetLocalRole() == ROLE_SimulatedProxy)
		{
			continue;
		}
		// Never touch pawns belonging to another group when this lift ignores them.
		if (FloorComponent && FloorComponent->GetMoveIgnoreActors().Contains(Pawn))
		{
			continue;
		}
		const FVector PawnLoc = Pawn->GetActorLocation();
		if (!OutpostLiftRules::IsPointInsideCabin(OldCabinPos, PawnLoc))
		{
			continue;
		}

		const ACharacter* Char = Cast<ACharacter>(Pawn);
		const UCharacterMovementComponent* CMC = Char ? Char->GetCharacterMovement() : nullptr;
		const float HalfHeight = (Char && Char->GetCapsuleComponent())
			? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
			: 92.f;

		// Controlled characters standing on LiftFloor are carried natively by UCharacterMovementComponent::UpdateBasedMovement.
		const bool bNativeBasedRide = CMC != nullptr
			&& CMC->IsMovingOnGround()
			&& CMC->GetMovementBase() == FloorComponent
			&& (Char->GetController() != nullptr || CMC->bRunPhysicsWithNoController);

		if (bNativeBasedRide)
		{
			// Safety guard only: if fast upward cabin motion ever encroaches past the feet before CMC ticks, lift above floor.
			const float MinSafeZ = NewCabinPos.Z + HalfHeight + 1.f;
			if (PawnLoc.Z + Delta.Z < MinSafeZ - 4.f)
			{
				FVector Clamped = PawnLoc;
				Clamped.Z = MinSafeZ;
				Pawn->SetActorLocation(Clamped, false, nullptr, ETeleportType::None);
			}
			continue;
		}

		// Controlled character jumping inside the moving cabin (MOVE_Falling):
		// UE 5.9 UCharacterMovementComponent sets bImpartBaseVelocityX/Y/Z = true by default
		// (CharacterMovementComponent.cpp:799-801, 1219-1230), so DoJump already imparts ALL THREE
		// cabin velocity axes (vertical AND horizontal traverse). Never add Delta.X, Delta.Y, or Delta.Z
		// on top of a live jump trajectory; only prevent fast upward floor motion from encroaching past feet.
		const bool bControlledAirborne = CMC != nullptr
			&& CMC->IsFalling()
			&& (Char->GetController() != nullptr || CMC->bRunPhysicsWithNoController);
		if (bControlledAirborne)
		{
			const float MinFloorZ = NewCabinPos.Z + HalfHeight + 2.f;
			if (PawnLoc.Z < MinFloorZ)
			{
				FVector GuardedLoc = PawnLoc;
				GuardedLoc.Z = MinFloorZ;
				Pawn->SetActorLocation(GuardedLoc, false, nullptr, ETeleportType::None);
			}
			continue;
		}

		// Carry unpossessed players and non-controller companions smoothly with the cabin
		// so fast upward travel (+414 cm/s Z) never passes through their feet or drops them into the shaft.
		FVector CarriedLoc = PawnLoc + Delta;
		const float MinFloorZ = NewCabinPos.Z + HalfHeight + 2.f;
		if (CarriedLoc.Z < MinFloorZ)
		{
			CarriedLoc.Z = MinFloorZ;
		}
		Pawn->SetActorLocation(CarriedLoc, false, nullptr, ETeleportType::None);
	}
}

void AOutpostLift::ApplyStateAtTime(double ServerTime)
{
	const FVector OldPos = GetActorLocation();
	const FVector TargetPos = GetCabinLocationAtServerTime(ServerTime);

	// C15: SetActorLocation does NOT update USceneComponent::ComponentVelocity on a non-physics actor.
	// Explicitly publish the true cabin velocity to RootComponent & FloorComponent so UE 5.9's
	// MovementBaseUtility::GetMovementBaseVelocity / GetImpartedMovementBaseVelocity imparts the exact
	// horizontal and vertical cabin velocity when a player jumps mid-ride (neither trailing nor doubling).
	const double Dt = (LastAppliedServerTime >= 0.0 && ServerTime > LastAppliedServerTime)
		? (ServerTime - LastAppliedServerTime)
		: 0.0;
	LastAppliedServerTime = ServerTime;
	const FVector CabinVelocity = (Dt > 1e-4 && Dt < 1.0 && !OldPos.Equals(TargetPos, 0.01f))
		? ((TargetPos - OldPos) / Dt)
		: FVector::ZeroVector;
	if (RootComponent)
	{
		RootComponent->ComponentVelocity = CabinVelocity;
	}
	if (FloorComponent)
	{
		FloorComponent->ComponentVelocity = CabinVelocity;
	}

	// ETeleportType::None preserves velocity/delta continuity so UE's UpdateBasedMovement carries characters smoothly without jitter.
	if (!OldPos.Equals(TargetPos, 0.05f))
	{
		SetActorLocation(TargetPos, false, nullptr, ETeleportType::None);
		CarryUnbasedCabinPawns(OldPos, TargetPos);
	}

	bool bBottomOpen = false, bTopOpen = false;
	OutpostLiftRules::ResolveDoorStates(NetState.Phase, bBottomOpen, bTopOpen);
	ApplyDoorStates(bBottomOpen, bTopOpen);

	const FName TargetFloorZone = OutpostLiftRules::ResolveFloorZoneForPhase(NetState.Phase);
	if (TargetFloorZone != CurrentFloorZone)
	{
		UpdateFloorZoneTag(TargetFloorZone);
		if (NetState.Phase == EOutpostLiftPhase::ArrivedAtTop)
		{
			const FVector LiftLoc = GetActorLocation();
			UOutpostAudio::PlayCue(this, FName(TEXT("world_elevator_stop")), &LiftLoc);
			ArrivedAtFloorEvent.Broadcast(NetState.GroupId, TargetFloorZone);
		}
	}
}

void AOutpostLift::OnRep_NetState()
{
	if (!bInitialized)
	{
		InitializeLift(NetState.GroupId, nullptr);
	}
	ApplyStateAtTime(ResolveServerTime());
}

void AOutpostLift::ActivateAfterBossDead(double ExplicitServerTime)
{
	if (!HasAuthority())
	{
		return;
	}
	NetState.bBossDead = true;
	if (NetState.Phase == EOutpostLiftPhase::Locked)
	{
		NetState.Phase = EOutpostLiftPhase::WaitingAtBottom;
		NetState.TripStartTime = -1.0;
		BoardingWaitElapsed = 0.f;
		AllBoardedElapsed = 0.f;
		ReturnGraceElapsed = 0.f;
	}
	if (NetState.GroupId == 0)
	{
		if (UWorld* World = GetWorld())
		{
			AOutpostGate::ApplyBossDead(World, true);
			AOutpostGate::SetGateOpenByName(World, TEXT("nest_letzte_eier"), true);
		}
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			Save->SetFlag(LiftFlagBossDead, true);
		}
	}
	ApplyStateAtTime(ExplicitServerTime >= 0.0 ? ExplicitServerTime : ResolveServerTime());
	ForceNetUpdate();
}

bool AOutpostLift::StartTripUp(double ExplicitServerTime)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (NetState.Phase == EOutpostLiftPhase::MovingUp || NetState.Phase == EOutpostLiftPhase::ArrivedAtTop)
	{
		return false;
	}
	// Never close doors or depart while any character in the closing doorway cannot be cleared safely!
	if (!PushActorsClearOfCabinDoors(/*bClosingBottomDoor=*/true))
	{
		return false;
	}
	const double Now = ExplicitServerTime >= 0.0 ? ExplicitServerTime : ResolveServerTime();
	NetState.bBossDead = true;
	BoardCompanionsIntoCabin();
	NetState.Phase = EOutpostLiftPhase::MovingUp;
	{
		const FVector LiftLoc = GetActorLocation();
		UOutpostAudio::PlayCue(this, FName(TEXT("world_elevator_move")), &LiftLoc);
	}
	NetState.TripStartTime = Now;
	BoardingWaitElapsed = 0.f;
	AllBoardedElapsed = 0.f;
	TopIdleEvictElapsed = 0.f;
	ReturnGraceElapsed = 0.f;
	ApplyStateAtTime(Now);
	ForceNetUpdate();
	return true;
}

bool AOutpostLift::StartReturnDown(double ExplicitServerTime)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (NetState.Phase != EOutpostLiftPhase::ArrivedAtTop)
	{
		return false;
	}
	// Never close top doors or depart downward while any character in the doorway cannot be cleared safely!
	if (!PushActorsClearOfCabinDoors(/*bClosingBottomDoor=*/false))
	{
		return false;
	}
	const double Now = ExplicitServerTime >= 0.0 ? ExplicitServerTime : ResolveServerTime();
	NetState.Phase = EOutpostLiftPhase::ReturningDown;
	NetState.TripStartTime = Now;
	TopIdleEvictElapsed = 0.f;
	ReturnGraceElapsed = 0.f;
	ApplyStateAtTime(Now);
	ForceNetUpdate();
	return true;
}

void AOutpostLift::ResetLift()
{
	if (!HasAuthority())
	{
		return;
	}
	NetState.bBossDead = false;
	NetState.Phase = EOutpostLiftPhase::Locked;
	NetState.TripStartTime = -1.0;
	BoardingWaitElapsed = 0.f;
	AllBoardedElapsed = 0.f;
	TopIdleEvictElapsed = 0.f;
	ReturnGraceElapsed = 0.f;
	bSavedTopArrival = false;
	ApplyStateAtTime(ResolveServerTime());
	ForceNetUpdate();
}

void AOutpostLift::RegisterGroupCompanion(APawn* CompanionPawn)
{
	if (CompanionPawn)
	{
		GroupCompanions.AddUnique(CompanionPawn);
	}
}

void AOutpostLift::RegisterGroupMember(APawn* PlayerPawn)
{
	if (PlayerPawn)
	{
		ExplicitGroupMembers.AddUnique(PlayerPawn);
	}
}

void AOutpostLift::ApplyGroupCollisionFilter(AActor* TargetActor, int32 TargetGroupId)
{
	if (!TargetActor)
	{
		return;
	}
	const bool bShouldBlock = OutpostLiftRules::ShouldCabinBlockGroup(NetState.GroupId, TargetGroupId);
	auto ApplyOnComponents = [TargetActor, bShouldBlock](TArray<TObjectPtr<UStaticMeshComponent>>& Comps)
	{
		for (UStaticMeshComponent* Comp : Comps)
		{
			if (Comp)
			{
				Comp->IgnoreActorWhenMoving(TargetActor, !bShouldBlock);
			}
		}
	};
	ApplyOnComponents(CabinStructureMeshes);
	ApplyOnComponents(BottomDoorMeshes);
	ApplyOnComponents(TopDoorMeshes);

	if (UPrimitiveComponent* TargetRoot = Cast<UPrimitiveComponent>(TargetActor->GetRootComponent()))
	{
		TargetRoot->IgnoreActorWhenMoving(this, !bShouldBlock);
	}

	// On clients, hide foreign-group cabins completely so they never obstruct vision or movement in the Porter hall.
	if (GetNetMode() == NM_Client)
	{
		if (const APawn* Pawn = Cast<APawn>(TargetActor); Pawn && Pawn->IsLocallyControlled())
		{
			SetActorHiddenInGame(!bShouldBlock);
		}
	}
}

bool AOutpostLift::HasPlayerLiftAccess(const APawn* Pawn) const
{
	if (!Pawn)
	{
		return false;
	}
	const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(Pawn);
	if (HasPlayerDefeatedBroodmother(GetWorld(), Pawn->GetController(), OutpostChar))
	{
		return true;
	}
	// If quest subsystem tracks this player and they have NOT defeated Brood Mother, strictly deny lift access.
	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		const FString PlayerKey = OutpostChar
			? UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(OutpostChar)
			: UOutpostQuestSubsystem::ResolvePlayerKey(Pawn->GetController());
		if (!PlayerKey.IsEmpty() && QuestSys->FindPlayerTags(PlayerKey) != nullptr)
		{
			return false;
		}
	}
	return NetState.bBossDead;
}

void AOutpostLift::CollectGroupPlayers(TArray<APawn*>& OutLivingPlayers) const
{
	OutLivingPlayers.Reset();
	auto IsLivingPawn = [](const APawn* P) -> bool
	{
		if (!P || P->IsActorBeingDestroyed())
		{
			return false;
		}
		if (const AOutpostCharacter* OC = Cast<AOutpostCharacter>(P))
		{
			return OC->IsAlive();
		}
		return true;
	};

	if (!ExplicitGroupMembers.IsEmpty())
	{
		for (const TWeakObjectPtr<APawn>& WeakPawn : ExplicitGroupMembers)
		{
			if (APawn* P = WeakPawn.Get(); IsLivingPawn(P))
			{
				OutLivingPlayers.Add(P);
			}
		}
		return;
	}
	if (!GetWorld())
	{
		return;
	}
	// Shared elevator for all living eligible players currently inside the cabin or near the lower station (until Order 7 group phasing).
	const FVector CabinPos = GetActorLocation();
	const FVector BottomPos = LiftPath.IsEmpty() ? CabinPos : LiftPath[0];
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Char = *It;
		if (!IsLivingPawn(Char) || !Char->IsPlayerControlled())
		{
			continue;
		}
		const FVector Loc = Char->GetActorLocation();
		const bool bInside = OutpostLiftRules::IsPointInsideCabin(CabinPos, Loc);
		const bool bNearBottom = OutpostLiftRules::IsPointNearBottomStation(BottomPos, Loc);
		if (bInside || (bNearBottom && HasPlayerLiftAccess(Char)))
		{
			OutLivingPlayers.Add(Char);
		}
	}
}

bool AOutpostLift::HasAnyRiderInsideCabin(const TArray<APawn*>& Players) const
{
	const FVector CabinPos = GetActorLocation();
	for (const APawn* P : Players)
	{
		if (P && OutpostLiftRules::IsPointInsideCabin(CabinPos, P->GetActorLocation()))
		{
			return true;
		}
	}
	return false;
}

bool AOutpostLift::AreAllPlayersInsideCabin(const TArray<APawn*>& Players) const
{
	if (Players.IsEmpty())
	{
		return false;
	}
	const FVector CabinPos = GetActorLocation();
	for (const APawn* P : Players)
	{
		if (!P || !OutpostLiftRules::IsPointInsideCabin(CabinPos, P->GetActorLocation()))
		{
			return false;
		}
	}
	return true;
}

bool AOutpostLift::HasStragglersAtBottom(const TArray<APawn*>& Players) const
{
	const FVector CabinPos = GetActorLocation();
	for (const APawn* P : Players)
	{
		if (P && OutpostLiftRules::IsPointInLowerNest(P->GetActorLocation())
			&& !OutpostLiftRules::IsPointInsideCabin(CabinPos, P->GetActorLocation()))
		{
			return true;
		}
	}
	return false;
}

void AOutpostLift::BoardCompanionsIntoCabin()
{
	UWorld* World = GetWorld();
	if (!World || GroupCompanions.IsEmpty())
	{
		return;
	}
	const FVector CabinPos = GetActorLocation();
	int32 SlotIdx = 0;
	for (const TWeakObjectPtr<APawn>& WeakComp : GroupCompanions)
	{
		APawn* Companion = WeakComp.Get();
		if (!Companion || Companion->IsActorBeingDestroyed())
		{
			continue;
		}
		if (OutpostLiftRules::IsPointInsideCabin(CabinPos, Companion->GetActorLocation()))
		{
			continue;
		}
		// Place non-boarding companions inside the cabin grid before doors close so nobody gets left behind.
		const float OffsetX = ((SlotIdx % 3) - 1) * 95.f;
		const float OffsetY = ((SlotIdx / 3) - 1) * 95.f;
		SlotIdx++;
		const FVector Desired = CabinPos + FVector(OffsetX, OffsetY, 100.f);
		FVector Candidate = Desired;
		if (!World->FindTeleportSpot(Companion, Candidate, Companion->GetActorRotation())
			|| !OutpostLiftRules::IsPointInsideCabin(CabinPos, Candidate))
		{
			// Never allow FindTeleportSpot to push a boarding companion back outside the cabin walls.
			Candidate = Desired;
		}
		if (!Companion->TeleportTo(Candidate, Companion->GetActorRotation(), false, true))
		{
			Companion->SetActorLocation(Candidate, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AOutpostLift::DisembarkCompanionsIntoPorterHall()
{
	UWorld* World = GetWorld();
	if (!World || GroupCompanions.IsEmpty())
	{
		return;
	}
	const FVector CabinPos = GetActorLocation();
	const FTransform BaseExit = GetSafeTopExitTransform();
	int32 Slot = 0;
	for (const TWeakObjectPtr<APawn>& WeakComp : GroupCompanions)
	{
		APawn* Companion = WeakComp.Get();
		if (!Companion || Companion->IsActorBeingDestroyed())
		{
			continue;
		}
		if (!OutpostLiftRules::IsPointInsideCabin(CabinPos, Companion->GetActorLocation()))
		{
			continue;
		}
		const int32 LateralStep = (Slot + 1) / 2;
		const float LateralSign = (Slot % 2 == 1) ? 1.f : -1.f;
		const FVector Desired = BaseExit.GetLocation() + FVector(Slot > 0 ? LateralSign * LateralStep * 90.f : 0.f, -90.f, 0.f);
		Slot++;
		FVector SafeSpot = Desired;
		const FRotator Rot = Companion->GetActorRotation();
		if (!World->FindTeleportSpot(Companion, SafeSpot, Rot) || OutpostLiftRules::IsPointInsideCabin(CabinPos, SafeSpot))
		{
			SafeSpot = Desired;
		}
		if (!Companion->TeleportTo(SafeSpot, Rot, false, true))
		{
			Companion->SetActorLocation(SafeSpot, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

bool AOutpostLift::PushActorsClearOfCabinDoors(bool bClosingBottomDoor)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	bool bAllCleared = true;
	const FVector CabinPos = GetActorLocation();
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (!Pawn || Pawn->IsActorBeingDestroyed())
		{
			continue;
		}
		const FVector Rel = Pawn->GetActorLocation() - CabinPos;
		FVector DesiredTarget = FVector::ZeroVector;
		bool bInDoorway = false;
		if (bClosingBottomDoor)
		{
			// Bottom door sits at local X = -275 cm (Y in [-250..+250]). Push doorway standers safely inside cabin (+X).
			if (FMath::Abs(Rel.X - (-275.f)) < 85.f && FMath::Abs(Rel.Y) < 280.f && Rel.Z >= -40.f && Rel.Z <= 460.f)
			{
				bInDoorway = true;
				DesiredTarget = CabinPos + FVector(-120.f, FMath::Clamp(static_cast<float>(Rel.Y), -180.f, 180.f), 95.f);
			}
		}
		else
		{
			// Top door sits at local Y = -275 cm (X in [-250..+250]). Push doorway standers safely out into Porter hall (-Y).
			if (FMath::Abs(Rel.Y - (-275.f)) < 85.f && FMath::Abs(Rel.X) < 280.f && Rel.Z >= -40.f && Rel.Z <= 460.f)
			{
				bInDoorway = true;
				DesiredTarget = CabinPos + FVector(FMath::Clamp(static_cast<float>(Rel.X), -180.f, 180.f), -440.f, 95.f);
			}
		}
		if (!bInDoorway)
		{
			continue;
		}

		FVector SafeSpot = DesiredTarget;
		const FRotator Rot = Pawn->GetActorRotation();
		const bool bFound = World->FindTeleportSpot(Pawn, SafeSpot, Rot)
			&& FVector::DistSquared(SafeSpot, DesiredTarget) <= FMath::Square(260.f);
		if (!bFound || !Pawn->TeleportTo(SafeSpot, Rot, false, false))
		{
			bAllCleared = false;
		}
	}
	return bAllCleared;
}

void AOutpostLift::EvictIdleRidersIntoPorterHall(const TArray<APawn*>& Players)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector CabinPos = GetActorLocation();
	const FTransform BaseExit = GetSafeTopExitTransform();
	int32 Slot = 0;
	for (APawn* Pawn : Players)
	{
		if (!Pawn || Pawn->IsActorBeingDestroyed() || !OutpostLiftRules::IsPointInsideCabin(CabinPos, Pawn->GetActorLocation()))
		{
			continue;
		}
		const int32 LateralStep = (Slot + 1) / 2;
		const float LateralSign = (Slot % 2 == 1) ? 1.f : -1.f;
		const FVector Desired = BaseExit.GetLocation() + FVector(Slot > 0 ? LateralSign * LateralStep * 85.f : 0.f, 0.f, 0.f);
		Slot++;
		FVector SafeSpot = Desired;
		const FRotator Rot = Pawn->GetActorRotation();
		if (World->FindTeleportSpot(Pawn, SafeSpot, Rot))
		{
			Pawn->TeleportTo(SafeSpot, Rot, false, false);
		}
		else
		{
			Pawn->TeleportTo(Desired, Rot, false, true);
		}
	}
}

void AOutpostLift::PersistTopArrivalCheckpoint()
{
	if (bSavedTopArrival || NetState.GroupId != 0)
	{
		return;
	}
	bSavedTopArrival = true;
	// Position saving is handled in one central place (UOutpostSessionSubsystem::HandleBeforeSave);
	// only mark top arrival flag in standalone offline play so broodmother_dead / quest flags are never clobbered here.
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			Save->SetFlag(LiftFlagArrivedTop, true);
		}
	}
}

void AOutpostLift::StepLift(double ServerTime, float DeltaSeconds)
{
	if (!HasAuthority())
	{
		ApplyStateAtTime(ServerTime);
		return;
	}

	const float Dt = FMath::Max(0.f, DeltaSeconds);

	if (NetState.Phase == EOutpostLiftPhase::WaitingAtBottom)
	{
		TArray<APawn*> Players;
		CollectGroupPlayers(Players);
		const bool bAnyInside = HasAnyRiderInsideCabin(Players);
		const bool bAllInside = AreAllPlayersInsideCabin(Players);

		if (bAllInside)
		{
			AllBoardedElapsed += Dt;
			if (AllBoardedElapsed >= DefaultAllBoardedDelaySeconds)
			{
				StartTripUp(ServerTime);
				return;
			}
		}
		else
		{
			AllBoardedElapsed = 0.f;
		}

		if (bAnyInside)
		{
			BoardingWaitElapsed += Dt;
			if (BoardingWaitElapsed >= DefaultBoardingTimeoutSeconds)
			{
				// Never wait forever for stragglers; depart now and return automatically once top riders exit.
				StartTripUp(ServerTime);
				return;
			}
		}
		else
		{
			BoardingWaitElapsed = 0.f;
		}
	}
	else if (NetState.Phase == EOutpostLiftPhase::MovingUp)
	{
		if (ServerTime - NetState.TripStartTime >= static_cast<double>(NetState.TripDuration))
		{
			NetState.Phase = EOutpostLiftPhase::ArrivedAtTop;
			ReturnGraceElapsed = 0.f;
			// Move cabin to final top transform BEFORE disembarking companions so Porter-hall exit is computed at top.
			ApplyStateAtTime(ServerTime);
			DisembarkCompanionsIntoPorterHall();
			PersistTopArrivalCheckpoint();
			ForceNetUpdate();
			return;
		}
	}
	else if (NetState.Phase == EOutpostLiftPhase::ArrivedAtTop)
	{
		TArray<APawn*> Players;
		CollectGroupPlayers(Players);
		const bool bAnyInside = HasAnyRiderInsideCabin(Players);
		if (bAnyInside)
		{
			ReturnGraceElapsed = 0.f;
			TopIdleEvictElapsed += Dt;
			if (TopIdleEvictElapsed >= DefaultTopIdleEvictSeconds)
			{
				// Gently move idle riders out into the Porter hall after 8 s so nobody can block the return trip.
				EvictIdleRidersIntoPorterHall(Players);
				TopIdleEvictElapsed = 0.f;
			}
		}
		else
		{
			TopIdleEvictElapsed = 0.f;
			// Shared elevator always returns to bottom once empty so latecomers/stragglers can ride up at any time.
			ReturnGraceElapsed += Dt;
			if (ReturnGraceElapsed >= DefaultReturnGraceSeconds)
			{
				StartReturnDown(ServerTime);
				return;
			}
		}
	}
	else if (NetState.Phase == EOutpostLiftPhase::ReturningDown)
	{
		if (ServerTime - NetState.TripStartTime >= static_cast<double>(NetState.TripDuration))
		{
			NetState.Phase = EOutpostLiftPhase::WaitingAtBottom;
			NetState.TripStartTime = -1.0;
			BoardingWaitElapsed = 0.f;
			AllBoardedElapsed = 0.f;
			ForceNetUpdate();
		}
	}

	ApplyStateAtTime(ServerTime);
}

void AOutpostLift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bInitialized)
	{
		return;
	}
	StepLift(ResolveServerTime(), DeltaSeconds);
}

AOutpostLift* AOutpostLift::FindLift(UWorld* World, int32 GroupId)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostLift> It(World); It; ++It)
	{
		if (AOutpostLift* Lift = *It; Lift && Lift->GetGroupId() == GroupId)
		{
			return Lift;
		}
	}
	return nullptr;
}

AOutpostLift* AOutpostLift::SpawnGroupLift(UWorld* World, int32 GroupId)
{
	if (!World)
	{
		return nullptr;
	}
	if (AOutpostLift* Existing = FindLift(World, GroupId))
	{
		return Existing;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostLift* NewLift = World->SpawnActor<AOutpostLift>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (NewLift)
	{
		NewLift->InitializeLift(GroupId, nullptr);
	}
	return NewLift;
}

bool AOutpostLift::TriggerBroodmotherDead(UWorld* World, int32 GroupId)
{
	AOutpostLift* Lift = FindLift(World, GroupId);
	if (!Lift || !Lift->HasAuthority())
	{
		return false;
	}
	Lift->ActivateAfterBossDead();
	return true;
}

bool AOutpostLift::HasPlayerDefeatedBroodmotherByKey(const UWorld* World, const FString& PlayerKey)
{
	if (!World)
	{
		return false;
	}
	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		if (!PlayerKey.IsEmpty())
		{
			if (QuestSys->HasPlayerDefeatedBroodmother(PlayerKey))
			{
				return true;
			}
			// If this player is tracked in the quest subsystem and has NOT defeated Brood Mother, strictly deny!
			if (QuestSys->FindPlayerTags(PlayerKey) != nullptr)
			{
				return false;
			}
		}
	}
	// Solo offline fallback when quest subsystem has no per-player record yet.
	if (World->GetNetMode() == NM_Standalone)
	{
		if (const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World); Save && Save->HasFlag(LiftFlagBossDead))
		{
			return true;
		}
	}
	return false;
}

bool AOutpostLift::HasPlayerDefeatedBroodmother(const UWorld* World, const AController* Controller, const AOutpostCharacter* Character)
{
	if (!World)
	{
		return false;
	}
	const FString PlayerKey = Character
		? UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Character)
		: UOutpostQuestSubsystem::ResolvePlayerKey(Controller);
	return HasPlayerDefeatedBroodmotherByKey(World, PlayerKey);
}

bool AOutpostLift::ResolvePostBossSafeSpawnForPlayerKey(UWorld* World, const FString& PlayerKey, FTransform& OutTransform, int32 GroupId)
{
	if (!World || !HasPlayerDefeatedBroodmotherByKey(World, PlayerKey))
	{
		return false;
	}
	if (const AOutpostLift* Lift = FindLift(World, GroupId))
	{
		OutTransform = Lift->GetSafeTopExitTransform();
		return true;
	}
	OutTransform = FTransform(FRotator(0.f, -90.f, 0.f), OutpostLiftRules::ResolveSafeTopExitPosition(FVector(-4600.f, 2000.f, 0.f)));
	return true;
}

bool AOutpostLift::ResolvePostBossSafeSpawnForPlayer(UWorld* World, const AController* Controller, const AOutpostCharacter* Character, FTransform& OutTransform, int32 GroupId)
{
	if (!World)
	{
		return false;
	}
	const FString PlayerKey = Character
		? UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Character)
		: UOutpostQuestSubsystem::ResolvePlayerKey(Controller);
	return ResolvePostBossSafeSpawnForPlayerKey(World, PlayerKey, OutTransform, GroupId);
}

bool AOutpostLift::ResolvePostBossSafeSpawn(UWorld* World, FTransform& OutTransform, int32 GroupId)
{
	const AOutpostLift* Lift = FindLift(World, GroupId);
	const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World);

	const bool bIsStandalone = (World && World->GetNetMode() == NM_Standalone);
	const bool bSavedBossDead = bIsStandalone && Save && Save->HasFlag(LiftFlagBossDead);
	const bool bSavedArrivedTop = bIsStandalone && Save && Save->HasFlag(LiftFlagArrivedTop);
	const bool bLiftBossDead = bIsStandalone && Lift && Lift->IsBossDead();

	if (bSavedArrivedTop || (bLiftBossDead && Lift->GetPhase() != EOutpostLiftPhase::WaitingAtBottom))
	{
		OutTransform = Lift
			? Lift->GetSafeTopExitTransform()
			: FTransform(FRotator(0.f, -90.f, 0.f), OutpostLiftRules::ResolveSafeTopExitPosition(FVector(-4600.f, 2000.f, 0.f)));
		return true;
	}
	if (bSavedBossDead && Lift)
	{
		OutTransform = Lift->GetSafeTopExitTransform();
		return true;
	}
	return false;
}
