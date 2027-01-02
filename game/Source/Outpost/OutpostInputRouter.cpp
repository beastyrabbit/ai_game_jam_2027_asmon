#include "OutpostInputRouter.h"

#include "Engine/GameInstance.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "OutpostConversationUi.h"
#include "OutpostDroneBench.h"
#include "OutpostHud.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostQuestUi.h"
#include "Stats/Stats.h"

namespace
{
	constexpr float AnalogTriggerPressThreshold = 0.45f;
	constexpr float AnalogTriggerReleaseThreshold = 0.25f;

	EOutpostInputDevice DeviceForKey(const FKey& Key)
	{
		return Key.IsGamepadKey() ? EOutpostInputDevice::Controller : EOutpostInputDevice::KeyboardMouse;
	}
}

// ---------------------------------------------------------------------------
// FOutpostInputRouterCore
// ---------------------------------------------------------------------------

FOutpostInputRouterCore::FOutpostInputRouterCore()
{
	KeyBindings = OutpostSettingsRules::BuildDefaultKeyBindings();
	GamepadBindings = OutpostSettingsRules::BuildDefaultGamepadBindings();
	RegisterDefaultTapHoldRules();
}

void FOutpostInputRouterCore::RegisterDefaultTapHoldRules()
{
	TapHoldRules.Reset();
	// Matches origin/main menu.json / menue.js controller dual-use bindings:
	// X: tap = Reload, hold = Use
	TapHoldRules.Add({ FName(TEXT("Reload")), FName(TEXT("Use")), EOutpostInputDevice::Controller, 0.35f });
	// B (FaceButton_Right): tap = Dodge, hold = Crouch (and slide out of sprint)
	TapHoldRules.Add({ FName(TEXT("Dodge")), FName(TEXT("Crouch")), EOutpostInputDevice::Controller, 0.22f });
	// D-Pad Up: tap = Goggles, hold = ShowEverything
	TapHoldRules.Add({ FName(TEXT("Goggles")), FName(TEXT("ShowEverything")), EOutpostInputDevice::Controller, 0.35f });
	// View: tap = Map, hold = Quests
	TapHoldRules.Add({ FName(TEXT("Map")), FName(TEXT("Quests")), EOutpostInputDevice::Controller, 0.35f });
}

void FOutpostInputRouterCore::RegisterTapHoldRule(const FOutpostTapHoldRule& Rule)
{
	if (Rule.TapActionId.IsNone() || Rule.HoldActionId.IsNone())
	{
		return;
	}
	for (FOutpostTapHoldRule& Existing : TapHoldRules)
	{
		if (Existing.TapActionId == Rule.TapActionId && Existing.Device == Rule.Device)
		{
			Existing = Rule;
			return;
		}
	}
	TapHoldRules.Add(Rule);
}

void FOutpostInputRouterCore::SetBindings(
	const TArray<FOutpostActionBinding>& InKeyBindings,
	const TArray<FOutpostActionBinding>& InGamepadBindings)
{
	// Release all currently held actions cleanly before swapping bindings so no key can ever stick.
	ResetAllInputs();
	KeyBindings = InKeyBindings;
	GamepadBindings = InGamepadBindings;
}

FDelegateHandle FOutpostInputRouterCore::BindAction(FName ActionId, TFunction<void(bool)> Callback)
{
	if (ActionId.IsNone() || !Callback)
	{
		return FDelegateHandle();
	}
	return ActionDelegates.FindOrAdd(ActionId).AddLambda(MoveTemp(Callback));
}

FDelegateHandle FOutpostInputRouterCore::BindActionPressed(FName ActionId, TFunction<void()> Callback)
{
	if (ActionId.IsNone() || !Callback)
	{
		return FDelegateHandle();
	}
	return ActionDelegates.FindOrAdd(ActionId).AddLambda([Fn = MoveTemp(Callback)](bool bPressed)
	{
		if (bPressed)
		{
			Fn();
		}
	});
}

void FOutpostInputRouterCore::UnbindAction(FName ActionId, FDelegateHandle Handle)
{
	if (!Handle.IsValid())
	{
		return;
	}
	if (FOnOutpostActionEvent* Del = ActionDelegates.Find(ActionId))
	{
		Del->Remove(Handle);
	}
}

