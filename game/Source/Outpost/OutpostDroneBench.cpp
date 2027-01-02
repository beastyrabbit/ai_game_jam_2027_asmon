#include "OutpostDroneBench.h"

#include "Brushes/SlateColorBrush.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostNpc.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const TCHAR* DroneBenchLocNamespace = TEXT("Outpost.DroneBench");
	constexpr int32 DroneBenchViewportZOrder = 37;

	bool IsGermanLanguageActive()
	{
		const FString Culture = FInternationalization::Get().GetCurrentLanguage()->GetName();
		return Culture.StartsWith(TEXT("de"), ESearchCase::IgnoreCase);
	}

	struct FBenchRect
	{
		float Left = 0.f;
		float Top = 0.f;
		float Right = 0.f;
		float Bottom = 0.f;

		bool Contains(const FVector2f& Pt) const
		{
			return Pt.X >= Left && Pt.X <= Right && Pt.Y >= Top && Pt.Y <= Bottom;
		}
	};

	void AppendBenchLineVerts(
		TArray<FSlateVertex>& Verts,
		TArray<SlateIndex>& Indices,
		const FSlateRenderTransform& Transform,
		const FVector2f& A,
		const FVector2f& B,
		float Thick,
		const FLinearColor& Col)
	{
		const FVector2f Diff = B - A;
		const float Len = Diff.Size();
		if (Len <= 0.1f) { return; }
		const FVector2f N(-Diff.Y / Len * Thick * 0.5f, Diff.X / Len * Thick * 0.5f);
		const FColor C = Col.ToFColor(true);
		const SlateIndex Base = static_cast<SlateIndex>(Verts.Num());
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A - N, FVector2f::ZeroVector, C));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B - N, FVector2f::ZeroVector, C));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, B + N, FVector2f::ZeroVector, C));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, A + N, FVector2f::ZeroVector, C));
		Indices.Add(Base + 0); Indices.Add(Base + 1); Indices.Add(Base + 2);
		Indices.Add(Base + 0); Indices.Add(Base + 2); Indices.Add(Base + 3);
	}

#if !UE_BUILD_SHIPPING
	static TAutoConsoleVariable<int32> CVarDroneBenchShowAll(
		TEXT("outpost.DroneBenchShowAll"),
		0,
		TEXT("Non-shipping dev toggle: show all 30 drone blueprints and unmodeled parts in the workbench."));

	FAutoConsoleCommandWithWorld GOutpostDroneBenchCmd(
		TEXT("outpost.DroneBench"),
		TEXT("Toggles the Drone Workbench window."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UOutpostDroneBenchSubsystem* Sub = UOutpostDroneBenchSubsystem::Get(World))
			{
				Sub->ToggleBench();
			}
		}));
#endif
}

namespace OutpostDroneBenchRules
{
	bool ShouldShowFullDevCatalog()
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return CVarDroneBenchShowAll.GetValueOnGameThread() != 0;
#endif
	}

	bool IsWorkbenchAvailableInGame(const UOutpostDroneDatabase& DroneDb, bool bIncludeMissingModels)
	{
		if (!DroneDb.IsLoaded())
		{
			return false;
		}
		if (bIncludeMissingModels)
		{
			return DroneDb.BlueprintCount() > 0;
		}
		for (const FOutpostDroneBlueprintDef& Bp : DroneDb.Blueprints())
		{
			if (OutpostDroneRules::IsBlueprintPlayableInGame(DroneDb, Bp))
			{
				return true;
			}
		}
		return false;
	}
	bool LoadConfigFromFile(const FString& FilePath, FOutpostDroneBenchUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read %s"), *FilePath); }
			return false;
		}
		FOutpostDroneBenchUiConfig Parsed;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in %s"), *FilePath); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostDroneBenchUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostDroneBenchLocEntry& E : Config.Localization)
		{
			if (E.Key.IsEmpty())
			{
				continue;
			}
			FPolyglotTextData Data(ELocalizedTextSourceCategory::Game, DroneBenchLocNamespace, E.Key, E.En, TEXT("en"));
			if (!E.De.IsEmpty())
			{
				Data.AddLocalizedString(TEXT("de"), E.De);
			}
			Entries.Add(MoveTemp(Data));
		}
		if (!Entries.IsEmpty())
		{
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries, true);
		}
	}

	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish)
	{
		FText Found;
		if (FText::FindTextInLiveTable_Advanced(FTextKey(DroneBenchLocNamespace), FTextKey(Key), Found))
		{
			return Found;
		}
		return FText::FromString(FallbackEnglish);
	}

	FText GetSlotDisplayName(FName SlotId)
	{
		if (SlotId == FName(TEXT("nose"))) { return GetLocalizedText(TEXT("SlotNose"), TEXT("Front / Sensor (F)")); }
		if (SlotId == FName(TEXT("back"))) { return GetLocalizedText(TEXT("SlotBack"), TEXT("Antenna (A)")); }
		if (SlotId == FName(TEXT("drive"))) { return GetLocalizedText(TEXT("SlotDrive"), TEXT("Drive Set (R)")); }
		if (SlotId == FName(TEXT("foot"))) { return GetLocalizedText(TEXT("SlotFoot"), TEXT("Landing Gear (B)")); }
		if (SlotId == FName(TEXT("belly"))) { return GetLocalizedText(TEXT("SlotBelly"), TEXT("Belly Mount (W/G/L)")); }
		if (SlotId == FName(TEXT("side"))) { return GetLocalizedText(TEXT("SlotSide"), TEXT("Side Mount (L)")); }
		if (SlotId == FName(TEXT("wing"))) { return GetLocalizedText(TEXT("SlotWing"), TEXT("Wing (T)")); }
		if (SlotId == FName(TEXT("tail"))) { return GetLocalizedText(TEXT("SlotTail"), TEXT("Tailplane (H)")); }
		return FText::FromName(SlotId);
	}

	FOutpostDroneCraftReadiness EvaluateCraftReadiness(
		const UOutpostDroneDatabase& DroneDb,
		const UOutpostInventoryComponent* Inventory,
		FName PlanId,
		const TArray<FOutpostDroneSlotSelection>& Selections)
	{
		FOutpostDroneCraftReadiness R;
		const FOutpostDroneBlueprintDef* Bp = DroneDb.FindBlueprint(PlanId);
		if (!Bp)
		{
			R.BlockedReasonEn = TEXT("Unknown drone blueprint.");
			R.BlockedReasonDe = TEXT("Unbekannter Drohnen-Bauplan.");
			return R;
		}

		R.bBlueprintUnlocked = Inventory ? Inventory->HasUnlockedDroneBlueprint(PlanId) : DroneDb.DefaultUnlockedBlueprints().Contains(PlanId);
		R.Validation = OutpostDroneRules::ValidateConfiguration(
			DroneDb, PlanId, Selections, false, DroneDb.AllowUnimportedModelsForTests());
		R.bConfigurationValid = R.Validation.bValid;
		R.bModelAvailable = OutpostDroneRules::IsBlueprintPlayableInGame(DroneDb, *Bp);
		if (R.bModelAvailable)
		{
			for (const FOutpostDroneSlotSelection& Sel : Selections)
			{
				if (!OutpostDroneRules::IsSwapPartModelAvailable(DroneDb, *Bp, Sel.SlotId, Sel.PartId))
				{
					R.bModelAvailable = false;
					break;
				}
			}
		}

		R.bHasMaterials = true;
		for (const FOutpostDroneProvisionalCostDef& Cost : Bp->ProvisionalCost)
		{
			const int32 Owned = Inventory ? Inventory->CountBagSupplyByDefId(Cost.ItemDefId) : 0;
			if (Owned < Cost.Count)
			{
				R.bHasMaterials = false;
				break;
			}
		}

		if (!R.bConfigurationValid)
		{
			R.BlockedReasonEn = R.Validation.ReasonEn;
			R.BlockedReasonDe = R.Validation.ReasonDe;
			return R;
		}
		if (!R.bBlueprintUnlocked)
		{
			R.BlockedReasonEn = !Bp->UnlockHintEn.IsEmpty()
				? Bp->UnlockHintEn
				: TEXT("Blueprint not yet unlocked.");
			R.BlockedReasonDe = !Bp->UnlockHintDe.IsEmpty()
				? Bp->UnlockHintDe
				: TEXT("Bauplan noch nicht freigeschaltet.");
			return R;
		}
		if (!R.bModelAvailable)
		{
			R.BlockedReasonEn = TEXT("Not available.");
			R.BlockedReasonDe = TEXT("Nicht verfügbar.");
			return R;
		}
		if (!R.bHasMaterials)
		{
			R.BlockedReasonEn = TEXT("Not enough materials in bag or boxes.");
			R.BlockedReasonDe = TEXT("Nicht genug Bauteile in Tasche oder Boxen.");
			return R;
		}

		R.bCanBuild = true;
		R.BlockedReasonEn = TEXT("Ready to assemble.");
		R.BlockedReasonDe = TEXT("Bereit zum Bau.");
		return R;
	}

	TArray<FName> FilterBlueprints(
		const UOutpostDroneDatabase& DroneDb,
		const UOutpostInventoryComponent* Inventory,
		EOutpostDroneBenchFilter Filter,
		bool bIncludeMissingModels)
	{
		TArray<FName> Out;
		for (const FOutpostDroneBlueprintDef& Bp : DroneDb.Blueprints())
		{
			// In the finished game, only blueprints that BOTH have an installed 3D model
			// AND implemented companion behavior appear in the workbench.
			if (!bIncludeMissingModels && !OutpostDroneRules::IsBlueprintPlayableInGame(DroneDb, Bp))
			{
				continue;
			}
			if (Filter == EOutpostDroneBenchFilter::All)
			{
				Out.Add(Bp.Id);
				continue;
			}
			const bool bUnlocked = Inventory
				? Inventory->HasUnlockedDroneBlueprint(Bp.Id)
				: DroneDb.DefaultUnlockedBlueprints().Contains(Bp.Id);
			if (Filter == EOutpostDroneBenchFilter::Unlocked)
			{
				if (bUnlocked)
				{
					Out.Add(Bp.Id);
				}
				continue;
			}
			if (Filter == EOutpostDroneBenchFilter::Ready)
			{
				const TArray<FOutpostDroneSlotSelection> Defaults = OutpostDroneRules::BuildDefaultSelections(Bp);
				const FOutpostDroneCraftReadiness Readiness = EvaluateCraftReadiness(DroneDb, Inventory, Bp.Id, Defaults);
				if (Readiness.bCanBuild)
				{
					Out.Add(Bp.Id);
				}
			}
		}
		return Out;
	}

	bool IsNearDroneWorkbench(const UWorld* World, const FVector& PawnLocation)
	{
		if (!World)
		{
			return false;
		}
		for (TActorIterator<AOutpostNpc> It(const_cast<UWorld*>(World)); It; ++It)
		{
			const AOutpostNpc* Npc = *It;
			if (!IsValid(Npc))
			{
				continue;
			}
			if (Npc->GetNpcId() == FName(TEXT("bodkin")))
			{
				if (FVector::Dist(PawnLocation, Npc->GetActorLocation()) <= WorkbenchInteractRadiusCm)
				{
					return true;
				}
			}
		}
		return false;
	}
}

