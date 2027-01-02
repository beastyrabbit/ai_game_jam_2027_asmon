#include "OutpostCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacterAnim.h"
#include "OutpostDeathUi.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyAnim.h"
#include "OutpostEnemyRules.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostLadder.h"
#include "OutpostLift.h"
#include "OutpostMovement.h"
#include "OutpostQuest.h"
#include "OutpostRescue.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarAutopilot(TEXT("outpost.Autopilot"), 0, TEXT("1: the local player aims and shoots on its own, for tests and load bots. 2: stands still and holds fire"));

static TAutoConsoleVariable<float> CVarCameraShake(TEXT("outpost.CameraShake"), 1.f, TEXT("Strength of view movement after landings and shots. 0 turns it off"));
static TAutoConsoleVariable<int32> CVarView(TEXT("outpost.View"), 1, TEXT("0: test override shoulder-only, 1: normal view (shoulder, optical sights switch to sight on aim), 2: first person"));
static TAutoConsoleVariable<int32> CVarSight(TEXT("outpost.Sight"), -1, TEXT("-1: use active weapon's mounted sight from inventory; >=0: test override index in weapons.json"));
static TAutoConsoleVariable<int32> CVarAutopilotAim(TEXT("outpost.AutopilotAim"), 0, TEXT("With the autopilot: 1 keeps aiming"));
static TAutoConsoleVariable<int32> CVarAutopilotStance(TEXT("outpost.AutopilotStance"), 0, TEXT("With the autopilot: 0 standing, 1 crouched, 2 prone"));
static TAutoConsoleVariable<int32> CVarInstantRespawn(TEXT("outpost.InstantRespawn"), 0, TEXT("0 (default): I6b downed body + rescue drone; 1: legacy 2.5s instant respawn fallback for debug"));

namespace
{
	constexpr float HipFov = 90.f;
	constexpr float AimFov = 62.f;
	constexpr float HipArm = 310.f;
	constexpr float AimArm = 165.f;
	constexpr float FirstPersonFov = 100.f;
	constexpr float RollSeconds = 0.42f;
	const FVector ShoulderOffset(0, 88, 14);
	constexpr float MaxHealth = 100.f;
	constexpr float RespawnSeconds = 2.5f;
}

AOutpostCharacter::AOutpostCharacter(const FObjectInitializer& Initializer)
	: Super(Initializer.SetDefaultSubobjectClass<UOutpostMovement>(CharacterMovementComponentName))
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(60.f);
	bUseControllerRotationYaw = true;

	GetCapsuleComponent()->InitCapsuleSize(36.f, 92.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(GetCapsuleComponent());
	Arm->SetRelativeLocation(FVector(0, 0, 62));
	Arm->TargetArmLength = HipArm;
	Arm->SocketOffset = ShoulderOffset;
	Arm->bUsePawnControlRotation = true;
	// No camera lag on purpose: the view follows the mouse in the same frame.
	Arm->bEnableCameraLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(HipFov);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Hand = CreateDefaultSubobject<USceneComponent>(TEXT("Hand"));
	Hand->SetupAttachment(GetCapsuleComponent());
	Hand->SetRelativeLocation(FVector(30, 42, 36));

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Hand);
	Flash->SetRelativeLocation(FVector(95, 0, 6));
	Flash->SetLightColor(FLinearColor(1.f, 0.72f, 0.35f));
	Flash->SetAttenuationRadius(700.f);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0.f);
}

void AOutpostCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostCharacter, Health);
	DOREPLIFETIME(AOutpostCharacter, RescueRepState);
	DOREPLIFETIME(AOutpostCharacter, SpawnProtectionUntil);
	DOREPLIFETIME(AOutpostCharacter, bConversationProtected);
	DOREPLIFETIME(AOutpostCharacter, Kills);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, WeaponIndex, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, bProneShown, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, bAimShown, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, bReloadShown, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ReplicatedReloadStartServerTime, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ActionShown, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ReplicatedActionStartServerTime, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ReloadSpeedMultiplier, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, bPatienceUnlocked, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ReplicatedLadderCooldownSeconds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ServerWeaponSwapSeq, COND_OwnerOnly);
}

int32 AOutpostCharacter::ResolveWeaponReserve(const FOutpostWeaponDef& Def, bool bIsSidearm) const
{
	// Shooting range keeps unlimited rifle reserve from weapons.json; real rooms apply finite main-weapon reserve
	// while ONLY the sidearm slot (slot 1) stays unlimited (never matched by substring so "maschinenpistole" stays finite!).
	if (Def.Reserve < 0 && !bIsSidearm)
	{
		if (const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr; GS && GS->IsUsingGraybox())
		{
			return Def.Magazine * 8;
		}
	}
	return Def.Reserve;
}

int64 AOutpostCharacter::GetActiveWeaponInstanceId(int32 SlotIndex) const
{
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
	{
		const FOutpostItemInstance* Item = (SlotIndex == 1)
			? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
			: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		if (Item)
		{
			return Item->InstanceId;
		}
	}
	return 0;
}

void AOutpostCharacter::SaveAmmoToInstanceCache(int32 SlotIndex)
{
	if (!Ammo.IsValidIndex(SlotIndex))
	{
		return;
	}
	const int64 InstanceId = (SlotIndex == 1) ? CachedSidearmInstanceId : CachedMainWeaponInstanceId;
	if (InstanceId > 0)
	{
		AmmoByInstanceId.Add(InstanceId, Ammo[SlotIndex]);
		if (HasAuthority())
		{
			if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
			{
				Inv->SetItemAmmo(InstanceId, Ammo[SlotIndex].Magazine, Ammo[SlotIndex].Reserve, true);
			}
		}
	}
}

void AOutpostCharacter::ResetBurstAndReloadForWeaponSwap()
{
	StopFire();
	CancelReload();
	bServerReloadPending = false;
	bHasPendingSwapShot = false;
	BurstShots = 0;
	ServerBurstShots = 0;
	// Never refill shot credit on weapon swap or re-selecting the same weapon; only clamp downward.
	ServerShotCredit = FMath::Min(ServerShotCredit, 0.05);
}

uint16 AOutpostCharacter::AdvanceWeaponSwapSeq(uint16 Seq)
{
	return (Seq == 0 || Seq == 65535) ? 1 : static_cast<uint16>(Seq + 1);
}

bool AOutpostCharacter::IsWeaponSwapSeqNewer(uint16 CandidateSeq, uint16 ReferenceSeq)
{
	if (CandidateSeq == 0)
	{
		return false;
	}
	if (ReferenceSeq == 0)
	{
		return true;
	}
	int32 Diff = static_cast<int32>(CandidateSeq) - static_cast<int32>(ReferenceSeq);
	if (Diff < 0)
	{
		Diff += 65535;
	}
	return Diff > 0 && Diff <= 32767;
}

uint16 AOutpostCharacter::ResolveNextServerWeaponSwapSeq(uint16 CurrentServerSeq, uint16 RequestedSwapSeq)
{
	if (RequestedSwapSeq != 0 && IsWeaponSwapSeqNewer(RequestedSwapSeq, CurrentServerSeq))
	{
		return RequestedSwapSeq;
	}
	return AdvanceWeaponSwapSeq(CurrentServerSeq);
}

uint16 AOutpostCharacter::ResolveClientWeaponSwapSeqOnRep(uint16 CurrentClientSeq, uint16 ReplicatedServerSeq)
{
	if (ReplicatedServerSeq == 0)
	{
		return CurrentClientSeq;
	}
	return IsWeaponSwapSeqNewer(ReplicatedServerSeq, CurrentClientSeq) ? ReplicatedServerSeq : CurrentClientSeq;
}

uint16 AOutpostCharacter::ResolveClientWeaponSwapSeqOnRejection(uint16 CurrentClientSeq, uint16 AuthoritativeSeq, uint16 RejectedClientSeq)
{
	if (AuthoritativeSeq == 0)
	{
		return CurrentClientSeq;
	}
	if (CurrentClientSeq == RejectedClientSeq)
	{
		return AuthoritativeSeq;
	}
	return ResolveClientWeaponSwapSeqOnRep(CurrentClientSeq, AuthoritativeSeq);
}

void AOutpostCharacter::OnRep_ServerWeaponSwapSeq()
{
	// Keep client swap sequence monotonic (wrap-safe): delayed acks from earlier swaps never overwrite newer local swaps.
	ClientWeaponSwapSeq = ResolveClientWeaponSwapSeqOnRep(ClientWeaponSwapSeq, ServerWeaponSwapSeq);
}

void AOutpostCharacter::ClientSyncWeaponSwapSeq_Implementation(uint16 AuthoritativeSeq, uint16 RejectedClientSeq)
{
	ClientWeaponSwapSeq = ResolveClientWeaponSwapSeqOnRejection(ClientWeaponSwapSeq, AuthoritativeSeq, RejectedClientSeq);
}

void AOutpostCharacter::AdvanceWeaponSwapStateForInventory(uint8 TargetSlot)
{
	if (!Ammo.IsValidIndex(TargetSlot))
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NextShot = FMath::Max(NextShot, Now + WeaponSwapCooldownSeconds);
	if (HasAuthority())
	{
		ApplyAuthoritativeWeaponSwap(TargetSlot, 0);
		if (IsLocallyControlled())
		{
			ClientWeaponSwapSeq = ServerWeaponSwapSeq;
		}
	}
	else
	{
		ResetBurstAndReloadForWeaponSwap();
		WeaponIndex = TargetSlot;
	}
}

float AOutpostCharacter::ComputeEffectiveShotInterval(const FOutpostWeaponDef& Def, int32 PriorBurstShots)
{
	const float BaseInterval = Def.ShotInterval();
	// Heavy machine gun spin-up (Patience proposal): first three rounds ramp up identically on client and server.
	if (Def.Id.Equals(TEXT("patience"), ESearchCase::IgnoreCase) && PriorBurstShots >= 0 && PriorBurstShots < 3)
	{
		static constexpr float SpinAdd[3] = { 0.55f, 0.30f, 0.12f };
		return BaseInterval * (1.f + SpinAdd[PriorBurstShots]);
	}
	return BaseInterval;
}

bool AOutpostCharacter::ConsumeServerShotCredit(
	const FOutpostWeaponDef& Def,
	double ServerNow,
	double& InOutCredit,
	double& InOutCreditTime,
	double& InOutLastShot,
	int32& InOutBurstShots,
	double& InOutLastInterval,
	bool& InOutInitialized,
	bool* InOutAfterWeaponSwap)
{
	const bool bAfterSwap = (InOutAfterWeaponSwap != nullptr && *InOutAfterWeaponSwap);
	// Fresh burst after a real weapon swap OR after a pause exceeding last interval + 0.25 s (matches client burst decay window).
	if (bAfterSwap || !InOutInitialized || (ServerNow - InOutLastShot) > (InOutLastInterval + 0.25))
	{
		// Without a real weapon swap, never accept a shot faster than the previous shot's required interval.
		if (!bAfterSwap && InOutInitialized && (ServerNow - InOutLastShot) + 1e-4 < InOutLastInterval)
		{
			return false;
		}
		const double FirstInterval = static_cast<double>(ComputeEffectiveShotInterval(Def, 0));
		InOutInitialized = true;
		// Start with a tight jitter slack (<= 50 ms): NEVER allows 2+ shots in one tick or skipping Patience spin-up.
		InOutCredit = FMath::Min(0.05, FirstInterval * 0.45);
		InOutCreditTime = ServerNow;
		InOutLastShot = ServerNow;
		InOutLastInterval = FirstInterval;
		InOutBurstShots = 1;
		if (InOutAfterWeaponSwap)
		{
			*InOutAfterWeaponSwap = false;
		}
		return true;
	}

	// Shot k >= 1 pays the interval scheduled after shot k-1 (InOutLastInterval).
	const double RequiredInterval = InOutLastInterval;
	// Mid-burst cap absorbs real 150 ms retransmit + jitter swings without letting sustained speed-hacks slip through.
	const double CreditCap = RequiredInterval + 0.25;
	const double Elapsed = FMath::Max(0.0, ServerNow - InOutCreditTime);
	InOutCredit = FMath::Min(InOutCredit + Elapsed, CreditCap);
	InOutCreditTime = ServerNow;

	if (InOutCredit + 1e-4 < RequiredInterval)
	{
		return false;
	}

	InOutCredit = FMath::Max(0.0, InOutCredit - RequiredInterval);
	InOutLastShot = ServerNow;
	InOutLastInterval = static_cast<double>(ComputeEffectiveShotInterval(Def, InOutBurstShots));
	InOutBurstShots++;
	return true;
}

void AOutpostCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Always keep two active slots: slot 0 = equipped main weapon from inventory, slot 1 = shared sidearm pistol.
	Ammo.Reset();
	for (int32 i = 0; i < 2; ++i)
	{
		const FOutpostWeaponDef& Def = WeaponForSlot(i);
		const int32 MagCap = GetEffectiveMagazineCapacity(i);
		Ammo.Add({MagCap, ResolveWeaponReserve(Def, i == 1)});
	}
	CachedMainWeaponDefId = FName(*WeaponForSlot(0).Id);
	CachedMainWeaponInstanceId = GetActiveWeaponInstanceId(0);
	CachedSidearmInstanceId = GetActiveWeaponInstanceId(1);
	bHadEquippedMainWeapon = HasEquippedMainWeapon();
	if (CachedMainWeaponInstanceId > 0)
	{
		AmmoByInstanceId.Add(CachedMainWeaponInstanceId, Ammo[0]);
	}
	if (CachedSidearmInstanceId > 0)
	{
		AmmoByInstanceId.Add(CachedSidearmInstanceId, Ammo[1]);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildBody();
		TryBuildRealCharacterAndWeapons();
	}
	else if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		// Zero skeletal animation / bone cost on Dedicated Server (point 5 of U1+6b).
		SkelMesh->SetVisibility(false, true);
		SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		SkelMesh->SetComponentTickEnabled(false);
	}
	BindInventoryUpdates();
	SyncAmmoWithInventory();
	if (IsLocallyControlled())
	{
		BindInputRouter();
		BindDeathUiDelegates();
	}
}

void AOutpostCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
		{
			RescueSub->CleanupForCharacter(this);
		}
	}
	UnbindDeathUiDelegates();
	UnbindInputRouter();
	UnbindInventoryUpdates();
	Super::EndPlay(EndPlayReason);
}

void AOutpostCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	BindInventoryUpdates();
	SyncAmmoWithInventory();
	if (IsLocallyControlled())
	{
		BindInputRouter();
		BindDeathUiDelegates();
		PushDeathUiState();
	}
	else
	{
		ResetHeldInputs();
		bProneWanted = false;
		UnbindDeathUiDelegates();
		UnbindInputRouter();
	}
}

void AOutpostCharacter::UnPossessed()
{
	// Dismount from any ladder BEFORE Super::UnPossessed() so disconnecting mid-climb never leaves the pawn stuck in MOVE_Custom.
	if (IsClimbing())
	{
		Movement()->ForceDismountFromLadder(false);
	}
	bDroneSerumHoldSent = false;
	ResetHeldInputs();
	bProneWanted = false;
	UnbindDeathUiDelegates();
	UnbindInputRouter();
	Super::UnPossessed();
}

void AOutpostCharacter::OnRep_Controller()
{
	Super::OnRep_Controller();
	if (IsLocallyControlled())
	{
		BindInputRouter();
		BindDeathUiDelegates();
		PushDeathUiState();
	}
	else
	{
		ResetHeldInputs();
		bProneWanted = false;
		UnbindDeathUiDelegates();
		UnbindInputRouter();
	}
}

void AOutpostCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	BindInventoryUpdates();
	SyncAmmoWithInventory();
}

void AOutpostCharacter::OnRep_Health()
{
	if (!IsAlive())
	{
		ResetHeldInputs();
		bProneWanted = false;
	}
}

bool AOutpostCharacter::IsSpawnProtected() const
{
	return GetSpawnProtectionRemaining() > 0.f;
}

void AOutpostCharacter::SetConversationProtected(bool bProtected)
{
	if (!HasAuthority())
	{
		return;
	}
	bConversationProtected = bProtected && IsAlive();
	if (bConversationProtected)
	{
		Tags.AddUnique(OutpostEnemyRules::DialogProtectedTag);
	}
	else
	{
		Tags.Remove(OutpostEnemyRules::DialogProtectedTag);
	}
}

float AOutpostCharacter::GetSpawnProtectionRemaining() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	// C13: Use replicated server world time so protection countdown matches across server, host and late-joining clients.
	const AGameStateBase* GS = World->GetGameState();
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	return FMath::Max(0.f, static_cast<float>(SpawnProtectionUntil - ServerNow));
}

bool AOutpostCharacter::BuildDeathUiState(FOutpostDeathUiState& OutState) const
{
	return UOutpostRescueSubsystem::BuildDeathUiStateForPlayer(this, GetController<APlayerController>(), OutState);
}

void AOutpostCharacter::BindDeathUiDelegates()
{
	if (DeathUiSendDroneHandle.IsValid() || DeathUiAutopilotHandle.IsValid() || DeathUiSerumHoldHandle.IsValid())
	{
		return;
	}
	if (UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(this))
	{
		DeathUiSendDroneHandle = DeathUi->OnRequestSendDrone.AddWeakLambda(this, [this]()
		{
			if (IsDowned())
			{
				ServerRequestSendDrone();
			}
		});
		DeathUiAutopilotHandle = DeathUi->OnRequestToggleAutopilot.AddWeakLambda(this, [this]()
		{
			if (IsDowned())
			{
				ServerToggleDroneAutopilot();
			}
		});
		DeathUiSerumHoldHandle = DeathUi->OnSerumHoldChanged.AddWeakLambda(this, [this](bool bHeld)
		{
			if (IsDowned() || bDroneSerumHoldSent)
			{
				bDroneSerumHoldSent = bHeld;
				ServerSetDroneSerumHold(bHeld);
			}
		});
	}
}

void AOutpostCharacter::UnbindDeathUiDelegates()
{
	if (UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(this))
	{
		if (DeathUiSendDroneHandle.IsValid())
		{
			DeathUi->OnRequestSendDrone.Remove(DeathUiSendDroneHandle);
		}
		if (DeathUiAutopilotHandle.IsValid())
		{
			DeathUi->OnRequestToggleAutopilot.Remove(DeathUiAutopilotHandle);
		}
		if (DeathUiSerumHoldHandle.IsValid())
		{
			DeathUi->OnSerumHoldChanged.Remove(DeathUiSerumHoldHandle);
		}
		if (bPushedActiveDeathUi)
		{
			DeathUi->ClearState();
		}
	}
	DeathUiSendDroneHandle.Reset();
	DeathUiAutopilotHandle.Reset();
	DeathUiSerumHoldHandle.Reset();
	bPushedActiveDeathUi = false;
}

void AOutpostCharacter::PushDeathUiState()
{
	if (!IsLocallyControlled())
	{
		return;
	}
	UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(this);
	if (!DeathUi)
	{
		return;
	}
	FOutpostDeathUiState UiState;
	if (!BuildDeathUiState(UiState))
	{
		return;
	}
	if (UiState.Phase == EOutpostDeathUiPhase::None)
	{
		if (bPushedActiveDeathUi)
		{
			DeathUi->ClearState();
			bPushedActiveDeathUi = false;
		}
	}
	else
	{
		DeathUi->SetState(UiState);
		bPushedActiveDeathUi = true;
	}
}

void AOutpostCharacter::RecordIncomingHit(FName AttackerTypeId, FName AttackId, float Damage)
{
	if (Damage <= 0.f)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FRecordedHitEntry Entry;
	Entry.Data.AttackerTypeId = OutpostRescueRules::NormalizeAttackerTypeId(AttackerTypeId);
	Entry.Data.AttackId = AttackId;
	Entry.Data.DamageAmount = Damage;
	Entry.Timestamp = Now;
	RecentHits.Add(Entry);
	if (RecentHits.Num() > 3)
	{
		RecentHits.RemoveAt(0, RecentHits.Num() - 3);
	}
}

