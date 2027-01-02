#include "OutpostQuestController.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostHud.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostQuest.h"
#include "OutpostSettings.h"

UOutpostQuestControllerComponent::UOutpostQuestControllerComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UOutpostQuestControllerComponent::BeginPlay()
{
	Super::BeginPlay();
	BindRouterInput();
}

void UOutpostQuestControllerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindRouterInput();
	Super::EndPlay(EndPlayReason);
}

void UOutpostQuestControllerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOutpostQuestControllerComponent, PersonalQuestSummary, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostQuestControllerComponent, bHasPersonalQuestSummary, COND_OwnerOnly);
}

void UOutpostQuestControllerComponent::SetPersonalQuestSummaryOnServer(const FOutpostReplicatedQuestSummary& InSummary)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	// KO1-N9: Strip PlayerKey before putting personal summary on the owner-only wire.
	FOutpostReplicatedQuestSummary WireSummary = InSummary;
	WireSummary.PlayerKey.Empty();

	if (bHasPersonalQuestSummary && OutpostQuestRules::AreReplicatedSummariesEqual(PersonalQuestSummary, WireSummary))
	{
		return;
	}
	PersonalQuestSummary = MoveTemp(WireSummary);
	bHasPersonalQuestSummary = true;
	if (AActor* OwnerActor = GetOwner())
	{
		OwnerActor->ForceNetUpdate();
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetOwner()); PC && PC->IsLocalController())
	{
		if (AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
		{
			State->RefreshLocalClientState();
		}
		if (!bSyncedDeclineSettingAfterSummary)
		{
			bSyncedDeclineSettingAfterSummary = true;
			SyncDeclinePartyInvitesSettingToServer();
		}
	}
}

void UOutpostQuestControllerComponent::OnRep_PersonalQuestSummary()
{
	if (AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		State->RefreshLocalClientState();
	}
	// KO1-N2-3: Re-send "Decline party invites" once the first personal summary arrives (after login & after every reconnect).
	if (!bSyncedDeclineSettingAfterSummary)
	{
		bSyncedDeclineSettingAfterSummary = true;
		SyncDeclinePartyInvitesSettingToServer();
	}
}

void UOutpostQuestControllerComponent::BindRouterInput()
{
	if (UseActionHandle.IsValid())
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	const bool bIsStandalonePrimary = World && World->GetNetMode() == NM_Standalone && World->GetFirstPlayerController() == PC;
	if (!PC || (!PC->IsLocalController() && !bIsStandalonePrimary))
	{
		return;
	}
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		TWeakObjectPtr<UOutpostQuestControllerComponent> WeakSelf(this);
		UseActionHandle = Router->BindActionPressed(FName(TEXT("Use")), [WeakSelf]()
		{
			if (UOutpostQuestControllerComponent* Self = WeakSelf.Get())
			{
				Self->TriggerInteractAction();
			}
		});
		PartyInviteActionHandle = Router->BindActionPressed(FName(TEXT("PartyInvite")), [WeakSelf]()
		{
			if (UOutpostQuestControllerComponent* Self = WeakSelf.Get())
			{
				Self->TriggerPartyInviteAction();
			}
		});
		PartyAcceptActionHandle = Router->BindActionPressed(FName(TEXT("PartyAccept")), [WeakSelf]()
		{
			if (UOutpostQuestControllerComponent* Self = WeakSelf.Get())
			{
				Self->TriggerPartyAcceptAction();
			}
		});
		PartyDeclineActionHandle = Router->BindActionPressed(FName(TEXT("PartyDecline")), [WeakSelf]()
		{
			if (UOutpostQuestControllerComponent* Self = WeakSelf.Get())
			{
				Self->TriggerPartyDeclineAction();
			}
		});
	}
	if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
	{
		if (!SettingsChangedHandle.IsValid())
		{
			SettingsChangedHandle = Settings->OnSettingsChanged.AddUObject(
				this, &UOutpostQuestControllerComponent::SyncDeclinePartyInvitesSettingToServer);
		}
		SyncDeclinePartyInvitesSettingToServer();
	}
}