// ============================================================================
// AOutpostDronePreviewStageActor (on-demand 3D stage; 0 GPU cost when closed)
// ============================================================================

AOutpostDronePreviewStageActor::AOutpostDronePreviewStageActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorHiddenInGame(true);

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	DroneOrbitPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneOrbitPivot"));
	DroneOrbitPivot->SetupAttachment(RootPivot);

	SceneCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
	SceneCapture->SetupAttachment(RootPivot);
	SceneCapture->SetRelativeLocation(FVector(-160.f, 0.f, 18.f));
	SceneCapture->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
	SceneCapture->FOVAngle = 36.f;
	SceneCapture->bCaptureEveryFrame = false;
	SceneCapture->bCaptureOnMovement = false;
	SceneCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	SceneCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;

	KeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(RootPivot);
	KeyLight->SetRelativeLocation(FVector(-120.f, 95.f, 110.f));
	KeyLight->SetIntensity(3600.f);
	KeyLight->SetLightColor(FLinearColor(1.f, 0.90f, 0.76f, 1.f));
	KeyLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootPivot);
	FillLight->SetRelativeLocation(FVector(-75.f, -110.f, -35.f));
	FillLight->SetIntensity(1200.f);
	FillLight->SetLightColor(FLinearColor(0.62f, 0.76f, 0.95f, 1.f));
	FillLight->SetCastShadows(false);
}

void AOutpostDronePreviewStageActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearLoadedMeshes();
	Super::EndPlay(EndPlayReason);
}

void AOutpostDronePreviewStageActor::ConfigureRenderTarget(int32 SizePx)
{
	if (RenderTarget)
	{
		return;
	}
	RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("DroneBenchRenderTarget"));
	RenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
	RenderTarget->ClearColor = FLinearColor(0.045f, 0.041f, 0.037f, 1.f);
	RenderTarget->InitAutoFormat(FMath::Clamp(SizePx, 128, 1024), FMath::Clamp(SizePx, 128, 1024));
	RenderTarget->UpdateResourceImmediate(true);
	SceneCapture->TextureTarget = RenderTarget;
	SceneCapture->ShowOnlyActorComponents(this);
}

void AOutpostDronePreviewStageActor::ClearLoadedMeshes()
{
	if (ActiveLoadHandle.IsValid())
	{
		ActiveLoadHandle->CancelHandle();
		ActiveLoadHandle.Reset();
	}
	if (MountedWeaponMesh)
	{
		MountedWeaponMesh->DestroyComponent();
		MountedWeaponMesh = nullptr;
	}
	for (USkeletalMeshComponent* Comp : FollowerMeshes)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	FollowerMeshes.Reset();
	if (LeaderFrameMesh)
	{
		LeaderFrameMesh->DestroyComponent();
		LeaderFrameMesh = nullptr;
	}
	ResolvedFrameMeshPath.Reset();
	ResolvedPartMeshPaths.Reset();
	ResolvedWeaponMeshPath.Reset();
	ResolvedMuzzleSocketBone = NAME_None;
	bHasMesh = false;
}

bool AOutpostDronePreviewStageActor::LoadBlueprintMeshes(
	const UOutpostDroneDatabase& DroneDb,
	const FOutpostDroneBlueprintDef& Blueprint,
	const TArray<FOutpostDroneSlotSelection>& Selections)
{
	ClearLoadedMeshes();
	ResolvedFrameMeshPath = Blueprint.Model.FrameMeshPath;
	ResolvedMuzzleSocketBone = Blueprint.Model.MuzzleSocketBone;
	OutpostDroneRules::ResolvePartMeshPathsForConfiguration(
		DroneDb, Blueprint, Selections, ResolvedPartMeshPaths, ResolvedWeaponMeshPath);

	if (ResolvedFrameMeshPath.IsEmpty() || !DroneDb.DoesAssetPackageExistCached(ResolvedFrameMeshPath))
	{
		return false;
	}

	// Async asset streaming (never synchronous LoadObject on the game thread).
	TArray<FSoftObjectPath> AssetsToStream;
	auto QueueIfNeeded = [&DroneDb, &AssetsToStream](const FString& AssetPath)
	{
		if (!AssetPath.IsEmpty() && DroneDb.DoesAssetPackageExistCached(AssetPath))
		{
			if (FindObject<UObject>(nullptr, *AssetPath) == nullptr)
			{
				AssetsToStream.AddUnique(FSoftObjectPath(AssetPath));
			}
		}
	};

	QueueIfNeeded(ResolvedFrameMeshPath);
	for (const TPair<FName, FString>& Pair : ResolvedPartMeshPaths)
	{
		QueueIfNeeded(Pair.Value);
	}
	QueueIfNeeded(ResolvedWeaponMeshPath);

	if (AssetsToStream.IsEmpty())
	{
		ApplyLoadedMeshes();
		return bHasMesh;
	}

	if (UAssetManager::IsInitialized())
	{
		ActiveLoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
			AssetsToStream,
			FStreamableDelegate::CreateUObject(this, &AOutpostDronePreviewStageActor::ApplyLoadedMeshes));
		return ActiveLoadHandle.IsValid();
	}
	return false;
}

void AOutpostDronePreviewStageActor::ApplyLoadedMeshes()
{
	ActiveLoadHandle.Reset();
	if (!IsValid(this) || ResolvedFrameMeshPath.IsEmpty())
	{
		return;
	}
	USkeletalMesh* FrameSkel = FindObject<USkeletalMesh>(nullptr, *ResolvedFrameMeshPath);
	if (!FrameSkel)
	{
		return;
	}

	if (MountedWeaponMesh)
	{
		MountedWeaponMesh->DestroyComponent();
		MountedWeaponMesh = nullptr;
	}
	for (USkeletalMeshComponent* Comp : FollowerMeshes)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	FollowerMeshes.Reset();
	if (LeaderFrameMesh)
	{
		LeaderFrameMesh->DestroyComponent();
		LeaderFrameMesh = nullptr;
	}

	LeaderFrameMesh = NewObject<USkeletalMeshComponent>(this, TEXT("PreviewLeaderFrame"));
	LeaderFrameMesh->SetupAttachment(DroneOrbitPivot);
	LeaderFrameMesh->SetSkeletalMesh(FrameSkel);
	LeaderFrameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeaderFrameMesh->SetCastShadow(false);
	LeaderFrameMesh->RegisterComponent();

	for (const TPair<FName, FString>& Pair : ResolvedPartMeshPaths)
	{
		if (USkeletalMesh* PartSkel = FindObject<USkeletalMesh>(nullptr, *Pair.Value))
		{
			USkeletalMeshComponent* Comp = NewObject<USkeletalMeshComponent>(this, *FString::Printf(TEXT("PreviewPart_%s"), *Pair.Key.ToString()));
			Comp->SetupAttachment(LeaderFrameMesh);
			Comp->SetSkeletalMesh(PartSkel);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCastShadow(false);
			Comp->SetLeaderPoseComponent(LeaderFrameMesh);
			Comp->RegisterComponent();
			FollowerMeshes.Add(Comp);
		}
	}

	if (!ResolvedWeaponMeshPath.IsEmpty())
	{
		if (USkeletalMesh* WepSkel = FindObject<USkeletalMesh>(nullptr, *ResolvedWeaponMeshPath))
		{
			MountedWeaponMesh = NewObject<USkeletalMeshComponent>(this, TEXT("PreviewWeapon"));
			const FName AttachSocket = !ResolvedMuzzleSocketBone.IsNone() ? ResolvedMuzzleSocketBone : NAME_None;
			MountedWeaponMesh->SetupAttachment(LeaderFrameMesh, AttachSocket);
			MountedWeaponMesh->SetSkeletalMesh(WepSkel);
			MountedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MountedWeaponMesh->SetCastShadow(false);
			MountedWeaponMesh->RegisterComponent();
		}
	}

	const FBoxSphereBounds Bounds = FrameSkel->GetBounds();
	const float Radius = FMath::Max(18.f, static_cast<float>(Bounds.SphereRadius));
	BaseCameraDistance = Radius * 3.1f;
	LeaderFrameMesh->SetRelativeLocation(-Bounds.Origin);
	bHasMesh = true;
	SceneCapture->ShowOnlyActorComponents(this);
	CaptureNowIfActive();
}