void AOutpostCharacter::UpdateRescueCameraAndCollision()
{
	const bool bDown = IsDowned();
	if (bDown)
	{
		Tags.AddUnique(OutpostEnemyRules::DownedPlayerTag);
	}
	else
	{
		Tags.Remove(OutpostEnemyRules::DownedPlayerTag);
	}

	if (IsSpawnProtected())
	{
		Tags.AddUnique(OutpostEnemyRules::SerumProtectedTag);
	}
	else
	{
		Tags.Remove(OutpostEnemyRules::SerumProtectedTag);
	}

	if (bConversationProtected && !bDown)
	{
		Tags.AddUnique(OutpostEnemyRules::DialogProtectedTag);
	}
	else
	{
		Tags.Remove(OutpostEnemyRules::DialogProtectedTag);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		// Downed body stays visible on the floor without blocking allies, enemies or the rescue drone.
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, bDown ? ECR_Ignore : ECR_Block);
	}
	if (IsLocallyControlled())
	{
		if (APlayerController* PC = GetController<APlayerController>())
		{
			if (bDown && RescueRepState.ActiveDrone != nullptr)
			{
				if (PC->GetViewTarget() != RescueRepState.ActiveDrone)
				{
					PC->SetViewTargetWithBlend(RescueRepState.ActiveDrone, 0.25f);
				}
			}
			else if (!bDown && PC->GetViewTarget() != this)
			{
				PC->SetViewTargetWithBlend(this, 0.20f);
			}
		}
		PushDeathUiState();
	}
}

void AOutpostCharacter::OnRep_RescueRepState()
{
	UpdateRescueCameraAndCollision();
}

void AOutpostCharacter::ApplyServerRescueState(const FOutpostRescueRepState& NewState)
{
	if (!HasAuthority())
	{
		return;
	}
	RescueRepState = NewState;
	UpdateRescueCameraAndCollision();
	ForceNetUpdate();
}

void AOutpostCharacter::CompleteReviveAtLocation(
	const FVector& StandUpLocation,
	float HealthFraction,
	float ProtectionSeconds,
	bool bUsedSerum,
	const FString& RevivedByAllyName)
{
	if (!HasAuthority())
	{
		return;
	}
	if (IsClimbing())
	{
		Movement()->ForceDismountFromLadder(false);
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	const double LocalNow = World ? World->GetTimeSeconds() : 0.0;
	Health = FMath::Clamp(MaxHealth * HealthFraction, 1.f, MaxHealth);
	// C13: Spawn protection uses server world time, and HurtTime resets on stand-up so passive regen starts fresh after 4 s!
	SpawnProtectionUntil = ServerNow + FMath::Max(0.f, ProtectionSeconds);
	HurtTime = LocalNow;
	bServerReloadPending = false;
	bHasLastDamageOrigin = false;
	bDroneSerumHoldSent = false;
	RecentHits.Reset();
	RescueRepState = FOutpostRescueRepState();
	RescueRepState.Phase = ProtectionSeconds > 0.f ? EOutpostDeathUiPhase::RevivedProtection : EOutpostDeathUiPhase::None;
	RescueRepState.RevivedByAllyName = bUsedSerum ? FString() : RevivedByAllyName;

	TeleportTo(StandUpLocation, GetActorRotation(), false, true);
	UpdateRescueCameraAndCollision();
	ForceNetUpdate();
}

void AOutpostCharacter::HandleCharacterDownedOnServer()
{
	if (!HasAuthority())
	{
		return;
	}
	// B5: Always dismount from a ladder before entering downed state so the body falls to solid ground.
	if (IsClimbing())
	{
		Movement()->ForceDismountFromLadder(false);
	}
	bServerReloadPending = false;
	bReloadShown = false;
	bHasPendingSwapShot = false;
	bConversationProtected = false;
	Tags.Remove(OutpostEnemyRules::DialogProtectedTag);
	ResetHeldInputs();
	bProneWanted = false;

	if (CVarInstantRespawn.GetValueOnGameThread() == 0)
	{
		if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			FOutpostDamageHitEntry KillingHit;
			TArray<FOutpostDamageHitEntry> PriorHits;
			if (!RecentHits.IsEmpty())
			{
				KillingHit = RecentHits.Last().Data;
				KillingHit.SecondsBeforeDeath = 0.f;
				for (int32 i = RecentHits.Num() - 2; i >= 0 && PriorHits.Num() < 2; --i)
				{
					FOutpostDamageHitEntry Entry = RecentHits[i].Data;
					Entry.SecondsBeforeDeath = FMath::Max(0.f, static_cast<float>(Now - RecentHits[i].Timestamp));
					PriorHits.Insert(MoveTemp(Entry), 0);
				}
			}
			RescueSub->NotifyCharacterDowned(this, KillingHit, PriorHits);
			return;
		}
	}

	// Debug fallback when outpost.InstantRespawn=1.
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &AOutpostCharacter::Respawn, RespawnSeconds, false);
}

void AOutpostCharacter::ServerRequestSendDrone_Implementation()
{
	if (!IsDowned())
	{
		return;
	}
	if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
	{
		RescueSub->RequestSendDroneForCharacter(this);
	}
}

void AOutpostCharacter::ServerUpdateDroneControl_Implementation(float Forward, float SteerYaw, float Vertical, bool bBoost)
{
	if (!IsDowned())
	{
		return;
	}
	if (AOutpostRescueDrone* Drone = RescueRepState.ActiveDrone.Get())
	{
		if (Drone->GetOwningCharacter() == this)
		{
			Drone->SetServerFlightInput(Forward, SteerYaw, Vertical, bBoost);
		}
	}
}

void AOutpostCharacter::ServerToggleDroneAutopilot_Implementation()
{
	if (!IsDowned())
	{
		return;
	}
	if (AOutpostRescueDrone* Drone = RescueRepState.ActiveDrone.Get())
	{
		if (Drone->GetOwningCharacter() == this)
		{
			Drone->SetServerAutopilot(!Drone->IsAutopilotActive());
		}
	}
}

void AOutpostCharacter::ServerSetDroneSerumHold_Implementation(bool bHolding)
{
	if (!IsDowned())
	{
		return;
	}
	if (AOutpostRescueDrone* Drone = RescueRepState.ActiveDrone.Get())
	{
		if (Drone->GetOwningCharacter() == this)
		{
			Drone->SetServerSerumHold(bHolding);
		}
	}
}

void AOutpostCharacter::ServerAllyReviveStep_Implementation(AOutpostCharacter* DownedTarget, float /*ClientDeltaIgnored*/)
{
	if (!IsAlive() || !DownedTarget || !DownedTarget->IsDowned())
	{
		return;
	}
	if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
	{
		const FString HelperName = GetPlayerState() ? GetPlayerState()->GetPlayerName() : TEXT("Ally");
		// B9: Revive duration is measured strictly by server clock inside ServerTickAllyRevive (never client delta).
		RescueSub->ServerTickAllyRevive(this, HelperName, DownedTarget);
	}
}

void AOutpostCharacter::TickDroneControls(APlayerController* Player, float DeltaSeconds)
{
	if (!Player || !IsDowned() || !RescueRepState.ActiveDrone)
	{
		if (bDroneSerumHoldSent)
		{
			bDroneSerumHoldSent = false;
			ServerSetDroneSerumHold(false);
		}
		return;
	}
	// Keyboard (rebindable via OutpostInputRouter): MoveForward/MoveBack fly, MoveLeft/MoveRight or mouse steer,
	// Sprint boost, Jump/Crouch vertical. Controller: RT fly, left stick steer (Y autopilot & A hold serum via OutpostDeathUi).
	float Forward = 0.f;
	float Steer = 0.f;
	float Vertical = 0.f;
	bool bBoost = false;

	if (const UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		const FVector2f CombinedMove = Router->GetCombinedMoveInput();
		Forward += CombinedMove.X;
		Steer += CombinedMove.Y;
		if (Router->GetRightTriggerAxis() > 0.1f) { Forward += Router->GetRightTriggerAxis(); }
		if (Router->GetLeftTriggerAxis() > 0.1f) { Forward -= Router->GetLeftTriggerAxis(); }
		bBoost = Router->IsActionActive(FName(TEXT("Sprint")));
		if (Router->IsActionActive(FName(TEXT("Jump")))) { Vertical += 1.f; }
		if (Router->IsActionActive(FName(TEXT("Crouch")))) { Vertical -= 1.f; }
	}
	if (Player->IsInputKeyDown(EKeys::Gamepad_RightTrigger)) { Forward = FMath::Max(Forward, 1.f); }
	if (Player->IsInputKeyDown(EKeys::SpaceBar)) { Vertical = FMath::Max(Vertical, 1.f); }
	if (Player->IsInputKeyDown(EKeys::LeftControl)) { Vertical = FMath::Min(Vertical, -1.f); }

	float MouseX = 0.f, MouseY = 0.f;
	Player->GetInputMouseDelta(MouseX, MouseY);
	Steer = FMath::Clamp(Steer + MouseX * 0.45f, -1.f, 1.f);

	ServerUpdateDroneControl(FMath::Clamp(Forward, -1.f, 1.f), Steer, FMath::Clamp(Vertical, -1.f, 1.f), bBoost);
}

void AOutpostCharacter::TickTeammateReviveAttempt(APlayerController* Player, float DeltaSeconds)
{
	if (!Player || !IsAlive() || !GetWorld())
	{
		return;
	}
	const UOutpostInputRouter* Router = UOutpostInputRouter::Get(this);
	const bool bHoldUse = (Router && Router->IsActionActive(FName(TEXT("Use")))) || Player->IsInputKeyDown(EKeys::E);
	if (!bHoldUse)
	{
		return;
	}
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		AOutpostCharacter* Other = *It;
		if (Other && Other != this && Other->IsDowned()
			&& FVector::Dist(Other->GetActorLocation(), GetActorLocation()) <= OutpostRescueRules::AllyReviveRangeCm)
		{
			ServerAllyReviveStep(Other, DeltaSeconds);
			break;
		}
	}
}

void AOutpostCharacter::BindInventoryUpdates()
{
	UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this);
	if (BoundInventory.Get() == Inv && InventoryChangedHandle.IsValid())
	{
		return;
	}
	UnbindInventoryUpdates();
	if (Inv)
	{
		BoundInventory = Inv;
		InventoryChangedHandle = Inv->OnInventoryChanged().AddWeakLambda(this, [this](int32)
		{
			SyncAmmoWithInventory();
		});
	}
}

void AOutpostCharacter::UnbindInventoryUpdates()
{
	if (UOutpostInventoryComponent* Inv = BoundInventory.Get(); Inv && InventoryChangedHandle.IsValid())
	{
		Inv->OnInventoryChanged().Remove(InventoryChangedHandle);
	}
	InventoryChangedHandle.Reset();
	BoundInventory.Reset();
}

bool AOutpostCharacter::HasEquippedMainWeapon() const
{
	// Shooting range keeps both rifle and pistol immediately testable; in the real graybox game inventory is authoritative.
	const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr;
	if (!GS || !GS->IsUsingGraybox())
	{
		return true;
	}
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
	{
		if (!Inv->GetEquippedItems().IsEmpty())
		{
			return Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) != nullptr;
		}
	}
	return true;
}

void AOutpostCharacter::SyncAmmoWithInventory()
{
	if (Ammo.Num() < 2)
	{
		return;
	}
	// Persist the current sidearm ammo per InstanceId and restore from inventory/cache if the sidearm instance changed.
	const UOutpostInventoryComponent* InvForRead = AOutpostPlayerState::FindInventory(this);
	auto ResolvePersistedOrFreshAmmo = [this, InvForRead](int64 InstanceId, int32 SlotIndex, const FOutpostWeaponDef& Def) -> FAmmo
	{
		if (InstanceId > 0)
		{
			int32 InvMag = 0, InvRes = 0;
			if (InvForRead && InvForRead->GetItemAmmo(InstanceId, InvMag, InvRes))
			{
				const FAmmo Loaded{ InvMag, InvRes };
				AmmoByInstanceId.Add(InstanceId, Loaded);
				return Loaded;
			}
			if (const FAmmo* Cached = AmmoByInstanceId.Find(InstanceId))
			{
				return *Cached;
			}
		}
		const FAmmo Fresh{ GetEffectiveMagazineCapacity(SlotIndex), ResolveWeaponReserve(Def, SlotIndex == 1) };
		if (InstanceId > 0)
		{
			AmmoByInstanceId.Add(InstanceId, Fresh);
		}
		return Fresh;
	};

	const int64 NewSidearmInstanceId = GetActiveWeaponInstanceId(1);
	if (CachedSidearmInstanceId != NewSidearmInstanceId)
	{
		const bool bWasInitialized = CachedSidearmInstanceId > 0;
		SaveAmmoToInstanceCache(1);
		CachedSidearmInstanceId = NewSidearmInstanceId;
		if (NewSidearmInstanceId > 0)
		{
			Ammo[1] = ResolvePersistedOrFreshAmmo(NewSidearmInstanceId, 1, WeaponForSlot(1));
		}
		if (bWasInitialized && WeaponIndex == 1)
		{
			AdvanceWeaponSwapStateForInventory(1);
		}
	}

	const AOutpostPlayerState* PSForMain = AOutpostPlayerState::FromPawn(this);
	const bool bLockedPatienceEquipped = (!bPatienceUnlocked && PSForMain && PSForMain->GetActiveWeaponDefId(false) == FName(TEXT("patience")));
	const bool bHasMain = HasEquippedMainWeapon();
	if (!bHasMain)
	{
		SaveAmmoToInstanceCache(0);
		bHadEquippedMainWeapon = false;
		CachedMainWeaponDefId = NAME_None;
		CachedMainWeaponInstanceId = 0;
		if (WeaponIndex == 0)
		{
			AdvanceWeaponSwapStateForInventory(1);
		}
	}
	else if (!bLockedPatienceEquipped)
	{
		// Track main-weapon changes by BOTH InstanceId and DefId so two identical guns keep independent ammo
		// and swapping never refills spent magazines or reserves.
		const FOutpostWeaponDef& MainDef = WeaponForSlot(0);
		const FName CurrentMainId(*MainDef.Id);
		const int64 NewMainInstanceId = GetActiveWeaponInstanceId(0);
		const bool bNewlyEquippedMain = !bHadEquippedMainWeapon;
		const bool bInstanceChanged = (NewMainInstanceId != CachedMainWeaponInstanceId) && (NewMainInstanceId > 0 || CachedMainWeaponInstanceId > 0);
		const bool bDefChanged = !CachedMainWeaponDefId.IsNone() && CachedMainWeaponDefId != CurrentMainId;

		if (bNewlyEquippedMain || bInstanceChanged || bDefChanged)
		{
			// Save outgoing main weapon's remaining ammo BEFORE switching to the incoming instance.
			if (!bNewlyEquippedMain)
			{
				SaveAmmoToInstanceCache(0);
			}
			bHadEquippedMainWeapon = true;
			CachedMainWeaponDefId = CurrentMainId;
			CachedMainWeaponInstanceId = NewMainInstanceId;
			const bool bSwappedActiveSlot = (WeaponIndex == 0) || (bNewlyEquippedMain && WeaponIndex == 1);
			if (bSwappedActiveSlot)
			{
				// Inventory swaps must renew sequence number, swap cooldown and buffered shot together!
				AdvanceWeaponSwapStateForInventory(0);
			}
			else
			{
				ResetBurstAndReloadForWeaponSwap();
			}

			Ammo[0] = ResolvePersistedOrFreshAmmo(NewMainInstanceId, 0, MainDef);
			SaveAmmoToInstanceCache(0);
			if (HasAuthority())
			{
				ClientAmmo(0, NewMainInstanceId, Ammo[0].Magazine, Ammo[0].Reserve);
			}
		}
		else if (CachedMainWeaponDefId.IsNone())
		{
			bHadEquippedMainWeapon = true;
			CachedMainWeaponDefId = CurrentMainId;
			CachedMainWeaponInstanceId = NewMainInstanceId;
			Ammo[0] = ResolvePersistedOrFreshAmmo(NewMainInstanceId, 0, MainDef);
			SaveAmmoToInstanceCache(0);
		}
	}

	for (int32 i = 0; i < Ammo.Num(); ++i)
	{
		if (i == 0 && bLockedPatienceEquipped)
		{
			// Never clamp a saved Patience weapon's magazine against the carbine 30-round limit before unlock.
			continue;
		}
		const int32 MaxMag = GetEffectiveMagazineCapacity(i);
		if (Ammo[i].Magazine > MaxMag)
		{
			const int32 Overflow = Ammo[i].Magazine - MaxMag;
			Ammo[i].Magazine = MaxMag;
			if (Ammo[i].Reserve >= 0)
			{
				Ammo[i].Reserve += Overflow;
			}
			SaveAmmoToInstanceCache(i);
			if (HasAuthority())
			{
				ClientAmmo(static_cast<uint8>(i), GetActiveWeaponInstanceId(i), Ammo[i].Magazine, Ammo[i].Reserve);
			}
		}
	}
}

int32 AOutpostCharacter::ResolveEffectiveMaxReserveForSlot(int32 SlotIndex) const
{
	const bool bIsSidearm = (SlotIndex == 1);
	const FOutpostWeaponDef& Def = WeaponForSlot(SlotIndex);
	if (bIsSidearm)
	{
		return Def.Reserve;
	}
	if (Def.Reserve >= 0)
	{
		return Def.Reserve;
	}
	const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr;
	if (GS && !GS->IsUsingGraybox())
	{
		return -1; // Shooting range intentionally keeps unlimited main-weapon reserve.
	}
	return FMath::Max(1, GetEffectiveMagazineCapacity(SlotIndex)) * 8;
}

bool AOutpostCharacter::RefillCarriedWeaponReservesOnServer()
{
	if (!HasAuthority())
	{
		return false;
	}
	SyncAmmoWithInventory();
	if (Ammo.Num() < 2)
	{
		return false;
	}

	UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this);
	bool bRefilledAnySlot = false;
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		if (Slot == 0 && !HasEquippedMainWeapon())
		{
			continue;
		}
		const int32 TargetReserve = ResolveEffectiveMaxReserveForSlot(Slot);
		if (TargetReserve < 0)
		{
			continue; // Unlimited sidearm / shooting-range reserve never needs refilling.
		}
		const int64 InstId = GetActiveWeaponInstanceId(Slot);
		const int32 NewReserve = FMath::Max(Ammo[Slot].Reserve, TargetReserve);
		Ammo[Slot].Reserve = NewReserve;
		bRefilledAnySlot = true;
		if (InstId > 0)
		{
			AmmoByInstanceId.Add(InstId, Ammo[Slot]);
			if (Inv)
			{
				int32 InvMag = Ammo[Slot].Magazine;
				int32 InvRes = 0;
				Inv->GetItemAmmo(InstId, InvMag, InvRes);
				Inv->SetItemAmmo(InstId, Ammo[Slot].Magazine, FMath::Max(InvRes, NewReserve), true);
			}
		}
		ClientAmmo(static_cast<uint8>(Slot), InstId, Ammo[Slot].Magazine, Ammo[Slot].Reserve);
	}
	return bRefilledAnySlot;
}