void FOutpostInputRouterCore::ClearAllCallbacks()
{
	ActionDelegates.Reset();
}

const FOutpostTapHoldRule* FOutpostInputRouterCore::FindTapHoldRule(FName TapActionId, EOutpostInputDevice Device) const
{
	for (const FOutpostTapHoldRule& Rule : TapHoldRules)
	{
		if (Rule.TapActionId == TapActionId && Rule.Device == Device)
		{
			return &Rule;
		}
	}
	return nullptr;
}

bool FOutpostInputRouterCore::IsKeyUsedAsChordModifier(const FKey& Key, EOutpostInputDevice Device) const
{
	const TArray<FOutpostActionBinding>& List = (Device == EOutpostInputDevice::Controller) ? GamepadBindings : KeyBindings;
	for (const FOutpostActionBinding& B : List)
	{
		if (B.IsBound() && B.GetModifierFKey() == Key)
		{
			return true;
		}
	}
	return false;
}

bool FOutpostInputRouterCore::ResolveBindingForKeyDown(
	const FKey& Key,
	EOutpostInputDevice Device,
	FName& OutActionId,
	bool& OutMatchedChord,
	FKey& OutConsumedPrimaryKey) const
{
	OutActionId = NAME_None;
	OutMatchedChord = false;
	OutConsumedPrimaryKey = EKeys::Invalid;
	const TArray<FOutpostActionBinding>& List = (Device == EOutpostInputDevice::Controller) ? GamepadBindings : KeyBindings;

	// Pass 1: strictly prefer chord combinations whose ModifierKey is already held (e.g. LB + X -> Ability4).
	for (const FOutpostActionBinding& B : List)
	{
		if (!B.IsBound() || B.GetPrimaryFKey() != Key)
		{
			continue;
		}
		const FKey Mod = B.GetModifierFKey();
		if (Mod.IsValid() && PressedKeys.Contains(Mod))
		{
			OutActionId = FName(*B.ActionId);
			OutMatchedChord = true;
			return true;
		}
	}

	// Pass 2: symmetric chord check if user pressed Primary first and Modifier second (e.g. X then LB, or R3 then L3).
	for (const FOutpostActionBinding& B : List)
	{
		if (!B.IsBound())
		{
			continue;
		}
		const FKey Mod = B.GetModifierFKey();
		const FKey Prim = B.GetPrimaryFKey();
		if (Mod.IsValid() && Mod == Key && PressedKeys.Contains(Prim))
		{
			OutActionId = FName(*B.ActionId);
			OutMatchedChord = true;
			OutConsumedPrimaryKey = Prim;
			return true;
		}
	}

	// Pass 3: single-key binding (no modifier required).
	for (const FOutpostActionBinding& B : List)
	{
		if (!B.IsBound() || B.GetPrimaryFKey() != Key || B.GetModifierFKey().IsValid())
		{
			continue;
		}
		OutActionId = FName(*B.ActionId);
		OutMatchedChord = false;
		return true;
	}

	return false;
}

void FOutpostInputRouterCore::DispatchActionState(FName ActionId, bool bPressed)
{
	if (ActionId.IsNone())
	{
		return;
	}
	if (bPressed)
	{
		int32& Count = ActiveActionRefCount.FindOrAdd(ActionId);
		++Count;
		if (Count == 1)
		{
			if (FOnOutpostActionEvent* Del = ActionDelegates.Find(ActionId))
			{
				Del->Broadcast(true);
			}
		}
	}
	else
	{
		if (int32* Count = ActiveActionRefCount.Find(ActionId))
		{
			*Count = FMath::Max(0, *Count - 1);
			if (*Count == 0)
			{
				ActiveActionRefCount.Remove(ActionId);
				if (FOnOutpostActionEvent* Del = ActionDelegates.Find(ActionId))
				{
					Del->Broadcast(false);
				}
			}
		}
	}
}

