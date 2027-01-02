#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Input/Events.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostConversationUi.h"
#include "OutpostDialog.h"
#include "OutpostEndingUi.h"
#include "OutpostEnemy.h"
#include "OutpostGameMode.h"
#include "OutpostHud.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostInventoryUi.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "Tests/AutomationCommon.h"
#include "UObject/UnrealType.h"

namespace
{
	FString MakeTempCoopTestDir()
	{
		return FPaths::ProjectSavedDir() / TEXT("AutomationTemp") / (TEXT("OutpostCoopTest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower));
	}

	AOutpostCharacter* SpawnCoopTestPlayer(
		UWorld* World,
		const FString& PlayerKey,
		const FString& DisplayName,
		const FVector& Location,
		APlayerController*& OutPC)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		OutPC = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(Location, FRotator::ZeroRotator, Params);
		if (OutPC && PS && Char)
		{
			OutPC->PlayerState = PS;
			PS->SetOwner(OutPC);
			PS->SetPlayerName(DisplayName);
			if (UOutpostInventoryComponent* Inv = PS->GetInventory())
			{
				Inv->InitializeLoadout(PlayerKey, false);
			}
			OutPC->Possess(Char);
			Char->SetPlayerState(PS);
		}
		return Char;
	}
}

// ============================================================================
// KO1 Punkt 1: Gruppen (2-5 Spieler, keine automatische Gruppe, Einladen/Annehmen/Ablehnen,
// Namen & Leben, Verlassen, Fortschritt/Gegner nur in der Naehe, Tod, Abbruch & Wiederkommen)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopPartyLifecycleTest,
	"Outpost.Coop.PartyLifecycleProximityDisconnectAndDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopPartyLifecycleTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create coop party test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSubsystem exists"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();

	const FString KeyA = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_party_player_a"));
	const FString KeyB = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_party_player_b"));
	const FString KeyC = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_party_player_c"));
	const FString KeySolo = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_party_player_solo"));

	APlayerController* PCA = nullptr;
	APlayerController* PCB = nullptr;
	APlayerController* PCC = nullptr;
	APlayerController* PCSolo = nullptr;
	AOutpostCharacter* CharA = SpawnCoopTestPlayer(World, KeyA, TEXT("Alpha"), FVector(-2000.f, -3500.f, 100.f), PCA);
	AOutpostCharacter* CharB = SpawnCoopTestPlayer(World, KeyB, TEXT("Bravo"), FVector(-1700.f, -3500.f, 100.f), PCB);
	AOutpostCharacter* CharC = SpawnCoopTestPlayer(World, KeyC, TEXT("Charlie"), FVector(6500.f, 6500.f, 100.f), PCC);
	AOutpostCharacter* CharSolo = SpawnCoopTestPlayer(World, KeySolo, TEXT("Delta"), FVector(-1800.f, -3500.f, 100.f), PCSolo);
	if (!TestNotNull(TEXT("CharA"), CharA) || !TestNotNull(TEXT("CharB"), CharB)
		|| !TestNotNull(TEXT("CharC"), CharC) || !TestNotNull(TEXT("CharSolo"), CharSolo))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	QuestSys->RegisterOrRestorePlayer(KeyA);
	QuestSys->RegisterOrRestorePlayer(KeyB);
	QuestSys->RegisterOrRestorePlayer(KeyC);
	QuestSys->RegisterOrRestorePlayer(KeySolo);

	// 1. Nobody is ever auto-enrolled into a party ("zusammen und doch allein").
	TestEqual(TEXT("Player A starts solo (PartyId 0)"), QuestSys->GetPlayerParty(KeyA), 0);
	TestEqual(TEXT("Player B starts solo (PartyId 0)"), QuestSys->GetPlayerParty(KeyB), 0);
	TestEqual(TEXT("Player C starts solo (PartyId 0)"), QuestSys->GetPlayerParty(KeyC), 0);
	TestEqual(TEXT("Player Solo starts solo (PartyId 0)"), QuestSys->GetPlayerParty(KeySolo), 0);

	// 2. Invite distance enforced (> 8 m fails), <= 8 m succeeds, decline clears invite cleanly.
	FString RejectReason;
	TestFalse(TEXT("Invite fails when target is too far (> 8m)"), QuestSys->InvitePlayerToParty(KeyA, KeyC, &RejectReason));
	TestEqual(TEXT("Reject reason is too_far"), RejectReason, FString(TEXT("too_far")));

	TestTrue(TEXT("A invites nearby B (3 m)"), QuestSys->InvitePlayerToParty(KeyA, KeyB));
	uint32 InviteIdB1 = 0;
	TestTrue(TEXT("B has pending invite with valid InviteId"), QuestSys->HasPendingPartyInvite(KeyB, nullptr, &InviteIdB1) && InviteIdB1 != 0);
	FOutpostReplicatedQuestSummary SumB;
	TestTrue(TEXT("Summary B shows pending invite"), QuestSys->GetPlayerSummary(KeyB, SumB) && SumB.bHasPendingPartyInvite);
	TestEqual(TEXT("Summary B carries matching PendingInviteId"), SumB.PendingInviteId, InviteIdB1);
	TestEqual(TEXT("Pending invite shows safe display name Alpha (never key/hash)"), SumB.PendingInviteFromName, FString(TEXT("Alpha")));
	TestFalse(TEXT("Pending invite name never leaks hash"), SumB.PendingInviteFromName.Contains(KeyA));

	// KO1-N4: Existing pending invite is never overwritten by another player, and wrong InviteId is rejected.
	TestFalse(TEXT("Solo cannot overwrite B's pending invite"), QuestSys->InvitePlayerToParty(KeySolo, KeyB, &RejectReason));
	TestEqual(TEXT("Overwrite rejected with target_has_pending_invite"), RejectReason, FString(TEXT("target_has_pending_invite")));
	TestFalse(TEXT("Stale/wrong InviteId cannot accept"), QuestSys->RespondToPartyInvite(KeyB, InviteIdB1 + 999u, true));

	TestTrue(TEXT("B declines invite by exact InviteId"), QuestSys->RespondToPartyInvite(KeyB, InviteIdB1, false));
	TestFalse(TEXT("Pending invite cleared after decline"), QuestSys->HasPendingPartyInvite(KeyB));
	TestEqual(TEXT("A remains solo after decline"), QuestSys->GetPlayerParty(KeyA), 0);
	TestEqual(TEXT("B remains solo after decline"), QuestSys->GetPlayerParty(KeyB), 0);

	// KO1-N4: 60-second cooldown blocks immediate re-invite from same inviter, then expires cleanly.
	TestFalse(TEXT("Immediate re-invite from A blocked by 60 s cooldown"), QuestSys->InvitePlayerToParty(KeyA, KeyB, &RejectReason));
	TestEqual(TEXT("Cooldown reject reason is invite_cooldown"), RejectReason, FString(TEXT("invite_cooldown")));
	// UOutpostQuestSubsystem::Tick clamps each step to 0.25 s; step 61.25 s cleanly.
	for (int32 t = 0; t < 245; ++t)
	{
		QuestSys->Tick(0.25f);
	}

	// 3. Re-invite & accept after cooldown: inviter leads party, both share PartyId > 0, safe names + live HP replicated.
	TestTrue(TEXT("A invites B again after cooldown"), QuestSys->InvitePlayerToParty(KeyA, KeyB));
	uint32 InviteIdB2 = 0;
	TestTrue(TEXT("B received new InviteId"), QuestSys->HasPendingPartyInvite(KeyB, nullptr, &InviteIdB2) && InviteIdB2 != InviteIdB1);
	TestTrue(TEXT("B accepts invite"), QuestSys->RespondToPartyInvite(KeyB, InviteIdB2, true));
	const int32 PartyId = QuestSys->GetPlayerParty(KeyA);
	TestTrue(TEXT("Party created with PartyId > 0"), PartyId > 0);
	TestEqual(TEXT("B joined A's party"), QuestSys->GetPlayerParty(KeyB), PartyId);
	TestEqual(TEXT("Inviter A leads the party"), QuestSys->GetPartyLeader(PartyId), KeyA);
	TestEqual(TEXT("Party size is 2"), QuestSys->GetPartyMemberCount(PartyId), 2);
	TestEqual(TEXT("Solo player stays untouched in PartyId 0"), QuestSys->GetPlayerParty(KeySolo), 0);

	// Non-leader B cannot invite C even when close; leader A can invite C up to max 5.
	CharC->SetActorLocation(FVector(-1850.f, -3500.f, 100.f));
	TestFalse(TEXT("Non-leader B cannot invite C"), QuestSys->InvitePlayerToParty(KeyB, KeyC, &RejectReason));
	TestEqual(TEXT("Non-leader rejected with not_leader"), RejectReason, FString(TEXT("not_leader")));
	TestTrue(TEXT("Leader A invites C"), QuestSys->InvitePlayerToParty(KeyA, KeyC));
	uint32 InviteIdC = 0;
	TestTrue(TEXT("C has pending invite"), QuestSys->HasPendingPartyInvite(KeyC, nullptr, &InviteIdC));
	TestTrue(TEXT("C accepts"), QuestSys->RespondToPartyInvite(KeyC, InviteIdC, true));
	TestEqual(TEXT("Party size is now 3"), QuestSys->GetPartyMemberCount(PartyId), 3);

	// Verify max party size = 5 (4th and 5th join with live nearby pawns, 6th rejected as party_full).
	const FString KeyD = TEXT("CoopMemberD");
	const FString KeyE = TEXT("CoopMemberE");
	const FString KeyF = TEXT("CoopMemberF");
	APlayerController* PCD = nullptr;
	APlayerController* PCE = nullptr;
	APlayerController* PCF = nullptr;
	SpawnCoopTestPlayer(World, KeyD, TEXT("Echo"), FVector(-1900.f, -3450.f, 100.f), PCD);
	SpawnCoopTestPlayer(World, KeyE, TEXT("Foxtrot"), FVector(-1950.f, -3450.f, 100.f), PCE);
	SpawnCoopTestPlayer(World, KeyF, TEXT("Golf"), FVector(-1850.f, -3450.f, 100.f), PCF);
	QuestSys->RegisterOrRestorePlayer(KeyD);
	QuestSys->RegisterOrRestorePlayer(KeyE);
	QuestSys->RegisterOrRestorePlayer(KeyF);
	TestTrue(TEXT("Leader invites 4th member D"), QuestSys->InvitePlayerToParty(KeyA, KeyD));
	uint32 InviteIdD = 0;
	TestTrue(TEXT("D has pending invite"), QuestSys->HasPendingPartyInvite(KeyD, nullptr, &InviteIdD));
	TestTrue(TEXT("D accepts"), QuestSys->RespondToPartyInvite(KeyD, InviteIdD, true));
	TestTrue(TEXT("Leader invites 5th member E"), QuestSys->InvitePlayerToParty(KeyA, KeyE));
	uint32 InviteIdE = 0;
	TestTrue(TEXT("E has pending invite"), QuestSys->HasPendingPartyInvite(KeyE, nullptr, &InviteIdE));
	TestTrue(TEXT("E accepts"), QuestSys->RespondToPartyInvite(KeyE, InviteIdE, true));
	TestEqual(TEXT("Party reaches max size 5"), QuestSys->GetPartyMemberCount(PartyId), 5);
	TestFalse(TEXT("6th member invite rejected when party is full"), QuestSys->InvitePlayerToParty(KeyA, KeyF, &RejectReason));
	TestEqual(TEXT("Full party rejected with party_full"), RejectReason, FString(TEXT("party_full")));
	TestTrue(TEXT("D leaves party"), QuestSys->LeaveParty(KeyD));
	TestTrue(TEXT("E leaves party"), QuestSys->LeaveParty(KeyE));

	// 4. Live health in party summary + death of teammate B + proximity-only kill sharing.
	FDamageEvent Dmg;
	CharB->TakeDamage(40.f, Dmg, nullptr, nullptr);
	FOutpostReplicatedQuestSummary SumA;
	TestTrue(TEXT("Summary A exists"), QuestSys->GetPlayerSummary(KeyA, SumA));
	TestTrue(TEXT("Summary A marks A as party leader"), SumA.bIsPartyLeader);
	bool bFoundBravoHp = false;
	for (const FOutpostReplicatedPartyMember& M : SumA.PartyMembers)
	{
		TestFalse(TEXT("Party member display name never exposes hash"), M.DisplayName.Contains(KeyB));
		if (M.DisplayName == TEXT("Bravo"))
		{
			bFoundBravoHp = true;
			TestTrue(TEXT("Bravo reduced HP reflected in Alpha's party summary"), M.Health < M.MaxHealth);
		}
	}
	TestTrue(TEXT("Bravo appears in Alpha's party member list"), bFoundBravoHp);

