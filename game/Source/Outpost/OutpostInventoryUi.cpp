#include "OutpostInventoryUi.h"

#include "Brushes/SlateColorBrush.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Layout/Clipping.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostInputRouter.h"
#include "OutpostMenu.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const FString InvLocNamespace = TEXT("Outpost.Inventory");
	const FName BagContainerId(TEXT("bag"));

	constexpr float PadDeadzone = 0.55f;
	constexpr double PadFirstRepeatSec = 0.34;
	constexpr double PadHoldRepeatSec = 0.12;

	enum class EInvNavDir : uint8
	{
		None,
		Up,
		Down,
		Left,
		Right,
	};

	struct FOpenWindowRecord
	{
		EOutpostInvWindowKind Kind = EOutpostInvWindowKind::Character;
		int64 BoxInstanceId = 0; // non-zero only for Kind == Box
		FString WindowKey;
		FOutpostInvRect Rect;
		bool bHasUserPos = false;
	};

	FString MakeWindowKey(EOutpostInvWindowKind Kind, int64 BoxInstanceId = 0)
	{
		switch (Kind)
		{
		case EOutpostInvWindowKind::Character: return TEXT("character");
		case EOutpostInvWindowKind::Bag: return TEXT("bag");
		case EOutpostInvWindowKind::Inspect: return TEXT("inspect");
		case EOutpostInvWindowKind::Box: return FString::Printf(TEXT("box_%lld"), BoxInstanceId);
		default: return TEXT("unknown");
		}
	}

	FString EquipSlotLabelKey(EOutpostEquipSlot Slot)
	{
		switch (Slot)
		{
		case EOutpostEquipSlot::Helmet: return TEXT("SlotHelmet");
		case EOutpostEquipSlot::Chest: return TEXT("SlotChest");
		case EOutpostEquipSlot::Gloves: return TEXT("SlotGloves");
		case EOutpostEquipSlot::Legs: return TEXT("SlotLegs");
		case EOutpostEquipSlot::Boots: return TEXT("SlotBoots");
		case EOutpostEquipSlot::DogTags: return TEXT("SlotDogTags");
		case EOutpostEquipSlot::Insignia: return TEXT("SlotInsignia");
		case EOutpostEquipSlot::Goggles: return TEXT("SlotGoggles");
		case EOutpostEquipSlot::Device: return TEXT("SlotDevice");
		case EOutpostEquipSlot::WeaponSet1Main:
		case EOutpostEquipSlot::WeaponSet2Main: return TEXT("SlotMain");
		case EOutpostEquipSlot::WeaponSet1Sidearm:
		case EOutpostEquipSlot::WeaponSet2Sidearm: return TEXT("SlotPistol");
		default: return TEXT("WinCharacter");
		}
	}

	FString AttachSlotLabelKey(EOutpostWeaponAttachSlot Slot)
	{
		switch (Slot)
		{
		case EOutpostWeaponAttachSlot::Sight: return TEXT("AttachSlotSight");
		case EOutpostWeaponAttachSlot::Magazine: return TEXT("AttachSlotMagazine");
		case EOutpostWeaponAttachSlot::Charm: return TEXT("AttachSlotCharm");
		case EOutpostWeaponAttachSlot::Seal: return TEXT("AttachSlotSeal");
		default: return TEXT("AttachEmpty");
		}
	}

	FString RarityLabelKey(EOutpostRarity R)
	{
		switch (R)
		{
		case EOutpostRarity::Common: return TEXT("TierCommon");
		case EOutpostRarity::Uncommon: return TEXT("TierUncommon");
		case EOutpostRarity::Rare: return TEXT("TierRare");
		case EOutpostRarity::Epic: return TEXT("TierEpic");
		case EOutpostRarity::Legendary: return TEXT("TierLegendary");
		default: return TEXT("TierGray");
		}
	}

	FLinearColor RarityColor(const FOutpostInvColorsConfig& C, EOutpostRarity R)
	{
		switch (R)
		{
		case EOutpostRarity::Common: return FOutpostInvColorsConfig::ToLinear(C.TierCommon, FLinearColor(0.94f, 0.91f, 0.86f, 1.f));
		case EOutpostRarity::Uncommon: return FOutpostInvColorsConfig::ToLinear(C.TierUncommon, FLinearColor(0.43f, 0.82f, 0.47f, 1.f));
		case EOutpostRarity::Rare: return FOutpostInvColorsConfig::ToLinear(C.TierRare, FLinearColor(0.37f, 0.68f, 0.96f, 1.f));
		case EOutpostRarity::Epic: return FOutpostInvColorsConfig::ToLinear(C.TierEpic, FLinearColor(0.75f, 0.47f, 0.95f, 1.f));
		case EOutpostRarity::Legendary: return FOutpostInvColorsConfig::ToLinear(C.TierLegendary, FLinearColor(1.f, 0.71f, 0.25f, 1.f));
		default: return FOutpostInvColorsConfig::ToLinear(C.TierGray, FLinearColor(0.61f, 0.59f, 0.55f, 1.f));
		}
	}

	FString StatLabel(FName StatKey)
	{
		const FString S = StatKey.ToString();
		auto L = [](const TCHAR* K, const TCHAR* F) { return OutpostInventoryUiRules::GetLocalizedText(K, F).ToString(); };
		if (S.Equals(TEXT("dmg"), ESearchCase::IgnoreCase) || S.Equals(TEXT("damage"), ESearchCase::IgnoreCase)) return L(TEXT("StatDamage"), TEXT("Damage"));
		if (S.Equals(TEXT("rpm"), ESearchCase::IgnoreCase)) return L(TEXT("StatRpm"), TEXT("Fire rate"));
		if (S.Equals(TEXT("mag"), ESearchCase::IgnoreCase)) return L(TEXT("StatMag"), TEXT("Magazine"));
		if (S.Equals(TEXT("armor"), ESearchCase::IgnoreCase)) return L(TEXT("StatArmor"), TEXT("Armour"));
		if (S.Equals(TEXT("hp"), ESearchCase::IgnoreCase) || S.Equals(TEXT("health"), ESearchCase::IgnoreCase)) return L(TEXT("StatHealth"), TEXT("Health"));
		if (S.Equals(TEXT("reload"), ESearchCase::IgnoreCase)) return L(TEXT("StatReload"), TEXT("Reload"));
		if (S.Equals(TEXT("spread"), ESearchCase::IgnoreCase)) return L(TEXT("StatSpread"), TEXT("Spread"));
		if (S.Equals(TEXT("recoil"), ESearchCase::IgnoreCase)) return L(TEXT("StatRecoil"), TEXT("Recoil"));
		if (S.Equals(TEXT("noise"), ESearchCase::IgnoreCase)) return L(TEXT("StatNoise"), TEXT("Noise"));
		if (S.Equals(TEXT("speed"), ESearchCase::IgnoreCase)) return L(TEXT("StatSpeed"), TEXT("Speed"));
		if (S.Equals(TEXT("stealth"), ESearchCase::IgnoreCase)) return L(TEXT("StatStealth"), TEXT("Stealth"));
		if (S.Equals(TEXT("crit"), ESearchCase::IgnoreCase)) return L(TEXT("StatCrit"), TEXT("Crit"));
		if (S.Equals(TEXT("dodge"), ESearchCase::IgnoreCase)) return L(TEXT("StatDodge"), TEXT("Dodge"));
		if (S.Equals(TEXT("range"), ESearchCase::IgnoreCase)) return L(TEXT("StatRange"), TEXT("Range"));
		if (S.Equals(TEXT("heat"), ESearchCase::IgnoreCase)) return L(TEXT("StatHeat"), TEXT("Heat"));
		if (S.Equals(TEXT("weak"), ESearchCase::IgnoreCase) || S.Equals(TEXT("weakspot"), ESearchCase::IgnoreCase)) return L(TEXT("StatWeakspot"), TEXT("Weakspot"));
		if (S.Equals(TEXT("stability"), ESearchCase::IgnoreCase) || S.Equals(TEXT("calm"), ESearchCase::IgnoreCase)) return L(TEXT("StatStability"), TEXT("Stability"));
		if (S.Equals(TEXT("zoom"), ESearchCase::IgnoreCase)) return L(TEXT("StatZoom"), TEXT("Zoom"));
		return S;
	}

	bool IsLowerBetterStat(FName StatKey)
	{
		const FString S = StatKey.ToString();
		return S.Equals(TEXT("reload"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("spread"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("recoil"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("noise"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("heat"), ESearchCase::IgnoreCase);
	}

	bool MatchesBagFilterTab(EOutpostBagFilterTab Tab, EOutpostItemCategory Cat)
	{
		switch (Tab)
		{
		case EOutpostBagFilterTab::Weapons:
			return Cat == EOutpostItemCategory::MainWeapon
				|| Cat == EOutpostItemCategory::Sidearm
				|| Cat == EOutpostItemCategory::WeaponAttachment;
		case EOutpostBagFilterTab::Armour:
			return Cat == EOutpostItemCategory::Helmet
				|| Cat == EOutpostItemCategory::Chest
				|| Cat == EOutpostItemCategory::Gloves
				|| Cat == EOutpostItemCategory::Legs
				|| Cat == EOutpostItemCategory::Boots
				|| Cat == EOutpostItemCategory::ArmorMod;
		case EOutpostBagFilterTab::Extras:
			return Cat == EOutpostItemCategory::DogTags
				|| Cat == EOutpostItemCategory::Insignia
				|| Cat == EOutpostItemCategory::Goggles
				|| Cat == EOutpostItemCategory::Device;
		case EOutpostBagFilterTab::Supplies:
			return Cat == EOutpostItemCategory::Supply
				|| Cat == EOutpostItemCategory::Box;
		case EOutpostBagFilterTab::All:
		default:
			return true;
		}
	}

	EOutpostEquipSlot DefaultEquipSlotForCategory(EOutpostItemCategory Cat, int32 ActiveWeaponSet)
	{
		switch (Cat)
		{
		case EOutpostItemCategory::Helmet: return EOutpostEquipSlot::Helmet;
		case EOutpostItemCategory::Chest: return EOutpostEquipSlot::Chest;
		case EOutpostItemCategory::Gloves: return EOutpostEquipSlot::Gloves;
		case EOutpostItemCategory::Legs: return EOutpostEquipSlot::Legs;
		case EOutpostItemCategory::Boots: return EOutpostEquipSlot::Boots;
		case EOutpostItemCategory::DogTags: return EOutpostEquipSlot::DogTags;
		case EOutpostItemCategory::Insignia: return EOutpostEquipSlot::Insignia;
		case EOutpostItemCategory::Goggles: return EOutpostEquipSlot::Goggles;
		case EOutpostItemCategory::Device: return EOutpostEquipSlot::Device;
		case EOutpostItemCategory::MainWeapon:
			return ActiveWeaponSet == 1 ? EOutpostEquipSlot::WeaponSet2Main : EOutpostEquipSlot::WeaponSet1Main;
		case EOutpostItemCategory::Sidearm:
			return ActiveWeaponSet == 1 ? EOutpostEquipSlot::WeaponSet2Sidearm : EOutpostEquipSlot::WeaponSet1Sidearm;
		default: return EOutpostEquipSlot::None;
		}
	}

	bool IsWeaponCategory(EOutpostItemCategory Cat)
	{
		return Cat == EOutpostItemCategory::MainWeapon || Cat == EOutpostItemCategory::Sidearm;
	}

	bool IsArmorCategory(EOutpostItemCategory Cat)
	{
		return Cat == EOutpostItemCategory::Helmet
			|| Cat == EOutpostItemCategory::Chest
			|| Cat == EOutpostItemCategory::Gloves
			|| Cat == EOutpostItemCategory::Legs
			|| Cat == EOutpostItemCategory::Boots;
	}

	bool IsBoxContainer(FName ContainerId, int64& OutBoxId)
	{
		return OutpostGridRules::IsBoxContainerId(ContainerId, OutBoxId);
	}
}

// ---------------------------------------------------------------------------
// OutpostInventoryUiRules (pure, unit-testable layout, placement & persistence)
// ---------------------------------------------------------------------------

namespace OutpostInventoryUiRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostInventoryUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostInventoryUiConfig Parsed;
		FText FailReason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, true, &FailReason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid inventory_ui.json: %s"), *FailReason.ToString()); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostInventoryUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostInvLocEntry& Entry : Config.Localization)
		{
			if (Entry.Key.IsEmpty() || Entry.En.IsEmpty())
			{
				continue;
			}
			FPolyglotTextData Poly(ELocalizedTextSourceCategory::Game, InvLocNamespace, Entry.Key, Entry.En, TEXT("en"));
			if (!Entry.De.IsEmpty())
			{
				Poly.AddLocalizedString(TEXT("de"), Entry.De);
			}
			Entries.Add(MoveTemp(Poly));
		}
		if (!Entries.IsEmpty())
		{
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries, true);
		}
	}

	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish)
	{
		FText OutText;
		if (FText::FindTextInLiveTable_Advanced(InvLocNamespace, Key, OutText))
		{
			return OutText;
		}
		return FText::FromString(FallbackEnglish);
	}

	FText FormatOpRejectionNotice(EOutpostInventoryOpResult Result)
	{
		switch (Result)
		{
		case EOutpostInventoryOpResult::CannotUnequipLastSidearm:
			return GetLocalizedText(TEXT("ErrLastSidearm"), TEXT("Cannot unequip your last pistol."));
		case EOutpostInventoryOpResult::EmptyWeaponSet:
			return GetLocalizedText(TEXT("ErrEmptyWeaponSet"), TEXT("Weapon set is empty."));
		case EOutpostInventoryOpResult::CannotShredModifiedItem:
			return GetLocalizedText(TEXT("ErrShredModified"), TEXT("Cannot shred items with permanent mods or a seal."));
		case EOutpostInventoryOpResult::CannotShredSouledItem:
			return GetLocalizedText(TEXT("ErrShredSouled"), TEXT("Cannot shred items with soul."));
		case EOutpostInventoryOpResult::CannotShredItemType:
			return GetLocalizedText(TEXT("ErrShredType"), TEXT("This item cannot be shredded."));
		case EOutpostInventoryOpResult::BlockedInCombat:
			return GetLocalizedText(TEXT("ErrBlockedCombat"), TEXT("Blocked while in combat."));
		case EOutpostInventoryOpResult::PlayerDead:
			return GetLocalizedText(TEXT("ErrPlayerDead"), TEXT("Unavailable while downed."));
		case EOutpostInventoryOpResult::NotRemovable:
			return GetLocalizedText(TEXT("PermanentWarning"), TEXT("Permanent — cannot be removed"));
		case EOutpostInventoryOpResult::ArmorModSlotsFull:
			return GetLocalizedText(TEXT("ErrArmorModsFull"), TEXT("All mod slots are full."));
		case EOutpostInventoryOpResult::IncompatibleSlot:
		case EOutpostInventoryOpResult::IncompatibleAttachment:
			return GetLocalizedText(TEXT("ErrIncompatible"), TEXT("Does not fit this slot."));
		case EOutpostInventoryOpResult::NoSpace:
			return GetLocalizedText(TEXT("ErrNoSpace"), TEXT("Not enough space."));
		case EOutpostInventoryOpResult::SaveWriteFailed:
			return GetLocalizedText(TEXT("ErrSaveFailed"), TEXT("Could not save to disk."));
		case EOutpostInventoryOpResult::Success:
		case EOutpostInventoryOpResult::PendingServerApproval:
		case EOutpostInventoryOpResult::StaleTransaction:
		default:
			return FText::GetEmpty();
		}
	}

	void ComputeDefaultWindowRects(
		const FVector2f& ViewportSize,
		const FOutpostInventoryUiConfig& Config,
		const FOutpostHudConfig& HudConfig,
		FOutpostInvRect& OutCharacterRect,
		FOutpostInvRect& OutBagRect,
		FOutpostInvRect& OutInspectRect)
	{
		const float W = FMath::Max(640.f, ViewportSize.X);
		const float H = FMath::Max(480.f, ViewportSize.Y);
		const float Scale = FMath::Clamp(H / FMath::Max(1.f, Config.ReferenceHeight), 0.55f, 2.5f);
		const float EdgeMargin = 20.f * Scale;

		// Query combat HUD's CenterClearZone so default Character (left) and Bag (right) leave the center clear on 1080p, 1440p, 4K and 21:9.
		const FOutpostHudLayoutMetrics HudMetrics = OutpostHudLayout::ComputeLayoutMetrics(ViewportSize, HudConfig, 100.f);
		const FOutpostHudRect& Clear = HudMetrics.CenterClearZone;

		const float MaxLeftSideW = FMath::Max(240.f * Scale, Clear.Left - EdgeMargin - 8.f * Scale);
		const float MaxRightSideW = FMath::Max(240.f * Scale, (W - Clear.Right()) - EdgeMargin - 8.f * Scale);

		const float CharW = FMath::Min(Config.DefaultCharacterRect.Width * Scale, MaxLeftSideW);
		const float CharH = FMath::Min(Config.DefaultCharacterRect.Height * Scale, H - EdgeMargin * 2.f);
		const float CharTop = FMath::Clamp(Config.DefaultCharacterRect.Top * Scale, EdgeMargin, FMath::Max(EdgeMargin, H - CharH - EdgeMargin));
		OutCharacterRect = { EdgeMargin, CharTop, CharW, CharH };

		const float BagW = FMath::Min(Config.DefaultBagRect.Width * Scale, MaxRightSideW);
		const float BagH = FMath::Min(Config.DefaultBagRect.Height * Scale, H - EdgeMargin * 2.f);
		const float BagTop = FMath::Clamp(Config.DefaultBagRect.Top * Scale, EdgeMargin, FMath::Max(EdgeMargin, H - BagH - EdgeMargin));
		const float BagLeft = FMath::Max(Clear.Right() + 8.f * Scale, W - BagW - EdgeMargin);
		OutBagRect = { BagLeft, BagTop, BagW, BagH };

		const float InspW = FMath::Min(Config.DefaultInspectRect.Width * Scale, W - EdgeMargin * 2.f);
		const float InspH = FMath::Min(Config.DefaultInspectRect.Height * Scale, H - EdgeMargin * 2.f);
		OutInspectRect = { (W - InspW) * 0.5f, (H - InspH) * 0.5f, InspW, InspH };
	}

	FOutpostInvRect ClampWindowToViewport(const FOutpostInvRect& Rect, const FVector2f& ViewportSize, float Margin)
	{
		FOutpostInvRect R = Rect;
		const float MaxX = FMath::Max(Margin, ViewportSize.X - R.Width - Margin);
		const float MaxY = FMath::Max(Margin, ViewportSize.Y - R.Height - Margin);
		R.Left = FMath::Clamp(R.Left, Margin, MaxX);
		R.Top = FMath::Clamp(R.Top, Margin, MaxY);
		return R;
	}

	bool EvaluatePlacementValidity(
		const UOutpostInventoryComponent& Inventory,
		const UOutpostItemDatabase& Database,
		int64 ItemInstanceId,
		FName TargetContainerId,
		int32 TargetX,
		int32 TargetY,
		bool bTargetRotated)
	{
		const FOutpostItemInstance* Inst = Inventory.FindItemById(ItemInstanceId);
		if (!Inst)
		{
			return false;
		}
		const FOutpostItemDef* Def = Database.FindItem(Inst->DefId);
		if (!Def)
		{
			return false;
		}
		// Check box acceptance rules when targeting a box container.
		int64 TargetBoxId = 0;
		if (IsBoxContainer(TargetContainerId, TargetBoxId))
		{
			if (TargetBoxId == ItemInstanceId || Def->Category == EOutpostItemCategory::Box)
			{
				return false;
			}
			const FOutpostItemInstance* BoxInst = Inventory.FindItemById(TargetBoxId);
			if (!BoxInst || BoxInst->ContainerId != BagContainerId)
			{
				return false;
			}
			const FOutpostItemDef* BoxDef = Database.FindItem(BoxInst->DefId);
			const FOutpostBoxRuleDef* Rule = BoxDef ? Database.FindBoxRule(BoxDef->BoxType) : nullptr;
			if (!Rule || !OutpostGridRules::BoxAcceptsItem(*Rule, *Def, *Inst))
			{
				return false;
			}
		}
		else if (TargetContainerId != BagContainerId)
		{
			return false;
		}

		const int32 Cols = (TargetContainerId == BagContainerId)
			? Database.GridConfig().BagColumns
			: Database.GridConfig().BoxColumns;
		auto GetSize = [&Database](FName DefId) -> FIntPoint
		{
			const FOutpostItemDef* D = Database.FindItem(DefId);
			return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
		};
		const int32 FootW = bTargetRotated ? Def->GridHeight : Def->GridWidth;
		const int32 FootH = bTargetRotated ? Def->GridWidth : Def->GridHeight;
		return OutpostGridRules::CanPlaceInContainer(
			Inventory.GetBagItems(),
			GetSize,
			TargetContainerId,
			Cols,
			Database.GridConfig().MaxRows,
			ItemInstanceId,
			TargetX,
			TargetY,
			FootW,
			FootH);
	}

	bool UsesProceduralOutlineArt(EOutpostItemCategory Category)
	{
		return Category == EOutpostItemCategory::WeaponAttachment
			|| Category == EOutpostItemCategory::ArmorMod;
	}

	bool SaveWindowLayoutToFile(const FOutpostWindowLayoutSave& Layout, const FString& FilePath, FString* OutError)
	{
		FString JsonOut;
		if (!FJsonObjectConverter::UStructToJsonObjectString(Layout, JsonOut, 0, 0))
		{
			if (OutError) { *OutError = TEXT("Failed to serialize window layout"); }
			return false;
		}
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);
		if (!FFileHelper::SaveStringToFile(JsonOut, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot write '%s'"), *FilePath); }
			return false;
		}
		return true;
	}

	bool LoadWindowLayoutFromFile(const FString& FilePath, FOutpostWindowLayoutSave& OutLayout, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostWindowLayoutSave Parsed;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid layout JSON '%s'"), *FilePath); }
			return false;
		}
		OutLayout = MoveTemp(Parsed);
		return true;
	}

	FString GetDefaultWindowLayoutPath()
	{
		return FPaths::ProjectSavedDir() / TEXT("Config/OutpostWindowLayout.json");
	}
}

// ---------------------------------------------------------------------------
// AOutpostInspectStageActor (on-demand 3D capture; renders ONLY while open)
// ---------------------------------------------------------------------------

