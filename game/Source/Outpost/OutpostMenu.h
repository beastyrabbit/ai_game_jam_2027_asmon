#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostMenu.generated.h"

class AGameModeBase;
class APlayerController;
class FOutpostMenuInputProcessor;
class SOutpostMenuWidget;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnOutpostMenuResetGameplayInput);

UENUM()
enum class EOutpostMenuScreen : uint8
{
	Closed,
	MainMenu,
	EscapeMenu,
	ConnectionOverlay,
};

/** Unified UI overlay stack layers so only the topmost open window owns input focus and mouse cursor. */
UENUM()
enum class EOutpostUiLayer : uint8
{
	None,
	WorldMap,
	Inventory,
	Questbook,
	DroneBench,
	Dialogue,
	DeathScreen,
	EndingScreen,
	MainOrEscapeMenu,
};

/**
 * Pure, unit-testable modal/floating window stack.
 * Enforces priority tiers: MainOrEscapeMenu > EndingScreen > DeathScreen/Dialogue > gameplay windows (Questbook/Inventory/WorldMap).
 * Only the topmost layer owns keyboard/controller focus and mouse cursor; closing restores the next layer below.
 */
struct FOutpostUiFocusStack
{
	static int32 GetLayerTier(EOutpostUiLayer Layer)
	{
		switch (Layer)
		{
		case EOutpostUiLayer::MainOrEscapeMenu: return 4;
		case EOutpostUiLayer::EndingScreen: return 3;
		case EOutpostUiLayer::DeathScreen:
		case EOutpostUiLayer::Dialogue: return 2;
		case EOutpostUiLayer::WorldMap:
		case EOutpostUiLayer::Inventory:
		case EOutpostUiLayer::Questbook:
		case EOutpostUiLayer::DroneBench: return 1;
		default: return 0;
		}
	}

	void Push(EOutpostUiLayer Layer)
	{
		if (Layer == EOutpostUiLayer::None) { return; }
		Stack.Remove(Layer);
		const int32 Tier = GetLayerTier(Layer);
		int32 InsertIdx = Stack.Num();
		while (InsertIdx > 0 && GetLayerTier(Stack[InsertIdx - 1]) > Tier)
		{
			--InsertIdx;
		}
		Stack.Insert(Layer, InsertIdx);
	}

	void Remove(EOutpostUiLayer Layer)
	{
		Stack.Remove(Layer);
	}

	void Clear()
	{
		Stack.Reset();
	}

	bool Contains(EOutpostUiLayer Layer) const
	{
		return Stack.Contains(Layer);
	}

	EOutpostUiLayer Top() const
	{
		return Stack.IsEmpty() ? EOutpostUiLayer::None : Stack.Last();
	}

	bool IsEmpty() const
	{
		return Stack.IsEmpty();
	}

	/** True when Layer is the topmost active layer, or no window is open (gameplay hotkeys allowed). */
	bool CanOpenOrReceiveInput(EOutpostUiLayer Layer) const
	{
		const EOutpostUiLayer CurTop = Top();
		if (CurTop == EOutpostUiLayer::None)
		{
			return true;
		}
		if (CurTop == Layer)
		{
			return true;
		}
		// Higher-tier modal layers (MainOrEscapeMenu / EndingScreen) strictly block lower layers.
		return GetLayerTier(Layer) > GetLayerTier(CurTop);
	}

	TArray<EOutpostUiLayer> Stack;
};

UENUM()
enum class EOutpostMenuSubPage : uint8
{
	None,
	Settings,
	Credits,
};

UENUM()
enum class EOutpostUnstuckDenyReason : uint8
{
	Allowed,
	Dead,
	Cooldown,
	NoAuthority,
	NoSafeSpot,
};

USTRUCT()
struct FOutpostMenuImagesConfig
{
	GENERATED_BODY()

	UPROPERTY() FString MainBackground = TEXT("Data/Menu/bg_main.jpg");
	UPROPERTY() FString TitleLogo = TEXT("Data/Menu/title_logo.png");
	UPROPERTY() FString TagIntact = TEXT("Data/Menu/tag_intact.png");
	UPROPERTY() FString TagSeam = TEXT("Data/Menu/tag_seam.png");
	UPROPERTY() FString Emblem = TEXT("Data/Menu/emblem.png");
	UPROPERTY() FString PlateFrame;
	UPROPERTY() FString PanelFrame;
};

