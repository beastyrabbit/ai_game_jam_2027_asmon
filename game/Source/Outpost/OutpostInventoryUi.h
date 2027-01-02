#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostInventoryUi.generated.h"

class APlayerController;
class FOutpostInventoryInputProcessor;
class SOutpostInventoryWidget;
class UPointLightComponent;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;

DECLARE_MULTICAST_DELEGATE(FOnOutpostInvResetGameplayInput);

/** Window kinds managed by the floating I4b inventory UI (independently draggable, Esc closes topmost). */
UENUM()
enum class EOutpostInvWindowKind : uint8
{
	Character = 0,
	Bag = 1,
	Inspect = 2,
	Box = 3,
};

/** Category filter bar at the top of the Bag window. */
UENUM()
enum class EOutpostBagFilterTab : uint8
{
	All = 0,
	Weapons = 1,
	Armour = 2,
	Extras = 3,
	Supplies = 4,
};

USTRUCT()
struct FOutpostInvRectConfig
{
	GENERATED_BODY()

	UPROPERTY() float Left = 24.f;
	UPROPERTY() float Top = 64.f;
	UPROPERTY() float Width = 540.f;
	UPROPERTY() float Height = 936.f;
};

USTRUCT()
struct FOutpostInvColorsConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> PanelBg = { 0.055f, 0.051f, 0.047f, 0.94f };
	UPROPERTY() TArray<float> HeaderBg = { 0.086f, 0.078f, 0.071f, 0.98f };
	UPROPERTY() TArray<float> SlotBg = { 0.094f, 0.086f, 0.078f, 0.90f };
	UPROPERTY() TArray<float> Border = { 0.435f, 0.400f, 0.345f, 1.f };
	UPROPERTY() TArray<float> Ink = { 0.925f, 0.886f, 0.784f, 1.f };
	UPROPERTY() TArray<float> InkBright = { 1.f, 0.953f, 0.831f, 1.f };
	UPROPERTY() TArray<float> Dim = { 0.710f, 0.667f, 0.569f, 1.f };
	UPROPERTY() TArray<float> Gold = { 1.f, 0.776f, 0.361f, 1.f };
	UPROPERTY() TArray<float> ValidGreen = { 0.306f, 0.780f, 0.424f, 0.34f };
	UPROPERTY() TArray<float> ValidGreenBorder = { 0.420f, 0.910f, 0.529f, 0.95f };
	UPROPERTY() TArray<float> InvalidRed = { 0.824f, 0.239f, 0.188f, 0.32f };
	UPROPERTY() TArray<float> InvalidRedStripe = { 0.961f, 0.349f, 0.278f, 0.78f };
	UPROPERTY() TArray<float> Better = { 0.451f, 0.878f, 0.537f, 1.f };
	UPROPERTY() TArray<float> Worse = { 1.f, 0.455f, 0.365f, 1.f };
	UPROPERTY() TArray<float> TierGray = { 0.608f, 0.588f, 0.553f, 1.f };
	UPROPERTY() TArray<float> TierCommon = { 0.937f, 0.914f, 0.863f, 1.f };
	UPROPERTY() TArray<float> TierUncommon = { 0.427f, 0.816f, 0.471f, 1.f };
	UPROPERTY() TArray<float> TierRare = { 0.369f, 0.678f, 0.961f, 1.f };
	UPROPERTY() TArray<float> TierEpic = { 0.749f, 0.467f, 0.953f, 1.f };
	UPROPERTY() TArray<float> TierLegendary = { 1.f, 0.714f, 0.247f, 1.f };

	static FLinearColor ToLinear(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]); }
		if (Rgba.Num() == 3) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f); }
		return Fallback;
	}
};

USTRUCT()
struct FOutpostInvImageMapEntry
{
	GENERATED_BODY()

	UPROPERTY() FString DefId;
	UPROPERTY() FString ImagePath;
};

USTRUCT()
struct FOutpostInvMeshMapEntry
{
	GENERATED_BODY()