void AOutpostCharacter::BindInputRouter()
{
	if (!RouterActionHandles.IsEmpty() || InputResetHandle.IsValid())
	{
		return;
	}
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		auto Bind = [&](const TCHAR* Act, TFunction<void(bool)> Fn)
		{
			RouterActionHandles.Emplace(FName(Act), Router->BindAction(FName(Act), MoveTemp(Fn)));
		};
		auto BindPressed = [&](const TCHAR* Act, TFunction<void()> Fn)
		{
			RouterActionHandles.Emplace(FName(Act), Router->BindActionPressed(FName(Act), MoveTemp(Fn)));
		};
		// C12: Ignore body combat/movement action presses while downed/flying the rescue drone so drone controls never drive the body!
		Bind(TEXT("Fire"), [this](bool b) { if (!b) { StopFire(); } else if (IsAlive()) { StartFire(); } });
		Bind(TEXT("Aim"), [this](bool b) { bAim = b && IsAlive(); });
		Bind(TEXT("Sprint"), [this](bool b)
		{
			if (!IsAlive())
			{
				bSprint = false;
				return;
			}
			const UOutpostSettings* Settings = UOutpostSettings::Get(this);
			const bool bHoldToSprint = !Settings || Settings->GetData().bHoldToSprint;
			if (bHoldToSprint)
			{
				bSprint = b;
				if (b) { StandUp(); }
			}
			else if (b)
			{
				bSprint = !bSprint;
				if (bSprint) { StandUp(); }
			}
		});
		Bind(TEXT("Crouch"), [this](bool b) { bCrouchHeld = b && IsAlive(); bProneWanted = false; });
		BindPressed(TEXT("Jump"), [this]() { if (!IsAlive()) { return; } if (IsClimbing()) { Movement()->RequestLadderDismount(); } else if (IsCrouched()) { StandUp(); } else { Jump(); } });
		BindPressed(TEXT("Prone"), [this]() { if (IsAlive() && !IsClimbing()) { bProneWanted = !bProneWanted; } });
		BindPressed(TEXT("Dodge"), [this]() { if (IsAlive()) { Dodge(); } });
		BindPressed(TEXT("Use"), [this]() { if (IsAlive()) { TryUseLadder(); } });
		BindPressed(TEXT("Reload"), [this]() { if (IsAlive()) { StartReload(); } });
		BindPressed(TEXT("SwapWeapons"), [this]() { if (IsAlive()) { SelectWeapon(1 - WeaponIndex); } });
		BindPressed(TEXT("Pistol"), [this]() { if (IsAlive()) { SelectWeapon(1); } });
		BindPressed(TEXT("TogglePerspective"), [this]() { CyclePerspectiveView(); });
		BindPressed(TEXT("ToggleCameraShake"), [this]() { ToggleCameraShakeViaSettings(); });
		InputResetHandle = Router->OnResetGameplayInput().AddUObject(this, &AOutpostCharacter::ResetHeldInputs);
	}
}

void AOutpostCharacter::UnbindInputRouter()
{
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		for (const TPair<FName, FDelegateHandle>& Pair : RouterActionHandles)
		{
			Router->UnbindAction(Pair.Key, Pair.Value);
		}
		if (InputResetHandle.IsValid())
		{
			Router->OnResetGameplayInput().Remove(InputResetHandle);
		}
	}
	RouterActionHandles.Reset();
	InputResetHandle.Reset();
}

void AOutpostCharacter::ExtractMoveAxes(const FVector2f& CombinedMove, float& OutForward, float& OutRight)
{
	// FOutpostInputRouterCore::GetCombinedMoveInput() packs X = Forward (+1 forward, -1 back), Y = Right (+1 right, -1 left).
	OutForward = CombinedMove.X;
	OutRight = CombinedMove.Y;
}

FVector AOutpostCharacter::ComputeWorldMoveDirection(const FVector2f& CombinedMove, float ViewYawDegrees)
{
	float Forward = 0.f;
	float Right = 0.f;
	ExtractMoveAxes(CombinedMove, Forward, Right);
	const FRotator Yaw(0.f, ViewYawDegrees, 0.f);
	return Yaw.Vector() * Forward + FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y) * Right;
}

void AOutpostCharacter::ResetHeldInputs()
{
	StopFire();
	CancelReload();
	bAim = false;
	bSprint = false;
	bCrouchHeld = false;
	MoveInput = FVector2D::ZeroVector;
	if (UOutpostMovement* Move = Cast<UOutpostMovement>(GetCharacterMovement()))
	{
		Move->SetAiming(false);
		Move->SetSprinting(false);
		Move->SetStance(false, bProneWanted);
		Move->SetClimbInput(0.f);
	}
}

void AOutpostCharacter::AdjustSensitivityStep(int32 DeltaSlider)
{
	if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
	{
		FOutpostSettingsData& Data = Settings->MutableData();
		Data.MouseSensitivity = FMath::Clamp(Data.MouseSensitivity + DeltaSlider, 1, 100);
		Data.MouseAimSensitivity = FMath::Clamp(Data.MouseAimSensitivity + DeltaSlider, 1, 100);
		Settings->ApplyAndSave(false);
		Notify(FString::Printf(TEXT("Empfindlichkeit: %d"), Data.MouseSensitivity));
		return;
	}
	Sensitivity = DeltaSlider > 0
		? FMath::Min(4.f, Sensitivity * 1.1f)
		: FMath::Max(0.1f, Sensitivity / 1.1f);
	Notify(FString::Printf(TEXT("Empfindlichkeit: %.2f"), Sensitivity));
}

void AOutpostCharacter::CyclePerspectiveView()
{
	// Player-selectable views (Z2): normal view (1 = shoulder + optical sight on aim) and first person (2).
	// outpost.View 0 remains available as a console test override only.
	const int32 Cur = CVarView.GetValueOnGameThread();
	const int32 Next = (Cur == 2) ? 1 : 2;
	CVarView->Set(Next, ECVF_SetByConsole);
	Notify(Next == 2
		? TEXT("Ansicht: Ich-Perspektive")
		: TEXT("Ansicht: Schulterblick (Visier beim Zielen)"));
}

void AOutpostCharacter::ToggleCameraShakeViaSettings()
{
	if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
	{
		Settings->ToggleCameraShakeEnabled();
		const bool bOn = Settings->GetData().CameraShake > 0;
		Notify(bOn ? TEXT("Kamerawackeln: an") : TEXT("Kamerawackeln: aus"));
		return;
	}
	const bool bTurnOn = CVarCameraShake.GetValueOnGameThread() <= 0.f;
	CVarCameraShake->Set(bTurnOn ? 1.f : 0.f, ECVF_SetByConsole);
	Notify(bTurnOn ? TEXT("Kamerawackeln: an") : TEXT("Kamerawackeln: aus"));
}

void AOutpostCharacter::BuildBody()
{
	using namespace OutpostShapes;
	const FLinearColor Armor(0.20f, 0.21f, 0.19f), Cloth(0.07f, 0.07f, 0.08f), Brass(0.60f, 0.38f, 0.10f), Steel(0.10f, 0.10f, 0.11f);
	Add(this, Body, EShape::Cube, FVector(0, 0, 26), FVector(34, 50, 58), Armor);
	Add(this, Body, EShape::Cube, FVector(18, 0, 34), FVector(8, 22, 26), Brass);
	Add(this, Body, EShape::Sphere, FVector(0, 0, 74), FVector(30, 28, 34), Armor);
	Add(this, Body, EShape::Cube, FVector(13, 0, 75), FVector(8, 22, 7), Brass);
	Add(this, Body, EShape::Sphere, FVector(0, -33, 48), FVector(32, 26, 28), Armor);
	Add(this, Body, EShape::Sphere, FVector(0, 33, 48), FVector(32, 26, 28), Armor);
	Add(this, Body, EShape::Cube, FVector(0, -13, -45), FVector(20, 18, 90), Cloth);
	Add(this, Body, EShape::Cube, FVector(0, 13, -45), FVector(20, 18, 90), Cloth);

	for (int32 i = 0; i < Ammo.Num(); ++i)
	{
		USceneComponent* Model = NewObject<USceneComponent>(this);
		Model->SetupAttachment(Hand);
		Model->RegisterComponent();
		if (i == 0)
		{
			Add(this, Model, EShape::Cube, FVector(18, 0, 4), FVector(70, 7, 12), Steel);
			Add(this, Model, EShape::Cylinder, FVector(68, 0, 7), FVector(5, 5, 40), Steel, FRotator(90, 0, 0));
			Add(this, Model, EShape::Cube, FVector(22, 0, -12), FVector(9, 5, 24), Brass, FRotator(12, 0, 0));
			Add(this, Model, EShape::Cube, FVector(-24, 0, 0), FVector(24, 6, 14), Armor);
			Add(this, Model, EShape::Cube, FVector(20, 0, 14), FVector(16, 4, 6), Brass);
		}
		else
		{
			Add(this, Model, EShape::Cube, FVector(24, 0, 6), FVector(30, 5, 8), Steel);
			Add(this, Model, EShape::Cube, FVector(14, 0, -6), FVector(8, 5, 18), Brass, FRotator(12, 0, 0));
		}
		// Open window of a dot sight. Stand-in only, the dot itself is drawn on the screen.
		const float Top = i == 0 ? 19.f : 16.f;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Add(this, Model, EShape::Cube, FVector(12, Side * 3.2f, Top), FVector(3, 0.6f, 6), Steel);
		}
		Add(this, Model, EShape::Cube, FVector(12, 0, Top + 3.2f), FVector(3, 7, 0.6f), Steel);
		Add(this, Model, EShape::Cube, FVector(12, 0, Top - 3.2f), FVector(5, 7, 0.8f), Steel);
		WeaponModels.Add(Model);
	}
}

bool AOutpostCharacter::IsAiming() const
{
	if (IsLocallyControlled())
	{
		return bAim && !IsReloading();
	}
	if (HasAuthority())
	{
		return Movement()->IsAiming();
	}
	return bAimShown;
}

bool AOutpostCharacter::IsDodgingForAnim() const
{
	return CurrentAction() != EOutpostAction::None;
}

bool AOutpostCharacter::IsFallingForAnim() const
{
	const UOutpostMovement* Move = Movement();
	return Move && Move->IsFalling();
}

bool AOutpostCharacter::IsSlidingForAnim() const
{
	return CurrentAction() == EOutpostAction::Slide;
}

bool AOutpostCharacter::IsReloadingForAnim() const
{
	if (IsLocallyControlled())
	{
		return IsReloading();
	}
	if (bReloadShown)
	{
		const UWorld* World = GetWorld();
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
		return (ServerNow - ReplicatedReloadStartServerTime) <= static_cast<double>(GetEffectiveReloadSeconds()) + 0.15;
	}
	return false;
}

float AOutpostCharacter::GetReloadShareForAnim() const
{
	if (IsLocallyControlled())
	{
		return ReloadShare();
	}
	if (!bReloadShown)
	{
		return 0.f;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	return FMath::Clamp(static_cast<float>(ServerNow - ReplicatedReloadStartServerTime) / FMath::Max(0.1f, GetEffectiveReloadSeconds()), 0.f, 1.f);
}

float AOutpostCharacter::GetActiveRollProgress01() const
{
	if (CurrentAction() != EOutpostAction::Roll || !GetWorld())
	{
		return 0.f;
	}
	if (!IsLocallyControlled() && ReplicatedActionStartServerTime > -50.0)
	{
		const AGameStateBase* GS = GetWorld()->GetGameState();
		const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
		return FMath::Clamp(static_cast<float>(ServerNow - ReplicatedActionStartServerTime) / RollSeconds, 0.f, 1.f);
	}
	return FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - ActionStart) / RollSeconds, 0.f, 1.f);
}

bool AOutpostCharacter::IsUsingRealWeaponModel(int32 SlotIndex) const
{
	return RealWeaponMeshes.IsValidIndex(SlotIndex) && RealWeaponMeshes[SlotIndex] != nullptr;
}

bool AOutpostCharacter::IsWeaponHiddenForSightView() const
{
	return IsLookingThroughSight() && Sight().Magnification > 1.5f;
}

EOutpostSwapShotDecision AOutpostCharacter::EvaluateServerShotSwapGuard(
	uint8 RequestedIndex,
	uint8 ActiveWeaponIndex,
	uint16 RequestedSwapSeq,
	uint16 ActiveSwapSeq,
	double ServerNow,
	double SwapReadyTime,
	bool bAlreadyHasPendingShot)
{
	// Finding 2: Foreign weapon slots are ALWAYS rejected; weapon switching happens exclusively via SelectWeapon / ServerSelectWeapon.
	if (RequestedIndex != ActiveWeaponIndex)
	{
		return EOutpostSwapShotDecision::Reject;
	}
	// Reject stale shots tagged with an older weapon-swap sequence number.
	if (RequestedSwapSeq != 0 && ActiveSwapSeq != 0 && RequestedSwapSeq != ActiveSwapSeq)
	{
		return EOutpostSwapShotDecision::Reject;
	}
	// An existing buffered shot counts until it has been flushed/processed (even if SwapReadyTime just elapsed),
	// preventing a second shot from executing alongside the buffered one!
	if (bAlreadyHasPendingShot)
	{
		return EOutpostSwapShotDecision::Reject;
	}
	// Finding 1: Honest early shot arriving alongside a swap under network jitter is buffered (max 1) until SwapReadyTime.
	if (ServerNow + 0.005 < SwapReadyTime)
	{
		return EOutpostSwapShotDecision::BufferUntilReady;
	}
	return EOutpostSwapShotDecision::AllowNow;
}

FVector AOutpostCharacter::ComputeAcceptedFirstPersonHandHold(float CameraFov, float InKick, float InReload, float InLandDip)
{
	// Exact accepted 7f5a804 formula (OutpostCharacter.cpp:730-731): FOV-driven Aimed, Z=-15 for rifle & pistol.
	const float Aimed = FMath::Clamp(FMath::GetRangePct(FirstPersonFov, AimFov, CameraFov), 0.f, 1.f);
	return FMath::Lerp(FVector(42, 20, -20), FVector(40, 0, -15), Aimed) + FVector(-InKick * 7.f, 0, -InReload * 14.f - InLandDip * 5.f);
}

void AOutpostCharacter::TryBuildRealCharacterAndWeapons()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// 1. Optional real Spare skeletal mesh (graceful placeholder fallback when .uasset is not imported yet).
	if (USkeletalMesh* SpareMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(OutpostCharacterAnimRules::SpareMeshPath))
	{
		if (USkeletalMeshComponent* SkelMesh = GetMesh())
		{
			const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.f;
			SkelMesh->SetSkeletalMesh(SpareMesh, true);
			SkelMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half), FRotator::ZeroRotator);
			SkelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SkelMesh->SetGenerateOverlapEvents(false);
			SkelMesh->SetCanEverAffectNavigation(false);
			SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			SkelMesh->bEnableUpdateRateOptimizations = true;
			const bool bLocalOwner = IsLocallyControlled();
			SkelMesh->OnAnimUpdateRateParamsCreated.BindLambda([bLocalOwner](FAnimUpdateRateParameters* Params)
			{
				OutpostCharacterAnimRules::ConfigureCharacterUro(Params, bLocalOwner);
			});
			SkelMesh->SetAnimInstanceClass(UOutpostCharacterAnimInstance::StaticClass());
			SkelMesh->SetVisibility(true, true);

			// Bind optional Fit reference clip slot (future authored locomotion clips drop into FOutpostCharacterClipSlots).
			if (UOutpostCharacterAnimInstance* AnimInst = Cast<UOutpostCharacterAnimInstance>(SkelMesh->GetAnimInstance()))
			{
				FOutpostCharacterClipSlots Clips;
				Clips.FitReference = OutpostEnemyAnimRules::TryLoadOptionalAsset<UAnimSequence>(OutpostCharacterAnimRules::SpareFitAnimPath);
				AnimInst->ConfigureClips(Clips);
			}

			// Create separate body + 5 armor slot components on the shared SK_Spare skeleton (space reserved for future body shapes & armor).
			RefreshCharacterArmorModules(TEXT("A01"));

			// Cache backpack M_Health dynamic material if present on SK_Spare.
			const int32 MatCount = SkelMesh->GetNumMaterials();
			for (int32 m = 0; m < MatCount; ++m)
			{
				const FName SlotName = SkelMesh->GetMaterialSlotNames().IsValidIndex(m) ? SkelMesh->GetMaterialSlotNames()[m] : NAME_None;
				if (SlotName.ToString().Contains(TEXT("Health"), ESearchCase::IgnoreCase))
				{
					HealthFillMaterial = SkelMesh->CreateAndSetMaterialInstanceDynamic(m);
					break;
				}
			}

			bUsingRealCharacterModel = true;
			if (Body)
			{
				Body->SetVisibility(false, true);
			}
		}
	}

	// 2. Data-driven optional real skeletal weapon meshes per slot (weapons.json -> model; placeholder fallback when missing).
	RealWeaponMeshes.SetNumZeroed(2);
	RealWeaponFireAnims.SetNumZeroed(2);
	RealWeaponReloadAnims.SetNumZeroed(2);
	AmmoFillMaterials.SetNumZeroed(2);
	StoryMarksMaterials.Reset();
	StoryMarksMaterialOwnerSlot.Reset();
	EighthMarkSlotIndexPerWeapon.Init(INDEX_NONE, 2);
	EighthMarkVisibleMaterialPerWeapon.SetNumZeroed(2);
	EighthMarkHiddenMaterialPerWeapon.SetNumZeroed(2);
	LoadedRealWeaponDefIds.Init(NAME_None, 2);
	LoadedAmmoFillParamNames.Init(FName(TEXT("Fill")), 2);

	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		EnsureRealWeaponModelForSlot(Slot);
	}
}