	// Move C far away (> 60 m) while A and B stay near the fight; place A, B, C, Solo on h2_clear_rooms.
	// JumpToQuest resets all progress, so jump A once, clone H2 state to B/C/Solo, and preserve A/B/C's party.
	CharC->SetActorLocation(FVector(7000.f, 7000.f, 100.f));
	TestTrue(TEXT("Jump A to h2_lower_level"), QuestSys->JumpToQuest(TEXT("h2_lower_level"), KeyA, false));
	TestTrue(TEXT("Complete h2_talk_garrity for A"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyA));
	FOutpostPlayerQuestSaveData H2Template;
	TestTrue(TEXT("Export H2 template from A"), QuestSys->ExportPlayerQuestSave(KeyA, H2Template));
	for (const FString& K : { KeyB, KeyC, KeySolo })
	{
		H2Template.PlayerKey = K;
		H2Template.PartyId = (K == KeySolo) ? 0 : PartyId;
		TestTrue(TEXT("Import H2 state for player"), QuestSys->ImportPlayerQuestSave(H2Template, false));
	}
	for (const FString& K : { KeyA, KeyB, KeyC })
	{
		QuestSys->SetPlayerParty(K, PartyId);
	}
	QuestSys->SetPlayerParty(KeySolo, 0);
	FActorSpawnParameters EnemyParams;
	EnemyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Runner = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-1900.f, -3500.f, 100.f), FRotator::ZeroRotator, EnemyParams);
	if (TestNotNull(TEXT("Spawned H2 runner"), Runner))
	{
		Runner->Activate(0, FVector(-1900.f, -3500.f, 100.f));
		Runner->SetQuestEnemyTag(TEXT("Enemy.H2.LowerLevel"));
		Runner->RecordDamageContributor(CharA);
		Runner->ApplyHit(0, Runner->GetMaxHealth() + 50.f, FVector::ForwardVector, 10.f);
	}
	FOutpostReplicatedQuestSummary SumAfterA, SumAfterB, SumAfterC, SumAfterSolo;
	QuestSys->GetPlayerSummary(KeyA, SumAfterA);
	QuestSys->GetPlayerSummary(KeyB, SumAfterB);
	QuestSys->GetPlayerSummary(KeyC, SumAfterC);
	QuestSys->GetPlayerSummary(KeySolo, SumAfterSolo);
	TestEqual(TEXT("Killer A received kill progress"), SumAfterA.ProgressCurrent, 1);
	TestEqual(TEXT("Nearby party mate B received kill progress"), SumAfterB.ProgressCurrent, 1);
	TestEqual(TEXT("Far-away party mate C (>60m) did NOT receive kill progress"), SumAfterC.ProgressCurrent, 0);
	TestEqual(TEXT("Nearby solo player (PartyId 0) did NOT receive kill progress"), SumAfterSolo.ProgressCurrent, 0);

	// 5. Teammate B dies -> still in party; B disconnects & reconnects -> STILL in party!
	CharB->TakeDamage(500.f, Dmg, nullptr, nullptr);
	TestEqual(TEXT("Downed/dead B remains in party"), QuestSys->GetPlayerParty(KeyB), PartyId);
	QuestSys->NotifyPlayerDisconnected(KeyB);
	TestEqual(TEXT("Disconnected B keeps PartyId for reconnect"), QuestSys->GetPlayerParty(KeyB), PartyId);
	QuestSys->RegisterOrRestorePlayer(KeyB);
	TestEqual(TEXT("Reconnected B is immediately back in same party"), QuestSys->GetPlayerParty(KeyB), PartyId);

	// 6. Leader A leaves 3-player party -> leadership transfers cleanly; B leaves 2-player party -> dissolves cleanly.
	TestTrue(TEXT("Leader A leaves 3-player party"), QuestSys->LeaveParty(KeyA));
	TestEqual(TEXT("A is now solo"), QuestSys->GetPlayerParty(KeyA), 0);
	TestEqual(TEXT("Remaining 2 players stay in party"), QuestSys->GetPartyMemberCount(PartyId), 2);
	TestFalse(TEXT("Leadership transferred away from A"), QuestSys->GetPartyLeader(PartyId) == KeyA);

	TestTrue(TEXT("B leaves remaining 2-player party"), QuestSys->LeaveParty(KeyB));
	TestEqual(TEXT("B is now solo"), QuestSys->GetPlayerParty(KeyB), 0);
	TestEqual(TEXT("Last single member C automatically dissolved to solo"), QuestSys->GetPlayerParty(KeyC), 0);

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// KO1 Punkt 2: Server speichert & laedt Questfortschritt je Spieler an jeder Hauptquest,
// Korruptionsschutz (.bak + Quarantaene) und Ort-vs-Fortschritt-Pruefung
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopServerQuestPersistenceTest,
	"Outpost.Coop.ServerQuestPersistenceCorruptFallbackAndRestartEveryMainQuest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopServerQuestPersistenceTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempCoopTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString HashA = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_persist_seed_alpha"));
	const FString HashB = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_persist_seed_bravo"));

	// 1. Server restart at EVERY main quest (H1, H2, H2b, H7, H8, H9): progress persists per player across full world teardown!
	const TArray<FName> MainQuests = {
		FName(TEXT("h1_impact")),
		FName(TEXT("h2_lower_level")),
		FName(TEXT("h2b_east_gun")),
		FName(TEXT("h7_great_wave")),
		FName(TEXT("h8_down_into_nest")),
		FName(TEXT("h9_report")),
	};

	for (const FName TargetQuest : MainQuests)
	{
		// Server Boot 1: Player A reaches TargetQuest, Player B stays on h1_impact -> disconnect / shutdown saves both.
		{
			FTestWorldWrapper Server1;
			if (!TestTrue(TEXT("Create Server1 world"), Server1.CreateTestWorld(EWorldType::Game)))
			{
				IFileManager::Get().DeleteDirectory(*TempDir, false, true);
				return false;
			}
			Server1.BeginPlayInTestWorld();
			UWorld* W1 = Server1.GetTestWorld();
			UOutpostSaveSubsystem* Save1 = UOutpostSaveSubsystem::Find(W1);
			UOutpostQuestSubsystem* Quest1 = UOutpostQuestSubsystem::Find(W1);
			if (TestNotNull(TEXT("Save1"), Save1) && TestNotNull(TEXT("Quest1"), Quest1))
			{
				Save1->SetStorageDirectoryOverrideForTests(TempDir);
				Quest1->SetForcePerPlayerServerStorageForTests(true);
				Quest1->SetAutoSaveEnabled(true);
				Quest1->RegisterOrRestorePlayer(HashA);
				Quest1->RegisterOrRestorePlayer(HashB);
				TestTrue(*FString::Printf(TEXT("Advance A to %s"), *TargetQuest.ToString()),
					Quest1->JumpToQuest(TargetQuest, HashA, false));
				TestTrue(*FString::Printf(TEXT("Persist A at %s"), *TargetQuest.ToString()),
					Quest1->SavePlayerProgressToSaveSubsystem(HashA));
				TestTrue(TEXT("Persist B at h1_impact"), Quest1->SavePlayerProgressToSaveSubsystem(HashB));
			}
			Server1.DestroyTestWorld(false);
		}

		// Server Boot 2 (fresh restart!): reconnect A and B -> A resumes at TargetQuest, B stays at h1_impact!
		{
			FTestWorldWrapper Server2;
			if (!TestTrue(TEXT("Create Server2 world"), Server2.CreateTestWorld(EWorldType::Game)))
			{
				IFileManager::Get().DeleteDirectory(*TempDir, false, true);
				return false;
			}
			Server2.BeginPlayInTestWorld();
			UWorld* W2 = Server2.GetTestWorld();
			UOutpostSaveSubsystem* Save2 = UOutpostSaveSubsystem::Find(W2);
			UOutpostQuestSubsystem* Quest2 = UOutpostQuestSubsystem::Find(W2);
			if (TestNotNull(TEXT("Save2"), Save2) && TestNotNull(TEXT("Quest2"), Quest2))
			{
				Save2->SetStorageDirectoryOverrideForTests(TempDir);
				Quest2->SetForcePerPlayerServerStorageForTests(true);
				Quest2->SetAutoSaveEnabled(true);
				Quest2->RegisterOrRestorePlayer(HashA);
				Quest2->RegisterOrRestorePlayer(HashB);

				FOutpostReplicatedQuestSummary SumA, SumB;
				TestTrue(TEXT("A summary exists after server restart"), Quest2->GetPlayerSummary(HashA, SumA));
				TestTrue(TEXT("B summary exists after server restart"), Quest2->GetPlayerSummary(HashB, SumB));
				if (TargetQuest == FName(TEXT("h2b_east_gun")))
				{
					TestTrue(TEXT("A restored past h2_lower_level on restart"), Quest2->IsQuestCompletedForPlayer(HashA, FName(TEXT("h2_lower_level"))));
				}
				else
				{
					TestEqual(*FString::Printf(TEXT("A restored exact main quest %s after restart"), *TargetQuest.ToString()),
						SumA.PrimaryQuestId, TargetQuest);
				}
				TestEqual(TEXT("B remained isolated at h1_impact"), SumB.PrimaryQuestId, FName(TEXT("h1_impact")));
			}
			Server2.DestroyTestWorld(false);
		}
	}

	// 2. Corrupt quest file with valid .bak -> recovers cleanly from .bak!
	{
		FTestWorldWrapper ServerBak;
		if (TestTrue(TEXT("Create ServerBak world"), ServerBak.CreateTestWorld(EWorldType::Game)))
		{
			ServerBak.BeginPlayInTestWorld();
			UWorld* W = ServerBak.GetTestWorld();
			UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(W);
			UOutpostQuestSubsystem* Quest = UOutpostQuestSubsystem::Find(W);
			if (Save && Quest)
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Quest->SetForcePerPlayerServerStorageForTests(true);
				Quest->RegisterOrRestorePlayer(HashA);
				Quest->JumpToQuest(FName(TEXT("h8_down_into_nest")), HashA, false);
				TestTrue(TEXT("Save 1 writes main quest file"), Quest->SavePlayerProgressToSaveSubsystem(HashA));
				TestTrue(TEXT("Save 2 rotates valid .bak"), Quest->SavePlayerProgressToSaveSubsystem(HashA));
				const FString QuestPath = Save->GetServerPlayerQuestFilePath(HashA);
				TestTrue(TEXT("Corrupt main quest file"), FFileHelper::SaveStringToFile(TEXT("CORRUPT_GARBAGE_BYTES"), *QuestPath));
			}
			ServerBak.DestroyTestWorld(false);
		}
		FTestWorldWrapper ServerRecover;
		if (TestTrue(TEXT("Create ServerRecover world"), ServerRecover.CreateTestWorld(EWorldType::Game)))
		{
			ServerRecover.BeginPlayInTestWorld();
			UWorld* W = ServerRecover.GetTestWorld();
			UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(W);
			UOutpostQuestSubsystem* Quest = UOutpostQuestSubsystem::Find(W);
			if (Save && Quest)
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				Quest->SetForcePerPlayerServerStorageForTests(true);
				Quest->RegisterOrRestorePlayer(HashA);
				FOutpostReplicatedQuestSummary Sum;
				TestTrue(TEXT("Recovered H8 from .bak cleanly"),
					Quest->GetPlayerSummary(HashA, Sum) && Sum.PrimaryQuestId == FName(TEXT("h8_down_into_nest")));
			}
			ServerRecover.DestroyTestWorld(false);
		}
	}

	// 3. Corrupt BOTH main and .bak while saved WorldPlace is inside the Nest ->
	//    quarantines corrupt file, falls back to H1, and redirects Nest location to H1 safe checkpoint!
	{
		FTestWorldWrapper ServerCorrupt;
		if (TestTrue(TEXT("Create ServerCorrupt world"), ServerCorrupt.CreateTestWorld(EWorldType::Game)))
		{
			ServerCorrupt.BeginPlayInTestWorld();
			UWorld* W = ServerCorrupt.GetTestWorld();
			UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(W);
			UOutpostQuestSubsystem* Quest = UOutpostQuestSubsystem::Find(W);
			if (Save && Quest)
			{
				Save->SetStorageDirectoryOverrideForTests(TempDir);
				const FString QuestPath = Save->GetServerPlayerQuestFilePath(HashA);
				TestTrue(TEXT("Corrupt main quest file"), FFileHelper::SaveStringToFile(TEXT("BAD_MAIN"), *QuestPath));
				TestTrue(TEXT("Corrupt .bak quest file"), FFileHelper::SaveStringToFile(TEXT("BAD_BAK"), *(QuestPath + TEXT(".bak"))));
				TestTrue(TEXT("Seed Nest world place"), Save->SaveServerPlayerWorldPlace(HashA, FVector(-2200.f, 1800.f, -2600.f), 0.f, FName(TEXT("nest6_hoehle"))));

				Quest->SetForcePerPlayerServerStorageForTests(true);
				Quest->RegisterOrRestorePlayer(HashA);
				TestTrue(TEXT("Corrupt quest file detected & quarantined"), Quest->WasLastServerQuestLoadCorrupt());
				TestFalse(TEXT("Nest saved place is INCOMPATIBLE with H1 progress"),
					Quest->IsSavedLocationCompatibleWithProgress(HashA, FVector(-2200.f, 1800.f, -2600.f), FName(TEXT("nest6_hoehle"))));
				TestTrue(TEXT("Landing deck saved place IS compatible with H1 progress"),
					Quest->IsSavedLocationCompatibleWithProgress(HashA, FVector(-3800.f, -21200.f, 900.f), FName(TEXT("aussen_deck"))));

				FTransform SafeTf;
				TestTrue(TEXT("Safe H1 respawn transform resolved"), Quest->ResolveSafeRespawnTransform(HashA, SafeTf));
				TestTrue(TEXT("Safe H1 respawn is above ground at Landing Pod (Y < -19000, Z > 0)"),
					SafeTf.GetLocation().Y < -19000.f && SafeTf.GetLocation().Z > 0.f);
			}
			ServerCorrupt.DestroyTestWorld(false);
		}
	}

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return !HasAnyErrors();
}