void UOutpostQuestControllerComponent::UnbindRouterInput()
{
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		if (UseActionHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("Use")), UseActionHandle);
		}
		if (PartyInviteActionHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("PartyInvite")), PartyInviteActionHandle);
		}
		if (PartyAcceptActionHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("PartyAccept")), PartyAcceptActionHandle);
		}
		if (PartyDeclineActionHandle.IsValid())
		{
			Router->UnbindAction(FName(TEXT("PartyDecline")), PartyDeclineActionHandle);
		}
	}
	UseActionHandle.Reset();
	PartyInviteActionHandle.Reset();
	PartyAcceptActionHandle.Reset();
	PartyDeclineActionHandle.Reset();
	if (SettingsChangedHandle.IsValid())
	{
		if (UOutpostSettings* Settings = UOutpostSettings::Get(this))
		{
			Settings->OnSettingsChanged.Remove(SettingsChangedHandle);
		}
		SettingsChangedHandle.Reset();
	}
	bSyncedDeclineSettingAfterSummary = false;
}

void UOutpostQuestControllerComponent::SyncDeclinePartyInvitesSettingToServer()
{
	if (const UOutpostSettings* Settings = UOutpostSettings::Get(this))
	{
		RequestSetDeclinePartyInvites(Settings->GetData().bDeclinePartyInvites);
	}
}

void UOutpostQuestControllerComponent::TriggerPartyInviteAction()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr;
	if (!Hud)
	{
		return;
	}
	if (APlayerState* TargetPS = Hud->GetReadyPartyInviteTarget())
	{
		RequestInvitePlayerToParty(TargetPS);
	}
}

void UOutpostQuestControllerComponent::TriggerPartyAcceptAction()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr;
	const uint32 InviteId = (Hud && Hud->GetSnapshot().bHasPendingPartyInvite) ? Hud->GetSnapshot().PendingInviteId : 0;
	if (InviteId != 0)
	{
		RequestRespondToPartyInvite(InviteId, true);
	}
}

void UOutpostQuestControllerComponent::TriggerPartyDeclineAction()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const AOutpostHUD* Hud = PC ? Cast<AOutpostHUD>(PC->GetHUD()) : nullptr;
	const uint32 InviteId = (Hud && Hud->GetSnapshot().bHasPendingPartyInvite) ? Hud->GetSnapshot().PendingInviteId : 0;
	if (InviteId != 0)
	{
		RequestRespondToPartyInvite(InviteId, false);
	}
}

void UOutpostQuestControllerComponent::BindDirectInputFallback(UInputComponent* InputComponent)
{
	// Direct E / Gamepad binding is disabled now that UOutpostInputRouter routes the 'Use' action.
	if (!InputComponent || !bDirectInputBindingEnabled)
	{
		return;
	}

	auto BindKey = [InputComponent](const FKey& Key, TFunction<void()> Action)
	{
		FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
		Binding.KeyDelegate.GetDelegateForManualSet().BindLambda(MoveTemp(Action));
		Binding.bConsumeInput = false;
		InputComponent->KeyBindings.Add(MoveTemp(Binding));
	};

	TWeakObjectPtr<UOutpostQuestControllerComponent> WeakSelf(this);
	BindKey(EKeys::E, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->TriggerInteractAction(); });
	BindKey(EKeys::Gamepad_FaceButton_Bottom, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->TriggerInteractAction(); });
	BindKey(EKeys::BackSpace, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->TriggerSkipDialogAction(); });
}

void UOutpostQuestControllerComponent::RequestInteract()
{
	// Review a736475 Finding 6: climbable ladders always take priority over quest interaction on the shared 'Use' (E) key.
	if (const APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		if (const AOutpostCharacter* Pawn = Cast<AOutpostCharacter>(PC->GetPawn()))
		{
			if (Pawn->IsClimbing() || Pawn->CanMountNearbyLadder())
			{
				return;
			}
		}
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		ExecuteInteractOnServer();
	}
	else
	{
		// Never open the drone workbench locally before the server evaluates quests & conversations:
		// quests and conversations always take priority identically in solo and multiplayer.
		ServerRequestInteract();
	}
}

