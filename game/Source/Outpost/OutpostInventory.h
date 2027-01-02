#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "OutpostItems.h"
#include "TimerManager.h"
#include "OutpostInventory.generated.h"

class AController;
class APawn;
class UOutpostInventoryComponent;
class UOutpostSaveSubsystem;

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
	CannotUnequipLastSidearm,
	EmptyWeaponSet,
	CannotShredModifiedItem,
	PlayerDead,
	LootOutOfRange,
	PendingServerApproval,
	SaveWriteFailed,
	BlueprintLocked,
	InvalidDroneConfiguration,
	DroneModelMissing,
	InsufficientMaterials,
	NotAtWorkbench,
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

	bool operator==(const FOutpostPersonalLootDrop& Other) const
	{
		return LootId == Other.LootId
			&& OwnerPlayerId == Other.OwnerPlayerId
			&& Item == Other.Item
			&& WorldPosCm.Equals(Other.WorldPosCm, 0.1f)
			&& bClaimed == Other.bClaimed;
	}
	bool operator!=(const FOutpostPersonalLootDrop& Other) const { return !(*this == Other); }
};

/** Equipped slot mapping entry (UPROPERTY-friendly array form for replication and serialization). */
USTRUCT()
struct FOutpostEquippedSlotEntry
{
	GENERATED_BODY()

	UPROPERTY() EOutpostEquipSlot Slot = EOutpostEquipSlot::None;
	UPROPERTY() FOutpostItemInstance Item;

	bool operator==(const FOutpostEquippedSlotEntry& Other) const
	{
		return Slot == Other.Slot && Item == Other.Item;
	}
	bool operator!=(const FOutpostEquippedSlotEntry& Other) const { return !(*this == Other); }
};

// --- Delta-replicated owner-only FastArrays (replaces >64 KB full-JSON replication) ---

USTRUCT()
struct FOutpostRepBagEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY() FOutpostItemInstance Item;
};

USTRUCT()
struct FOutpostRepBagArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostRepBagEntry> Items;
	UPROPERTY(NotReplicated) TObjectPtr<UOutpostInventoryComponent> OwnerComponent = nullptr;

	void PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize);
	void PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FOutpostRepBagEntry, FOutpostRepBagArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FOutpostRepBagArray> : public TStructOpsTypeTraitsBase2<FOutpostRepBagArray>
{
	enum { WithNetDeltaSerializer = true };
};

USTRUCT()
struct FOutpostRepEquipEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY() FOutpostEquippedSlotEntry Entry;
};

USTRUCT()
struct FOutpostRepEquipArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostRepEquipEntry> Items;
	UPROPERTY(NotReplicated) TObjectPtr<UOutpostInventoryComponent> OwnerComponent = nullptr;

	void PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize);
	void PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FOutpostRepEquipEntry, FOutpostRepEquipArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FOutpostRepEquipArray> : public TStructOpsTypeTraitsBase2<FOutpostRepEquipArray>
{
	enum { WithNetDeltaSerializer = true };
};

USTRUCT()
struct FOutpostRepLootEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY() FOutpostPersonalLootDrop Drop;
};

USTRUCT()
struct FOutpostRepLootArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY() TArray<FOutpostRepLootEntry> Items;
	UPROPERTY(NotReplicated) TObjectPtr<UOutpostInventoryComponent> OwnerComponent = nullptr;

	void PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize);
	void PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FOutpostRepLootEntry, FOutpostRepLootArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FOutpostRepLootArray> : public TStructOpsTypeTraitsBase2<FOutpostRepLootArray>
{
	enum { WithNetDeltaSerializer = true };
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostInventoryChanged, uint32 /*TransactionSeq*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostSoulReadyChanged, int64 /*ItemInstanceId*/, bool /*bReady*/);
/**
 * Fired when a client inventory request receives its authoritative server result (or completes locally on authority).
 * UI windows (jam/menue, I4b) should bind here to display server rejections (e.g. BlockedInCombat, NoSpace,
 * CannotUnequipLastSidearm, LootOutOfRange) and correlate each response with GetLastClientRequestId().
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnOutpostInventoryOpCompleted, uint32 /*ClientRequestId*/, EOutpostInventoryOpResult /*Result*/, uint32 /*ServerTransactionSeq*/);

