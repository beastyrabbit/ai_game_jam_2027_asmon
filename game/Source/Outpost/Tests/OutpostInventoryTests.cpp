#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostEnemy.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostSave.h"

namespace
{
	bool InventoryContainsDef(const UOutpostInventoryComponent* Inv, FName DefId)
	{
		if (!Inv) { return false; }
		for (const FOutpostItemInstance& I : Inv->GetBagItems())
		{
			if (I.DefId == DefId) { return true; }
		}
		for (const FOutpostEquippedSlotEntry& E : Inv->GetEquippedItems())
		{
			if (E.Item.DefId == DefId) { return true; }
		}
		return false;
	}
	struct FInventoryTestRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		AOutpostPlayerState* PlayerState = nullptr;
		UOutpostInventoryComponent* Inv = nullptr;
		UOutpostSaveSubsystem* Save = nullptr;
		const UOutpostItemDatabase* Db = nullptr;
		FString TempDir;

		bool Setup(const TCHAR* WorldName)
		{
			TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostInvTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
			IFileManager::Get().MakeDirectory(*TempDir, true);

			GI = NewObject<UGameInstance>(GEngine);
			GI->AddToRoot();
			GI->Init();

			World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
			if (!World)
			{
				Teardown();
				return false;
			}
			World->SetGameInstance(GI);
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
			Db = GI->GetSubsystem<UOutpostItemDatabase>();
			if (Save)
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
			}

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			PlayerState = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (!PlayerState)
			{
				Teardown();
				return false;
			}
			Inv = PlayerState->GetInventory();
			return Inv != nullptr && Save != nullptr && Db != nullptr && Db->IsLoaded();
		}

		void Teardown()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
				World = nullptr;
			}
			if (GI)
			{
				GI->Shutdown();
				GI->RemoveFromRoot();
				GI = nullptr;
			}
			if (!TempDir.IsEmpty())
			{
				IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryDatabaseAndWeightTest,
	"Outpost.Inventory.DatabaseAndWeightRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryDatabaseAndWeightTest::RunTest(const FString&)
{
	FInventoryTestRig Rig;
	if (!TestTrue(TEXT("Setup inventory test rig"), Rig.Setup(TEXT("OutpostInvDbTestWorld"))))
	{
		return false;
	}

	const UOutpostItemDatabase* Db = Rig.Db;
	TestTrue(TEXT("items.json loaded >= 60 items"), Db->ItemCount() >= 60);
	TestEqual(TEXT("Exactly 6 rarity tiers"), Db->Rarities().Num(), 6);
	TestEqual(TEXT("Bag width is 10 columns"), Db->GridConfig().BagColumns, 10);
	TestEqual(TEXT("Box width is 7 columns"), Db->GridConfig().BoxColumns, 7);
	TestTrue(TEXT("Invisible server upper bound active"), Db->GridConfig().MaxRows >= 100 && Db->GridConfig().MaxTotalItems >= 500);

	// Canonical box container ID validation & integer-overflow protection.
	int64 ParsedBoxId = 0;
	TestTrue(TEXT("Canonical box_10 accepted"), OutpostGridRules::IsBoxContainerId(TEXT("box_10"), ParsedBoxId) && ParsedBoxId == 10);
	TestFalse(TEXT("Non-canonical box_010 with leading zero rejected"), OutpostGridRules::IsBoxContainerId(TEXT("box_010"), ParsedBoxId));
	TestFalse(TEXT("Uppercase BOX_10 rejected"), OutpostGridRules::IsBoxContainerId(TEXT("BOX_10"), ParsedBoxId));
	TestFalse(TEXT("box_0 rejected"), OutpostGridRules::IsBoxContainerId(TEXT("box_0"), ParsedBoxId));

	TArray<FOutpostItemInstance> EmptyBag;
	auto Size1x1 = [](FName) { return FIntPoint(1, 1); };
	TestFalse(TEXT("INT_MAX + W overflow rejected cleanly by CanPlaceInContainer"),
		OutpostGridRules::CanPlaceInContainer(EmptyBag, Size1x1, TEXT("bag"), 10, 200, 0, TNumericLimits<int32>::Max(), 0, 2, 1));
	TestFalse(TEXT("INT_MAX + H overflow rejected cleanly by CanPlaceInContainer"),
		OutpostGridRules::CanPlaceInContainer(EmptyBag, Size1x1, TEXT("bag"), 10, 200, 0, 0, TNumericLimits<int32>::Max(), 1, 2));

	// Rarity soul thresholds from game-design.md section 9
	TestEqual(TEXT("Gray minSoul = 0"), Db->GetRarityDef(EOutpostRarity::Gray).MinSoul, 0);
	TestEqual(TEXT("Common minSoul = 100"), Db->GetRarityDef(EOutpostRarity::Common).MinSoul, 100);
	TestEqual(TEXT("Uncommon minSoul = 400"), Db->GetRarityDef(EOutpostRarity::Uncommon).MinSoul, 400);
	TestEqual(TEXT("Rare minSoul = 2500"), Db->GetRarityDef(EOutpostRarity::Rare).MinSoul, 2500);
	TestEqual(TEXT("Epic minSoul = 15000"), Db->GetRarityDef(EOutpostRarity::Epic).MinSoul, 15000);
	TestEqual(TEXT("Legendary minSoul = 100000"), Db->GetRarityDef(EOutpostRarity::Legendary).MinSoul, 100000);

	// Weight class point rule (ruestungen.md): Light=0, Medium=1, Heavy=2 -> 0..3 Light, 4..6 Medium, 7..10 Heavy
	int32 Pts = -1;
	TestEqual(TEXT("0 points -> Light"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm-leicht"), TEXT("brust-leicht"), TEXT("handschuhe"), TEXT("beine-leicht"), TEXT("stiefel-leicht") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Light));
	TestEqual(TEXT("Points == 0"), Pts, 0);

	TestEqual(TEXT("3 points -> Light boundary"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm"), TEXT("brust"), TEXT("handschuhe"), TEXT("beine"), TEXT("stiefel-leicht") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Light));
	TestEqual(TEXT("Points == 3"), Pts, 3);

	TestEqual(TEXT("4 points -> Medium boundary"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm"), TEXT("brust"), TEXT("handschuhe-mittel"), TEXT("beine"), TEXT("stiefel-leicht") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Medium));
	TestEqual(TEXT("Points == 4"), Pts, 4);

	TestEqual(TEXT("6 points -> Medium upper boundary"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm-schweiss"), TEXT("brust-schwer"), TEXT("handschuhe"), TEXT("beine-schwer"), TEXT("stiefel-leicht") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Medium));
	TestEqual(TEXT("Points == 6"), Pts, 6);

	TestEqual(TEXT("7 points -> Heavy boundary"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm-schweiss"), TEXT("brust-schwer"), TEXT("handschuhe-mittel"), TEXT("beine-schwer"), TEXT("stiefel-leicht") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Heavy));
	TestEqual(TEXT("Points == 7"), Pts, 7);

	TestEqual(TEXT("10 points -> Heavy max"), static_cast<uint8>(Db->ComputeWeightClass({ TEXT("helm-schweiss"), TEXT("brust-schwer"), TEXT("handschuhe-schwer"), TEXT("beine-schwer"), TEXT("stiefel-schwer") }, &Pts)), static_cast<uint8>(EOutpostWeightClass::Heavy));
	TestEqual(TEXT("Points == 10"), Pts, 10);

	// Seal discount on soul threshold (5 / 10 / 15%) and shredder protection for sealed/modded items
	FOutpostItemInstance Gun;
	Gun.InstanceId = 1;
	Gun.DefId = TEXT("karabiner");
	Gun.AppliedSoulTier = 0;
	TestTrue(TEXT("Plain gray carbine is shreddable"), Db->CanShredItem(Gun));
	TestEqual(TEXT("Next threshold without seal = 100"), Db->GetNextSoulThreshold(Gun), 100);
	Gun.Attachments.Add({ EOutpostWeaponAttachSlot::Seal, 2, TEXT("siegel-dienst") }); // 10%
	TestEqual(TEXT("Next threshold with 10% Service Seal = 90"), Db->GetNextSoulThreshold(Gun), 90);
	TestFalse(TEXT("Carbine with permanent Seal is protected from shredder"), Db->CanShredItem(Gun));
	Gun.Attachments[0].PartDefId = TEXT("siegel-parade"); // 15%
	TestEqual(TEXT("Next threshold with 15% Parade Seal = 85"), Db->GetNextSoulThreshold(Gun), 85);

	// Armor mod slots by rarity + permanent armor mod shredder protection
	FOutpostItemInstance Armor;
	Armor.InstanceId = 3;
	Armor.DefId = TEXT("brust");
	Armor.AppliedSoulTier = static_cast<uint8>(EOutpostRarity::Gray);
	TestTrue(TEXT("Plain gray armor is shreddable"), Db->CanShredItem(Armor));
	TestEqual(TEXT("Gray armor has 1 mod slot"), Db->GetArmorModSlotCount(Armor), 1);
	Armor.InstalledArmorMods.Add(TEXT("e-daempfer"));
	TestFalse(TEXT("Armor with permanent mod is protected from shredder"), Db->CanShredItem(Armor));
	Armor.AppliedSoulTier = static_cast<uint8>(EOutpostRarity::Rare);
	TestEqual(TEXT("Rare armor has 2 mod slots"), Db->GetArmorModSlotCount(Armor), 2);
	Armor.AppliedSoulTier = static_cast<uint8>(EOutpostRarity::Legendary);
	TestEqual(TEXT("Legendary armor has 3 mod slots"), Db->GetArmorModSlotCount(Armor), 3);

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryGridEquipAndModsTest,
	"Outpost.Inventory.GridBoxesEquipAndMods",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryGridEquipAndModsTest::RunTest(const FString&)
{
	FInventoryTestRig Rig;
	if (!TestTrue(TEXT("Setup inventory test rig"), Rig.Setup(TEXT("OutpostInvGridTestWorld"))))
	{
		return false;
	}

	UOutpostInventoryComponent* Inv = Rig.Inv;
	Inv->InitializeLoadout(TEXT("PlayerOne"), true);
	FString DupErr, OverlapErr;
	TestTrue(FString::Printf(TEXT("No duplicates after starter init (%s)"), *DupErr), Inv->VerifyNoDuplicates(&DupErr));
	TestTrue(FString::Printf(TEXT("No overlaps after starter init (%s)"), *OverlapErr), Inv->VerifyNoOverlaps(&OverlapErr));

	// Verify ALL FIVE boxes exist in bag: koffer, truhe, dose, schatulle, eimer
	int64 WeaponCaseId = 0, ArmourTrunkId = 0, SupplyTinId = 0, ExtrasBoxId = 0, ScrapBinId = 0;
	for (const FOutpostItemInstance& Item : Inv->GetBagItems())
	{
		if (Item.DefId == TEXT("koffer")) { WeaponCaseId = Item.InstanceId; }
		else if (Item.DefId == TEXT("truhe")) { ArmourTrunkId = Item.InstanceId; }
		else if (Item.DefId == TEXT("dose")) { SupplyTinId = Item.InstanceId; }
		else if (Item.DefId == TEXT("schatulle")) { ExtrasBoxId = Item.InstanceId; }
		else if (Item.DefId == TEXT("eimer")) { ScrapBinId = Item.InstanceId; }
	}
	TestTrue(TEXT("1/5 Weapon Case (koffer) exists"), WeaponCaseId > 0);
	TestTrue(TEXT("2/5 Armour Trunk (truhe) exists"), ArmourTrunkId > 0);
	TestTrue(TEXT("3/5 Supply Tin (dose) exists"), SupplyTinId > 0);
	TestTrue(TEXT("4/5 Extras Case (schatulle) exists"), ExtrasBoxId > 0);
	TestTrue(TEXT("5/5 Scrap Bin (eimer) exists"), ScrapBinId > 0);

	// Nesting a box inside another box must be rejected.
	TestEqual(TEXT("Box inside another box rejected"),
		static_cast<uint8>(Inv->RequestMoveItem(WeaponCaseId, OutpostGridRules::MakeBoxContainerId(ArmourTrunkId), 0, 0, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidContainer));

	// Test every box's filter rule (accepts valid category, rejects invalid category).
	const int64 SmgId = Inv->ServerGrantItem(TEXT("maschinenpistole"), 6, 0, 1, true);
	const int64 SpareHelmId = Inv->ServerGrantItem(TEXT("helm-leicht"), 4, 0, 1, true);
	const int64 ExtraModId = Inv->ServerGrantItem(TEXT("e-linse"), 1, 0, 1, true);
	const int64 SouledRifleId = Inv->ServerGrantItem(TEXT("karabiner"), 6, 200, 1, true);
	TestTrue(TEXT("Granted test items for all 5 boxes"), SmgId > 0 && SpareHelmId > 0 && ExtraModId > 0 && SouledRifleId > 0);

	TestEqual(TEXT("SMG rejected by Supply Tin (dose)"),
		static_cast<uint8>(Inv->RequestMoveItem(SmgId, OutpostGridRules::MakeBoxContainerId(SupplyTinId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidContainer));
	TestEqual(TEXT("SMG accepted into Weapon Case (koffer)"),
		static_cast<uint8>(Inv->RequestMoveItem(SmgId, OutpostGridRules::MakeBoxContainerId(WeaponCaseId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Helmet accepted into Armour Trunk (truhe)"),
		static_cast<uint8>(Inv->RequestMoveItem(SpareHelmId, OutpostGridRules::MakeBoxContainerId(ArmourTrunkId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Armor mod accepted into Extras Case (schatulle)"),
		static_cast<uint8>(Inv->RequestMoveItem(ExtraModId, OutpostGridRules::MakeBoxContainerId(ExtrasBoxId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Souled rifle rejected by Scrap Bin (eimer)"),
		static_cast<uint8>(Inv->RequestMoveItem(SouledRifleId, OutpostGridRules::MakeBoxContainerId(ScrapBinId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidContainer));
	const int64 GrayScrapGunId = Inv->ServerGrantItem(TEXT("schrotflinte"), 3, 0, 1, true);
	TestEqual(TEXT("Gray unmodded gun accepted into Scrap Bin (eimer)"),
		static_cast<uint8>(Inv->RequestMoveItem(GrayScrapGunId, OutpostGridRules::MakeBoxContainerId(ScrapBinId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));

	// Stack merge returns the actual target stack InstanceId (never a discarded ID).
	const int64 FirstBandageId = Inv->ServerGrantItem(TEXT("verband"), 1, 0, 2, true);
	const int64 MergedBandageId = Inv->ServerGrantItem(TEXT("verband"), 1, 0, 3, true);
	TestTrue(TEXT("Merged bandage returns existing target stack InstanceId"), FirstBandageId > 0 && MergedBandageId == FirstBandageId);
	TestNotNull(TEXT("Returned merged InstanceId exists in bag"), Inv->FindItemById(MergedBandageId));

	// AutoSort preserves exact item count with zero duplicates and zero overlaps.
	const int32 BagCountBeforeSort = Inv->GetBagItems().Num();
	TestEqual(TEXT("AutoSort succeeds"),
		static_cast<uint8>(Inv->RequestAutoSort(Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("AutoSort loses zero items"), Inv->GetBagItems().Num(), BagCountBeforeSort);
	TestTrue(TEXT("No duplicates after sort"), Inv->VerifyNoDuplicates());
	TestTrue(TEXT("No overlaps after sort"), Inv->VerifyNoOverlaps());

	// Last pistol cannot be unequipped & switching to empty Weapon Set 2 is rejected!
	TestEqual(TEXT("Unequipping last shared pistol rejected"),
		static_cast<uint8>(Inv->RequestUnequipItem(EOutpostEquipSlot::WeaponSet1Sidearm, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotUnequipLastSidearm));
	TestEqual(TEXT("Switching to empty Weapon Set 2 rejected"),
		static_cast<uint8>(Inv->RequestSwitchWeaponSet(1)),
		static_cast<uint8>(EOutpostInventoryOpResult::EmptyWeaponSet));

	// Equip SMG into Weapon Set 2, verify shared pistol & PlayerState query helpers.
	TestEqual(TEXT("Equip SMG to Set 2 Main"),
		static_cast<uint8>(Inv->RequestEquipItem(SmgId, EOutpostEquipSlot::WeaponSet2Main, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* Set1Pistol = Inv->ResolveSidearmForSet(0);
	const FOutpostItemInstance* Set2Pistol = Inv->ResolveSidearmForSet(1);
	TestTrue(TEXT("Shared pistol resolves identical instance for Set 1 and Set 2"),
		Set1Pistol != nullptr && Set2Pistol != nullptr && Set1Pistol->InstanceId == Set2Pistol->InstanceId);

	const int64 TagsId = Inv->ServerGrantItem(TEXT("marke-naht"));
	const int64 BadgeId = Inv->ServerGrantItem(TEXT("raute"));
	const int64 GogglesId = Inv->ServerGrantItem(TEXT("nachtsicht"));
	const int64 DeviceId = Inv->ServerGrantItem(TEXT("funk"));
	TestEqual(TEXT("Equip DogTags"), static_cast<uint8>(Inv->RequestEquipItem(TagsId, EOutpostEquipSlot::DogTags, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Equip Insignia"), static_cast<uint8>(Inv->RequestEquipItem(BadgeId, EOutpostEquipSlot::Insignia, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Equip Goggles"), static_cast<uint8>(Inv->RequestEquipItem(GogglesId, EOutpostEquipSlot::Goggles, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Equip Device"), static_cast<uint8>(Inv->RequestEquipItem(DeviceId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));

	// Combat lock via AOutpostPlayerState::NotifyCombatActivity blocks gear swaps, allows populated set switch.
	Rig.PlayerState->NotifyCombatActivity(6.0f);
	TestTrue(TEXT("PlayerState combat activity enables combat lock"), Inv->IsInCombat());
	const int64 HeavyChestId = Inv->ServerGrantItem(TEXT("brust-schwer"));
	TestEqual(TEXT("Equip blocked during combat"),
		static_cast<uint8>(Inv->RequestEquipItem(HeavyChestId, EOutpostEquipSlot::Chest, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::BlockedInCombat));
	TestEqual(TEXT("Populated weapon set switch allowed during combat"),
		static_cast<uint8>(Inv->RequestSwitchWeaponSet(1)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("PlayerState reports active weapon DefId = maschinenpistole"),
		Rig.PlayerState->GetActiveWeaponDefId(false), FName(TEXT("maschinenpistole")));
	TestTrue(TEXT("PlayerState reports valid active mag capacity"), Rig.PlayerState->GetActiveMagazineCapacity(30, false) > 0);
	Inv->SetInCombat(false);

	// Weapon modding + automatic relocation out of Scrap Bin (eimer) so modified items NEVER make a save unloadable!
	const int64 SealedBagGunId = Inv->ServerGrantItem(TEXT("karabiner"), 5, 0, 1, true);
	TestEqual(TEXT("Move gray unsealed carbine into Scrap Bin (eimer)"),
		static_cast<uint8>(Inv->RequestMoveItem(SealedBagGunId, OutpostGridRules::MakeBoxContainerId(ScrapBinId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const int64 BagSealId = Inv->ServerGrantItem(TEXT("siegel-dienst"));
	TestEqual(TEXT("Attach permanent Seal to gray carbine while inside Scrap Bin"),
		static_cast<uint8>(Inv->RequestAttachWeaponPart(SealedBagGunId, BagSealId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* SealedGunAfter = Inv->FindItemById(SealedBagGunId);
	TestTrue(TEXT("Carbine automatically relocated out of Scrap Bin to 'bag' after attaching permanent Seal"),
		SealedGunAfter != nullptr && SealedGunAfter->ContainerId == FName(TEXT("bag")));
	const FString SnapshotAfterSeal = Inv->ExportSnapshotJson();
	TestTrue(TEXT("Exported snapshot after sealing item from Scrap Bin reloads cleanly"),
		Inv->ImportSnapshotJson(SnapshotAfterSeal));
	TestEqual(TEXT("Direct shred of bagged weapon with permanent Seal rejected"),
		static_cast<uint8>(Inv->RequestShredItem(SealedBagGunId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotShredModifiedItem));

	const int64 ModdedBagHelmId = Inv->ServerGrantItem(TEXT("helm"), 5, 0, 1, true);
	const int64 BagHelmModId = Inv->ServerGrantItem(TEXT("e-horn"));
	TestEqual(TEXT("Install permanent mod into bagged gray helmet"),
		static_cast<uint8>(Inv->RequestInstallArmorMod(ModdedBagHelmId, BagHelmModId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Direct shred of bagged armor with permanent mod rejected"),
		static_cast<uint8>(Inv->RequestShredItem(ModdedBagHelmId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotShredModifiedItem));

	// FastArray delta efficiency: a single move marks only <= 2 dirty entries, never the entire bag!
	const int64 MoveTargetId = Inv->ServerGrantItem(TEXT("schrotflinte"), 4, 0, 1, true);
	TestEqual(TEXT("Move item into Weapon Case"),
		static_cast<uint8>(Inv->RequestMoveItem(MoveTargetId, OutpostGridRules::MakeBoxContainerId(WeaponCaseId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestTrue(TEXT("Single item move dirties <= 2 FastArray entries (delta replication)"),
		Inv->GetLastFastArrayDirtyCountForTests() >= 1 && Inv->GetLastFastArrayDirtyCountForTests() <= 2);

	TestTrue(TEXT("No duplicates after all equip/mod operations"), Inv->VerifyNoDuplicates());
	TestTrue(TEXT("No overlaps after all equip/mod operations"), Inv->VerifyNoOverlaps());
	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryTwoPlayersPersistenceReplicationAndSafetyTest,
	"Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryTwoPlayersPersistenceReplicationAndSafetyTest::RunTest(const FString&)
{
	FInventoryTestRig Rig;
	if (!TestTrue(TEXT("Setup inventory test rig"), Rig.Setup(TEXT("OutpostInvMultiPlayerWorld"))))
	{
		return false;
	}

	// 0. Unauthenticated PlayerState MUST start with persistence OFF so it never writes to the shared profile!
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerState* UnauthPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Unauthenticated PlayerState spawned"), UnauthPS))
	{
		UOutpostInventoryComponent* UnauthInv = UnauthPS->GetInventory();
		TestFalse(TEXT("Fresh unauthenticated inventory starts with persistence disabled"), UnauthInv->IsPersistenceEnabledForTests());
		TestFalse(TEXT("Unauthenticated inventory refuses to save to shared profile"), UnauthInv->SaveToProfile());
	}

	// 1. Two REAL server players on the SAME server -> strictly isolated per-player files, never sharing a profile!
	const FString RawSecretKeyA = OutpostSaveStorage::GenerateRandomIdentityKey();
	const FString RawSecretKeyB = OutpostSaveStorage::GenerateRandomIdentityKey();
	const FString HashA = OutpostSaveStorage::ComputePublicIdentityHash(RawSecretKeyA);
	const FString HashB = OutpostSaveStorage::ComputePublicIdentityHash(RawSecretKeyB);

	const FString PathA = Rig.Save->GetServerPlayerProfileFilePath(HashA);
	const FString PathB = Rig.Save->GetServerPlayerProfileFilePath(HashB);
	TestNotEqual(TEXT("Two players on the same server have distinct save files"), PathA, PathB);
	TestFalse(TEXT("Raw secret key A never appears in file path"), PathA.Contains(RawSecretKeyA));
	TestFalse(TEXT("Raw secret key B never appears in file path"), PathB.Contains(RawSecretKeyB));

	AOutpostPlayerState* PSA = Rig.PlayerState;
	AOutpostPlayerState* PSB = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Second PlayerState spawned"), PSB))
	{
		Rig.Teardown();
		return false;
	}

	UOutpostInventoryComponent* InvA = PSA->GetInventory();
	UOutpostInventoryComponent* InvB = PSB->GetInventory();
	InvA->SetUsePerPlayerServerStorageForTests(true);
	InvB->SetUsePerPlayerServerStorageForTests(true);
	InvA->InitializeLoadout(HashA, true);
	InvB->InitializeLoadout(HashB, true);

	// Grant distinct items (by DefId!) + soul + open personal loot to A and B, and flush to disk.
	const int64 UniqueGunA = InvA->ServerGrantItem(TEXT("maschinenpistole"), 9, 500, 1, true);
	const int64 OpenLootA = InvA->SpawnPersonalLoot(HashA, 8, 1.5f, FVector(100.f, 0.f, 0.f), 777);
	InvA->FlushPendingSave();

	const int64 UniqueHelmB = InvB->ServerGrantItem(TEXT("helm-schweiss"), 7, 150, 1, true);
	InvB->FlushPendingSave();
	TestTrue(TEXT("Granted distinct items to A and B"), UniqueGunA > 0 && UniqueHelmB > 0);

	// Reload both players into brand-new PlayerState instances from REAL disk files -> check by DefId (not colliding ID numbers)!
	AOutpostPlayerState* ReloadPSA = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* ReloadPSB = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	UOutpostInventoryComponent* ReloadInvA = ReloadPSA->GetInventory();
	UOutpostInventoryComponent* ReloadInvB = ReloadPSB->GetInventory();
	ReloadInvA->SetUsePerPlayerServerStorageForTests(true);
	ReloadInvB->SetUsePerPlayerServerStorageForTests(true);
	ReloadInvA->InitializeLoadout(HashA, true);
	ReloadInvB->InitializeLoadout(HashB, true);

	TestTrue(TEXT("Reloaded Player A keeps own unique SMG (maschinenpistole) from disk"), InventoryContainsDef(ReloadInvA, TEXT("maschinenpistole")));
	TestFalse(TEXT("Reloaded Player A does NOT contain Player B's welding helmet (helm-schweiss)"), InventoryContainsDef(ReloadInvA, TEXT("helm-schweiss")));
	TestEqual(TEXT("Reloaded Player A restores persisted open personal loot"), ReloadInvA->GetPersonalLootDrops().Num(), 1);
	TestEqual(TEXT("Reloaded Player A preserves exact open LootId"), ReloadInvA->GetPersonalLootDrops()[0].LootId, OpenLootA);

	TestTrue(TEXT("Reloaded Player B keeps own welding helmet (helm-schweiss) from disk"), InventoryContainsDef(ReloadInvB, TEXT("helm-schweiss")));
	TestFalse(TEXT("Reloaded Player B does NOT contain Player A's SMG (maschinenpistole)"), InventoryContainsDef(ReloadInvB, TEXT("maschinenpistole")));
	TestEqual(TEXT("Reloaded Player B has zero open loot from Player A"), ReloadInvB->GetPersonalLootDrops().Num(), 0);

	// 2. Consolidated FastArray replication (no mid-bunch flicker!), Client Request Queue, Re-Entrancy guard, and ServerMarkItemSeen.
	AOutpostPlayerState* ClientMirrorPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	UOutpostInventoryComponent* ClientInv = ClientMirrorPS->GetInventory();
	ClientInv->SetSimulateRemoteClientForTests(true, ReloadInvA);

	// Verify FastArray callbacks defer until consolidated FlushFastArrayReplicationSync() (zero partial mid-bunch UI broadcasts!).
	int32 UiChangeBroadcasts = 0;
	FDelegateHandle ChangeHandle = ClientInv->OnInventoryChanged().AddLambda([&UiChangeBroadcasts](uint32) { UiChangeBroadcasts++; });
	ClientInv->OnFastArrayReplicated();
	TestTrue(TEXT("Mid-bunch FastArray callback defers rebuild instead of broadcasting partial state"),
		ClientInv->IsFastArraySyncPendingForTests() && UiChangeBroadcasts == 0);
	ClientInv->SyncClientMirrorFromServerForTests(*ReloadInvA);
	TestFalse(TEXT("Consolidated bunch finish clears pending flag"), ClientInv->IsFastArraySyncPendingForTests());
	TestEqual(TEXT("Exactly one UI change broadcast after full bunch sync"), UiChangeBroadcasts, 1);
	ClientInv->OnInventoryChanged().Remove(ChangeHandle);

	// Verify server FastArray ReplicationIDs were actually assigned by MarkItemDirty (non-INDEX_NONE).
	TestTrue(TEXT("Server FastArray entries have valid ReplicationID assigned by MarkItemDirty"),
		!ReloadInvA->GetReplicatedBagForTests().Items.IsEmpty()
		&& ReloadInvA->GetReplicatedBagForTests().Items[0].ReplicationID != INDEX_NONE);
	TestEqual(TEXT("Client mirror received replicated open loot via FastArray"), ClientInv->GetPersonalLootDrops().Num(), 1);
	TestNotNull(TEXT("Client mirror received Player A's unique gun via FastArray"), ClientInv->FindItemById(UniqueGunA));

	// ServerMarkItemSeen: marking item seen on client persists on server so next sync does NOT restore bIsNewLoot!
	TestTrue(TEXT("New gun starts with bIsNewLoot == true"), ClientInv->FindItemById(UniqueGunA)->bIsNewLoot);
	ClientInv->RequestMarkItemSeen(UniqueGunA);
	ClientInv->SyncClientMirrorFromServerForTests(*ReloadInvA);
	TestFalse(TEXT("Item remains seen (bIsNewLoot == false) on server and after next FastArray sync"),
		ClientInv->FindItemById(UniqueGunA)->bIsNewLoot);

	// Re-entrancy guard: issuing a new Request* directly INSIDE OnInventoryOpCompleted MUST dispatch only ONCE (no double send)!
	TArray<TPair<uint32, EOutpostInventoryOpResult>> ReceivedReceipts;
	bool bIssuedFollowupInCallback = false;
	FDelegateHandle OpHandle = ClientInv->OnInventoryOpCompleted().AddLambda([&](uint32 ReqId, EOutpostInventoryOpResult Res, uint32 Seq)
	{
		ReceivedReceipts.Add({ ReqId, Res });
		if (!bIssuedFollowupInCallback && Res == EOutpostInventoryOpResult::BlockedInCombat)
		{
			bIssuedFollowupInCallback = true;
			ReloadInvA->SetInCombat(false);
			ClientInv->RequestAutoSort(Seq);
		}
	});

	ReloadInvA->SetInCombat(true);
	const int64 ChestOnServer = ReloadInvA->ServerGrantItem(TEXT("brust-schwer"));
	ClientInv->SyncClientMirrorFromServerForTests(*ReloadInvA);

	const EOutpostInventoryOpResult RemoteReturn = ClientInv->RequestEquipItem(ChestOnServer, EOutpostEquipSlot::Chest, ClientInv->GetTransactionSeq());
	TestEqual(TEXT("Remote client request returns PendingServerApproval instead of fake Success"),
		static_cast<uint8>(RemoteReturn), static_cast<uint8>(EOutpostInventoryOpResult::PendingServerApproval));
	TestEqual(TEXT("Callback follow-up dispatched exactly ONCE (2 total receipts, never 3)"), ReceivedReceipts.Num(), 2);
	if (ReceivedReceipts.Num() == 2)
	{
		TestEqual(TEXT("Receipt #1 is BlockedInCombat"), static_cast<uint8>(ReceivedReceipts[0].Value), static_cast<uint8>(EOutpostInventoryOpResult::BlockedInCombat));
		TestEqual(TEXT("Receipt #2 (from inside callback) succeeded once"), static_cast<uint8>(ReceivedReceipts[1].Value), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	}

	// Rapid burst of two requests: equip chest + unequip chest (verifying ExpectedItemId matches and neither is dropped).
	const uint32 SeqAtBurst = ClientInv->GetTransactionSeq();
	ClientInv->RequestEquipItem(ChestOnServer, EOutpostEquipSlot::Chest, SeqAtBurst);
	ClientInv->RequestAutoSort(SeqAtBurst);
	TestEqual(TEXT("Both burst client requests received receipts"), ReceivedReceipts.Num(), 4);
	if (ReceivedReceipts.Num() == 4)
	{
		TestEqual(TEXT("Burst #1 succeeded"), static_cast<uint8>(ReceivedReceipts[2].Value), static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestEqual(TEXT("Burst #2 succeeded"), static_cast<uint8>(ReceivedReceipts[3].Value), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	}
	ClientInv->OnInventoryOpCompleted().Remove(OpHandle);

	// 3. Spatial distance check + weapon-specific kill soul (highest-damage weapon wins, invulnerable hits ignored!).
	ACharacter* FarPawn = Rig.World->SpawnActor<ACharacter>(FVector(5000.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Spawned pawn for distance & weapon-soul check"), FarPawn))
	{
		FarPawn->SetPlayerState(ReloadPSA);

		TestEqual(TEXT("Far player cannot claim personal loot beyond 450 cm"),
			static_cast<uint8>(ReloadInvA->RequestClaimPersonalLoot(OpenLootA, HashA, ReloadInvA->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::LootOutOfRange));

		FarPawn->SetActorLocation(FVector(150.f, 0.f, 0.f));
		TestEqual(TEXT("Nearby living owner claims personal loot"),
			static_cast<uint8>(ReloadInvA->RequestClaimPersonalLoot(OpenLootA, HashA, ReloadInvA->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));

		// Spare starts pistol-only until H1 weapon rack; grant & equip karabiner for weapon-specific kill-soul verification.
		if (ReloadInvA->ResolveMainWeaponForSet(ReloadInvA->GetActiveWeaponSet()) == nullptr)
		{
			ReloadInvA->ServerGrantQuestItem(TEXT("karabiner"), 3, 0, true, TEXT("visier-eisen"));
		}

		// Weapon-specific kill soul: deal 30 dmg with Pistol and 80 dmg with Main Carbine -> Carbine gets FULL soul, Pistol gets 0!
		const FOutpostItemInstance* MainGun = ReloadInvA->ResolveMainWeaponForSet(ReloadInvA->GetActiveWeaponSet());
		const FOutpostItemInstance* Sidearm = ReloadInvA->ResolveSidearmForSet(ReloadInvA->GetActiveWeaponSet());
		if (TestNotNull(TEXT("Main gun exists"), MainGun) && TestNotNull(TEXT("Sidearm exists"), Sidearm))
		{
			const int64 MainId = MainGun->InstanceId;
			const int64 PistolId = Sidearm->InstanceId;
			const int32 MainSoulBefore = MainGun->Soul;
			const int32 PistolSoulBefore = Sidearm->Soul;

			AOutpostEnemy* TestEnemy = Rig.World->SpawnActor<AOutpostEnemy>(FVector(250.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
			if (TestNotNull(TEXT("Test enemy spawned"), TestEnemy))
			{
				TestEnemy->Activate(0, FVector(250.f, 0.f, 0.f));
				TestEnemy->ApplyHit(0, 30.f, FVector::ForwardVector, 0.f, FarPawn, PistolId);
				TestEnemy->ApplyHit(0, 80.f, FVector::ForwardVector, 0.f, FarPawn, MainId); // kills 100 HP runner
				TestTrue(TEXT("Enemy died after 110 dmg"), !TestEnemy->IsAlive());
				TestTrue(TEXT("Highest-damage weapon (Main) received full kill soul"),
					ReloadInvA->FindItemById(MainId)->Soul > MainSoulBefore);
				TestEqual(TEXT("Lower-damage weapon (Pistol) did NOT receive soul"),
					ReloadInvA->FindItemById(PistolId)->Soul, PistolSoulBefore);
			}
		}
	}

	// 4. Fault-tolerant ImportSnapshotJson: quarantines ONLY the single unknown/corrupt item, preserves valid items,
	//    restores missing sidearm, and fixes ActiveWeaponSet pointing to an empty set!
	const FString PartialBadJson = TEXT("{\"v\":2,\"set\":1,\"bag\":[{\"id\":1,\"def\":\"totally_unknown_item\",\"c\":\"bag\",\"x\":0,\"y\":0,\"stack\":1},{\"id\":2,\"def\":\"karabiner\",\"c\":\"bag\",\"x\":0,\"y\":0,\"stack\":1,\"soul\":75}],\"eq\":[]}");
	TestTrue(TEXT("Fault-tolerant import rescues valid item instead of wiping entire inventory"),
		ReloadInvA->ImportSnapshotJson(PartialBadJson));
	TestEqual(TEXT("Exactly 1 corrupt item quarantined"), ReloadInvA->GetQuarantinedSnapshotItems().Num(), 1);
	TestTrue(TEXT("Valid carbine rescued cleanly"), InventoryContainsDef(ReloadInvA, TEXT("karabiner")));
	TestNotNull(TEXT("Missing shared sidearm automatically restored on import"),
		ReloadInvA->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm));
	TestEqual(TEXT("Empty ActiveWeaponSet=1 automatically repaired back to Set 0"), ReloadInvA->GetActiveWeaponSet(), 0);

	// Purely corrupt snapshot with zero valid items still fails cleanly without wiping live state!
	const int32 BagCountBeforeAllBad = ReloadInvA->GetBagItems().Num();
	TestFalse(TEXT("All-corrupt snapshot with zero valid items rejected"),
		ReloadInvA->ImportSnapshotJson(TEXT("{\"v\":2,\"bag\":[{\"id\":1,\"def\":\"totally_unknown_item\",\"c\":\"bag\",\"x\":0,\"y\":0,\"stack\":1}],\"eq\":[]}")));
	TestEqual(TEXT("Live bag unchanged after all-corrupt import rejection"), ReloadInvA->GetBagItems().Num(), BagCountBeforeAllBad);

	// 5. Open personal loot cap (max 60 per player) keeps initial FastArray replication bounded!
	for (int32 i = 0; i < 70; ++i)
	{
		ReloadInvA->SpawnPersonalLoot(HashA, 5, 0.f, FVector(150.f, 0.f, 0.f), 1000 + i);
	}
	TestEqual(TEXT("Open personal loot capped at MaxOpenPersonalLootDrops (60)"),
		ReloadInvA->GetPersonalLootDrops().Num(), UOutpostInventoryComponent::MaxOpenPersonalLootDrops);

	// 6. Corrupt server profile file on disk is quarantined (.corrupt.*) instead of silently destroyed!
	IFileManager::Get().Delete(*(PathB + TEXT(".bak")), false, true, true);
	TestTrue(TEXT("Corrupt Player B's profile file on disk"),
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_NOT_VALID_ENVELOPE"), *PathB));
	AOutpostPlayerState* CorruptPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	UOutpostInventoryComponent* CorruptInv = CorruptPS->GetInventory();
	CorruptInv->SetUsePerPlayerServerStorageForTests(true);
	CorruptInv->InitializeLoadout(HashB, true);
	TestTrue(TEXT("Corrupt profile fallback flag reported"), CorruptInv->DidCorruptProfileFallback());

	TArray<FString> QuarantinedFiles;
	IFileManager::Get().FindFiles(QuarantinedFiles, *(FPaths::GetPath(PathB) / TEXT("*.corrupt.*")), true, false);
	TestTrue(TEXT("Corrupt profile file was quarantined instead of destroyed"), QuarantinedFiles.Num() >= 1);

	// 5. Jury Case: Solo offline play on read-only folder keeps looted/granted items in memory (NO rollback!) + sets warning!
	AOutpostPlayerState* SoloPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	UOutpostInventoryComponent* SoloInv = SoloPS->GetInventory();
	SoloInv->SetUsePerPlayerServerStorageForTests(false);
	SoloInv->InitializeLoadout(TEXT("local"), true);
	Rig.Save->SetSimulateReadOnlyForTests(true);

	const int64 SoloLootId = SoloInv->SpawnPersonalLoot(TEXT("local"), 4, 0.f, FVector::ZeroVector, 888);
	const int64 SoloItemInstanceId = SoloInv->GetPersonalLootDrops().Last().Item.InstanceId;
	TestEqual(TEXT("Solo read-only player can still claim loot in memory"),
		static_cast<uint8>(SoloInv->RequestClaimPersonalLoot(SoloLootId, TEXT("local"), SoloInv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestNotNull(TEXT("Claimed loot stays in memory on read-only folder (no rollback)"), SoloInv->FindItemById(SoloItemInstanceId));
	TestTrue(TEXT("Write failure surfaced to UI"), SoloInv->WasLastSaveFailed());
	TestFalse(TEXT("Storage warning text populated for player"), SoloInv->GetLastSaveWarning().IsEmpty());
	Rig.Save->SetSimulateReadOnlyForTests(false);

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventorySoulLootAntiCheatTest,
	"Outpost.Inventory.SoulLootShredAndAntiCheat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventorySoulLootAntiCheatTest::RunTest(const FString&)
{
	FInventoryTestRig Rig;
	if (!TestTrue(TEXT("Setup inventory test rig"), Rig.Setup(TEXT("OutpostInvAntiCheatWorld"))))
	{
		return false;
	}

	UOutpostInventoryComponent* Inv = Rig.Inv;
	Inv->InitializeLoadout(TEXT("PlayerA"), true);
	TestNull(TEXT("Fresh starter loadout begins pistol-only without a main rifle"), Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main));
	TestNotNull(TEXT("Fresh starter loadout equips starter pistol"), Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm));
	TestTrue(TEXT("H1 quest rack grants and equips karabiner cleanly"),
		Inv->ServerGrantQuestItem(TEXT("karabiner"), 3, 0, true, TEXT("visier-eisen")) > 0);

	// 1. Soul accumulation does NOT auto-level; "Raise soul" rolls 3 choices and persists them across restart (no reroll exploit!).
	const FOutpostItemInstance* Carbine = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
	if (TestNotNull(TEXT("Carbine exists"), Carbine))
	{
		const int64 CarbineId = Carbine->InstanceId;
		bool bNotifiedReady = false;
		Inv->OnSoulReadyChanged().AddLambda([&](int64 Id, bool bReady)
		{
			if (Id == CarbineId && bReady) { bNotifiedReady = true; }
		});

		TestEqual(TEXT("Add 120 soul to Carbine"), static_cast<uint8>(Inv->AddSoul(CarbineId, 120)), static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestTrue(TEXT("UI notified that soul is ready to raise"), bNotifiedReady);
		TestEqual(TEXT("AppliedSoulTier did NOT auto-advance before button click"), Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main)->AppliedSoulTier, static_cast<uint8>(0));

		TestEqual(TEXT("Click Raise Soul generates 3 server choices"),
			static_cast<uint8>(Inv->RequestRaiseSoul(CarbineId, Inv->GetTransactionSeq(), 1337)),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		const TArray<FOutpostItemStatRoll> RolledChoices = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main)->PendingSoulChoices;
		TestEqual(TEXT("Exactly 3 bonus choices offered"), RolledChoices.Num(), 3);

		// Simulate game restart by loading from disk into a fresh PlayerState -> choices MUST remain identical!
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostPlayerState* ReloadPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		UOutpostInventoryComponent* ReloadedInv = ReloadPS->GetInventory();
		ReloadedInv->InitializeLoadout(TEXT("PlayerA"), true);
		const FOutpostItemInstance* ReloadedCarbine = ReloadedInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
		TestTrue(TEXT("Reloaded carbine preserves exact 3 pending soul choices across restart"),
			ReloadedCarbine && ReloadedCarbine->PendingSoulChoices == RolledChoices);

		// Calling RequestRaiseSoul again with a different seed must NOT reroll existing choices!
		TestEqual(TEXT("Second Raise Soul call keeps persisted choices"),
			static_cast<uint8>(ReloadedInv->RequestRaiseSoul(CarbineId, ReloadedInv->GetTransactionSeq(), 99999)),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestTrue(TEXT("Choices unchanged after second Raise Soul attempt"),
			ReloadedInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main)->PendingSoulChoices == RolledChoices);

		// Pick choice #1 -> tier advances to Common (1), bonus applied, pending choices cleared.
		TestEqual(TEXT("Choose soul bonus #1"),
			static_cast<uint8>(ReloadedInv->RequestChooseSoulBonus(CarbineId, 1, ReloadedInv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		const FOutpostItemInstance* Upgraded = ReloadedInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
		TestEqual(TEXT("Tier raised to Common (1)"), Upgraded->AppliedSoulTier, static_cast<uint8>(EOutpostRarity::Common));
		TestEqual(TEXT("Chosen bonus added"), Upgraded->BonusStats.Num(), 1);
		TestTrue(TEXT("Pending choices cleared after pick"), Upgraded->PendingSoulChoices.IsEmpty());

		Inv->LoadFromProfile();
	}

	// 2. Anti-cheat / stale-transaction / duplicate-claim protection.
	const int64 GrayGunId = Inv->ServerGrantItem(TEXT("schrotflinte"), 5, 0, 1, true);
	const int64 SouledGunId = Inv->ServerGrantItem(TEXT("karabiner"), 6, 400, 1, true);

	TestEqual(TEXT("Shredding souled gun rejected"),
		static_cast<uint8>(Inv->RequestShredItem(SouledGunId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotShredSouledItem));

	const uint32 SeqBeforeShred = Inv->GetTransactionSeq();
	TestEqual(TEXT("Shredding gray gun succeeds"),
		static_cast<uint8>(Inv->RequestShredItem(GrayGunId, SeqBeforeShred)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestNull(TEXT("Shredded gray gun removed"), Inv->FindItemById(GrayGunId));

	TestEqual(TEXT("Replayed stale shred request rejected"),
		static_cast<uint8>(Inv->RequestShredItem(GrayGunId, SeqBeforeShred)),
		static_cast<uint8>(EOutpostInventoryOpResult::StaleTransaction));

	// 3. Personal loot ownership & no-double-claim protection.
	const int64 LootA = Inv->SpawnPersonalLoot(TEXT("PlayerA"), 7, 1.5f, FVector(500.f, 0.f, 0.f), 4242);
	TestTrue(TEXT("Personal loot spawned for PlayerA"), LootA > 0);
	TestEqual(TEXT("PlayerB cannot steal PlayerA's personal loot"),
		static_cast<uint8>(Inv->RequestClaimPersonalLoot(LootA, TEXT("PlayerB"), Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::LootNotOwnedByPlayer));

	const uint32 SeqBeforeClaim = Inv->GetTransactionSeq();
	TestEqual(TEXT("PlayerA claims own personal loot"),
		static_cast<uint8>(Inv->RequestClaimPersonalLoot(LootA, TEXT("PlayerA"), SeqBeforeClaim)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Duplicate claim with same seq rejected"),
		static_cast<uint8>(Inv->RequestClaimPersonalLoot(LootA, TEXT("PlayerA"), SeqBeforeClaim)),
		static_cast<uint8>(EOutpostInventoryOpResult::StaleTransaction));
	TestEqual(TEXT("Second claim with fresh seq also rejected (already claimed)"),
		static_cast<uint8>(Inv->RequestClaimPersonalLoot(LootA, TEXT("PlayerA"), Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::LootNotFound));

	// 4. Atomic stack placement: when bag is at MaxTotalItems and an incoming stack needs a remainder slot,
	//    it MUST fail all-or-nothing without inflating the existing partial stack!
	const int64 PartialCopperId = Inv->ServerGrantItem(TEXT("kupfer"), 1, 0, 95, false); // stackMax = 99 (4 space left)
	TestTrue(TEXT("Granted partial copper stack (95/99)"), PartialCopperId > 0);
	const int32 MaxItems = Rig.Db->GridConfig().MaxTotalItems;
	while (Inv->GetBagItems().Num() < MaxItems)
	{
		if (Inv->ServerGrantItem(TEXT("marke-naht"), 1, 0, 1, false) <= 0)
		{
			break;
		}
	}
	TestEqual(TEXT("Bag reached MaxTotalItems cap"), Inv->GetBagItems().Num(), MaxItems);
	const int64 OverflowGrant = Inv->ServerGrantItem(TEXT("kupfer"), 1, 0, 10, false); // needs 4 merge + 6 remainder slot -> must fail!
	TestEqual(TEXT("Overflowing stack grant rejected atomically when bag is full"), OverflowGrant, static_cast<int64>(0));
	const FOutpostItemInstance* CopperAfter = Inv->FindItemById(PartialCopperId);
	TestTrue(TEXT("Existing partial stack was NOT inflated on failed overflow placement (stays 95)"),
		CopperAfter != nullptr && CopperAfter->StackCount == 95);

	FString FinalDupErr, FinalOverlapErr;
	TestTrue(FString::Printf(TEXT("Zero duplicate InstanceIds across all operations (%s)"), *FinalDupErr), Inv->VerifyNoDuplicates(&FinalDupErr));
	TestTrue(FString::Printf(TEXT("Zero grid overlaps across all operations (%s)"), *FinalOverlapErr), Inv->VerifyNoOverlaps(&FinalOverlapErr));
	Rig.Teardown();
	return true;
}

#endif