void UOutpostQuestControllerComponent::RequestSkipDialog(FName ExpectedLineId, uint32 ExpectedSerial)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSkipDialog_Implementation(ExpectedLineId, ExpectedSerial);
	}
	else
	{
		if (ExpectedLineId.IsNone() && ExpectedSerial == 0)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
			{
				FOutpostDialogActiveSubtitle Cur;
				if (Dialog->GetCurrentSubtitle(Cur) && Cur.IsActive())
				{
					ExpectedLineId = Cur.LineId;
					ExpectedSerial = Cur.Serial;
				}
			}
		}
		ServerSkipDialog(ExpectedLineId, ExpectedSerial);
	}
}

void UOutpostQuestControllerComponent::RequestAdvanceDialog(FName ExpectedLineId, uint32 ExpectedSerial)
{
	if (GetOwnerRole() == ROLE_Authority) { ServerAdvanceDialog_Implementation(ExpectedLineId, ExpectedSerial); }
	else { ServerAdvanceDialog(ExpectedLineId, ExpectedSerial); }
}

void UOutpostQuestControllerComponent::RequestSkipConversation()
{
	if (GetOwnerRole() == ROLE_Authority) { ServerSkipConversation_Implementation(); }
	else { ServerSkipConversation(); }
}

void UOutpostQuestControllerComponent::RequestSelectDialogChoice(int32 ChoiceIndex)
{
	if (GetOwnerRole() == ROLE_Authority) { ServerSelectDialogChoice_Implementation(ChoiceIndex); }
	else { ServerSelectDialogChoice(ChoiceIndex); }
}

void UOutpostQuestControllerComponent::RequestSetDialogAuto(bool bEnabled)
{
	if (GetOwnerRole() == ROLE_Authority) { ServerSetDialogAuto_Implementation(bEnabled); }
	else { ServerSetDialogAuto(bEnabled); }
}

void UOutpostQuestControllerComponent::RequestSetDialogLogOpen(bool bOpen)
{
	if (GetOwnerRole() == ROLE_Authority) { ServerSetDialogLogOpen_Implementation(bOpen); }
	else { ServerSetDialogLogOpen(bOpen); }
}

void UOutpostQuestControllerComponent::RequestEndConversation()
{
	if (GetOwnerRole() == ROLE_Authority) { ServerEndConversation_Implementation(); }
	else { ServerEndConversation(); }
}

void UOutpostQuestControllerComponent::RequestSetQuestTracked(FName EntryId, bool bTrack)
{
	if (EntryId.IsNone())
	{
		return;
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetQuestTracked_Implementation(EntryId, bTrack);
	}
	else
	{
		ServerSetQuestTracked(EntryId, bTrack);
	}
}

void UOutpostQuestControllerComponent::RequestAcknowledgeEndingSeen()
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerAcknowledgeEndingSeen_Implementation();
	}
	else
	{
		ServerAcknowledgeEndingSeen();
	}
}

void UOutpostQuestControllerComponent::RequestSetConversationProtected(bool bProtected)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetConversationProtected_Implementation(bProtected);
	}
	else
	{
		ServerSetConversationProtected(bProtected);
	}
}

void UOutpostQuestControllerComponent::RequestInvitePlayerToParty(APlayerState* TargetPlayerState)
{
	if (!TargetPlayerState)
	{
		return;
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerInvitePlayerToParty_Implementation(TargetPlayerState);
	}
	else
	{
		ServerInvitePlayerToParty(TargetPlayerState);
	}
}