void AOutpostDronePreviewStageActor::SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor)
{
	const float ClampedZoom = FMath::Clamp(ZoomFactor, 0.60f, 2.50f);
	if (DroneOrbitPivot)
	{
		DroneOrbitPivot->SetRelativeRotation(FRotator(FMath::Clamp(PitchDegrees, -65.f, 65.f), YawDegrees, 0.f));
	}
	if (SceneCapture)
	{
		SceneCapture->SetRelativeLocation(FVector(-BaseCameraDistance / ClampedZoom, 0.f, 10.f));
	}
}

void AOutpostDronePreviewStageActor::SetStageActive(bool bActive)
{
	bStageActive = bActive;
	SetActorHiddenInGame(!bActive);
	if (SceneCapture) { SceneCapture->SetVisibility(bActive); }
	if (KeyLight) { KeyLight->SetVisibility(bActive); }
	if (FillLight) { FillLight->SetVisibility(bActive); }
}

void AOutpostDronePreviewStageActor::CaptureNowIfActive()
{
	if (bStageActive && bHasMesh && RenderTarget && SceneCapture)
	{
		SceneCapture->CaptureScene();
	}
}

// ============================================================================
// FOutpostDroneBenchInputProcessor
// ============================================================================

class FOutpostDroneBenchInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostDroneBenchInputProcessor(UOutpostDroneBenchSubsystem* InOwner)
		: Owner(InOwner)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyDown(InKeyEvent) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreAnalog(InAnalogInputEvent) : false;
	}

private:
	TWeakObjectPtr<UOutpostDroneBenchSubsystem> Owner;
};

// ============================================================================
// SOutpostDroneBenchWidget (pure Slate, styled after approved weapon mod UI)
// ============================================================================

class SOutpostDroneBenchWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostDroneBenchWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UOutpostDroneBenchSubsystem>, OwnerSubsystem)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._OwnerSubsystem;
		SetVisibility(EVisibility::Visible);
		if (const UOutpostDroneBenchSubsystem* Sub = OwnerPtr.Get())
		{
			const FString DisplayPath = FPaths::ProjectContentDir() / Sub->GetConfig().DisplayFontFile;
			if (IFileManager::Get().FileExists(*DisplayPath))
			{
				DisplayFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("Rokkitt")), DisplayPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			}
			const FString BodyPath = FPaths::ProjectContentDir() / Sub->GetConfig().BodyFontFile;
			if (IFileManager::Get().FileExists(*BodyPath))
			{
				BodyFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("LibreFranklin")), BodyPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			}
		}
	}

	FSlateFontInfo MakeFont(const TSharedPtr<FStandaloneCompositeFont>& FontAsset, const FName& FaceName, float Px, float Scale) const
	{
		const float Pt = FMath::Max(10.5f, Px * Scale * 0.75f);
		const FFontOutlineSettings Out(FMath::Max(1, FMath::RoundToInt(1.2f * Scale)), FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));
		return FontAsset.IsValid() ? FSlateFontInfo(FontAsset, Pt, FaceName, Out) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Pt, Out);
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(1920.0, 1080.0);
	}

	void ResetTransientDrag()
	{
		bDraggingOrbit = false;
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		(void)Args;
		(void)MyCullingRect;
		(void)InWidgetStyle;
		(void)bParentEnabled;

		UOutpostDroneBenchSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->IsBenchOpen())
		{
			return LayerId;
		}

		const FOutpostDroneBenchUiConfig& Cfg = Sub->GetConfig();
		const FOutpostDroneBenchColorsConfig& C = Cfg.Colors;
		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		const float S = FMath::Clamp(FMath::Min(ViewSize.X / FMath::Max(1.f, Cfg.ReferenceWidth), ViewSize.Y / FMath::Max(1.f, Cfg.ReferenceHeight)), 0.55f, 2.0f);

		const float WinW = FMath::Min(ViewSize.X - 48.f * S, Cfg.WindowWidth * S);
		const float WinH = FMath::Min(ViewSize.Y - 48.f * S, Cfg.WindowHeight * S);
		const float WinX = 0.5f * (ViewSize.X - WinW);
		const float WinY = 0.5f * (ViewSize.Y - WinH);

		CachedHitRegions.Reset();
		CachedStageRect = FBenchRect{};
		CachedListRect = FBenchRect{};

		const FLinearColor PanelBg = FOutpostDroneBenchColorsConfig::ToLinear(C.PanelBg, FLinearColor(0.055f, 0.051f, 0.047f, 0.95f));
		const FLinearColor HeaderBg = FOutpostDroneBenchColorsConfig::ToLinear(C.HeaderBg, FLinearColor(0.086f, 0.078f, 0.071f, 0.98f));
		const FLinearColor SlotBg = FOutpostDroneBenchColorsConfig::ToLinear(C.SlotBg, FLinearColor(0.094f, 0.086f, 0.078f, 0.92f));
		const FLinearColor BorderCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Border, FLinearColor(0.435f, 0.400f, 0.345f, 1.f));
		const FLinearColor InkCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Ink, FLinearColor(0.925f, 0.886f, 0.784f, 1.f));
		const FLinearColor InkBright = FOutpostDroneBenchColorsConfig::ToLinear(C.InkBright, FLinearColor(1.f, 0.953f, 0.831f, 1.f));
		const FLinearColor DimCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Dim, FLinearColor(0.710f, 0.667f, 0.569f, 1.f));
		const FLinearColor GoldCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Gold, FLinearColor(1.f, 0.776f, 0.361f, 1.f));
		const FLinearColor BetterCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Better, FLinearColor(0.451f, 0.878f, 0.537f, 1.f));
		const FLinearColor WorseCol = FOutpostDroneBenchColorsConfig::ToLinear(C.Worse, FLinearColor(1.f, 0.455f, 0.365f, 1.f));
		const FLinearColor ValidBg = FOutpostDroneBenchColorsConfig::ToLinear(C.ValidGreen, FLinearColor(0.306f, 0.780f, 0.424f, 0.34f));
		const FLinearColor InvalidBg = FOutpostDroneBenchColorsConfig::ToLinear(C.InvalidRed, FLinearColor(0.824f, 0.239f, 0.188f, 0.32f));

		const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		const FSlateFontInfo TitleFont = MakeFont(DisplayFont, FName(TEXT("Rokkitt")), 28.f, S);
		const FSlateFontInfo HeadFont = MakeFont(DisplayFont, FName(TEXT("Rokkitt")), 21.f, S);
		const FSlateFontInfo BodyFontInfo = MakeFont(BodyFont, FName(TEXT("LibreFranklin")), 17.f, S);
		const FSlateFontInfo SmallFont = MakeFont(BodyFont, FName(TEXT("LibreFranklin")), 14.5f, S);

		auto DrawBox = [&](float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Stroke, float StrokePx = 1.f)
		{
			if (W <= 0.f || H <= 0.f) { return; }
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
				WhiteBrush, ESlateDrawEffect::None, Fill);
			if (StrokePx > 0.f && Stroke.A > 0.f)
			{
				const float T = FMath::Max(1.f, StrokePx);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2f(W, T), FSlateLayoutTransform(FVector2f(X, Y))), WhiteBrush, ESlateDrawEffect::None, Stroke);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2f(W, T), FSlateLayoutTransform(FVector2f(X, Y + H - T))), WhiteBrush, ESlateDrawEffect::None, Stroke);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2f(T, H), FSlateLayoutTransform(FVector2f(X, Y))), WhiteBrush, ESlateDrawEffect::None, Stroke);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2f(T, H), FSlateLayoutTransform(FVector2f(X + W - T, Y))), WhiteBrush, ESlateDrawEffect::None, Stroke);
			}
		};

		auto DrawText = [&](const FString& Text, float X, float Y, const FSlateFontInfo& Font, const FLinearColor& Color)
		{
			if (Text.IsEmpty()) { return; }
			FSlateDrawElement::MakeText(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2f(1200.f, 40.f), FSlateLayoutTransform(FVector2f(X, Y))),
				Text, Font, ESlateDrawEffect::None, Color);
		};

		// Dim backdrop + main panel
		DrawBox(0.f, 0.f, ViewSize.X, ViewSize.Y, FLinearColor(0.f, 0.f, 0.f, 0.42f), FLinearColor::Transparent, 0.f);
		DrawBox(WinX, WinY, WinW, WinH, PanelBg, BorderCol, 1.5f * S);

		// Header bar
		const float HeaderH = 48.f * S;
		DrawBox(WinX, WinY, WinW, HeaderH, HeaderBg, BorderCol, 1.f);
		DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("BenchTitle"), TEXT("Drone Workbench")).ToString(),
			WinX + 18.f * S, WinY + 11.f * S, TitleFont, InkBright);

		// Close button [X]
		const float CloseSz = 30.f * S;
		const float CloseX = WinX + WinW - CloseSz - 12.f * S;
		const float CloseY = WinY + 9.f * S;
		DrawBox(CloseX, CloseY, CloseSz, CloseSz, SlotBg, BorderCol, 1.f);
		DrawText(TEXT("X"), CloseX + 9.f * S, CloseY + 5.f * S, HeadFont, InkBright);
		CachedHitRegions.Add({ FBenchRect{ CloseX, CloseY, CloseX + CloseSz, CloseY + CloseSz }, EHitKind::Close, NAME_None, NAME_None, 0 });

		const UOutpostDroneDatabase* DroneDb = Sub->GetDroneDatabase();
		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		if (!DroneDb || !DroneDb->IsLoaded())
		{
			return LayerId + 4;
		}

		const bool bGerman = IsGermanLanguageActive();
		const float Pad = 14.f * S;
		const float ContentTop = WinY + HeaderH + Pad;
		const float ContentH = WinH - HeaderH - Pad * 2.f;

		// 3-column layout matching approved weapon inspection window:
		// Left: 30 blueprints | Center: rotatable preview stage | Right: 2-4 swap slots + materials + Build button
		const float LeftW = WinW * 0.25f;
		const float RightW = WinW * 0.34f;
		const float CenterW = WinW - LeftW - RightW - Pad * 4.f;
		const float LeftX = WinX + Pad;
		const float CenterX = LeftX + LeftW + Pad;
		const float RightX = CenterX + CenterW + Pad;

		// --- LEFT PANEL: Filter tabs + Blueprint list ---
		const bool bShowFullDev = Sub->IsShowingFullDevCatalog();
		const float TabH = 28.f * S;
		const float TabW = (LeftW - 8.f * S) / 3.f;
		const TCHAR* TabKeys[3] = { TEXT("TabAll"), TEXT("TabUnlocked"), TEXT("TabReady") };
		const TCHAR* TabFallbacks[3] = { TEXT("All"), TEXT("Unlocked"), TEXT("Ready") };
		for (int32 i = 0; i < 3; ++i)
		{
			const float TX = LeftX + i * (TabW + 4.f * S);
			const bool bActiveTab = static_cast<int32>(Sub->GetFilter()) == i;
			DrawBox(TX, ContentTop, TabW, TabH, bActiveTab ? HeaderBg : SlotBg, bActiveTab ? GoldCol : BorderCol, 1.f);
			DrawText(OutpostDroneBenchRules::GetLocalizedText(TabKeys[i], TabFallbacks[i]).ToString(),
				TX + 6.f * S, ContentTop + 6.f * S, SmallFont, bActiveTab ? GoldCol : InkCol);
			CachedHitRegions.Add({ FBenchRect{ TX, ContentTop, TX + TabW, ContentTop + TabH }, EHitKind::FilterTab, NAME_None, NAME_None, i });
		}

		const float ListTop = ContentTop + TabH + 8.f * S;
		const float ListH = ContentH - TabH - 8.f * S;
		CachedListRect = FBenchRect{ LeftX, ListTop, LeftX + LeftW, ListTop + ListH };
		DrawBox(LeftX, ListTop, LeftW, ListH, SlotBg, BorderCol, 1.f);

		const TArray<FName> FilteredIds = OutpostDroneBenchRules::FilterBlueprints(*DroneDb, Inv, Sub->GetFilter(), bShowFullDev);
		const float RowH = 38.f * S;
		const int32 MaxVisibleRows = FMath::Max(1, FMath::FloorToInt((ListH - 8.f * S) / RowH));
		const int32 MaxScroll = FMath::Max(0, FilteredIds.Num() - MaxVisibleRows);
		ListScrollOffset = FMath::Clamp(ListScrollOffset, 0, MaxScroll);

		for (int32 Vis = 0; Vis < MaxVisibleRows; ++Vis)
		{
			const int32 Idx = ListScrollOffset + Vis;
			if (!FilteredIds.IsValidIndex(Idx))
			{
				break;
			}
			const FOutpostDroneBlueprintDef* Bp = DroneDb->FindBlueprint(FilteredIds[Idx]);
			if (!Bp) { continue; }
			const float RY = ListTop + 4.f * S + Vis * RowH;
			const bool bSelected = Bp->Id == Sub->GetSelectedPlanId();
			const bool bUnlocked = Inv ? Inv->HasUnlockedDroneBlueprint(Bp->Id) : DroneDb->DefaultUnlockedBlueprints().Contains(Bp->Id);

			DrawBox(LeftX + 4.f * S, RY, LeftW - 8.f * S, RowH - 3.f * S,
				bSelected ? HeaderBg : PanelBg, bSelected ? GoldCol : BorderCol, bSelected ? 1.5f : 1.f);

			const FString RowTitle = FString::Printf(TEXT("%s  %s"), *Bp->Id.ToString(), *Bp->Name);
			DrawText(RowTitle, LeftX + 12.f * S, RY + 4.f * S, BodyFontInfo, bSelected ? GoldCol : (bUnlocked ? InkBright : DimCol));

			const FString RowMeta = bUnlocked
				? FString::Printf(TEXT("Lv %d · %s · %d cm"), Bp->Level, *OutpostDroneRules::FormatDriveBadge(*Bp), Bp->SizeCm)
				: (bGerman ? Bp->UnlockHintDe : Bp->UnlockHintEn);
			DrawText(RowMeta, LeftX + 12.f * S, RY + 20.f * S, SmallFont, DimCol);

			CachedHitRegions.Add({ FBenchRect{ LeftX + 4.f * S, RY, LeftX + LeftW - 4.f * S, RY + RowH - 3.f * S }, EHitKind::BlueprintRow, Bp->Id, NAME_None, 0 });
		}

		// --- CENTER PANEL: Stage preview (on-demand 3D capture or procedural schematic wireframe) ---
		const FOutpostDroneBlueprintDef* SelectedBp = DroneDb->FindBlueprint(Sub->GetSelectedPlanId());
		const FOutpostDroneCraftReadiness Readiness = Sub->EvaluateCurrentReadiness();

		const float StageH = ContentH * 0.66f;
		CachedStageRect = FBenchRect{ CenterX, ContentTop, CenterX + CenterW, ContentTop + StageH };
		DrawBox(CenterX, ContentTop, CenterW, StageH, PanelBg, BorderCol, 1.f);

		if (const FSlateBrush* StageBg = Sub->GetStageBgBrush())
		{
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(CenterW - 2.f, StageH - 2.f), FSlateLayoutTransform(FVector2f(CenterX + 1.f, ContentTop + 1.f))),
				StageBg, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.72f));
		}

		if (const FSlateBrush* Preview3D = Sub->GetPreview3DBrush())
		{
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2f(CenterW - 12.f * S, StageH - 12.f * S), FSlateLayoutTransform(FVector2f(CenterX + 6.f * S, ContentTop + 6.f * S))),
				Preview3D, ESlateDrawEffect::None, FLinearColor::White);
		}
		else if (SelectedBp)
		{
			// Clean procedural technical blueprint outline (rotates with PreviewYawDeg; zero locked prototype art).
			const FVector2f Center(CenterX + CenterW * 0.5f, ContentTop + StageH * 0.5f);
			const float ZoomScale = FMath::Clamp(Sub->GetPreviewZoom(), 0.6f, 2.5f) * S;
			const float YawRad = FMath::DegreesToRadians(Sub->GetPreviewYawDegrees());
			const float PitchCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Sub->GetPreviewPitchDegrees(), -60.f, 60.f)));
			const float CosY = FMath::Cos(YawRad);
			const float SinY = FMath::Sin(YawRad);
			const float HullR = FMath::Clamp(46.f + static_cast<float>(SelectedBp->SizeCm) * 0.16f, 48.f, 120.f) * ZoomScale;

			auto Project = [&](float LX, float LY) -> FVector2f
			{
				const float RX = LX * CosY - LY * SinY;
				const float RY = (LX * SinY + LY * CosY) * FMath::Max(0.35f, PitchCos);
				return Center + FVector2f(RX, RY);
			};

			TArray<FSlateVertex> LineVerts;
			TArray<SlateIndex> LineIndices;
			const FSlateRenderTransform RenderTransform = AllottedGeometry.GetAccumulatedRenderTransform();

			const FVector2f P0 = Project(HullR, 0.f);
			const FVector2f P1 = Project(0.f, HullR * 0.65f);
			const FVector2f P2 = Project(-HullR * 0.85f, 0.f);
			const FVector2f P3 = Project(0.f, -HullR * 0.65f);
			AppendBenchLineVerts(LineVerts, LineIndices, RenderTransform, P0, P1, 2.f * S, GoldCol);
			AppendBenchLineVerts(LineVerts, LineIndices, RenderTransform, P1, P2, 2.f * S, GoldCol);
			AppendBenchLineVerts(LineVerts, LineIndices, RenderTransform, P2, P3, 2.f * S, GoldCol);
			AppendBenchLineVerts(LineVerts, LineIndices, RenderTransform, P3, P0, 2.f * S, GoldCol);

			for (const FVector2D& Anchor : SelectedBp->DriveAnchorsCm)
			{
				const float NormScale = HullR / FMath::Max(25.f, static_cast<float>(SelectedBp->SizeCm) * 0.38f);
				const FVector2f Pt = Project(static_cast<float>(Anchor.X) * NormScale, static_cast<float>(Anchor.Y) * NormScale);
				AppendBenchLineVerts(LineVerts, LineIndices, RenderTransform, Center, Pt, 1.6f * S, BorderCol);
				DrawBox(Pt.X - 6.f * S, Pt.Y - 6.f * S, 12.f * S, 12.f * S, SlotBg, GoldCol, 1.5f);
			}
			if (!LineVerts.IsEmpty() && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
			{
				const FSlateResourceHandle ResHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*WhiteBrush);
				FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId + 3, ResHandle, LineVerts, LineIndices, nullptr, 0, 0, ESlateDrawEffect::None);
			}
		}

		DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("RotateHint"), TEXT("Drag: rotate · Wheel: zoom · Esc: close")).ToString(),
			CenterX + 14.f * S, ContentTop + StageH - 24.f * S, SmallFont, DimCol);

		// Center bottom info card: blueprint identity, role, mass/lift gauge, CoM readout
		const float InfoTop = ContentTop + StageH + 10.f * S;
		const float InfoH = ContentH - StageH - 10.f * S;
		DrawBox(CenterX, InfoTop, CenterW, InfoH, SlotBg, BorderCol, 1.f);
		if (SelectedBp)
		{
			DrawText(FString::Printf(TEXT("%s · %s"), *SelectedBp->Id.ToString(), *SelectedBp->Name),
				CenterX + 14.f * S, InfoTop + 10.f * S, TitleFont, InkBright);

			const FString RoleText = bGerman ? SelectedBp->RoleDe : SelectedBp->RoleEn;
			DrawText(RoleText, CenterX + 14.f * S, InfoTop + 40.f * S, BodyFontInfo, InkCol);

			const FString SpecsLine = FString::Printf(TEXT("%s: %d cm (%s)  ·  %s: %d  ·  %s: %s"),
				*OutpostDroneBenchRules::GetLocalizedText(TEXT("SizeLabel"), TEXT("Size")).ToString(),
				SelectedBp->SizeCm,
				*OutpostDroneRules::FormatSizeClassCode(SelectedBp->SizeClass),
				*OutpostDroneBenchRules::GetLocalizedText(TEXT("LevelLabel"), TEXT("Eng. Lv.")).ToString(),
				SelectedBp->Level,
				*OutpostDroneBenchRules::GetLocalizedText(TEXT("FixedHullLabel"), TEXT("Fixed hull")).ToString(),
				*SelectedBp->FixedHullId.ToString());
			DrawText(SpecsLine, CenterX + 14.f * S, InfoTop + 66.f * S, SmallFont, DimCol);

			// Mass / Lift ratio bar (80% threshold marker)
			const float BarX = CenterX + 14.f * S;
			const float BarY = InfoTop + 96.f * S;
			const float BarW = CenterW - 28.f * S;
			const float BarH = 14.f * S;
			const float Ratio = FMath::Clamp(Readiness.Validation.MassLiftRatio, 0.f, 1.f);
			DrawBox(BarX, BarY, BarW, BarH, PanelBg, BorderCol, 1.f);
			DrawBox(BarX + 1.f, BarY + 1.f, (BarW - 2.f) * Ratio, BarH - 2.f,
				Ratio <= DroneDb->MaxMassLiftRatio() ? BetterCol : WorseCol, FLinearColor::Transparent, 0.f);
			DrawBox(BarX + BarW * DroneDb->MaxMassLiftRatio(), BarY - 2.f * S, 2.f * S, BarH + 4.f * S, GoldCol, FLinearColor::Transparent, 0.f);

			const FString MassLabel = FString::Printf(TEXT("%s: %.1f / %.1f kg (%.0f%% / max 80%%)"),
				*OutpostDroneBenchRules::GetLocalizedText(TEXT("MassLiftLabel"), TEXT("Mass / Lift")).ToString(),
				Readiness.Validation.TotalMassKg,
				Readiness.Validation.TotalLiftKg,
				Readiness.Validation.MassLiftRatio * 100.f);
			DrawText(MassLabel, BarX, BarY + 20.f * S, SmallFont, InkCol);
		}

		// --- RIGHT PANEL: 2-4 swappable slots + materials + Build button ---
		DrawBox(RightX, ContentTop, RightW, ContentH, SlotBg, BorderCol, 1.f);
		float CurY = ContentTop + 12.f * S;
		DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("SwapSlotsHeading"), TEXT("Modular Slots")).ToString(),
			RightX + 14.f * S, CurY, HeadFont, GoldCol);
		CurY += 28.f * S;

		if (SelectedBp)
		{
			for (const FOutpostDroneSwapSlotDef& Slot : SelectedBp->SwapSlots)
			{
				const TArray<FName> OfferedParts = OutpostDroneRules::GetAvailableSwapPartsForSlot(
					*DroneDb, *SelectedBp, Slot.SlotId, bShowFullDev);
				if (OfferedParts.IsEmpty())
				{
					continue;
				}
				DrawText(OutpostDroneBenchRules::GetSlotDisplayName(Slot.SlotId).ToString(),
					RightX + 14.f * S, CurY, SmallFont, DimCol);
				CurY += 18.f * S;

				FName ActivePartId = OfferedParts[0];
				for (const FOutpostDroneSlotSelection& Sel : Sub->GetSelectedParts())
				{
					if (Sel.SlotId == Slot.SlotId && OfferedParts.Contains(Sel.PartId))
					{
						ActivePartId = Sel.PartId;
						break;
					}
				}

				const int32 NumOpts = FMath::Max(1, OfferedParts.Num());
				const float BtnGap = 6.f * S;
				const float BtnW = (RightW - 28.f * S - BtnGap * (NumOpts - 1)) / static_cast<float>(NumOpts);
				const float BtnH = 30.f * S;
				for (int32 OptIdx = 0; OptIdx < OfferedParts.Num(); ++OptIdx)
				{
					const FName PartId = OfferedParts[OptIdx];
					const FOutpostDronePartDef* Part = DroneDb->FindPart(PartId);
					const bool bChosen = (PartId == ActivePartId);
					const float BX = RightX + 14.f * S + OptIdx * (BtnW + BtnGap);
					DrawBox(BX, CurY, BtnW, BtnH, bChosen ? HeaderBg : PanelBg, bChosen ? GoldCol : BorderCol, bChosen ? 1.5f : 1.f);
					const FString Label = Part
						? FString::Printf(TEXT("%s %s"), *PartId.ToString(), *(bGerman ? Part->NameDe : Part->NameEn))
						: PartId.ToString();
					DrawText(Label, BX + 6.f * S, CurY + 7.f * S, SmallFont, bChosen ? GoldCol : InkCol);
					CachedHitRegions.Add({ FBenchRect{ BX, CurY, BX + BtnW, CurY + BtnH }, EHitKind::PartButton, Slot.SlotId, PartId, 0 });
				}
				CurY += BtnH + 4.f * S;

				if (const FOutpostDronePartDef* ActivePart = DroneDb->FindPart(ActivePartId))
				{
					const FString ProTxt = bGerman ? ActivePart->ProDe : ActivePart->ProEn;
					const FString ConTxt = bGerman ? ActivePart->ConDe : ActivePart->ConEn;
					DrawText(FString::Printf(TEXT("+ %s"), *ProTxt), RightX + 18.f * S, CurY, SmallFont, BetterCol);
					CurY += 15.f * S;
					DrawText(FString::Printf(TEXT("- %s"), *ConTxt), RightX + 18.f * S, CurY, SmallFont, WorseCol);
					CurY += 20.f * S;
				}
			}

			// Materials section (current provisional cost + original recipe reference)
			CurY += 6.f * S;
			DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("MaterialsHeading"), TEXT("Materials")).ToString(),
				RightX + 14.f * S, CurY, HeadFont, GoldCol);
			CurY += 24.f * S;

			const UOutpostItemDatabase* ItemDb = UOutpostItemDatabase::Find(Sub);
			for (const FOutpostDroneProvisionalCostDef& Cost : SelectedBp->ProvisionalCost)
			{
				const int32 Owned = Inv ? Inv->CountBagSupplyByDefId(Cost.ItemDefId) : 0;
				const FOutpostItemDef* MatDef = ItemDb ? ItemDb->FindItem(Cost.ItemDefId) : nullptr;
				const FString MatName = MatDef ? MatDef->Name : Cost.ItemDefId.ToString();
				const bool bEnough = Owned >= Cost.Count;
				DrawText(FString::Printf(TEXT("%s:  %d / %d"), *MatName, Owned, Cost.Count),
					RightX + 18.f * S, CurY, BodyFontInfo, bEnough ? BetterCol : WorseCol);
				CurY += 20.f * S;
			}

			// Validation / readiness banner at bottom of right panel
			const float FooterTop = ContentTop + ContentH - 122.f * S;
			DrawBox(RightX + 12.f * S, FooterTop, RightW - 24.f * S, 44.f * S,
				Readiness.bCanBuild ? ValidBg : InvalidBg, Readiness.bCanBuild ? BetterCol : WorseCol, 1.f);
			const FString ReasonStr = bGerman ? Readiness.BlockedReasonDe : Readiness.BlockedReasonEn;
			DrawText(ReasonStr, RightX + 20.f * S, FooterTop + 13.f * S, SmallFont, InkBright);

			// Build button + Reset button
			const float BuildY = FooterTop + 54.f * S;
			const float BuildH = 40.f * S;
			const float ResetW = 124.f * S;
			const float BuildW = RightW - 32.f * S - ResetW;
			DrawBox(RightX + 12.f * S, BuildY, BuildW, BuildH,
				Readiness.bCanBuild ? HeaderBg : PanelBg, Readiness.bCanBuild ? GoldCol : BorderCol, Readiness.bCanBuild ? 2.f : 1.f);
			DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("BuildButton"), TEXT("Build Drone")).ToString(),
				RightX + 28.f * S, BuildY + 10.f * S, HeadFont, Readiness.bCanBuild ? GoldCol : DimCol);
			CachedHitRegions.Add({ FBenchRect{ RightX + 12.f * S, BuildY, RightX + 12.f * S + BuildW, BuildY + BuildH }, EHitKind::BuildButton, NAME_None, NAME_None, 0 });

			const float ResetX = RightX + 20.f * S + BuildW;
			DrawBox(ResetX, BuildY, ResetW, BuildH, PanelBg, BorderCol, 1.f);
			DrawText(OutpostDroneBenchRules::GetLocalizedText(TEXT("ResetPartsButton"), TEXT("Reset parts")).ToString(),
				ResetX + 10.f * S, BuildY + 12.f * S, SmallFont, InkCol);
			CachedHitRegions.Add({ FBenchRect{ ResetX, BuildY, ResetX + ResetW, BuildY + BuildH }, EHitKind::ResetButton, NAME_None, NAME_None, 0 });

			if (!Sub->GetStatusNotice().IsEmpty())
			{
				DrawText(Sub->GetStatusNotice(), RightX + 14.f * S, BuildY + BuildH + 6.f * S, SmallFont, GoldCol);
			}
		}

		return LayerId + 6;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostDroneBenchSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->CanBenchReceiveInput())
		{
			return FReply::Unhandled();
		}
		Sub->SetLastInputWasGamepad(false);
		const FVector2f LocalPos = FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			for (const FHitRegion& Hit : CachedHitRegions)
			{
				if (!Hit.Rect.Contains(LocalPos))
				{
					continue;
				}
				switch (Hit.Kind)
				{
				case EHitKind::Close:
					Sub->CloseBench();
					return FReply::Handled();
				case EHitKind::FilterTab:
					Sub->SetFilter(static_cast<EOutpostDroneBenchFilter>(Hit.IndexArg));
					ListScrollOffset = 0;
					UOutpostAudio::PlayUi(Sub, FName(TEXT("ui_click")));
					return FReply::Handled();
				case EHitKind::BlueprintRow:
					Sub->SelectBlueprint(Hit.IdA);
					UOutpostAudio::PlayUi(Sub, FName(TEXT("ui_click")));
					return FReply::Handled();
				case EHitKind::PartButton:
					Sub->SelectPartForSlot(Hit.IdA, Hit.IdB);
					UOutpostAudio::PlayUi(Sub, FName(TEXT("ui_click")));
					return FReply::Handled();
				case EHitKind::BuildButton:
					Sub->RequestCraftSelected(true);
					return FReply::Handled();
				case EHitKind::ResetButton:
					Sub->ResetSelectedPartsToDefault();
					UOutpostAudio::PlayUi(Sub, FName(TEXT("ui_click")));
					return FReply::Handled();
				}
			}

			if (CachedStageRect.Contains(LocalPos))
			{
				bDraggingOrbit = true;
				LastDragScreenPos = MouseEvent.GetScreenSpacePosition();
				return FReply::Handled().CaptureMouse(SharedThis(this));
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		(void)MyGeometry;
		if (bDraggingOrbit)
		{
			UOutpostDroneBenchSubsystem* Sub = OwnerPtr.Get();
			if (!Sub || !Sub->CanBenchReceiveInput())
			{
				bDraggingOrbit = false;
				return FReply::Unhandled();
			}
			const FVector2D Cur = MouseEvent.GetScreenSpacePosition();
			const FVector2D Delta = Cur - LastDragScreenPos;
			LastDragScreenPos = Cur;
			Sub->AdjustOrbit(static_cast<float>(Delta.X) * 0.55f, static_cast<float>(-Delta.Y) * 0.40f, 0.f);
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		(void)MyGeometry;
		(void)MouseEvent;
		if (bDraggingOrbit)
		{
			bDraggingOrbit = false;
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostDroneBenchSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || !Sub->CanBenchReceiveInput())
		{
			return FReply::Unhandled();
		}
		const FVector2f LocalPos = FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		const float Delta = MouseEvent.GetWheelDelta();
		if (CachedListRect.Contains(LocalPos))
		{
			ListScrollOffset = FMath::Max(0, ListScrollOffset + (Delta > 0.f ? -2 : 2));
			return FReply::Handled();
		}
		if (CachedStageRect.Contains(LocalPos))
		{
			Sub->AdjustOrbit(0.f, 0.f, Delta * 0.14f);
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
	{
		(void)CaptureLostEvent;
		ResetTransientDrag();
	}

	virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override
	{
		(void)InFocusEvent;
		ResetTransientDrag();
	}

private:
	enum class EHitKind : uint8
	{
		Close,
		FilterTab,
		BlueprintRow,
		PartButton,
		BuildButton,
		ResetButton,
	};

	struct FHitRegion
	{
		FBenchRect Rect;
		EHitKind Kind = EHitKind::Close;
		FName IdA = NAME_None;
		FName IdB = NAME_None;
		int32 IndexArg = 0;
	};

	TWeakObjectPtr<UOutpostDroneBenchSubsystem> OwnerPtr;
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;
	mutable TArray<FHitRegion> CachedHitRegions;
	mutable FBenchRect CachedStageRect;
	mutable FBenchRect CachedListRect;
	mutable int32 ListScrollOffset = 0;
	bool bDraggingOrbit = false;
	FVector2D LastDragScreenPos = FVector2D::ZeroVector;
};

// ============================================================================
// UOutpostDroneBenchSubsystem
// ============================================================================

UOutpostDroneBenchSubsystem* UOutpostDroneBenchSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	if (const UGameInstance* DirectGI = Cast<UGameInstance>(WorldContext))
	{
		return DirectGI->GetSubsystem<UOutpostDroneBenchSubsystem>();
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostDroneBenchSubsystem>() : nullptr;
}

void UOutpostDroneBenchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostDroneDatabase>();
	LoadResources();

	if (const UOutpostDroneDatabase* Db = GetDroneDatabase(); Db && Db->IsLoaded())
	{
		SelectBlueprint(FName(TEXT("D01")));
	}

	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostDroneBenchSubsystem::OnWorldBeginTearDown);
	if (FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FOutpostDroneBenchInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 2);
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UOutpostDroneBenchSubsystem::OnApplicationActivationChanged);
	}
}