AOutpostInspectStageActor::AOutpostInspectStageActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorHiddenInGame(true);

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(RootPivot);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemMesh->SetCastShadow(false);

	SceneCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
	SceneCapture->SetupAttachment(RootPivot);
	SceneCapture->SetRelativeLocation(FVector(-115.f, 0.f, 8.f));
	SceneCapture->SetRelativeRotation(FRotator(-4.f, 0.f, 0.f));
	SceneCapture->FOVAngle = 36.f;
	SceneCapture->bCaptureEveryFrame = false;
	SceneCapture->bCaptureOnMovement = false;
	SceneCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	SceneCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;

	KeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(RootPivot);
	KeyLight->SetRelativeLocation(FVector(-95.f, 75.f, 85.f));
	KeyLight->SetIntensity(3200.f);
	KeyLight->SetLightColor(FLinearColor(1.f, 0.91f, 0.78f, 1.f));
	KeyLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootPivot);
	FillLight->SetRelativeLocation(FVector(-60.f, -95.f, -35.f));
	FillLight->SetIntensity(1100.f);
	FillLight->SetLightColor(FLinearColor(0.62f, 0.76f, 0.95f, 1.f));
	FillLight->SetCastShadows(false);
}

void AOutpostInspectStageActor::ConfigureRenderTarget(int32 SizePx)
{
	if (RenderTarget)
	{
		return;
	}
	RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("InspectRenderTarget"));
	RenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
	RenderTarget->ClearColor = FLinearColor(0.045f, 0.041f, 0.037f, 1.f);
	RenderTarget->InitAutoFormat(FMath::Clamp(SizePx, 128, 1024), FMath::Clamp(SizePx, 128, 1024));
	RenderTarget->UpdateResourceImmediate(true);
	SceneCapture->TextureTarget = RenderTarget;
	SceneCapture->ShowOnlyActorComponents(this);
}

bool AOutpostInspectStageActor::SetInspectedMesh(UStaticMesh* Mesh)
{
	bHasMesh = (Mesh != nullptr);
	ItemMesh->SetStaticMesh(Mesh);
	if (bHasMesh)
	{
		const FBoxSphereBounds B = Mesh->GetBounds();
		const float Radius = FMath::Max(12.f, static_cast<float>(B.SphereRadius));
		BaseCameraDistance = Radius * 2.85f;
		ItemMesh->SetRelativeLocation(-B.Origin);
	}
	return bHasMesh;
}

void AOutpostInspectStageActor::SetOrbitAndZoom(float YawDegrees, float PitchDegrees, float ZoomFactor, bool bAimPreview)
{
	const float ClampedZoom = FMath::Clamp(ZoomFactor, 0.65f, 2.6f);
	if (bAimPreview)
	{
		ItemMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		SceneCapture->SetRelativeLocation(FVector(-BaseCameraDistance * 0.52f, 0.f, BaseCameraDistance * 0.12f));
		SceneCapture->FOVAngle = 24.f;
	}
	else
	{
		ItemMesh->SetRelativeRotation(FRotator(FMath::Clamp(PitchDegrees, -65.f, 65.f), YawDegrees, 0.f));
		SceneCapture->SetRelativeLocation(FVector(-BaseCameraDistance / ClampedZoom, 0.f, 6.f));
		SceneCapture->FOVAngle = 36.f;
	}
}

void AOutpostInspectStageActor::SetStageActive(bool bActive)
{
	bStageActive = bActive;
	SetActorHiddenInGame(!bActive);
	SceneCapture->SetVisibility(bActive);
	KeyLight->SetVisibility(bActive);
	FillLight->SetVisibility(bActive);
}

void AOutpostInspectStageActor::CaptureNowIfActive()
{
	if (bStageActive && bHasMesh && RenderTarget && SceneCapture)
	{
		SceneCapture->CaptureScene();
	}
}

// ---------------------------------------------------------------------------
// FOutpostInventoryInputProcessor
// ---------------------------------------------------------------------------

class FOutpostInventoryInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostInventoryInputProcessor(UOutpostInventoryUiSubsystem* InOwner)
		: Owner(InOwner)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyDown(InKeyEvent) : false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreKeyUp(InKeyEvent) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreAnalog(InAnalogInputEvent) : false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseDown(MouseEvent) : false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		return Owner.IsValid() ? Owner->HandlePreMouseUp(MouseEvent) : false;
	}

	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("OutpostInventoryInputProcessor");
	}

private:
	TWeakObjectPtr<UOutpostInventoryUiSubsystem> Owner;
};

// ---------------------------------------------------------------------------
// SOutpostInventoryWidget (pure Slate floating windows: Character, Bag, Boxes, Inspect)
// ---------------------------------------------------------------------------

class SOutpostInventoryWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostInventoryWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UOutpostInventoryUiSubsystem>, OwnerSubsystem)
		SLATE_ARGUMENT(const FOutpostInventoryUiConfig*, Config)
		SLATE_ARGUMENT(const FOutpostHudConfig*, HudConfig)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._OwnerSubsystem;
		ConfigPtr = InArgs._Config;
		HudConfigPtr = InArgs._HudConfig;
		SetVisibility(EVisibility::Collapsed);
		LoadFonts();
		ScratchVerts.Reserve(4096);
		ScratchIndices.Reserve(8192);
	}

	bool IsAnyWindowOpen() const { return !OpenWindows.IsEmpty(); }

	bool IsWindowOpen(EOutpostInvWindowKind Kind) const
	{
		return OpenWindows.ContainsByPredicate([Kind](const FOpenWindowRecord& W) { return W.Kind == Kind; });
	}

	bool IsBoxWindowOpen(int64 BoxInstanceId) const
	{
		return OpenWindows.ContainsByPredicate([BoxInstanceId](const FOpenWindowRecord& W)
		{
			return W.Kind == EOutpostInvWindowKind::Box && W.BoxInstanceId == BoxInstanceId;
		});
	}

	void OpenOrFocusWindow(EOutpostInvWindowKind Kind, int64 BoxInstanceId = 0)
	{
		const FString Key = MakeWindowKey(Kind, BoxInstanceId);
		const int32 ExistingIdx = OpenWindows.IndexOfByPredicate([&Key](const FOpenWindowRecord& W) { return W.WindowKey == Key; });
		if (ExistingIdx != INDEX_NONE)
		{
			FOpenWindowRecord Rec = OpenWindows[ExistingIdx];
			OpenWindows.RemoveAt(ExistingIdx);
			OpenWindows.Add(MoveTemp(Rec));
		}
		else
		{
			FOpenWindowRecord Rec;
			Rec.Kind = Kind;
			Rec.BoxInstanceId = BoxInstanceId;
			Rec.WindowKey = Key;
			InitializeWindowRect(Rec);
			OpenWindows.Add(MoveTemp(Rec));
		}
		FocusedWindowKey = Key;
		SetVisibility(EVisibility::Visible);
	}

	void CloseWindowByKey(const FString& Key)
	{
		const int32 Idx = OpenWindows.IndexOfByPredicate([&Key](const FOpenWindowRecord& W) { return W.WindowKey == Key; });
		if (Idx == INDEX_NONE)
		{
			return;
		}
		const bool bWasInspect = (OpenWindows[Idx].Kind == EOutpostInvWindowKind::Inspect);
		OpenWindows.RemoveAt(Idx);
		if (bWasInspect)
		{
			HoldInstall.Cancel();
			if (UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get())
			{
				Sub->DeactivateInspectStage();
			}
		}
		if (OpenWindows.IsEmpty())
		{
			ResetTransientState();
			SetVisibility(EVisibility::Collapsed);
		}
		else
		{
			FocusedWindowKey = OpenWindows.Last().WindowKey;
		}
	}

	bool CloseTopmostWindow()
	{
		if (OpenWindows.IsEmpty())
		{
			return false;
		}
		const FString TopKey = OpenWindows.Last().WindowKey;
		CloseWindowByKey(TopKey);
		return true;
	}

	void CloseAllWindows()
	{
		OpenWindows.Reset();
		ResetTransientState();
		if (UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get())
		{
			Sub->DeactivateInspectStage();
		}
		SetVisibility(EVisibility::Collapsed);
	}

	void OpenInspectItem(int64 ItemInstanceId)
	{
		InspectedItemId = ItemInstanceId;
		InspectYaw = 18.f;
		InspectPitch = 6.f;
		InspectZoom = 1.0f;
		bInspectAimView = false;
		SelectedAttachSlot = EOutpostWeaponAttachSlot::Sight;
		SelectedArmorModIdx = 0;
		InspectFocusZone = 0;
		InspectFocusIndex = 0;
		HoldInstall.Cancel();
		bInspectRenderDirty = true;
		OpenOrFocusWindow(EOutpostInvWindowKind::Inspect, 0);
	}

	void ResetTransientState()
	{
		DraggingWindowKey.Empty();
		bDraggingInspectOrbit = false;
		bMouseDraggingItem = false;
		GridGrab.Cancel();
		HoldInstall.Cancel();
		bSearchFocused = false;
		HeldPadDir = EInvNavDir::None;
		PadLeftX = 0.f;
		PadLeftY = 0.f;
		PadRightX = 0.f;
		PadRightY = 0.f;
		PadLT = 0.f;
		PadRT = 0.f;
		NextPadRepeatTime = 0.0;
	}

	void OnInventoryChanged(uint32)
	{
		// Authoritative server update arrived: cancel stale client-side drag/hold if item moved or disappeared.
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		if (!Inv)
		{
			return;
		}
		if (InspectedItemId > 0 && !Inv->FindItemById(InspectedItemId))
		{
			CloseWindowByKey(MakeWindowKey(EOutpostInvWindowKind::Inspect));
		}
		else if (IsWindowOpen(EOutpostInvWindowKind::Inspect))
		{
			bInspectRenderDirty = true;
		}
		// Close box windows whose box was removed.
		for (int32 i = OpenWindows.Num() - 1; i >= 0; --i)
		{
			if (OpenWindows[i].Kind == EOutpostInvWindowKind::Box && !Inv->FindItemById(OpenWindows[i].BoxInstanceId))
			{
				OpenWindows.RemoveAt(i);
			}
		}
		if (OpenWindows.IsEmpty())
		{
			SetVisibility(EVisibility::Collapsed);
		}
	}

	void OnInventoryOpCompleted(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32)
	{
		// Remove optimistic faded preview for this request; on rejection the item snaps back immediately.
		PendingMoves.RemoveAll([ClientRequestId](const FOutpostPendingUiMove& M)
		{
			return M.ClientRequestId == ClientRequestId;
		});

		if (Result != EOutpostInventoryOpResult::Success && Result != EOutpostInventoryOpResult::PendingServerApproval)
		{
			UOutpostAudio::PlayUi(OwnerPtr.Get(), FName(TEXT("ui_bag_reject")));
			const FText Reason = OutpostInventoryUiRules::FormatOpRejectionNotice(Result);
			if (!Reason.IsEmpty())
			{
				ShowBriefNotice(Reason.ToString(), 3.6f);
			}
		}
		else if (Result == EOutpostInventoryOpResult::Success)
		{
			UOutpostAudio::PlayUi(OwnerPtr.Get(), FName(TEXT("ui_bag_move")));
		}
	}

	void ShowBriefNotice(const FString& InText, float DurationSeconds = 3.6f)
	{
		OpNoticeText = InText;
		OpNoticeExpireTime = InText.IsEmpty() ? 0.0 : (FPlatformTime::Seconds() + DurationSeconds);
	}

	void StepTick(float DeltaTime)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || OpenWindows.IsEmpty())
		{
			return;
		}
		if (!OpNoticeText.IsEmpty() && OpNoticeExpireTime > 0.0 && FPlatformTime::Seconds() > OpNoticeExpireTime)
		{
			OpNoticeText.Empty();
			OpNoticeExpireTime = 0.0;
		}
		if (FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive())
		{
			ResetTransientState();
			return;
		}
		const float Dt = FMath::Clamp(DeltaTime, 0.f, 0.06f);

		// 1. Hold-to-install 1.1 s confirmation (weapon seals & permanent armor mods)
		int64 DoneTargetId = 0;
		int64 DonePartId = 0;
		if (HoldInstall.Tick(Dt, DoneTargetId, DonePartId))
		{
			CommitPermanentInstall(DoneTargetId, DonePartId);
		}

		// 2. Controller left-stick directional repeat
		if (HeldPadDir != EInvNavDir::None)
		{
			const double Now = FPlatformTime::Seconds();
			if (Now >= NextPadRepeatTime)
			{
				NextPadRepeatTime = Now + PadHoldRepeatSec;
				HandleDirectionalNav(HeldPadDir);
			}
		}

		// 3. Controller right-stick orbit & LT/RT zoom while Inspect is focused
		if (IsWindowOpen(EOutpostInvWindowKind::Inspect) && FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Inspect))
		{
			if (FMath::Abs(PadRightX) > 0.18f || FMath::Abs(PadRightY) > 0.18f)
			{
				bInspectAimView = false;
				InspectYaw = FMath::Fmod(InspectYaw + PadRightX * 140.f * Dt, 360.f);
				InspectPitch = FMath::Clamp(InspectPitch + PadRightY * 95.f * Dt, -60.f, 60.f);
				bInspectRenderDirty = true;
			}
			const float ZoomAxis = PadRT - PadLT;
			if (FMath::Abs(ZoomAxis) > 0.12f)
			{
				InspectZoom = FMath::Clamp(InspectZoom + ZoomAxis * 1.4f * Dt, 0.65f, 2.6f);
				bInspectRenderDirty = true;
			}
		}

		// 4. On-demand 3D capture (renders ONLY when Inspect is open AND orbit/zoom/item changed!)
		if (IsWindowOpen(EOutpostInvWindowKind::Inspect) && bInspectRenderDirty)
		{
			bInspectRenderDirty = false;
			if (UOutpostInventoryComponent* Inv = Sub->GetInventory())
			{
				if (const FOutpostItemInstance* Inst = Inv->FindItemById(InspectedItemId))
				{
					Sub->SyncInspectStage(Inst->DefId, InspectYaw, InspectPitch, InspectZoom, bInspectAimView);
				}
			}
		}
	}

	bool ProcessPreKeyDown(const FKeyEvent& KeyEvent)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub)
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		const FKey VirtualAcceptKey = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
		const bool bGamepad = Key.IsGamepadKey();
		const bool bIsAccept = (Key == EKeys::Enter || Key == VirtualAcceptKey || Key == EKeys::Gamepad_FaceButton_Bottom);

		// Only accept Inventory input / hotkeys when Inventory is allowed on the unified UI focus stack
		// (blocked when Main/Escape Menu, Ending screen, Questbook or World Map is on top).
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Sub); Menu && !Menu->CanUiLayerReceiveInput(EOutpostUiLayer::Inventory))
		{
			return false;
		}

		// When closed, check keyboard hotkeys C (Character), B (Bag), F (Inspect).
		// Controller Bag (D-Pad Right) is routed via UOutpostInputRouter so chords like LB + D-Pad Right (PartyAccept) win cleanly.
		if (OpenWindows.IsEmpty())
		{
			if (bGamepad)
			{
				return false;
			}
			const UOutpostSettings* Settings = UOutpostSettings::Get(Sub);
			auto Matches = [&](const TCHAR* ActId, const FKey& Fallback)
			{
				return Settings ? Settings->IsActionMatchingKey(ActId, Key) : (Key == Fallback);
			};
			if (Matches(TEXT("Character"), EKeys::C))
			{
				Sub->SetLastInputWasGamepad(false);
				Sub->ToggleCharacterWindow();
				return true;
			}
			if (Matches(TEXT("Bag"), EKeys::B))
			{
				Sub->SetLastInputWasGamepad(false);
				Sub->ToggleBagWindow();
				return true;
			}
			if (Matches(TEXT("Inspect"), EKeys::F))
			{
				Sub->SetLastInputWasGamepad(false);
				Sub->ToggleInspectActiveWeapon();
				return true;
			}
			return false;
		}

		Sub->SetLastInputWasGamepad(bGamepad);

		// Search text editing in Bag window
		if (bSearchFocused)
		{
			if (Key == EKeys::Escape || Key == EKeys::Enter)
			{
				bSearchFocused = false;
				return true;
			}
			if (Key == EKeys::BackSpace)
			{
				if (!SearchQuery.IsEmpty()) { SearchQuery.LeftChopInline(1); }
				return true;
			}
			return false; // Let OnKeyChar receive typed characters
		}

		// Cancel hold if another key is pressed
		if (HoldInstall.bHolding && !bIsAccept)
		{
			HoldInstall.Cancel();
		}

		// Toggle window hotkeys while open
		const UOutpostSettings* Settings = UOutpostSettings::Get(Sub);
		auto Matches = [&](const TCHAR* ActId, const FKey& Fallback)
		{
			return Settings ? Settings->IsActionMatchingKey(ActId, Key) : (Key == Fallback);
		};
		if (!GridGrab.bActive && !bGamepad)
		{
			if (Matches(TEXT("Character"), EKeys::C)) { Sub->ToggleCharacterWindow(); return true; }
			if (Matches(TEXT("Bag"), EKeys::B)) { Sub->ToggleBagWindow(); return true; }
			if (Matches(TEXT("Inspect"), EKeys::F)) { Sub->ToggleInspectActiveWeapon(); return true; }
		}

		// Escape / Controller B: cancel grab first, else close topmost window!
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
		{
			if (GridGrab.bActive)
			{
				GridGrab.Cancel();
				bMouseDraggingItem = false;
				return true;
			}
			if (ActiveEquipSlotFilter != EOutpostEquipSlot::None)
			{
				ActiveEquipSlotFilter = EOutpostEquipSlot::None;
				return true;
			}
			Sub->CloseTopmostWindow();
			return true;
		}

		// Rotate grabbed/hovered item with R (keyboard) or X / R3 (controller)
		if (Key == EKeys::R || (GridGrab.bActive && (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_RightThumbstick)))
		{
			HandleRotateInput();
			return true;
		}

		// Switch focused window with LB / RB (and carry grabbed item across Bag <-> open Box windows!)
		if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Tab)
		{
			CycleFocusedWindow(Key == EKeys::Gamepad_LeftShoulder ? -1 : 1);
			return true;
		}

		// Controller Y: Inspect focused item
		if (Key == EKeys::Gamepad_FaceButton_Top)
		{
			HandleInspectFocusedItem();
			return true;
		}

		// Controller X (when NOT grabbing): toggle Aim view in Inspect, or Tidy up in Bag
		if (Key == EKeys::Gamepad_FaceButton_Left && !GridGrab.bActive)
		{
			if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Inspect))
			{
				bInspectAimView = !bInspectAimView;
				bInspectRenderDirty = true;
			}
			else if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Bag))
			{
				if (UOutpostInventoryComponent* Inv = Sub->GetInventory())
				{
					HandleRequestResult(Inv, Inv->RequestAutoSort(Inv->GetTransactionSeq()));
				}
			}
			return true;
		}

		// Directional navigation (D-Pad & Arrow keys)
		if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up) { HandleDirectionalNav(EInvNavDir::Up); return true; }
		if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down) { HandleDirectionalNav(EInvNavDir::Down); return true; }
		if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left) { HandleDirectionalNav(EInvNavDir::Left); return true; }
		if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right) { HandleDirectionalNav(EInvNavDir::Right); return true; }

		// Accept / Activate / Grab / Place / Hold-install
		if (bIsAccept)
		{
			if (!KeyEvent.IsRepeat())
			{
				HandleAcceptPressed();
			}
			return true;
		}

		// Consume gameplay keys while any inventory window is open so clicks/keys do not leak.
		return true;
	}

	bool ProcessPreKeyUp(const FKeyEvent& KeyEvent)
	{
		if (OpenWindows.IsEmpty())
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		const FKey VirtualAcceptKey = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
		if (HoldInstall.bHolding && (Key == EKeys::Enter || Key == VirtualAcceptKey || Key == EKeys::Gamepad_FaceButton_Bottom))
		{
			HoldInstall.Cancel();
		}
		return true;
	}

	bool ProcessPreAnalog(const FAnalogInputEvent& AnalogEvent)
	{
		if (OpenWindows.IsEmpty())
		{
			return false;
		}
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		const FKey Key = AnalogEvent.GetKey();
		const float Val = AnalogEvent.GetAnalogValue();
		if (Key == EKeys::Gamepad_LeftX) { PadLeftX = Val; }
		else if (Key == EKeys::Gamepad_LeftY) { PadLeftY = Val; }
		else if (Key == EKeys::Gamepad_RightX) { PadRightX = Val; return true; }
		else if (Key == EKeys::Gamepad_RightY) { PadRightY = Val; return true; }
		else if (Key == EKeys::Gamepad_LeftTriggerAxis) { PadLT = Val; return true; }
		else if (Key == EKeys::Gamepad_RightTriggerAxis) { PadRT = Val; return true; }
		else { return true; }

		if (Sub && (FMath::Abs(PadLeftX) > 0.25f || FMath::Abs(PadLeftY) > 0.25f))
		{
			Sub->SetLastInputWasGamepad(true);
		}
		EInvNavDir Dir = EInvNavDir::None;
		if (PadLeftY > PadDeadzone) Dir = EInvNavDir::Up;
		else if (PadLeftY < -PadDeadzone) Dir = EInvNavDir::Down;
		else if (PadLeftX < -PadDeadzone) Dir = EInvNavDir::Left;
		else if (PadLeftX > PadDeadzone) Dir = EInvNavDir::Right;

		if (Dir != HeldPadDir)
		{
			HeldPadDir = Dir;
			if (Dir != EInvNavDir::None)
			{
				NextPadRepeatTime = FPlatformTime::Seconds() + PadFirstRepeatSec;
				HandleDirectionalNav(Dir);
			}
		}
		return true;
	}

	bool ProcessPreMouseDown(const FPointerEvent&)
	{
		if (OpenWindows.IsEmpty()) { return false; }
		if (UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get()) { Sub->SetLastInputWasGamepad(false); }
		return false;
	}

	bool ProcessPreMouseUp(const FPointerEvent& MouseEvent)
	{
		if (OpenWindows.IsEmpty()) { return false; }
		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			HoldInstall.Cancel();
		}
		return false;
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	virtual FReply OnKeyChar(const FGeometry&, const FCharacterEvent& CharacterEvent) override
	{
		if (!bSearchFocused || OpenWindows.IsEmpty())
		{
			return FReply::Unhandled();
		}
		const TCHAR Ch = CharacterEvent.GetCharacter();
		if (Ch >= 32 && Ch != 127 && SearchQuery.Len() < 40)
		{
			SearchQuery.AppendChar(Ch);
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override
	{
		ResetTransientState();
		SLeafWidget::OnFocusLost(InFocusEvent);
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
	{
		DraggingWindowKey.Empty();
		bDraggingInspectOrbit = false;
		bMouseDraggingItem = false;
		HoldInstall.Cancel();
		SLeafWidget::OnMouseCaptureLost(CaptureLostEvent);
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (OpenWindows.IsEmpty()) { return FReply::Unhandled(); }
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		if (CachedInspectStageRect.Contains(Pos) && IsWindowOpen(EOutpostInvWindowKind::Inspect))
		{
			InspectZoom = FMath::Clamp(InspectZoom + MouseEvent.GetWheelDelta() * 0.14f, 0.65f, 2.6f);
			bInspectRenderDirty = true;
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (OpenWindows.IsEmpty()) { return FReply::Unhandled(); }
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		LastViewportSize = ViewSize;
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		LastPointerPos = Pos;

		// 1. Dragging a floating window title bar
		if (!DraggingWindowKey.IsEmpty())
		{
			for (FOpenWindowRecord& W : OpenWindows)
			{
				if (W.WindowKey == DraggingWindowKey)
				{
					W.Rect.Left = Pos.X - WindowDragOffset.X;
					W.Rect.Top = Pos.Y - WindowDragOffset.Y;
					W.Rect = OutpostInventoryUiRules::ClampWindowToViewport(W.Rect, ViewSize, 8.f);
					W.bHasUserPos = true;
					break;
				}
			}
			return FReply::Handled();
		}

		// 2. Orbiting Inspect 3D / painted preview
		if (bDraggingInspectOrbit)
		{
			const FVector2f Delta = Pos - InspectDragLastPos;
			InspectDragLastPos = Pos;
			bInspectAimView = false;
			InspectYaw = FMath::Fmod(InspectYaw + Delta.X * 0.55f, 360.f);
			InspectPitch = FMath::Clamp(InspectPitch - Delta.Y * 0.45f, -60.f, 60.f);
			bInspectRenderDirty = true;
			return FReply::Handled();
		}

		// 3. Mouse dragging an item across Bag / Box grids -> live green or red-striped validity preview!
		if (bMouseDraggingItem && GridGrab.bActive)
		{
			UpdateMouseDragTarget(Pos);
			return FReply::Handled();
		}

		// 4. Hover detection for comparison tooltip
		HoveredItemId = 0;
		for (int32 i = CachedItemHits.Num() - 1; i >= 0; --i)
		{
			if (CachedItemHits[i].Rect.Contains(Pos))
			{
				HoveredItemId = CachedItemHits[i].ItemInstanceId;
				break;
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || OpenWindows.IsEmpty()) { return FReply::Unhandled(); }
		UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		LastPointerPos = Pos;
		const FKey Btn = MouseEvent.GetEffectingButton();

		// Find topmost window under pointer and bring to front.
		int32 HitWinIdx = INDEX_NONE;
		for (int32 i = OpenWindows.Num() - 1; i >= 0; --i)
		{
			if (OpenWindows[i].Rect.Contains(Pos))
			{
				HitWinIdx = i;
				break;
			}
		}
		if (HitWinIdx == INDEX_NONE)
		{
			bSearchFocused = false;
			return FReply::Handled();
		}
		const FString HitKey = OpenWindows[HitWinIdx].WindowKey;
		if (HitWinIdx != OpenWindows.Num() - 1)
		{
			FOpenWindowRecord Raised = OpenWindows[HitWinIdx];
			OpenWindows.RemoveAt(HitWinIdx);
			OpenWindows.Add(MoveTemp(Raised));
		}
		FocusedWindowKey = HitKey;

		// Right-click inside Inspect stage toggles Aim preview; right-click on bag item opens box or equips/inspects.
		if (Btn == EKeys::RightMouseButton)
		{
			if (CachedInspectStageRect.Contains(Pos) && HitKey == MakeWindowKey(EOutpostInvWindowKind::Inspect))
			{
				bInspectAimView = !bInspectAimView;
				bInspectRenderDirty = true;
				return FReply::Handled();
			}
			for (int32 i = CachedItemHits.Num() - 1; i >= 0; --i)
			{
				if (CachedItemHits[i].Rect.Contains(Pos) && Inv && Db)
				{
					const FOutpostItemInstance* Inst = Inv->FindItemById(CachedItemHits[i].ItemInstanceId);
					const FOutpostItemDef* Def = Inst ? Db->FindItem(Inst->DefId) : nullptr;
					if (Inst && Def)
					{
						if (Def->Category == EOutpostItemCategory::Box)
						{
							Sub->OpenOrFocusBoxWindow(Inst->InstanceId);
						}
						else
						{
							Sub->OpenInspectForItem(Inst->InstanceId);
						}
					}
					return FReply::Handled();
				}
			}
			return FReply::Handled();
		}

		if (Btn != EKeys::LeftMouseButton)
		{
			return FReply::Handled();
		}

		// Check close [X] button & title bar drag on hit window
		for (const FCachedWinChrome& C : CachedWindowChromes)
		{
			if (C.WindowKey != HitKey) { continue; }
			if (C.CloseRect.Contains(Pos))
			{
				CloseWindowByKey(HitKey);
				return FReply::Handled();
			}
			if (C.HeaderRect.Contains(Pos))
			{
				DraggingWindowKey = HitKey;
				WindowDragOffset = Pos - FVector2f(C.HeaderRect.Left, C.HeaderRect.Top);
				bSearchFocused = false;
				return FReply::Handled().CaptureMouse(SharedThis(this));
			}
		}

		// Action buttons (Tidy up, filters, search box, weapon set switch, auto-collect, attach/detach, hold-install, raise soul, soul bonus picks)
		for (int32 i = CachedButtons.Num() - 1; i >= 0; --i)
		{
			const FCachedButton& B = CachedButtons[i];
			if (B.WindowKey == HitKey && B.Rect.Contains(Pos))
			{
				return ExecuteButtonClick(B);
			}
		}
		bSearchFocused = false;

		// Inspect stage orbit drag
		if (HitKey == MakeWindowKey(EOutpostInvWindowKind::Inspect) && CachedInspectStageRect.Contains(Pos))
		{
			bDraggingInspectOrbit = true;
			InspectDragLastPos = Pos;
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}

		// Equipment slot click in Character window -> filters Bag to matching items!
		if (HitKey == MakeWindowKey(EOutpostInvWindowKind::Character))
		{
			for (const FCachedEquipSlotHit& S : CachedEquipSlotHits)
			{
				if (S.Rect.Contains(Pos))
				{
					ActiveEquipSlotFilter = (ActiveEquipSlotFilter == S.Slot) ? EOutpostEquipSlot::None : S.Slot;
					if (ActiveEquipSlotFilter != EOutpostEquipSlot::None && !IsWindowOpen(EOutpostInvWindowKind::Bag))
					{
						OpenOrFocusWindow(EOutpostInvWindowKind::Bag);
					}
					return FReply::Handled();
				}
			}
		}

		// Start mouse dragging an item from Bag or Box grid
		if (Inv && Db)
		{
			for (int32 i = CachedItemHits.Num() - 1; i >= 0; --i)
			{
				const FCachedItemHit& Hit = CachedItemHits[i];
				if (Hit.WindowKey == HitKey && Hit.Rect.Contains(Pos) && Hit.EquipSlot == EOutpostEquipSlot::None)
				{
					if (const FOutpostItemInstance* Inst = Inv->FindItemById(Hit.ItemInstanceId))
					{
						const FOutpostItemDef* Def = Db->FindItem(Inst->DefId);
						if (Def)
						{
							Inv->RequestMarkItemSeen(Inst->InstanceId);
							GridGrab.Begin(*Inst, Def->GridWidth, Def->GridHeight);
							bMouseDraggingItem = true;
							UpdateMouseDragTarget(Pos);
							return FReply::Handled().CaptureMouse(SharedThis(this));
						}
					}
				}
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Sub || !Inv || !Db || OpenWindows.IsEmpty()) { return FReply::Unhandled(); }
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		for (int32 i = CachedItemHits.Num() - 1; i >= 0; --i)
		{
			const FCachedItemHit& Hit = CachedItemHits[i];
			if (!Hit.Rect.Contains(Pos)) { continue; }
			const FOutpostItemInstance* Inst = Inv->FindItemById(Hit.ItemInstanceId);
			const FOutpostItemDef* Def = Inst ? Db->FindItem(Inst->DefId) : nullptr;
			if (!Inst || !Def) { continue; }

			if (Def->Category == EOutpostItemCategory::Box)
			{
				Sub->OpenOrFocusBoxWindow(Inst->InstanceId);
				return FReply::Handled();
			}
			if (Hit.EquipSlot != EOutpostEquipSlot::None)
			{
				HandleRequestResult(Inv, Inv->RequestUnequipItem(Hit.EquipSlot, Inv->GetTransactionSeq()));
				return FReply::Handled();
			}
			const EOutpostEquipSlot TargetSlot = DefaultEquipSlotForCategory(Def->Category, Inv->GetActiveWeaponSet());
			if (TargetSlot != EOutpostEquipSlot::None)
			{
				HandleRequestResult(Inv, Inv->RequestEquipItem(Inst->InstanceId, TargetSlot, Inv->GetTransactionSeq()));
				return FReply::Handled();
			}
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || OpenWindows.IsEmpty() || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Handled();
		}
		const FVector2f ViewSize(MyGeometry.GetLocalSize());
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		HoldInstall.Cancel();

		if (!DraggingWindowKey.IsEmpty())
		{
			for (const FOpenWindowRecord& W : OpenWindows)
			{
				if (W.WindowKey == DraggingWindowKey)
				{
					Sub->SaveWindowPosition(W.WindowKey, W.Rect.Left / FMath::Max(1.f, ViewSize.X), W.Rect.Top / FMath::Max(1.f, ViewSize.Y));
					break;
				}
			}
			DraggingWindowKey.Empty();
			return FReply::Handled().ReleaseMouseCapture();
		}

		if (bDraggingInspectOrbit)
		{
			bDraggingInspectOrbit = false;
			return FReply::Handled().ReleaseMouseCapture();
		}

		if (bMouseDraggingItem && GridGrab.bActive)
		{
			CommitMouseDrop(Pos);
			bMouseDraggingItem = false;
			GridGrab.Cancel();
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
	}

	virtual int32 OnPaint(
		const FPaintArgs&,
		const FGeometry& AllottedGeometry,
		const FSlateRect&,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle&,
		bool) const override
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		if (!Sub || OpenWindows.IsEmpty() || !ConfigPtr || !HudConfigPtr)
		{
			return LayerId;
		}
		if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}
		const FVector2f ViewSize(AllottedGeometry.GetLocalSize());
		if (ViewSize.X < 64.f || ViewSize.Y < 64.f)
		{
			return LayerId;
		}
		LastViewportSize = ViewSize;
		const float Scale = FMath::Clamp(ViewSize.Y / FMath::Max(1.f, ConfigPtr->ReferenceHeight), 0.55f, 2.5f);
		EnsureFontsForScale(Scale);

		CachedWindowChromes.Reset();
		CachedButtons.Reset();
		CachedEquipSlotHits.Reset();
		CachedItemHits.Reset();
		CachedGridPanels.Reset();
		CachedInspectStageRect = {};

		const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		const FSlateResourceHandle WhiteHandle = Renderer->GetResourceHandle(WhiteBrush);

		// Paint windows in Z-order (bottom to top)
		for (int32 wi = 0; wi < OpenWindows.Num(); ++wi)
		{
			const FOpenWindowRecord& Win = OpenWindows[wi];
			const bool bFocused = (Win.WindowKey == FocusedWindowKey);
			switch (Win.Kind)
			{
			case EOutpostInvWindowKind::Character:
				LayerId = PaintCharacterWindow(AllottedGeometry, Transform, OutDrawElements, LayerId, Win, bFocused, Scale, Sub, WhiteHandle, Renderer);
				break;
			case EOutpostInvWindowKind::Bag:
				LayerId = PaintBagOrBoxWindow(AllottedGeometry, Transform, OutDrawElements, LayerId, Win, bFocused, Scale, Sub, WhiteHandle, Renderer);
				break;
			case EOutpostInvWindowKind::Box:
				LayerId = PaintBagOrBoxWindow(AllottedGeometry, Transform, OutDrawElements, LayerId, Win, bFocused, Scale, Sub, WhiteHandle, Renderer);
				break;
			case EOutpostInvWindowKind::Inspect:
				LayerId = PaintInspectWindow(AllottedGeometry, Transform, OutDrawElements, LayerId, Win, bFocused, Scale, Sub, WhiteHandle, Renderer);
				break;
			}
		}

		// Paint floating item ghost while mouse-dragging
		if (bMouseDraggingItem && GridGrab.bActive)
		{
			LayerId = PaintDragGhost(AllottedGeometry, Transform, OutDrawElements, LayerId, Scale, Sub, WhiteHandle, Renderer);
		}
		// Paint comparison tooltip over hovered item (when not dragging)
		else if (HoveredItemId > 0)
		{
			LayerId = PaintComparisonTooltip(AllottedGeometry, Transform, OutDrawElements, LayerId, ViewSize, Scale, Sub, WhiteHandle);
		}

		// Controller prompt bar at bottom center when using gamepad
		const UOutpostInventoryComponent* LiveInv = Sub->GetInventory();
		float BottomStackY = ViewSize.Y - 14.f * Scale;
		if (Sub->IsUsingGamepad())
		{
			const FString Hint = GridGrab.bActive
				? OutpostInventoryUiRules::GetLocalizedText(TEXT("HintPadGrab"), TEXT("[D-Pad/Stick] Move  [X/R3] Rotate  [A] Place  [B] Cancel")).ToString()
				: (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Inspect)
					? OutpostInventoryUiRules::GetLocalizedText(TEXT("HintPadInspect"), TEXT("[R-Stick] Rotate  [LT/RT] Zoom  [X] Aim  [A] Hold/Use  [B] Close")).ToString()
					: OutpostInventoryUiRules::GetLocalizedText(TEXT("HintPadNav"), TEXT("[LB/RB] Window  [A] Select/Move  [Y] Inspect  [B] Back")).ToString());
			const float BarW = FMath::Min(820.f * Scale, ViewSize.X - 40.f);
			const float BarH = 34.f * Scale;
			const float BarX = (ViewSize.X - BarW) * 0.5f;
			const float BarY = BottomStackY - BarH;
			BottomStackY = BarY - 8.f * Scale;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(Transform, BarX, BarY, BarW, BarH, FLinearColor(0.04f, 0.036f, 0.032f, 0.90f));
			AppendRectOutline(Transform, BarX, BarY, BarW, BarH, 1.5f * Scale, FLinearColor(1.f, 0.776f, 0.361f, 0.75f));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId++, Hint, FontSmall,
				FVector2f(BarX + BarW * 0.5f, BarY + BarH * 0.5f), 0.5f, 0.5f, FLinearColor(1.f, 0.953f, 0.831f, 1.f));
		}

		// Compact non-blocking rejection notice (e.g. last pistol, empty set, modded item cannot be shredded)
		if (!OpNoticeText.IsEmpty())
		{
			const float PillW = FMath::Min(560.f * Scale, ViewSize.X - 40.f);
			const float PillH = 30.f * Scale;
			const float PillX = (ViewSize.X - PillW) * 0.5f;
			const float PillY = BottomStackY - PillH;
			BottomStackY = PillY - 6.f * Scale;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(Transform, PillX, PillY, PillW, PillH, FLinearColor(0.16f, 0.055f, 0.045f, 0.92f));
			AppendRectOutline(Transform, PillX, PillY, PillW, PillH, 1.4f * Scale, FOutpostInvColorsConfig::ToLinear(ConfigPtr->Colors.Worse, FLinearColor(1.f, 0.45f, 0.36f, 1.f)));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId++, OpNoticeText, FontSmall,
				FVector2f(PillX + PillW * 0.5f, PillY + PillH * 0.5f), 0.5f, 0.5f, FLinearColor(1.f, 0.93f, 0.84f, 1.f));
		}

		// Small unobtrusive save warning from UOutpostInventoryComponent::GetLastSaveWarning()
		if (LiveInv && (LiveInv->WasLastSaveFailed() || !LiveInv->GetLastSaveWarning().IsEmpty()))
		{
			const FString WarnStr = !LiveInv->GetLastSaveWarning().IsEmpty()
				? LiveInv->GetLastSaveWarning().ToString()
				: OutpostInventoryUiRules::GetLocalizedText(TEXT("ErrSaveFailed"), TEXT("Could not save to disk.")).ToString();
			const float WarnW = FMath::Min(520.f * Scale, ViewSize.X - 40.f);
			const float WarnH = 26.f * Scale;
			const float WarnX = (ViewSize.X - WarnW) * 0.5f;
			const float WarnY = 10.f * Scale;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(Transform, WarnX, WarnY, WarnW, WarnH, FLinearColor(0.14f, 0.09f, 0.03f, 0.88f));
			AppendRectOutline(Transform, WarnX, WarnY, WarnW, WarnH, 1.2f * Scale, FOutpostInvColorsConfig::ToLinear(ConfigPtr->Colors.Gold, FLinearColor(1.f, 0.78f, 0.36f, 1.f)));
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(AllottedGeometry, OutDrawElements, LayerId++, WarnStr, FontSmall,
				FVector2f(WarnX + WarnW * 0.5f, WarnY + WarnH * 0.5f), 0.5f, 0.5f, FLinearColor(1.f, 0.88f, 0.62f, 1.f));
		}

		return LayerId;
	}

private:
	struct FCachedWinChrome
	{
		FString WindowKey;
		FOutpostInvRect HeaderRect;
		FOutpostInvRect CloseRect;
	};

	struct FCachedButton
	{
		FString WindowKey;
		FName Action;
		int64 ParamA = 0;
		int64 ParamB = 0;
		FOutpostInvRect Rect;
	};

	struct FCachedEquipSlotHit
	{
		EOutpostEquipSlot Slot = EOutpostEquipSlot::None;
		FOutpostInvRect Rect;
	};

	struct FCachedItemHit
	{
		FString WindowKey;
		int64 ItemInstanceId = 0;
		EOutpostEquipSlot EquipSlot = EOutpostEquipSlot::None;
		FOutpostInvRect Rect;
	};

	struct FCachedGridPanel
	{
		FString WindowKey;
		FName ContainerId;
		int32 Columns = 10;
		int32 VisibleRows = 8;
		float CellSize = 44.f;
		FOutpostInvRect GridRect;
	};

	void InitializeWindowRect(FOpenWindowRecord& Rec) const
	{
		if (!ConfigPtr || !HudConfigPtr) { return; }
		const FVector2f View = (LastViewportSize.X > 64.f && LastViewportSize.Y > 64.f) ? LastViewportSize : FVector2f(1920.f, 1080.f);
		FOutpostInvRect CharR, BagR, InspR;
		OutpostInventoryUiRules::ComputeDefaultWindowRects(View, *ConfigPtr, *HudConfigPtr, CharR, BagR, InspR);
		const float Scale = FMath::Clamp(View.Y / FMath::Max(1.f, ConfigPtr->ReferenceHeight), 0.55f, 2.5f);

		if (Rec.Kind == EOutpostInvWindowKind::Character) { Rec.Rect = CharR; }
		else if (Rec.Kind == EOutpostInvWindowKind::Bag) { Rec.Rect = BagR; }
		else if (Rec.Kind == EOutpostInvWindowKind::Inspect) { Rec.Rect = InspR; }
		else
		{
			const float BoxW = ConfigPtr->DefaultBoxWidth * Scale;
			const float BoxH = ConfigPtr->DefaultBoxHeight * Scale;
			const int32 Cascade = OpenWindows.Num() % 4;
			Rec.Rect = { FMath::Max(20.f, BagR.Left - BoxW - 18.f * Scale) - Cascade * 26.f * Scale,
				BagR.Top + 40.f * Scale + Cascade * 32.f * Scale, BoxW, BoxH };
		}

		if (const UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get())
		{
			float NormX = 0.f, NormY = 0.f;
			if (Sub->FindSavedWindowPosition(Rec.WindowKey, NormX, NormY))
			{
				Rec.Rect.Left = NormX * View.X;
				Rec.Rect.Top = NormY * View.Y;
				Rec.bHasUserPos = true;
			}
		}
		Rec.Rect = OutpostInventoryUiRules::ClampWindowToViewport(Rec.Rect, View, 8.f);
	}

	void HandleRequestResult(UOutpostInventoryComponent* Inv, EOutpostInventoryOpResult Result, const FOutpostPendingUiMove* PendingMove = nullptr)
	{
		if (Result == EOutpostInventoryOpResult::PendingServerApproval)
		{
			if (PendingMove && Inv)
			{
				FOutpostPendingUiMove Entry = *PendingMove;
				Entry.ClientRequestId = Inv->GetLastClientRequestId();
				// Replace any earlier in-flight preview for the same item
				PendingMoves.RemoveAll([Id = Entry.ItemInstanceId](const FOutpostPendingUiMove& M) { return M.ItemInstanceId == Id; });
				PendingMoves.Add(Entry);
			}
			return;
		}
		if (Result != EOutpostInventoryOpResult::Success)
		{
			const FText Reason = OutpostInventoryUiRules::FormatOpRejectionNotice(Result);
			if (!Reason.IsEmpty())
			{
				ShowBriefNotice(Reason.ToString(), 3.6f);
			}
		}
	}

	void CommitPermanentInstall(int64 TargetItemId, int64 PartItemId)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Inv || !Db) { return; }
		const FOutpostItemInstance* Target = Inv->FindItemById(TargetItemId);
		const FOutpostItemDef* TargetDef = Target ? Db->FindItem(Target->DefId) : nullptr;
		if (!Target || !TargetDef) { return; }
		const uint32 Seq = Inv->GetTransactionSeq();
		if (IsWeaponCategory(TargetDef->Category))
		{
			HandleRequestResult(Inv, Inv->RequestAttachWeaponPart(TargetItemId, PartItemId, Seq));
		}
		else if (IsArmorCategory(TargetDef->Category))
		{
			HandleRequestResult(Inv, Inv->RequestInstallArmorMod(TargetItemId, PartItemId, Seq));
		}
		bInspectRenderDirty = true;
	}

	FReply ExecuteButtonClick(const FCachedButton& B)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		if (!Sub || !Inv) { return FReply::Handled(); }

		if (B.Action == TEXT("FilterTab"))
		{
			ActiveBagTab = static_cast<EOutpostBagFilterTab>(B.ParamA);
			return FReply::Handled();
		}
		if (B.Action == TEXT("SearchBox"))
		{
			bSearchFocused = true;
			return FReply::Handled();
		}
		if (B.Action == TEXT("ClearSearch"))
		{
			SearchQuery.Empty();
			bSearchFocused = false;
			return FReply::Handled();
		}
		if (B.Action == TEXT("ClearSlotFilter"))
		{
			ActiveEquipSlotFilter = EOutpostEquipSlot::None;
			return FReply::Handled();
		}
		if (B.Action == TEXT("TidyUp"))
		{
			HandleRequestResult(Inv, Inv->RequestAutoSort(Inv->GetTransactionSeq()));
			return FReply::Handled();
		}
		if (B.Action == TEXT("SwitchSet"))
		{
			HandleRequestResult(Inv, Inv->RequestSwitchWeaponSet(static_cast<int32>(B.ParamA)));
			return FReply::Handled();
		}
		if (B.Action == TEXT("ToggleAutoCollect"))
		{
			const FOutpostItemInstance* Box = Inv->FindItemById(B.ParamA);
			const bool bNextAuto = Box ? !Box->bAutoCollect : true;
			HandleRequestResult(Inv, Inv->RequestToggleBoxAutoCollect(B.ParamA, bNextAuto, Inv->GetTransactionSeq()));
			return FReply::Handled();
		}
		if (B.Action == TEXT("ToggleAim"))
		{
			bInspectAimView = !bInspectAimView;
			bInspectRenderDirty = true;
			return FReply::Handled();
		}
		if (B.Action == TEXT("SelectAttachSlot"))
		{
			SelectedAttachSlot = static_cast<EOutpostWeaponAttachSlot>(B.ParamA);
			return FReply::Handled();
		}
		if (B.Action == TEXT("DetachPart"))
		{
			HandleRequestResult(Inv, Inv->RequestDetachWeaponPart(B.ParamA, static_cast<EOutpostWeaponAttachSlot>(B.ParamB), Inv->GetTransactionSeq()));
			bInspectRenderDirty = true;
			return FReply::Handled();
		}
		if (B.Action == TEXT("AttachRemovable"))
		{
			HandleRequestResult(Inv, Inv->RequestAttachWeaponPart(B.ParamA, B.ParamB, Inv->GetTransactionSeq()));
			bInspectRenderDirty = true;
			return FReply::Handled();
		}
		if (B.Action == TEXT("HoldInstall"))
		{
			const float HoldSec = ConfigPtr ? ConfigPtr->PermanentInstallHoldSeconds : 1.1f;
			HoldInstall.Begin(B.ParamA, B.ParamB, HoldSec);
			return FReply::Handled();
		}
		if (B.Action == TEXT("RaiseSoul"))
		{
			HandleRequestResult(Inv, Inv->RequestRaiseSoul(B.ParamA, Inv->GetTransactionSeq()));
			return FReply::Handled();
		}
		if (B.Action == TEXT("PickSoulBonus"))
		{
			HandleRequestResult(Inv, Inv->RequestChooseSoulBonus(B.ParamA, static_cast<int32>(B.ParamB), Inv->GetTransactionSeq()));
			return FReply::Handled();
		}
		if (B.Action == TEXT("ShredItem"))
		{
			HandleRequestResult(Inv, Inv->RequestShredItem(B.ParamA, Inv->GetTransactionSeq()));
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	void UpdateMouseDragTarget(const FVector2f& PointerPos)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Inv || !Db || !GridGrab.bActive) { return; }

		for (int32 i = CachedGridPanels.Num() - 1; i >= 0; --i)
		{
			const FCachedGridPanel& P = CachedGridPanels[i];
			if (P.GridRect.Contains(PointerPos))
			{
				const int32 GX = FMath::FloorToInt((PointerPos.X - P.GridRect.Left) / FMath::Max(1.f, P.CellSize));
				const int32 GY = FMath::FloorToInt((PointerPos.Y - P.GridRect.Top) / FMath::Max(1.f, P.CellSize));
				GridGrab.TargetContainerId = P.ContainerId;
				GridGrab.TargetX = FMath::Clamp(GX, 0, FMath::Max(0, P.Columns - GridGrab.EffectiveWidth()));
				GridGrab.TargetY = FMath::Clamp(GY, 0, FMath::Max(0, Db->GridConfig().MaxRows - GridGrab.EffectiveHeight()));
				GridGrab.bCanPlace = OutpostInventoryUiRules::EvaluatePlacementValidity(
					*Inv, *Db, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated);
				return;
			}
		}
		GridGrab.bCanPlace = false;
	}

	void CommitMouseDrop(const FVector2f& PointerPos)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Inv || !Db || !GridGrab.bActive) { return; }

		// 1. Drop onto an equipment slot in Character window
		if (IsWindowOpen(EOutpostInvWindowKind::Character))
		{
			for (const FCachedEquipSlotHit& S : CachedEquipSlotHits)
			{
				if (S.Rect.Contains(PointerPos))
				{
					HandleRequestResult(Inv, Inv->RequestEquipItem(GridGrab.ItemInstanceId, S.Slot, Inv->GetTransactionSeq()));
					return;
				}
			}
		}

		// 2. Drop onto a box item tile inside Bag (e.g. Shredder bucket `eimer` or Weapon Case `koffer`)
		for (int32 i = CachedItemHits.Num() - 1; i >= 0; --i)
		{
			const FCachedItemHit& H = CachedItemHits[i];
			if (H.ItemInstanceId == GridGrab.ItemInstanceId || !H.Rect.Contains(PointerPos)) { continue; }
			const FOutpostItemInstance* TargetBox = Inv->FindItemById(H.ItemInstanceId);
			const FOutpostItemDef* BoxDef = TargetBox ? Db->FindItem(TargetBox->DefId) : nullptr;
			if (TargetBox && BoxDef && BoxDef->Category == EOutpostItemCategory::Box)
			{
				if (TargetBox->DefId == TEXT("eimer"))
				{
					HandleRequestResult(Inv, Inv->RequestShredItem(GridGrab.ItemInstanceId, Inv->GetTransactionSeq()));
				}
				else
				{
					HandleRequestResult(Inv, Inv->RequestMoveItem(GridGrab.ItemInstanceId, OutpostGridRules::MakeBoxContainerId(TargetBox->InstanceId), -1, -1, false, Inv->GetTransactionSeq()));
				}
				return;
			}
		}

		// 3. Drop onto Bag or open Box grid -> server-authoritative RequestMoveItem (shows faded pending preview until OnInventoryOpCompleted!)
		UpdateMouseDragTarget(PointerPos);
		if (GridGrab.bCanPlace)
		{
			FOutpostPendingUiMove Pending{ 0, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated };
			const EOutpostInventoryOpResult Res = Inv->RequestMoveItem(
				GridGrab.ItemInstanceId,
				GridGrab.TargetContainerId,
				GridGrab.TargetX,
				GridGrab.TargetY,
				GridGrab.bTargetRotated,
				Inv->GetTransactionSeq());
			HandleRequestResult(Inv, Res, &Pending);
		}
	}

	void CycleFocusedWindow(int32 Delta)
	{
		if (OpenWindows.Num() <= 1) { return; }
		int32 Cur = OpenWindows.IndexOfByPredicate([this](const FOpenWindowRecord& W) { return W.WindowKey == FocusedWindowKey; });
		if (Cur == INDEX_NONE) { Cur = 0; }
		const int32 Next = (Cur + Delta + OpenWindows.Num()) % OpenWindows.Num();
		FOpenWindowRecord Target = OpenWindows[Next];
		OpenWindows.RemoveAt(Next);
		OpenWindows.Add(MoveTemp(Target));
		FocusedWindowKey = OpenWindows.Last().WindowKey;

		// If currently grabbing an item with the controller and switching between Bag and a Box window, move the preview target there!
		if (GridGrab.bActive && (OpenWindows.Last().Kind == EOutpostInvWindowKind::Bag || OpenWindows.Last().Kind == EOutpostInvWindowKind::Box))
		{
			UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
			UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
			const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
			const FName Dest = (OpenWindows.Last().Kind == EOutpostInvWindowKind::Box)
				? OutpostGridRules::MakeBoxContainerId(OpenWindows.Last().BoxInstanceId)
				: BagContainerId;
			GridGrab.TargetContainerId = Dest;
			GridGrab.TargetX = 0;
			GridGrab.TargetY = 0;
			if (Inv && Db)
			{
				GridGrab.bCanPlace = OutpostInventoryUiRules::EvaluatePlacementValidity(
					*Inv, *Db, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated);
			}
		}
	}

	void HandleRotateInput()
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Inv || !Db) { return; }

		if (GridGrab.bActive)
		{
			const int32 Cols = (GridGrab.TargetContainerId == BagContainerId) ? Db->GridConfig().BagColumns : Db->GridConfig().BoxColumns;
			GridGrab.ToggleRotate(Cols, Db->GridConfig().MaxRows);
			GridGrab.bCanPlace = OutpostInventoryUiRules::EvaluatePlacementValidity(
				*Inv, *Db, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated);
			return;
		}
		// Quick-rotate hovered item in place when not actively dragging
		if (HoveredItemId > 0)
		{
			if (const FOutpostItemInstance* Inst = Inv->FindItemById(HoveredItemId))
			{
				if (!Inst->ContainerId.IsNone())
				{
					FOutpostPendingUiMove Pending{ 0, Inst->InstanceId, Inst->ContainerId, Inst->GridX, Inst->GridY, !Inst->bRotated };
					HandleRequestResult(Inv,
						Inv->RequestMoveItem(Inst->InstanceId, Inst->ContainerId, Inst->GridX, Inst->GridY, !Inst->bRotated, Inv->GetTransactionSeq()),
						&Pending);
				}
			}
		}
	}

	void HandleDirectionalNav(EInvNavDir Dir)
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Inv || !Db || OpenWindows.IsEmpty()) { return; }

		const int32 DX = (Dir == EInvNavDir::Left) ? -1 : (Dir == EInvNavDir::Right ? 1 : 0);
		const int32 DY = (Dir == EInvNavDir::Up) ? -1 : (Dir == EInvNavDir::Down ? 1 : 0);

		// 1. Controller grid grab mode: move grabbed item cell-by-cell with live green / red-striped validity check!
		if (GridGrab.bActive)
		{
			const int32 Cols = (GridGrab.TargetContainerId == BagContainerId) ? Db->GridConfig().BagColumns : Db->GridConfig().BoxColumns;
			GridGrab.MoveBy(DX, DY, Cols, Db->GridConfig().MaxRows);
			GridGrab.bCanPlace = OutpostInventoryUiRules::EvaluatePlacementValidity(
				*Inv, *Db, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated);
			return;
		}

		// 2. Character window slot cursor
		if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Character))
		{
			constexpr int32 SlotCount = 13;
			CharFocusSlotIndex = (CharFocusSlotIndex + (DY != 0 ? DY : DX) + SlotCount) % SlotCount;
			return;
		}

		// 3. Inspect window focus (slots / parts / soul choices)
		if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Inspect))
		{
			if (DX != 0)
			{
				static const EOutpostWeaponAttachSlot SlotOrder[4] = {
					EOutpostWeaponAttachSlot::Sight,
					EOutpostWeaponAttachSlot::Magazine,
					EOutpostWeaponAttachSlot::Charm,
					EOutpostWeaponAttachSlot::Seal,
				};
				int32 CurIdx = 0;
				for (int32 i = 0; i < 4; ++i) { if (SlotOrder[i] == SelectedAttachSlot) { CurIdx = i; break; } }
				SelectedAttachSlot = SlotOrder[(CurIdx + DX + 4) % 4];
				InspectFocusIndex = 0;
			}
			else if (DY != 0)
			{
				InspectFocusIndex = FMath::Max(0, InspectFocusIndex + DY);
			}
			return;
		}

		// 4. Bag / Box grid cell cursor
		const FOpenWindowRecord* CurWin = OpenWindows.FindByPredicate([this](const FOpenWindowRecord& W) { return W.WindowKey == FocusedWindowKey; });
		if (CurWin && (CurWin->Kind == EOutpostInvWindowKind::Bag || CurWin->Kind == EOutpostInvWindowKind::Box))
		{
			const int32 Cols = (CurWin->Kind == EOutpostInvWindowKind::Bag) ? Db->GridConfig().BagColumns : Db->GridConfig().BoxColumns;
			GridCursorX = FMath::Clamp(GridCursorX + DX, 0, Cols - 1);
			GridCursorY = FMath::Clamp(GridCursorY + DY, 0, FMath::Max(0, Db->GridConfig().MaxRows - 1));
		}
	}

	const FOutpostItemInstance* FindItemAtGridCell(const UOutpostInventoryComponent& Inv, const UOutpostItemDatabase& Db, FName ContainerId, int32 CX, int32 CY) const
	{
		for (const FOutpostItemInstance& Item : Inv.GetBagItems())
		{
			if (Item.ContainerId != ContainerId) { continue; }
			const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
			const int32 W = Def ? (Item.bRotated ? Def->GridHeight : Def->GridWidth) : 1;
			const int32 H = Def ? (Item.bRotated ? Def->GridWidth : Def->GridHeight) : 1;
			if (CX >= Item.GridX && CX < Item.GridX + W && CY >= Item.GridY && CY < Item.GridY + H)
			{
				return &Item;
			}
		}
		return nullptr;
	}

	void HandleAcceptPressed()
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Sub || !Inv || !Db || OpenWindows.IsEmpty()) { return; }

		// 1. Place currently grabbed grid item via server RequestMoveItem
		if (GridGrab.bActive)
		{
			if (GridGrab.bCanPlace)
			{
				FOutpostPendingUiMove Pending{ 0, GridGrab.ItemInstanceId, GridGrab.TargetContainerId, GridGrab.TargetX, GridGrab.TargetY, GridGrab.bTargetRotated };
				const EOutpostInventoryOpResult Res = Inv->RequestMoveItem(
					GridGrab.ItemInstanceId,
					GridGrab.TargetContainerId,
					GridGrab.TargetX,
					GridGrab.TargetY,
					GridGrab.bTargetRotated,
					Inv->GetTransactionSeq());
				HandleRequestResult(Inv, Res, &Pending);
			}
			GridGrab.Cancel();
			return;
		}

		// 2. Character window -> filter Bag to focused equipment slot
		if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Character))
		{
			static const EOutpostEquipSlot Order[13] = {
				EOutpostEquipSlot::Helmet, EOutpostEquipSlot::Chest, EOutpostEquipSlot::Gloves, EOutpostEquipSlot::Legs, EOutpostEquipSlot::Boots,
				EOutpostEquipSlot::DogTags, EOutpostEquipSlot::Insignia, EOutpostEquipSlot::Goggles, EOutpostEquipSlot::Device,
				EOutpostEquipSlot::WeaponSet1Main, EOutpostEquipSlot::WeaponSet1Sidearm, EOutpostEquipSlot::WeaponSet2Main, EOutpostEquipSlot::WeaponSet2Sidearm
			};
			const EOutpostEquipSlot Slot = Order[FMath::Clamp(CharFocusSlotIndex, 0, 12)];
			ActiveEquipSlotFilter = (ActiveEquipSlotFilter == Slot) ? EOutpostEquipSlot::None : Slot;
			if (ActiveEquipSlotFilter != EOutpostEquipSlot::None && !IsWindowOpen(EOutpostInvWindowKind::Bag))
			{
				OpenOrFocusWindow(EOutpostInvWindowKind::Bag);
			}
			return;
		}

		// 3. Inspect window -> trigger focused button (RaiseSoul, PickSoulBonus, AttachRemovable, or HoldInstall!)
		if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Inspect))
		{
			TArray<FCachedButton> InspButtons;
			for (const FCachedButton& B : CachedButtons)
			{
				if (B.WindowKey == FocusedWindowKey && B.Action != TEXT("ToggleAim") && B.Action != TEXT("SelectAttachSlot"))
				{
					InspButtons.Add(B);
				}
			}
			if (!InspButtons.IsEmpty())
			{
				const int32 Idx = FMath::Clamp(InspectFocusIndex, 0, InspButtons.Num() - 1);
				ExecuteButtonClick(InspButtons[Idx]);
			}
			return;
		}

		// 4. Bag or Box window -> grab item under controller cursor (or open Box if double-tapped / box focused)
		const FOpenWindowRecord* CurWin = OpenWindows.FindByPredicate([this](const FOpenWindowRecord& W) { return W.WindowKey == FocusedWindowKey; });
		if (CurWin && (CurWin->Kind == EOutpostInvWindowKind::Bag || CurWin->Kind == EOutpostInvWindowKind::Box))
		{
			const FName ContainerId = (CurWin->Kind == EOutpostInvWindowKind::Box)
				? OutpostGridRules::MakeBoxContainerId(CurWin->BoxInstanceId)
				: BagContainerId;
			if (const FOutpostItemInstance* Inst = FindItemAtGridCell(*Inv, *Db, ContainerId, GridCursorX, GridCursorY))
			{
				if (const FOutpostItemDef* Def = Db->FindItem(Inst->DefId))
				{
					Inv->RequestMarkItemSeen(Inst->InstanceId);
					GridGrab.Begin(*Inst, Def->GridWidth, Def->GridHeight);
					GridGrab.bCanPlace = true;
				}
			}
		}
	}

	void HandleInspectFocusedItem()
	{
		UOutpostInventoryUiSubsystem* Sub = OwnerPtr.Get();
		UOutpostInventoryComponent* Inv = Sub ? Sub->GetInventory() : nullptr;
		const UOutpostItemDatabase* Db = Sub ? Sub->GetDatabase() : nullptr;
		if (!Sub || !Inv || !Db) { return; }

		if (FocusedWindowKey == MakeWindowKey(EOutpostInvWindowKind::Character))
		{
			static const EOutpostEquipSlot Order[13] = {
				EOutpostEquipSlot::Helmet, EOutpostEquipSlot::Chest, EOutpostEquipSlot::Gloves, EOutpostEquipSlot::Legs, EOutpostEquipSlot::Boots,
				EOutpostEquipSlot::DogTags, EOutpostEquipSlot::Insignia, EOutpostEquipSlot::Goggles, EOutpostEquipSlot::Device,
				EOutpostEquipSlot::WeaponSet1Main, EOutpostEquipSlot::WeaponSet1Sidearm, EOutpostEquipSlot::WeaponSet2Main, EOutpostEquipSlot::WeaponSet2Sidearm
			};
			if (const FOutpostItemInstance* Eq = Inv->GetEquippedItem(Order[FMath::Clamp(CharFocusSlotIndex, 0, 12)]))
			{
				Sub->OpenInspectForItem(Eq->InstanceId);
			}
			return;
		}
		const FOpenWindowRecord* CurWin = OpenWindows.FindByPredicate([this](const FOpenWindowRecord& W) { return W.WindowKey == FocusedWindowKey; });
		if (CurWin && (CurWin->Kind == EOutpostInvWindowKind::Bag || CurWin->Kind == EOutpostInvWindowKind::Box))
		{
			const FName ContainerId = (CurWin->Kind == EOutpostInvWindowKind::Box)
				? OutpostGridRules::MakeBoxContainerId(CurWin->BoxInstanceId)
				: BagContainerId;
			if (const FOutpostItemInstance* Inst = FindItemAtGridCell(*Inv, *Db, ContainerId, GridCursorX, GridCursorY))
			{
				const FOutpostItemDef* Def = Db->FindItem(Inst->DefId);
				if (Def && Def->Category == EOutpostItemCategory::Box)
				{
					Sub->OpenOrFocusBoxWindow(Inst->InstanceId);
				}
				else
				{
					Sub->OpenInspectForItem(Inst->InstanceId);
				}
			}
		}
	}

	// ---- Drawing helpers ----

	void LoadFonts()
	{
		if (!ConfigPtr) { return; }
		const FString DisplayPath = FPaths::ProjectContentDir() / ConfigPtr->DisplayFontFile;
		if (IFileManager::Get().FileExists(*DisplayPath))
		{
			DisplayFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("Rokkitt")), DisplayPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		const FString BodyPath = FPaths::ProjectContentDir() / ConfigPtr->BodyFontFile;
		if (IFileManager::Get().FileExists(*BodyPath))
		{
			BodyFont = MakeShared<FStandaloneCompositeFont>(FName(TEXT("LibreFranklin")), BodyPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
	}

	FSlateFontInfo MakeFont(const TSharedPtr<FStandaloneCompositeFont>& FontAsset, const FName& FaceName, float Px, float Scale) const
	{
		// Keep 1280x720 legible (>= 10.5 pt minimum)
		const float Pt = FMath::Max(10.5f, Px * Scale * 0.75f);
		const FFontOutlineSettings Out(FMath::Max(1, FMath::RoundToInt(1.2f * Scale)), FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));
		return FontAsset.IsValid() ? FSlateFontInfo(FontAsset, Pt, FaceName, Out) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Pt, Out);
	}

	void EnsureFontsForScale(float Scale) const
	{
		const float Q = FMath::RoundToFloat(Scale * 40.f) / 40.f;
		if (FMath::IsNearlyEqual(CachedFontScale, Q)) { return; }
		CachedFontScale = Q;
		FontTitle = MakeFont(DisplayFont, TEXT("Rokkitt"), 28.f, Q);
		FontSub = MakeFont(DisplayFont, TEXT("Rokkitt"), 22.f, Q);
		FontBody = MakeFont(BodyFont, TEXT("LibreFranklin"), 18.f, Q);
		FontSmall = MakeFont(BodyFont, TEXT("LibreFranklin"), 15.f, Q);
	}

	static FColor ToVertColor(const FLinearColor& C, float AlphaMult = 1.f)
	{
		FLinearColor Out = C;
		Out.A = FMath::Clamp(C.A * AlphaMult, 0.f, 1.f);
		return Out.ToFColor(true);
	}

	void FlushCustomVerts(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FSlateResourceHandle& Handle) const
	{
		if (!ScratchVerts.IsEmpty() && !ScratchIndices.IsEmpty())
		{
			FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, ScratchVerts, ScratchIndices, nullptr, 0, 0, ESlateDrawEffect::None);
		}
	}

	void AppendRectVerts(const FSlateRenderTransform& T, float X, float Y, float W, float H, const FLinearColor& Col, float AlphaMult = 1.f) const
	{
		if (W <= 0.1f || H <= 0.1f || Col.A * AlphaMult <= 0.001f) { return; }
		const FColor C = ToVertColor(Col, AlphaMult);
		const SlateIndex B = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f::ZeroVector, C));
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 1); ScratchIndices.Add(B + 2);
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 2); ScratchIndices.Add(B + 3);
	}

	void AppendRectOutline(const FSlateRenderTransform& T, float X, float Y, float W, float H, float Thick, const FLinearColor& Col, float AlphaMult = 1.f) const
	{
		AppendRectVerts(T, X, Y, W, Thick, Col, AlphaMult);
		AppendRectVerts(T, X, Y + H - Thick, W, Thick, Col, AlphaMult);
		AppendRectVerts(T, X, Y + Thick, Thick, FMath::Max(0.f, H - Thick * 2.f), Col, AlphaMult);
		AppendRectVerts(T, X + W - Thick, Y + Thick, Thick, FMath::Max(0.f, H - Thick * 2.f), Col, AlphaMult);
	}

	void AppendLineVerts(const FSlateRenderTransform& T, const FVector2f& A, const FVector2f& B, float Thick, const FLinearColor& Col, float AlphaMult = 1.f) const
	{
		const FVector2f Diff = B - A;
		const float Len = Diff.Size();
		if (Len <= 0.1f) { return; }
		const FVector2f N(-Diff.Y / Len * Thick * 0.5f, Diff.X / Len * Thick * 0.5f);
		const FColor C = ToVertColor(Col, AlphaMult);
		const SlateIndex Base = static_cast<SlateIndex>(ScratchVerts.Num());
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, A - N, FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, B - N, FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, B + N, FVector2f::ZeroVector, C));
		ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, A + N, FVector2f::ZeroVector, C));
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 1); ScratchIndices.Add(Base + 2);
		ScratchIndices.Add(Base + 0); ScratchIndices.Add(Base + 2); ScratchIndices.Add(Base + 3);
	}

	/** Draws crisp diagonal red stripes inside a grid footprint when placement is blocked. */
	void AppendDiagonalStripes(const FSlateRenderTransform& T, const FOutpostInvRect& R, float Step, float Thick, const FLinearColor& Col) const
	{
		const float MaxSpan = R.Width + R.Height;
		for (float Off = Step * 0.5f; Off < MaxSpan; Off += Step)
		{
			const float X0 = R.Left + FMath::Clamp(Off, 0.f, R.Width);
			const float Y0 = R.Top + FMath::Max(0.f, Off - R.Width);
			const float X1 = R.Left + FMath::Max(0.f, Off - R.Height);
			const float Y1 = R.Top + FMath::Clamp(Off, 0.f, R.Height);
			AppendLineVerts(T, FVector2f(X0, Y0), FVector2f(X1, Y1), Thick, Col);
		}
	}

	void AppendTexturedRect(const FSlateRenderTransform& T, float X, float Y, float W, float H, bool bRotated90 = false, const FColor& Tint = FColor::White) const
	{
		const SlateIndex B = static_cast<SlateIndex>(ScratchVerts.Num());
		if (!bRotated90)
		{
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f(0.f, 0.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f(1.f, 0.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f(1.f, 1.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f(0.f, 1.f), Tint));
		}
		else
		{
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f(0.f, 1.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f(0.f, 0.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f(1.f, 0.f), Tint));
			ScratchVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f(1.f, 1.f), Tint));
		}
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 1); ScratchIndices.Add(B + 2);
		ScratchIndices.Add(B + 0); ScratchIndices.Add(B + 2); ScratchIndices.Add(B + 3);
	}

	/** Clean procedural vector placeholder outline for locked prototype attachment categories (sights, magazines, charms, seals, armor mods). */
	void AppendProceduralPlaceholderOutline(const FSlateRenderTransform& T, const FOutpostInvRect& R, const FOutpostItemDef& Def, const FLinearColor& Stroke, float Scale) const
	{
		const float CX = R.Left + R.Width * 0.5f;
		const float CY = R.Top + R.Height * 0.5f;
		const float S = FMath::Min(R.Width, R.Height) * 0.34f;
		const float Th = FMath::Max(1.6f, 2.f * Scale);

		if (Def.Category == EOutpostItemCategory::WeaponAttachment && Def.AttachSlot == EOutpostWeaponAttachSlot::Sight)
		{
			// Scope tube + crosshair outline
			AppendRectOutline(T, CX - S * 1.1f, CY - S * 0.45f, S * 2.2f, S * 0.9f, Th, Stroke);
			AppendLineVerts(T, FVector2f(CX - S * 0.5f, CY), FVector2f(CX + S * 0.5f, CY), Th * 0.8f, Stroke);
			AppendLineVerts(T, FVector2f(CX, CY - S * 0.45f), FVector2f(CX, CY + S * 0.45f), Th * 0.8f, Stroke);
		}
		else if (Def.Category == EOutpostItemCategory::WeaponAttachment && Def.AttachSlot == EOutpostWeaponAttachSlot::Magazine)
		{
			// Curved box magazine silhouette
			AppendLineVerts(T, FVector2f(CX - S * 0.45f, CY - S * 0.9f), FVector2f(CX + S * 0.45f, CY - S * 0.9f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX + S * 0.45f, CY - S * 0.9f), FVector2f(CX + S * 0.65f, CY + S * 0.85f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX + S * 0.65f, CY + S * 0.85f), FVector2f(CX - S * 0.25f, CY + S * 0.95f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX - S * 0.25f, CY + S * 0.95f), FVector2f(CX - S * 0.45f, CY - S * 0.9f), Th, Stroke);
		}
		else if (Def.Category == EOutpostItemCategory::WeaponAttachment && Def.AttachSlot == EOutpostWeaponAttachSlot::Charm)
		{
			// Hanging loop + diamond tag outline
			AppendRectOutline(T, CX - S * 0.22f, CY - S * 0.95f, S * 0.44f, S * 0.35f, Th, Stroke);
			AppendLineVerts(T, FVector2f(CX, CY - S * 0.6f), FVector2f(CX + S * 0.55f, CY + S * 0.15f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX + S * 0.55f, CY + S * 0.15f), FVector2f(CX, CY + S * 0.9f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX, CY + S * 0.9f), FVector2f(CX - S * 0.55f, CY + S * 0.15f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX - S * 0.55f, CY + S * 0.15f), FVector2f(CX, CY - S * 0.6f), Th, Stroke);
		}
		else if (Def.Category == EOutpostItemCategory::WeaponAttachment && Def.AttachSlot == EOutpostWeaponAttachSlot::Seal)
		{
			// Wax seal circle outline + ribbons
			constexpr int32 Segs = 12;
			for (int32 i = 0; i < Segs; ++i)
			{
				const float A0 = (i / static_cast<float>(Segs)) * 6.283185f;
				const float A1 = ((i + 1) / static_cast<float>(Segs)) * 6.283185f;
				AppendLineVerts(T, FVector2f(CX + FMath::Cos(A0) * S * 0.68f, CY - S * 0.15f + FMath::Sin(A0) * S * 0.68f),
					FVector2f(CX + FMath::Cos(A1) * S * 0.68f, CY - S * 0.15f + FMath::Sin(A1) * S * 0.68f), Th, Stroke);
			}
			AppendLineVerts(T, FVector2f(CX - S * 0.25f, CY + S * 0.5f), FVector2f(CX - S * 0.45f, CY + S * 1.0f), Th, Stroke);
			AppendLineVerts(T, FVector2f(CX + S * 0.25f, CY + S * 0.5f), FVector2f(CX + S * 0.45f, CY + S * 1.0f), Th, Stroke);
		}
		else
		{
			// Armor permanent mod: beveled hexagonal plate outline + center bolt
			constexpr int32 Hex = 6;
			for (int32 i = 0; i < Hex; ++i)
			{
				const float A0 = (i / 6.f) * 6.283185f;
				const float A1 = ((i + 1) / 6.f) * 6.283185f;
				AppendLineVerts(T, FVector2f(CX + FMath::Cos(A0) * S * 0.85f, CY + FMath::Sin(A0) * S * 0.85f),
					FVector2f(CX + FMath::Cos(A1) * S * 0.85f, CY + FMath::Sin(A1) * S * 0.85f), Th, Stroke);
			}
			AppendRectOutline(T, CX - S * 0.25f, CY - S * 0.25f, S * 0.5f, S * 0.5f, Th * 0.85f, Stroke);
		}
	}

	void DrawTextAligned(
		const FGeometry& Geom,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FString& Text,
		const FSlateFontInfo& Font,
		const FVector2f& Anchor,
		float AlignX,
		float AlignY,
		const FLinearColor& Color) const
	{
		if (Text.IsEmpty()) { return; }
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2f Sz(Measure->Measure(Text, Font));
		const FVector2f Pos(Anchor.X - Sz.X * AlignX, Anchor.Y - Sz.Y * AlignY);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId, Geom.ToPaintGeometry(Sz, FSlateLayoutTransform(Pos)), Text, Font, ESlateDrawEffect::None, Color);
	}

	int32 PaintWindowFrame(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOpenWindowRecord& Win,
		const FString& Title,
		bool bFocused,
		float Scale,
		const FSlateResourceHandle& WhiteHandle,
		FOutpostInvRect& OutBodyRect) const
	{
		const FOutpostInvColorsConfig& C = ConfigPtr->Colors;
		const FLinearColor Bg = FOutpostInvColorsConfig::ToLinear(C.PanelBg, FLinearColor(0.055f, 0.051f, 0.047f, 0.94f));
		const FLinearColor HeadBg = FOutpostInvColorsConfig::ToLinear(C.HeaderBg, FLinearColor(0.086f, 0.078f, 0.071f, 0.98f));
		const FLinearColor Edge = bFocused ? FOutpostInvColorsConfig::ToLinear(C.Gold, FLinearColor(1.f, 0.776f, 0.361f, 1.f))
			: FOutpostInvColorsConfig::ToLinear(C.Border, FLinearColor(0.435f, 0.400f, 0.345f, 1.f));
		const FLinearColor InkBright = FOutpostInvColorsConfig::ToLinear(C.InkBright, FLinearColor::White);

		const float HeaderH = 40.f * Scale;
		const FOutpostInvRect HeaderRect{ Win.Rect.Left, Win.Rect.Top, Win.Rect.Width, HeaderH };
		const FOutpostInvRect CloseRect{ Win.Rect.Right() - 36.f * Scale, Win.Rect.Top + 4.f * Scale, 32.f * Scale, 32.f * Scale };
		CachedWindowChromes.Add({ Win.WindowKey, HeaderRect, CloseRect });

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, Win.Rect.Left, Win.Rect.Top, Win.Rect.Width, Win.Rect.Height, Bg);
		AppendRectVerts(T, HeaderRect.Left, HeaderRect.Top, HeaderRect.Width, HeaderRect.Height, HeadBg);
		AppendRectOutline(T, Win.Rect.Left, Win.Rect.Top, Win.Rect.Width, Win.Rect.Height, (bFocused ? 2.2f : 1.5f) * Scale, Edge);
		AppendRectVerts(T, Win.Rect.Left, Win.Rect.Top + HeaderH, Win.Rect.Width, 1.f * Scale, Edge, 0.6f);
		AppendRectOutline(T, CloseRect.Left, CloseRect.Top, CloseRect.Width, CloseRect.Height, 1.2f * Scale, Edge, 0.75f);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		DrawTextAligned(Geom, OutDrawElements, LayerId, Title, FontTitle,
			FVector2f(Win.Rect.Left + 14.f * Scale, Win.Rect.Top + HeaderH * 0.5f), 0.f, 0.5f, InkBright);
		DrawTextAligned(Geom, OutDrawElements, LayerId, TEXT("X"), FontBody,
			FVector2f(CloseRect.Left + CloseRect.Width * 0.5f, CloseRect.Top + CloseRect.Height * 0.5f), 0.5f, 0.5f, InkBright);

		OutBodyRect = { Win.Rect.Left + 12.f * Scale, Win.Rect.Top + HeaderH + 10.f * Scale, Win.Rect.Width - 24.f * Scale, Win.Rect.Height - HeaderH - 20.f * Scale };
		return LayerId + 1;
	}

	int32 PaintItemVisual(
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOutpostInvRect& Bounds,
		const FOutpostItemDef& Def,
		EOutpostRarity Rarity,
		bool bRotated90,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer,
		float AlphaMult = 1.f) const
	{
		const FSlateBrush* Brush = (!OutpostInventoryUiRules::UsesProceduralOutlineArt(Def.Category) && Sub)
			? Sub->FindItemArtBrush(Def.Id)
			: nullptr;
		const uint8 AlphaByte = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(AlphaMult * 255.f), 0, 255));
		if (Brush && Brush->GetResourceObject())
		{
			const FSlateResourceHandle Handle = Renderer->GetResourceHandle(*Brush);
			const FVector2f ImgSz(Brush->GetImageSize());
			const float SrcW = bRotated90 ? ImgSz.Y : ImgSz.X;
			const float SrcH = bRotated90 ? ImgSz.X : ImgSz.Y;
			const float Aspect = (SrcH > 1.f) ? (SrcW / SrcH) : 1.f;
			float DrawW = Bounds.Width - 6.f * Scale;
			float DrawH = DrawW / FMath::Max(0.1f, Aspect);
			if (DrawH > Bounds.Height - 6.f * Scale)
			{
				DrawH = Bounds.Height - 6.f * Scale;
				DrawW = DrawH * Aspect;
			}
			const float DX = Bounds.Left + (Bounds.Width - DrawW) * 0.5f;
			const float DY = Bounds.Top + (Bounds.Height - DrawH) * 0.5f;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendTexturedRect(T, DX, DY, DrawW, DrawH, bRotated90, FColor(255, 255, 255, AlphaByte));
			FlushCustomVerts(OutDrawElements, LayerId++, Handle);
		}
		else
		{
			// Clean procedural vector outline for locked attachment/mod categories or missing art.
			FLinearColor Stroke = RarityColor(ConfigPtr->Colors, Rarity);
			Stroke.A *= FMath::Clamp(AlphaMult, 0.f, 1.f);
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendProceduralPlaceholderOutline(T, Bounds, Def, Stroke, Scale);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
		}
		return LayerId;
	}

	int32 PaintCharacterWindow(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOpenWindowRecord& Win,
		bool bFocused,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		FOutpostInvRect Body;
		const FString Title = OutpostInventoryUiRules::GetLocalizedText(TEXT("WinCharacter"), TEXT("Character")).ToString();
		LayerId = PaintWindowFrame(Geom, T, OutDrawElements, LayerId, Win, Title, bFocused, Scale, WhiteHandle, Body);

		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		const FOutpostInvColorsConfig& C = ConfigPtr->Colors;
		const FLinearColor SlotBg = FOutpostInvColorsConfig::ToLinear(C.SlotBg, FLinearColor(0.09f, 0.085f, 0.078f, 0.9f));
		const FLinearColor Border = FOutpostInvColorsConfig::ToLinear(C.Border, FLinearColor(0.43f, 0.40f, 0.35f, 1.f));
		const FLinearColor Gold = FOutpostInvColorsConfig::ToLinear(C.Gold, FLinearColor(1.f, 0.78f, 0.36f, 1.f));
		const FLinearColor Ink = FOutpostInvColorsConfig::ToLinear(C.Ink, FLinearColor::White);
		const FLinearColor Dim = FOutpostInvColorsConfig::ToLinear(C.Dim, FLinearColor(0.7f, 0.66f, 0.57f, 1.f));

		// Center painted stage niche (buehne.jpg)
		const float SlotSz = 78.f * Scale;
		const float ColGap = 10.f * Scale;
		const float NicheX = Body.Left + SlotSz + ColGap;
		const float NicheW = FMath::Max(120.f * Scale, Body.Width - (SlotSz + ColGap) * 2.f);
		const float NicheH = 420.f * Scale;
		if (const FSlateBrush* StageBg = Sub->GetStageBgBrush())
		{
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendTexturedRect(T, NicheX, Body.Top, NicheW, NicheH, false, FColor::White);
			FlushCustomVerts(OutDrawElements, LayerId++, Renderer->GetResourceHandle(*StageBg));
		}

		// Left column: 5 Armor slots; Right column: 4 Extra slots
		static const EOutpostEquipSlot LeftSlots[5] = {
			EOutpostEquipSlot::Helmet, EOutpostEquipSlot::Chest, EOutpostEquipSlot::Gloves, EOutpostEquipSlot::Legs, EOutpostEquipSlot::Boots
		};
		static const EOutpostEquipSlot RightSlots[4] = {
			EOutpostEquipSlot::DogTags, EOutpostEquipSlot::Insignia, EOutpostEquipSlot::Goggles, EOutpostEquipSlot::Device
		};

		auto PaintEquipSlot = [&](EOutpostEquipSlot Slot, const FOutpostInvRect& R, int32 FocusIdx, bool bSharedHint = false)
		{
			CachedEquipSlotHits.Add({ Slot, R });
			const FOutpostItemInstance* Inst = Inv ? Inv->GetEquippedItem(Slot) : nullptr;
			if (!Inst && bSharedHint && Inv)
			{
				Inst = Inv->ResolveSidearmForSet(1);
			}
			const FOutpostItemDef* Def = (Inst && Db) ? Db->FindItem(Inst->DefId) : nullptr;
			const EOutpostRarity Rarity = (Inst && Db) ? Db->GetDisplayedRarity(*Inst) : EOutpostRarity::Gray;
			const bool bSelectedFilter = (ActiveEquipSlotFilter == Slot);
			const bool bPadFocused = (bFocused && Sub->IsUsingGamepad() && CharFocusSlotIndex == FocusIdx);
			const FLinearColor Edge = (bSelectedFilter || bPadFocused) ? Gold : (Inst ? RarityColor(C, Rarity) : Border);

			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, R.Left, R.Top, R.Width, R.Height, SlotBg);
			AppendRectOutline(T, R.Left, R.Top, R.Width, R.Height, (bSelectedFilter || bPadFocused ? 2.4f : 1.5f) * Scale, Edge);
			if (Inst && Db && Db->CanRaiseSoul(*Inst))
			{
				AppendRectVerts(T, R.Right() - 12.f * Scale, R.Top + 4.f * Scale, 8.f * Scale, 8.f * Scale, Gold);
			}
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

			if (Inst && Def)
			{
				LayerId = PaintItemVisual(T, OutDrawElements, LayerId, R, *Def, Rarity, false, Scale, Sub, WhiteHandle, Renderer);
				CachedItemHits.Add({ Win.WindowKey, Inst->InstanceId, Slot, R });
			}
			else
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId,
					OutpostInventoryUiRules::GetLocalizedText(EquipSlotLabelKey(Slot), TEXT("Slot")).ToString(),
					FontSmall, FVector2f(R.Left + R.Width * 0.5f, R.Top + R.Height * 0.5f), 0.5f, 0.5f, Dim);
			}
		};

		const float RowGap = 8.f * Scale;
		for (int32 i = 0; i < 5; ++i)
		{
			PaintEquipSlot(LeftSlots[i], { Body.Left, Body.Top + i * (SlotSz + RowGap), SlotSz, SlotSz }, i);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			PaintEquipSlot(RightSlots[i], { Body.Right() - SlotSz, Body.Top + i * (SlotSz + RowGap), SlotSz, SlotSz }, 5 + i);
		}

		// Weapon Sets 1 & 2 below the armor niche
		const float WeaponsTop = Body.Top + 5 * (SlotSz + RowGap) + 6.f * Scale;
		const int32 ActiveSet = Inv ? Inv->GetActiveWeaponSet() : 0;
		const float SetH = 88.f * Scale;
		const float PistolW = 92.f * Scale;
		const float MainW = FMath::Max(160.f * Scale, Body.Width - PistolW - 10.f * Scale);

		for (int32 s = 0; s < 2; ++s)
		{
			const float SY = WeaponsTop + s * (SetH + 10.f * Scale);
			const FOutpostInvRect SetBtn{ Body.Left, SY, 86.f * Scale, 24.f * Scale };
			CachedButtons.Add({ Win.WindowKey, TEXT("SwitchSet"), s, 0, SetBtn });

			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, SetBtn.Left, SetBtn.Top, SetBtn.Width, SetBtn.Height, ActiveSet == s ? FLinearColor(0.26f, 0.20f, 0.11f, 1.f) : SlotBg);
			AppendRectOutline(T, SetBtn.Left, SetBtn.Top, SetBtn.Width, SetBtn.Height, 1.5f * Scale, ActiveSet == s ? Gold : Border);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				OutpostInventoryUiRules::GetLocalizedText(s == 0 ? TEXT("SlotSet1") : TEXT("SlotSet2"), s == 0 ? TEXT("Set 1") : TEXT("Set 2")).ToString(),
				FontSmall, FVector2f(SetBtn.Left + SetBtn.Width * 0.5f, SetBtn.Top + SetBtn.Height * 0.5f), 0.5f, 0.5f, ActiveSet == s ? Gold : Ink);

			const EOutpostEquipSlot MainSlot = (s == 0) ? EOutpostEquipSlot::WeaponSet1Main : EOutpostEquipSlot::WeaponSet2Main;
			const EOutpostEquipSlot SideSlot = (s == 0) ? EOutpostEquipSlot::WeaponSet1Sidearm : EOutpostEquipSlot::WeaponSet2Sidearm;
			PaintEquipSlot(MainSlot, { Body.Left, SY + 28.f * Scale, MainW, SetH - 28.f * Scale }, 9 + s * 2);
			PaintEquipSlot(SideSlot, { Body.Left + MainW + 10.f * Scale, SY + 28.f * Scale, PistolW, SetH - 28.f * Scale }, 10 + s * 2, s == 1);
		}

		// Summary footer: Weight class (point rule) + total computed loadout stats + combat lock / soul ready notice
		const float FootY = WeaponsTop + 2 * (SetH + 10.f * Scale) + 8.f * Scale;
		if (Inv)
		{
			int32 WeightPts = 0;
			const EOutpostWeightClass WC = Inv->GetWeightClass(&WeightPts);
			const FString WLabel = OutpostInventoryUiRules::GetLocalizedText(
				WC == EOutpostWeightClass::Heavy ? TEXT("WeightHeavy") : (WC == EOutpostWeightClass::Medium ? TEXT("WeightMedium") : TEXT("WeightLight")),
				TEXT("Light")).ToString();
			const FString WLine = FText::Format(
				OutpostInventoryUiRules::GetLocalizedText(TEXT("WeightSummary"), TEXT("Armour: {0} ({1} pts)")),
				FText::FromString(WLabel), FText::AsNumber(WeightPts)).ToString();
			DrawTextAligned(Geom, OutDrawElements, LayerId, WLine, FontBody, FVector2f(Body.Left, FootY), 0.f, 0.f, Ink);

			const FOutpostComputedStats Totals = Inv->ComputeTotalLoadoutStats();
			const FString StatLine = FString::Printf(TEXT("%s: %.0f   %s: %.0f   %s: %.0f"),
				*StatLabel(TEXT("armor")), Totals.Get(TEXT("armor")),
				*StatLabel(TEXT("hp")), Totals.Get(TEXT("hp")),
				*StatLabel(TEXT("dmg")), Totals.Get(TEXT("dmg")));
			DrawTextAligned(Geom, OutDrawElements, LayerId, StatLine, FontSmall, FVector2f(Body.Left, FootY + 26.f * Scale), 0.f, 0.f, Dim);

			if (Inv->HasAnyItemReadyToRaiseSoul())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("SoulReadyBadge"), TEXT("Soul ready!")).ToString(),
					FontSmall, FVector2f(Body.Right(), FootY), 1.f, 0.f, Gold);
			}
			else if (Inv->IsInCombat())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("CombatLocked"), TEXT("Locked in combat")).ToString(),
					FontSmall, FVector2f(Body.Right(), FootY), 1.f, 0.f, FOutpostInvColorsConfig::ToLinear(C.Worse, FLinearColor::Red));
			}
		}
		return LayerId + 1;
	}

	int32 PaintBagOrBoxWindow(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOpenWindowRecord& Win,
		bool bFocused,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		const bool bIsBox = (Win.Kind == EOutpostInvWindowKind::Box);
		const FName ContainerId = bIsBox ? OutpostGridRules::MakeBoxContainerId(Win.BoxInstanceId) : BagContainerId;

		FString Title = OutpostInventoryUiRules::GetLocalizedText(TEXT("WinBag"), TEXT("Bag")).ToString();
		const FOutpostItemInstance* BoxInst = (bIsBox && Inv) ? Inv->FindItemById(Win.BoxInstanceId) : nullptr;
		if (BoxInst && Db)
		{
			if (const FOutpostItemDef* BDef = Db->FindItem(BoxInst->DefId)) { Title = BDef->Name; }
		}

		FOutpostInvRect Body;
		LayerId = PaintWindowFrame(Geom, T, OutDrawElements, LayerId, Win, Title, bFocused, Scale, WhiteHandle, Body);

		const FOutpostInvColorsConfig& C = ConfigPtr->Colors;
		const FLinearColor SlotBg = FOutpostInvColorsConfig::ToLinear(C.SlotBg, FLinearColor(0.09f, 0.085f, 0.078f, 0.9f));
		const FLinearColor Border = FOutpostInvColorsConfig::ToLinear(C.Border, FLinearColor(0.43f, 0.40f, 0.35f, 1.f));
		const FLinearColor Gold = FOutpostInvColorsConfig::ToLinear(C.Gold, FLinearColor(1.f, 0.78f, 0.36f, 1.f));
		const FLinearColor Ink = FOutpostInvColorsConfig::ToLinear(C.Ink, FLinearColor::White);
		const FLinearColor Dim = FOutpostInvColorsConfig::ToLinear(C.Dim, FLinearColor(0.7f, 0.66f, 0.57f, 1.f));

		float Y = Body.Top;

		// Top bar: Bag has Filter tabs + Search + Tidy up; Box has Auto-Collect toggle
		if (!bIsBox)
		{
			static const TCHAR* TabKeys[5] = { TEXT("FilterAll"), TEXT("FilterWeapons"), TEXT("FilterArmour"), TEXT("FilterExtras"), TEXT("FilterSupplies") };
			const float TabW = (Body.Width - 16.f * Scale) / 5.f;
			const float TabH = 28.f * Scale;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			for (int32 t = 0; t < 5; ++t)
			{
				const FOutpostInvRect TR{ Body.Left + t * (TabW + 4.f * Scale), Y, TabW, TabH };
				CachedButtons.Add({ Win.WindowKey, TEXT("FilterTab"), t, 0, TR });
				const bool bAct = (static_cast<int32>(ActiveBagTab) == t);
				AppendRectVerts(T, TR.Left, TR.Top, TR.Width, TR.Height, bAct ? FLinearColor(0.26f, 0.20f, 0.11f, 1.f) : SlotBg);
				AppendRectOutline(T, TR.Left, TR.Top, TR.Width, TR.Height, 1.2f * Scale, bAct ? Gold : Border);
			}
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			for (int32 t = 0; t < 5; ++t)
			{
				const float TX = Body.Left + t * (TabW + 4.f * Scale) + TabW * 0.5f;
				DrawTextAligned(Geom, OutDrawElements, LayerId,
					OutpostInventoryUiRules::GetLocalizedText(TabKeys[t], TEXT("All")).ToString(),
					FontSmall, FVector2f(TX, Y + TabH * 0.5f), 0.5f, 0.5f, static_cast<int32>(ActiveBagTab) == t ? Gold : Ink);
			}
			LayerId++;
			Y += TabH + 8.f * Scale;

			// Search field + Tidy up button
			const float TidyW = 112.f * Scale;
			const float SearchH = 30.f * Scale;
			const FOutpostInvRect SearchR{ Body.Left, Y, Body.Width - TidyW - 8.f * Scale, SearchH };
			const FOutpostInvRect TidyR{ SearchR.Right() + 8.f * Scale, Y, TidyW, SearchH };
			CachedButtons.Add({ Win.WindowKey, TEXT("SearchBox"), 0, 0, SearchR });
			CachedButtons.Add({ Win.WindowKey, TEXT("TidyUp"), 0, 0, TidyR });

			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, SearchR.Left, SearchR.Top, SearchR.Width, SearchR.Height, FLinearColor(0.03f, 0.028f, 0.025f, 0.95f));
			AppendRectOutline(T, SearchR.Left, SearchR.Top, SearchR.Width, SearchR.Height, 1.4f * Scale, bSearchFocused ? Gold : Border);
			AppendRectVerts(T, TidyR.Left, TidyR.Top, TidyR.Width, TidyR.Height, SlotBg);
			AppendRectOutline(T, TidyR.Left, TidyR.Top, TidyR.Width, TidyR.Height, 1.4f * Scale, Border);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

			const FString SearchDisp = SearchQuery.IsEmpty()
				? OutpostInventoryUiRules::GetLocalizedText(TEXT("SearchPlaceholder"), TEXT("Search...")).ToString()
				: (SearchQuery + (bSearchFocused ? TEXT("|") : TEXT("")));
			DrawTextAligned(Geom, OutDrawElements, LayerId, SearchDisp, FontSmall,
				FVector2f(SearchR.Left + 8.f * Scale, SearchR.Top + SearchH * 0.5f), 0.f, 0.5f, SearchQuery.IsEmpty() ? Dim : Ink);
			DrawTextAligned(Geom, OutDrawElements, LayerId,
				OutpostInventoryUiRules::GetLocalizedText(TEXT("TidyUp"), TEXT("Tidy up")).ToString(),
				FontSmall, FVector2f(TidyR.Left + TidyW * 0.5f, TidyR.Top + SearchH * 0.5f), 0.5f, 0.5f, Ink);
			LayerId++;
			Y += SearchH + 8.f * Scale;

			// Active equip-slot filter banner (click on equipment slot in Character window)
			if (ActiveEquipSlotFilter != EOutpostEquipSlot::None)
			{
				const FOutpostInvRect BannerR{ Body.Left, Y, Body.Width, 26.f * Scale };
				CachedButtons.Add({ Win.WindowKey, TEXT("ClearSlotFilter"), 0, 0, BannerR });
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, BannerR.Left, BannerR.Top, BannerR.Width, BannerR.Height, FLinearColor(0.24f, 0.19f, 0.10f, 0.92f));
				AppendRectOutline(T, BannerR.Left, BannerR.Top, BannerR.Width, BannerR.Height, 1.2f * Scale, Gold);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
				const FString BannerTxt = FText::Format(
					OutpostInventoryUiRules::GetLocalizedText(TEXT("SlotFilterBanner"), TEXT("Matching: {0} (click to clear)")),
					OutpostInventoryUiRules::GetLocalizedText(EquipSlotLabelKey(ActiveEquipSlotFilter), TEXT("Slot"))).ToString();
				DrawTextAligned(Geom, OutDrawElements, LayerId++, BannerTxt, FontSmall,
					FVector2f(BannerR.Left + 8.f * Scale, BannerR.Top + BannerR.Height * 0.5f), 0.f, 0.5f, Gold);
				Y += BannerR.Height + 6.f * Scale;
			}
		}
		else if (BoxInst)
		{
			const FOutpostInvRect AutoR{ Body.Left, Y, Body.Width, 28.f * Scale };
			CachedButtons.Add({ Win.WindowKey, TEXT("ToggleAutoCollect"), BoxInst->InstanceId, 0, AutoR });
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, AutoR.Left, AutoR.Top, AutoR.Width, AutoR.Height, BoxInst->bAutoCollect ? FLinearColor(0.22f, 0.27f, 0.15f, 0.95f) : SlotBg);
			AppendRectOutline(T, AutoR.Left, AutoR.Top, AutoR.Width, AutoR.Height, 1.4f * Scale, BoxInst->bAutoCollect ? Gold : Border);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			const FString Label = FString::Printf(TEXT("[%s] %s"), BoxInst->bAutoCollect ? TEXT("X") : TEXT(" "),
				*OutpostInventoryUiRules::GetLocalizedText(TEXT("AutoCollect"), TEXT("Auto-collect")).ToString());
			DrawTextAligned(Geom, OutDrawElements, LayerId++, Label, FontSmall,
				FVector2f(AutoR.Left + 10.f * Scale, AutoR.Top + AutoR.Height * 0.5f), 0.f, 0.5f, BoxInst->bAutoCollect ? Gold : Ink);
			Y += AutoR.Height + 8.f * Scale;
		}

		// Grid geometry (10 columns for Bag, 7 columns for Boxes)
		const int32 Cols = Db ? (bIsBox ? Db->GridConfig().BoxColumns : Db->GridConfig().BagColumns) : (bIsBox ? 7 : 10);
		const float CellSz = FMath::FloorToFloat(Body.Width / static_cast<float>(Cols));
		const float AvailH = FMath::Max(CellSz * 4.f, Body.Bottom() - Y);
		const int32 VisibleRows = FMath::Max(4, FMath::FloorToInt(AvailH / CellSz));
		const FOutpostInvRect GridRect{ Body.Left, Y, CellSz * Cols, CellSz * VisibleRows };
		CachedGridPanels.Add({ Win.WindowKey, ContainerId, Cols, VisibleRows, CellSz, GridRect });

		// Cloth background under grid (stoff.jpg)
		if (const FSlateBrush* Cloth = Sub->GetBagClothBrush())
		{
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendTexturedRect(T, GridRect.Left, GridRect.Top, GridRect.Width, GridRect.Height, false, FColor(170, 162, 150, 255));
			FlushCustomVerts(OutDrawElements, LayerId++, Renderer->GetResourceHandle(*Cloth));
		}

		// Grid lines
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectOutline(T, GridRect.Left, GridRect.Top, GridRect.Width, GridRect.Height, 1.5f * Scale, Border);
		for (int32 x = 1; x < Cols; ++x)
		{
			AppendRectVerts(T, GridRect.Left + x * CellSz, GridRect.Top, 1.f, GridRect.Height, Border, 0.35f);
		}
		for (int32 y = 1; y < VisibleRows; ++y)
		{
			AppendRectVerts(T, GridRect.Left, GridRect.Top + y * CellSz, GridRect.Width, 1.f, Border, 0.35f);
		}
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		// Compute filter match sets from backend helpers (FilterBagItemsForEquipSlot & SearchBagItems)
		TSet<int64> SlotMatches;
		if (!bIsBox && Inv && ActiveEquipSlotFilter != EOutpostEquipSlot::None)
		{
			for (int64 Id : Inv->FilterBagItemsForEquipSlot(ActiveEquipSlotFilter)) { SlotMatches.Add(Id); }
		}
		TSet<int64> SearchMatches;
		if (!bIsBox && Inv && !SearchQuery.IsEmpty())
		{
			for (int64 Id : Inv->SearchBagItems(SearchQuery)) { SearchMatches.Add(Id); }
		}

		// Draw items inside this container
		if (Inv && Db)
		{
			for (const FOutpostItemInstance& Item : Inv->GetBagItems())
			{
				if (Item.ContainerId != ContainerId) { continue; }
				const FOutpostItemDef* Def = Db->FindItem(Item.DefId);
				if (!Def) { continue; }

				const int32 WCells = Item.bRotated ? Def->GridHeight : Def->GridWidth;
				const int32 HCells = Item.bRotated ? Def->GridWidth : Def->GridHeight;
				if (Item.GridY >= VisibleRows) { continue; }

				const FOutpostInvRect TileR{
					GridRect.Left + Item.GridX * CellSz + 1.5f,
					GridRect.Top + Item.GridY * CellSz + 1.5f,
					WCells * CellSz - 3.f,
					HCells * CellSz - 3.f
				};

				const bool bFilteredOut = !bIsBox && (
					!MatchesBagFilterTab(ActiveBagTab, Def->Category)
					|| (ActiveEquipSlotFilter != EOutpostEquipSlot::None && !SlotMatches.Contains(Item.InstanceId))
					|| (!SearchQuery.IsEmpty() && !SearchMatches.Contains(Item.InstanceId)));
				const bool bBeingGrabbed = (GridGrab.bActive && GridGrab.ItemInstanceId == Item.InstanceId);
				const bool bHasPendingMove = PendingMoves.ContainsByPredicate([Id = Item.InstanceId](const FOutpostPendingUiMove& M) { return M.ItemInstanceId == Id; });
				const float Alpha = (bFilteredOut || bBeingGrabbed || bHasPendingMove) ? 0.24f : 1.f;
				const EOutpostRarity Rarity = Db->GetDisplayedRarity(Item);
				const FLinearColor RCol = RarityColor(C, Rarity);

				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, TileR.Left, TileR.Top, TileR.Width, TileR.Height, FLinearColor(0.07f, 0.065f, 0.058f, 0.88f), Alpha);
				AppendRectOutline(T, TileR.Left, TileR.Top, TileR.Width, TileR.Height, 1.8f * Scale, RCol, Alpha);
				if (Item.bIsNewLoot)
				{
					AppendRectVerts(T, TileR.Left + 3.f, TileR.Top + 3.f, 7.f * Scale, 7.f * Scale, Gold, Alpha);
				}
				if (Db->CanRaiseSoul(Item))
				{
					AppendRectVerts(T, TileR.Right() - 10.f * Scale, TileR.Top + 3.f, 7.f * Scale, 7.f * Scale, Gold, Alpha);
				}
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

				LayerId = PaintItemVisual(T, OutDrawElements, LayerId, TileR, *Def, Rarity, Item.bRotated, Scale, Sub, WhiteHandle, Renderer, Alpha);

				if (Item.StackCount > 1)
				{
					DrawTextAligned(Geom, OutDrawElements, LayerId++, FString::FromInt(Item.StackCount), FontSmall,
						FVector2f(TileR.Right() - 4.f * Scale, TileR.Bottom() - 2.f * Scale), 1.f, 1.f, Ink);
				}

				if (!bFilteredOut)
				{
					CachedItemHits.Add({ Win.WindowKey, Item.InstanceId, EOutpostEquipSlot::None, TileR });
				}
			}

			// Draw optimistic slightly-faded preview at target cell while awaiting server approval (PendingServerApproval)
			for (const FOutpostPendingUiMove& Pending : PendingMoves)
			{
				if (Pending.TargetContainerId != ContainerId || Pending.TargetY >= VisibleRows) { continue; }
				const FOutpostItemInstance* Inst = Inv->FindItemById(Pending.ItemInstanceId);
				const FOutpostItemDef* Def = Inst ? Db->FindItem(Inst->DefId) : nullptr;
				if (!Inst || !Def) { continue; }
				const int32 WCells = Pending.bTargetRotated ? Def->GridHeight : Def->GridWidth;
				const int32 HCells = Pending.bTargetRotated ? Def->GridWidth : Def->GridHeight;
				const FOutpostInvRect PendR{
					GridRect.Left + Pending.TargetX * CellSz + 1.5f,
					GridRect.Top + Pending.TargetY * CellSz + 1.5f,
					WCells * CellSz - 3.f,
					HCells * CellSz - 3.f
				};
				const EOutpostRarity Rarity = Db->GetDisplayedRarity(*Inst);
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, PendR.Left, PendR.Top, PendR.Width, PendR.Height, FLinearColor(0.08f, 0.075f, 0.068f, 0.56f));
				AppendRectOutline(T, PendR.Left, PendR.Top, PendR.Width, PendR.Height, 1.8f * Scale, Gold, 0.65f);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
				LayerId = PaintItemVisual(T, OutDrawElements, LayerId, PendR, *Def, Rarity, Pending.bTargetRotated, Scale, Sub, WhiteHandle, Renderer, 0.55f);
			}
		}

		// Live green OR red diagonal-striped placement preview (mouse drag OR controller grab!)
		if (GridGrab.bActive && GridGrab.TargetContainerId == ContainerId && GridGrab.TargetY < VisibleRows)
		{
			const FOutpostInvRect PrevR{
				GridRect.Left + GridGrab.TargetX * CellSz + 1.f,
				GridRect.Top + GridGrab.TargetY * CellSz + 1.f,
				GridGrab.EffectiveWidth() * CellSz - 2.f,
				GridGrab.EffectiveHeight() * CellSz - 2.f
			};
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			if (GridGrab.bCanPlace)
			{
				AppendRectVerts(T, PrevR.Left, PrevR.Top, PrevR.Width, PrevR.Height, FOutpostInvColorsConfig::ToLinear(C.ValidGreen, FLinearColor(0.3f, 0.78f, 0.42f, 0.34f)));
				AppendRectOutline(T, PrevR.Left, PrevR.Top, PrevR.Width, PrevR.Height, 2.5f * Scale, FOutpostInvColorsConfig::ToLinear(C.ValidGreenBorder, FLinearColor(0.42f, 0.91f, 0.53f, 0.95f)));
			}
			else
			{
				AppendRectVerts(T, PrevR.Left, PrevR.Top, PrevR.Width, PrevR.Height, FOutpostInvColorsConfig::ToLinear(C.InvalidRed, FLinearColor(0.82f, 0.24f, 0.19f, 0.32f)));
				AppendDiagonalStripes(T, PrevR, 12.f * Scale, 2.4f * Scale, FOutpostInvColorsConfig::ToLinear(C.InvalidRedStripe, FLinearColor(0.96f, 0.35f, 0.28f, 0.78f)));
				AppendRectOutline(T, PrevR.Left, PrevR.Top, PrevR.Width, PrevR.Height, 2.5f * Scale, FOutpostInvColorsConfig::ToLinear(C.InvalidRedStripe, FLinearColor(0.96f, 0.35f, 0.28f, 0.95f)));
			}
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
		}
		// Controller cell cursor when browsing grid without an item grabbed
		else if (bFocused && Sub->IsUsingGamepad() && GridCursorY < VisibleRows)
		{
			const float CX = GridRect.Left + FMath::Clamp(GridCursorX, 0, Cols - 1) * CellSz;
			const float CY = GridRect.Top + FMath::Clamp(GridCursorY, 0, VisibleRows - 1) * CellSz;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectOutline(T, CX, CY, CellSz, CellSz, 2.6f * Scale, Gold);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
		}

		return LayerId;
	}

	int32 PaintInspectWindow(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FOpenWindowRecord& Win,
		bool bFocused,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		const FOutpostItemInstance* Inst = Inv ? Inv->FindItemById(InspectedItemId) : nullptr;
		const FOutpostItemDef* Def = (Inst && Db) ? Db->FindItem(Inst->DefId) : nullptr;

		FString Title = OutpostInventoryUiRules::GetLocalizedText(TEXT("WinInspect"), TEXT("Inspect")).ToString();
		if (Def) { Title = FString::Printf(TEXT("%s — %s"), *Title, *(Inst->CustomName.IsEmpty() ? Def->Name : Inst->CustomName)); }

		FOutpostInvRect Body;
		LayerId = PaintWindowFrame(Geom, T, OutDrawElements, LayerId, Win, Title, bFocused, Scale, WhiteHandle, Body);
		if (!Inst || !Def || !Inv || !Db) { return LayerId; }

		const FOutpostInvColorsConfig& C = ConfigPtr->Colors;
		const FLinearColor SlotBg = FOutpostInvColorsConfig::ToLinear(C.SlotBg, FLinearColor(0.09f, 0.085f, 0.078f, 0.9f));
		const FLinearColor Border = FOutpostInvColorsConfig::ToLinear(C.Border, FLinearColor(0.43f, 0.40f, 0.35f, 1.f));
		const FLinearColor Gold = FOutpostInvColorsConfig::ToLinear(C.Gold, FLinearColor(1.f, 0.78f, 0.36f, 1.f));
		const FLinearColor Ink = FOutpostInvColorsConfig::ToLinear(C.Ink, FLinearColor::White);
		const FLinearColor Dim = FOutpostInvColorsConfig::ToLinear(C.Dim, FLinearColor(0.7f, 0.66f, 0.57f, 1.f));
		const FLinearColor Better = FOutpostInvColorsConfig::ToLinear(C.Better, FLinearColor(0.45f, 0.88f, 0.54f, 1.f));
		const FLinearColor Worse = FOutpostInvColorsConfig::ToLinear(C.Worse, FLinearColor(1.f, 0.46f, 0.37f, 1.f));
		const EOutpostRarity Rarity = Db->GetDisplayedRarity(*Inst);

		// Left 58%: Large 3D stage (or painted image fallback when no 3D mesh exists yet)
		const float StageW = Body.Width * 0.58f;
		const FOutpostInvRect StageR{ Body.Left, Body.Top, StageW, Body.Height };
		CachedInspectStageRect = StageR;

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, StageR.Left, StageR.Top, StageR.Width, StageR.Height, FLinearColor(0.035f, 0.032f, 0.029f, 1.f));
		AppendRectOutline(T, StageR.Left, StageR.Top, StageR.Width, StageR.Height, 1.4f * Scale, Border);
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		const FSlateBrush* Live3D = Sub->GetInspect3DBrush();
		if (Live3D && Live3D->GetResourceObject())
		{
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendTexturedRect(T, StageR.Left + 2.f, StageR.Top + 2.f, StageR.Width - 4.f, StageR.Height - 4.f, false, FColor::White);
			FlushCustomVerts(OutDrawElements, LayerId++, Renderer->GetResourceHandle(*Live3D));
		}
		else
		{
			// Fallback: painted 2D artwork zoomed & framed cleanly inside the stage
			const float Zoom = FMath::Clamp(InspectZoom, 0.65f, 2.2f);
			const float Pad = 40.f * Scale;
			const float BoxW = (StageR.Width - Pad * 2.f) * FMath::Min(1.25f, Zoom * 0.72f);
			const float BoxH = (StageR.Height - Pad * 2.f) * FMath::Min(1.25f, Zoom * 0.72f);
			const FOutpostInvRect ArtR{ StageR.Left + (StageR.Width - BoxW) * 0.5f, StageR.Top + (StageR.Height - BoxH) * 0.5f, BoxW, BoxH };
			LayerId = PaintItemVisual(T, OutDrawElements, LayerId, ArtR, *Def, Rarity, false, Scale, Sub, WhiteHandle, Renderer);
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				OutpostInventoryUiRules::GetLocalizedText(TEXT("No3DModelLabel"), TEXT("Painted preview (3D model pending)")).ToString(),
				FontSmall, FVector2f(StageR.Left + 12.f * Scale, StageR.Top + 12.f * Scale), 0.f, 0.f, Dim);
		}

		// Aim button (for weapons) & orbit/zoom hint
		if (IsWeaponCategory(Def->Category))
		{
			const FOutpostInvRect AimBtn{ StageR.Right() - 108.f * Scale, StageR.Top + 10.f * Scale, 96.f * Scale, 30.f * Scale };
			CachedButtons.Add({ Win.WindowKey, TEXT("ToggleAim"), 0, 0, AimBtn });
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, AimBtn.Left, AimBtn.Top, AimBtn.Width, AimBtn.Height, bInspectAimView ? FLinearColor(0.28f, 0.22f, 0.11f, 1.f) : SlotBg);
			AppendRectOutline(T, AimBtn.Left, AimBtn.Top, AimBtn.Width, AimBtn.Height, 1.4f * Scale, bInspectAimView ? Gold : Border);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				OutpostInventoryUiRules::GetLocalizedText(TEXT("AimView"), TEXT("Aim")).ToString(),
				FontSmall, FVector2f(AimBtn.Left + AimBtn.Width * 0.5f, AimBtn.Top + AimBtn.Height * 0.5f), 0.5f, 0.5f, bInspectAimView ? Gold : Ink);
		}
		DrawTextAligned(Geom, OutDrawElements, LayerId++,
			OutpostInventoryUiRules::GetLocalizedText(TEXT("RotateZoomHint"), TEXT("Drag: rotate · Wheel: zoom · Right-click: aim")).ToString(),
			FontSmall, FVector2f(StageR.Left + 12.f * Scale, StageR.Bottom() - 12.f * Scale), 0.f, 1.f, Dim);

		// Right 40%: Stats, Soul bar + Raise soul / 3 choices, and Modding (4 weapon slots OR armor permanent mods with 1.1s hold)
		const float RX = StageR.Right() + 14.f * Scale;
		const float RW = Body.Right() - RX;
		float RY = Body.Top;

		const FString TierText = OutpostInventoryUiRules::GetLocalizedText(RarityLabelKey(Rarity), TEXT("Gray")).ToString();
		DrawTextAligned(Geom, OutDrawElements, LayerId++, FString::Printf(TEXT("Lv %d · %s"), Inst->Level, *TierText),
			FontSub, FVector2f(RX, RY), 0.f, 0.f, RarityColor(C, Rarity));
		RY += 28.f * Scale;

		// Computed stats
		const FOutpostComputedStats Stats = Db->ComputeItemStats(*Inst);
		int32 ShownStats = 0;
		for (const TPair<FName, float>& P : Stats.Values)
		{
			if (ShownStats >= 5) { break; }
			DrawTextAligned(Geom, OutDrawElements, LayerId, StatLabel(P.Key), FontSmall, FVector2f(RX, RY), 0.f, 0.f, Dim);
			DrawTextAligned(Geom, OutDrawElements, LayerId, FString::Printf(TEXT("%.1f"), P.Value), FontSmall, FVector2f(RX + RW, RY), 1.f, 0.f, Ink);
			RY += 20.f * Scale;
			++ShownStats;
		}
		RY += 8.f * Scale;

		// Soul progress bar + manual "Raise soul" + 3 server-rolled bonus choices
		const int32 NextThresh = Db->GetNextSoulThreshold(*Inst);
		if (NextThresh > 0 || !Inst->PendingSoulChoices.IsEmpty())
		{
			const FString SoulLine = NextThresh > 0
				? FString::Printf(TEXT("%s: %d / %d"), *OutpostInventoryUiRules::GetLocalizedText(TEXT("SoulLabel"), TEXT("Soul")).ToString(), Inst->Soul, NextThresh)
				: FString::Printf(TEXT("%s: %d (MAX)"), *OutpostInventoryUiRules::GetLocalizedText(TEXT("SoulLabel"), TEXT("Soul")).ToString(), Inst->Soul);
			DrawTextAligned(Geom, OutDrawElements, LayerId++, SoulLine, FontSmall, FVector2f(RX, RY), 0.f, 0.f, Gold);
			RY += 20.f * Scale;

			const float BarH = 10.f * Scale;
			const float Frac = NextThresh > 0 ? FMath::Clamp(static_cast<float>(Inst->Soul) / static_cast<float>(NextThresh), 0.f, 1.f) : 1.f;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			AppendRectVerts(T, RX, RY, RW, BarH, FLinearColor(0.08f, 0.075f, 0.068f, 1.f));
			AppendRectVerts(T, RX, RY, RW * Frac, BarH, Gold);
			AppendRectOutline(T, RX, RY, RW, BarH, 1.f, Border);
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			RY += BarH + 8.f * Scale;

			if (!Inst->PendingSoulChoices.IsEmpty())
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("ChooseSoulBonus"), TEXT("Choose one bonus (permanent)")).ToString(),
					FontSmall, FVector2f(RX, RY), 0.f, 0.f, Gold);
				RY += 22.f * Scale;
				for (int32 ci = 0; ci < Inst->PendingSoulChoices.Num(); ++ci)
				{
					const FOutpostItemStatRoll& Roll = Inst->PendingSoulChoices[ci];
					const FOutpostInvRect ChoiceR{ RX, RY, RW, 30.f * Scale };
					CachedButtons.Add({ Win.WindowKey, TEXT("PickSoulBonus"), Inst->InstanceId, ci, ChoiceR });
					ScratchVerts.Reset();
					ScratchIndices.Reset();
					AppendRectVerts(T, ChoiceR.Left, ChoiceR.Top, ChoiceR.Width, ChoiceR.Height, FLinearColor(0.20f, 0.16f, 0.09f, 0.95f));
					AppendRectOutline(T, ChoiceR.Left, ChoiceR.Top, ChoiceR.Width, ChoiceR.Height, 1.5f * Scale, Gold);
					FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
					const FString Txt = FString::Printf(TEXT("+%.1f %s"), Roll.Value, *StatLabel(Roll.Stat));
					DrawTextAligned(Geom, OutDrawElements, LayerId++, Txt, FontSmall,
						FVector2f(ChoiceR.Left + 10.f * Scale, ChoiceR.Top + ChoiceR.Height * 0.5f), 0.f, 0.5f, Better);
					RY += 34.f * Scale;
				}
			}
			else if (Db->CanRaiseSoul(*Inst))
			{
				const FOutpostInvRect RaiseR{ RX, RY, RW, 34.f * Scale };
				CachedButtons.Add({ Win.WindowKey, TEXT("RaiseSoul"), Inst->InstanceId, 0, RaiseR });
				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, RaiseR.Left, RaiseR.Top, RaiseR.Width, RaiseR.Height, FLinearColor(0.29f, 0.22f, 0.11f, 1.f));
				AppendRectOutline(T, RaiseR.Left, RaiseR.Top, RaiseR.Width, RaiseR.Height, 1.8f * Scale, Gold);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("RaiseSoul"), TEXT("Raise soul")).ToString(),
					FontBody, FVector2f(RaiseR.Left + RW * 0.5f, RaiseR.Top + RaiseR.Height * 0.5f), 0.5f, 0.5f, Gold);
				RY += 42.f * Scale;
			}
		}

		// Modding section: 4 weapon slots (Sight, Magazine, Charm, Seal) OR Armor permanent mod slots (1/2/3 by rarity)
		if (IsWeaponCategory(Def->Category))
		{
			static const EOutpostWeaponAttachSlot SlotOrder[4] = {
				EOutpostWeaponAttachSlot::Sight,
				EOutpostWeaponAttachSlot::Magazine,
				EOutpostWeaponAttachSlot::Charm,
				EOutpostWeaponAttachSlot::Seal,
			};
			const float TabW = (RW - 12.f * Scale) / 4.f;
			const float TabH = 30.f * Scale;
			ScratchVerts.Reset();
			ScratchIndices.Reset();
			for (int32 s = 0; s < 4; ++s)
			{
				const EOutpostWeaponAttachSlot Sl = SlotOrder[s];
				const FOutpostInvRect SR{ RX + s * (TabW + 4.f * Scale), RY, TabW, TabH };
				CachedButtons.Add({ Win.WindowKey, TEXT("SelectAttachSlot"), static_cast<int64>(Sl), 0, SR });
				const bool bSel = (SelectedAttachSlot == Sl);
				AppendRectVerts(T, SR.Left, SR.Top, SR.Width, SR.Height, bSel ? FLinearColor(0.26f, 0.20f, 0.11f, 1.f) : SlotBg);
				AppendRectOutline(T, SR.Left, SR.Top, SR.Width, SR.Height, 1.4f * Scale, bSel ? Gold : Border);
			}
			FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
			for (int32 s = 0; s < 4; ++s)
			{
				const EOutpostWeaponAttachSlot Sl = SlotOrder[s];
				const float TX = RX + s * (TabW + 4.f * Scale) + TabW * 0.5f;
				DrawTextAligned(Geom, OutDrawElements, LayerId,
					OutpostInventoryUiRules::GetLocalizedText(AttachSlotLabelKey(Sl), TEXT("Slot")).ToString(),
					FontSmall, FVector2f(TX, RY + TabH * 0.5f), 0.5f, 0.5f, SelectedAttachSlot == Sl ? Gold : Ink);
			}
			LayerId++;
			RY += TabH + 10.f * Scale;

			const FOutpostAttachedPart* CurPart = Inst->FindAttachment(SelectedAttachSlot);
			const bool bIsSeal = (SelectedAttachSlot == EOutpostWeaponAttachSlot::Seal);
			if (CurPart)
			{
				const FOutpostItemDef* PDef = Db->FindItem(CurPart->PartDefId);
				DrawTextAligned(Geom, OutDrawElements, LayerId++, PDef ? PDef->Name : CurPart->PartDefId.ToString(), FontBody, FVector2f(RX, RY), 0.f, 0.f, Ink);
				if (!bIsSeal)
				{
					const FOutpostInvRect DetR{ RX + RW - 104.f * Scale, RY - 4.f * Scale, 104.f * Scale, 28.f * Scale };
					CachedButtons.Add({ Win.WindowKey, TEXT("DetachPart"), Inst->InstanceId, static_cast<int64>(SelectedAttachSlot), DetR });
					ScratchVerts.Reset();
					ScratchIndices.Reset();
					AppendRectVerts(T, DetR.Left, DetR.Top, DetR.Width, DetR.Height, SlotBg);
					AppendRectOutline(T, DetR.Left, DetR.Top, DetR.Width, DetR.Height, 1.3f * Scale, Border);
					FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
					DrawTextAligned(Geom, OutDrawElements, LayerId++,
						OutpostInventoryUiRules::GetLocalizedText(TEXT("AttachDetach"), TEXT("Remove")).ToString(),
						FontSmall, FVector2f(DetR.Left + DetR.Width * 0.5f, DetR.Top + DetR.Height * 0.5f), 0.5f, 0.5f, Ink);
				}
				else
				{
					DrawTextAligned(Geom, OutDrawElements, LayerId++,
						OutpostInventoryUiRules::GetLocalizedText(TEXT("PermanentWarning"), TEXT("Permanent — cannot be removed")).ToString(),
						FontSmall, FVector2f(RX, RY + 22.f * Scale), 0.f, 0.f, Worse);
					RY += 20.f * Scale;
				}
				RY += 32.f * Scale;
			}
			else
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("AttachEmpty"), TEXT("Empty")).ToString(), FontSmall, FVector2f(RX, RY), 0.f, 0.f, Dim);
				RY += 24.f * Scale;
			}

			// Compatible parts in bag for SelectedAttachSlot
			int32 ShownParts = 0;
			for (const FOutpostItemInstance& Cand : Inv->GetBagItems())
			{
				if (RY + 34.f * Scale > Body.Bottom() || ShownParts >= 6) { break; }
				const FOutpostItemDef* CDef = Db->FindItem(Cand.DefId);
				if (!CDef || CDef->Category != EOutpostItemCategory::WeaponAttachment || CDef->AttachSlot != SelectedAttachSlot) { continue; }
				if (!CDef->CompatibleWeapons.IsEmpty()
					&& !CDef->CompatibleWeapons.Contains(Def->WeaponFamily)
					&& !CDef->CompatibleWeapons.Contains(Def->Id))
				{
					continue;
				}
				if (bIsSeal && CurPart) { continue; } // Seal already permanently applied

				const FOutpostInvRect RowR{ RX, RY, RW, 32.f * Scale };
				const bool bHoldingThis = (HoldInstall.bHolding && HoldInstall.TargetItemId == Inst->InstanceId && HoldInstall.PartItemId == Cand.InstanceId);
				CachedButtons.Add({ Win.WindowKey, bIsSeal ? TEXT("HoldInstall") : TEXT("AttachRemovable"), Inst->InstanceId, Cand.InstanceId, RowR });

				ScratchVerts.Reset();
				ScratchIndices.Reset();
				AppendRectVerts(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, SlotBg);
				if (bHoldingThis)
				{
					AppendRectVerts(T, RowR.Left, RowR.Top, RowR.Width * HoldInstall.Progress(), RowR.Height, FLinearColor(0.85f, 0.52f, 0.16f, 0.55f));
				}
				AppendRectOutline(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, 1.3f * Scale, bIsSeal ? Worse : Border);
				FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

				DrawTextAligned(Geom, OutDrawElements, LayerId, CDef->Name, FontSmall, FVector2f(RowR.Left + 8.f * Scale, RowR.Top + RowR.Height * 0.5f), 0.f, 0.5f, Ink);
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostInventoryUiRules::GetLocalizedText(bIsSeal ? TEXT("HoldToInstall") : TEXT("AttachPutOn"), bIsSeal ? TEXT("Hold to install") : TEXT("Attach")).ToString(),
					FontSmall, FVector2f(RowR.Right() - 8.f * Scale, RowR.Top + RowR.Height * 0.5f), 1.f, 0.5f, bIsSeal ? Gold : Better);
				RY += 36.f * Scale;
				++ShownParts;
			}
		}
		else if (IsArmorCategory(Def->Category))
		{
			const int32 MaxMods = Db->GetArmorModSlotCount(*Inst);
			DrawTextAligned(Geom, OutDrawElements, LayerId++,
				FString::Printf(TEXT("%s (%d / %d)"), *OutpostInventoryUiRules::GetLocalizedText(TEXT("ArmorModsHeading"), TEXT("Permanent mods")).ToString(), Inst->InstalledArmorMods.Num(), MaxMods),
				FontSub, FVector2f(RX, RY), 0.f, 0.f, Gold);
			RY += 26.f * Scale;

			for (const FName ModId : Inst->InstalledArmorMods)
			{
				const FOutpostItemDef* MDef = Db->FindItem(ModId);
				DrawTextAligned(Geom, OutDrawElements, LayerId++, FString::Printf(TEXT("• %s"), *(MDef ? MDef->Name : ModId.ToString())), FontSmall, FVector2f(RX, RY), 0.f, 0.f, Ink);
				RY += 22.f * Scale;
			}
			RY += 6.f * Scale;

			if (Inst->InstalledArmorMods.Num() < MaxMods)
			{
				DrawTextAligned(Geom, OutDrawElements, LayerId++,
					OutpostInventoryUiRules::GetLocalizedText(TEXT("PermanentWarning"), TEXT("Permanent — cannot be removed")).ToString(),
					FontSmall, FVector2f(RX, RY), 0.f, 0.f, Worse);
				RY += 22.f * Scale;

				for (const FOutpostItemInstance& Cand : Inv->GetBagItems())
				{
					if (RY + 34.f * Scale > Body.Bottom()) { break; }
					const FOutpostItemDef* CDef = Db->FindItem(Cand.DefId);
					if (!CDef || CDef->Category != EOutpostItemCategory::ArmorMod) { continue; }
					if (CDef->TargetArmorCategory != Def->Category) { continue; }

					const FOutpostInvRect RowR{ RX, RY, RW, 32.f * Scale };
					const bool bHoldingThis = (HoldInstall.bHolding && HoldInstall.TargetItemId == Inst->InstanceId && HoldInstall.PartItemId == Cand.InstanceId);
					CachedButtons.Add({ Win.WindowKey, TEXT("HoldInstall"), Inst->InstanceId, Cand.InstanceId, RowR });

					ScratchVerts.Reset();
					ScratchIndices.Reset();
					AppendRectVerts(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, SlotBg);
					if (bHoldingThis)
					{
						AppendRectVerts(T, RowR.Left, RowR.Top, RowR.Width * HoldInstall.Progress(), RowR.Height, FLinearColor(0.85f, 0.52f, 0.16f, 0.55f));
					}
					AppendRectOutline(T, RowR.Left, RowR.Top, RowR.Width, RowR.Height, 1.3f * Scale, Worse);
					FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

					DrawTextAligned(Geom, OutDrawElements, LayerId, CDef->Name, FontSmall, FVector2f(RowR.Left + 8.f * Scale, RowR.Top + RowR.Height * 0.5f), 0.f, 0.5f, Ink);
					DrawTextAligned(Geom, OutDrawElements, LayerId++,
						OutpostInventoryUiRules::GetLocalizedText(TEXT("HoldToInstall"), TEXT("Hold to install")).ToString(),
						FontSmall, FVector2f(RowR.Right() - 8.f * Scale, RowR.Top + RowR.Height * 0.5f), 1.f, 0.5f, Gold);
					RY += 36.f * Scale;
				}
			}
		}

		return LayerId;
	}

	int32 PaintDragGhost(
		const FGeometry&,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle,
		FSlateRenderer* Renderer) const
	{
		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		const FOutpostItemInstance* Inst = Inv ? Inv->FindItemById(GridGrab.ItemInstanceId) : nullptr;
		const FOutpostItemDef* Def = (Inst && Db) ? Db->FindItem(Inst->DefId) : nullptr;
		if (!Inst || !Def) { return LayerId; }

		const float Cell = 44.f * Scale;
		const float W = GridGrab.EffectiveWidth() * Cell;
		const float H = GridGrab.EffectiveHeight() * Cell;
		const FOutpostInvRect GhostR{ LastPointerPos.X - W * 0.5f, LastPointerPos.Y - H * 0.5f, W, H };
		const EOutpostRarity Rarity = Db->GetDisplayedRarity(*Inst);
		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, GhostR.Left, GhostR.Top, GhostR.Width, GhostR.Height, FLinearColor(0.08f, 0.07f, 0.06f, 0.78f));
		AppendRectOutline(T, GhostR.Left, GhostR.Top, GhostR.Width, GhostR.Height, 2.f * Scale, RarityColor(ConfigPtr->Colors, Rarity));
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);
		return PaintItemVisual(T, OutDrawElements, LayerId, GhostR, *Def, Rarity, GridGrab.bTargetRotated, Scale, Sub, WhiteHandle, Renderer);
	}

	int32 PaintComparisonTooltip(
		const FGeometry& Geom,
		const FSlateRenderTransform& T,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FVector2f& ViewSize,
		float Scale,
		const UOutpostInventoryUiSubsystem* Sub,
		const FSlateResourceHandle& WhiteHandle) const
	{
		const UOutpostInventoryComponent* Inv = Sub->GetInventory();
		const UOutpostItemDatabase* Db = Sub->GetDatabase();
		if (!Inv || !Db) { return LayerId; }
		EOutpostEquipSlot EqSlot = EOutpostEquipSlot::None;
		const FOutpostItemInstance* Inst = Inv->FindItemById(HoveredItemId, &EqSlot);
		const FOutpostItemDef* Def = Inst ? Db->FindItem(Inst->DefId) : nullptr;
		if (!Inst || !Def) { return LayerId; }

		const FOutpostInvColorsConfig& C = ConfigPtr->Colors;
		const EOutpostRarity Rarity = Db->GetDisplayedRarity(*Inst);
		const FOutpostComputedStats MyStats = Db->ComputeItemStats(*Inst);

		// Compare against currently equipped item in matching slot when hovering a bag item
		const FOutpostItemInstance* Compared = nullptr;
		if (EqSlot == EOutpostEquipSlot::None)
		{
			const EOutpostEquipSlot MatchSlot = DefaultEquipSlotForCategory(Def->Category, Inv->GetActiveWeaponSet());
			if (MatchSlot != EOutpostEquipSlot::None) { Compared = Inv->GetEquippedItem(MatchSlot); }
		}
		const FOutpostComputedStats CmpStats = Compared ? Db->ComputeItemStats(*Compared) : FOutpostComputedStats();

		const float CardW = 280.f * Scale;
		const float CardH = (76.f + FMath::Min(6, MyStats.Values.Num()) * 22.f) * Scale;
		float CX = LastPointerPos.X + 18.f * Scale;
		float CY = LastPointerPos.Y + 18.f * Scale;
		if (CX + CardW > ViewSize.X - 10.f) { CX = LastPointerPos.X - CardW - 14.f * Scale; }
		if (CY + CardH > ViewSize.Y - 10.f) { CY = ViewSize.Y - CardH - 10.f; }

		ScratchVerts.Reset();
		ScratchIndices.Reset();
		AppendRectVerts(T, CX, CY, CardW, CardH, FLinearColor(0.045f, 0.041f, 0.037f, 0.96f));
		AppendRectOutline(T, CX, CY, CardW, CardH, 1.8f * Scale, RarityColor(C, Rarity));
		FlushCustomVerts(OutDrawElements, LayerId++, WhiteHandle);

		const FLinearColor Ink = FOutpostInvColorsConfig::ToLinear(C.Ink, FLinearColor::White);
		const FLinearColor Dim = FOutpostInvColorsConfig::ToLinear(C.Dim, FLinearColor(0.7f, 0.66f, 0.57f, 1.f));
		const FLinearColor Better = FOutpostInvColorsConfig::ToLinear(C.Better, FLinearColor(0.45f, 0.88f, 0.54f, 1.f));
		const FLinearColor Worse = FOutpostInvColorsConfig::ToLinear(C.Worse, FLinearColor(1.f, 0.46f, 0.37f, 1.f));

		float Y = CY + 10.f * Scale;
		DrawTextAligned(Geom, OutDrawElements, LayerId, Inst->CustomName.IsEmpty() ? Def->Name : Inst->CustomName,
			FontSub, FVector2f(CX + 12.f * Scale, Y), 0.f, 0.f, RarityColor(C, Rarity));
		Y += 24.f * Scale;
		DrawTextAligned(Geom, OutDrawElements, LayerId,
			FString::Printf(TEXT("Lv %d · %s"), Inst->Level, *OutpostInventoryUiRules::GetLocalizedText(RarityLabelKey(Rarity), TEXT("Gray")).ToString()),
			FontSmall, FVector2f(CX + 12.f * Scale, Y), 0.f, 0.f, Dim);
		Y += 22.f * Scale;

		int32 Count = 0;
		for (const TPair<FName, float>& P : MyStats.Values)
		{
			if (Count >= 6) { break; }
			DrawTextAligned(Geom, OutDrawElements, LayerId, StatLabel(P.Key), FontSmall, FVector2f(CX + 12.f * Scale, Y), 0.f, 0.f, Dim);
			FString ValStr = FString::Printf(TEXT("%.1f"), P.Value);
			FLinearColor ValCol = Ink;
			if (Compared)
			{
				const float Diff = P.Value - CmpStats.Get(P.Key);
				if (FMath::Abs(Diff) > 0.05f)
				{
					const bool bGood = IsLowerBetterStat(P.Key) ? (Diff < 0.f) : (Diff > 0.f);
					ValStr += FString::Printf(TEXT(" (%+.1f)"), Diff);
					ValCol = bGood ? Better : Worse;
				}
			}
			DrawTextAligned(Geom, OutDrawElements, LayerId, ValStr, FontSmall, FVector2f(CX + CardW - 12.f * Scale, Y), 1.f, 0.f, ValCol);
			Y += 22.f * Scale;
			++Count;
		}
		return LayerId + 1;
	}

	TWeakObjectPtr<UOutpostInventoryUiSubsystem> OwnerPtr;
	const FOutpostInventoryUiConfig* ConfigPtr = nullptr;
	const FOutpostHudConfig* HudConfigPtr = nullptr;

	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;

	TArray<FOpenWindowRecord> OpenWindows;
	FString FocusedWindowKey;
	FString DraggingWindowKey;
	FVector2f WindowDragOffset = FVector2f::ZeroVector;

	EOutpostBagFilterTab ActiveBagTab = EOutpostBagFilterTab::All;
	EOutpostEquipSlot ActiveEquipSlotFilter = EOutpostEquipSlot::None;
	FString SearchQuery;
	bool bSearchFocused = false;

	FOutpostGridGrabState GridGrab;
	TArray<FOutpostPendingUiMove> PendingMoves;
	FString OpNoticeText;
	double OpNoticeExpireTime = 0.0;
	bool bMouseDraggingItem = false;
	int64 HoveredItemId = 0;

	int64 InspectedItemId = 0;
	float InspectYaw = 18.f;
	float InspectPitch = 6.f;
	float InspectZoom = 1.f;
	bool bInspectAimView = false;
	bool bDraggingInspectOrbit = false;
	FVector2f InspectDragLastPos = FVector2f::ZeroVector;
	bool bInspectRenderDirty = false;
	EOutpostWeaponAttachSlot SelectedAttachSlot = EOutpostWeaponAttachSlot::Sight;
	int32 SelectedArmorModIdx = 0;
	int32 InspectFocusZone = 0;
	int32 InspectFocusIndex = 0;
	FOutpostHoldConfirmState HoldInstall;

	int32 CharFocusSlotIndex = 0;
	int32 GridCursorX = 0;
	int32 GridCursorY = 0;
	float PadLeftX = 0.f;
	float PadLeftY = 0.f;
	float PadRightX = 0.f;
	float PadRightY = 0.f;
	float PadLT = 0.f;
	float PadRT = 0.f;
	EInvNavDir HeldPadDir = EInvNavDir::None;
	double NextPadRepeatTime = 0.0;

	mutable FVector2f LastViewportSize = FVector2f(1920.f, 1080.f);
	mutable FVector2f LastPointerPos = FVector2f::ZeroVector;
	mutable float CachedFontScale = -1.f;
	mutable FSlateFontInfo FontTitle;
	mutable FSlateFontInfo FontSub;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontSmall;

	mutable TArray<FCachedWinChrome> CachedWindowChromes;
	mutable TArray<FCachedButton> CachedButtons;
	mutable TArray<FCachedEquipSlotHit> CachedEquipSlotHits;
	mutable TArray<FCachedItemHit> CachedItemHits;
	mutable TArray<FCachedGridPanel> CachedGridPanels;
	mutable FOutpostInvRect CachedInspectStageRect;

	mutable TArray<FSlateVertex> ScratchVerts;
	mutable TArray<SlateIndex> ScratchIndices;
};

