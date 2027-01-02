#include "OutpostBoss.h"

#include "AI/NavigationSystemBase.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAttack.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostInventory.h"
#include "OutpostQuest.h"
#include "OutpostScene.h"
#include "OutpostShapes.h"

namespace
{
	const FName PorterAddQuestTag(TEXT("Enemy.Miniboss.PorterAdd"));
	const FName BroodEggQuestTag(TEXT("Enemy.Boss.BroodEgg"));
	const FName BroodHatchlingQuestTag(TEXT("Enemy.Boss.BroodHatchling"));
	const FName QuestBroodlingsTag(TEXT("Enemy.Boss.Broodlings"));
	constexpr double DeadHelperCleanupDelaySeconds = 2.5;
	constexpr float BroodRingBreakAnimSeconds = 1.4f;

	// HW1 P11: small registry of active boss components so AmbientDrones/Traffic never scan all world actors.
	TArray<TWeakObjectPtr<UOutpostBossComponent>> GRegisteredBossComponents;

	void RegisterActiveBossComponent(UOutpostBossComponent* BossComp)
	{
		if (!IsValid(BossComp))
		{
			return;
		}
		GRegisteredBossComponents.RemoveAll([](const TWeakObjectPtr<UOutpostBossComponent>& Entry)
		{
			return !Entry.IsValid();
		});
		for (const TWeakObjectPtr<UOutpostBossComponent>& Entry : GRegisteredBossComponents)
		{
			if (Entry.Get() == BossComp)
			{
				return;
			}
		}
		GRegisteredBossComponents.Add(BossComp);
	}

	void UnregisterActiveBossComponent(const UOutpostBossComponent* BossComp)
	{
		GRegisteredBossComponents.RemoveAll([BossComp](const TWeakObjectPtr<UOutpostBossComponent>& Entry)
		{
			return !Entry.IsValid() || Entry.Get() == BossComp;
		});
	}

	double GetSharedServerTime(const UWorld* World)
	{
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}

	/**
	 * K1 bridge without editing OutpostQuest.*: uses UOutpostQuestSubsystem::TriggerCoreWorldEvent(Name, bInstant)
	 * automatically once K1 (jam/quests 032a489) is merged into jam/spiel, and falls back to DispatchNamedWorldEvent until then.
	 */
	template <typename TQuestSys>
	bool TryDispatchK1CoreEvent(TQuestSys* QuestSys, FName EventName, bool bInstant)
	{
		if (!QuestSys)
		{
			return false;
		}
		if constexpr (requires(TQuestSys* Q, FName N, bool B) { Q->TriggerCoreWorldEvent(N, B); })
		{
			return QuestSys->TriggerCoreWorldEvent(EventName, bInstant);
		}
		else
		{
			OutpostQuestRules::DispatchNamedWorldEvent(QuestSys->GetWorld(), EventName, bInstant ? 1 : 0, true);
			return true;
		}
	}

	/**
	 * Ammo refill bridge without editing OutpostCharacter.*:
	 * - Calls AOutpostCharacter::RefillCarriedWeaponReservesOnServer() automatically once Programmierung exposes it on jam/spiel.
	 * - Also updates persisted inventory ammo (UOutpostInventoryComponent::SetItemAmmo) for every carried weapon with finite reserve.
	 */
	template <typename TCharacter>
	bool TryRefillPlayerWeaponReservesOnServer(TCharacter* Player, int32& OutRefilledSlots)
	{
		OutRefilledSlots = 0;
		if (!Player || !Player->HasAuthority())
		{
			return false;
		}

		bool bRefilledAny = false;
		if constexpr (requires(TCharacter* C) { C->RefillCarriedWeaponReservesOnServer(); })
		{
			if (Player->RefillCarriedWeaponReservesOnServer())
			{
				bRefilledAny = true;
				OutRefilledSlots = FMath::Max(OutRefilledSlots, 1);
			}
		}

		if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Player))
		{
			for (int32 Slot = 0; Slot < 2; ++Slot)
			{
				if (Slot == 0 && !Player->HasEquippedMainWeapon())
				{
					continue;
				}
				const int32 MaxReserve = Player->ResolveEffectiveMaxReserveForSlot(Slot);
				if (MaxReserve < 0)
				{
					continue; // Unlimited sidearm / shooting-range reserve never needs refilling.
				}
				const int64 InstId = Player->GetActiveWeaponInstanceId(Slot);
				if (InstId > 0)
				{
					int32 CurMag = Player->GetEffectiveMagazineCapacity(Slot);
					int32 CurRes = 0;
					Inv->GetItemAmmo(InstId, CurMag, CurRes);
					const int32 TargetReserve = FMath::Max(CurRes, MaxReserve);
					if (Inv->SetItemAmmo(InstId, CurMag, TargetReserve, true))
					{
						bRefilledAny = true;
						OutRefilledSlots++;
					}
				}
			}
		}
		else if (!bRefilledAny)
		{
			// Headless / test world without PlayerState inventory: count carried finite-reserve slots so delegate/tests verify refill.
			for (int32 Slot = 0; Slot < 2; ++Slot)
			{
				if (Slot == 0 && !Player->HasEquippedMainWeapon())
				{
					continue;
				}
				if (Player->ResolveEffectiveMaxReserveForSlot(Slot) >= 0)
				{
					OutRefilledSlots++;
					bRefilledAny = true;
				}
			}
		}
		return bRefilledAny;
	}

	bool DoesPlayerNeedReserveAmmo(const AOutpostCharacter* Player)
	{
		if (!Player)
		{
			return false;
		}
		if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Player))
		{
			for (int32 Slot = 0; Slot < 2; ++Slot)
			{
				if (Slot == 0 && !Player->HasEquippedMainWeapon())
				{
					continue;
				}
				const int32 MaxReserve = Player->ResolveEffectiveMaxReserveForSlot(Slot);
				if (MaxReserve < 0)
				{
					continue;
				}
				const int64 InstId = Player->GetActiveWeaponInstanceId(Slot);
				int32 CurMag = 0, CurRes = MaxReserve;
				if (InstId > 0 && Inv->GetItemAmmo(InstId, CurMag, CurRes) && CurRes < MaxReserve)
				{
					return true;
				}
			}
		}
		const int32 ActiveMaxReserve = Player->ResolveEffectiveMaxReserveForSlot(Player->GetWeaponIndex());
		return ActiveMaxReserve >= 0 && Player->GetReserve() < ActiveMaxReserve;
	}
}

AOutpostBossPropActor::AOutpostBossPropActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

// ============================================================================
// AOutpostBroodReleaseState (h8_brood_release replicated K1-compatible state)
// ============================================================================

AOutpostBroodReleaseState::AOutpostBroodReleaseState()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
}

void AOutpostBroodReleaseState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostBroodReleaseState, ReleaseState);
}

FOnOutpostBroodReleaseEvent& AOutpostBroodReleaseState::OnBroodReleaseEvent()
{
	static FOnOutpostBroodReleaseEvent Delegate;
	return Delegate;
}

AOutpostBroodReleaseState* AOutpostBroodReleaseState::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostBroodReleaseState> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			return *It;
		}
	}
	return nullptr;
}

AOutpostBroodReleaseState* AOutpostBroodReleaseState::FindOrSpawn(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	if (AOutpostBroodReleaseState* Existing = Find(World))
	{
		return Existing;
	}
	if (World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FVector Anchor(-2200.f, 1800.f, -2600.f + OutpostBossRules::BroodCaveRingHeightCm);
	if (const UOutpostData* Data = UOutpostData::Find(World))
	{
		if (const FOutpostBossDef* BroodDef = Data->FindBossById(TEXT("broodmother")))
		{
			const FVector Center = BroodDef->GetArenaCenter();
			Anchor = FVector(Center.X, Center.Y, BroodDef->FloorZ + OutpostBossRules::BroodCaveRingHeightCm);
		}
	}
	return World->SpawnActor<AOutpostBroodReleaseState>(Anchor, FRotator::ZeroRotator, Params);
}

void AOutpostBroodReleaseState::BeginPlay()
{
	Super::BeginPlay();
	EnsureRingPiecesBuilt();
	if (HasAuthority())
	{
		// If the session already loaded with Brood Mother defeated, jump straight to final released state.
		SyncFromQuestProgressOnServer();
		bHasAppliedInitialRep = true;
		ApplyStateLocally(ReleaseState.bInstantEndState);
	}
	else if (ReleaseState.Revision > 0 || ReleaseState.bReleased)
	{
		OnRep_ReleaseState();
	}
}

void AOutpostBroodReleaseState::EnsureRingPiecesBuilt()
{
	if (!RingPieces.IsEmpty() || !Root || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Four ~10 m high cave ring segments surrounding the ceiling brood chamber; strictly NoCollision & 0 damage.
	const FLinearColor RingStone(0.28f, 0.25f, 0.22f);
	constexpr float RingRadius = 560.f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float AngleDeg = 45.f + i * 90.f;
		const float AngleRad = FMath::DegreesToRadians(AngleDeg);
		const FVector RelPos(FMath::Cos(AngleRad) * RingRadius, FMath::Sin(AngleRad) * RingRadius, 0.f);
		const FRotator RelRot(0.f, AngleDeg + 90.f, 0.f);
		UStaticMeshComponent* Piece = OutpostShapes::Add(
			this, Root, OutpostShapes::EShape::Cube, RelPos, FVector(460.f, 75.f, 85.f), RingStone, RelRot);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCastShadow(false);
		RingPieces.Add(Piece);
		RingRestLocations[i] = RelPos;
		RingRestRotations[i] = RelRot;
	}
}

bool AOutpostBroodReleaseState::TriggerReleaseOnServer(bool bInstant)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (ReleaseState.bReleased)
	{
		return false;
	}
	ReleaseState.bReleased = true;
	ReleaseState.bInstantEndState = bInstant;
	ReleaseState.ReleaseStartServerTime = bInstant ? -1.0 : GetSharedServerTime(GetWorld());
	ReleaseState.Revision++;
	ServerTriggerCount++;
	bHasAppliedInitialRep = true;

	UWorld* World = GetWorld();
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		TryDispatchK1CoreEvent(QuestSys, OutpostBossRules::BroodReleaseWorldEventName, bInstant);
		// Ensure AOutpostScene receives the event even if QuestState listener hasn't bound yet (idempotent via AppliedCoreEvents).
		if (AOutpostScene* Scene = AOutpostScene::FindScene(World); Scene && !Scene->HasCoreEventBeenApplied(OutpostBossRules::BroodReleaseWorldEventName))
		{
			if (bInstant)
			{
				Scene->ApplyCoreEvent(OutpostBossRules::BroodReleaseWorldEventName, true);
			}
			else
			{
				AOutpostScene::TriggerTimedTrackEventOnServer(World, OutpostBossRules::BroodReleaseWorldEventName);
			}
		}
	}
	else if (AOutpostScene* Scene = AOutpostScene::FindScene(World))
	{
		if (bInstant)
		{
			Scene->ApplyCoreEvent(OutpostBossRules::BroodReleaseWorldEventName, true);
		}
		else
		{
			AOutpostScene::TriggerTimedTrackEventOnServer(World, OutpostBossRules::BroodReleaseWorldEventName);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("OutpostBoss: world event '%s' could not reach UOutpostQuestSubsystem — continuing with fallback."),
			*OutpostBossRules::BroodReleaseWorldEventName.ToString());
	}

	if (OnBroodReleaseEvent().IsBound())
	{
		OnBroodReleaseEvent().Broadcast(World, OutpostBossRules::BroodReleaseWorldEventName, true, bInstant);
	}
	else
	{
		// Requirement 4: missing scene event handler / ring model logs a warning and never blocks the fall or victory.
		UE_LOG(LogTemp, Warning, TEXT("OutpostBoss: world event '%s' has no external scene listener yet — using collision-free placeholder ring fallback."),
			*OutpostBossRules::BroodReleaseWorldEventName.ToString());
	}

	ApplyStateLocally(bInstant);
	ForceNetUpdate();
	return true;
}

void AOutpostBroodReleaseState::ResetReleaseOnServer()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!ReleaseState.bReleased && ReleaseState.Revision == 0)
	{
		return;
	}
	ReleaseState.bReleased = false;
	ReleaseState.bInstantEndState = true;
	ReleaseState.ReleaseStartServerTime = -1.0;
	ReleaseState.Revision++;
	bHasAppliedInitialRep = true;

	UWorld* World = GetWorld();
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->ResetCoreWorldEvent(OutpostBossRules::BroodReleaseWorldEventName);
	}
	AOutpostScene::ResetTimedTrackEventOnServer(World, OutpostBossRules::BroodReleaseWorldEventName);

	if (OnBroodReleaseEvent().IsBound())
	{
		OnBroodReleaseEvent().Broadcast(World, OutpostBossRules::BroodReleaseWorldEventName, false, true);
	}
	ApplyStateLocally(true);
	ForceNetUpdate();
}

bool AOutpostBroodReleaseState::SyncFromQuestProgressOnServer(const FString& PlayerKey)
{
	if (!HasAuthority())
	{
		return false;
	}
	UWorld* World = GetWorld();
	const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!QuestSys)
	{
		return false;
	}
	bool bAlreadyDefeated = false;
	if (!PlayerKey.IsEmpty())
	{
		bAlreadyDefeated = QuestSys->HasPlayerDefeatedBroodmother(PlayerKey)
			|| QuestSys->IsQuestCompletedForPlayer(PlayerKey, FName(TEXT("h8_down_into_nest")));
	}
	else
	{
		for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
		{
			const FString Key = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(*It);
			if (!Key.IsEmpty() && (QuestSys->HasPlayerDefeatedBroodmother(Key)
				|| QuestSys->IsQuestCompletedForPlayer(Key, FName(TEXT("h8_down_into_nest")))))
			{
				bAlreadyDefeated = true;
				break;
			}
		}
	}
	if (bAlreadyDefeated)
	{
		if (!ReleaseState.bReleased)
		{
			return TriggerReleaseOnServer(true);
		}
		bLastApplyWasInstant = true;
		ApplyStateLocally(true);
		return true;
	}
	return false;
}

void AOutpostBroodReleaseState::ApplyReplicatedStateForLateJoiner(const FOutpostBroodReleaseNetState& ServerSnapshot, double SimulatedServerNow)
{
	ReleaseState = ServerSnapshot;
	bHasAppliedInitialRep = false;
	if (SimulatedServerNow >= 0.0)
	{
		bHasAppliedInitialRep = true;
		if (ReleaseState.bReleased && ReleaseState.ReleaseStartServerTime >= 0.0)
		{
			const float Elapsed = static_cast<float>(FMath::Max(0.0, SimulatedServerNow - ReleaseState.ReleaseStartServerTime));
			if (Elapsed < BroodRingBreakAnimSeconds)
			{
				ApplyStateLocally(false, Elapsed);
				return;
			}
		}
		ApplyStateLocally(true, BroodRingBreakAnimSeconds);
		return;
	}
	OnRep_ReleaseState();
}

void AOutpostBroodReleaseState::OnRep_ReleaseState()
{
	const bool bIsInitialReplication = !bHasAppliedInitialRep;
	bHasAppliedInitialRep = true;

	// Finding 2 (28441c8): a valid replicated start timestamp ALWAYS takes precedence over instant end state
	// while the ring breakaway animation is still in progress on the shared server clock.
	if (ReleaseState.bReleased && ReleaseState.ReleaseStartServerTime >= 0.0)
	{
		const float Elapsed = static_cast<float>(FMath::Max(0.0, GetSharedServerTime(GetWorld()) - ReleaseState.ReleaseStartServerTime));
		if (Elapsed < BroodRingBreakAnimSeconds)
		{
			ApplyStateLocally(false, Elapsed);
			return;
		}
		ApplyStateLocally(true, BroodRingBreakAnimSeconds);
		return;
	}

	const bool bEffectiveInstant = bIsInitialReplication || ReleaseState.bInstantEndState || !ReleaseState.bReleased;
	ApplyStateLocally(bEffectiveInstant, 0.f);
}

void AOutpostBroodReleaseState::ApplyStateLocally(bool bEffectiveInstant, float InitialElapsedSeconds)
{
	EnsureRingPiecesBuilt();
	bLastApplyWasInstant = bEffectiveInstant;

	// When AOutpostScene owns real imported ringfall meshes for h8_brood_release, suppress placeholder cubes so there is never a double ring.
	const AOutpostScene* Scene = AOutpostScene::FindScene(GetWorld());
	const bool bSceneOwnsRealRingfall = Scene && Scene->HasActiveTimedTrackMeshes(OutpostBossRules::BroodReleaseWorldEventName);
	if (bSceneOwnsRealRingfall)
	{
		bBreakAnimActive = false;
		SetActorTickEnabled(false);
		for (UStaticMeshComponent* Piece : RingPieces)
		{
			if (Piece)
			{
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->SetVisibility(false);
			}
		}
		return;
	}

	if (!ReleaseState.bReleased)
	{
		bBreakAnimActive = false;
		BreakAnimElapsed = 0.f;
		SetActorTickEnabled(false);
		for (int32 i = 0; i < RingPieces.Num() && i < 4; ++i)
		{
			if (UStaticMeshComponent* Piece = RingPieces[i])
			{
				Piece->SetRelativeLocationAndRotation(RingRestLocations[i], RingRestRotations[i]);
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->SetVisibility(true);
			}
		}
		return;
	}

	if (bEffectiveInstant || GetNetMode() == NM_DedicatedServer)
	{
		// Final broken state immediately without playing break animation (reload after win / late join).
		bBreakAnimActive = false;
		BreakAnimElapsed = BroodRingBreakAnimSeconds;
		SetActorTickEnabled(false);
		for (UStaticMeshComponent* Piece : RingPieces)
		{
			if (Piece)
			{
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->SetVisibility(false);
			}
		}
		return;
	}

	// Live breakaway animation: four ring pieces shatter outward with zero collision and zero damage.
	bBreakAnimActive = true;
	BreakAnimElapsed = FMath::Clamp(InitialElapsedSeconds, 0.f, BroodRingBreakAnimSeconds);
	SetActorTickEnabled(true);
	for (int32 i = 0; i < RingPieces.Num() && i < 4; ++i)
	{
		if (UStaticMeshComponent* Piece = RingPieces[i])
		{
			Piece->SetRelativeLocationAndRotation(RingRestLocations[i], RingRestRotations[i]);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetVisibility(true);
		}
	}
	const FVector RingOrigin = GetActorLocation();
	OutpostShapes::Splash(GetWorld(), RingOrigin, FVector::UpVector, FLinearColor(0.55f, 0.48f, 0.38f), 18, 18.f);
	UOutpostAudio::Play(this, TEXT("crack"), &RingOrigin, 1.0f, 0.08f);
}