	UPROPERTY() FString DefId;
	UPROPERTY() FString MeshAssetPath;
};

USTRUCT()
struct FOutpostInvLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostInventoryUiConfig
{
	GENERATED_BODY()

	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FString StageBackgroundImage = TEXT("Data/Inventory/buehne.jpg");
	UPROPERTY() FString BagClothImage = TEXT("Data/Inventory/stoff.jpg");
	UPROPERTY() float PermanentInstallHoldSeconds = 1.1f;
	UPROPERTY() FOutpostInvRectConfig DefaultCharacterRect;
	UPROPERTY() FOutpostInvRectConfig DefaultBagRect;
	UPROPERTY() FOutpostInvRectConfig DefaultInspectRect;
	UPROPERTY() float DefaultBoxWidth = 420.f;
	UPROPERTY() float DefaultBoxHeight = 430.f;
	UPROPERTY() FOutpostInvColorsConfig Colors;
	UPROPERTY() TArray<FOutpostInvImageMapEntry> ItemImages;
	UPROPERTY() TArray<FOutpostInvMeshMapEntry> ItemMeshes;
	UPROPERTY() TArray<FOutpostInvLocEntry> Localization;
};

/** Saved normalized window positions (persisted to Saved/Config/OutpostWindowLayout.json). */
USTRUCT()
struct FOutpostSavedWindowPos
{
	GENERATED_BODY()

	UPROPERTY() FString WindowKey;
	UPROPERTY() float NormX = 0.f;
	UPROPERTY() float NormY = 0.f;
};

USTRUCT()
struct FOutpostWindowLayoutSave
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostSavedWindowPos> Positions;
};

/** Pure axis-aligned 2D rectangle for layout math and hit-testing. */
struct FOutpostInvRect
{
	float Left = 0.f;
	float Top = 0.f;
	float Width = 0.f;
	float Height = 0.f;

	float Right() const { return Left + Width; }
	float Bottom() const { return Top + Height; }

	bool Contains(const FVector2f& Pt) const
	{
		return Pt.X >= Left && Pt.X <= Right() && Pt.Y >= Top && Pt.Y <= Bottom();
	}

	bool Overlaps(const FOutpostInvRect& Other) const
	{
		return Left < Other.Right() && Right() > Other.Left && Top < Other.Bottom() && Bottom() > Other.Top;
	}

	bool OverlapsHudRect(const FOutpostHudRect& Other) const
	{
		return Left < Other.Right() && Right() > Other.Left && Top < Other.Bottom() && Bottom() > Other.Top;
	}
};

/**
 * Pure, unit-testable hold-to-confirm state machine for permanent installs
 * (weapon seals and armor mods; requires continuous 1.1 s hold).
 */
struct FOutpostHoldConfirmState
{
	bool bHolding = false;
	int64 TargetItemId = 0;
	int64 PartItemId = 0;
	float ElapsedSeconds = 0.f;
	float RequiredSeconds = 1.1f;

	void Begin(int64 InTargetItemId, int64 InPartItemId, float InRequiredSeconds = 1.1f)
	{
		bHolding = true;
		TargetItemId = InTargetItemId;
		PartItemId = InPartItemId;
		ElapsedSeconds = 0.f;
		RequiredSeconds = FMath::Max(0.1f, InRequiredSeconds);
	}

	void Cancel()
	{
		bHolding = false;
		TargetItemId = 0;
		PartItemId = 0;
		ElapsedSeconds = 0.f;
	}

	float Progress() const
	{
		return bHolding ? FMath::Clamp(ElapsedSeconds / FMath::Max(0.1f, RequiredSeconds), 0.f, 1.f) : 0.f;
	}

	/** Advances hold timer; returns true once when hold completes and resets state. */
	bool Tick(float DeltaSeconds, int64& OutTargetItemId, int64& OutPartItemId)
	{
		if (!bHolding)
		{
			return false;
		}
		ElapsedSeconds += FMath::Max(0.f, DeltaSeconds);
		if (ElapsedSeconds >= RequiredSeconds)
		{
			OutTargetItemId = TargetItemId;
			OutPartItemId = PartItemId;
			Cancel();
			return true;
		}
		return false;
	}
};