// ---------------------------------------------------------------------------
// UOutpostInventoryUiSubsystem
// ---------------------------------------------------------------------------

UOutpostInventoryUiSubsystem* UOutpostInventoryUiSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostInventoryUiSubsystem>() : nullptr;
}

void UOutpostInventoryUiSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostItemDatabase>();
	Collection.InitializeDependency<UOutpostSettings>();

	FString Err;
	if (!OutpostInventoryUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/inventory_ui.json"), Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost inventory ui: %s (using defaults)"), *Err);
	}
	OutpostInventoryUiRules::RegisterLocalization(Config);

	FString HudErr;
	OutpostHudLayout::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/hud.json"), HudConfig, &HudErr);

	FString LayoutErr;
	OutpostInventoryUiRules::LoadWindowLayoutFromFile(OutpostInventoryUiRules::GetDefaultWindowLayoutPath(), SavedLayout, &LayoutErr);

	LoadResources();

	if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
	{
		InputProcessor = MakeShared<FOutpostInventoryInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 1);
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UOutpostInventoryUiSubsystem::OnApplicationActivationChanged);
	}
	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostInventoryUiSubsystem::OnWorldBeginTearDown);
}

void UOutpostInventoryUiSubsystem::Deinitialize()
{
	UnbindRouterBagAction();
	ReleaseInputLock();
	UnbindInventoryEvents();
	DeactivateInspectStage();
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
	RemoveWidget();
	LoadedTextures.Reset();
	ItemArtBrushes.Reset();
	ItemMeshPaths.Reset();
	Super::Deinitialize();
}