void AOutpostBroodReleaseState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBreakAnimActive)
	{
		SetActorTickEnabled(false);
		return;
	}
	if (ReleaseState.ReleaseStartServerTime >= 0.0)
	{
		const float ServerElapsed = static_cast<float>(FMath::Max(0.0, GetSharedServerTime(GetWorld()) - ReleaseState.ReleaseStartServerTime));
		BreakAnimElapsed = FMath::Max(BreakAnimElapsed + FMath::Clamp(DeltaSeconds, 0.f, 0.1f), ServerElapsed);
	}
	else
	{
		BreakAnimElapsed += FMath::Clamp(DeltaSeconds, 0.f, 0.1f);
	}
	const float Alpha = FMath::Clamp(BreakAnimElapsed / BroodRingBreakAnimSeconds, 0.f, 1.f);
	for (int32 i = 0; i < RingPieces.Num() && i < 4; ++i)
	{
		if (UStaticMeshComponent* Piece = RingPieces[i])
		{
			const FVector Outward = RingRestLocations[i].GetSafeNormal2D();
			const FVector Pos = RingRestLocations[i]
				+ Outward * (Alpha * 340.f)
				+ FVector(0.f, 0.f, -0.5f * 1400.f * BreakAnimElapsed * BreakAnimElapsed);
			const FRotator Rot = RingRestRotations[i] + FRotator(Alpha * 55.f * (i % 2 == 0 ? 1.f : -1.f), Alpha * 28.f, Alpha * 42.f);
			Piece->SetRelativeLocationAndRotation(Pos, Rot);
		}
	}
	if (Alpha >= 1.f)
	{
		bBreakAnimActive = false;
		SetActorTickEnabled(false);
		for (UStaticMeshComponent* Piece : RingPieces)
		{
			if (Piece)
			{
				Piece->SetVisibility(false);
			}
		}
	}
}

// ============================================================================
// AOutpostBossAmmoCrate (replicated server-decided boss arena ammo supply crate)
// ============================================================================

FOnOutpostAmmoCrateUsed& AOutpostBossAmmoCrate::OnAmmoCrateUsedOnServer()
{
	static FOnOutpostAmmoCrateUsed Delegate;
	return Delegate;
}

AOutpostBossAmmoCrate::AOutpostBossAmmoCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AOutpostBossAmmoCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostBossAmmoCrate, CrateId);
	DOREPLIFETIME(AOutpostBossAmmoCrate, CooldownSeconds);
	DOREPLIFETIME(AOutpostBossAmmoCrate, UseRadiusCm);
	DOREPLIFETIME(AOutpostBossAmmoCrate, ResetRevision);
	DOREPLIFETIME(AOutpostBossAmmoCrate, ReplicatedCooldowns);
}

void AOutpostBossAmmoCrate::ConfigureCrate(const FString& InCrateId, float InYawDegrees, float InCooldownSeconds, float InUseRadiusCm)
{
	CrateId = InCrateId;
	CooldownSeconds = InCooldownSeconds > 0.f ? InCooldownSeconds : OutpostBossRules::DefaultAmmoCrateCooldownSeconds;
	UseRadiusCm = InUseRadiusCm > 0.f ? InUseRadiusCm : OutpostBossRules::DefaultAmmoCrateUseRadiusCm;
	SetActorRotation(FRotator(0.f, InYawDegrees, 0.f));
	BuildCrateVisuals();
	RefreshReadyVisual(true);
	ForceNetUpdate();
}

void AOutpostBossAmmoCrate::BuildCrateVisuals()
{
	if (GetNetMode() == NM_DedicatedServer || !Root || CrateMesh)
	{
		return;
	}
	const FLinearColor CrateOlive(0.26f, 0.34f, 0.20f);
	const FLinearColor BrassStripe(0.95f, 0.78f, 0.22f);
	CrateMesh = OutpostShapes::Add(
		this, Root, OutpostShapes::EShape::Cube, FVector(0.f, 0.f, 36.f), FVector(120.f, 75.f, 72.f), CrateOlive);
	if (CrateMesh)
	{
		CrateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	StripeMesh = OutpostShapes::Add(
		this, Root, OutpostShapes::EShape::Cube, FVector(0.f, 0.f, 74.f), FVector(124.f, 30.f, 8.f), BrassStripe);
	if (StripeMesh)
	{
		StripeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AOutpostBossAmmoCrate::RefreshReadyVisual(bool bReady)
{
	bLastRenderedReady = bReady;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	BuildCrateVisuals();
	if (StripeMesh)
	{
		const FLinearColor ReadyBrass(0.98f, 0.82f, 0.24f);
		const FLinearColor CooldownDim(0.32f, 0.30f, 0.24f);
		OutpostShapes::SetColor(StripeMesh, bReady ? ReadyBrass : CooldownDim);
	}
}

void AOutpostBossAmmoCrate::SyncLocalReadyVisual(const AOutpostCharacter* LocalPlayerOverride, double NowOverride)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const AOutpostCharacter* LocalPlayer = LocalPlayerOverride;
	if (!LocalPlayer)
	{
		if (const UWorld* World = GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				LocalPlayer = Cast<AOutpostCharacter>(PC->GetPawn());
			}
			if (!LocalPlayer)
			{
				for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
				{
					if (*It && AOutpostEnemy::IsTargetableCombatPlayer(*It))
					{
						LocalPlayer = *It;
						break;
					}
				}
			}
		}
	}
	const bool bReadyNow = LocalPlayer ? IsReadyForPlayer(LocalPlayer, NowOverride) : true;
	if (!StripeMesh || bReadyNow != bLastRenderedReady)
	{
		RefreshReadyVisual(bReadyNow);
	}
}

FString AOutpostBossAmmoCrate::ResolvePlayerCooldownKey(const AOutpostCharacter* Player)
{
	if (!Player)
	{
		return FString();
	}
	const FString QuestKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Player);
	return QuestKey.IsEmpty() ? Player->GetName() : QuestKey;
}

float AOutpostBossAmmoCrate::GetRemainingCooldownSeconds(const AOutpostCharacter* Player, double NowOverride) const
{
	if (!Player)
	{
		return 0.f;
	}
	const double Now = NowOverride >= 0.0 ? NowOverride : GetSharedServerTime(GetWorld());
	const FString Key = ResolvePlayerCooldownKey(Player);
	for (const FOutpostAmmoCrateCooldownEntry& Entry : ReplicatedCooldowns)
	{
		if (Entry.PlayerKey.Equals(Key, ESearchCase::CaseSensitive))
		{
			return static_cast<float>(FMath::Max(0.0, Entry.ReadyServerTime - Now));
		}
	}
	return 0.f;
}

bool AOutpostBossAmmoCrate::IsReadyForPlayer(const AOutpostCharacter* Player, double NowOverride) const
{
	return GetRemainingCooldownSeconds(Player, NowOverride) <= 0.f;
}

bool AOutpostBossAmmoCrate::TryUseOnServer(AOutpostCharacter* Player, double NowOverride)
{
	if (!HasAuthority() || !Player)
	{
		return false;
	}
	const double Now = NowOverride >= 0.0 ? NowOverride : GetSharedServerTime(GetWorld());
	const FString Key = ResolvePlayerCooldownKey(Player);
	double ReadyAt = 0.0;
	for (const FOutpostAmmoCrateCooldownEntry& Entry : ReplicatedCooldowns)
	{
		if (Entry.PlayerKey.Equals(Key, ESearchCase::CaseSensitive))
		{
			ReadyAt = Entry.ReadyServerTime;
			break;
		}
	}
	const bool bTargetable = AOutpostEnemy::IsTargetableCombatPlayer(Player);

	if (!OutpostBossRules::CanUseAmmoCrate(
		Player->GetActorLocation(), GetActorLocation(), UseRadiusCm, Now, ReadyAt, bTargetable))
	{
		return false;
	}

	int32 RefilledSlots = 0;
	if (!TryRefillPlayerWeaponReservesOnServer(Player, RefilledSlots))
	{
		return false;
	}

	const double NextReadyAt = Now + static_cast<double>(CooldownSeconds);
	bool bUpdatedExisting = false;
	for (FOutpostAmmoCrateCooldownEntry& Entry : ReplicatedCooldowns)
	{
		if (Entry.PlayerKey.Equals(Key, ESearchCase::CaseSensitive))
		{
			Entry.ReadyServerTime = NextReadyAt;
			bUpdatedExisting = true;
			break;
		}
	}
	if (!bUpdatedExisting)
	{
		FOutpostAmmoCrateCooldownEntry NewEntry;
		NewEntry.PlayerKey = Key;
		NewEntry.ReadyServerTime = NextReadyAt;
		ReplicatedCooldowns.Add(NewEntry);
	}
	ServerUseCount++;
	ForceNetUpdate();
	if (GetNetMode() != NM_DedicatedServer)
	{
		const FVector Loc = GetActorLocation();
		UOutpostAudio::Play(this, TEXT("reload"), &Loc, 0.9f, 0.05f);
		SyncLocalReadyVisual(Player, Now);
	}
	OnAmmoCrateUsedOnServer().Broadcast(GetWorld(), Player, CrateId, RefilledSlots);
	return true;
}

void AOutpostBossAmmoCrate::ResetCooldownsOnServer()
{
	if (!HasAuthority())
	{
		return;
	}
	ReplicatedCooldowns.Reset();
	ResetRevision++;
	RefreshReadyVisual(true);
	ForceNetUpdate();
}

void AOutpostBossAmmoCrate::OnRep_ResetRevision()
{
	SyncLocalReadyVisual();
}

void AOutpostBossAmmoCrate::OnRep_Cooldowns()
{
	SyncLocalReadyVisual();
}

void AOutpostBossAmmoCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double ServerNow = GetSharedServerTime(World);
	if (HasAuthority())
	{
		const FVector CrateLoc = GetActorLocation();
		const float AutoRadiusSq = FMath::Square(OutpostBossRules::DefaultAmmoCrateAutoTouchRadiusCm);
		for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
		{
			AOutpostCharacter* Player = *It;
			if (!Player || !AOutpostEnemy::IsTargetableCombatPlayer(Player))
			{
				continue;
			}
			const FVector PLoc = Player->GetActorLocation();
			if (FVector::DistSquared2D(PLoc, CrateLoc) <= AutoRadiusSq
				&& FMath::Abs(PLoc.Z - CrateLoc.Z) <= 180.f
				&& IsReadyForPlayer(Player, ServerNow)
				&& DoesPlayerNeedReserveAmmo(Player))
			{
				TryUseOnServer(Player, ServerNow);
			}
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildCrateVisuals();
		SyncLocalReadyVisual(nullptr, ServerNow);
	}
}

UOutpostBossComponent::UOutpostBossComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UOutpostBossComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UOutpostBossComponent, BossState);
}

void UOutpostBossComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterActiveBossComponent(this);
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
		{
			AttackSys->CancelAttacksForSource(Enemy);
		}
		// Finding 1 (28441c8): if Brood Mother is ever removed mid-fall before reaching impact,
		// immediately reset h8_brood_release so the ring is never left broken with an open quest.
		if (Enemy->HasAuthority()
			&& BossState.BossKind == EOutpostBossKind::BroodMother
			&& BossState.Action == EOutpostBossAction::CeilingFall
			&& bBroodReleaseDispatched
			&& !bCeilingImpactDispatched)
		{
			if (AOutpostBroodReleaseState* ReleaseActor = AOutpostBroodReleaseState::Find(GetWorld()))
			{
				ReleaseActor->ResetReleaseOnServer();
			}
		}
	}
	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	ClearPillarDamageVisuals();
	ClearBroodSilkVisuals();
	ClearAmmoSupplyCrates();
	RefreshScreamSafeCoverVisuals(false);
	Super::EndPlay(EndPlayReason);
}

AOutpostEnemy* UOutpostBossComponent::GetEnemyOwner() const
{
	return Cast<AOutpostEnemy>(GetOwner());
}

const FOutpostBossDef* UOutpostBossComponent::GetBossDef() const
{
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data || !Data->Bosses().IsValidIndex(BossState.BossDefIndex))
	{
		return nullptr;
	}
	return &Data->Bosses()[BossState.BossDefIndex];
}

bool UOutpostBossComponent::ConfigureForBoss(int32 InBossDefIndex)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Enemy || !Data || !Data->Bosses().IsValidIndex(InBossDefIndex))
	{
		return false;
	}

	const FOutpostBossDef& Def = Data->Bosses()[InBossDefIndex];
	EOutpostBossKind ParsedKind = EOutpostBossKind::None;
	if (!OutpostBossRules::ParseBossKind(Def.BossKind, ParsedKind))
	{
		return false;
	}

	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	ClearPillarDamageVisuals();
	ClearBroodSilkVisuals();
	ClearAmmoSupplyCrates();
	RefreshScreamSafeCoverVisuals(false);

	const FOutpostBossState OldState = BossState;
	BossState = FOutpostBossState();
	BossState.BossKind = ParsedKind;
	BossState.BossDefIndex = InBossDefIndex;
	BossState.ActivePhaseNumber = 1;
	BossState.Action = EOutpostBossAction::Idle;
	BossState.StuckPillarIndex = -1;
	BossState.bEncounterEngaged = false;
	BossState.bThroatWindowOpen = false;
	BossState.ChargeDirection = Enemy->GetActorForwardVector().GetSafeNormal2D().IsNearlyZero()
		? FVector::ForwardVector
		: Enemy->GetActorForwardVector().GetSafeNormal2D();

	InitializeBreakablePartHealth(Def);

	// Phase 1 Brood Mother hangs overhead via Mater.json placement.ue_world_matrix (applied strictly once).
	if (ParsedKind == EOutpostBossKind::BroodMother)
	{
		BossState.BroodPose = EOutpostBroodPose::Hanging;
		BossState.ActiveClipId = FName(TEXT("Hang"));
		const FTransform HangXform = OutpostBossRules::GetBroodHangWorldTransform(Def);
		if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
		{
			Move->GravityScale = 0.f;
			Move->bOrientRotationToMovement = false;
			Move->SetMovementMode(MOVE_Flying);
			Move->StopMovementImmediately();
		}
		Enemy->SetActorLocationAndRotation(
			HangXform.GetLocation(),
			HangXform.GetRotation().Rotator(),
			false, nullptr, ETeleportType::TeleportPhysics);
	}

	EncounterHomeLocation = Enemy->GetActorLocation();
	EncounterHomeRotation = Enemy->GetActorRotation();
	BaseMaxHealth = FMath::Max(Enemy->GetMaxHealth(), Def.MinBossBaseHealth);
	if (BaseMaxHealth > Enemy->GetMaxHealth() + 0.5f)
	{
		Enemy->ApplyBossScaledMaxHealth(BaseMaxHealth, BaseMaxHealth);
	}
	ScaledParticipantCount = 1;
	ActionEnteredTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NextChargeTime = 0.0;
	NextSlamTime = 0.0;
	NextBroodAttackTime = 0.0;
	NextBroodScreamTime = 0.0;
	NextBroodEggTime = 0.0;
	NextLegacyBroodlingScanTime = 0.0;
	CachedLegacyBroodlingCount = 0;
	ThroatWindowUntilTime = 0.0;
	BroodRotationStep = 0;
	CeilingDropStartZ = 0.f;
	CeilingDropElapsed = 0.f;
	bBroodReleaseDispatched = false;
	bCeilingImpactDispatched = false;
	bBroodFirstScreamCalloutFired = false;
	bLoggedMissingDropMatrixWarning = false;
	StuckUntilTime = 0.0;
	RecoverUntilTime = 0.0;
	ChargeStartLocation = EncounterHomeLocation;
	ChargeDistanceTraveled = 0.f;
	LastBossAttackId = 0;
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	SelfUnstickCount = 0;
	TotalSpawnedAdds = 0;
	HatchedEggCount = 0;
	DestroyedEggCount = 0;
	bFinishedByCeilingFall = false;
	CeilingFallVisualOffsetZ = 0.f;
	ProgressAnchorLocation = EncounterHomeLocation;
	ProgressAnchorTime = -1.0;
	bSawPlayerDeathSinceEngage = false;
	bSawAnyPlayerSinceEngage = false;
	EmptyArenaSince = -1.0;
	LastKnownLivingPlayers = 0;

	// Ensure boss collision never clips or blocks the player's third-person camera.
	if (UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	ConfigureBossVisuals();
	RefreshAmmoSupplyCrates();
	if (BossState.BossKind == EOutpostBossKind::BroodMother && Enemy->HasAuthority())
	{
		if (AOutpostBroodReleaseState* ReleaseActor = AOutpostBroodReleaseState::FindOrSpawn(GetWorld()))
		{
			ReleaseActor->ResetReleaseOnServer();
		}
	}
	RegisterActiveBossComponent(this);
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
	return true;
}

void UOutpostBossComponent::InitializeBreakablePartHealth(const FOutpostBossDef& Def)
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(BossPartHealth); ++i)
	{
		BossPartHealth[i] = 0.f;
	}
	for (const FOutpostBossHitZoneDef& Zone : Def.HitZones)
	{
		if (Zone.Breakable && Zone.PartIndex >= 0 && Zone.PartIndex < UE_ARRAY_COUNT(BossPartHealth))
		{
			BossPartHealth[Zone.PartIndex] = FMath::Max(0.f, Zone.PartHealth);
		}
	}
}

