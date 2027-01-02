#include "OutpostInventory.h"

#include "CoreGlobals.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostGameMode.h"
#include "OutpostHud.h"
#include "OutpostQuest.h"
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
		if (Item.SavedMagazine >= -1) { Obj->SetNumberField(TEXT("mag"), Item.SavedMagazine); }
		if (Item.SavedReserve >= -1) { Obj->SetNumberField(TEXT("res"), Item.SavedReserve); }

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
		if (!Item.DroneBuildCode.IsEmpty())
		{
			Obj->SetStringField(TEXT("drone"), Item.DroneBuildCode);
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
		if (Out.InstanceId <= 0)
		{
			return false;
		}
		Out.DefId = FName(*DefStr);
		Obj.TryGetStringField(TEXT("name"), Out.CustomName);
		Obj.TryGetNumberField(TEXT("lv"), Out.Level);
		if (Out.Level < 1) { Out.Level = 1; }
		Obj.TryGetNumberField(TEXT("soul"), Out.Soul);
		if (Out.Soul < 0) { return false; }
		int32 TierInt = 0;
		Obj.TryGetNumberField(TEXT("tier"), TierInt);
		if (TierInt < 0 || TierInt > static_cast<int32>(EOutpostRarity::Legendary))
		{
			return false;
		}
		Out.AppliedSoulTier = static_cast<uint8>(TierInt);
		Obj.TryGetNumberField(TEXT("stack"), Out.StackCount);
		if (Out.StackCount < 1)
		{
			return false;
		}
		if (Obj.TryGetStringField(TEXT("c"), ContainerStr) && !ContainerStr.IsEmpty() && !ContainerStr.Equals(TEXT("None")))
		{
			Out.ContainerId = FName(*ContainerStr);
		}
		Obj.TryGetNumberField(TEXT("x"), Out.GridX);
		Obj.TryGetNumberField(TEXT("y"), Out.GridY);
		Obj.TryGetBoolField(TEXT("rot"), Out.bRotated);
		Obj.TryGetBoolField(TEXT("auto"), Out.bAutoCollect);
		Obj.TryGetBoolField(TEXT("new"), Out.bIsNewLoot);
		Obj.TryGetStringField(TEXT("drone"), Out.DroneBuildCode);
		int32 MagInt = -2, ResInt = -2;
		if (Obj.TryGetNumberField(TEXT("mag"), MagInt) && MagInt >= 0) { Out.SavedMagazine = MagInt; }
		if (Obj.TryGetNumberField(TEXT("res"), ResInt) && ResInt >= -1) { Out.SavedReserve = ResInt; }

		auto ReadRolls = [&Obj](const TCHAR* Field, TArray<FOutpostItemStatRoll>& Target) -> bool
		{
			if (!Obj.HasField(Field)) { return true; }
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.TryGetArrayField(Field, Arr) || !Arr) { return false; }
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				const TSharedPtr<FJsonObject>* RObj = nullptr;
				FString S;
				double Val = 0.0;
				if (!V.IsValid() || !V->TryGetObject(RObj) || !RObj || !RObj->IsValid()
					|| !(*RObj)->TryGetStringField(TEXT("s"), S) || S.IsEmpty()
					|| !(*RObj)->TryGetNumberField(TEXT("v"), Val))
				{
					return false;
				}
				Target.Add({ FName(*S), static_cast<float>(Val) });
			}
			return true;
		};
		if (!ReadRolls(TEXT("bonus"), Out.BonusStats) || !ReadRolls(TEXT("pending"), Out.PendingSoulChoices))
		{
			return false;
		}

		if (Obj.HasField(TEXT("att")))
		{
			const TArray<TSharedPtr<FJsonValue>>* AttArr = nullptr;
			if (!Obj.TryGetArrayField(TEXT("att"), AttArr) || !AttArr) { return false; }
			for (const TSharedPtr<FJsonValue>& V : *AttArr)
			{
				const TSharedPtr<FJsonObject>* PObj = nullptr;
				int32 SlotInt = 0;
				double PartIdD = 0.0;
				FString PartDefStr;
				if (!V.IsValid() || !V->TryGetObject(PObj) || !PObj || !PObj->IsValid()
					|| !(*PObj)->TryGetNumberField(TEXT("slot"), SlotInt)
					|| !(*PObj)->TryGetNumberField(TEXT("id"), PartIdD)
					|| !(*PObj)->TryGetStringField(TEXT("def"), PartDefStr)
					|| PartDefStr.IsEmpty()
					|| SlotInt <= 0 || SlotInt > static_cast<int32>(EOutpostWeaponAttachSlot::Seal))
				{
					return false;
				}
				FOutpostAttachedPart Part;
				Part.Slot = static_cast<EOutpostWeaponAttachSlot>(SlotInt);
				Part.PartInstanceId = static_cast<int64>(FMath::RoundToInt64(PartIdD));
				Part.PartDefId = FName(*PartDefStr);
				if (Part.PartInstanceId <= 0)
				{
					return false;
				}
				Out.Attachments.Add(Part);
			}
		}

		if (Obj.HasField(TEXT("mods")))
		{
			TArray<FString> ModStrings;
			if (!Obj.TryGetStringArrayField(TEXT("mods"), ModStrings))
			{
				return false;
			}
			for (const FString& M : ModStrings)
			{
				if (M.IsEmpty()) { return false; }
				Out.InstalledArmorMods.Add(FName(*M));
			}
		}
		return true;
	}

	void SanitizeItemAttachmentsAndMods(FOutpostItemInstance& Item, const UOutpostItemDatabase& Db, TArray<FString>& OutQuarantined)
	{
		const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
		if (!Def)
		{
			return;
		}
		Item.StackCount = FMath::Clamp(Item.StackCount, 1, FMath::Max(1, Def->StackMax));

		// Validate weapon attachments against weapon family & supported slots; drop/quarantine only invalid parts.
		TSet<EOutpostWeaponAttachSlot> SeenSlots;
		for (int32 i = Item.Attachments.Num() - 1; i >= 0; --i)
		{
			const FOutpostAttachedPart& Part = Item.Attachments[i];
			const FOutpostItemDef* PartDef = Db.FindItem(Part.PartDefId);
			const bool bValidPart = Def->IsWeapon()
				&& PartDef != nullptr
				&& PartDef->Category == EOutpostItemCategory::WeaponAttachment
				&& Part.PartInstanceId > 0
				&& PartDef->AttachSlot == Part.Slot
				&& Def->SupportedAttachSlots.Contains(Part.Slot)
				&& PartDef->CompatibleWeapons.Contains(Def->WeaponFamily)
				&& !SeenSlots.Contains(Part.Slot);
			if (!bValidPart)
			{
				OutQuarantined.Add(FString::Printf(TEXT("invalid_attachment:%s_on_%s"), *Part.PartDefId.ToString(), *Item.DefId.ToString()));
				Item.Attachments.RemoveAt(i);
			}
			else
			{
				SeenSlots.Add(Part.Slot);
			}
		}

		// Validate permanent armor mods against target armor category & rarity slot cap.
		const int32 MaxModSlots = Def->IsArmor() ? Db.GetArmorModSlotCount(Item) : 0;
		for (int32 i = Item.InstalledArmorMods.Num() - 1; i >= 0; --i)
		{
			const FName ModId = Item.InstalledArmorMods[i];
			const FOutpostItemDef* ModDef = Db.FindItem(ModId);
			const bool bValidMod = Def->IsArmor()
				&& ModDef != nullptr
				&& ModDef->Category == EOutpostItemCategory::ArmorMod
				&& ModDef->TargetArmorCategory == Def->Category;
			if (!bValidMod)
			{
				OutQuarantined.Add(FString::Printf(TEXT("invalid_armor_mod:%s_on_%s"), *ModId.ToString(), *Item.DefId.ToString()));
				Item.InstalledArmorMods.RemoveAt(i);
			}
		}
		while (Item.InstalledArmorMods.Num() > MaxModSlots)
		{
			const FName ExcessMod = Item.InstalledArmorMods.Pop();
			OutQuarantined.Add(FString::Printf(TEXT("excess_armor_mod:%s_on_%s"), *ExcessMod.ToString(), *Item.DefId.ToString()));
		}
	}
}

// --- FastArray callbacks ---

void FOutpostRepBagArray::PreReplicatedRemove(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepBagArray::PostReplicatedAdd(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepBagArray::PostReplicatedChange(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepEquipArray::PreReplicatedRemove(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepEquipArray::PostReplicatedAdd(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepEquipArray::PostReplicatedChange(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepLootArray::PreReplicatedRemove(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepLootArray::PostReplicatedAdd(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

void FOutpostRepLootArray::PostReplicatedChange(const TArrayView<int32>&, int32)
{
	if (OwnerComponent) { OwnerComponent->OnFastArrayReplicated(); }
}

// --- UOutpostInventoryComponent ---

UOutpostInventoryComponent::UOutpostInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	ReplicatedBag.OwnerComponent = this;
	ReplicatedEquip.OwnerComponent = this;
	ReplicatedLoot.OwnerComponent = this;
}

void UOutpostInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Peers receive ONLY compact numeric visual IDs of visible gear.
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, VisibleEquipment, COND_None);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, ActiveWeaponSet, COND_None);
	// Full bag/box/mod/soul/loot contents replicate via delta FFastArraySerializer strictly to the owning client (never >64 KB JSON).
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, ReplicatedBag, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, ReplicatedEquip, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, ReplicatedLoot, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, bInCombat, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, TransactionSeq, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, OwnerPlayerId, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOutpostInventoryComponent, UnlockedDroneBlueprints, COND_OwnerOnly);
}

void UOutpostInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	ReplicatedBag.OwnerComponent = this;
	ReplicatedEquip.OwnerComponent = this;
	ReplicatedLoot.OwnerComponent = this;
	BindBeforeSaveHook();
}

void UOutpostInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SaveDebounceTimer);
	}
	if (bPendingDiskSave && bPersistenceEnabled && HasServerAuthority())
	{
		FlushPendingSave();
	}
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
	if (UsePerPlayerServerStorage())
	{
		FlushPendingSave();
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
	bPendingDiskSave = false;
}