bool FOutpostInputRouterCore::HandleKeyDown(const FKey& Key, bool bIsRepeat)
{
	if (!Key.IsValid())
	{
		return false;
	}
	if (bIsRepeat || PressedKeys.Contains(Key))
	{
		return ActiveKeyToAction.Contains(Key)
			|| PendingTapHolds.ContainsByPredicate([&Key](const FPendingTapHold& P) { return P.Key == Key; });
	}

	const EOutpostInputDevice Dev = DeviceForKey(Key);
	FName ActionId = NAME_None;
	bool bMatchedChord = false;
	FKey ConsumedPrimaryKey = EKeys::Invalid;
	const bool bMatched = ResolveBindingForKeyDown(Key, Dev, ActionId, bMatchedChord, ConsumedPrimaryKey);

	PressedKeys.Add(Key);

	if (!bMatched)
	{
		// Modifier key held alone (e.g. LB): keep tracked in PressedKeys so upcoming chords match.
		return IsKeyUsedAsChordModifier(Key, Dev);
	}

	// If a symmetric chord consumed an already-held primary key (e.g. X pressed before LB),
	// cancel any pending tap/hold or base action on that primary key so releasing X never fires both actions!
	if (bMatchedChord && ConsumedPrimaryKey.IsValid())
	{
		for (int32 i = PendingTapHolds.Num() - 1; i >= 0; --i)
		{
			if (PendingTapHolds[i].Key == ConsumedPrimaryKey)
			{
				const FPendingTapHold Canceled = PendingTapHolds[i];
				PendingTapHolds.RemoveAt(i);
				if (Canceled.bHoldFired)
				{
					ActiveKeyToAction.Remove(ConsumedPrimaryKey);
					DispatchActionState(Canceled.HoldActionId, false);
				}
			}
		}
		if (const FActiveKeyRecord* PrevRec = ActiveKeyToAction.Find(ConsumedPrimaryKey))
		{
			const FName PrevAction = PrevRec->ActionId;
			ActiveKeyToAction.Remove(ConsumedPrimaryKey);
			DispatchActionState(PrevAction, false);
		}
	}

	// Tap/Hold rule applies only to non-chord presses (LB+X fires Ability4 immediately without Reload/Use delay).
	if (!bMatchedChord)
	{
		if (const FOutpostTapHoldRule* Rule = FindTapHoldRule(ActionId, Dev))
		{
			FPendingTapHold Pending;
			Pending.Key = Key;
			Pending.TapActionId = Rule->TapActionId;
			Pending.HoldActionId = Rule->HoldActionId;
			Pending.Device = Dev;
			Pending.ElapsedSeconds = 0.f;
			Pending.HoldSeconds = FMath::Max(0.05f, Rule->HoldSeconds);
			Pending.bHoldFired = false;
			PendingTapHolds.Add(Pending);
			return true;
		}
	}

	// Record exact active action bound to this physical key so release always matches it even if modifier released first.
	ActiveKeyToAction.Add(Key, { ActionId, Dev });
	DispatchActionState(ActionId, true);
	return true;
}

bool FOutpostInputRouterCore::HandleKeyUp(const FKey& Key)
{
	if (!Key.IsValid())
	{
		return false;
	}
	PressedKeys.Remove(Key);

	// 1. Check pending tap/hold entry first.
	for (int32 i = PendingTapHolds.Num() - 1; i >= 0; --i)
	{
		if (PendingTapHolds[i].Key == Key)
		{
			const FPendingTapHold Entry = PendingTapHolds[i];
			PendingTapHolds.RemoveAt(i);
			if (Entry.bHoldFired)
			{
				// Long hold already triggered -> release the hold action cleanly.
				ActiveKeyToAction.Remove(Key);
				DispatchActionState(Entry.HoldActionId, false);
			}
			else
			{
				// Released before HoldSeconds -> trigger short tap action (press + release).
				DispatchActionState(Entry.TapActionId, true);
				DispatchActionState(Entry.TapActionId, false);
			}
			return true;
		}
	}

	// 2. Release exact action recorded when this key went down (even if chord modifier LB was released earlier!).
	if (const FActiveKeyRecord* Rec = ActiveKeyToAction.Find(Key))
	{
		const FName ActionId = Rec->ActionId;
		ActiveKeyToAction.Remove(Key);
		DispatchActionState(ActionId, false);
		return true;
	}

	return false;
}

