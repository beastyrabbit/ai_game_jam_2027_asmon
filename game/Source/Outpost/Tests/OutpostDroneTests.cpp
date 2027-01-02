#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostCompanionDrone.h"
#include "OutpostData.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool FindNullDroneJson(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutPath)
	{
		if (!Value.IsValid() || Value->IsNull())
		{
			OutPath = Path;
			return true;
		}
		if (Value->Type == EJson::Object)
		{
			if (const TSharedPtr<FJsonObject> Obj = Value->AsObject(); Obj.IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
				{
					const FString Child = Path.IsEmpty() ? Pair.Key : (Path + TEXT(".") + Pair.Key);
					if (FindNullDroneJson(Pair.Value, Child, OutPath)) { return true; }
				}
			}
		}
		else if (Value->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
			for (int32 i = 0; i < Arr.Num(); ++i)
			{
				if (FindNullDroneJson(Arr[i], FString::Printf(TEXT("%s[%d]"), *Path, i), OutPath)) { return true; }
			}
		}
		return false;
	}

	struct FOutpostDroneTestRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		UOutpostDroneDatabase* DroneDb = nullptr;
		const UOutpostItemDatabase* ItemDb = nullptr;
		UOutpostCompanionDroneSubsystem* DroneSys = nullptr;
		UOutpostRescueSubsystem* RescueSys = nullptr;
		UOutpostSaveSubsystem* SaveSys = nullptr;
		FString TempDir;

		bool Setup(const TCHAR* WorldName, bool bAllowUnimportedModels = true)
		{
			TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostDroneTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
			IFileManager::Get().MakeDirectory(*TempDir, true);

			GI = NewObject<UGameInstance>(GEngine);
			GI->AddToRoot();
			GI->Init();

			World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
			if (!World) { Teardown(); return false; }
			World->SetGameInstance(GI);
			FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
			WC.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			SaveSys = GI->GetSubsystem<UOutpostSaveSubsystem>();
			if (SaveSys)
			{
				SaveSys->SetStorageDirectoryOverrideForTests(TempDir);
				SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
			}

			ItemDb = GI->GetSubsystem<UOutpostItemDatabase>();
			DroneDb = GI->GetSubsystem<UOutpostDroneDatabase>();
			if (DroneDb)
			{
				DroneDb->SetAllowUnimportedModelsForTests(bAllowUnimportedModels);
			}
			DroneSys = World->GetSubsystem<UOutpostCompanionDroneSubsystem>();
			RescueSys = World->GetSubsystem<UOutpostRescueSubsystem>();

			return ItemDb != nullptr && ItemDb->IsLoaded()
				&& DroneDb != nullptr && DroneDb->IsLoaded()
				&& DroneSys != nullptr;
		}

		AOutpostCharacter* SpawnPlayerWithInventory(
			const FVector& Location,
			const FString& PlayerId,
			AOutpostPlayerState*& OutPS,
			UOutpostInventoryComponent*& OutInv,
			bool bLoadFromSave = false)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			OutPS = World->SpawnActor<AOutpostPlayerState>(Location, FRotator::ZeroRotator, Params);
			AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(Location, FRotator::ZeroRotator, Params);
			OutInv = OutPS ? OutPS->GetInventory() : nullptr;
			if (Char && OutPS)
			{
				Char->SetPlayerState(OutPS);
			}
			if (OutInv)
			{
				OutInv->InitializeLoadout(PlayerId, bLoadFromSave);
			}
			return Char;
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