void AOutpostCharacter::EnsureRealWeaponModelForSlot(int32 SlotIndex)
{
	if (GetNetMode() == NM_DedicatedServer || SlotIndex < 0 || SlotIndex >= 2)
	{
		return;
	}
	if (RealWeaponMeshes.Num() < 2)
	{
		RealWeaponMeshes.SetNumZeroed(2);
		RealWeaponFireAnims.SetNumZeroed(2);
		RealWeaponReloadAnims.SetNumZeroed(2);
		AmmoFillMaterials.SetNumZeroed(2);
		StoryMarksMaterials.Reset();
		StoryMarksMaterialOwnerSlot.Reset();
		EighthMarkSlotIndexPerWeapon.Init(INDEX_NONE, 2);
		EighthMarkVisibleMaterialPerWeapon.SetNumZeroed(2);
		EighthMarkHiddenMaterialPerWeapon.SetNumZeroed(2);
		LoadedRealWeaponDefIds.Init(NAME_None, 2);
		LoadedAmmoFillParamNames.Init(FName(TEXT("Fill")), 2);
	}

	auto ClearStoryMarksForSlot = [this](int32 TargetSlot)
	{
		for (int32 k = StoryMarksMaterials.Num() - 1; k >= 0; --k)
		{
			if (!StoryMarksMaterialOwnerSlot.IsValidIndex(k) || StoryMarksMaterialOwnerSlot[k] == TargetSlot)
			{
				StoryMarksMaterials.RemoveAt(k);
				if (StoryMarksMaterialOwnerSlot.IsValidIndex(k))
				{
					StoryMarksMaterialOwnerSlot.RemoveAt(k);
				}
			}
		}
		if (EighthMarkSlotIndexPerWeapon.IsValidIndex(TargetSlot))
		{
			EighthMarkSlotIndexPerWeapon[TargetSlot] = INDEX_NONE;
		}
		if (EighthMarkVisibleMaterialPerWeapon.IsValidIndex(TargetSlot))
		{
			EighthMarkVisibleMaterialPerWeapon[TargetSlot] = nullptr;
		}
		if (EighthMarkHiddenMaterialPerWeapon.IsValidIndex(TargetSlot))
		{
			EighthMarkHiddenMaterialPerWeapon[TargetSlot] = nullptr;
		}
	};

	const FOutpostWeaponDef& Def = WeaponForSlot(SlotIndex);
	const FName DesiredDefId(*Def.Id);
	if (LoadedRealWeaponDefIds[SlotIndex] == DesiredDefId)
	{
		return;
	}
	LoadedRealWeaponDefIds[SlotIndex] = DesiredDefId;

	FString MeshPath = Def.Model.MeshAssetPath;
	FString FirePath = Def.Model.FireAnimPath;
	FString ReloadPath = Def.Model.ReloadAnimPath;
	if (MeshPath.IsEmpty())
	{
		if (SlotIndex == 1 || Def.Id.Equals(TEXT("service_pistol"), ESearchCase::IgnoreCase))
		{
			MeshPath = OutpostCharacterAnimRules::PistolMeshPath;
			FirePath = OutpostCharacterAnimRules::PistolFireAnimPath;
			ReloadPath = OutpostCharacterAnimRules::PistolReloadAnimPath;
		}
		else if (Def.Id.Equals(TEXT("assault_rifle"), ESearchCase::IgnoreCase))
		{
			MeshPath = OutpostCharacterAnimRules::RifleMeshPath;
			FirePath = OutpostCharacterAnimRules::RifleFireAnimPath;
			ReloadPath = OutpostCharacterAnimRules::RifleReloadAnimPath;
		}
	}

	LoadedAmmoFillParamNames[SlotIndex] = Def.Model.AmmoMaterialParam.IsEmpty()
		? FName(TEXT("Fill"))
		: FName(*Def.Model.AmmoMaterialParam);

	USkeletalMesh* WepMesh = !MeshPath.IsEmpty()
		? OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(*MeshPath)
		: nullptr;

	if (!WepMesh)
	{
		// Graceful placeholder fallback when a weapon's FBX/uasset has not been imported yet (e.g. Patience / Schleuse).
		if (RealWeaponMeshes[SlotIndex])
		{
			RealWeaponMeshes[SlotIndex]->SetVisibility(false, true);
			RealWeaponMeshes[SlotIndex]->DestroyComponent();
			RealWeaponMeshes[SlotIndex] = nullptr;
		}
		RealWeaponFireAnims[SlotIndex] = nullptr;
		RealWeaponReloadAnims[SlotIndex] = nullptr;
		AmmoFillMaterials[SlotIndex] = nullptr;
		ClearStoryMarksForSlot(SlotIndex);
		return;
	}

	USkeletalMeshComponent* Comp = RealWeaponMeshes[SlotIndex].Get();
	if (!Comp)
	{
		Comp = NewObject<USkeletalMeshComponent>(this);
		Comp->SetupAttachment(Hand);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Comp->RegisterComponent();
		RealWeaponMeshes[SlotIndex] = Comp;
	}
	Comp->SetSkeletalMesh(WepMesh, true);
	Comp->GlobalAnimRateScale = 1.f;

	RealWeaponFireAnims[SlotIndex] = !FirePath.IsEmpty()
		? OutpostEnemyAnimRules::TryLoadOptionalAsset<UAnimSequence>(*FirePath)
		: nullptr;
	RealWeaponReloadAnims[SlotIndex] = !ReloadPath.IsEmpty()
		? OutpostEnemyAnimRules::TryLoadOptionalAsset<UAnimSequence>(*ReloadPath)
		: nullptr;

	AmmoFillMaterials[SlotIndex] = nullptr;
	ClearStoryMarksForSlot(SlotIndex);

	const bool bHasStoryMarks = (Def.Model.StoryMarksStart > 0 || Def.Model.StoryMarksAfterStory > 0);
	const TArray<FName> SlotNames = Comp->GetMaterialSlotNames();
	const int32 WepMatCount = Comp->GetNumMaterials();
	UMaterialInterface* FallbackStockBaseMat = nullptr;

	for (int32 m = 0; m < WepMatCount; ++m)
	{
		const FName SlotName = SlotNames.IsValidIndex(m) ? SlotNames[m] : NAME_None;
		const FString SlotStr = SlotName.ToString();
		if (!AmmoFillMaterials[SlotIndex] && SlotStr.Contains(TEXT("Ammo"), ESearchCase::IgnoreCase))
		{
			AmmoFillMaterials[SlotIndex] = Comp->CreateAndSetMaterialInstanceDynamic(m);
			continue;
		}
		if (!bHasStoryMarks)
		{
			continue;
		}
		// Optional material-swap fallback ONLY when an explicit hidden replacement material slot is configured.
		// Masked materials like M_Patience_Eighth (Patience.json a81f9be, opacity_mask "StoryMarks > 7.5")
		// stay bound as a Dynamic Material Instance and hide/show purely via the StoryMarks scalar parameter!
		if (!Def.Model.StoryMarksHiddenMaterialSlot.IsEmpty()
			&& SlotStr.Equals(Def.Model.StoryMarksHiddenMaterialSlot, ESearchCase::IgnoreCase))
		{
			FallbackStockBaseMat = Comp->GetMaterial(m);
		}

		// Supports BOTH art variants seamlessly:
		// (A) masked dedicated slot (M_Patience_Eighth: StoryMarks = 7 -> hidden, 8 -> visible; optional explicit hidden material swap),
		// (B) mask parameters on stock/mark/service material slots (StoryMarks = 7/8, StoryMark8 = 0/1).
		if (OutpostCharacterAnimRules::IsEighthStoryMarkMaterialSlot(SlotName, Def.Model.StoryMarksMaterialSlot))
		{
			UMaterialInstanceDynamic* Mid = Comp->CreateAndSetMaterialInstanceDynamic(m);
			EighthMarkSlotIndexPerWeapon[SlotIndex] = m;
			EighthMarkVisibleMaterialPerWeapon[SlotIndex] = Mid ? static_cast<UMaterialInterface*>(Mid) : Comp->GetMaterial(m);
			if (Mid)
			{
				const float InitMarks = static_cast<float>(FMath::Max(1, Def.Model.StoryMarksStart));
				const FName InitParam = Def.Model.StoryMarksParam.IsEmpty() ? FName(TEXT("StoryMarks")) : FName(*Def.Model.StoryMarksParam);
				Mid->SetScalarParameterValue(InitParam, InitMarks);
				Mid->SetScalarParameterValue(Def.Model.StoryMark8Param.IsEmpty() ? FName(TEXT("StoryMark8")) : FName(*Def.Model.StoryMark8Param), 0.f);
				StoryMarksMaterials.Add(Mid);
				StoryMarksMaterialOwnerSlot.Add(SlotIndex);
			}
		}
		else if (OutpostCharacterAnimRules::IsStoryMarkMaskCandidateSlot(SlotName, Def.Model.StoryMarksMaterialSlot))
		{
			if (UMaterialInstanceDynamic* Mid = Comp->CreateAndSetMaterialInstanceDynamic(m))
			{
				StoryMarksMaterials.Add(Mid);
				StoryMarksMaterialOwnerSlot.Add(SlotIndex);
			}
		}
	}
	if (bHasStoryMarks && EighthMarkSlotIndexPerWeapon[SlotIndex] != INDEX_NONE)
	{
		EighthMarkHiddenMaterialPerWeapon[SlotIndex] = FallbackStockBaseMat;
	}

	if (WeaponModels.IsValidIndex(SlotIndex) && WeaponModels[SlotIndex])
	{
		WeaponModels[SlotIndex]->SetVisibility(false, true);
	}
}

int32 AOutpostCharacter::GetActiveWeaponStoryMarkCount() const
{
	const FOutpostWeaponDef& Def = Weapon();
	if (Def.Model.StoryMarksStart <= 0 && Def.Model.StoryMarksAfterStory <= 0)
	{
		return 0;
	}
	const FGameplayTag H7DoneTag = FGameplayTag::RequestGameplayTag(FName(TEXT("World.H7.WaveDefeated")), false);
	bool bAfterH7Story = false;
	if (H7DoneTag.IsValid())
	{
		if (const AOutpostQuestState* QS = AOutpostQuestState::Find(GetWorld()))
		{
			bAfterH7Story = QS->GetWorldTags().HasTag(H7DoneTag);
		}
		else if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(GetWorld()))
		{
			bAfterH7Story = QuestSys->GetWorldTags().HasTag(H7DoneTag);
		}
	}
	return bAfterH7Story
		? FMath::Max(Def.Model.StoryMarksStart, Def.Model.StoryMarksAfterStory)
		: Def.Model.StoryMarksStart;
}

void AOutpostCharacter::RefreshCharacterArmorModules(const FString& ArmorSetId)
{
	USkeletalMeshComponent* Leader = GetMesh();
	if (!Leader || GetNetMode() == NM_DedicatedServer || ArmorSetId == ActiveArmorVisualSetId)
	{
		return;
	}
	ActiveArmorVisualSetId = ArmorSetId;
	const FOutpostCharacterAppearanceConfig Cfg = OutpostCharacterAnimRules::BuildPlayerAppearanceConfig(ArmorSetId);
	constexpr int32 SlotCount = static_cast<int32>(EOutpostCharacterArmorSlot::Count);
	if (ArmorSlotMeshes.Num() < SlotCount)
	{
		ArmorSlotMeshes.SetNumZeroed(SlotCount);
	}
	if (BaseBodySlotMeshes.Num() < SlotCount)
	{
		BaseBodySlotMeshes.SetNumZeroed(SlotCount);
	}

	static const TCHAR* BasePaths[5] = {
		TEXT("/Game/Characters/Spare/Modules/SK_Spare_Head.SK_Spare_Head"),
		TEXT("/Game/Characters/Spare/Modules/SK_Spare_Torso.SK_Spare_Torso"),
		TEXT("/Game/Characters/Spare/Modules/SK_Spare_Hands.SK_Spare_Hands"),
		TEXT("/Game/Characters/Spare/Modules/SK_Spare_Hips.SK_Spare_Hips"),
		TEXT("/Game/Characters/Spare/Modules/SK_Spare_Feet.SK_Spare_Feet"),
	};

	auto EnsureFollowerMesh = [this, Leader](TObjectPtr<USkeletalMeshComponent>& SlotComp, USkeletalMesh* MeshAsset)
	{
		if (!MeshAsset)
		{
			if (SlotComp)
			{
				SlotComp->SetVisibility(false);
			}
			return;
		}
		if (!SlotComp)
		{
			SlotComp = NewObject<USkeletalMeshComponent>(this);
			SlotComp->SetupAttachment(Leader);
			SlotComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SlotComp->SetGenerateOverlapEvents(false);
			SlotComp->SetCanEverAffectNavigation(false);
			SlotComp->RegisterComponent();
		}
		SlotComp->SetSkeletalMesh(MeshAsset, true);
		SlotComp->SetLeaderPoseComponent(Leader);
		SlotComp->SetVisibility(true);
	};

	int32 LoadedModuleCount = 0;
	for (int32 i = 0; i < SlotCount; ++i)
	{
		const EOutpostCharacterArmorSlot Slot = static_cast<EOutpostCharacterArmorSlot>(i);
		USkeletalMesh* ArmorAsset = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(Cfg.ArmorSlotMeshPaths[i]);
		EnsureFollowerMesh(ArmorSlotMeshes[i], ArmorAsset);
		if (ArmorAsset)
		{
			++LoadedModuleCount;
		}

		const bool bHideBase = ArmorAsset && OutpostCharacterAnimRules::ShouldHideBaseBodyPartForSlot(Slot, Cfg.ArmorSlotMeshPaths[i]);
		USkeletalMesh* BaseAsset = bHideBase ? nullptr : OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(BasePaths[i]);
		EnsureFollowerMesh(BaseBodySlotMeshes[i], BaseAsset);
		if (BaseAsset)
		{
			++LoadedModuleCount;
		}
	}

	// Finding 3: SK_Spare already carries a full armored suit. When modular armor/body parts are loaded,
	// keep the leader mesh driving pose/bones invisibly (never render double geometry or double shadows!).
	bHasModularArmorMeshes = (LoadedModuleCount > 0);
	Leader->SetRenderInMainPass(!bHasModularArmorMeshes);
	Leader->SetRenderInDepthPass(!bHasModularArmorMeshes);
	Leader->SetCastShadow(!bHasModularArmorMeshes);
	Leader->VisibilityBasedAnimTickOption = bHasModularArmorMeshes
		? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
		: EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AOutpostCharacter::PlayRealWeaponAnim(int32 SlotIndex, bool bReload)
{
	if (GetNetMode() == NM_DedicatedServer || !RealWeaponMeshes.IsValidIndex(SlotIndex) || !RealWeaponMeshes[SlotIndex])
	{
		return;
	}
	UAnimSequence* Seq = bReload
		? (RealWeaponReloadAnims.IsValidIndex(SlotIndex) ? RealWeaponReloadAnims[SlotIndex].Get() : nullptr)
		: (RealWeaponFireAnims.IsValidIndex(SlotIndex) ? RealWeaponFireAnims[SlotIndex].Get() : nullptr);
	if (Seq)
	{
		float PlayRate = 1.f;
		if (bReload)
		{
			// Scale reload clip speed proportionally with H2b / soul reload bonuses so the magazine seats at ReloadInsertAt (e.g. Patience 72% = 2.088s).
			const FOutpostWeaponDef& Def = WeaponForSlot(SlotIndex);
			const float AuthoredSec = Def.Model.ReloadClipSeconds > 0.f ? Def.Model.ReloadClipSeconds : Def.ReloadSeconds;
			const float EffSec = FMath::Max(0.1f, GetEffectiveReloadSecondsForSlot(SlotIndex));
			PlayRate = FMath::Clamp(AuthoredSec / EffSec, 0.25f, 4.f);
		}
		RealWeaponMeshes[SlotIndex]->GlobalAnimRateScale = PlayRate;
		RealWeaponMeshes[SlotIndex]->PlayAnimation(Seq, false);
	}
}

void AOutpostCharacter::UpdateRealCharacterAndWeaponVisuals(bool bOwnEyes, bool bRoll, bool bClimbing, float FirstPersonAimed)
{
	if (bUsingRealCharacterModel)
	{
		if (Body)
		{
			Body->SetVisibility(false, true);
		}
		if (USkeletalMeshComponent* SkelMesh = GetMesh())
		{
			const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.f;
			SkelMesh->SetRelativeLocation(FVector(0.f, 0.f, -Half));
			if (bHasModularArmorMeshes)
			{
				// Keep invisible leader ticking pose/bones; toggle visibility only on the modular follower parts.
				SkelMesh->SetVisibility(true, false);
				for (USkeletalMeshComponent* Comp : ArmorSlotMeshes)
				{
					if (Comp && Comp->GetSkeletalMeshAsset()) { Comp->SetVisibility(!bOwnEyes); }
				}
				for (USkeletalMeshComponent* Comp : BaseBodySlotMeshes)
				{
					if (Comp && Comp->GetSkeletalMeshAsset()) { Comp->SetVisibility(!bOwnEyes); }
				}
				for (USkeletalMeshComponent* Comp : GearSlotMeshes)
				{
					if (Comp && Comp->GetSkeletalMeshAsset()) { Comp->SetVisibility(!bOwnEyes); }
				}
			}
			else
			{
				SkelMesh->SetVisibility(!bOwnEyes, true);
			}
		}
		if (HealthFillMaterial)
		{
			const float MaxHp = FMath::Max(1.f, GetMaxHealth());
			HealthFillMaterial->SetScalarParameterValue(FName(TEXT("Fill")), FMath::Clamp(Health / MaxHp, 0.f, 1.f));
		}
	}

	const bool bHideForSight = IsWeaponHiddenForSightView();
	USkeletalMeshComponent* SkelMesh = bUsingRealCharacterModel ? GetMesh() : nullptr;
	const UOutpostCharacterAnimInstance* AnimInst = SkelMesh ? Cast<UOutpostCharacterAnimInstance>(SkelMesh->GetAnimInstance()) : nullptr;

	// Swap real skeletal weapon mesh automatically whenever the equipped weapon changes (e.g. Carbine <-> Patience <-> Schleuse).
	EnsureRealWeaponModelForSlot(0);
	EnsureRealWeaponModelForSlot(1);

	const int32 StoryMarks = GetActiveWeaponStoryMarkCount();
	for (int32 i = 0; i < RealWeaponMeshes.Num(); ++i)
	{
		USkeletalMeshComponent* Wep = RealWeaponMeshes[i];
		if (!Wep)
		{
			continue;
		}
		const bool bShow = (i == WeaponIndex) && !bRoll && !bClimbing && !bHideForSight;
		Wep->SetVisibility(bShow, true);

		// In 3rd-person with SK_Spare, mount strictly on hand_r via Weapon_R local offset (stand.md);
		// in first-person / sight view, attach to Hand pivot so nothing blocks the sight picture.
		if (SkelMesh && !bOwnEyes)
		{
			if (Wep->GetAttachParent() != SkelMesh || Wep->GetAttachSocketName() != FName(TEXT("hand_r")))
			{
				Wep->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("hand_r")));
			}
			const FTransform Rel = AnimInst
				? AnimInst->GetWeaponRLocalToHandR()
				: OutpostCharacterAnimRules::ComputeSocketLocalToBone(
					OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
					OutpostCharacterAnimRules::GetSpareRestHandRCS());
			Wep->SetRelativeTransform(Rel);
		}
		else if (Hand)
		{
			if (Wep->GetAttachParent() != Hand)
			{
				Wep->AttachToComponent(Hand, FAttachmentTransformRules::KeepRelativeTransform);
			}
			// Keep Hand & ballistic Muzzle() bit-for-bit at accepted 7f5a804 (Z=-15); align visible 1P weapon mesh separately!
			const float VisualAimDropZ = bOwnEyes ? FMath::Lerp(0.f, i == 0 ? -4.f : -1.f, FirstPersonAimed) : 0.f;
			Wep->SetRelativeTransform(FTransform(FQuat::Identity, FVector(0.f, 0.f, VisualAimDropZ)));
		}

		// Update ammo bar glow parameter (default "Fill" = saturate(rounds / capacity)) from live magazine share.
		if (AmmoFillMaterials.IsValidIndex(i) && AmmoFillMaterials[i] && Ammo.IsValidIndex(i))
		{
			const int32 Cap = FMath::Max(1, GetEffectiveMagazineCapacity(i));
			const FName ParamName = LoadedAmmoFillParamNames.IsValidIndex(i) ? LoadedAmmoFillParamNames[i] : FName(TEXT("Fill"));
			AmmoFillMaterials[i]->SetScalarParameterValue(ParamName, FMath::Clamp(static_cast<float>(Ammo[i].Magazine) / static_cast<float>(Cap), 0.f, 1.f));
		}
		// Drive stock story-mark switching (Patience: 7 marks on handover, 8 after H7 story beat):
		// supports both dedicated 8th-notch material slot AND dedicated mask parameters (StoryMarks / StoryMark8).
		if (i == WeaponIndex && StoryMarks > 0)
		{
			const FOutpostWeaponDef& ActiveDef = WeaponForSlot(i);
			bool bShowEighth = false;
			float EighthAlpha = 0.f;
			OutpostCharacterAnimRules::ComputeStoryMarkVisualState(
				StoryMarks,
				ActiveDef.Model.StoryMarksStart,
				ActiveDef.Model.StoryMarksAfterStory,
				bShowEighth,
				EighthAlpha);

			const FName MarksParam = ActiveDef.Model.StoryMarksParam.IsEmpty()
				? FName(TEXT("StoryMarks"))
				: FName(*ActiveDef.Model.StoryMarksParam);
			const FName Mark8Param = ActiveDef.Model.StoryMark8Param.IsEmpty()
				? FName(TEXT("StoryMark8"))
				: FName(*ActiveDef.Model.StoryMark8Param);

			if (EighthMarkSlotIndexPerWeapon.IsValidIndex(i) && EighthMarkSlotIndexPerWeapon[i] != INDEX_NONE)
			{
				const int32 MatSlot = EighthMarkSlotIndexPerWeapon[i];
				UMaterialInterface* TargetMat = bShowEighth
					? (EighthMarkVisibleMaterialPerWeapon.IsValidIndex(i) ? EighthMarkVisibleMaterialPerWeapon[i].Get() : nullptr)
					: (EighthMarkHiddenMaterialPerWeapon.IsValidIndex(i) && EighthMarkHiddenMaterialPerWeapon[i]
						? EighthMarkHiddenMaterialPerWeapon[i].Get()
						: (EighthMarkVisibleMaterialPerWeapon.IsValidIndex(i) ? EighthMarkVisibleMaterialPerWeapon[i].Get() : nullptr));
				if (TargetMat && Wep->GetMaterial(MatSlot) != TargetMat)
				{
					Wep->SetMaterial(MatSlot, TargetMat);
				}
			}

			for (int32 k = 0; k < StoryMarksMaterials.Num(); ++k)
			{
				if (StoryMarksMaterialOwnerSlot.IsValidIndex(k) && StoryMarksMaterialOwnerSlot[k] == i && StoryMarksMaterials[k])
				{
					StoryMarksMaterials[k]->SetScalarParameterValue(MarksParam, static_cast<float>(StoryMarks));
					StoryMarksMaterials[k]->SetScalarParameterValue(Mark8Param, EighthAlpha);
				}
			}
		}
	}
}

