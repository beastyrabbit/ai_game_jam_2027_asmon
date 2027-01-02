#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "OutpostDroneData.h"
#include "OutpostInventory.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OutpostDroneBench.generated.h"

class APlayerController;
class FOutpostDroneBenchInputProcessor;
class SOutpostDroneBenchWidget;
class SWidget;
struct FStreamableHandle;
class UPointLightComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;

DECLARE_MULTICAST_DELEGATE(FOnOutpostBenchResetGameplayInput);

/** Filter tab in the left blueprint list of the Drone Workbench window. */
UENUM()
enum class EOutpostDroneBenchFilter : uint8
{
	All = 0,
	Unlocked = 1,
	Ready = 2,
};

USTRUCT()
struct FOutpostDroneBenchColorsConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> PanelBg = { 0.055f, 0.051f, 0.047f, 0.95f };
	UPROPERTY() TArray<float> HeaderBg = { 0.086f, 0.078f, 0.071f, 0.98f };
	UPROPERTY() TArray<float> SlotBg = { 0.094f, 0.086f, 0.078f, 0.92f };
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

	static FLinearColor ToLinear(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]); }
		if (Rgba.Num() == 3) { return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f); }
		return Fallback;
	}
};

USTRUCT()
struct FOutpostDroneBenchLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostDroneBenchUiConfig
{
	GENERATED_BODY()

	UPROPERTY() float ReferenceWidth = 1920.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() FString DisplayFontFile = TEXT("Fonts/Rokkitt[wght].ttf");
	UPROPERTY() FString BodyFontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FString StageBackgroundImage = TEXT("Data/Inventory/buehne.jpg");
	UPROPERTY() float WindowWidth = 1460.f;
	UPROPERTY() float WindowHeight = 860.f;
	UPROPERTY() FOutpostDroneBenchColorsConfig Colors;
	UPROPERTY() TArray<FOutpostDroneBenchLocEntry> Localization;
};

/** Full readiness breakdown evaluated for the selected blueprint + swapped parts in the workbench. */
struct FOutpostDroneCraftReadiness
{
	bool bCanBuild = false;
	bool bBlueprintUnlocked = false;
	bool bConfigurationValid = false;
	bool bModelAvailable = false;
	bool bHasMaterials = false;
	FOutpostDroneValidationResult Validation;
	FString BlockedReasonEn;
	FString BlockedReasonDe;
};

/** Pure, unit-testable workbench configuration, readiness, slot-label and proximity rules. */
namespace OutpostDroneBenchRules
{
	inline constexpr float WorkbenchInteractRadiusCm = 360.f;

	bool LoadConfigFromFile(const FString& FilePath, FOutpostDroneBenchUiConfig& OutConfig, FString* OutError = nullptr);
	void RegisterLocalization(const FOutpostDroneBenchUiConfig& Config);
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);
	FText GetSlotDisplayName(FName SlotId);

	/** True ONLY in non-shipping developer builds when outpost.DroneBenchShowAll is enabled. Always false in Shipping. */
	bool ShouldShowFullDevCatalog();

	/** True iff the workbench may appear in game (at least one blueprint has an installed 3D model, or dev catalog active). */
	bool IsWorkbenchAvailableInGame(const UOutpostDroneDatabase& DroneDb, bool bIncludeMissingModels = false);

	/** Evaluates unlock status, part combination rules, live 3D model presence and material counts. */
	FOutpostDroneCraftReadiness EvaluateCraftReadiness(
		const UOutpostDroneDatabase& DroneDb,
		const UOutpostInventoryComponent* Inventory,
		FName PlanId,
		const TArray<FOutpostDroneSlotSelection>& Selections);

	/** Filters blueprints for the left workbench list. In shipping/live play strictly hides blueprints without a 3D model. */
	TArray<FName> FilterBlueprints(
		const UOutpostDroneDatabase& DroneDb,
		const UOutpostInventoryComponent* Inventory,
		EOutpostDroneBenchFilter Filter,
		bool bIncludeMissingModels = false);

	/** Checks whether PawnLocation is near Bodkin / his Post Relief workshop for E-key bench access. */
	bool IsNearDroneWorkbench(const UWorld* World, const FVector& PawnLocation);
}

