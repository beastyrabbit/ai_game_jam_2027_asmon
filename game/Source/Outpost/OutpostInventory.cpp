#include "OutpostInventory.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "OutpostSave.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const FName BagContainerName(TEXT("bag"));

	TSharedRef<FJsonObject> InvItemToJson(const FOutpostItemInstance& Item)
	{
		TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetNumberField(TEXT("id"), static_cast<double>(Item.InstanceId));
		Obj->SetStringField(TEXT("def"), Item.DefId.ToString());
		if (!Item.CustomName.IsEmpty()) { Obj->SetStringField(TEXT("name"), Item.CustomName); }
		Obj->SetNumberField(TEXT("lv"), Item.Level);
		Obj->SetNumberField(TEXT("soul"), Item.Soul);
		Obj->SetNumberField(TEXT("tier"), Item.AppliedSoulTier);
		Obj->SetNumberField(TEXT("stack"), Item.StackCount);
		Obj->SetStringField(TEXT("c"), Item.ContainerId.ToString());
		Obj->SetNumberField(TEXT("x"), Item.GridX);
		Obj->SetNumberField(TEXT("y"), Item.GridY);
		Obj->SetBoolField(TEXT("rot"), Item.bRotated);
		Obj->SetBoolField(TEXT("auto"), Item.bAutoCollect);
		Obj->SetBoolField(TEXT("new"), Item.bIsNewLoot);

		auto SerializeRolls = [](const TArray<FOutpostItemStatRoll>& Rolls)
		{
			TArray<TSharedPtr<FJsonValue>> Arr;
			for (const FOutpostItemStatRoll& R : Rolls)
			{
				TSharedRef<FJsonObject> RObj = MakeShared<FJsonObject>();
				RObj->SetStringField(TEXT("s"), R.Stat.ToString());
				RObj->SetNumberField(TEXT("v"), R.Value);
				Arr.Add(MakeShared<FJsonValueObject>(RObj));
			}
			return Arr;
		};
		if (!Item.BonusStats.IsEmpty()) { Obj->SetArrayField(TEXT("bonus"), SerializeRolls(Item.BonusStats)); }
		if (!Item.PendingSoulChoices.IsEmpty()) { Obj->SetArrayField(TEXT("pending"), SerializeRolls(Item.PendingSoulChoices)); }

		if (!Item.Attachments.IsEmpty())
		{
			TArray<TSharedPtr<FJsonValue>> AttArr;
			for (const FOutpostAttachedPart& Part : Item.Attachments)
			{
				TSharedRef<FJsonObject> PObj = MakeShared<FJsonObject>();
				PObj->SetNumberField(TEXT("slot"), static_cast<int32>(Part.Slot));
				PObj->SetNumberField(TEXT("id"), static_cast<double>(Part.PartInstanceId));
				PObj->SetStringField(TEXT("def"), Part.PartDefId.ToString());
				AttArr.Add(MakeShared<FJsonValueObject>(PObj));
			}
			Obj->SetArrayField(TEXT("att"), AttArr);
		}
		if (!Item.InstalledArmorMods.IsEmpty())
		{
			TArray<TSharedPtr<FJsonValue>> ModArr;
			for (FName M : Item.InstalledArmorMods)
			{
				ModArr.Add(MakeShared<FJsonValueString>(M.ToString()));
			}
			Obj->SetArrayField(TEXT("mods"), ModArr);
		}
		return Obj;
	}

	bool InvJsonToItem(const FJsonObject& Obj, FOutpostItemInstance& Out)
	{
		Out = FOutpostItemInstance();
		double IdD = 0.0;
		FString DefStr, ContainerStr;
		if (!Obj.TryGetNumberField(TEXT("id"), IdD) || !Obj.TryGetStringField(TEXT("def"), DefStr) || DefStr.IsEmpty())
		{
			return false;
		}
		Out.InstanceId = static_cast<int64>(FMath::RoundToInt64(IdD));
		Out.DefId = FName(*DefStr);
		Obj.TryGetStringField(TEXT("name"), Out.CustomName);
		Obj.TryGetNumberField(TEXT("lv"), Out.Level);
		Obj.TryGetNumberField(TEXT("soul"), Out.Soul);
		int32 TierInt = 0;
		Obj.TryGetNumberField(TEXT("tier"), TierInt);
		Out.AppliedSoulTier = static_cast<uint8>(FMath::Clamp(TierInt, 0, 5));
		Obj.TryGetNumberField(TEXT("stack"), Out.StackCount);
		Out.StackCount = FMath::Max(1, Out.StackCount);
		if (Obj.TryGetStringField(TEXT("c"), ContainerStr) && !ContainerStr.IsEmpty() && !ContainerStr.Equals(TEXT("None")))
		{
			Out.ContainerId = FName(*ContainerStr);
		}
		Obj.TryGetNumberField(TEXT("x"), Out.GridX);
		Obj.TryGetNumberField(TEXT("y"), Out.GridY);
		Obj.TryGetBoolField(TEXT("rot"), Out.bRotated);
		Obj.TryGetBoolField(TEXT("auto"), Out.bAutoCollect);
		Obj.TryGetBoolField(TEXT("new"), Out.bIsNewLoot);

		auto ReadRolls = [&Obj](const TCHAR* Field, TArray<FOutpostItemStatRoll>& Target)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.TryGetArrayField(Field, Arr) || !Arr) { return; }
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				const TSharedPtr<FJsonObject>* RObj = nullptr;
				if (!V.IsValid() || !V->TryGetObject(RObj) || !RObj || !RObj->IsValid()) { continue; }
				FString S;
				double Val = 0.0;
				if ((*RObj)->TryGetStringField(TEXT("s"), S) && (*RObj)->TryGetNumberField(TEXT("v"), Val))
				{
					Target.Add({ FName(*S), static_cast<float>(Val) });
				}
			}
		};
		ReadRolls(TEXT("bonus"), Out.BonusStats);
		ReadRolls(TEXT("pending"), Out.PendingSoulChoices);

		const TArray<TSharedPtr<FJsonValue>>* AttArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("att"), AttArr) && AttArr)
		{
			for (const TSharedPtr<FJsonValue>& V : *AttArr)
			{
				const TSharedPtr<FJsonObject>* PObj = nullptr;
				if (!V.IsValid() || !V->TryGetObject(PObj) || !PObj || !PObj->IsValid()) { continue; }
				int32 SlotInt = 0;
				double PartIdD = 0.0;
				FString PartDefStr;
				if ((*PObj)->TryGetNumberField(TEXT("slot"), SlotInt)
					&& (*PObj)->TryGetNumberField(TEXT("id"), PartIdD)
					&& (*PObj)->TryGetStringField(TEXT("def"), PartDefStr))
				{
					FOutpostAttachedPart Part;
					Part.Slot = static_cast<EOutpostWeaponAttachSlot>(SlotInt);
					Part.PartInstanceId = static_cast<int64>(FMath::RoundToInt64(PartIdD));
					Part.PartDefId = FName(*PartDefStr);
					Out.Attachments.Add(Part);
				}
			}
		}

		TArray<FString> ModStrings;
		if (Obj.TryGetStringArrayField(TEXT("mods"), ModStrings))
		{
			for (const FString& M : ModStrings)
			{
				if (!M.IsEmpty()) { Out.InstalledArmorMods.Add(FName(*M)); }
			}
		}
		return Out.InstanceId > 0;
	}
}

UOutpostInventoryComponent::UOutpostInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UOutpostInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Peers receive ONLY compact numeric visual IDs of visible gear.
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, VisibleEquipment, COND_None);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, ActiveWeaponSet, COND_None);
	// Full bag/box/mod/soul contents replicate strictly to the owning client.
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, OwnerSnapshotJson, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, bInCombat, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, TransactionSeq, COND_OwnerOnly);
}

void UOutpostInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	BindBeforeSaveHook();
}

void UOutpostInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindBeforeSaveHook();
	Super::EndPlay(EndPlayReason);
}

void UOutpostInventoryComponent::BindBeforeSaveHook()
{
	if (BeforeSaveHandle.IsValid())
	{
		return;
	}
	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
	{
		BeforeSaveHandle = Save->OnBeforeSave().AddUObject(this, &UOutpostInventoryComponent::HandleBeforeSave);
	}
}

void UOutpostInventoryComponent::UnbindBeforeSaveHook()
{
	if (!BeforeSaveHandle.IsValid())
	{
		return;
	}
	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
	{
		Save->OnBeforeSave().Remove(BeforeSaveHandle);
	}
	BeforeSaveHandle.Reset();
}