USTRUCT()
struct FOutpostMenuColorsConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> Ink = { 0.925f, 0.886f, 0.784f, 1.f };
	UPROPERTY() TArray<float> InkBright = { 1.f, 0.953f, 0.831f, 1.f };
	UPROPERTY() TArray<float> Gold = { 1.f, 0.776f, 0.361f, 1.f };
	UPROPERTY() TArray<float> Dim = { 0.741f, 0.698f, 0.596f, 1.f };
	UPROPERTY() TArray<float> Danger = { 1.f, 0.478f, 0.345f, 1.f };
	UPROPERTY() TArray<float> DangerBg = { 0.624f, 0.184f, 0.110f, 1.f };
	UPROPERTY() TArray<float> PanelBg = { 0.067f, 0.063f, 0.059f, 0.94f };
	UPROPERTY() TArray<float> Border = { 0.490f, 0.455f, 0.392f, 1.f };
	UPROPERTY() TArray<float> Shadow = { 0.047f, 0.043f, 0.039f, 1.f };

	static FLinearColor ToLinearColor(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]);
		}
		if (Rgba.Num() == 3)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f);
		}
		return Fallback;
	}
};

USTRUCT()
struct FOutpostMenuLayoutConfig
{
	GENERATED_BODY()

	UPROPERTY() float TitleLeft = 83.f;
	UPROPERTY() float TitleTop = 69.f;
	UPROPERTY() float TitleWidth = 620.f;
	UPROPERTY() float TitleHeight = 214.f;
	UPROPERTY() float TagsLeft = 50.f;
	UPROPERTY() float TagsTop = 250.f;
	UPROPERTY() float TagsWidth = 330.f;
	UPROPERTY() float TagsHeight = 330.f;
	UPROPERTY() float LocationLeft = 96.f;
	UPROPERTY() float LocationTop = 132.f;
	UPROPERTY() float ListLeft = 64.f;
	UPROPERTY() float ListWidth = 440.f;
	UPROPERTY() float MainListTop = 548.f;
	UPROPERTY() float EscapeListTop = 334.f;
	UPROPERTY() float ItemHeight = 72.f;
	UPROPERTY() float SettingsItemHeight = 64.f;
	UPROPERTY() float PanelLeft = 780.f;
	UPROPERTY() float PanelTop = 58.f;
	UPROPERTY() float PanelWidth = 1076.f;
	UPROPERTY() float PanelHeight = 964.f;
	UPROPERTY() float PanelPadX = 60.f;
	UPROPERTY() float PanelPadTop = 48.f;
	UPROPERTY() float PanelPadBottom = 40.f;
	UPROPERTY() float FooterLeft = 96.f;
	UPROPERTY() float FooterBottom = 34.f;
	UPROPERTY() float EmblemSize = 52.f;
};

USTRUCT()
struct FOutpostPendulumTagConfig
{
	GENERATED_BODY()

	UPROPERTY() float AnchorX = 131.f;
	UPROPERTY() float AnchorY = 24.f;
	UPROPERTY() float ChainLength = 80.f;
	UPROPERTY() float RestChainAngle = 0.03f;
	UPROPERTY() float RestTagAngle = 0.07f;
	UPROPERTY() float FreqScale = 1.f;
};

USTRUCT()
struct FOutpostPendulumConfig
{
	GENERATED_BODY()

	UPROPERTY() float Scale = 0.352f;
	UPROPERTY() float HoleX = 92.f;
	UPROPERTY() float HoleY = 212.f;
	UPROPERTY() float AxisDegrees = 103.f;
	UPROPERTY() float CollisionOffset = 0.2f;
	UPROPERTY() float CollisionRestitution = 0.8f;
	UPROPERTY() int32 SparkCount = 34;
	UPROPERTY() FOutpostPendulumTagConfig TagA;
	UPROPERTY() FOutpostPendulumTagConfig TagB;
};

USTRUCT()
struct FOutpostResolutionOption
{
	GENERATED_BODY()

	UPROPERTY() int32 Width = 1920;
	UPROPERTY() int32 Height = 1080;
	UPROPERTY() FString Label = TEXT("1920 x 1080");
};

USTRUCT()
struct FOutpostLanguageOption
{
	GENERATED_BODY()

	UPROPERTY() FString Code = TEXT("en");
	UPROPERTY() FString NativeName = TEXT("English");
	UPROPERTY() bool FullyTranslated = true;
};

USTRUCT()
struct FOutpostMenuLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostMenuConfig
{
	GENERATED_BODY()