void UOutpostDroneBenchSubsystem::Deinitialize()
{
	CloseBench();
	UnbindInventoryEvents();
	DeactivatePreviewStage();
	RemoveWidget();

	if (FSlateApplication::IsInitialized())
	{
		if (InputProcessor.IsValid())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
		}
		if (AppActivationHandle.IsValid())
		{
			FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(AppActivationHandle);
		}
	}
	InputProcessor.Reset();
	if (WorldTearDownHandle.IsValid())
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
	}
	LoadedTextures.Reset();
	Super::Deinitialize();
}

void UOutpostDroneBenchSubsystem::LoadResources()
{
	const FString JsonPath = FPaths::ProjectContentDir() / TEXT("Data/drone_bench_ui.json");
	FString Err;
	if (OutpostDroneBenchRules::LoadConfigFromFile(JsonPath, Config, &Err))
	{
		OutpostDroneBenchRules::RegisterLocalization(Config);
	}

	const FString BgPath = FPaths::ProjectContentDir() / Config.StageBackgroundImage;
	if (FPaths::FileExists(BgPath))
	{
		if (UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(BgPath))
		{
			LoadedTextures.Add(Tex);
			StageBgBrush.SetResourceObject(Tex);
			StageBgBrush.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		}
	}
}

const UOutpostDroneDatabase* UOutpostDroneBenchSubsystem::GetDroneDatabase() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UOutpostDroneDatabase>() : nullptr;
}