void UOutpostInventoryUiSubsystem::LoadResources()
{
	LoadedTextures.Reset();
	ItemArtBrushes.Reset();
	ItemMeshPaths.Reset();

	for (const FOutpostInvMeshMapEntry& M : Config.ItemMeshes)
	{
		if (!M.DefId.IsEmpty() && !M.MeshAssetPath.IsEmpty())
		{
			ItemMeshPaths.Add(FName(*M.DefId), M.MeshAssetPath);
		}
	}

	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}

	TMap<FString, FSlateBrush> PathCache;
	auto LoadBrush = [this, &PathCache](const FString& RelPath, FSlateBrush& OutBrush)
	{
		OutBrush = FSlateBrush();
		if (RelPath.IsEmpty()) { return; }
		if (const FSlateBrush* Cached = PathCache.Find(RelPath))
		{
			OutBrush = *Cached;
			return;
		}
		const FString FullPath = FPaths::ProjectContentDir() / RelPath;
		if (!IFileManager::Get().FileExists(*FullPath)) { return; }
		UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath);
		if (!Tex) { return; }
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
		Tex->SRGB = true;
		Tex->UpdateResource();
		LoadedTextures.Add(Tex);

		OutBrush.DrawAs = ESlateBrushDrawType::Image;
		OutBrush.Tiling = ESlateBrushTileType::NoTile;
		OutBrush.SetResourceObject(Tex);
		OutBrush.SetImageSize(FVector2f(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY())));
		PathCache.Add(RelPath, OutBrush);
	};

	LoadBrush(Config.StageBackgroundImage, StageBgBrush);
	LoadBrush(Config.BagClothImage, BagClothBrush);
	for (const FOutpostInvImageMapEntry& Entry : Config.ItemImages)
	{
		if (Entry.DefId.IsEmpty() || Entry.ImagePath.IsEmpty()) { continue; }
		FSlateBrush Brush;
		LoadBrush(Entry.ImagePath, Brush);
		if (Brush.GetResourceObject())
		{
			ItemArtBrushes.Add(FName(*Entry.DefId), Brush);
		}
	}
}