	UPROPERTY() FString VersionLabel = TEXT("Version 0.1");
	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FString CreditsFile = TEXT("Data/credits.txt");
	UPROPERTY() float UnstuckCooldownSeconds = 60.f;
	UPROPERTY() FOutpostMenuImagesConfig Images;
	UPROPERTY() FOutpostMenuColorsConfig Colors;
	UPROPERTY() FOutpostMenuLayoutConfig Layout;
	UPROPERTY() FOutpostPendulumConfig Pendulum;
	UPROPERTY() TArray<FOutpostResolutionOption> Resolutions;
	UPROPERTY() TArray<FOutpostLanguageOption> Languages;
	UPROPERTY() TArray<FOutpostActionBinding> DefaultKeyBindings;
	UPROPERTY() TArray<FOutpostActionBinding> DefaultGamepadBindings;
	UPROPERTY() TArray<FOutpostMenuLocEntry> Localization;
};

/** One label/value entry parsed from Content/Data/credits.txt. */
struct FOutpostCreditsEntry
{
	FString Label;
	FString Value;
};

/** One named section parsed from Content/Data/credits.txt. */
struct FOutpostCreditsSection
{
	FString Title;
	TArray<FOutpostCreditsEntry> Entries;
};

/** Axis-aligned 2D layout rectangle for menu hit-testing and unit tests. */
struct FOutpostMenuRect
{
	float Left = 0.f;
	float Top = 0.f;
	float Width = 0.f;
	float Height = 0.f;

	float Right() const { return Left + Width; }
	float Bottom() const { return Top + Height; }

	bool Contains(const FVector2f& Point) const
	{
		return Point.X >= Left && Point.X <= Right() && Point.Y >= Top && Point.Y <= Bottom();
	}

	bool Overlaps(const FOutpostMenuRect& Other) const
	{
		return Left < Other.Right() && Right() > Other.Left && Top < Other.Bottom() && Bottom() > Other.Top;
	}
};

/** Resolution-independent layout boxes computed for 1080p, 1440p, 4K and 21:9 ultrawide. */
struct FOutpostMenuLayoutMetrics
{
	FVector2f Viewport = FVector2f(1920.f, 1080.f);
	float Scale = 1.f;
	float SideInset = 0.f;
	float SafeMargin = 24.f;

	FOutpostMenuRect TitleRect;
	FOutpostMenuRect TagsRect;
	FOutpostMenuRect LocationRect;
	FOutpostMenuRect MainListRect;
	FOutpostMenuRect EscapeListRect;
	FOutpostMenuRect PanelRect;
	FOutpostMenuRect FooterRect;
};

/** Two coupled swinging dog tags (matches _bmad-output/interface/menue/marken.js). */
struct FOutpostDogTagState
{
	float AnchorX = 131.f;
	float AnchorY = 24.f;
	float ChainLength = 80.f;
	float RestChainAngle = 0.03f;
	float RestTagAngle = 0.07f;
	float FreqScale = 1.f;

	float ChainAngle = 0.03f;
	float TagAngle = 0.07f;
	float ChainVel = 0.f;
	float TagVel = 0.f;
	float SpinAngle = 0.f;
	float SpinVel = 0.f;

	FVector2f HingeLocalPos() const
	{
		return FVector2f(
			AnchorX - FMath::Sin(ChainAngle) * ChainLength,
			AnchorY + FMath::Cos(ChainAngle) * ChainLength);
	}
};

struct FOutpostDogTagPendulum
{
	FOutpostDogTagState Tags[2];
	float TimeSeconds = 0.f;
	float CollisionOffset = 0.2f;
	float CollisionRestitution = 0.8f;

	void Initialize(const FOutpostPendulumConfig& Config);
	void ResetToRest();
	void Step(float DeltaSeconds, bool bReducedMotion);
	void NudgeByPointerDeltaX(float DeltaLocalX, bool bReducedMotion);
};

/** Pure UI view-model derived from UOutpostSessionSubsystem state (never exposes server address or client key). */
struct FOutpostSessionOverlayModel
{
	bool bShowSearchingInline = false;
	bool bShowConnectionOverlay = false;
	bool bShowCancelButton = false;
	bool bShowPlayOfflineButton = false;
	bool bShowMainMenuButton = false;
	bool bShouldCloseMenu = false;
	int32 ReconnectSecondsRemaining = 0;
	float ReconnectProgress = 0.f;
	FString HeadlineText;
	FString DetailText;
};

/** Pure, unit-testable menu data, layout, localization, session overlay and server-side Unstuck validation helpers. */
namespace OutpostMenuRules
{
	/** Translates UOutpostSessionSubsystem state into menu UI visibility & countdowns without exposing secrets. */
	FOutpostSessionOverlayModel BuildSessionOverlayModel(
		EOutpostSessionState SessionState,
		float ReconnectSecondsRemaining,
		const FText& StatusNotice);