void FOutpostInputRouterCore::Tick(float DeltaSeconds)
{
	const float Dt = FMath::Max(0.f, DeltaSeconds);
	// Collect actions due before dispatching so callbacks (e.g. View-hold opening Questbook and calling ResetAllInputs)
	// can safely clear PendingTapHolds without mutating the array while iterating over it.
	TArray<FName, TInlineAllocator<4>> ActionsToFire;
	for (FPendingTapHold& Entry : PendingTapHolds)
	{
		if (Entry.bHoldFired)
		{
			continue;
		}
		Entry.ElapsedSeconds += Dt;
		if (Entry.ElapsedSeconds >= Entry.HoldSeconds)
		{
			Entry.bHoldFired = true;
			ActiveKeyToAction.Add(Entry.Key, { Entry.HoldActionId, Entry.Device });
			ActionsToFire.Add(Entry.HoldActionId);
		}
	}
	const uint32 StartGen = ResetGeneration;
	for (const FName ActionId : ActionsToFire)
	{
		if (ResetGeneration != StartGen)
		{
			break;
		}
		DispatchActionState(ActionId, true);
	}
}

FVector2f FOutpostInputRouterCore::ApplyRadialDeadzone(const FVector2f& Raw) const
{
	const float Mag = Raw.Size();
	if (Mag <= StickDeadzone)
	{
		return FVector2f::ZeroVector;
	}
	const float Scaled = FMath::Clamp((Mag - StickDeadzone) / FMath::Max(0.01f, 1.f - StickDeadzone), 0.f, 1.f);
	return (Raw / Mag) * Scaled;
}

bool FOutpostInputRouterCore::HandleAnalogAxis(const FKey& Key, float Value)
{
	if (Key == EKeys::Gamepad_LeftX)
	{
		RawMoveStick.X = FMath::Clamp(Value, -1.f, 1.f);
		FilteredMoveStick = ApplyRadialDeadzone(RawMoveStick);
		return true;
	}
	if (Key == EKeys::Gamepad_LeftY)
	{
		RawMoveStick.Y = FMath::Clamp(Value, -1.f, 1.f);
		FilteredMoveStick = ApplyRadialDeadzone(RawMoveStick);
		return true;
	}
	if (Key == EKeys::Gamepad_RightX)
	{
		RawLookStick.X = FMath::Clamp(Value, -1.f, 1.f);
		FilteredLookStick = ApplyRadialDeadzone(RawLookStick);
		return true;
	}
	if (Key == EKeys::Gamepad_RightY)
	{
		RawLookStick.Y = FMath::Clamp(Value, -1.f, 1.f);
		FilteredLookStick = ApplyRadialDeadzone(RawLookStick);
		return true;
	}
	if (Key == EKeys::Gamepad_LeftTriggerAxis)
	{
		LeftTriggerAxis = FMath::Clamp(Value, 0.f, 1.f);
		if (!bAnalogLTActive && LeftTriggerAxis >= AnalogTriggerPressThreshold)
		{
			bAnalogLTActive = true;
			HandleKeyDown(EKeys::Gamepad_LeftTrigger, false);
		}
		else if (bAnalogLTActive && LeftTriggerAxis <= AnalogTriggerReleaseThreshold)
		{
			bAnalogLTActive = false;
			HandleKeyUp(EKeys::Gamepad_LeftTrigger);
		}
		return true;
	}
	if (Key == EKeys::Gamepad_RightTriggerAxis)
	{
		RightTriggerAxis = FMath::Clamp(Value, 0.f, 1.f);
		if (!bAnalogRTActive && RightTriggerAxis >= AnalogTriggerPressThreshold)
		{
			bAnalogRTActive = true;
			HandleKeyDown(EKeys::Gamepad_RightTrigger, false);
		}
		else if (bAnalogRTActive && RightTriggerAxis <= AnalogTriggerReleaseThreshold)
		{
			bAnalogRTActive = false;
			HandleKeyUp(EKeys::Gamepad_RightTrigger);
		}
		return true;
	}
	return false;
}

