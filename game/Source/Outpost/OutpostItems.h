#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostItems.generated.h"

/** Logical category of an item definition from Content/Data/items.json. */
UENUM()
enum class EOutpostItemCategory : uint8
{
	None = 0,
	Helmet,
	Chest,
	Gloves,
	Legs,
	Boots,
	DogTags,
	Insignia,
	Goggles,
	Device,
	MainWeapon,
	Sidearm,
	WeaponAttachment,
	ArmorMod,
	Supply,
	Box,
};

/** Equipment slots on the player character (5 armor + 4 extras + 2 weapon sets + shared/second pistol). */
UENUM()
enum class EOutpostEquipSlot : uint8
{
	None = 0,
	Helmet,
	Chest,
	Gloves,
	Legs,
	Boots,
	DogTags,
	Insignia,
	Goggles,
	Device,
	WeaponSet1Main,
	WeaponSet2Main,
	WeaponSet1Sidearm,
	WeaponSet2Sidearm,
};

/** Weight points per armor piece (ruestungen.md): Light = 0, Medium = 1, Heavy = 2. */
UENUM()
enum class EOutpostArmorWeight : uint8
{
	Light = 0,
	Medium = 1,
	Heavy = 2,
};

/** Resulting character weight subclass from summed armor points (0..3 Light, 4..6 Medium, 7..10 Heavy). */
UENUM()
enum class EOutpostWeightClass : uint8
{
	Light = 0,
	Medium = 1,
	Heavy = 2,
};

/** Six soul-driven rarity tiers from game-design.md section 9. */
UENUM()
enum class EOutpostRarity : uint8
{
	Gray = 0,
	Common = 1,
	Uncommon = 2,
	Rare = 3,
	Epic = 4,
	Legendary = 5,
};

/** Four weapon modification slots (Sight, Magazine, Charm removable; Seal permanent). */
UENUM()
enum class EOutpostWeaponAttachSlot : uint8
{
	None = 0,
	Sight,
	Magazine,
	Charm,
	Seal,
};

/** One bonus stat entry rolled onto an item or offered during "Raise soul". */
USTRUCT()
struct FOutpostItemStatRoll
{
	GENERATED_BODY()

	UPROPERTY() FName Stat = NAME_None;
	UPROPERTY() float Value = 0.f;

	bool operator==(const FOutpostItemStatRoll& Other) const
	{
		return Stat == Other.Stat && FMath::IsNearlyEqual(Value, Other.Value, 0.001f);
	}
};

/** One weapon attachment currently mounted on a weapon instance. */
USTRUCT()
struct FOutpostAttachedPart
{
	GENERATED_BODY()

	UPROPERTY() EOutpostWeaponAttachSlot Slot = EOutpostWeaponAttachSlot::None;
	UPROPERTY() int64 PartInstanceId = 0;
	UPROPERTY() FName PartDefId = NAME_None;

	bool operator==(const FOutpostAttachedPart& Other) const
	{
		return Slot == Other.Slot && PartInstanceId == Other.PartInstanceId && PartDefId == Other.PartDefId;
	}
};

/** Static item template parsed from Content/Data/items.json (never hardcoded in C++). */
struct FOutpostItemDef
{
	FName Id = NAME_None;
	uint16 VisualId = 0;
	FString Name;
	EOutpostItemCategory Category = EOutpostItemCategory::None;
	FName WeaponFamily = NAME_None;
	int32 GridWidth = 1;
	int32 GridHeight = 1;
	EOutpostArmorWeight Weight = EOutpostArmorWeight::Light;
	int32 DefaultLevel = 1;
	int32 DefaultSoul = 0;
	TMap<FName, float> BaseStats;

	// Weapon attachment / armor mod fields
	EOutpostWeaponAttachSlot AttachSlot = EOutpostWeaponAttachSlot::None;
	EOutpostItemCategory TargetArmorCategory = EOutpostItemCategory::None;
	TArray<FName> CompatibleWeapons;
	TArray<EOutpostWeaponAttachSlot> SupportedAttachSlots;
	float Zoom = 1.f;
	/** Data-driven Z2 rule: true if aiming switches the camera through this sight (false = keep shoulder view). */
	bool bLookThrough = false;
	bool bHasLookThroughField = false;
	float MagMultiplier = 1.f;
	int32 SoulDiscountPct = 0;
	bool bRemovable = true;
	FString EffectText;