/**
 * Isolated on-demand 3D preview stage actor for the Drone Workbench.
 * Uses USceneCaptureComponent2D with bCaptureEveryFrame = false and bCaptureOnMovement = false:
 * zero GPU cost when closed, and only renders when real imported SkeletalMeshes exist for the plan.
 */
UCLASS(NotPlaceable)
class AOutpostDronePreviewStageActor : public AActor
{
	GENERATED_BODY()

public:
	AOutpostDronePreviewStageActor();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void ConfigureRenderTarget(int32 SizePx = 512);
	bool LoadBlueprintMeshes(
		const UOutpostDroneDatabase& DroneDb,
		const FOutpostDroneBlueprintDef& Blueprint,
		const TArray<FOutpostDroneSlotSelection>& Selections);
	void SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor);
	void CaptureNowIfActive();
	void SetStageActive(bool bActive);

	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }
	bool HasActiveMesh() const { return bHasMesh; }
	const TMap<FName, FString>& GetResolvedPartMeshPathsForTest() const { return ResolvedPartMeshPaths; }
	const FString& GetResolvedWeaponMeshPathForTest() const { return ResolvedWeaponMeshPath; }

private:
	void ClearLoadedMeshes();
	void ApplyLoadedMeshes();

	UPROPERTY() TObjectPtr<USceneComponent> RootPivot;
	UPROPERTY() TObjectPtr<USceneComponent> DroneOrbitPivot;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> LeaderFrameMesh;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> FollowerMeshes;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> MountedWeaponMesh;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> SceneCapture;
	UPROPERTY() TObjectPtr<UPointLightComponent> KeyLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> FillLight;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	FString ResolvedFrameMeshPath;
	TMap<FName, FString> ResolvedPartMeshPaths;
	FString ResolvedWeaponMeshPath;
	FName ResolvedMuzzleSocketBone = NAME_None;
	TSharedPtr<FStreamableHandle> ActiveLoadHandle;

	bool bStageActive = false;
	bool bHasMesh = false;
	float BaseCameraDistance = 160.f;
};

/**
 * Pure-Slate Drone Workbench subsystem styled after the approved weapon modification window.
 * Allows picking any of the 30 blueprints, swapping 2-4 modular slots with live tradeoff & lock reasons,
 * orbiting/zooming the preview, and server-authoritatively crafting drones (strictly blocked without a 3D model).
 */
