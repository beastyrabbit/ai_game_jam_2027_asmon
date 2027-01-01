#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostDeathUi.generated.h"

class FOutpostDeathUiInputProcessor;
class SOutpostDeathUiWidget;
class SWidget;

DECLARE_MULTICAST_DELEGATE(FOnOutpostDeathUiAction);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostDeathUiBoolAction, bool);

/** Display phase pushed by gameplay/rescue logic into the pure-Slate death & drone HUD. */
UENUM()
enum class EOutpostDeathUiPhase : uint8
{
	None = 0,
	Downed = 1,
	DroneFlight = 2,
	SerumInject = 3,
	RevivedProtection = 4,
};

/** One recent damage hit (killing blow or up to two preceding hits shown on the downed screen). */
USTRUCT()
struct FOutpostDamageHitEntry
{
	GENERATED_BODY()

	UPROPERTY() FName AttackerTypeId = NAME_None;
	UPROPERTY() FString AttackerNameEn;
	UPROPERTY() FString AttackerNameDe;
	UPROPERTY() FName AttackId = NAME_None;
	UPROPERTY() FString AttackNameEn;
	UPROPERTY() FString AttackNameDe;
	UPROPERTY() float DamageAmount = 0.f;
	UPROPERTY() float SecondsBeforeDeath = 0.f;
};

/**
 * Complete read-only state snapshot pushed from gameplay / rescue-drone logic (jam/spiel) into UOutpostDeathUiSubsystem.
 * The UI owns no gameplay authority — it only renders these values and emits user intent via delegates.
 */
USTRUCT()
struct FOutpostDeathUiState
{
	GENERATED_BODY()

	UPROPERTY() EOutpostDeathUiPhase Phase = EOutpostDeathUiPhase::None;

	// Downed screen data (no blood, fluids are never red; serum is amber)
	UPROPERTY() FOutpostDamageHitEntry KillingHit;
	/** Up to two hits received immediately before the killing blow. */
	UPROPERTY() TArray<FOutpostDamageHitEntry> PriorHits;
	UPROPERTY() FString CounterTipOverrideEn;
	UPROPERTY() FString CounterTipOverrideDe;

	// Safe-point & drone flight state
	UPROPERTY() FString SafePointNameEn = TEXT("the north gate");
	UPROPERTY() FString SafePointNameDe = TEXT("dem Nordtor");
	UPROPERTY() float DistanceToBodyMeters = 0.f;
	UPROPERTY() bool bDroneInSerumRange = false;
	/** True when the body is unreachable/overrun and the drone will land on a clear spot up to 10 m away. */
	UPROPERTY() bool bLandingOffsetActive = false;
	UPROPERTY() bool bAutopilotActive = false;
	/** 0..1 progress while holding E / Controller A to administer amber serum. */
	UPROPERTY() float SerumHoldProgress = 0.f;
	/** 0..1 animation progress during the 1.5 s serum delivery clip. */
	UPROPERTY() float SerumInjectProgress = 0.f;

	// Projected 2D marker over the downed body (normalized 0..1 screen coordinates)
	UPROPERTY() bool bHasBodyScreenPos = false;
	UPROPERTY() FVector2f BodyScreenPosNorm = FVector2f(0.5f, 0.45f);

	// Squad & Boss rules
	UPROPERTY() bool bAllyComingToRevive = false;
	UPROPERTY() FString AllyName;
	UPROPERTY() float AllyReviveProgress = 0.f;
	UPROPERTY() bool bWaitingAtBossEntrance = false;
	UPROPERTY() bool bSquadWipedAtBoss = false;

	// Post-revive 3 s protection banner
	UPROPERTY() FString RevivedByAllyName;
	UPROPERTY() FString RevivedByAllyLineEn;
	UPROPERTY() FString RevivedByAllyLineDe;
	UPROPERTY() float ProtectionSecondsRemaining = 0.f;
};

USTRUCT()
struct FOutpostDeathColorsConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> Backdrop = { 0.035f, 0.031f, 0.028f, 0.72f };
	UPROPERTY() TArray<float> PanelBg = { 0.062f, 0.057f, 0.052f, 0.94f };
	UPROPERTY() TArray<float> Border = { 0.435f, 0.400f, 0.345f, 1.f };
	UPROPERTY() TArray<float> Ink = { 0.941f, 0.902f, 0.808f, 1.f };
	UPROPERTY() TArray<float> InkBright = { 1.f, 0.965f, 0.863f, 1.f };
	UPROPERTY() TArray<float> Dim = { 0.710f, 0.667f, 0.569f, 1.f };
	/** Serum liquid color — strictly warm amber, NEVER red. */
	UPROPERTY() TArray<float> AmberSerum = { 0.910f, 0.659f, 0.220f, 1.f };
	UPROPERTY() TArray<float> AmberGlow = { 0.988f, 0.788f, 0.369f, 1.f };
	UPROPERTY() TArray<float> AllySafe = { 0.447f, 0.824f, 0.580f, 1.f };
	UPROPERTY() TArray<float> AlertWarm = { 0.890f, 0.565f, 0.235f, 1.f };

	static FLinearColor ToLinear(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]); }
		if (Rgba.Num() == 3) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f); }
		return Fallback;
	}
};