void FOutpostInputRouterCore::ResetAllInputs()
{
	++ResetGeneration;
	// Collect active actions before clearing maps so listeners see clean state inside their release callbacks.
	TArray<FName> ActionsToRelease;
	for (const TPair<FName, int32>& Pair : ActiveActionRefCount)
	{
		if (Pair.Value > 0)
		{
			ActionsToRelease.Add(Pair.Key);
		}
	}

	PressedKeys.Reset();
	ActiveKeyToAction.Reset();
	ActiveActionRefCount.Reset();
	PendingTapHolds.Reset();
	RawMoveStick = FVector2f::ZeroVector;
	RawLookStick = FVector2f::ZeroVector;
	FilteredMoveStick = FVector2f::ZeroVector;
	FilteredLookStick = FVector2f::ZeroVector;
	LeftTriggerAxis = 0.f;
	RightTriggerAxis = 0.f;
	bAnalogLTActive = false;
	bAnalogRTActive = false;

	for (const FName ActionId : ActionsToRelease)
	{
		if (FOnOutpostActionEvent* Del = ActionDelegates.Find(ActionId))
		{
			Del->Broadcast(false);
		}
	}

	OnResetGameplayInput.Broadcast();
}

bool FOutpostInputRouterCore::IsActionActive(FName ActionId) const
{
	const int32* Count = ActiveActionRefCount.Find(ActionId);
	return Count != nullptr && *Count > 0;
}

FVector2f FOutpostInputRouterCore::GetCombinedMoveInput() const
{
	// X = Forward (+1 forward, -1 back), Y = Right (+1 right, -1 left) — matches AOutpostCharacter::MoveInput convention!
	float Forward = FilteredMoveStick.Y;
	float Right = FilteredMoveStick.X;
	if (IsActionActive(FName(TEXT("MoveForward")))) { Forward += 1.f; }
	if (IsActionActive(FName(TEXT("MoveBack")))) { Forward -= 1.f; }
	if (IsActionActive(FName(TEXT("MoveRight")))) { Right += 1.f; }
	if (IsActionActive(FName(TEXT("MoveLeft")))) { Right -= 1.f; }
	FVector2f Combined(Forward, Right);
	const float Len = Combined.Size();
	if (Len > 1.f)
	{
		Combined /= Len;
	}
	return Combined;
}

// ---------------------------------------------------------------------------
// FOutpostRouterInputProcessor (Slate hook at priority 5, behind Menu [0] and Inventory [1])
// ---------------------------------------------------------------------------

class FOutpostRouterInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostRouterInputProcessor(UOutpostInputRouter* InOwner)
		: Owner(InOwner)
	{
	}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyDown(InKeyEvent) : false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyUp(InKeyEvent) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& InAnalogEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreAnalog(InAnalogEvent) : false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseDown(MouseEvent) : false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseUp(MouseEvent) : false;
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent& InWheelEvent, const FPointerEvent*) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseWheel(InWheelEvent) : false;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseMove(MouseEvent) : false;
	}

	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("OutpostInputRouterProcessor");
	}

private:
	TWeakObjectPtr<UOutpostInputRouter> Owner;
};

// ---------------------------------------------------------------------------
// UOutpostInputRouter
// ---------------------------------------------------------------------------

UOutpostInputRouter* UOutpostInputRouter::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostInputRouter>() : nullptr;
}