/**
 * Pure, unit-testable grid grab/move/rotate controller state (works identically for Controller D-Pad/Stick and Keyboard).
 * Enables picking up any bag/box item, moving it cell-by-cell with live green / red-striped validity preview,
 * rotating 90 degrees (R / Controller X or R3), placing via server-authoritative RequestMoveItem, or cancelling cleanly.
 */
struct FOutpostGridGrabState
{
	bool bActive = false;
	int64 ItemInstanceId = 0;
	FName SourceContainerId = NAME_None;
	int32 SourceX = 0;
	int32 SourceY = 0;
	bool bSourceRotated = false;

	FName TargetContainerId = NAME_None;
	int32 TargetX = 0;
	int32 TargetY = 0;
	bool bTargetRotated = false;
	int32 BaseWidth = 1;
	int32 BaseHeight = 1;
	bool bCanPlace = false;

	int32 EffectiveWidth() const { return bTargetRotated ? BaseHeight : BaseWidth; }
	int32 EffectiveHeight() const { return bTargetRotated ? BaseWidth : BaseHeight; }

	void Begin(const FOutpostItemInstance& Item, int32 InBaseW, int32 InBaseH)
	{
		bActive = true;
		ItemInstanceId = Item.InstanceId;
		SourceContainerId = Item.ContainerId;
		SourceX = Item.GridX;
		SourceY = Item.GridY;
		bSourceRotated = Item.bRotated;
		TargetContainerId = Item.ContainerId;
		TargetX = Item.GridX;
		TargetY = Item.GridY;
		bTargetRotated = Item.bRotated;
		BaseWidth = FMath::Max(1, InBaseW);
		BaseHeight = FMath::Max(1, InBaseH);
		bCanPlace = true;
	}

	void Cancel()
	{
		bActive = false;
		ItemInstanceId = 0;
		bCanPlace = false;
	}

	void MoveBy(int32 DeltaX, int32 DeltaY, int32 ContainerColumns, int32 MaxRows)
	{
		if (!bActive) { return; }
		const int32 MaxX = FMath::Max(0, ContainerColumns - EffectiveWidth());
		const int32 MaxY = FMath::Max(0, MaxRows - EffectiveHeight());
		TargetX = FMath::Clamp(TargetX + DeltaX, 0, MaxX);
		TargetY = FMath::Clamp(TargetY + DeltaY, 0, MaxY);
	}

	void ToggleRotate(int32 ContainerColumns, int32 MaxRows)
	{
		if (!bActive) { return; }
		bTargetRotated = !bTargetRotated;
		const int32 MaxX = FMath::Max(0, ContainerColumns - EffectiveWidth());
		const int32 MaxY = FMath::Max(0, MaxRows - EffectiveHeight());
		TargetX = FMath::Clamp(TargetX, 0, MaxX);
		TargetY = FMath::Clamp(TargetY, 0, MaxY);
	}
};

/**
 * Optimistic in-flight move preview awaiting authoritative server approval (PendingServerApproval).
 * Rendered slightly faded at the requested target cell until OnInventoryOpCompleted confirms or rejects it.
 */
struct FOutpostPendingUiMove
{
	uint32 ClientRequestId = 0;
	int64 ItemInstanceId = 0;
	FName TargetContainerId = NAME_None;
	int32 TargetX = 0;
	int32 TargetY = 0;
	bool bTargetRotated = false;
};