UOutpostInventoryComponent* UOutpostDroneBenchSubsystem::GetInventory() const
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = (GI && World) ? GI->GetFirstLocalPlayerController(World) : nullptr;
	return PC ? AOutpostPlayerState::FindInventory(PC) : nullptr;
}

bool UOutpostDroneBenchSubsystem::CanBenchReceiveInput() const
{
	if (!bBenchOpen)
	{
		return false;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (const UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			return Menu->CanUiLayerReceiveInput(EOutpostUiLayer::DroneBench);
		}
	}
	return true;
}

TSharedPtr<SWidget> UOutpostDroneBenchSubsystem::GetFocusWidget() const
{
	return BenchWidget;
}

bool UOutpostDroneBenchSubsystem::GetResolvedPreviewPartMeshesForTest(TMap<FName, FString>& OutPartMeshes, FString& OutWeaponMeshPath) const
{
	if (const AOutpostDronePreviewStageActor* Stage = PreviewStageActor.Get())
	{
		OutPartMeshes = Stage->GetResolvedPartMeshPathsForTest();
		OutWeaponMeshPath = Stage->GetResolvedWeaponMeshPathForTest();
		return !OutPartMeshes.IsEmpty() || !OutWeaponMeshPath.IsEmpty();
	}
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	const FOutpostDroneBlueprintDef* Bp = Db ? Db->FindBlueprint(SelectedPlanId) : nullptr;
	if (!Db || !Bp)
	{
		return false;
	}
	OutpostDroneRules::ResolvePartMeshPathsForConfiguration(*Db, *Bp, SelectedParts, OutPartMeshes, OutWeaponMeshPath);
	return !OutPartMeshes.IsEmpty() || !OutWeaponMeshPath.IsEmpty();
}