bool UOutpostInventoryComponent::HasServerAuthority() const
{
	if (bSimulateRemoteClientForTests)
	{
		return false;
	}
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

bool UOutpostInventoryComponent::HasUniqueServerIdentity() const
{
	return !OwnerPlayerId.IsEmpty() && !OwnerPlayerId.Equals(TEXT("local"), ESearchCase::IgnoreCase);
}

bool UOutpostInventoryComponent::UsePerPlayerServerStorage() const
{
	if (bForcePerPlayerServerStorageForTests)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Standalone;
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

void UOutpostInventoryComponent::OnRep_ReplicatedBag()
{
	OnFastArrayReplicated();
}

void UOutpostInventoryComponent::OnRep_ReplicatedEquip()
{
	OnFastArrayReplicated();
}

void UOutpostInventoryComponent::OnRep_ReplicatedLoot()
{
	OnFastArrayReplicated();
}

void UOutpostInventoryComponent::OnRep_TransactionSeq()
{
	if (bFastArraySyncScheduled)
	{
		FlushFastArrayReplicationSync();
	}
	else if (!HasServerAuthority())
	{
		LastBroadcastTransactionSeq = TransactionSeq;
		LastBroadcastOwnerPlayerId = OwnerPlayerId;
		InventoryChangedEvent.Broadcast(TransactionSeq);
	}
}

void UOutpostInventoryComponent::OnRep_OwnerPlayerId()
{
	if (!HasServerAuthority())
	{
		if (!bFastArraySyncScheduled && (LastBroadcastTransactionSeq != TransactionSeq || LastBroadcastOwnerPlayerId != OwnerPlayerId))
		{
			LastBroadcastTransactionSeq = TransactionSeq;
			LastBroadcastOwnerPlayerId = OwnerPlayerId;
			InventoryChangedEvent.Broadcast(TransactionSeq);
		}
		if (AOutpostQuestState* QuestState = AOutpostQuestState::Find(GetWorld()))
		{
			QuestState->RefreshLocalClientState();
		}
	}
}

void UOutpostInventoryComponent::OnFastArrayReplicated()
{
	if (HasServerAuthority())
	{
		return;
	}
	// Defer cache rebuild + UI broadcast until the full replication bunch completes so items never flicker missing or duplicated!
	if (!bFastArraySyncScheduled)
	{
		bFastArraySyncScheduled = true;
		if (UWorld* World = GetWorld(); World && World->IsGameWorld() && !GIsAutomationTesting)
		{
			World->GetTimerManager().SetTimerForNextTick(this, &UOutpostInventoryComponent::FlushFastArrayReplicationSync);
		}
	}
}

void UOutpostInventoryComponent::FlushFastArrayReplicationSync()
{
	if (HasServerAuthority())
	{
		bFastArraySyncScheduled = false;
		return;
	}
	bFastArraySyncScheduled = false;
	RebuildLocalCacheFromFastArrays();
	LastBroadcastTransactionSeq = TransactionSeq;
	LastBroadcastOwnerPlayerId = OwnerPlayerId;
	InventoryChangedEvent.Broadcast(TransactionSeq);
}

void UOutpostInventoryComponent::RebuildLocalCacheFromFastArrays()
{
	BagItems.Reset(ReplicatedBag.Items.Num());
	for (const FOutpostRepBagEntry& E : ReplicatedBag.Items)
	{
		BagItems.Add(E.Item);
	}
	EquippedItems.Reset(ReplicatedEquip.Items.Num());
	for (const FOutpostRepEquipEntry& E : ReplicatedEquip.Items)
	{
		EquippedItems.Add(E.Entry);
	}
	PersonalLootDrops.Reset(ReplicatedLoot.Items.Num());
	for (const FOutpostRepLootEntry& E : ReplicatedLoot.Items)
	{
		PersonalLootDrops.Add(E.Drop);
	}
}

void UOutpostInventoryComponent::SyncFastArraysFromState()
{
	int32 DirtyOps = 0;

	// 1. Sync BagItems -> ReplicatedBag (mark ONLY changed/added/removed items dirty!)
	{
		TMap<int64, int32> DesiredIdxById;
		DesiredIdxById.Reserve(BagItems.Num());
		for (int32 i = 0; i < BagItems.Num(); ++i)
		{
			DesiredIdxById.Add(BagItems[i].InstanceId, i);
		}

		bool bAnyRemoved = false;
		for (int32 i = ReplicatedBag.Items.Num() - 1; i >= 0; --i)
		{
			const int64 RepId = ReplicatedBag.Items[i].Item.InstanceId;
			if (const int32* DesiredIdx = DesiredIdxById.Find(RepId))
			{
				if (ReplicatedBag.Items[i].Item != BagItems[*DesiredIdx])
				{
					ReplicatedBag.Items[i].Item = BagItems[*DesiredIdx];
					ReplicatedBag.MarkItemDirty(ReplicatedBag.Items[i]);
					DirtyOps++;
				}
				DesiredIdxById.Remove(RepId);
			}
			else
			{
				ReplicatedBag.Items.RemoveAtSwap(i);
				bAnyRemoved = true;
				DirtyOps++;
			}
		}
		if (bAnyRemoved)
		{
			ReplicatedBag.MarkArrayDirty();
		}
		for (const TPair<int64, int32>& Added : DesiredIdxById)
		{
			FOutpostRepBagEntry& NewEntry = ReplicatedBag.Items.AddDefaulted_GetRef();
			NewEntry.Item = BagItems[Added.Value];
			ReplicatedBag.MarkItemDirty(NewEntry);
			DirtyOps++;
		}
	}

	// 2. Sync EquippedItems -> ReplicatedEquip
	{
		TMap<EOutpostEquipSlot, int32> DesiredIdxBySlot;
		for (int32 i = 0; i < EquippedItems.Num(); ++i)
		{
			DesiredIdxBySlot.Add(EquippedItems[i].Slot, i);
		}

		bool bAnyRemoved = false;
		for (int32 i = ReplicatedEquip.Items.Num() - 1; i >= 0; --i)
		{
			const EOutpostEquipSlot RepSlot = ReplicatedEquip.Items[i].Entry.Slot;
			if (const int32* DesiredIdx = DesiredIdxBySlot.Find(RepSlot))
			{
				if (ReplicatedEquip.Items[i].Entry != EquippedItems[*DesiredIdx])
				{
					ReplicatedEquip.Items[i].Entry = EquippedItems[*DesiredIdx];
					ReplicatedEquip.MarkItemDirty(ReplicatedEquip.Items[i]);
					DirtyOps++;
				}
				DesiredIdxBySlot.Remove(RepSlot);
			}
			else
			{
				ReplicatedEquip.Items.RemoveAtSwap(i);
				bAnyRemoved = true;
				DirtyOps++;
			}
		}
		if (bAnyRemoved)
		{
			ReplicatedEquip.MarkArrayDirty();
		}
		for (const TPair<EOutpostEquipSlot, int32>& Added : DesiredIdxBySlot)
		{
			FOutpostRepEquipEntry& NewEntry = ReplicatedEquip.Items.AddDefaulted_GetRef();
			NewEntry.Entry = EquippedItems[Added.Value];
			ReplicatedEquip.MarkItemDirty(NewEntry);
			DirtyOps++;
		}
	}

	// 3. Sync PersonalLootDrops -> ReplicatedLoot
	{
		TMap<int64, int32> DesiredIdxByLootId;
		for (int32 i = 0; i < PersonalLootDrops.Num(); ++i)
		{
			DesiredIdxByLootId.Add(PersonalLootDrops[i].LootId, i);
		}

		bool bAnyRemoved = false;
		for (int32 i = ReplicatedLoot.Items.Num() - 1; i >= 0; --i)
		{
			const int64 RepLootId = ReplicatedLoot.Items[i].Drop.LootId;
			if (const int32* DesiredIdx = DesiredIdxByLootId.Find(RepLootId))
			{
				if (ReplicatedLoot.Items[i].Drop != PersonalLootDrops[*DesiredIdx])
				{
					ReplicatedLoot.Items[i].Drop = PersonalLootDrops[*DesiredIdx];
					ReplicatedLoot.MarkItemDirty(ReplicatedLoot.Items[i]);
					DirtyOps++;
				}
				DesiredIdxByLootId.Remove(RepLootId);
			}
			else
			{
				ReplicatedLoot.Items.RemoveAtSwap(i);
				bAnyRemoved = true;
				DirtyOps++;
			}
		}
		if (bAnyRemoved)
		{
			ReplicatedLoot.MarkArrayDirty();
		}
		for (const TPair<int64, int32>& Added : DesiredIdxByLootId)
		{
			FOutpostRepLootEntry& NewEntry = ReplicatedLoot.Items.AddDefaulted_GetRef();
			NewEntry.Drop = PersonalLootDrops[Added.Value];
			ReplicatedLoot.MarkItemDirty(NewEntry);
			DirtyOps++;
		}
	}

	LastFastArrayDirtyCount = DirtyOps;
}

void UOutpostInventoryComponent::SetSimulateRemoteClientForTests(bool bSimulateRemote, UOutpostInventoryComponent* InServerTarget)
{
	bSimulateRemoteClientForTests = bSimulateRemote;
	TestServerTarget = InServerTarget;
	bClientOpInFlight = false;
	PendingClientOps.Reset();
}

void UOutpostInventoryComponent::SyncClientMirrorFromServerForTests(const UOutpostInventoryComponent& ServerSource)
{
	// Simulates receiving a replication bunch: individual FastArray callbacks defer until consolidated FlushFastArrayReplicationSync().
	VisibleEquipment = ServerSource.VisibleEquipment;
	ActiveWeaponSet = ServerSource.ActiveWeaponSet;
	bInCombat = ServerSource.bInCombat;
	TransactionSeq = ServerSource.TransactionSeq;
	OwnerPlayerId = ServerSource.OwnerPlayerId;
	UnlockedDroneBlueprints = ServerSource.UnlockedDroneBlueprints;
	ReplicatedBag.Items = ServerSource.ReplicatedBag.Items;
	ReplicatedEquip.Items = ServerSource.ReplicatedEquip.Items;
	ReplicatedLoot.Items = ServerSource.ReplicatedLoot.Items;
	OnFastArrayReplicated();
	OnRep_TransactionSeq();
	OnRep_OwnerPlayerId();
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

FName UOutpostInventoryComponent::GetActiveWeaponDefId(bool bSidearm) const
{
	const FOutpostItemInstance* Weapon = bSidearm ? ResolveSidearmForSet(ActiveWeaponSet) : ResolveMainWeaponForSet(ActiveWeaponSet);
	return Weapon ? Weapon->DefId : NAME_None;
}

int32 UOutpostInventoryComponent::GetActiveMagazineCapacity(int32 FallbackMag, bool bSidearm) const
{
	const FOutpostComputedStats Stats = GetActiveWeaponStats(bSidearm);
	const float Mag = Stats.Get(TEXT("mag"), 0.f);
	return Mag > 0.f ? FMath::Max(1, FMath::RoundToInt(Mag)) : FallbackMag;
}

FOutpostComputedStats UOutpostInventoryComponent::GetActiveWeaponStats(bool bSidearm) const
{
	const UOutpostItemDatabase* Db = GetDatabase();
	const FOutpostItemInstance* Weapon = bSidearm ? ResolveSidearmForSet(ActiveWeaponSet) : ResolveMainWeaponForSet(ActiveWeaponSet);
	return (Db && Weapon) ? Db->ComputeItemStats(*Weapon) : FOutpostComputedStats();
}

bool UOutpostInventoryComponent::GetItemAmmo(int64 InstanceId, int32& OutMagazine, int32& OutReserve) const
{
	const FOutpostItemInstance* Inst = FindItemById(InstanceId);
	if (!Inst || Inst->SavedMagazine < 0 || Inst->SavedReserve < -1)
	{
		return false;
	}
	OutMagazine = Inst->SavedMagazine;
	OutReserve = Inst->SavedReserve;
	return true;
}

bool UOutpostInventoryComponent::SetItemAmmo(int64 InstanceId, int32 Magazine, int32 Reserve, bool bScheduleSave)
{
	FOutpostItemInstance* Inst = FindItemMutable(InstanceId);
	if (!Inst)
	{
		return false;
	}
	const int32 ClampedMag = FMath::Max(0, Magazine);
	const int32 ClampedRes = FMath::Max(-1, Reserve);
	if (Inst->SavedMagazine == ClampedMag && Inst->SavedReserve == ClampedRes)
	{
		return true;
	}
	Inst->SavedMagazine = ClampedMag;
	Inst->SavedReserve = ClampedRes;
	if (bScheduleSave && HasServerAuthority())
	{
		MarkDirtyForSave();
	}
	return true;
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
	TSet<int64> SeenLootIds;
	for (const FOutpostPersonalLootDrop& Drop : PersonalLootDrops)
	{
		if (Drop.LootId <= 0 || SeenLootIds.Contains(Drop.LootId))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Duplicate or invalid LootId %lld"), Drop.LootId); }
			return false;
		}
		SeenLootIds.Add(Drop.LootId);
		if (!Track(Drop.Item.InstanceId, TEXT("PersonalLoot"))) { return false; }
	}
	return true;
}

bool UOutpostInventoryComponent::VerifyNoOverlaps(FString* OutError) const
{
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return true;
	}
	auto GetBaseSize = [Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db->FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	for (const FOutpostItemInstance& Item : BagItems)
	{
		const FOutpostItemDef* Def = Db->FindItem(Item.DefId);
		if (!Def)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Unknown DefId '%s'"), *Item.DefId.ToString()); }
			return false;
		}
		const int32 Cols = GetContainerColumns(Item.ContainerId, *Db);
		const FIntPoint Foot = OutpostGridRules::GetFootprint(Def->GridWidth, Def->GridHeight, Item.bRotated);
		const int32 EffectiveMaxRows = (Item.ContainerId == BagContainerName)
			? FMath::Max(Db->GridConfig().MaxRows, Item.GridY + Foot.Y)
			: Db->GridConfig().MaxRows;
		if (!OutpostGridRules::CanPlaceInContainer(
			BagItems, GetBaseSize, Item.ContainerId, Cols, EffectiveMaxRows,
			Item.InstanceId, Item.GridX, Item.GridY, Foot.X, Foot.Y))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Item %lld (%s) overlaps or exceeds bounds in container '%s' at (%d,%d)"),
					Item.InstanceId, *Item.DefId.ToString(), *Item.ContainerId.ToString(), Item.GridX, Item.GridY);
			}
			return false;
		}
	}
	return true;
}

int32 UOutpostInventoryComponent::GetContainerColumns(FName ContainerId, const UOutpostItemDatabase& Db) const
{
	return (ContainerId == BagContainerName) ? Db.GridConfig().BagColumns : Db.GridConfig().BoxColumns;
}

bool UOutpostInventoryComponent::ContainerAcceptsItemInArray(
	const TArray<FOutpostItemInstance>& Items,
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
	const FOutpostItemInstance* BoxInst = nullptr;
	for (const FOutpostItemInstance& Candidate : Items)
	{
		if (Candidate.InstanceId == BoxId)
		{
			BoxInst = &Candidate;
			break;
		}
	}
	if (!BoxInst || BoxInst->ContainerId != BagContainerName)
	{
		return false;
	}
	const FOutpostItemDef* BoxDef = Db.FindItem(BoxInst->DefId);
	const FOutpostBoxRuleDef* BoxRule = BoxDef ? Db.FindBoxRule(BoxDef->BoxType) : nullptr;
	return BoxRule && OutpostGridRules::BoxAcceptsItem(*BoxRule, Def, Inst);
}

bool UOutpostInventoryComponent::ContainerAcceptsItem(
	FName ContainerId,
	const FOutpostItemDef& Def,
	const FOutpostItemInstance& Inst,
	const UOutpostItemDatabase& Db) const
{
	return ContainerAcceptsItemInArray(BagItems, ContainerId, Def, Inst, Db);
}

bool UOutpostInventoryComponent::PlaceItemIntoBagOrAutoBox(
	FOutpostItemInstance& Item,
	const UOutpostItemDatabase& Db,
	FName PreferredContainer,
	int64* OutPlacedOrMergedId)
{
	if (OutPlacedOrMergedId)
	{
		*OutPlacedOrMergedId = 0;
	}
	const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
	if (!Def || Item.StackCount <= 0)
	{
		return false;
	}

	// Phase 1 (read-only plan): compute stack merges BEFORE mutating anything (atomic all-or-nothing!).
	TArray<TPair<int32, int32>> PlannedMerges;
	int32 Remaining = Item.StackCount;
	if (Def->StackMax > 1)
	{
		for (int32 i = 0; i < BagItems.Num() && Remaining > 0; ++i)
		{
			const FOutpostItemInstance& Existing = BagItems[i];
			if (Existing.DefId == Item.DefId && Existing.StackCount < Def->StackMax)
			{
				const int32 Space = Def->StackMax - Existing.StackCount;
				const int32 Add = FMath::Min(Space, Remaining);
				if (Add > 0)
				{
					PlannedMerges.Add({ i, Add });
					Remaining -= Add;
				}
			}
		}
	}

	// Phase 2 (read-only spot search): if any remainder needs a new grid slot, verify capacity and spot FIRST!
	FName ChosenContainer = NAME_None;
	int32 FreeX = 0, FreeY = 0;
	bool bFreeRot = false;
	if (Remaining > 0)
	{
		if (BagItems.Num() >= Db.GridConfig().MaxTotalItems)
		{
			return false;
		}
		TArray<FName> CandidateContainers;
		if (!PreferredContainer.IsNone() && ContainerAcceptsItem(PreferredContainer, *Def, Item, Db))
		{
			CandidateContainers.Add(PreferredContainer);
		}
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

		bool bFoundSpot = false;
		for (FName TargetContainer : CandidateContainers)
		{
			const int32 Cols = GetContainerColumns(TargetContainer, Db);
			if (OutpostGridRules::FindFirstFreeSpot(
				BagItems, GetBaseSize, TargetContainer, Cols, Db.GridConfig().MaxRows, Item.InstanceId,
				Def->GridWidth, Def->GridHeight, true, FreeX, FreeY, bFreeRot))
			{
				ChosenContainer = TargetContainer;
				bFoundSpot = true;
				break;
			}
		}
		if (!bFoundSpot)
		{
			// All-or-nothing: abort without increasing any existing stack!
			return false;
		}
	}

	// Phase 3 (commit): apply planned stack merges and optional remainder placement.
	int64 ResultId = 0;
	for (const TPair<int32, int32>& Merge : PlannedMerges)
	{
		FOutpostItemInstance& Target = BagItems[Merge.Key];
		Target.StackCount += Merge.Value;
		Target.bIsNewLoot = Target.bIsNewLoot || Item.bIsNewLoot;
		if (ResultId == 0)
		{
			ResultId = Target.InstanceId;
		}
	}
	if (Remaining > 0)
	{
		Item.StackCount = Remaining;
		Item.ContainerId = ChosenContainer;
		Item.GridX = FreeX;
		Item.GridY = FreeY;
		Item.bRotated = bFreeRot;
		BagItems.Add(Item);
		ResultId = Item.InstanceId;
	}
	if (OutPlacedOrMergedId)
	{
		*OutPlacedOrMergedId = ResultId;
	}
	return true;
}