void UOutpostInventoryUiSubsystem::EnsureWidgetAttached()
{
	if (InventoryWidget.IsValid() || !FSlateApplication::IsInitialized()) { return; }
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	UGameViewportClient* ViewportClient = World->GetGameViewport();
	if (!ViewportClient && !GIsAutomationTesting) { return; }

	InventoryWidget = SNew(SOutpostInventoryWidget)
		.OwnerSubsystem(this)
		.Config(&Config)
		.HudConfig(&HudConfig);
	// ZOrder 35 places floating inventory windows cleanly above combat HUD/Map (10) and below Escape/Main Menu (50).
	if (ViewportClient)
	{
		ViewportClient->AddViewportWidgetContent(InventoryWidget.ToSharedRef(), 35);
	}
}

void UOutpostInventoryUiSubsystem::RemoveWidget()
{
	if (!InventoryWidget.IsValid()) { return; }
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			if (UGameViewportClient* ViewportClient = World->GetGameViewport())
			{
				ViewportClient->RemoveViewportWidgetContent(InventoryWidget.ToSharedRef());
			}
		}
	}
	InventoryWidget.Reset();
}

const UOutpostItemDatabase* UOutpostInventoryUiSubsystem::GetDatabase() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UOutpostItemDatabase>() : nullptr;
}