UCLASS()
class UOutpostDroneBenchSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UOutpostDroneBenchSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	bool IsBenchOpen() const { return bBenchOpen; }
	bool CanBenchReceiveInput() const;
	TSharedPtr<SWidget> GetFocusWidget() const;
	bool GetResolvedPreviewPartMeshesForTest(TMap<FName, FString>& OutPartMeshes, FString& OutWeaponMeshPath) const;

	void OpenBench(FName InitialPlanId = NAME_None);
	void CloseBench();
	void ToggleBench();

	// --- Blueprint & part selection state (used by widget & automated tests) ---

	bool SelectBlueprint(FName PlanId);
	bool SelectPartForSlot(FName SlotId, FName PartId);
	void ResetSelectedPartsToDefault();
	void SetFilter(EOutpostDroneBenchFilter NewFilter);
	void SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor);
	void AdjustOrbit(float DeltaYawDeg, float DeltaPitchDeg, float DeltaZoom);

	FName GetSelectedPlanId() const { return SelectedPlanId; }
	const TArray<FOutpostDroneSlotSelection>& GetSelectedParts() const { return SelectedParts; }
	EOutpostDroneBenchFilter GetFilter() const { return ActiveFilter; }
	float GetPreviewYawDegrees() const { return PreviewYawDeg; }
	float GetPreviewPitchDegrees() const { return PreviewPitchDeg; }
	float GetPreviewZoom() const { return PreviewZoom; }
	const FString& GetStatusNotice() const { return StatusNoticeText; }

	/** Evaluates current selection readiness against UOutpostDroneDatabase & UOutpostInventoryComponent. */
	FOutpostDroneCraftReadiness EvaluateCurrentReadiness() const;

	/** Submits a server-authoritative craft request for the currently selected blueprint & parts. */
	EOutpostInventoryOpResult RequestCraftSelected(bool bAutoEquipIfSlotEmpty = true, int64* OutCraftedInstanceId = nullptr);

	/** True when this workbench instance is showing the non-shipping full developer catalog. */
	bool IsShowingFullDevCatalog() const;
	void SetShowFullDevCatalogForTests(bool bShow);

	const FOutpostDroneBenchUiConfig& GetConfig() const { return Config; }
	const UOutpostDroneDatabase* GetDroneDatabase() const;
	UOutpostInventoryComponent* GetInventory() const;

	const FSlateBrush* GetStageBgBrush() const { return StageBgBrush.GetResourceObject() ? &StageBgBrush : nullptr; }
	const FSlateBrush* GetPreview3DBrush() const { return bPreview3DAvailable ? &Preview3DBrush : nullptr; }

	bool IsUsingGamepad() const { return bLastInputWasGamepad; }
	void SetLastInputWasGamepad(bool bGamepad) { bLastInputWasGamepad = bGamepad; }

	FOnOutpostBenchResetGameplayInput OnResetGameplayInput;

	// Slate input preprocessor hooks
	bool HandlePreKeyDown(const FKeyEvent& KeyEvent);
	bool HandlePreAnalog(const FAnalogInputEvent& AnalogEvent);
	bool HandleKeyDownForKey(const FKey& Key);
	bool HandleAnalogForKey(const FKey& Key, float AnalogValue);

private:
	void LoadResources();
	void EnsureWidgetAttached();
	void RemoveWidget();
	void SyncPreviewStage();
	void DeactivatePreviewStage();
	void UpdateInputMode();
	void ReleaseInputLock();
	void BindInventoryEventsIfNeeded();
	void UnbindInventoryEvents();
	void HandleInventoryOpCompleted(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 ServerTransactionSeq);
	void OnApplicationActivationChanged(bool bIsActive);
	void OnWorldBeginTearDown(UWorld* World);

	FOutpostDroneBenchUiConfig Config;
	TSharedPtr<SOutpostDroneBenchWidget> BenchWidget;
	TSharedPtr<FOutpostDroneBenchInputProcessor> InputProcessor;

	bool bBenchOpen = false;
#if !UE_BUILD_SHIPPING
	bool bShowFullDevCatalogOverrideForTests = false;
	bool bHasDevCatalogOverrideForTests = false;
#endif
	bool bLastInputWasGamepad = false;
	bool bInputLockApplied = false;
	TWeakObjectPtr<APlayerController> LockedPC;

	FName SelectedPlanId = FName(TEXT("D01"));
	TArray<FOutpostDroneSlotSelection> SelectedParts;
	EOutpostDroneBenchFilter ActiveFilter = EOutpostDroneBenchFilter::All;
	float PreviewYawDeg = -32.f;
	float PreviewPitchDeg = -14.f;
	float PreviewZoom = 1.f;
	FString StatusNoticeText;
	double StatusNoticeExpireTime = 0.0;
	uint32 PendingCraftClientRequestId = 0;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedTextures;

	FSlateBrush StageBgBrush;
	FSlateBrush Preview3DBrush;
	TWeakObjectPtr<AOutpostDronePreviewStageActor> PreviewStageActor;
	FString LoadedPreviewBuildCode;
	bool bPreview3DAvailable = false;

	TWeakObjectPtr<UOutpostInventoryComponent> BoundInventory;
	FDelegateHandle InventoryOpCompletedHandle;
	FDelegateHandle WorldTearDownHandle;
	FDelegateHandle AppActivationHandle;
};