void UOutpostInventoryComponent::ForcePlaceOverflowInBag(FOutpostItemInstance& Item, const UOutpostItemDatabase& Db)
{
	const FOutpostItemDef* ItemDef = Db.FindItem(Item.DefId);
	const int32 ItemW = ItemDef ? FMath::Max(1, ItemDef->GridWidth) : 1;
	const int32 ItemH = ItemDef ? FMath::Max(1, ItemDef->GridHeight) : 1;
	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	// First try finding a free grid cell inside the bag ignoring MaxTotalItems.
	int32 FreeX = 0, FreeY = 0;
	bool bFreeRot = false;
	const int32 BagCols = GetContainerColumns(BagContainerName, Db);
	if (OutpostGridRules::FindFirstFreeSpot(
		BagItems, GetBaseSize, BagContainerName, BagCols, Db.GridConfig().MaxRows,
		Item.InstanceId, ItemW, ItemH, true, FreeX, FreeY, bFreeRot))
	{
		Item.ContainerId = BagContainerName;
		Item.GridX = FreeX;
		Item.GridY = FreeY;
		Item.bRotated = bFreeRot;
		BagItems.Add(Item);
		return;
	}

	// If every normal bag row is physically occupied, append cleanly on an overflow row below MaxUsedRow.
	int32 NextFreeRow = 0;
	for (const FOutpostItemInstance& Existing : BagItems)
	{
		if (Existing.ContainerId != BagContainerName)
		{
			continue;
		}
		const FOutpostItemDef* ExistingDef = Db.FindItem(Existing.DefId);
		const int32 BaseW = ExistingDef ? FMath::Max(1, ExistingDef->GridWidth) : 1;
		const int32 BaseH = ExistingDef ? FMath::Max(1, ExistingDef->GridHeight) : 1;
		const int32 EffH = Existing.bRotated ? BaseW : BaseH;
		NextFreeRow = FMath::Max(NextFreeRow, Existing.GridY + EffH);
	}
	Item.ContainerId = BagContainerName;
	Item.GridX = 0;
	Item.GridY = NextFreeRow;
	Item.bRotated = false;
	BagItems.Add(Item);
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

void UOutpostInventoryComponent::MarkDirtyForSave()
{
	if (!bPersistenceEnabled)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (!bPendingDiskSave || FirstPendingSaveTimeSeconds < 0.0)
	{
		FirstPendingSaveTimeSeconds = Now;
	}
	bPendingDiskSave = true;

	// Enforce a hard 10-second maximum deferral so continuous inventory edits never postpone saving indefinitely.
	if ((Now - FirstPendingSaveTimeSeconds) >= static_cast<double>(MaxSaveDeferSeconds))
	{
		FlushPendingSave();
		return;
	}

	UWorld* World = GetWorld();
	if (World && World->IsGameWorld() && !GIsAutomationTesting)
	{
		World->GetTimerManager().SetTimer(
			SaveDebounceTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				FlushPendingSave();
			}),
			SaveDebounceSeconds,
			false);
	}
	else
	{
		FlushPendingSave();
	}
}

bool UOutpostInventoryComponent::FlushPendingSave()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SaveDebounceTimer);
	}
	if (!bPersistenceEnabled)
	{
		bPendingDiskSave = false;
		FirstPendingSaveTimeSeconds = -1.0;
		return true;
	}
	const bool bOk = SaveToProfile();
	if (bOk)
	{
		// Clear pending dirty flag ONLY after the write actually succeeded!
		bPendingDiskSave = false;
		FirstPendingSaveTimeSeconds = -1.0;
	}
	else
	{
		bPendingDiskSave = true;
		if (UWorld* World = GetWorld(); World && World->IsGameWorld() && !GIsAutomationTesting)
		{
			World->GetTimerManager().SetTimer(
				SaveDebounceTimer,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					FlushPendingSave();
				}),
				SaveDebounceSeconds,
				false);
		}
	}
	return bOk;
}

bool UOutpostInventoryComponent::CommitMutation(bool bFlushSaveImmediately)
{
	TransactionSeq++;
	RebuildVisibleEquipment();
	SyncFastArraysFromState();

	bool bSaveOk = true;
	if (bPersistenceEnabled)
	{
		if (bFlushSaveImmediately)
		{
			bSaveOk = FlushPendingSave();
		}
		else
		{
			MarkDirtyForSave();
			bSaveOk = !bLastSaveFailed;
		}
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	InventoryChangedEvent.Broadcast(TransactionSeq);
	return bSaveOk;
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
	Root->SetNumberField(TEXT("v"), 2);
	Root->SetNumberField(TEXT("seq"), static_cast<double>(TransactionSeq));
	Root->SetNumberField(TEXT("nextId"), static_cast<double>(NextInstanceId));
	Root->SetNumberField(TEXT("nextLootId"), static_cast<double>(NextLootId));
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

	TArray<TSharedPtr<FJsonValue>> LootArr;
	for (const FOutpostPersonalLootDrop& Drop : PersonalLootDrops)
	{
		if (Drop.bClaimed) { continue; }
		TSharedRef<FJsonObject> LObj = MakeShared<FJsonObject>();
		LObj->SetNumberField(TEXT("lootId"), static_cast<double>(Drop.LootId));
		LObj->SetStringField(TEXT("owner"), Drop.OwnerPlayerId);
		LObj->SetObjectField(TEXT("item"), InvItemToJson(Drop.Item));
		TArray<TSharedPtr<FJsonValue>> PosArr;
		PosArr.Add(MakeShared<FJsonValueNumber>(Drop.WorldPosCm.X));
		PosArr.Add(MakeShared<FJsonValueNumber>(Drop.WorldPosCm.Y));
		PosArr.Add(MakeShared<FJsonValueNumber>(Drop.WorldPosCm.Z));
		LObj->SetArrayField(TEXT("pos"), PosArr);
		LootArr.Add(MakeShared<FJsonValueObject>(LObj));
	}
	Root->SetArrayField(TEXT("loot"), LootArr);

	if (!UnlockedDroneBlueprints.IsEmpty())
	{
		TArray<TSharedPtr<FJsonValue>> PlanArr;
		for (FName PlanId : UnlockedDroneBlueprints)
		{
			if (!PlanId.IsNone())
			{
				PlanArr.Add(MakeShared<FJsonValueString>(PlanId.ToString()));
			}
		}
		Root->SetArrayField(TEXT("dronePlans"), PlanArr);
	}

	FString Output;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Root, Writer);
	return Output;
}