	/** Determines which menu screen should be shown after a world load/travel based on the live session state. */
	EOutpostMenuScreen ResolveDesiredScreenAfterWorldLoad(
		EOutpostSessionState SessionState,
		bool bAutoOpenMainMenuAllowed);

	/**
	 * Pure rule: true ONLY in Standalone (never Dedicated/Listen Server or Client) while the Main Menu
	 * is open OR is about to auto-open before the first menu tick. Escape Menu never pauses simulation.
	 */
	bool ShouldPauseSimulationInMenu(
		ENetMode NetMode,
		EOutpostMenuScreen Screen,
		EOutpostSessionState SessionState,
		bool bInitialCheckDone,
		bool bAutoOpenMainMenuAllowed);
	bool LoadConfigFromFile(const FString& FilePath, FOutpostMenuConfig& OutConfig, FString* OutError = nullptr);
	bool LoadCreditsFromFile(const FString& FilePath, TArray<FOutpostCreditsSection>& OutSections, FString* OutError = nullptr);
	void ParseCreditsText(const FString& RawText, TArray<FOutpostCreditsSection>& OutSections);

	void RegisterLocalization(const FOutpostMenuConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/** Builds the Main Menu action list: Play (when no save) vs Continue + New game (when a save exists). */
	void BuildMainMenuActions(bool bHasExistingSave, TArray<FName>& OutActionIds, TArray<FString>& OutLabels);

	FOutpostMenuLayoutMetrics ComputeLayoutMetrics(const FVector2f& ViewportSize, const FOutpostMenuConfig& Config);

	/** Evaluates whether a server-side Unstuck request is permitted (checks alive state and cooldown). */
	EOutpostUnstuckDenyReason EvaluateUnstuckRequest(
		bool bPlayerAlive,
		double NowSeconds,
		double LastUnstuckSeconds,
		float CooldownSeconds,
		int32& OutRemainingSeconds);

	/** Server-authoritative teleport back to a free Post Relief spawn spot (or range center). */
	EOutpostUnstuckDenyReason ExecuteServerUnstuckTeleport(APlayerController* PC, UWorld* World);
}

/**
 * Replicated component that carries client Unstuck requests to the server and returns server-validated feedback.
 * Attach to APlayerController or AOutpostCharacter on the server for full multiplayer RPC support;
 * single-player / listen-server sessions also work directly through UOutpostMenuSubsystem.
 */
UCLASS()
class UOutpostUnstuckComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOutpostUnstuckComponent();

	UFUNCTION(Server, Reliable)
	void ServerRequestUnstuck();

	UFUNCTION(Client, Reliable)
	void ClientUnstuckResult(bool bSuccess, const FString& MessageKey, int32 RemainingSeconds);

private:
	double LastUnstuckServerTime = -1000.0;
};

/**
 * Pure-Slate menu controller subsystem managing Main Menu, Escape Menu (online, unpaused),
 * Settings, Credits, keyboard/mouse/controller navigation and Unstuck dispatch.
 */