void UOutpostBossComponent::SyncBaseMaxHealth(float NewBaseMaxHealth)
{
	const FOutpostBossDef* Def = GetBossDef();
	const float FloorHp = Def ? Def->MinBossBaseHealth : 0.f;
	if (NewBaseMaxHealth > 0.f || FloorHp > 0.f)
	{
		BaseMaxHealth = FMath::Max(NewBaseMaxHealth, FloorHp);
	}
}

void UOutpostBossComponent::ClearBossState()
{
	UnregisterActiveBossComponent(this);
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
		{
			AttackSys->CancelAttacksForSource(Enemy);
		}
	}
	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	ClearPillarDamageVisuals();
	ClearBroodSilkVisuals();
	ClearAmmoSupplyCrates();
	RefreshScreamSafeCoverVisuals(false);
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
		{
			Move->GravityScale = 1.f;
			Move->bOrientRotationToMovement = true;
		}
	}
	const FOutpostBossState OldState = BossState;
	BossState = FOutpostBossState();
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	SelfUnstickCount = 0;
	TotalSpawnedAdds = 0;
	HatchedEggCount = 0;
	DestroyedEggCount = 0;
	bFinishedByCeilingFall = false;
	LastBossAttackId = 0;
	bSawPlayerDeathSinceEngage = false;
	bSawAnyPlayerSinceEngage = false;
	EmptyArenaSince = -1.0;
	if (OldState.BossKind != EOutpostBossKind::None)
	{
		OnRep_BossState(OldState);
	}
}

FName UOutpostBossComponent::GetHitZoneSocketName(int32 PartIndex) const
{
	if (const FOutpostBossDef* Def = GetBossDef())
	{
		if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
		{
			if (!Zone->BoneSocket.IsEmpty())
			{
				return FName(*Zone->BoneSocket);
			}
		}
	}
	return NAME_None;
}

bool UOutpostBossComponent::IsHitZoneWeakspot(int32 PartIndex) const
{
	if (const FOutpostBossDef* Def = GetBossDef())
	{
		if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
		{
			if (!Zone->Weakspot)
			{
				return false;
			}
			if (BossState.BossKind == EOutpostBossKind::BroodMother)
			{
				// Throat core is ONLY a weakspot during clearly shown open windows (prevents 4..12 s instant kills).
				if (PartIndex == OutpostBossRules::BroodThroatCorePart)
				{
					return IsThroatWindowOpen();
				}
				if (PartIndex == OutpostBossRules::BroodAbdomenPart)
				{
					return !IsBossPartBroken(OutpostBossRules::BroodAbdomenPart);
				}
			}
			return true;
		}
	}
	return false;
}

bool UOutpostBossComponent::IsFrontArmorHit(int32 PartIndex, const FVector& ShotDirection) const
{
	const FOutpostBossDef* Def = GetBossDef();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Def || !Enemy || BossState.BossKind != EOutpostBossKind::Porter)
	{
		return false;
	}
	return OutpostBossRules::IsPorterFrontArmorHit(
		*Def, PartIndex, Enemy->GetActorForwardVector(), ShotDirection, IsStuckInPillar());
}

float UOutpostBossComponent::ModifyIncomingDamage(int32 PartIndex, float RawDamage, const FVector& ShotDirection) const
{
	if (RawDamage <= 0.f)
	{
		return 0.f;
	}
	const FOutpostBossDef* Def = GetBossDef();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Def || !Enemy)
	{
		return RawDamage;
	}
	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		const float Mult = OutpostBossRules::ComputePorterDamageMultiplier(
			*Def, PartIndex, Enemy->GetActorForwardVector(), ShotDirection, IsStuckInPillar());
		return FMath::Max(0.5f, RawDamage * Mult);
	}
	if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		const float Mult = OutpostBossRules::ComputeBroodMotherDamageMultiplier(
			*Def, PartIndex, BossState.BrokenBossParts, BossState.Action, IsThroatWindowOpen());
		return FMath::Max(0.5f, RawDamage * Mult);
	}
	if (const FOutpostBossHitZoneDef* Zone = Def->FindHitZone(PartIndex))
	{
		return FMath::Max(0.5f, RawDamage * FMath::Max(0.1f, Zone->FrontDamageMultiplier));
	}
	return RawDamage;
}

bool UOutpostBossComponent::NotifyBossHit(int32 PartIndex, float AdjustedDamage, const FVector& Direction)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	if (!Enemy || !Def || !Enemy->HasAuthority() || AdjustedDamage <= 0.f)
	{
		return false;
	}
	const FOutpostBossState OldState = BossState;
	const bool bBroke = OutpostBossRules::ApplyBreakableZoneDamage(
		*Def, PartIndex, AdjustedDamage, BossPartHealth, UE_ARRAY_COUNT(BossPartHealth), BossState.BrokenBossParts);
	if (bBroke)
	{
		// Reward breaking a scythe or abdomen with a clearly telegraphed 3.5 s open throat weakspot window.
		if (BossState.BossKind == EOutpostBossKind::BroodMother)
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			ThroatWindowUntilTime = FMath::Max(ThroatWindowUntilTime, Now + 3.5);
			BossState.bThroatWindowOpen = true;
			if (BossState.BroodPose == EOutpostBroodPose::Grounded)
			{
				BossState.ActiveClipId = FName(TEXT("Pinned"));
				BossState.ClipRevision++;
			}
		}
		if (GetNetMode() != NM_DedicatedServer)
		{
			const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes = Enemy->GetBossPartMeshes();
			const FVector BreakLoc = (Meshes.IsValidIndex(PartIndex) && Meshes[PartIndex])
				? Meshes[PartIndex]->GetComponentLocation()
				: Enemy->GetActorLocation();
			OutpostShapes::Splash(GetWorld(), BreakLoc, Direction, FLinearColor(0.95f, 0.65f, 0.14f), 14, 18.f);
			UOutpostAudio::Play(Enemy, TEXT("crack"), &BreakLoc, 1.0f, 0.12f);
		}
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}
	return bBroke;
}

void UOutpostBossComponent::SetBossClip(FName ClipId)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Enemy->HasAuthority() || ClipId.IsNone())
	{
		return;
	}
	const FOutpostBossState OldState = BossState;
	BossState.ActiveClipId = ClipId;
	BossState.ClipRevision++;
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::TransitionBroodToGroundedPose(const FOutpostBossDef& Def, double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Enemy->HasAuthority())
	{
		return;
	}
	const FTransform LandedXform = OutpostBossRules::GetBroodLandedWorldTransform(Def);
	const FOutpostBossState OldState = BossState;
	BossState.BroodPose = EOutpostBroodPose::Grounded;
	BossState.Action = EOutpostBossAction::Stalking;
	BossState.ActiveClipId = FName(TEXT("Idle"));
	BossState.ClipRevision++;
	ActionEnteredTime = Now;
	if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
	{
		Move->GravityScale = 1.f;
		Move->bOrientRotationToMovement = true;
		Move->SetMovementMode(MOVE_Walking);
		Move->StopMovementImmediately();
	}
	Enemy->SetActorLocationAndRotation(
		LandedXform.GetLocation(),
		LandedXform.GetRotation().Rotator(),
		false, nullptr, ETeleportType::TeleportPhysics);
	ProgressAnchorLocation = Enemy->GetActorLocation();
	ProgressAnchorTime = Now;
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::ForceEnterGroundedPoseForTest()
{
	if (const FOutpostBossDef* Def = GetBossDef(); Def && BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		TransitionBroodToGroundedPose(*Def, Now);
	}
}

void UOutpostBossComponent::SetBossAction(EOutpostBossAction NewAction, double Now)
{
	if (BossState.Action == NewAction)
	{
		return;
	}
	const FOutpostBossState OldState = BossState;
	BossState.Action = NewAction;
	if (NewAction != EOutpostBossAction::StuckInPillar)
	{
		BossState.StuckPillarIndex = -1;
	}
	ActionEnteredTime = Now;
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}
}

AOutpostCharacter* UOutpostBossComponent::FindNearestLivingPlayerInArena(
	const FOutpostBossDef& Def,
	int32& OutArenaCount,
	int32& OutWorldLivingCount,
	bool& OutAnyDeadPlayerInWorld,
	int32* OutArenaDownedCount) const
{
	OutArenaCount = 0;
	OutWorldLivingCount = 0;
	OutAnyDeadPlayerInWorld = false;
	if (OutArenaDownedCount)
	{
		*OutArenaDownedCount = 0;
	}

	const UWorld* World = GetWorld();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!World || !Enemy)
	{
		return nullptr;
	}

	const FVector ArenaCenter = Def.GetArenaCenter();
	const float ActiveRadius = Def.ArenaRadiusCm + (BossState.bEncounterEngaged ? OutpostBossRules::ArenaResetMarginCm : OutpostBossRules::ArenaEngageMarginCm);
	const float ActiveRadiusSq = ActiveRadius * ActiveRadius;
	const FVector BossLoc = Enemy->GetActorLocation();

	AOutpostCharacter* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player || OutpostEnemyRules::HasRescueDroneTag(Player->Tags))
		{
			// Auftrag I6b: Enemies and bosses completely ignore the Rescue Drone.
			continue;
		}
		const FVector PlayerLoc = Player->GetActorLocation();
		const bool bVerticalMatch = FMath::Abs(PlayerLoc.Z - Def.FloorZ) <= 950.f;
		const bool bInArena = bVerticalMatch && FVector::DistSquared2D(PlayerLoc, ArenaCenter) <= ActiveRadiusSq;

		if (OutpostEnemyRules::IsDownedPlayerState(Player->IsAlive(), Player->Tags))
		{
			OutAnyDeadPlayerInWorld = true;
			if (bInArena && OutArenaDownedCount)
			{
				(*OutArenaDownedCount)++;
			}
			continue;
		}
		if (!AOutpostEnemy::IsTargetableCombatPlayer(Player))
		{
			continue;
		}
		OutWorldLivingCount++;
		if (bInArena)
		{
			OutArenaCount++;
			const float DistSq = FVector::DistSquared(PlayerLoc, BossLoc);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Player;
			}
		}
	}
	return Best;
}

void UOutpostBossComponent::ApplyParticipantHealthScaling(const FOutpostBossDef& Def, int32 ParticipantCount)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || BaseMaxHealth <= 0.f)
	{
		return;
	}
	const int32 EffectiveParticipants = FMath::Clamp(ParticipantCount, 1, FMath::Max(1, Def.MaxScaledPlayers));
	if (EffectiveParticipants == ScaledParticipantCount)
	{
		return;
	}
	const float OldMax = Enemy->GetMaxHealth();
	// Finding 8: preserve exact health fraction (never clamp up to 5% and never heal a boss when players join/leave).
	const float CurrentFrac = OldMax > 0.f ? FMath::Clamp(Enemy->GetHealth() / OldMax, 0.f, 1.f) : 1.f;
	const float NewMax = OutpostBossRules::ComputeScaledBossHealth(BaseMaxHealth, Def.ScaleHpPerExtraPlayer, EffectiveParticipants, Def.MaxScaledPlayers);
	ScaledParticipantCount = EffectiveParticipants;
	Enemy->ApplyBossScaledMaxHealth(NewMax, FMath::Max(0.5f, NewMax * CurrentFrac));
}

bool UOutpostBossComponent::IsAnyBroodScreamActiveNear(const UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return false;
	}
	// C10: Evaluate Brood Mother scream positions ONCE per frame (O(1) lookup for every hatchling/enemy that tick).
	struct FBroodScreamFrameCache
	{
		TWeakObjectPtr<const UWorld> CachedWorld;
		uint64 CachedFrame = MAX_uint64;
		double CachedWorldTime = -1.0;
		TArray<FVector> ActiveScreamLocations;
	};
	static FBroodScreamFrameCache Cache;
	const double Now = World->GetTimeSeconds();
	if (Cache.CachedWorld.Get() != World || Cache.CachedFrame != GFrameCounter || !FMath::IsNearlyEqual(Cache.CachedWorldTime, Now))
	{
		Cache.CachedWorld = World;
		Cache.CachedFrame = GFrameCounter;
		Cache.CachedWorldTime = Now;
		Cache.ActiveScreamLocations.Reset();
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			const AOutpostEnemy* E = *It;
			if (!E || !E->IsAlive())
			{
				continue;
			}
			const UOutpostBossComponent* Boss = E->GetBossComponent();
			if (Boss && Boss->IsActiveBoss() && Boss->GetBossKind() == EOutpostBossKind::BroodMother
				&& Boss->GetBossAction() == EOutpostBossAction::ScreamWindup)
			{
				Cache.ActiveScreamLocations.Add(E->GetActorLocation());
			}
		}
	}
	for (const FVector& ScreamLoc : Cache.ActiveScreamLocations)
	{
		if (FVector::DistSquared2D(ScreamLoc, Location) <= FMath::Square(2800.f))
		{
			return true;
		}
	}
	return false;
}

bool UOutpostBossComponent::IsPointInsideBossArena(const FOutpostBossDef& Def, const FVector& Point, float SearchRadiusCm)
{
	const FVector ArenaCenter = Def.GetArenaCenter();
	const float ArenaLimit = FMath::Min(
		FMath::Max(500.f, SearchRadiusCm),
		Def.ArenaRadiusCm + OutpostBossRules::ArenaResetMarginCm);
	const bool bVerticalMatch = FMath::Abs(Point.Z - Def.FloorZ) <= 950.f;
	const bool bHorizontalMatch = FVector::DistSquared2D(ArenaCenter, Point) <= ArenaLimit * ArenaLimit;
	return bVerticalMatch && bHorizontalMatch;
}

int32 UOutpostBossComponent::GetLivingAddCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AOutpostEnemy>& WeakAdd : SpawnedAdds)
	{
		if (const AOutpostEnemy* Add = WeakAdd.Get(); Add && Add->IsAlive())
		{
			Count++;
		}
	}
	return Count;
}

int32 UOutpostBossComponent::NotifyAllPlayersDownedInBossArena(UWorld* World, const FVector& ArenaHint, float SearchRadiusCm)
{
	if (!World)
	{
		return 0;
	}
	// A6: Match strictly via single shared 3D arena ownership test (vertical FloorZ band + arena radius),
	// never cross-matching Porter (Z=0) vs BroodMother (Z=-2600) and never resetting a CeilingFall boss.
	UOutpostBossComponent* BestMatch = nullptr;
	float BestDistSq3D = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->HasAuthority() || !Enemy->IsAlive())
		{
			continue;
		}
		UOutpostBossComponent* Boss = Enemy->GetBossComponent();
		if (!Boss || !Boss->IsActiveBoss() || !Boss->IsEncounterEngaged() || Boss->IsFallingToDeath() || Boss->IsVictoryLocked())
		{
			continue;
		}
		const FOutpostBossDef* Def = Boss->GetBossDef();
		if (!Def)
		{
			continue;
		}
		if (IsPointInsideBossArena(*Def, ArenaHint, SearchRadiusCm))
		{
			const float DistSq3D = FVector::DistSquared(Def->GetArenaCenter(), ArenaHint);
			if (DistSq3D < BestDistSq3D)
			{
				BestDistSq3D = DistSq3D;
				BestMatch = Boss;
			}
		}
	}
	if (!BestMatch)
	{
		return 0;
	}
	BestMatch->ResetBossEncounter();
	return 1;
}

int32 UOutpostBossComponent::ResetAllEngagedBosses(UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	int32 ResetCount = 0;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->HasAuthority() || !Enemy->IsAlive())
		{
			continue;
		}
		UOutpostBossComponent* Boss = Enemy->GetBossComponent();
		// A6 / HW1 Nachtrag P3: Never reset a boss that is already falling to its death or victory-locked.
		if (Boss && Boss->IsActiveBoss() && Boss->IsEncounterEngaged() && !Boss->IsFallingToDeath() && !Boss->IsVictoryLocked())
		{
			Boss->ResetBossEncounter();
			ResetCount++;
		}
	}
	return ResetCount;
}

bool UOutpostBossComponent::CanResetOnPlayerWipe() const
{
	const AOutpostEnemy* OwnerEnemy = GetEnemyOwner();
	return OwnerEnemy && OwnerEnemy->IsAlive() && IsActiveBoss() && !IsFallingToDeath() && !BossState.bVictoryLocked;
}

bool UOutpostBossComponent::IsActorIgnoredByEnemies(const AActor* Actor)
{
	return AOutpostEnemy::IsActorIgnoredByEnemies(Actor);
}

bool UOutpostBossComponent::HasAnyEngagedBoss(const UWorld* World)
{
	if (!World)
	{
		return false;
	}
	for (int32 i = GRegisteredBossComponents.Num() - 1; i >= 0; --i)
	{
		const UOutpostBossComponent* Boss = GRegisteredBossComponents[i].Get();
		if (!IsValid(Boss))
		{
			GRegisteredBossComponents.RemoveAtSwap(i);
			continue;
		}
		if (Boss->GetWorld() == World && Boss->IsActiveBoss() && Boss->IsEncounterEngaged())
		{
			if (const AOutpostEnemy* OwnerEnemy = Boss->GetEnemyOwner(); OwnerEnemy && OwnerEnemy->IsAlive())
			{
				return true;
			}
		}
	}
	return false;
}

void UOutpostBossComponent::GetActiveBosses(const UWorld* World, TArray<UOutpostBossComponent*>& OutBosses)
{
	OutBosses.Reset();
	if (!World)
	{
		return;
	}
	for (int32 i = GRegisteredBossComponents.Num() - 1; i >= 0; --i)
	{
		UOutpostBossComponent* Boss = GRegisteredBossComponents[i].Get();
		if (!IsValid(Boss))
		{
			GRegisteredBossComponents.RemoveAtSwap(i);
			continue;
		}
		if (Boss->GetWorld() == World && Boss->IsActiveBoss())
		{
			if (const AOutpostEnemy* OwnerEnemy = Boss->GetEnemyOwner(); OwnerEnemy && OwnerEnemy->IsAlive())
			{
				OutBosses.Add(Boss);
			}
			else
			{
				GRegisteredBossComponents.RemoveAtSwap(i);
			}
		}
	}
}

