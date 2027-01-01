#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostSave.h"
#include "OutpostSession.h"

namespace
{
	FString MakeTempSaveTestDir()
	{
		return FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostSaveTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSaveProfilesBackupAndRedactionTest,
	"Outpost.Save.ProfilesBackupAndRedaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSaveProfilesBackupAndRedactionTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempSaveTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);

	// 1. Envelope roundtrip, truncation rejection, corruption rejection, and version rejection.
	TArray<uint8> Payload;
	Payload.Append(reinterpret_cast<const uint8*>("OutpostSavePayload123456"), 24);
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, Payload, Envelope);

	uint32 OutVersion = 0;
	TArray<uint8> Unwrapped;
	FString Err;
	TestTrue(TEXT("Valid envelope unwraps cleanly"), OutpostSaveStorage::UnwrapAndVerifyPayload(Envelope, OutVersion, Unwrapped, &Err));
	TestEqual(TEXT("Schema version preserved"), OutVersion, UOutpostSaveGame::CurrentSchemaVersion);
	TestTrue(TEXT("Payload bytes match"), Unwrapped == Payload);

	// Truncated write (simulates crash mid-write)
	TArray<uint8> Truncated = Envelope;
	Truncated.SetNum(Envelope.Num() - 5);
	TestFalse(TEXT("Truncated envelope rejected"), OutpostSaveStorage::UnwrapAndVerifyPayload(Truncated, OutVersion, Unwrapped, &Err));

	// Corrupted payload bitflip
	TArray<uint8> Corrupted = Envelope;
	Corrupted.Last() ^= 0x5Au;
	TestFalse(TEXT("Bitflipped envelope rejected by SHA-1 checksum"), OutpostSaveStorage::UnwrapAndVerifyPayload(Corrupted, OutVersion, Unwrapped, &Err));