bool UOutpostInventoryComponent::ImportSnapshotJson(const FString& JsonText)
{
	const UOutpostItemDatabase* Db = GetDatabase();
	if (JsonText.IsEmpty() || !Db || !Db->IsLoaded())
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	int32 SchemaVer = 0;
	if (!Root->TryGetNumberField(TEXT("v"), SchemaVer) || (SchemaVer != 1 && SchemaVer != 2))
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* EqArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("bag"), BagArr) || !BagArr
		|| !Root->TryGetArrayField(TEXT("eq"), EqArr) || !EqArr)
	{
		return false;
	}

	TArray<FOutpostItemInstance> RawBag;
	TArray<FOutpostItemInstance> ParsedBag;
	TArray<FOutpostItemInstance> ItemsToRelocateToBag;
	TArray<FOutpostEquippedSlotEntry> ParsedEq;
	TArray<FOutpostPersonalLootDrop> ParsedLoot;
	TArray<FString> Quarantined;
	TSet<int64> SeenItemIds;
	TSet<int64> SeenLootIds;
	TSet<EOutpostEquipSlot> SeenSlots;
	int64 MaxSeenId = 0;
	int64 MaxSeenLootId = 0;

	auto RegisterItemIds = [&](const FOutpostItemInstance& Inst) -> bool
	{
		if (Inst.InstanceId <= 0 || SeenItemIds.Contains(Inst.InstanceId))
		{
			return false;
		}
		for (const FOutpostAttachedPart& Part : Inst.Attachments)
		{
			if (Part.PartInstanceId <= 0 || SeenItemIds.Contains(Part.PartInstanceId) || Part.PartInstanceId == Inst.InstanceId)
			{
				return false;
			}
		}
		SeenItemIds.Add(Inst.InstanceId);
		MaxSeenId = FMath::Max(MaxSeenId, Inst.InstanceId);
		for (const FOutpostAttachedPart& Part : Inst.Attachments)
		{
			SeenItemIds.Add(Part.PartInstanceId);
			MaxSeenId = FMath::Max(MaxSeenId, Part.PartInstanceId);
		}
		return true;
	};

	// 1. Parse bag items fault-tolerantly: quarantine individual corrupt/unknown items instead of wiping the entire inventory!
	RawBag.Reserve(BagArr->Num());
	for (int32 i = 0; i < BagArr->Num(); ++i)
	{
		const TSharedPtr<FJsonValue>& V = (*BagArr)[i];
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		FOutpostItemInstance Inst;
		if (!V.IsValid() || !V->TryGetObject(Obj) || !Obj || !Obj->IsValid()
			|| !InvJsonToItem(**Obj, Inst)
			|| !Db->FindItem(Inst.DefId))
		{
			Quarantined.Add(FString::Printf(TEXT("bag[%d]:corrupt_or_unknown_def"), i));
			continue;
		}
		SanitizeItemAttachmentsAndMods(Inst, *Db, Quarantined);
		if (!RegisterItemIds(Inst))
		{
			Quarantined.Add(FString::Printf(TEXT("bag[%d]:duplicate_id_%lld"), i, Inst.InstanceId));
			continue;
		}
		RawBag.Add(MoveTemp(Inst));
	}

	// Place boxes first so box container IDs exist when checking contents, then validate every item's container & grid bounds.
	auto GetBaseSize = [Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db->FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	// Separate boxes and regular items so boxes are validated in "bag" first.
	TArray<FOutpostItemInstance> OrderedBag;
	OrderedBag.Reserve(RawBag.Num());
	for (const FOutpostItemInstance& Inst : RawBag)
	{
		const FOutpostItemDef* Def = Db->FindItem(Inst.DefId);
		if (Def && Def->Category == EOutpostItemCategory::Box) { OrderedBag.Add(Inst); }
	}
	for (const FOutpostItemInstance& Inst : RawBag)
	{
		const FOutpostItemDef* Def = Db->FindItem(Inst.DefId);
		if (!Def || Def->Category != EOutpostItemCategory::Box) { OrderedBag.Add(Inst); }
	}

	// Preserve legitimate quest-item overflow rows (GridY >= MaxRows or count slightly above MaxTotalItems) on load.
	constexpr int32 MaxOverflowAllowance = 32;
	auto PlaceOverflowIntoParsedBag = [&ParsedBag, &GetBaseSize, Db](FOutpostItemInstance& Item) -> bool
	{
		if (ParsedBag.Num() >= Db->GridConfig().MaxTotalItems + MaxOverflowAllowance)
		{
			return false;
		}
		const FOutpostItemDef* Def = Db->FindItem(Item.DefId);
		if (!Def)
		{
			return false;
		}
		const int32 BagCols = Db->GridConfig().BagColumns;
		const int32 ItemW = FMath::Max(1, Def->GridWidth);
		const int32 ItemH = FMath::Max(1, Def->GridHeight);
		int32 MaxUsedRow = Db->GridConfig().MaxRows;
		for (const FOutpostItemInstance& Existing : ParsedBag)
		{
			if (Existing.ContainerId == BagContainerName)
			{
				const FIntPoint Sz = GetBaseSize(Existing.DefId);
				const FIntPoint ExistingFoot = OutpostGridRules::GetFootprint(Sz.X, Sz.Y, Existing.bRotated);
				MaxUsedRow = FMath::Max(MaxUsedRow, Existing.GridY + ExistingFoot.Y);
			}
		}
		Item.ContainerId = BagContainerName;
		Item.GridX = 0;
		Item.GridY = MaxUsedRow;
		Item.bRotated = false;
		if (ItemW > BagCols && ItemH <= BagCols)
		{
			Item.bRotated = true;
		}
		ParsedBag.Add(MoveTemp(Item));
		return true;
	};

	for (FOutpostItemInstance& Inst : OrderedBag)
	{
		const FOutpostItemDef* Def = Db->FindItem(Inst.DefId);
		if (!Def) { continue; }
		const bool bContainerOk = ContainerAcceptsItemInArray(ParsedBag, Inst.ContainerId, *Def, Inst, *Db);
		const int32 Cols = bContainerOk ? GetContainerColumns(Inst.ContainerId, *Db) : 0;
		const FIntPoint Foot = OutpostGridRules::GetFootprint(Def->GridWidth, Def->GridHeight, Inst.bRotated);
		const bool bIsBagOverflow = (Inst.ContainerId == BagContainerName)
			&& (Inst.GridY >= Db->GridConfig().MaxRows || ParsedBag.Num() >= Db->GridConfig().MaxTotalItems);
		const int32 EffectiveMaxRows = bIsBagOverflow
			? FMath::Max(Db->GridConfig().MaxRows, Inst.GridY + Foot.Y)
			: Db->GridConfig().MaxRows;
		const int32 EffectiveMaxItems = bIsBagOverflow
			? (Db->GridConfig().MaxTotalItems + MaxOverflowAllowance)
			: Db->GridConfig().MaxTotalItems;
		const bool bSpotOk = bContainerOk && OutpostGridRules::CanPlaceInContainer(
			ParsedBag, GetBaseSize, Inst.ContainerId, Cols, EffectiveMaxRows,
			Inst.InstanceId, Inst.GridX, Inst.GridY, Foot.X, Foot.Y);

		if (bSpotOk && ParsedBag.Num() < EffectiveMaxItems)
		{
			ParsedBag.Add(MoveTemp(Inst));
		}
		else
		{
			// Invalid/stale box filter (e.g. sealed gun inside scrap bin) or grid overlap -> recover cleanly into main bag!
			ItemsToRelocateToBag.Add(MoveTemp(Inst));
		}
	}

	// 2. Parse equipped items fault-tolerantly: invalid slot/category rescues valid item to bag instead of wiping save!
	ParsedEq.Reserve(EqArr->Num());
	for (int32 i = 0; i < EqArr->Num(); ++i)
	{
		const TSharedPtr<FJsonValue>& V = (*EqArr)[i];
		const TSharedPtr<FJsonObject>* EObj = nullptr;
		const TSharedPtr<FJsonObject>* ItemObj = nullptr;
		int32 SlotInt = 0;
		FOutpostItemInstance Inst;
		if (!V.IsValid() || !V->TryGetObject(EObj) || !EObj || !EObj->IsValid()
			|| !(*EObj)->TryGetNumberField(TEXT("slot"), SlotInt)
			|| !(*EObj)->TryGetObjectField(TEXT("item"), ItemObj) || !ItemObj || !ItemObj->IsValid()
			|| !InvJsonToItem(**ItemObj, Inst)
			|| !Db->FindItem(Inst.DefId))
		{
			Quarantined.Add(FString::Printf(TEXT("eq[%d]:corrupt_or_unknown_def"), i));
			continue;
		}
		SanitizeItemAttachmentsAndMods(Inst, *Db, Quarantined);
		if (!RegisterItemIds(Inst))
		{
			Quarantined.Add(FString::Printf(TEXT("eq[%d]:duplicate_id_%lld"), i, Inst.InstanceId));
			continue;
		}

		const bool bValidSlotNum = SlotInt > 0 && SlotInt <= static_cast<int32>(EOutpostEquipSlot::WeaponSet2Sidearm);
		const EOutpostEquipSlot Slot = bValidSlotNum ? static_cast<EOutpostEquipSlot>(SlotInt) : EOutpostEquipSlot::None;
		const FOutpostItemDef* Def = Db->FindItem(Inst.DefId);
		if (!bValidSlotNum || SeenSlots.Contains(Slot) || !Def || !OutpostGridRules::EquipSlotAcceptsCategory(Slot, Def->Category))
		{
			// Rescue valid item from wrong/duplicate slot into the main bag instead of rejecting the save.
			Quarantined.Add(FString::Printf(TEXT("eq[%d]:relocated_from_invalid_slot_%d"), i, SlotInt));
			ItemsToRelocateToBag.Add(MoveTemp(Inst));
			continue;
		}

		SeenSlots.Add(Slot);
		Inst.ContainerId = NAME_None;
		FOutpostEquippedSlotEntry Entry;
		Entry.Slot = Slot;
		Entry.Item = MoveTemp(Inst);
		ParsedEq.Add(MoveTemp(Entry));
	}

	// Relocate rescued items into free spots of "bag", falling back to bag overflow rows so displaced quest weapons are never lost on load.
	for (FOutpostItemInstance& Rescued : ItemsToRelocateToBag)
	{
		const FOutpostItemDef* Def = Db->FindItem(Rescued.DefId);
		int32 FreeX = 0, FreeY = 0;
		bool bFreeRot = false;
		if (Def && ParsedBag.Num() < Db->GridConfig().MaxTotalItems
			&& OutpostGridRules::FindFirstFreeSpot(
				ParsedBag, GetBaseSize, BagContainerName, Db->GridConfig().BagColumns, Db->GridConfig().MaxRows,
				Rescued.InstanceId, Def->GridWidth, Def->GridHeight, true, FreeX, FreeY, bFreeRot))
		{
			Rescued.ContainerId = BagContainerName;
			Rescued.GridX = FreeX;
			Rescued.GridY = FreeY;
			Rescued.bRotated = bFreeRot;
			ParsedBag.Add(MoveTemp(Rescued));
		}
		else if (Def && PlaceOverflowIntoParsedBag(Rescued))
		{
			// Preserved in non-overlapping bag overflow row with original InstanceId, soul and attachments intact.
		}
		else
		{
			Quarantined.Add(FString::Printf(TEXT("relocate_no_space:%s_%lld"), *Rescued.DefId.ToString(), Rescued.InstanceId));
		}
	}

	// 3. Parse open personal loot (fault-tolerant & capped to MaxOpenPersonalLootDrops).
	if (Root->HasField(TEXT("loot")))
	{
		const TArray<TSharedPtr<FJsonValue>>* LootArr = nullptr;
		if (Root->TryGetArrayField(TEXT("loot"), LootArr) && LootArr)
		{
			ParsedLoot.Reserve(FMath::Min(LootArr->Num(), MaxOpenPersonalLootDrops));
			for (int32 i = 0; i < LootArr->Num(); ++i)
			{
				const TSharedPtr<FJsonValue>& V = (*LootArr)[i];
				const TSharedPtr<FJsonObject>* LObj = nullptr;
				const TSharedPtr<FJsonObject>* ItemObj = nullptr;
				const TArray<TSharedPtr<FJsonValue>>* PosArr = nullptr;
				double LootIdD = 0.0;
				FString OwnerStr;
				FOutpostItemInstance Inst;
				if (!V.IsValid() || !V->TryGetObject(LObj) || !LObj || !LObj->IsValid()
					|| !(*LObj)->TryGetNumberField(TEXT("lootId"), LootIdD)
					|| !(*LObj)->TryGetStringField(TEXT("owner"), OwnerStr) || OwnerStr.IsEmpty()
					|| !(*LObj)->TryGetObjectField(TEXT("item"), ItemObj) || !ItemObj || !ItemObj->IsValid()
					|| !InvJsonToItem(**ItemObj, Inst)
					|| !Db->FindItem(Inst.DefId))
				{
					Quarantined.Add(FString::Printf(TEXT("loot[%d]:corrupt_or_unknown"), i));
					continue;
				}
				SanitizeItemAttachmentsAndMods(Inst, *Db, Quarantined);
				const int64 LootId = static_cast<int64>(FMath::RoundToInt64(LootIdD));
				if (LootId <= 0 || SeenLootIds.Contains(LootId) || !RegisterItemIds(Inst))
				{
					Quarantined.Add(FString::Printf(TEXT("loot[%d]:duplicate_id"), i));
					continue;
				}
				SeenLootIds.Add(LootId);
				MaxSeenLootId = FMath::Max(MaxSeenLootId, LootId);

				FOutpostPersonalLootDrop Drop;
				Drop.LootId = LootId;
				Drop.OwnerPlayerId = OwnerStr;
				Drop.Item = MoveTemp(Inst);
				Drop.bClaimed = false;
				if ((*LObj)->TryGetArrayField(TEXT("pos"), PosArr) && PosArr && PosArr->Num() == 3)
				{
					double X = 0.0, Y = 0.0, Z = 0.0;
					if ((*PosArr)[0]->TryGetNumber(X) && (*PosArr)[1]->TryGetNumber(Y) && (*PosArr)[2]->TryGetNumber(Z))
					{
						Drop.WorldPosCm = FVector(X, Y, Z);
					}
				}
				ParsedLoot.Add(MoveTemp(Drop));
			}
			if (ParsedLoot.Num() > MaxOpenPersonalLootDrops)
			{
				ParsedLoot.RemoveAt(0, ParsedLoot.Num() - MaxOpenPersonalLootDrops);
			}
		}
	}

	// If the snapshot contained ONLY corrupt entries and zero valid items at all, treat the file as unreadable.
	if (ParsedBag.IsEmpty() && ParsedEq.IsEmpty() && (!BagArr->IsEmpty() || !EqArr->IsEmpty()))
	{
		return false;
	}

	// 4. Enforce live gameplay invariants on import (infinite-ammo sidearm MUST exist, ActiveWeaponSet cannot point at empty set).
	double NextIdD = 0.0;
	int64 ComputedNextId = Root->TryGetNumberField(TEXT("nextId"), NextIdD)
		? FMath::Max(MaxSeenId + 1, static_cast<int64>(FMath::RoundToInt64(NextIdD)))
		: (MaxSeenId + 1);

	auto HasEqSlot = [&ParsedEq](EOutpostEquipSlot Slot) -> bool
	{
		return ParsedEq.ContainsByPredicate([Slot](const FOutpostEquippedSlotEntry& E) { return E.Slot == Slot; });
	};
	if (!HasEqSlot(EOutpostEquipSlot::WeaponSet1Sidearm))
	{
		// Promote Set 2 pistol, or a bagged pistol, or synthesize starter pistol so the player is never left without a sidearm.
		bool bRestoredPistol = false;
		for (int32 i = 0; i < ParsedEq.Num(); ++i)
		{
			if (ParsedEq[i].Slot == EOutpostEquipSlot::WeaponSet2Sidearm)
			{
				ParsedEq[i].Slot = EOutpostEquipSlot::WeaponSet1Sidearm;
				bRestoredPistol = true;
				break;
			}
		}
		if (!bRestoredPistol)
		{
			for (int32 i = 0; i < ParsedBag.Num(); ++i)
			{
				const FOutpostItemDef* Def = Db->FindItem(ParsedBag[i].DefId);
				if (Def && Def->Category == EOutpostItemCategory::Sidearm)
				{
					FOutpostEquippedSlotEntry Entry;
					Entry.Slot = EOutpostEquipSlot::WeaponSet1Sidearm;
					Entry.Item = ParsedBag[i];
					Entry.Item.ContainerId = NAME_None;
					ParsedBag.RemoveAt(i);
					ParsedEq.Add(MoveTemp(Entry));
					bRestoredPistol = true;
					break;
				}
			}
		}
		if (!bRestoredPistol)
		{
			for (const FOutpostStarterEquipDef& Starter : Db->StarterEquipped())
			{
				if (Starter.EquipSlot == EOutpostEquipSlot::WeaponSet1Sidearm)
				{
					if (const FOutpostItemDef* Def = Db->FindItem(Starter.DefId))
					{
						FOutpostItemInstance Pistol;
						Pistol.InstanceId = ComputedNextId++;
						Pistol.DefId = Def->Id;
						Pistol.Level = FMath::Max(1, Starter.Level);
						Pistol.Soul = FMath::Max(0, Starter.Soul);
						Pistol.AppliedSoulTier = static_cast<uint8>(Db->GetTierForRawSoul(Pistol.Soul));
						FOutpostEquippedSlotEntry Entry;
						Entry.Slot = EOutpostEquipSlot::WeaponSet1Sidearm;
						Entry.Item = MoveTemp(Pistol);
						ParsedEq.Add(MoveTemp(Entry));
						break;
					}
				}
			}
		}
	}

	int32 SetInt = 0;
	Root->TryGetNumberField(TEXT("set"), SetInt);
	uint8 ValidatedSet = static_cast<uint8>(FMath::Clamp(SetInt, 0, 1));
	if (ValidatedSet == 1 && !HasEqSlot(EOutpostEquipSlot::WeaponSet2Main) && !HasEqSlot(EOutpostEquipSlot::WeaponSet2Sidearm))
	{
		ValidatedSet = 0;
	}

	if (!Quarantined.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost inventory: recovered snapshot with %d quarantined/repaired entries"), Quarantined.Num());
	}

	BagItems = MoveTemp(ParsedBag);
	EquippedItems = MoveTemp(ParsedEq);
	PersonalLootDrops = MoveTemp(ParsedLoot);
	QuarantinedSnapshotItems = MoveTemp(Quarantined);
	NextInstanceId = ComputedNextId;

	double NextLootIdD = 0.0;
	if (Root->TryGetNumberField(TEXT("nextLootId"), NextLootIdD))
	{
		NextLootId = FMath::Max(MaxSeenLootId + 1, static_cast<int64>(FMath::RoundToInt64(NextLootIdD)));
	}
	else
	{
		NextLootId = MaxSeenLootId + 1;
	}
	ActiveWeaponSet = ValidatedSet;

	UnlockedDroneBlueprints.Reset();
	if (Root->HasField(TEXT("dronePlans")))
	{
		TArray<FString> PlanStrs;
		if (Root->TryGetStringArrayField(TEXT("dronePlans"), PlanStrs))
		{
			for (const FString& P : PlanStrs)
			{
				if (!P.IsEmpty())
				{
					UnlockedDroneBlueprints.AddUnique(FName(*P));
				}
			}
		}
	}
	if (const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(this); DroneDb && DroneDb->IsLoaded())
	{
		for (FName DefPlan : DroneDb->DefaultUnlockedBlueprints())
		{
			UnlockedDroneBlueprints.AddUnique(DefPlan);
		}
	}

	RebuildVisibleEquipment();
	SyncFastArraysFromState();
	return true;
}