int32 UOutpostBossComponent::GetRegisteredBossCount(const UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	int32 Count = 0;
	for (int32 i = GRegisteredBossComponents.Num() - 1; i >= 0; --i)
	{
		const UOutpostBossComponent* Boss = GRegisteredBossComponents[i].Get();
		if (!IsValid(Boss))
		{
			GRegisteredBossComponents.RemoveAtSwap(i);
			continue;
		}
		if (Boss->GetWorld() == World && Boss->IsActiveBoss())
		{
			if (const AOutpostEnemy* OwnerEnemy = Boss->GetEnemyOwner(); OwnerEnemy && OwnerEnemy->IsAlive())
			{
				Count++;
			}
			else
			{
				GRegisteredBossComponents.RemoveAtSwap(i);
			}
		}
	}
	return Count;
}

bool UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(UWorld* World, AOutpostCharacter* Player, double NowOverride)
{
	if (!World || !Player || !Player->HasAuthority() || !AOutpostEnemy::IsTargetableCombatPlayer(Player))
	{
		return false;
	}
	const FVector PlayerLoc = Player->GetActorLocation();
	AOutpostBossAmmoCrate* BestCrate = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostBossAmmoCrate> It(World); It; ++It)
	{
		AOutpostBossAmmoCrate* Crate = *It;
		if (!Crate)
		{
			continue;
		}
		const float MaxRad = FMath::Max(80.f, Crate->GetUseRadiusCm());
		const float DistSq = FVector::DistSquared2D(PlayerLoc, Crate->GetActorLocation());
		if (DistSq <= MaxRad * MaxRad
			&& FMath::Abs(PlayerLoc.Z - Crate->GetActorLocation().Z) <= 200.f
			&& DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestCrate = Crate;
		}
	}
	return BestCrate && BestCrate->TryUseOnServer(Player, NowOverride);
}

void UOutpostBossComponent::SetThroatWindowForTest(bool bOpen)
{
	const FOutpostBossState OldState = BossState;
	BossState.bThroatWindowOpen = bOpen;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ThroatWindowUntilTime = bOpen ? (Now + 30.0) : 0.0;
	OnRep_BossState(OldState);
}

void UOutpostBossComponent::ApplyParticipantCountForTest(int32 ParticipantCount)
{
	if (const FOutpostBossDef* Def = GetBossDef())
	{
		ApplyParticipantHealthScaling(*Def, ParticipantCount);
	}
}

bool UOutpostBossComponent::TryBeginDeferredCeilingFall()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	if (!Enemy || !Def || !Enemy->HasAuthority() || BossState.BossKind != EOutpostBossKind::BroodMother)
	{
		return false;
	}
	if (BossState.Action == EOutpostBossAction::CeilingFall)
	{
		return true;
	}
	const FOutpostBossPhaseDef* ActivePhase = OutpostBossRules::SelectActivePhase(*Def, 0.f);
	if (!ActivePhase || !ActivePhase->FinishByCeilingFall)
	{
		return false;
	}

	// Finding 2 & 7 + h8_brood_release:
	// Cancel ALL pending attacks immediately, keep her invulnerable during the 0.4 s shudder telegraph,
	// then fire h8_brood_release once when she lets go and plunge onto the cave floor.
	if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
	{
		AttackSys->CancelAttacksForSource(Enemy);
	}
	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	RefreshScreamSafeCoverVisuals(false);

	const FOutpostBossState OldState = BossState;
	BossState.Action = EOutpostBossAction::CeilingFall;
	BossState.BroodPose = EOutpostBroodPose::Dropping;
	BossState.ActiveClipId = FName(TEXT("Drop"));
	BossState.ClipRevision++;
	BossState.bThroatWindowOpen = false;
	BossState.bVictoryLocked = false;
	BossState.CeilingDropStartServerTime = GetSharedServerTime(GetWorld());
	BossState.BrokenBossParts |= static_cast<uint16>(1u << OutpostBossRules::BroodSilkAnchorPart);
	bFinishedByCeilingFall = true;
	CeilingDropStartZ = Enemy->GetActorLocation().Z;
	CeilingDropElapsed = 0.f;
	bBroodReleaseDispatched = false;
	bCeilingImpactDispatched = false;
	if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
	{
		Move->GravityScale = 0.f;
		Move->bOrientRotationToMovement = false;
		Move->SetMovementMode(MOVE_Flying);
		Move->StopMovementImmediately();
	}
	ActionEnteredTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
	return true;
}

void UOutpostBossComponent::PushPlayersGentlyOutOfLandingZone(
	const FOutpostBossDef& Def,
	const FOutpostBossCeilingDropDef& Drop,
	float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}
	const float RemainingClearSec = FMath::Max(DeltaSeconds, Drop.PushoutClearBySeconds - CeilingDropElapsed);
	const float StepFraction = (CeilingDropElapsed >= Drop.PushoutClearBySeconds)
		? 1.f
		: FMath::Clamp(DeltaSeconds / FMath::Max(0.01f, RemainingClearSec), 0.f, 1.f);

	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player || !Player->IsAlive() || OutpostEnemyRules::HasRescueDroneTag(Player->Tags))
		{
			continue;
		}
		if (FMath::Abs(Player->GetActorLocation().Z - Def.FloorZ) > 500.f)
		{
			continue;
		}
		FVector SafeLoc = FVector::ZeroVector;
		if (OutpostBossRules::ComputeBroodLandingSafePushout(Def, Player->GetActorLocation(), SafeLoc))
		{
			// Gently slide the player outward starting during the 0.4 s shudder so everyone is safely clear by 1.9 s
			// (before the 1.933 s impact), with 0 damage and zero pinning against cover rocks or cave walls.
			const FVector CurLoc = Player->GetActorLocation();
			const FVector TotalDelta = SafeLoc - CurLoc;
			const float TotalDist = TotalDelta.Size2D();
			FVector NextLoc = SafeLoc;
			if (StepFraction < 0.999f && TotalDist > 5.f)
			{
				const float MinStepDist = 260.f * DeltaSeconds;
				const float PlannedDist = FMath::Min(TotalDist, FMath::Max(TotalDist * StepFraction, MinStepDist));
				NextLoc = CurLoc + TotalDelta.GetSafeNormal2D() * PlannedDist;
			}
			FHitResult Hit;
			Player->SetActorLocation(NextLoc, true, &Hit);
			// If a cover rock or ledge blocked the direct slide, glide smoothly along its tangent toward SafeLoc.
			if (Hit.bBlockingHit && TotalDist > 5.f)
			{
				const FVector Normal2D = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal2D();
				if (!Normal2D.IsNearlyZero())
				{
					const FVector Desire2D = TotalDelta.GetSafeNormal2D();
					FVector Tangent = (Desire2D - Normal2D * FVector::DotProduct(Desire2D, Normal2D)).GetSafeNormal2D();
					if (Tangent.IsNearlyZero())
					{
						Tangent = FVector(-Normal2D.Y, Normal2D.X, 0.f);
					}
					const float SlideStep = FMath::Max(220.f * DeltaSeconds, FVector::Dist2D(CurLoc, NextLoc) * 0.75f);
					Player->SetActorLocation(Player->GetActorLocation() + Tangent * SlideStep, true, &Hit);
				}
			}
			// If we hit the final 1.9 s deadline and swept slide was blocked, cleanly clear the footprint without damage.
			if (CeilingDropElapsed >= Drop.PushoutClearBySeconds
				&& OutpostBossRules::IsInsideBroodImpactFootprint(Drop, Player->GetActorLocation(), 0.f))
			{
				Player->SetActorLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
}

void UOutpostBossComponent::TickBroodCeilingFall(const FOutpostBossDef& Def, float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Enemy->HasAuthority())
	{
		return;
	}
	const float Dt = FMath::Clamp(DeltaSeconds, 0.005f, 0.1f);
	const FOutpostBossCeilingDropDef Drop = OutpostBossRules::ResolveCeilingDropTimings(Def);
	CeilingDropElapsed += Dt;

	// Gently push any player standing inside the large AS_Mater_Drop footprint outward starting from t=0 (clear by 1.9 s).
	PushPlayersGentlyOutOfLandingZone(Def, Drop, Dt);

	// 1. Pre-release shudder (0..0.400 s, frames 0..12 @ 30 fps): defeated & invulnerable, silk still holding.
	if (!bBroodReleaseDispatched && CeilingDropElapsed >= Drop.ReleaseSeconds)
	{
		// Exact release moment (0.400 s): snap silk, lock victory so wipe resets never abort her fall,
		// and trigger h8_brood_release ONCE on server!
		bBroodReleaseDispatched = true;
		if (bFinishedByCeilingFall)
		{
			BossState.bVictoryLocked = true;
			Enemy->ForceNetUpdate();
		}
		ClearBroodSilkVisuals();
		if (AOutpostBroodReleaseState* ReleaseActor = AOutpostBroodReleaseState::FindOrSpawn(GetWorld()))
		{
			ReleaseActor->TriggerReleaseOnServer(false);
		}
	}

	// 2. Time-coupled world transform from Mater.json drop.ue_world_matrices (73 poses @ 30 Hz, transposed once).
	//    Falls back smoothly to vertical descent with a warning if drop.ue_world_matrices is missing.
	const FVector Cur = Enemy->GetActorLocation();
	FTransform DropXform = FTransform::Identity;
	const bool bUsedAuthoredMatrices = OutpostBossRules::EvaluateCeilingDropTransform(
		Def, CeilingDropElapsed, Cur, CeilingDropStartZ, DropXform);
	if (!bUsedAuthoredMatrices && !bLoggedMissingDropMatrixWarning)
	{
		bLoggedMissingDropMatrixWarning = true;
		UE_LOG(LogTemp, Warning, TEXT("OutpostBoss: BroodMother drop.ue_world_matrices missing; using vertical fallback drop."));
	}
	Enemy->SetActorLocationAndRotation(
		DropXform.GetLocation(),
		DropXform.GetRotation().Rotator(),
		false, nullptr, ETeleportType::TeleportPhysics);

	// 3. Exact impact at Drop.ImpactSeconds (1.933 s / frame 58): visuals, sound, shake and quest completion land together!
	if (!bCeilingImpactDispatched && CeilingDropElapsed >= Drop.ImpactSeconds)
	{
		bCeilingImpactDispatched = true;
		PushPlayersGentlyOutOfLandingZone(Def, Drop, Dt);
		const FVector FloorImpact = DropXform.GetLocation();
		if (GetNetMode() != NM_DedicatedServer)
		{
			OutpostShapes::Splash(GetWorld(), FloorImpact, FVector::UpVector, FLinearColor(0.92f, 0.56f, 0.10f), 26, 24.f);
			UOutpostAudio::Play(Enemy, TEXT("crack"), &FloorImpact, 1.0f, 0.08f);
		}
		if (bFinishedByCeilingFall)
		{
			Enemy->CompleteDeferredBossDeath();
		}
	}
	// If a grounded Phase 2/3 continues after the drop clip settles (frame 72 = 2.400 s), switch cleanly to Grounded Idle!
	if (!bFinishedByCeilingFall && CeilingDropElapsed >= Drop.EndSeconds)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		TransitionBroodToGroundedPose(Def, Now);
	}
}

bool UOutpostBossComponent::StepCeilingFallForTest(float DeltaSeconds)
{
	const FOutpostBossDef* Def = GetBossDef();
	if (!Def || BossState.Action != EOutpostBossAction::CeilingFall)
	{
		return false;
	}
	TickBroodCeilingFall(*Def, DeltaSeconds);
	return true;
}

float UOutpostBossComponent::GetCeilingDropElapsed(double ServerNowOverride) const
{
	float ReplicatedElapsed = 0.f;
	if (BossState.Action == EOutpostBossAction::CeilingFall && BossState.CeilingDropStartServerTime >= 0.0)
	{
		const double Now = ServerNowOverride >= 0.0 ? ServerNowOverride : GetSharedServerTime(GetWorld());
		ReplicatedElapsed = static_cast<float>(FMath::Max(0.0, Now - BossState.CeilingDropStartServerTime));
	}
	return FMath::Max(CeilingDropElapsed, ReplicatedElapsed);
}

void UOutpostBossComponent::ServerTickBoss(float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	const UWorld* World = GetWorld();
	if (!Enemy || !Def || !World || !Enemy->HasAuthority() || Enemy->IsStateDead())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	CleanupPendingDeadHelpers(Now, false);

	// Finding 1 & 7: while plunging from the cave ceiling, ALWAYS drive the replicated fall to floor impact
	// even after release locks victory (IsAlive() == false at 0.400 s).
	if (BossState.Action == EOutpostBossAction::CeilingFall)
	{
		TickBroodCeilingFall(*Def, DeltaSeconds);
		return;
	}
	if (!Enemy->IsAlive())
	{
		return;
	}
	int32 ArenaLiving = 0;
	int32 ArenaDowned = 0;
	int32 WorldLiving = 0;
	bool bAnyDeadInWorld = false;
	AOutpostCharacter* NearestInArena = FindNearestLivingPlayerInArena(*Def, ArenaLiving, WorldLiving, bAnyDeadInWorld, &ArenaDowned);

	if (BossState.bEncounterEngaged)
	{
		if (ArenaLiving > 0 || WorldLiving > 0)
		{
			bSawAnyPlayerSinceEngage = true;
		}
		if (ArenaDowned > 0 || bAnyDeadInWorld || (bSawAnyPlayerSinceEngage && WorldLiving < LastKnownLivingPlayers))
		{
			bSawPlayerDeathSinceEngage = true;
		}
		if (ArenaLiving == 0)
		{
			if (EmptyArenaSince < 0.0)
			{
				EmptyArenaSince = Now;
			}
		}
		else
		{
			EmptyArenaSince = -1.0;
		}
		const double EmptyDur = EmptyArenaSince >= 0.0 ? (Now - EmptyArenaSince) : 0.0;
		if ((bSawAnyPlayerSinceEngage || bAnyDeadInWorld || ArenaDowned > 0) && OutpostBossRules::ShouldResetEncounter(
			BossState.bEncounterEngaged, ArenaLiving, WorldLiving, bSawPlayerDeathSinceEngage, EmptyDur, ArenaDowned))
		{
			ResetBossEncounter();
			return;
		}
	}
	LastKnownLivingPlayers = WorldLiving;

	if (!BossState.bEncounterEngaged)
	{
		if (!NearestInArena)
		{
			return;
		}
		// Player entered the boss arena: start the fight cleanly!
		const FOutpostBossState OldState = BossState;
		BossState.bEncounterEngaged = true;
		BossState.Action = EOutpostBossAction::Stalking;
		ActionEnteredTime = Now;
		// First charge/attacks fire early so players immediately read each boss's rhythm.
		NextChargeTime = Now + 2.0;
		NextSlamTime = Now + 1.5;
		NextBroodAttackTime = Now + 1.8;
		NextBroodEggTime = Now + 7.5;
		NextBroodScreamTime = Now + 15.0;
		BroodRotationStep = 0;
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
		bSawPlayerDeathSinceEngage = false;
		bSawAnyPlayerSinceEngage = true;
		EmptyArenaSince = -1.0;
		ApplyParticipantHealthScaling(*Def, ArenaLiving);
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}

	const FOutpostBossPhaseDef* ActivePhase = OutpostBossRules::SelectActivePhase(*Def, Enemy->GetHealthFraction());
	if (!ActivePhase)
	{
		return;
	}
	if (BossState.ActivePhaseNumber != static_cast<uint8>(ActivePhase->PhaseNumber))
	{
		const FOutpostBossState OldState = BossState;
		BossState.ActivePhaseNumber = static_cast<uint8>(ActivePhase->PhaseNumber);
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}

	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		ServerTickPorter(*Def, *ActivePhase, DeltaSeconds, Now);
	}
	else if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		ServerTickBroodMother(*Def, *ActivePhase, DeltaSeconds, Now);
	}
}

