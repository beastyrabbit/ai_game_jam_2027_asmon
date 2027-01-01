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

void UOutpostQuestControllerComponent::BindInput(UInputComponent* InputComponent)
{
	if (!InputComponent)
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
	BindKey(EKeys::E, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->RequestInteract(); });
	BindKey(EKeys::Gamepad_FaceButton_Bottom, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->RequestInteract(); });
	BindKey(EKeys::BackSpace, [WeakSelf]() { if (auto* Self = WeakSelf.Get()) Self->RequestSkipDialog(); });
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
		QuestControllerComponent->BindInput(InputComponent);
	}
}