UOutpostInventoryComponent* UOutpostInventoryUiSubsystem::GetInventory() const
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC) { return nullptr; }
	// Primary authoritative home: AOutpostPlayerState (survives character death and respawn).
	if (UOutpostInventoryComponent* FromPlayerState = AOutpostPlayerState::FindInventory(PC))
	{
		return FromPlayerState;
	}
	return PC->FindComponentByClass<UOutpostInventoryComponent>();
}

void UOutpostInventoryUiSubsystem::BindInventoryEventsIfNeeded()
{
	UOutpostInventoryComponent* Inv = GetInventory();
	if (Inv == BoundInventory.Get()) { return; }
	UnbindInventoryEvents();
	if (!Inv) { return; }
	BoundInventory = Inv;
	InventoryChangedHandle = Inv->OnInventoryChanged().AddUObject(this, &UOutpostInventoryUiSubsystem::HandleInventoryChanged);
	SoulReadyHandle = Inv->OnSoulReadyChanged().AddUObject(this, &UOutpostInventoryUiSubsystem::HandleSoulReadyChanged);
	InventoryOpCompletedHandle = Inv->OnInventoryOpCompleted().AddUObject(this, &UOutpostInventoryUiSubsystem::HandleInventoryOpCompleted);
}

void UOutpostInventoryUiSubsystem::UnbindInventoryEvents()
{
	if (UOutpostInventoryComponent* Inv = BoundInventory.Get())
	{
		if (InventoryChangedHandle.IsValid()) { Inv->OnInventoryChanged().Remove(InventoryChangedHandle); }
		if (SoulReadyHandle.IsValid()) { Inv->OnSoulReadyChanged().Remove(SoulReadyHandle); }
		if (InventoryOpCompletedHandle.IsValid()) { Inv->OnInventoryOpCompleted().Remove(InventoryOpCompletedHandle); }
	}
	InventoryChangedHandle.Reset();
	SoulReadyHandle.Reset();
	InventoryOpCompletedHandle.Reset();
	BoundInventory.Reset();
}