bool UOutpostDroneBenchSubsystem::IsTickable() const
{
	return bBenchOpen;
}

TStatId UOutpostDroneBenchSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostDroneBenchSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostDroneBenchSubsystem::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}

void UOutpostDroneBenchSubsystem::Tick(float DeltaTime)
{
	(void)DeltaTime;
	if (!bBenchOpen)
	{
		return;
	}
	// Safety auto-close if a higher-priority UI layer (Death, Dialogue, Ending, Pause Menu) took over.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (const UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			const EOutpostUiLayer Top = Menu->GetTopUiLayer();
			if (Menu->IsMenuOpen()
				|| Top == EOutpostUiLayer::MainOrEscapeMenu
				|| Top == EOutpostUiLayer::DeathScreen
				|| Top == EOutpostUiLayer::Dialogue
				|| Top == EOutpostUiLayer::EndingScreen)
			{
				CloseBench();
				return;
			}
		}
	}
	// If async preview meshes finished streaming in, bind the render target and capture now.
	if (!bPreview3DAvailable)
	{
		if (AOutpostDronePreviewStageActor* Stage = PreviewStageActor.Get(); Stage && Stage->HasActiveMesh() && Stage->GetRenderTarget())
		{
			Stage->SetStageActive(true);
			Stage->SetOrbitAndZoom(PreviewYawDeg, PreviewPitchDeg, PreviewZoom);
			Stage->CaptureNowIfActive();
			Preview3DBrush.SetResourceObject(Stage->GetRenderTarget());
			Preview3DBrush.ImageSize = FVector2D(512.0, 512.0);
			bPreview3DAvailable = true;
		}
	}
	BindInventoryEventsIfNeeded();
	if (!StatusNoticeText.IsEmpty() && StatusNoticeExpireTime > 0.0 && FPlatformTime::Seconds() > StatusNoticeExpireTime)
	{
		StatusNoticeText.Reset();
		StatusNoticeExpireTime = 0.0;
	}
}

bool UOutpostDroneBenchSubsystem::IsShowingFullDevCatalog() const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return bHasDevCatalogOverrideForTests ? bShowFullDevCatalogOverrideForTests : OutpostDroneBenchRules::ShouldShowFullDevCatalog();
#endif
}

void UOutpostDroneBenchSubsystem::SetShowFullDevCatalogForTests(bool bShow)
{
#if !UE_BUILD_SHIPPING
	bHasDevCatalogOverrideForTests = true;
	bShowFullDevCatalogOverrideForTests = bShow;
#else
	(void)bShow;
#endif
}

void UOutpostDroneBenchSubsystem::OpenBench(FName InitialPlanId)
{
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	const bool bShowFullDev = IsShowingFullDevCatalog();
	// If no drone model exists in the finished game, the workbench never appears.
	if (!Db || !OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*Db, bShowFullDev))
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			if (!Menu->CanUiLayerReceiveInput(EOutpostUiLayer::DroneBench))
			{
				return;
			}
		}
	}

	const TArray<FName> VisiblePlans = OutpostDroneBenchRules::FilterBlueprints(*Db, GetInventory(), EOutpostDroneBenchFilter::All, bShowFullDev);
	if (VisiblePlans.IsEmpty())
	{
		return;
	}
	if (!InitialPlanId.IsNone() && VisiblePlans.Contains(InitialPlanId))
	{
		SelectBlueprint(InitialPlanId);
	}
	else if (SelectedPlanId.IsNone() || !VisiblePlans.Contains(SelectedPlanId))
	{
		SelectBlueprint(VisiblePlans[0]);
	}

	bBenchOpen = true;
	OnResetGameplayInput.Broadcast();
	BindInventoryEventsIfNeeded();
	EnsureWidgetAttached();
	SyncPreviewStage();
	UpdateInputMode();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			Menu->PushUiLayer(EOutpostUiLayer::DroneBench);
		}
	}
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
}

void UOutpostDroneBenchSubsystem::CloseBench()
{
	if (!bBenchOpen)
	{
		return;
	}
	bBenchOpen = false;
	if (BenchWidget.IsValid())
	{
		BenchWidget->ResetTransientDrag();
	}
	DeactivatePreviewStage();
	RemoveWidget();
	ReleaseInputLock();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
		{
			Menu->PopUiLayer(EOutpostUiLayer::DroneBench);
		}
	}
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_back")));
}

void UOutpostDroneBenchSubsystem::ToggleBench()
{
	if (bBenchOpen)
	{
		CloseBench();
	}
	else
	{
		OpenBench();
	}
}

bool UOutpostDroneBenchSubsystem::SelectBlueprint(FName PlanId)
{
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return false;
	}
	const FOutpostDroneBlueprintDef* Bp = Db->FindBlueprint(PlanId);
	if (!Bp)
	{
		return false;
	}
	SelectedPlanId = Bp->Id;
	SelectedParts = OutpostDroneRules::BuildDefaultSelections(*Bp);
	if (bBenchOpen)
	{
		SyncPreviewStage();
	}
	return true;
}

bool UOutpostDroneBenchSubsystem::SelectPartForSlot(FName SlotId, FName PartId)
{
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return false;
	}
	const FOutpostDroneBlueprintDef* Bp = Db->FindBlueprint(SelectedPlanId);
	if (!Bp || !Bp->FindSwapSlot(SlotId))
	{
		return false;
	}
	if (!IsShowingFullDevCatalog() && !OutpostDroneRules::IsSwapPartModelAvailable(*Db, *Bp, SlotId, PartId))
	{
		return false;
	}

	bool bUpdated = false;
	for (FOutpostDroneSlotSelection& Sel : SelectedParts)
	{
		if (Sel.SlotId == SlotId)
		{
			Sel.PartId = PartId;
			bUpdated = true;
			break;
		}
	}
	if (!bUpdated)
	{
		SelectedParts.Add({ SlotId, PartId });
	}
	if (bBenchOpen)
	{
		SyncPreviewStage();
	}
	return true;
}

void UOutpostDroneBenchSubsystem::ResetSelectedPartsToDefault()
{
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	if (const FOutpostDroneBlueprintDef* Bp = Db ? Db->FindBlueprint(SelectedPlanId) : nullptr)
	{
		SelectedParts = OutpostDroneRules::BuildDefaultSelections(*Bp);
		if (bBenchOpen)
		{
			SyncPreviewStage();
		}
	}
}

void UOutpostDroneBenchSubsystem::SetFilter(EOutpostDroneBenchFilter NewFilter)
{
	ActiveFilter = NewFilter;
}

void UOutpostDroneBenchSubsystem::SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor)
{
	PreviewYawDeg = FMath::Fmod(YawDegrees, 360.f);
	PreviewPitchDeg = FMath::Clamp(PitchDegrees, -65.f, 65.f);
	PreviewZoom = FMath::Clamp(ZoomFactor, 0.60f, 2.50f);
	if (bBenchOpen && PreviewStageActor.IsValid())
	{
		PreviewStageActor->SetOrbitAndZoom(PreviewYawDeg, PreviewPitchDeg, PreviewZoom);
		PreviewStageActor->CaptureNowIfActive();
	}
}

void UOutpostDroneBenchSubsystem::AdjustOrbit(float DeltaYawDeg, float DeltaPitchDeg, float DeltaZoom)
{
	SetOrbitAndZoom(PreviewYawDeg + DeltaYawDeg, PreviewPitchDeg + DeltaPitchDeg, PreviewZoom + DeltaZoom);
}

FOutpostDroneCraftReadiness UOutpostDroneBenchSubsystem::EvaluateCurrentReadiness() const
{
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return FOutpostDroneCraftReadiness();
	}
	return OutpostDroneBenchRules::EvaluateCraftReadiness(*Db, GetInventory(), SelectedPlanId, SelectedParts);
}

EOutpostInventoryOpResult UOutpostDroneBenchSubsystem::RequestCraftSelected(bool bAutoEquipIfSlotEmpty, int64* OutCraftedInstanceId)
{
	UOutpostInventoryComponent* Inv = GetInventory();
	if (!Inv)
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}
	const FString BuildCode = OutpostDroneRules::EncodeBuildCode(SelectedPlanId, SelectedParts);
	const uint32 Seq = Inv->GetTransactionSeq();
	const EOutpostInventoryOpResult Res = Inv->RequestCraftDrone(SelectedPlanId, BuildCode, bAutoEquipIfSlotEmpty, Seq, OutCraftedInstanceId);
	if (Res == EOutpostInventoryOpResult::PendingServerApproval)
	{
		PendingCraftClientRequestId = Inv->GetLastClientRequestId();
		return Res;
	}
	HandleInventoryOpCompleted(0, Res, Inv->GetTransactionSeq());
	return Res;
}