void UOutpostInventoryComponent::HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem)
{
	if (!SaveSubsystem || !bPersistenceEnabled || (BagItems.IsEmpty() && EquippedItems.IsEmpty()))
	{
		return;
	}
	FOutpostEquipmentSave EqSave = SaveSubsystem->GetEquipment();
	EqSave.EquippedSlot = ActiveWeaponSet;
	if (const FOutpostItemInstance* Main1 = GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main))
	{
		EqSave.PrimaryWeaponId = Main1->DefId;
		EqSave.WeaponSoul.Add(Main1->DefId, Main1->Soul);
	}
	if (const FOutpostItemInstance* Main2 = GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main))
	{
		EqSave.SecondaryWeaponId = Main2->DefId;
		EqSave.WeaponSoul.Add(Main2->DefId, Main2->Soul);
	}
	if (const FOutpostItemInstance* Pistol = GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm))
	{
		EqSave.SidearmWeaponId = Pistol->DefId;
		EqSave.WeaponSoul.Add(Pistol->DefId, Pistol->Soul);
	}
	EqSave.InventorySnapshotJson = ExportSnapshotJson();
	SaveSubsystem->SetEquipmentInMemory(EqSave);
}

bool UOutpostInventoryComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

const UOutpostItemDatabase* UOutpostInventoryComponent::GetDatabase() const
{
	return UOutpostItemDatabase::Find(this);
}

int64 UOutpostInventoryComponent::AllocateInstanceId()
{
	return NextInstanceId++;
}

void UOutpostInventoryComponent::OnRep_VisibleEquipment()
{
	InventoryChangedEvent.Broadcast(TransactionSeq);
}

void UOutpostInventoryComponent::OnRep_OwnerSnapshotJson()
{
	if (!HasServerAuthority() && !OwnerSnapshotJson.IsEmpty())
	{
		ImportSnapshotJson(OwnerSnapshotJson);
		InventoryChangedEvent.Broadcast(TransactionSeq);
	}
}

const FOutpostItemInstance* UOutpostInventoryComponent::FindItemById(int64 InstanceId, EOutpostEquipSlot* OutEquipSlot) const
{
	if (OutEquipSlot)
	{
		*OutEquipSlot = EOutpostEquipSlot::None;
	}
	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (Item.InstanceId == InstanceId)
		{
			return &Item;
		}
	}
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		if (Entry.Item.InstanceId == InstanceId)
		{
			if (OutEquipSlot) { *OutEquipSlot = Entry.Slot; }
			return &Entry.Item;
		}
	}
	return nullptr;
}

FOutpostItemInstance* UOutpostInventoryComponent::FindItemMutable(int64 InstanceId, int32* OutBagIdx, int32* OutEquipIdx)
{
	if (OutBagIdx) { *OutBagIdx = INDEX_NONE; }
	if (OutEquipIdx) { *OutEquipIdx = INDEX_NONE; }
	for (int32 i = 0; i < BagItems.Num(); ++i)
	{
		if (BagItems[i].InstanceId == InstanceId)
		{
			if (OutBagIdx) { *OutBagIdx = i; }
			return &BagItems[i];
		}
	}
	for (int32 i = 0; i < EquippedItems.Num(); ++i)
	{
		if (EquippedItems[i].Item.InstanceId == InstanceId)
		{
			if (OutEquipIdx) { *OutEquipIdx = i; }
			return &EquippedItems[i].Item;
		}
	}
	return nullptr;
}

const FOutpostItemInstance* UOutpostInventoryComponent::GetEquippedItem(EOutpostEquipSlot Slot) const
{
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		if (Entry.Slot == Slot)
		{
			return &Entry.Item;
		}
	}
	return nullptr;
}

const FOutpostItemInstance* UOutpostInventoryComponent::ResolveSidearmForSet(int32 SetIndex) const
{
	if (SetIndex == 1)
	{
		if (const FOutpostItemInstance* SecondPistol = GetEquippedItem(EOutpostEquipSlot::WeaponSet2Sidearm))
		{
			return SecondPistol;
		}
	}
	// Shared pistol rule: without a dedicated second pistol, Set 1's pistol applies to both sets.
	return GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm);
}

const FOutpostItemInstance* UOutpostInventoryComponent::ResolveMainWeaponForSet(int32 SetIndex) const
{
	return GetEquippedItem(SetIndex == 1 ? EOutpostEquipSlot::WeaponSet2Main : EOutpostEquipSlot::WeaponSet1Main);
}

EOutpostWeightClass UOutpostInventoryComponent::GetWeightClass(int32* OutPoints) const
{
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db)
	{
		if (OutPoints) { *OutPoints = 0; }
		return EOutpostWeightClass::Light;
	}
	TArray<FName> ArmorDefIds;
	static const EOutpostEquipSlot ArmorSlots[] = {
		EOutpostEquipSlot::Helmet,
		EOutpostEquipSlot::Chest,
		EOutpostEquipSlot::Gloves,
		EOutpostEquipSlot::Legs,
		EOutpostEquipSlot::Boots,
	};
	for (EOutpostEquipSlot Slot : ArmorSlots)
	{
		if (const FOutpostItemInstance* Piece = GetEquippedItem(Slot))
		{
			ArmorDefIds.Add(Piece->DefId);
		}
	}
	return Db->ComputeWeightClass(ArmorDefIds, OutPoints);
}

FOutpostComputedStats UOutpostInventoryComponent::ComputeTotalLoadoutStats() const
{
	FOutpostComputedStats Total;
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db)
	{
		return Total;
	}
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		// Only count the currently active weapon set's weapons (plus shared pistol) alongside armor & extras.
		if (Entry.Slot == EOutpostEquipSlot::WeaponSet1Main && ActiveWeaponSet != 0) { continue; }
		if (Entry.Slot == EOutpostEquipSlot::WeaponSet2Main && ActiveWeaponSet != 1) { continue; }
		if (Entry.Slot == EOutpostEquipSlot::WeaponSet2Sidearm && ActiveWeaponSet != 1) { continue; }
		if (Entry.Slot == EOutpostEquipSlot::WeaponSet1Sidearm && ActiveWeaponSet == 1 && GetEquippedItem(EOutpostEquipSlot::WeaponSet2Sidearm) != nullptr)
		{
			continue;
		}
		const FOutpostComputedStats Piece = Db->ComputeItemStats(Entry.Item);
		for (const TPair<FName, float>& Pair : Piece.Values)
		{
			Total.Values.FindOrAdd(Pair.Key) += Pair.Value;
		}
	}
	return Total;
}

TArray<int64> UOutpostInventoryComponent::FilterBagItemsForEquipSlot(EOutpostEquipSlot TargetEquipSlot) const
{
	TArray<int64> Matches;
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db)
	{
		return Matches;
	}
	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (const FOutpostItemDef* Def = Db->FindItem(Item.DefId))
		{
			if (OutpostGridRules::EquipSlotAcceptsCategory(TargetEquipSlot, Def->Category))
			{
				Matches.Add(Item.InstanceId);
			}
		}
	}
	return Matches;
}

TArray<int64> UOutpostInventoryComponent::SearchBagItems(const FString& Query) const
{
	TArray<int64> Matches;
	const FString Trimmed = Query.TrimStartAndEnd();
	const UOutpostItemDatabase* Db = GetDatabase();
	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (Trimmed.IsEmpty())
		{
			Matches.Add(Item.InstanceId);
			continue;
		}
		const FOutpostItemDef* Def = Db ? Db->FindItem(Item.DefId) : nullptr;
		const bool bMatch = Item.CustomName.Contains(Trimmed, ESearchCase::IgnoreCase)
			|| Item.DefId.ToString().Contains(Trimmed, ESearchCase::IgnoreCase)
			|| (Def && (Def->Name.Contains(Trimmed, ESearchCase::IgnoreCase) || Def->EffectText.Contains(Trimmed, ESearchCase::IgnoreCase)));
		if (bMatch)
		{
			Matches.Add(Item.InstanceId);
		}
	}
	return Matches;
}

bool UOutpostInventoryComponent::HasAnyItemReadyToRaiseSoul() const
{
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db)
	{
		return false;
	}
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		if (Db->CanRaiseSoul(Entry.Item)) { return true; }
	}
	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (Db->CanRaiseSoul(Item)) { return true; }
	}
	return false;
}