UOutpostMovement* AOutpostCharacter::Movement() const
{
	return CastChecked<UOutpostMovement>(GetCharacterMovement());
}

bool AOutpostCharacter::IsDodging() const
{
	return Movement()->IsDodging();
}

bool AOutpostCharacter::IsClimbing() const
{
	return Movement()->IsClimbing();
}

bool AOutpostCharacter::CanMountNearbyLadder() const
{
	if (!IsAlive() || IsClimbing())
	{
		return false;
	}
	const UOutpostLadderSubsystem* Sub = UOutpostLadderSubsystem::Find(this);
	if (!Sub)
	{
		return false;
	}
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.f;
	const FVector ViewForward2D = GetControlRotation().Vector().GetSafeNormal2D();
	EOutpostLadderEntrySide Side = EOutpostLadderEntrySide::None;
	return Sub->FindBestMountLadder(GetActorLocation(), HalfHeight, ViewForward2D, 0.f, true, false, Side) != nullptr;
}

void AOutpostCharacter::Jump()
{
	if (!IsAlive())
	{
		return;
	}
	if (IsClimbing())
	{
		Movement()->RequestLadderDismount();
		return;
	}
	Super::Jump();
}

void AOutpostCharacter::TryUseLadder()
{
	if (!IsAlive())
	{
		return;
	}
	if (IsClimbing() || CanMountNearbyLadder())
	{
		Movement()->RequestLadderUse();
	}
}

float AOutpostCharacter::GetMaxHealth() const
{
	return MaxHealth;
}

float AOutpostCharacter::GetDodgeCharge() const
{
	return Movement()->GetDodgeCharge();
}

EOutpostWeightClass AOutpostCharacter::GetWeightClass() const
{
	if (const AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(this))
	{
		return PS->GetCharacterWeightClass();
	}
	return EOutpostWeightClass::Light;
}

int32 AOutpostCharacter::GetEffectiveMagazineCapacity(int32 Index) const
{
	const FOutpostWeaponDef& Def = WeaponForSlot(Index);
	if (const AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(this))
	{
		// Sidearm is strictly determined by slot index (slot 1), never by weapon name substring ("maschinenpistole").
		const bool bSidearm = (Index == 1);
		if (!bSidearm && !bPatienceUnlocked && PS->GetActiveWeaponDefId(false) == FName(TEXT("patience")))
		{
			return FMath::Max(1, Def.Magazine);
		}
		return PS->GetActiveMagazineCapacity(Def.Magazine, bSidearm);
	}
	return FMath::Max(1, Def.Magazine);
}

float AOutpostCharacter::GetActiveWeaponMoveSpeedScale() const
{
	return FMath::Clamp(Weapon().MoveSpeedScale, 0.4f, 1.2f);
}

float AOutpostCharacter::GetActiveWeaponTurnSpeedScale() const
{
	return FMath::Clamp(Weapon().TurnSpeedScale, 0.35f, 1.2f);
}

float AOutpostCharacter::GetWeaponDamageMultiplierForSlot(int32 SlotIndex) const
{
	const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this);
	const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(this);
	if (!Inv || !Db)
	{
		return 1.f;
	}
	const bool bSidearm = (SlotIndex == 1);
	const FOutpostItemInstance* Item = bSidearm
		? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
		: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
	if (!Item || (Item->BonusStats.IsEmpty() && Item->Attachments.IsEmpty()))
	{
		return 1.f;
	}
	const FOutpostItemDef* ItemDef = Db->FindItem(Item->DefId);
	if (!ItemDef)
	{
		return 1.f;
	}
	const float BaseDmg = ItemDef->BaseStats.FindRef(TEXT("dmg"));
	if (BaseDmg <= KINDA_SMALL_NUMBER)
	{
		return 1.f;
	}
	const FOutpostComputedStats Computed = Db->ComputeItemStats(*Item);
	const float ComputedDmg = Computed.Get(TEXT("dmg"), BaseDmg);
	return FMath::Clamp(ComputedDmg / BaseDmg, 0.5f, 3.0f);
}

float AOutpostCharacter::GetWeaponWeakspotBonusForSlot(int32 SlotIndex) const
{
	const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this);
	const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(this);
	if (!Inv || !Db)
	{
		return 0.f;
	}
	const bool bSidearm = (SlotIndex == 1);
	const FOutpostItemInstance* Item = bSidearm
		? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
		: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
	if (!Item || (Item->BonusStats.IsEmpty() && Item->Attachments.IsEmpty()))
	{
		return 0.f;
	}
	const FOutpostItemDef* ItemDef = Db->FindItem(Item->DefId);
	const float BaseWeak = ItemDef ? ItemDef->BaseStats.FindRef(TEXT("weak")) : 0.f;
	const FOutpostComputedStats Computed = Db->ComputeItemStats(*Item);
	const float DeltaWeak = Computed.Get(TEXT("weak"), BaseWeak) - BaseWeak;
	return FMath::Clamp(DeltaWeak * 0.01f, -0.5f, 1.5f);
}

float AOutpostCharacter::GetWeaponReloadBonusMultiplierForSlot(int32 SlotIndex) const
{
	const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this);
	const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(this);
	if (!Inv || !Db)
	{
		return 1.f;
	}
	const bool bSidearm = (SlotIndex == 1);
	const FOutpostItemInstance* Item = bSidearm
		? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
		: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
	if (!Item || (Item->BonusStats.IsEmpty() && Item->Attachments.IsEmpty()))
	{
		return 1.f;
	}
	const FOutpostItemDef* ItemDef = Db->FindItem(Item->DefId);
	const float BaseReload = ItemDef ? ItemDef->BaseStats.FindRef(TEXT("reload")) : 0.f;
	const FOutpostComputedStats Computed = Db->ComputeItemStats(*Item);
	const float DeltaReload = Computed.Get(TEXT("reload"), BaseReload) - BaseReload;
	return FMath::Clamp(1.f + DeltaReload * 0.01f, 0.5f, 2.0f);
}

float AOutpostCharacter::GetEffectiveReloadSecondsForSlot(int32 SlotIndex) const
{
	const float TotalSpeed = FMath::Clamp(ReloadSpeedMultiplier, 0.25f, 3.f) * GetWeaponReloadBonusMultiplierForSlot(SlotIndex);
	return WeaponForSlot(SlotIndex).ReloadSeconds / FMath::Clamp(TotalSpeed, 0.25f, 4.f);
}

float AOutpostCharacter::GetEffectiveReloadSeconds() const
{
	return GetEffectiveReloadSecondsForSlot(WeaponIndex);
}

void AOutpostCharacter::SetReloadSpeedMultiplier(float InMultiplier)
{
	if (HasAuthority())
	{
		ReloadSpeedMultiplier = FMath::Clamp(InMultiplier, 0.25f, 3.f);
	}
}

void AOutpostCharacter::SetPatienceUnlocked(bool bUnlocked)
{
	if (HasAuthority())
	{
		// Patience item handover belongs exclusively to quest H7 (quests.json ServerGrantQuestItem);
		// never grant a second duplicate copy here.
		const bool bNewlyUnlocked = bUnlocked && !bPatienceUnlocked;
		const bool bChanged = (bPatienceUnlocked != bUnlocked);
		bPatienceUnlocked = bUnlocked;
		if (bNewlyUnlocked)
		{
			// Reload saved Patience ammo cleanly under its real 75-round capacity on unlock.
			bHadEquippedMainWeapon = false;
			CachedMainWeaponDefId = NAME_None;
			CachedMainWeaponInstanceId = 0;
		}
		SyncAmmoWithInventory();
		if (bChanged)
		{
			ForceNetUpdate();
		}
	}
}

void AOutpostCharacter::OnRep_PatienceUnlocked()
{
	if (bPatienceUnlocked)
	{
		bHadEquippedMainWeapon = false;
		CachedMainWeaponDefId = NAME_None;
		CachedMainWeaponInstanceId = 0;
	}
	SyncAmmoWithInventory();
}

void AOutpostCharacter::SetReplicatedLadderCooldownSeconds(float Seconds)
{
	const float Clamped = FMath::Clamp(Seconds, 0.1f, 3.f);
	if (HasAuthority())
	{
		ReplicatedLadderCooldownSeconds = Clamped;
		ForceNetUpdate();
	}
	else
	{
		ReplicatedLadderCooldownSeconds = Clamped;
	}
}

bool AOutpostCharacter::GetLastDamageOrigin(FVector& OutWorldLocation) const
{
	if (!bHasLastDamageOrigin)
	{
		return false;
	}
	OutWorldLocation = LastDamageOrigin;
	return true;
}

float AOutpostCharacter::ComputeRelativeDamageAngleDegrees(const FVector& PlayerPos, float ViewYawDegrees, const FVector& SourcePos)
{
	const FVector Delta = SourcePos - PlayerPos;
	if (Delta.SizeSquared2D() < KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	const float SourceYawDeg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Delta.Y), static_cast<float>(Delta.X)));
	return FRotator::NormalizeAxis(SourceYawDeg - ViewYawDegrees);
}

bool AOutpostCharacter::IsProne() const
{
	return GetLocalRole() == ROLE_SimulatedProxy ? bProneShown && IsCrouched() : Movement()->IsProne();
}

EOutpostAction AOutpostCharacter::CurrentAction() const
{
	if (GetLocalRole() == ROLE_SimulatedProxy)
	{
		return ActionShown;
	}
	return Movement()->IsDodging() ? EOutpostAction::Roll : Movement()->IsSliding() ? EOutpostAction::Slide : EOutpostAction::None;
}

void AOutpostCharacter::Notify(const FString& Text)
{
	Notice = Text;
	NoticeTime = GetWorld()->GetTimeSeconds();
}

FString AOutpostCharacter::GetNotice() const
{
	return GetWorld()->GetTimeSeconds() - NoticeTime < 2.0 ? Notice : FString();
}

void AOutpostCharacter::Landed(const FHitResult& Hit)
{
	// Small steps down stay calm, a full jump or more is felt.
	const float Impact = FMath::GetMappedRangeValueClamped(FVector2D(250.f, 1100.f), FVector2D(0.f, 1.f), -GetVelocity().Z);
	Super::Landed(Hit);
	if (Impact > 0.f && GetNetMode() != NM_DedicatedServer)
	{
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		LandDip = FMath::Max(LandDip, Impact);
		UOutpostAudio::Play(this, TEXT("land"), IsLocallyControlled() ? nullptr : &Feet, 0.35f + 0.5f * Impact, 0.08f);
		OutpostShapes::Splash(GetWorld(), Feet + FVector(0, 0, 6), FVector::UpVector, FLinearColor(0.30f, 0.28f, 0.22f), 3 + FMath::RoundToInt(5 * Impact), 5.f);
	}
}

float AOutpostCharacter::StanceSteadiness() const
{
	return IsProne() ? 0.5f : IsCrouched() ? 0.72f : 1.f;
}

float AOutpostCharacter::NoticeRadius() const
{
	const bool bJustShot = GetWorld()->GetTimeSeconds() - ServerLastShot < 3.0;
	return bJustShot || !IsCrouched() ? 7000.f : IsProne() ? 500.f : 1100.f;
}

void AOutpostCharacter::StandUp()
{
	bProneWanted = false;
}

FName AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName InventoryDefId, bool bSidearm, bool bPatienceUnlocked)
{
	if (bSidearm)
	{
		return FName(TEXT("service_pistol"));
	}
	if (InventoryDefId.IsNone() || InventoryDefId == FName(TEXT("karabiner")))
	{
		// Karabiner keeps the exact accepted assault_rifle stats without any alteration.
		return FName(TEXT("assault_rifle"));
	}
	if (InventoryDefId == FName(TEXT("patience")))
	{
		return bPatienceUnlocked ? FName(TEXT("patience")) : FName(TEXT("assault_rifle"));
	}
	return InventoryDefId;
}

const FOutpostWeaponDef& AOutpostCharacter::WeaponForSlot(int32 SlotIndex) const
{
	const TArray<FOutpostWeaponDef>& Weapons = UOutpostData::Get(this).Weapons();
	const bool bSidearm = (SlotIndex == 1);
	FName EquippedInvDef = NAME_None;
	if (!bSidearm)
	{
		if (const AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(this))
		{
			EquippedInvDef = PS->GetActiveWeaponDefId(false);
		}
	}
	const FName TargetWeaponId = ResolveWeaponDefIdForInventoryItem(EquippedInvDef, bSidearm, bPatienceUnlocked);
	const FString TargetIdStr = TargetWeaponId.ToString();
	for (const FOutpostWeaponDef& Candidate : Weapons)
	{
		if (Candidate.Id.Equals(TargetIdStr, ESearchCase::IgnoreCase))
		{
			return Candidate;
		}
	}
	if (bSidearm)
	{
		return Weapons.IsValidIndex(1) ? Weapons[1] : Weapons[0];
	}
	return Weapons[0];
}

const FOutpostWeaponDef& AOutpostCharacter::Weapon() const
{
	return WeaponForSlot(WeaponIndex);
}

void AOutpostCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
	// Ensure gameplay actions (WASD, Fire, Aim, Sprint, Crouch, Jump, Prone, Dodge, Reload, SwapWeapons, Pistol, Controller)
	// route through UOutpostInputRouter so live rebindings, controller chords, and menu input resets all work cleanly.
	if (IsLocallyControlled())
	{
		BindInputRouter();
	}

	auto Key = [Input](const FKey& K, EInputEvent Event, TFunction<void()> Action)
	{
		FInputKeyBinding Binding(FInputChord(K), Event);
		Binding.KeyDelegate.GetDelegateForManualSet().BindLambda(MoveTemp(Action));
		Binding.bConsumeInput = false;
		Input->KeyBindings.Add(MoveTemp(Binding));
	};

	// Direct test/dev shortcuts only; combat, abilities, weapon swap, and F4 camera shake route exclusively through UOutpostInputRouter.
	Key(EKeys::PageUp, IE_Pressed, [this] { AdjustSensitivityStep(5); });
	Key(EKeys::PageDown, IE_Pressed, [this] { AdjustSensitivityStep(-5); });

	// Route F1/F2/F3 through UOutpostSettings (never ECVF_SetByConsole) so settings menu stays in sync!
	Key(EKeys::F1, IE_Pressed, [this]
	{
		if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
		{
			Settings->MutableData().bVSync = !Settings->GetData().bVSync;
			Settings->ApplyAndSave(true);
			Notify(Settings->GetData().bVSync ? TEXT("V-Sync: an") : TEXT("V-Sync: aus"));
		}
	});
	Key(EKeys::F2, IE_Pressed, [this]
	{
		if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
		{
			Settings->MutableData().bMotionBlur = !Settings->GetData().bMotionBlur;
			Settings->ApplyAndSave(false);
			Notify(Settings->GetData().bMotionBlur ? TEXT("Bewegungsunschärfe: an") : TEXT("Bewegungsunschärfe: aus"));
		}
	});
	Key(EKeys::F3, IE_Pressed, [this]
	{
		if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
		{
			Settings->MutableData().bReducedHitEffects = !Settings->GetData().bReducedHitEffects;
			Settings->ApplyAndSave(false);
			Notify(Settings->GetData().bReducedHitEffects ? TEXT("Treffereffekte: reduziert") : TEXT("Treffereffekte: voll"));
		}
	});
	Key(EKeys::T, IE_Pressed, [this]
	{
		const int32 SightCount = UOutpostData::Get(this).Sights().Num();
		const int32 Cur = CVarSight.GetValueOnGameThread();
		// Cycle test override 0..SightCount-1, then back to -1 (inventory-driven).
		const int32 Next = (Cur < 0) ? 0 : (Cur + 1 < SightCount ? Cur + 1 : -1);
		CVarSight->Set(Next, ECVF_SetByConsole);
		if (CVarView.GetValueOnGameThread() == 0)
		{
			Notify(TEXT("Visiere gibt es in Ansicht 2 und 3, Taste V"));
		}
		else if (Next < 0)
		{
			Notify(FString::Printf(TEXT("Visier aus Inventar: %s"), *Sight().Name));
		}
		else
		{
			Notify(Sight().Name);
		}
	});
	// F10 always saves live progress via UOutpostSessionSubsystem::QuitGame() before exiting!
	Key(EKeys::F10, IE_Pressed, [this]
	{
		if (UOutpostSessionSubsystem* Session = UOutpostSessionSubsystem::Find(this))
		{
			Session->QuitGame();
		}
		else
		{
			UKismetSystemLibrary::QuitGame(this, GetController<APlayerController>(), EQuitPreference::Quit, false);
		}
	});
}

void AOutpostCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Keep OutpostEnemyRules::SerumProtectedTag strictly synchronized with the 3 s post-revive timer.
	if (!IsSpawnProtected() && Tags.Contains(OutpostEnemyRules::SerumProtectedTag))
	{
		Tags.Remove(OutpostEnemyRules::SerumProtectedTag);
	}
	if (IsLocallyControlled())
	{
		APlayerController* Player = GetController<APlayerController>();
		if (Player && IsDowned())
		{
			TickDroneControls(Player, DeltaSeconds);
			PushDeathUiState();
		}
		else if (Player && IsAlive())
		{
			if (IsSpawnProtected() || bPushedActiveDeathUi)
			{
				PushDeathUiState();
			}
			TickTeammateReviveAttempt(Player, DeltaSeconds);
			const UOutpostInputRouter* Router = UOutpostInputRouter::Get(this);
			const UOutpostSettings* Settings = UOutpostSettings::Get(this);

			const float Zoom = Camera->FieldOfView / HipFov;
			FRotator View = Player->GetControlRotation();
			if (!Player->IsLookInputIgnored())
			{
				float MouseX = 0.f, MouseY = 0.f;
				Player->GetInputMouseDelta(MouseX, MouseY);
				float EffMouseSens = Sensitivity;
				float EffStickSens = 140.f;
				bool bInvertY = false;
				if (Settings)
				{
					const FOutpostSettingsData& SD = Settings->GetData();
					EffMouseSens = OutpostSettingsRules::MouseSliderToScale(bAim ? SD.MouseAimSensitivity : SD.MouseSensitivity);
					EffStickSens = OutpostSettingsRules::MouseSliderToScale(bAim ? SD.StickAimSensitivity : SD.StickSensitivity) * 140.f;
					bInvertY = SD.bInvertMouseY;
				}
				const float TurnScale = GetActiveWeaponTurnSpeedScale();
				const float SignedMouseY = bInvertY ? -MouseY : MouseY;
				View.Yaw += MouseX * EffMouseSens * Zoom * TurnScale;
				View.Pitch = FMath::ClampAngle(View.Pitch + SignedMouseY * EffMouseSens * Zoom * TurnScale, -80.f, 80.f);

				if (Router)
				{
					const FVector2f LookStick = Router->GetLookStick();
					if (!LookStick.IsNearlyZero())
					{
						const float SignedStickY = bInvertY ? -LookStick.Y : LookStick.Y;
						View.Yaw += LookStick.X * EffStickSens * Zoom * TurnScale * DeltaSeconds;
						View.Pitch = FMath::ClampAngle(View.Pitch + SignedStickY * EffStickSens * Zoom * TurnScale * DeltaSeconds, -80.f, 80.f);
					}
				}
				Player->SetControlRotation(View);
				// Pulling the mouse down against the recoil uses up what would return on its own.
				if (SignedMouseY < 0.f)
				{
					RecoilToReturn.X = FMath::Max(0.f, RecoilToReturn.X + SignedMouseY * EffMouseSens * Zoom * TurnScale);
				}
			}

			const FVector2f CombinedMove = Router ? Router->GetCombinedMoveInput() : FVector2f(static_cast<float>(MoveInput.X), static_cast<float>(MoveInput.Y));
			float ForwardInput = 0.f;
			float RightInput = 0.f;
			if (!Player->IsMoveInputIgnored())
			{
				ExtractMoveAxes(CombinedMove, ForwardInput, RightInput);
			}
			Movement()->SetClimbInput(ForwardInput);
			if (IsClimbing())
			{
				StopFire();
				CancelReload();
				bAim = false;
				bSprint = false;
				bCrouchHeld = false;
				bProneWanted = false;
				Movement()->SetAiming(false);
				Movement()->SetSprinting(false);
				Movement()->SetStance(false, false);
			}
			else
			{
				const FRotator Yaw(0, View.Yaw, 0);
				AddMovementInput(Yaw.Vector(), ForwardInput);
				AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), RightInput);
				if (CVarAutopilot.GetValueOnGameThread())
				{
					Autopilot(DeltaSeconds);
				}
				if (Settings && !Settings->GetData().bHoldToSprint && bSprint && (ForwardInput <= 0.05f || bTrigger || bCrouchHeld))
				{
					bSprint = false;
				}
				Movement()->SetAiming(bAim && !IsReloading());
				Movement()->SetSprinting(bSprint && ForwardInput > 0.f && !bTrigger && !bCrouchHeld);
				Movement()->SetStance(bCrouchHeld, bProneWanted);
			}
			UpdateSight(DeltaSeconds);
			UpdateWeapon(DeltaSeconds);
			UpdateRecoil(DeltaSeconds);
		}
	}
	else if (HasAuthority() && IsAlive() && Health < MaxHealth && GetWorld()->GetTimeSeconds() - HurtTime > 4.0)
	{
		Health = FMath::Min(MaxHealth, Health + 20.f * DeltaSeconds);
	}
	if (HasAuthority() && IsLocallyControlled() && IsAlive() && Health < MaxHealth && GetWorld()->GetTimeSeconds() - HurtTime > 4.0)
	{
		Health = FMath::Min(MaxHealth, Health + 20.f * DeltaSeconds);
	}
	if (HasAuthority())
	{
		bProneShown = Movement()->IsProne();
		bAimShown = Movement()->IsAiming();
		const EOutpostAction NewAction = Movement()->IsDodging() ? EOutpostAction::Roll : Movement()->IsSliding() ? EOutpostAction::Slide : EOutpostAction::None;
		if (NewAction != ActionShown)
		{
			ActionShown = NewAction;
			if (NewAction != EOutpostAction::None)
			{
				const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
				ReplicatedActionStartServerTime = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
			}
		}
		if (bReloadShown && !bServerReloadPending)
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
			if (Now - ServerReloadStartTime >= static_cast<double>(GetEffectiveReloadSeconds()))
			{
				bReloadShown = false;
			}
		}
		FlushPendingSwapShot();
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateVisuals(DeltaSeconds);
	}
}

void AOutpostCharacter::Autopilot(float DeltaSeconds)
{
	AOutpostEnemy* Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (It->IsAlive() && !It->IsInvulnerable() && Distance < Best)
		{
			Best = Distance;
			Target = *It;
		}
	}
	const bool bHoldFire = CVarAutopilot.GetValueOnGameThread() == 2;
	bTrigger = Target != nullptr && !bHoldFire;
	bAim = CVarAutopilotAim.GetValueOnGameThread() == 1;
	bCrouchHeld = CVarAutopilotStance.GetValueOnGameThread() == 1;
	bProneWanted = CVarAutopilotStance.GetValueOnGameThread() == 2;
	if (Target && Controller && !bHoldFire)
	{
		Controller->SetControlRotation((Target->GetActorLocation() - Camera->GetComponentLocation()).Rotation());
		AddMovementInput(GetActorRightVector(), FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f));
		if (Best < FMath::Square(220.f) && Movement()->CanDodge())
		{
			Dodge();
		}
	}
}

void AOutpostCharacter::StartFire()
{
	if (!IsAlive() || IsClimbing())
	{
		bTrigger = false;
		return;
	}
	if (WeaponIndex == 0 && !HasEquippedMainWeapon())
	{
		SyncAmmoWithInventory();
		if (WeaponIndex == 0)
		{
			bTrigger = false;
			return;
		}
	}
	bTrigger = true;
	if (GetMagazine() == 0 && !IsReloading())
	{
		UOutpostAudio::Play(this, TEXT("empty"), nullptr, 0.7f);
		StartReload();
	}
	// A click must never wait for the cadence of an earlier burst, only for this weapon's own interval.
	NextShot = FMath::Max(NextShot, LastShot + ComputeEffectiveShotInterval(Weapon(), BurstShots));
}

bool AOutpostCharacter::CanShoot() const
{
	if (WeaponIndex == 0 && !HasEquippedMainWeapon())
	{
		return false;
	}
	return IsAlive() && !IsClimbing() && !IsReloading() && !IsDodging() && GetMagazine() > 0;
}

void AOutpostCharacter::FireOnceForTest()
{
	SyncAmmoWithInventory();
	if (CanShoot())
	{
		Shoot();
	}
}

void AOutpostCharacter::ServerSelectWeaponForTest(uint8 Index, uint16 SwapSeq)
{
	ServerSelectWeapon_Implementation(Index, SwapSeq);
}

void AOutpostCharacter::ServerShootForTest(uint8 Index, const FVector& End, uint16 SwapSeq)
{
	ServerShoot_Implementation(Index, SwapSeq, FVector_NetQuantize(End), nullptr, 0, 0);
}

void AOutpostCharacter::SimulateClientRejectionSyncForTest(uint16 AuthoritativeSeq, uint16 RejectedClientSeq)
{
	ClientSyncWeaponSwapSeq_Implementation(AuthoritativeSeq, RejectedClientSeq);
}

void AOutpostCharacter::UpdateWeapon(float DeltaSeconds)
{
	const FOutpostWeaponDef& Def = Weapon();
	const double Now = GetWorld()->GetTimeSeconds();

	if (IsReloading())
	{
		const float EffectiveReload = GetEffectiveReloadSeconds();
		ReloadTime += DeltaSeconds;
		if (!bMagazineIn && ReloadTime >= EffectiveReload * Def.ReloadInsertAt)
		{
			InsertMagazine();
		}
		if (ReloadTime >= EffectiveReload)
		{
			ReloadTime = -1.f;
			UOutpostAudio::PlayReloadStep(this, 2);
		}
	}

	if (!bTrigger || !CanShoot())
	{
		if (Now - LastShot > 0.25)
		{
			BurstShots = 0;
		}
		return;
	}
	// Keeps the exact rate of fire even when a frame takes longer than one shot.
	const int32 ShotsDue = Def.ComputeDueShots(Now, DeltaSeconds, NextShot, LastShot, GetMagazine());
	for (int32 i = 0; i < ShotsDue && CanShoot(); ++i)
	{
		const int32 PriorBurst = BurstShots;
		Shoot();
		// Apply shared spin-up interval (matches server ConsumeServerShotCredit).
		const float EffInterval = ComputeEffectiveShotInterval(Def, PriorBurst);
		const float BaseInterval = Def.ShotInterval();
		if (EffInterval > BaseInterval + KINDA_SMALL_NUMBER)
		{
			NextShot += static_cast<double>(EffInterval - BaseInterval);
			break;
		}
	}
	if (ShotsDue > 0 && !Def.Automatic)
	{
		bTrigger = false;
	}
	if (GetMagazine() == 0)
	{
		StartReload();
	}
}

float AOutpostCharacter::CurrentSpread() const
{
	const FOutpostWeaponDef& Def = Weapon();
	// Exact accepted 7f5a804 formula (OutpostCharacter.cpp:411-413): Aimed is unclamped in Moving
	// and clamped ONLY inside FMath::Lerp, so 100 deg first-person sprint yields 1.6786x instead of 1.500x.
	const float CurrentFov = Camera ? Camera->FieldOfView : HipFov;
	const float Aimed = FMath::GetRangePct(HipFov, AimFov, CurrentFov);
	const float Moving = 1.f + 0.5f * FMath::Min(1.f, GetVelocity().Size2D() / 572.f) * (1.f - Aimed);
	return FMath::Lerp(Def.SpreadHipDegrees, Def.SpreadAimDegrees, FMath::Clamp(Aimed, 0.f, 1.f)) * Moving * StanceSteadiness();
}

FVector AOutpostCharacter::Muzzle() const
{
	return Hand->GetComponentTransform().TransformPosition(FVector(WeaponIndex == 0 ? 92.f : 44.f, 0, 7));
}

FVector AOutpostCharacter::GetVisualMuzzleLocation() const
{
	// Finding 8 + Point 4: Visual muzzle flash & tracer originate at the active weapon's data-driven muzzle_cm,
	// while ballistic Shoot() / Muzzle() remain bit-for-bit identical to accepted 7f5a804!
	if (RealWeaponMeshes.IsValidIndex(WeaponIndex))
	{
		if (const USkeletalMeshComponent* Wep = RealWeaponMeshes[WeaponIndex]; Wep && Wep->IsVisible())
		{
			const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
			return Wep->GetComponentTransform().TransformPosition(Pose.MuzzleLocal);
		}
	}
	return Muzzle();
}

void AOutpostCharacter::GetVisualMuzzleLocations(TArray<FVector>& OutMuzzles) const
{
	OutMuzzles.Reset();
	const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
	if (Pose.bHasDualVisualMuzzles)
	{
		if (RealWeaponMeshes.IsValidIndex(WeaponIndex))
		{
			if (const USkeletalMeshComponent* Wep = RealWeaponMeshes[WeaponIndex]; Wep && Wep->IsVisible())
			{
				const FTransform WepXf = Wep->GetComponentTransform();
				OutMuzzles.Add(WepXf.TransformPosition(Pose.MuzzleLeftLocal));
				OutMuzzles.Add(WepXf.TransformPosition(Pose.MuzzleRightLocal));
				return;
			}
		}
		// Placeholder fallback preserves exact L/R barrel separation around central Muzzle().
		const FVector Center = Muzzle();
		const FVector Right = Hand ? Hand->GetRightVector() : GetActorRightVector();
		const float HalfSepY = 0.5f * static_cast<float>(FMath::Abs(Pose.MuzzleRightLocal.Y - Pose.MuzzleLeftLocal.Y));
		OutMuzzles.Add(Center - Right * HalfSepY);
		OutMuzzles.Add(Center + Right * HalfSepY);
		return;
	}
	OutMuzzles.Add(GetVisualMuzzleLocation());
}

FVector AOutpostCharacter::GetActiveWeaponEjectWorldLocation() const
{
	const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
	if (RealWeaponMeshes.IsValidIndex(WeaponIndex))
	{
		if (const USkeletalMeshComponent* Wep = RealWeaponMeshes[WeaponIndex]; Wep && Wep->IsVisible())
		{
			return Wep->GetComponentTransform().TransformPosition(Pose.EjectLocal);
		}
	}
	return Hand
		? Hand->GetComponentTransform().TransformPosition(Pose.EjectLocal.IsNearlyZero() ? FVector(10.f, 5.f, 6.f) : Pose.EjectLocal)
		: Muzzle();
}

float AOutpostCharacter::GetVisualShotElapsedSeconds() const
{
	const UWorld* World = GetWorld();
	if (!World || LastVisualShotWorldTime < 0.0)
	{
		return -1.f;
	}
	return static_cast<float>(World->GetTimeSeconds() - LastVisualShotWorldTime);
}

static bool ReadWeaponBoneDeltaCm(const USkeletalMeshComponent* Wep, FName BoneName, FVector& OutDeltaCm)
{
	OutDeltaCm = FVector::ZeroVector;
	if (!Wep || !Wep->IsVisible() || BoneName.IsNone() || BoneName == FName(TEXT("root")))
	{
		return false;
	}
	const USkeletalMesh* Asset = Wep->GetSkeletalMeshAsset();
	if (!Asset)
	{
		return false;
	}
	const int32 BoneIdx = Wep->GetBoneIndex(BoneName);
	if (BoneIdx == INDEX_NONE)
	{
		return false;
	}
	const FReferenceSkeleton& RefSkel = Asset->GetRefSkeleton();
	const TArray<FTransform>& RefPoses = RefSkel.GetRefBonePose();
	if (!RefPoses.IsValidIndex(BoneIdx))
	{
		return false;
	}
	FTransform RefCS = FTransform::Identity;
	int32 Cur = BoneIdx;
	while (Cur != INDEX_NONE && RefPoses.IsValidIndex(Cur))
	{
		RefCS = RefCS * RefPoses[Cur];
		Cur = RefSkel.GetParentIndex(Cur);
	}
	const FTransform LiveCS = Wep->GetBoneTransform(BoneIdx, FTransform::Identity);
	OutDeltaCm = LiveCS.GetLocation() - RefCS.GetLocation();
	return true;
}

bool AOutpostCharacter::GetActiveWeaponForegripLiveOffsetCm(FVector& OutDeltaCm) const
{
	OutDeltaCm = FVector::ZeroVector;
	if (!RealWeaponMeshes.IsValidIndex(WeaponIndex))
	{
		return false;
	}
	const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
	return ReadWeaponBoneDeltaCm(RealWeaponMeshes[WeaponIndex].Get(), Pose.ForegripBone, OutDeltaCm);
}

bool AOutpostCharacter::GetActiveWeaponMagazineLiveOffsetCm(FVector& OutDeltaCm) const
{
	OutDeltaCm = FVector::ZeroVector;
	if (!RealWeaponMeshes.IsValidIndex(WeaponIndex))
	{
		return false;
	}
	const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
	return ReadWeaponBoneDeltaCm(RealWeaponMeshes[WeaponIndex].Get(), Pose.MagazineBone, OutDeltaCm);
}

void AOutpostCharacter::Shoot()
{
	const FOutpostWeaponDef& Def = Weapon();
	Ammo[WeaponIndex].Magazine--;
	SaveAmmoToInstanceCache(WeaponIndex);

	const FVector Eye = Camera->GetComponentLocation();
	const FVector AimDir = Controller ? Controller->GetControlRotation().Vector() : GetActorForwardVector();
	const FVector Direction = FMath::VRandCone(AimDir, FMath::DegreesToRadians(CurrentSpread()));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostShot), false, this);
	// Start beside the player, not at the camera, so nothing behind the player can be hit.
	const FVector Start = Eye + Direction * FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - Eye, Direction));
	FVector End = Start + Direction * Def.RangeMeters * 100.f;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, OUTPOST_WEAPON_TRACE, Query))
	{
		End = Hit.ImpactPoint;
		FHitResult Blocked;
		if (GetWorld()->LineTraceSingleByChannel(Blocked, Muzzle(), End + Direction * 2.f, OUTPOST_WEAPON_TRACE, Query))
		{
			Hit = Blocked;
			End = Hit.ImpactPoint;
		}
	}

	AOutpostEnemy* Enemy = Cast<AOutpostEnemy>(Hit.GetActor());
	const int32 Part = Enemy ? Enemy->FindPart(Hit.GetComponent()) : INDEX_NONE;
	if (Part != INDEX_NONE)
	{
		const bool bWasAlive = Enemy->IsAlive();
		const bool bWeak = Enemy->IsWeakspot(Part);
		const float EffectiveDmg = Def.Damage * GetWeaponDamageMultiplierForSlot(WeaponIndex);
		const float EffectiveWeakMult = Def.WeakspotMultiplier + GetWeaponWeakspotBonusForSlot(WeaponIndex);
		const bool bKill = Enemy->ShowHit(Part, End, Direction, EffectiveDmg * (bWeak ? EffectiveWeakMult : 1.f));
		if (bWasAlive)
		{
			HitMark = bKill ? EOutpostHitMark::Kill : bWeak ? EOutpostHitMark::Weakspot : EOutpostHitMark::Hit;
			HitMarkTime = GetWorld()->GetTimeSeconds();
			const EOutpostHitSurface Surface = bWeak
				? EOutpostHitSurface::Weakspot
				: (Part >= AOutpostEnemy::FirstPlate ? EOutpostHitSurface::Armor : EOutpostHitSurface::Flesh);
			UOutpostAudio::PlayHitFeedback(this, Surface, bKill);
		}
	}
	else if (Hit.bBlockingHit)
	{
		OutpostShapes::Splash(GetWorld(), End, Hit.ImpactNormal, FLinearColor(0.35f, 0.33f, 0.30f), 3, 3.5f);
	}

	ShowShot(End);

	const float Pitch = Def.RecoilPitch.IsEmpty() ? 0.f : Def.RecoilPitch[FMath::Min(BurstShots, Def.RecoilPitch.Num() - 1)];
	const float Yaw = Def.RecoilYaw.IsEmpty() ? 0.f : Def.RecoilYaw[BurstShots % Def.RecoilYaw.Num()];
	RecoilPending += FVector2D(Pitch, Yaw) * (bAim ? 0.75f : 1.f) * StanceSteadiness();
	BurstShots++;

	ServerShoot(WeaponIndex, ClientWeaponSwapSeq, End, Part != INDEX_NONE ? Enemy : nullptr, Part != INDEX_NONE ? Part : 0, Enemy ? Enemy->GetGeneration() : 0);
}

void AOutpostCharacter::ShowShot(const FVector& End)
{
	const FVector From = GetVisualMuzzleLocation();
	TArray<FVector> VisualMuzzles;
	GetVisualMuzzleLocations(VisualMuzzles);
	Kick = 1.f;
	Jolt = 1.f;
	JoltSide = -JoltSide;
	if (const UWorld* World = GetWorld())
	{
		const double Now = World->GetTimeSeconds();
		LastVisualShotWorldTime = Now;
		const FOutpostWeaponPoseParams Pose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Weapon(), WeaponIndex == 1);
		if (Pose.FireEjectSeconds > 0.f && !Pose.EjectLocal.IsNearlyZero())
		{
			bPendingVisualEject = true;
			PendingVisualEjectTime = Now + static_cast<double>(Pose.FireEjectSeconds);
			PendingVisualEjectSlot = WeaponIndex;
		}
	}
	if (Flash)
	{
		Flash->SetWorldLocation(From);
		Flash->SetIntensity(9000.f);
	}
	PlayRealWeaponAnim(WeaponIndex, false);
	for (const FVector& MuzzlePos : VisualMuzzles)
	{
		OutpostShapes::Tracer(GetWorld(), MuzzlePos, End);
	}
	UOutpostAudio::PlayWeaponShot(
		this,
		Weapon().Sound,
		FName(*Weapon().Id),
		IsLocallyControlled() ? EOutpostShotSourceKind::OwnPlayer : EOutpostShotSourceKind::OtherPlayer,
		&From,
		0.85f);
}

void AOutpostCharacter::MulticastShot_Implementation(FVector_NetQuantize End)
{
	if (GetNetMode() != NM_DedicatedServer && !IsLocallyControlled() && (WeaponModels.Num() > 0 || RealWeaponMeshes.Num() > 0))
	{
		ShowShot(End);
	}
}