	// Supply / box / shredder fields
	int32 StackMax = 1;
	FName BoxType = NAME_None;
	FName ShredMaterialId = NAME_None;
	int32 ShredYield = 0;

	bool IsWeapon() const { return Category == EOutpostItemCategory::MainWeapon || Category == EOutpostItemCategory::Sidearm; }
	bool IsArmor() const
	{
		return Category == EOutpostItemCategory::Helmet
			|| Category == EOutpostItemCategory::Chest
			|| Category == EOutpostItemCategory::Gloves
			|| Category == EOutpostItemCategory::Legs
			|| Category == EOutpostItemCategory::Boots;
	}
	bool IsExtraEquip() const
	{
		return Category == EOutpostItemCategory::DogTags
			|| Category == EOutpostItemCategory::Insignia
			|| Category == EOutpostItemCategory::Goggles
			|| Category == EOutpostItemCategory::Device;
	}
};

struct FOutpostRarityDef
{
	EOutpostRarity Tier = EOutpostRarity::Gray;
	FName Id = NAME_None;
	FString Label;
	int32 MinSoul = 0;
	int32 BonusCount = 0;
	int32 ArmorModSlots = 1;
	bool bShreddable = false;
	float LootWeight = 0.f;
};

struct FOutpostSoulBonusRule
{
	FName Stat = NAME_None;
	FString Label;
	float MinVal = 1.f;
	float MaxVal = 5.f;
	bool bWeaponOnly = false;
	bool bArmorOnly = false;
};

struct FOutpostBoxRuleDef
{
	FName Id = NAME_None;
	FString Name;
	FString Description;
	FName Filter = NAME_None;
	bool bDefaultAutoCollect = false;
};

struct FOutpostGridConfig
{
	int32 BagColumns = 10;
	int32 BoxColumns = 7;
	int32 MaxRows = 200;
	int32 MaxTotalItems = 600;
	int32 LightMaxPoints = 3;
	int32 MediumMaxPoints = 6;
};

struct FOutpostStarterEquipDef
{
	EOutpostEquipSlot EquipSlot = EOutpostEquipSlot::None;
	FName DefId = NAME_None;
	int32 Level = 1;
	int32 Soul = 0;
	FName SightDefId = NAME_None;
};

struct FOutpostStarterBagDef
{
	FName DefId = NAME_None;
	int32 Count = 1;
};

/** One unique item instance owned by a player (lives in exactly ONE location: bag, box, or equipment slot). */
USTRUCT()
struct FOutpostItemInstance
{
	GENERATED_BODY()

	UPROPERTY() int64 InstanceId = 0;
	UPROPERTY() FName DefId = NAME_None;
	UPROPERTY() FString CustomName;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 Soul = 0;
	/** Highest soul tier already raised by player click ("Raise soul"). Never auto-advances in combat. */
	UPROPERTY() uint8 AppliedSoulTier = 0;
	UPROPERTY() TArray<FOutpostItemStatRoll> BonusStats;
	/** Three server-rolled bonus choices persisted until the player picks one (prevents relog rerolling). */
	UPROPERTY() TArray<FOutpostItemStatRoll> PendingSoulChoices;
	UPROPERTY() TArray<FOutpostAttachedPart> Attachments;
	/** Permanently installed armor modifications (slots depend on rarity: 1 / 2 / 3). */
	UPROPERTY() TArray<FName> InstalledArmorMods;
	UPROPERTY() int32 StackCount = 1;

