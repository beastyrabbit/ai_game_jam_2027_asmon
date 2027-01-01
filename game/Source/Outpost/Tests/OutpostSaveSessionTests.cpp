#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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

	// 2. Subsystem profile separation (Offline vs Online), non-destructive backup repair, key redaction, read-only & exclusive lock.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UOutpostSaveSubsystem* Save = GI->GetSubsystem<UOutpostSaveSubsystem>();
	if (TestNotNull(TEXT("UOutpostSaveSubsystem exists"), Save))
	{
		// Override directory BEFORE any profile load/save so real user saves are never touched.
		Save->SetStorageDirectoryOverrideForTests(TempDir);
		TestNotEqual(TEXT("Offline and Online save paths are distinct"),
			Save->GetProfileFilePath(EOutpostProfileMode::Offline),
			Save->GetProfileFilePath(EOutpostProfileMode::Online));

		// Save Offline profile multiple times so a verified .bak copy exists.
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

		// Repair MUST NOT rotate a corrupted primary file over the last valid .bak!
		const FString OfflineFile = Save->GetProfileFilePath(EOutpostProfileMode::Offline);
		const FString OfflineBak = OfflineFile + TEXT(".bak");
		TArray<uint8> JunkBytes = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01 };
		TestTrue(TEXT("Overwrite primary offline save with truncated junk (1st corruption)"), FFileHelper::SaveArrayToFile(JunkBytes, *OfflineFile));
		TestTrue(TEXT("Load offline profile recovers from .bak"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Recovery flag reported"), Save->WasLastLoadRecoveredFromBackup());
		TestEqual(TEXT("Recovered offline quest intact"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H2_Courtyard")));
		TestEqual(TEXT("Recovered offline weapon soul intact"), Save->GetWeaponSoul(TEXT("carbine")), 42);

		// Verify .bak is STILL valid after repair by corrupting primary a SECOND time!
		TArray<uint8> BakBytesAfterRepair;
		uint32 BakVer = 0;
		TArray<uint8> BakPayload;
		TestTrue(TEXT("Backup file still exists after repair"), FFileHelper::LoadFileToArray(BakBytesAfterRepair, *OfflineBak));
		TestTrue(TEXT("Backup file remains intact and valid after repair (never overwritten by corrupt primary)"),
			OutpostSaveStorage::UnwrapAndVerifyPayload(BakBytesAfterRepair, BakVer, BakPayload));

		TestTrue(TEXT("Overwrite primary offline save with junk a 2nd time"), FFileHelper::SaveArrayToFile(JunkBytes, *OfflineFile));
		TestTrue(TEXT("Second recovery from untouched .bak still succeeds"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Second recovery flag reported"), Save->WasLastLoadRecoveredFromBackup());
		TestEqual(TEXT("Recovered quest still intact after 2nd failure"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H2_Courtyard")));

		// Exclusive per-profile lock: a second instance opening the same Offline profile detects the lock.
		UGameInstance* SecondGI = NewObject<UGameInstance>(GEngine);
		SecondGI->AddToRoot();
		SecondGI->Init();
		if (UOutpostSaveSubsystem* SecondSave = SecondGI->GetSubsystem<UOutpostSaveSubsystem>())
		{
			SecondSave->SetStorageDirectoryOverrideForTests(TempDir);
			SecondSave->SetActiveProfile(EOutpostProfileMode::Offline);
			TestTrue(TEXT("Second instance detects exclusive lock on active Offline profile"), SecondSave->IsProfileLockedByOtherInstance());
			TestFalse(TEXT("Second instance refuses to overwrite locked profile"), SecondSave->SaveActiveProfile(false));
		}
		SecondGI->Shutdown();
		SecondGI->RemoveFromRoot();

		// Accountless per-install key: created once, persisted across reload, never logged on comparison failure.
		const FString Key1 = Save->GetOrCreateClientKey();
		TestTrue(TEXT("Generated accountless key has valid 64-hex format"), OutpostSaveStorage::IsValidIdentityKeyFormat(Key1));
		Save->SetStorageDirectoryOverrideForTests(TempDir); // clears memory cache
		const FString Key2 = Save->GetOrCreateClientKey();
		// Security: use TestTrue(Key1 == Key2) so raw keys are never printed even if an assertion fails.
		TestTrue(TEXT("Persisted accountless key matches across reloads"), Key1 == Key2);

		const FString SensitiveLog = FString::Printf(TEXT("Connect failed to 198.51.100.42:7777 with key %s"), *Key1);
		const FString Redacted = OutpostSaveStorage::RedactSensitiveTokens(SensitiveLog, Key1, TEXT("198.51.100.42:7777"));
		TestFalse(TEXT("Redacted message never contains client key"), Redacted.Contains(Key1));
		TestFalse(TEXT("Redacted message never contains server host"), Redacted.Contains(TEXT("198.51.100.42")));

		// Server-side auth validation: stores only SHA-1 hash, rejects malformed keys.
		const FString ExpectedHash = OutpostSaveStorage::ComputePublicIdentityHash(Key1);
		TestEqual(TEXT("Public identity hash is 40 hex chars (SHA-1)"), ExpectedHash.Len(), 40);
		TestFalse(TEXT("Public identity hash differs from secret key"), ExpectedHash.Equals(Key1, ESearchCase::IgnoreCase));

		AOutpostSessionAuthProxy* AuthProxy = NewObject<AOutpostSessionAuthProxy>(GI);
		TestFalse(TEXT("AuthProxy rejects malformed client key"), AuthProxy->ValidateAndAcceptKeyOnServer(TEXT("too-short-key")));
		TestFalse(TEXT("AuthProxy stays unauthenticated after bad key"), AuthProxy->IsAuthenticated());
		TestTrue(TEXT("AuthProxy accepts valid 64-hex client key"), AuthProxy->ValidateAndAcceptKeyOnServer(Key1));
		TestTrue(TEXT("AuthProxy marks client authenticated"), AuthProxy->IsAuthenticated());
		TestEqual(TEXT("AuthProxy stores only SHA-1 identity hash"), AuthProxy->GetAuthenticatedIdentityHash(), ExpectedHash);

		// Read-only storage: key generation still succeeds in memory and warning is set so solo play continues.
		Save->SetStorageDirectoryOverrideForTests(TempDir / TEXT("ReadOnlySubdir"));
		Save->SetSimulateReadOnlyForTests(true);
		const FString ReadOnlyKey = Save->GetOrCreateClientKey();
		TestTrue(TEXT("Read-only folder still generates valid session key"), OutpostSaveStorage::IsValidIdentityKeyFormat(ReadOnlyKey));
		TestTrue(TEXT("Read-only storage flag is set"), Save->IsStorageReadOnly());
		TestFalse(TEXT("Read-only storage warning notice is populated"), Save->GetStorageWarning().IsEmpty());
		Save->SetSimulateReadOnlyForTests(false);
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
		// Set test storage override BEFORE any session transitions or saves.
		Save->SetStorageDirectoryOverrideForTests(TempDir);

		TArray<EOutpostSessionState> ObservedStates;
		FDelegateHandle SubHandle = Session->OnStateChanged().AddLambda([&ObservedStates](EOutpostSessionState NewState, const FText&)
		{
			ObservedStates.Add(NewState);
		});

		// 1. Jury Case: No internet / no external server.json -> Play() launches solo Offline immediately with notice.
		Session->ConfigureForTests(FString(), true);
		TestFalse(TEXT("No server configured"), Session->HasConfiguredServer());
		Session->Play();
		TestEqual(TEXT("Without server address, Play enters PlayingOffline immediately"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));
		TestTrue(TEXT("Offline notice is non-empty"), !Session->GetStatusNotice().IsEmpty());
		TestEqual(TEXT("Active save profile switched to Offline"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Offline));

		// 2. Jury Case: Read-only save folder -> Play() still starts solo Offline cleanly with read-only notice.
		Session->QuitToMenu();
		Save->SetSimulateReadOnlyForTests(true);
		Session->Play();
		TestEqual(TEXT("Read-only folder still allows PlayingOffline"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));
		TestTrue(TEXT("Read-only notice surfaced to player"), Save->IsStorageReadOnly() && !Session->GetStatusNotice().IsEmpty());
		Save->SetSimulateReadOnlyForTests(false);

		// 3. Jury Case: Dead server + wall-clock deadline (40 ticks of 100ms wall time with 16ms frame delta MUST time out in 4s, not 24s!).
		Session->QuitToMenu();
		Session->ConfigureForTests(ParsedAddress, true);
		TestTrue(TEXT("Server configured"), Session->HasConfiguredServer());
		Session->Play();
		TestEqual(TEXT("Play with server starts SearchingServer"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::SearchingServer));
		for (int32 Step = 0; Step < 39; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("Still SearchingServer at 3.9s wall time"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::SearchingServer));
		Session->SimulateCoreTickForTests(0.016f, 0.150);
		TestEqual(TEXT("Unreachable server falls back to PlayingOffline at ~4.05s wall time (independent of 16ms frame delta)"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));

		// Late server connection after fallback to PlayingOffline MUST be rejected!
		TestFalse(TEXT("Late NotifyOnlineConnected rejected after offline fallback"), Session->NotifyOnlineConnected());
		TestEqual(TEXT("State remains PlayingOffline after late connection attempt"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));
		TestEqual(TEXT("Save profile stays Offline after rejected late connection"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Offline));

		// 4. Cancel() aborts active search AND rejects any late server connection afterwards.
		Session->QuitToMenu();
		Session->Play();
		TestEqual(TEXT("SearchingServer active before cancel"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::SearchingServer));
		Session->Cancel();
		TestEqual(TEXT("Cancel returns cleanly to Idle"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::Idle));
		TestFalse(TEXT("Late NotifyOnlineConnected rejected after Cancel"), Session->NotifyOnlineConnected());
		TestEqual(TEXT("State stays Idle after late connection post-Cancel"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::Idle));

		// 5. Online drop: delayed first reconnect (no disconnect collision), 30s wall-clock reconnect window, then Offline offer.
		Session->Play();
		TestTrue(TEXT("NotifyOnlineConnected accepted while SearchingServer"), Session->NotifyOnlineConnected());
		TestTrue(TEXT("Online session active"), Session->IsOnline());
		TestEqual(TEXT("Active save profile switched to Online"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Online));

		// Put distinct data into Online profile to verify it never leaks into Offline after PlayOffline/QuitToMenu.
		FOutpostQuestProgressSave OnlineOnlyQuest;
		OnlineOnlyQuest.ActiveQuestId = TEXT("OnlineExclusiveQuest");
		Save->SaveQuestProgress(OnlineOnlyQuest);

		const int32 AttemptsBeforeDrop = Session->GetConnectAttemptCountForTests();
		Session->HandleConnectionFailure(ENetworkFailure::ConnectionLost, TEXT("Socket closed on 198.51.100.10:7777"));
		TestTrue(TEXT("Connection drop enters Reconnecting"), Session->IsReconnecting());
		TestEqual(TEXT("First reconnect attempt is deferred (no immediate disconnect collision)"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop);
		TestEqual(TEXT("Reconnect countdown starts at 30s"), Session->GetReconnectSecondsRemaining(), 30.f, 0.2f);

		// Advance 1.0s wall time (10 x 0.1s with 16ms frame delta): still before first reconnect delay (1.5s).
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("Still waiting before 1.5s disconnect-settle delay"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop);

		// Advance another 0.6s wall time (total 1.6s): first reconnect attempt fires now.
		for (int32 Step = 0; Step < 6; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("First reconnect attempt triggered after disconnect delay"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop + 1);

		// Advance remaining 28.5s in 0.1s wall steps with 16ms frame delta -> MUST hit ReconnectTimedOut at 30s wall time (not 180s!).
		for (int32 Step = 0; Step < 285; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("After 30s wall time enters ReconnectTimedOut"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::ReconnectTimedOut));
		TestTrue(TEXT("CanOfferOfflineFallback is true"), Session->CanOfferOfflineFallback());

		// Player accepts offline continuation -> profile MUST switch to Offline before local world starts (no Online leak!).
		Session->PlayOffline();
		TestTrue(TEXT("PlayOffline switches to PlayingOffline"), Session->IsOffline());
		TestEqual(TEXT("Active save profile switched strictly to Offline"),
			static_cast<uint8>(Save->GetActiveProfile()), static_cast<uint8>(EOutpostProfileMode::Offline));
		TestNotEqual(TEXT("Online-only quest did NOT leak into Offline profile"),
			Save->GetQuestProgress().ActiveQuestId, FName(TEXT("OnlineExclusiveQuest")));

		// 6. Central OnBeforeSave() + QuitGame() actually persists freshly modified live progress to disk.
		Save->DeleteProfile(EOutpostProfileMode::Offline);
		TestFalse(TEXT("Offline profile deleted before QuitGame persistence check"), Save->HasSavedProfile(EOutpostProfileMode::Offline));

		bool bLiveCallbackRan = false;
		FDelegateHandle LiveHook = Save->OnBeforeSave().AddLambda([&bLiveCallbackRan](UOutpostSaveSubsystem* TargetSave)
		{
			bLiveCallbackRan = true;
			FOutpostQuestProgressSave LiveQuest;
			LiveQuest.ActiveQuestId = TEXT("H4_LiveQuitCheckpoint");
			LiveQuest.ActiveStageIndex = 3;
			TargetSave->SetQuestProgressInMemory(LiveQuest);
			TargetSave->SetWorldPlaceInMemory(FVector(-4500.f, 2100.f, 50.f), 135.f, TEXT("raum5_porter"));
		});

		Session->QuitGame();
		Save->OnBeforeSave().Remove(LiveHook);

		TestTrue(TEXT("OnBeforeSave hook ran during QuitGame"), bLiveCallbackRan);
		TestTrue(TEXT("Offline save created on disk by QuitGame"), Save->HasSavedProfile(EOutpostProfileMode::Offline));

		// Release lock on GI so a brand-new GameInstance can independently load from disk and verify real persistence.
		Session->OnStateChanged().Remove(SubHandle);
		TestTrue(TEXT("State change delegate fired multiple transitions"), ObservedStates.Num() >= 6);
	}

	GI->Shutdown();
	GI->RemoveFromRoot();

	// Reload with a completely fresh GameInstance to prove QuitGame persisted the live OnBeforeSave state to disk.
	UGameInstance* ReloadGI = NewObject<UGameInstance>(GEngine);
	ReloadGI->AddToRoot();
	ReloadGI->Init();
	if (UOutpostSaveSubsystem* ReloadSave = ReloadGI->GetSubsystem<UOutpostSaveSubsystem>())
	{
		ReloadSave->SetStorageDirectoryOverrideForTests(TempDir);
		TestTrue(TEXT("Fresh GameInstance loads QuitGame save from disk"), ReloadSave->LoadProfile(EOutpostProfileMode::Offline));
		TestEqual(TEXT("Fresh instance sees live quest saved during QuitGame"),
			ReloadSave->GetQuestProgress().ActiveQuestId, FName(TEXT("H4_LiveQuitCheckpoint")));
		TestEqual(TEXT("Fresh instance sees live stage saved during QuitGame"),
			ReloadSave->GetQuestProgress().ActiveStageIndex, 3);
		TestEqual(TEXT("Fresh instance sees live zone saved during QuitGame"),
			ReloadSave->GetWorldPlace().Zone, FName(TEXT("raum5_porter")));
	}
	ReloadGI->Shutdown();
	ReloadGI->RemoveFromRoot();

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

#endif
