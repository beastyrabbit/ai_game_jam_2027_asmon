#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostSave.h"

namespace
{
	struct FInventoryTestRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		AActor* OwnerActor = nullptr;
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
			OwnerActor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (!OwnerActor)
			{
				Teardown();
				return false;
			}
			Inv = NewObject<UOutpostInventoryComponent>(OwnerActor, TEXT("Inventory"));
			Inv->RegisterComponent();
			return Save != nullptr && Db != nullptr && Db->IsLoaded();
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

	// Seal discount on soul threshold (5 / 10 / 15%)
	FOutpostItemInstance Gun;
	Gun.InstanceId = 1;
	Gun.DefId = TEXT("karabiner");
	Gun.AppliedSoulTier = 0;
	TestEqual(TEXT("Next threshold without seal = 100"), Db->GetNextSoulThreshold(Gun), 100);
	Gun.Attachments.Add({ EOutpostWeaponAttachSlot::Seal, 2, TEXT("siegel-dienst") }); // 10%
	TestEqual(TEXT("Next threshold with 10% Service Seal = 90"), Db->GetNextSoulThreshold(Gun), 90);
	Gun.Attachments[0].PartDefId = TEXT("siegel-parade"); // 15%
	TestEqual(TEXT("Next threshold with 15% Parade Seal = 85"), Db->GetNextSoulThreshold(Gun), 85);

	// Armor mod slots by rarity: 1 (Gray..Uncommon), 2 (Rare..Epic), 3 (Legendary)
	FOutpostItemInstance Armor;
	Armor.InstanceId = 3;
	Armor.DefId = TEXT("brust");
	Armor.AppliedSoulTier = static_cast<uint8>(EOutpostRarity::Gray);
	TestEqual(TEXT("Gray armor has 1 mod slot"), Db->GetArmorModSlotCount(Armor), 1);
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
	FString DupErr;
	TestTrue(FString::Printf(TEXT("No duplicates after starter init (%s)"), *DupErr), Inv->VerifyNoDuplicates(&DupErr));

	// Verify 5 boxes exist in bag & starter supplies were auto-collected into Supply Tin (dose)
	int64 WeaponCaseId = 0, SupplyTinId = 0, ArmourTrunkId = 0;
	for (const FOutpostItemInstance& Item : Inv->GetBagItems())
	{
		if (Item.DefId == TEXT("koffer")) { WeaponCaseId = Item.InstanceId; }
		else if (Item.DefId == TEXT("dose")) { SupplyTinId = Item.InstanceId; }
		else if (Item.DefId == TEXT("truhe")) { ArmourTrunkId = Item.InstanceId; }
	}
	TestTrue(TEXT("Weapon Case box exists"), WeaponCaseId > 0);
	TestTrue(TEXT("Supply Tin box exists"), SupplyTinId > 0);
	TestTrue(TEXT("Armour Trunk box exists"), ArmourTrunkId > 0);