	/** Container location: "bag" or "box_<BoxInstanceId>" (NAME_None when equipped). */
	UPROPERTY() FName ContainerId = NAME_None;
	UPROPERTY() int32 GridX = 0;
	UPROPERTY() int32 GridY = 0;
	UPROPERTY() bool bRotated = false;
	/** Box-only: whether newly looted/auto-sorted matching items go into this box automatically. */
	UPROPERTY() bool bAutoCollect = false;
	/** Gold diamond indicator for newly looted items until inspected. */
	UPROPERTY() bool bIsNewLoot = false;
	/** Persisted weapon ammo per item InstanceId (-2 = uninitialized; Reserve -1 = unlimited). */
	UPROPERTY() int32 SavedMagazine = -2;
	UPROPERTY() int32 SavedReserve = -2;
	/** Serialized companion drone blueprint & swapped parts (e.g. "D01|back=A01;foot=B01;nose=F01"). Empty for non-drones. */
	UPROPERTY() FString DroneBuildCode;

	const FOutpostAttachedPart* FindAttachment(EOutpostWeaponAttachSlot Slot) const
	{
		for (const FOutpostAttachedPart& Part : Attachments)
		{
			if (Part.Slot == Slot)
			{
				return &Part;
			}
		}
		return nullptr;
	}

	bool operator==(const FOutpostItemInstance& Other) const
	{
		return InstanceId == Other.InstanceId
			&& DefId == Other.DefId
			&& CustomName == Other.CustomName
			&& Level == Other.Level
			&& Soul == Other.Soul
			&& AppliedSoulTier == Other.AppliedSoulTier
			&& BonusStats == Other.BonusStats
			&& PendingSoulChoices == Other.PendingSoulChoices
			&& Attachments == Other.Attachments
			&& InstalledArmorMods == Other.InstalledArmorMods
			&& StackCount == Other.StackCount
			&& ContainerId == Other.ContainerId
			&& GridX == Other.GridX
			&& GridY == Other.GridY
			&& bRotated == Other.bRotated
			&& bAutoCollect == Other.bAutoCollect
			&& bIsNewLoot == Other.bIsNewLoot
			&& SavedMagazine == Other.SavedMagazine
			&& SavedReserve == Other.SavedReserve
			&& DroneBuildCode == Other.DroneBuildCode;
	}

	bool operator!=(const FOutpostItemInstance& Other) const { return !(*this == Other); }
};

/** Compact network payload replicated to other players: numeric visual IDs only, never bag contents. */
USTRUCT()
struct FOutpostVisibleEquipmentNet
{
	GENERATED_BODY()

	UPROPERTY() uint16 HelmetVisualId = 0;
	UPROPERTY() uint16 ChestVisualId = 0;
	UPROPERTY() uint16 GlovesVisualId = 0;
	UPROPERTY() uint16 LegsVisualId = 0;
	UPROPERTY() uint16 BootsVisualId = 0;
	UPROPERTY() uint16 DogTagsVisualId = 0;
	UPROPERTY() uint16 InsigniaVisualId = 0;
	UPROPERTY() uint16 GogglesVisualId = 0;
	UPROPERTY() uint16 DeviceVisualId = 0;
	UPROPERTY() uint16 ActiveMainWeaponVisualId = 0;
	UPROPERTY() uint16 ActiveSightVisualId = 0;
	UPROPERTY() uint16 ActiveMagazineVisualId = 0;
	UPROPERTY() uint16 ActiveCharmVisualId = 0;
	UPROPERTY() uint16 ActiveSealVisualId = 0;
	UPROPERTY() uint16 ActiveSidearmVisualId = 0;
	UPROPERTY() uint8 WeightClass = 0;
};

/** Aggregated effective stats of one item (base + bonus rolls + attachments/mods) or a full loadout. */
struct FOutpostComputedStats
{
	TMap<FName, float> Values;
	float Zoom = 1.f;
	float MagazineMultiplier = 1.f;
	int32 SoulDiscountPct = 0;

	float Get(FName Stat, float DefaultValue = 0.f) const
	{
		const float* Found = Values.Find(Stat);
		return Found ? *Found : DefaultValue;
	}
};