bool UOutpostInventoryComponent::SaveToProfile()
{
	if (!bPersistenceEnabled)
	{
		return false;
	}
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	if (!Save)
	{
		bLastSaveFailed = true;
		return false;
	}

	bool bOk = false;
	if (UsePerPlayerServerStorage())
	{
		// NEVER write to the shared offline profile from a multiplayer server or unauthenticated PlayerState!
		if (!HasUniqueServerIdentity())
		{
			return false;
		}
		FString Err;
		bOk = Save->SaveServerPlayerInventorySnapshot(OwnerPlayerId, ExportSnapshotJson(), &Err);
		if (!bOk)
		{
			bLastSaveFailed = true;
			LastSaveWarning = Save->GetStorageWarning().IsEmpty()
				? OutpostHudLayout::GetLocalizedText(TEXT("SaveReadOnlyNotice"), TEXT("Save folder is read-only; playing offline without saving."))
				: Save->GetStorageWarning();
			UE_LOG(LogTemp, Error, TEXT("outpost inventory: failed to persist server player profile (%s)"), *Err);
			if (HasServerAuthority() && GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
			{
				ClientStorageWarning(true, LastSaveWarning);
			}
			return false;
		}
	}
	else
	{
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
		bOk = Save->SaveEquipment(EqSave);
		if (!bOk)
		{
			bLastSaveFailed = true;
			LastSaveWarning = Save->GetStorageWarning().IsEmpty()
				? OutpostHudLayout::GetLocalizedText(TEXT("SaveReadOnlyNotice"), TEXT("Save folder is read-only; playing offline without saving."))
				: Save->GetStorageWarning();
			UE_LOG(LogTemp, Warning, TEXT("outpost inventory: solo save write failed; keeping live state in memory with notice"));
			return false;
		}
	}

	const bool bRecovered = bLastSaveFailed;
	bLastSaveFailed = false;
	LastSaveWarning = FText::GetEmpty();
	if (bRecovered && HasServerAuthority() && GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		ClientStorageWarning(false, FText::GetEmpty());
	}
	return true;
}

bool UOutpostInventoryComponent::LoadFromProfile()
{
	if (!bPersistenceEnabled)
	{
		return false;
	}
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	if (!Save)
	{
		return false;
	}
	bCorruptProfileFallback = false;

	if (UsePerPlayerServerStorage())
	{
		if (!HasUniqueServerIdentity())
		{
			return false;
		}
		FString Snap;
		bool bExistedButCorrupt = false;
		FString ReadErr;
		const bool bReadOk = Save->LoadServerPlayerInventorySnapshot(OwnerPlayerId, Snap, bExistedButCorrupt, &ReadErr);
		if (bReadOk && !Snap.IsEmpty())
		{
			if (ImportSnapshotJson(Snap))
			{
				InventoryChangedEvent.Broadcast(TransactionSeq);
				return true;
			}
			bExistedButCorrupt = true;
		}
		if (bExistedButCorrupt)
		{
			FString QuarantinePath;
			Save->QuarantineCorruptFile(Save->GetServerPlayerProfileFilePath(OwnerPlayerId), &QuarantinePath);
			bCorruptProfileFallback = true;
			UE_LOG(LogTemp, Warning, TEXT("outpost inventory: quarantined corrupt server player profile (%s)"), *ReadErr);
		}
		return false;
	}

	const FString& Snap = Save->GetEquipment().InventorySnapshotJson;
	if (Snap.IsEmpty())
	{
		return false;
	}
	if (!ImportSnapshotJson(Snap))
	{
		FString QuarantinePath;
		Save->QuarantineCorruptFile(Save->GetProfileFilePath(Save->GetActiveProfile()), &QuarantinePath);
		bCorruptProfileFallback = true;
		UE_LOG(LogTemp, Warning, TEXT("outpost inventory: quarantined corrupt offline inventory snapshot"));
		return false;
	}
	InventoryChangedEvent.Broadcast(TransactionSeq);
	return true;
}

void UOutpostInventoryComponent::InitializeLoadout(const FString& InOwnerPlayerId, bool bLoadFromSaveSubsystem)
{
	OwnerPlayerId = InOwnerPlayerId;
	bTriggeredSoulCallout1 = false;
	bTriggeredSoulCallout2 = false;
	if (AActor* OwnerActor = GetOwner(); OwnerActor && HasServerAuthority())
	{
		OwnerActor->ForceNetUpdate();
	}
	// Enable disk persistence ONLY when explicitly bound to either NM_Standalone or a unique authenticated server player hash!
	const bool bIsPerPlayerServer = UsePerPlayerServerStorage();
	bPersistenceEnabled = bLoadFromSaveSubsystem && (!bIsPerPlayerServer || HasUniqueServerIdentity());
	if (bPersistenceEnabled)
	{
		BindBeforeSaveHook();
	}
	if (!HasServerAuthority())
	{
		return;
	}
	if (bPersistenceEnabled && LoadFromProfile() && (!BagItems.IsEmpty() || !EquippedItems.IsEmpty()))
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
	PersonalLootDrops.Reset();
	UnlockedDroneBlueprints.Reset();
	if (const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(this); DroneDb && DroneDb->IsLoaded())
	{
		for (FName DefPlan : DroneDb->DefaultUnlockedBlueprints())
		{
			UnlockedDroneBlueprints.AddUnique(DefPlan);
		}
	}
	NextInstanceId = 1;
	NextLootId = 1;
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

	// If we fell back after a corrupt profile that could not be quarantined (e.g. read-only), avoid overwriting it!
	const bool bFlushNow = !bCorruptProfileFallback;
	CommitMutation(bFlushNow);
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

	int64 PlacedOrMergedId = 0;
	if (!PlaceItemIntoBagOrAutoBox(Inst, *Db, NAME_None, &PlacedOrMergedId))
	{
		return 0;
	}
	CommitMutation(false);
	return PlacedOrMergedId;
}

int64 UOutpostInventoryComponent::ServerGrantQuestItem(
	FName DefId,
	int32 Level,
	int32 Soul,
	bool bAutoEquip,
	FName OptionalSightDefId)
{
	if (!HasServerAuthority() || DefId.IsNone())
	{
		return 0;
	}
	const UOutpostItemDatabase* Db = GetDatabase();
	const FOutpostItemDef* Def = Db ? Db->FindItem(DefId) : nullptr;
	if (!Def)
	{
		return 0;
	}

	// If already equipped in the target slot with this exact DefId, return existing instance idempotently.
	const bool bIsDedicatedPatienceSlot = (Def->Id == FName(TEXT("patience")) || Def->WeaponFamily == FName(TEXT("patience")));
	auto ResolveEquipSlot = [this, Def, bIsDedicatedPatienceSlot]() -> EOutpostEquipSlot
	{
		if (bIsDedicatedPatienceSlot)
		{
			// game-design.md: Patience unlocks and occupies the dedicated second weapon set (WeaponSet2Main)
			// so the player keeps their primary rifle in WeaponSet1Main and can swap freely between both sets.
			return EOutpostEquipSlot::WeaponSet2Main;
		}
		if (Def->Category == EOutpostItemCategory::MainWeapon)
		{
			return (ActiveWeaponSet == 1) ? EOutpostEquipSlot::WeaponSet2Main : EOutpostEquipSlot::WeaponSet1Main;
		}
		if (Def->Category == EOutpostItemCategory::Sidearm)
		{
			return EOutpostEquipSlot::WeaponSet1Sidearm;
		}
		return EOutpostEquipSlot::None;
	};

	const EOutpostEquipSlot TargetSlot = bAutoEquip ? ResolveEquipSlot() : EOutpostEquipSlot::None;
	if (TargetSlot != EOutpostEquipSlot::None)
	{
		if (const FOutpostItemInstance* AlreadyEquipped = GetEquippedItem(TargetSlot); AlreadyEquipped && AlreadyEquipped->DefId == DefId)
		{
			if (bIsDedicatedPatienceSlot && ActiveWeaponSet != 1)
			{
				ActiveWeaponSet = 1;
				CommitMutation(true);
			}
			return AlreadyEquipped->InstanceId;
		}
	}

	FOutpostItemInstance Inst;
	Inst.InstanceId = AllocateInstanceId();
	Inst.DefId = Def->Id;
	Inst.Level = Level > 0 ? Level : Def->DefaultLevel;
	Inst.Soul = Soul >= 0 ? Soul : Def->DefaultSoul;
	Inst.AppliedSoulTier = static_cast<uint8>(Db->GetTierForRawSoul(Inst.Soul));
	Inst.StackCount = 1;
	Inst.bIsNewLoot = true;
	if (!OptionalSightDefId.IsNone() && Db->FindItem(OptionalSightDefId))
	{
		FOutpostAttachedPart Sight;
		Sight.Slot = EOutpostWeaponAttachSlot::Sight;
		Sight.PartInstanceId = AllocateInstanceId();
		Sight.PartDefId = OptionalSightDefId;
		Inst.Attachments.Add(Sight);
	}

	// Review a736475 Finding 3: initialize starting ammo directly from the granted weapon definition
	// so SyncAmmoWithInventory() immediately receives the granted weapon's true magazine & reserve (e.g. Patience 75/600)
	// regardless of unlock flag ordering.
	if (Def->Category == EOutpostItemCategory::MainWeapon || Def->Category == EOutpostItemCategory::Sidearm)
	{
		const bool bIsSidearm = (Def->Category == EOutpostItemCategory::Sidearm);
		const FName WeaponDefId = bIsSidearm
			? FName(TEXT("service_pistol"))
			: (Def->Id == FName(TEXT("karabiner")) ? FName(TEXT("assault_rifle")) : Def->Id);
		const FString WeaponDefIdStr = WeaponDefId.ToString();

		const FOutpostComputedStats GrantedStats = Db->ComputeItemStats(Inst);
		int32 InitialMag = FMath::RoundToInt(GrantedStats.Get(TEXT("mag"), 0.f));
		int32 DefReserve = -1;
		const TArray<FOutpostWeaponDef>& WeaponDefs = UOutpostData::Get(this).Weapons();
		for (const FOutpostWeaponDef& WDef : WeaponDefs)
		{
			if (WDef.Id.Equals(WeaponDefIdStr, ESearchCase::IgnoreCase))
			{
				if (InitialMag <= 0)
				{
					InitialMag = WDef.Magazine;
				}
				DefReserve = WDef.Reserve;
				break;
			}
		}
		if (InitialMag > 0)
		{
			int32 InitialReserve = DefReserve;
			if (InitialReserve < 0 && !bIsSidearm)
			{
				if (const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr; GS && GS->IsUsingGraybox())
				{
					InitialReserve = InitialMag * 8;
				}
			}
			Inst.SavedMagazine = InitialMag;
			Inst.SavedReserve = InitialReserve;
		}
	}

	if (TargetSlot != EOutpostEquipSlot::None)
	{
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
			if (!PlaceItemIntoBagOrAutoBox(ReplacedItem, *Db, BagContainerName))
			{
				// Bag/boxes full: overflow cleanly so the previously equipped weapon is NEVER lost.
				ForcePlaceOverflowInBag(ReplacedItem, *Db);
			}
			EquippedItems[ExistingEqIdx].Item = Inst;
			EquippedItems[ExistingEqIdx].Item.ContainerId = NAME_None;
			EquippedItems[ExistingEqIdx].Item.bIsNewLoot = false;
		}
		else
		{
			FOutpostEquippedSlotEntry NewEntry;
			NewEntry.Slot = TargetSlot;
			NewEntry.Item = Inst;
			NewEntry.Item.ContainerId = NAME_None;
			NewEntry.Item.bIsNewLoot = false;
			EquippedItems.Add(MoveTemp(NewEntry));
		}

		if (bIsDedicatedPatienceSlot)
		{
			ActiveWeaponSet = 1;
		}
		CommitMutation(true);
		return Inst.InstanceId;
	}

	int64 PlacedOrMergedId = 0;
	if (!PlaceItemIntoBagOrAutoBox(Inst, *Db, BagContainerName, &PlacedOrMergedId))
	{
		// Bag/boxes full: overflow cleanly so a quest item is NEVER lost.
		ForcePlaceOverflowInBag(Inst, *Db);
		PlacedOrMergedId = Inst.InstanceId;
	}
	CommitMutation(true);
	return PlacedOrMergedId;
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
	const EOutpostRarity OldRawTier = Db->GetTierForRawSoul(Item->Soul);
	Item->Soul += DeltaSoul;
	const bool bNowReady = Db->CanRaiseSoul(*Item);
	const EOutpostRarity NewRawTier = Db->GetTierForRawSoul(Item->Soul);

	if (bPersistenceEnabled && !UsePerPlayerServerStorage())
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			Save->AddWeaponSoul(Item->DefId, DeltaSoul, false);
		}
	}

	CommitMutation(false);
	if (bNowReady && !bWasReady)
	{
		SoulReadyChangedEvent.Broadcast(ItemInstanceId, true);
	}

	// HW1 P10: R-04 / R-05 on first and second weapon soul rise thresholds.
	if (const FOutpostItemDef* ItemDef = Db->FindItem(Item->DefId); ItemDef && ItemDef->IsWeapon())
	{
		if (OldRawTier < EOutpostRarity::Common && NewRawTier >= EOutpostRarity::Common)
		{
			TryTriggerWeaponSoulCallout(1);
		}
		else if (OldRawTier < EOutpostRarity::Uncommon && NewRawTier >= EOutpostRarity::Uncommon)
		{
			TryTriggerWeaponSoulCallout(2);
		}
	}
	return EOutpostInventoryOpResult::Success;
}

void UOutpostInventoryComponent::TryTriggerWeaponSoulCallout(int32 SoulRiseLevel)
{
	if (!HasServerAuthority() || (SoulRiseLevel != 1 && SoulRiseLevel != 2))
	{
		return;
	}
	if ((SoulRiseLevel == 1 && bTriggeredSoulCallout1) || (SoulRiseLevel == 2 && bTriggeredSoulCallout2))
	{
		return;
	}
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	if (!Dialog)
	{
		return;
	}
	const FString Trigger = (SoulRiseLevel == 1)
		? TEXT("Dialog.Callout.WeaponSoul1")
		: TEXT("Dialog.Callout.WeaponSoul2");

	FString PlayerKey;
	if (const AOutpostPlayerState* PS = Cast<AOutpostPlayerState>(GetOwner()))
	{
		if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(PS->GetPawn()))
		{
			PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
		}
	}
	if (PlayerKey.IsEmpty() && !OwnerPlayerId.IsEmpty())
	{
		PlayerKey = OwnerPlayerId;
	}

	const int32 Queued = !PlayerKey.IsEmpty()
		? Dialog->TriggerDialogForPlayer(PlayerKey, Trigger)
		: Dialog->TriggerDialog(Trigger);
	if (Queued > 0)
	{
		if (SoulRiseLevel == 1) { bTriggeredSoulCallout1 = true; }
		else { bTriggeredSoulCallout2 = true; }
	}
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
	// Cap open personal loot to the latest 60 drops per player so initial FastArray replication stays compact.
	if (PersonalLootDrops.Num() > MaxOpenPersonalLootDrops)
	{
		PersonalLootDrops.RemoveAt(0, PersonalLootDrops.Num() - MaxOpenPersonalLootDrops);
	}
	CommitMutation(false);
	return CreatedLootId;
}

bool UOutpostInventoryComponent::ValidateOwnerCanClaimLootAt(const FVector& LootWorldPosCm, EOutpostInventoryOpResult& OutFailReason) const
{
	OutFailReason = EOutpostInventoryOpResult::Success;
	const APlayerState* PS = Cast<APlayerState>(GetOwner());
	if (!PS)
	{
		// Minimal unit-test rig using a bare AActor owner without a PlayerState skips spatial pawn checks.
		return true;
	}
	const APawn* Pawn = PS->GetPawn();
	if (!Pawn)
	{
		// In live play (PlayerState attached to a controller), missing pawn means player is dead/unspawned.
		if (PS->GetPlayerController() != nullptr)
		{
			OutFailReason = EOutpostInventoryOpResult::PlayerDead;
			return false;
		}
		return true;
	}
	if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Pawn))
	{
		if (!Char->IsAlive())
		{
			OutFailReason = EOutpostInventoryOpResult::PlayerDead;
			return false;
		}
	}
	if (FVector::Dist(Pawn->GetActorLocation(), LootWorldPosCm) > MaxLootPickupDistanceCm)
	{
		OutFailReason = EOutpostInventoryOpResult::LootOutOfRange;
		return false;
	}
	return true;
}