/**
 * Server-authoritative grid bag, 5 auto-sorting boxes, 13-slot character equipment (5 armor + 4 extras + 2 weapon sets + shared pistol),
 * weapon/armor modification, manual "Raise soul" with persisted 3-choice server rolls, personal 6-tier loot and shredder.
 *
 * Lives on AOutpostPlayerState so inventory, soul and combat state survive character death and respawn.
 * Replicates compact numeric visual IDs to peers and owner-only FFastArraySerializer deltas to the owning client.
 *
 * UI windows (jam/menue, I4b) bind to OnInventoryChanged(), OnSoulReadyChanged() and OnInventoryOpCompleted(),
 * then call Request* methods. On remote clients, Request* queues the op with a ClientRequestId (returned via
 * GetLastClientRequestId()), returns PendingServerApproval, automatically forwards queued ops with the server's
 * latest TransactionSeq, and reports every server accept/reject via OnInventoryOpCompleted().
 */
UCLASS(ClassGroup=(Outpost), meta=(BlueprintSpawnableComponent))
class UOutpostInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float MaxLootPickupDistanceCm = 450.f;
	static constexpr float SaveDebounceSeconds = 1.0f;
	static constexpr float MaxSaveDeferSeconds = 10.0f;
	static constexpr int32 MaxOpenPersonalLootDrops = 60;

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
	uint32 GetLastClientRequestId() const { return LastClientRequestId; }
	const FString& GetOwnerPlayerId() const { return OwnerPlayerId; }
	EOutpostWeightClass GetWeightClass(int32* OutPoints = nullptr) const;
	FOutpostComputedStats ComputeTotalLoadoutStats() const;

	/** Ready-to-use gameplay queries for OutpostCharacter (handed off to Technik). */
	FName GetActiveWeaponDefId(bool bSidearm = false) const;
	int32 GetActiveMagazineCapacity(int32 FallbackMag = 30, bool bSidearm = false) const;
	FOutpostComputedStats GetActiveWeaponStats(bool bSidearm = false) const;
	/** Reads/stores persisted weapon ammo per item InstanceId so ammo survives save/load and weapon swaps. */
	bool GetItemAmmo(int64 InstanceId, int32& OutMagazine, int32& OutReserve) const;
	bool SetItemAmmo(int64 InstanceId, int32 Magazine, int32 Reserve, bool bScheduleSave = true);

	/** Storage status for UI notice when solo play continues in-memory on a read-only folder (or network server write fails). */
	bool WasLastSaveFailed() const { return bLastSaveFailed; }
	const FText& GetLastSaveWarning() const { return LastSaveWarning; }
	bool DidCorruptProfileFallback() const { return bCorruptProfileFallback; }
	const TArray<FString>& GetQuarantinedSnapshotItems() const { return QuarantinedSnapshotItems; }

	/** Returns all bag/box item IDs that fit into TargetEquipSlot (for UI click-to-filter on character slots). */
	TArray<int64> FilterBagItemsForEquipSlot(EOutpostEquipSlot TargetEquipSlot) const;

	/** Searches bag and boxes by substring in item name/defId/effect and returns matching instance IDs. */
	TArray<int64> SearchBagItems(const FString& Query) const;

	/** True when any equipped or bagged weapon has reached its next soul threshold or has pending bonus choices. */
	bool HasAnyItemReadyToRaiseSoul() const;

	/** Delegates for menu windows (jam/menue, I4b) and combat HUD indicator. */
	FOnOutpostInventoryChanged& OnInventoryChanged() { return InventoryChangedEvent; }
	FOnOutpostSoulReadyChanged& OnSoulReadyChanged() { return SoulReadyChangedEvent; }
	FOnOutpostInventoryOpCompleted& OnInventoryOpCompleted() { return InventoryOpCompletedEvent; }

	// --- Server-side state & persistence controls ---

	/** Initializes starter loadout + 5 boxes from items.json if empty (or loads persisted per-player/offline profile). */
	void InitializeLoadout(const FString& InOwnerPlayerId, bool bLoadFromSaveSubsystem = true);

	/** Persists full inventory, equipment, boxes, attachments, open loot and pending soul offers immediately. */
	bool SaveToProfile();

	/** Flushes any debounced pending disk write immediately (called on soul raise, logout, quit, and EndPlay). */
	bool FlushPendingSave();

	/** Restores full inventory state from UOutpostSaveSubsystem (quarantining corrupt files instead of overwriting). */
	bool LoadFromProfile();

	/** Serializes / deserializes the full inventory state to JSON (strict atomic validation before committing). */
	FString ExportSnapshotJson() const;
	bool ImportSnapshotJson(const FString& JsonText);

	/** Server updates combat lock (blocks equipment swap, mod changes and shredder; weapon set switch stays allowed). */
	void SetInCombat(bool bNewInCombat);

	/** Grants soul to a weapon/item on the server; never auto-levels, only notifies UI when threshold is reached. */
	EOutpostInventoryOpResult AddSoul(int64 ItemInstanceId, int32 DeltaSoul);

	/** Server creates a personal loot drop owned strictly by OwnerPlayerId with 6 rarity tiers from items.json. */
	int64 SpawnPersonalLoot(const FString& TargetOwnerPlayerId, int32 EnemyLevel, float RarityBonus, const FVector& WorldPosCm, int32 RandomSeed = 0);

	/** Integrity invariants: verifies zero duplicate InstanceIds and zero grid overlaps across all containers. */
	bool VerifyNoDuplicates(FString* OutError = nullptr) const;
	bool VerifyNoOverlaps(FString* OutError = nullptr) const;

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

	// --- Companion drone blueprints, server-authoritative crafting & Gleaner personal-loot pickup ---

	const TArray<FName>& GetUnlockedDroneBlueprints() const { return UnlockedDroneBlueprints; }
	bool HasUnlockedDroneBlueprint(FName PlanId) const { return UnlockedDroneBlueprints.Contains(PlanId); }
	bool ServerUnlockDroneBlueprint(FName PlanId);
	int32 CountBagSupplyByDefId(FName DefId) const;
	EOutpostInventoryOpResult RequestCraftDrone(FName PlanId, const FString& BuildCode, bool bAutoEquipIfSlotEmpty, uint32 ExpectedSeq, int64* OutCraftedInstanceId = nullptr);
	EOutpostInventoryOpResult ServerClaimPersonalLootByDrone(int64 LootId, const FString& RequestingPlayerId, float MaxDroneRangeCm);

	/** Server-only helper for tests and quests to directly grant a specific item into bag/auto-collecting box. */
	int64 ServerGrantItem(FName DefId, int32 Level = 0, int32 Soul = -1, int32 StackCount = 1, bool bMarkNewLoot = true);

	/**
	 * Guaranteed quest-item handover on the server: never blocked by combat lock or full bag.
	 * Optionally equips immediately into the active weapon set (moving any replaced weapon to bag/overflow),
	 * and overflows past bag limits if needed so a quest item or displaced weapon is NEVER lost.
	 */
	int64 ServerGrantQuestItem(
		FName DefId,
		int32 Level = 0,
		int32 Soul = -1,
		bool bAutoEquip = true,
		FName OptionalSightDefId = NAME_None);

	// --- Replication inspection & test helpers ---
	const FOutpostRepBagArray& GetReplicatedBagForTests() const { return ReplicatedBag; }
	const FOutpostRepEquipArray& GetReplicatedEquipForTests() const { return ReplicatedEquip; }
	const FOutpostRepLootArray& GetReplicatedLootForTests() const { return ReplicatedLoot; }
	int32 GetLastFastArrayDirtyCountForTests() const { return LastFastArrayDirtyCount; }
	void SetUsePerPlayerServerStorageForTests(bool bEnable) { bForcePerPlayerServerStorageForTests = bEnable; }
	void SetSimulateRemoteClientForTests(bool bSimulateRemote, UOutpostInventoryComponent* InServerTarget = nullptr);
	void SyncClientMirrorFromServerForTests(const UOutpostInventoryComponent& ServerSource);
	void FlushFastArrayReplicationSync();
	void OnFastArrayReplicated();
	bool IsFastArraySyncPendingForTests() const { return bFastArraySyncScheduled; }
	bool IsDiskSavePendingForTests() const { return bPendingDiskSave; }
	bool IsPersistenceEnabledForTests() const { return bPersistenceEnabled; }