	// Nesting a box inside another box must be rejected.
	TestEqual(TEXT("Box inside another box rejected"),
		static_cast<uint8>(Inv->RequestMoveItem(WeaponCaseId, OutpostGridRules::MakeBoxContainerId(ArmourTrunkId), 0, 0, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidContainer));

	// Grant an SMG, move into Weapon Case, verify wrong container (Supply Tin) is rejected, and test AutoSort.
	const int64 SmgId = Inv->ServerGrantItem(TEXT("maschinenpistole"), 6, 0, 1, true);
	TestTrue(TEXT("Granted SMG"), SmgId > 0);
	TestEqual(TEXT("SMG rejected by Supply Tin"),
		static_cast<uint8>(Inv->RequestMoveItem(SmgId, OutpostGridRules::MakeBoxContainerId(SupplyTinId), 0, 0, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidContainer));
	TestEqual(TEXT("SMG accepted into Weapon Case with auto-placement"),
		static_cast<uint8>(Inv->RequestMoveItem(SmgId, OutpostGridRules::MakeBoxContainerId(WeaponCaseId), -1, -1, false, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("AutoSort succeeds"),
		static_cast<uint8>(Inv->RequestAutoSort(Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestTrue(TEXT("No duplicates after move and sort"), Inv->VerifyNoDuplicates());

	// Equip SMG into Weapon Set 2, verify shared pistol works for Set 2, and equip all 4 extra slots.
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

	// Peers receive numeric VisualIds only.
	TestEqual(TEXT("VisibleEquipment replicates DogTags visualId 301"), Inv->GetVisibleEquipment().DogTagsVisualId, static_cast<uint16>(301));
	TestEqual(TEXT("VisibleEquipment replicates Goggles visualId 303"), Inv->GetVisibleEquipment().GogglesVisualId, static_cast<uint16>(303));
	TestEqual(TEXT("VisibleEquipment replicates Device visualId 307"), Inv->GetVisibleEquipment().DeviceVisualId, static_cast<uint16>(307));

	// Combat lock: blocks equip/unequip/mods, allows switching between Weapon Set 1 and Set 2.
	Inv->SetInCombat(true);
	const int64 HeavyChestId = Inv->ServerGrantItem(TEXT("brust-schwer"));
	TestEqual(TEXT("Equip blocked during combat"),
		static_cast<uint8>(Inv->RequestEquipItem(HeavyChestId, EOutpostEquipSlot::Chest, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::BlockedInCombat));
	TestEqual(TEXT("Weapon set switch allowed during combat"),
		static_cast<uint8>(Inv->RequestSwitchWeaponSet(1)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Active weapon set is now 1"), Inv->GetActiveWeaponSet(), 1);
	TestEqual(TEXT("VisibleEquipment active main weapon updated to SMG visualId 102"),
		Inv->GetVisibleEquipment().ActiveMainWeaponVisualId, static_cast<uint16>(102));
	Inv->SetInCombat(false);

	// Weapon modding: removable Sight/Magazine/Charm vs permanent Seal.
	const FOutpostItemInstance* MainCarbine = Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
	if (TestNotNull(TEXT("Starter carbine equipped"), MainCarbine))
	{
		const int64 CarbineId = MainCarbine->InstanceId;
		const int64 DrumMagId = Inv->ServerGrantItem(TEXT("magazin-trommel"));
		const int64 BeltBoxId = Inv->ServerGrantItem(TEXT("magazin-kasten")); // Patience-only!
		const int64 SealId = Inv->ServerGrantItem(TEXT("siegel-dienst"));

		TestEqual(TEXT("Incompatible Patience Belt Box rejected on Carbine"),
			static_cast<uint8>(Inv->RequestAttachWeaponPart(CarbineId, BeltBoxId, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::IncompatibleAttachment));
		TestEqual(TEXT("Attach Drum Magazine to Carbine"),
			static_cast<uint8>(Inv->RequestAttachWeaponPart(CarbineId, DrumMagId, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));

		const FOutpostComputedStats ModdedStats = Rig.Db->ComputeItemStats(*Inv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main));
		TestEqual(TEXT("Drum Magazine multiplies 30-round carbine mag to 75"), FMath::RoundToInt(ModdedStats.Get(TEXT("mag"))), 75);

		TestEqual(TEXT("Detach Drum Magazine returns it to bag"),
			static_cast<uint8>(Inv->RequestDetachWeaponPart(CarbineId, EOutpostWeaponAttachSlot::Magazine, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestNotNull(TEXT("Detached Drum Magazine exists in bag again"), Inv->FindItemById(DrumMagId));

		TestEqual(TEXT("Attach permanent Seal to Carbine"),
			static_cast<uint8>(Inv->RequestAttachWeaponPart(CarbineId, SealId, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestEqual(TEXT("Detaching Seal is rejected (permanent)"),
			static_cast<uint8>(Inv->RequestDetachWeaponPart(CarbineId, EOutpostWeaponAttachSlot::Seal, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::NotRemovable));
	}

	// Armor modding: permanent mods respect slot type and rarity slot cap (1 on Gray).
	const FOutpostItemInstance* EquippedHelmet = Inv->GetEquippedItem(EOutpostEquipSlot::Helmet);
	if (TestNotNull(TEXT("Starter helmet equipped"), EquippedHelmet))
	{
		const int64 HelmetId = EquippedHelmet->InstanceId;
		const int64 ChestModId = Inv->ServerGrantItem(TEXT("e-daempfer"));
		const int64 HelmMod1 = Inv->ServerGrantItem(TEXT("e-linse"));
		const int64 HelmMod2 = Inv->ServerGrantItem(TEXT("e-horn"));

		TestEqual(TEXT("Chest mod rejected on helmet"),
			static_cast<uint8>(Inv->RequestInstallArmorMod(HelmetId, ChestModId, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::IncompatibleAttachment));
		TestEqual(TEXT("Install 1st helmet mod succeeds on Gray helmet"),
			static_cast<uint8>(Inv->RequestInstallArmorMod(HelmetId, HelmMod1, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		TestEqual(TEXT("2nd helmet mod rejected on Gray helmet (cap = 1)"),
			static_cast<uint8>(Inv->RequestInstallArmorMod(HelmetId, HelmMod2, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::ArmorModSlotsFull));
	}

	TestTrue(TEXT("No duplicates after all equip/mod operations"), Inv->VerifyNoDuplicates());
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

		// Simulate game restart / relog by loading profile into a fresh inventory component -> choices MUST remain identical!
		UOutpostInventoryComponent* ReloadedInv = NewObject<UOutpostInventoryComponent>(Rig.OwnerActor, TEXT("ReloadedInventory"));
		ReloadedInv->RegisterComponent();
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

		// Sync primary Inv from saved state for subsequent tests.
		Inv->LoadFromProfile();
	}

	// 2. Anti-cheat / stale-transaction / duplicate-claim protection.
	const int64 GrayGunId = Inv->ServerGrantItem(TEXT("schrotflinte"), 5, 0, 1, true);
	const int64 SouledGunId = Inv->ServerGrantItem(TEXT("karabiner"), 6, 400, 1, true);

	// Shredder rejects souled items, accepts gray items, and stale/replayed shred fails cleanly.
	TestEqual(TEXT("Shredding souled gun rejected"),
		static_cast<uint8>(Inv->RequestShredItem(SouledGunId, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotShredSouledItem));

	const uint32 SeqBeforeShred = Inv->GetTransactionSeq();
	TestEqual(TEXT("Shredding gray gun succeeds"),
		static_cast<uint8>(Inv->RequestShredItem(GrayGunId, SeqBeforeShred)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestNull(TEXT("Shredded gray gun removed"), Inv->FindItemById(GrayGunId));

	// Replayed / delayed duplicate shred packet with old sequence MUST fail!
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

	FString FinalDupErr;
	TestTrue(FString::Printf(TEXT("Zero duplicate InstanceIds across all operations (%s)"), *FinalDupErr), Inv->VerifyNoDuplicates(&FinalDupErr));
	Rig.Teardown();
	return true;
}

#endif