	// Unsupported future schema version
	TArray<uint8> FutureEnvelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion + 99, Payload, FutureEnvelope);
	TestFalse(TEXT("Unsupported future schema version rejected"), OutpostSaveStorage::UnwrapAndVerifyPayload(FutureEnvelope, OutVersion, Unwrapped, &Err));

	// 2. Subsystem profile separation (Offline vs Online) + backup recovery + accountless key redaction.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UOutpostSaveSubsystem* Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
	if (TestNotNull(TEXT("UOutpostSaveSubsystem exists"), Save))
	{
		Save->SetStorageDirectoryOverrideForTests(TempDir);
		TestNotEqual(TEXT("Offline and Online save paths are distinct"),
			Save->GetProfileFilePath(EOutpostProfileMode::Offline),
			Save->GetProfileFilePath(EOutpostProfileMode::Online));

		// Save Offline profile twice so a verified .bak copy exists.
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
		FOutpostQuestProgressSave OfflineQuest;
		OfflineQuest.ActiveQuestId = TEXT("H2_Courtyard");
		OfflineQuest.ActiveStageIndex = 2;
		OfflineQuest.CourtyardState = 1;
		OfflineQuest.Flags.Add(TEXT("h2_started"));
		TestTrue(TEXT("Save offline quest progress (write 1)"), Save->SaveQuestProgress(OfflineQuest));
		TestTrue(TEXT("Add offline weapon soul (write 2 rotates .bak)"), Save->AddWeaponSoul(TEXT("carbine"), 42, true));
		TestTrue(TEXT("Save offline world place (write 3 rotates .bak)"), Save->SaveWorldPlace(FVector(1200.f, -3400.f, 100.f), 90.f, TEXT("raum4_innenhof")));

		// Save distinct Online profile.
		Save->SetActiveProfile(EOutpostProfileMode::Online);
		FOutpostQuestProgressSave OnlineQuest;
		OnlineQuest.ActiveQuestId = TEXT("H5_Nest");
		OnlineQuest.ActiveStageIndex = 4;
		OnlineQuest.CourtyardState = 2;
		TestTrue(TEXT("Save online quest progress"), Save->SaveQuestProgress(OnlineQuest));
		TestTrue(TEXT("Add online weapon soul"), Save->AddWeaponSoul(TEXT("carbine"), 999, true));

		// Reload Offline and verify zero leakage from Online profile.
		TestTrue(TEXT("Load offline profile cleanly"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestEqual(TEXT("Offline quest id isolated from online"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H2_Courtyard")));
		TestEqual(TEXT("Offline weapon soul isolated from online"), Save->GetWeaponSoul(TEXT("carbine")), 42);
		TestTrue(TEXT("Offline saved position preserved"), Save->GetWorldPlace().bHasSavedPosition);
		TestEqual(TEXT("Offline saved zone preserved"), Save->GetWorldPlace().Zone, FName(TEXT("raum4_innenhof")));

		// Reload Online and verify isolation in the other direction.
		TestTrue(TEXT("Load online profile cleanly"), Save->LoadProfile(EOutpostProfileMode::Online));
		TestEqual(TEXT("Online quest id isolated from offline"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H5_Nest")));
		TestEqual(TEXT("Online weapon soul isolated from offline"), Save->GetWeaponSoul(TEXT("carbine")), 999);

		// Corrupt primary Offline save file on disk -> must transparently recover from .bak!
		const FString OfflineFile = Save->GetProfileFilePath(EOutpostProfileMode::Offline);
		TArray<uint8> JunkBytes = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01 };
		TestTrue(TEXT("Overwrite primary offline save with truncated junk"), FFileHelper::SaveArrayToFile(JunkBytes, *OfflineFile));
		TestTrue(TEXT("Load offline profile recovers from .bak"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Recovery flag reported"), Save->WasLastLoadRecoveredFromBackup());
		TestEqual(TEXT("Recovered offline quest intact"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H2_Courtyard")));
		TestEqual(TEXT("Recovered offline weapon soul intact"), Save->GetWeaponSoul(TEXT("carbine")), 42);

		// Accountless per-install key: created once, persisted across reload, never leaked after redaction.
		const FString Key1 = Save->GetOrCreateClientKey();
		TestEqual(TEXT("Generated accountless key is 64 hex chars (256-bit)"), Key1.Len(), 64);
		Save->SetStorageDirectoryOverrideForTests(TempDir); // clears memory cache
		const FString Key2 = Save->GetOrCreateClientKey();
		TestEqual(TEXT("Persisted accountless key matches across reloads"), Key2, Key1);

		const FString SensitiveLog = FString::Printf(TEXT("Connect failed to 198.51.100.42:7777 with key %s"), *Key1);
		const FString Redacted = OutpostSaveStorage::RedactSensitiveTokens(SensitiveLog, Key1, TEXT("198.51.100.42:7777"));
		TestFalse(TEXT("Redacted message never contains client key"), Redacted.Contains(Key1));
		TestFalse(TEXT("Redacted message never contains server host"), Redacted.Contains(TEXT("198.51.100.42")));
	}

	GI->Shutdown();
	GI->RemoveFromRoot();
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSessionOfflineFallbackAndReconnectTest,
	"Outpost.Session.OfflineFallbackAndReconnect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSessionOfflineFallbackAndReconnectTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempSaveTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);

	// External server.json parser test (file stays outside repo, injected only at packaging time).
	const FString ServerJsonPath = TempDir / TEXT("server.json");
	TestTrue(TEXT("Write temporary external server.json"),
		FFileHelper::SaveStringToFile(TEXT("{\"address\":\"198.51.100.10:7777\"}"), *ServerJsonPath));
	FString ParsedAddress;
	TestTrue(TEXT("Parse external server.json"), UOutpostSessionSubsystem::LoadExternalServerAddress(ServerJsonPath, ParsedAddress));
	TestEqual(TEXT("Parsed external address matches"), ParsedAddress, FString(TEXT("198.51.100.10:7777")));

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UOutpostSaveSubsystem* Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
	UOutpostSessionSubsystem* Session = GI->GetSubsystem<UOutpostSessionSubsystem>();
	if (TestNotNull(TEXT("Save subsystem exists"), Save) && TestNotNull(TEXT("Session subsystem exists"), Session))
	{
		Save->SetStorageDirectoryOverrideForTests(TempDir);

		TArray<EOutpostSessionState> ObservedStates;
		FDelegateHandle SubHandle = Session->OnStateChanged().AddLambda([&ObservedStates](EOutpostSessionState NewState, const FText&)
		{
			ObservedStates.Add(NewState);
		});

		// 1. No external server address -> Play() seamlessly launches local Offline play with a short notice.
		Session->ConfigureForTests(FString(), true);
		TestFalse(TEXT("No server configured"), Session->HasConfiguredServer());
		Session->Play();
		TestEqual(TEXT("Without server address, Play enters PlayingOffline immediately"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));
		TestTrue(TEXT("Offline notice is non-empty"), !Session->GetStatusNotice().IsEmpty());
		TestEqual(TEXT("Active save profile switched to Offline"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Offline));

		// 2. With configured server address -> Play() searches briefly, then falls back seamlessly to Offline on timeout.
		Session->QuitToMenu();
		Session->ConfigureForTests(ParsedAddress, true);
		TestTrue(TEXT("Server configured"), Session->HasConfiguredServer());
		Session->Play();
		TestEqual(TEXT("Play with server starts SearchingServer"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::SearchingServer));
		Session->TickSession(UOutpostSessionSubsystem::DefaultSearchTimeoutSeconds + 0.1f);
		TestEqual(TEXT("Unreachable server falls back seamlessly to PlayingOffline after search timeout"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));

		// 3. Cancel() aborts an active server search cleanly.
		Session->QuitToMenu();
		Session->Play();
		TestEqual(TEXT("SearchingServer active before cancel"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::SearchingServer));
		Session->Cancel();
		TestEqual(TEXT("Cancel returns cleanly to Idle"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::Idle));

		// 4. Online connection drop triggers 30s Reconnecting window, then offers Offline fallback (ReconnectTimedOut).
		Session->Play();
		Session->NotifyOnlineConnected();
		TestTrue(TEXT("Online session active"), Session->IsOnline());
		TestEqual(TEXT("Active save profile switched to Online"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Online));

		Session->HandleConnectionFailure(ENetworkFailure::ConnectionLost, TEXT("Socket closed on 198.51.100.10:7777"));
		TestTrue(TEXT("Connection drop enters Reconnecting"), Session->IsReconnecting());
		TestEqual(TEXT("Reconnect countdown starts at 30s"), Session->GetReconnectSecondsRemaining(), 30.f, 0.1f);

		// Advance 15s -> still reconnecting.
		Session->TickSession(15.f);
		TestTrue(TEXT("Still Reconnecting at 15s"), Session->IsReconnecting());
		TestEqual(TEXT("15s remaining"), Session->GetReconnectSecondsRemaining(), 15.f, 0.1f);

		// Advance remaining 15.1s -> ReconnectTimedOut offers offline continuation.
		Session->TickSession(15.1f);
		TestEqual(TEXT("After 30s enters ReconnectTimedOut"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::ReconnectTimedOut));
		TestTrue(TEXT("CanOfferOfflineFallback is true"), Session->CanOfferOfflineFallback());

		// Player accepts offline continuation.
		Session->PlayOffline();
		TestTrue(TEXT("PlayOffline switches to PlayingOffline"), Session->IsOffline());
		TestEqual(TEXT("Active save profile switched back to Offline"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Offline));

		// QuitGame saves profile without crashing (exit suppressed in test mode).
		Session->QuitGame();
		TestTrue(TEXT("Offline save persisted on QuitGame"), Save->HasSavedProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("State change delegate fired multiple transitions"), ObservedStates.Num() >= 5);

		Session->OnStateChanged().Remove(SubHandle);
	}

	GI->Shutdown();
	GI->RemoveFromRoot();
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

#endif