void UOutpostDroneBenchSubsystem::HandleInventoryOpCompleted(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 ServerTransactionSeq)
{
	(void)ServerTransactionSeq;
	if (ClientRequestId != 0 && ClientRequestId != PendingCraftClientRequestId)
	{
		return;
	}
	PendingCraftClientRequestId = 0;

	if (Result == EOutpostInventoryOpResult::Success)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("CraftSuccess"), TEXT("Drone built and stored.")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_move")));
	}
	else if (Result == EOutpostInventoryOpResult::BlockedInCombat)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("CraftFailedCombat"), TEXT("Cannot build while in combat.")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::NoSpace)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("CraftFailedSpace"), TEXT("Not enough bag space.")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::DroneModelMissing || Result == EOutpostInventoryOpResult::InvalidDroneConfiguration)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("CraftUnavailable"), TEXT("Cannot build this configuration.")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::BlueprintLocked)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("BlueprintLockedBadge"), TEXT("Blueprint not yet unlocked")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::InsufficientMaterials)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("MaterialsMissingBadge"), TEXT("Missing materials")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::NotAtWorkbench)
	{
		StatusNoticeText = OutpostDroneBenchRules::GetLocalizedText(TEXT("CraftFailedNotAtBench"), TEXT("Move closer to Bodkin's workbench to build.")).ToString();
		StatusNoticeExpireTime = FPlatformTime::Seconds() + 3.5;
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_bag_reject")));
	}
	else if (Result == EOutpostInventoryOpResult::PlayerDead)
	{
		CloseBench();
	}
}

void UOutpostDroneBenchSubsystem::BindInventoryEventsIfNeeded()
{
	UOutpostInventoryComponent* Inv = GetInventory();
	if (Inv == BoundInventory.Get())
	{
		return;
	}
	UnbindInventoryEvents();
	if (Inv)
	{
		BoundInventory = Inv;
		InventoryOpCompletedHandle = Inv->OnInventoryOpCompleted().AddUObject(
			this, &UOutpostDroneBenchSubsystem::HandleInventoryOpCompleted);
	}
}

void UOutpostDroneBenchSubsystem::UnbindInventoryEvents()
{
	if (UOutpostInventoryComponent* Inv = BoundInventory.Get(); Inv && InventoryOpCompletedHandle.IsValid())
	{
		Inv->OnInventoryOpCompleted().Remove(InventoryOpCompletedHandle);
	}
	InventoryOpCompletedHandle.Reset();
	BoundInventory.Reset();
}

void UOutpostDroneBenchSubsystem::EnsureWidgetAttached()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!BenchWidget.IsValid())
	{
		BenchWidget = SNew(SOutpostDroneBenchWidget).OwnerSubsystem(this);
		Viewport->AddViewportWidgetContent(BenchWidget.ToSharedRef(), DroneBenchViewportZOrder);
	}
}

void UOutpostDroneBenchSubsystem::RemoveWidget()
{
	if (!BenchWidget.IsValid())
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			if (UGameViewportClient* Viewport = World->GetGameViewport())
			{
				Viewport->RemoveViewportWidgetContent(BenchWidget.ToSharedRef());
			}
		}
	}
	BenchWidget.Reset();
}

void UOutpostDroneBenchSubsystem::SyncPreviewStage()
{
	bPreview3DAvailable = false;
	const UOutpostDroneDatabase* Db = GetDroneDatabase();
	const FOutpostDroneBlueprintDef* Bp = Db ? Db->FindBlueprint(SelectedPlanId) : nullptr;
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!Bp || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		DeactivatePreviewStage();
		return;
	}
	if (!OutpostDroneRules::IsBlueprintModelInstalled(*Db, *Bp))
	{
		DeactivatePreviewStage();
		return;
	}
	if (!PreviewStageActor.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostDronePreviewStageActor* Stage = World->SpawnActor<AOutpostDronePreviewStageActor>(
			FVector(0.f, 0.f, -52000.f), FRotator::ZeroRotator, Params);
		if (!Stage)
		{
			return;
		}
		Stage->ConfigureRenderTarget(512);
		PreviewStageActor = Stage;
		LoadedPreviewBuildCode.Reset();
	}

	AOutpostDronePreviewStageActor* Stage = PreviewStageActor.Get();
	const FString DesiredBuildCode = OutpostDroneRules::EncodeBuildCode(Bp->Id, SelectedParts);
	if (LoadedPreviewBuildCode != DesiredBuildCode)
	{
		Stage->LoadBlueprintMeshes(*Db, *Bp, SelectedParts);
		LoadedPreviewBuildCode = DesiredBuildCode;
	}

	if (Stage->HasActiveMesh() && Stage->GetRenderTarget())
	{
		Stage->SetStageActive(true);
		Stage->SetOrbitAndZoom(PreviewYawDeg, PreviewPitchDeg, PreviewZoom);
		Stage->CaptureNowIfActive();
		Preview3DBrush.SetResourceObject(Stage->GetRenderTarget());
		Preview3DBrush.ImageSize = FVector2D(512.0, 512.0);
		bPreview3DAvailable = true;
	}
	else
	{
		Stage->SetStageActive(false);
	}
}

void UOutpostDroneBenchSubsystem::DeactivatePreviewStage()
{
	bPreview3DAvailable = false;
	if (AOutpostDronePreviewStageActor* Stage = PreviewStageActor.Get())
	{
		Stage->SetStageActive(false);
	}
}

void UOutpostDroneBenchSubsystem::UpdateInputMode()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = (GI && World) ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC)
	{
		return;
	}
	PC->FlushPressedKeys();
	if (!bInputLockApplied)
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		bInputLockApplied = true;
		LockedPC = PC;
	}
	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	if (BenchWidget.IsValid())
	{
		Mode.SetWidgetToFocus(BenchWidget);
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
}

void UOutpostDroneBenchSubsystem::ReleaseInputLock()
{
	if (bInputLockApplied)
	{
		if (APlayerController* PC = LockedPC.Get())
		{
			PC->SetIgnoreMoveInput(false);
			PC->SetIgnoreLookInput(false);
		}
		bInputLockApplied = false;
		LockedPC.Reset();
	}
}

bool UOutpostDroneBenchSubsystem::HandlePreKeyDown(const FKeyEvent& KeyEvent)
{
	return HandleKeyDownForKey(KeyEvent.GetKey());
}

bool UOutpostDroneBenchSubsystem::HandleKeyDownForKey(const FKey& Key)
{
	if (!CanBenchReceiveInput())
	{
		return false;
	}
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		CloseBench();
		return true;
	}
	if (Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		SetLastInputWasGamepad(true);
		RequestCraftSelected(true);
		return true;
	}
	if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Up)
	{
		if (const UOutpostDroneDatabase* Db = GetDroneDatabase())
		{
			const TArray<FName> List = OutpostDroneBenchRules::FilterBlueprints(*Db, GetInventory(), ActiveFilter, IsShowingFullDevCatalog());
			const int32 CurIdx = List.IndexOfByKey(SelectedPlanId);
			if (CurIdx > 0)
			{
				SelectBlueprint(List[CurIdx - 1]);
			}
		}
		return true;
	}
	if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Down)
	{
		if (const UOutpostDroneDatabase* Db = GetDroneDatabase())
		{
			const TArray<FName> List = OutpostDroneBenchRules::FilterBlueprints(*Db, GetInventory(), ActiveFilter, IsShowingFullDevCatalog());
			const int32 CurIdx = List.IndexOfByKey(SelectedPlanId);
			if (CurIdx != INDEX_NONE && CurIdx + 1 < List.Num())
			{
				SelectBlueprint(List[CurIdx + 1]);
			}
		}
		return true;
	}
	return false;
}

bool UOutpostDroneBenchSubsystem::HandlePreAnalog(const FAnalogInputEvent& AnalogEvent)
{
	return HandleAnalogForKey(AnalogEvent.GetKey(), AnalogEvent.GetAnalogValue());
}

bool UOutpostDroneBenchSubsystem::HandleAnalogForKey(const FKey& Key, float Val)
{
	if (!CanBenchReceiveInput())
	{
		return false;
	}
	if (FMath::Abs(Val) < 0.20f)
	{
		return false;
	}
	if (Key == EKeys::Gamepad_RightX)
	{
		SetLastInputWasGamepad(true);
		AdjustOrbit(Val * 3.5f, 0.f, 0.f);
		return true;
	}
	if (Key == EKeys::Gamepad_RightY)
	{
		SetLastInputWasGamepad(true);
		AdjustOrbit(0.f, Val * 2.5f, 0.f);
		return true;
	}
	if (Key == EKeys::Gamepad_LeftTriggerAxis)
	{
		SetLastInputWasGamepad(true);
		AdjustOrbit(0.f, 0.f, -Val * 0.04f);
		return true;
	}
	if (Key == EKeys::Gamepad_RightTriggerAxis)
	{
		SetLastInputWasGamepad(true);
		AdjustOrbit(0.f, 0.f, Val * 0.04f);
		return true;
	}
	return false;
}

void UOutpostDroneBenchSubsystem::OnApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive && BenchWidget.IsValid())
	{
		BenchWidget->ResetTransientDrag();
	}
}

void UOutpostDroneBenchSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		CloseBench();
		PreviewStageActor.Reset();
		LoadedPreviewBuildCode.Reset();
	}
}
