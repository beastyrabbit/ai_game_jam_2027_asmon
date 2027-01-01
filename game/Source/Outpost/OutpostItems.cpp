#include "OutpostItems.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	EOutpostItemCategory ParseItemCategoryStr(const FString& Str)
	{
		if (Str.Equals(TEXT("helmet"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Helmet;
		if (Str.Equals(TEXT("chest"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Chest;
		if (Str.Equals(TEXT("gloves"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Gloves;
		if (Str.Equals(TEXT("legs"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Legs;
		if (Str.Equals(TEXT("boots"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Boots;
		if (Str.Equals(TEXT("tags"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::DogTags;
		if (Str.Equals(TEXT("insignia"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Insignia;
		if (Str.Equals(TEXT("goggles"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Goggles;
		if (Str.Equals(TEXT("device"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Device;
		if (Str.Equals(TEXT("main"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::MainWeapon;
		if (Str.Equals(TEXT("off"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Sidearm;
		if (Str.Equals(TEXT("part"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::WeaponAttachment;
		if (Str.Equals(TEXT("armor_mod"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::ArmorMod;
		if (Str.Equals(TEXT("stuff"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Supply;
		if (Str.Equals(TEXT("box"), ESearchCase::IgnoreCase)) return EOutpostItemCategory::Box;
		return EOutpostItemCategory::None;
	}

	EOutpostWeaponAttachSlot ParseAttachSlotStr(const FString& Str)
	{
		if (Str.Equals(TEXT("visier"), ESearchCase::IgnoreCase) || Str.Equals(TEXT("sight"), ESearchCase::IgnoreCase)) return EOutpostWeaponAttachSlot::Sight;
		if (Str.Equals(TEXT("magazin"), ESearchCase::IgnoreCase) || Str.Equals(TEXT("magazine"), ESearchCase::IgnoreCase)) return EOutpostWeaponAttachSlot::Magazine;
		if (Str.Equals(TEXT("haken"), ESearchCase::IgnoreCase) || Str.Equals(TEXT("charm"), ESearchCase::IgnoreCase)) return EOutpostWeaponAttachSlot::Charm;
		if (Str.Equals(TEXT("siegel"), ESearchCase::IgnoreCase) || Str.Equals(TEXT("seal"), ESearchCase::IgnoreCase)) return EOutpostWeaponAttachSlot::Seal;
		return EOutpostWeaponAttachSlot::None;
	}

	EOutpostEquipSlot ParseEquipSlotStr(const FString& Str)
	{
		if (Str.Equals(TEXT("Helmet"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Helmet;
		if (Str.Equals(TEXT("Chest"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Chest;
		if (Str.Equals(TEXT("Gloves"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Gloves;
		if (Str.Equals(TEXT("Legs"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Legs;
		if (Str.Equals(TEXT("Boots"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Boots;
		if (Str.Equals(TEXT("DogTags"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::DogTags;
		if (Str.Equals(TEXT("Insignia"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Insignia;
		if (Str.Equals(TEXT("Goggles"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Goggles;
		if (Str.Equals(TEXT("Device"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::Device;
		if (Str.Equals(TEXT("WeaponSet1Main"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::WeaponSet1Main;
		if (Str.Equals(TEXT("WeaponSet2Main"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::WeaponSet2Main;
		if (Str.Equals(TEXT("WeaponSet1Sidearm"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::WeaponSet1Sidearm;
		if (Str.Equals(TEXT("WeaponSet2Sidearm"), ESearchCase::IgnoreCase)) return EOutpostEquipSlot::WeaponSet2Sidearm;
		return EOutpostEquipSlot::None;
	}
}

namespace OutpostGridRules
{
	FIntPoint GetFootprint(int32 BaseW, int32 BaseH, bool bRotated)
	{
		const int32 W = FMath::Max(1, BaseW);
		const int32 H = FMath::Max(1, BaseH);
		return bRotated ? FIntPoint(H, W) : FIntPoint(W, H);
	}

	FName MakeBoxContainerId(int64 BoxInstanceId)
	{
		return FName(*FString::Printf(TEXT("box_%lld"), BoxInstanceId));
	}

	bool IsBoxContainerId(FName ContainerId, int64& OutBoxInstanceId)
	{
		OutBoxInstanceId = 0;
		const FString Str = ContainerId.ToString();
		if (!Str.StartsWith(TEXT("box_"), ESearchCase::CaseSensitive))
		{
			return false;
		}
		const FString NumPart = Str.RightChop(4);
		if (NumPart.IsEmpty() || !NumPart.IsNumeric())
		{
			return false;
		}
		const int64 Parsed = FCString::Atoi64(*NumPart);
		// Enforce canonical decimal form so aliases like "box_010" or "box_+10" never create a ghost grid.
		if (Parsed <= 0 || Str != FString::Printf(TEXT("box_%lld"), Parsed))
		{
			return false;
		}
		OutBoxInstanceId = Parsed;
		return true;
	}

	bool CanPlaceInContainer(
		const TArray<FOutpostItemInstance>& AllBagItems,
		const TFunctionRef<FIntPoint(FName)>& GetBaseSize,
		FName ContainerId,
		int32 Columns,
		int32 MaxRows,
		int64 IgnoreInstanceId,
		int32 X,
		int32 Y,
		int32 W,
		int32 H)
	{
		const int64 X64 = static_cast<int64>(X);
		const int64 Y64 = static_cast<int64>(Y);
		const int64 W64 = static_cast<int64>(W);
		const int64 H64 = static_cast<int64>(H);
		if (X64 < 0 || Y64 < 0 || W64 <= 0 || H64 <= 0
			|| (X64 + W64) > static_cast<int64>(Columns)
			|| (Y64 + H64) > static_cast<int64>(MaxRows))
		{
			return false;
		}
		for (const FOutpostItemInstance& Existing : AllBagItems)
		{
			if (Existing.InstanceId == IgnoreInstanceId || Existing.ContainerId != ContainerId)
			{
				continue;
			}
			const FIntPoint Base = GetBaseSize(Existing.DefId);
			const FIntPoint Foot = GetFootprint(Base.X, Base.Y, Existing.bRotated);
			const int64 ExX = static_cast<int64>(Existing.GridX);
			const int64 ExY = static_cast<int64>(Existing.GridY);
			const bool bOverlapX = X64 < (ExX + Foot.X) && (X64 + W64) > ExX;
			const bool bOverlapY = Y64 < (ExY + Foot.Y) && (Y64 + H64) > ExY;
			if (bOverlapX && bOverlapY)
			{
				return false;
			}
		}
		return true;
	}

	bool FindFirstFreeSpot(
		const TArray<FOutpostItemInstance>& AllBagItems,
		const TFunctionRef<FIntPoint(FName)>& GetBaseSize,
		FName ContainerId,
		int32 Columns,
		int32 MaxRows,
		int64 IgnoreInstanceId,
		int32 BaseW,
		int32 BaseH,
		bool bAllowRotate,
		int32& OutX,
		int32& OutY,
		bool& bOutRotated)
	{
		// Build an occupancy set for this container once so scanning downward stays O(1) per cell.
		TSet<uint64> Occupied;
		for (const FOutpostItemInstance& Existing : AllBagItems)
		{
			if (Existing.InstanceId == IgnoreInstanceId || Existing.ContainerId != ContainerId)
			{
				continue;
			}
			const FIntPoint Base = GetBaseSize(Existing.DefId);
			const FIntPoint Foot = GetFootprint(Base.X, Base.Y, Existing.bRotated);
			for (int32 dy = 0; dy < Foot.Y; ++dy)
			{
				for (int32 dx = 0; dx < Foot.X; ++dx)
				{
					const uint64 Key = (static_cast<uint64>(Existing.GridY + dy) << 32) | static_cast<uint32>(Existing.GridX + dx);
					Occupied.Add(Key);
				}
			}
		}

		auto IsFree = [&Occupied, Columns, MaxRows](int32 X, int32 Y, int32 W, int32 H) -> bool
		{
			const int64 X64 = static_cast<int64>(X);
			const int64 Y64 = static_cast<int64>(Y);
			const int64 W64 = static_cast<int64>(W);
			const int64 H64 = static_cast<int64>(H);
			if (X64 < 0 || Y64 < 0 || W64 <= 0 || H64 <= 0
				|| (X64 + W64) > static_cast<int64>(Columns)
				|| (Y64 + H64) > static_cast<int64>(MaxRows))
			{
				return false;
			}
			for (int32 dy = 0; dy < H; ++dy)
			{
				for (int32 dx = 0; dx < W; ++dx)
				{
					const uint64 Key = (static_cast<uint64>(Y + dy) << 32) | static_cast<uint32>(X + dx);
					if (Occupied.Contains(Key))
					{
						return false;
					}
				}
			}
			return true;
		};

		const bool bTryRotated = bAllowRotate && (BaseW != BaseH);
		for (int32 Y = 0; Y < MaxRows; ++Y)
		{
			for (int32 X = 0; X < Columns; ++X)
			{
				const FIntPoint Normal = GetFootprint(BaseW, BaseH, false);
				if (IsFree(X, Y, Normal.X, Normal.Y))
				{
					OutX = X;
					OutY = Y;
					bOutRotated = false;
					return true;
				}
				if (bTryRotated)
				{
					const FIntPoint Rot = GetFootprint(BaseW, BaseH, true);
					if (IsFree(X, Y, Rot.X, Rot.Y))
					{
						OutX = X;
						OutY = Y;
						bOutRotated = true;
						return true;
					}
				}
			}
		}
		return false;
	}

	bool BoxAcceptsItem(const FOutpostBoxRuleDef& BoxRule, const FOutpostItemDef& ItemDef, const FOutpostItemInstance& ItemInst)
	{
		// Boxes can never be nested inside other boxes.
		if (ItemDef.Category == EOutpostItemCategory::Box)
		{
			return false;
		}
		const FString Filter = BoxRule.Filter.ToString();
		if (Filter.Equals(TEXT("weapons_and_parts"), ESearchCase::IgnoreCase))
		{
			return ItemDef.IsWeapon() || ItemDef.Category == EOutpostItemCategory::WeaponAttachment;
		}
		if (Filter.Equals(TEXT("armour"), ESearchCase::IgnoreCase))
		{
			return ItemDef.IsArmor();
		}
		if (Filter.Equals(TEXT("supplies"), ESearchCase::IgnoreCase))
		{
			return ItemDef.Category == EOutpostItemCategory::Supply;
		}
		if (Filter.Equals(TEXT("extras"), ESearchCase::IgnoreCase))
		{
			return ItemDef.IsExtraEquip() || ItemDef.Category == EOutpostItemCategory::ArmorMod;
		}
		if (Filter.Equals(TEXT("scrap"), ESearchCase::IgnoreCase))
		{
			return ItemDef.Category != EOutpostItemCategory::Supply
				&& ItemDef.Category != EOutpostItemCategory::WeaponAttachment
				&& ItemDef.Category != EOutpostItemCategory::ArmorMod
				&& ItemInst.Soul <= 0
				&& ItemInst.AppliedSoulTier == 0
				&& ItemInst.InstalledArmorMods.IsEmpty()
				&& ItemInst.FindAttachment(EOutpostWeaponAttachSlot::Seal) == nullptr;
		}
		return false;
	}

	bool EquipSlotAcceptsCategory(EOutpostEquipSlot EquipSlot, EOutpostItemCategory Category)
	{
		switch (EquipSlot)
		{
		case EOutpostEquipSlot::Helmet: return Category == EOutpostItemCategory::Helmet;
		case EOutpostEquipSlot::Chest: return Category == EOutpostItemCategory::Chest;
		case EOutpostEquipSlot::Gloves: return Category == EOutpostItemCategory::Gloves;
		case EOutpostEquipSlot::Legs: return Category == EOutpostItemCategory::Legs;
		case EOutpostEquipSlot::Boots: return Category == EOutpostItemCategory::Boots;
		case EOutpostEquipSlot::DogTags: return Category == EOutpostItemCategory::DogTags;
		case EOutpostEquipSlot::Insignia: return Category == EOutpostItemCategory::Insignia;
		case EOutpostEquipSlot::Goggles: return Category == EOutpostItemCategory::Goggles;
		case EOutpostEquipSlot::Device: return Category == EOutpostItemCategory::Device;
		case EOutpostEquipSlot::WeaponSet1Main:
		case EOutpostEquipSlot::WeaponSet2Main:
			return Category == EOutpostItemCategory::MainWeapon;
		case EOutpostEquipSlot::WeaponSet1Sidearm:
		case EOutpostEquipSlot::WeaponSet2Sidearm:
			return Category == EOutpostItemCategory::Sidearm;
		default:
			return false;
		}
	}
}

void UOutpostItemDatabase::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Err;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/items.json");
	if (!LoadFromFile(Path, &Err))
	{
		UE_LOG(LogTemp, Error, TEXT("outpost items: failed to load %s: %s"), *Path, *Err);
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("outpost items: loaded %d definitions, %d rarities, %d boxes from items.json"),
			ItemsById.Num(), RarityList.Num(), BoxRulesById.Num());
	}
}

const UOutpostItemDatabase* UOutpostItemDatabase::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostItemDatabase>() : nullptr;
}

bool UOutpostItemDatabase::LoadFromFile(const FString& FilePath, FString* OutError)
{
	bLoaded = false;
	ItemsById.Reset();
	IdByVisualId.Reset();
	RarityList.Reset();
	SoulBonusRules.Reset();
	BoxRulesById.Reset();
	LootPrefixList.Reset();
	LootPoolIds.Reset();
	StarterEquipList.Reset();
	StarterBagList.Reset();

	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FilePath))
	{
		if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *FilePath); }
		return false;
	}

	// Grid & weight class settings
	const TSharedPtr<FJsonObject>* GridObj = nullptr;
	if (Root->TryGetObjectField(TEXT("grid"), GridObj) && GridObj && GridObj->IsValid())
	{
		(*GridObj)->TryGetNumberField(TEXT("bagColumns"), GridCfg.BagColumns);
		(*GridObj)->TryGetNumberField(TEXT("boxColumns"), GridCfg.BoxColumns);
		(*GridObj)->TryGetNumberField(TEXT("maxRows"), GridCfg.MaxRows);
		(*GridObj)->TryGetNumberField(TEXT("maxTotalItems"), GridCfg.MaxTotalItems);
	}
	const TSharedPtr<FJsonObject>* WeightObj = nullptr;
	if (Root->TryGetObjectField(TEXT("weightClass"), WeightObj) && WeightObj && WeightObj->IsValid())
	{
		(*WeightObj)->TryGetNumberField(TEXT("lightMaxPoints"), GridCfg.LightMaxPoints);
		(*WeightObj)->TryGetNumberField(TEXT("mediumMaxPoints"), GridCfg.MediumMaxPoints);
	}

	// Six rarity tiers
	const TArray<TSharedPtr<FJsonValue>>* RarityArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("rarities"), RarityArr) || !RarityArr || RarityArr->Num() != 6)
	{
		if (OutError) { *OutError = TEXT("items.json must define exactly 6 rarity tiers"); }
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Val : *RarityArr)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
		{
			return false;
		}
		FOutpostRarityDef Def;
		int32 TierInt = 0;
		FString IdStr;
		double WeightD = 0.0;
		(*Obj)->TryGetNumberField(TEXT("tier"), TierInt);
		(*Obj)->TryGetStringField(TEXT("id"), IdStr);
		(*Obj)->TryGetStringField(TEXT("label"), Def.Label);
		(*Obj)->TryGetNumberField(TEXT("minSoul"), Def.MinSoul);
		(*Obj)->TryGetNumberField(TEXT("bonusCount"), Def.BonusCount);
		(*Obj)->TryGetNumberField(TEXT("armorModSlots"), Def.ArmorModSlots);
		(*Obj)->TryGetBoolField(TEXT("shreddable"), Def.bShreddable);
		(*Obj)->TryGetNumberField(TEXT("lootWeight"), WeightD);
		Def.Tier = static_cast<EOutpostRarity>(FMath::Clamp(TierInt, 0, 5));
		Def.Id = FName(*IdStr);
		Def.LootWeight = static_cast<float>(WeightD);
		RarityList.Add(Def);
	}
	RarityList.Sort([](const FOutpostRarityDef& A, const FOutpostRarityDef& B) { return static_cast<uint8>(A.Tier) < static_cast<uint8>(B.Tier); });

	// Soul bonus pool
	const TArray<TSharedPtr<FJsonValue>>* PoolArr = nullptr;
	if (Root->TryGetArrayField(TEXT("soulBonusPool"), PoolArr) && PoolArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *PoolArr)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				continue;
			}
			FOutpostSoulBonusRule Rule;
			FString StatStr;
			double MinD = 1.0, MaxD = 5.0;
			(*Obj)->TryGetStringField(TEXT("stat"), StatStr);
			(*Obj)->TryGetStringField(TEXT("label"), Rule.Label);
			(*Obj)->TryGetNumberField(TEXT("minVal"), MinD);
			(*Obj)->TryGetNumberField(TEXT("maxVal"), MaxD);
			(*Obj)->TryGetBoolField(TEXT("weaponOnly"), Rule.bWeaponOnly);
			(*Obj)->TryGetBoolField(TEXT("armorOnly"), Rule.bArmorOnly);
			if (!StatStr.IsEmpty())
			{
				Rule.Stat = FName(*StatStr);
				Rule.MinVal = static_cast<float>(MinD);
				Rule.MaxVal = static_cast<float>(MaxD);
				SoulBonusRules.Add(Rule);
			}
		}
	}

	// Box rules
	const TArray<TSharedPtr<FJsonValue>>* BoxArr = nullptr;
	if (Root->TryGetArrayField(TEXT("boxes"), BoxArr) && BoxArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *BoxArr)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				continue;
			}
			FOutpostBoxRuleDef Rule;
			FString IdStr, FilterStr;
			(*Obj)->TryGetStringField(TEXT("id"), IdStr);
			(*Obj)->TryGetStringField(TEXT("name"), Rule.Name);
			(*Obj)->TryGetStringField(TEXT("description"), Rule.Description);
			(*Obj)->TryGetStringField(TEXT("filter"), FilterStr);
			(*Obj)->TryGetBoolField(TEXT("defaultAutoCollect"), Rule.bDefaultAutoCollect);
			if (!IdStr.IsEmpty())
			{
				Rule.Id = FName(*IdStr);
				Rule.Filter = FName(*FilterStr);
				BoxRulesById.Add(Rule.Id, Rule);
			}
		}
	}

	// Item definitions
	const TArray<TSharedPtr<FJsonValue>>* ItemsArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("items"), ItemsArr) || !ItemsArr || ItemsArr->IsEmpty())
	{
		if (OutError) { *OutError = TEXT("items.json missing non-empty 'items' array"); }
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Val : *ItemsArr)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
		{
			return false;
		}
		FOutpostItemDef Def;
		FString IdStr, SlotStr;
		int32 VisualInt = 0;
		if (!(*Obj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty()
			|| !(*Obj)->TryGetStringField(TEXT("slot"), SlotStr)
			|| !(*Obj)->TryGetNumberField(TEXT("visualId"), VisualInt) || VisualInt <= 0)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid item entry '%s' in items.json"), *IdStr); }
			return false;
		}
		Def.Id = FName(*IdStr);
		Def.VisualId = static_cast<uint16>(VisualInt);
		Def.Category = ParseItemCategoryStr(SlotStr);
		if (Def.Category == EOutpostItemCategory::None)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Unknown slot '%s' on item '%s'"), *SlotStr, *IdStr); }
			return false;
		}
		if (IdByVisualId.Contains(Def.VisualId))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Duplicate visualId %u on item '%s'"), Def.VisualId, *IdStr); }
			return false;
		}

		(*Obj)->TryGetStringField(TEXT("name"), Def.Name);
		FString FamilyStr;
		if ((*Obj)->TryGetStringField(TEXT("weaponFamily"), FamilyStr) && !FamilyStr.IsEmpty())
		{
			Def.WeaponFamily = FName(*FamilyStr);
		}
		(*Obj)->TryGetNumberField(TEXT("w"), Def.GridWidth);
		(*Obj)->TryGetNumberField(TEXT("h"), Def.GridHeight);
		Def.GridWidth = FMath::Max(1, Def.GridWidth);
		Def.GridHeight = FMath::Max(1, Def.GridHeight);

		int32 WeightInt = 0;
		if ((*Obj)->TryGetNumberField(TEXT("weight"), WeightInt))
		{
			Def.Weight = static_cast<EOutpostArmorWeight>(FMath::Clamp(WeightInt, 0, 2));
		}
		(*Obj)->TryGetNumberField(TEXT("defaultLevel"), Def.DefaultLevel);
		(*Obj)->TryGetNumberField(TEXT("defaultSoul"), Def.DefaultSoul);

		const TSharedPtr<FJsonObject>* StatsObj = nullptr;
		if ((*Obj)->TryGetObjectField(TEXT("baseStats"), StatsObj) && StatsObj && StatsObj->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*StatsObj)->Values)
			{
				double V = 0.0;
				if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(V))
				{
					Def.BaseStats.Add(FName(*Pair.Key), static_cast<float>(V));
				}
			}
		}

		FString AttachStr, TargetArmorStr, BoxTypeStr, ShredMatStr;
		if ((*Obj)->TryGetStringField(TEXT("attachSlot"), AttachStr))
		{
			Def.AttachSlot = ParseAttachSlotStr(AttachStr);
		}
		if ((*Obj)->TryGetStringField(TEXT("targetArmorSlot"), TargetArmorStr))
		{
			Def.TargetArmorCategory = ParseItemCategoryStr(TargetArmorStr);
		}
		TArray<FString> CompatStrings;
		if ((*Obj)->TryGetStringArrayField(TEXT("compatibleWeapons"), CompatStrings))
		{
			for (const FString& S : CompatStrings) { Def.CompatibleWeapons.Add(FName(*S)); }
		}
		TArray<FString> AttachSlotStrings;
		if ((*Obj)->TryGetStringArrayField(TEXT("attachSlots"), AttachSlotStrings))
		{
			for (const FString& S : AttachSlotStrings)
			{
				const EOutpostWeaponAttachSlot SlotEnum = ParseAttachSlotStr(S);
				if (SlotEnum != EOutpostWeaponAttachSlot::None)
				{
					Def.SupportedAttachSlots.AddUnique(SlotEnum);
				}
			}
		}
		double ZoomD = 1.0, MagMultD = 1.0;
		if ((*Obj)->TryGetNumberField(TEXT("zoom"), ZoomD)) { Def.Zoom = static_cast<float>(ZoomD); }
		if ((*Obj)->TryGetBoolField(TEXT("lookThrough"), Def.bLookThrough))
		{
			Def.bHasLookThroughField = true;
		}
		else if (Def.AttachSlot == EOutpostWeaponAttachSlot::Sight)
		{
			Def.bLookThrough = false;
			Def.bHasLookThroughField = false;
			UE_LOG(LogTemp, Warning, TEXT("outpost items: sight '%s' missing 'lookThrough' field; defaulting to shoulder view"), *Def.Id.ToString());
		}
		if ((*Obj)->TryGetNumberField(TEXT("magMultiplier"), MagMultD)) { Def.MagMultiplier = static_cast<float>(MagMultD); }
		(*Obj)->TryGetNumberField(TEXT("soulDiscountPct"), Def.SoulDiscountPct);
		if (!(*Obj)->TryGetBoolField(TEXT("removable"), Def.bRemovable))
		{
			Def.bRemovable = (Def.AttachSlot != EOutpostWeaponAttachSlot::Seal && Def.Category != EOutpostItemCategory::ArmorMod);
		}
		(*Obj)->TryGetStringField(TEXT("effect"), Def.EffectText);
		(*Obj)->TryGetNumberField(TEXT("stackMax"), Def.StackMax);
		Def.StackMax = FMath::Max(1, Def.StackMax);
		if ((*Obj)->TryGetStringField(TEXT("boxType"), BoxTypeStr) && !BoxTypeStr.IsEmpty())
		{
			Def.BoxType = FName(*BoxTypeStr);
		}
		if ((*Obj)->TryGetStringField(TEXT("shredMaterial"), ShredMatStr) && !ShredMatStr.IsEmpty())
		{
			Def.ShredMaterialId = FName(*ShredMatStr);
		}
		(*Obj)->TryGetNumberField(TEXT("shredYield"), Def.ShredYield);

		IdByVisualId.Add(Def.VisualId, Def.Id);
		ItemsById.Add(Def.Id, MoveTemp(Def));
	}

	// Loot prefixes & pool
	Root->TryGetStringArrayField(TEXT("lootPrefixes"), LootPrefixList);
	TArray<FString> PoolStrings;
	if (Root->TryGetStringArrayField(TEXT("lootPool"), PoolStrings))
	{
		for (const FString& S : PoolStrings)
		{
			const FName Id(*S);
			if (ItemsById.Contains(Id))
			{
				LootPoolIds.Add(Id);
			}
		}
	}

	// Starter loadout
	const TSharedPtr<FJsonObject>* StarterObj = nullptr;
	if (Root->TryGetObjectField(TEXT("starterLoadout"), StarterObj) && StarterObj && StarterObj->IsValid())
	{
		const TArray<TSharedPtr<FJsonValue>>* EqArr = nullptr;
		if ((*StarterObj)->TryGetArrayField(TEXT("equipped"), EqArr) && EqArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *EqArr)
			{
				const TSharedPtr<FJsonObject>* Obj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid()) { continue; }
				FOutpostStarterEquipDef Eq;
				FString SlotStr, DefStr, SightStr;
				(*Obj)->TryGetStringField(TEXT("equipSlot"), SlotStr);
				(*Obj)->TryGetStringField(TEXT("defId"), DefStr);
				(*Obj)->TryGetNumberField(TEXT("level"), Eq.Level);
				(*Obj)->TryGetNumberField(TEXT("soul"), Eq.Soul);
				(*Obj)->TryGetStringField(TEXT("sight"), SightStr);
				Eq.EquipSlot = ParseEquipSlotStr(SlotStr);
				Eq.DefId = FName(*DefStr);
				if (!SightStr.IsEmpty()) { Eq.SightDefId = FName(*SightStr); }
				if (Eq.EquipSlot != EOutpostEquipSlot::None && ItemsById.Contains(Eq.DefId))
				{
					StarterEquipList.Add(Eq);
				}
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
		if ((*StarterObj)->TryGetArrayField(TEXT("bag"), BagArr) && BagArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *BagArr)
			{
				const TSharedPtr<FJsonObject>* Obj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid()) { continue; }
				FOutpostStarterBagDef B;
				FString DefStr;
				(*Obj)->TryGetStringField(TEXT("defId"), DefStr);
				(*Obj)->TryGetNumberField(TEXT("count"), B.Count);
				B.DefId = FName(*DefStr);
				B.Count = FMath::Max(1, B.Count);
				if (ItemsById.Contains(B.DefId))
				{
					StarterBagList.Add(B);
				}
			}
		}
	}

	bLoaded = !ItemsById.IsEmpty() && RarityList.Num() == 6;
	return bLoaded;
}

const FOutpostItemDef* UOutpostItemDatabase::FindItemByVisualId(uint16 VisualId) const
{
	if (const FName* Id = IdByVisualId.Find(VisualId))
	{
		return ItemsById.Find(*Id);
	}
	return nullptr;
}

const FOutpostRarityDef& UOutpostItemDatabase::GetRarityDef(EOutpostRarity Tier) const
{
	const int32 Idx = FMath::Clamp(static_cast<int32>(Tier), 0, RarityList.Num() - 1);
	if (RarityList.IsValidIndex(Idx))
	{
		return RarityList[Idx];
	}
	static const FOutpostRarityDef Fallback;
	return Fallback;
}

EOutpostWeightClass UOutpostItemDatabase::ComputeWeightClass(const TArray<FName>& EquippedArmorDefIds, int32* OutPoints) const
{
	int32 Points = 0;
	for (FName DefId : EquippedArmorDefIds)
	{
		if (const FOutpostItemDef* Def = FindItem(DefId); Def && Def->IsArmor())
		{
			Points += static_cast<int32>(Def->Weight);
		}
	}
	if (OutPoints)
	{
		*OutPoints = Points;
	}
	if (Points <= GridCfg.LightMaxPoints)
	{
		return EOutpostWeightClass::Light;
	}
	if (Points <= GridCfg.MediumMaxPoints)
	{
		return EOutpostWeightClass::Medium;
	}
	return EOutpostWeightClass::Heavy;
}

EOutpostRarity UOutpostItemDatabase::GetDisplayedRarity(const FOutpostItemInstance& Item) const
{
	return static_cast<EOutpostRarity>(FMath::Clamp<int32>(Item.AppliedSoulTier, 0, 5));
}

EOutpostRarity UOutpostItemDatabase::GetTierForRawSoul(int32 Soul) const
{
	EOutpostRarity Result = EOutpostRarity::Gray;
	for (const FOutpostRarityDef& Def : RarityList)
	{
		if (Soul >= Def.MinSoul)
		{
			Result = Def.Tier;
		}
	}
	return Result;
}

int32 UOutpostItemDatabase::GetNextSoulThreshold(const FOutpostItemInstance& Item) const
{
	const int32 NextTierInt = static_cast<int32>(Item.AppliedSoulTier) + 1;
	if (NextTierInt > static_cast<int32>(EOutpostRarity::Legendary))
	{
		return 0; // Already Legendary
	}
	const FOutpostRarityDef& NextDef = GetRarityDef(static_cast<EOutpostRarity>(NextTierInt));
	int32 DiscountPct = 0;
	if (const FOutpostAttachedPart* Seal = Item.FindAttachment(EOutpostWeaponAttachSlot::Seal))
	{
		if (const FOutpostItemDef* SealDef = FindItem(Seal->PartDefId))
		{
			DiscountPct = FMath::Clamp(SealDef->SoulDiscountPct, 0, 50);
		}
	}
	const float Scaled = static_cast<float>(NextDef.MinSoul) * (100.f - static_cast<float>(DiscountPct)) / 100.f;
	return FMath::Max(1, FMath::CeilToInt(Scaled));
}

bool UOutpostItemDatabase::CanRaiseSoul(const FOutpostItemInstance& Item) const
{
	const FOutpostItemDef* Def = FindItem(Item.DefId);
	if (!Def || (!Def->IsWeapon() && !Def->IsArmor() && !Def->IsExtraEquip()))
	{
		return false;
	}
	if (!Item.PendingSoulChoices.IsEmpty())
	{
		return true;
	}
	const int32 Needed = GetNextSoulThreshold(Item);
	return Needed > 0 && Item.Soul >= Needed;
}

int32 UOutpostItemDatabase::GetArmorModSlotCount(const FOutpostItemInstance& Item) const
{
	const FOutpostItemDef* Def = FindItem(Item.DefId);
	if (!Def || !Def->IsArmor())
	{
		return 0;
	}
	return GetRarityDef(GetDisplayedRarity(Item)).ArmorModSlots;
}

FOutpostComputedStats UOutpostItemDatabase::ComputeItemStats(const FOutpostItemInstance& Item) const
{
	FOutpostComputedStats Out;
	const FOutpostItemDef* Def = FindItem(Item.DefId);
	if (!Def)
	{
		return Out;
	}
	for (const TPair<FName, float>& Pair : Def->BaseStats)
	{
		Out.Values.FindOrAdd(Pair.Key) += Pair.Value;
	}
	for (const FOutpostItemStatRoll& Roll : Item.BonusStats)
	{
		Out.Values.FindOrAdd(Roll.Stat) += Roll.Value;
	}
	for (const FOutpostAttachedPart& Part : Item.Attachments)
	{
		if (const FOutpostItemDef* PartDef = FindItem(Part.PartDefId))
		{
			for (const TPair<FName, float>& Pair : PartDef->BaseStats)
			{
				Out.Values.FindOrAdd(Pair.Key) += Pair.Value;
			}
			if (Part.Slot == EOutpostWeaponAttachSlot::Sight)
			{
				Out.Zoom = FMath::Max(1.f, PartDef->Zoom);
			}
			else if (Part.Slot == EOutpostWeaponAttachSlot::Magazine)
			{
				Out.MagazineMultiplier = FMath::Max(0.1f, PartDef->MagMultiplier);
			}
			else if (Part.Slot == EOutpostWeaponAttachSlot::Seal)
			{
				Out.SoulDiscountPct = FMath::Max(Out.SoulDiscountPct, PartDef->SoulDiscountPct);
			}
		}
	}
	if (float* MagStat = Out.Values.Find(TEXT("mag")))
	{
		*MagStat = static_cast<float>(FMath::Max(1, FMath::RoundToInt(*MagStat * Out.MagazineMultiplier)));
	}
	for (FName ModId : Item.InstalledArmorMods)
	{
		if (const FOutpostItemDef* ModDef = FindItem(ModId))
		{
			for (const TPair<FName, float>& Pair : ModDef->BaseStats)
			{
				Out.Values.FindOrAdd(Pair.Key) += Pair.Value;
			}
		}
	}
	return Out;
}

bool UOutpostItemDatabase::CanShredItem(const FOutpostItemInstance& Item) const
{
	const FOutpostItemDef* Def = FindItem(Item.DefId);
	if (!Def || Def->ShredMaterialId.IsNone() || Def->ShredYield <= 0)
	{
		return false;
	}
	if (Def->Category == EOutpostItemCategory::Box || Def->Category == EOutpostItemCategory::Supply)
	{
		return false;
	}
	// Permanent armor modifications and weapon seals protect items from accidental shredding.
	if (!Item.InstalledArmorMods.IsEmpty() || Item.FindAttachment(EOutpostWeaponAttachSlot::Seal) != nullptr)
	{
		return false;
	}
	// Only soulless (Gray) items may enter the shredder; souled items belong to the priest.
	return Item.Soul <= 0 && Item.AppliedSoulTier == 0 && GetRarityDef(GetDisplayedRarity(Item)).bShreddable;
}