void UOutpostInputRouter::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSettings>();
	Collection.InitializeDependency<UOutpostMenuSubsystem>();
	Collection.InitializeDependency<UOutpostInventoryUiSubsystem>();
	Collection.InitializeDependency<UOutpostQuestUiSubsystem>();
	Collection.InitializeDependency<UOutpostDroneBenchSubsystem>();

	SyncBindingsFromSettings();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
		{
			BindingsChangedHandle = Settings->OnBindingsChanged.AddUObject(this, &UOutpostInputRouter::SyncBindingsFromSettings);
		}
		if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			MenuResetHandle = Menu->OnResetGameplayInput.AddUObject(this, &UOutpostInputRouter::ResetAllGameplayInputs);
		}
		if (UOutpostInventoryUiSubsystem* InvUi = GI->GetSubsystem<UOutpostInventoryUiSubsystem>())
		{
			InvResetHandle = InvUi->OnResetGameplayInput.AddUObject(this, &UOutpostInputRouter::ResetAllGameplayInputs);
		}
		if (UOutpostQuestUiSubsystem* QuestUi = GI->GetSubsystem<UOutpostQuestUiSubsystem>())
		{
			QuestUiResetHandle = QuestUi->OnResetGameplayInput.AddUObject(this, &UOutpostInputRouter::ResetAllGameplayInputs);
		}
		if (UOutpostDroneBenchSubsystem* BenchUi = GI->GetSubsystem<UOutpostDroneBenchSubsystem>())
		{
			DroneBenchResetHandle = BenchUi->OnResetGameplayInput.AddUObject(this, &UOutpostInputRouter::ResetAllGameplayInputs);
		}
	}

	if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
	{
		InputProcessor = MakeShared<FOutpostRouterInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 5);
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UOutpostInputRouter::OnApplicationActivationChanged);
	}
	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostInputRouter::OnWorldBeginTearDown);
}

void UOutpostInputRouter::Deinitialize()
{
	Core.ResetAllInputs();
	Core.ClearAllCallbacks();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (BindingsChangedHandle.IsValid())
		{
			if (UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
			{
				Settings->OnBindingsChanged.Remove(BindingsChangedHandle);
			}
			BindingsChangedHandle.Reset();
		}
		if (MenuResetHandle.IsValid())
		{
			if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
			{
				Menu->OnResetGameplayInput.Remove(MenuResetHandle);
			}
			MenuResetHandle.Reset();
		}
		if (InvResetHandle.IsValid())
		{
			if (UOutpostInventoryUiSubsystem* InvUi = GI->GetSubsystem<UOutpostInventoryUiSubsystem>())
			{
				InvUi->OnResetGameplayInput.Remove(InvResetHandle);
			}
			InvResetHandle.Reset();
		}
		if (QuestUiResetHandle.IsValid())
		{
			if (UOutpostQuestUiSubsystem* QuestUi = GI->GetSubsystem<UOutpostQuestUiSubsystem>())
			{
				QuestUi->OnResetGameplayInput.Remove(QuestUiResetHandle);
			}
			QuestUiResetHandle.Reset();
		}
		if (DroneBenchResetHandle.IsValid())
		{
			if (UOutpostDroneBenchSubsystem* BenchUi = GI->GetSubsystem<UOutpostDroneBenchSubsystem>())
			{
				BenchUi->OnResetGameplayInput.Remove(DroneBenchResetHandle);
			}
			DroneBenchResetHandle.Reset();
		}
	}
	if (WorldTearDownHandle.IsValid())
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
		WorldTearDownHandle.Reset();
	}
	if (AppActivationHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(AppActivationHandle);
		AppActivationHandle.Reset();
	}
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();
	Super::Deinitialize();
}

void UOutpostInputRouter::SyncBindingsFromSettings()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (const UOutpostSettings* Settings = GI->GetSubsystem<UOutpostSettings>())
		{
			Core.SetBindings(Settings->GetData().KeyBindings, Settings->GetData().GamepadBindings);
		}
	}
}

bool UOutpostInputRouter::IsGameplayInputBlocked() const
{
	UGameInstance* GI = GetGameInstance();
	if (!GI) { return true; }
	UWorld* World = GI->GetWorld();
	if (!World || !World->IsGameWorld()) { return true; }
	if (const UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
	{
		// Single source of truth: any modal/overlay on the unified UI focus stack (Menu, Ending, Dialogue, DeathScreen, Questbook, Inventory, WorldMap) blocks combat input!
		if (Menu->IsMenuOpen() || Menu->GetTopUiLayer() != EOutpostUiLayer::None)
		{
			return true;
		}
	}
	if (const UOutpostInventoryUiSubsystem* InvUi = GI->GetSubsystem<UOutpostInventoryUiSubsystem>(); InvUi && InvUi->IsAnyWindowOpen())
	{
		return true;
	}
	if (const UOutpostQuestUiSubsystem* QuestUi = GI->GetSubsystem<UOutpostQuestUiSubsystem>(); QuestUi && QuestUi->IsQuestbookOpen())
	{
		return true;
	}
	if (const UOutpostConversationSubsystem* ConvUi = UOutpostConversationSubsystem::Get(World); ConvUi && ConvUi->IsConversationActive())
	{
		return true;
	}
	if (const UOutpostDroneBenchSubsystem* BenchUi = GI->GetSubsystem<UOutpostDroneBenchSubsystem>(); BenchUi && BenchUi->IsBenchOpen())
	{
		return true;
	}
	if (APlayerController* PC = GI->GetFirstLocalPlayerController(World))
	{
		if (const AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()); Hud && Hud->IsBlockingOverlayOpen())
		{
			return true;
		}
	}
	return false;
}