// --- Client request queue (prevents dropped rapid clicks & delivers every server accept/reject) ---

EOutpostInventoryOpResult UOutpostInventoryComponent::EnqueueOrDispatchClientOp(const FPendingClientOp& InOp)
{
	FPendingClientOp Op = InOp;
	Op.ClientRequestId = ++NextClientRequestId;
	LastClientRequestId = Op.ClientRequestId;
	PendingClientOps.Add(Op);
	if (!bClientOpInFlight)
	{
		bClientOpInFlight = true;
		DispatchClientOp(PendingClientOps[0]);
	}
	return EOutpostInventoryOpResult::PendingServerApproval;
}

void UOutpostInventoryComponent::DispatchClientOp(const FPendingClientOp& Op)
{
	const uint32 Seq = TransactionSeq;
	if (bSimulateRemoteClientForTests && TestServerTarget.IsValid())
	{
		UOutpostInventoryComponent* Server = TestServerTarget.Get();
		EOutpostInventoryOpResult ServerRes = EOutpostInventoryOpResult::NotAuthority;
		switch (Op.Kind)
		{
		case EClientOpKind::MoveItem: ServerRes = Server->RequestMoveItem(Op.IdA, Op.ContainerId, Op.IntA, Op.IntB, Op.bFlag, Seq); break;
		case EClientOpKind::AutoSort: ServerRes = Server->RequestAutoSort(Seq); break;
		case EClientOpKind::ToggleBoxAutoCollect: ServerRes = Server->RequestToggleBoxAutoCollect(Op.IdA, Op.bFlag, Seq); break;
		case EClientOpKind::EquipItem: ServerRes = Server->RequestEquipItem(Op.IdA, Op.EquipSlot, Seq); break;
		case EClientOpKind::UnequipItem: ServerRes = Server->ExecuteUnequipItemInternal(Op.EquipSlot, Op.ExpectedItemId, Seq); break;
		case EClientOpKind::SwitchWeaponSet: ServerRes = Server->RequestSwitchWeaponSet(Op.IntA); break;
		case EClientOpKind::AttachWeaponPart: ServerRes = Server->RequestAttachWeaponPart(Op.IdA, Op.IdB, Seq); break;
		case EClientOpKind::DetachWeaponPart: ServerRes = Server->ExecuteDetachWeaponPartInternal(Op.IdA, Op.AttachSlot, Op.ExpectedPartId, Seq); break;
		case EClientOpKind::InstallArmorMod: ServerRes = Server->RequestInstallArmorMod(Op.IdA, Op.IdB, Seq); break;
		case EClientOpKind::RaiseSoul: ServerRes = Server->RequestRaiseSoul(Op.IdA, Seq); break;
		case EClientOpKind::ChooseSoulBonus: ServerRes = Server->RequestChooseSoulBonus(Op.IdA, Op.IntA, Seq); break;
		case EClientOpKind::ShredItem: ServerRes = Server->RequestShredItem(Op.IdA, Seq); break;
		case EClientOpKind::ClaimPersonalLoot: ServerRes = Server->RequestClaimPersonalLoot(Op.IdA, Server->OwnerPlayerId, Seq); break;
		case EClientOpKind::CraftDrone: ServerRes = Server->RequestCraftDrone(Op.PlanId, Op.BuildCode, Op.bFlag, Seq); break;
		}
		SyncClientMirrorFromServerForTests(*Server);
		ClientInventoryOpResult_Implementation(Op.ClientRequestId, ServerRes, Server->GetTransactionSeq());
		return;
	}

	switch (Op.Kind)
	{
	case EClientOpKind::MoveItem: ServerMoveItem(Op.ClientRequestId, Op.IdA, Op.ContainerId, Op.IntA, Op.IntB, Op.bFlag, Seq); break;
	case EClientOpKind::AutoSort: ServerAutoSort(Op.ClientRequestId, Seq); break;
	case EClientOpKind::ToggleBoxAutoCollect: ServerToggleBoxAutoCollect(Op.ClientRequestId, Op.IdA, Op.bFlag, Seq); break;
	case EClientOpKind::EquipItem: ServerEquipItem(Op.ClientRequestId, Op.IdA, Op.EquipSlot, Seq); break;
	case EClientOpKind::UnequipItem: ServerUnequipItem(Op.ClientRequestId, Op.EquipSlot, Op.ExpectedItemId, Seq); break;
	case EClientOpKind::SwitchWeaponSet: ServerSwitchWeaponSet(Op.ClientRequestId, Op.IntA); break;
	case EClientOpKind::AttachWeaponPart: ServerAttachWeaponPart(Op.ClientRequestId, Op.IdA, Op.IdB, Seq); break;
	case EClientOpKind::DetachWeaponPart: ServerDetachWeaponPart(Op.ClientRequestId, Op.IdA, Op.AttachSlot, Op.ExpectedPartId, Seq); break;
	case EClientOpKind::InstallArmorMod: ServerInstallArmorMod(Op.ClientRequestId, Op.IdA, Op.IdB, Seq); break;
	case EClientOpKind::RaiseSoul: ServerRaiseSoul(Op.ClientRequestId, Op.IdA, Seq); break;
	case EClientOpKind::ChooseSoulBonus: ServerChooseSoulBonus(Op.ClientRequestId, Op.IdA, Op.IntA, Seq); break;
	case EClientOpKind::ShredItem: ServerShredItem(Op.ClientRequestId, Op.IdA, Seq); break;
	case EClientOpKind::ClaimPersonalLoot: ServerClaimPersonalLoot(Op.ClientRequestId, Op.IdA, Seq); break;
	case EClientOpKind::CraftDrone: ServerCraftDrone(Op.ClientRequestId, Op.PlanId, Op.BuildCode, Op.bFlag, Seq); break;
	}
}

void UOutpostInventoryComponent::CompleteServerRpc(uint32 ClientRequestId, EOutpostInventoryOpResult Result)
{
	ClientInventoryOpResult(ClientRequestId, Result, TransactionSeq);
}

void UOutpostInventoryComponent::ClientStorageWarning_Implementation(bool bSaveFailed, const FText& WarningText)
{
	bLastSaveFailed = bSaveFailed;
	LastSaveWarning = WarningText;
	InventoryChangedEvent.Broadcast(TransactionSeq);
}

void UOutpostInventoryComponent::ClientInventoryOpResult_Implementation(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 NewServerSeq)
{
	TransactionSeq = NewServerSeq;
	if (!PendingClientOps.IsEmpty() && PendingClientOps[0].ClientRequestId == ClientRequestId)
	{
		PendingClientOps.RemoveAt(0);
	}
	// Keep bClientOpInFlight == true during Broadcast so any new Request* issued inside OnInventoryOpCompleted
	// is queued cleanly instead of being dispatched twice!
	bClientOpInFlight = true;
	InventoryOpCompletedEvent.Broadcast(ClientRequestId, Result, NewServerSeq);
	bClientOpInFlight = false;

	if (!PendingClientOps.IsEmpty())
	{
		bClientOpInFlight = true;
		DispatchClientOp(PendingClientOps[0]);
	}
}

// --- Client-facing requests (queue + RPC when remote, execute directly on authority) ---

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestMoveItem(int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::MoveItem;
		Op.IdA = InstanceId;
		Op.ContainerId = TargetContainerId;
		Op.IntA = GridX;
		Op.IntB = GridY;
		Op.bFlag = bRotated;
		return EnqueueOrDispatchClientOp(Op);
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
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestAutoSort(uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::AutoSort;
		return EnqueueOrDispatchClientOp(Op);
	}
	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, false);
	if (Pre != EOutpostInventoryOpResult::Success) { return Pre; }

	TGuardValue<bool> Lock(bTransactionLocked, true);
	const UOutpostItemDatabase& Db = *GetDatabase();

	// Work on a full copy so a full box NEVER creates overlaps or loses items!
	TArray<FOutpostItemInstance> WorkingBag = BagItems;

	// 1. Tentatively assign matching main-bag items to auto-collecting boxes.
	for (FOutpostItemInstance& Item : WorkingBag)
	{
		if (Item.ContainerId != BagContainerName) { continue; }
		const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
		if (!Def || Def->Category == EOutpostItemCategory::Box) { continue; }

		for (const FOutpostItemInstance& BoxInst : WorkingBag)
		{
			if (BoxInst.ContainerId != BagContainerName || !BoxInst.bAutoCollect) { continue; }
			const FName BoxContainer = OutpostGridRules::MakeBoxContainerId(BoxInst.InstanceId);
			if (ContainerAcceptsItemInArray(WorkingBag, BoxContainer, *Def, Item, Db))
			{
				Item.ContainerId = BoxContainer;
				break;
			}
		}
	}

	// 2. Pack all boxes FIRST; any overflow item that no longer fits in a box falls back cleanly into "bag".
	TArray<FName> BoxContainers;
	for (const FOutpostItemInstance& Item : WorkingBag)
	{
		const FOutpostItemDef* Def = Db.FindItem(Item.DefId);
		if (Def && Def->Category == EOutpostItemCategory::Box)
		{
			BoxContainers.AddUnique(OutpostGridRules::MakeBoxContainerId(Item.InstanceId));
		}
	}

	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};

	auto PackContainer = [&](FName ContainerId, bool bFallbackOverflowToBag) -> bool
	{
		TArray<int32> Indices;
		for (int32 i = 0; i < WorkingBag.Num(); ++i)
		{
			if (WorkingBag[i].ContainerId == ContainerId)
			{
				Indices.Add(i);
			}
		}
		Indices.Sort([&](int32 A, int32 B)
		{
			const FOutpostItemInstance& IA = WorkingBag[A];
			const FOutpostItemInstance& IB = WorkingBag[B];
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
			FOutpostItemInstance& Item = WorkingBag[Idx];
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
				if (bFallbackOverflowToBag)
				{
					// Box is full -> keep this item safely in the main bag instead of corrupting box layout.
					Item.ContainerId = BagContainerName;
					continue;
				}
				return false;
			}

			Item.GridX = BestX;
			Item.GridY = BestY;
			Item.bRotated = bBestRot;
			Placed.Add(Item);
		}
		return true;
	};

	for (FName BoxContainer : BoxContainers)
	{
		PackContainer(BoxContainer, /*bFallbackOverflowToBag=*/true);
	}
	if (!PackContainer(BagContainerName, /*bFallbackOverflowToBag=*/false))
	{
		// Even the main bag could not pack cleanly -> abort without touching BagItems!
		return EOutpostInventoryOpResult::NoSpace;
	}

	BagItems = MoveTemp(WorkingBag);
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestToggleBoxAutoCollect(int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::ToggleBoxAutoCollect;
		Op.IdA = BoxInstanceId;
		Op.bFlag = bAutoCollect;
		return EnqueueOrDispatchClientOp(Op);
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
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestEquipItem(int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::EquipItem;
		Op.IdA = InstanceId;
		Op.EquipSlot = TargetSlot;
		return EnqueueOrDispatchClientOp(Op);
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

	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestUnequipItem(EOutpostEquipSlot SourceSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::UnequipItem;
		Op.EquipSlot = SourceSlot;
		if (const FOutpostItemInstance* Current = GetEquippedItem(SourceSlot))
		{
			Op.ExpectedItemId = Current->InstanceId;
		}
		return EnqueueOrDispatchClientOp(Op);
	}
	return ExecuteUnequipItemInternal(SourceSlot, 0, ExpectedSeq);
}

EOutpostInventoryOpResult UOutpostInventoryComponent::ExecuteUnequipItemInternal(EOutpostEquipSlot SourceSlot, int64 ExpectedItemInstanceId, uint32 ExpectedSeq)
{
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
	if (ExpectedItemInstanceId > 0 && EquippedItems[EqIdx].Item.InstanceId != ExpectedItemInstanceId)
	{
		return EOutpostInventoryOpResult::StaleTransaction;
	}

	// Rule: the infinite-ammo fallback pistol must ALWAYS remain equipped (swap via RequestEquipItem, never unequip last).
	if (SourceSlot == EOutpostEquipSlot::WeaponSet1Sidearm)
	{
		return EOutpostInventoryOpResult::CannotUnequipLastSidearm;
	}
	if (SourceSlot == EOutpostEquipSlot::WeaponSet2Sidearm && GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm) == nullptr)
	{
		return EOutpostInventoryOpResult::CannotUnequipLastSidearm;
	}

	FOutpostItemInstance ItemCopy = EquippedItems[EqIdx].Item;
	ItemCopy.bIsNewLoot = false;
	if (!PlaceItemIntoBagOrAutoBox(ItemCopy, Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}
	EquippedItems.RemoveAt(EqIdx);

	// If the currently active weapon set became completely empty (no main and no dedicated sidearm), switch back to the other set if populated.
	if (ActiveWeaponSet == 1
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main) == nullptr
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet2Sidearm) == nullptr)
	{
		ActiveWeaponSet = 0;
	}

	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestSwitchWeaponSet(int32 NewSetIndex)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::SwitchWeaponSet;
		Op.IntA = NewSetIndex;
		return EnqueueOrDispatchClientOp(Op);
	}
	if (NewSetIndex != 0 && NewSetIndex != 1)
	{
		return EOutpostInventoryOpResult::EmptyWeaponSet;
	}
	// Reject activating an empty weapon set (Set 2 needs at least its own main weapon or its own second pistol).
	if (NewSetIndex == 1
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet2Main) == nullptr
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet2Sidearm) == nullptr)
	{
		return EOutpostInventoryOpResult::EmptyWeaponSet;
	}
	if (NewSetIndex == 0
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main) == nullptr
		&& GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm) == nullptr)
	{
		return EOutpostInventoryOpResult::EmptyWeaponSet;
	}

	const uint8 Clamped = static_cast<uint8>(NewSetIndex);
	if (ActiveWeaponSet != Clamped)
	{
		ActiveWeaponSet = Clamped;
		CommitMutation(false);
	}
	return EOutpostInventoryOpResult::Success;
}