// ============================================================================
// KO1 Punkt 3: Verbindungsabbruch im Aufzug -> sichere Rueckkehr am oberen Ausgang
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopLiftDisconnectSafetyTest,
	"Outpost.Coop.LiftDisconnectMidShaftRedirectsToTopExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopLiftDisconnectSafetyTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempCoopTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create lift disconnect test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	AOutpostGameMode* GM = World->GetAuthGameMode<AOutpostGameMode>();
	if (!TestNotNull(TEXT("Save"), Save) || !TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("GameMode"), GM))
	{
		WorldWrapper.DestroyTestWorld(false);
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
		return false;
	}

	Save->SetStorageDirectoryOverrideForTests(TempDir);
	QuestSys->SetForcePerPlayerServerStorageForTests(true);
	GM->SetRequireAuthForTests(true);

	const FString HashLift = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("synthetic_lift_disconnect_seed"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Part A: Player authenticates on H8, rides mid-shaft (800, 3500, -600), disconnects -> Logout stores safe top exit!
	APlayerController* PC1 = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Pawn1 = World->SpawnActor<AOutpostCharacter>(FVector(800.f, 3500.f, -600.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("PC1"), PC1) && TestNotNull(TEXT("Pawn1"), Pawn1))
	{
		PC1->Possess(Pawn1);
		FString RejectReason;
		TestTrue(TEXT("PC1 authenticates"), GM->RegisterAuthenticatedPlayer(PC1, HashLift, RejectReason));
		QuestSys->JumpToQuest(FName(TEXT("h8_down_into_nest")), HashLift, false);
		QuestSys->SavePlayerProgressToSaveSubsystem(HashLift);
		Pawn1->SetActorLocation(FVector(800.f, 3500.f, -600.f));
		GM->Logout(PC1);

		FOutpostWorldPlaceSave SavedAfterLogout;
		TestTrue(TEXT("Logout persisted world place"), Save->LoadServerPlayerWorldPlace(HashLift, SavedAfterLogout));
		TestTrue(TEXT("Logout redirected mid-shaft position safely to top exit (Z >= -50)"), SavedAfterLogout.PositionCm.Z >= -50.f);
	}

	// Part B: Even if a raw mid-shaft save exists on disk (e.g. hard crash), RegisterAuthenticatedPlayer redirects safely!
	TestTrue(TEXT("Seed raw mid-shaft place on disk"),
		Save->SaveServerPlayerWorldPlace(HashLift, FVector(800.f, 3500.f, -600.f), 0.f, FName(TEXT("nest_schacht"))));
	APlayerController* PC2 = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Pawn2 = World->SpawnActor<AOutpostCharacter>(FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("PC2"), PC2) && TestNotNull(TEXT("Pawn2"), Pawn2))
	{
		PC2->Possess(Pawn2);
		FString RejectReason;
		TestTrue(TEXT("PC2 re-authenticates"), GM->RegisterAuthenticatedPlayer(PC2, HashLift, RejectReason));
		const FVector FinalLoc = Pawn2->GetActorLocation();
		const FVector ExpectedTop = OutpostLiftRules::ResolveSafeTopExitPosition(FVector(-4600.f, 2000.f, 0.f));
		TestTrue(*FString::Printf(TEXT("Rejoin redirected raw mid-shaft save safely to top exit (got %.0f,%.0f,%.0f)"),
			FinalLoc.X, FinalLoc.Y, FinalLoc.Z),
			FinalLoc.Z >= -50.f && FVector::Dist2D(FinalLoc, ExpectedTop) < 400.f);
	}

	WorldWrapper.DestroyTestWorld(false);
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return !HasAnyErrors();
}

