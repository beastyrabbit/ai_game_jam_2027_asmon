#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OutpostItems.h"
#include "OutpostInventory.generated.h"

/** Result code returned by every server-validated inventory/equipment/mod/soul/loot operation. */
UENUM()
enum class EOutpostInventoryOpResult : uint8
{
	Success = 0,
	NotAuthority,
	BlockedInCombat,
	StaleTransaction,
	TransactionInProgress,
	ItemNotFound,
	InvalidContainer,
	NoSpace,
	IncompatibleSlot,
	IncompatibleAttachment,
	NotRemovable,
	ArmorModSlotsFull,
	NotEnoughSoul,
	PendingSoulChoiceRequired,
	InvalidSoulChoice,
	CannotShredSouledItem,
	CannotShredItemType,
	LootNotFound,
	LootNotOwnedByPlayer,
	DatabaseUnavailable,
};

/** One personal loot drop belonging strictly to one player (no other player can claim it). */
USTRUCT()
struct FOutpostPersonalLootDrop
{
	GENERATED_BODY()

	UPROPERTY() int64 LootId = 0;
	UPROPERTY() FString OwnerPlayerId;
	UPROPERTY() FOutpostItemInstance Item;
	UPROPERTY() FVector WorldPosCm = FVector::ZeroVector;
	UPROPERTY() bool bClaimed = false;
};

/** Equipped slot mapping entry (UPROPERTY-friendly array form for replication and serialization). */
USTRUCT()
struct FOutpostEquippedSlotEntry
{
	GENERATED_BODY()

	UPROPERTY() EOutpostEquipSlot Slot = EOutpostEquipSlot::None;
	UPROPERTY() FOutpostItemInstance Item;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostInventoryChanged, uint32 /*TransactionSeq*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostSoulReadyChanged, int64 /*ItemInstanceId*/, bool /*bReady*/);

/**
 * Server-authoritative grid bag, 5 auto-sorting boxes, 13-slot character equipment (5 armor + 4 extras + 2 weapon sets + shared pistol),
 * weapon/armor modification, manual "Raise soul" with persisted 3-choice server rolls, personal 6-tier loot and shredder.
 *
 * UI windows (jam/menue) bind to OnInventoryChanged() / OnSoulReadyChanged() and call the Request* methods;
 * other players receive only VisibleEquipment (numeric visual IDs).
 */
