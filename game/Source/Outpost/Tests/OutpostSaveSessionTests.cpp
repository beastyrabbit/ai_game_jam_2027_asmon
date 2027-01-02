#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostGameMode.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostSave.h"
#include "OutpostSession.h"
#include "Tests/AutomationCommon.h"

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

		// Valid SHA-1 envelope wrapping UNDESERIALIZABLE payload -> MUST STILL recover from .bak without crashing!
		TArray<uint8> BadSaveBytes = { 'N', 'O', 'T', '_', 'A', '_', 'U', 'S', 'A', 'V', 'E', 'G', 'A', 'M', 'E' };
		TestFalse(TEXT("Non-SAVG payload rejected safely before LoadGameFromMemory"),
			OutpostSaveStorage::IsPlausibleUnrealSavePayload(BadSaveBytes));
		TArray<uint8> ValidEnvelopeBadBody;
		OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, BadSaveBytes, ValidEnvelopeBadBody);
		TestTrue(TEXT("Write valid envelope with corrupt USaveGame payload"), FFileHelper::SaveArrayToFile(ValidEnvelopeBadBody, *OfflineFile));
		TestTrue(TEXT("Valid envelope + unreadable payload recovers cleanly from .bak"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Recovery flag set for unreadable payload"), Save->WasLastLoadRecoveredFromBackup());
		TestEqual(TEXT("Recovered quest intact after unreadable payload"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("H2_Courtyard")));

		// Valid SAVG tag followed by garbage version/body -> MUST also be rejected safely without crashing!
		TArray<uint8> FakeSavgJunk = { 'G', 'V', 'A', 'S', 0xFF, 0xFF, 0x00, 0x00, 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C };
		TestFalse(TEXT("Fake SAVG header with corrupt version/body rejected safely"),
			OutpostSaveStorage::IsPlausibleUnrealSavePayload(FakeSavgJunk));
		TArray<uint8> FakeSavgEnvelope;
		OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, FakeSavgJunk, FakeSavgEnvelope);
		TestTrue(TEXT("Write valid envelope with fake SAVG junk"), FFileHelper::SaveArrayToFile(FakeSavgEnvelope, *OfflineFile));
		TestTrue(TEXT("Fake SAVG junk recovers cleanly from .bak"), Save->LoadProfile(EOutpostProfileMode::Offline));
		TestTrue(TEXT("Recovery flag set for fake SAVG junk"), Save->WasLastLoadRecoveredFromBackup());

		// Exclusive per-profile lock: a second instance opening the same Offline profile detects the lock,
		// cannot overwrite OR delete it, and stays read-only EVEN AFTER the first instance releases the lock until reloaded!
		UGameInstance* SecondGI = NewObject<UGameInstance>(GEngine);
		SecondGI->AddToRoot();
		SecondGI->Init();
		UOutpostSaveSubsystem* SecondSave = SecondGI->GetSubsystem<UOutpostSaveSubsystem>();
		if (TestNotNull(TEXT("Second Save subsystem exists"), SecondSave))
		{
			SecondSave->SetStorageDirectoryOverrideForTests(TempDir);
			SecondSave->SetActiveProfile(EOutpostProfileMode::Offline);
			TestTrue(TEXT("Second instance detects exclusive lock on active Offline profile"), SecondSave->IsProfileLockedByOtherInstance());
			TestTrue(TEXT("Second instance marks profile write-blocked while loaded under lock"), SecondSave->IsActiveProfileWriteBlockedByLock());
			TestFalse(TEXT("Second instance refuses to overwrite locked profile"), SecondSave->SaveActiveProfile(false));
			TestFalse(TEXT("Second instance refuses to delete locked profile"), SecondSave->DeleteProfile(EOutpostProfileMode::Offline));

			// Release first instance's lock by switching Save away -> SecondSave MUST STILL refuse to overwrite newer disk state until reloaded!
			Save->SetActiveProfile(EOutpostProfileMode::Online);
			TestFalse(TEXT("Second instance STILL refuses to overwrite stale locked-load profile after first releases lock"),
				SecondSave->SaveActiveProfile(false));
			TestFalse(TEXT("Second instance STILL refuses to delete stale locked-load profile until reloaded"),
				SecondSave->DeleteProfile(EOutpostProfileMode::Offline));

			// Once SecondSave explicitly reloads now that lock is free, writing becomes allowed again.
			TestTrue(TEXT("Second instance reloads profile cleanly once lock is free"), SecondSave->LoadProfile(EOutpostProfileMode::Offline));
			TestFalse(TEXT("Write block cleared after clean reload with lock"), SecondSave->IsActiveProfileWriteBlockedByLock());
		}
		SecondGI->Shutdown();
		SecondGI->RemoveFromRoot();
		Save->LoadProfile(EOutpostProfileMode::Offline);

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

		// Server-side auth validation: stores only SHA-1 hash, rejects malformed keys, AND allows ONLY ONE attempt per connection!
		const FString ExpectedHash = OutpostSaveStorage::ComputePublicIdentityHash(Key1);
		TestEqual(TEXT("Public identity hash is 40 hex chars (SHA-1)"), ExpectedHash.Len(), 40);
		TestFalse(TEXT("Public identity hash differs from secret key"), ExpectedHash.Equals(Key1, ESearchCase::IgnoreCase));

		AOutpostSessionAuthProxy* BadAuthProxy = NewObject<AOutpostSessionAuthProxy>(GI);
		TestFalse(TEXT("AuthProxy rejects malformed client key"), BadAuthProxy->ValidateAndAcceptKeyOnServer(TEXT("too-short-key")));
		TestFalse(TEXT("AuthProxy stays unauthenticated after bad key"), BadAuthProxy->IsAuthenticated());
		TestFalse(TEXT("AuthProxy rejects second attempt after failed first attempt on same connection"), BadAuthProxy->ValidateAndAcceptKeyOnServer(Key1));

		AOutpostSessionAuthProxy* AuthProxy = NewObject<AOutpostSessionAuthProxy>(GI);
		TestTrue(TEXT("AuthProxy accepts valid 64-hex client key on first attempt"), AuthProxy->ValidateAndAcceptKeyOnServer(Key1));
		TestTrue(TEXT("AuthProxy marks client authenticated"), AuthProxy->IsAuthenticated());
		TestEqual(TEXT("AuthProxy stores only SHA-1 identity hash"), AuthProxy->GetAuthenticatedIdentityHash(), ExpectedHash);
		const FString OtherKey = OutpostSaveStorage::GenerateRandomIdentityKey();
		TestFalse(TEXT("AuthProxy rejects identity swap with a second key on the same connection"), AuthProxy->ValidateAndAcceptKeyOnServer(OtherKey));
		TestEqual(TEXT("Identity hash remains unchanged after rejected swap"), AuthProxy->GetAuthenticatedIdentityHash(), ExpectedHash);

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

	// External server.json parser test: strict validation of JSON type, host and port (invalid files fail silently -> solo offline).
	const FString ServerJsonPath = TempDir / TEXT("server.json");
	FString ParsedAddress;
	TestTrue(TEXT("Write valid external server.json"),
		FFileHelper::SaveStringToFile(TEXT("{\"address\":\"198.51.100.10:7777\"}"), *ServerJsonPath));
	TestTrue(TEXT("Parse valid external server.json"), UOutpostSessionSubsystem::LoadExternalServerAddress(ServerJsonPath, ParsedAddress));
	TestEqual(TEXT("Parsed external address matches"), ParsedAddress, FString(TEXT("198.51.100.10:7777")));

	TestTrue(TEXT("IPv6 bracketed address accepted"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("[::1]:7777")));
	TestFalse(TEXT("Missing port rejected"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("198.51.100.10")));
	TestFalse(TEXT("Port 0 rejected"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("198.51.100.10:0")));
	TestFalse(TEXT("Port > 65535 rejected"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("198.51.100.10:70000")));
	TestFalse(TEXT("Query string / path injection rejected"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("198.51.100.10:7777?room=test")));
	TestFalse(TEXT("Whitespace in address rejected"), UOutpostSessionSubsystem::IsValidServerAddressFormat(TEXT("198.51.100.10:7777 extra")));

	const FString BadTypeJsonPath = TempDir / TEXT("server_bad_type.json");
	FFileHelper::SaveStringToFile(TEXT("{\"address\":12345}"), *BadTypeJsonPath);
	TestFalse(TEXT("Non-string address field in server.json rejected cleanly"),
		UOutpostSessionSubsystem::LoadExternalServerAddress(BadTypeJsonPath, ParsedAddress));
	ParsedAddress = TEXT("198.51.100.10:7777");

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
		const int32 ReloadsBeforeTimeout = Session->GetLocalWorldReloadCountForTests();
		Session->SimulateCoreTickForTests(0.016f, 0.150);
		TestEqual(TEXT("Unreachable server falls back to PlayingOffline at ~4.05s wall time (independent of 16ms frame delta)"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::PlayingOffline));
		TestEqual(TEXT("Falling back from SearchingServer ALWAYS triggers clean local world reload"),
			Session->GetLocalWorldReloadCountForTests(), ReloadsBeforeTimeout + 1);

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
		Session->SetSimulateDisconnectPendingForTests(true);
		Session->HandleConnectionFailure(ENetworkFailure::ConnectionLost, TEXT("Socket closed on 198.51.100.10:7777"));
		TestTrue(TEXT("Connection drop enters Reconnecting"), Session->IsReconnecting());
		TestEqual(TEXT("First reconnect attempt is deferred (no immediate disconnect collision)"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop);
		TestEqual(TEXT("Reconnect countdown starts at 30s"), Session->GetReconnectSecondsRemaining(), 30.f, 0.2f);

		// Advance 2.0s wall time while disconnect teardown is still pending -> MUST wait for IsDisconnectCompleted()!
		for (int32 Step = 0; Step < 20; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("Reconnect waits while disconnect teardown is still in progress"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop);

		// Once disconnect teardown completes, the reconnect attempt fires cleanly.
		Session->SetSimulateDisconnectPendingForTests(false);
		Session->SimulateCoreTickForTests(0.016f, 0.100);
		TestEqual(TEXT("First reconnect attempt triggered after disconnect completes"),
			Session->GetConnectAttemptCountForTests(), AttemptsBeforeDrop + 1);

		// Advance remaining 28.0s in 0.1s wall steps with 16ms frame delta -> MUST hit ReconnectTimedOut at 30s wall time (not 180s!).
		for (int32 Step = 0; Step < 280; ++Step)
		{
			Session->SimulateCoreTickForTests(0.016f, 0.100);
		}
		TestEqual(TEXT("After 30s wall time enters ReconnectTimedOut"),
			static_cast<uint8>(Session->GetState()), static_cast<uint8>(EOutpostSessionState::ReconnectTimedOut));
		TestTrue(TEXT("CanOfferOfflineFallback is true"), Session->CanOfferOfflineFallback());

		// Player accepts offline continuation -> profile MUST switch to Offline AND local world reloads unconditionally!
		const int32 ReloadsBeforeOfflineContinue = Session->GetLocalWorldReloadCountForTests();
		Session->PlayOffline();
		TestTrue(TEXT("PlayOffline switches to PlayingOffline"), Session->IsOffline());
		TestEqual(TEXT("Returning to Offline from ReconnectTimedOut triggers local world reload"),
			Session->GetLocalWorldReloadCountForTests(), ReloadsBeforeOfflineContinue + 1);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSessionServerAuthGateAndDuplicateRejectTest,
	"Outpost.Session.ServerAuthGateAndDuplicateReject",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSessionServerAuthGateAndDuplicateRejectTest::RunTest(const FString&)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->Init();

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("OutpostAuthGateWorld"));
	if (!TestWorld)
	{
		GI->Shutdown();
		GI->RemoveFromRoot();
		AddError(TEXT("Failed to create auth gate test world"));
		return false;
	}
	TestWorld->SetGameInstance(GI);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostGameMode* GM = TestWorld->SpawnActor<AOutpostGameMode>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	APlayerController* PC1 = TestWorld->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	APlayerController* PC2 = TestWorld->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);

	if (TestNotNull(TEXT("GameMode spawned"), GM) && TestNotNull(TEXT("PC1 spawned"), PC1) && TestNotNull(TEXT("PC2 spawned"), PC2))
	{
		// Enable multiplayer auth gating in this test world.
		GM->SetRequireAuthForTests(true);

		// Before authentication: player CANNOT start/restart.
		TestFalse(TEXT("Unauthenticated PC1 is not authenticated"), GM->IsPlayerAuthenticated(PC1));
		TestFalse(TEXT("Unauthenticated PC1 cannot restart/spawn"), GM->PlayerCanRestart(PC1));

		const FString HashA = OutpostSaveStorage::ComputePublicIdentityHash(OutpostSaveStorage::GenerateRandomIdentityKey());
		const FString HashB = OutpostSaveStorage::ComputePublicIdentityHash(OutpostSaveStorage::GenerateRandomIdentityKey());
		FString RejectReason;

		// First authentication succeeds.
		TestTrue(TEXT("PC1 authenticates cleanly with HashA"), GM->RegisterAuthenticatedPlayer(PC1, HashA, RejectReason));
		TestTrue(TEXT("PC1 is now authenticated"), GM->IsPlayerAuthenticated(PC1));

		// Swapping identity on the same connection is rejected.
		TestFalse(TEXT("PC1 cannot swap identity to HashB on same connection"), GM->RegisterAuthenticatedPlayer(PC1, HashB, RejectReason));

		// Second concurrent connection with the SAME identity hash is rejected!
		TestFalse(TEXT("Duplicate active session for HashA on PC2 rejected"), GM->RegisterAuthenticatedPlayer(PC2, HashA, RejectReason));
		TestFalse(TEXT("Rejected PC2 stays unauthenticated"), GM->IsPlayerAuthenticated(PC2));

		// After PC1 logs out, HashA is released and PC2 can cleanly authenticate with HashA.
		GM->Logout(PC1);
		TestTrue(TEXT("After PC1 logout, PC2 can authenticate with HashA"), GM->RegisterAuthenticatedPlayer(PC2, HashA, RejectReason));
		TestTrue(TEXT("PC2 is now authenticated"), GM->IsPlayerAuthenticated(PC2));
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSaveQuitInMainMenuPreservesSaveAndNewGameSavesTest,
	"Outpost.Save.QuitInMainMenuPreservesSaveAndNewGameSaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSaveQuitInMainMenuPreservesSaveAndNewGameSavesTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempSaveTestDir();
	const FString NewGameDir = MakeTempSaveTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);
	IFileManager::Get().MakeDirectory(*NewGameDir, true);

	FString SaveFilePath;
	FString BackupFilePath;
	TArray<uint8> ExpectedSaveBytes;
	TArray<uint8> ExpectedBakBytes;

	// Phase 1: Write a real Offline profile twice so both .sav and .bak exist on disk.
	{
		UGameInstance* SeedGI = NewObject<UGameInstance>(GEngine);
		SeedGI->AddToRoot();
		SeedGI->Init();

		UOutpostSaveSubsystem* Save = SeedGI->GetSubsystem<UOutpostSaveSubsystem>();
		if (TestNotNull(TEXT("Seed Save subsystem exists"), Save))
		{
			Save->SetStorageDirectoryOverrideForTests(TempDir);
			Save->SetActiveProfile(EOutpostProfileMode::Offline);

			FOutpostQuestProgressSave Progress;
			Progress.ActiveQuestId = TEXT("h7_great_wave");
			Progress.ActiveStageIndex = 2;
			Progress.CourtyardState = 1;
			Progress.Flags.Add(TEXT("h2_complete"));
			TestTrue(TEXT("Seed write 1 creates primary save"), Save->SaveQuestProgress(Progress));
			TestTrue(TEXT("Seed write 2 rotates backup save"), Save->AddWeaponSoul(TEXT("carbine"), 123, true));
			TestTrue(TEXT("Seed write 3 stores world place"),
				Save->SaveWorldPlace(FVector(1500.f, -2500.f, 100.f), 45.f, TEXT("raum4_innenhof")));

			SaveFilePath = Save->GetProfileFilePath(EOutpostProfileMode::Offline);
			BackupFilePath = SaveFilePath + TEXT(".bak");
		}

		SeedGI->Shutdown();
		SeedGI->RemoveFromRoot();
	}

	TestTrue(TEXT("Primary save exists on disk"), FFileHelper::LoadFileToArray(ExpectedSaveBytes, *SaveFilePath));
	TestTrue(TEXT("Backup save exists on disk"), FFileHelper::LoadFileToArray(ExpectedBakBytes, *BackupFilePath));

	// Phase 2: Launch cold to Main Menu and quit TWICE without pressing Play.
	// Neither primary .sav nor .bak may be overwritten, and OnBeforeSave MUST NOT broadcast!
	for (int32 QuitCycle = 1; QuitCycle <= 2; ++QuitCycle)
	{
		UGameInstance* MenuGI = NewObject<UGameInstance>(GEngine);
		MenuGI->AddToRoot();
		MenuGI->Init();

		UOutpostSaveSubsystem* Save = MenuGI->GetSubsystem<UOutpostSaveSubsystem>();
		UOutpostSessionSubsystem* Session = MenuGI->GetSubsystem<UOutpostSessionSubsystem>();
		UOutpostMenuSubsystem* Menu = MenuGI->GetSubsystem<UOutpostMenuSubsystem>();

		if (TestNotNull(TEXT("Menu Save subsystem exists"), Save)
			&& TestNotNull(TEXT("Menu Session subsystem exists"), Session)
			&& TestNotNull(TEXT("Menu subsystem exists"), Menu))
		{
			Save->SetStorageDirectoryOverrideForTests(TempDir);
			Session->ConfigureForTests(FString(), true);
			TestFalse(FString::Printf(TEXT("Cycle %d: no profile loaded in Main Menu"), QuitCycle), Save->HasLoadedAnyProfile());

			bool bBeforeSaveBroadcast = false;
			FDelegateHandle Hook = Save->OnBeforeSave().AddLambda([&bBeforeSaveBroadcast](UOutpostSaveSubsystem* Target)
			{
				bBeforeSaveBroadcast = true;
				Target->SetQuestProgressInMemory(FOutpostQuestProgressSave());
			});

			TestFalse(FString::Printf(TEXT("Cycle %d: direct SaveActiveProfile refuses write before load"), QuitCycle),
				Save->SaveActiveProfile(true));
			TestFalse(FString::Printf(TEXT("Cycle %d: OnBeforeSave not broadcast on blocked SaveActiveProfile"), QuitCycle),
				bBeforeSaveBroadcast);

			Menu->QuitGameRequested();
			Save->OnBeforeSave().Remove(Hook);

			TestFalse(FString::Printf(TEXT("Cycle %d: QuitGameRequested in Main Menu did not broadcast OnBeforeSave"), QuitCycle),
				bBeforeSaveBroadcast);
		}

		MenuGI->Shutdown();
		MenuGI->RemoveFromRoot();

		TArray<uint8> CurrentSaveBytes;
		TArray<uint8> CurrentBakBytes;
		TestTrue(FString::Printf(TEXT("Cycle %d: primary save still readable"), QuitCycle),
			FFileHelper::LoadFileToArray(CurrentSaveBytes, *SaveFilePath));
		TestTrue(FString::Printf(TEXT("Cycle %d: backup save still readable"), QuitCycle),
			FFileHelper::LoadFileToArray(CurrentBakBytes, *BackupFilePath));
		TestTrue(FString::Printf(TEXT("Cycle %d: primary save bytes untouched"), QuitCycle),
			CurrentSaveBytes == ExpectedSaveBytes);
		TestTrue(FString::Printf(TEXT("Cycle %d: backup save bytes untouched"), QuitCycle),
			CurrentBakBytes == ExpectedBakBytes);
	}

	// Phase 3: Verify existing save still loads intact after repeated Main Menu quits.
	{
		UGameInstance* VerifyGI = NewObject<UGameInstance>(GEngine);
		VerifyGI->AddToRoot();
		VerifyGI->Init();

		if (UOutpostSaveSubsystem* Save = VerifyGI->GetSubsystem<UOutpostSaveSubsystem>())
		{
			Save->SetStorageDirectoryOverrideForTests(TempDir);
			TestTrue(TEXT("Existing offline save loads intact after two Main Menu quits"), Save->LoadProfile(EOutpostProfileMode::Offline));
			TestEqual(TEXT("Quest progress preserved"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("h7_great_wave")));
			TestEqual(TEXT("Weapon soul preserved"), Save->GetWeaponSoul(TEXT("carbine")), 123);
			TestEqual(TEXT("World place zone preserved"), Save->GetWorldPlace().Zone, FName(TEXT("raum4_innenhof")));
		}

		VerifyGI->Shutdown();
		VerifyGI->RemoveFromRoot();
	}

	// Phase 4: Brand-new game (no save file on disk) MUST still save after choosing Play / PlayOffline!
	{
		UGameInstance* NewGI = NewObject<UGameInstance>(GEngine);
		NewGI->AddToRoot();
		NewGI->Init();

		UOutpostSaveSubsystem* Save = NewGI->GetSubsystem<UOutpostSaveSubsystem>();
		UOutpostSessionSubsystem* Session = NewGI->GetSubsystem<UOutpostSessionSubsystem>();
		if (TestNotNull(TEXT("NewGame Save subsystem exists"), Save)
			&& TestNotNull(TEXT("NewGame Session subsystem exists"), Session))
		{
			Save->SetStorageDirectoryOverrideForTests(NewGameDir);
			Session->ConfigureForTests(FString(), true);
			TestFalse(TEXT("New game starts with no profile on disk"), Save->HasSavedProfile(EOutpostProfileMode::Offline));
			TestFalse(TEXT("New game starts with HasLoadedAnyProfile == false"), Save->HasLoadedAnyProfile());

			Session->PlayOffline();
			TestTrue(TEXT("PlayOffline on brand-new profile marks HasLoadedAnyProfile == true"), Save->HasLoadedAnyProfile());

			FOutpostQuestProgressSave FreshQuest;
			FreshQuest.ActiveQuestId = TEXT("h1_impact");
			FreshQuest.ActiveStageIndex = 1;
			TestTrue(TEXT("Brand-new game saves quest progress cleanly"), Save->SaveQuestProgress(FreshQuest));
			TestTrue(TEXT("Brand-new game created save file on disk"), Save->HasSavedProfile(EOutpostProfileMode::Offline));
		}

		NewGI->Shutdown();
		NewGI->RemoveFromRoot();
	}

	// Verify brand-new game save reloads cleanly in a fresh GameInstance.
	{
		UGameInstance* ReloadNewGI = NewObject<UGameInstance>(GEngine);
		ReloadNewGI->AddToRoot();
		ReloadNewGI->Init();

		if (UOutpostSaveSubsystem* Save = ReloadNewGI->GetSubsystem<UOutpostSaveSubsystem>())
		{
			Save->SetStorageDirectoryOverrideForTests(NewGameDir);
			TestTrue(TEXT("Brand-new game save reloads from disk"), Save->LoadProfile(EOutpostProfileMode::Offline));
			TestEqual(TEXT("Brand-new game quest persisted"), Save->GetQuestProgress().ActiveQuestId, FName(TEXT("h1_impact")));
		}

		ReloadNewGI->Shutdown();
		ReloadNewGI->RemoveFromRoot();
	}

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	IFileManager::Get().DeleteDirectory(*NewGameDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSessionSoloFirstStartRestoresSavedPositionTest,
	"Outpost.Session.SoloFirstStartRestoresSavedPositionAndLiftSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostSessionSoloFirstStartRestoresSavedPositionTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	auto RunSoloStartCase = [&](const TCHAR* CaseLabel, const FVector& SavedPos, float SavedYaw, FName SavedZone, bool bExpectLiftTopExit)
	{
		const FString TempDir = MakeTempSaveTestDir();
		IFileManager::Get().MakeDirectory(*TempDir, true);

		// Seed Offline save on disk with SavedPos / SavedYaw.
		{
			UGameInstance* SeedGI = NewObject<UGameInstance>(GEngine);
			SeedGI->AddToRoot();
			SeedGI->Init();
			if (UOutpostSaveSubsystem* SeedSave = SeedGI->GetSubsystem<UOutpostSaveSubsystem>())
			{
				SeedSave->SetStorageDirectoryOverrideForTests(TempDir);
				SeedSave->SetActiveProfile(EOutpostProfileMode::Offline);
				if (!bExpectLiftTopExit)
				{
					// HW1 P12: raum4_innenhof lies behind sperre_untere_ebene; seed H2-completed progress so the gate opens on restore.
					FOutpostQuestProgressSave Progress;
					Progress.CompletedQuests.Add(FName(TEXT("h1_impact")));
					Progress.CompletedQuests.Add(FName(TEXT("h2_lower_level")));
					Progress.ActiveQuestId = FName(TEXT("h2b_clock"));
					Progress.CourtyardState = 1;
					SeedSave->SaveQuestProgress(Progress);
				}
				TestTrue(FString::Printf(TEXT("%s: seed saved world place"), CaseLabel),
					SeedSave->SaveWorldPlace(SavedPos, SavedYaw, SavedZone));
			}
			SeedGI->Shutdown();
			SeedGI->RemoveFromRoot();
		}

		// Cold-boot a real solo game world behind the Main Menu (profile deferred), then click PlayOffline().
		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(FString::Printf(TEXT("%s: create solo game world"), CaseLabel), WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}
		UWorld* World = WorldWrapper.GetTestWorld();
		UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World);
		UOutpostSessionSubsystem* Session = UOutpostSessionSubsystem::Find(World);
		UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
		if (!TestNotNull(TEXT("Save subsystem"), Save)
			|| !TestNotNull(TEXT("Session subsystem"), Session)
			|| !TestNotNull(TEXT("Menu subsystem"), Menu))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}

		Save->SetStorageDirectoryOverrideForTests(TempDir);
		Session->ConfigureForTests(FString(), true);
		Menu->SetForceAutoOpenMainMenuForTests(true);
		Menu->OpenMainMenu();

		TestTrue(FString::Printf(TEXT("%s: BeginPlay in solo world"), CaseLabel), WorldWrapper.BeginPlayInTestWorld());
		WorldWrapper.TickTestWorld(0.05f);

		APlayerController* PC = World->GetFirstPlayerController();
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (!PC)
		{
			PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
		}
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (PC && !Pawn)
		{
			Pawn = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
			if (Pawn)
			{
				PC->Possess(Pawn);
			}
		}

		if (TestNotNull(FString::Printf(TEXT("%s: player controller exists"), CaseLabel), PC)
			&& TestNotNull(FString::Printf(TEXT("%s: existing player pawn exists before Play"), CaseLabel), Pawn))
		{
			TestFalse(FString::Printf(TEXT("%s: profile still deferred before Play"), CaseLabel), Save->HasLoadedAnyProfile());
			TestTrue(FString::Printf(TEXT("%s: pawn starts away from saved spot"), CaseLabel),
				FVector::Dist2D(Pawn->GetActorLocation(), SavedPos) > 1000.f);

			Session->PlayOffline();
			WorldWrapper.TickTestWorld(0.05f);

			TestTrue(FString::Printf(TEXT("%s: profile loaded after PlayOffline"), CaseLabel), Save->HasLoadedAnyProfile());
			const FVector FinalLoc = Pawn->GetActorLocation();
			if (bExpectLiftTopExit)
			{
				const AOutpostLift* Lift = AOutpostLift::FindLift(World, 0);
				const FVector ExpectedTop = Lift
					? Lift->GetSafeTopExitTransform().GetLocation()
					: OutpostLiftRules::ResolveSafeTopExitPosition(FVector(-4600.f, 2000.f, 0.f));
				TestTrue(FString::Printf(TEXT("%s: mid-shaft save redirected safely to top lift exit (Z=%.0f)"), CaseLabel, FinalLoc.Z),
					FinalLoc.Z >= -50.f && FVector::Dist2D(FinalLoc, ExpectedTop) < 350.f);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("%s: existing player teleported to saved position (got %.0f,%.0f,%.0f)"),
					CaseLabel, FinalLoc.X, FinalLoc.Y, FinalLoc.Z),
					FVector::Dist2D(FinalLoc, SavedPos) < 250.f && FMath::Abs(FinalLoc.Z - SavedPos.Z) < 200.f);
				const float YawDiff = FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - SavedYaw));
				TestTrue(FString::Printf(TEXT("%s: control rotation yaw restored (diff=%.1f)"), CaseLabel, YawDiff),
					YawDiff < 5.f);
			}
		}

		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	};

	RunSoloStartCase(TEXT("NormalSavedPosition"), FVector(1100.f, -1700.f, 110.f), 135.f, TEXT("raum4_innenhof"), false);
	RunSoloStartCase(TEXT("MidShaftLiftSafety"), FVector(800.f, 3500.f, -600.f), 0.f, TEXT("nest_schacht"), true);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDirectStartWithoutMenuRestoresSavedPositionTest,
	"Outpost.Session.DirectStartWithoutMenuRestoresSavedPosition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDirectStartWithoutMenuRestoresSavedPositionTest::RunTest(const FString&)
{
	const FVector SavedPos(1100.f, -1700.f, 110.f);
	constexpr float SavedYaw = 135.f;
	const FName SavedZone(TEXT("raum4_innenhof"));

	auto RunDirectStartCase = [&](const TCHAR* CaseLabel, bool bUseRangeRoom, bool bSelectExplicitSpawn)
	{
		const FString TempDir = MakeTempSaveTestDir();
		IFileManager::Get().MakeDirectory(*TempDir, true);

		// Seed Offline save on disk with SavedPos / SavedYaw.
		{
			UGameInstance* SeedGI = NewObject<UGameInstance>(GEngine);
			SeedGI->AddToRoot();
			SeedGI->Init();
			if (UOutpostSaveSubsystem* SeedSave = SeedGI->GetSubsystem<UOutpostSaveSubsystem>())
			{
				SeedSave->SetStorageDirectoryOverrideForTests(TempDir);
				SeedSave->SetActiveProfile(EOutpostProfileMode::Offline);
				// HW1 P12: raum4_innenhof lies behind sperre_untere_ebene; seed H2-completed progress so the gate opens on restore.
				FOutpostQuestProgressSave Progress;
				Progress.CompletedQuests.Add(FName(TEXT("h1_impact")));
				Progress.CompletedQuests.Add(FName(TEXT("h2_lower_level")));
				Progress.ActiveQuestId = FName(TEXT("h2b_clock"));
				Progress.CourtyardState = 1;
				SeedSave->SaveQuestProgress(Progress);
				TestTrue(FString::Printf(TEXT("%s: seed saved world place"), CaseLabel),
					SeedSave->SaveWorldPlace(SavedPos, SavedYaw, SavedZone));
			}
			SeedGI->Shutdown();
			SeedGI->RemoveFromRoot();
		}

		FTestConsoleVariable StartInMenuCVar(TEXT("outpost.StartInMenu"));
		StartInMenuCVar.Set(TEXT("0"));
		FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
		RoomCVar.Set(bUseRangeRoom ? TEXT("range") : TEXT("graybox"));
		FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
		EnemiesCVar.Set(TEXT("-1"));

		FTestWorldWrapper WorldWrapper;
		if (!TestTrue(FString::Printf(TEXT("%s: create direct-start solo world"), CaseLabel), WorldWrapper.CreateTestWorld(EWorldType::Game)))
		{
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}
		UWorld* World = WorldWrapper.GetTestWorld();
		UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World);
		UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
		if (!TestNotNull(TEXT("Save subsystem"), Save) || !TestNotNull(TEXT("Menu subsystem"), Menu))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}

		Save->SetStorageDirectoryOverrideForTests(TempDir);
		Menu->SetForceAutoOpenMainMenuForTests(false);

		TestTrue(FString::Printf(TEXT("%s: BeginPlay in direct-start world"), CaseLabel), WorldWrapper.BeginPlayInTestWorld());
		WorldWrapper.TickTestWorld(0.05f);

		AOutpostGameMode* GM = World->GetAuthGameMode<AOutpostGameMode>();
		if (!TestNotNull(FString::Printf(TEXT("%s: AOutpostGameMode present"), CaseLabel), GM))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		APlayerController* PC = World->GetFirstPlayerController();
		if (!PC)
		{
			PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
		}
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (PC && !Pawn)
		{
			Pawn = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
			if (Pawn)
			{
				PC->Possess(Pawn);
			}
		}
		if (!TestNotNull(FString::Printf(TEXT("%s: PC exists"), CaseLabel), PC)
			|| !TestNotNull(FString::Printf(TEXT("%s: Pawn exists"), CaseLabel), Pawn))
		{
			WorldWrapper.DestroyTestWorld(false);
			IFileManager::Get().DeleteDirectory(*TempDir, false, true);
			return;
		}

		// Simulate RestartPlayer having already placed the pawn BEFORE the profile is loaded on direct start.
		TestFalse(FString::Printf(TEXT("%s: profile not yet loaded before InitializeStandalonePlayerLoadoutIfReady"), CaseLabel),
			Save->HasLoadedAnyProfile());
		if (bUseRangeRoom)
		{
			GM->SetRoomMode(false);
		}
		else if (bSelectExplicitSpawn)
		{
			TestTrue(FString::Printf(TEXT("%s: explicit spawn marker selected"), CaseLabel), GM->SetActiveSpawnPoint(TEXT("0")));
		}
		const FVector PreLoadoutLoc = Pawn->GetActorLocation();
		TestTrue(FString::Printf(TEXT("%s: pawn starts away from SavedPos before profile load"), CaseLabel),
			FVector::Dist2D(PreLoadoutLoc, SavedPos) > 500.f);

		GM->InitializeStandalonePlayerLoadoutIfReady(PC);

		TestTrue(FString::Printf(TEXT("%s: profile loaded by InitializeStandalonePlayerLoadoutIfReady"), CaseLabel),
			Save->HasLoadedAnyProfile());
		const FVector FinalLoc = Pawn->GetActorLocation();
		if (!bUseRangeRoom && !bSelectExplicitSpawn)
		{
			TestTrue(FString::Printf(TEXT("%s: direct start restored saved position (got %.0f,%.0f,%.0f)"),
				CaseLabel, FinalLoc.X, FinalLoc.Y, FinalLoc.Z),
				FVector::Dist2D(FinalLoc, SavedPos) < 250.f && FMath::Abs(FinalLoc.Z - SavedPos.Z) < 200.f);
			const float YawDiff = FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - SavedYaw));
			TestTrue(FString::Printf(TEXT("%s: direct start restored saved yaw (diff=%.1f)"), CaseLabel, YawDiff),
				YawDiff < 5.f);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: explicit Spawn or shooting range takes precedence over saved position"), CaseLabel),
				FVector::Dist(FinalLoc, PreLoadoutLoc) < 10.f);
		}

		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	};

	RunDirectStartCase(TEXT("DirectGrayboxRestoresSavedPlace"), false, false);
	RunDirectStartCase(TEXT("ExplicitSpawnOverridesSavedPlace"), false, true);
	RunDirectStartCase(TEXT("ShootingRangeOverridesSavedPlace"), true, false);

	return !HasAnyErrors();
}

#endif
