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

	/**
	 * Direct key fallback until OutpostInputRouter (jam/menue) takes over input routing.
	 * Switch to OutpostInputRouter in one line: disable this call (or call SetDirectInputBindingEnabled(false))
	 * and route Interact/SkipDialog to TriggerInteractAction() / TriggerSkipDialogAction().
	 */
	void BindDirectInputFallback(UInputComponent* InputComponent);

	/** Alias kept for compatibility; delegates to BindDirectInputFallback. */
	void BindInput(UInputComponent* InputComponent) { BindDirectInputFallback(InputComponent); }

	/** Allows OutpostInputRouter to disable the direct E / Gamepad / BackSpace fallback in one call. */
	void SetDirectInputBindingEnabled(bool bInEnabled) { bDirectInputBindingEnabled = bInEnabled; }
	bool IsDirectInputBindingEnabled() const { return bDirectInputBindingEnabled; }

	/** Clean router target for the Interact action (E / controller action button). */
	void TriggerInteractAction() { RequestInteract(); }

	/** Clean router target for skipping the active dialog subtitle line. */
	void TriggerSkipDialogAction() { RequestSkipDialog(); }

	/** Local/Client entry point triggered by player input (E / controller action button). */
	void RequestInteract();

	/** Local/Client entry point to skip the currently active subtitle line without blocking movement. */
	void RequestSkipDialog();

	/** Local/Client entry point for the Questbook window to track or untrack a quest/group (max 3, persisted). */
	void RequestSetQuestTracked(FName EntryId, bool bTrack);

	/** Authoritative server RPC: checks living pawn & server-side distance before advancing quest interaction. */
	UFUNCTION(Server, Reliable)
	void ServerRequestInteract();

	/** Optional server RPC to skip an active dialog line (for solo/host or debug flow). */
	UFUNCTION(Server, Reliable)
	void ServerSkipDialog();

	/** Authoritative server RPC for tracking/untracking a quest entry from the Questbook UI. */
	UFUNCTION(Server, Reliable)
	void ServerSetQuestTracked(FName EntryId, bool bTrack);

	/** Direct server-side helper callable by tests without needing a live net connection. */
	bool ExecuteInteractOnServer();

private:
	bool bDirectInputBindingEnabled = true;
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