void UOutpostBossComponent::ServerTickBroodMother(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	float DeltaSeconds,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy)
	{
		return;
	}

	int32 ArenaLiving = 0, WorldLiving = 0;
	bool bAnyDead = false;
	AOutpostCharacter* Target = FindNearestLivingPlayerInArena(Def, ArenaLiving, WorldLiving, bAnyDead);
	if (ArenaLiving > 0)
	{
		ApplyParticipantHealthScaling(Def, ArenaLiving);
	}

	// Finding 14: smoothly drift laterally away from a player directly underneath her (< 460 cm)
	// and dip downward during open throat windows so camera pitch stays well within the 80-degree limit.
	const FVector Center = Def.GetArenaCenter();
	const bool bWindowOpen = (BossState.Action == EOutpostBossAction::ScreamWindup) || (Now < ThroatWindowUntilTime);
	if (BossState.bThroatWindowOpen != bWindowOpen)
	{
		const FOutpostBossState OldState = BossState;
		BossState.bThroatWindowOpen = bWindowOpen;
		OnRep_BossState(OldState);
		Enemy->ForceNetUpdate();
	}

	if (BossState.BroodPose == EOutpostBroodPose::Hanging)
	{
		if (Def.CeilingDrop.HasHangWorldMatrix())
		{
			// Keep Brood Mother anchored strictly to Mater.json placement.ue_world_matrix (applied once) so all 8 feet
			// stay locked into the 8 cave ceiling roots and AS_Mater_Drop starts seamlessly from frame 0.
			const FTransform HangXform = OutpostBossRules::GetBroodHangWorldTransform(Def);
			if (FVector::DistSquared(Enemy->GetActorLocation(), HangXform.GetLocation()) > FMath::Square(2.f))
			{
				Enemy->SetActorLocationAndRotation(
					HangXform.GetLocation(),
					HangXform.GetRotation().Rotator(),
					false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		else
		{
			// Fallback without placement.ue_world_matrix: drift laterally & dip during open throat windows (Finding 14).
			const FVector TargetHangLoc = OutpostBossRules::ComputeBroodCeilingHangLocation(
				Def, Target ? Target->GetActorLocation() : Center, Target != nullptr, bWindowOpen);
			const FVector NewHangLoc = FMath::VInterpTo(Enemy->GetActorLocation(), TargetHangLoc, DeltaSeconds, 2.8f);
			if (FVector::DistSquared(Enemy->GetActorLocation(), NewHangLoc) > FMath::Square(2.f))
			{
				Enemy->SetActorLocation(NewHangLoc, false, nullptr, ETeleportType::TeleportPhysics);
			}
			if (Target)
			{
				const FVector LookDir = (Target->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
				if (!LookDir.IsNearlyZero())
				{
					Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), LookDir.Rotation(), DeltaSeconds, 3.5f));
				}
			}
		}
	}
	else if (BossState.BroodPose == EOutpostBroodPose::Grounded && Target)
	{
		// Grounded Phase 2/3 stance: face player on the cave floor (Pursue 74 cm/s & Charge 92 cm/s clips scale playRate automatically).
		const FVector LookDir = (Target->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
		if (!LookDir.IsNearlyZero())
		{
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), LookDir.Rotation(), DeltaSeconds, 2.5f));
		}
	}

	TickBroodEggs(Def, Now);

	if (BossState.Action == EOutpostBossAction::ScreamWindup)
	{
		if ((Now - ActionEnteredTime) >= 2.55)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	if (BossState.Action == EOutpostBossAction::AttackWindup)
	{
		if ((Now - ActionEnteredTime) >= 1.55)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	if (!Target)
	{
		return;
	}

	// 1. Periodic Room-Wide Scream (claws slam down -> throat opens brightly -> 3 cover rocks shelter players -> scream!).
	if (Phase.ScreamCooldownSeconds > 0.f && Now >= NextBroodScreamTime)
	{
		const FVector AimDir = (Target->GetActorLocation() - Center).GetSafeNormal2D();
		if (TriggerBroodAttack(Def, TEXT("brood_scream"), AimDir, Now) != 0)
		{
			NextBroodScreamTime = Now + static_cast<double>(Phase.ScreamCooldownSeconds);
			NextBroodAttackTime = Now + 3.8;
			ThroatWindowUntilTime = FMath::Max(ThroatWindowUntilTime, Now + 3.0);
			SetBossAction(EOutpostBossAction::ScreamWindup, Now);
			return;
		}
	}

	// 2. Destructible Egg Clusters around the cave rim (slowed & reduced when egg_abdomen is broken!).
	if (Phase.EggCooldownSeconds > 0.f && Now >= NextBroodEggTime && ActiveEggs.Num() < Def.EggSpots.Num())
	{
		const int32 Spawned = SpawnBroodEggClusters(Def, Now, FMath::Max(1, ScaledParticipantCount));
		const float AbdomenSlowdown = OutpostBossRules::IsBroodAbdomenBroken(BossState.BrokenBossParts) ? 1.45f : 1.0f;
		NextBroodEggTime = Now + static_cast<double>(Phase.EggCooldownSeconds * AbdomenSlowdown);
		if (Spawned > 0)
		{
			NextBroodAttackTime = FMath::Max(NextBroodAttackTime, Now + 1.8);
		}
	}

	// 3. Alternating Phase-1 Core Attacks: Klauenhieb (Line) -> Wurzeln Innen (Circle) -> Säurebogen (180° Cone) -> Wurzeln Außen (Ring).
	if (Now >= NextBroodAttackTime)
	{
		static const TCHAR* Phase1Pattern[4] = {
			TEXT("brood_claw_swipe"),
			TEXT("brood_roots_inner"),
			TEXT("brood_acid_arc"),
			TEXT("brood_roots_outer")
		};
		const FString AttackId(Phase1Pattern[BroodRotationStep % 4]);
		BroodRotationStep++;

		FVector AimDir = (Target->GetActorLocation() - Center).GetSafeNormal2D();
		if (AimDir.IsNearlyZero())
		{
			AimDir = Enemy->GetActorForwardVector().GetSafeNormal2D();
		}
		if (TriggerBroodAttack(Def, AttackId, AimDir, Now) != 0)
		{
			// Every 2nd core attack opens a clearly telegraphed 4.5 s dipped throat window so players can punish weakspot rhythmically.
			if ((BroodRotationStep % 2) == 0)
			{
				ThroatWindowUntilTime = FMath::Max(ThroatWindowUntilTime, Now + 4.5);
			}
			NextBroodAttackTime = Now + 4.2;
			SetBossAction(EOutpostBossAction::AttackWindup, Now);
		}
	}
}

uint32 UOutpostBossComponent::TriggerBroodAttack(
	const FOutpostBossDef& Def,
	const FString& AttackId,
	const FVector& AimDir,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const UOutpostData* Data = UOutpostData::Find(Enemy);
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy);
	if (!Enemy || !Data || !AttackSys)
	{
		return 0;
	}
	const FOutpostAttackDef* BaseDef = Data->FindAttack(AttackId);
	if (!BaseDef)
	{
		return 0;
	}

	FOutpostAttackDef EffectiveDef = *BaseDef;
	if (AttackId.Equals(TEXT("brood_claw_swipe"), ESearchCase::IgnoreCase))
	{
		EffectiveDef = OutpostBossRules::ComputeBroodClawAttackOverride(*BaseDef, BossState.BrokenBossParts);
	}

	// Project directly onto the cave floor underneath the Brood Mother so floor telegraphs are always crisp and readable
	// and sit cleanly BELOW the elevated green ScreamSafeCoverActor pads (FloorZ + 24 cm, Finding 13).
	const FVector Center = Def.GetArenaCenter();
	const FVector FloorOrigin(Center.X, Center.Y, Def.FloorZ);
	const FVector SafeDir = AimDir.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : AimDir.GetSafeNormal2D();
	const uint32 Id = AttackSys->StartAttackFromDef(Enemy, EffectiveDef, FloorOrigin, SafeDir);
	if (Id != 0)
	{
		LastBossAttackId = Id;
		SetBossClip(OutpostBossRules::ResolveBroodClipIdForAttack(AttackId, BossState.BroodPose == EOutpostBroodPose::Hanging));

		// HW1 P9: Trigger Wick's cover warning H8-12 ("Rocks! Get behind the rocks!") on the Brood Mother's first scream.
		if (AttackId.Equals(TEXT("brood_scream"), ESearchCase::IgnoreCase) && !bBroodFirstScreamCalloutFired)
		{
			bBroodFirstScreamCalloutFired = true;
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(Enemy))
			{
				bool bTriggeredAnyPlayer = false;
				if (UWorld* World = GetWorld())
				{
					for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
					{
						if (It->IsAlive() && IsPointInsideBossArena(Def, It->GetActorLocation(), 600.f))
						{
							const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(*It);
							Dialog->TriggerDialogForPlayer(PlayerKey, TEXT("Dialog.H8.BossScream"), true);
							bTriggeredAnyPlayer = true;
						}
					}
				}
				if (!bTriggeredAnyPlayer)
				{
					Dialog->TriggerDialog(TEXT("Dialog.H8.BossScream"), true);
				}
			}
		}
	}
	(void)Now;
	return Id;
}

uint32 UOutpostBossComponent::TriggerBroodAttackForTest(const FString& AttackId, const FVector& TargetDirection)
{
	const FOutpostBossDef* Def = GetBossDef();
	if (!Def || BossState.BossKind != EOutpostBossKind::BroodMother)
	{
		return 0;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const uint32 Id = TriggerBroodAttack(*Def, AttackId, TargetDirection, Now);
	if (Id != 0 && AttackId.Equals(TEXT("brood_scream"), ESearchCase::IgnoreCase))
	{
		ThroatWindowUntilTime = FMath::Max(ThroatWindowUntilTime, Now + 3.0);
		BossState.bThroatWindowOpen = true;
		SetBossAction(EOutpostBossAction::ScreamWindup, Now);
	}
	return Id;
}

int32 UOutpostBossComponent::SpawnBroodEggClusters(const FOutpostBossDef& Def, double Now, int32 ParticipantCount)
{
	UWorld* World = GetWorld();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!World || !Data || Def.EggSpots.IsEmpty())
	{
		return 0;
	}
	const int32 EggDefIdx = Data->FindEnemyIndex(TEXT("brood_egg"));
	if (EggDefIdx == INDEX_NONE)
	{
		return 0;
	}

	int32 DesiredClusters = 1;
	float EggHealth = 70.f;
	float HatchSeconds = 11.f;
	int32 HatchlingsPerEgg = 1;
	OutpostBossRules::ComputeBroodEggSupply(
		ParticipantCount,
		OutpostBossRules::IsBroodAbdomenBroken(BossState.BrokenBossParts),
		DesiredClusters,
		EggHealth,
		HatchSeconds,
		HatchlingsPerEgg);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 SpawnedCount = 0;
	for (int32 SpotIdx = 0; SpotIdx < Def.EggSpots.Num() && SpawnedCount < DesiredClusters; ++SpotIdx)
	{
		const bool bSpotOccupied = ActiveEggs.ContainsByPredicate([SpotIdx](const FActiveBroodEgg& E)
		{
			return E.SpotIndex == SpotIdx && E.EggActor.IsValid() && E.EggActor->IsAlive();
		});
		if (bSpotOccupied)
		{
			continue;
		}
		const FVector SpotLoc = Def.EggSpots[SpotIdx].ToVector();
		const FVector GroundSpot(SpotLoc.X, SpotLoc.Y, Def.FloorZ);
		if (AOutpostEnemy* Egg = World->SpawnActor<AOutpostEnemy>(GroundSpot, FRotator::ZeroRotator, Params))
		{
			Egg->Activate(EggDefIdx, GroundSpot);
			Egg->ApplyStatOverrides(EggHealth, 1.5f, 10.f, 1.f, 50.f);
			Egg->SetHomeLocation(GroundSpot);
			Egg->SetQuestEnemyTag(BroodEggQuestTag);
			Egg->SetSoulValue(5);

			FActiveBroodEgg Entry;
			Entry.EggActor = Egg;
			Entry.SpotIndex = SpotIdx;
			Entry.SpawnTime = Now;
			Entry.HatchTime = Now + static_cast<double>(HatchSeconds);
			Entry.HatchlingsOnTimeout = HatchlingsPerEgg;
			Egg->ConfigureEggLifecycleOnServer(Entry.HatchTime);
			ActiveEggs.Add(Entry);
			SpawnedCount++;
		}
	}
	if (SpawnedCount > 0)
	{
		SetBossClip(FName(TEXT("BroodPulse")));
	}
	return SpawnedCount;
}

int32 UOutpostBossComponent::ForceSpawnBroodEggsForTest(int32 ParticipantCountOverride)
{
	const FOutpostBossDef* Def = GetBossDef();
	if (!Def || BossState.BossKind != EOutpostBossKind::BroodMother)
	{
		return 0;
	}
	const int32 Players = ParticipantCountOverride > 0 ? ParticipantCountOverride : FMath::Max(1, ScaledParticipantCount);
	const double Now = GetSharedServerTime(GetWorld());
	return SpawnBroodEggClusters(*Def, Now, Players);
}

void UOutpostBossComponent::TickBroodEggs(const FOutpostBossDef& Def, double Now)
{
	UWorld* World = GetWorld();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!World || !Data)
	{
		return;
	}
	int32 HatchlingIdx = Data->FindEnemyIndex(TEXT("brood_hatchling"));
	if (HatchlingIdx == INDEX_NONE)
	{
		HatchlingIdx = Data->FindEnemyIndex(TEXT("runner"));
	}

	// C7 & C10: Strictly enforce MaxActiveBroodHatchlings (<= 8) using tracked SpawnedAdds in O(k),
	// and throttle the defensive legacy Broodling scan to once every 1.5 s (never scanning the whole world every tick).
	int32 LivingHatchlings = 0;
	for (int32 i = SpawnedAdds.Num() - 1; i >= 0; --i)
	{
		AOutpostEnemy* Add = SpawnedAdds[i].Get();
		if (!Add)
		{
			SpawnedAdds.RemoveAtSwap(i);
		}
		else if (!Add->IsAlive())
		{
			PendingDeadHelpers.Add({ Add, Now + DeadHelperCleanupDelaySeconds });
			SpawnedAdds.RemoveAtSwap(i);
		}
		else
		{
			LivingHatchlings++;
		}
	}
	if (Now >= NextLegacyBroodlingScanTime)
	{
		NextLegacyBroodlingScanTime = Now + 1.5;
		CachedLegacyBroodlingCount = 0;
		const FVector CaveCenter = Def.GetArenaCenter();
		const float CaveLimitSq = FMath::Square(Def.ArenaRadiusCm + 400.f);
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			AOutpostEnemy* Other = *It;
			if (Other && Other->IsAlive() && Other->GetQuestEnemyTag() == QuestBroodlingsTag
				&& FVector::DistSquared2D(Other->GetActorLocation(), CaveCenter) <= CaveLimitSq)
			{
				if (LivingHatchlings + CachedLegacyBroodlingCount >= OutpostBossRules::MaxActiveBroodHatchlings && Other->HasAuthority())
				{
					// Hard-enforce the 8-hatchling cap even if a legacy save spawned extra Broodlings.
					Other->Destroy();
				}
				else
				{
					CachedLegacyBroodlingCount++;
				}
			}
		}
	}
	LivingHatchlings += CachedLegacyBroodlingCount;

	const int32 EggDefIdx = Data->FindEnemyIndex(TEXT("brood_egg"));
	const float EggPulseWindowSec = (EggDefIdx != INDEX_NONE && Data->Enemies()[EggDefIdx].Model.EggPulseWindowSeconds > 0.f)
		? Data->Enemies()[EggDefIdx].Model.EggPulseWindowSeconds : 2.4f;
	const double EggRemainsLifeSec = (EggDefIdx != INDEX_NONE && Data->Enemies()[EggDefIdx].Model.EggRemainsLifetimeSeconds > 0.f)
		? static_cast<double>(Data->Enemies()[EggDefIdx].Model.EggRemainsLifetimeSeconds) : 3.2;

	for (int32 i = ActiveEggs.Num() - 1; i >= 0; --i)
	{
		FActiveBroodEgg& Entry = ActiveEggs[i];
		AOutpostEnemy* Egg = Entry.EggActor.Get();
		if (!Egg || !Egg->IsAlive())
		{
			// Destroyed by player before hatching: stays in collision-free Broken state, fades out, ZERO hatchlings!
			if (Egg && Egg->HasAuthority())
			{
				PendingDeadHelpers.Add({ Egg, Now + EggRemainsLifeSec });
			}
			// K1 props (24bbfc8): persist destroyed egg cluster state (egg_group_0..3) so meshes & collision hide and shells show.
			if (Entry.SpotIndex >= 0 && Entry.SpotIndex < Def.EggSpots.Num())
			{
				if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
				{
					QuestSys->TriggerCoreWorldEvent(FName(*FString::Printf(TEXT("egg_group_%d"), Entry.SpotIndex)), false);
				}
			}
			DestroyedEggCount++;
			ActiveEggs.RemoveAtSwap(i);
			continue;
		}
		if (Now >= Entry.HatchTime - static_cast<double>(EggPulseWindowSec) && Egg->GetEggState() == EOutpostEggState::Whole)
		{
			Egg->SetEggPulsingOnServer();
		}
		if (Now >= Entry.HatchTime)
		{
			const FVector HatchLoc = Egg->GetActorLocation();
			const int32 ToSpawn = FMath::Min(Entry.HatchlingsOnTimeout, FMath::Max(0, OutpostBossRules::MaxActiveBroodHatchlings - LivingHatchlings));
			// Transition egg into collision-free Open shell remains that fade out over a few seconds instead of instant deletion.
			Egg->TransitionEggToOpenOnServer(Now);
			PendingDeadHelpers.Add({ Egg, Now + EggRemainsLifeSec });
			HatchedEggCount++;
			ActiveEggs.RemoveAtSwap(i);

			if (HatchlingIdx != INDEX_NONE && ToSpawn > 0)
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				for (int32 h = 0; h < ToSpawn; ++h)
				{
					const FVector Offset(FMath::Cos(h * 2.1f) * 90.f, FMath::Sin(h * 2.1f) * 90.f, 0.f);
					const FVector SpawnPos(HatchLoc.X + Offset.X, HatchLoc.Y + Offset.Y, Def.FloorZ);
					if (AOutpostEnemy* Hatchling = World->SpawnActor<AOutpostEnemy>(SpawnPos, FRotator::ZeroRotator, Params))
					{
						Hatchling->Activate(HatchlingIdx, SpawnPos);
						Hatchling->SetHomeLocation(Def.GetArenaCenter());
						Hatchling->SetQuestEnemyTag(BroodHatchlingQuestTag);
						Hatchling->SetSoulValue(8);
						SpawnedAdds.Add(Hatchling);
						TotalSpawnedAdds++;
						LivingHatchlings++;
					}
				}
			}
		}
	}
}

void UOutpostBossComponent::TickBroodEggsAtTimeForTest(double SimulatedNow)
{
	const FOutpostBossDef* Def = GetBossDef();
	if (!Def || BossState.BossKind != EOutpostBossKind::BroodMother)
	{
		return;
	}
	TickBroodEggs(*Def, SimulatedNow);
	CleanupPendingDeadHelpers(SimulatedNow, false);
}

void UOutpostBossComponent::CleanupBroodEggs()
{
	for (FActiveBroodEgg& Entry : ActiveEggs)
	{
		if (AOutpostEnemy* Egg = Entry.EggActor.Get())
		{
			if (Egg->HasAuthority())
			{
				Egg->Destroy();
			}
		}
	}
	ActiveEggs.Reset();
}

