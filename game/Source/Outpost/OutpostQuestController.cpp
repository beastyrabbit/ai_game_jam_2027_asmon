#include "OutpostQuestController.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostInputRouter.h"
#include "OutpostQuest.h"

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
	}
}

void UOutpostQuestControllerComponent::UnbindRouterInput()
{
	if (!UseActionHandle.IsValid())
	{
		return;
	}
	if (UOutpostInputRouter* Router = UOutpostInputRouter::Get(this))
	{
		Router->UnbindAction(FName(TEXT("Use")), UseActionHandle);
	}
	UseActionHandle.Reset();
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

void UOutpostQuestControllerComponent::RequestSkipDialog()
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		ServerSkipDialog_Implementation();
	}
	else
	{
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
		{
			Dialog->SkipCurrentLine();
		}
		ServerSkipDialog();
	}
}

void UOutpostQuestControllerComponent::RequestAdvanceDialog()
{
	if (GetOwnerRole() == ROLE_Authority) { ServerAdvanceDialog_Implementation(); }
	else { ServerAdvanceDialog(); }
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

void UOutpostQuestControllerComponent::ServerRequestInteract_Implementation()
{
	ExecuteInteractOnServer();
}

void UOutpostQuestControllerComponent::ServerSkipDialog_Implementation()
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
		Dialog->SkipCurrentLineForPlayer(PlayerKey);
	}
	else
	{
		Dialog->SkipCurrentLine();
	}
}

void UOutpostQuestControllerComponent::ServerAdvanceDialog_Implementation()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this); Dialog && PC)
	{
		Dialog->AdvanceLineForPlayer(UOutpostQuestSubsystem::ResolvePlayerKey(PC));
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