void AOutpostCharacter::ServerShoot_Implementation(uint8 Index, uint16 SwapSeq, FVector_NetQuantize End, AOutpostEnemy* Enemy, uint8 Part, uint8 EnemyGeneration)
{
	if (!Ammo.IsValidIndex(Index) || !IsAlive() || IsClimbing() || (Index == 0 && !HasEquippedMainWeapon()))
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// Process any due buffered swap shot strictly first, in arrival order, before evaluating a newly arriving shot.
	if (bHasPendingSwapShot && Now + 0.005 >= ServerWeaponSwapReadyTime)
	{
		FlushPendingSwapShot();
	}
	const EOutpostSwapShotDecision Decision = EvaluateServerShotSwapGuard(
		Index, WeaponIndex, SwapSeq, ServerWeaponSwapSeq, Now, ServerWeaponSwapReadyTime, bHasPendingSwapShot);

	if (Decision == EOutpostSwapShotDecision::Reject)
	{
		if (!IsLocallyControlled() && Ammo.IsValidIndex(Index))
		{
			const FAmmo& Count = Ammo[Index];
			ClientAmmo(Index, GetActiveWeaponInstanceId(Index), Count.Magazine, Count.Reserve);
		}
		return;
	}
	if (Decision == EOutpostSwapShotDecision::BufferUntilReady)
	{
		// Finding 1: Buffer this single valid early shot until ServerWeaponSwapReadyTime so jitter never drops honest shots.
		bHasPendingSwapShot = true;
		PendingSwapShot.WeaponIndex = Index;
		PendingSwapShot.SwapSeq = SwapSeq;
		PendingSwapShot.End = End;
		PendingSwapShot.Enemy = Enemy;
		PendingSwapShot.Part = Part;
		PendingSwapShot.EnemyGeneration = EnemyGeneration;
		return;
	}

	ExecuteValidatedServerShot(Index, End, Enemy, Part, EnemyGeneration);
}

void AOutpostCharacter::FlushPendingSwapShot()
{
	if (!HasAuthority() || !bHasPendingSwapShot)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now + 0.005 < ServerWeaponSwapReadyTime)
	{
		return;
	}
	const FPendingSwapShot Shot = PendingSwapShot;
	bHasPendingSwapShot = false;
	if (!IsAlive() || IsClimbing() || Shot.WeaponIndex != WeaponIndex
		|| (Shot.SwapSeq != 0 && ServerWeaponSwapSeq != 0 && Shot.SwapSeq != ServerWeaponSwapSeq))
	{
		return;
	}
	const double EffectiveShotTime = FMath::Min(Now, FMath::Max(ServerWeaponSwapReadyTime, Now - 0.15));
	ExecuteValidatedServerShot(Shot.WeaponIndex, Shot.End, Shot.Enemy.Get(), Shot.Part, Shot.EnemyGeneration, EffectiveShotTime);
}

void AOutpostCharacter::ExecuteValidatedServerShot(uint8 Index, FVector_NetQuantize End, AOutpostEnemy* Enemy, uint8 Part, uint8 EnemyGeneration, double ExplicitShotTime)
{
	if (!Ammo.IsValidIndex(Index) || Index != WeaponIndex || !IsAlive() || IsClimbing() || (Index == 0 && !HasEquippedMainWeapon()))
	{
		return;
	}
	const FOutpostWeaponDef& Def = WeaponForSlot(Index);

	// Server-authoritative shot-rate validator: enforces full interval + Patience spin-up while buffering
	// bundled packets cleanly (and supporting slow sniper/shotgun intervals > 0.5 s).
	const double Now = (ExplicitShotTime >= 0.0) ? ExplicitShotTime : GetWorld()->GetTimeSeconds();
	FAmmo& Count = Ammo[Index];
	const bool bCounted = IsLocallyControlled();
	const bool bHasAmmo = bCounted || Count.Magazine > 0;
	if (!bHasAmmo || !ConsumeServerShotCredit(Def, Now, ServerShotCredit, ServerCreditTime, ServerLastShot, ServerBurstShots, ServerLastRequiredInterval, bServerCreditInitialized, &bServerWeaponSwapCreditPending))
	{
		if (!bCounted)
		{
			ClientAmmo(Index, GetActiveWeaponInstanceId(Index), Count.Magazine, Count.Reserve);
		}
		return;
	}
	// Only accepted shots give the player's position away to sneaking detection.
	bServerReloadPending = false;
	bReloadShown = false;
	if (!bCounted)
	{
		Count.Magazine--;
		SaveAmmoToInstanceCache(Index);
	}
	MulticastShot(End);

	if (!Enemy || Enemy->GetGeneration() != EnemyGeneration || Part >= AOutpostEnemy::NumParts())
	{
		return;
	}
	const bool bCorpseShot = !Enemy->IsAlive();
	if (bCorpseShot && !Enemy->CanBeDismembered())
	{
		return;
	}
	const FVector From = GetActorLocation() + FVector(0, 0, 60);
	const float EnemyScale = Enemy->GetEffectiveScale();
	const float Slack = 250.f * EnemyScale;
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostShotCheck), false, this);
	Query.AddIgnoredActor(Enemy);
	const bool bPlausible = FVector::Dist(From, End) <= Def.RangeMeters * 100.f + 300.f
		&& FVector::Dist(End, Enemy->GetActorLocation()) <= Slack
		&& !GetWorld()->LineTraceSingleByChannel(Wall, From, FVector(End) + FVector(0, 0, 10), ECC_WorldStatic, Query);
	if (!bPlausible)
	{
		UE_LOG(LogTemp, Verbose, TEXT("Shot rejected"));
		return;
	}
	// Server-side hit-zone verification: supports both real skeletal BoneHitZones (6b) and placeholder PartMeshes.
	uint8 ValidatedPart = static_cast<uint8>(AOutpostEnemy::BodyPart);
	const FVector Direction = (End - From).GetSafeNormal();
	if (Part != static_cast<uint8>(AOutpostEnemy::BodyPart))
	{
		if (Enemy->IsUsingRealModel())
		{
			if (Enemy->ValidateReportedShotHit(From, FVector(End), Part, Def.RangeMeters * 100.f))
			{
				ValidatedPart = Part;
			}
		}
		else
		{
			const TArray<TObjectPtr<UStaticMeshComponent>>& PartMeshes = Enemy->GetBossPartMeshes();
			if (PartMeshes.IsValidIndex(Part))
			{
				const UStaticMeshComponent* PartComp = PartMeshes[Part].Get();
				if (PartComp && PartComp->IsVisible())
				{
					const FBoxSphereBounds PartBounds = PartComp->Bounds;
					const FVector RayEnd = FVector(End) + Direction * (40.f * EnemyScale);
					const FVector ClosestOnRay = FMath::ClosestPointOnSegment(PartBounds.Origin, From, RayEnd);
					const float RayDist = static_cast<float>(FVector::Dist(ClosestOnRay, PartBounds.Origin));
					const float BoxDist = static_cast<float>(FMath::Sqrt(PartBounds.GetBox().ComputeSquaredDistanceToPoint(FVector(End))));
					const float SphereTol = static_cast<float>(PartBounds.SphereRadius) + 25.f * EnemyScale;
					const float BoxTol = 30.f * EnemyScale;
					if (RayDist <= SphereTol && BoxDist <= BoxTol)
					{
						ValidatedPart = Part;
					}
				}
			}
		}
	}
	const float EffectiveDmg = Def.Damage * GetWeaponDamageMultiplierForSlot(Index);
	const float EffectiveWeakMult = Def.WeakspotMultiplier + GetWeaponWeakspotBonusForSlot(Index);
	const float Damage = EffectiveDmg * (Enemy->IsWeakspot(ValidatedPart) ? EffectiveWeakMult : 1.f);
	if (bCorpseShot)
	{
		Enemy->ApplyCorpseDamage(ValidatedPart, Damage, Direction);
		return;
	}
	if (Enemy->IsInvulnerable())
	{
		return;
	}
	int64 ShotWeaponInstanceId = 0;
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
	{
		// Sidearm strictly by slot index (1), never by Def.Id substring ("maschinenpistole").
		const bool bIsSidearmShot = (Index == 1);
		const FOutpostItemInstance* ShotItem = bIsSidearmShot
			? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
			: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		if (ShotItem)
		{
			ShotWeaponInstanceId = ShotItem->InstanceId;
		}
	}
	Enemy->MulticastHit(ValidatedPart, End, Direction, this);
	if (Enemy->ApplyHit(ValidatedPart, Damage, Direction, Def.Knockback, this, ShotWeaponInstanceId))
	{
		Kills++;
	}
}

bool AOutpostCharacter::IsServerReloadInsertAllowed(
	bool bAlive,
	bool bReloadPending,
	uint8 PendingIndex,
	uint8 RequestedIndex,
	uint8 ActiveWeaponIndex,
	double ServerNow,
	double ReloadStartTime,
	float EffectiveReloadSeconds,
	float ReloadInsertAtFraction)
{
	if (!bAlive || !bReloadPending || PendingIndex != RequestedIndex || RequestedIndex != ActiveWeaponIndex)
	{
		return false;
	}
	constexpr double LagGraceSeconds = 0.25;
	const double MinElapsed = FMath::Max(0.0, static_cast<double>(EffectiveReloadSeconds * ReloadInsertAtFraction) - LagGraceSeconds);
	return (ServerNow - ReloadStartTime) >= MinElapsed;
}

void AOutpostCharacter::StartReload()
{
	SyncAmmoWithInventory();
	const FAmmo& Count = Ammo[WeaponIndex];
	const int32 MaxMag = GetEffectiveMagazineCapacity(WeaponIndex);
	if (IsReloading() || !IsAlive() || IsClimbing() || Count.Magazine >= MaxMag || Count.Reserve == 0)
	{
		return;
	}
	ReloadTime = 0.f;
	bMagazineIn = false;
	PlayRealWeaponAnim(WeaponIndex, true);
	UOutpostAudio::Play(this, TEXT("mag_out"), nullptr, 0.7f);
	ServerStartReload(WeaponIndex);
}

void AOutpostCharacter::ServerStartReload_Implementation(uint8 Index)
{
	SyncAmmoWithInventory();
	if (!IsAlive() || IsClimbing() || !Ammo.IsValidIndex(Index) || Index != WeaponIndex || (Index == 0 && !HasEquippedMainWeapon()))
	{
		return;
	}
	const FAmmo& Count = Ammo[Index];
	const int32 MaxMag = GetEffectiveMagazineCapacity(Index);
	if (Count.Magazine >= MaxMag || Count.Reserve == 0)
	{
		ClientAmmo(Index, GetActiveWeaponInstanceId(Index), Count.Magazine, Count.Reserve);
		return;
	}
	bServerReloadPending = true;
	bReloadShown = true;
	ServerReloadWeaponIndex = Index;
	ServerReloadStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	ReplicatedReloadStartServerTime = GS ? GS->GetServerWorldTimeSeconds() : ServerReloadStartTime;
}

void AOutpostCharacter::InsertMagazine()
{
	bMagazineIn = true;
	UOutpostAudio::Play(this, TEXT("mag_in"), nullptr, 0.8f);
	if (!HasAuthority())
	{
		FAmmo& Count = Ammo[WeaponIndex];
		const int32 MaxMag = GetEffectiveMagazineCapacity(WeaponIndex);
		const int32 Missing = FMath::Max(0, MaxMag - Count.Magazine);
		const int32 Taken = Count.Reserve < 0 ? Missing : FMath::Min(Missing, Count.Reserve);
		Count.Magazine += Taken;
		Count.Reserve -= Count.Reserve < 0 ? 0 : Taken;
	}
	ServerInsertMagazine(WeaponIndex);
}

void AOutpostCharacter::ServerInsertMagazine_Implementation(uint8 Index)
{
	if (!Ammo.IsValidIndex(Index) || !IsAlive() || IsClimbing() || (Index == 0 && !HasEquippedMainWeapon()))
	{
		return;
	}
	SyncAmmoWithInventory();
	const FOutpostWeaponDef& Def = WeaponForSlot(Index);
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const float EffectiveReload = GetEffectiveReloadSecondsForSlot(Index);
	const float InsertAt = Def.ReloadInsertAt;

	FAmmo& Count = Ammo[Index];
	if (!IsServerReloadInsertAllowed(IsAlive(), bServerReloadPending, ServerReloadWeaponIndex, Index, WeaponIndex, Now, ServerReloadStartTime, EffectiveReload, InsertAt))
	{
		ClientAmmo(Index, GetActiveWeaponInstanceId(Index), Count.Magazine, Count.Reserve);
		return;
	}
	bServerReloadPending = false;
	const int32 MaxMag = GetEffectiveMagazineCapacity(Index);
	const int32 Missing = FMath::Max(0, MaxMag - Count.Magazine);
	const int32 Taken = Count.Reserve < 0 ? Missing : FMath::Min(Missing, Count.Reserve);
	Count.Magazine += Taken;
	Count.Reserve -= Count.Reserve < 0 ? 0 : Taken;
	SaveAmmoToInstanceCache(Index);
}

void AOutpostCharacter::ClientAmmo_Implementation(uint8 Index, int64 WeaponInstanceId, int32 Magazine, int32 Reserve)
{
	if (WeaponInstanceId > 0)
	{
		AmmoByInstanceId.Add(WeaponInstanceId, {Magazine, Reserve});
	}
	if (!Ammo.IsValidIndex(Index))
	{
		return;
	}
	// Apply directly to the active slot ONLY if the correction matches the currently equipped InstanceId
	// (prevents a delayed server ammo correction from overwriting a newly swapped weapon!).
	const int64 ActiveId = GetActiveWeaponInstanceId(Index);
	if (WeaponInstanceId == 0 || ActiveId == 0 || ActiveId == WeaponInstanceId)
	{
		Ammo[Index] = {Magazine, Reserve};
		SaveAmmoToInstanceCache(Index);
	}
}

void AOutpostCharacter::CancelReload()
{
	ReloadTime = -1.f;
}

void AOutpostCharacter::ApplyAuthoritativeWeaponSwap(uint8 Index, uint16 SwapSeq)
{
	if (!Ammo.IsValidIndex(Index) || (Index == 0 && !HasEquippedMainWeapon()))
	{
		return;
	}
	ResetBurstAndReloadForWeaponSwap();
	bReloadShown = false;
	bHasPendingSwapShot = false;
	WeaponIndex = Index;
	ServerWeaponSwapSeq = ResolveNextServerWeaponSwapSeq(ServerWeaponSwapSeq, SwapSeq);
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ServerLastWeaponSwapTime = Now;
	ServerWeaponSwapReadyTime = Now + WeaponSwapCooldownSeconds;
	ServerCreditTime = Now;
	bServerWeaponSwapCreditPending = true;
}

void AOutpostCharacter::SelectWeapon(int32 Index)
{
	if (Index == 0 && !HasEquippedMainWeapon())
	{
		return;
	}
	if (Ammo.IsValidIndex(Index) && Index != WeaponIndex && IsAlive())
	{
		CancelReload();
		bTrigger = false;
		BurstShots = 0;
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		NextShot = Now + WeaponSwapCooldownSeconds;
		Kick = 0.6f;
		ClientWeaponSwapSeq = AdvanceWeaponSwapSeq(ClientWeaponSwapSeq);
		UOutpostAudio::Play(this, TEXT("mag_out"), nullptr, 0.4f);
		if (HasAuthority())
		{
			// Finding 2: Host/Standalone must enforce the exact same server swap cooldown & sequence (never bypassed!).
			ApplyAuthoritativeWeaponSwap(static_cast<uint8>(Index), ClientWeaponSwapSeq);
			ClientWeaponSwapSeq = ServerWeaponSwapSeq;
		}
		else
		{
			WeaponIndex = static_cast<uint8>(Index);
			ServerSelectWeapon(static_cast<uint8>(Index), ClientWeaponSwapSeq);
		}
	}
}

void AOutpostCharacter::ServerSelectWeapon_Implementation(uint8 Index, uint16 SwapSeq)
{
	if ((Index == 0 && !HasEquippedMainWeapon()) || !Ammo.IsValidIndex(Index) || Index == WeaponIndex)
	{
		// Re-sync remote client if a raced swap RPC was rejected (e.g. concurrent inventory unequip/forced slot)
		// without changing ServerWeaponSwapSeq or resetting shot credit.
		if (!IsLocallyControlled() && SwapSeq != 0 && SwapSeq != ServerWeaponSwapSeq)
		{
			ClientSyncWeaponSwapSeq(ServerWeaponSwapSeq, SwapSeq);
		}
		return;
	}
	ApplyAuthoritativeWeaponSwap(Index, SwapSeq);
}

void AOutpostCharacter::Dodge()
{
	if (!IsAlive())
	{
		return;
	}
	if (IsClimbing())
	{
		Movement()->RequestLadderDismount();
		return;
	}
	if (Movement()->CanDodge())
	{
		CancelReload();
		StandUp();
		Movement()->RequestDodge();
	}
}

void AOutpostCharacter::UpdateRecoil(float DeltaSeconds)
{
	FRotator View = Controller->GetControlRotation();
	const FVector2D Step = RecoilPending * FMath::Min(1.f, DeltaSeconds * 30.f);
	RecoilPending -= Step;
	RecoilToReturn += Step * Weapon().RecoilRecovery;
	FVector2D Back = FVector2D::ZeroVector;
	if (GetWorld()->GetTimeSeconds() - LastShot > 0.12)
	{
		Back = RecoilToReturn * FMath::Min(1.f, DeltaSeconds * 9.f);
		RecoilToReturn -= Back;
	}
	View.Pitch = FMath::ClampAngle(View.Pitch + Step.X - Back.X, -80.f, 80.f);
	View.Yaw += Step.Y - Back.Y;
	Controller->SetControlRotation(View);
}