/** Pure, unit-testable layout, persistence, localization and controller-grid rules for I4b. */
namespace OutpostInventoryUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostInventoryUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostInventoryUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/**
	 * Maps an authoritative server rejection code to a short non-blocking notice (EN/DE).
	 * Returns empty text for Success, PendingServerApproval, or silent StaleTransaction snapbacks.
	 */
	FText FormatOpRejectionNotice(EOutpostInventoryOpResult Result);

	/** Computes default anchored rects for Character (left), Bag (right) and Inspect (center) while keeping CenterClearZone clear. */
	void ComputeDefaultWindowRects(
		const FVector2f& ViewportSize,
		const FOutpostInventoryUiConfig& Config,
		const FOutpostHudConfig& HudConfig,
		FOutpostInvRect& OutCharacterRect,
		FOutpostInvRect& OutBagRect,
		FOutpostInvRect& OutInspectRect);

	/** Clamps a floating window inside the viewport while keeping at least its title bar reachable. */
	FOutpostInvRect ClampWindowToViewport(const FOutpostInvRect& Rect, const FVector2f& ViewportSize, float Margin = 12.f);

	/** Evaluates whether the current grab/drag footprint fits in TargetContainer (for green vs red-striped preview). */
	bool EvaluatePlacementValidity(
		const UOutpostInventoryComponent& Inventory,
		const UOutpostItemDatabase& Database,
		int64 ItemInstanceId,
		FName TargetContainerId,
		int32 TargetX,
		int32 TargetY,
		bool bTargetRotated);

	/** True for attachments/mods whose prototype artwork is locked and must render as clean procedural outlines. */
	bool UsesProceduralOutlineArt(EOutpostItemCategory Category);

	bool SaveWindowLayoutToFile(const FOutpostWindowLayoutSave& Layout, const FString& FilePath, FString* OutError = nullptr);
	bool LoadWindowLayoutFromFile(const FString& FilePath, FOutpostWindowLayoutSave& OutLayout, FString* OutError = nullptr);
	FString GetDefaultWindowLayoutPath();
}

/**
 * Isolated off-world 3D inspection stage actor.
 * Uses USceneCaptureComponent2D with bCaptureEveryFrame = false and bCaptureOnMovement = false:
 * renders ONLY on-demand while the Inspect window is open and a 3D UStaticMesh exists for the item.
 * When closed (or when no 3D model exists yet), zero captures occur and the UI displays the painted 2D artwork.
 */
UCLASS(NotPlaceable)
class AOutpostInspectStageActor : public AActor
{
	GENERATED_BODY()

public:
	AOutpostInspectStageActor();

	void ConfigureRenderTarget(int32 SizePx = 512);
	bool SetInspectedMesh(UStaticMesh* Mesh);
	void SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor, bool bAimPreview);
	void CaptureNowIfActive();
	void SetStageActive(bool bActive);

	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }
	bool HasActiveMesh() const { return bHasMesh; }

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> RootPivot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> SceneCapture;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> KeyLight;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> FillLight;

	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	bool bStageActive = false;
	bool bHasMesh = false;
	float BaseCameraDistance = 115.f;
};

/**
 * Pure-Slate subsystem managing the independently draggable Character (C), Bag (B), Inspect (F)
 * and Box windows over the live online game, coupled exclusively to UOutpostItemDatabase and
 * UOutpostInventoryComponent (server-authoritative Request* API with ExpectedSeq).
 */