bool UOutpostInventoryComponent::VerifyNoDuplicates(FString* OutError) const
{
	TSet<int64> SeenIds;
	auto Track = [&](int64 Id, const TCHAR* Where) -> bool
	{
		if (Id <= 0)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid InstanceId %lld in %s"), Id, Where); }
			return false;
		}
		if (SeenIds.Contains(Id))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Duplicate InstanceId %lld detected in %s"), Id, Where); }
			return false;
		}
		SeenIds.Add(Id);
		return true;
	};

	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (!Track(Item.InstanceId, TEXT("BagItems"))) { return false; }
		for (const FOutpostAttachedPart& Part : Item.Attachments)
		{
			if (!Track(Part.PartInstanceId, TEXT("BagAttachment"))) { return false; }
		}
	}
	TSet<EOutpostEquipSlot> SeenSlots;
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		if (SeenSlots.Contains(Entry.Slot))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Duplicate EquipSlot %d"), static_cast<int32>(Entry.Slot)); }
			return false;
		}
		SeenSlots.Add(Entry.Slot);
		if (!Track(Entry.Item.InstanceId, TEXT("EquippedItems"))) { return false; }
		for (const FOutpostAttachedPart& Part : Entry.Item.Attachments)
		{
			if (!Track(Part.PartInstanceId, TEXT("EquippedAttachment"))) { return false; }
		}
	}
	return true;
}

int32 UOutpostInventoryComponent::GetContainerColumns(FName ContainerId, const UOutpostItemDatabase& Db) const
{
	return (ContainerId == BagContainerName) ? Db.GridConfig().BagColumns : Db.GridConfig().BoxColumns;
}

bool UOutpostInventoryComponent::ContainerAcceptsItem(
	FName ContainerId,
	const FOutpostItemDef& Def,
	const FOutpostItemInstance& Inst,
	const UOutpostItemDatabase& Db) const
{
	if (ContainerId == BagContainerName)
	{
		return true;
	}
	int64 BoxId = 0;
	if (!OutpostGridRules::IsBoxContainerId(ContainerId, BoxId))
	{
		return false;
	}
	const FOutpostItemInstance* BoxInst = FindItemById(BoxId);
	if (!BoxInst || BoxInst->ContainerId != BagContainerName)
	{
		return false;
	}
	const FOutpostItemDef* BoxDef = Db.FindItem(BoxInst->DefId);
	const FOutpostBoxRuleDef* BoxRule = BoxDef ? Db.FindBoxRule(BoxDef->BoxType) : nullptr;
	return BoxRule && OutpostGridRules::BoxAcceptsItem(*BoxRule, Def, Inst);
}

bool UOutpostInventoryComponent::PlaceItemIntoBagOrAutoBox(
	FOutpostItemInstance& Item,
	const UOutpostItemDatabase& Db,
	FName PreferredContainer)
{
	const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
	if (!Def)
	{
		return false;
	}
	if (BagItems.Num() >= Db.GridConfig().MaxTotalItems)
	{
		return false;
	}

	// Merge into existing stackable supply items first.
	if (Def->StackMax > 1)
	{
		for (FOutpostItemInstance& Existing : BagItems)
		{
			if (Existing.DefId == Item.DefId && Existing.StackCount < Def->StackMax)
			{
				const int32 Space = Def->StackMax - Existing.StackCount;
				const int32 Add = FMath::Min(Space, Item.StackCount);
				Existing.StackCount += Add;
				Existing.bIsNewLoot = Existing.bIsNewLoot || Item.bIsNewLoot;
				Item.StackCount -= Add;
				if (Item.StackCount <= 0)
				{
					return true;
				}
			}
		}
	}

	TArray<FName> CandidateContainers;
	if (!PreferredContainer.IsNone() && ContainerAcceptsItem(PreferredContainer, *Def, Item, Db))
	{
		CandidateContainers.Add(PreferredContainer);
	}
	// Auto-collecting boxes take matching items automatically (raster.js sammler() rule).
	if (Def->Category != EOutpostItemCategory::Box)
	{
		for (const FOutpostItemInstance& BoxCand : BagItems)
		{
			if (BoxCand.ContainerId != BagContainerName || !BoxCand.bAutoCollect)
			{
				continue;
			}
			const FName BoxContainer = OutpostGridRules::MakeBoxContainerId(BoxCand.InstanceId);
			if (ContainerAcceptsItem(BoxContainer, *Def, Item, Db))
			{
				CandidateContainers.AddUnique(BoxContainer);
			}
		}
	}
	CandidateContainers.AddUnique(BagContainerName);

	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	for (FName TargetContainer : CandidateContainers)
	{
		const int32 Cols = GetContainerColumns(TargetContainer, Db);
		int32 FreeX = 0, FreeY = 0;
		bool bFreeRot = false;
		if (OutpostGridRules::FindFirstFreeSpot(
			BagItems, GetBaseSize, TargetContainer, Cols, Db.GridConfig().MaxRows, Item.InstanceId,
			Def->GridWidth, Def->GridHeight, true, FreeX, FreeY, bFreeRot))
		{
			Item.ContainerId = TargetContainer;
			Item.GridX = FreeX;
			Item.GridY = FreeY;
			Item.bRotated = bFreeRot;
			BagItems.Add(Item);
			return true;
		}
	}
	return false;
}

void UOutpostInventoryComponent::RebuildVisibleEquipment()
{
	FOutpostVisibleEquipmentNet Net;
	const UOutpostItemDatabase* Db = GetDatabase();
	auto VisId = [Db](const FOutpostItemInstance* Inst) -> uint16
	{
		if (!Db || !Inst) { return 0; }
		const FOutpostItemDef* Def = Db->FindItem(Inst->DefId);
		return Def ? Def->VisualId : 0;
	};
	auto PartVisId = [Db](const FOutpostItemInstance* Weapon, EOutpostWeaponAttachSlot Slot) -> uint16
	{
		if (!Db || !Weapon) { return 0; }
		const FOutpostAttachedPart* Part = Weapon->FindAttachment(Slot);
		const FOutpostItemDef* Def = Part ? Db->FindItem(Part->PartDefId) : nullptr;
		return Def ? Def->VisualId : 0;
	};

	Net.HelmetVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Helmet));
	Net.ChestVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Chest));
	Net.GlovesVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Gloves));
	Net.LegsVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Legs));
	Net.BootsVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Boots));
	Net.DogTagsVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::DogTags));
	Net.InsigniaVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Insignia));
	Net.GogglesVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Goggles));
	Net.DeviceVisualId = VisId(GetEquippedItem(EOutpostEquipSlot::Device));

	const FOutpostItemInstance* ActiveMain = ResolveMainWeaponForSet(ActiveWeaponSet);
	Net.ActiveMainWeaponVisualId = VisId(ActiveMain);
	Net.ActiveSightVisualId = PartVisId(ActiveMain, EOutpostWeaponAttachSlot::Sight);
	Net.ActiveMagazineVisualId = PartVisId(ActiveMain, EOutpostWeaponAttachSlot::Magazine);
	Net.ActiveCharmVisualId = PartVisId(ActiveMain, EOutpostWeaponAttachSlot::Charm);
	Net.ActiveSealVisualId = PartVisId(ActiveMain, EOutpostWeaponAttachSlot::Seal);
	Net.ActiveSidearmVisualId = VisId(ResolveSidearmForSet(ActiveWeaponSet));
	Net.WeightClass = static_cast<uint8>(GetWeightClass());

	VisibleEquipment = Net;
}

void UOutpostInventoryComponent::CommitMutation()
{
	TransactionSeq++;
	RebuildVisibleEquipment();
	OwnerSnapshotJson = ExportSnapshotJson();
	if (bPersistenceEnabled)
	{
		SaveToProfile();
	}
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	InventoryChangedEvent.Broadcast(TransactionSeq);
}

EOutpostInventoryOpResult UOutpostInventoryComponent::ValidateTransactionPreconditions(uint32 ExpectedSeq, bool bCheckCombatLock) const
{
	if (!HasServerAuthority())
	{
		return EOutpostInventoryOpResult::NotAuthority;
	}
	if (bTransactionLocked)
	{
		return EOutpostInventoryOpResult::TransactionInProgress;
	}
	if (!GetDatabase() || !GetDatabase()->IsLoaded())
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}
	if (ExpectedSeq != TransactionSeq)
	{
		return EOutpostInventoryOpResult::StaleTransaction;
	}
	if (bCheckCombatLock && bInCombat)
	{
		return EOutpostInventoryOpResult::BlockedInCombat;
	}
	return EOutpostInventoryOpResult::Success;
}