/** Pure grid-packing, box-filtering, rarity, weight-class and stat rules (unit-testable without a world). */
namespace OutpostGridRules
{
	FIntPoint GetFootprint(int32 BaseW, int32 BaseH, bool bRotated);
	FName MakeBoxContainerId(int64 BoxInstanceId);
	bool IsBoxContainerId(FName ContainerId, int64& OutBoxInstanceId);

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
		int32 H);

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
		bool& bOutRotated);

	bool BoxAcceptsItem(const FOutpostBoxRuleDef& BoxRule, const FOutpostItemDef& ItemDef, const FOutpostItemInstance& ItemInst);

	bool EquipSlotAcceptsCategory(EOutpostEquipSlot EquipSlot, EOutpostItemCategory Category);
}

/** Loads Content/Data/items.json on server and client and evaluates all data-driven item, rarity, soul and weight rules. */
UCLASS()
class UOutpostItemDatabase : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostItemDatabase* Find(const UObject* WorldContext);
	bool LoadFromFile(const FString& FilePath, FString* OutError = nullptr);

	bool IsLoaded() const { return bLoaded; }
	const FOutpostGridConfig& GridConfig() const { return GridCfg; }
	const FOutpostItemDef* FindItem(FName DefId) const { return ItemsById.Find(DefId); }
	const FOutpostItemDef* FindItemByVisualId(uint16 VisualId) const;
	const FOutpostBoxRuleDef* FindBoxRule(FName BoxType) const { return BoxRulesById.Find(BoxType); }
	const FOutpostRarityDef& GetRarityDef(EOutpostRarity Tier) const;
	const TArray<FOutpostRarityDef>& Rarities() const { return RarityList; }
	const TArray<FOutpostSoulBonusRule>& SoulBonusPool() const { return SoulBonusRules; }
	const TArray<FString>& LootPrefixes() const { return LootPrefixList; }
	const TArray<FName>& LootPool() const { return LootPoolIds; }
	const TArray<FOutpostStarterEquipDef>& StarterEquipped() const { return StarterEquipList; }
	const TArray<FOutpostStarterBagDef>& StarterBag() const { return StarterBagList; }
	int32 ItemCount() const { return ItemsById.Num(); }

	/** Computes the total armor weight points (0..10) and resulting subclass (0..3 Light, 4..6 Medium, 7..10 Heavy). */
	EOutpostWeightClass ComputeWeightClass(const TArray<FName>& EquippedArmorDefIds, int32* OutPoints = nullptr) const;

	/** Returns the displayed rarity tier for an item instance (derived from AppliedSoulTier; base soul determines dropped tier). */
	EOutpostRarity GetDisplayedRarity(const FOutpostItemInstance& Item) const;

	/** Returns the highest rarity tier achievable for a given soul amount (before seal discount). */
	EOutpostRarity GetTierForRawSoul(int32 Soul) const;

	/** Returns the soul threshold needed to raise Item to the next tier (including any mounted Seal discount 5/10/15%). */
	int32 GetNextSoulThreshold(const FOutpostItemInstance& Item) const;

	/** True when Item has enough soul to click "Raise soul" (or already has 3 pending bonus choices waiting). */
	bool CanRaiseSoul(const FOutpostItemInstance& Item) const;

	/** Returns the maximum permanent armor modification slots for Item based on its rarity (1, 2 at Rare+, 3 at Legendary). */
	int32 GetArmorModSlotCount(const FOutpostItemInstance& Item) const;

	/** Computes combined stats of an item including its bonus rolls, weapon attachments and installed armor mods. */
	FOutpostComputedStats ComputeItemStats(const FOutpostItemInstance& Item) const;

	/** Returns true if an item is eligible for the shredder (gray / soulless and non-box, non-supply). */
	bool CanShredItem(const FOutpostItemInstance& Item) const;

private:
	bool bLoaded = false;
	FOutpostGridConfig GridCfg;
	TMap<FName, FOutpostItemDef> ItemsById;
	TMap<uint16, FName> IdByVisualId;
	TArray<FOutpostRarityDef> RarityList;
	TArray<FOutpostSoulBonusRule> SoulBonusRules;
	TMap<FName, FOutpostBoxRuleDef> BoxRulesById;
	TArray<FString> LootPrefixList;
	TArray<FName> LootPoolIds;
	TArray<FOutpostStarterEquipDef> StarterEquipList;
	TArray<FOutpostStarterBagDef> StarterBagList;
};
