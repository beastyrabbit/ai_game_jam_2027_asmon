#include "OutpostQuestController.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostQuest.h"

UOutpostQuestControllerComponent::UOutpostQuestControllerComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UOutpostQuestControllerComponent::BindDirectInputFallback(UInputComponent* InputComponent)
{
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
	if (GetOwnerRole() == ROLE_Authority)
	{
		ExecuteInteractOnServer();
	}
	else
	{
		ServerRequestInteract();
	}
}

void UOutpostQuestControllerComponent::RequestSkipDialog()
{
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->SkipCurrentLine();
	}
	if (GetOwnerRole() != ROLE_Authority)
	{
		ServerSkipDialog();
	}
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

void UOutpostQuestControllerComponent::ServerRequestInteract_Implementation()
{
	ExecuteInteractOnServer();
}

void UOutpostQuestControllerComponent::ServerSkipDialog_Implementation()
{
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->SkipCurrentLine();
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

bool UOutpostQuestControllerComponent::ExecuteInteractOnServer()
{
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
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	if (!QuestSys)
	{
		return false;
	}
	// Server validates actual pawn position against the active objective radius; clients cannot spoof coordinates.
	return QuestSys->NotifyPlayerInteract(Pawn, NAME_None);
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
		// One-line handoff point for OutpostInputRouter (jam/menue): replace this line with router binding to TriggerInteractAction/TriggerSkipDialogAction.
		QuestControllerComponent->BindDirectInputFallback(InputComponent);
	}
}