FString UOutpostInventoryComponent::ExportSnapshotJson() const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("v"), 1);
	Root->SetNumberField(TEXT("seq"), static_cast<double>(TransactionSeq));
	Root->SetNumberField(TEXT("nextId"), static_cast<double>(NextInstanceId));
	Root->SetNumberField(TEXT("set"), ActiveWeaponSet);

	TArray<TSharedPtr<FJsonValue>> BagArr;
	for (const FOutpostItemInstance& Item : BagItems)
	{
		BagArr.Add(MakeShared<FJsonValueObject>(InvItemToJson(Item)));
	}
	Root->SetArrayField(TEXT("bag"), BagArr);

	TArray<TSharedPtr<FJsonValue>> EqArr;
	for (const FOutpostEquippedSlotEntry& Entry : EquippedItems)
	{
		TSharedRef<FJsonObject> EObj = MakeShared<FJsonObject>();
		EObj->SetNumberField(TEXT("slot"), static_cast<int32>(Entry.Slot));
		EObj->SetObjectField(TEXT("item"), InvItemToJson(Entry.Item));
		EqArr.Add(MakeShared<FJsonValueObject>(EObj));
	}
	Root->SetArrayField(TEXT("eq"), EqArr);

	FString Output;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Root, Writer);
	return Output;
}

bool UOutpostInventoryComponent::ImportSnapshotJson(const FString& JsonText)
{
	if (JsonText.IsEmpty())
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	TArray<FOutpostItemInstance> ParsedBag;
	TArray<FOutpostEquippedSlotEntry> ParsedEq;
	int64 MaxSeenId = 0;

	auto BumpMax = [&MaxSeenId](const FOutpostItemInstance& Inst)
	{
		MaxSeenId = FMath::Max(MaxSeenId, Inst.InstanceId);
		for (const FOutpostAttachedPart& Part : Inst.Attachments)
		{
			MaxSeenId = FMath::Max(MaxSeenId, Part.PartInstanceId);
		}
	};

	const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
	if (Root->TryGetArrayField(TEXT("bag"), BagArr) && BagArr)
	{
		for (const TSharedPtr<FJsonValue>& V : *BagArr)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			FOutpostItemInstance Inst;
			if (V.IsValid() && V->TryGetObject(Obj) && Obj && Obj->IsValid() && InvJsonToItem(**Obj, Inst))
			{
				BumpMax(Inst);
				ParsedBag.Add(MoveTemp(Inst));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* EqArr = nullptr;
	if (Root->TryGetArrayField(TEXT("eq"), EqArr) && EqArr)
	{
		for (const TSharedPtr<FJsonValue>& V : *EqArr)
		{
			const TSharedPtr<FJsonObject>* EObj = nullptr;
			const TSharedPtr<FJsonObject>* ItemObj = nullptr;
			int32 SlotInt = 0;
			FOutpostItemInstance Inst;
			if (V.IsValid() && V->TryGetObject(EObj) && EObj && EObj->IsValid()
				&& (*EObj)->TryGetNumberField(TEXT("slot"), SlotInt)
				&& (*EObj)->TryGetObjectField(TEXT("item"), ItemObj) && ItemObj && ItemObj->IsValid()
				&& InvJsonToItem(**ItemObj, Inst))
			{
				BumpMax(Inst);
				FOutpostEquippedSlotEntry Entry;
				Entry.Slot = static_cast<EOutpostEquipSlot>(SlotInt);
				Entry.Item = MoveTemp(Inst);
				ParsedEq.Add(MoveTemp(Entry));
			}
		}
	}

	BagItems = MoveTemp(ParsedBag);
	EquippedItems = MoveTemp(ParsedEq);

	double NextIdD = 0.0;
	if (Root->TryGetNumberField(TEXT("nextId"), NextIdD))
	{
		NextInstanceId = FMath::Max(MaxSeenId + 1, static_cast<int64>(FMath::RoundToInt64(NextIdD)));
	}
	else
	{
		NextInstanceId = MaxSeenId + 1;
	}
	int32 SetInt = 0;
	if (Root->TryGetNumberField(TEXT("set"), SetInt))
	{
		ActiveWeaponSet = static_cast<uint8>(FMath::Clamp(SetInt, 0, 1));
	}
	RebuildVisibleEquipment();
	return VerifyNoDuplicates();
}

bool UOutpostInventoryComponent::SaveToProfile() const
{
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	if (!Save)
	{
		return false;
	}
	FOutpostEquipmentSave EqSave = Save->GetEquipment();
	EqSave.EquippedSlot = ActiveWeaponSet;
	if (const FOutpostItemInstance* Main1 = GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main))
	{
		EqSave.PrimaryWeaponId = Main1->DefId;
		EqSave.WeaponSoul.Add(Main1->DefId, Main1->Soul);
	}
	if (const FOutpostItemInstance* Main2 = GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main))
	{
		EqSave.SecondaryWeaponId = Main2->DefId;
		EqSave.WeaponSoul.Add(Main2->DefId, Main2->Soul);
	}
	if (const FOutpostItemInstance* Pistol = GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm))
	{
		EqSave.SidearmWeaponId = Pistol->DefId;
		EqSave.WeaponSoul.Add(Pistol->DefId, Pistol->Soul);
	}
	EqSave.InventorySnapshotJson = ExportSnapshotJson();
	return Save->SaveEquipment(EqSave);
}

bool UOutpostInventoryComponent::LoadFromProfile()
{
	const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	if (!Save)
	{
		return false;
	}
	const FString& Snap = Save->GetEquipment().InventorySnapshotJson;
	if (Snap.IsEmpty())
	{
		return false;
	}
	if (!ImportSnapshotJson(Snap))
	{
		return false;
	}
	OwnerSnapshotJson = ExportSnapshotJson();
	InventoryChangedEvent.Broadcast(TransactionSeq);
	return true;
}

void UOutpostInventoryComponent::InitializeLoadout(const FString& InOwnerPlayerId, bool bLoadFromSaveSubsystem)
{
	OwnerPlayerId = InOwnerPlayerId;
	bPersistenceEnabled = bLoadFromSaveSubsystem;
	if (bPersistenceEnabled)
	{
		BindBeforeSaveHook();
	}
	if (!HasServerAuthority())
	{
		return;
	}
	if (bLoadFromSaveSubsystem && LoadFromProfile() && (!BagItems.IsEmpty() || !EquippedItems.IsEmpty()))
	{
		return;
	}

	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return;
	}

	BagItems.Reset();
	EquippedItems.Reset();
	NextInstanceId = 1;
	ActiveWeaponSet = 0;

	// Equip starter loadout from items.json
	for (const FOutpostStarterEquipDef& EqDef : Db->StarterEquipped())
	{
		const FOutpostItemDef* Def = Db->FindItem(EqDef.DefId);
		if (!Def) { continue; }
		FOutpostItemInstance Inst;
		Inst.InstanceId = AllocateInstanceId();
		Inst.DefId = Def->Id;
		Inst.Level = EqDef.Level > 0 ? EqDef.Level : Def->DefaultLevel;
		Inst.Soul = FMath::Max(0, EqDef.Soul);
		Inst.AppliedSoulTier = static_cast<uint8>(Db->GetTierForRawSoul(Inst.Soul));
		if (!EqDef.SightDefId.IsNone() && Db->FindItem(EqDef.SightDefId))
		{
			FOutpostAttachedPart Sight;
			Sight.Slot = EOutpostWeaponAttachSlot::Sight;
			Sight.PartInstanceId = AllocateInstanceId();
			Sight.PartDefId = EqDef.SightDefId;
			Inst.Attachments.Add(Sight);
		}
		FOutpostEquippedSlotEntry Entry;
		Entry.Slot = EqDef.EquipSlot;
		Entry.Item = MoveTemp(Inst);
		EquippedItems.Add(MoveTemp(Entry));
	}

	// Place starter boxes & supplies into bag from items.json
	for (const FOutpostStarterBagDef& BagDef : Db->StarterBag())
	{
		const FOutpostItemDef* Def = Db->FindItem(BagDef.DefId);
		if (!Def) { continue; }
		FOutpostItemInstance Inst;
		Inst.InstanceId = AllocateInstanceId();
		Inst.DefId = Def->Id;
		Inst.Level = Def->DefaultLevel;
		Inst.Soul = Def->DefaultSoul;
		Inst.AppliedSoulTier = static_cast<uint8>(Db->GetTierForRawSoul(Inst.Soul));
		Inst.StackCount = FMath::Clamp(BagDef.Count, 1, Def->StackMax);
		if (Def->Category == EOutpostItemCategory::Box)
		{
			if (const FOutpostBoxRuleDef* Rule = Db->FindBoxRule(Def->BoxType))
			{
				Inst.bAutoCollect = Rule->bDefaultAutoCollect;
			}
		}
		PlaceItemIntoBagOrAutoBox(Inst, *Db, BagContainerName);
	}

	CommitMutation();
}

