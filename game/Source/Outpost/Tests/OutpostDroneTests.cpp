#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
#include "OutpostConversationUi.h"
#include "OutpostData.h"
#include "OutpostDeathUi.h"
#include "OutpostDroneBench.h"
#include "OutpostDroneData.h"
#include "OutpostEndingUi.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "OutpostGameMode.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostMenu.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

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

			if (UOutpostMenuSubsystem* Menu = GI->GetSubsystem<UOutpostMenuSubsystem>())
			{
				Menu->SetForceAutoOpenMainMenuForTests(false);
				Menu->CloseMenu();
			}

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
				DroneDb->SetAllowUnmodeledSwapPartsForTests(bAllowUnimportedModels);
			}
			DroneSys = World->GetSubsystem<UOutpostCompanionDroneSubsystem>();
			RescueSys = World->GetSubsystem<UOutpostRescueSubsystem>();

			return ItemDb != nullptr && ItemDb->IsLoaded()
				&& DroneDb != nullptr && DroneDb->IsLoaded()
				&& DroneSys != nullptr;
		}

		AOutpostNpc* SpawnBodkinAt(const FVector& Location)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AOutpostNpc* Bodkin = World->SpawnActor<AOutpostNpc>(Location, FRotator::ZeroRotator, Params);
			if (Bodkin)
			{
				FOutpostNpcDef BodkinDef;
				BodkinDef.Id = FName(TEXT("bodkin"));
				BodkinDef.DisplayName = TEXT("Bodkin");
				Bodkin->InitializeWorker(BodkinDef, nullptr);
				Bodkin->SetActorLocation(Location);
			}
			return Bodkin;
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
		Rig.SpawnBodkinAt(FVector(60.f, 0.f, 0.f));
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
	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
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
	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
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

	// Verify shoulder hover stays on LEFT side and strictly outside real OutpostCharacter right-shoulder camera sightline.
	{
		const FVector OwnerPos(0.f, 0.f, 100.f);
		FVector CamHip = FVector::ZeroVector, FwdHip = FVector::ForwardVector;
		FVector CamAim = FVector::ZeroVector, FwdAim = FVector::ForwardVector;
		float HipFov = 90.f, AimFov = 62.f;
		OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, 0.f, 0.f, false, false, -1.f, CamHip, FwdHip, HipFov);
		OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, 0.f, 0.f, true, false, -1.f, CamAim, FwdAim, AimFov);

		const FVector MoteHip = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, false, false, 24.f);
		const FVector MoteAim = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 24.f);
		const FVector WatchAim = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 186.f);

		TestTrue(TEXT("Mote hip hover is on LEFT side of player (opposite right-shoulder camera)"), MoteHip.Y < OwnerPos.Y - 30.f);
		TestTrue(TEXT("Mote hip hover outside real OutpostCharacter camera sightline"),
			OutpostCompanionDroneRules::IsOutsideAimSightline(CamHip, FwdHip, MoteHip, 18.f, 22.f, false));
		TestTrue(TEXT("Mote aim hover retreats behind real OutpostCharacter camera plane"),
			OutpostCompanionDroneRules::IsOutsideAimSightline(CamAim, FwdAim, MoteAim, 18.f, 22.f, true));
		TestTrue(TEXT("Watchbill aim hover retreats fully behind real OutpostCharacter camera plane"),
			OutpostCompanionDroneRules::IsOutsideAimSightline(CamAim, FwdAim, WatchAim, 98.f, 22.f, true));
	}

	// Death & Stand-Up: Mote parks while downed (light turns off), Rescue Drone stays completely separate, Mote resumes on stand-up!
	FOutpostDamageHitEntry FatalHit;
	FatalHit.AttackerTypeId = FName(TEXT("runner"));
	FatalHit.AttackId = FName(TEXT("bite"));
	FatalHit.DamageAmount = 120.f;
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
	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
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
	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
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
	FatalHit.DamageAmount = 150.f;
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

	// Verify no forbidden shipping UI strings ("NO 3D", "LOCK", "All (30)", missing-model notices) in drone_bench_ui.json.
	TestFalse(TEXT("drone_bench_ui.json has no 'All (30)'"), JsonText.Contains(TEXT("All (30)"), ESearchCase::IgnoreCase));
	TestFalse(TEXT("drone_bench_ui.json has no 'NO 3D'"), JsonText.Contains(TEXT("NO 3D"), ESearchCase::IgnoreCase));
	TestFalse(TEXT("drone_bench_ui.json has no '3D model' text"), JsonText.Contains(TEXT("3D model"), ESearchCase::IgnoreCase));
	TestFalse(TEXT("drone_bench_ui.json has no '3D-Modell' text"), JsonText.Contains(TEXT("3D-Modell"), ESearchCase::IgnoreCase));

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

	// Verify workbench subsystem state: strict model-only filtering in live/shipping mode + non-shipping dev catalog.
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
	Bench->SetShowFullDevCatalogForTests(false);

	// 1. With ZERO installed models, the workbench MUST NOT appear at all in the finished game!
	TestFalse(TEXT("With 0 models installed, workbench is unavailable"), OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*Rig.DroneDb, false));
	TestEqual(TEXT("Filter All (live mode) returns 0 when 0 models exist"),
		OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, nullptr, EOutpostDroneBenchFilter::All, false).Num(), 0);
	Bench->OpenBench();
	TestFalse(TEXT("OpenBench refuses to open when 0 models exist"), Bench->IsBenchOpen());

	// Non-shipping dev catalog still allows viewing all 30 plans when explicitly enabled.
	TestEqual(TEXT("Dev catalog Filter All returns 30 blueprints"),
		OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, nullptr, EOutpostDroneBenchFilter::All, true).Num(), 30);

	// 2. Simulate ONLY D01 Mote and D12 Watchbill having installed 3D models, and ONLY F03 as an extra modeled nose variant on D01.
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({ FName(TEXT("D01")), FName(TEXT("D12")) });
	Rig.DroneDb->SetSimulatedInstalledPartModelsForTests(FName(TEXT("D01")), { FName(TEXT("F03")) });

	TestTrue(TEXT("Workbench available once at least one model exists"), OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*Rig.DroneDb, false));
	const TArray<FName> LiveList = OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, nullptr, EOutpostDroneBenchFilter::All, false);
	TestEqual(TEXT("Live workbench shows ONLY the 2 modeled blueprints"), LiveList.Num(), 2);
	TestTrue(TEXT("D01 Mote visible"), LiveList.Contains(FName(TEXT("D01"))));
	TestTrue(TEXT("D12 Watchbill (locked, modeled) visible"), LiveList.Contains(FName(TEXT("D12"))));
	TestFalse(TEXT("D14 Gleaner (no model) hidden"), LiveList.Contains(FName(TEXT("D14"))));

	// Locked D12 with model displays its concrete unlock location (H7 / Great Wave) instead of a generic LOCK code.
	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 0.f));
	Rig.SpawnPlayerWithInventory(FVector::ZeroVector, TEXT("bench_tester"), PS, Inv, false);
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 20, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 20, false);

	const FOutpostDroneBlueprintDef* BpMote = Rig.DroneDb->FindBlueprint(FName(TEXT("D01")));
	const FOutpostDroneBlueprintDef* BpWatchbill = Rig.DroneDb->FindBlueprint(FName(TEXT("D12")));
	if (TestNotNull(TEXT("D01 blueprint"), BpMote) && TestNotNull(TEXT("D12 blueprint"), BpWatchbill))
	{
		const FOutpostDroneCraftReadiness LockedWb = OutpostDroneBenchRules::EvaluateCraftReadiness(
			*Rig.DroneDb, Inv, FName(TEXT("D12")), OutpostDroneRules::BuildDefaultSelections(*BpWatchbill));
		TestFalse(TEXT("Locked D12 cannot be built yet"), LockedWb.bCanBuild);
		TestTrue(TEXT("D12 unlock hint names Great Wave / H7 (EN)"), LockedWb.BlockedReasonEn.Contains(TEXT("H7")));
		TestTrue(TEXT("D12 unlock hint names Große Welle / H7 (DE)"), LockedWb.BlockedReasonDe.Contains(TEXT("H7")));

		// 3. Swap parts filtering: D01 nose offers ONLY F01 (base) and F03 (modeled) — NEVER unmodeled F09!
		const TArray<FName> NoseParts = OutpostDroneRules::GetAvailableSwapPartsForSlot(*Rig.DroneDb, *BpMote, FName(TEXT("nose")), false);
		TestEqual(TEXT("D01 nose offers only 2 modeled parts"), NoseParts.Num(), 2);
		TestTrue(TEXT("F01 base part offered"), NoseParts.Contains(FName(TEXT("F01"))));
		TestTrue(TEXT("F03 modeled variant offered"), NoseParts.Contains(FName(TEXT("F03"))));
		TestFalse(TEXT("F09 unmodeled variant NOT offered"), NoseParts.Contains(FName(TEXT("F09"))));

		TestTrue(TEXT("Select D01 Mote in bench"), Bench->SelectBlueprint(FName(TEXT("D01"))));
		TestTrue(TEXT("Modeled F03 selectable on bench"), Bench->SelectPartForSlot(FName(TEXT("nose")), FName(TEXT("F03"))));
		TestFalse(TEXT("Unmodeled F09 rejected on bench"), Bench->SelectPartForSlot(FName(TEXT("nose")), FName(TEXT("F09"))));

		// Server also rejects crafting with an unmodeled swap part (F09), while accepting modeled F03!
		TestEqual(TEXT("Server rejects unmodeled swap part F09"),
			static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), TEXT("D01|back=A01;foot=B01;nose=F09"), false, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::DroneModelMissing));
		TestEqual(TEXT("Server accepts modeled swap part F03"),
			static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), TEXT("D01|back=A01;foot=B01;nose=F03"), false, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
	}

	Bench->SetOrbitAndZoom(45.f, -20.f, 1.5f);
	TestEqual(TEXT("Preview yaw updated"), Bench->GetPreviewYawDegrees(), 45.f);
	TestEqual(TEXT("Preview pitch updated"), Bench->GetPreviewPitchDegrees(), -20.f);
	TestEqual(TEXT("Preview zoom updated"), Bench->GetPreviewZoom(), 1.5f);

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 7. Multiplayer & solo interact priority: quests and conversations beat the drone workbench
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneInteractPriorityTest,
	"Outpost.Drones.InteractPriorityQuestsAndCoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneInteractPriorityTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig for interact priority"), Rig.Setup(TEXT("DroneInteractPriorityWorld"), false)))
	{
		return false;
	}

	// Simulate at least one drone model available so the workbench is active.
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({ FName(TEXT("D01")) });
	UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(Rig.GI);
	if (Bench)
	{
		Bench->SetShowFullDevCatalogForTests(false);
	}

	// Spawn player controller (with UOutpostQuestControllerComponent) + pawn right at h1_take_rifle (-3800, -21200, 800)
	// AND place Bodkin right next to the same spot to test strict quest/conversation priority over the workbench!
	const FVector QuestSpot(-3800.f, -21200.f, 800.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AOutpostPlayerController* PC = Rig.World->SpawnActor<AOutpostPlayerController>(QuestSpot, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* PS = Rig.World->SpawnActor<AOutpostPlayerState>(QuestSpot, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = Rig.World->SpawnActor<AOutpostCharacter>(QuestSpot, FRotator::ZeroRotator, Params);
	AOutpostNpc* Bodkin = Rig.World->SpawnActor<AOutpostNpc>(QuestSpot + FVector(80.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("AOutpostPlayerController"), PC)
		|| !TestNotNull(TEXT("AOutpostPlayerState"), PS)
		|| !TestNotNull(TEXT("AOutpostCharacter"), Char)
		|| !TestNotNull(TEXT("Bodkin NPC"), Bodkin))
	{
		Rig.Teardown();
		return false;
	}

	PC->PlayerState = PS;
	Char->SetPlayerState(PS);
	PC->Possess(Char);
	PS->GetInventory()->InitializeLoadout(TEXT("coop_priority_player"), false);

	FOutpostNpcDef BodkinDef;
	BodkinDef.Id = FName(TEXT("bodkin"));
	BodkinDef.DisplayName = TEXT("Bodkin");
	Bodkin->InitializeWorker(BodkinDef, nullptr);
	Bodkin->SetActorLocation(QuestSpot + FVector(80.f, 0.f, 0.f));

	TestTrue(TEXT("Player is within workbench range of Bodkin"), OutpostDroneBenchRules::IsNearDroneWorkbench(Rig.World, Char->GetActorLocation()));

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Rig.World);
	UOutpostQuestControllerComponent* QuestCtrl = PC->GetQuestControllerComponent();
	if (!TestNotNull(TEXT("QuestSubsystem"), QuestSys) || !TestNotNull(TEXT("QuestControllerComponent"), QuestCtrl))
	{
		Rig.Teardown();
		return false;
	}

	const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
	QuestSys->RegisterOrRestorePlayer(PlayerKey, 0);

	// 1. Active quest objective (h1_take_rifle) at same spot as Bodkin: quest MUST take priority over workbench!
	const bool bFirstInteract = QuestCtrl->ExecuteInteractOnServer();
	TestTrue(TEXT("First E press near Bodkin triggers the active quest objective"), bFirstInteract);
	TestFalse(TEXT("Workbench was NOT opened while quest objective took priority"), QuestCtrl->WasDroneWorkbenchOpenRequestedForTest());
	if (Bench)
	{
		TestFalse(TEXT("Workbench UI remains closed when quest takes priority"), Bench->IsBenchOpen());
	}

	// 2. Now h1_take_rifle is done (no quest interact at QuestSpot anymore): E near Bodkin falls through to the workbench!
	const bool bSecondInteract = QuestCtrl->ExecuteInteractOnServer();
	TestTrue(TEXT("Second E press near Bodkin (no quest/dialog) opens workbench"), bSecondInteract);
	TestTrue(TEXT("Server requested ClientOpenDroneWorkbench fallback"), QuestCtrl->WasDroneWorkbenchOpenRequestedForTest());
	if (Bench)
	{
		Bench->CloseBench();
	}

	// 3. When ZERO drone models are installed, E near Bodkin must NOT open the workbench!
	Rig.DroneDb->ClearSimulatedModelsForTests();
	const bool bNoModelInteract = QuestCtrl->ExecuteInteractOnServer();
	TestFalse(TEXT("With 0 drone models, E near Bodkin does not open workbench"), bNoModelInteract);
	TestFalse(TEXT("Workbench open not requested when 0 models exist"), QuestCtrl->WasDroneWorkbenchOpenRequestedForTest());

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 8. Story blueprint unlocks: Mote at Bodkin, Gleaner guaranteed from Porter, Watchbill after H7 + late-joiners
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneStoryUnlocksTest,
	"Outpost.Drones.StoryUnlocksPorterH7AndLateJoin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneStoryUnlocksTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig for story unlocks"), Rig.Setup(TEXT("DroneStoryUnlocksWorld"), true)))
	{
		return false;
	}

	AOutpostPlayerState* PSA = nullptr;
	UOutpostInventoryComponent* InvA = nullptr;
	AOutpostCharacter* CharA = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("story_player_a"), PSA, InvA, false);
	if (!TestNotNull(TEXT("CharA"), CharA) || !TestNotNull(TEXT("InvA"), InvA))
	{
		Rig.Teardown();
		return false;
	}

	// 1. Mote (D01) unlocked from the start; Gleaner (D14) and Watchbill (D12) start locked.
	TestTrue(TEXT("Mote D01 unlocked from the start"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
	TestFalse(TEXT("Gleaner D14 starts locked"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
	TestFalse(TEXT("Watchbill D12 starts locked"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));

	// 2. Defeating The Porter guarantees D14 Gleaner blueprint drop for participating player (strictly once).
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Porter = Rig.World->SpawnActor<AOutpostEnemy>(FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Spawned The Porter"), Porter))
	{
		Porter->Activate(0, FVector(400.f, 0.f, 100.f));
		Porter->SetQuestEnemyTag(FName(TEXT("Enemy.Miniboss.Porter")));
		Porter->ApplyStatOverrides(100.f, 1.9f, 0.f, 20.f, 200.f);
		const bool bKilled = Porter->ApplyHit(AOutpostEnemy::BodyPart, 150.f, FVector::ForwardVector, 0.f, CharA, 0);
		TestTrue(TEXT("The Porter defeated by Player A"), bKilled);
		TestTrue(TEXT("D14 Gleaner guaranteed unlocked on Porter death"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		TestFalse(TEXT("D12 Watchbill still locked before H7"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
	}

	// 3. Late-joining Player B joins after Porter (Vorposten state / SyncStoryBlueprintUnlocks): gets D14 once!
	AOutpostPlayerState* PSB = nullptr;
	UOutpostInventoryComponent* InvB = nullptr;
	AOutpostCharacter* CharB = Rig.SpawnPlayerWithInventory(FVector(120.f, 0.f, 100.f), TEXT("story_late_b"), PSB, InvB, false);
	if (TestNotNull(TEXT("CharB"), CharB) && TestNotNull(TEXT("InvB"), InvB))
	{
		TestFalse(TEXT("Late-joiner B starts without D14 before sync"), InvB->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		const int32 UnlockedB1 = OutpostDroneRules::SyncStoryBlueprintUnlocks(*InvB, true, false);
		TestEqual(TEXT("Late-joiner B gets exactly 1 new plan (D14)"), UnlockedB1, 1);
		TestTrue(TEXT("Late-joiner B now has D14 Gleaner"), InvB->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		TestFalse(TEXT("Late-joiner B does not have D12 before H7"), InvB->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
		// Idempotent: second sync adds 0 duplicates!
		TestEqual(TEXT("Second sync adds 0 duplicates for Player B"), OutpostDroneRules::SyncStoryBlueprintUnlocks(*InvB, true, false), 0);
		int32 D14Count = 0;
		for (FName Id : InvB->GetUnlockedDroneBlueprints())
		{
			if (Id == FName(TEXT("D14"))) { D14Count++; }
		}
		TestEqual(TEXT("D14 appears strictly once in UnlockedDroneBlueprints"), D14Count, 1);
	}

	// 4. After Great Wave H7: Player A gets D12 Watchbill, and late-joining Player C (joining past H7) gets BOTH D14 & D12 once!
	AOutpostPlayerState* PSC = nullptr;
	UOutpostInventoryComponent* InvC = nullptr;
	AOutpostCharacter* CharC = Rig.SpawnPlayerWithInventory(FVector(240.f, 0.f, 100.f), TEXT("story_late_c"), PSC, InvC, false);
	if (TestNotNull(TEXT("CharC"), CharC) && TestNotNull(TEXT("InvC"), InvC))
	{
		// Spawn AOutpostGameState so AOutpostScene::SetCourtyardStateOnServer updates live Fertig (post-H7) world state.
		FActorSpawnParameters GsParams;
		GsParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AOutpostGameState* GS = Rig.World->SpawnActor<AOutpostGameState>(FVector::ZeroVector, FRotator::ZeroRotator, GsParams))
		{
			Rig.World->SetGameState(GS);
		}
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Rig.World))
		{
			TestTrue(TEXT("CourtyardState set to Fertig (post-H7)"), AOutpostScene::SetCourtyardStateOnServer(Rig.World, EOutpostCourtyardState::Fertig));
			QuestSys->SyncPlayerWeaponUnlocks();
		}
		TestTrue(TEXT("Player A unlocked D12 Watchbill after H7"), InvA->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
		TestTrue(TEXT("Late-joiner C got D01 Mote"), InvC->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
		TestTrue(TEXT("Late-joiner C caught up to D14 Gleaner"), InvC->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		TestTrue(TEXT("Late-joiner C caught up to D12 Watchbill"), InvC->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
		TestEqual(TEXT("Post-H7 sync is idempotent for Player C"), OutpostDroneRules::SyncStoryBlueprintUnlocks(*InvC, true, true), 0);
	}

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 9. Real OutpostCharacter camera clearance: LEFT side, behind camera on aim,
//    first-person, steep pitch up/down, and tight rooms for Mote (24 cm) & Watchbill (186 cm)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneRealCameraClearanceTest,
	"Outpost.Drones.CameraClearanceRealOutpostCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneRealCameraClearanceTest::RunTest(const FString&)
{
	const FVector OwnerPos(1200.f, -400.f, 150.f);
	const float TestYaws[] = { 0.f, 135.f };
	const float DroneSizes[] = { 24.f, 186.f };

	for (float Yaw : TestYaws)
	{
		const FVector YawRight = FRotationMatrix(FRotator(0.f, Yaw, 0.f)).GetUnitAxis(EAxis::Y);
		for (float SizeCm : DroneSizes)
		{
			const float RadiusCm = FMath::Max(16.f, SizeCm * 0.52f);

			// 1. Third-person hipfire (Pitch = 0): strictly LEFT of player and outside right-shoulder camera sightline.
			{
				FVector CamLoc, CamFwd;
				float Fov = 90.f;
				OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, Yaw, 0.f, false, false, -1.f, CamLoc, CamFwd, Fov);
				const FVector DronePos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, Yaw, 0.f, false, false, SizeCm, false, -1.f);
				const float SideDot = FVector::DotProduct(DronePos - OwnerPos, YawRight);
				TestTrue(FString::Printf(TEXT("3P hip LEFT side (Yaw=%.0f Size=%.0f Side=%.1f)"), Yaw, SizeCm, SideDot), SideDot < -30.f);
				TestTrue(FString::Printf(TEXT("3P hip clear of camera sightline (Yaw=%.0f Size=%.0f)"), Yaw, SizeCm),
					OutpostCompanionDroneRules::IsOutsideAimSightline(CamLoc, CamFwd, DronePos, RadiusCm, 22.f, false));
			}

			// 2. Third-person aiming (AimArm = 165, AimFov = 62): full bounding sphere strictly behind camera plane!
			{
				FVector CamLoc, CamFwd;
				float Fov = 62.f;
				OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, Yaw, 0.f, true, false, -1.f, CamLoc, CamFwd, Fov);
				const FVector DronePos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, Yaw, 0.f, true, true, SizeCm, false, -1.f);
				const float SideDot = FVector::DotProduct(DronePos - OwnerPos, YawRight);
				TestTrue(FString::Printf(TEXT("3P aim LEFT side (Yaw=%.0f Size=%.0f)"), Yaw, SizeCm), SideDot < -30.f);
				TestTrue(FString::Printf(TEXT("3P aim strictly behind camera plane (Yaw=%.0f Size=%.0f)"), Yaw, SizeCm),
					OutpostCompanionDroneRules::IsOutsideAimSightline(CamLoc, CamFwd, DronePos, RadiusCm, 22.f, true));
			}

			// 3. First-person (hip & aim, Fov = 100): full bounding sphere strictly behind camera plane!
			for (bool bAim : { false, true })
			{
				FVector CamLoc, CamFwd;
				float Fov = 100.f;
				OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, Yaw, 0.f, bAim, true, 0.f, CamLoc, CamFwd, Fov);
				const FVector DronePos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, Yaw, 0.f, bAim, bAim, SizeCm, true, 0.f);
				TestTrue(FString::Printf(TEXT("1P strictly behind camera (Yaw=%.0f Size=%.0f Aim=%d)"), Yaw, SizeCm, bAim ? 1 : 0),
					OutpostCompanionDroneRules::IsOutsideAimSightline(CamLoc, CamFwd, DronePos, RadiusCm, 25.f, true));
			}

			// 4. Steep pitch up (+70 deg) and steep pitch down (-70 deg), hip & aim: strictly behind camera plane!
			for (float Pitch : { 70.f, -70.f })
			{
				for (bool bAim : { false, true })
				{
					FVector CamLoc, CamFwd;
					float Fov = 90.f;
					OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, Yaw, Pitch, bAim, false, -1.f, CamLoc, CamFwd, Fov);
					const FVector DronePos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, Yaw, Pitch, bAim, bAim, SizeCm, false, -1.f);
					TestTrue(FString::Printf(TEXT("Steep pitch %.0f clear (Yaw=%.0f Size=%.0f Aim=%d)"), Pitch, Yaw, SizeCm, bAim ? 1 : 0),
						OutpostCompanionDroneRules::IsOutsideAimSightline(CamLoc, CamFwd, DronePos, RadiusCm, 22.f, true));
				}
			}

			// 5. Tight room (spring arm clamped to 75 cm), hip & aim: strictly behind camera plane!
			for (bool bAim : { false, true })
			{
				FVector CamLoc, CamFwd;
				float Fov = 90.f;
				OutpostCompanionDroneRules::ComputeCharacterCameraPose(OwnerPos, Yaw, 0.f, bAim, false, 75.f, CamLoc, CamFwd, Fov);
				const FVector DronePos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, Yaw, 0.f, bAim, bAim, SizeCm, false, 75.f);
				TestTrue(FString::Printf(TEXT("Tight room arm=75cm behind camera (Yaw=%.0f Size=%.0f Aim=%d)"), Yaw, SizeCm, bAim ? 1 : 0),
					OutpostCompanionDroneRules::IsOutsideAimSightline(CamLoc, CamFwd, DronePos, RadiusCm, 22.f, true));
			}
		}
	}

	// Verify Watchbill (186 cm) retreats further back and higher than Mote (24 cm) when aiming.
	const FVector MoteAimPos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 24.f, false, -1.f);
	const FVector WatchAimPos = OutpostCompanionDroneRules::ComputeShoulderHoverLocation(OwnerPos, 0.f, 0.f, true, true, 186.f, false, -1.f);
	TestTrue(TEXT("Watchbill retreats further behind player than Mote when aiming"), WatchAimPos.X < MoteAimPos.X - 40.f);
	TestTrue(TEXT("Watchbill hovers higher than Mote when aiming"), WatchAimPos.Z > MoteAimPos.Z + 15.f);
	return true;
}

// ---------------------------------------------------------------------------
// 10. Watchbill kill awards soul to player's weapon (NOT 0) + 0.15 s scan throttle + pkg cache
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneWatchbillSoulAndThrottleTest,
	"Outpost.Drones.WatchbillWeaponSoulAndScanThrottle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneWatchbillSoulAndThrottleTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DroneSoulThrottleWorld"), true)))
	{
		return false;
	}

	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
	AOutpostPlayerState* OwnerPS = nullptr;
	UOutpostInventoryComponent* OwnerInv = nullptr;
	AOutpostCharacter* OwnerChar = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("soul_owner"), OwnerPS, OwnerInv, false);
	if (!TestNotNull(TEXT("OwnerChar"), OwnerChar) || !TestNotNull(TEXT("OwnerInv"), OwnerInv))
	{
		Rig.Teardown();
		return false;
	}

	// Pick an equipped player weapon (InstanceId > 0) to verify kill-soul attribution.
	const FOutpostItemInstance* PlayerWeapon = OwnerInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
	if (!PlayerWeapon)
	{
		PlayerWeapon = OwnerInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm);
	}
	if (!TestNotNull(TEXT("Starter player weapon equipped"), PlayerWeapon))
	{
		Rig.Teardown();
		return false;
	}
	const int64 PlayerWeaponId = PlayerWeapon->InstanceId;
	const int32 SoulBefore = PlayerWeapon->Soul;
	TestTrue(TEXT("Player weapon has positive InstanceId"), PlayerWeaponId > 0);

	// Craft & equip Watchbill.
	OwnerInv->ServerUnlockDroneBlueprint(FName(TEXT("D12")));
	OwnerInv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 12, false);
	OwnerInv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 12, false);
	OwnerInv->ServerGrantItem(FName(TEXT("munition")), 1, 0, 4, false);
	TestEqual(TEXT("Craft Watchbill"),
		static_cast<uint8>(OwnerInv->RequestCraftDrone(FName(TEXT("D12")), FString(), true, OwnerInv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));

	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 1.0);
	AOutpostCompanionDrone* Watchbill = Rig.DroneSys->FindCompanionForCharacter(OwnerChar);
	if (!TestNotNull(TEXT("Watchbill spawned"), Watchbill))
	{
		Rig.Teardown();
		return false;
	}

	// Verify 0.15 s scan throttle: 5 rapid frames within 0.08 s trigger at most 1 scan; stepping +0.20 s triggers next scan.
	const int32 ScansBefore = Watchbill->GetWatchbillScanCountForTest();
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.00);
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.02);
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.04);
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.06);
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.08);
	TestEqual(TEXT("Watchbill scans at most once inside 0.15 s window"), Watchbill->GetWatchbillScanCountForTest() - ScansBefore, 1);
	Rig.DroneSys->SyncAndStepAllForTest(0.02f, 2.20);
	TestEqual(TEXT("Watchbill performs next scan after >= 0.15 s"), Watchbill->GetWatchbillScanCountForTest() - ScansBefore, 2);

	// Verify DoesAssetPackageExistCached populates the cache once per path.
	Rig.DroneDb->ClearSimulatedModelsForTests();
	const bool bExistsA = Rig.DroneDb->DoesAssetPackageExistCached(TEXT("/Game/Drones/NonExistentTestAsset.NonExistentTestAsset"));
	const int32 CacheAfterFirst = Rig.DroneDb->GetPackageExistsCacheSizeForTests();
	const bool bExistsB = Rig.DroneDb->DoesAssetPackageExistCached(TEXT("/Game/Drones/NonExistentTestAsset.NonExistentTestAsset"));
	TestEqual(TEXT("Cached package existence result is consistent"), bExistsA, bExistsB);
	TestEqual(TEXT("Repeated lookup reuses cache entry without growth"), Rig.DroneDb->GetPackageExistsCacheSizeForTests(), CacheAfterFirst);
	TestTrue(TEXT("Cache holds entry"), CacheAfterFirst >= 1);

	// Spawn enemy: player deals small weapon hit (25 dmg, WeaponId > 0), Watchbill deals MUCH larger damage (WeaponId == 0) and kills!
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Target = Rig.World->SpawnActor<AOutpostEnemy>(FVector(550.f, 0.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Enemy spawned"), Target))
	{
		Target->Activate(0, FVector(550.f, 0.f, 100.f));
		Target->ApplyStatOverrides(120.f, 1.f, 0.f, 10.f, 150.f);
		// Player hits once with their actual weapon (25 dmg).
		Target->ApplyHit(AOutpostEnemy::BodyPart, 25.f, FVector::ForwardVector, 0.f, OwnerChar, PlayerWeaponId);
		TestTrue(TEXT("Enemy still alive after player hit"), Target->IsAlive());

		// Watchbill deals the remaining 95+ dmg and lands the killing blow with WeaponId == 0!
		double SimTime = 3.0;
		for (int32 Step = 0; Step < 20 && Target->IsAlive(); ++Step)
		{
			SimTime += 1.0;
			Rig.DroneSys->SyncAndStepAllForTest(0.1f, SimTime);
		}
		TestFalse(TEXT("Watchbill finished off the engaged enemy"), Target->IsAlive());

		// Verify the player's actual weapon received the kill soul (NOT lost to Watchbill's WeaponId == 0)!
		const FOutpostItemInstance* AfterWeapon = OwnerInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Main);
		if (!AfterWeapon || AfterWeapon->InstanceId != PlayerWeaponId)
		{
			AfterWeapon = OwnerInv->GetEquippedItem(EOutpostEquipSlot::WeaponSet1Sidearm);
		}
		if (TestNotNull(TEXT("Player weapon still equipped"), AfterWeapon))
		{
			TestTrue(FString::Printf(TEXT("Player weapon gained kill soul despite Watchbill dealing more damage (%d -> %d)"), SoulBefore, AfterWeapon->Soul),
				AfterWeapon->Soul > SoulBefore);
		}
	}

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 11. Craft security (far from workbench, downed, oversized/non-canonical build code),
//     legacy save without drone fields, and reconnect/respawn without duplicate drones
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneCraftSecurityLegacySaveAndReconnectTest,
	"Outpost.Drones.CraftSecurityLegacySaveAndReconnectDedup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneCraftSecurityLegacySaveAndReconnectTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DroneSecurityWorld"), true)))
	{
		return false;
	}

	// Place Bodkin at origin; spawn player FAR away (900 cm > 360 cm).
	Rig.SpawnBodkinAt(FVector(0.f, 0.f, 100.f));
	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	AOutpostCharacter* Char = Rig.SpawnPlayerWithInventory(FVector(900.f, 0.f, 100.f), TEXT("sec_player"), PS, Inv, false);
	if (!TestNotNull(TEXT("Char"), Char) || !TestNotNull(TEXT("Inv"), Inv))
	{
		Rig.Teardown();
		return false;
	}
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 20, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 20, false);

	// 1. Crafting far from workbench MUST fail with NotAtWorkbench and consume 0 materials.
	TestEqual(TEXT("Craft far from Bodkin rejected with NotAtWorkbench"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), FString(), true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::NotAtWorkbench));
	TestEqual(TEXT("Materials untouched after NotAtWorkbench"), Inv->CountBagSupplyByDefId(FName(TEXT("eisen"))), 20);

	// 2. Move right next to Bodkin, then down the player -> MUST fail with PlayerDead!
	Char->SetActorLocation(FVector(60.f, 0.f, 100.f));
	FOutpostDamageHitEntry FatalHit;
	FatalHit.AttackerTypeId = FName(TEXT("runner"));
	FatalHit.AttackId = FName(TEXT("bite"));
	FatalHit.DamageAmount = 150.f;
	Rig.RescueSys->NotifyCharacterDowned(Char, FatalHit, {});
	TestTrue(TEXT("Player is downed"), Char->IsDowned());
	TestEqual(TEXT("Craft while downed rejected with PlayerDead"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), FString(), true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::PlayerDead));
	TestEqual(TEXT("Materials untouched after PlayerDead"), Inv->CountBagSupplyByDefId(FName(TEXT("eisen"))), 20);

	// Revive player at workbench.
	Rig.RescueSys->CompleteReviveOnServer(Char, FVector(60.f, 0.f, 100.f), true);
	TestTrue(TEXT("Player standing alive again"), Char->IsAlive());

	// 3. Oversized BuildCode (> 256 chars) MUST be rejected with InvalidDroneConfiguration.
	const FString HugeCode = TEXT("D01|") + FString::ChrN(300, TEXT('x'));
	TestEqual(TEXT("Oversized BuildCode rejected"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), HugeCode, true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::InvalidDroneConfiguration));

	// 4. Non-canonical slot order is stored strictly canonically (sorted by slot id from validated blueprint slots).
	const FString UnsortedCode = TEXT("D01|foot=B04;nose=F03;back=A06");
	TestEqual(TEXT("Valid craft at workbench succeeds"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), UnsortedCode, true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* CraftedDev = Inv->GetEquippedItem(EOutpostEquipSlot::Device);
	if (TestNotNull(TEXT("Crafted drone equipped"), CraftedDev))
	{
		TestEqual(TEXT("Stored DroneBuildCode is strictly canonical"), CraftedDev->DroneBuildCode, FString(TEXT("D01|back=A06;foot=B04;nose=F03")));
	}

	// 5. Reconnect / Respawn dedup: spawn a second AOutpostCharacter with the SAME PlayerId while first drone exists ->
	//    strictly 1 AOutpostCompanionDrone remains in the world (no duplicate drones)!
	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 1.0);
	int32 DronesBeforeReconnect = 0;
	for (TActorIterator<AOutpostCompanionDrone> It(Rig.World); It; ++It)
	{
		if (IsValid(*It)) { DronesBeforeReconnect++; }
	}
	TestEqual(TEXT("Exactly 1 companion drone before reconnect"), DronesBeforeReconnect, 1);

	AOutpostCharacter* ReconnectChar = Rig.World->SpawnActor<AOutpostCharacter>(FVector(120.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Reconnect character spawned"), ReconnectChar))
	{
		ReconnectChar->SetPlayerState(PS);
		Char->Destroy();
		Rig.DroneSys->SyncAndStepAllForTest(0.05f, 2.0);
		int32 DronesAfterReconnect = 0;
		for (TActorIterator<AOutpostCompanionDrone> It(Rig.World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed()) { DronesAfterReconnect++; }
		}
		TestEqual(TEXT("Strictly 1 companion drone after reconnect (no duplicate)"), DronesAfterReconnect, 1);
		TestNotNull(TEXT("New character owns the single live companion"), Rig.DroneSys->FindCompanionForCharacter(ReconnectChar));
	}

	// 6. Legacy save without "drone" or "dronePlans" fields loads cleanly and auto-unlocks D01 Mote.
	{
		const FString RawSnap = Inv->ExportSnapshotJson();
		TSharedPtr<FJsonObject> SnapObj;
		const TSharedRef<TJsonReader<>> SnapReader = TJsonReaderFactory<>::Create(RawSnap);
		if (TestTrue(TEXT("Exported snapshot parseable"), FJsonSerializer::Deserialize(SnapReader, SnapObj) && SnapObj.IsValid()))
		{
			SnapObj->RemoveField(TEXT("dronePlans"));
			auto StripDroneField = [](const TArray<TSharedPtr<FJsonValue>>* Arr)
			{
				if (!Arr) { return; }
				for (const TSharedPtr<FJsonValue>& Val : *Arr)
				{
					if (TSharedPtr<FJsonObject> Obj = Val.IsValid() ? Val->AsObject() : nullptr)
					{
						Obj->RemoveField(TEXT("drone"));
						const TSharedPtr<FJsonObject>* ItemObjPtr = nullptr;
						if (Obj->TryGetObjectField(TEXT("item"), ItemObjPtr) && ItemObjPtr && ItemObjPtr->IsValid())
						{
							(*ItemObjPtr)->RemoveField(TEXT("drone"));
						}
					}
				}
			};
			const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
			if (SnapObj->TryGetArrayField(TEXT("bag"), BagArr)) { StripDroneField(BagArr); }
			const TArray<TSharedPtr<FJsonValue>>* EqArr = nullptr;
			if (SnapObj->TryGetArrayField(TEXT("eq"), EqArr)) { StripDroneField(EqArr); }

			FString LegacyJson;
			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&LegacyJson);
			FJsonSerializer::Serialize(SnapObj.ToSharedRef(), Writer);
			TestFalse(TEXT("Legacy JSON contains no dronePlans key"), LegacyJson.Contains(TEXT("\"dronePlans\"")));
			TestFalse(TEXT("Legacy JSON contains no drone key"), LegacyJson.Contains(TEXT("\"drone\"")));

			FOutpostEquipmentSave LegacyEq = Rig.SaveSys->GetEquipment();
			LegacyEq.InventorySnapshotJson = LegacyJson;
			TestTrue(TEXT("Legacy equipment snapshot saved"), Rig.SaveSys->SaveEquipment(LegacyEq));

			AOutpostPlayerState* LegacyPS = nullptr;
			UOutpostInventoryComponent* LegacyInv = nullptr;
			Rig.SpawnPlayerWithInventory(FVector(60.f, 60.f, 100.f), TEXT("legacy_player"), LegacyPS, LegacyInv, true);
			if (TestNotNull(TEXT("Legacy inventory loaded"), LegacyInv))
			{
				TestFalse(TEXT("Legacy save did not trigger corrupt fallback"), LegacyInv->DidCorruptProfileFallback());
				TestTrue(TEXT("Legacy save auto-unlocks default D01 Mote"), LegacyInv->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
				TestTrue(TEXT("Legacy save preserved bag items"), LegacyInv->GetBagItems().Num() > 0);
			}
		}
	}

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 12. Only functional drones offered (D02 hidden/blocked), UI auto-close + input rejection,
//     and swapped part meshes resolved on both workbench preview & peer companion drone
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDronePlayableUiAutoCloseAndSwappedPartsTest,
	"Outpost.Drones.PlayableFilterUiAutoCloseAndSwappedParts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDronePlayableUiAutoCloseAndSwappedPartsTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig"), Rig.Setup(TEXT("DronePlayableUiWorld"), false)))
	{
		return false;
	}

	UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(Rig.GI);
	UOutpostMenuSubsystem* Menu = Rig.GI->GetSubsystem<UOutpostMenuSubsystem>();
	if (!TestNotNull(TEXT("Bench subsystem"), Bench) || !TestNotNull(TEXT("Menu subsystem"), Menu))
	{
		Rig.Teardown();
		return false;
	}
	Bench->SetShowFullDevCatalogForTests(false);

	Rig.SpawnBodkinAt(FVector(60.f, 0.f, 100.f));
	AOutpostPlayerState* PS = nullptr;
	UOutpostInventoryComponent* Inv = nullptr;
	AOutpostCharacter* Char = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("ui_parts_player"), PS, Inv, false);
	if (!TestNotNull(TEXT("Char"), Char) || !TestNotNull(TEXT("Inv"), Inv))
	{
		Rig.Teardown();
		return false;
	}
	Inv->ServerGrantItem(FName(TEXT("eisen")), 1, 0, 20, false);
	Inv->ServerGrantItem(FName(TEXT("kupfer")), 1, 0, 20, false);
	Inv->ServerGrantItem(FName(TEXT("munition")), 1, 0, 6, false);

	// 1. Finding 5: D02 Telltale has a 3D model simulated, but bImplementedCompanion == false ->
	//    MUST stay hidden in live workbench and MUST be rejected on craft!
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({ FName(TEXT("D02")) });
	Inv->ServerUnlockDroneBlueprint(FName(TEXT("D02")));
	TestFalse(TEXT("Workbench unavailable when only unimplemented D02 has a model"),
		OutpostDroneBenchRules::IsWorkbenchAvailableInGame(*Rig.DroneDb, false));
	TestEqual(TEXT("FilterBlueprints hides unimplemented D02 even with model"),
		OutpostDroneBenchRules::FilterBlueprints(*Rig.DroneDb, Inv, EOutpostDroneBenchFilter::All, false).Num(), 0);
	TestEqual(TEXT("Server rejects crafting unimplemented D02 even with model"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D02")), FString(), true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::DroneModelMissing));

	// 2. Finding 6: Auto-close on Death, Dialogue, Ending & strict input rejection when closed/occluded.
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({ FName(TEXT("D01")), FName(TEXT("D12")) });
	Rig.DroneDb->SetSimulatedInstalledPartModelsForTests(FName(TEXT("D01")), { FName(TEXT("F03")) });
	Rig.DroneDb->SetSimulatedInstalledPartModelsForTests(FName(TEXT("D12")), { FName(TEXT("W05")) });

	// Closed bench rejects all key and analog inputs.
	TestFalse(TEXT("Closed bench rejects key input"), Bench->HandleKeyDownForKey(EKeys::Down));
	TestFalse(TEXT("Closed bench rejects analog input"), Bench->HandleAnalogForKey(EKeys::Gamepad_RightX, 0.9f));

	// Open bench -> accepts input.
	Bench->OpenBench(FName(TEXT("D01")));
	TestTrue(TEXT("Bench opens once functional modeled drone exists"), Bench->IsBenchOpen());
	TestTrue(TEXT("Open bench can receive input"), Bench->CanBenchReceiveInput());

	// Occluded by Pause Menu -> rejects all bench inputs!
	Menu->PushUiLayer(EOutpostUiLayer::MainOrEscapeMenu);
	TestFalse(TEXT("Occluded bench rejects key input"), Bench->HandleKeyDownForKey(EKeys::Down));
	TestFalse(TEXT("Occluded bench rejects analog input"), Bench->HandleAnalogForKey(EKeys::Gamepad_RightX, 0.9f));
	Menu->PopUiLayer(EOutpostUiLayer::MainOrEscapeMenu);

	// Death screen closes bench immediately!
	if (UOutpostDeathUiSubsystem* DeathUi = UOutpostDeathUiSubsystem::Get(Rig.GI))
	{
		FOutpostDeathUiState DownState;
		DownState.Phase = EOutpostDeathUiPhase::Downed;
		DeathUi->SetState(DownState);
		TestFalse(TEXT("DeathScreen auto-closes workbench"), Bench->IsBenchOpen());
		TestFalse(TEXT("Bench ignores input after DeathScreen auto-close"), Bench->HandleKeyDownForKey(EKeys::Down));
		DownState.Phase = EOutpostDeathUiPhase::None;
		DeathUi->SetState(DownState);
	}

	// Conversation closes bench immediately!
	Bench->OpenBench(FName(TEXT("D01")));
	TestTrue(TEXT("Bench re-opened before dialogue test"), Bench->IsBenchOpen());
	if (UOutpostConversationSubsystem* ConvUi = UOutpostConversationSubsystem::Get(Rig.GI))
	{
		FOutpostConversationScene Scene;
		Scene.SceneId = FName(TEXT("TestScene"));
		Scene.bAllowEarlyExit = true;
		FOutpostConversationLine Line;
		Line.SpeakerId = TEXT("bodkin");
		Line.TextEn = TEXT("Test line");
		Scene.Lines.Add(Line);
		ConvUi->StartConversation(Scene);
		TestFalse(TEXT("Conversation auto-closes workbench"), Bench->IsBenchOpen());
		ConvUi->AbortConversation(TEXT("TestCleanup"));
	}

	// Ending screen closes bench immediately!
	Bench->OpenBench(FName(TEXT("D01")));
	TestTrue(TEXT("Bench re-opened before ending test"), Bench->IsBenchOpen());
	if (UOutpostEndingSubsystem* EndingUi = UOutpostEndingSubsystem::Get(Rig.GI))
	{
		EndingUi->BeginRoofEnding(10.0, 1);
		TestFalse(TEXT("Ending screen auto-closes workbench"), Bench->IsBenchOpen());
		Menu->PopUiLayer(EOutpostUiLayer::EndingScreen);
	}

	// 3. Finding 7: Swapped parts visibly change resolved meshes in BOTH workbench preview AND peer-replicated companion drone!
	const FString SwappedMoteFace = TEXT("/Game/Drones/Mote/Parts/SK_MT_Face_F03.SK_MT_Face_F03");
	const FString SwappedWbWeapon = TEXT("/Game/Weapons/Watchbill/SK_WB_W05.SK_WB_W05");
	Rig.DroneDb->SetSimulatedVariantMeshPathForTests(FName(TEXT("D01")), FName(TEXT("F03")), SwappedMoteFace);
	Rig.DroneDb->SetSimulatedVariantMeshPathForTests(FName(TEXT("D12")), FName(TEXT("W05")), SwappedWbWeapon);

	Bench->OpenBench(FName(TEXT("D01")));
	TMap<FName, FString> PreviewParts;
	FString PreviewWeapon;
	TestTrue(TEXT("Preview resolves default Mote parts"), Bench->GetResolvedPreviewPartMeshesForTest(PreviewParts, PreviewWeapon));
	TestEqual(TEXT("Default Mote preview uses default Face mesh"),
		PreviewParts.FindRef(FName(TEXT("Face"))), FString(TEXT("/Game/Drones/Mote/Parts/SK_MT_Face_LOD0.SK_MT_Face_LOD0")));

	TestTrue(TEXT("Swap Mote nose to F03 on workbench"), Bench->SelectPartForSlot(FName(TEXT("nose")), FName(TEXT("F03"))));
	TestTrue(TEXT("Preview updates resolved parts after swap"), Bench->GetResolvedPreviewPartMeshesForTest(PreviewParts, PreviewWeapon));
	TestEqual(TEXT("Swapped Mote preview uses F03 Face mesh"), PreviewParts.FindRef(FName(TEXT("Face"))), SwappedMoteFace);

	// Craft & replicate Mote with F03 -> peer companion drone resolves exact same swapped F03 Face mesh!
	TestEqual(TEXT("Craft swapped Mote F03"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D01")), TEXT("D01|back=A01;foot=B01;nose=F03"), true, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 1.0);
	AOutpostCompanionDrone* LiveMote = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (TestNotNull(TEXT("Live swapped Mote spawned"), LiveMote))
	{
		TestEqual(TEXT("Server Mote resolves swapped F03 Face mesh"), LiveMote->GetResolvedPartMeshPathsForTest().FindRef(FName(TEXT("Face"))), SwappedMoteFace);

		AOutpostCompanionDrone* PeerMote = Rig.World->SpawnActor<AOutpostCompanionDrone>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (TestNotNull(TEXT("Peer Mote proxy spawned"), PeerMote))
		{
			PeerMote->ApplyReplicatedStateForPeerTest(LiveMote->GetRepState());
			TestEqual(TEXT("Peer Mote resolves identical swapped F03 Face mesh"),
				PeerMote->GetResolvedPartMeshPathsForTest().FindRef(FName(TEXT("Face"))), SwappedMoteFace);
		}
	}

	// Same check for Watchbill belly weapon swap (W01 -> W05) on both preview and peer companion!
	Inv->ServerUnlockDroneBlueprint(FName(TEXT("D12")));
	TestTrue(TEXT("Select D12 Watchbill on bench"), Bench->SelectBlueprint(FName(TEXT("D12"))));
	TestTrue(TEXT("Swap Watchbill belly to W05 on bench"), Bench->SelectPartForSlot(FName(TEXT("belly")), FName(TEXT("W05"))));
	TestTrue(TEXT("Preview resolves Watchbill swapped weapon"), Bench->GetResolvedPreviewPartMeshesForTest(PreviewParts, PreviewWeapon));
	TestEqual(TEXT("Swapped Watchbill preview uses W05 weapon mesh"), PreviewWeapon, SwappedWbWeapon);

	int64 WbSwappedId = 0;
	TestEqual(TEXT("Craft Watchbill with W05"),
		static_cast<uint8>(Inv->RequestCraftDrone(FName(TEXT("D12")), TEXT("D12|back=A06;belly=W05;drive=R01;nose=F06"), false, Inv->GetTransactionSeq(), &WbSwappedId)),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("Equip Watchbill W05"),
		static_cast<uint8>(Inv->RequestEquipItem(WbSwappedId, EOutpostEquipSlot::Device, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Rig.DroneSys->SyncAndStepAllForTest(0.05f, 2.0);
	AOutpostCompanionDrone* LiveWb = Rig.DroneSys->FindCompanionForCharacter(Char);
	if (TestNotNull(TEXT("Live Watchbill W05 spawned"), LiveWb))
	{
		AOutpostCompanionDrone* PeerWb = Rig.World->SpawnActor<AOutpostCompanionDrone>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (TestNotNull(TEXT("Peer Watchbill proxy spawned"), PeerWb))
		{
			PeerWb->ApplyReplicatedStateForPeerTest(LiveWb->GetRepState());
			TestEqual(TEXT("Peer Watchbill resolves swapped W05 weapon mesh"), PeerWb->GetResolvedWeaponMeshPathForTest(), SwappedWbWeapon);
		}
	}

	Bench->CloseBench();
	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 13. Stand 8 P3: HUD [E]-prompt at Bodkin's drone workbench (availability + priority)
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneStand8P3HudWorkbenchPromptTest,
	"Outpost.Drones.Stand8P3_HudInteractPromptAtWorkbenchAndPriority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneStand8P3HudWorkbenchPromptTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig for Stand8 P3 HUD prompt test"), Rig.Setup(TEXT("Stand8P3HudPrompt"), /*bAllowUnimportedModels=*/false)))
	{
		return false;
	}

	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Rig.GI))
	{
		Menu->CloseMenu();
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector BenchPos(2200.f, -3800.f, 100.f);
	AOutpostNpc* Bodkin = Rig.SpawnBodkinAt(BenchPos);
	AOutpostPlayerController* PC = Rig.World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* PS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = Rig.World->SpawnActor<AOutpostCharacter>(BenchPos + FVector(120.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	AOutpostHUD* Hud = Rig.World->SpawnActor<AOutpostHUD>(AOutpostHUD::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Bodkin"), Bodkin)
		|| !TestNotNull(TEXT("PC"), PC)
		|| !TestNotNull(TEXT("PS"), PS)
		|| !TestNotNull(TEXT("Char"), Char)
		|| !TestNotNull(TEXT("Hud"), Hud))
	{
		Rig.Teardown();
		return false;
	}

	PC->PlayerState = PS;
	Char->SetPlayerState(PS);
	PC->Possess(Char);
	PS->GetInventory()->InitializeLoadout(TEXT("stand8_p3_hud_player"), false);
	Hud->PlayerOwner = PC;
	PC->MyHUD = Hud;

	// 1. With 0 playable drone models installed -> NO workbench [E] prompt!
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({});
	Hud->RefreshSnapshotForTest(0.016f);
	TestFalse(TEXT("No workbench prompt when 0 drone models are installed"), Hud->GetSnapshot().bHasInteractPrompt);

	// 2. With D01 Mote model installed & standing near Bodkin -> HUD shows [E] workbench prompt!
	Rig.DroneDb->SetSimulatedInstalledModelPlansForTests({ FName(TEXT("D01")) });
	Hud->RefreshSnapshotForTest(0.016f);
	TestTrue(TEXT("HUD shows [E] interact prompt at available drone workbench"), Hud->GetSnapshot().bHasInteractPrompt);
	TestTrue(TEXT("Workbench prompt text names workbench"),
		Hud->GetSnapshot().InteractActionText.Contains(TEXT("workbench"), ESearchCase::IgnoreCase)
		|| Hud->GetSnapshot().InteractActionText.Contains(TEXT("Werkbank"), ESearchCase::IgnoreCase));

	// 3. Stepping out of range hides the workbench prompt.
	Char->SetActorLocation(BenchPos + FVector(900.f, 0.f, 0.f));
	Hud->RefreshSnapshotForTest(0.016f);
	TestFalse(TEXT("Workbench prompt hidden when out of range"), Hud->GetSnapshot().bHasInteractPrompt);

	// 4. Priority: quest action strictly beats workbench when both are in range.
	TestEqual(TEXT("QuestAction beats DroneWorkbench in ResolveInteractPromptKind"),
		static_cast<uint8>(OutpostHudLayout::ResolveInteractPromptKind(false, false, true, false, true)),
		static_cast<uint8>(OutpostHudLayout::EInteractPromptKind::QuestAction));
	TestEqual(TEXT("SupplyCrate beats DroneWorkbench in ResolveInteractPromptKind"),
		static_cast<uint8>(OutpostHudLayout::ResolveInteractPromptKind(false, false, false, true, true)),
		static_cast<uint8>(OutpostHudLayout::EInteractPromptKind::SupplyCrate));
	TestEqual(TEXT("DroneWorkbench selected when no higher interact is in range"),
		static_cast<uint8>(OutpostHudLayout::ResolveInteractPromptKind(false, false, false, false, true)),
		static_cast<uint8>(OutpostHudLayout::EInteractPromptKind::DroneWorkbench));

	Rig.Teardown();
	return true;
}

// ---------------------------------------------------------------------------
// 14. Stand 8 P9: On server, Gleaner (D14) & Watchbill (D12) unlock only from own progress,
//     never from shared world state; solo keeps world-state catch-up unchanged.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDroneStand8P9ServerBlueprintUnlocksTest,
	"Outpost.Drones.Stand8P9_ServerBlueprintUnlocksUseOwnProgressNotWorldState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDroneStand8P9ServerBlueprintUnlocksTest::RunTest(const FString&)
{
	FOutpostDroneTestRig Rig;
	if (!TestTrue(TEXT("Setup rig for Stand8 P9 blueprint unlock test"), Rig.Setup(TEXT("Stand8P9ServerUnlocks"), /*bAllowUnimportedModels=*/true)))
	{
		return false;
	}

	FActorSpawnParameters GsParams;
	GsParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AOutpostGameState* GS = Rig.World->SpawnActor<AOutpostGameState>(FVector::ZeroVector, FRotator::ZeroRotator, GsParams))
	{
		Rig.World->SetGameState(GS);
	}

	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(Rig.World);
	if (!TestNotNull(TEXT("QuestSubsystem"), QuestSys))
	{
		Rig.Teardown();
		return false;
	}

	// Simulate multiplayer server per-player storage.
	QuestSys->SetForcePerPlayerServerStorageForTests(true);

	AOutpostPlayerState* PSVet = nullptr;
	UOutpostInventoryComponent* InvVet = nullptr;
	AOutpostCharacter* CharVet = Rig.SpawnPlayerWithInventory(FVector(0.f, 0.f, 100.f), TEXT("stand8_p9_veteran"), PSVet, InvVet, false);

	AOutpostPlayerState* PSNew = nullptr;
	UOutpostInventoryComponent* InvNew = nullptr;
	AOutpostCharacter* CharNew = Rig.SpawnPlayerWithInventory(FVector(150.f, 0.f, 100.f), TEXT("stand8_p9_newcomer"), PSNew, InvNew, false);

	if (!TestNotNull(TEXT("CharVet"), CharVet) || !TestNotNull(TEXT("InvVet"), InvVet)
		|| !TestNotNull(TEXT("CharNew"), CharNew) || !TestNotNull(TEXT("InvNew"), InvNew))
	{
		Rig.Teardown();
		return false;
	}

	// 1. Veteran advances past H7 (h8_down_into_nest) -> shared world state reaches Fertig + World.H7.WaveDefeated.
	TestTrue(TEXT("Veteran jumped to h8_down_into_nest"),
		QuestSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), TEXT("stand8_p9_veteran"), false));
	TestTrue(TEXT("Shared world state is Fertig (post-H7)"),
		AOutpostScene::SetCourtyardStateOnServer(Rig.World, EOutpostCourtyardState::Fertig));

	// 2. Newcomer joins fresh in H1 on the same server.
	QuestSys->RegisterOrRestorePlayer(TEXT("stand8_p9_newcomer"), 0);
	QuestSys->SyncPlayerWeaponUnlocks();
	QuestSys->Tick(0.1f);

	// Veteran has all three blueprints from their own progress.
	TestTrue(TEXT("Server veteran has D01 Mote"), InvVet->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
	TestTrue(TEXT("Server veteran has D14 Gleaner from own progress"), InvVet->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
	TestTrue(TEXT("Server veteran has D12 Watchbill from own progress"), InvVet->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));

	// Newcomer in H1 must NOT receive D14 or D12 from shared world state!
	TestTrue(TEXT("Server newcomer has default D01 Mote"), InvNew->HasUnlockedDroneBlueprint(FName(TEXT("D01"))));
	TestFalse(TEXT("Server newcomer in H1 does NOT get free D14 Gleaner from world state"), InvNew->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
	TestFalse(TEXT("Server newcomer in H1 does NOT get free D12 Watchbill from world state"), InvNew->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));

	// 3. Newcomer defeats The Porter themselves -> unlocks D14 Gleaner, still no D12 Watchbill before own H7!
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Porter = Rig.World->SpawnActor<AOutpostEnemy>(FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Porter spawned for newcomer"), Porter))
	{
		Porter->Activate(0, FVector(400.f, 0.f, 100.f));
		Porter->SetQuestEnemyTag(FName(TEXT("Enemy.Miniboss.Porter")));
		Porter->ApplyStatOverrides(100.f, 1.9f, 0.f, 20.f, 200.f);
		TestTrue(TEXT("Newcomer defeated The Porter"), Porter->ApplyHit(AOutpostEnemy::BodyPart, 150.f, FVector::ForwardVector, 0.f, CharNew, 0));
		QuestSys->SyncPlayerWeaponUnlocks();
		TestTrue(TEXT("Server newcomer unlocked D14 Gleaner after own Porter kill"), InvNew->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		TestFalse(TEXT("Server newcomer still does NOT have D12 Watchbill before own H7"), InvNew->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
	}

	// 4. Solo mode remains unchanged: world state Fertig unlocks both D14 and D12.
	QuestSys->SetForcePerPlayerServerStorageForTests(false);
	AOutpostPlayerState* PSSolo = nullptr;
	UOutpostInventoryComponent* InvSolo = nullptr;
	AOutpostCharacter* CharSolo = Rig.SpawnPlayerWithInventory(FVector(300.f, 0.f, 100.f), TEXT("stand8_p9_solo"), PSSolo, InvSolo, false);
	if (TestNotNull(TEXT("CharSolo"), CharSolo) && TestNotNull(TEXT("InvSolo"), InvSolo))
	{
		QuestSys->SyncPlayerWeaponUnlocks();
		TestTrue(TEXT("Solo mode still unlocks D14 from world state"), InvSolo->HasUnlockedDroneBlueprint(FName(TEXT("D14"))));
		TestTrue(TEXT("Solo mode still unlocks D12 from world state"), InvSolo->HasUnlockedDroneBlueprint(FName(TEXT("D12"))));
	}

	Rig.Teardown();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
