#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "OutpostSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostInputRouter.generated.h"

class FOutpostRouterInputProcessor;

/** Event fired whenever a gameplay action transitions pressed/released (e.g. Fire, Aim, Sprint, Ability4). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostActionEvent, bool /*bPressed*/);

/** Event fired when all held gameplay inputs must be cleared (menu opened, inventory opened, focus lost, bindings changed). */
DECLARE_MULTICAST_DELEGATE(FOnOutpostResetGameplayInput);

/** Configures a dual-purpose tap/hold key (e.g. Controller X: short = Reload, long = Use). */
struct FOutpostTapHoldRule
{
	FName TapActionId = NAME_None;
	FName HoldActionId = NAME_None;
	EOutpostInputDevice Device = EOutpostInputDevice::Controller;
	float HoldSeconds = 0.35f;
};

/**
 * Pure, unit-testable gameplay input routing core (usable directly in unit tests without Slate or a World).
 *
 * Guarantees:
 * - Knows all keyboard/mouse and controller actions from UOutpostSettings (live rebind safe).
 * - Strictly prefers chord combinations (e.g. LB + X -> Ability4) over single-key actions (X -> Reload).
 * - Remembers the active action per physical key until that key is released, even if the chord modifier
 *   (e.g. LB) is released first — so release events are never lost and never misfire the base action.
 * - Distinguishes short tap vs. long hold on shared bindings (Controller X: Reload/Use,
 *   D-Pad Up: Goggles/ShowEverything, View: Map/Quests).
 * - Keeps MoveStick (Left Stick) and LookStick (Right Stick) strictly separated with radial deadzones.
 * - ResetAllInputs() releases every active action (including Fire/Aim/Sprint/Move), cancels pending holds,
 *   zeros sticks, and fires OnResetGameplayInput so held movement or continuous fire can never stick.
 */
class FOutpostInputRouterCore
{
public:
	FOutpostInputRouterCore();

	/** Replaces the active binding lists (automatically releases active actions whose keys changed). */
	void SetBindings(
		const TArray<FOutpostActionBinding>& InKeyBindings,
		const TArray<FOutpostActionBinding>& InGamepadBindings);

	/** Registers or updates a tap/hold split rule (default controller rules are registered in constructor). */
	void RegisterTapHoldRule(const FOutpostTapHoldRule& Rule);
	void RegisterDefaultTapHoldRules();

	/** Binds a callback receiving (bool bPressed) for ActionId. Returns handle for UnbindAction(). */
	FDelegateHandle BindAction(FName ActionId, TFunction<void(bool)> Callback);
	/** Convenience wrapper firing only when ActionId is pressed. */
	FDelegateHandle BindActionPressed(FName ActionId, TFunction<void()> Callback);
	void UnbindAction(FName ActionId, FDelegateHandle Handle);
	void ClearAllCallbacks();

	/** Feeds a key/mouse/gamepad button press. Returns true if matched to an action or modifier. */
	bool HandleKeyDown(const FKey& Key, bool bIsRepeat = false);
	/** Feeds a key/mouse/gamepad button release. Returns true if it closed an active action or pending tap/hold. */
	bool HandleKeyUp(const FKey& Key);
	/** Feeds analog stick or trigger axis updates (Left Stick -> MoveStick, Right Stick -> LookStick). */
	bool HandleAnalogAxis(const FKey& Key, float Value);
	/** Advances pending tap/hold timers so long-hold actions fire at HoldSeconds while still held. */
	void Tick(float DeltaSeconds);

	/** Immediately releases all active actions, cancels pending holds, clears pressed keys & sticks, and broadcasts OnResetGameplayInput. */
	void ResetAllInputs();

	/** Queries whether ActionId is currently held active. */
	bool IsActionActive(FName ActionId) const;

	/** Digital WASD/rebound move keys combined with Left Stick (clamped to unit length <= 1). */
	FVector2f GetCombinedMoveInput() const;
	/** Deadzone-filtered Left Stick (X = right, Y = forward). */
	FVector2f GetMoveStick() const { return FilteredMoveStick; }
	/** Deadzone-filtered Right Stick (X = yaw, Y = pitch), strictly separate from MoveStick. */
	FVector2f GetLookStick() const { return FilteredLookStick; }
	float GetLeftTriggerAxis() const { return LeftTriggerAxis; }
	float GetRightTriggerAxis() const { return RightTriggerAxis; }

	void SetStickDeadzone(float InDeadzone) { StickDeadzone = FMath::Clamp(InDeadzone, 0.02f, 0.5f); }
	float GetStickDeadzone() const { return StickDeadzone; }

	FOnOutpostResetGameplayInput OnResetGameplayInput;

private:
	struct FActiveKeyRecord
	{
		FName ActionId = NAME_None;
		EOutpostInputDevice Device = EOutpostInputDevice::KeyboardMouse;
	};

	struct FPendingTapHold
	{
		FKey Key = EKeys::Invalid;
		FName TapActionId = NAME_None;
		FName HoldActionId = NAME_None;
		EOutpostInputDevice Device = EOutpostInputDevice::Controller;
		float ElapsedSeconds = 0.f;
		float HoldSeconds = 0.35f;
		bool bHoldFired = false;
	};