void UOutpostInventoryComponent::SetInCombat(bool bNewInCombat)
{
	if (!HasServerAuthority() || bInCombat == bNewInCombat)
	{
		return;
	}
	bInCombat = bNewInCombat;
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	InventoryChangedEvent.Broadcast(TransactionSeq);
}

int64 UOutpostInventoryComponent::ServerGrantItem(FName DefId, int32 Level, int32 Soul, int32 StackCount, bool bMarkNewLoot)
{
	if (!HasServerAuthority())
	{
		return 0;
	}
	const UOutpostItemDatabase* Db = GetDatabase();
	const FOutpostItemDef* Def = Db ? Db->FindItem(DefId) : nullptr;
	if (!Def)
	{
		return 0;
	}

	FOutpostItemInstance Inst;
	Inst.InstanceId = AllocateInstanceId();
	Inst.DefId = Def->Id;
	Inst.Level = Level > 0 ? Level : Def->DefaultLevel;
	Inst.Soul = Soul >= 0 ? Soul : Def->DefaultSoul;
	Inst.AppliedSoulTier = static_cast<uint8>(Db->GetTierForRawSoul(Inst.Soul));
	Inst.StackCount = FMath::Clamp(StackCount, 1, Def->StackMax);
	Inst.bIsNewLoot = bMarkNewLoot;
	if (Def->Category == EOutpostItemCategory::Box)
	{
		if (const FOutpostBoxRuleDef* Rule = Db->FindBoxRule(Def->BoxType))
		{
			Inst.bAutoCollect = Rule->bDefaultAutoCollect;
		}
	}

	const int64 GrantedId = Inst.InstanceId;
	if (!PlaceItemIntoBagOrAutoBox(Inst, *Db))
	{
		return 0;
	}
	CommitMutation();
	return GrantedId;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::AddSoul(int64 ItemInstanceId, int32 DeltaSoul)
{
	if (!HasServerAuthority())
	{
		return EOutpostInventoryOpResult::NotAuthority;
	}
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}
	if (DeltaSoul <= 0)
	{
		return EOutpostInventoryOpResult::Success;
	}
	FOutpostItemInstance* Item = FindItemMutable(ItemInstanceId);
	if (!Item)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}

	const bool bWasReady = Db->CanRaiseSoul(*Item);
	Item->Soul += DeltaSoul;
	const bool bNowReady = Db->CanRaiseSoul(*Item);

	// Sync weapon soul counter with UOutpostSaveSubsystem as well.
	if (bPersistenceEnabled)
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			Save->AddWeaponSoul(Item->DefId, DeltaSoul, false);
		}
	}

	CommitMutation();
	if (bNowReady && !bWasReady)
	{
		SoulReadyChangedEvent.Broadcast(ItemInstanceId, true);
	}
	return EOutpostInventoryOpResult::Success;
}

void UOutpostInventoryComponent::RollThreeSoulChoices(
	const FOutpostItemDef& Def,
	const FOutpostItemInstance& Item,
	const UOutpostItemDatabase& Db,
	int32 RollSeed,
	TArray<FOutpostItemStatRoll>& OutChoices) const
{
	OutChoices.Reset();
	TArray<const FOutpostSoulBonusRule*> Eligible;
	for (const FOutpostSoulBonusRule& Rule : Db.SoulBonusPool())
	{
		if (Rule.bWeaponOnly && !Def.IsWeapon()) { continue; }
		if (Rule.bArmorOnly && !Def.IsArmor() && !Def.IsExtraEquip()) { continue; }
		Eligible.Add(&Rule);
	}
	if (Eligible.IsEmpty())
	{
		return;
	}

	const int32 Seed = (RollSeed != 0)
		? RollSeed
		: static_cast<int32>(HashCombine(GetTypeHash(Item.InstanceId), HashCombine(::GetTypeHash(Item.AppliedSoulTier), ::GetTypeHash(Item.Soul))));
	FRandomStream Rng(Seed);

	const float TierScale = 1.f + 0.25f * static_cast<float>(Item.AppliedSoulTier);
	TArray<const FOutpostSoulBonusRule*> Pool = Eligible;
	while (OutChoices.Num() < 3 && !Pool.IsEmpty())
	{
		const int32 PickIdx = Rng.RandRange(0, Pool.Num() - 1);
		const FOutpostSoulBonusRule* Rule = Pool[PickIdx];
		Pool.RemoveAtSwap(PickIdx);
		const int32 MinI = FMath::Max(1, FMath::RoundToInt(Rule->MinVal * TierScale));
		const int32 MaxI = FMath::Max(MinI, FMath::RoundToInt(Rule->MaxVal * TierScale));
		OutChoices.Add({ Rule->Stat, static_cast<float>(Rng.RandRange(MinI, MaxI)) });
	}
}

int64 UOutpostInventoryComponent::SpawnPersonalLoot(
	const FString& TargetOwnerPlayerId,
	int32 EnemyLevel,
	float RarityBonus,
	const FVector& WorldPosCm,
	int32 RandomSeed)
{
	if (!HasServerAuthority() || TargetOwnerPlayerId.IsEmpty())
	{
		return 0;
	}
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db || !Db->IsLoaded() || Db->LootPool().IsEmpty())
	{
		return 0;
	}

	const int32 Seed = RandomSeed != 0
		? RandomSeed
		: static_cast<int32>(HashCombine(GetTypeHash(TargetOwnerPlayerId), ::GetTypeHash(NextLootId * 2654435761LL)));
	FRandomStream Rng(Seed);

	// Weighted roll across all 6 rarity tiers (Gray..Legendary), biased upward by RarityBonus for elites/bosses.
	float TotalWeight = 0.f;
	TArray<float> Weights;
	for (const FOutpostRarityDef& RDef : Db->Rarities())
	{
		const float TierBoost = (RDef.Tier == EOutpostRarity::Gray)
			? FMath::Max(0.15f, 1.f - RarityBonus * 0.25f)
			: (1.f + RarityBonus * static_cast<float>(RDef.Tier) * 0.45f);
		const float W = FMath::Max(0.01f, RDef.LootWeight * TierBoost);
		Weights.Add(W);
		TotalWeight += W;
	}
	float Pick = Rng.FRandRange(0.f, TotalWeight);
	EOutpostRarity RolledTier = EOutpostRarity::Gray;
	for (int32 i = 0; i < Weights.Num(); ++i)
	{
		Pick -= Weights[i];
		if (Pick <= 0.f)
		{
			RolledTier = Db->Rarities()[i].Tier;
			break;
		}
	}

	const FName DefId = Db->LootPool()[Rng.RandRange(0, Db->LootPool().Num() - 1)];
	const FOutpostItemDef* Def = Db->FindItem(DefId);
	if (!Def)
	{
		return 0;
	}

	const FOutpostRarityDef& RarityDef = Db->GetRarityDef(RolledTier);
	FOutpostItemInstance LootItem;
	LootItem.InstanceId = AllocateInstanceId();
	LootItem.DefId = Def->Id;
	LootItem.Level = FMath::Max(1, EnemyLevel > 0 ? EnemyLevel : Def->DefaultLevel);
	LootItem.bIsNewLoot = true;

	if (Def->IsWeapon() || Def->IsArmor() || Def->IsExtraEquip())
	{
		LootItem.Soul = RarityDef.MinSoul;
		LootItem.AppliedSoulTier = static_cast<uint8>(RolledTier);
		if (!Db->LootPrefixes().IsEmpty())
		{
			const FString& Prefix = Db->LootPrefixes()[Rng.RandRange(0, Db->LootPrefixes().Num() - 1)];
			LootItem.CustomName = FString::Printf(TEXT("%s %s"), *Prefix, *Def->Name);
		}
		// Roll initial bonus stats matching the rarity's BonusCount (0..5).
		TArray<const FOutpostSoulBonusRule*> Eligible;
		for (const FOutpostSoulBonusRule& Rule : Db->SoulBonusPool())
		{
			if (Rule.bWeaponOnly && !Def->IsWeapon()) { continue; }
			if (Rule.bArmorOnly && !Def->IsArmor() && !Def->IsExtraEquip()) { continue; }
			Eligible.Add(&Rule);
		}
		for (int32 b = 0; b < RarityDef.BonusCount && !Eligible.IsEmpty(); ++b)
		{
			const int32 Idx = Rng.RandRange(0, Eligible.Num() - 1);
			const FOutpostSoulBonusRule* Rule = Eligible[Idx];
			Eligible.RemoveAtSwap(Idx);
			const int32 Val = Rng.RandRange(FMath::RoundToInt(Rule->MinVal), FMath::RoundToInt(Rule->MaxVal));
			LootItem.BonusStats.Add({ Rule->Stat, static_cast<float>(Val) });
		}
	}

	FOutpostPersonalLootDrop Drop;
	Drop.LootId = NextLootId++;
	Drop.OwnerPlayerId = TargetOwnerPlayerId;
	Drop.Item = MoveTemp(LootItem);
	Drop.WorldPosCm = WorldPosCm;
	Drop.bClaimed = false;
	const int64 CreatedLootId = Drop.LootId;
	PersonalLootDrops.Add(MoveTemp(Drop));
	return CreatedLootId;
}