void UOutpostInventoryUiSubsystem::HandleInventoryChanged(uint32 TransactionSeq)
{
	if (InventoryWidget.IsValid())
	{
		InventoryWidget->OnInventoryChanged(TransactionSeq);
	}
}

void UOutpostInventoryUiSubsystem::HandleSoulReadyChanged(int64, bool)
{
	// UI reads HasAnyItemReadyToRaiseSoul() & CanRaiseSoul() live on paint.
}

void UOutpostInventoryUiSubsystem::HandleInventoryOpCompleted(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 ServerTransactionSeq)
{
	if (InventoryWidget.IsValid())
	{
		InventoryWidget->OnInventoryOpCompleted(ClientRequestId, Result, ServerTransactionSeq);
	}
}

const FSlateBrush* UOutpostInventoryUiSubsystem::FindItemArtBrush(FName DefId) const
{
	return ItemArtBrushes.Find(DefId);
}

bool UOutpostInventoryUiSubsystem::SyncInspectStage(FName DefId, float YawDeg, float PitchDeg, float ZoomFactor, bool bAimPreview)
{
	const FString* MeshPath = ItemMeshPaths.Find(DefId);
	if (!MeshPath || MeshPath->IsEmpty())
	{
		DeactivateInspectStage();
		return false;
	}

	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld() || IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		DeactivateInspectStage();
		return false;
	}

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, **MeshPath);
	if (!Mesh)
	{
		DeactivateInspectStage();
		return false;
	}

	AOutpostInspectStageActor* Stage = InspectStageActor.Get();
	if (!Stage)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = World->SpawnActor<AOutpostInspectStageActor>(FVector(0.f, 0.f, -50000.f), FRotator::ZeroRotator, Params);
		if (!Stage)
		{
			DeactivateInspectStage();
			return false;
		}
		Stage->ConfigureRenderTarget(512);
		InspectStageActor = Stage;
	}

	if (LastInspectMeshDefId != DefId || !Stage->HasActiveMesh())
	{
		Stage->SetInspectedMesh(Mesh);
		LastInspectMeshDefId = DefId;
	}
	Stage->SetStageActive(true);
	Stage->SetOrbitAndZoom(YawDeg, PitchDeg, ZoomFactor, bAimPreview);
	Stage->CaptureNowIfActive();

	if (UTextureRenderTarget2D* RT = Stage->GetRenderTarget())
	{
		Inspect3DBrush.DrawAs = ESlateBrushDrawType::Image;
		Inspect3DBrush.Tiling = ESlateBrushTileType::NoTile;
		Inspect3DBrush.SetResourceObject(RT);
		Inspect3DBrush.SetImageSize(FVector2f(static_cast<float>(RT->SizeX), static_cast<float>(RT->SizeY)));
		bInspect3DAvailable = true;
		return true;
	}
	bInspect3DAvailable = false;
	return false;
}

void UOutpostInventoryUiSubsystem::DeactivateInspectStage()
{
	bInspect3DAvailable = false;
	LastInspectMeshDefId = NAME_None;
	if (AOutpostInspectStageActor* Stage = InspectStageActor.Get())
	{
		Stage->SetStageActive(false);
	}
}

void UOutpostInventoryUiSubsystem::SaveWindowPosition(const FString& WindowKey, float NormX, float NormY)
{
	bool bUpdated = false;
	for (FOutpostSavedWindowPos& P : SavedLayout.Positions)
	{
		if (P.WindowKey == WindowKey)
		{
			P.NormX = FMath::Clamp(NormX, 0.f, 0.95f);
			P.NormY = FMath::Clamp(NormY, 0.f, 0.95f);
			bUpdated = true;
			break;
		}
	}
	if (!bUpdated)
	{
		SavedLayout.Positions.Add({ WindowKey, FMath::Clamp(NormX, 0.f, 0.95f), FMath::Clamp(NormY, 0.f, 0.95f) });
	}
	OutpostInventoryUiRules::SaveWindowLayoutToFile(SavedLayout, OutpostInventoryUiRules::GetDefaultWindowLayoutPath());
}

bool UOutpostInventoryUiSubsystem::FindSavedWindowPosition(const FString& WindowKey, float& OutNormX, float& OutNormY) const
{
	for (const FOutpostSavedWindowPos& P : SavedLayout.Positions)
	{
		if (P.WindowKey == WindowKey)
		{
			OutNormX = P.NormX;
			OutNormY = P.NormY;
			return true;
		}
	}
	return false;
}

bool UOutpostInventoryUiSubsystem::IsAnyWindowOpen() const
{
	return InventoryWidget.IsValid() && InventoryWidget->IsAnyWindowOpen();
}

bool UOutpostInventoryUiSubsystem::IsWindowOpen(EOutpostInvWindowKind Kind) const
{
	return InventoryWidget.IsValid() && InventoryWidget->IsWindowOpen(Kind);
}

bool UOutpostInventoryUiSubsystem::IsBoxWindowOpen(int64 BoxInstanceId) const
{
	return InventoryWidget.IsValid() && InventoryWidget->IsBoxWindowOpen(BoxInstanceId);
}

void UOutpostInventoryUiSubsystem::ToggleCharacterWindow()
{
	EnsureWidgetAttached();
	BindInventoryEventsIfNeeded();
	if (!InventoryWidget.IsValid()) { return; }
	if (InventoryWidget->IsWindowOpen(EOutpostInvWindowKind::Character))
	{
		InventoryWidget->CloseWindowByKey(MakeWindowKey(EOutpostInvWindowKind::Character));
	}
	else
	{
		InventoryWidget->OpenOrFocusWindow(EOutpostInvWindowKind::Character);
	}
	UpdateInputMode();
}

void UOutpostInventoryUiSubsystem::ToggleBagWindow()
{
	EnsureWidgetAttached();
	BindInventoryEventsIfNeeded();
	if (!InventoryWidget.IsValid()) { return; }
	if (InventoryWidget->IsWindowOpen(EOutpostInvWindowKind::Bag))
	{
		InventoryWidget->CloseWindowByKey(MakeWindowKey(EOutpostInvWindowKind::Bag));
	}
	else
	{
		InventoryWidget->OpenOrFocusWindow(EOutpostInvWindowKind::Bag);
	}
	UpdateInputMode();
}

void UOutpostInventoryUiSubsystem::OpenInspectForItem(int64 ItemInstanceId)
{
	if (ItemInstanceId <= 0) { return; }
	EnsureWidgetAttached();
	BindInventoryEventsIfNeeded();
	if (!InventoryWidget.IsValid()) { return; }
	InventoryWidget->OpenInspectItem(ItemInstanceId);
	UpdateInputMode();
}

void UOutpostInventoryUiSubsystem::ToggleInspectActiveWeapon()
{
	EnsureWidgetAttached();
	BindInventoryEventsIfNeeded();
	if (!InventoryWidget.IsValid()) { return; }
	if (InventoryWidget->IsWindowOpen(EOutpostInvWindowKind::Inspect))
	{
		InventoryWidget->CloseWindowByKey(MakeWindowKey(EOutpostInvWindowKind::Inspect));
		UpdateInputMode();
		return;
	}
	if (UOutpostInventoryComponent* Inv = GetInventory())
	{
		const FOutpostItemInstance* Main = Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		if (!Main) { Main = Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet()); }
		if (Main)
		{
			OpenInspectForItem(Main->InstanceId);
		}
	}
}

void UOutpostInventoryUiSubsystem::OpenOrFocusBoxWindow(int64 BoxInstanceId)
{
	if (BoxInstanceId <= 0) { return; }
	EnsureWidgetAttached();
	BindInventoryEventsIfNeeded();
	if (!InventoryWidget.IsValid()) { return; }
	InventoryWidget->OpenOrFocusWindow(EOutpostInvWindowKind::Box, BoxInstanceId);
	UpdateInputMode();
}

void UOutpostInventoryUiSubsystem::CloseBoxWindow(int64 BoxInstanceId)
{
	if (InventoryWidget.IsValid())
	{
		InventoryWidget->CloseWindowByKey(MakeWindowKey(EOutpostInvWindowKind::Box, BoxInstanceId));
		UpdateInputMode();
	}
}

bool UOutpostInventoryUiSubsystem::CloseTopmostWindow()
{
	if (!InventoryWidget.IsValid()) { return false; }
	const bool bClosed = InventoryWidget->CloseTopmostWindow();
	UpdateInputMode();
	return bClosed;
}

void UOutpostInventoryUiSubsystem::CloseAllWindows()
{
	if (InventoryWidget.IsValid())
	{
		InventoryWidget->CloseAllWindows();
	}
	UpdateInputMode();
}

void UOutpostInventoryUiSubsystem::ReleaseInputLock()
{
	if (!bInputLockApplied) { return; }
	bInputLockApplied = false;
	if (APlayerController* PC = LockedPC.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	LockedPC.Reset();
}

TSharedPtr<SWidget> UOutpostInventoryUiSubsystem::GetFocusWidget() const
{
	return InventoryWidget;
}

void UOutpostInventoryUiSubsystem::UpdateInputMode()
{
	// Delegate focus/cursor ownership to the unified UI stack so closing Bag never steals the cursor from an Ending screen or Menu.
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this))
	{
		if (IsAnyWindowOpen())
		{
			OnResetGameplayInput.Broadcast();
			Menu->PushUiLayer(EOutpostUiLayer::Inventory);
		}
		else
		{
			ReleaseInputLock();
			Menu->PopUiLayer(EOutpostUiLayer::Inventory);
		}
		return;
	}
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		if (!IsAnyWindowOpen()) { ReleaseInputLock(); }
		return;
	}
	if (!IsAnyWindowOpen())
	{
		ReleaseInputLock();
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(false);
		return;
	}
	OnResetGameplayInput.Broadcast();
	if (!bInputLockApplied || LockedPC.Get() != PC)
	{
		ReleaseInputLock();
		PC->FlushPressedKeys();
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		LockedPC = PC;
		bInputLockApplied = true;
	}
	FInputModeUIOnly Mode;
	if (InventoryWidget.IsValid())
	{
		Mode.SetWidgetToFocus(InventoryWidget);
	}
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	if (InventoryWidget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(InventoryWidget, EFocusCause::SetDirectly);
	}
}

void UOutpostInventoryUiSubsystem::OnApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive && InventoryWidget.IsValid())
	{
		InventoryWidget->ResetTransientState();
	}
}

void UOutpostInventoryUiSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	OnResetGameplayInput.Broadcast();
	ReleaseInputLock();
	UnbindInventoryEvents();
	DeactivateInspectStage();
	InspectStageActor.Reset();
	RemoveWidget();
}

bool UOutpostInventoryUiSubsystem::HandlePreKeyDown(const FKeyEvent& KeyEvent)
{
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this); Menu && Menu->IsMenuOpen())
	{
		return false;
	}
	if (!InventoryWidget.IsValid())
	{
		EnsureWidgetAttached();
	}
	return InventoryWidget.IsValid() ? InventoryWidget->ProcessPreKeyDown(KeyEvent) : false;
}

bool UOutpostInventoryUiSubsystem::HandlePreKeyUp(const FKeyEvent& KeyEvent)
{
	return (IsAnyWindowOpen() && InventoryWidget.IsValid()) ? InventoryWidget->ProcessPreKeyUp(KeyEvent) : false;
}

bool UOutpostInventoryUiSubsystem::HandlePreAnalog(const FAnalogInputEvent& AnalogEvent)
{
	return (IsAnyWindowOpen() && InventoryWidget.IsValid()) ? InventoryWidget->ProcessPreAnalog(AnalogEvent) : false;
}

bool UOutpostInventoryUiSubsystem::HandlePreMouseDown(const FPointerEvent& MouseEvent)
{
	return (IsAnyWindowOpen() && InventoryWidget.IsValid()) ? InventoryWidget->ProcessPreMouseDown(MouseEvent) : false;
}

bool UOutpostInventoryUiSubsystem::HandlePreMouseUp(const FPointerEvent& MouseEvent)
{
	return (IsAnyWindowOpen() && InventoryWidget.IsValid()) ? InventoryWidget->ProcessPreMouseUp(MouseEvent) : false;
}

void UOutpostInventoryUiSubsystem::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld()) { return; }

	BindRouterBagActionIfNeeded();
	BindInventoryEventsIfNeeded();
	if (InventoryWidget.IsValid() && InventoryWidget->IsAnyWindowOpen())
	{
		InventoryWidget->StepTick(DeltaTime);
	}
}

void UOutpostInventoryUiSubsystem::BindRouterBagActionIfNeeded()
{
	if (RouterBagHandle.IsValid())
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostInputRouter* Router = GI->GetSubsystem<UOutpostInputRouter>())
		{
			RouterBagHandle = Router->BindActionPressed(FName(TEXT("Bag")), [this]()
			{
				if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this); Menu && !Menu->CanUiLayerReceiveInput(EOutpostUiLayer::Inventory))
				{
					return;
				}
				SetLastInputWasGamepad(true);
				ToggleBagWindow();
			});
		}
	}
}

void UOutpostInventoryUiSubsystem::UnbindRouterBagAction()
{
	if (!RouterBagHandle.IsValid())
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UOutpostInputRouter* Router = GI->GetSubsystem<UOutpostInputRouter>())
		{
			Router->UnbindAction(FName(TEXT("Bag")), RouterBagHandle);
		}
	}
	RouterBagHandle.Reset();
}

bool UOutpostInventoryUiSubsystem::IsTickable() const
{
	return !IsTemplate() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

TStatId UOutpostInventoryUiSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostInventoryUiSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostInventoryUiSubsystem::GetTickableGameObjectWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}