// ============================================================================
// KO1 Punkt 4: Gespraeche & Ende (eine H9-11-Pause, H9-12..H9-14 komplett vor Titel,
// H2-14-Auswahl auch im Kampf, Ueberspringen trifft nie die naechste Zeile)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopDialogAndEndingSyncTest,
	"Outpost.Coop.DialogServerPacingSingleH911PauseH214InCombatAndSafeSkip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopDialogAndEndingSyncTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create coop dialog sync test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostConversationSubsystem* Conv = UOutpostConversationSubsystem::Get(World);
	UOutpostEndingSubsystem* Ending = UOutpostEndingSubsystem::Get(World);
	if (!TestNotNull(TEXT("Dialog"), Dialog) || !TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("Conv"), Conv) || !TestNotNull(TEXT("Ending"), Ending))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();
	Dialog->ResetDialogState();

	// 1. Skip with stale ExpectedLineId/Serial NEVER skips the next line!
	const FString KeySkipGuard = TEXT("SkipGuardHero");
	TestTrue(TEXT("Trigger Dialog.H2.LastDoor"), Dialog->TriggerDialogForPlayer(KeySkipGuard, TEXT("Dialog.H2.LastDoor")) >= 2);
	FOutpostDialogActiveSubtitle Sub0;
	TestTrue(TEXT("Starts on H2-08"), Dialog->GetCurrentSubtitleForPlayer(KeySkipGuard, Sub0) && Sub0.LineId == FName(TEXT("H2-08")));
	const uint32 Serial0 = Sub0.Serial;
	// Server advances cleanly to H2-09.
	TestTrue(TEXT("Server advances H2-08 -> H2-09"), Dialog->AdvanceLineForPlayer(KeySkipGuard, FName(TEXT("H2-08")), Serial0));
	FOutpostDialogActiveSubtitle Sub1;
	TestTrue(TEXT("Now active on H2-09"), Dialog->GetCurrentSubtitleForPlayer(KeySkipGuard, Sub1) && Sub1.LineId == FName(TEXT("H2-09")));
	// Delayed client skip/advance for H2-08 arrives -> MUST be ignored so H2-09 stays untouched!
	Dialog->SkipCurrentLineForPlayer(KeySkipGuard, FName(TEXT("H2-08")), Serial0);
	TestFalse(TEXT("Stale AdvanceLineForPlayer for H2-08 returns false"), Dialog->AdvanceLineForPlayer(KeySkipGuard, FName(TEXT("H2-08")), Serial0));
	FOutpostDialogActiveSubtitle SubAfterStale;
	TestTrue(TEXT("H2-09 is still active (stale skip never hit next line)"),
		Dialog->GetCurrentSubtitleForPlayer(KeySkipGuard, SubAfterStale) && SubAfterStale.LineId == FName(TEXT("H2-09")));

	// 2. Choice line H2-14 opens conversation UI EVEN WHEN player is in active combat!
	const FString KeyCombat = TEXT("CombatChoiceHero");
	APlayerController* LocalPC = World->GetFirstPlayerController();
	AOutpostCharacter* CombatChar = nullptr;
	if (LocalPC)
	{
		FActorSpawnParameters CombatParams;
		CombatParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CombatChar = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, CombatParams);
		if (CombatChar)
		{
			LocalPC->Possess(CombatChar);
		}
	}
	else
	{
		APlayerController* PCCombat = nullptr;
		CombatChar = SpawnCoopTestPlayer(World, KeyCombat, TEXT("CombatHero"), FVector(0.f, 0.f, 100.f), PCCombat);
	}
	if (TestNotNull(TEXT("CombatChar"), CombatChar))
	{
		FDamageEvent Dmg;
		CombatChar->TakeDamage(15.f, Dmg, nullptr, nullptr);
		TestTrue(TEXT("Player is in active combat (HurtAge < 4s)"), CombatChar->GetHurtAge() >= 0.f && CombatChar->GetHurtAge() < 4.0f);
		TestTrue(TEXT("Trigger Dialog.H2.LastDoor for combat player"), Dialog->TriggerDialogForPlayer(KeyCombat, TEXT("Dialog.H2.LastDoor")) >= 7);
		Dialog->SkipToNextChoiceOrEndForPlayer(KeyCombat);
		FOutpostDialogActiveSubtitle ChoiceSub;
		TestTrue(TEXT("Active line is H2-14 waiting for choice"),
			Dialog->GetCurrentSubtitleForPlayer(KeyCombat, ChoiceSub) && ChoiceSub.LineId == FName(TEXT("H2-14")) && ChoiceSub.bWaitingForChoice);
		TestTrue(TEXT("H2-14 choice UI opens even during combat"), Conv->TrySyncFromDialogChannel(World, KeyCombat));
		TestTrue(TEXT("Conversation UI is active at H2-14"), Conv->IsConversationActive() && Conv->GetStateMachine().CurrentLineHasChoices());
		Conv->HandleSelectChoice(0);
		Conv->AbortConversation(TEXT("CleanupCombatChoiceTest"));
	}

	// 3. Replicated H2-14 choice line NEVER expires on client while bWaitingForChoice == true.
	Dialog->ApplyReplicatedDialog(
		FName(TEXT("H2-14")), TEXT("Lowe"), TEXT("Are you my relief?"), TEXT("Bist du meine Abloesung?"),
		100, false, 1.5f, 0.0, 7777, true, true);
	Dialog->Tick(5.0f);
	FOutpostDialogActiveSubtitle ClientChoice;
	TestTrue(TEXT("Replicated H2-14 stays active after 5s while waiting for choice"),
		Dialog->GetCurrentSubtitle(ClientChoice) && ClientChoice.LineId == FName(TEXT("H2-14")) && ClientChoice.bWaitingForChoice);

	// 4. Single H9-11 pause (2.6 s) & H9-12..H9-14 shown in full before TitleCard!
	QuestSys->ResetAllProgress();
	Dialog->ResetDialogState();
	const FString KeyH9 = TEXT("CoopEndingMate");
	TestTrue(TEXT("Jump to h9_report"), QuestSys->JumpToQuest(FName(TEXT("h9_report")), KeyH9, false));
	TestTrue(TEXT("Complete h9_walk_outpost"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyH9));
	// Drain H9-01..H9-02 (Dialog.H9.CourtyardWalk) before talking to Garrity on the roof so H9-03 starts immediately.
	for (int32 i = 0; i < 4; ++i)
	{
		FOutpostDialogActiveSubtitle WalkSub;
		if (!Dialog->GetCurrentSubtitleForPlayer(KeyH9, WalkSub))
		{
			break;
		}
		Dialog->AdvanceLineForPlayer(KeyH9, WalkSub.LineId, WalkSub.Serial);
	}
	TestTrue(TEXT("Complete h9_report_foreman"), QuestSys->CompleteCurrentObjectiveForPlayer(KeyH9));

	// Advance H9-03..H9-10 -> H9-11
	for (int32 i = 0; i < 8; ++i)
	{
		FOutpostDialogActiveSubtitle Cur;
		if (Dialog->GetCurrentSubtitleForPlayer(KeyH9, Cur))
		{
			Dialog->AdvanceLineForPlayer(KeyH9, Cur.LineId, Cur.Serial);
			Ending->SyncLiveDialogAndQuest(World, KeyH9);
		}
	}
	FOutpostDialogActiveSubtitle SubH911;
	TestTrue(TEXT("Reached H9-11"), Dialog->GetCurrentSubtitleForPlayer(KeyH9, SubH911) && SubH911.LineId == FName(TEXT("H9-11")));
	TestEqual(TEXT("RoofScene active at H9-11"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);

	// Finish H9-11 -> enters single 2.6 s pause (SetPlayerConversationPaused is a no-op, so NO double pause!).
	Dialog->AdvanceLineForPlayer(KeyH9, FName(TEXT("H9-11")), SubH911.Serial);
	Ending->SyncLiveDialogAndQuest(World, KeyH9);
	FString Spk, Txt;
	TestFalse(TEXT("Subtitle empty during single 2.6s H9-11 horizon beat"), Ending->GetActiveRoofSubtitle(Spk, Txt));

	// Tick 2.8 seconds: pause finishes ONCE -> H9-12 appears immediately (never 11.8s double pause!).
	for (int32 t = 0; t < 28; ++t)
	{
		Dialog->Tick(0.1f);
		QuestSys->Tick(0.1f);
		Ending->Tick(0.1f);
		Ending->SyncLiveDialogAndQuest(World, KeyH9);
	}
	TestTrue(TEXT("H9-12 subtitle is visible immediately after single 2.6s pause"), Ending->GetActiveRoofSubtitle(Spk, Txt));
	TestEqual(TEXT("All 3 horizon beacons lit by server"), QuestSys->GetEndingHorizonState().LitCount, 3);
	TestEqual(TEXT("Still in RoofScene while H9-12..H9-14 play (TitleCard has NOT cut them off)"), Ending->GetPhase(), EOutpostEndingPhase::RoofScene);

	// Verify H9-12, H9-13, H9-14 all play visibly before TitleCard triggers!
	bool bSawH912 = false, bSawH913 = false, bSawH914 = false;
	for (int32 t = 0; t < 200 && Ending->GetPhase() == EOutpostEndingPhase::RoofScene; ++t)
	{
		FOutpostDialogActiveSubtitle Cur;
		if (Dialog->GetCurrentSubtitleForPlayer(KeyH9, Cur))
		{
			if (Cur.LineId == FName(TEXT("H9-12")) && Ending->GetActiveRoofSubtitle(Spk, Txt)) { bSawH912 = true; }
			if (Cur.LineId == FName(TEXT("H9-13")) && Ending->GetActiveRoofSubtitle(Spk, Txt)) { bSawH913 = true; }
			if (Cur.LineId == FName(TEXT("H9-14")) && Ending->GetActiveRoofSubtitle(Spk, Txt)) { bSawH914 = true; }
		}
		Dialog->Tick(0.1f);
		QuestSys->Tick(0.1f);
		Ending->Tick(0.1f);
		Ending->SyncLiveDialogAndQuest(World, KeyH9);
	}
	TestTrue(TEXT("Player saw H9-12 before TitleCard"), bSawH912);
	TestTrue(TEXT("Player saw H9-13 before TitleCard"), bSawH913);
	TestTrue(TEXT("Player saw H9-14 before TitleCard"), bSawH914);
	TestEqual(TEXT("TitleCard starts cleanly AFTER H9-14 finishes"), Ending->GetPhase(), EOutpostEndingPhase::TitleCard);
	Ending->KeepPlaying();

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// KO1 Punkt 5: Ende H9 auf dem Dach zieht nur Gruppenmitglieder auf dem Dach mit
// und benachrichtigt uebrige unten, die nachkommen koennen
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopH9RoofPartyScopeTest,
	"Outpost.Coop.H9RoofOnlyPullsRoofPartyMembersAndNotifiesBelow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopH9RoofPartyScopeTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create H9 roof coop test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();

	const FString RoofAKey = TEXT("RoofPlayerA");
	const FString RoofBKey = TEXT("RoofPlayerB");
	const FString GroundCKey = TEXT("GroundPlayerC");
	APlayerController* PCA = nullptr;
	APlayerController* PCB = nullptr;
	APlayerController* PCC = nullptr;
	AOutpostCharacter* CharA = SpawnCoopTestPlayer(World, RoofAKey, TEXT("RoofA"), FVector(0.f, 2100.f, 2400.f), PCA);
	AOutpostCharacter* CharB = SpawnCoopTestPlayer(World, RoofBKey, TEXT("RoofB"), FVector(200.f, 2100.f, 2400.f), PCB);
	AOutpostCharacter* CharC = SpawnCoopTestPlayer(World, GroundCKey, TEXT("GroundC"), FVector(1400.f, 1400.f, 200.f), PCC);
	if (!TestNotNull(TEXT("CharA"), CharA) || !TestNotNull(TEXT("CharB"), CharB) || !TestNotNull(TEXT("CharC"), CharC))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Jump RoofA to h9_report once (JumpToQuest resets all progress), then clone H9 state to RoofB and GroundC.
	TestTrue(TEXT("Jump RoofA to h9_report"), QuestSys->JumpToQuest(FName(TEXT("h9_report")), RoofAKey, false));
	TestTrue(TEXT("Complete h9_walk_outpost for RoofA"), QuestSys->CompleteCurrentObjectiveForPlayer(RoofAKey));
	FOutpostPlayerQuestSaveData H9Template;
	TestTrue(TEXT("Export H9 template from RoofA"), QuestSys->ExportPlayerQuestSave(RoofAKey, H9Template));
	for (const FString& K : { RoofBKey, GroundCKey })
	{
		H9Template.PlayerKey = K;
		TestTrue(TEXT("Import H9 state for teammate"), QuestSys->ImportPlayerQuestSave(H9Template, false));
	}
	for (const FString& K : { RoofAKey, RoofBKey, GroundCKey })
	{
		QuestSys->SetPlayerParty(K, 42);
	}

	// RoofA talks to Garrity on the roof (0, 2100, 2400).
	TestTrue(TEXT("RoofA interacts with Garrity on roof"),
		QuestSys->NotifyPlayerInteractByKey(RoofAKey, FVector(0.f, 2100.f, 2400.f)));

	TestTrue(TEXT("RoofA started H9 ending"), QuestSys->HasPlayerPendingEnding(RoofAKey));
	TestTrue(TEXT("RoofB on roof ALSO started H9 ending"), QuestSys->HasPlayerPendingEnding(RoofBKey));
	TestFalse(TEXT("GroundC downstairs was NOT pulled into H9 ending"), QuestSys->HasPlayerPendingEnding(GroundCKey));
	TestFalse(TEXT("GroundC has NOT completed h9_report yet"), QuestSys->IsQuestCompletedForPlayer(GroundCKey, FName(TEXT("h9_report"))));

	FOutpostReplicatedQuestSummary SumGround;
	TestTrue(TEXT("GroundC summary exists"), QuestSys->GetPlayerSummary(GroundCKey, SumGround));
	TestEqual(TEXT("GroundC received roof waiting notice"), SumGround.ActiveDialog.LineId, FName(TEXT("H9.RoofWaitingNotice")));

	// GroundC climbs up to the roof and talks to Garrity -> joins the finale cleanly!
	CharC->SetActorLocation(FVector(0.f, 2100.f, 2400.f));
	TestTrue(TEXT("GroundC can now talk to Garrity on the roof"),
		QuestSys->NotifyPlayerInteractByKey(GroundCKey, FVector(0.f, 2100.f, 2400.f)));
	TestTrue(TEXT("GroundC started H9 ending after climbing up"), QuestSys->HasPlayerPendingEnding(GroundCKey));

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// KO1 Punkte 6, 7 & 8: Remote-Client-[E]-Hinweise (H2b-Teile & Nebenziele),
// Patience bPatienceUnlocked OnRep und Listen-Server-Host-Authentifizierung
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopClientPromptsPatienceOnRepAndHostAuthTest,
	"Outpost.Coop.RemoteClientInteractPromptsPatienceOnRepAndHostAuth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopClientPromptsPatienceOnRepAndHostAuthTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create KO1 6/7/8 test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	AOutpostGameMode* GM = World->GetAuthGameMode<AOutpostGameMode>();
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("QuestData"), QuestData) || !TestNotNull(TEXT("GM"), GM))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();

	// --- Punkt 6: Remote-client [E] prompts hide collected H2b parts and show all open side objectives ---
	const FString ClientKey = TEXT("RemoteClientMate");
	QuestSys->RegisterOrRestorePlayer(ClientKey);
	TestTrue(TEXT("Jump to h2b_east_gun (unlocks all 3 H2b quests)"), QuestSys->JumpToQuest(FName(TEXT("h2b_east_gun")), ClientKey, false));

	const FOutpostQuestDef* EastGunDef = QuestData->FindQuest(FName(TEXT("h2b_east_gun")));
	if (TestNotNull(TEXT("h2b_east_gun def"), EastGunDef) && TestTrue(TEXT("has collect objective with >= 2 parts"),
		!EastGunDef->Objectives.IsEmpty() && EastGunDef->Objectives[0].Parts.Num() >= 2))
	{
		const FOutpostQuestPartDef& Part0 = EastGunDef->Objectives[0].Parts[0];
		const FOutpostQuestPartDef& Part1 = EastGunDef->Objectives[0].Parts[1];
		const FVector Part0Loc = UOutpostQuestData::ResolveLocation(World, Part0.MarkerName, Part0.Location);
		const FVector Part1Loc = UOutpostQuestData::ResolveLocation(World, Part1.MarkerName, Part1.Location);

		// Collect Part 0.
		TestTrue(TEXT("Collect first H2b gun part"), QuestSys->NotifyPlayerInteractByKey(ClientKey, Part0Loc));

		FOutpostReplicatedQuestSummary ClientSum;
		TestTrue(TEXT("Client summary populated"), QuestSys->GetPlayerSummary(ClientKey, ClientSum));
		TestTrue(TEXT("ActionableInteractTargets replicated"), !ClientSum.ActionableInteractTargets.IsEmpty());

		FString PromptLabel;
		// Remote-client path passes OptionalAuthorityEntries = nullptr!
		TestFalse(TEXT("Collected H2b part shows NO [E] prompt on remote client"),
			OutpostHudLayout::FindInteractPromptInRange(World, QuestData, Part0Loc, nullptr, &ClientSum, true, PromptLabel));
		TestTrue(TEXT("Uncollected H2b part DOES show [E] prompt on remote client"),
			OutpostHudLayout::FindInteractPromptInRange(World, QuestData, Part1Loc, nullptr, &ClientSum, true, PromptLabel) && !PromptLabel.IsEmpty());

		// Open side objective (e.g. h2b_speaker_south at [-700, 6500, 200]) ALSO shows [E] prompt on remote client!
		TestTrue(TEXT("Open side objective h2b_speaker_south shows [E] prompt on remote client"),
			OutpostHudLayout::FindInteractPromptInRange(World, QuestData, FVector(-700.f, 6500.f, 200.f), nullptr, &ClientSum, true, PromptLabel)
			&& !PromptLabel.IsEmpty());
	}

	// --- Punkt 7: bPatienceUnlocked has RepNotify OnRep_PatienceUnlocked and updates mag/slot immediately ---
	const FProperty* UnlockProp = AOutpostCharacter::StaticClass()->FindPropertyByName(FName(TEXT("bPatienceUnlocked")));
	const UFunction* OnRepFn = AOutpostCharacter::StaticClass()->FindFunctionByName(FName(TEXT("OnRep_PatienceUnlocked")));
	TestNotNull(TEXT("bPatienceUnlocked property exists"), UnlockProp);
	TestNotNull(TEXT("OnRep_PatienceUnlocked UFUNCTION exists"), OnRepFn);
	if (UnlockProp)
	{
		TestEqual(TEXT("bPatienceUnlocked uses ReplicatedUsing=OnRep_PatienceUnlocked"),
			UnlockProp->RepNotifyFunc, FName(TEXT("OnRep_PatienceUnlocked")));
	}

	APlayerController* PCPat = nullptr;
	AOutpostCharacter* PatChar = SpawnCoopTestPlayer(World, TEXT("PatienceOnRepHero"), TEXT("PatHero"), FVector(0.f, 0.f, 100.f), PCPat);
	if (TestNotNull(TEXT("PatChar"), PatChar))
	{
		if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(PatChar))
		{
			Inv->ServerGrantQuestItem(FName(TEXT("patience")), 1, 0, true);
		}
		TestFalse(TEXT("Patience starts locked"), PatChar->HasPatienceUnlocked());
		TestEqual(TEXT("Locked Patience falls back to 30-round mag"), PatChar->GetEffectiveMagazineCapacity(0), 30);

		// KO1-N2-8: Simulate real client replication by flipping bPatienceUnlocked directly via reflection WITHOUT calling SetPatienceUnlocked!
		const FBoolProperty* UnlockBoolProp = CastField<FBoolProperty>(UnlockProp);
		if (TestNotNull(TEXT("bPatienceUnlocked is FBoolProperty"), UnlockBoolProp))
		{
			UnlockBoolProp->SetPropertyValue_InContainer(PatChar, true);
			TestTrue(TEXT("bPatienceUnlocked flipped via simulated replication"), PatChar->HasPatienceUnlocked());
			if (OnRepFn)
			{
				PatChar->ProcessEvent(const_cast<UFunction*>(OnRepFn), nullptr);
			}
			TestEqual(TEXT("Patience magazine capacity immediately 75 after client OnRep (no SetPatienceUnlocked)"), PatChar->GetEffectiveMagazineCapacity(0), 75);
			TestEqual(TEXT("Slot 0 weapon immediately resolves to patience after client OnRep"), PatChar->WeaponForSlot(0).Id, FString(TEXT("patience")));
		}
	}

	// --- Punkt 8: Listen-server host local PlayerController authenticates via AOutpostSessionAuthProxy::BeginPlay ---
	GM->SetRequireAuthForTests(true);
	APlayerController* HostPC = World->GetFirstPlayerController();
	if (HostPC && HostPC->IsLocalController() && !GM->IsPlayerAuthenticated(HostPC))
	{
		FActorSpawnParameters ProxyParams;
		ProxyParams.Owner = HostPC;
		ProxyParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostSessionAuthProxy* HostProxy = World->SpawnActor<AOutpostSessionAuthProxy>(FVector::ZeroVector, FRotator::ZeroRotator, ProxyParams);
		if (TestNotNull(TEXT("Spawned HostProxy for local host PC"), HostProxy))
		{
			TestTrue(TEXT("Listen-server host authenticated automatically in AuthProxy::BeginPlay"),
				HostProxy->IsAuthenticated() && GM->IsPlayerAuthenticated(HostPC));
		}
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// Nachbesserung Punkte 1, 3 & 11:
// - Escape / Controller B schliesst Gespraechsprotokoll auch auf dem Server (Solo & Koop)
// - Ende-H9-Lichter am Horizont gelten je Spieler und erst nach dessen eigenem H9-11
// - Untertitel H9-12..H9-14 bleiben in der Pause stehen, bis weitergeschaltet wird
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopLogEscapeHorizonAndH9SubtitlesTest,
	"Outpost.Coop.LogEscapePerPlayerHorizonAndH9SubtitleHold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopLogEscapeHorizonAndH9SubtitlesTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create KO1-N1/N3/N11 test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostConversationSubsystem* Conv = UOutpostConversationSubsystem::Get(World);
	if (!TestNotNull(TEXT("Dialog"), Dialog) || !TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("Conv"), Conv))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();
	Dialog->ResetDialogState();

	// --- Punkt 1: Escape / B closes conversation log on server as well (even solo!) ---
	const FString SoloKey = TEXT("LogEscapeHero");
	TestTrue(TEXT("Trigger H2 SafeConversation"), Dialog->TriggerDialogForPlayer(SoloKey, TEXT("Dialog.H2.LastDoor")) >= 2);
	TestTrue(TEXT("Bind conversation UI to solo channel"), Conv->TrySyncFromDialogChannel(World, SoloKey));
	Conv->HandleToggleLog();
	TestTrue(TEXT("Log is open locally"), Conv->IsLogOpen());
	FOutpostDialogConversationSnapshot SnapOpen;
	Dialog->GetConversationSnapshotForPlayer(SoloKey, SnapOpen);
	TestTrue(TEXT("Server snapshot sees bLogOpenPaused=true"),
		SnapOpen.bInConversation && SnapOpen.bLogOpenPaused);

	// Press Escape / Controller B (HandleBackOrLeave): MUST close log on server too so next Tick does NOT reopen it!
	Conv->HandleBackOrLeave();
	TestFalse(TEXT("Log closed locally after HandleBackOrLeave"), Conv->IsLogOpen());
	FOutpostDialogConversationSnapshot SnapClosed;
	Dialog->GetConversationSnapshotForPlayer(SoloKey, SnapClosed);
	TestTrue(TEXT("Server snapshot sees bLogOpenPaused=false after Escape"),
		SnapClosed.bInConversation && !SnapClosed.bLogOpenPaused);
	Conv->Tick(0.1f);
	TestFalse(TEXT("Log remains closed after next Tick sync"), Conv->IsLogOpen());
	Conv->AbortConversation(TEXT("CleanupLogEscapeTest"));

	// --- Punkt 3 & 11: Per-player H9 horizon beacons for latecomers + H9-12..H9-14 subtitle hold ---
	QuestSys->SetForcePerPlayerServerStorageForTests(true);
	const FString KeyA = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("h9_first_player"));
	const FString KeyB = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("h9_latecomer_player"));
	QuestSys->RegisterOrRestorePlayer(KeyA);
	QuestSys->RegisterOrRestorePlayer(KeyB);

	TestTrue(TEXT("Player A starts Dialog.H9.RoofEnding"), Dialog->TriggerDialogForPlayer(KeyA, TEXT("Dialog.H9.RoofEnding")) >= 8);
	TestTrue(TEXT("Player B starts Dialog.H9.RoofEnding at H9-07"), Dialog->TriggerDialogForPlayer(KeyB, TEXT("Dialog.H9.RoofEnding")) >= 8);

	// Advance Player A past H9-11 so all 3 of Player A's horizon beacons light up.
	for (int32 Step = 0; Step < 20; ++Step)
	{
		FOutpostDialogActiveSubtitle SubA;
		if (Dialog->GetCurrentSubtitleForPlayer(KeyA, SubA) && SubA.LineId == FName(TEXT("H9-12")))
		{
			break;
		}
		Dialog->AdvanceLineForPlayer(KeyA);
		Dialog->TickForAutomation(0.6f);
	}
	for (int32 i = 0; i < 6; ++i)
	{
		Dialog->TickForAutomation(0.6f);
	}

	FOutpostReplicatedQuestSummary SumA, SumB;
	TestTrue(TEXT("Summary A available"), QuestSys->GetPlayerSummary(KeyA, SumA));
	TestTrue(TEXT("Summary B available"), QuestSys->GetPlayerSummary(KeyB, SumB));
	TestEqual(TEXT("Player A has all 3 horizon beacons lit"), SumA.EndingHorizon.LitCount, 3);
	TestEqual(TEXT("Latecomer B still on H9-07 has 0 horizon beacons lit"), SumB.EndingHorizon.LitCount, 0);
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(World))
	{
		TestEqual(TEXT("Global QuestState horizon stays 0 on multiplayer server"), State->GetEndingHorizonState().LitCount, 0);
	}

	// Punkt 11: Advance Player A to H9-12 with Auto ON, then let line duration finish into the 0.5 s pause -> subtitle MUST stay active!
	Dialog->SetAutoAdvanceForPlayer(KeyA, true);
	FOutpostDialogActiveSubtitle H912Start;
	if (Dialog->GetCurrentSubtitleForPlayer(KeyA, H912Start) && H912Start.LineId != FName(TEXT("H9-12")))
	{
		Dialog->RestartDialogFromLineForPlayer(KeyA, TEXT("Dialog.H9.RoofEnding"), FName(TEXT("H9-12")), false);
	}
	TestTrue(TEXT("Player A is on H9-12"), Dialog->GetCurrentSubtitleForPlayer(KeyA, H912Start) && H912Start.LineId == FName(TEXT("H9-12")));
	// Tick just past H9-12 speaking duration so it enters the 0.5 s Auto post-line hold.
	Dialog->TickForAutomation(H912Start.DurationSeconds + 0.05f);
	FOutpostDialogActiveSubtitle H912Hold;
	TestTrue(TEXT("H9-12 subtitle stays active during Auto post-line pause"),
		Dialog->GetCurrentSubtitleForPlayer(KeyA, H912Hold) && H912Hold.LineId == FName(TEXT("H9-12")) && H912Hold.bHoldUntilAdvance);
	TestTrue(TEXT("Replicated ActiveDialog for H9-12 uses ServerEndTimeSeconds == 0 (never expires prematurely on client)"),
		QuestSys->GetPlayerSummary(KeyA, SumA) && SumA.ActiveDialog.LineId == FName(TEXT("H9-12")) && SumA.ActiveDialog.ServerEndTimeSeconds == 0.0);

	// Also verify Auto OFF holds H9-13 indefinitely until manual advance.
	Dialog->TickForAutomation(0.6f); // finishes Auto delay while Auto is ON -> advances to H9-13
	Dialog->SetAutoAdvanceForPlayer(KeyA, false);
	FOutpostDialogActiveSubtitle H913Manual;
	TestTrue(TEXT("Advanced to H9-13"), Dialog->GetCurrentSubtitleForPlayer(KeyA, H913Manual) && H913Manual.LineId == FName(TEXT("H9-13")));
	Dialog->TickForAutomation(H913Manual.DurationSeconds + 5.0f);
	TestTrue(TEXT("H9-13 stays visible indefinitely with Auto OFF until player advances"),
		Dialog->GetCurrentSubtitleForPlayer(KeyA, H913Manual) && H913Manual.LineId == FName(TEXT("H9-13")) && H913Manual.bHoldUntilAdvance);

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// Nachbesserung Punkte 2, 7 & 10:
// - Server-Spielstand speichert nur eigenen Fortschritt (keine globale Weltvergiftung)
// - Spaeter dazukommender H1-Spieler stellt Hof (E.Target) nicht zurueck und Nacht nicht auf Tag
// - Kaputte .bak-Datei wird mit in Quarantaene verschoben; Server speichert Ort mit Questfortschritt
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopSaveIsolationNightGuardAndBakTest,
	"Outpost.Coop.ServerSaveIsolationNightGuardAndBakQuarantine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopSaveIsolationNightGuardAndBakTest::RunTest(const FString&)
{
	const FString TempDir = MakeTempCoopTestDir();
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString KeyH9 = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("save_iso_veteran_h9"));
	const FString KeyH1 = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("save_iso_fresh_h1"));

	// World 1: Veteran completes up to H9 (world becomes Fertig + global tags/events); fresh H1 saves alongside.
	{
		FTestWorldWrapper World1;
		if (TestTrue(TEXT("Create World1"), World1.CreateTestWorld(EWorldType::Game)))
		{
			World1.BeginPlayInTestWorld();
			UWorld* W1 = World1.GetTestWorld();
			UOutpostQuestSubsystem* Q1 = UOutpostQuestSubsystem::Find(W1);
			UOutpostSaveSubsystem* S1 = UOutpostSaveSubsystem::Find(W1);
			if (TestNotNull(TEXT("Q1"), Q1) && TestNotNull(TEXT("S1"), S1))
			{
				S1->SetStorageDirectoryOverrideForTests(TempDir);
				Q1->SetForcePerPlayerServerStorageForTests(true);
				Q1->SetAutoSaveEnabled(false);
				Q1->ResetAllProgress();

				APlayerController* PCH1 = nullptr;
				SpawnCoopTestPlayer(W1, KeyH1, TEXT("Newcomer"), FVector(-2000.f, -3500.f, 100.f), PCH1);
				Q1->RegisterOrRestorePlayer(KeyH9);
				Q1->RegisterOrRestorePlayer(KeyH1);

				TestTrue(TEXT("Veteran jumps to h9_report (world becomes Fertig)"), Q1->JumpToQuest(FName(TEXT("h9_report")), KeyH9, false));
				TestEqual(TEXT("World1 courtyard is Fertig"), AOutpostScene::GetCourtyardState(W1), EOutpostCourtyardState::Fertig);

				// Fresh H1 saves on server while world is Fertig!
				TestTrue(TEXT("Fresh H1 saves quest + place on server"), Q1->SavePlayerProgressToSaveSubsystem(KeyH1));

				// Punkt 2: Saved H1 file must contain ZERO global WorldTag/CoreEvent/Event flags and CourtyardState == 0!
				FOutpostQuestProgressSave SavedH1;
				bool bCorrupt = false;
				TestTrue(TEXT("Read saved H1 quest struct"), S1->LoadServerPlayerQuestProgress(KeyH1, SavedH1, bCorrupt) && !bCorrupt);
				TestEqual(TEXT("Per-player server save stores CourtyardState == 0"), SavedH1.CourtyardState, static_cast<uint8>(0));
				for (FName Flag : SavedH1.Flags)
				{
					const FString FlagStr = Flag.ToString();
					TestFalse(TEXT("No WorldTag in per-player server save"), FlagStr.StartsWith(TEXT("WorldTag:"), ESearchCase::IgnoreCase));
					TestFalse(TEXT("No CoreEvent in per-player server save"), FlagStr.StartsWith(TEXT("CoreEvent:"), ESearchCase::IgnoreCase));
					TestFalse(TEXT("No Event in per-player server save"), FlagStr.StartsWith(TEXT("Event:"), ESearchCase::IgnoreCase));
				}

				// Punkt 10: Server world place was persisted together with quest progress!
				FOutpostWorldPlaceSave SavedPlaceH1;
				TestTrue(TEXT("Server world place saved alongside quest progress"), S1->LoadServerPlayerWorldPlace(KeyH1, SavedPlaceH1));
				TestTrue(TEXT("Saved world place matches newcomer position"),
					FVector::Dist(SavedPlaceH1.PositionCm, FVector(-2000.f, -3500.f, 100.f)) < 50.f);

				// Punkt 10: QuarantineCorruptFile quarantines BOTH main file AND accompanying .bak file!
				const FString CorruptMain = TempDir / TEXT("corrupt_pair_test.sav");
				const FString CorruptBak = CorruptMain + TEXT(".bak");
				FFileHelper::SaveStringToFile(TEXT("GARBAGE_MAIN"), *CorruptMain);
				FFileHelper::SaveStringToFile(TEXT("GARBAGE_BAK"), *CorruptBak);
				FString QuarPath;
				TestTrue(TEXT("QuarantineCorruptFile succeeds"), S1->QuarantineCorruptFile(CorruptMain, &QuarPath));
				TestFalse(TEXT("Corrupt main file moved out"), IFileManager::Get().FileExists(*CorruptMain));
				TestFalse(TEXT("Corrupt .bak file also moved out"), IFileManager::Get().FileExists(*CorruptBak));
			}
			World1.DestroyTestWorld(false);
		}
	}

	// World 2: Fresh server boots; H1 logs in -> world stays Ruine (not poisoned by H9!).
	// Then H7 wave starts (night + Vorposten); another H1 joins -> courtyard does NOT regress to Ruine and night does NOT flip to day!
	{
		FTestWorldWrapper World2;
		if (TestTrue(TEXT("Create World2"), World2.CreateTestWorld(EWorldType::Game)))
		{
			World2.BeginPlayInTestWorld();
			UWorld* W2 = World2.GetTestWorld();
			UOutpostQuestSubsystem* Q2 = UOutpostQuestSubsystem::Find(W2);
			UOutpostSaveSubsystem* S2 = UOutpostSaveSubsystem::Find(W2);
			if (TestNotNull(TEXT("Q2"), Q2) && TestNotNull(TEXT("S2"), S2))
			{
				S2->SetStorageDirectoryOverrideForTests(TempDir);
				Q2->SetForcePerPlayerServerStorageForTests(true);
				Q2->SetAutoSaveEnabled(false);
				Q2->ResetAllProgress();

				AOutpostScene::SetCourtyardStateOnServer(W2, EOutpostCourtyardState::Ruine);
				Q2->RegisterOrRestorePlayer(KeyH1);
				TestTrue(TEXT("Load H1 on fresh server"), Q2->LoadPlayerProgressFromSaveSubsystem(KeyH1, false));
				TestEqual(TEXT("Fresh server stays Ruine after loading H1"), AOutpostScene::GetCourtyardState(W2), EOutpostCourtyardState::Ruine);
				TestFalse(TEXT("Fresh server has no H9 world tag"), Q2->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("World.H8.BroodMotherDead")), false)));

				// Punkt 7: Start H7 wave (sets light to night, courtyard Vorposten), then join a brand-new H1 player.
				const FString KeyWave = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("wave_night_guard_host"));
				const FString KeyJoiner = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("wave_night_guard_joiner"));
				Q2->RegisterOrRestorePlayer(KeyWave);
				TestTrue(TEXT("Wave host jumps to h7_great_wave"), Q2->JumpToQuest(FName(TEXT("h7_great_wave")), KeyWave, false));
				AOutpostScene::SetCourtyardStateOnServer(W2, EOutpostCourtyardState::Vorposten);
				Q2->Tick(0.05f);
				const AOutpostQuestState* State2 = AOutpostQuestState::Find(W2);
				TestTrue(TEXT("Wave is active and night lighting is on"),
					Q2->GetWaveState().bActive && State2 && State2->GetLightState().PresetName == FName(TEXT("night")));

				// Brand-new H1 player joins during active night wave (h1_impact onStart tries SetCourtyardState(ruine) + TriggerLight(day))!
				Q2->RegisterOrRestorePlayer(KeyJoiner);
				Q2->Tick(0.05f);
				TestEqual(TEXT("Late H1 joiner never regresses Vorposten courtyard back to Ruine"),
					AOutpostScene::GetCourtyardState(W2), EOutpostCourtyardState::Vorposten);
				if (State2)
				{
					TestEqual(TEXT("Late H1 joiner never flips active night back to day"),
						State2->GetLightState().PresetName, FName(TEXT("night")));
				}
			}
			World2.DestroyTestWorld(false);
		}
	}

	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return !HasAnyErrors();
}