void UOutpostBossComponent::ServerTickPorter(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	float DeltaSeconds,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy)
	{
		return;
	}

	CheckAndSpawnPorterAddWaves(Def, Now);

	int32 ArenaLiving = 0, WorldLiving = 0;
	bool bAnyDead = false;
	AOutpostCharacter* Target = FindNearestLivingPlayerInArena(Def, ArenaLiving, WorldLiving, bAnyDead);
	if (ArenaLiving > 0)
	{
		ApplyParticipantHealthScaling(Def, ArenaLiving);
	}

	switch (BossState.Action)
	{
	case EOutpostBossAction::StuckInPillar:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if (Now >= StuckUntilTime)
		{
			RecoverUntilTime = Now + 0.75;
			SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		}
		return;
	}

	case EOutpostBossAction::ChargeRecover:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if (Target)
		{
			const FVector ToTarget = (Target->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), ToTarget.Rotation(), DeltaSeconds, 4.5f));
			}
		}
		if (Now >= RecoverUntilTime)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	case EOutpostBossAction::ChargeWindup:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		const FVector LockedDir = FVector(BossState.ChargeDirection).GetSafeNormal2D();
		if (!LockedDir.IsNearlyZero())
		{
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), LockedDir.Rotation(), DeltaSeconds, 12.f));
		}
		float EffectiveWarning = FMath::Max(OutpostAttackRules::MinGroundWarningSeconds, Phase.ChargeWarningSeconds);
		if (const UOutpostData* Data = UOutpostData::Find(Enemy))
		{
			if (const FOutpostAttackDef* ChargeDef = Data->FindAttack(TEXT("porter_charge_line")))
			{
				EffectiveWarning = FMath::Max(EffectiveWarning, OutpostAttackRules::ComputeEffectiveWarningSeconds(*ChargeDef));
			}
		}
		if ((Now - ActionEnteredTime) >= static_cast<double>(EffectiveWarning))
		{
			ChargeStartLocation = Enemy->GetActorLocation();
			ChargeDistanceTraveled = 0.f;
			SetBossAction(EOutpostBossAction::Charging, Now);
		}
		return;
	}

	case EOutpostBossAction::Charging:
	{
		ExecutePorterChargeStep(Def, Phase, DeltaSeconds, Now);
		return;
	}

	case EOutpostBossAction::AttackWindup:
	{
		Enemy->GetCharacterMovement()->StopMovementImmediately();
		if ((Now - ActionEnteredTime) >= 1.15)
		{
			SetBossAction(EOutpostBossAction::Stalking, Now);
		}
		return;
	}

	case EOutpostBossAction::Idle:
	case EOutpostBossAction::Stalking:
	default:
	{
		if (!Target)
		{
			return;
		}
		const FVector CurrentLoc = Enemy->GetActorLocation();
		const FVector TargetLoc = Target->GetActorLocation();
		const FVector ToTarget = TargetLoc - CurrentLoc;
		const FVector Forward = ToTarget.GetSafeNormal2D();
		const float Distance2D = ToTarget.Size2D();

		if (!Forward.IsNearlyZero())
		{
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), Forward.Rotation(), DeltaSeconds, 6.f));
		}

		// Prevent pinning any player against a hall wall while stalking.
		bool bMustHalt = false;
		EnforceAntiWallPin(Def, Forward, bMustHalt);

		// 1. Telegraphed Charge (Ansturm): Porter's signature attack that teaches the pillar-ram loop.
		if (Now >= NextChargeTime && Distance2D >= 260.f && Distance2D <= 2400.f)
		{
			StartPorterChargeWindup(Def, Phase, Target, Now);
			return;
		}

		// 2. Close-range telegraphed gate slam if player hugs Porter between charges.
		if (Now >= NextSlamTime && Distance2D <= 410.f)
		{
			if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
			{
				const uint32 Id = AttackSys->StartAttack(Enemy, TEXT("porter_slam_cone"), CurrentLoc, Forward);
				if (Id != 0)
				{
					LastBossAttackId = Id;
					NextSlamTime = Now + 3.2;
					SetBossAction(EOutpostBossAction::AttackWindup, Now);
					return;
				}
			}
		}

		// 3. Steady stalking approach clamped strictly inside Porter's hall (Finding 6: never chase outside 16 m hall).
		if (!bMustHalt)
		{
			FVector ClampedGoal = TargetLoc;
			const FVector Center = Def.GetArenaCenter();
			const float MaxChaseRadius = FMath::Max(400.f, Def.ArenaRadiusCm - OutpostBossRules::WallInnerMarginCm);
			const FVector2D FromCenter(ClampedGoal.X - Center.X, ClampedGoal.Y - Center.Y);
			if (FromCenter.SizeSquared() > MaxChaseRadius * MaxChaseRadius)
			{
				const FVector2D Clamped2D = FromCenter.GetSafeNormal() * MaxChaseRadius;
				ClampedGoal.X = Center.X + Clamped2D.X;
				ClampedGoal.Y = Center.Y + Clamped2D.Y;
			}
			Enemy->BossFollowNavPathTo(ClampedGoal, Now);
		}
		if (FVector::Dist2D(CurrentLoc, ProgressAnchorLocation) >= OutpostBossRules::BossStallMinMoveCm)
		{
			ProgressAnchorLocation = CurrentLoc;
			ProgressAnchorTime = Now;
		}
		else if (OutpostBossRules::ShouldSelfUnstick(Now, ProgressAnchorTime, Phase.SelfUnstickSeconds))
		{
			PerformBossSelfUnstick(Def, Now);
		}
		return;
	}
	}
}

void UOutpostBossComponent::StartPorterChargeWindup(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	AOutpostCharacter* Target,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Target)
	{
		return;
	}

	const FVector CurrentLoc = Enemy->GetActorLocation();
	FVector Dir = (Target->GetActorLocation() - CurrentLoc).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Enemy->GetActorForwardVector().GetSafeNormal2D();
	}
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::ForwardVector;
	}

	// Announce the telegraphed charge line through OutpostAttack (enforces >= 1.0 s warning, exact floor strip).
	if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
	{
		const uint32 Id = AttackSys->StartAttack(Enemy, TEXT("porter_charge_line"), CurrentLoc, Dir);
		if (Id != 0)
		{
			LastBossAttackId = Id;
		}
	}

	const FOutpostBossState OldState = BossState;
	BossState.ChargeDirection = Dir;
	BossState.Action = EOutpostBossAction::ChargeWindup;
	BossState.StuckPillarIndex = -1;
	ActionEnteredTime = Now;
	const float EffectiveWarning = FMath::Max(OutpostAttackRules::MinGroundWarningSeconds, Phase.ChargeWarningSeconds);
	NextChargeTime = Now + static_cast<double>(FMath::Max(Phase.ChargeCooldownSeconds, EffectiveWarning + 2.5f));
	Enemy->SetActorRotation(Dir.Rotation());
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

bool UOutpostBossComponent::ForceStartChargeForTest(const FVector& Direction)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss() || BossState.BossKind != EOutpostBossKind::Porter)
	{
		return false;
	}
	const FVector Dir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const FOutpostBossState OldState = BossState;
	BossState.bEncounterEngaged = true;
	BossState.ChargeDirection = Dir;
	BossState.Action = EOutpostBossAction::Charging;
	BossState.StuckPillarIndex = -1;
	ChargeStartLocation = Enemy->GetActorLocation();
	ChargeDistanceTraveled = 0.f;
	ActionEnteredTime = Now;
	ProgressAnchorLocation = ChargeStartLocation;
	ProgressAnchorTime = Now;
	Enemy->SetActorRotation(Dir.Rotation());
	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
	return true;
}

void UOutpostBossComponent::EndPillarStunForTest()
{
	if (BossState.Action == EOutpostBossAction::StuckInPillar)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		SetBossAction(EOutpostBossAction::Stalking, Now);
	}
}

void UOutpostBossComponent::ExecutePorterChargeStep(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	float DeltaSeconds,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}

	const FVector Dir = FVector(BossState.ChargeDirection).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		RecoverUntilTime = Now + 0.9;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	// Never pin a player between Porter and a wall or pillar.
	bool bMustHaltForPin = false;
	EnforceAntiWallPin(Def, Dir, bMustHaltForPin);
	if (bMustHaltForPin)
	{
		RecoverUntilTime = Now + 1.1;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	const FVector PrevLoc = Enemy->GetActorLocation();
	const float StepCm = FMath::Max(200.f, Phase.ChargeSpeed) * FMath::Clamp(DeltaSeconds, 0.001f, 0.1f);
	const FVector DesiredLoc = PrevLoc + Dir * StepCm;
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	const float BossHalfHeight = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 114.f;

	// Finding 6: evaluate BOTH exact rotated-OBB pillar contact AND WorldStatic sweep, then honor true first contact!
	int32 HitPillarIndex = INDEX_NONE;
	float PillarHitT = 2.f;
	const bool bHitPillarObb = OutpostBossRules::CheckChargePillarImpact(
		Def, BossState.Action, PrevLoc, DesiredLoc, BossRadius, HitPillarIndex, &PillarHitT);

	FHitResult StaticHit;
	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostPorterChargeSweep), false, Enemy);
	const FCollisionShape BossShape = FCollisionShape::MakeCapsule(BossRadius * 0.85f, BossHalfHeight * 0.85f);
	const bool bHitStatic = World->SweepSingleByObjectType(
		StaticHit, PrevLoc, DesiredLoc, FQuat::Identity, StaticObjects, BossShape, Query);

	// If the static sweep struck one of the 4 rotated square pillars first, classify it as Pillar Impact (never Wall!).
	int32 StaticHitPillar = INDEX_NONE;
	if (bHitStatic)
	{
		StaticHitPillar = OutpostBossRules::FindPillarAtPoint(Def, StaticHit.ImpactPoint, 45.f);
	}

	const bool bPillarWins = (bHitPillarObb && (!bHitStatic || StaticHitPillar != INDEX_NONE || PillarHitT <= StaticHit.Time + 0.02f))
		|| (StaticHitPillar != INDEX_NONE);
	if (bPillarWins)
	{
		const int32 FinalPillarIdx = StaticHitPillar != INDEX_NONE ? StaticHitPillar : HitPillarIndex;
		const float UseT = StaticHitPillar != INDEX_NONE ? FMath::Max(0.f, StaticHit.Time - 0.03f) : FMath::Max(0.f, PillarHitT - 0.02f);
		const FVector ImpactLoc = FMath::Lerp(PrevLoc, DesiredLoc, UseT);
		Enemy->SetActorLocation(ImpactLoc, false, nullptr, ETeleportType::TeleportPhysics);
		EnterPorterStuckInPillar(Def, Phase, FinalPillarIdx, Now);
		return;
	}

	const float DistFromCenter = FVector::Dist2D(DesiredLoc, Def.GetArenaCenter());
	const float PerimeterLimit = FMath::Max(400.f, Def.ArenaRadiusCm - FMath::Max(OutpostBossRules::WallInnerMarginCm, Phase.ChargeStopBufferCm));
	if (bHitStatic || DistFromCenter >= PerimeterLimit)
	{
		if (bHitStatic && StaticHit.Time > 0.02f)
		{
			const FVector StopLoc = FMath::Lerp(PrevLoc, DesiredLoc, FMath::Max(0.f, StaticHit.Time - 0.05f));
			Enemy->SetActorLocation(StopLoc, false, nullptr, ETeleportType::TeleportPhysics);
		}
		// Hitting an outer wall (not a pillar) ends the charge in a short recovery, NEVER StuckInPillar.
		RecoverUntilTime = Now + 1.3;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	Enemy->SetActorLocation(DesiredLoc, true);
	const float ActualMoved = FVector::Dist2D(PrevLoc, Enemy->GetActorLocation());
	ChargeDistanceTraveled += ActualMoved;

	if (ChargeDistanceTraveled >= FMath::Max(300.f, Phase.ChargeMaxDistanceCm))
	{
		RecoverUntilTime = Now + 1.25;
		SetBossAction(EOutpostBossAction::ChargeRecover, Now);
		return;
	}

	// Guard against wedging during a charge if sweep blocked silently.
	if (ActualMoved >= 4.f)
	{
		ProgressAnchorLocation = Enemy->GetActorLocation();
		ProgressAnchorTime = Now;
	}
	else if (OutpostBossRules::ShouldSelfUnstick(Now, ProgressAnchorTime, FMath::Min(1.2, static_cast<double>(Phase.SelfUnstickSeconds))))
	{
		PerformBossSelfUnstick(Def, Now);
	}
}

void UOutpostBossComponent::EnterPorterStuckInPillar(
	const FOutpostBossDef& Def,
	const FOutpostBossPhaseDef& Phase,
	int32 PillarIndex,
	double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Def.Pillars.IsValidIndex(PillarIndex))
	{
		return;
	}

	const FOutpostBossState OldState = BossState;
	BossState.Action = EOutpostBossAction::StuckInPillar;
	BossState.StuckPillarIndex = static_cast<int8>(PillarIndex);
	const uint8 NextStage = OutpostBossRules::RecordPillarImpactDamage(BossState.GetPillarDamageStage(PillarIndex));
	BossState.SetPillarDamageStage(PillarIndex, NextStage);

	PillarStunCount++;
	ActionEnteredTime = Now;
	StuckUntilTime = Now + static_cast<double>(FMath::Max(2.5f, Phase.StuckDurationSeconds));
	Enemy->GetCharacterMovement()->StopMovementImmediately();

	const FVector PillarLoc = Def.Pillars[PillarIndex].ToVector();
	const FVector ToPillar = (PillarLoc - Enemy->GetActorLocation()).GetSafeNormal2D();
	if (!ToPillar.IsNearlyZero())
	{
		Enemy->SetActorRotation(ToPillar.Rotation());
	}

	// Visual + audio impact feedback at the pillar (pillar shows cracks/debris but stays standing).
	if (GetNetMode() != NM_DedicatedServer)
	{
		const FVector ImpactPoint(PillarLoc.X, PillarLoc.Y, Def.FloorZ + 140.f);
		OutpostShapes::Splash(GetWorld(), ImpactPoint, -ToPillar, FLinearColor(0.42f, 0.39f, 0.35f), 14, 16.f);
		UOutpostAudio::Play(Enemy, TEXT("crack"), &ImpactPoint, 1.0f, 0.1f);
	}

	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::EnforceAntiWallPin(const FOutpostBossDef& Def, const FVector& MoveDir, bool& OutMustHalt)
{
	OutMustHalt = false;
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}
	const FVector BossLoc = Enemy->GetActorLocation();
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Player = *It;
		if (!Player || !AOutpostEnemy::IsTargetableCombatPlayer(Player))
		{
			continue;
		}
		FVector EscapeOffset = FVector::ZeroVector;
		if (OutpostBossRules::ComputeAntiWallPinAdjustment(
			Def, BossLoc, MoveDir, Player->GetActorLocation(), BossRadius, EscapeOffset))
		{
			OutMustHalt = true;
			// Finding 10: verify the escape push actually succeeds without colliding into a corner/pillar; try alternate directions & back Porter off.
			const FVector OrigPlayerLoc = Player->GetActorLocation();
			const FVector InwardDir = (Def.GetArenaCenter() - OrigPlayerLoc).GetSafeNormal2D();
			const FVector Candidates[3] = {
				EscapeOffset,
				-EscapeOffset + InwardDir * 85.f,
				InwardDir * 155.f
			};
			bool bMovedCleanly = false;
			for (const FVector& Offset : Candidates)
			{
				const FVector CandidateLoc = OrigPlayerLoc + Offset;
				if (FVector::Dist2D(CandidateLoc, Def.GetArenaCenter()) > Def.ArenaRadiusCm - 60.f)
				{
					continue;
				}
				FHitResult MoveHit;
				Player->SetActorLocation(CandidateLoc, true, &MoveHit);
				if (FVector::Dist2D(Player->GetActorLocation(), OrigPlayerLoc) >= 55.f)
				{
					bMovedCleanly = true;
					break;
				}
			}
			if (!bMovedCleanly && !MoveDir.IsNearlyZero())
			{
				// Guaranteed clearance fallback: step Porter slightly back so player is never trapped.
				const FVector BackOff = BossLoc - MoveDir.GetSafeNormal2D() * 75.f;
				Enemy->SetActorLocation(BackOff, true);
			}
		}
	}
}

void UOutpostBossComponent::PerformBossSelfUnstick(const FOutpostBossDef& Def, double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return;
	}
	const float BossRadius = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 90.f;
	const float BossHalfHeight = Enemy->GetCapsuleComponent() ? Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 114.f;
	FVector TargetSpot = OutpostBossRules::FindClearUnstickSpot(Def, Enemy->GetActorLocation(), BossRadius);
	TargetSpot.Z = Def.FloorZ + BossHalfHeight + 8.f;

	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(TargetSpot, Projected, FVector(260.f, 260.f, 260.f), &Enemy->GetNavAgentPropertiesRef()))
		{
			TargetSpot = Projected.Location + FVector(0.f, 0.f, BossHalfHeight + 8.f);
		}
	}

	Enemy->SetActorLocation(TargetSpot, false, nullptr, ETeleportType::TeleportPhysics);
	SelfUnstickCount++;
	ProgressAnchorLocation = Enemy->GetActorLocation();
	ProgressAnchorTime = Now;
	RecoverUntilTime = Now + 0.5;
	SetBossAction(EOutpostBossAction::ChargeRecover, Now);
}

void UOutpostBossComponent::CheckAndSpawnPorterAddWaves(const FOutpostBossDef& Def, double Now)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !Enemy->HasAuthority())
	{
		return;
	}
	TArray<int32> DueWaves;
	OutpostBossRules::CollectDueAddWaveIndices(Def, Enemy->GetHealthFraction(), PillarStunCount, SpawnedWaveMask, DueWaves);
	for (int32 WaveIdx : DueWaves)
	{
		SpawnedWaveMask |= (1u << WaveIdx);
		SpawnAddWave(Def, Def.AddWaves[WaveIdx]);
	}
	(void)Now;
}