void UOutpostInputRouter::OnApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive)
	{
		Core.ResetAllInputs();
	}
}

void UOutpostInputRouter::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		Core.ResetAllInputs();
	}
}

void UOutpostInputRouter::NotifyActiveInputDevice(bool bGamepad)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			Menu->SetLastInputWasGamepad(bGamepad);
		}
		if (UOutpostInventoryUiSubsystem* InvUi = GI->GetSubsystem<UOutpostInventoryUiSubsystem>())
		{
			InvUi->SetLastInputWasGamepad(bGamepad);
		}
		if (UOutpostQuestUiSubsystem* QuestUi = GI->GetSubsystem<UOutpostQuestUiSubsystem>())
		{
			QuestUi->SetLastInputWasGamepad(bGamepad);
		}
	}
}

bool UOutpostInputRouter::HandlePreKeyDown(const FKeyEvent& KeyEvent)
{
	const FKey Key = KeyEvent.GetKey();
	if (Key.IsValid())
	{
		NotifyActiveInputDevice(Key.IsGamepadKey());
	}
	if (IsGameplayInputBlocked()) { return false; }
	Core.HandleKeyDown(Key, KeyEvent.IsRepeat());
	// If handling this key just opened an overlay (e.g. M opening the World Map), swallow the same KeyDown event
	// so Slate does not also forward it to the newly focused widget and immediately close it on the same press.
	if (IsGameplayInputBlocked())
	{
		return true;
	}
	return false;
}

bool UOutpostInputRouter::HandlePreKeyUp(const FKeyEvent& KeyEvent)
{
	Core.HandleKeyUp(KeyEvent.GetKey());
	return false;
}

bool UOutpostInputRouter::HandlePreAnalog(const FAnalogInputEvent& AnalogEvent)
{
	if (FMath::Abs(AnalogEvent.GetAnalogValue()) >= 0.25f)
	{
		NotifyActiveInputDevice(true);
	}
	if (IsGameplayInputBlocked()) { return false; }
	Core.HandleAnalogAxis(AnalogEvent.GetKey(), AnalogEvent.GetAnalogValue());
	return false;
}

bool UOutpostInputRouter::HandlePreMouseDown(const FPointerEvent& MouseEvent)
{
	NotifyActiveInputDevice(false);
	if (IsGameplayInputBlocked()) { return false; }
	Core.HandleKeyDown(MouseEvent.GetEffectingButton(), false);
	return false;
}

bool UOutpostInputRouter::HandlePreMouseUp(const FPointerEvent& MouseEvent)
{
	Core.HandleKeyUp(MouseEvent.GetEffectingButton());
	return false;
}

bool UOutpostInputRouter::HandlePreMouseWheel(const FPointerEvent& WheelEvent)
{
	NotifyActiveInputDevice(false);
	if (IsGameplayInputBlocked()) { return false; }
	const FKey WheelKey = WheelEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
	Core.HandleKeyDown(WheelKey, false);
	Core.HandleKeyUp(WheelKey);
	return false;
}

bool UOutpostInputRouter::HandlePreMouseMove(const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetCursorDelta().SizeSquared() >= 16.f)
	{
		NotifyActiveInputDevice(false);
	}
	return false;
}

void UOutpostInputRouter::Tick(float DeltaTime)
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	Core.Tick(DeltaTime);
}

bool UOutpostInputRouter::IsTickable() const
{
	return !IsTemplate() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

TStatId UOutpostInputRouter::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostInputRouter, STATGROUP_Tickables);
}

UWorld* UOutpostInputRouter::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}
