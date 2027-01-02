#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "OutpostQuestController.generated.h"

class UInputComponent;

/**
 * Replicated component attached to AOutpostPlayerController that forwards keyboard (E) and
 * controller (Gamepad_FaceButton_Bottom) interact input to the server with authoritative range validation.
 * Keeps AOutpostCharacter untouched.
 */
UCLASS()
class UOutpostQuestControllerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOutpostQuestControllerComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Registers the 'Use' action (E / Controller X hold) on UOutpostInputRouter (direct E binding disabled). */
	void BindRouterInput();
	void UnbindRouterInput();

	/** Legacy direct key fallback (disabled by default now that UOutpostInputRouter routes 'Use'). */
	void BindDirectInputFallback(UInputComponent* InputComponent);

	/** Alias kept for compatibility; delegates to BindDirectInputFallback. */
	void BindInput(UInputComponent* InputComponent) { BindDirectInputFallback(InputComponent); }

	/** Allows re-enabling direct fallback only in isolated tests without an input router. */
	void SetDirectInputBindingEnabled(bool bInEnabled) { bDirectInputBindingEnabled = bInEnabled; }
	bool IsDirectInputBindingEnabled() const { return bDirectInputBindingEnabled; }

	/** Clean router target for the Interact ('Use') action (E / controller X hold). */
	void TriggerInteractAction() { RequestInteract(); }

	/** Clean router target for skipping the active dialog subtitle line for this player only. */
	void TriggerSkipDialogAction() { RequestSkipDialog(); }

	/** Local/Client entry point triggered by player input ('Use' via UOutpostInputRouter). */
	void RequestInteract();

	/** Local/Client entry point to skip the currently active subtitle line for this player only (guarded by LineId/Serial so skip never hits the next line). */
	void RequestSkipDialog(FName ExpectedLineId = NAME_None, uint32 ExpectedSerial = 0);

	// --- Auftrag I6a conversation RPC entry points (for Menu thread I6a UI) ---
	void RequestAdvanceDialog(FName ExpectedLineId = NAME_None, uint32 ExpectedSerial = 0);
	void RequestSkipConversation();
	void RequestSelectDialogChoice(int32 ChoiceIndex);
	void RequestSetDialogAuto(bool bEnabled);
	void RequestSetDialogLogOpen(bool bOpen);
	void RequestEndConversation();

	/** Local/Client entry point for the Questbook window to track or untrack a quest/group (max 3, persisted). */
	void RequestSetQuestTracked(FName EntryId, bool bTrack);

	/** Local/Client entry point for HUD/Menu to persist that this player saw/dismissed the campaign ending. */
	void RequestAcknowledgeEndingSeen();

	/** Local/Client entry point for I6a conversation UI to toggle server-side damage protection in safe zones. */
	void RequestSetConversationProtected(bool bProtected);

	// --- KO1-1: Simple 2-5 player party RPC entry points ---
	void RequestInvitePlayerToParty(APlayerState* TargetPlayerState);
	void RequestRespondToPartyInvite(bool bAccept);
	void RequestLeaveParty();

	/** Authoritative server RPC: checks living pawn & server-side distance before advancing quest interaction. */
	UFUNCTION(Server, Reliable)
	void ServerRequestInteract();

	/** Authoritative server RPC: skips ONLY the calling player's active dialog line if ExpectedLineId/ExpectedSerial match (never hits the next line). */
	UFUNCTION(Server, Reliable)
	void ServerSkipDialog(FName ExpectedLineId, uint32 ExpectedSerial);

	UFUNCTION(Server, Reliable)
	void ServerAdvanceDialog(FName ExpectedLineId, uint32 ExpectedSerial);

	UFUNCTION(Server, Reliable)
	void ServerSkipConversation();

	UFUNCTION(Server, Reliable)
	void ServerSelectDialogChoice(int32 ChoiceIndex);

	UFUNCTION(Server, Reliable)
	void ServerSetDialogAuto(bool bEnabled);

	UFUNCTION(Server, Reliable)
	void ServerSetDialogLogOpen(bool bOpen);

	UFUNCTION(Server, Reliable)
	void ServerEndConversation();

	/** Authoritative server RPC for tracking/untracking a quest entry from the Questbook UI. */
	UFUNCTION(Server, Reliable)
	void ServerSetQuestTracked(FName EntryId, bool bTrack);

	/** Authoritative server RPC persisting that the calling player has seen the campaign ending. */
	UFUNCTION(Server, Reliable)
	void ServerAcknowledgeEndingSeen();

	/** Authoritative server RPC toggling I6a safe-zone conversation damage protection for the calling player's pawn. */
	UFUNCTION(Server, Reliable)
	void ServerSetConversationProtected(bool bProtected);

	/** Authoritative server RPC inviting a nearby player (identified by replicated APlayerState, never raw key). */
	UFUNCTION(Server, Reliable)
	void ServerInvitePlayerToParty(APlayerState* TargetPlayerState);

	/** Authoritative server RPC accepting or declining a pending party invite for the calling player. */
	UFUNCTION(Server, Reliable)
	void ServerRespondToPartyInvite(bool bAccept);

	/** Authoritative server RPC removing the calling player from their current party. */
	UFUNCTION(Server, Reliable)
	void ServerLeaveParty();

	/** Direct server-side helper callable by tests without needing a live net connection. */
	bool ExecuteInteractOnServer();

private:
	bool bDirectInputBindingEnabled = false;
	FDelegateHandle UseActionHandle;
};

/**
 * Minimal PlayerController subclass that carries UOutpostQuestControllerComponent so normal player input
 * (E / controller action button) starts and progresses quests without modifying OutpostCharacter.*.
 */
UCLASS()
class AOutpostPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AOutpostPlayerController();

	UOutpostQuestControllerComponent* GetQuestControllerComponent() const { return QuestControllerComponent; }

protected:
	virtual void SetupInputComponent() override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOutpostQuestControllerComponent> QuestControllerComponent;
};
