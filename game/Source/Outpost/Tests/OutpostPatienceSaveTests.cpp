#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostGameMode.h"
#include "OutpostInventory.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostSave.h"
#include "OutpostSession.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FPatienceRoundTripCase
	{
		const TCHAR* Label = TEXT("");
		int32 SavedMag = 75;
		int32 SavedReserve = 600;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostPatienceAmmoSaveAndDeferredMenuLoadTest,
	"Outpost.Save.PatienceAmmoPreservedAfterDeferredMenuLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostPatienceAmmoSaveAndDeferredMenuLoadTest::RunTest(const FString&)
{
	const FPatienceRoundTripCase Cases[] = {
		{ TEXT("Full 75/600"), 75, 600 },
		{ TEXT("HalfMag 38/600"), 38, 600 },
		{ TEXT("EmptyReserve 75/0"), 75, 0 },
	};

	for (const FPatienceRoundTripCase& Case : Cases)
	{
		const FString TempDir = FPaths::ProjectSavedDir() / TEXT("AutomationTemp")
			/ (TEXT("OutpostPatienceSave_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
		IFileManager::Get().MakeDirectory(*TempDir, true);

		// --- Phase 1: Save a player who unlocked Patience with exact (SavedMag / SavedReserve) ---
		{
			UGameInstance* SaveGI = NewObject<UGameInstance>(GEngine);
			SaveGI->AddToRoot();
			SaveGI->Init();

			UWorld* SaveWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("PatienceSaveWriteWorld"));
			SaveWorld->SetGameInstance(SaveGI);
			FWorldContext& SaveCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
			SaveCtx.SetCurrentWorld(SaveWorld);
			SaveWorld->InitializeActorsForPlay(FURL());

			UOutpostSaveSubsystem* SaveSys = SaveGI->GetSubsystem<UOutpostSaveSubsystem>();
			if (TestNotNull(TEXT("SaveSubsystem created for write"), SaveSys))
			{
				SaveSys->SetStorageDirectoryOverrideForTests(TempDir);
				SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);

				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AOutpostPlayerState* PS = SaveWorld->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
				AOutpostCharacter* Char = SaveWorld->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
				if (TestNotNull(TEXT("Write PlayerState"), PS) && TestNotNull(TEXT("Write Character"), Char))
				{
					Char->SetPlayerState(PS);
					UOutpostInventoryComponent* Inv = PS->GetInventory();
					if (TestNotNull(TEXT("Write Inventory"), Inv))
					{
						Inv->InitializeLoadout(TEXT("local"), true);
						Char->SetPatienceUnlocked(true);
						const int64 PatienceId = Inv->ServerGrantQuestItem(FName(TEXT("patience")), 1, -1, true);
						TestTrue(FString::Printf(TEXT("%s: granted Patience item"), Case.Label), PatienceId > 0);
						TestTrue(FString::Printf(TEXT("%s: set exact Patience ammo on inventory"), Case.Label),
							Inv->SetItemAmmo(PatienceId, Case.SavedMag, Case.SavedReserve, true));
						Char->SyncAmmoWithInventory();
					}
				}

				// Persist quest progress with Player.Weapon.Patience tag so fresh reload unlocks Patience cleanly.
				FOutpostQuestProgressSave QuestSave;
				QuestSave.ActiveQuestId = FName(TEXT("H7"));
				QuestSave.Flags.Add(FName(TEXT("PlayerTag:Player.Weapon.Patience")));
				TestTrue(FString::Printf(TEXT("%s: save quest progress with Patience tag"), Case.Label),
					SaveSys->SaveQuestProgress(QuestSave));
				TestTrue(FString::Printf(TEXT("%s: flush offline profile to disk"), Case.Label),
					SaveSys->SaveActiveProfile(true));
			}

			GEngine->DestroyWorldContext(SaveWorld);
			SaveWorld->DestroyWorld(false);
			SaveGI->Shutdown();
			SaveGI->RemoveFromRoot();
		}

		// --- Phase 2: Fresh GameInstance + World in solo Main Menu -> verify NO premature load, then PlayOffline -> verify exact ammo! ---
		{
			UGameInstance* LoadGI = NewObject<UGameInstance>(GEngine);
			LoadGI->AddToRoot();
			LoadGI->Init();

			UOutpostSaveSubsystem* LoadSave = LoadGI->GetSubsystem<UOutpostSaveSubsystem>();
			UOutpostMenuSubsystem* Menu = LoadGI->GetSubsystem<UOutpostMenuSubsystem>();
			UOutpostSessionSubsystem* Session = LoadGI->GetSubsystem<UOutpostSessionSubsystem>();

			if (TestNotNull(TEXT("Load SaveSubsystem"), LoadSave)
				&& TestNotNull(TEXT("Load MenuSubsystem"), Menu)
				&& TestNotNull(TEXT("Load SessionSubsystem"), Session))
			{
				LoadSave->SetStorageDirectoryOverrideForTests(TempDir);
				TestFalse(FString::Printf(TEXT("%s: profile NOT loaded before Play selection"), Case.Label),
					LoadSave->HasLoadedAnyProfile());

				Session->ConfigureForTests(TEXT(""), true);
				Menu->SetForceAutoOpenMainMenuForTests(true);

				UWorld* LoadWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("PatienceSaveReadWorld"));
				LoadWorld->SetGameInstance(LoadGI);
				FWorldContext& LoadCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
				LoadCtx.OwningGameInstance = LoadGI;
				LoadCtx.SetCurrentWorld(LoadWorld);
				LoadWorld->SetGameMode(FURL());
				LoadWorld->InitializeActorsForPlay(FURL());
				LoadWorld->BeginPlay();

				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				APlayerController* PC = LoadWorld->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
				AOutpostPlayerState* PS = LoadWorld->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
				AOutpostCharacter* Char = LoadWorld->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
				UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(LoadWorld);

				if (TestNotNull(TEXT("Load PC"), PC)
					&& TestNotNull(TEXT("Load PS"), PS)
					&& TestNotNull(TEXT("Load Character"), Char)
					&& TestNotNull(TEXT("Load QuestSubsystem"), QuestSys))
				{
					PC->PlayerState = PS;
					PC->Possess(Char);

					// Open solo Main Menu and run standalone loadout entry while Main Menu holds solo simulation.
					Menu->OpenMainMenu();
					TestTrue(FString::Printf(TEXT("%s: solo Main Menu holds simulation"), Case.Label),
						Menu->IsSoloMainMenuSimulationHeld(LoadWorld));
					if (AOutpostGameMode* GM = LoadWorld->GetAuthGameMode<AOutpostGameMode>())
					{
						GM->InitializeStandalonePlayerLoadoutIfReady(PC);
					}
					const FString PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
					QuestSys->RegisterOrRestorePlayer(PlayerKey);

					UOutpostInventoryComponent* Inv = PS->GetInventory();
					TestTrue(FString::Printf(TEXT("%s: solo inventory NOT loaded before Play"), Case.Label),
						Inv && Inv->GetEquippedItems().IsEmpty());
					TestFalse(FString::Printf(TEXT("%s: save profile still NOT loaded before Play"), Case.Label),
						LoadSave->HasLoadedAnyProfile());

					// Now player clicks Play / PlayOffline: profile loads, Patience unlocks BEFORE first magazine clamp!
					Session->PlayOffline();
					Menu->CloseMenu();
					QuestSys->Tick(0.1f);

					TestTrue(FString::Printf(TEXT("%s: save profile loaded after PlayOffline"), Case.Label),
						LoadSave->HasLoadedAnyProfile());
					TestTrue(FString::Printf(TEXT("%s: Patience unlocked on character"), Case.Label),
						Char->HasPatienceUnlocked());
					TestEqual(FString::Printf(TEXT("%s: Patience magazine capacity is 75 (not carbine 30)"), Case.Label),
						Char->GetEffectiveMagazineCapacity(0), 75);
					TestEqual(FString::Printf(TEXT("%s: Patience magazine preserved exactly"), Case.Label),
						Char->GetMagazine(), Case.SavedMag);
					TestEqual(FString::Printf(TEXT("%s: Patience reserve preserved exactly"), Case.Label),
						Char->GetReserve(), Case.SavedReserve);

					// Also verify out-of-order SyncAmmoWithInventory before unlock never corrupts saved Patience ammo!
					Char->SetPatienceUnlocked(false);
					Char->SyncAmmoWithInventory();
					Char->SetPatienceUnlocked(true);
					TestEqual(FString::Printf(TEXT("%s: re-sync across lock/unlock preserves magazine"), Case.Label),
						Char->GetMagazine(), Case.SavedMag);
					TestEqual(FString::Printf(TEXT("%s: re-sync across lock/unlock preserves reserve"), Case.Label),
						Char->GetReserve(), Case.SavedReserve);
				}

				GEngine->DestroyWorldContext(LoadWorld);
				LoadWorld->DestroyWorld(false);
			}

			LoadGI->Shutdown();
			LoadGI->RemoveFromRoot();
		}

		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