private:
	enum class EClientOpKind : uint8
	{
		MoveItem,
		AutoSort,
		ToggleBoxAutoCollect,
		EquipItem,
		UnequipItem,
		SwitchWeaponSet,
		AttachWeaponPart,
		DetachWeaponPart,
		InstallArmorMod,
		RaiseSoul,
		ChooseSoulBonus,
		ShredItem,
		ClaimPersonalLoot,
		CraftDrone,
	};

	struct FPendingClientOp
	{
		uint32 ClientRequestId = 0;
		EClientOpKind Kind = EClientOpKind::MoveItem;
		int64 IdA = 0;
		int64 IdB = 0;
		int64 ExpectedItemId = 0;
		int64 ExpectedPartId = 0;
		FName ContainerId = NAME_None;
		int32 IntA = 0;
		int32 IntB = 0;
		bool bFlag = false;
		EOutpostEquipSlot EquipSlot = EOutpostEquipSlot::None;
		EOutpostWeaponAttachSlot AttachSlot = EOutpostWeaponAttachSlot::None;
		FString PlayerId;
		FName PlanId = NAME_None;
		FString BuildCode;
	};

	// --- Reliable Server RPCs (carry ClientRequestId + expected item/part IDs so queued ops never hit the wrong item) ---
	UFUNCTION(Server, Reliable) void ServerMoveItem(uint32 ClientRequestId, int64 InstanceId, FName TargetContainerId, int32 GridX, int32 GridY, bool bRotated, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerAutoSort(uint32 ClientRequestId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerToggleBoxAutoCollect(uint32 ClientRequestId, int64 BoxInstanceId, bool bAutoCollect, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerEquipItem(uint32 ClientRequestId, int64 InstanceId, EOutpostEquipSlot TargetSlot, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerUnequipItem(uint32 ClientRequestId, EOutpostEquipSlot SourceSlot, int64 ExpectedItemInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerSwitchWeaponSet(uint32 ClientRequestId, int32 NewSetIndex);
	UFUNCTION(Server, Reliable) void ServerAttachWeaponPart(uint32 ClientRequestId, int64 WeaponInstanceId, int64 PartInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerDetachWeaponPart(uint32 ClientRequestId, int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, int64 ExpectedPartInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerInstallArmorMod(uint32 ClientRequestId, int64 ArmorInstanceId, int64 ModInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerRaiseSoul(uint32 ClientRequestId, int64 ItemInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerChooseSoulBonus(uint32 ClientRequestId, int64 ItemInstanceId, int32 ChoiceIndex, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerShredItem(uint32 ClientRequestId, int64 ItemInstanceId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerClaimPersonalLoot(uint32 ClientRequestId, int64 LootId, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerCraftDrone(uint32 ClientRequestId, FName PlanId, const FString& BuildCode, bool bAutoEquipIfSlotEmpty, uint32 ExpectedSeq);
	UFUNCTION(Server, Reliable) void ServerMarkItemSeen(int64 InstanceId);

	/** Authoritative acknowledgment returned to the owning client for every request. */
	UFUNCTION(Client, Reliable) void ClientInventoryOpResult(uint32 ClientRequestId, EOutpostInventoryOpResult Result, uint32 NewServerSeq);
	/** Surfaces server-side storage warnings to networked clients too. */
	UFUNCTION(Client, Reliable) void ClientStorageWarning(bool bSaveFailed, const FText& WarningText);

	UFUNCTION() void OnRep_VisibleEquipment();
	UFUNCTION() void OnRep_ReplicatedBag();
	UFUNCTION() void OnRep_ReplicatedEquip();
	UFUNCTION() void OnRep_ReplicatedLoot();
	UFUNCTION() void OnRep_TransactionSeq();
	UFUNCTION() void OnRep_OwnerPlayerId();

	bool HasServerAuthority() const;
	bool UsePerPlayerServerStorage() const;
	bool HasUniqueServerIdentity() const;
	const UOutpostItemDatabase* GetDatabase() const;
	EOutpostInventoryOpResult ValidateTransactionPreconditions(uint32 ExpectedSeq, bool bCheckCombatLock) const;
	EOutpostInventoryOpResult ExecuteUnequipItemInternal(EOutpostEquipSlot SourceSlot, int64 ExpectedItemInstanceId, uint32 ExpectedSeq);
	EOutpostInventoryOpResult ExecuteDetachWeaponPartInternal(int64 WeaponInstanceId, EOutpostWeaponAttachSlot AttachSlot, int64 ExpectedPartInstanceId, uint32 ExpectedSeq);
	bool EnsureContainerStillAcceptsOrRelocateToBag(int64 ItemInstanceId, const UOutpostItemDatabase& Db);
	bool CommitMutation(bool bFlushSaveImmediately = false);
	void MarkDirtyForSave();
	void RebuildVisibleEquipment();
	void SyncFastArraysFromState();
	void RebuildLocalCacheFromFastArrays();
	void BindBeforeSaveHook();
	void UnbindBeforeSaveHook();
	void HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem);
	bool PlaceItemIntoBagOrAutoBox(
		FOutpostItemInstance& Item,
		const UOutpostItemDatabase& Db,
		FName PreferredContainer = NAME_None,
		int64* OutPlacedOrMergedId = nullptr);
	/** Places Item into BagContainerName at a non-overlapping overflow row when bag/boxes are completely full. */
	void ForcePlaceOverflowInBag(FOutpostItemInstance& Item, const UOutpostItemDatabase& Db);
	FOutpostItemInstance* FindItemMutable(int64 InstanceId, int32* OutBagIdx = nullptr, int32* OutEquipIdx = nullptr);
	int32 GetContainerColumns(FName ContainerId, const UOutpostItemDatabase& Db) const;
	bool ContainerAcceptsItem(FName ContainerId, const FOutpostItemDef& Def, const FOutpostItemInstance& Inst, const UOutpostItemDatabase& Db) const;
	bool ContainerAcceptsItemInArray(const TArray<FOutpostItemInstance>& Items, FName ContainerId, const FOutpostItemDef& Def, const FOutpostItemInstance& Inst, const UOutpostItemDatabase& Db) const;
	int64 AllocateInstanceId();
	void RollThreeSoulChoices(const FOutpostItemDef& Def, const FOutpostItemInstance& Item, const UOutpostItemDatabase& Db, int32 RollSeed, TArray<FOutpostItemStatRoll>& OutChoices) const;
	void TryTriggerWeaponSoulCallout(int32 SoulRiseLevel);
	bool ValidateOwnerCanClaimLootAt(const FVector& LootWorldPosCm, EOutpostInventoryOpResult& OutFailReason) const;
	EOutpostInventoryOpResult EnqueueOrDispatchClientOp(const FPendingClientOp& Op);
	void DispatchClientOp(const FPendingClientOp& Op);
	void CompleteServerRpc(uint32 ClientRequestId, EOutpostInventoryOpResult Result);

	UPROPERTY()
	TArray<FOutpostItemInstance> BagItems;

	UPROPERTY()
	TArray<FOutpostEquippedSlotEntry> EquippedItems;

	UPROPERTY()
	TArray<FOutpostPersonalLootDrop> PersonalLootDrops;

	/** Replicated to ALL peers: numeric visual IDs of equipped armor, extras and active weapons only. */
	UPROPERTY(ReplicatedUsing=OnRep_VisibleEquipment)
	FOutpostVisibleEquipmentNet VisibleEquipment;

	/** Delta-replicated ONLY to owning client (COND_OwnerOnly) via FFastArraySerializer. */
	UPROPERTY(ReplicatedUsing=OnRep_ReplicatedBag)
	FOutpostRepBagArray ReplicatedBag;

	UPROPERTY(ReplicatedUsing=OnRep_ReplicatedEquip)
	FOutpostRepEquipArray ReplicatedEquip;

	UPROPERTY(ReplicatedUsing=OnRep_ReplicatedLoot)
	FOutpostRepLootArray ReplicatedLoot;

	UPROPERTY(Replicated)
	uint8 ActiveWeaponSet = 0;

	UPROPERTY(Replicated)
	bool bInCombat = false;

	UPROPERTY(ReplicatedUsing=OnRep_TransactionSeq)
	uint32 TransactionSeq = 0;

	/** Replicated strictly to the owning client (COND_OwnerOnly) so clients resolve their own quest/ending/dialog identity. */
	UPROPERTY(ReplicatedUsing=OnRep_OwnerPlayerId)
	FString OwnerPlayerId;

	/** Replicated strictly to the owning client (COND_OwnerOnly): unlocked drone blueprints (D01..D30). */
	UPROPERTY(Replicated)
	TArray<FName> UnlockedDroneBlueprints;
	int64 NextInstanceId = 1;
	int64 NextLootId = 1;
	bool bTransactionLocked = false;
	/** Persistence starts OFF until InitializeLoadout binds either NM_Standalone or a unique authenticated server player hash. */
	bool bPersistenceEnabled = false;
	bool bPendingDiskSave = false;
	double FirstPendingSaveTimeSeconds = -1.0;
	bool bLastSaveFailed = false;
	bool bCorruptProfileFallback = false;
	bool bFastArraySyncScheduled = false;
	uint32 LastBroadcastTransactionSeq = TNumericLimits<uint32>::Max();
	FString LastBroadcastOwnerPlayerId;
	bool bForcePerPlayerServerStorageForTests = false;
	bool bSimulateRemoteClientForTests = false;
	bool bTriggeredSoulCallout1 = false;
	bool bTriggeredSoulCallout2 = false;
	TWeakObjectPtr<UOutpostInventoryComponent> TestServerTarget;
	int32 LastFastArrayDirtyCount = 0;
	FText LastSaveWarning;
	TArray<FString> QuarantinedSnapshotItems;

	uint32 NextClientRequestId = 0;
	uint32 LastClientRequestId = 0;
	bool bClientOpInFlight = false;
	TArray<FPendingClientOp> PendingClientOps;

	FTimerHandle SaveDebounceTimer;
	FOnOutpostInventoryChanged InventoryChangedEvent;
	FOnOutpostSoulReadyChanged SoulReadyChangedEvent;
	FOnOutpostInventoryOpCompleted InventoryOpCompletedEvent;
	FDelegateHandle BeforeSaveHandle;
};

/**
 * PlayerState holding the authoritative UOutpostInventoryComponent so bag, equipment, weapon soul,
 * open personal loot and combat lock survive character death and respawn.
 */
UCLASS(NotBlueprintable)
class AOutpostPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	static constexpr float DefaultCombatLockSeconds = 6.0f;

	AOutpostPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UOutpostInventoryComponent* GetInventory() const { return Inventory; }
	int32 GetPartyId() const { return PartyId; }
	void SetPartyId(int32 InPartyId);

	/** Lookup helpers usable from GameMode, Enemy, HUD, Menu, and Character. */
	static AOutpostPlayerState* FromPawn(const APawn* Pawn);
	static AOutpostPlayerState* FromController(const AController* Controller);
	static UOutpostInventoryComponent* FindInventory(const AActor* Actor);

	/** Marks player in combat (blocks gear swaps/shredder) and resets the 6-second combat cooldown timer. */
	void NotifyCombatActivity(float DurationSeconds = DefaultCombatLockSeconds);

	/** Grants kill soul to active main weapon and spawns a personal loot drop owned strictly by this player. */
	void NotifyEnemyKilled(int32 EnemyLevel, float RarityBonus, const FVector& EnemyPosCm, int32 SoulGrant = 25);

	/** Grants full kill soul to the specific weapon that dealt the most damage to the killed enemy, plus personal loot. */
	void NotifyEnemyKilledWithWeapon(int64 BestWeaponInstanceId, int32 EnemyLevel, float RarityBonus, const FVector& EnemyPosCm, int32 SoulGrant = 25);

	/** Ready-to-use character gameplay queries (hand-off for OutpostCharacter.cpp). */
	FName GetActiveWeaponDefId(bool bSidearm = false) const;
	int32 GetActiveMagazineCapacity(int32 FallbackMag = 30, bool bSidearm = false) const;
	EOutpostWeightClass GetCharacterWeightClass() const;
	FOutpostComputedStats GetActiveWeaponStats(bool bSidearm = false) const;

private:
	void ClearCombatLock();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOutpostInventoryComponent> Inventory;

	UPROPERTY(Replicated)
	int32 PartyId = 0;

	FTimerHandle CombatCooldownTimer;
};