	bool ResolveBindingForKeyDown(
		const FKey& Key,
		EOutpostInputDevice Device,
		FName& OutActionId,
		bool& OutMatchedChord,
		FKey& OutConsumedPrimaryKey) const;
	const FOutpostTapHoldRule* FindTapHoldRule(FName TapActionId, EOutpostInputDevice Device) const;
	bool IsKeyUsedAsChordModifier(const FKey& Key, EOutpostInputDevice Device) const;
	void DispatchActionState(FName ActionId, bool bPressed);
	FVector2f ApplyRadialDeadzone(const FVector2f& Raw) const;

	TArray<FOutpostActionBinding> KeyBindings;
	TArray<FOutpostActionBinding> GamepadBindings;
	TArray<FOutpostTapHoldRule> TapHoldRules;

	TSet<FKey> PressedKeys;
	TMap<FKey, FActiveKeyRecord> ActiveKeyToAction;
	TMap<FName, int32> ActiveActionRefCount;
	TArray<FPendingTapHold> PendingTapHolds;

	TMap<FName, FOnOutpostActionEvent> ActionDelegates;

	FVector2f RawMoveStick = FVector2f::ZeroVector;
	FVector2f RawLookStick = FVector2f::ZeroVector;
	FVector2f FilteredMoveStick = FVector2f::ZeroVector;
	FVector2f FilteredLookStick = FVector2f::ZeroVector;
	float LeftTriggerAxis = 0.f;
	float RightTriggerAxis = 0.f;
	float StickDeadzone = 0.16f;
	bool bAnalogLTActive = false;
	bool bAnalogRTActive = false;
	uint32 ResetGeneration = 0;
};

/**
 * GameInstance subsystem hosting FOutpostInputRouterCore for gameplay (AOutpostCharacter, HUD, Quests).
 * Automatically syncs with UOutpostSettings::OnBindingsChanged and resets all held gameplay inputs
 * whenever a menu, inventory window, or application focus loss interrupts gameplay.
 */
UCLASS()
class UOutpostInputRouter : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostInputRouter* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	// --- Gameplay registration API (AOutpostCharacter binds here instead of hardcoding EKeys) ---

	FDelegateHandle BindAction(FName ActionId, TFunction<void(bool)> Callback) { return Core.BindAction(ActionId, MoveTemp(Callback)); }
	FDelegateHandle BindActionPressed(FName ActionId, TFunction<void()> Callback) { return Core.BindActionPressed(ActionId, MoveTemp(Callback)); }
	void UnbindAction(FName ActionId, FDelegateHandle Handle) { Core.UnbindAction(ActionId, Handle); }

	/** Forces an immediate reset of all held gameplay actions & sticks and fires OnResetGameplayInput. */
	void ResetAllGameplayInputs() { Core.ResetAllInputs(); }

	bool IsActionActive(FName ActionId) const { return Core.IsActionActive(ActionId); }
	FVector2f GetCombinedMoveInput() const { return Core.GetCombinedMoveInput(); }
	FVector2f GetMoveStick() const { return Core.GetMoveStick(); }
	FVector2f GetLookStick() const { return Core.GetLookStick(); }
	float GetLeftTriggerAxis() const { return Core.GetLeftTriggerAxis(); }
	float GetRightTriggerAxis() const { return Core.GetRightTriggerAxis(); }

	/** Subscribe here (e.g. from AOutpostCharacter) to clear StopFire() and any locally cached held flags. */
	FOnOutpostResetGameplayInput& OnResetGameplayInput() { return Core.OnResetGameplayInput; }

	FOutpostInputRouterCore& GetCore() { return Core; }
	const FOutpostInputRouterCore& GetCore() const { return Core; }

	// Slate input preprocessor hooks (priority 5: runs after Menu [0] and Inventory [1])
	bool HandlePreKeyDown(const FKeyEvent& KeyEvent);
	bool HandlePreKeyUp(const FKeyEvent& KeyEvent);
	bool HandlePreAnalog(const FAnalogInputEvent& AnalogEvent);
	bool HandlePreMouseDown(const FPointerEvent& MouseEvent);
	bool HandlePreMouseUp(const FPointerEvent& MouseEvent);
	bool HandlePreMouseWheel(const FPointerEvent& WheelEvent);
	bool HandlePreMouseMove(const FPointerEvent& MouseEvent);

private:
	void NotifyActiveInputDevice(bool bGamepad);
	void SyncBindingsFromSettings();
	bool IsGameplayInputBlocked() const;
	void OnApplicationActivationChanged(bool bIsActive);
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostInputRouterCore Core;
	TSharedPtr<FOutpostRouterInputProcessor> InputProcessor;

	FDelegateHandle BindingsChangedHandle;
	FDelegateHandle MenuResetHandle;
	FDelegateHandle InvResetHandle;
	FDelegateHandle QuestUiResetHandle;
	FDelegateHandle DroneBenchResetHandle;
	FDelegateHandle AppActivationHandle;
	FDelegateHandle WorldTearDownHandle;
};