void AOutpostCharacter::UpdateVisuals(float DeltaSeconds)
{
	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 16.f);
	Flash->SetIntensity(Flash->Intensity > 50.f ? Flash->Intensity * FMath::Exp(-DeltaSeconds * 45.f) : 0.f);

	if (!IsAlive())
	{
		EyeBlend = 0.f;
		bSightUp = false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bPendingVisualEject && Now >= PendingVisualEjectTime)
	{
		bPendingVisualEject = false;
		if (PendingVisualEjectSlot == WeaponIndex && GetNetMode() != NM_DedicatedServer)
		{
			const FVector EjectPos = GetActiveWeaponEjectWorldLocation();
			const FVector EjectDir = (GetActorRightVector() * 0.85f + FVector::UpVector * 0.35f).GetSafeNormal();
			OutpostShapes::Splash(GetWorld(), EjectPos, EjectDir, FLinearColor(0.76f, 0.54f, 0.18f), 2, 1.8f);
		}
	}
	const EOutpostAction Action = IsAlive() ? CurrentAction() : EOutpostAction::None;
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Action != LastAction)
	{
		LastAction = Action;
		ActionStart = Now;
		const FVector Place = GetActorLocation();
		if (Action != EOutpostAction::None)
		{
			UOutpostAudio::Play(this, Action == EOutpostAction::Roll ? TEXT("dodge") : TEXT("slide"), IsLocallyControlled() ? nullptr : &Place, 0.55f);
		}
	}
	const bool bRoll = Action == EOutpostAction::Roll, bSlide = Action == EOutpostAction::Slide;
	if (bSlide && FMath::FRand() < DeltaSeconds * 30.f)
	{
		OutpostShapes::Splash(GetWorld(), GetActorLocation() - FVector(0, 0, Half - 6.f), FVector::UpVector, FLinearColor(0.30f, 0.28f, 0.22f), 1, 5.f);
	}

	const bool bOwnEyes = EyeBlend > 0.6f && IsLocallyControlled();
	Body->SetVisibility(!bOwnEyes, true);

	// Heights above the ground, so the view glides although the capsule shrinks at once.
	const bool bLow = IsCrouched(), bFlat = IsProne();
	EyeHeight = FMath::FInterpTo(EyeHeight, bFlat ? 62.f : bSlide ? 86.f : bLow ? 108.f : bRoll && bOwnEyes ? 105.f : 154.f, DeltaSeconds, 14.f);
	HandHeight = FMath::FInterpTo(HandHeight, bFlat ? 30.f : bSlide ? 62.f : bLow ? 88.f : 128.f, DeltaSeconds, 14.f);
	BodyScale = FMath::FInterpTo(BodyScale, bRoll ? 0.55f : bLow && !bFlat && !bSlide ? 0.68f : 1.f, DeltaSeconds, bRoll ? 30.f : 14.f);

	FRotator Pose = FRotator::ZeroRotator;
	FVector Place(0, 0, 90.f * BodyScale + 2.f - Half);
	if (!IsAlive())
	{
		Pose.Pitch = 85.f;
	}
	else if (bFlat)
	{
		Pose.Pitch = -86.f;
		Place = FVector(-60.f, 0, 24.f - Half);
	}
	else if (bSlide)
	{
		// Leaning back, feet first.
		Pose.Pitch = 58.f;
		Place = FVector(-20.f, 0, 52.f - Half);
	}
	Body->SetRelativeScale3D(FVector(1, 1, BodyScale));
	if (bRoll)
	{
		// One full turn in the direction of travel.
		const FVector Direction = GetActorRotation().UnrotateVector(GetVelocity().GetSafeNormal2D());
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
		const float Share = FMath::Clamp(static_cast<float>(Now - ActionStart) / RollSeconds, 0.f, 1.f);
		Body->SetRelativeLocation(FVector(0, 0, 54.f - Half));
		Body->SetRelativeRotation(FQuat(Axis.IsNearlyZero() ? FVector::RightVector : Axis, Share * UE_TWO_PI));
	}
	else
	{
		Body->SetRelativeLocation(FMath::VInterpTo(Body->GetRelativeLocation(), Place, DeltaSeconds, 18.f));
		Body->SetRelativeRotation(FMath::RInterpTo(Body->GetRelativeRotation(), Pose, DeltaSeconds, 16.f));
	}

	// In first person the weapon hangs on the camera, otherwise it would lag one frame behind the view and tremble.
	USceneComponent* Holder = bOwnEyes ? static_cast<USceneComponent*>(Camera) : GetCapsuleComponent();
	if (Hand->GetAttachParent() != Holder)
	{
		Hand->AttachToComponent(Holder, FAttachmentTransformRules::KeepRelativeTransform);
	}
	const float Pitch = FRotator::NormalizeAxis(IsLocallyControlled() ? GetControlRotation().Pitch : GetBaseAimRotation().Pitch);
	const float Reload = IsReloading() ? FMath::Sin(ReloadShare() * PI) : 0.f;
	const float FirstPersonAimed = FMath::Clamp(FMath::GetRangePct(FirstPersonFov, AimFov, Camera ? Camera->FieldOfView : FirstPersonFov), 0.f, 1.f);
	if (bOwnEyes)
	{
		// Exact accepted 7f5a804 Hand position (Z=-15, FOV-driven Aimed) so ballistic Muzzle() never shifts for rifle or pistol!
		const FVector Hold = ComputeAcceptedFirstPersonHandHold(Camera ? Camera->FieldOfView : FirstPersonFov, Kick, Reload, LandDip);
		Hand->SetRelativeLocationAndRotation(Hold, FRotator(Kick * 2.5f - Reload * 30.f, 0, Reload * 28.f));
	}
	else
	{
		Hand->SetRelativeLocation(FVector((bFlat ? 62.f : 30.f) - Kick * 9.f, bFlat ? 26.f : 42.f, HandHeight - Half - Reload * 10.f));
		Hand->SetRelativeRotation(FRotator(Pitch + Kick * 3.5f - Reload * 34.f, 0, Reload * 28.f));
	}
	const bool bClimbing = IsClimbing();
	for (int32 i = 0; i < WeaponModels.Num(); ++i)
	{
		const bool bHasReal = IsUsingRealWeaponModel(i);
		// Align visible placeholder models separately from Hand so ballistic Muzzle() stays strictly at 7f5a804.
		const float VisualAimDropZ = bOwnEyes ? FMath::Lerp(0.f, i == 0 ? -4.f : -1.f, FirstPersonAimed) : 0.f;
		WeaponModels[i]->SetRelativeLocation(FVector(0.f, 0.f, VisualAimDropZ));
		// A scope fills the view, the weapon would only cover it; hide weapon while climbing a ladder.
		WeaponModels[i]->SetVisibility(!bHasReal && i == WeaponIndex && !bRoll && !bClimbing && !IsWeaponHiddenForSightView(), true);
	}
	UpdateRealCharacterAndWeaponVisuals(bOwnEyes, bRoll, bClimbing, FirstPersonAimed);
	if (IsLocallyControlled())
	{
		UpdateCamera(DeltaSeconds);
	}
	UpdateSteps();
}

void AOutpostCharacter::UpdateCamera(float DeltaSeconds)
{
	const bool bClimbing = IsClimbing();
	const bool bZoom = bAim && !IsReloading() && IsAlive() && !bClimbing;
	float AimedFov = AimFov;
	if (bSightUp && Sight().Magnification > 1.f)
	{
		AimedFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HipFov * 0.5f)) / Sight().Magnification));
	}
	const float Wide = CVarView.GetValueOnGameThread() == 2 ? FirstPersonFov : HipFov;
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bZoom ? AimedFov : Wide, DeltaSeconds, 20.f));
	const bool bShoulderAim = bZoom && !bSightUp;
	ShoulderArm = FMath::FInterpTo(ShoulderArm, bShoulderAim ? AimArm : HipArm, DeltaSeconds, 18.f);
	const float Smooth = FMath::SmoothStep(0.f, 1.f, EyeBlend);
	const FVector PivotRelative(0, 0, EyeHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Arm->SetRelativeLocation(PivotRelative);

	float DesiredArmLen = ShoulderArm * (1.f - Smooth);
	FVector DesiredOffset = ShoulderOffset * (1.f - Smooth);
	if (bClimbing)
	{
		// Center the arm (no lateral shoulder shift into the tower) and clamp length outside the ladder plane.
		DesiredOffset = FVector(0.f, 0.f, 18.f) * (1.f - Smooth);
		FOutpostLadderDef ActiveLadder;
		if (Movement()->GetActiveLadder(ActiveLadder))
		{
			const FVector ArmPivotWorld = GetActorLocation() + PivotRelative;
			const FVector LookDir = Controller ? Controller->GetControlRotation().Vector() : GetActorForwardVector();
			DesiredArmLen = OutpostLadderRules::ClampCameraArmOutsideTower(ActiveLadder, ArmPivotWorld, -LookDir, DesiredArmLen);
		}
	}
	Arm->TargetArmLength = DesiredArmLen;
	Arm->SocketOffset = DesiredOffset;

	// Moves only the picture, never the aim: shots follow the control rotation.
	LandDip = FMath::FInterpTo(LandDip, 0.f, DeltaSeconds, 9.f);
	Jolt = FMath::FInterpTo(Jolt, 0.f, DeltaSeconds, 22.f);
	const float Shake = CVarCameraShake.GetValueOnGameThread();
	Camera->SetRelativeLocation(FVector(-Jolt * 1.5f, 0, -LandDip * 16.f) * Shake);
	Camera->SetRelativeRotation(FRotator(0, 0, (Jolt * 0.35f * JoltSide + LandDip * 1.2f) * Shake));
}

void AOutpostCharacter::UpdateSightAndCameraForTest(float DeltaSeconds)
{
	UpdateSight(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
}

float AOutpostCharacter::GetCameraFovForTest() const
{
	return Camera ? Camera->FieldOfView : HipFov;
}

FOutpostSightDef AOutpostCharacter::ResolveSightForItemDef(
	const FOutpostItemDef* SightItemDef,
	const TArray<FOutpostSightDef>& BaseSights,
	bool& bOutLookThrough)
{
	auto FindBaseByPicture = [&BaseSights](const TCHAR* Pic) -> FOutpostSightDef
	{
		for (const FOutpostSightDef& Def : BaseSights)
		{
			if (Def.Picture.Equals(Pic, ESearchCase::IgnoreCase))
			{
				return Def;
			}
		}
		return BaseSights.IsEmpty() ? FOutpostSightDef() : BaseSights[0];
	};

	if (!SightItemDef || !SightItemDef->bLookThrough)
	{
		bOutLookThrough = false;
		FOutpostSightDef Result = FindBaseByPicture(TEXT("none"));
		if (SightItemDef)
		{
			Result.Id = SightItemDef->Id.ToString();
			Result.Name = SightItemDef->Name;
		}
		Result.Picture = TEXT("none");
		Result.Magnification = 1.f;
		return Result;
	}

	bOutLookThrough = true;
	const float ExactMag = FMath::Max(1.f, SightItemDef->Zoom);
	const bool bIsScope = ExactMag > 1.5f;
	FOutpostSightDef Result = FindBaseByPicture(bIsScope ? TEXT("scope") : TEXT("dot"));
	Result.Id = SightItemDef->Id.ToString();
	Result.Name = SightItemDef->Name;
	Result.Picture = bIsScope ? TEXT("scope") : TEXT("dot");
	Result.Magnification = ExactMag;
	return Result;
}

bool AOutpostCharacter::ShouldLookThroughActiveSight() const
{
	const TArray<FOutpostSightDef>& All = UOutpostData::Get(this).Sights();
	const int32 TestOverride = CVarSight.GetValueOnGameThread();
	if (TestOverride >= 0)
	{
		const FOutpostSightDef& Def = All[FMath::Clamp(TestOverride, 0, All.Num() - 1)];
		return !Def.Picture.Equals(TEXT("none"), ESearchCase::IgnoreCase);
	}
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
	{
		const bool bSidearm = (WeaponIndex == 1);
		const FOutpostItemInstance* ActiveWeapon = bSidearm
			? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
			: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		if (ActiveWeapon)
		{
			if (const FOutpostAttachedPart* MountedSight = ActiveWeapon->FindAttachment(EOutpostWeaponAttachSlot::Sight))
			{
				if (const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(this))
				{
					bool bLookThrough = false;
					ResolveSightForItemDef(Db->FindItem(MountedSight->PartDefId), All, bLookThrough);
					return bLookThrough;
				}
			}
		}
	}
	return false;
}

const FOutpostSightDef& AOutpostCharacter::Sight() const
{
	const TArray<FOutpostSightDef>& All = UOutpostData::Get(this).Sights();
	const int32 TestOverride = CVarSight.GetValueOnGameThread();
	if (TestOverride >= 0)
	{
		return All[FMath::Clamp(TestOverride, 0, All.Num() - 1)];
	}
	const FOutpostItemDef* SightItemDef = nullptr;
	if (const UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(this))
	{
		// Sidearm strictly by slot index (1), never by weapon name substring ("maschinenpistole").
		const bool bSidearm = (WeaponIndex == 1);
		const FOutpostItemInstance* ActiveWeapon = bSidearm
			? Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet())
			: Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		if (ActiveWeapon)
		{
			if (const FOutpostAttachedPart* MountedSight = ActiveWeapon->FindAttachment(EOutpostWeaponAttachSlot::Sight))
			{
				if (const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(this))
				{
					SightItemDef = Db->FindItem(MountedSight->PartDefId);
				}
			}
		}
	}
	bool bUnusedLookThrough = false;
	ResolvedSightCache = ResolveSightForItemDef(SightItemDef, All, bUnusedLookThrough);
	return ResolvedSightCache;
}

FVector AOutpostCharacter::EyePlace() const
{
	return GetActorLocation() + FVector(0, 0, EyeHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector AOutpostCharacter::ComputeShoulderCameraLocation() const
{
	const FRotator ViewRot = Controller ? Controller->GetControlRotation() : GetActorRotation();
	const FVector Pivot = EyePlace();
	return Pivot - ViewRot.Vector() * AimArm + ViewRot.RotateVector(ShoulderOffset);
}

void AOutpostCharacter::KeepTarget(const FVector& OldEye, const FVector& NewEye)
{
	if (!Controller)
	{
		return;
	}
	const FVector Direction = Controller->GetControlRotation().Vector();
	// From the player onwards, so a wall behind the back does not count.
	const FVector Start = OldEye + Direction * FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - OldEye, Direction));
	FVector Target = Start + Direction * 6000.f;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostKeepTarget), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Target, OUTPOST_WEAPON_TRACE, Query))
	{
		Target = Hit.ImpactPoint;
	}
	if (FVector::DistSquared(Target, NewEye) > FMath::Square(150.f))
	{
		Controller->SetControlRotation((Target - NewEye).Rotation());
	}
}

void AOutpostCharacter::UpdateSight(float DeltaSeconds)
{
	const int32 View = CVarView.GetValueOnGameThread();
	const bool bWasUp = bSightUp;
	const bool bLookThrough = ShouldLookThroughActiveSight();
	// Z2 rule:
	// - View 0 (test override): never switch to sight camera.
	// - View 1 (normal view): switch to sight camera ONLY when aiming with an optical sight (lookThrough=true).
	// - View 2 (first person): always at the eyes; aiming through an optical sight activates its reticle/zoom.
	const bool bAimActive = bAim && !IsReloading() && !IsDodging() && !IsClimbing();
	bSightUp = bAimActive && ((View == 1 && bLookThrough) || (View == 2 && bLookThrough));

	if (View == 1 && bSightUp != bWasUp && Controller)
	{
		if (bSightUp)
		{
			KeepTarget(Camera->GetComponentLocation(), EyePlace());
		}
		else
		{
			KeepTarget(EyePlace(), ComputeShoulderCameraLocation());
		}
	}
	EyeBlend = FMath::FInterpConstantTo(EyeBlend, View == 2 || (View == 1 && bSightUp) ? 1.f : 0.f, DeltaSeconds, 8.f);

	// The sway moves the real aim, so what you see is where the shot goes.
	if (!Controller)
	{
		return;
	}
	const float Time = GetWorld()->GetTimeSeconds();
	const float Size = bSightUp ? Sight().SwayDegrees * StanceSteadiness() * (1.f + GetVelocity().Size2D() / 400.f) : 0.f;
	const FVector2D Wanted = FVector2D(FMath::Sin(Time * 1.9f), FMath::Sin(Time * 1.1f + 0.7f)) * Size;
	const FVector2D Next = FMath::Vector2DInterpTo(Sway, Wanted, DeltaSeconds, 6.f);
	FRotator Aim = Controller->GetControlRotation();
	Aim.Pitch = FMath::ClampAngle(Aim.Pitch + Next.X - Sway.X, -80.f, 80.f);
	Aim.Yaw += Next.Y - Sway.Y;
	Sway = Next;
	Controller->SetControlRotation(Aim);
}

void AOutpostCharacter::UpdateSteps()
{
	const FVector Here = GetActorLocation();
	if (IsClimbing())
	{
		StepDistance += FMath::Abs(Here.Z - LastStepPlace.Z);
		LastStepPlace = Here;
		if (StepDistance > 55.f)
		{
			StepDistance = 0.f;
			UOutpostAudio::Play(this, TEXT("step"), IsLocallyControlled() ? nullptr : &Here, 0.26f, 0.10f);
		}
		return;
	}
	if (!GetCharacterMovement()->IsMovingOnGround() || CurrentAction() != EOutpostAction::None || IsCrouched())
	{
		LastStepPlace = Here;
		return;
	}
	StepDistance += FVector::Dist2D(Here, LastStepPlace);
	LastStepPlace = Here;
	if (StepDistance > 185.f)
	{
		StepDistance = 0.f;
		UOutpostAudio::Play(this, TEXT("step"), IsLocallyControlled() ? nullptr : &Here, GetVelocity().Size2D() > 650.f ? 0.34f : 0.22f, 0.12f);
	}
}

EOutpostHitMark AOutpostCharacter::GetHitMark(float& Age) const
{
	Age = GetWorld()->GetTimeSeconds() - HitMarkTime;
	return HitMark;
}

float AOutpostCharacter::GetHurtAge() const
{
	return GetWorld()->GetTimeSeconds() - HurtTime;
}

float AOutpostCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Actual = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || !IsAlive() || IsDamageProtected() || Actual <= 0.f)
	{
		return 0.f;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FName AttackerEnemyId = NAME_None;
	FName AttackerAttackId = NAME_None;
	if (const AOutpostEnemy* EnemyCauser = Cast<AOutpostEnemy>(DamageCauser))
	{
		AttackerEnemyId = FName(*EnemyCauser->Def().Id);
	}
	else if (EventInstigator)
	{
		if (const AOutpostEnemy* InstEnemy = Cast<AOutpostEnemy>(EventInstigator->GetPawn()))
		{
			AttackerEnemyId = FName(*InstEnemy->Def().Id);
		}
	}
	const bool bAlreadyRecordedThisTick = !RecentHits.IsEmpty()
		&& FMath::Abs(Now - RecentHits.Last().Timestamp) < 0.05
		&& (AttackerEnemyId.IsNone()
			|| (OutpostRescueRules::NormalizeAttackerTypeId(AttackerEnemyId) == RecentHits.Last().Data.AttackerTypeId
				&& !RecentHits.Last().Data.AttackId.IsNone()));
	if (!bAlreadyRecordedThisTick)
	{
		RecordIncomingHit(AttackerEnemyId, AttackerAttackId, Actual);
	}
	Health = FMath::Max(0.f, Health - Actual);
	HurtTime = Now;
	if (IsClimbing())
	{
		Movement()->ForceDismountFromLadder(true);
	}
	if (AOutpostPlayerState* PS = AOutpostPlayerState::FromPawn(this))
	{
		PS->NotifyCombatActivity();
	}
	FVector Origin = GetActorLocation();
	if (DamageCauser)
	{
		Origin = DamageCauser->GetActorLocation();
	}
	else if (EventInstigator && EventInstigator->GetPawn())
	{
		Origin = EventInstigator->GetPawn()->GetActorLocation();
	}
	ClientHurt(Origin);
	if (!IsAlive())
	{
		HandleCharacterDownedOnServer();
	}
	return Actual;
}

void AOutpostCharacter::ClientHurt_Implementation(FVector_NetQuantize AttackerLocation)
{
	HurtTime = GetWorld()->GetTimeSeconds();
	LastDamageOrigin = FVector(AttackerLocation);
	bHasLastDamageOrigin = true;
	UOutpostAudio::Play(this, TEXT("bite"), &LastDamageOrigin, 0.8f);
	UOutpostAudio::PlayPlayerHurtFromDirection(this, LastDamageOrigin);
}

void AOutpostCharacter::Respawn()
{
	if (IsClimbing())
	{
		Movement()->ForceDismountFromLadder(false);
	}
	Health = MaxHealth;
	bServerReloadPending = false;
	ServerLastShot = -100.0;
	bHasLastDamageOrigin = false;
	LastDamageOrigin = FVector::ZeroVector;
	FTransform SafeRespawn;
	if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
		QuestSys && QuestSys->ResolveSafeRespawnTransformForCharacter(this, SafeRespawn))
	{
		TeleportTo(SafeRespawn.GetLocation(), SafeRespawn.Rotator(), false, true);
	}
	else if (AOutpostLift::ResolvePostBossSafeSpawnForPlayer(GetWorld(), GetController(), this, SafeRespawn))
	{
		TeleportTo(SafeRespawn.GetLocation(), SafeRespawn.Rotator(), false, true);
	}
	else if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(this);
		Graybox && Graybox->IsLoaded() && Graybox->FindDefaultPlayerSpawn())
	{
		const FOutpostGrayboxMarker* DefaultSpawn = Graybox->FindDefaultPlayerSpawn();
		const FVector SpawnLoc = DefaultSpawn->Pos + FVector(0.f, 0.f, 95.f);
		const FRotator SpawnRot(0.f, DefaultSpawn->bHasYaw ? DefaultSpawn->Yaw : 0.f, 0.f);
		TeleportTo(SpawnLoc, SpawnRot, false, true);
	}
	else
	{
		TeleportTo(FVector(0, 0, 100), FRotator::ZeroRotator, false, true);
	}
	AmmoByInstanceId.Reset();
	ServerBurstShots = 0;
	ServerLastRequiredInterval = 0.0;
	bServerCreditInitialized = false;
	bServerWeaponSwapCreditPending = false;
	bHasPendingSwapShot = false;
	for (int32 i = 0; i < Ammo.Num(); ++i)
	{
		const FOutpostWeaponDef& Def = WeaponForSlot(i);
		const int32 MagCap = GetEffectiveMagazineCapacity(i);
		const int32 Reserve = ResolveWeaponReserve(Def, i == 1);
		Ammo[i] = {MagCap, Reserve};
		SaveAmmoToInstanceCache(i);
		ClientAmmo(i, GetActiveWeaponInstanceId(i), MagCap, Reserve);
	}
}