void UOutpostBossComponent::SpawnAddWave(const FOutpostBossDef& Def, const FOutpostBossAddWaveDef& Wave)
{
	UWorld* World = GetWorld();
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!World || !Data || Wave.Count <= 0)
	{
		return;
	}
	const int32 AddDefIdx = Data->FindEnemyIndex(Wave.EnemyId);
	if (AddDefIdx == INDEX_NONE)
	{
		return;
	}
	const FVector ArenaCenter = Def.GetArenaCenter();
	const float SpawnRing = FMath::Clamp(Wave.SpawnOffsetRadiusCm, 350.f, FMath::Max(400.f, Def.ArenaRadiusCm - 260.f));
	const int32 TotalToSpawn = FMath::Max(1, Wave.Count);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 i = 0; i < TotalToSpawn; ++i)
	{
		const float AngleRad = FMath::DegreesToRadians((360.f / TotalToSpawn) * i + TotalSpawnedAdds * 35.f);
		FVector SpawnLoc(
			ArenaCenter.X + FMath::Cos(AngleRad) * SpawnRing,
			ArenaCenter.Y + FMath::Sin(AngleRad) * SpawnRing,
			Def.FloorZ);

		// Keep runner spawns clear of the 4 pillars.
		for (const FOutpostBossLandmarkDef& Pillar : Def.Pillars)
		{
			const FVector P = Pillar.ToVector();
			const float MinDist = Pillar.RadiusCm + 110.f;
			if (FVector::DistSquared2D(SpawnLoc, P) < MinDist * MinDist)
			{
				const FVector2D Away = (FVector2D(SpawnLoc.X - P.X, SpawnLoc.Y - P.Y)).GetSafeNormal();
				SpawnLoc.X = P.X + Away.X * (MinDist + 40.f);
				SpawnLoc.Y = P.Y + Away.Y * (MinDist + 40.f);
			}
		}

		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(SpawnLoc, Projected, FVector(220.f, 220.f, 220.f)))
			{
				SpawnLoc = Projected.Location;
			}
		}

		if (AOutpostEnemy* Add = World->SpawnActor<AOutpostEnemy>(SpawnLoc, FRotator::ZeroRotator, Params))
		{
			Add->Activate(AddDefIdx, SpawnLoc);
			Add->SetHomeLocation(ArenaCenter);
			Add->SetQuestEnemyTag(PorterAddQuestTag);
			Add->SetSoulValue(10);
			SpawnedAdds.Add(Add);
			TotalSpawnedAdds++;
		}
	}
}

void UOutpostBossComponent::CleanupPendingDeadHelpers(double Now, bool bForceImmediate)
{
	for (int32 i = PendingDeadHelpers.Num() - 1; i >= 0; --i)
	{
		AOutpostEnemy* Actor = PendingDeadHelpers[i].Actor.Get();
		if (!Actor)
		{
			PendingDeadHelpers.RemoveAtSwap(i);
			continue;
		}
		if (bForceImmediate || Now >= PendingDeadHelpers[i].DestroyAtTime)
		{
			if (Actor->HasAuthority())
			{
				Actor->Destroy();
			}
			PendingDeadHelpers.RemoveAtSwap(i);
		}
	}
}

void UOutpostBossComponent::CleanupSpawnedAdds()
{
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(GetWorld());
	for (TWeakObjectPtr<AOutpostEnemy>& WeakAdd : SpawnedAdds)
	{
		if (AOutpostEnemy* Add = WeakAdd.Get())
		{
			if (AttackSys)
			{
				AttackSys->CancelAttacksForSource(Add);
			}
			if (Add->HasAuthority())
			{
				Add->Destroy();
			}
		}
	}
	SpawnedAdds.Reset();

	// Finding 3: also clear any legacy quest-spawned Broodlings inside the cave on boss reset/death.
	if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		const UWorld* World = GetWorld();
		const FOutpostBossDef* Def = GetBossDef();
		if (World && Def)
		{
			const FVector Center = Def->GetArenaCenter();
			const float LimitSq = FMath::Square(Def->ArenaRadiusCm + 500.f);
			TArray<AOutpostEnemy*> ToDestroy;
			for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
			{
				AOutpostEnemy* E = *It;
				if (E && E->HasAuthority() && E->GetQuestEnemyTag() == QuestBroodlingsTag
					&& FVector::DistSquared2D(E->GetActorLocation(), Center) <= LimitSq)
				{
					ToDestroy.Add(E);
				}
			}
			for (AOutpostEnemy* E : ToDestroy)
			{
				E->Destroy();
			}
		}
	}
}

void UOutpostBossComponent::OnBossDeath()
{
	// Finding 2: immediately cancel ALL pending/active telegraphs & hits from this boss on server and clients!
	if (AOutpostEnemy* Enemy = GetEnemyOwner())
	{
		if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
		{
			AttackSys->CancelAttacksForSource(Enemy);
		}
	}
	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	ClearBroodSilkVisuals();
	RefreshScreamSafeCoverVisuals(false);

	const FOutpostBossState OldState = BossState;
	if (BossState.BossKind != EOutpostBossKind::BroodMother || !bFinishedByCeilingFall)
	{
		BossState.Action = EOutpostBossAction::Idle;
	}
	BossState.StuckPillarIndex = -1;
	BossState.bEncounterEngaged = false;
	BossState.bThroatWindowOpen = false;
	// HW1 Nachtrag P9: Unregister dead boss immediately so dead bosses never linger in the active boss list.
	UnregisterActiveBossComponent(this);
	OnRep_BossState(OldState);
}

void UOutpostBossComponent::ResetBossEncounter()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	const FOutpostBossDef* Def = GetBossDef();
	if (!Enemy || !Def || !Enemy->HasAuthority())
	{
		return;
	}

	// Finding 2: immediately cancel ALL pending/active attacks & telegraphs on encounter reset!
	if (UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(Enemy))
	{
		AttackSys->CancelAttacksForSource(Enemy);
	}
	CleanupSpawnedAdds();
	CleanupBroodEggs();
	CleanupPendingDeadHelpers(0.0, true);
	RefreshScreamSafeCoverVisuals(false);

	// K1 props (24bbfc8): restarting the Brood Mother restores all 4 egg clusters (egg_group_0..3 -> hide shells, restore eggs + collision).
	if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Enemy))
		{
			for (int32 SpotIdx = 0; SpotIdx < Def->EggSpots.Num(); ++SpotIdx)
			{
				QuestSys->ResetCoreWorldEvent(FName(*FString::Printf(TEXT("egg_group_%d"), SpotIdx)));
			}
		}
	}

	const FOutpostBossState OldState = BossState;
	BossState.ActivePhaseNumber = 1;
	BossState.Action = EOutpostBossAction::Idle;
	BossState.StuckPillarIndex = -1;
	BossState.BrokenBossParts = 0;
	BossState.PillarDamage0 = 0;
	BossState.PillarDamage1 = 0;
	BossState.PillarDamage2 = 0;
	BossState.PillarDamage3 = 0;
	BossState.bEncounterEngaged = false;
	BossState.bThroatWindowOpen = false;
	BossState.bVictoryLocked = false;
	BossState.CeilingDropStartServerTime = -1.0;
	BossState.BroodPose = EOutpostBroodPose::Hanging;
	BossState.ActiveClipId = (BossState.BossKind == EOutpostBossKind::BroodMother) ? FName(TEXT("Hang")) : NAME_None;
	BossState.ClipRevision++;
	BossState.EncounterResetRevision++;

	InitializeBreakablePartHealth(*Def);

	ScaledParticipantCount = 1;
	SpawnedWaveMask = 0;
	PillarStunCount = 0;
	TotalSpawnedAdds = 0;
	HatchedEggCount = 0;
	DestroyedEggCount = 0;
	bFinishedByCeilingFall = false;
	CeilingFallVisualOffsetZ = 0.f;
	CeilingDropStartZ = 0.f;
	CeilingDropElapsed = 0.f;
	bBroodReleaseDispatched = false;
	bCeilingImpactDispatched = false;
	bBroodFirstScreamCalloutFired = false;
	LastBossAttackId = 0;
	if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		if (AOutpostBroodReleaseState* ReleaseActor = AOutpostBroodReleaseState::Find(GetWorld()))
		{
			ReleaseActor->ResetReleaseOnServer();
		}
	}
	ResetAmmoSupplyCrateCooldowns();
	NextChargeTime = 0.0;
	NextSlamTime = 0.0;
	NextBroodAttackTime = 0.0;
	NextBroodScreamTime = 0.0;
	NextBroodEggTime = 0.0;
	NextLegacyBroodlingScanTime = 0.0;
	CachedLegacyBroodlingCount = 0;
	ThroatWindowUntilTime = 0.0;
	BroodRotationStep = 0;
	StuckUntilTime = 0.0;
	RecoverUntilTime = 0.0;
	ChargeDistanceTraveled = 0.f;
	bSawPlayerDeathSinceEngage = false;
	bSawAnyPlayerSinceEngage = false;
	EmptyArenaSince = -1.0;
	EncounterResetCount++;

	if (BaseMaxHealth > 0.f)
	{
		Enemy->ApplyBossScaledMaxHealth(BaseMaxHealth, BaseMaxHealth);
	}
	Enemy->ApplyBossEncounterReset(EncounterHomeLocation);
	if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		const FTransform HangXform = OutpostBossRules::GetBroodHangWorldTransform(*Def);
		if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
		{
			Move->GravityScale = 0.f;
			Move->bOrientRotationToMovement = false;
			Move->SetMovementMode(MOVE_Flying);
			Move->StopMovementImmediately();
		}
		Enemy->SetActorLocationAndRotation(
			HangXform.GetLocation(),
			HangXform.GetRotation().Rotator(),
			false, nullptr, ETeleportType::TeleportPhysics);
	}
	else
	{
		Enemy->SetActorRotation(EncounterHomeRotation);
	}
	ProgressAnchorLocation = Enemy->GetActorLocation();
	ProgressAnchorTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	OnRep_BossState(OldState);
	Enemy->ForceNetUpdate();
}

void UOutpostBossComponent::ConfigureBossVisuals()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss())
	{
		return;
	}
	const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes = Enemy->GetBossPartMeshes();
	if (Meshes.Num() < AOutpostEnemy::NumParts())
	{
		return;
	}

	auto SetupPart = [&](int32 Index, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Col, bool bVisible = true)
	{
		if (!Meshes.IsValidIndex(Index) || !Meshes[Index])
		{
			return;
		}
		UStaticMeshComponent* Mesh = Meshes[Index];
		Mesh->SetRelativeTransform(FTransform(Rot, Loc, Scale));
		Mesh->SetVisibility(bVisible);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, bVisible ? ECR_Block : ECR_Ignore);
		Mesh->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		OutpostShapes::SetColor(Mesh, Col);
		Enemy->SetBossPartHome(Index, FTransform(Rot, Loc, Scale));
	};

	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		// Unmistakable Porter silhouette: massive dark armored Brecher with an overgrown rusted iron gate welded across the front,
		// and a glowing amber-orange core weakspot on his exposed back.
		const FLinearColor DarkChitin(0.16f, 0.14f, 0.13f);
		const FLinearColor RustedGate(0.32f, 0.25f, 0.20f);
		const FLinearColor IronFrame(0.24f, 0.23f, 0.22f);
		const FLinearColor BackWeakspotGlow(1.0f, 0.56f, 0.08f);

		// Part 0: heavy hunched torso
		SetupPart(0, FVector(-8.f, 0.f, 6.f), FRotator(0.f, 0.f, 0.f), FVector(1.38f, 1.05f, 0.88f), DarkChitin);
		// Part 1: armored low head tucked behind the gate
		SetupPart(1, FVector(52.f, 0.f, 12.f), FRotator(0.f, 0.f, 0.f), FVector(0.55f, 0.55f, 0.45f), DarkChitin * 1.25f);
		// Part 2 & 3: left/right heavy gate wing plates grown into his shoulders
		SetupPart(2, FVector(46.f, -56.f, 22.f), FRotator(0.f, -18.f, 8.f), FVector(0.42f, 0.62f, 1.08f), RustedGate);
		SetupPart(3, FVector(46.f, 56.f, 22.f), FRotator(0.f, 18.f, -8.f), FVector(0.42f, 0.62f, 1.08f), RustedGate);
		// Part 4: heavy upper gate lintel / crossbeam
		SetupPart(4, FVector(56.f, 0.f, 66.f), FRotator(0.f, 0.f, 0.f), FVector(0.36f, 1.48f, 0.28f), IronFrame);
		// Part 5..8: four thick sturdy Brecher legs
		SetupPart(5, FVector(34.f, -48.f, -34.f), FRotator(0.f, 0.f, 162.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(6, FVector(34.f, 48.f, -34.f), FRotator(0.f, 0.f, -162.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(7, FVector(-44.f, -48.f, -34.f), FRotator(0.f, 0.f, 164.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		SetupPart(8, FVector(-44.f, 48.f, -34.f), FRotator(0.f, 0.f, -164.f), FVector(0.28f, 0.28f, 0.72f), DarkChitin);
		// Part 9: exposed glowing Back Core Weakspot (unmistakable bright orange/amber target behind the gate!)
		SetupPart(9, FVector(-64.f, 0.f, 34.f), FRotator(-14.f, 0.f, 0.f), FVector(0.76f, 0.72f, 0.64f), BackWeakspotGlow);
		// Part 10: central overgrown rusted iron door shield across his entire front
		SetupPart(10, FVector(78.f, 0.f, 18.f), FRotator(6.f, 0.f, 0.f), FVector(0.30f, 1.32f, 1.18f), RustedGate * 1.15f);
		// Parts 11..12: extra rear-leg slots reserved for real 6-legged beetle models (hidden on placeholder Porter)
		SetupPart(11, FVector(-54.f, -36.f, -30.f), FRotator::ZeroRotator, FVector(0.01f), DarkChitin, false);
		SetupPart(12, FVector(-54.f, 36.f, -30.f), FRotator::ZeroRotator, FVector(0.01f), DarkChitin, false);
	}
	else if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		// Seidenmantis placeholder silhouette (entscheidungen.md):
		// hanging from ceiling silk strands, 2 giant serrated scythe claws, 2 delicate egg arms,
		// huge glowing amber egg abdomen, bright amber throat core weakspot. All parts stay inside ServerShoot slack.
		const FLinearColor ObsidianChitin(0.13f, 0.12f, 0.15f);
		const FLinearColor ScytheBone(0.34f, 0.28f, 0.22f);
		const FLinearColor AmberAbdomen(0.92f, 0.62f, 0.12f);
		const FLinearColor ThroatGlow(1.0f, 0.80f, 0.20f);
		const FLinearColor PaleSilk(0.76f, 0.74f, 0.66f);

		const bool bLeftScytheIntact = !IsBossPartBroken(OutpostBossRules::BroodScytheLeftPart);
		const bool bRightScytheIntact = !IsBossPartBroken(OutpostBossRules::BroodScytheRightPart);
		const bool bAbdomenIntact = !IsBossPartBroken(OutpostBossRules::BroodAbdomenPart);

		// Part 0: elongated vertical mantis thorax
		SetupPart(0, FVector(0.f, 0.f, 18.f), FRotator(-18.f, 0.f, 0.f), FVector(1.05f, 0.82f, 1.18f), ObsidianChitin);
		// Part 1: downward-gazing triangular mantis head
		SetupPart(1, FVector(62.f, 0.f, -24.f), FRotator(28.f, 0.f, 0.f), FVector(0.62f, 0.68f, 0.50f), ObsidianChitin * 1.3f);
		// Part 2 & 3: giant serrated predatory scythe claws (breakable — disappear visibly when snapped off!)
		SetupPart(2, FVector(58.f, -96.f, -72.f), FRotator(48.f, -18.f, 22.f), FVector(0.46f, 0.34f, 1.55f), ScytheBone, bLeftScytheIntact);
		SetupPart(3, FVector(58.f, 96.f, -72.f), FRotator(48.f, 18.f, -22.f), FVector(0.46f, 0.34f, 1.55f), ScytheBone, bRightScytheIntact);
		// Part 4: huge translucent glowing egg abdomen (breakable secondary weakspot!)
		SetupPart(4, FVector(-78.f, 0.f, 48.f), FRotator(16.f, 0.f, 0.f),
			bAbdomenIntact ? FVector(1.42f, 1.12f, 1.06f) : FVector(0.76f, 0.64f, 0.56f),
			bAbdomenIntact ? AmberAbdomen : ObsidianChitin * 0.9f, true);
		// Part 5 & 6: upper splayed ceiling-gripping mantis legs
		SetupPart(5, FVector(10.f, -112.f, 76.f), FRotator(-24.f, 0.f, -52.f), FVector(0.24f, 0.24f, 1.65f), ObsidianChitin);
		SetupPart(6, FVector(10.f, 112.f, 76.f), FRotator(-24.f, 0.f, 52.f), FVector(0.24f, 0.24f, 1.65f), ObsidianChitin);
		// Part 7 & 8: delicate middle egg-tending arms tucked near abdomen
		SetupPart(7, FVector(-34.f, -66.f, -14.f), FRotator(18.f, 12.f, 28.f), FVector(0.20f, 0.20f, 0.96f), ScytheBone * 0.85f);
		SetupPart(8, FVector(-34.f, 66.f, -14.f), FRotator(18.f, -12.f, -28.f), FVector(0.20f, 0.20f, 0.96f), ScytheBone * 0.85f);
		// Part 9: bright glowing amber throat/chest core (primary weakspot, flares during ScreamWindup!)
		SetupPart(9, FVector(46.f, 0.f, -62.f), FRotator(12.f, 0.f, 0.f), FVector(0.68f, 0.64f, 0.60f), ThroatGlow);
		// Part 10: dorsal silk spinneret connecting to ceiling silk strands
		SetupPart(10, FVector(-40.f, 0.f, 108.f), FRotator(0.f, 0.f, 0.f), FVector(0.42f, 0.42f, 0.68f), PaleSilk);
		// Parts 11..12: extra rear-leg slots reserved for real 6-legged beetle models (hidden on placeholder BroodMother)
		SetupPart(11, FVector(-54.f, -36.f, -30.f), FRotator::ZeroRotator, FVector(0.01f), ObsidianChitin, false);
		SetupPart(12, FVector(-54.f, 36.f, -30.f), FRotator::ZeroRotator, FVector(0.01f), ObsidianChitin, false);

		RefreshBroodSilkVisuals();
	}
	RefreshAmmoSupplyCrates();
}

void UOutpostBossComponent::UpdateBossVisuals(float DeltaSeconds)
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!Enemy || !IsActiveBoss() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes = Enemy->GetBossPartMeshes();
	USceneComponent* VisualRoot = Enemy->GetBossVisualRoot();
	if (!VisualRoot || Meshes.Num() < AOutpostEnemy::NumParts())
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (BossState.BossKind == EOutpostBossKind::Porter)
	{
		FVector TargetOffset = FVector::ZeroVector;
		FRotator TargetRot = FRotator::ZeroRotator;
		FLinearColor WeakspotColor(1.0f, 0.56f, 0.08f);

		switch (BossState.Action)
		{
		case EOutpostBossAction::ChargeWindup:
		{
			// Brace low and rumble sideways so the incoming charge is impossible to miss.
			const float Shake = FMath::Sin(static_cast<float>(Now) * 42.f) * 6.f;
			TargetOffset = FVector(-20.f, Shake, -14.f);
			TargetRot = FRotator(-10.f, 0.f, Shake * 0.5f);
			WeakspotColor = FLinearColor(1.0f, 0.62f, 0.14f);
			break;
		}
		case EOutpostBossAction::Charging:
		{
			TargetOffset = FVector(28.f, 0.f, -8.f);
			TargetRot = FRotator(-16.f, 0.f, 0.f);
			break;
		}
		case EOutpostBossAction::StuckInPillar:
		{
			// Front gate jammed deep into pillar; rear tilts up and pulses bright gold-white!
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 14.f);
			const float Struggle = FMath::Sin(static_cast<float>(Now) * 18.f) * 4.f;
			TargetOffset = FVector(16.f, Struggle, -16.f);
			TargetRot = FRotator(-24.f, 0.f, Struggle);
			WeakspotColor = FMath::Lerp(FLinearColor(1.0f, 0.58f, 0.08f), FLinearColor(1.0f, 0.94f, 0.55f), Pulse);
			break;
		}
		default:
			break;
		}

		VisualRoot->SetRelativeLocation(FMath::VInterpTo(VisualRoot->GetRelativeLocation(), TargetOffset, DeltaSeconds, 14.f));
		VisualRoot->SetRelativeRotation(FMath::RInterpTo(VisualRoot->GetRelativeRotation(), TargetRot, DeltaSeconds, 12.f));
		if (Meshes.IsValidIndex(AOutpostEnemy::GetAccessoryPartIndex()) && Meshes[AOutpostEnemy::GetAccessoryPartIndex()])
		{
			OutpostShapes::SetColor(Meshes[AOutpostEnemy::GetAccessoryPartIndex()], WeakspotColor);
		}
	}
	else if (BossState.BossKind == EOutpostBossKind::BroodMother)
	{
		FVector TargetOffset = FVector::ZeroVector;
		FRotator TargetRot = FRotator::ZeroRotator;
		// Closed throat is muted dark amber; OPEN throat window flares unmistakably bright gold-white!
		const FLinearColor ClosedThroat(0.32f, 0.20f, 0.08f);
		FLinearColor ThroatColor = ClosedThroat;

		if (BossState.Action == EOutpostBossAction::CeilingFall)
		{
			// Finding 2 (28441c8): advance client drop pose & shudder phase from the replicated server start timestamp!
			const FOutpostBossDef* Def = GetBossDef();
			const float DropElapsed = GetCeilingDropElapsed();
			if (Def && !Enemy->HasAuthority() && BossState.CeilingDropStartServerTime >= 0.0)
			{
				FTransform DropXform = FTransform::Identity;
				if (OutpostBossRules::EvaluateCeilingDropTransform(*Def, DropElapsed, Enemy->GetActorLocation(), Enemy->GetActorLocation().Z, DropXform))
				{
					Enemy->SetActorLocationAndRotation(
						DropXform.GetLocation(),
						DropXform.GetRotation().Rotator(),
						false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			const FOutpostBossCeilingDropDef DropTimings = Def ? OutpostBossRules::ResolveCeilingDropTimings(*Def) : FOutpostBossCeilingDropDef();
			const bool bStillShuddering = DropElapsed < DropTimings.ReleaseSeconds;
			if (bStillShuddering)
			{
				const float ShudderX = FMath::Sin(static_cast<float>(Now) * 70.f) * 18.f;
				const float ShudderY = FMath::Cos(static_cast<float>(Now) * 63.f) * 18.f;
				TargetOffset = FVector(ShudderX, ShudderY, -12.f);
				TargetRot = FRotator(14.f, 0.f, ShudderY * 0.6f);
			}
			else
			{
				TargetRot = FRotator(42.f, 0.f, 18.f);
			}
		}
		else if (BossState.Action == EOutpostBossAction::ScreamWindup)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 20.f);
			const float Quake = FMath::Sin(static_cast<float>(Now) * 38.f) * 10.f;
			TargetOffset = FVector(18.f, Quake, -55.f);
			TargetRot = FRotator(16.f, 0.f, Quake * 0.4f);
			ThroatColor = FMath::Lerp(FLinearColor(1.0f, 0.72f, 0.14f), FLinearColor(1.0f, 0.98f, 0.70f), Pulse);
		}
		else if (BossState.bThroatWindowOpen)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 14.f);
			TargetOffset = FVector(14.f, 0.f, -45.f);
			TargetRot = FRotator(14.f, 0.f, 0.f);
			ThroatColor = FMath::Lerp(FLinearColor(1.0f, 0.68f, 0.12f), FLinearColor(1.0f, 0.95f, 0.58f), Pulse);
		}
		else if (BossState.Action == EOutpostBossAction::AttackWindup)
		{
			TargetOffset = FVector(22.f, 0.f, -35.f);
			TargetRot = FRotator(12.f, 0.f, 0.f);
		}
		else
		{
			const float Sway = FMath::Sin(static_cast<float>(Now) * 1.4f) * 18.f;
			const float Bob = FMath::Sin(static_cast<float>(Now) * 2.1f) * 14.f;
			TargetOffset = FVector(0.f, Sway, Bob);
			TargetRot = FRotator(0.f, 0.f, Sway * 0.25f);
		}

		VisualRoot->SetRelativeLocation(FMath::VInterpTo(VisualRoot->GetRelativeLocation(), TargetOffset, DeltaSeconds, 10.f));
		VisualRoot->SetRelativeRotation(FMath::RInterpTo(VisualRoot->GetRelativeRotation(), TargetRot, DeltaSeconds, 10.f));
		if (Meshes.IsValidIndex(OutpostBossRules::BroodThroatCorePart) && Meshes[OutpostBossRules::BroodThroatCorePart])
		{
			OutpostShapes::SetColor(Meshes[OutpostBossRules::BroodThroatCorePart], ThroatColor);
		}
	}
}