// ---------------------------------------------------------------------------
// 1. Data catalog (30 blueprints, 100 parts) + allowed & blocked combinations + model lock
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneDataAndRulesTest,
	"Outpost.Drones.DataAndCombinationRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneDataAndRulesTest::RunTest(const FString&)
{
	const FString JsonPath = FPaths::ProjectContentDir() / TEXT("Data/drones.json");
	FString JsonText;
	if (!TestTrue(TEXT("drones.json readable"), FFileHelper::LoadFileToString(JsonText, *JsonPath)))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!TestTrue(TEXT("drones.json valid JSON"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}
	FString NullPath;
	TestFalse(FString::Printf(TEXT("drones.json has no null values (%s)"), *NullPath),
		FindNullDroneJson(MakeShared<FJsonValueObject>(Root), FString(), NullPath));

	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup drone test rig"), Rig.Setup(TEXT("DroneDataWorld"), false)))
	{
		return false;
	}

	TestEqual(TEXT("All 30 blueprints loaded"), Rig.DroneDb->BlueprintCount(), 30);
	TestEqual(TEXT("All 100 modular parts loaded"), Rig.DroneDb->PartCount(), 100);
	TestEqual(TEXT("Hard cap max 1 real light per drone"), Rig.DroneDb->MaxRealLightsPerDrone(), 1);

	// Verify non-propeller drive keys from antriebe.md
	const FOutpostDronePartDef* R01 = Rig.DroneDb->FindPart(FName(TEXT("R01")));
	const FOutpostDronePartDef* R05 = Rig.DroneDb->FindPart(FName(TEXT("R05")));
	const FOutpostDronePartDef* R07 = Rig.DroneDb->FindPart(FName(TEXT("R07")));
	TestNotNull(TEXT("R01 vector drive present"), R01);
	TestNotNull(TEXT("R05 coil drive present"), R05);
	TestNotNull(TEXT("R07 bellows drive present"), R07);
	if (R01) { TestEqual(TEXT("R01 key is vector"), R01->Key, FName(TEXT("vector"))); }
	if (R05) { TestEqual(TEXT("R05 key is coil"), R05->Key, FName(TEXT("coil"))); }
	if (R07) { TestEqual(TEXT("R07 key is bellows"), R07->Key, FName(TEXT("bellows"))); }

	// All 30 default combinations pass structural, mass/lift <= 80% and CoM rules.
	for (const FOutpostDroneBlueprintDef& Bp : Rig.DroneDb->Blueprints())
	{
		const TArray<FOutpostDroneSlotSelection> Defaults = OutpostDroneRules::BuildDefaultSelections(Bp);
		const FOutpostDroneValidationResult V = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, Bp.Id, Defaults, false, false);
		TestTrue(FString::Printf(TEXT("Default combo valid for %s (%s)"), *Bp.Id.ToString(), *V.ReasonEn), V.bValid);
		TestTrue(FString::Printf(TEXT("Mass/lift <= 0.80 for %s"), *Bp.Id.ToString()), V.MassLiftRatio <= 0.801f);
		TestTrue(FString::Printf(TEXT("MaxRealLights <= 1 for %s"), *Bp.Id.ToString()), Bp.MaxRealLights <= 1);
		TestNotNull(FString::Printf(TEXT("items.json has Device item for %s"), *Bp.Id.ToString()), Rig.ItemDb->FindItem(Bp.ItemDefId));
	}

	// Build code encode/decode round-trip
	const TArray<FOutpostDroneSlotSelection> MoteCustom = {
		{ FName(TEXT("nose")), FName(TEXT("F03")) },
		{ FName(TEXT("back")), FName(TEXT("A06")) },
		{ FName(TEXT("foot")), FName(TEXT("B04")) }
	};
	const FString Code = OutpostDroneRules::EncodeBuildCode(FName(TEXT("D01")), MoteCustom);
	FName DecodedPlan = NAME_None;
	TArray<FOutpostDroneSlotSelection> DecodedSlots;
	TestTrue(TEXT("DecodeBuildCode succeeds"), OutpostDroneRules::DecodeBuildCode(Code, DecodedPlan, DecodedSlots));
	TestEqual(TEXT("Decoded plan matches D01"), DecodedPlan, FName(TEXT("D01")));
	TestEqual(TEXT("Decoded slot count matches"), DecodedSlots.Num(), 3);
	const FOutpostDroneValidationResult CustomMoteVal = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, DecodedPlan, DecodedSlots, false, false);
	TestTrue(TEXT("Valid Mote swap F03/A06/B04 accepted"), CustomMoteVal.bValid);

	// Blocked combinations with clear German & English reasons:
	// 1. Fixed hull K cannot be swapped
	{
		TArray<FOutpostDroneSlotSelection> Bad = MoteCustom;
		Bad.Add({ FName(TEXT("hull")), FName(TEXT("K02")) });
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Hull swap rejected"), R.bValid);
		TestEqual(TEXT("Hull swap error code"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::FixedHullNotSwappable));
		TestFalse(TEXT("Hull swap German reason non-empty"), R.ReasonDe.IsEmpty());
	}
	// 2. Wing part on rotorcraft rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("T02")) },
			{ FName(TEXT("back")), FName(TEXT("A01")) },
			{ FName(TEXT("foot")), FName(TEXT("B01")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Wing on Mote rejected"), R.bValid);
		TestEqual(TEXT("WingPartOnRotorcraft error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::WingPartOnRotorcraft));
	}
	// 3. Rotor drive on fixed-wing D10 Skim rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("F03")) },
			{ FName(TEXT("tail")), FName(TEXT("R01")) },
			{ FName(TEXT("wing")), FName(TEXT("T02")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D10")), Bad, false, false);
		TestFalse(TEXT("Rotor drive on Skim rejected"), R.bValid);
		TestEqual(TEXT("RotorDriveOnFixedWing error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::RotorDriveOnFixedWing));
	}
	// 4. Size class mismatch (L-only L05 on S-class D01) rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("L05")) },
			{ FName(TEXT("back")), FName(TEXT("A01")) },
			{ FName(TEXT("foot")), FName(TEXT("B01")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Oversize part on S-class Mote rejected"), R.bValid);
		TestEqual(TEXT("SizeClassMismatch error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::SizeClassMismatch));
	}
	// 5. Wrong series for slot (A01 in nose) rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("A01")) },
			{ FName(TEXT("back")), FName(TEXT("A03")) },
			{ FName(TEXT("foot")), FName(TEXT("B01")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Wrong series in slot rejected"), R.bValid);
		TestEqual(TEXT("WrongPartSeries error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::WrongPartSeries));
	}
	// 6. Disallowed F-part on Mote (F02 not in F01/F03/F09) rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("F02")) },
			{ FName(TEXT("back")), FName(TEXT("A01")) },
			{ FName(TEXT("foot")), FName(TEXT("B01")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Disallowed front part on Mote rejected"), R.bValid);
		TestEqual(TEXT("PartNotAllowedForBlueprint error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::PartNotAllowedForBlueprint));
	}
	// 7. Missing required slot rejected
	{
		const TArray<FOutpostDroneSlotSelection> Bad = {
			{ FName(TEXT("nose")), FName(TEXT("F01")) },
			{ FName(TEXT("back")), FName(TEXT("A01")) }
		};
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D01")), Bad, false, false);
		TestFalse(TEXT("Missing foot slot rejected"), R.bValid);
		TestEqual(TEXT("MissingRequiredSlot error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::MissingRequiredSlot));
	}
	// 8. Without imported 3D model on disk, live build is strictly blocked (no placeholder crafting!)
	{
		const FOutpostDroneValidationResult R = OutpostDroneRules::ValidateConfiguration(*Rig.DroneDb, FName(TEXT("D14")),
			OutpostDroneRules::BuildDefaultSelections(*Rig.DroneDb->FindBlueprint(FName(TEXT("D14")))), true, false);
		TestFalse(TEXT("D14 Gleaner without 3D model cannot be built"), R.bValid);
		TestEqual(TEXT("ModelNotAvailable error"), static_cast<uint8>(R.Error), static_cast<uint8>(EOutpostDroneValidationError::ModelNotAvailable));

		AOutpostPlayerState* PS = nullptr;
		UOutpostInventoryComponent* Inv = nullptr;
		Rig.SpawnPlayerWithInventory(FVector::ZeroVector, TEXT("model_lock_player"), PS, Inv);
		Inv->ServerUnlockDroneBlueprint(FName(TEXT("D14")));
		Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 20, false);
		Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 20, false);
		int64 CraftedId = 0;
		const EOutpostInventoryOpResult CraftRes = Inv->RequestCraftDrone(FName(TEXT("D14")), FString(), true, Inv->GetTransactionSeq(), &CraftedId);
		TestEqual(TEXT("Server blocks crafting when 3D model is missing"), static_cast<uint8>(CraftRes), static_cast<uint8>(EOutpostInventoryOpResult::DroneModelMissing));
		TestEqual(TEXT("No item created when model missing"), CraftedId, int64(0));
	}

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 2. Single Device slot, crafting, swapping, HUD visibility, cooldown persistence & save/load
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneDeviceSlotAndSaveLoadTest,
	"Outpost.Drones.DeviceSlotCraftingAndSaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneDeviceSlotAndSaveLoadTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DroneDeviceSlotWorld"), true)))
	{
		return false;
	}

	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	AOutpostCharacter* Char = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("drone_builder"), PS, Inv, false);
	if (!TestNotNull(TEXT("Character spawned"), Char) || !TestNotNull(TEXT("Inventory initialized"), Inv))
	{
		Rig.Teardown();
		return false;
	}

	// D01 Mote is unlocked by default; D14 Gleaner starts locked.
	TestTrue(TEXT("D01 Mote unlocked by default"), Inv->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
	TestFalse(TEXT("D14 Gleaner initially locked"), Inv->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));

	// Insufficient materials blocks craft cleanly.
	const FString MoteCode = TEXT("D01|back=A06;foot=B04;nose=F03");
	TestEqual(TEXT("Crafting without materials returns InsufficientMaterials"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), MoteCode, true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InsufficientMaterials));

	// Grant materials and craft custom Mote -> auto-equips into Device slot!
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 12, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 12, false);
	int64 MoteItemId = 0;
	TestEqual(TEXT("Crafting Mote succeeds"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), MoteCode, true, Inv->GetTransactionSeq(), &MoteItemId)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestTrue(TEXT("Crafted Mote got valid InstanceId"), MoteItemId > 0);
	TestEqual(TEXT("Materials consumed (eisen)"), Inv->CountBagSupplyByDefId(FName(TEXT("eisen"))), 10);
	TestEqual(TEXT("Materials consumed (kupfer)"), Inv->CountBagSupplyByDefId(FName(TEXT("kupfer"))), 10);

	const FOutpostItemInstance* EquippedDev = Inv->GetEquippedItem(EOutpostEquipSlot::Device);
	if (TestNotNull(TEXT("Mote equipped in Device slot"), EquippedDev))
	{
		TestEqual(TEXT("Device slot holds drone_d01_mote"), EquippedDev->DefId, FName(TEXT("drone_d01_mote")));
		TestEqual(TEXT("Device slot preserves custom build code"), EquippedDev->DroneBuildCode, MoteCode);
	}
	TestTrue(TEXT("HUD shows drone in Device slot"), OutpostHudLayout::ShouldShowGadgetInHud(FName(TEXT("drone_d01_mote"))));
	TestEqual(TEXT("HUD resolves drone icon"), OutpostHudLayout::ResolveGadgetIconName(FName(TEXT("drone_d01_mote"))), FName(TEXT("gadget_drone")));

	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 10.0);
	AOutpostCompanionDrone* LiveDrone = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (TestNotNull(TEXT("Server spawned active Mote companion"), LiveDrone))
	{
		TestEqual(TEXT("Live drone plan is D01"), LiveDrone->GetPlanId(), FName(TEXT("D01")));
		TestEqual(TEXT("Live drone build code matches"), LiveDrone->GetBuildCode(), MoteCode);
		TestEqual(TEXT("Zero placeholder primitives"), LiveDrone->GetPlaceholderPrimitiveCount(), 0);
		TestFalse(TEXT("Drone does not block bullets (collision disabled)"), LiveDrone->GetActorEnableCollision());
		TestTrue(TEXT("Drone carries RescueDroneTag so enemies ignore it"), LiveDrone->Tags.Contains(OutpostEnemyRules::RescueDroneTag));
	}

	// Unlock & craft Gleaner -> equip into same Device slot -> strictly 1 active drone (Mote replaced!).
	TestTrue(TEXT("Unlock D14 Gleaner"), Inv->ServerUnlockDroneBlueprint(FName(TEXT("D14"))));
	int64 GleanerItemId = 0;
	TestEqual(TEXT("Craft Gleaner into bag"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D14")), FString(), false, Inv->GetTransactionSeq(), &GleanerItemId)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));

	// Set a persistent device cooldown before swapping to verify cooldown survives swap.
	Rig.DroneSys->SetCooldownEndForPlayer(Inv->GetOwnerPlayerId(), 25.0);
	TestEqual(TEXT("Equip Gleaner replaces Mote in single Device slot"),
		static_cast<uint8>(Inv->RequestEquipItem(GleanerItemId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));

	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 11.0);
	LiveDrone = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (TestNotNull(TEXT("Single active companion now Gleaner"), LiveDrone))
	{
		TestEqual(TEXT("Active plan switched to D14"), LiveDrone->GetPlanId(), FName(TEXT("D14")));
		TestTrue(TEXT("Cooldown persisted across device swap"), LiveDrone->GetCooldownEndServerTime() >= 24.9);
	}

	// Re-equip Mote, save profile, and reload into a fresh PlayerState/Character!
	TestEqual(TEXT("Re-equip custom Mote"),
		static_cast<uint8>(Inv->RequestEquipItem(MoteItemId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestTrue(TEXT("SaveToProfile succeeds"), Inv->SaveToProfile());

	AOutpostPlayerState* ReloadPS = nullptr;
	UOutpostInventoryComponent* ReloadInv = nullptr;
	AOutpostCharacter* ReloadChar = Rig.SpawnPlayerWithInventory(FVector(200.f, 0.f, 100.f), TEXT("drone_builder"), ReloadPS, ReloadInv, true);
	if (TestNotNull(TEXT("Reloaded character"), ReloadChar) && TestNotNull(TEXT("Reloaded inventory"), ReloadInv))
	{
		TestTrue(TEXT("Unlocked D14 blueprint survived save/load"), ReloadInv->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		const FOutpostItemInstance* ReloadDev = ReloadInv->GetEquippedItem(EOutpostEquipSlot::Device);
		if (TestNotNull(TEXT("Equipped Mote survived save/load"), ReloadDev))
		{
			TestEqual(TEXT("Reloaded Device DefId is drone_d01_mote"), ReloadDev->DefId, FName(TEXT("drone_d01_mote")));
			TestEqual(TEXT("Reloaded custom BuildCode intact"), ReloadDev->DroneBuildCode, MoteCode);
		}
		Rig.DroneSys->SyncAndStepAllForTest(0.05f, 12.0);
		AOutpostCompanionDrone* ReloadDrone = Rig.DroneSys->FindCompanionForCharacter(ReloadChar);
		if (TestNotNull(TEXT("Reloaded player gets companion back"), ReloadDrone))
		{
			TestEqual(TEXT("Reloaded companion has exact BuildCode"), ReloadDrone->GetBuildCode(), MoteCode);
		}
	}

	// Equipping a non-drone device (laterne) stows/despawns the companion drone.
	const int64 LanternId = Inv->ServerGrantItem(FName(TEXT("laterne")), 1, 0, 1, false);
	TestEqual(TEXT("Equip lantern into Device slot"),
		static_cast<uint8>(Inv->RequestEquipItem(LanternId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 13.0);
	TestNull(TEXT("Companion despawned when non-drone device equipped"), Rig.DroneSys->FindCompanionForCharacter(Char));

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 3. Peer visibility, max 1 real light, shoulder sightline clearance, death parking & stand-up
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDronePeerLightAndDeathTest,
	"Outpost.Drones.PeerVisibilityLightSightlineAndDeathParking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDronePeerLightAndDeathTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DronePeerDeathWorld"), true)))
	{
		return false;
	}

	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	AOutpostCharacter* Char = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("mote_owner"), PS, Inv, false);
	if (!TestNotNull(TEXT("Owner spawned"), Char) || !TestNotNull(TEXT("Inventory spawned"), Inv))
	{
		Rig.Teardown();
		return false;
	}

	// Grant & equip Mote with F01 (long range) vs F03 (wide cone)
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 20, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 20, false);
	const FString MoteF01Code = TEXT("D01|back=A01;foot=B01;nose=F01");
	TestEqual(TEXT("Craft Mote F01"), static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), MoteF01Code, true, Inv->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));

	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 1.0);
	AOutpostCompanionDrone* ServerMote = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (!TestNotNull(TEXT("Server Mote spawned"), ServerMote))
	{
		Rig.Teardown();
		return false;
	}

	// Mote has strictly 1 real light; never more than 1.
	TestEqual(TEXT("Mote has exactly 1 real light"), ServerMote->GetRealLightCount(), 1);
	TestTrue(TEXT("Mote light is lit while owner stands"), ServerMote->IsRealLightCurrentlyLit());

	// Simulate another player's client receiving the replicated state -> sees exact same drone & light!
	FActorSpawnParameters PeerParams;
	PeerParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCompanionDrone* PeerProxy = Rig.World->SpawnActor<AOutpostCompanionDrone>(FVector::ZeroVector, FRotator::ZeroRotator, PeerParams);
	if (TestNotNull(TEXT("Peer proxy drone spawned"), PeerProxy))
	{
		PeerProxy->ApplyReplicatedStateForPeerTest(ServerMote->GetRepState());
		TestEqual(TEXT("Peer sees same PlanId"), PeerProxy->GetPlanId(), ServerMote->GetPlanId());
		TestEqual(TEXT("Peer sees same BuildCode"), PeerProxy->GetBuildCode(), ServerMote->GetBuildCode());
		TestEqual(TEXT("Peer sees same Behavior"), static_cast<uint8>(PeerProxy->GetBehavior()), static_cast<uint8>(ServerMote->GetBehavior()));
		TestEqual(TEXT("Peer sees same real light count (1)"), PeerProxy->GetRealLightCount(), 1);
		TestTrue(TEXT("Peer sees Mote light lit"), PeerProxy->IsRealLightCurrentlyLit());
		TestTrue(TEXT("Peer sees identical attenuation radius"),
			FMath::IsNearlyEqual(PeerProxy->GetRealLightAttenuationRadiusCm(), ServerMote->GetRealLightAttenuationRadiusCm(), 1.f));
	}

	// Verify shoulder hover stays strictly outside camera/aim sightline (both hipfire and aiming, small & large drones).
	{
		const FVector OwnerPos(0.f, 0.f, 100.f);
		const FVector CamHip = OwnerPos + FVector(-220.f, 0.f, 160.f);
		const FVector CamAim = OwnerPos + FVector(12.f, 0.f, 154.f);
		const FVector CamFwd(1.f, 0.f, 0.f);

		const FVector MoteHip = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, false, false, 24.f);
		const FVector MoteAim = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 24.f);
		const FVector WatchAim = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 186.f);

		TestTrue(TEXT("Mote hip hover outside camera sightline"), OutpostCompanionDroneRules::IsOutsideAimSightline(CamHip, CamFwd, MoteHip, 14.f));
		TestTrue(TEXT("Mote aim hover outside aim sightline"), OutpostCompanionDroneRules::IsOutsideAimSightline(CamAim, CamFwd, MoteAim, 14.f));
		TestTrue(TEXT("Watchbill aim hover outside aim sightline"), OutpostCompanionDroneRules::IsOutsideAimSightline(CamAim, CamFwd, WatchAim, 45.f));
	}

	// Death & Stand-Up: Mote parks while downed (light turns off), Rescue Drone stays completely separate, Mote resumes on stand-up!
	FOutpostDamageHitEntry FatalHit;
	FatalHit.AttackerTypeId = FName(TEXT("runner"));
	FatalHit.AttackId = FName(TEXT("bite"));
	FatalHit.Damage = 120.f;
	Rig.RescueSys->NotifyCharacterDowned(Char, FatalHit, {});
	TestTrue(TEXT("Character is downed"), Char->IsDowned());

	Rig.DroneSys->SyncAndStepAllForTest(0.5f, 2.0);
	TestTrue(TEXT("Companion drone parks when owner is downed"), ServerMote->IsParked());
	TestFalse(TEXT("Mote light turns off while parked"), ServerMote->IsRealLightCurrentlyLit());

	// Launch personal rescue drone independently -> companion stays parked and separate!
	TestTrue(TEXT("Rescue drone launches independently"), Rig.RescueSys->RequestSendDroneForCharacter(Char));
	TestNotNull(TEXT("Rescue drone exists separately"), Char->GetRescueRepState().ActiveDrone.Get());
	TestTrue(TEXT("Companion remains alive & parked during rescue"), IsValid(ServerMote) && ServerMote->IsParked());

	// Stand back up -> companion drone resumes hovering and lights up again!
	Rig.RescueSys->CompleteReviveOnServer(Char, Char->GetActorLocation(), true);
	TestTrue(TEXT("Character is standing alive again"), Char->IsAlive() && !Char->IsDowned());

	Rig.DroneSys->SyncAndStepAllForTest(0.5f, 3.0);
	TestFalse(TEXT("Companion resumes hovering after stand-up"), ServerMote->IsParked());
	TestEqual(TEXT("Companion state back to Hovering"), static_cast<uint8>(ServerMote->GetDroneState()), static_cast<uint8>(EOutpostCompanionDroneState::Hovering));
	TestTrue(TEXT("Mote light turns back on after stand-up"), ServerMote->IsRealLightCurrentlyLit());

	// Verify Gleaner and Watchbill spawn 0 real lights (never exceed 1 real light per drone).
	Inv->ServerUnlockDroneBlueprint(FName(TEXT("D12")));
	Inv->ServerGrantItem(FName(TEXT("munition")), 1, 0, 4, false);
	int64 WbId = 0;
	TestEqual(TEXT("Craft Watchbill"), static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D12")), FString(), false, Inv->GetTransactionSeq(), &WbId)), static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Inv->RequestEquipItem(WbId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq());
	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 4.0);
	AOutpostCompanionDrone* LiveWb = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (TestNotNull(TEXT("Watchbill active"), LiveWb))
	{
		TestEqual(TEXT("Watchbill has 0 real lights"), LiveWb->GetRealLightCount(), 0);
	}

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 4. D14 Gleaner: collects own nearby loot, NEVER touches another player's loot!
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneGleanerOwnershipTest,
	"Outpost.Drones.GleanerPersonalLootOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneGleanerOwnershipTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DroneGleanerWorld"), true)))
	{
		return false;
	}

	AOutpostPlayerState* PSA = nullptr;
	UOutpostInventoryComponent* InvA = nullptr;
	AOutpostCharacter* CharA = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("player_alpha"), PSA, InvA, false);

	AOutpostPlayerState* PSB = nullptr;
	UOutpostInventoryComponent* InvB = nullptr;
	AOutpostCharacter* CharB = Rig.SpawnPlayerWithInventory(FVector(150.f, 0.f, 100.f), TEXT("player_beta"), PSB, InvB, false);

	if (!TestNotNull(TEXT("PlayerA spawned"), CharA) || !TestNotNull(TEXT("PlayerB spawned"), CharB))
	{
		Rig.Teardown();
		return false;
	}

	// Unlock, craft & equip D14 Gleaner on PlayerA
	InvA->ServerUnlockDroneBlueprint(FName(TEXT("D14")));
	InvA->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 10, false);
	InvA->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 10, false);
	TestEqual(TEXT("Craft & equip D14 Gleaner"), static_cast<uint8>(InvA->RequestCraftDrone(FName(TEXT("D14")), FString(), true, InvA->GetTransactionSeq())), static_cast<uint8>(EOutpostInventoryOpResult::Success));

	const int32 BagCountBefore = InvA->GetBagItems().Num();

	// Spawn 3 personal loot drops:
	// 1. PlayerA's nearby drop (450 cm away) -> MUST be collected by Gleaner!
	const int64 OwnNearLoot = InvA->SpawnPersonalLoot(TEXT("player_alpha"), 3, 0.f, FVector(450.f, 0.f, 100.f), 101);
	// 2. PlayerA's far drop (3000 cm away, outside pickup radius) -> stays untouched!
	const int64 OwnFarLoot = InvA->SpawnPersonalLoot(TEXT("player_alpha"), 3, 0.f, FVector(3000.f, 0.f, 100.f), 102);
	// 3. PlayerB's very close drop (180 cm away, in PlayerB's inventory) -> MUST NEVER be stolen!
	const int64 OtherPlayerLoot = InvB->SpawnPersonalLoot(TEXT("player_beta"), 3, 0.f, FVector(180.f, 0.f, 100.f), 103);

	TestTrue(TEXT("OwnNearLoot spawned"), OwnNearLoot > 0);
	TestTrue(TEXT("OwnFarLoot spawned"), OwnFarLoot > 0);
	TestTrue(TEXT("OtherPlayerLoot spawned"), OtherPlayerLoot > 0);

	// Step Gleaner several times on server
	for (int32 Step = 1; Step <= 4; ++Step)
	{
		Rig.DroneSys->SyncAndStepAllForTest(0.1f, static_cast<double>(Step) * 1.2);
	}

	AOutpostCompanionDrone* Gleaner = Rig.DroneSys->FindCompanionForCharacter(CharA);
	if (TestNotNull(TEXT("Gleaner active"), Gleaner))
	{
		TestEqual(TEXT("Gleaner has 0 real lights"), Gleaner->GetRealLightCount(), 0);
		TestEqual(TEXT("Gleaner collected exactly 1 own nearby drop"), Gleaner->GetGleanerPickupsForTest(), 1);
	}

	TestEqual(TEXT("PlayerA bag grew by 1 collected item"), InvA->GetBagItems().Num(), BagCountBefore + 1);
	TestEqual(TEXT("PlayerA still has 1 far drop remaining"), InvA->GetPersonalLootDrops().Num(), 1);
	if (InvA->GetPersonalLootDrops().Num() == 1)
	{
		TestEqual(TEXT("Remaining drop is the far one"), InvA->GetPersonalLootDrops()[0].LootId, OwnFarLoot);
	}

	// PlayerB's personal loot MUST remain completely untouched!
	TestEqual(TEXT("PlayerB personal loot untouched"), InvB->GetPersonalLootDrops().Num(), 1);
	// Even a direct drone claim attempt by PlayerA against PlayerB's inventory MUST fail with LootNotOwnedByPlayer!
	TestEqual(TEXT("Direct cross-player drone loot claim rejected"),
		static_cast<uint8>(InvB->ServerClaimPersonalLootByDrone(OtherPlayerLoot, TEXT("player_alpha"), 2000.f)),
		static_cast<uint8>(EOutpostInventoryOpResult::LootNotOwnedByPlayer));
	TestEqual(TEXT("PlayerB loot still present after rejected attempt"), InvB->GetPersonalLootDrops().Num(), 1);

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 5. D12 Watchbill: shoots ONLY enemies the owner is already fighting!
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneWatchbillTargetGuardTest,
	"Outpost.Drones.WatchbillEngagedTargetOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneWatchbillTargetGuardTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DroneWatchbillWorld"), true)))
	{
		return false;
	}

	AOutpostPlayerState* OwnerPS = nullptr;
	UOutpostInventoryComponent* OwnerInv = nullptr;
	AOutpostCharacter* OwnerChar = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("wb_owner"), OwnerPS, OwnerInv, false);

	AOutpostPlayerState* OtherPS = nullptr;
	UOutpostInventoryComponent* OtherInv = nullptr;
	AOutpostCharacter* OtherChar = Rig.SpawnPlayerWithInventory(FVector(0.f, 300.f, 100.f), TEXT("wb_other"), OtherPS, OtherInv, false);

	if (!TestNotNull(TEXT("OwnerChar spawned"), OwnerChar) || !TestNotNull(TEXT("OtherChar spawned"), OtherChar))
	{
		Rig.Teardown();
		return false;
	}

	// Unlock, craft & equip D12 Watchbill on OwnerChar
	OwnerInv->ServerUnlockDroneBlueprint(FName(TEXT("D12")));
	OwnerInv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 12, false);
	OwnerInv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 12, false);
	OwnerInv->ServerGrantItem(FName(TEXT("munition")), 1, 0, 4, false);
	TestEqual(TEXT("Craft & equip D12 Watchbill"),
		static_cast<uint8>(OwnerInv->RequestCraftDrone(FName(TEXT("D12")), TEXT("D12|back=A07;belly=W05;drive=R01;nose=F07"), true, OwnerInv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));

	// Spawn 3 awake enemies within Watchbill range
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* EnemyUnengaged = Rig.World->SpawnActor<AOutpostEnemy>(FVector(500.f, 0.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	AOutpostEnemy* EnemyOtherOnly = Rig.World->SpawnActor<AOutpostEnemy>(FVector(550.f, 250.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	AOutpostEnemy* EnemyEngaged = Rig.World->SpawnActor<AOutpostEnemy>(FVector(650.f, -150.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (!TestNotNull(TEXT("EnemyUnengaged"), EnemyUnengaged)
		|| !TestNotNull(TEXT("EnemyOtherOnly"), EnemyOtherOnly)
		|| !TestNotNull(TEXT("EnemyEngaged"), EnemyEngaged))
	{
		Rig.Teardown();
		return false;
	}

	EnemyUnengaged->Activate(0, FVector(500.f, 0.f, 100.f));
	EnemyOtherOnly->Activate(0, FVector(550.f, 250.f, 100.f));
	EnemyEngaged->Activate(0, FVector(650.f, -150.f, 100.f));
	EnemyUnengaged->ApplyStatOverrides(300.f, 1.f, 0.f, 10.f, 150.f);
	EnemyOtherOnly->ApplyStatOverrides(300.f, 1.f, 0.f, 10.f, 150.f);
	EnemyEngaged->ApplyStatOverrides(300.f, 1.f, 0.f, 10.f, 150.f);

	// Step Watchbill BEFORE owner engages anyone -> MUST NOT fire!
	for (int32 i = 1; i <= 3; ++i)
	{
		Rig.DroneSys->SyncAndStepAllForTest(0.1f, static_cast<double>(i));
	}
	AOutpostCompanionDrone* Watchbill = Rig.DroneSys->FindCompanionForCharacter(OwnerChar);
	if (!TestNotNull(TEXT("Watchbill spawned"), Watchbill))
	{
		Rig.Teardown();
		return false;
	}
	TestEqual(TEXT("Watchbill fires 0 shots at unengaged enemies"), Watchbill->GetWatchbillShotsFiredForTest(), 0);
	TestEqual(TEXT("Unengaged enemy still at full HP"), EnemyUnengaged->GetHealth(), 300.f);

	// Another player damages EnemyOtherOnly -> Watchbill STILL must not shoot it!
	EnemyOtherOnly->ApplyHit(AOutpostEnemy::BodyPart, 20.f, FVector::ForwardVector, 0.f, OtherChar, 0);
	TestFalse(TEXT("Owner has not damaged EnemyOtherOnly"), EnemyOtherOnly->HasDamageContributionFrom(OwnerChar));
	TestTrue(TEXT("OtherChar has damaged EnemyOtherOnly"), EnemyOtherOnly->HasDamageContributionFrom(OtherChar));
	Rig.DroneSys->SyncAndStepAllForTest(0.1f, 5.0);
	TestEqual(TEXT("Watchbill still fires 0 shots when only another player engaged"), Watchbill->GetWatchbillShotsFiredForTest(), 0);
	TestEqual(TEXT("EnemyOtherOnly HP untouched by Watchbill"), EnemyOtherOnly->GetHealth(), 280.f);

	// Now OwnerChar engages EnemyEngaged -> Watchbill MUST fire ONLY at EnemyEngaged!
	EnemyEngaged->ApplyHit(AOutpostEnemy::BodyPart, 25.f, FVector::ForwardVector, 0.f, OwnerChar, 0);
	TestTrue(TEXT("Owner has damaged EnemyEngaged"), EnemyEngaged->HasDamageContributionFrom(OwnerChar));
	const float HpBeforeWatchbill = EnemyEngaged->GetHealth();

	Rig.DroneSys->SyncAndStepAllForTest(0.1f, 6.0);
	TestEqual(TEXT("Watchbill fired 1 shot at engaged target"), Watchbill->GetWatchbillShotsFiredForTest(), 1);
	TestEqual(TEXT("Watchbill targeted EnemyEngaged"), Watchbill->GetLastWatchbillTargetForTest(), EnemyEngaged);
	TestTrue(TEXT("EnemyEngaged lost HP from Watchbill shot"), EnemyEngaged->GetHealth() < HpBeforeWatchbill);
	TestEqual(TEXT("EnemyUnengaged still at full HP"), EnemyUnengaged->GetHealth(), 300.f);
	TestEqual(TEXT("EnemyOtherOnly still untouched by Watchbill"), EnemyOtherOnly->GetHealth(), 280.f);

	// When OwnerChar goes down, Watchbill parks and stops firing!
	FOutpostDamageHitEntry FatalHit;
	FatalHit.AttackerTypeId = FName(TEXT("runner"));
	FatalHit.AttackId = FName(TEXT("bite"));
	FatalHit.Damage = 150.f;
	Rig.RescueSys->NotifyCharacterDowned(OwnerChar, FatalHit, {});
	const float HpWhenDowned = EnemyEngaged->GetHealth();
	Rig.DroneSys->SyncAndStepAllForTest(0.1f, 8.0);
	TestTrue(TEXT("Watchbill parked while owner downed"), Watchbill->IsParked());
	TestEqual(TEXT("Watchbill fires no shots while parked"), Watchbill->GetWatchbillShotsFiredForTest(), 1);
	TestEqual(TEXT("EnemyEngaged took no damage while owner downed"), EnemyEngaged->GetHealth(), HpWhenDowned);

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 6. Drone Workbench UI config, localization, preview orbit, filter & readiness rules
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneBenchUiTest,
	"Outpost.Drones.WorkbenchUiConfigAndReadiness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneBenchUiTest::RunTest(const FString&)
{
	const FString JsonPath = FPaths::ProjectContentDir() / TEXT("Data/drone_bench_ui.json");
	FString JsonText;
	if (!TestTrue(TEXT("drone_bench_ui.json readable"), FFileHelper::LoadFileToString(JsonText, *JsonPath)))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!TestTrue(TEXT("drone_bench_ui.json valid JSON"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}
	FString NullPath;
	TestFalse(FString::Printf(TEXT("drone_bench_ui.json has no null values (%s)"), *NullPath),
		FindNullDroneJson(MakeShared<FJsonValueObject>(Root), FString(), NullPath));

	FOutpostDroneBenchUiConfig Cfg;
	FText FailReason;
	TArray<FJsonImportDiagnostic> Diags;
	const bool bStrictOk = FJsonObjectConverter::JsonObjectToUStruct(
		Root.ToSharedRef(), &Cfg, 0, 0, true, &FailReason, nullptr, &Diags,
		EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
	TestTrue(FString::Printf(TEXT("drone_bench_ui.json strict parse ok (%s)"), *FailReason.ToString()), bStrictOk);
	TestEqual(TEXT("drone_bench_ui.json zero unknown keys"), Diags.Num(), 0);

	// Verify stage background image exists and is not a Git LFS pointer (no locked prototype art referenced).
	const FString BgPath = FPaths::ProjectContentDir() / Cfg.StageBackgroundImage;
	TArray<uint8> Bytes;
	if (TestTrue(TEXT("Stage background file readable"), FFileHelper::LoadFileToArray(Bytes, *BgPath)))
	{
		static const char LfsPrefix[] = "version https://git-lfs.github.com/spec/v1";
		const bool bIsLfs = Bytes.Num() >= static_cast<int32>(sizeof(LfsPrefix) - 1)
			&& FMemory::Memcmp(Bytes.GetData(), LfsPrefix, sizeof(LfsPrefix) - 1) == 0;
		TestFalse(TEXT("Stage background is real image, not LFS pointer"), bIsLfs);
		TestFalse(TEXT("Stage background does not reference locked ansehen/teile art"),
			Cfg.StageBackgroundImage.Contains(TEXT("ansehen/teile"), ESearchCase::IgnoreCase));
	}

	// Verify workbench subsystem state: blueprint selection, part swap, orbit/zoom, filter and readiness checks.
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig for workbench"), Rig.Setup(TEXT("DroneBenchWorld"), false)))
	{
		return false;
	}

	UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(Rig.GI);
	if (!TestNotNull(TEXT("UOutpostDroneBenchSubsystem present"), Bench))
	{
		Rig.Teardown();
		return false;
	}

	TestEqual(TEXT("Filter All returns 30 blueprints"),
		OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, nullptr, EOutpostDroneBenchFilter::All).Num(), 30);
	TestEqual(TEXT("Filter Unlocked defaults to 1 (D01)"),
		OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, nullptr, EOutpostDroneBenchFilter::Unlocked).Num(), 1);

	TestTrue(TEXT("Select D12 Watchbill"), Bench->SelectBlueprint(FName(TEXT("D12"))));
	TestEqual(TEXT("Selected plan is D12"), Bench->GetSelectedPlanId(), FName(TEXT("D12")));
	TestEqual(TEXT("Watchbill has 4 swap slots"), Bench->GetSelectedParts().Num(), 4);
	TestTrue(TEXT("Swap Watchbill weapon slot to W05"), Bench->SelectPartForSlot(FName(TEXT("belly")), FName(TEXT("W05"))));

	Bench->SetOrbitAndZoom(45.f, -20.f, 1.5f);
	TestEqual(TEXT("Preview yaw updated"), Bench->GetPreviewYawDegrees(), 45.f);
	TestEqual(TEXT("Preview pitch updated"), Bench->GetPreviewPitchDegrees(), -20.f);
	TestEqual(TEXT("Preview zoom updated"), Bench->GetPreviewZoom(), 1.5f);

	// Readiness without installed 3D model package blocks building with clear reason.
	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	Rig.SpawnPlayerWithInventory(FVector::ZeroVector, TEXT("bench_tester"), PS, Inv, false);
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 10, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 10, false);

	const FOutpostDroneCraftReadiness BlockedNoModel = OutpostDroneBenchRules::EvaluateCraftReadiness(
		*Rig.DroneDb, Inv, FName(TEXT("D01")), OutpostDroneRules::BuildDefaultSelections(*Rig.DroneDb->FindBlueprint(FName(TEXT("D01")))));
	TestFalse(TEXT("Without installed model, D01 is not buildable"), BlockedNoModel.bCanBuild);
	TestFalse(TEXT("bModelAvailable is false"), BlockedNoModel.bModelAvailable);
	TestTrue(TEXT("bBlueprintUnlocked is true"), BlockedNoModel.bBlueprintUnlocked);
	TestTrue(TEXT("bHasMaterials is true"), BlockedNoModel.bHasMaterials);

	// Once model is available, readiness flips to bCanBuild == true.
	Rig.DroneDb->SetAllowUnimportedModelsForTests(true);
	const FOutpostDroneCraftReadiness ReadyWithModel = OutpostDroneBenchRules::EvaluateCraftReadiness(
		*Rig.DroneDb, Inv, FName(TEXT("D01")), OutpostDroneRules::BuildDefaultSelections(*Rig.DroneDb->FindBlueprint(FName(TEXT("D01")))));
	TestTrue(TEXT("With model available and materials present, D01 is ready to build"), ReadyWithModel.bCanBuild);

	Rig.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