void UOutpostQuestControllerComponent::RequestRespondToPartyInvite(uint32 InviteId, bool bAccept)
{
	if (InviteId == 0)
	{
		return;
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerRespondToPartyInvite_Implementation(InviteId, bAccept);
	}
	else
	{
		ServerRespondToPartyInvite(InviteId, bAccept);
	}
}

void UOutpostQuestControllerComponent::RequestLeaveParty()
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerLeaveParty_Implementation();
	}
	else
	{
		ServerLeaveParty();
	}
}

void UOutpostQuestControllerComponent::RequestSetDeclinePartyInvites(bool bDecline)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSetDeclinePartyInvites_Implementation(bDecline);
	}
	else
	{
		ServerSetDeclinePartyInvites(bDecline);
	}
}

void UOutpostQuestControllerComponent::ServerRequestInteract_Implementation()
{
	ExecuteInteractOnServer();
}

void UOutpostQuestControllerComponent::ServerSkipDialog_Implementation(FName ExpectedLineId, uint32 ExpectedSerial)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	if (!Dialog)
	{
		return;
	}
	if (PC)
	{
		const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
		Dialog->SkipCurrentLineForPlayer(PlayerKey, ExpectedLineId, ExpectedSerial);
	}
	else if (ExpectedLineId.IsNone() && ExpectedSerial == 0)
	{
		Dialog->SkipCurrentLine();
	}
}

void UOutpostQuestControllerComponent::ServerAdvanceDialog_Implementation(FName ExpectedLineId, uint32 ExpectedSerial)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->AdvanceLineForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), ExpectedLineId, ExpectedSerial);
	}
}

void UOutpostQuestControllerComponent::ServerSkipConversation_Implementation()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->SkipToNextChoiceOrEndForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC));
	}
}

void UOutpostQuestControllerComponent::ServerSelectDialogChoice_Implementation(int32 ChoiceIndex)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->SelectDialogChoiceForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), ChoiceIndex);
	}
}

void UOutpostQuestControllerComponent::ServerSetDialogAuto_Implementation(bool bEnabled)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->SetAutoAdvanceForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), bEnabled);
	}
}

void UOutpostQuestControllerComponent::ServerSetDialogLogOpen_Implementation(bool bOpen)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->SetConversationLogOpenForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), bOpen);
	}
}

void UOutpostQuestControllerComponent::ServerEndConversation_Implementation()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->EndConversationCleanlyForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC), FName(TEXT("player_exit")));
	}
}

void UOutpostQuestControllerComponent::ServerSetQuestTracked_Implementation(FName EntryId, bool bTrack)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys || EntryId.IsNone())
	{
		return;
	}
	const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
	QuestSys->RequestSetQuestTracked(PlayerKey, EntryId, bTrack);
}

void UOutpostQuestControllerComponent::ServerAcknowledgeEndingSeen_Implementation()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys)
	{
		return;
	}
	const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
	QuestSys->MarkEndingSeenForPlayer(PlayerKey);
}

void UOutpostQuestControllerComponent::ServerSetConversationProtected_Implementation(bool bProtected)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	AOutpostCharacter* Pawn = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
	if (!Pawn)
	{
		return;
	}
	// Never allow conversation damage immunity inside the Nest (Z <= -150 cm) or while downed.
	const bool bAllowed = bProtected && Pawn->IsAlive() && Pawn->GetActorLocation().Z > -150.f;
	Pawn->SetConversationProtected(bAllowed);
}

void UOutpostQuestControllerComponent::ServerInvitePlayerToParty_Implementation(APlayerState* TargetPlayerState)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys || !TargetPlayerState)
	{
		return;
	}
	FString TargetKey;
	if (const AOutpostPlayerState* OutpostPS = Cast<AOutpostPlayerState>(TargetPlayerState))
	{
		if (const UOutpostInventoryComponent* Inv = OutpostPS->GetInventory(); Inv && !Inv->GetOwnerPlayerId().IsEmpty())
		{
			TargetKey = Inv->GetOwnerPlayerId();
		}
	}
	if (TargetKey.IsEmpty())
	{
		if (const AController* TargetCtrl = TargetPlayerState->GetOwningController())
		{
			TargetKey = UOutpostQuestSubsystem::ResolvePlayerKey(TargetCtrl);
		}
	}
	if (TargetKey.IsEmpty())
	{
		return;
	}
	QuestSys->InvitePlayerToParty(UOutpostQuestSubsystem::ResolvePlayerKey(PC), TargetKey);
}