UCLASS()
class UOutpostMenuSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostMenuSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	EOutpostMenuScreen GetScreen() const { return CurrentScreen; }
	EOutpostMenuSubPage GetSubPage() const { return CurrentSubPage; }
	bool IsMenuOpen() const { return CurrentScreen != EOutpostMenuScreen::Closed; }

	/**
	 * True in Standalone when the Main Menu is currently open OR about to auto-open before the first menu tick.
	 * Always false on Dedicated Server, Listen Server, or Client so multiplayer simulation never pauses.
	 */
	bool IsSoloMainMenuSimulationHeld(const UWorld* World = nullptr) const;

	/** Applies or clears UWorld pause strictly in Standalone according to IsSoloMainMenuSimulationHeld(). */
	bool SyncSoloMainMenuSimulationPause(UWorld* World);

	/** Test helper: forces ShouldAutoOpenMainMenu() true even in headless automation tests without Slate viewport. */
	void SetForceAutoOpenMainMenuForTests(bool bForce) { bForceAutoOpenMainMenuForTests = bForce; }

	void OpenMainMenu();
	void OpenEscapeMenu();
	void OpenConnectionOverlay();
	void CloseMenu();
	void ToggleEscapeMenu();

	void PlayRequested();
	void PlayOfflineRequested();
	bool HasExistingSaveForMainMenu() const;
	void RefreshMainMenuSaveCache() const;
	int32 GetMainMenuSaveDiskCheckCountForTests() const { return MainMenuSaveDiskCheckCount; }
	const FString& GetLastStatusNoticeForTests() const { return LastStatusNotice; }
	bool NewGameRequested(FString* OutArchivedBackupPath = nullptr);
	void CancelSessionRequested();
	void ReturnToMainMenuRequested();
	bool IsLocalPlayerInParty() const;
	void LeavePartyRequested();
	void RequestUnstuck();
	void NotifyUnstuckFeedback(bool bSuccess, const FString& MessageKey, int32 RemainingSeconds);
	void QuitGameRequested();

	const FOutpostMenuConfig& GetConfig() const { return Config; }
	const TArray<FOutpostCreditsSection>& GetCredits() const { return CreditsSections; }
	UOutpostSettings* GetSettings() const;
	UOutpostSessionSubsystem* GetSession() const;
	FOutpostSessionOverlayModel GetSessionOverlayModel() const;

	// Runtime context shown in Escape Menu header (read from AOutpostHUD snapshot)
	FText GetEscapeLocationTitle() const;
	FText GetEscapeRegionLine() const;
	FText GetEscapeQuestLine() const;

	/** Called by the Slate input preprocessor on any key/mouse/gamepad event. */
	bool HandlePreProcessKeyDown(const FKeyEvent& KeyEvent);
	bool HandlePreProcessKeyUp(const FKeyEvent& KeyEvent);
	bool HandlePreProcessAnalog(const FAnalogInputEvent& AnalogEvent);
	bool HandlePreProcessMouseDown(const FPointerEvent& MouseEvent);
	bool HandlePreProcessMouseUp(const FPointerEvent& MouseEvent);
	bool HandlePreProcessMouseWheel(const FPointerEvent& WheelEvent);

	bool IsUsingGamepad() const { return bLastInputWasGamepad; }
	void SetLastInputWasGamepad(bool bGamepad);

	/** Unified window focus/cursor stack shared by Menu, Ending screen, Questbook, Inventory and World Map. */
	void PushUiLayer(EOutpostUiLayer Layer);
	void PopUiLayer(EOutpostUiLayer Layer);
	EOutpostUiLayer GetTopUiLayer() const { return UiFocusStack.Top(); }
	bool CanUiLayerReceiveInput(EOutpostUiLayer Layer) const { return UiFocusStack.CanOpenOrReceiveInput(Layer); }
	void SyncTopmostUiFocus();

	/** Fired whenever any menu opens or tears down so gameplay (OutpostInputRouter / OutpostCharacter) immediately stops fire and clears held states. */
	FOnOutpostMenuResetGameplayInput OnResetGameplayInput;

private:
	void LoadResources();
	void EnsureWidgetAttached();
	void RemoveWidget();
	void ApplyInputModeForScreen();
	void ReleaseMenuInputLock();
	void EnsureUnstuckComponentOnController(APlayerController* PC);
	void EnsureServerUnstuckComponents(UWorld* World);
	void OnGameModePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void OnApplicationActivationChanged(bool bIsActive);
	void OnPostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS);
	void OnWorldBeginTearDown(UWorld* World);
	void HandleSessionStateChanged(EOutpostSessionState NewState, const FText& StatusNotice);
	bool ShouldAutoOpenMainMenu(const UWorld* World) const;

	FOutpostMenuConfig Config;
	TArray<FOutpostCreditsSection> CreditsSections;

	EOutpostMenuScreen CurrentScreen = EOutpostMenuScreen::Closed;
	EOutpostMenuSubPage CurrentSubPage = EOutpostMenuSubPage::None;
	FOutpostUiFocusStack UiFocusStack;
	bool bInitialMainMenuChecked = false;
	bool bForceAutoOpenMainMenuForTests = false;
	bool bLastInputWasGamepad = false;
	bool bMenuInputLockApplied = false;
	TWeakObjectPtr<APlayerController> LockedPlayerController;
	double LastLocalUnstuckTime = -1000.0;
	mutable bool bCachedHasExistingSave = false;
	mutable bool bMainMenuSaveCacheValid = false;
	mutable uint64 CachedProfileFileRevision = 0;
	mutable int32 MainMenuSaveDiskCheckCount = 0;
	FString LastStatusNotice;

	TSharedPtr<SOutpostMenuWidget> MenuWidget;
	TSharedPtr<FOutpostMenuInputProcessor> InputProcessor;

	FDelegateHandle PostWorldInitHandle;
	FDelegateHandle WorldTearDownHandle;
	FDelegateHandle SessionStateHandle;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle AppActivationHandle;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedTextures;

	FSlateBrush BgMainBrush;
	FSlateBrush TitleLogoBrush;
	FSlateBrush TagIntactBrush;
	FSlateBrush TagSeamBrush;
	FSlateBrush EmblemBrush;
	FSlateBrush PlateFrameBrush;
	FSlateBrush PanelFrameBrush;
};
