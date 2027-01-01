#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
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
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostInventoryUi.h"
#include "OutpostItems.h"
#include "OutpostSave.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool FindNullInvUiJson(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutPath)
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
					if (FindNullInvUiJson(Pair.Value, Child, OutPath)) { return true; }
				}
			}
		}
		else if (Value->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
			for (int32 i = 0; i < Arr.Num(); ++i)
			{
				if (FindNullInvUiJson(Arr[i], FString::Printf(TEXT("%s[%d]"), *Path, i), OutPath)) { return true; }
			}
		}
		return false;
	}

	struct FInvUiBackendRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		AActor* Owner = nullptr;
		UOutpostInventoryComponent* Inv = nullptr;
		const UOutpostItemDatabase* Db = nullptr;
		FString TempDir;

		bool Setup(const TCHAR* WorldName)
		{
			TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostInvUiTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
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

			if (UOutpostSaveSubsystem* Save = GI->GetSubsystem<UOutpostSaveSubsystem>())
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
			}
			Db = GI->GetSubsystem<UOutpostItemDatabase>();

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Owner = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (!Owner) { Teardown(); return false; }
			Inv = NewObject<UOutpostInventoryComponent>(Owner, TEXT("Inventory"));
			Inv->RegisterComponent();
			return Db != nullptr && Db->IsLoaded();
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
	FOutpostInventoryUiConfigAndAssetsTest,
	"Outpost.InventoryUi.ConfigAssetsAndBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryUiConfigAndAssetsTest::RunTest(const FString&)
{
	const FString JsonPath = FPaths::ProjectContentDir() / TEXT("Data/inventory_ui.json");
	FString JsonText;
	if (!TestTrue(TEXT("inventory_ui.json readable"), FFileHelper::LoadFileToString(JsonText, *JsonPath)))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!TestTrue(TEXT("inventory_ui.json valid syntax"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}

	FString NullPath;
	TestFalse(FString::Printf(TEXT("inventory_ui.json has no null values (%s)"), *NullPath),
		FindNullInvUiJson(MakeShared<FJsonValueObject>(Root), FString(), NullPath));

	FOutpostInventoryUiConfig Config;
	FText FailReason;
	TArray<FJsonImportDiagnostic> Diags;
	const bool bStrictOk = FJsonObjectConverter::JsonObjectToUStruct(
		Root.ToSharedRef(), &Config, 0, 0, true, &FailReason, nullptr, &Diags,
		EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
	TestTrue(FString::Printf(TEXT("inventory_ui.json strict parse ok (%s)"), *FailReason.ToString()), bStrictOk);
	TestEqual(TEXT("inventory_ui.json has zero unknown-key diagnostics"), Diags.Num(), 0);

	// Verify all referenced images decode cleanly (not LFS pointers) and NO locked attachment/mod images are mapped.
	TSet<FString> CheckedFiles;
	auto CheckImage = [&](const FString& RelPath)
	{
		if (CheckedFiles.Contains(RelPath)) { return; }
		CheckedFiles.Add(RelPath);
		const FString Full = FPaths::ProjectContentDir() / RelPath;
		TArray<uint8> Bytes;
		if (!TestTrue(FString::Printf(TEXT("image readable: %s"), *RelPath), FFileHelper::LoadFileToArray(Bytes, *Full) && !Bytes.IsEmpty()))
		{
			return;
		}
		static const ANSICHAR LfsPrefix[] = "version https://git-lfs.github.com";
		constexpr int32 LfsPrefixLen = sizeof(LfsPrefix) - 1;
		const bool bIsLfsStub = Bytes.Num() >= LfsPrefixLen && FMemory::Memcmp(Bytes.GetData(), LfsPrefix, LfsPrefixLen) == 0;
		TestFalse(FString::Printf(TEXT("not a Git LFS stub: %s"), *RelPath), bIsLfsStub);
		FImage Decoded;
		TestTrue(FString::Printf(TEXT("image decodes cleanly: %s"), *RelPath),
			FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Decoded) && Decoded.SizeX > 0 && Decoded.SizeY > 0 && Decoded.RawData.Num() > 0);
	};

	CheckImage(Config.StageBackgroundImage);
	CheckImage(Config.BagClothImage);
	for (const FOutpostInvImageMapEntry& Entry : Config.ItemImages)
	{
		// Locked prototype attachments (sights, magazines, charms, seals, armor mods) must NEVER map to an image file!
		TestFalse(FString::Printf(TEXT("locked sight not mapped: %s"), *Entry.DefId), Entry.DefId.StartsWith(TEXT("visier-")));
		TestFalse(FString::Printf(TEXT("locked magazine not mapped: %s"), *Entry.DefId), Entry.DefId.StartsWith(TEXT("magazin-")));
		TestFalse(FString::Printf(TEXT("locked charm not mapped: %s"), *Entry.DefId), Entry.DefId.StartsWith(TEXT("haken-")));
		TestFalse(FString::Printf(TEXT("locked seal not mapped: %s"), *Entry.DefId), Entry.DefId.StartsWith(TEXT("siegel-")));
		TestFalse(FString::Printf(TEXT("locked armor mod not mapped: %s"), *Entry.DefId), Entry.DefId.StartsWith(TEXT("e-")));
		CheckImage(Entry.ImagePath);
	}

	// Verify total size of Content/Data/Inventory/ <= 6 MB.
	TArray<FString> AllInvFiles;
	const FString InvDir = FPaths::ProjectContentDir() / TEXT("Data/Inventory");
	IFileManager::Get().FindFiles(AllInvFiles, *(InvDir / TEXT("*")), true, false);
	int64 TotalBytes = 0;
	for (const FString& File : AllInvFiles)
	{
		const int64 Sz = IFileManager::Get().FileSize(*(InvDir / File));
		if (Sz > 0) { TotalBytes += Sz; }
	}
	TestTrue(FString::Printf(TEXT("Data/Inventory total size (%lld bytes) <= 6 MB"), TotalBytes), TotalBytes > 0 && TotalBytes <= 6ll * 1024ll * 1024ll);

	// Procedural outline categories check
	TestTrue(TEXT("WeaponAttachment uses procedural outline"), OutpostInventoryUiRules::UsesProceduralOutlineArt(EOutpostItemCategory::WeaponAttachment));
	TestTrue(TEXT("ArmorMod uses procedural outline"), OutpostInventoryUiRules::UsesProceduralOutlineArt(EOutpostItemCategory::ArmorMod));
	TestFalse(TEXT("MainWeapon uses painted artwork"), OutpostInventoryUiRules::UsesProceduralOutlineArt(EOutpostItemCategory::MainWeapon));

	// Localization roundtrip EN <-> DE using UE's game localization preview + async wait (editor-safe, matching OutpostHudTests).
	OutpostInventoryUiRules::RegisterLocalization(Config);
	FTextLocalizationManager& LocMgr = FTextLocalizationManager::Get();

	LocMgr.EnableGameLocalizationPreview(TEXT("en"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("EN Character"), OutpostInventoryUiRules::GetLocalizedText(TEXT("WinCharacter"), TEXT("?")).ToString(), FString(TEXT("Character")));
	TestEqual(TEXT("EN RaiseSoul"), OutpostInventoryUiRules::GetLocalizedText(TEXT("RaiseSoul"), TEXT("?")).ToString(), FString(TEXT("Raise soul")));

	LocMgr.EnableGameLocalizationPreview(TEXT("de"));
	LocMgr.WaitForAsyncTasks();
	TestEqual(TEXT("DE Character"), OutpostInventoryUiRules::GetLocalizedText(TEXT("WinCharacter"), TEXT("?")).ToString(), FString(TEXT("Figur")));
	TestEqual(TEXT("DE RaiseSoul"), OutpostInventoryUiRules::GetLocalizedText(TEXT("RaiseSoul"), TEXT("?")).ToString(), FString(TEXT("Seele erhöhen")));

	LocMgr.DisableGameLocalizationPreview();
	LocMgr.WaitForAsyncTasks();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryUiLayoutAndPersistenceTest,
	"Outpost.InventoryUi.LayoutCenterClearAndPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryUiLayoutAndPersistenceTest::RunTest(const FString&)
{
	FOutpostInventoryUiConfig InvCfg;
	OutpostInventoryUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/inventory_ui.json"), InvCfg);
	FOutpostHudConfig HudCfg;
	OutpostHudLayout::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/hud.json"), HudCfg);

	const FVector2f Resolutions[] = {
		FVector2f(1920.f, 1080.f),
		FVector2f(2560.f, 1440.f),
		FVector2f(3840.f, 2160.f),
		FVector2f(2560.f, 1080.f),
		FVector2f(3440.f, 1440.f),
	};

	for (const FVector2f& Res : Resolutions)
	{
		FOutpostInvRect CharR, BagR, InspR;
		OutpostInventoryUiRules::ComputeDefaultWindowRects(Res, InvCfg, HudCfg, CharR, BagR, InspR);
		const FOutpostHudLayoutMetrics HudM = OutpostHudLayout::ComputeLayoutMetrics(Res, HudCfg, 100.f);
		const FString Tag = FString::Printf(TEXT("%.0fx%.0f"), Res.X, Res.Y);

		TestTrue(Tag + TEXT(": Character inside viewport"), CharR.Left >= 0.f && CharR.Right() <= Res.X && CharR.Top >= 0.f && CharR.Bottom() <= Res.Y);
		TestTrue(Tag + TEXT(": Bag inside viewport"), BagR.Left >= 0.f && BagR.Right() <= Res.X && BagR.Top >= 0.f && BagR.Bottom() <= Res.Y);
		TestTrue(Tag + TEXT(": Inspect inside viewport"), InspR.Left >= 0.f && InspR.Right() <= Res.X && InspR.Top >= 0.f && InspR.Bottom() <= Res.Y);
		TestFalse(Tag + TEXT(": Character does not overlap Bag"), CharR.Overlaps(BagR));
		TestFalse(Tag + TEXT(": Default Character leaves HUD CenterClearZone free"), CharR.OverlapsHudRect(HudM.CenterClearZone));
		TestFalse(Tag + TEXT(": Default Bag leaves HUD CenterClearZone free"), BagR.OverlapsHudRect(HudM.CenterClearZone));
	}

	// Window layout persistence roundtrip
	FOutpostWindowLayoutSave Saved;
	Saved.Positions.Add({ TEXT("character"), 0.04f, 0.12f });
	Saved.Positions.Add({ TEXT("bag"), 0.68f, 0.09f });
	const FString TempFile = FPaths::ProjectSavedDir() / TEXT("Config/OutpostWindowLayout_AutoTest.json");
	FString Err;
	TestTrue(FString::Printf(TEXT("save window layout (%s)"), *Err), OutpostInventoryUiRules::SaveWindowLayoutToFile(Saved, TempFile, &Err));
	FOutpostWindowLayoutSave Loaded;
	TestTrue(FString::Printf(TEXT("load window layout (%s)"), *Err), OutpostInventoryUiRules::LoadWindowLayoutFromFile(TempFile, Loaded, &Err));
	IFileManager::Get().Delete(*TempFile, false, true, true);
	TestEqual(TEXT("persisted 2 window positions"), Loaded.Positions.Num(), 2);
	if (Loaded.Positions.Num() == 2)
	{
		TestEqual(TEXT("persisted character key"), Loaded.Positions[0].WindowKey, FString(TEXT("character")));
		TestTrue(TEXT("persisted bag NormX"), FMath::IsNearlyEqual(Loaded.Positions[1].NormX, 0.68f, 0.001f));
	}

	// 1.1-second permanent hold-to-install confirmation rules
	FOutpostHoldConfirmState Hold;
	Hold.Begin(100, 200, 1.1f);
	int64 OutT = 0, OutP = 0;
	TestFalse(TEXT("short 0.4 s click does NOT trigger permanent install"), Hold.Tick(0.4f, OutT, OutP));
	TestTrue(TEXT("still holding at 0.4 s"), Hold.bHolding && Hold.Progress() > 0.3f && Hold.Progress() < 0.4f);
	Hold.Cancel();
	TestFalse(TEXT("releasing early resets hold"), Hold.bHolding);

	Hold.Begin(100, 200, 1.1f);
	TestFalse(TEXT("0.9 s not complete yet"), Hold.Tick(0.9f, OutT, OutP));
	TestTrue(TEXT("1.15 s triggers permanent install"), Hold.Tick(0.25f, OutT, OutP));
	TestEqual(TEXT("completed target ID"), OutT, static_cast<int64>(100));
	TestEqual(TEXT("completed part ID"), OutP, static_cast<int64>(200));
	TestFalse(TEXT("hold cleared after completion"), Hold.bHolding);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryUiControllerGridAndBackendTest,
	"Outpost.InventoryUi.ControllerGridAndServerRequests",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryUiControllerGridAndBackendTest::RunTest(const FString&)
{
	FInvUiBackendRig Rig;
	if (!TestTrue(TEXT("setup inventory UI backend rig"), Rig.Setup(TEXT("OutpostInvUiGridWorld"))))
	{
		return false;
	}

	UOutpostInventoryComponent* Inv = Rig.Inv;
	const UOutpostItemDatabase* Db = Rig.Db;
	Inv->InitializeLoadout(TEXT("UiTester"), true);

	// Grant a 4x2 SMG to test controller grab -> move -> rotate -> validity preview -> server RequestMoveItem
	const int64 SmgId = Inv->ServerGrantItem(TEXT("maschinenpistole"), 4, 0, 1, true);
	const FOutpostItemInstance* Smg = Inv->FindItemById(SmgId);
	if (!TestNotNull(TEXT("granted SMG in bag"), Smg))
	{
		Rig.Teardown();
		return false;
	}
	const FOutpostItemDef* SmgDef = Db->FindItem(Smg->DefId);

	const bool bInitialRotated = Smg->bRotated;
	const int32 ExpectedInitW = bInitialRotated ? SmgDef->GridHeight : SmgDef->GridWidth;
	const int32 ExpectedInitH = bInitialRotated ? SmgDef->GridWidth : SmgDef->GridHeight;

	FOutpostGridGrabState Grab;
	Grab.Begin(*Smg, SmgDef->GridWidth, SmgDef->GridHeight);
	TestTrue(TEXT("controller grab active"), Grab.bActive);
	TestEqual(TEXT("initial effective width matches item orientation"), Grab.EffectiveWidth(), ExpectedInitW);
	TestEqual(TEXT("initial effective height matches item orientation"), Grab.EffectiveHeight(), ExpectedInitH);

	// Rotate 90 degrees via controller X / R3 -> dimensions swap cleanly regardless of initial bag placement orientation
	Grab.ToggleRotate(Db->GridConfig().BagColumns, Db->GridConfig().MaxRows);
	TestEqual(TEXT("rotated flag toggled"), Grab.bTargetRotated, !bInitialRotated);
	TestEqual(TEXT("rotated width swapped"), Grab.EffectiveWidth(), ExpectedInitH);
	TestEqual(TEXT("rotated height swapped"), Grab.EffectiveHeight(), ExpectedInitW);

	// Move down to guaranteed empty row 12 and validate green placement
	Grab.MoveBy(0, 12, Db->GridConfig().BagColumns, Db->GridConfig().MaxRows);
	Grab.bCanPlace = OutpostInventoryUiRules::EvaluatePlacementValidity(
		*Inv, *Db, Grab.ItemInstanceId, Grab.TargetContainerId, Grab.TargetX, Grab.TargetY, Grab.bTargetRotated);
	TestTrue(TEXT("empty spot evaluates valid (green preview)"), Grab.bCanPlace);

	// Stale ExpectedSeq must be rejected by server (item silently snaps back without duplicating)
	const uint32 ValidSeq = Inv->GetTransactionSeq();
	TestEqual(TEXT("stale ExpectedSeq rejected cleanly"),
		static_cast<uint8>(Inv->RequestMoveItem(Grab.ItemInstanceId, Grab.TargetContainerId, Grab.TargetX, Grab.TargetY, Grab.bTargetRotated, ValidSeq + 99)),
		static_cast<uint8>(EOutpostInventoryOpResult::StaleTransaction));

	// Valid ExpectedSeq moves and rotates the item on the server
	TestEqual(TEXT("valid ExpectedSeq commits controller grid move+rotate"),
		static_cast<uint8>(Inv->RequestMoveItem(Grab.ItemInstanceId, Grab.TargetContainerId, Grab.TargetX, Grab.TargetY, Grab.bTargetRotated, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	const FOutpostItemInstance* MovedSmg = Inv->FindItemById(SmgId);
	TestTrue(TEXT("item updated to rotated target coordinates"),
		MovedSmg && MovedSmg->bRotated == Grab.bTargetRotated && MovedSmg->GridY == Grab.TargetY);

	// Placing into an incompatible box (Supply Tin `dose`) evaluates invalid (red diagonal stripes!)
	int64 SupplyTinId = 0;
	for (const FOutpostItemInstance& Item : Inv->GetBagItems())
	{
		if (Item.DefId == TEXT("dose")) { SupplyTinId = Item.InstanceId; break; }
	}
	if (TestTrue(TEXT("found Supply Tin box"), SupplyTinId > 0))
	{
		TestFalse(TEXT("SMG into Supply Tin evaluates invalid (red striped preview)"),
			OutpostInventoryUiRules::EvaluatePlacementValidity(
				*Inv, *Db, SmgId, OutpostGridRules::MakeBoxContainerId(SupplyTinId), 0, 0, false));
	}

	// Verify SearchBagItems, FilterBagItemsForEquipSlot and HasAnyItemReadyToRaiseSoul integration
	TestTrue(TEXT("FilterBagItemsForEquipSlot finds SMG for WeaponSet2Main"),
		Inv->FilterBagItemsForEquipSlot(EOutpostEquipSlot::WeaponSet2Main).Contains(SmgId));
	TestTrue(TEXT("SearchBagItems finds SMG by DefId"), Inv->SearchBagItems(TEXT("maschinen")).Contains(SmgId));
	TestTrue(TEXT("zero duplicates after UI backend tests"), Inv->VerifyNoDuplicates());

	// Verify 678be57 design rejection rules & user-facing rejection notice formatting (EN/DE):
	// 1) Last pistol cannot be unequipped
	TestEqual(TEXT("unequipping last sidearm rejected"),
		static_cast<uint8>(Inv->RequestUnequipItem(EOutpostEquipSlot::WeaponSet1Sidearm, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotUnequipLastSidearm));
	// 2) Empty weapon set 2 cannot be activated
	TestEqual(TEXT("switching to empty weapon set 2 rejected"),
		static_cast<uint8>(Inv->RequestSwitchWeaponSet(1)),
		static_cast<uint8>(EOutpostInventoryOpResult::EmptyWeaponSet));
	// 3) Weapon with permanent seal cannot be shredded
	const int64 SealedGun = Inv->ServerGrantItem(TEXT("karabiner"), 2, 0, 1, false);
	const int64 SealPart = Inv->ServerGrantItem(TEXT("siegel-treue"), 1, 0, 1, false);
	TestEqual(TEXT("attach seal to gray gun"),
		static_cast<uint8>(Inv->RequestAttachWeaponPart(SealedGun, SealPart, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	TestEqual(TEXT("shredding sealed item rejected"),
		static_cast<uint8>(Inv->RequestShredItem(SealedGun, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::CannotShredModifiedItem));

	// Verify FormatOpRejectionNotice returns concise reasons for rejection codes and empty for Success/Pending/Stale
	FOutpostInventoryUiConfig InvCfg;
	OutpostInventoryUiRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/inventory_ui.json"), InvCfg);
	OutpostInventoryUiRules::RegisterLocalization(InvCfg);
	TestFalse(TEXT("CannotUnequipLastSidearm has visible reason"),
		OutpostInventoryUiRules::FormatOpRejectionNotice(EOutpostInventoryOpResult::CannotUnequipLastSidearm).IsEmpty());
	TestFalse(TEXT("EmptyWeaponSet has visible reason"),
		OutpostInventoryUiRules::FormatOpRejectionNotice(EOutpostInventoryOpResult::EmptyWeaponSet).IsEmpty());
	TestFalse(TEXT("CannotShredModifiedItem has visible reason"),
		OutpostInventoryUiRules::FormatOpRejectionNotice(EOutpostInventoryOpResult::CannotShredModifiedItem).IsEmpty());
	TestTrue(TEXT("Success produces empty notice"),
		OutpostInventoryUiRules::FormatOpRejectionNotice(EOutpostInventoryOpResult::Success).IsEmpty());
	TestTrue(TEXT("PendingServerApproval produces empty notice"),
		OutpostInventoryUiRules::FormatOpRejectionNotice(EOutpostInventoryOpResult::PendingServerApproval).IsEmpty());

	// Verify AOutpostPlayerState owns the inventory component
	FActorSpawnParameters PsParams;
	PsParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerState* TestPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, PsParams);
	if (TestNotNull(TEXT("spawned AOutpostPlayerState"), TestPS))
	{
		TestNotNull(TEXT("AOutpostPlayerState::FindInventory locates PlayerState component"),
			AOutpostPlayerState::FindInventory(TestPS));
	}

	// Verify remote-client PendingServerApproval -> OnInventoryOpCompleted + GetLastClientRequestId roundtrip
	AOutpostPlayerState* ClientPS = Rig.World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, PsParams);
	if (TestNotNull(TEXT("spawned simulated remote client PlayerState"), ClientPS) && ClientPS->GetInventory())
	{
		UOutpostInventoryComponent* ClientInv = ClientPS->GetInventory();
		ClientInv->SetSimulateRemoteClientForTests(true, Inv);
		ClientInv->SyncClientMirrorFromServerForTests(*Inv);

		uint32 CompletedReqId = 0;
		EOutpostInventoryOpResult CompletedRes = EOutpostInventoryOpResult::Success;
		ClientInv->OnInventoryOpCompleted().AddLambda([&](uint32 ReqId, EOutpostInventoryOpResult Res, uint32)
		{
			CompletedReqId = ReqId;
			CompletedRes = Res;
		});

		const EOutpostInventoryOpResult Immediate = ClientInv->RequestSwitchWeaponSet(1);
		TestEqual(TEXT("remote client request returns PendingServerApproval"),
			static_cast<uint8>(Immediate), static_cast<uint8>(EOutpostInventoryOpResult::PendingServerApproval));
		TestTrue(TEXT("GetLastClientRequestId > 0"), ClientInv->GetLastClientRequestId() > 0);
		TestEqual(TEXT("OnInventoryOpCompleted reported matching ClientRequestId"), CompletedReqId, ClientInv->GetLastClientRequestId());
		TestEqual(TEXT("server rejected empty weapon set over simulated client op"),
			static_cast<uint8>(CompletedRes), static_cast<uint8>(EOutpostInventoryOpResult::EmptyWeaponSet));
	}

	Rig.Teardown();
	return true;
}

#endif