void UOutpostQuestControllerComponent::ServerRespondToPartyInvite_Implementation(uint32 InviteId, bool bAccept)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys || InviteId == 0)
	{
		return;
	}
	QuestSys->RespondToPartyInvite(UOutpostQuestSubsystem::ResolvePlayerKey(PC), InviteId, bAccept);
}

void UOutpostQuestControllerComponent::ServerLeaveParty_Implementation()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys)
	{
		return;
	}
	QuestSys->LeaveParty(UOutpostQuestSubsystem::ResolvePlayerKey(PC));
}

void UOutpostQuestControllerComponent::ServerSetDeclinePartyInvites_Implementation(bool bDecline)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!PC || !QuestSys)
	{
		return;
	}
	QuestSys->SetPlayerDeclinePartyInvites(UOutpostQuestSubsystem::ResolvePlayerKey(PC), bDecline);
}

void UOutpostQuestControllerComponent::ClientOpenDroneWorkbench_Implementation()
{
	if (UOutpostDroneBenchSubsystem* BenchUi = UOutpostDroneBenchSubsystem::Get(this))
	{
		BenchUi->OpenBench();
	}
}

bool UOutpostQuestControllerComponent::ExecuteInteractOnServer()
{
	bWorkbenchOpenedLastInteractForTest = false;
	if (GetOwnerRole() != ROLE_Authority)
	{
		return false;
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	AOutpostCharacter* Pawn = PC ? Cast<AOutpostCharacter>(PC->GetPawn()) : nullptr;
	if (!Pawn || !Pawn->IsAlive())
	{
		return false;
	}
	// Review a736475 Finding 6: ladder mount/climb always has priority over world interact prompts on E.
	if (Pawn->IsClimbing() || Pawn->CanMountNearbyLadder())
	{
		return false;
	}
	// Conversations always take priority over the drone workbench.
	const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
	if (const UOutpostDialogSubsystem* DialogSys = UOutpostDialogSubsystem::Find(this))
	{
		if (DialogSys->IsPlayerInSafeConversation(PlayerKey))
		{
			return false;
		}
	}
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!QuestSys)
	{
		return false;
	}
	// 1. Server validates actual pawn position against active quest/talk objectives first (identical in solo and co-op).
	if (QuestSys->NotifyPlayerInteract(Pawn, NAME_None))
	{
		return true;
	}
	// 2. Fallback on shared Use (E) key: interact with a nearby boss arena ammo supply crate on the server.
	if (UOutpostBossComponent::TryUseNearbyAmmoCrateOnServer(GetWorld(), Pawn))
	{
		return true;
	}
	// 3. Final fallback: open the drone workbench near Bodkin ONLY if at least one drone model exists in the game.
	if (OutpostDroneBenchRules::IsNearDroneWorkbench(GetWorld(), Pawn->GetActorLocation()))
	{
		const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(this);
		if (DroneDb && OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*DroneDb, OutpostDroneBenchRules::ShouldShowFullDevCatalog()))
		{
			bWorkbenchOpenedLastInteractForTest = true;
			ClientOpenDroneWorkbench();
			return true;
		}
	}
	return false;
}

AOutpostPlayerController::AOutpostPlayerController()
{
	QuestControllerComponent = CreateDefaultSubobject<UOutpostQuestControllerComponent>(TEXT("QuestControllerComponent"));
}

void AOutpostPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (QuestControllerComponent)
	{
		QuestControllerComponent->BindRouterInput();
	}
}