UCLASS(ClassGroup=(Outpost), meta=(BlueprintSpawnableComponent))
class UOutpostInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOutpostInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Public read-only queries for UI windows (jam/menue) & gameplay ---

	const TArray<FOutpostItemInstance>& GetBagItems() const { return BagItems; }
	const TArray<FOutpostEquippedSlotEntry>& GetEquippedItems() const { return EquippedItems; }
	const FOutpostVisibleEquipmentNet& GetVisibleEquipment() const { return VisibleEquipment; }
	const TArray<FOutpostPersonalLootDrop>& GetPersonalLootDrops() const { return PersonalLootDrops; }

	const FOutpostItemInstance* FindItemById(int64 InstanceId, EOutpostEquipSlot* OutEquipSlot = nullptr) const;
	const FOutpostItemInstance* GetEquippedItem(EOutpostEquipSlot Slot) const;
	/** Resolves active sidearm for SetIndex (0 or 1): if Set 2 has no pistol, Set 1's pistol is shared automatically. */
	const FOutpostItemInstance* ResolveSidearmForSet(int32 SetIndex) const;
	const FOutpostItemInstance* ResolveMainWeaponForSet(int32 SetIndex) const;

	int32 GetActiveWeaponSet() const { return ActiveWeaponSet; }
	bool IsInCombat() const { return bInCombat; }
	uint32 GetTransactionSeq() const { return TransactionSeq; }
	EOutpostWeightClass GetWeightClass(int32* OutPoints = nullptr) const;
	FOutpostComputedStats ComputeTotalLoadoutStats() const;

	/** Returns all bag/box item IDs that fit into TargetEquipSlot (for UI click-to-filter on character slots). */
	TArray<int64> FilterBagItemsForEquipSlot(EOutpostEquipSlot TargetEquipSlot) const;

	/** Searches bag and boxes by substring in item name/defId/effect and returns matching instance IDs. */
	TArray<int64> SearchBagItems(const FString& Query) const;

	/** True when any equipped or bagged weapon has reached its next soul threshold or has pending bonus choices. */
	bool HasAnyItemReadyToRaiseSoul() const;

	/** Delegates for menu windows (jam/menue) and combat HUD indicator. */
	FOnOutpostInventoryChanged& OnInventoryChanged() { return InventoryChangedEvent; }
	FOnOutpostSoulReadyChanged& OnSoulReadyChanged() { return SoulReadyChangedEvent; }

	// --- Server-side state & persistence controls ---

	/** Initializes starter loadout + 5 boxes from items.json if empty (or loads persisted profile from UOutpostSaveSubsystem). */
	void InitializeLoadout(const FString& InOwnerPlayerId, bool bLoadFromSaveSubsystem = true);

	/** Persists full inventory, equipment, boxes, attachments and pending soul offers via UOutpostSaveSubsystem. */
	bool SaveToProfile() const;

	/** Restores full inventory state from UOutpostSaveSubsystem (including pending soul offers so relogs cannot reroll). */
	bool LoadFromProfile();

	/** Serializes / deserializes the full inventory state to JSON (also used for owner-only replication). */
	FString ExportSnapshotJson() const;
	bool ImportSnapshotJson(const FString& JsonText);

	/** Server updates combat lock (blocks equipment swap, mod changes and shredder; weapon set switch stays allowed). */
	void SetInCombat(bool bNewInCombat);

	/** Grants soul to a weapon/item on the server; never auto-levels, only notifies UI when threshold is reached. */
	EOutpostInventoryOpResult AddSoul(int64 ItemInstanceId, int32 DeltaSoul);

	/** Server creates a personal loot drop owned strictly by OwnerPlayerId with 6 rarity tiers from items.json. */
	int64 SpawnPersonalLoot(const FString& TargetOwnerPlayerId, int32 EnemyLevel, float RarityBonus, const FVector& WorldPosCm, int32 RandomSeed = 0);

	/** Integrity invariant: verifies every InstanceId exists in exactly one location (zero duplicates). */
	bool VerifyNoDuplicates(FString* OutError = nullptr) const;

	// --- Client/Menu request API (routes to server RPC when called on client, executes directly on authority) ---

	EOutpostInventoryOpResult RequestMoveItem(int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestAutoSort(uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestToggleBoxAutoCollect(int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestEquipItem(int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestUnequipItem(EOutpostEquipSlot SourceSlot, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestSwitchWeaponSet(int32 NewSetIndex);
	EOutpostInventoryOpResult RequestAttachWeaponPart(int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestDetachWeaponPart(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestInstallArmorMod(int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestRaiseSoul(int64 ItemInstanceId, uint32 ExpectedSeq, int32 OptionalRollSeed = 0);
	EOutpostInventoryOpResult RequestChooseSoulBonus(int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestShredItem(int64 ItemInstanceId, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestClaimPersonalLoot(int64 LootId, const FString& RequestingPlayerId, uint32 ExpectedSeq);
	EOutpostInventoryOpResult RequestMarkItemSeen(int64 InstanceId);

	/** Server-only helper for tests and quests to directly grant a specific item into bag/auto-collecting box. */
	int64 ServerGrantItem(FName DefId, int32 Level = 0, int32 Soul = -1, int32 StackCount = 1, bool bMarkNewLoot = true);

private:
	// --- Reliable Server RPCs (all gameplay-mutating client requests validate on authority) ---
	UFUNCTION(Server, Reliable) void ServerMoveItem(int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerAutoSort(uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerToggleBoxAutoCollect(int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerEquipItem(int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerUnequipItem(EOutpostEquipSlot SourceSlot, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerSwitchWeaponSet(int32 NewSetIndex);
	UFUNCTION(Server, Reliable) void ServerAttachWeaponPart(int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerDetachWeaponPart(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerInstallArmorMod(int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerRaiseSoul(int64 ItemInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerChooseSoulBonus(int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerShredItem(int64 ItemInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerClaimPersonalLoot(int64 LootId, const FString& RequestingPlayerId, uint32 ExpectedSeq);

	UFUNCTION() void OnRep_VisibleEquipment();
	UFUNCTION() void OnRep_OwnerSnapshotJson();

	bool HasServerAuthority() const;
	const UOutpostItemDatabase* GetDatabase() const;
	EOutpostInventoryOpResult ValidateTransactionPreconditions(uint32 ExpectedSeq, bool bCheckCombatLock) const;
	void CommitMutation();
	void RebuildVisibleEquipment();
	void BindBeforeSaveHook();
	void UnbindBeforeSaveHook();
	void HandleBeforeSave(class UOutpostSaveSubsystem* SaveSubsystem);
	bool PlaceItemIntoBagOrAutoBox(FOutpostItemInstance& Item, const UOutpostItemDatabase& Db, FName PreferredContainer = NAME_None);
	FOutpostItemInstance* FindItemMutable(int64 InstanceId, int32* OutBagIdx = nullptr, int32* OutEquipIdx = nullptr);
	int32 GetContainerColumns(FName ContainerId, const UOutpostItemDatabase& Db) const;
	bool ContainerAcceptsItem(FName ContainerId, const FOutpostItemDef& Def, const FOutpostItemInstance& Inst, const UOutpostItemDatabase& Db) const;
	int64 AllocateInstanceId();
	void RollThreeSoulChoices(const FOutpostItemDef& Def, const FOutpostItemInstance& Item, const UOutpostItemDatabase& Db, int32 RollSeed, TArray<FOutpostItemStatRoll>& OutChoices) const;

	UPROPERTY()
	TArray<FOutpostItemInstance> BagItems;

	UPROPERTY()
	TArray<FOutpostEquippedSlotEntry> EquippedItems;

	UPROPERTY()
	TArray<FOutpostPersonalLootDrop> PersonalLootDrops;

	/** Replicated to ALL peers: numeric visual IDs of equipped armor, extras and active weapons only. */
	UPROPERTY(ReplicatedUsing=OnRep_VisibleEquipment)
	FOutpostVisibleEquipmentNet VisibleEquipment;

	/** Replicated ONLY to owning client (COND_OwnerOnly): full serialized bag/equipment/mod/soul snapshot. */
	UPROPERTY(ReplicatedUsing=OnRep_OwnerSnapshotJson)
	FString OwnerSnapshotJson;

	UPROPERTY(Replicated)
	uint8 ActiveWeaponSet = 0;

	UPROPERTY(Replicated)
	bool bInCombat = false;

	UPROPERTY(Replicated)
	uint32 TransactionSeq = 0;

	FString OwnerPlayerId;
	int64 NextInstanceId = 1;
	int64 NextLootId = 1;
	bool bTransactionLocked = false;
	bool bPersistenceEnabled = true;

	FOnOutpostInventoryChanged InventoryChangedEvent;
	FOnOutpostSoulReadyChanged SoulReadyChangedEvent;
	FDelegateHandle BeforeSaveHandle;
};