UCLASS()
class UOutpostInventoryUiSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostInventoryUiSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	bool IsAnyWindowOpen() const;
	TSharedPtr<SWidget> GetFocusWidget() const;
	bool IsWindowOpen(EOutpostInvWindowKind Kind) const;
	bool IsBoxWindowOpen(int64 BoxInstanceId) const;

	void ToggleCharacterWindow();
	void ToggleBagWindow();
	void OpenInspectForItem(int64 ItemInstanceId);
	void ToggleInspectActiveWeapon();
	void OpenOrFocusBoxWindow(int64 BoxInstanceId);
	void CloseBoxWindow(int64 BoxInstanceId);
	/** Closes only the topmost open window (Esc / Controller B). Returns true if a window was closed. */
	bool CloseTopmostWindow();
	void CloseAllWindows();

	const FOutpostInventoryUiConfig& GetConfig() const { return Config; }
	const FOutpostHudConfig& GetHudConfig() const { return HudConfig; }
	const UOutpostItemDatabase* GetDatabase() const;
	UOutpostInventoryComponent* GetInventory() const;

	/** Finds painted texture brush for DefId, or nullptr if the item uses a procedural placeholder outline. */
	const FSlateBrush* FindItemArtBrush(FName DefId) const;
	const FSlateBrush* GetStageBgBrush() const { return StageBgBrush.GetResourceObject() ? &StageBgBrush : nullptr; }
	const FSlateBrush* GetBagClothBrush() const { return BagClothBrush.GetResourceObject() ? &BagClothBrush : nullptr; }
	const FSlateBrush* GetInspect3DBrush() const { return bInspect3DAvailable ? &Inspect3DBrush : nullptr; }

	/** Updates on-demand 3D capture stage for Inspect window (returns true if a 3D mesh is active). */
	bool SyncInspectStage(FName DefId, float YawDeg, float PitchDeg, float ZoomFactor, bool bAimPreview);
	void DeactivateInspectStage();

	/** Persists window position immediately when dragging ends. */
	void SaveWindowPosition(const FString& WindowKey, float NormX, float NormY);
	bool FindSavedWindowPosition(const FString& WindowKey, float& OutNormX, float& OutNormY) const;

	bool IsUsingGamepad() const { return bLastInputWasGamepad; }
	void SetLastInputWasGamepad(bool bGamepad) { bLastInputWasGamepad = bGamepad; }
	void BindRouterBagActionIfNeeded();

	/** Fired when any inventory window opens or tears down so gameplay stops fire and clears held movement/aim states. */
	FOnOutpostInvResetGameplayInput OnResetGameplayInput;

	// Slate input preprocessor callbacks
	bool HandlePreKeyDown(const FKeyEvent& KeyEvent);
	bool HandlePreKeyUp(const FKeyEvent& KeyEvent);
	bool HandlePreAnalog(const FAnalogInputEvent& AnalogEvent);
	bool HandlePreMouseDown(const FPointerEvent& MouseEvent);
	bool HandlePreMouseUp(const FPointerEvent& MouseEvent);

private:
	void LoadResources();
	void EnsureWidgetAttached();
	void RemoveWidget();
	void BindInventoryEventsIfNeeded();
	void UnbindInventoryEvents();
	void UnbindRouterBagAction();
	void HandleInventoryChanged(uint32 TransactionSeq);
	void HandleSoulReadyChanged(int64 ItemInstanceId, bool bReady);
	void HandleInventoryOpCompleted(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 ServerTransactionSeq);
	void UpdateInputMode();
	void ReleaseInputLock();
	void OnApplicationActivationChanged(bool bIsActive);
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostInventoryUiConfig Config;
	FOutpostHudConfig HudConfig;
	FOutpostWindowLayoutSave SavedLayout;

	TSharedPtr<SOutpostInventoryWidget> InventoryWidget;
	TSharedPtr<FOutpostInventoryInputProcessor> InputProcessor;

	TWeakObjectPtr<UOutpostInventoryComponent> BoundInventory;
	FDelegateHandle InventoryChangedHandle;
	FDelegateHandle SoulReadyHandle;
	FDelegateHandle InventoryOpCompletedHandle;
	FDelegateHandle WorldTearDownHandle;
	FDelegateHandle AppActivationHandle;
	FDelegateHandle RouterBagHandle;

	bool bLastInputWasGamepad = false;
	bool bInputLockApplied = false;
	TWeakObjectPtr<APlayerController> LockedPC;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedTextures;

	TMap<FName, FSlateBrush> ItemArtBrushes;
	TMap<FName, FString> ItemMeshPaths;
	FSlateBrush StageBgBrush;
	FSlateBrush BagClothBrush;

	TWeakObjectPtr<AOutpostInspectStageActor> InspectStageActor;
	FSlateBrush Inspect3DBrush;
	FName LastInspectMeshDefId = NAME_None;
	bool bInspect3DAvailable = false;
};