// --- Client-facing requests (route to Server RPC when not on authority) ---

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestMoveItem(int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerMoveItem(InstanceId, TargetContainerId, GridX, GridY, bRotated, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 BagIdx = INDEX_NONE;
	FOutpostItemInstance* Item = FindItemMutable(InstanceId, &BagIdx, nullptr);
	if (!Item || BagIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* Def = Db.FindItem(Item->DefId);
	if (!Def || !ContainerAcceptsItem(TargetContainerId, *Def, *Item, Db))
	{
		return EOutpostInventoryOpResult::InvalidContainer;
	}

	const int32 Cols = GetContainerColumns(TargetContainerId, Db);
	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	int32 FinalX = GridX;
	int32 FinalY = GridY;
	bool bFinalRot = bRotated;
	if (GridX < 0 || GridY < 0)
	{
		// Auto-place into the first free spot of TargetContainerId (matches raster.js lege(item, container)).
		if (!OutpostGridRules::FindFirstFreeSpot(
			BagItems, GetBaseSize, TargetContainerId, Cols, Db.GridConfig().MaxRows, InstanceId,
			Def->GridWidth, Def->GridHeight, true, FinalX, FinalY, bFinalRot))
		{
			return EOutpostInventoryOpResult::NoSpace;
		}
	}
	else
	{
		const FIntPoint Foot = OutpostGridRules::GetFootprint(Def->GridWidth, Def->GridHeight, bRotated);
		if (!OutpostGridRules::CanPlaceInContainer(
			BagItems, GetBaseSize, TargetContainerId, Cols, Db.GridConfig().MaxRows, InstanceId, GridX, GridY, Foot.X, Foot.Y))
		{
			return EOutpostInventoryOpResult::NoSpace;
		}
	}

	Item->ContainerId = TargetContainerId;
	Item->GridX = FinalX;
	Item->GridY = FinalY;
	Item->bRotated = bFinalRot;
	Item->bIsNewLoot = false;
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestAutoSort(uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerAutoSort(ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	// 1. Move matching items from main bag into auto-collecting boxes (raster.js raeume()).
	for (FOutpostItemInstance& Item : BagItems)
	{
		if (Item.ContainerId != BagContainerName) { continue; }
		const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
		if (!Def || Def->Category == EOutpostItemCategory::Box) { continue; }

		for (const FOutpostItemInstance& BoxInst : BagItems)
		{
			if (BoxInst.ContainerId != BagContainerName || !BoxInst.bAutoCollect) { continue; }
			const FName BoxContainer = OutpostGridRules::MakeBoxContainerId(BoxInst.InstanceId);
			if (ContainerAcceptsItem(BoxContainer, *Def, Item, Db))
			{
				Item.ContainerId = BoxContainer;
				break;
			}
		}
	}

	// 2. Pack bag and every box cleanly from top-left (largest & boxes first; weapons only rotate if it saves a row).
	TArray<FName> Containers;
	Containers.Add(BagContainerName);
	for (const FOutpostItemInstance& Item : BagItems)
	{
		const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
		if (Def && Def->Category == EOutpostItemCategory::Box)
		{
			Containers.AddUnique(OutpostGridRules::MakeBoxContainerId(Item.InstanceId));
		}
	}

	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	for (FName ContainerId : Containers)
	{
		TArray<int32> Indices;
		for (int32 i = 0; i < BagItems.Num(); ++i)
		{
			if (BagItems[i].ContainerId == ContainerId)
			{
				Indices.Add(i);
			}
		}
		Indices.Sort([&](int32 A, int32 B)
		{
			const FOutpostItemInstance& IA = BagItems[A];
			const FOutpostItemInstance& IB = BagItems[B];
			const FOutpostItemDef* DA = Db.FindItem(IA.DefId);
			const FOutpostItemDef* DB = Db.FindItem(IB.DefId);
			const int32 RankA = (DA && DA->Category == EOutpostItemCategory::Box ? 99 : 0) + (DA ? DA->GridWidth * DA->GridHeight : 1);
			const int32 RankB = (DB && DB->Category == EOutpostItemCategory::Box ? 99 : 0) + (DB ? DB->GridWidth * DB->GridHeight : 1);
			if (RankA != RankB) { return RankA > RankB; }
			const int32 Cmp = IA.DefId.ToString().Compare(IB.DefId.ToString());
			if (Cmp != 0) { return Cmp < 0; }
			return IA.Soul > IB.Soul;
		});

		const int32 Cols = GetContainerColumns(ContainerId, Db);
		TArray<FOutpostItemInstance> Placed;
		Placed.Reserve(Indices.Num());

		for (int32 Idx : Indices)
		{
			FOutpostItemInstance& Item = BagItems[Idx];
			const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
			const int32 BaseW = Def ? Def->GridWidth : 1;
			const int32 BaseH = Def ? Def->GridHeight : 1;

			int32 NormalX = 0, NormalY = 0;
			bool bNormRot = false;
			const bool bFoundNormal = OutpostGridRules::FindFirstFreeSpot(
				Placed, GetBaseSize, ContainerId, Cols, Db.GridConfig().MaxRows, Item.InstanceId,
				BaseW, BaseH, false, NormalX, NormalY, bNormRot);

			int32 BestX = NormalX, BestY = NormalY;
			bool bBestRot = false;
			bool bPlacedOk = bFoundNormal;

			if (!bFoundNormal || (Def && Def->Category == EOutpostItemCategory::MainWeapon))
			{
				int32 RotX = 0, RotY = 0;
				bool bDummyRot = false;
				if (OutpostGridRules::FindFirstFreeSpot(
					Placed, GetBaseSize, ContainerId, Cols, Db.GridConfig().MaxRows, Item.InstanceId,
					BaseH, BaseW, false, RotX, RotY, bDummyRot))
				{
					if (!bFoundNormal || (RotY + BaseW) < (NormalY + BaseH))
					{
						BestX = RotX;
						BestY = RotY;
						bBestRot = true;
						bPlacedOk = true;
					}
				}
			}

			if (!bPlacedOk)
			{
				// Safety guard: never overlap if a box somehow hits MaxRows; keep previous state intact.
				continue;
			}

			Item.GridX = BestX;
			Item.GridY = BestY;
			Item.bRotated = bBestRot;
			Placed.Add(Item);
		}
	}

	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestToggleBoxAutoCollect(int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerToggleBoxAutoCollect(BoxInstanceId, bAutoCollect, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();
	FOutpostItemInstance* BoxInst = FindItemMutable(BoxInstanceId);
	const FOutpostItemDef* Def = BoxInst ? Db.FindItem(BoxInst->DefId) : nullptr;
	if (!BoxInst || !Def || Def->Category != EOutpostItemCategory::Box)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	BoxInst->bAutoCollect = bAutoCollect;
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestEquipItem(int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerEquipItem(InstanceId, TargetSlot, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 BagIdx = INDEX_NONE;
	FOutpostItemInstance* BagItemPtr = FindItemMutable(InstanceId, &BagIdx, nullptr);
	if (!BagItemPtr || BagIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* Def = Db.FindItem(BagItemPtr->DefId);
	if (!Def || !OutpostGridRules::EquipSlotAcceptsCategory(TargetSlot, Def->Category))
	{
		return EOutpostInventoryOpResult::IncompatibleSlot;
	}

	// Atomic equip/swap: snapshot previous state for clean rollback if placing replaced item fails.
	const FOutpostItemInstance IncomingCopy = *BagItemPtr;
	const FName PreviousContainer = IncomingCopy.ContainerId;
	BagItems.RemoveAt(BagIdx);

	int32 ExistingEqIdx = INDEX_NONE;
	for (int32 i = 0; i < EquippedItems.Num(); ++i)
	{
		if (EquippedItems[i].Slot == TargetSlot)
		{
			ExistingEqIdx = i;
			break;
		}
	}

	if (ExistingEqIdx != INDEX_NONE)
	{
		FOutpostItemInstance ReplacedItem = EquippedItems[ExistingEqIdx].Item;
		ReplacedItem.bIsNewLoot = false;
		if (!PlaceItemIntoBagOrAutoBox(ReplacedItem, Db, PreviousContainer))
		{
			// Rollback cleanly so nothing is lost or duplicated.
			BagItems.Insert(IncomingCopy, BagIdx);
			return EOutpostInventoryOpResult::NoSpace;
		}
		EquippedItems[ExistingEqIdx].Item = IncomingCopy;
		EquippedItems[ExistingEqIdx].Item.ContainerId = NAME_None;
		EquippedItems[ExistingEqIdx].Item.bIsNewLoot = false;
	}
	else
	{
		FOutpostEquippedSlotEntry NewEntry;
		NewEntry.Slot = TargetSlot;
		NewEntry.Item = IncomingCopy;
		NewEntry.Item.ContainerId = NAME_None;
		NewEntry.Item.bIsNewLoot = false;
		EquippedItems.Add(MoveTemp(NewEntry));
	}

	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestUnequipItem(EOutpostEquipSlot SourceSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerUnequipItem(SourceSlot, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 EqIdx = INDEX_NONE;
	for (int32 i = 0; i < EquippedItems.Num(); ++i)
	{
		if (EquippedItems[i].Slot == SourceSlot)
		{
			EqIdx = i;
			break;
		}
	}
	if (EqIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}

	FOutpostItemInstance ItemCopy = EquippedItems[EqIdx].Item;
	ItemCopy.bIsNewLoot = false;
	if (!PlaceItemIntoBagOrAutoBox(ItemCopy, Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}
	EquippedItems.RemoveAt(EqIdx);
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestSwitchWeaponSet(int32 NewSetIndex)
{
	if (!HasServerAuthority())
	{
		ServerSwitchWeaponSet(NewSetIndex);
		return EOutpostInventoryOpResult::Success;
	}
	// Switching between the two weapon sets is explicitly allowed even during combat.
	const uint8 Clamped = static_cast<uint8>(FMath::Clamp(NewSetIndex, 0, 1));
	if (ActiveWeaponSet != Clamped)
	{
		ActiveWeaponSet = Clamped;
		CommitMutation();
	}
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestAttachWeaponPart(int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerAttachWeaponPart(WeaponInstanceId, PartInstanceId, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	if (WeaponInstanceId == PartInstanceId)
	{
		return EOutpostInventoryOpResult::IncompatibleAttachment;
	}
	int32 PartBagIdx = INDEX_NONE;
	FOutpostItemInstance* PartItemPtr = FindItemMutable(PartInstanceId, &PartBagIdx, nullptr);
	if (!PartItemPtr || PartBagIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	FOutpostItemInstance* WeaponItem = FindItemMutable(WeaponInstanceId);
	if (!WeaponItem)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}

	const FOutpostItemDef* WeaponDef = Db.FindItem(WeaponItem->DefId);
	const FOutpostItemDef* PartDef = Db.FindItem(PartItemPtr->DefId);
	if (!WeaponDef || !PartDef
		|| !WeaponDef->IsWeapon()
		|| PartDef->Category != EOutpostItemCategory::WeaponAttachment
		|| PartDef->AttachSlot == EOutpostWeaponAttachSlot::None
		|| !WeaponDef->SupportedAttachSlots.Contains(PartDef->AttachSlot)
		|| !PartDef->CompatibleWeapons.Contains(WeaponDef->WeaponFamily))
	{
		return EOutpostInventoryOpResult::IncompatibleAttachment;
	}

	// Check if slot is already occupied (seals are permanent and cannot be replaced/removed).
	int32 ExistingAttIdx = INDEX_NONE;
	for (int32 i = 0; i < WeaponItem->Attachments.Num(); ++i)
	{
		if (WeaponItem->Attachments[i].Slot == PartDef->AttachSlot)
		{
			ExistingAttIdx = i;
			break;
		}
	}
	if (ExistingAttIdx != INDEX_NONE)
	{
		const FOutpostItemDef* ExistingDef = Db.FindItem(WeaponItem->Attachments[ExistingAttIdx].PartDefId);
		if (!ExistingDef || !ExistingDef->bRemovable)
		{
			return EOutpostInventoryOpResult::NotRemovable;
		}
	}

	const FOutpostItemInstance PartBackup = *PartItemPtr;
	const FName PrevContainer = PartBackup.ContainerId;
	BagItems.RemoveAt(PartBagIdx);

	// Re-acquire WeaponItem pointer after BagItems mutation!
	WeaponItem = FindItemMutable(WeaponInstanceId);
	if (!WeaponItem)
	{
		BagItems.Insert(PartBackup, PartBagIdx);
		return EOutpostInventoryOpResult::ItemNotFound;
	}

	if (ExistingAttIdx != INDEX_NONE)
	{
		FOutpostItemInstance ReturnedPart;
		ReturnedPart.InstanceId = WeaponItem->Attachments[ExistingAttIdx].PartInstanceId;
		ReturnedPart.DefId = WeaponItem->Attachments[ExistingAttIdx].PartDefId;
		if (!PlaceItemIntoBagOrAutoBox(ReturnedPart, Db, PrevContainer))
		{
			BagItems.Insert(PartBackup, PartBagIdx);
			return EOutpostInventoryOpResult::NoSpace;
		}
		WeaponItem = FindItemMutable(WeaponInstanceId);
		WeaponItem->Attachments[ExistingAttIdx].PartInstanceId = PartBackup.InstanceId;
		WeaponItem->Attachments[ExistingAttIdx].PartDefId = PartBackup.DefId;
	}
	else
	{
		FOutpostAttachedPart Mounted;
		Mounted.Slot = PartDef->AttachSlot;
		Mounted.PartInstanceId = PartBackup.InstanceId;
		Mounted.PartDefId = PartBackup.DefId;
		WeaponItem->Attachments.Add(Mounted);
	}

	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestDetachWeaponPart(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerDetachWeaponPart(WeaponInstanceId, AttachSlot, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	FOutpostItemInstance* WeaponItem = FindItemMutable(WeaponInstanceId);
	if (!WeaponItem)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	int32 AttIdx = INDEX_NONE;
	for (int32 i = 0; i < WeaponItem->Attachments.Num(); ++i)
	{
		if (WeaponItem->Attachments[i].Slot == AttachSlot)
		{
			AttIdx = i;
			break;
		}
	}
	if (AttIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* PartDef = Db.FindItem(WeaponItem->Attachments[AttIdx].PartDefId);
	if (!PartDef || !PartDef->bRemovable || AttachSlot == EOutpostWeaponAttachSlot::Seal)
	{
		return EOutpostInventoryOpResult::NotRemovable;
	}

	FOutpostItemInstance Detached;
	Detached.InstanceId = WeaponItem->Attachments[AttIdx].PartInstanceId;
	Detached.DefId = WeaponItem->Attachments[AttIdx].PartDefId;
	if (!PlaceItemIntoBagOrAutoBox(Detached, Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}

	// Re-acquire WeaponItem pointer after BagItems grew.
	WeaponItem = FindItemMutable(WeaponInstanceId);
	if (WeaponItem && WeaponItem->Attachments.IsValidIndex(AttIdx))
	{
		WeaponItem->Attachments.RemoveAt(AttIdx);
	}
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestInstallArmorMod(int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerInstallArmorMod(ArmorInstanceId, ModInstanceId, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 ModBagIdx = INDEX_NONE;
	FOutpostItemInstance* ModItem = FindItemMutable(ModInstanceId, &ModBagIdx, nullptr);
	FOutpostItemInstance* ArmorItem = FindItemMutable(ArmorInstanceId);
	if (!ModItem || ModBagIdx == INDEX_NONE || !ArmorItem)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* ArmorDef = Db.FindItem(ArmorItem->DefId);
	const FOutpostItemDef* ModDef = Db.FindItem(ModItem->DefId);
	if (!ArmorDef || !ModDef
		|| !ArmorDef->IsArmor()
		|| ModDef->Category != EOutpostItemCategory::ArmorMod
		|| ModDef->TargetArmorCategory != ArmorDef->Category)
	{
		return EOutpostInventoryOpResult::IncompatibleAttachment;
	}
	const int32 MaxSlots = Db.GetArmorModSlotCount(*ArmorItem);
	if (ArmorItem->InstalledArmorMods.Num() >= MaxSlots)
	{
		return EOutpostInventoryOpResult::ArmorModSlotsFull;
	}

	const FName ModDefId = ModItem->DefId;
	BagItems.RemoveAt(ModBagIdx);
	ArmorItem = FindItemMutable(ArmorInstanceId);
	if (ArmorItem)
	{
		ArmorItem->InstalledArmorMods.Add(ModDefId);
	}
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestRaiseSoul(int64 ItemInstanceId, uint32 ExpectedSeq, int32 OptionalRollSeed)
{
	if (!HasServerAuthority())
	{
		ServerRaiseSoul(ItemInstanceId, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	FOutpostItemInstance* Item = FindItemMutable(ItemInstanceId);
	if (!Item)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* Def = Db.FindItem(Item->DefId);
	if (!Def || !Db.CanRaiseSoul(*Item))
	{
		return EOutpostInventoryOpResult::NotEnoughSoul;
	}

	// If 3 bonus choices were already rolled earlier, keep them unchanged so restarting/relogging never rerolls!
	if (!Item->PendingSoulChoices.IsEmpty())
	{
		return EOutpostInventoryOpResult::Success;
	}

	RollThreeSoulChoices(*Def, *Item, Db, OptionalRollSeed, Item->PendingSoulChoices);
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestChooseSoulBonus(int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerChooseSoulBonus(ItemInstanceId, ChoiceIndex, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	FOutpostItemInstance* Item = FindItemMutable(ItemInstanceId);
	if (!Item)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	if (Item->PendingSoulChoices.IsEmpty())
	{
		return EOutpostInventoryOpResult::PendingSoulChoiceRequired;
	}
	if (!Item->PendingSoulChoices.IsValidIndex(ChoiceIndex))
	{
		return EOutpostInventoryOpResult::InvalidSoulChoice;
	}

	const FOutpostItemStatRoll Chosen = Item->PendingSoulChoices[ChoiceIndex];
	Item->BonusStats.Add(Chosen);
	Item->AppliedSoulTier = static_cast<uint8>(FMath::Min<int32>(static_cast<int32>(EOutpostRarity::Legendary), static_cast<int32>(Item->AppliedSoulTier) + 1));
	Item->PendingSoulChoices.Reset();

	CommitMutation();
	SoulReadyChangedEvent.Broadcast(ItemInstanceId, Db.CanRaiseSoul(*Item));
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestShredItem(int64 ItemInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerShredItem(ItemInstanceId, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 BagIdx = INDEX_NONE;
	FOutpostItemInstance* Item = FindItemMutable(ItemInstanceId, &BagIdx, nullptr);
	if (!Item || BagIdx == INDEX_NONE)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	const FOutpostItemDef* Def = Db.FindItem(Item->DefId);
	if (!Def || Def->Category == EOutpostItemCategory::Box || Def->Category == EOutpostItemCategory::Supply
		|| Def->ShredMaterialId.IsNone() || Def->ShredYield <= 0)
	{
		return EOutpostInventoryOpResult::CannotShredItemType;
	}
	if (Item->Soul > 0 || Item->AppliedSoulTier > 0 || !Db.CanShredItem(*Item))
	{
		return EOutpostInventoryOpResult::CannotShredSouledItem;
	}

	const TArray<FOutpostItemInstance> BagRollback = BagItems;
	const FOutpostItemInstance Backup = *Item;
	const FName MatId = Def->ShredMaterialId;
	const int32 Yield = Def->ShredYield;

	// Remove shredded item atomically, return any removable weapon attachments to bag/case, and grant salvaged material.
	BagItems.RemoveAt(BagIdx);

	for (const FOutpostAttachedPart& Part : Backup.Attachments)
	{
		const FOutpostItemDef* PartDef = Db.FindItem(Part.PartDefId);
		if (PartDef && PartDef->bRemovable && Part.Slot != EOutpostWeaponAttachSlot::Seal)
		{
			FOutpostItemInstance ReturnedPart;
			ReturnedPart.InstanceId = Part.PartInstanceId;
			ReturnedPart.DefId = Part.PartDefId;
			if (!PlaceItemIntoBagOrAutoBox(ReturnedPart, Db))
			{
				BagItems = BagRollback;
				return EOutpostInventoryOpResult::NoSpace;
			}
		}
	}

	FOutpostItemInstance MatInst;
	MatInst.InstanceId = AllocateInstanceId();
	MatInst.DefId = MatId;
	MatInst.StackCount = Yield;
	MatInst.bIsNewLoot = true;
	if (!PlaceItemIntoBagOrAutoBox(MatInst, Db))
	{
		BagItems = BagRollback;
		return EOutpostInventoryOpResult::NoSpace;
	}

	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestClaimPersonalLoot(int64 LootId, const FString& RequestingPlayerId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		ServerClaimPersonalLoot(LootId, RequestingPlayerId, ExpectedSeq);
		return EOutpostInventoryOpResult::Success;
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	int32 DropIdx = INDEX_NONE;
	for (int32 i = 0; i < PersonalLootDrops.Num(); ++i)
	{
		if (PersonalLootDrops[i].LootId == LootId)
		{
			DropIdx = i;
			break;
		}
	}
	if (DropIdx == INDEX_NONE || PersonalLootDrops[DropIdx].bClaimed)
	{
		return EOutpostInventoryOpResult::LootNotFound;
	}
	if (PersonalLootDrops[DropIdx].OwnerPlayerId != RequestingPlayerId)
	{
		return EOutpostInventoryOpResult::LootNotOwnedByPlayer;
	}

	FOutpostItemInstance ClaimedItem = PersonalLootDrops[DropIdx].Item;
	ClaimedItem.bIsNewLoot = true;
	if (!PlaceItemIntoBagOrAutoBox(ClaimedItem, Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}
	PersonalLootDrops[DropIdx].bClaimed = true;
	PersonalLootDrops.RemoveAt(DropIdx);
	CommitMutation();
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestMarkItemSeen(int64 InstanceId)
{
	FOutpostItemInstance* Item = FindItemMutable(InstanceId);
	if (!Item)
	{
		return EOutpostInventoryOpResult::ItemNotFound;
	}
	if (Item->bIsNewLoot)
	{
		Item->bIsNewLoot = false;
		if (HasServerAuthority())
		{
			CommitMutation();
		}
		else
		{
			InventoryChangedEvent.Broadcast(TransactionSeq);
		}
	}
	return EOutpostInventoryOpResult::Success;
}

// --- Server RPC trampolines ---

void UOutpostInventoryComponent::ServerMoveItem_Implementation(int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq)
{
	RequestMoveItem(InstanceId, TargetContainerId, GridX, GridY, bRotated, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerAutoSort_Implementation(uint32 ExpectedSeq)
{
	RequestAutoSort(ExpectedSeq);
}

void UOutpostInventoryComponent::ServerToggleBoxAutoCollect_Implementation(int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq)
{
	RequestToggleBoxAutoCollect(BoxInstanceId, bAutoCollect, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerEquipItem_Implementation(int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq)
{
	RequestEquipItem(InstanceId, TargetSlot, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerUnequipItem_Implementation(EOutpostEquipSlot SourceSlot, uint32 ExpectedSeq)
{
	RequestUnequipItem(SourceSlot, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerSwitchWeaponSet_Implementation(int32 NewSetIndex)
{
	RequestSwitchWeaponSet(NewSetIndex);
}

void UOutpostInventoryComponent::ServerAttachWeaponPart_Implementation(int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq)
{
	RequestAttachWeaponPart(WeaponInstanceId, PartInstanceId, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerDetachWeaponPart_Implementation(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, uint32 ExpectedSeq)
{
	RequestDetachWeaponPart(WeaponInstanceId, AttachSlot, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerInstallArmorMod_Implementation(int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq)
{
	RequestInstallArmorMod(ArmorInstanceId, ModInstanceId, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerRaiseSoul_Implementation(int64 ItemInstanceId, uint32 ExpectedSeq)
{
	RequestRaiseSoul(ItemInstanceId, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerChooseSoulBonus_Implementation(int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq)
{
	RequestChooseSoulBonus(ItemInstanceId, ChoiceIndex, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerShredItem_Implementation(int64 ItemInstanceId, uint32 ExpectedSeq)
{
	RequestShredItem(ItemInstanceId, ExpectedSeq);
}

void UOutpostInventoryComponent::ServerClaimPersonalLoot_Implementation(int64 LootId, const FString& RequestingPlayerId, uint32 ExpectedSeq)
{
	RequestClaimPersonalLoot(LootId, RequestingPlayerId, ExpectedSeq);
}