USTRUCT()
struct FOutpostDeathCounterTipConfig
{
	GENERATED_BODY()

	UPROPERTY() FString AttackerType;
	UPROPERTY() FString AttackId;
	UPROPERTY() FString TipEn;
	UPROPERTY() FString TipDe;
};

USTRUCT()
struct FOutpostDeathLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostDeathUiConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FOutpostDeathColorsConfig Colors;
	UPROPERTY() TArray<FOutpostDeathCounterTipConfig> CounterTips;
	UPROPERTY() TArray<FOutpostDeathLocEntry> Localization;
};

/** Pure, unit-testable rules for I6b death & rescue-drone UI. */
namespace OutpostDeathUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostDeathUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostDeathUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/** Resolves a concise 1-sentence counter tip from state override or death_ui.json by attacker/attack. */
	FString ResolveCounterTip(const FOutpostDeathUiState& State, const FOutpostDeathUiConfig& Config, bool bGerman);

	/** Formats distance to downed body in whole meters (e.g. "96 m"). */
	FString FormatDistanceMeters(float DistanceMeters);

	/** Resolves strictly localized EN/DE attacker names so German enemies.json names never leak into English UI. */
	FString ResolveAttackerDisplayName(FName AttackerTypeId, const FString& FallbackEn, const FString& FallbackDe, bool bGerman);

	/** Resolves strictly localized EN/DE attack names for the death summary. */
	FString ResolveAttackDisplayName(FName AttackId, const FString& FallbackEn, const FString& FallbackDe, bool bGerman);

	/** Verifies that a fluid/serum color is amber (warm gold-orange) and NEVER blood-red. */
	bool IsAmberFluidColorSafe(const FLinearColor& Color);
}

/**
 * Pure-Slate subsystem rendering the I6b death screen, rescue-drone flight helper, body distance marker,
 * amber serum hold gauge and 3-second revive protection notice. Receives state snapshots from gameplay code.
 */
UCLASS()
class UOutpostDeathUiSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostDeathUiSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/** Pushes the current authoritative state snapshot from gameplay/drone logic. */
	void SetState(const FOutpostDeathUiState& NewState);
	void ClearState();
	const FOutpostDeathUiState& GetState() const { return State; }
	EOutpostDeathUiPhase GetPhase() const { return State.Phase; }
	bool IsDownedScreenBlockingInput() const { return State.Phase == EOutpostDeathUiPhase::Downed; }
	bool IsAnyDeathUiActive() const { return State.Phase != EOutpostDeathUiPhase::None; }
	bool ShouldShowFirstSerumHint() const { return bShowingFirstSerumHint; }
	TSharedPtr<SWidget> GetFocusWidget() const;

	const FOutpostDeathUiConfig& GetConfig() const { return Config; }

	/** User intent callbacks observed by gameplay/drone logic (jam/spiel). */
	FOnOutpostDeathUiAction OnRequestSendDrone;
	FOnOutpostDeathUiAction OnRequestToggleAutopilot;
	FOnOutpostDeathUiBoolAction OnSerumHoldChanged;

	/** Triggered by UI button, E / Controller A (Downed) or T / Controller Y (Autopilot). */
	void RequestSendDrone();
	void RequestToggleAutopilot();
	void SetSerumHoldInput(bool bHeld);

private:
	void EnsureWidgetAttached();
	void RemoveWidget();
	void SyncFocusStack(EOutpostDeathUiPhase OldPhase, EOutpostDeathUiPhase NewPhase);
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostDeathUiConfig Config;
	FOutpostDeathUiState State;
	bool bSerumHoldInputActive = false;
	bool bShowingFirstSerumHint = false;
	float FirstSerumHintElapsed = 0.f;
	FDelegateHandle WorldTearDownHandle;

	TSharedPtr<SOutpostDeathUiWidget> Widget;
	TSharedPtr<FOutpostDeathUiInputProcessor> InputProcessor;
	TWeakObjectPtr<UGameViewportClient> AttachedViewport;
};