bool UOutpostInventoryComponent::EnsureContainerStillAcceptsOrRelocateToBag(int64 ItemInstanceId, const UOutpostItemDatabase& Db)
{
	int32 BagIdx = INDEX_NONE;
	FOutpostItemInstance* Item = FindItemMutable(ItemInstanceId, &BagIdx, nullptr);
	if (!Item || BagIdx == INDEX_NONE || Item->ContainerId == BagContainerName)
	{
		return true;
	}
	const FOutpostItemDef* Def = Db.FindItem(Item->DefId);
	if (!Def)
	{
		return false;
	}
	if (ContainerAcceptsItem(Item->ContainerId, *Def, *Item, Db))
	{
		return true;
	}
	// Item no longer fits its box filter (e.g. a Seal or ArmorMod was attached to a gray item inside the Scrap Bin) -> relocate to "bag"!
	auto GetBaseSize = [&Db](FName DefId) -> FIntPoint
	{
		const FOutpostItemDef* D = Db.FindItem(DefId);
		return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
	};
	int32 FreeX = 0, FreeY = 0;
	bool bFreeRot = false;
	if (!OutpostGridRules::FindFirstFreeSpot(
		BagItems, GetBaseSize, BagContainerName, Db.GridConfig().BagColumns, Db.GridConfig().MaxRows,
		Item->InstanceId, Def->GridWidth, Def->GridHeight, true, FreeX, FreeY, bFreeRot))
	{
		return false;
	}
	Item->ContainerId = BagContainerName;
	Item->GridX = FreeX;
	Item->GridY = FreeY;
	Item->bRotated = bFreeRot;
	return true;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestAttachWeaponPart(int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::AttachWeaponPart;
		Op.IdA = WeaponInstanceId;
		Op.IdB = PartInstanceId;
		return EnqueueOrDispatchClientOp(Op);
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

	const TArray<FOutpostItemInstance> BagRollback = BagItems;
	const TArray<FOutpostEquippedSlotEntry> EqRollback = EquippedItems;

	const FOutpostItemInstance PartBackup = *PartItemPtr;
	const FName PrevContainer = PartBackup.ContainerId;
	BagItems.RemoveAt(PartBagIdx);

	WeaponItem = FindItemMutable(WeaponInstanceId);
	if (!WeaponItem)
	{
		BagItems = BagRollback;
		EquippedItems = EqRollback;
		return EOutpostInventoryOpResult::ItemNotFound;
	}

	if (ExistingAttIdx != INDEX_NONE)
	{
		FOutpostItemInstance ReturnedPart;
		ReturnedPart.InstanceId = WeaponItem->Attachments[ExistingAttIdx].PartInstanceId;
		ReturnedPart.DefId = WeaponItem->Attachments[ExistingAttIdx].PartDefId;
		if (!PlaceItemIntoBagOrAutoBox(ReturnedPart, Db, PrevContainer))
		{
			BagItems = BagRollback;
			EquippedItems = EqRollback;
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

	// Ensure the modified weapon is still allowed in its container (e.g. relocate out of Scrap Bin into Bag, or rollback if no space).
	if (!EnsureContainerStillAcceptsOrRelocateToBag(WeaponInstanceId, Db))
	{
		BagItems = BagRollback;
		EquippedItems = EqRollback;
		return EOutpostInventoryOpResult::NoSpace;
	}

	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestDetachWeaponPart(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::DetachWeaponPart;
		Op.IdA = WeaponInstanceId;
		Op.AttachSlot = AttachSlot;
		if (const FOutpostItemInstance* Weapon = FindItemById(WeaponInstanceId))
		{
			if (const FOutpostAttachedPart* Part = Weapon->FindAttachment(AttachSlot))
			{
				Op.ExpectedPartId = Part->PartInstanceId;
			}
		}
		return EnqueueOrDispatchClientOp(Op);
	}
	return ExecuteDetachWeaponPartInternal(WeaponInstanceId, AttachSlot, 0, ExpectedSeq);
}

EOutpostInventoryOpResult UOutpostInventoryComponent::ExecuteDetachWeaponPartInternal(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, int64 ExpectedPartInstanceId, uint32 ExpectedSeq)
{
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
	if (ExpectedPartInstanceId > 0 && WeaponItem->Attachments[AttIdx].PartInstanceId != ExpectedPartInstanceId)
	{
		return EOutpostInventoryOpResult::StaleTransaction;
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

	WeaponItem = FindItemMutable(WeaponInstanceId);
	if (WeaponItem && WeaponItem->Attachments.IsValidIndex(AttIdx))
	{
		WeaponItem->Attachments.RemoveAt(AttIdx);
	}
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestInstallArmorMod(int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::InstallArmorMod;
		Op.IdA = ArmorInstanceId;
		Op.IdB = ModInstanceId;
		return EnqueueOrDispatchClientOp(Op);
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

	const TArray<FOutpostItemInstance> BagRollback = BagItems;
	const TArray<FOutpostEquippedSlotEntry> EqRollback = EquippedItems;
	const FName ModDefId = ModItem->DefId;
	BagItems.RemoveAt(ModBagIdx);
	ArmorItem = FindItemMutable(ArmorInstanceId);
	if (ArmorItem)
	{
		ArmorItem->InstalledArmorMods.Add(ModDefId);
	}
	if (!EnsureContainerStillAcceptsOrRelocateToBag(ArmorInstanceId, Db))
	{
		BagItems = BagRollback;
		EquippedItems = EqRollback;
		return EOutpostInventoryOpResult::NoSpace;
	}
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestRaiseSoul(int64 ItemInstanceId, uint32 ExpectedSeq, int32 OptionalRollSeed)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::RaiseSoul;
		Op.IdA = ItemInstanceId;
		return EnqueueOrDispatchClientOp(Op);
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

	if (!Item->PendingSoulChoices.IsEmpty())
	{
		return EOutpostInventoryOpResult::Success;
	}

	RollThreeSoulChoices(*Def, *Item, Db, OptionalRollSeed, Item->PendingSoulChoices);
	// Flush immediately so restarting right after clicking "Raise soul" NEVER loses or rerolls the 3 choices!
	CommitMutation(/*bFlushSaveImmediately=*/true);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestChooseSoulBonus(int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::ChooseSoulBonus;
		Op.IdA = ItemInstanceId;
		Op.IntA = ChoiceIndex;
		return EnqueueOrDispatchClientOp(Op);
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

	CommitMutation(/*bFlushSaveImmediately=*/true);
	SoulReadyChangedEvent.Broadcast(ItemInstanceId, Db.CanRaiseSoul(*Item));
	if (const FOutpostItemDef* SoulDef = Db.FindItem(Item->DefId); SoulDef && SoulDef->IsWeapon())
	{
		if (Item->AppliedSoulTier == 1)
		{
			TryTriggerWeaponSoulCallout(1);
		}
		else if (Item->AppliedSoulTier == 2)
		{
			TryTriggerWeaponSoulCallout(2);
		}
	}
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestShredItem(int64 ItemInstanceId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::ShredItem;
		Op.IdA = ItemInstanceId;
		return EnqueueOrDispatchClientOp(Op);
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
	// Protect items with permanent armor modifications or permanent weapon seals from direct shredding!
	if (!Item->InstalledArmorMods.IsEmpty() || Item->FindAttachment(EOutpostWeaponAttachSlot::Seal) != nullptr)
	{
		return EOutpostInventoryOpResult::CannotShredModifiedItem;
	}
	if (Item->Soul > 0 || Item->AppliedSoulTier > 0 || !Db.CanShredItem(*Item))
	{
		return EOutpostInventoryOpResult::CannotShredSouledItem;
	}

	const TArray<FOutpostItemInstance> BagRollback = BagItems;
	const FOutpostItemInstance Backup = *Item;
	const FName MatId = Def->ShredMaterialId;
	const int32 Yield = Def->ShredYield;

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

	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestClaimPersonalLoot(int64 LootId, const FString& RequestingPlayerId, uint32 ExpectedSeq)
{
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::ClaimPersonalLoot;
		Op.IdA = LootId;
		return EnqueueOrDispatchClientOp(Op);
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

	// Authoritative server-side ownership check: must match this component's server OwnerPlayerId AND RequestingPlayerId.
	const FString& EffectiveClaimer = !OwnerPlayerId.IsEmpty() ? OwnerPlayerId : RequestingPlayerId;
	if (PersonalLootDrops[DropIdx].OwnerPlayerId != EffectiveClaimer
		|| (!RequestingPlayerId.IsEmpty() && RequestingPlayerId != EffectiveClaimer))
	{
		return EOutpostInventoryOpResult::LootNotOwnedByPlayer;
	}

	// Verify player is alive and within pickup distance of the loot drop.
	EOutpostInventoryOpResult SpatialFail = EOutpostInventoryOpResult::Success;
	if (!ValidateOwnerCanClaimLootAt(PersonalLootDrops[DropIdx].WorldPosCm, SpatialFail))
	{
		return SpatialFail;
	}

	FOutpostItemInstance ClaimedItem = PersonalLootDrops[DropIdx].Item;
	ClaimedItem.bIsNewLoot = true;
	if (!PlaceItemIntoBagOrAutoBox(ClaimedItem, Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}
	PersonalLootDrops[DropIdx].bClaimed = true;
	PersonalLootDrops.RemoveAt(DropIdx);
	CommitMutation(false);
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
			CommitMutation(false);
		}
		else
		{
			// Send seen-mark to the server so subsequent FastArray updates do not restore the gold "new" diamond!
			if (bSimulateRemoteClientForTests && TestServerTarget.IsValid())
			{
				TestServerTarget->RequestMarkItemSeen(InstanceId);
			}
			else
			{
				ServerMarkItemSeen(InstanceId);
			}
			InventoryChangedEvent.Broadcast(TransactionSeq);
		}
	}
	return EOutpostInventoryOpResult::Success;
}

void UOutpostInventoryComponent::ServerMarkItemSeen_Implementation(int64 InstanceId)
{
	RequestMarkItemSeen(InstanceId);
}

// --- Server RPC trampolines (every call reports authoritative result + seq back via ClientInventoryOpResult) ---

void UOutpostInventoryComponent::ServerMoveItem_Implementation(uint32 ClientRequestId, int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestMoveItem(InstanceId, TargetContainerId, GridX, GridY, bRotated, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerAutoSort_Implementation(uint32 ClientRequestId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestAutoSort(ExpectedSeq));
}

void UOutpostInventoryComponent::ServerToggleBoxAutoCollect_Implementation(uint32 ClientRequestId, int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestToggleBoxAutoCollect(BoxInstanceId, bAutoCollect, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerEquipItem_Implementation(uint32 ClientRequestId, int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestEquipItem(InstanceId, TargetSlot, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerUnequipItem_Implementation(uint32 ClientRequestId, EOutpostEquipSlot SourceSlot, int64 ExpectedItemInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, ExecuteUnequipItemInternal(SourceSlot, ExpectedItemInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerSwitchWeaponSet_Implementation(uint32 ClientRequestId, int32 NewSetIndex)
{
	CompleteServerRpc(ClientRequestId, RequestSwitchWeaponSet(NewSetIndex));
}

void UOutpostInventoryComponent::ServerAttachWeaponPart_Implementation(uint32 ClientRequestId, int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestAttachWeaponPart(WeaponInstanceId, PartInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerDetachWeaponPart_Implementation(uint32 ClientRequestId, int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, int64 ExpectedPartInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, ExecuteDetachWeaponPartInternal(WeaponInstanceId, AttachSlot, ExpectedPartInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerInstallArmorMod_Implementation(uint32 ClientRequestId, int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestInstallArmorMod(ArmorInstanceId, ModInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerRaiseSoul_Implementation(uint32 ClientRequestId, int64 ItemInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestRaiseSoul(ItemInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerChooseSoulBonus_Implementation(uint32 ClientRequestId, int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestChooseSoulBonus(ItemInstanceId, ChoiceIndex, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerShredItem_Implementation(uint32 ClientRequestId, int64 ItemInstanceId, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestShredItem(ItemInstanceId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerClaimPersonalLoot_Implementation(uint32 ClientRequestId, int64 LootId, uint32 ExpectedSeq)
{
	// Never trust a client-supplied player ID: enforce this PlayerState's server-side OwnerPlayerId!
	CompleteServerRpc(ClientRequestId, RequestClaimPersonalLoot(LootId, OwnerPlayerId, ExpectedSeq));
}

void UOutpostInventoryComponent::ServerCraftDrone_Implementation(uint32 ClientRequestId, FName PlanId, const FString& BuildCode, bool bAutoEquipIfSlotEmpty, uint32 ExpectedSeq)
{
	CompleteServerRpc(ClientRequestId, RequestCraftDrone(PlanId, BuildCode, bAutoEquipIfSlotEmpty, ExpectedSeq));
}

bool UOutpostInventoryComponent::ServerUnlockDroneBlueprint(FName PlanId)
{
	if (!HasServerAuthority() || PlanId.IsNone())
	{
		return false;
	}
	const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(this);
	if (!DroneDb || !DroneDb->IsLoaded() || !DroneDb->FindBlueprint(PlanId))
	{
		return false;
	}
	if (UnlockedDroneBlueprints.Contains(PlanId))
	{
		return true;
	}
	UnlockedDroneBlueprints.Add(PlanId);
	CommitMutation(false);
	return true;
}

int32 UOutpostInventoryComponent::CountBagSupplyByDefId(FName DefId) const
{
	if (DefId.IsNone())
	{
		return 0;
	}
	int32 Total = 0;
	for (const FOutpostItemInstance& Item : BagItems)
	{
		if (Item.DefId == DefId)
		{
			Total += FMath::Max(1, Item.StackCount);
		}
	}
	return Total;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::RequestCraftDrone(
	FName PlanId,
	const FString& BuildCode,
	bool bAutoEquipIfSlotEmpty,
	uint32 ExpectedSeq,
	int64* OutCraftedInstanceId)
{
	if (OutCraftedInstanceId)
	{
		*OutCraftedInstanceId = 0;
	}
	if (!HasServerAuthority())
	{
		FPendingClientOp Op;
		Op.Kind = EClientOpKind::CraftDrone;
		Op.PlanId = PlanId;
		Op.BuildCode = BuildCode;
		Op.bFlag = bAutoEquipIfSlotEmpty;
		return EnqueueOrDispatchClientOp(Op);
	}

	const EOutpostInventoryOpResult Pre = ValidateTransactionPreconditions(ExpectedSeq, true);
	if (Pre != EOutpostInventoryOpResult::Success)
	{
		return Pre;
	}

	constexpr int32 MaxDroneBuildCodeLen = 256;
	if (BuildCode.Len() > MaxDroneBuildCodeLen)
	{
		return EOutpostInventoryOpResult::InvalidDroneConfiguration;
	}

	// Authoritative workbench & life check: players may only craft drones while alive/standing near Bodkin's workbench.
	const APlayerState* OwnerPS = Cast<APlayerState>(GetOwner());
	const APawn* OwnerPawn = OwnerPS ? OwnerPS->GetPawn() : nullptr;
	if (!OwnerPawn)
	{
		return EOutpostInventoryOpResult::PlayerDead;
	}
	if (const AOutpostCharacter* OwnerChar = Cast<AOutpostCharacter>(OwnerPawn))
	{
		if (!OwnerChar->IsAlive())
		{
			return EOutpostInventoryOpResult::PlayerDead;
		}
	}
	if (!OutpostDroneBenchRules::IsNearDroneWorkbench(GetWorld(), OwnerPawn->GetActorLocation()))
	{
		return EOutpostInventoryOpResult::NotAtWorkbench;
	}

	const UOutpostDroneDatabase* DroneDb = UOutpostDroneDatabase::Find(this);
	const UOutpostItemDatabase* ItemDb = GetDatabase();
	if (!DroneDb || !DroneDb->IsLoaded() || !ItemDb || !ItemDb->IsLoaded())
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}

	const FOutpostDroneBlueprintDef* Bp = DroneDb->FindBlueprint(PlanId);
	if (!Bp)
	{
		return EOutpostInventoryOpResult::InvalidDroneConfiguration;
	}
	if (!HasUnlockedDroneBlueprint(PlanId))
	{
		return EOutpostInventoryOpResult::BlueprintLocked;
	}

	TArray<FOutpostDroneSlotSelection> Selections;
	if (!BuildCode.IsEmpty())
	{
		FName DecodedPlan = NAME_None;
		if (!OutpostDroneRules::DecodeBuildCode(BuildCode, DecodedPlan, Selections) || DecodedPlan != PlanId)
		{
			return EOutpostInventoryOpResult::InvalidDroneConfiguration;
		}
	}
	else
	{
		Selections = OutpostDroneRules::BuildDefaultSelections(*Bp);
	}

	const FOutpostDroneValidationResult Validation = OutpostDroneRules::ValidateConfiguration(
		*DroneDb, PlanId, Selections, true, DroneDb->AllowUnimportedModelsForTests());
	if (!Validation.bValid)
	{
		if (Validation.Error == EOutpostDroneValidationError::ModelNotAvailable)
		{
			return EOutpostInventoryOpResult::DroneModelMissing;
		}
		return EOutpostInventoryOpResult::InvalidDroneConfiguration;
	}

	const FOutpostItemDef* DroneItemDef = ItemDb->FindItem(Bp->ItemDefId);
	if (!DroneItemDef || DroneItemDef->Category != EOutpostItemCategory::Device)
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}

	// Verify all provisional crafting materials exist before mutating anything.
	for (const FOutpostDroneProvisionalCostDef& Cost : Bp->ProvisionalCost)
	{
		if (CountBagSupplyByDefId(Cost.ItemDefId) < Cost.Count)
		{
			return EOutpostInventoryOpResult::InsufficientMaterials;
		}
	}

	TGuardValue<bool> Lock(bTransactionLocked, true);

	// Check destination space (either empty Device slot or bag/auto-box) BEFORE consuming materials.
	const bool bEquipDirectly = bAutoEquipIfSlotEmpty && GetEquippedItem(EOutpostEquipSlot::Device) == nullptr;
	FOutpostItemInstance Crafted;
	Crafted.InstanceId = AllocateInstanceId();
	Crafted.DefId = DroneItemDef->Id;
	Crafted.CustomName = Bp->Name;
	Crafted.Level = FMath::Max(1, DroneItemDef->DefaultLevel);
	Crafted.Soul = 0;
	Crafted.AppliedSoulTier = 0;
	Crafted.StackCount = 1;
	Crafted.bIsNewLoot = true;
	// Strictly store server-canonical build code derived from validated blueprint swap slots (never raw client strings).
	Crafted.DroneBuildCode = OutpostDroneRules::EncodeBuildCode(Bp->Id, Validation.CanonicalSelections);

	if (!bEquipDirectly)
	{
		TArray<FOutpostItemInstance> BagCopy = BagItems;
		auto GetBaseSize = [ItemDb](FName DefId) -> FIntPoint
		{
			const FOutpostItemDef* D = ItemDb->FindItem(DefId);
			return D ? FIntPoint(D->GridWidth, D->GridHeight) : FIntPoint(1, 1);
		};
		int32 FreeX = 0, FreeY = 0;
		bool bFreeRot = false;
		const bool bHasBagSpace = OutpostGridRules::FindFirstFreeSpot(
			BagCopy, GetBaseSize, BagContainerName, ItemDb->GridConfig().BagColumns, ItemDb->GridConfig().MaxRows,
			0, DroneItemDef->GridWidth, DroneItemDef->GridHeight, true, FreeX, FreeY, bFreeRot);
		if (!bHasBagSpace)
		{
			return EOutpostInventoryOpResult::NoSpace;
		}
	}

	// Atomically consume provisional materials from bag/boxes.
	for (const FOutpostDroneProvisionalCostDef& Cost : Bp->ProvisionalCost)
	{
		int32 Remaining = Cost.Count;
		for (int32 i = BagItems.Num() - 1; i >= 0 && Remaining > 0; --i)
		{
			if (BagItems[i].DefId != Cost.ItemDefId)
			{
				continue;
			}
			const int32 Take = FMath::Min(Remaining, FMath::Max(1, BagItems[i].StackCount));
			BagItems[i].StackCount -= Take;
			Remaining -= Take;
			if (BagItems[i].StackCount <= 0)
			{
				BagItems.RemoveAt(i);
			}
		}
	}

	const int64 CraftedId = Crafted.InstanceId;
	if (bEquipDirectly)
	{
		Crafted.ContainerId = NAME_None;
		FOutpostEquippedSlotEntry Entry;
		Entry.Slot = EOutpostEquipSlot::Device;
		Entry.Item = MoveTemp(Crafted);
		EquippedItems.Add(MoveTemp(Entry));
	}
	else if (!PlaceItemIntoBagOrAutoBox(Crafted, *ItemDb, BagContainerName))
	{
		ForcePlaceOverflowInBag(Crafted, *ItemDb);
	}

	CommitMutation(true);
	if (OutCraftedInstanceId)
	{
		*OutCraftedInstanceId = CraftedId;
	}
	return EOutpostInventoryOpResult::Success;
}

EOutpostInventoryOpResult UOutpostInventoryComponent::ServerClaimPersonalLootByDrone(
	int64 LootId,
	const FString& RequestingPlayerId,
	float MaxDroneRangeCm)
{
	if (!HasServerAuthority())
	{
		return EOutpostInventoryOpResult::NotAuthority;
	}
	if (bTransactionLocked)
	{
		return EOutpostInventoryOpResult::TransactionInProgress;
	}
	const UOutpostItemDatabase* Db = GetDatabase();
	if (!Db || !Db->IsLoaded())
	{
		return EOutpostInventoryOpResult::DatabaseUnavailable;
	}

	TGuardValue<bool> Lock(bTransactionLocked, true);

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

	// Strictly enforce owner identity: Gleaner NEVER claims another player's loot!
	const FString& EffectiveClaimer = !OwnerPlayerId.IsEmpty() ? OwnerPlayerId : RequestingPlayerId;
	if (EffectiveClaimer.IsEmpty()
		|| PersonalLootDrops[DropIdx].OwnerPlayerId != EffectiveClaimer
		|| (!RequestingPlayerId.IsEmpty() && RequestingPlayerId != EffectiveClaimer))
	{
		return EOutpostInventoryOpResult::LootNotOwnedByPlayer;
	}

	// Verify owner is alive (not downed) and loot lies within drone gather radius.
	if (const APlayerState* PS = Cast<APlayerState>(GetOwner()))
	{
		const APawn* Pawn = PS->GetPawn();
		if (!Pawn)
		{
			if (PS->GetPlayerController() != nullptr)
			{
				return EOutpostInventoryOpResult::PlayerDead;
			}
		}
		else
		{
			if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Pawn))
			{
				if (!Char->IsAlive())
				{
					return EOutpostInventoryOpResult::PlayerDead;
				}
			}
			const float LimitCm = FMath::Max(MaxLootPickupDistanceCm, MaxDroneRangeCm);
			if (FVector::Dist(Pawn->GetActorLocation(), PersonalLootDrops[DropIdx].WorldPosCm) > LimitCm)
			{
				return EOutpostInventoryOpResult::LootOutOfRange;
			}
		}
	}

	FOutpostItemInstance ClaimedItem = PersonalLootDrops[DropIdx].Item;
	ClaimedItem.bIsNewLoot = true;
	if (!PlaceItemIntoBagOrAutoBox(ClaimedItem, *Db))
	{
		return EOutpostInventoryOpResult::NoSpace;
	}
	PersonalLootDrops[DropIdx].bClaimed = true;
	PersonalLootDrops.RemoveAt(DropIdx);
	CommitMutation(false);
	return EOutpostInventoryOpResult::Success;
}

// --- AOutpostPlayerState ---

AOutpostPlayerState::AOutpostPlayerState()
{
	Inventory = CreateDefaultSubobject<UOutpostInventoryComponent>(TEXT("Inventory"));
}

void AOutpostPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostPlayerState, PartyId);
}

void AOutpostPlayerState::SetPartyId(int32 InPartyId)
{
	if (!HasAuthority())
	{
		return;
	}
	if (PartyId != InPartyId)
	{
		PartyId = InPartyId;
		ForceNetUpdate();
	}
}

void AOutpostPlayerState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CombatCooldownTimer);
	}
	if (Inventory && HasAuthority())
	{
		Inventory->FlushPendingSave();
	}
	Super::EndPlay(EndPlayReason);
}

AOutpostPlayerState* AOutpostPlayerState::FromPawn(const APawn* Pawn)
{
	return Pawn ? Pawn->GetPlayerState<AOutpostPlayerState>() : nullptr;
}

AOutpostPlayerState* AOutpostPlayerState::FromController(const AController* Controller)
{
	return Controller ? Controller->GetPlayerState<AOutpostPlayerState>() : nullptr;
}

UOutpostInventoryComponent* AOutpostPlayerState::FindInventory(const AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (const AOutpostPlayerState* PS = Cast<AOutpostPlayerState>(Actor))
	{
		return PS->GetInventory();
	}
	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		if (const AOutpostPlayerState* PS = FromPawn(Pawn))
		{
			return PS->GetInventory();
		}
	}
	if (const AController* Ctrl = Cast<AController>(Actor))
	{
		if (const AOutpostPlayerState* PS = FromController(Ctrl))
		{
			return PS->GetInventory();
		}
	}
	return Actor->FindComponentByClass<UOutpostInventoryComponent>();
}

void AOutpostPlayerState::NotifyCombatActivity(float DurationSeconds)
{
	if (!HasAuthority() || !Inventory)
	{
		return;
	}
	Inventory->SetInCombat(true);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CombatCooldownTimer,
			this,
			&AOutpostPlayerState::ClearCombatLock,
			FMath::Max(0.5f, DurationSeconds),
			false);
	}
}

void AOutpostPlayerState::ClearCombatLock()
{
	if (HasAuthority() && Inventory)
	{
		Inventory->SetInCombat(false);
	}
}

void AOutpostPlayerState::NotifyEnemyKilled(int32 EnemyLevel, float RarityBonus, const FVector& EnemyPosCm, int32 SoulGrant)
{
	NotifyEnemyKilledWithWeapon(0, EnemyLevel, RarityBonus, EnemyPosCm, SoulGrant);
}

void AOutpostPlayerState::NotifyEnemyKilledWithWeapon(int64 BestWeaponInstanceId, int32 EnemyLevel, float RarityBonus, const FVector& EnemyPosCm, int32 SoulGrant)
{
	if (!HasAuthority() || !Inventory)
	{
		return;
	}
	NotifyCombatActivity();

	// Grant FULL kill soul to the weapon that dealt the most accepted damage to this enemy (fallback to active weapon only if unspecified).
	int64 TargetWeaponId = BestWeaponInstanceId;
	if (TargetWeaponId <= 0 || !Inventory->FindItemById(TargetWeaponId))
	{
		const FOutpostItemInstance* ActiveWeapon = Inventory->ResolveMainWeaponForSet(Inventory->GetActiveWeaponSet());
		if (!ActiveWeapon)
		{
			ActiveWeapon = Inventory->ResolveSidearmForSet(Inventory->GetActiveWeaponSet());
		}
		TargetWeaponId = ActiveWeapon ? ActiveWeapon->InstanceId : 0;
	}
	if (TargetWeaponId > 0 && SoulGrant > 0)
	{
		Inventory->AddSoul(TargetWeaponId, SoulGrant);
	}

	const FString& OwnerId = Inventory->GetOwnerPlayerId();
	if (!OwnerId.IsEmpty())
	{
		Inventory->SpawnPersonalLoot(OwnerId, FMath::Max(1, EnemyLevel), FMath::Max(0.f, RarityBonus), EnemyPosCm);
	}
}

FName AOutpostPlayerState::GetActiveWeaponDefId(bool bSidearm) const
{
	return Inventory ? Inventory->GetActiveWeaponDefId(bSidearm) : NAME_None;
}

int32 AOutpostPlayerState::GetActiveMagazineCapacity(int32 FallbackMag, bool bSidearm) const
{
	return Inventory ? Inventory->GetActiveMagazineCapacity(FallbackMag, bSidearm) : FallbackMag;
}

EOutpostWeightClass AOutpostPlayerState::GetCharacterWeightClass() const
{
	return Inventory ? Inventory->GetWeightClass() : EOutpostWeightClass::Light;
}

FOutpostComputedStats AOutpostPlayerState::GetActiveWeaponStats(bool bSidearm) const
{
	return Inventory ? Inventory->GetActiveWeaponStats(bSidearm) : FOutpostComputedStats();
}