// ============================================================================
// Nachbesserung Punkte 4 & 5:
// - Einladungen: Pawn/Lebend/Reichweite/Ablehnen-Option/kein Ueberschreiben/InviteId/60s-Pause
// - Bedienung: eigene Aktionen PartyInvite/PartyAccept/PartyDecline ueber InputRouter (KB + Controller),
//   keine doppelten Belegungen, E laedt nicht mehr ein
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopInviteHardeningAndRouterBindingsTest,
	"Outpost.Coop.InviteHardeningAndDedicatedRouterBindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopInviteHardeningAndRouterBindingsTest::RunTest(const FString&)
{
	// --- Punkt 5: Dedicated bindings in defaults, zero duplicates, KB + Controller chords work cleanly in RouterCore ---
	const TArray<FOutpostActionBinding> KbDefs = OutpostSettingsRules::BuildDefaultKeyBindings();
	const TArray<FOutpostActionBinding> PadDefs = OutpostSettingsRules::BuildDefaultGamepadBindings();
	TestEqual(TEXT("Zero duplicate keyboard default bindings"), OutpostSettingsRules::FindDuplicateBindingIndices(KbDefs).Num(), 0);
	TestEqual(TEXT("Zero duplicate gamepad default bindings"), OutpostSettingsRules::FindDuplicateBindingIndices(PadDefs).Num(), 0);

	auto HasAction = [](const TArray<FOutpostActionBinding>& List, const TCHAR* Id)
	{
		return List.ContainsByPredicate([Id](const FOutpostActionBinding& B) { return B.ActionId == Id && B.IsBound(); });
	};
	TestTrue(TEXT("KB has PartyInvite"), HasAction(KbDefs, TEXT("PartyInvite")));
	TestTrue(TEXT("KB has PartyAccept"), HasAction(KbDefs, TEXT("PartyAccept")));
	TestTrue(TEXT("KB has PartyDecline"), HasAction(KbDefs, TEXT("PartyDecline")));
	TestTrue(TEXT("Gamepad has PartyInvite"), HasAction(PadDefs, TEXT("PartyInvite")));
	TestTrue(TEXT("Gamepad has PartyAccept"), HasAction(PadDefs, TEXT("PartyAccept")));
	TestTrue(TEXT("Gamepad has PartyDecline"), HasAction(PadDefs, TEXT("PartyDecline")));

	FOutpostInputRouterCore Router;
	int32 InviteHits = 0, AcceptHits = 0, DeclineHits = 0, GogglesHits = 0, BagHits = 0, PistolHits = 0;
	Router.BindActionPressed(TEXT("PartyInvite"), [&]() { ++InviteHits; });
	Router.BindActionPressed(TEXT("PartyAccept"), [&]() { ++AcceptHits; });
	Router.BindActionPressed(TEXT("PartyDecline"), [&]() { ++DeclineHits; });
	Router.BindActionPressed(TEXT("Goggles"), [&]() { ++GogglesHits; });
	Router.BindActionPressed(TEXT("Bag"), [&]() { ++BagHits; });
	Router.BindActionPressed(TEXT("Pistol"), [&]() { ++PistolHits; });

	// Keyboard P / J / K
	Router.HandleKeyDown(EKeys::P); Router.HandleKeyUp(EKeys::P);
	Router.HandleKeyDown(EKeys::J); Router.HandleKeyUp(EKeys::J);
	Router.HandleKeyDown(EKeys::K); Router.HandleKeyUp(EKeys::K);
	TestEqual(TEXT("KB P triggered PartyInvite"), InviteHits, 1);
	TestEqual(TEXT("KB J triggered PartyAccept"), AcceptHits, 1);
	TestEqual(TEXT("KB K triggered PartyDecline"), DeclineHits, 1);

	// Controller chords LB + DPad_Up/Right/Left must NOT trigger Goggles/Bag/Pistol!
	Router.HandleKeyDown(EKeys::Gamepad_LeftShoulder);
	Router.HandleKeyDown(EKeys::Gamepad_DPad_Up); Router.HandleKeyUp(EKeys::Gamepad_DPad_Up);
	Router.HandleKeyDown(EKeys::Gamepad_DPad_Right); Router.HandleKeyUp(EKeys::Gamepad_DPad_Right);
	Router.HandleKeyDown(EKeys::Gamepad_DPad_Left); Router.HandleKeyUp(EKeys::Gamepad_DPad_Left);
	Router.HandleKeyUp(EKeys::Gamepad_LeftShoulder);
	TestEqual(TEXT("Controller LB+Up triggered PartyInvite"), InviteHits, 2);
	TestEqual(TEXT("Controller LB+Right triggered PartyAccept"), AcceptHits, 2);
	TestEqual(TEXT("Controller LB+Left triggered PartyDecline"), DeclineHits, 2);
	TestEqual(TEXT("Controller LB chords never fired Goggles"), GogglesHits, 0);
	TestEqual(TEXT("Controller LB chords never fired Bag"), BagHits, 0);
	TestEqual(TEXT("Controller LB chords never fired Pistol"), PistolHits, 0);

	// Punkt 4: bDeclinePartyInvites persists in FOutpostSettingsData
	FOutpostSettingsData SettingsData;
	SettingsData.bDeclinePartyInvites = true;
	const FString TempSettingsPath = MakeTempCoopTestDir() / TEXT("settings.json");
	TestTrue(TEXT("Save settings with bDeclinePartyInvites=true"), OutpostSettingsRules::SaveDataToFile(SettingsData, TempSettingsPath));
	FOutpostSettingsData LoadedSettings;
	TestTrue(TEXT("Load settings back"), OutpostSettingsRules::LoadDataFromFile(TempSettingsPath, LoadedSettings));
	TestTrue(TEXT("bDeclinePartyInvites persisted as true"), LoadedSettings.bDeclinePartyInvites);
	IFileManager::Get().DeleteDirectory(*FPaths::GetPath(TempSettingsPath), false, true);

	// --- Punkt 4 & 5 world checks: no_pawn, not_alive, target_declines_invites, and E never invites ---
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create invite hardening test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();

	const FString KeyA = TEXT("InviteHardA");
	const FString KeyB = TEXT("InviteHardB");
	const FString KeyNoPawn = TEXT("InviteHardNoPawn");
	APlayerController* PCA = nullptr;
	APlayerController* PCB = nullptr;
	AOutpostCharacter* CharA = SpawnCoopTestPlayer(World, KeyA, TEXT("InvA"), FVector(-2000.f, -3500.f, 100.f), PCA);
	AOutpostCharacter* CharB = SpawnCoopTestPlayer(World, KeyB, TEXT("InvB"), FVector(-1800.f, -3500.f, 100.f), PCB);
	QuestSys->RegisterOrRestorePlayer(KeyA);
	QuestSys->RegisterOrRestorePlayer(KeyB);
	QuestSys->RegisterOrRestorePlayer(KeyNoPawn);

	FString Reason;
	TestFalse(TEXT("Target without pawn rejected"), QuestSys->InvitePlayerToParty(KeyA, KeyNoPawn, &Reason));
	TestEqual(TEXT("Reason is no_pawn"), Reason, FString(TEXT("no_pawn")));

	QuestSys->SetPlayerDeclinePartyInvites(KeyB, true);
	TestFalse(TEXT("Target with DeclinePartyInvites rejected"), QuestSys->InvitePlayerToParty(KeyA, KeyB, &Reason));
	TestEqual(TEXT("Reason is target_declines_invites"), Reason, FString(TEXT("target_declines_invites")));
	QuestSys->SetPlayerDeclinePartyInvites(KeyB, false);

	// Punkt 5: Pressing E (ExecuteInteractOnServer) while looking directly at nearby B must NEVER send a party invite!
	if (PCA && CharA && CharB)
	{
		PCA->SetControlRotation((CharB->GetActorLocation() - CharA->GetActorLocation()).Rotation());
		if (UOutpostQuestControllerComponent* CtrlA = PCA->FindComponentByClass<UOutpostQuestControllerComponent>())
		{
			CtrlA->ExecuteInteractOnServer();
		}
		TestFalse(TEXT("Use (E) ExecuteInteractOnServer NEVER invites looked-at player"), QuestSys->HasPendingPartyInvite(KeyB));
	}

	// KO1-N2-8: Invite without line of sight (blocking wall between A and B within 8 m) must be rejected with no_line_of_sight.
	if (CharA && CharB)
	{
		FActorSpawnParameters WallParams;
		WallParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(
			AStaticMeshActor::StaticClass(), FVector(-1900.f, -3500.f, 140.f), FRotator::ZeroRotator, WallParams);
		if (TestNotNull(TEXT("Spawned LOS blocking wall"), Wall))
		{
			if (UStaticMeshComponent* Comp = Wall->GetStaticMeshComponent())
			{
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Comp->SetWorldScale3D(FVector(0.5f, 4.f, 4.f));
				Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Comp->SetCollisionResponseToAllChannels(ECR_Block);
			}
			TestFalse(TEXT("Invite blocked through wall"), QuestSys->InvitePlayerToParty(KeyA, KeyB, &Reason));
			TestEqual(TEXT("LOS reject reason is no_line_of_sight"), Reason, FString(TEXT("no_line_of_sight")));
			Wall->Destroy();
		}
	}

	// Dead target rejected with not_alive
	if (CharB)
	{
		FDamageEvent Lethal;
		CharB->TakeDamage(9999.f, Lethal, nullptr, nullptr);
		TestFalse(TEXT("Dead target rejected"), QuestSys->InvitePlayerToParty(KeyA, KeyB, &Reason));
		TestEqual(TEXT("Reason is not_alive"), Reason, FString(TEXT("not_alive")));
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// Nachbesserung Punkte 6, 8 & 9:
// - Grosse Welle: nur verbundene Spieler in der Naehe mit aktivem Wellenziel zaehlen & bekommen Fortschritt
// - Netzlast: persoenliche Daten per COND_OwnerOnly, Broadcast-Array auf Server leer, echte Aenderungspruefung
// - Kennungen: PlayerKey nie auf der Leitung/im Broadcast und nie in Logs, HUD-Namen immer gefiltert
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopWaveFilterOwnerOnlyAndPrivacyTest,
	"Outpost.Coop.WaveParticipantsOwnerOnlyReplicationAndPrivacy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopWaveFilterOwnerOnlyAndPrivacyTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create KO1-N6/N8/N9 test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys) || !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();
	QuestSys->SetForcePerPlayerServerStorageForTests(true);

	const FOutpostWaveConfigDef* WaveCfg = QuestData->FindWave(FName(TEXT("great_wave")));
	const FVector BreachLoc = WaveCfg ? WaveCfg->BreachPoint : FVector::ZeroVector;

	const FString KeyActive = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("wave_active_defender"));
	const FString KeyBystander = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("wave_h1_bystander"));
	const FString KeyFarH7 = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("wave_far_h7_player"));

	APlayerController* PCActive = nullptr;
	APlayerController* PCBystander = nullptr;
	APlayerController* PCFar = nullptr;
	AOutpostCharacter* CharActive = SpawnCoopTestPlayer(World, KeyActive, TEXT("Defender"), BreachLoc + FVector(200.f, 0.f, 50.f), PCActive);
	AOutpostCharacter* CharBystander = SpawnCoopTestPlayer(World, KeyBystander, TEXT("Bystander"), BreachLoc + FVector(300.f, 0.f, 50.f), PCBystander);
	AOutpostCharacter* CharFar = SpawnCoopTestPlayer(World, KeyFarH7, TEXT("FarAway"), BreachLoc + FVector(40000.f, 40000.f, 50.f), PCFar);
	if (!TestNotNull(TEXT("CharActive"), CharActive) || !TestNotNull(TEXT("CharBystander"), CharBystander) || !TestNotNull(TEXT("CharFar"), CharFar))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// Active & Far are on h7_great_wave; Bystander stays on h1_impact right next to the breach!
	// JumpToQuest resets all progress, so jump Active once, clone H7 state to Far, then register Bystander on H1.
	TestTrue(TEXT("Active jumps to h7_great_wave"), QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), KeyActive, false));
	FOutpostPlayerQuestSaveData H7Snap;
	TestTrue(TEXT("Export Active H7 state"), QuestSys->ExportPlayerQuestSave(KeyActive, H7Snap));
	H7Snap.PlayerKey = KeyFarH7;
	TestTrue(TEXT("Import H7 state for Far"), QuestSys->ImportPlayerQuestSave(H7Snap, false));
	QuestSys->RegisterOrRestorePlayer(KeyBystander);
	QuestSys->Tick(0.05f);

	// --- Punkt 8 & 9: Owner-only personal summaries on server; broadcast PlayerSummaries array stays EMPTY ---
	const AOutpostQuestState* State = AOutpostQuestState::Find(World);
	if (TestNotNull(TEXT("QuestState exists"), State))
	{
		TestEqual(TEXT("Broadcast AOutpostQuestState::PlayerSummaries is empty on multiplayer server"),
			State->GetPlayerSummaries().Num(), 0);
	}
	const UOutpostQuestControllerComponent* CtrlActive = PCActive ? PCActive->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
	const UOutpostQuestControllerComponent* CtrlBystander = PCBystander ? PCBystander->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
	if (TestNotNull(TEXT("CtrlActive"), CtrlActive) && TestNotNull(TEXT("CtrlBystander"), CtrlBystander))
	{
		TestTrue(TEXT("CtrlActive received personal summary"), CtrlActive->HasPersonalQuestSummary());
		TestTrue(TEXT("CtrlBystander received personal summary"), CtrlBystander->HasPersonalQuestSummary());
		TestTrue(TEXT("PersonalQuestSummary strips PlayerKey on wire"), CtrlActive->GetPersonalQuestSummary().PlayerKey.IsEmpty());
		TestEqual(TEXT("Active receives own H7 quest"), CtrlActive->GetPersonalQuestSummary().PrimaryQuestId, FName(TEXT("h7_great_wave")));
		TestEqual(TEXT("Bystander receives own H1 quest (never Active's H7)"), CtrlBystander->GetPersonalQuestSummary().PrimaryQuestId, FName(TEXT("h1_impact")));
	}

	// Verify AreReplicatedSummariesEqual ignores PlaytimeSeconds drift while catching real HP changes.
	FOutpostReplicatedQuestSummary S1, S2;
	QuestSys->GetPlayerSummary(KeyActive, S1);
	S2 = S1;
	S2.PlaytimeSeconds += 12.5f;
	TestTrue(TEXT("PlaytimeSeconds drift alone does not mark summary changed"),
		OutpostQuestRules::AreReplicatedSummariesEqual(S1, S2));
	S2.CompletedQuestCount += 1;
	TestFalse(TEXT("Real quest completion marks summary changed"),
		OutpostQuestRules::AreReplicatedSummariesEqual(S1, S2));

	// Punkt 9: Log redaction & HUD display name filter
	const FString Redacted = UOutpostQuestSubsystem::RedactPlayerKeyForLog(KeyActive);
	TestFalse(TEXT("Redacted log tag never contains PlayerKey"), Redacted.Contains(KeyActive));
	TestFalse(TEXT("Redacted log tag is non-empty"), Redacted.IsEmpty());
	TestEqual(TEXT("64-char hex hash filtered to Spare 3"),
		UOutpostQuestSubsystem::SanitizePlayerDisplayName(KeyActive, 3), FString(TEXT("Spare 3")));
	TestEqual(TEXT("URL/colon string filtered to Spare 2"),
		UOutpostQuestSubsystem::SanitizePlayerDisplayName(TEXT("127.0.0.1:7777"), 2), FString(TEXT("Spare 2")));
	TestEqual(TEXT("Clean name preserved"),
		UOutpostQuestSubsystem::SanitizePlayerDisplayName(TEXT("Defender"), 1), FString(TEXT("Defender")));

	// --- Punkt 6: Downing the sole nearby active H7 defender MUST fail the wave even though Bystander (H1) and Far (400m) are alive! ---
	FDamageEvent Lethal;
	CharActive->TakeDamage(9999.f, Lethal, nullptr, nullptr);
	QuestSys->Tick(0.1f);
	TestTrue(TEXT("Wave failed when active nearby defender downed (H1 bystander & 400m far player do NOT count)"),
		QuestSys->GetWaveState().bFailed);

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// Zweite Nachbesserung Punkte 2, 3, 4, 6, 7 & 8 (echter Weg ueber Anmeldung):
// - Anmeldung ueber AOutpostGameMode::RegisterAuthenticatedPlayer liefert sofort Quest & Gruppe (auch nach Reconnect)
// - "Einladungen ablehnen" greift ueber UOutpostSettings + OnRep_PersonalQuestSummary nach Anmeldung
// - Licht schreitet H7 (night) -> H8 (breach) -> H9 (outpost_finished) fort; H1 schaltet bruch/luke/zeichen/bolzen nicht aus
// - Wellendialoge erreichen alle Wellenteilnehmer, nicht nur den ersten Spieler in der Welt
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopRealAuthDeclineLightAndWaveDialogsTest,
	"Outpost.Coop.RealAuthLoginDeclineSettingLightProgressionAndWaveDialogs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopRealAuthDeclineLightAndWaveDialogsTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create KO1-N2 real-auth test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	AOutpostGameMode* GM = World->GetAuthGameMode<AOutpostGameMode>();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	UOutpostSettings* Settings = UOutpostSettings::Get(World);
	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(World);
	if (!TestNotNull(TEXT("GM"), GM) || !TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("Dialog"), Dialog) || !TestNotNull(TEXT("QuestData"), QuestData))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();
	Dialog->ResetDialogState();
	GM->SetRequireAuthForTests(true);
	QuestSys->SetForcePerPlayerServerStorageForTests(true);

	auto SpawnUnauthenticatedController = [World](const FString& DisplayName, AOutpostPlayerState*& OutPS) -> APlayerController*
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APlayerController* PC = World->SpawnActor<AOutpostPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		OutPS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (PC && OutPS)
		{
			PC->PlayerState = OutPS;
			OutPS->SetOwner(PC);
			OutPS->SetPlayerName(DisplayName);
		}
		return PC;
	};

	const FString HashA = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("real_auth_player_a"));
	const FString HashB = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("real_auth_player_b"));
	const FString HashC = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("real_auth_player_c"));

	// --- Punkt 2: Real login via RegisterAuthenticatedPlayer (no hand-seeded OwnerPlayerId / RegisterOrRestorePlayer) ---
	AOutpostPlayerState* PSA = nullptr;
	AOutpostPlayerState* PSB = nullptr;
	APlayerController* PCA = SpawnUnauthenticatedController(TEXT("AuthAlpha"), PSA);
	APlayerController* PCB = SpawnUnauthenticatedController(TEXT("AuthBravo"), PSB);
	FString RejectReason;
	TestTrue(TEXT("RegisterAuthenticatedPlayer A succeeds"), GM->RegisterAuthenticatedPlayer(PCA, HashA, RejectReason));
	TestTrue(TEXT("RegisterAuthenticatedPlayer B succeeds"), GM->RegisterAuthenticatedPlayer(PCB, HashB, RejectReason));

	UOutpostQuestControllerComponent* CtrlA = PCA ? PCA->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
	UOutpostQuestControllerComponent* CtrlB = PCB ? PCB->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
	if (TestNotNull(TEXT("CtrlA"), CtrlA) && TestNotNull(TEXT("CtrlB"), CtrlB))
	{
		TestEqual(TEXT("ResolvePlayerKey(PCA) returns authenticated HashA"), UOutpostQuestSubsystem::ResolvePlayerKey(PCA), HashA);
		TestTrue(TEXT("CtrlA received PersonalQuestSummary right after login"), CtrlA->HasPersonalQuestSummary());
		TestEqual(TEXT("CtrlA starts on h1_impact right after login"), CtrlA->GetPersonalQuestSummary().PrimaryQuestId, FName(TEXT("h1_impact")));
		TestTrue(TEXT("CtrlB received PersonalQuestSummary right after login"), CtrlB->HasPersonalQuestSummary());
		TestEqual(TEXT("CtrlB starts on h1_impact right after login"), CtrlB->GetPersonalQuestSummary().PrimaryQuestId, FName(TEXT("h1_impact")));
	}

	// Place A and B close together with clear LOS, form party, disconnect B, and re-authenticate B via RegisterAuthenticatedPlayer!
	auto EnsurePawnAt = [World](APlayerController* PC, const FVector& Loc)
	{
		if (!PC) { return; }
		if (APawn* Existing = PC->GetPawn())
		{
			Existing->SetActorLocation(Loc);
			return;
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(Loc, FRotator::ZeroRotator, P))
		{
			PC->Possess(Char);
			if (PC->PlayerState)
			{
				Char->SetPlayerState(PC->PlayerState);
			}
		}
	};
	EnsurePawnAt(PCA, FVector(-2000.f, -3500.f, 100.f));
	EnsurePawnAt(PCB, FVector(-1800.f, -3500.f, 100.f));
	TestTrue(TEXT("Auth A invites Auth B"), QuestSys->InvitePlayerToParty(HashA, HashB));
	uint32 InvIdB = 0;
	TestTrue(TEXT("Auth B has pending invite"), QuestSys->HasPendingPartyInvite(HashB, nullptr, &InvIdB));
	TestTrue(TEXT("Auth B accepts invite"), QuestSys->RespondToPartyInvite(HashB, InvIdB, true));
	const int32 PartyId = QuestSys->GetPlayerParty(HashA);
	TestTrue(TEXT("Party created after real auth login"), PartyId > 0 && PSB && PSB->GetPartyId() == PartyId);

	// Disconnect B and reconnect with brand-new controller via RegisterAuthenticatedPlayer -> Quest AND Party must be present immediately!
	GM->Logout(PCB);
	AOutpostPlayerState* PSB2 = nullptr;
	APlayerController* PCB2 = SpawnUnauthenticatedController(TEXT("AuthBravo"), PSB2);
	TestTrue(TEXT("Reconnect RegisterAuthenticatedPlayer B2 succeeds"), GM->RegisterAuthenticatedPlayer(PCB2, HashB, RejectReason));
	UOutpostQuestControllerComponent* CtrlB2 = PCB2 ? PCB2->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
	if (TestNotNull(TEXT("CtrlB2"), CtrlB2) && TestNotNull(TEXT("PSB2"), PSB2))
	{
		TestTrue(TEXT("Reconnected B2 has PersonalQuestSummary immediately"), CtrlB2->HasPersonalQuestSummary());
		TestEqual(TEXT("Reconnected B2 keeps h1_impact quest"), CtrlB2->GetPersonalQuestSummary().PrimaryQuestId, FName(TEXT("h1_impact")));
		TestEqual(TEXT("Reconnected B2 keeps PartyId in PersonalQuestSummary"), CtrlB2->GetPersonalQuestSummary().PartyId, PartyId);
		TestEqual(TEXT("Reconnected B2 keeps PartyId on PlayerState"), PSB2->GetPartyId(), PartyId);
	}

	// --- Punkt 3: "Einladungen ablehnen" via UOutpostSettings + OnRep_PersonalQuestSummary after login ---
	if (Settings)
	{
		const bool bPrevDecline = Settings->GetData().bDeclinePartyInvites;
		Settings->MutableData().bDeclinePartyInvites = true;

		AOutpostPlayerState* PSC = nullptr;
		APlayerController* PCC = SpawnUnauthenticatedController(TEXT("AuthCharlie"), PSC);
		UOutpostQuestControllerComponent* CtrlC = PCC ? PCC->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
		if (TestNotNull(TEXT("CtrlC"), CtrlC))
		{
			// Early pre-auth RPC arrives before RegisterAuthenticatedPlayer (would previously have been lost).
			CtrlC->RequestSetDeclinePartyInvites(true);
			TestTrue(TEXT("RegisterAuthenticatedPlayer C succeeds"), GM->RegisterAuthenticatedPlayer(PCC, HashC, RejectReason));
			EnsurePawnAt(PCC, FVector(-1900.f, -3400.f, 100.f));

			// Simulate first OnRep_PersonalQuestSummary arriving on client after login -> re-syncs setting to server!
			if (UFunction* OnRepSumFn = UOutpostQuestControllerComponent::StaticClass()->FindFunctionByName(FName(TEXT("OnRep_PersonalQuestSummary"))))
			{
				CtrlC->ProcessEvent(OnRepSumFn, nullptr);
			}
			FString DeclineReason;
			TestFalse(TEXT("Invite to C rejected via bDeclinePartyInvites setting after auth"),
				QuestSys->InvitePlayerToParty(HashA, HashC, &DeclineReason));
			TestEqual(TEXT("Rejection reason is target_declines_invites"), DeclineReason, FString(TEXT("target_declines_invites")));
		}
		Settings->MutableData().bDeclinePartyInvites = bPrevDecline;
	}

	// --- Punkte 4, 6 & 7: Wave dialogs for ALL wave participants, Light H7 (night) -> H8 (breach) -> H9 (outpost_finished), H1 switch guard ---
	const FOutpostWaveConfigDef* WaveCfg = QuestData->FindWave(FName(TEXT("great_wave")));
	const FVector BreachLoc = WaveCfg ? WaveCfg->BreachPoint : FVector::ZeroVector;
	EnsurePawnAt(PCA, BreachLoc + FVector(200.f, 0.f, 50.f));
	EnsurePawnAt(PCB2, BreachLoc + FVector(300.f, 0.f, 50.f));

	// Put both A and B2 on h7_great_wave; verify BOTH receive wave dialogs (Punkt 7), not just the first controller!
	Dialog->ResetDialogState();
	TestTrue(TEXT("Jump A to h7_great_wave"), QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), HashA, false));
	// Register B2 onto h7_great_wave alongside A without resetting world:
	QuestSys->RegisterOrRestorePlayer(HashB);
	TestTrue(TEXT("Complete H1..H2b for B2 to reach H7 or jump"), QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), HashB, false));
	// Re-register A onto active h7_great_wave alongside B2 by importing B2's active H7 save for A:
	FOutpostPlayerQuestSaveData H7Template;
	TestTrue(TEXT("Export H7 save template"), QuestSys->ExportPlayerQuestSave(HashB, H7Template));
	H7Template.PlayerKey = HashA;
	TestTrue(TEXT("Import H7 state for A alongside B2"), QuestSys->ImportPlayerQuestSave(H7Template, false));

	// Restart wave warning by advancing past warning phase so Stage 0 OnStartEffects (Dialog.H7.Stage1) fires to BOTH participants!
	// UOutpostQuestSubsystem::Tick clamps each step to 0.25 s; step 12.0 s cleanly.
	Dialog->ResetDialogState();
	for (int32 t = 0; t < 48; ++t)
	{
		QuestSys->Tick(0.25f); // exits warning timer -> fires Stage.OnStartEffects (Dialog.H7.Stage1)
	}
	FOutpostDialogActiveSubtitle SubWaveA, SubWaveB;
	TestTrue(TEXT("Wave participant A received Stage 1 dialog"), Dialog->GetCurrentSubtitleForPlayer(HashA, SubWaveA) && SubWaveA.IsActive());
	TestTrue(TEXT("Wave participant B2 ALSO received Stage 1 dialog"), Dialog->GetCurrentSubtitleForPlayer(HashB, SubWaveB) && SubWaveB.IsActive());

	// Complete the wave naturally: clear Stage 0, pass Patience handover, clear Stage 1 and Stage 2 -> H8 starts and light switches night -> breach!
	const AOutpostQuestState* State = AOutpostQuestState::Find(World);
	TestTrue(TEXT("During H7 wave light is night"), State && State->GetLightState().PresetName == FName(TEXT("night")));

	auto ClearWaveEnemies = [World]()
	{
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			if (AOutpostEnemy* E = *It; E && E->IsAlive())
			{
				E->SilentDespawnStuckWaveEnemy();
			}
		}
	};
	for (int32 Step = 0; Step < 400 && QuestSys->GetWaveState().bActive; ++Step)
	{
		if (QuestSys->GetWaveState().bWaitingForResume)
		{
			QuestSys->CompleteCurrentObjectiveForPlayer(HashA);
			QuestSys->CompleteCurrentObjectiveForPlayer(HashB);
		}
		ClearWaveEnemies();
		QuestSys->Tick(0.25f);
		ClearWaveEnemies();
		QuestSys->Tick(0.25f);
	}
	TestFalse(TEXT("Great Wave finished cleanly"), QuestSys->GetWaveState().bActive);
	// HW1 P8: Complete post-wave objective h7_bring_calder_rifle so h7_great_wave completes and H8 auto-starts.
	if (!QuestSys->IsQuestCompletedForPlayer(HashA, FName(TEXT("h7_great_wave"))))
	{
		QuestSys->CompleteCurrentObjectiveForPlayer(HashA);
		QuestSys->Tick(0.05f);
	}
	TestTrue(TEXT("H8 auto-started for A after wave win"), QuestSys->IsQuestActiveForPlayer(HashA, FName(TEXT("h8_down_into_nest"))));
	if (State)
	{
		TestEqual(TEXT("Light transitioned from night to breach when H8 started"), State->GetLightState().PresetName, FName(TEXT("breach")));
	}

	// Set H1-completed switches (luke, zeichen, bolzen) + H8 bruch active, then register a brand-new H1 newcomer!
	AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("luke")), true);
	AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("zeichen")), true);
	AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("bolzen")), true);
	TestTrue(TEXT("bruch is active in H8"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("bruch"))));

	const FString HashNewcomer = OutpostSaveStorage::ComputePublicIdentityHash(TEXT("real_auth_h1_newcomer"));
	QuestSys->RegisterOrRestorePlayer(HashNewcomer);
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("H1 newcomer did NOT switch off bruch"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("bruch"))));
	TestTrue(TEXT("H1 newcomer did NOT switch off luke"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("luke"))));
	TestTrue(TEXT("H1 newcomer did NOT switch off zeichen"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("zeichen"))));
	TestTrue(TEXT("H1 newcomer did NOT switch off bolzen"), AOutpostScene::IsSceneSwitchActive(World, FName(TEXT("bolzen"))));
	if (State)
	{
		TestEqual(TEXT("H1 newcomer did NOT regress breach light back to day"), State->GetLightState().PresetName, FName(TEXT("breach")));
	}

	// Complete H8 objectives for A -> H9 starts and light switches breach -> outpost_finished!
	for (int32 i = 0; i < 6 && !QuestSys->IsQuestCompletedForPlayer(HashA, FName(TEXT("h8_down_into_nest"))); ++i)
	{
		QuestSys->CompleteCurrentObjectiveForPlayer(HashA);
	}
	QuestSys->Tick(0.05f);
	TestTrue(TEXT("H8 completed for A"), QuestSys->IsQuestCompletedForPlayer(HashA, FName(TEXT("h8_down_into_nest"))));
	if (State)
	{
		TestEqual(TEXT("Light transitioned from breach to outpost_finished for H9"), State->GetLightState().PresetName, FName(TEXT("outpost_finished")));
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

// ============================================================================
// Stand 8 Nachbesserung Punkt 1:
// Controller LB + D-Pad Right (PartyAccept) wird nicht mehr von InventoryUi
// (Bag = D-Pad Right) abgefangen; D-Pad Right allein oeffnet die Tasche weiterhin.
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCoopStand8P1ControllerPartyAcceptChordTest,
	"Outpost.Coop.Stand8P1_ControllerPartyAcceptChordNotStolenByBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCoopStand8P1ControllerPartyAcceptChordTest::RunTest(const FString&)
{
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Stand8 P1 test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World);
	UOutpostInventoryUiSubsystem* InvUi = UOutpostInventoryUiSubsystem::Get(World);
	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World);
	if (!TestNotNull(TEXT("QuestSys"), QuestSys)
		|| !TestNotNull(TEXT("InvUi"), InvUi)
		|| !TestNotNull(TEXT("Router"), Router))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	if (Menu)
	{
		Menu->CloseMenu();
	}
	QuestSys->SetAutoSaveEnabled(false);
	QuestSys->ResetAllProgress();

	// Spawn invitee FIRST so PC_B is the standalone primary controller and binds PartyAccept on UOutpostInputRouter.
	const FString KeyB = TEXT("Stand8P1_Invitee");
	const FString KeyA = TEXT("Stand8P1_Inviter");
	APlayerController* PC_B = nullptr;
	APlayerController* PC_A = nullptr;
	AOutpostCharacter* CharB = SpawnCoopTestPlayer(World, KeyB, TEXT("Invitee"), FVector(200.f, 0.f, 100.f), PC_B);
	AOutpostCharacter* CharA = SpawnCoopTestPlayer(World, KeyA, TEXT("Inviter"), FVector(0.f, 0.f, 100.f), PC_A);
	if (!TestNotNull(TEXT("CharB"), CharB) || !TestNotNull(TEXT("CharA"), CharA) || !TestNotNull(TEXT("PC_B"), PC_B))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	FActorSpawnParameters HudParams;
	HudParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostHUD* HudB = World->SpawnActor<AOutpostHUD>(AOutpostHUD::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, HudParams);
	if (!TestNotNull(TEXT("HudB"), HudB))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	HudB->PlayerOwner = PC_B;
	PC_B->MyHUD = HudB;

	if (AOutpostPlayerController* OutpostPCB = Cast<AOutpostPlayerController>(PC_B))
	{
		if (UOutpostQuestControllerComponent* QuestCtrlB = OutpostPCB->GetQuestControllerComponent())
		{
			QuestCtrlB->BindRouterInput();
		}
	}
	InvUi->BindRouterBagActionIfNeeded();

	QuestSys->RegisterOrRestorePlayer(KeyA);
	QuestSys->RegisterOrRestorePlayer(KeyB);
	TestTrue(TEXT("Inviter sends party invite to Invitee"), QuestSys->InvitePlayerToParty(KeyA, KeyB));
	QuestSys->SyncReplicatedStateNow();
	HudB->RefreshSnapshotForTest(0.016f);
	TestTrue(TEXT("Invitee HUD sees pending party invite"), HudB->GetSnapshot().bHasPendingPartyInvite);

	auto DispatchKeyDown = [&](const FKey& Key)
	{
		const FKeyEvent Ev(Key, FModifierKeysState(), 0, false, 0, 0);
		if (!InvUi->HandlePreKeyDown(Ev))
		{
			Router->HandlePreKeyDown(Ev);
		}
	};
	auto DispatchKeyUp = [&](const FKey& Key)
	{
		const FKeyEvent Ev(Key, FModifierKeysState(), 0, false, 0, 0);
		if (!InvUi->HandlePreKeyUp(Ev))
		{
			Router->HandlePreKeyUp(Ev);
		}
	};

	// Hold LB + press D-Pad Right: InventoryUi (priority 1) MUST NOT steal D-Pad Right; Router resolves PartyAccept!
	DispatchKeyDown(EKeys::Gamepad_LeftShoulder);
	DispatchKeyDown(EKeys::Gamepad_DPad_Right);
	TestFalse(TEXT("LB + D-Pad Right did NOT open Bag"), InvUi->IsWindowOpen(EOutpostInvWindowKind::Bag));
	FOutpostReplicatedQuestSummary SumA, SumB;
	TestTrue(TEXT("Summary A readable"), QuestSys->GetPlayerSummary(KeyA, SumA));
	TestTrue(TEXT("Summary B readable"), QuestSys->GetPlayerSummary(KeyB, SumB));
	TestTrue(TEXT("LB + D-Pad Right accepted the pending party invite"),
		SumB.PartyId > 0 && SumB.PartyId == SumA.PartyId);
	DispatchKeyUp(EKeys::Gamepad_DPad_Right);
	DispatchKeyUp(EKeys::Gamepad_LeftShoulder);

	// Plain D-Pad Right without LB still opens Bag via UOutpostInputRouter (when Slate is available).
	if (FSlateApplication::IsInitialized())
	{
		DispatchKeyDown(EKeys::Gamepad_DPad_Right);
		TestTrue(TEXT("Plain D-Pad Right without LB opens Bag via InputRouter"), InvUi->IsWindowOpen(EOutpostInvWindowKind::Bag));
		DispatchKeyUp(EKeys::Gamepad_DPad_Right);
		InvUi->CloseAllWindows();
	}

	WorldWrapper.DestroyTestWorld(false);
	return !HasAnyErrors();
}

#endif