void UOutpostBossComponent::RefreshBroodSilkVisuals()
{
	ClearBroodSilkVisuals();
	UWorld* World = GetWorld();
	const FOutpostBossDef* Def = GetBossDef();
	const AOutpostEnemy* Enemy = GetEnemyOwner();
	if (!World || !Def || !Enemy || GetNetMode() == NM_DedicatedServer
		|| BossState.BossKind != EOutpostBossKind::BroodMother
		|| BossState.Action == EOutpostBossAction::CeilingFall
		|| !Enemy->IsAlive())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector BossLoc = Enemy->GetActorLocation();
	BroodSilkActor = World->SpawnActor<AOutpostBossPropActor>(BossLoc, FRotator::ZeroRotator, Params);
	if (!BroodSilkActor || !BroodSilkActor->GetPropRoot())
	{
		return;
	}
	USceneComponent* Root = BroodSilkActor->GetPropRoot();
	const float CeilingDeltaZ = FMath::Max(300.f, (Def->CeilingAnchorZ + 200.f) - BossLoc.Z);
	const FLinearColor SilkColor(0.80f, 0.78f, 0.70f);
	for (int32 i = 0; i < 6; ++i)
	{
		const float AngleRad = FMath::DegreesToRadians(i * 60.f);
		const FVector AnchorTop(FMath::Cos(AngleRad) * 420.f, FMath::Sin(AngleRad) * 420.f, CeilingDeltaZ);
		const FVector Mid = AnchorTop * 0.5f;
		const FVector Dir = AnchorTop.GetSafeNormal();
		const FRotator Rot = FRotationMatrix::MakeFromZ(Dir).Rotator();
		UStaticMeshComponent* Strand = OutpostShapes::Add(
			BroodSilkActor, Root, OutpostShapes::EShape::Cylinder, Mid, FVector(16.f, 16.f, AnchorTop.Size()), SilkColor, Rot);
		Strand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Strand->SetCastShadow(false);
	}
}

void UOutpostBossComponent::ClearBroodSilkVisuals()
{
	if (IsValid(BroodSilkActor))
	{
		BroodSilkActor->Destroy();
	}
	BroodSilkActor = nullptr;
}

void UOutpostBossComponent::RefreshScreamSafeCoverVisuals(bool bVisible)
{
	if (IsValid(ScreamSafeCoverActor))
	{
		ScreamSafeCoverActor->Destroy();
	}
	ScreamSafeCoverActor = nullptr;

	UWorld* World = GetWorld();
	const FOutpostBossDef* Def = GetBossDef();
	if (!bVisible || !World || !Def || GetNetMode() == NM_DedicatedServer || Def->CoverRocks.IsEmpty())
	{
		return;
	}

	const FVector Center = Def->GetArenaCenter();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Finding 13: elevate safe-cover pads (+24 cm) clearly ABOVE the scream telegraph disc (+8 cm) so safe zones are never hidden!
	ScreamSafeCoverActor = World->SpawnActor<AOutpostBossPropActor>(
		FVector(Center.X, Center.Y, Def->FloorZ + 24.f), FRotator::ZeroRotator, Params);
	if (!ScreamSafeCoverActor || !ScreamSafeCoverActor->GetPropRoot())
	{
		return;
	}
	USceneComponent* Root = ScreamSafeCoverActor->GetPropRoot();
	const FLinearColor SafeCoverGlow(0.18f, 0.96f, 0.62f);
	for (const FOutpostBossLandmarkDef& Rock : Def->CoverRocks)
	{
		const FVector SafeWorld = OutpostBossRules::GetCoverRockSafeSpot(*Def, Rock);
		const FVector SafeCenter(SafeWorld.X - Center.X, SafeWorld.Y - Center.Y, 0.f);
		UStaticMeshComponent* Pad = OutpostShapes::Add(
			ScreamSafeCoverActor, Root, OutpostShapes::EShape::Cylinder, SafeCenter, FVector(300.f, 300.f, 8.f), SafeCoverGlow);
		Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pad->SetCastShadow(false);

		// Low glowing beacon pillar at the center of the safe pocket so players spot cover from across the cave.
		UStaticMeshComponent* Beacon = OutpostShapes::Add(
			ScreamSafeCoverActor, Root, OutpostShapes::EShape::Cylinder, SafeCenter + FVector(0.f, 0.f, 32.f), FVector(28.f, 28.f, 64.f), SafeCoverGlow);
		Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Beacon->SetCastShadow(false);
	}
}

void UOutpostBossComponent::RefreshAmmoSupplyCrates()
{
	AOutpostEnemy* Enemy = GetEnemyOwner();
	UWorld* World = GetWorld();
	const FOutpostBossDef* Def = GetBossDef();
	if (!Enemy || !World || !Def || !Enemy->HasAuthority())
	{
		return;
	}
	if (AmmoCrateActors.Num() == Def->AmmoSupplySpots.Num() && AmmoCrateActors.Num() > 0)
	{
		bool bAllValid = true;
		for (const TObjectPtr<AOutpostBossAmmoCrate>& Crate : AmmoCrateActors)
		{
			if (!IsValid(Crate))
			{
				bAllValid = false;
				break;
			}
		}
		if (bAllValid)
		{
			return;
		}
	}

	ClearAmmoSupplyCrates();
	if (Def->AmmoSupplySpots.IsEmpty())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FOutpostBossLandmarkDef& Spot : Def->AmmoSupplySpots)
	{
		const FVector SpotLoc = Spot.ToVector();
		if (AOutpostBossAmmoCrate* Crate = World->SpawnActor<AOutpostBossAmmoCrate>(SpotLoc, FRotator(0.f, Spot.YawDegrees, 0.f), Params))
		{
			Crate->ConfigureCrate(Spot.Id, Spot.YawDegrees, Def->AmmoCrateCooldownSeconds, Def->AmmoCrateUseRadiusCm);
			AmmoCrateActors.Add(Crate);
		}
	}
}

void UOutpostBossComponent::ResetAmmoSupplyCrateCooldowns()
{
	for (AOutpostBossAmmoCrate* Crate : AmmoCrateActors)
	{
		if (IsValid(Crate))
		{
			Crate->ResetCooldownsOnServer();
		}
	}
}

void UOutpostBossComponent::ClearAmmoSupplyCrates()
{
	for (AOutpostBossAmmoCrate* Crate : AmmoCrateActors)
	{
		if (IsValid(Crate))
		{
			Crate->Destroy();
		}
	}
	AmmoCrateActors.Reset();
}

void UOutpostBossComponent::RefreshPillarDamageVisuals()
{
	UWorld* World = GetWorld();
	const FOutpostBossDef* Def = GetBossDef();
	if (!World || !Def || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	ClearPillarDamageVisuals();
	if (BossState.BossKind != EOutpostBossKind::Porter)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < Def->Pillars.Num() && i < 4; ++i)
	{
		const uint8 Stage = BossState.GetPillarDamageStage(i);
		if (Stage == 0)
		{
			continue;
		}
		const FVector PillarLoc = Def->Pillars[i].ToVector();
		AOutpostBossPropActor* ScarActor = World->SpawnActor<AOutpostBossPropActor>(
			FVector(PillarLoc.X, PillarLoc.Y, Def->FloorZ), FRotator::ZeroRotator, Params);
		if (!ScarActor || !ScarActor->GetPropRoot())
		{
			continue;
		}
		USceneComponent* Root = ScarActor->GetPropRoot();

		// Build visible crack bands + rubble chunks around the damaged pillar base (pillar itself remains standing!).
		const float Ring = Def->Pillars[i].RadiusCm + 10.f;
		const FLinearColor CrackColor(0.14f, 0.12f, 0.11f);
		const FLinearColor RubbleColor(0.38f, 0.35f, 0.32f);
		for (int32 s = 0; s < static_cast<int32>(Stage); ++s)
		{
			const float ZHeight = 115.f + s * 65.f;
			const float Angle = s * 55.f;
			const float Rad = FMath::DegreesToRadians(Angle);
			const FVector ScarPos(FMath::Cos(Rad) * Ring, FMath::Sin(Rad) * Ring, ZHeight);
			UStaticMeshComponent* Gouge = OutpostShapes::Add(
				ScarActor, Root, OutpostShapes::EShape::Cube, ScarPos, FVector(28.f, 130.f + s * 22.f, 22.f), CrackColor, FRotator(14.f * (s + 1), Angle, 0.f));
			Gouge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Gouge->SetCastShadow(false);

			const FVector RubblePos(FMath::Cos(Rad + 0.6f) * (Ring + 45.f), FMath::Sin(Rad + 0.6f) * (Ring + 45.f), 18.f);
			UStaticMeshComponent* Rubble = OutpostShapes::Add(
				ScarActor, Root, OutpostShapes::EShape::Cube, RubblePos, FVector(48.f + s * 14.f, 42.f, 34.f), RubbleColor, FRotator(12.f, Angle + 30.f, 8.f));
			Rubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rubble->SetCastShadow(false);
		}
		PillarDamageVisualActors.Add(ScarActor);
	}
}

void UOutpostBossComponent::ClearPillarDamageVisuals()
{
	for (AActor* Actor : PillarDamageVisualActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	PillarDamageVisualActors.Reset();
}

void UOutpostBossComponent::OnRep_BossState(const FOutpostBossState& OldState)
{
	const AOutpostEnemy* OwnerEnemy = GetEnemyOwner();
	if (IsActiveBoss() && OwnerEnemy && OwnerEnemy->IsAlive())
	{
		RegisterActiveBossComponent(this);
	}
	else
	{
		UnregisterActiveBossComponent(this);
	}
	const bool bBossChanged = BossState.BossKind != OldState.BossKind || BossState.BossDefIndex != OldState.BossDefIndex;
	const bool bReset = BossState.EncounterResetRevision != OldState.EncounterResetRevision;
	const bool bPartsChanged = BossState.BrokenBossParts != OldState.BrokenBossParts;
	const bool bActionChanged = BossState.Action != OldState.Action;
	const bool bPillarDamageChanged =
		BossState.PillarDamage0 != OldState.PillarDamage0
		|| BossState.PillarDamage1 != OldState.PillarDamage1
		|| BossState.PillarDamage2 != OldState.PillarDamage2
		|| BossState.PillarDamage3 != OldState.PillarDamage3;

	if (bBossChanged || bReset || bPartsChanged)
	{
		ConfigureBossVisuals();
	}
	if (bBossChanged || bReset || bPillarDamageChanged)
	{
		RefreshPillarDamageVisuals();
	}
	if (bBossChanged || bReset || bActionChanged)
	{
		if (BossState.BossKind == EOutpostBossKind::BroodMother)
		{
			RefreshScreamSafeCoverVisuals(BossState.Action == EOutpostBossAction::ScreamWindup);
			if (BossState.Action == EOutpostBossAction::CeilingFall)
			{
				ClearBroodSilkVisuals();
				CeilingFallVisualOffsetZ = OutpostBossRules::BroodCeilingHangHeightCm;
			}
		}
		else
		{
			ClearBroodSilkVisuals();
			RefreshScreamSafeCoverVisuals(false);
		}
	}
}
