#if WITH_DEV_AUTOMATION_TESTS

#include "CollisionQueryParams.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Paths.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostPlaytestBot.h"
#include "OutpostQuest.h"
#include "OutpostQuestUi.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostShapes.h"
#include "Tests/AutomationCommon.h"

namespace
{
	struct FSideQuestTestHarness
	{
		FTestWorldWrapper WorldWrapper;
		UWorld* World = nullptr;
		UOutpostQuestSubsystem* QuestSys = nullptr;
		UOutpostDialogSubsystem* DialogSys = nullptr;
		UOutpostSaveSubsystem* SaveSys = nullptr;
		AOutpostCharacter* Char = nullptr;
		AOutpostPlayerState* PS = nullptr;
		FString PlayerKey;
		FString IsolatedSaveDir;

		bool Init(const FString& InPlayerKey, const FVector& StartLoc = FVector(1100.f, -1700.f, 110.f))
		{
			if (!WorldWrapper.CreateTestWorld(EWorldType::Game))
			{
				return false;
			}
			WorldWrapper.BeginPlayInTestWorld();
			World = WorldWrapper.GetTestWorld();
			if (!World)
			{
				return false;
			}
			QuestSys = UOutpostQuestSubsystem::Find(World);
			DialogSys = UOutpostDialogSubsystem::Find(World);
			SaveSys = UOutpostSaveSubsystem::Find(World);
			if (!QuestSys || !DialogSys)
			{
				return false;
			}

			IsolatedSaveDir = FPaths::ProjectSavedDir() / TEXT("TestSideQuests") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
			if (SaveSys)
			{
				SaveSys->SetStorageDirectoryOverrideForTests(IsolatedSaveDir);
				SaveSys->SetActiveProfile(EOutpostProfileMode::Offline);
				SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
			}

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			PS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
			Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), StartLoc, FRotator::ZeroRotator, Params);
			if (!PS || !Char)
			{
				return false;
			}
			Char->SetPlayerState(PS);
			if (UOutpostInventoryComponent* Inv = PS->GetInventory())
			{
				Inv->InitializeLoadout(InPlayerKey, false);
				Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 3, 0, true, FName(TEXT("visier-eisen")));
			}
			PlayerKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char);
			QuestSys->SetAutoSaveEnabled(false);
			QuestSys->ResetAllProgress();
			QuestSys->RegisterOrRestorePlayer(PlayerKey, 0);
			return true;
		}

		void UnlockAfterH2()
		{
			// Jump to h2b_east_gun so H1 & H2 are completed and the Outpost is in Vorposten state.
			QuestSys->JumpToQuest(FName(TEXT("h2b_east_gun")), PlayerKey, false);
			DialogSys->ResetDialogState();
		}

		bool KillStandUpAndReload(const FVector& StandLoc)
		{
			if (!Char || !QuestSys || !SaveSys)
			{
				return false;
			}
			Char->SetConversationProtected(false);
			Char->SetActorLocation(StandLoc, false, nullptr, ETeleportType::TeleportPhysics);
			for (int32 i = 0; i < 75 && Char->IsSpawnProtected(); ++i)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			Char->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
			if (Char->IsAlive())
			{
				return false;
			}

			// Stand up through real I6b rescue drone + autopilot + serum hold.
			Char->ServerRequestSendDrone();
			WorldWrapper.TickTestWorld(0.05f);
			if (AOutpostRescueDrone* Drone = Char->GetRescueRepState().ActiveDrone.Get())
			{
				Char->ServerToggleDroneAutopilot();
				for (int32 i = 0; i < 600 && Char->IsDowned(); ++i)
				{
					WorldWrapper.TickTestWorld(0.05f);
					if (Drone->IsWithinSerumRange())
					{
						Char->ServerSetDroneSerumHold(true);
					}
				}
			}
			if (!Char->IsAlive())
			{
				return false;
			}

			SaveSys->DeleteProfile(EOutpostProfileMode::Offline);
			if (!QuestSys->SavePlayerProgressToSaveSubsystem(PlayerKey))
			{
				return false;
			}
			QuestSys->ResetAllProgress();
			DialogSys->ResetDialogState();
			if (!SaveSys->LoadProfile(EOutpostProfileMode::Offline))
			{
				return false;
			}
			if (!QuestSys->LoadPlayerProgressFromSaveSubsystem(PlayerKey, false))
			{
				return false;
			}
			WorldWrapper.TickTestWorld(0.05f);
			return true;
		}

		int32 CountBagItem(FName DefId) const
		{
			if (!PS || !PS->GetInventory()) return 0;
			int32 Total = 0;
			for (const FOutpostItemInstance& Item : PS->GetInventory()->GetBagItems())
			{
				if (Item.DefId == DefId)
				{
					Total += FMath::Max(1, Item.StackCount);
				}
			}
			return Total;
		}

		void Cleanup(FAutomationTestBase* Test)
		{
			WorldWrapper.DestroyTestWorld(false);
			if (Test)
			{
				WorldWrapper.ForwardErrorMessages(Test);
			}
			if (!IsolatedSaveDir.IsEmpty())
			{
				IFileManager::Get().DeleteDirectory(*IsolatedSaveDir, false, true);
			}
		}
	};
}

// ============================================================================
// 1. N2 One Short: both outcomes, equal reward, leave-alone, death & reload
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestN2OneShortTest,
	"Outpost.SideQuest.N2OneShortBothOutcomesLeaveAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestN2OneShortTest::RunTest(const FString& Parameters)
{
	const FGameplayTag TagReported = FGameplayTag::RequestGameplayTag(FName(TEXT("Side.N2.Reported")), false);
	const FGameplayTag TagSpared = FGameplayTag::RequestGameplayTag(FName(TEXT("Side.N2.Spared")), false);
	TestTrue(TEXT("Side.N2.Reported tag registered in DefaultGameplayTags.ini"), TagReported.IsValid());
	TestTrue(TEXT("Side.N2.Spared tag registered in DefaultGameplayTags.ini"), TagSpared.IsValid());

	// --- Branch A: Report Ennis at the field radio ---
	int32 MunitionDeltaA = 0;
	int32 VerbandDeltaA = 0;
	{
		FSideQuestTestHarness H;
		if (!TestTrue(TEXT("Init harness for N2 Branch A"), H.Init(TEXT("N2PlayerA"))))
		{
			return false;
		}

		// Unavailable before H2.
		TestFalse(TEXT("N2 unavailable before H2"), H.QuestSys->IsQuestAvailableToAcceptForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));

		H.UnlockAfterH2();
		TestTrue(TEXT("N2 available after H2"), H.QuestSys->IsQuestAvailableToAcceptForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));

		// Leaving N2 untouched causes neither outcome and never traps the player.
		H.WorldWrapper.TickTestWorld(0.25f);
		TestFalse(TEXT("Leaving N2 alone sets neither Reported"), H.QuestSys->GetWorldTags().HasTag(TagReported));
		TestFalse(TEXT("Leaving N2 alone sets neither Spared"), H.QuestSys->GetWorldTags().HasTag(TagSpared));

		const int32 MunBefore = H.CountBagItem(FName(TEXT("munition")));
		const int32 VerBefore = H.CountBagItem(FName(TEXT("verband")));

		// Accept via Tully's radio offer interact.
		TestTrue(TEXT("Accept N2 via offer interact"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1546.f, -1123.3f, 600.f), NAME_None));
		TestTrue(TEXT("N2 active after offer"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestTrue(TEXT("Tully radio offer dialog N2-01 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N2-01"))));

		// Death + stand-up + save + reload at Step 1 (Find Ennis).
		TestTrue(TEXT("N2 Step 1 survives real death and reload"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));
		TestTrue(TEXT("N2 still active after Step 1 reload"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));

		// Talk to Ennis behind the empty water tank.
		TestTrue(TEXT("Talk to Ennis completes Step 1"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
		TestTrue(TEXT("Ennis line N2-02 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N2-02"))));

		// Death + stand-up + save + reload at Step 2 (decision step — player has not decided yet!).
		TestTrue(TEXT("N2 Step 2 survives real death and reload without forcing a choice"),
			H.KillStandUpAndReload(FVector(1950.f, 3200.f, 100.f)));
		TestTrue(TEXT("N2 still open at decision step after reload"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestFalse(TEXT("Still undecided: Reported not set"), H.QuestSys->GetWorldTags().HasTag(TagReported));
		TestFalse(TEXT("Still undecided: Spared not set"), H.QuestSys->GetWorldTags().HasTag(TagSpared));

		// Report Ennis at the field radio (20 steps away).
		TestTrue(TEXT("Report Ennis at field radio"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(2850.f, 2900.f, 0.f), NAME_None));
		TestTrue(TEXT("N2 completed after reporting"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestEqual(TEXT("Recorded branch is report_ennis"),
			H.QuestSys->GetRecordedBranchChoiceForPlayer(H.PlayerKey, FName(TEXT("n2_one_short")), FName(TEXT("n2_decide_ennis"))),
			FName(TEXT("report_ennis")));
		TestTrue(TEXT("Garrity N2-03 line played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N2-03"))));
		TestTrue(TEXT("Side.N2.Reported world tag set"), H.QuestSys->GetWorldTags().HasTag(TagReported));
		TestFalse(TEXT("Side.N2.Spared world tag NOT set"), H.QuestSys->GetWorldTags().HasTag(TagSpared));
		TestTrue(TEXT("Core event n2_ennis_reported applied"), H.QuestSys->HasCoreWorldEvent(FName(TEXT("n2_ennis_reported"))));

		MunitionDeltaA = H.CountBagItem(FName(TEXT("munition"))) - MunBefore;
		VerbandDeltaA = H.CountBagItem(FName(TEXT("verband"))) - VerBefore;
		TestTrue(TEXT("Branch A granted equal reward items"), MunitionDeltaA >= 1 && VerbandDeltaA >= 1);

		// Reload after completion must preserve Reported outcome without duplicating reward.
		const int32 MunAfterA = H.CountBagItem(FName(TEXT("munition")));
		TestTrue(TEXT("Reload after N2 Branch A completion"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));
		TestTrue(TEXT("Side.N2.Reported preserved after reload"), H.QuestSys->GetWorldTags().HasTag(TagReported));
		TestTrue(TEXT("n2_ennis_reported preserved after reload"), H.QuestSys->HasCoreWorldEvent(FName(TEXT("n2_ennis_reported"))));
		TestEqual(TEXT("No duplicate reward on reload"), H.CountBagItem(FName(TEXT("munition"))), MunAfterA);

		H.Cleanup(this);
	}

	// --- Branch B: Walk away (spare Ennis) ---
	{
		FSideQuestTestHarness H;
		if (!TestTrue(TEXT("Init harness for N2 Branch B"), H.Init(TEXT("N2PlayerB"))))
		{
			return false;
		}
		H.UnlockAfterH2();

		const int32 MunBefore = H.CountBagItem(FName(TEXT("munition")));
		const int32 VerBefore = H.CountBagItem(FName(TEXT("verband")));

		TestTrue(TEXT("Accept N2 for Branch B"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestTrue(TEXT("Talk to Ennis for Branch B"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
		// Finish both N2-01 (offer) and N2-02 (Ennis) so Tully's N2-04 radio line starts immediately on walk-away.
		FOutpostDialogActiveSubtitle DrainSub;
		for (int32 g = 0; g < 8 && H.DialogSys->GetCurrentSubtitleForPlayer(H.PlayerKey, DrainSub); ++g)
		{
			H.DialogSys->SkipCurrentLineForPlayer(H.PlayerKey);
		}

		// Walk out along the marked exit path.
		H.Char->SetActorLocation(FVector(750.f, 2100.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		H.QuestSys->Tick(0.1f);

		TestTrue(TEXT("N2 completed after walking away"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestEqual(TEXT("Recorded branch is walk_away"),
			H.QuestSys->GetRecordedBranchChoiceForPlayer(H.PlayerKey, FName(TEXT("n2_one_short")), FName(TEXT("n2_decide_ennis"))),
			FName(TEXT("walk_away")));
		TestTrue(TEXT("Tully N2-04 line played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N2-04"))));
		TestTrue(TEXT("Side.N2.Spared world tag set"), H.QuestSys->GetWorldTags().HasTag(TagSpared));
		TestFalse(TEXT("Side.N2.Reported world tag NOT set"), H.QuestSys->GetWorldTags().HasTag(TagReported));
		TestTrue(TEXT("Core event n2_ennis_spared applied"), H.QuestSys->HasCoreWorldEvent(FName(TEXT("n2_ennis_spared"))));

		const int32 MunitionDeltaB = H.CountBagItem(FName(TEXT("munition"))) - MunBefore;
		const int32 VerbandDeltaB = H.CountBagItem(FName(TEXT("verband"))) - VerBefore;
		TestEqual(TEXT("Reward munition is identical in both N2 outcomes"), MunitionDeltaB, MunitionDeltaA);
		TestEqual(TEXT("Reward bandage is identical in both N2 outcomes"), VerbandDeltaB, VerbandDeltaA);

		H.Cleanup(this);
	}

	return !HasAnyErrors();
}

// ============================================================================
// 2. N4 Tags: optional Ask follow-up, 8/8 rifles, weapon soul, death & reload
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestN4TagsTest,
	"Outpost.SideQuest.N4TagsAskCollectSoulDeathAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestN4TagsTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for N4 Tags"), H.Init(TEXT("N4Player"))))
	{
		return false;
	}
	H.UnlockAfterH2();

	// Accept at Tender Ovid (beside the shrine, well clear of Patience & Shrine Speaker).
	TestTrue(TEXT("Accept N4 at Tender Ovid"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(2150.f, 950.f, 200.f), NAME_None));
	TestTrue(TEXT("N4 active"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));
	TestTrue(TEXT("Ovid offer N4-01 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N4-01"))));
	TestFalse(TEXT("Follow-up N4-02 does NOT play before clicking Ask"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N4-02"))));

	// Click "Ask" (choice index 1) -> N4-02 plays!
	TestTrue(TEXT("Select Ask choice on N4-01"), H.DialogSys->SelectDialogChoiceForPlayer(H.PlayerKey, 1));
	TestTrue(TEXT("Follow-up N4-02 plays after selecting Ask"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N4-02"))));
	H.DialogSys->EndConversationCleanlyForPlayer(H.PlayerKey);

	// Collect first 4 rifles/tags.
	for (int32 i = 0; i < 4; ++i)
	{
		const FName PartId(*FString::Printf(TEXT("n4_rifle_%d"), i));
		TestTrue(FString::Printf(TEXT("Collect %s"), *PartId.ToString()),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector::ZeroVector, PartId));
		TestTrue(FString::Printf(TEXT("Core event %s fired"), *PartId.ToString()), H.QuestSys->HasCoreWorldEvent(PartId));
	}

	// Real death + standup + save + reload at 4/8 progress.
	TestTrue(TEXT("N4 survives real death & reload at 4/8"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));
	TestTrue(TEXT("N4 still active after reload"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));

	// Verify earlier parts are still collected and cannot complete turn-in early.
	TestFalse(TEXT("Cannot turn in N4 with only 4/8 rifles"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1400.f, 1400.f, 200.f), FName(TEXT("Interact.Side.N4.TurnIn"))));

	// Collect remaining 4 rifles/tags.
	for (int32 i = 4; i < 8; ++i)
	{
		const FName PartId(*FString::Printf(TEXT("n4_rifle_%d"), i));
		TestTrue(FString::Printf(TEXT("Collect %s"), *PartId.ToString()),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector::ZeroVector, PartId));
	}

	// Real death + standup + save + reload at 8/8 before turn-in.
	TestTrue(TEXT("N4 survives real death & reload at 8/8"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));

	UOutpostInventoryComponent* Inv = H.PS->GetInventory();
	const FOutpostItemInstance* MainBefore = Inv ? Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) : nullptr;
	const int32 SoulBefore = MainBefore ? MainBefore->Soul : 0;

	// Turn in to Tender Ovid beside the shrine.
	TestTrue(TEXT("Turn in N4 at Tender Ovid"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(2150.f, 950.f, 200.f), NAME_None));
	TestTrue(TEXT("N4 completed"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));
	TestTrue(TEXT("Ovid completion N4-03 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N4-03"))));
	TestTrue(TEXT("Wall display core event n4_tags_wall_display fired"), H.QuestSys->HasCoreWorldEvent(FName(TEXT("n4_tags_wall_display"))));

	const FOutpostItemInstance* MainAfter = Inv ? Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) : nullptr;
	TestTrue(TEXT("N4 granted +100 weapon soul to active weapon"), MainAfter && (MainAfter->Soul - SoulBefore) == 100);

	// Reloading after completion must NOT grant weapon soul a second time.
	const int32 SoulLocked = MainAfter ? MainAfter->Soul : 0;
	TestTrue(TEXT("Reload after N4 completion"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));
	const FOutpostItemInstance* MainPostReload = Inv ? Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) : nullptr;
	TestEqual(TEXT("Weapon soul not duplicated after reload"), MainPostReload ? MainPostReload->Soul : -1, SoulLocked);

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 3. N16 Hold That Pose: camera view cone filter, 10 kills, death & reload
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestN16HoldThatPoseTest,
	"Outpost.SideQuest.N16HoldThatPoseCameraConeDeathAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestN16HoldThatPoseTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for N16"), H.Init(TEXT("N16Player"), FVector(-3600.f, -5400.f, 100.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	// Accept at Lyle.
	TestTrue(TEXT("Accept N16 at Lyle"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(-3600.f, -5600.f, 0.f), NAME_None));
	TestTrue(TEXT("N16 active"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n16_hold_that_pose"))));
	TestTrue(TEXT("Lyle offer N16-01 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N16-01"))));

	auto SpawnCameraEnemyAt = [&](const FVector& Loc) -> AOutpostEnemy*
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AOutpostEnemy* E = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), Loc, FRotator::ZeroRotator, P);
		if (E)
		{
			E->Activate(0, Loc);
			E->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
			E->SetQuestEnemyTag(FName(TEXT("Enemy.Side.N16.CameraTargets")));
		}
		return E;
	};

	// Kill an enemy BEHIND Lyle's camera (outside view cone: origin [-3600,-5600,0], yaw +90 -> looks toward +Y).
	AOutpostEnemy* OutsideEnemy = SpawnCameraEnemyAt(FVector(-3600.f, -6400.f, 100.f));
	if (TestNotNull(TEXT("Spawned outside-camera enemy"), OutsideEnemy))
	{
		OutsideEnemy->RecordDamageContributor(H.Char);
		OutsideEnemy->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f, H.Char);
	}
	TArray<FOutpostQuestBookEntry> Entries;
	H.QuestSys->GetQuestbookEntries(H.PlayerKey, Entries);
	const FOutpostQuestBookEntry* N16Entry = Entries.FindByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n16_hold_that_pose")); });
	TestTrue(TEXT("Kill outside camera view does NOT count (0/10)"),
		N16Entry && !N16Entry->Steps.IsEmpty() && N16Entry->Steps[0].ProgressCurrent == 0);

	// Kill 5 enemies INSIDE Lyle's camera view cone.
	for (int32 i = 0; i < 5; ++i)
	{
		AOutpostEnemy* InView = SpawnCameraEnemyAt(FVector(-3600.f + (i - 2) * 120.f, -4500.f, 100.f));
		if (InView)
		{
			InView->RecordDamageContributor(H.Char);
			InView->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f, H.Char);
		}
	}
	H.QuestSys->GetQuestbookEntries(H.PlayerKey, Entries);
	N16Entry = Entries.FindByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n16_hold_that_pose")); });
	TestTrue(TEXT("5 kills inside camera view counted (5/10)"),
		N16Entry && !N16Entry->Steps.IsEmpty() && N16Entry->Steps[0].ProgressCurrent == 5);

	// Real death + standup + save + reload at 5/10.
	TestTrue(TEXT("N16 survives death & reload at 5/10"), H.KillStandUpAndReload(FVector(-3600.f, -5400.f, 100.f)));
	H.QuestSys->GetQuestbookEntries(H.PlayerKey, Entries);
	N16Entry = Entries.FindByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n16_hold_that_pose")); });
	TestTrue(TEXT("5/10 camera kills preserved after reload"),
		N16Entry && !N16Entry->Steps.IsEmpty() && N16Entry->Steps[0].ProgressCurrent == 5);

	// Kill remaining 5 enemies inside camera view.
	for (int32 i = 0; i < 5; ++i)
	{
		AOutpostEnemy* InView = SpawnCameraEnemyAt(FVector(-3600.f + (i - 2) * 120.f, -4400.f, 100.f));
		if (InView)
		{
			InView->RecordDamageContributor(H.Char);
			InView->ApplyHit(0, 500.f, FVector::ForwardVector, 0.f, H.Char);
		}
	}

	// Real death + reload at Turn-In step.
	TestTrue(TEXT("N16 survives death & reload before talking to Lyle"), H.KillStandUpAndReload(FVector(-3600.f, -5400.f, 100.f)));

	// Turn in to Lyle.
	TestTrue(TEXT("Report back to Lyle"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(-3600.f, -5600.f, 0.f), NAME_None));
	TestTrue(TEXT("N16 completed"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, FName(TEXT("n16_hold_that_pose"))));
	TestTrue(TEXT("Lyle completion N16-02 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N16-02"))));
	TestTrue(TEXT("Poster world tag Side.N16.PosterHung set"),
		H.QuestSys->GetWorldTags().HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Side.N16.PosterHung")), false)));
	TestTrue(TEXT("Core event n16_poster_hung applied"), H.QuestSys->HasCoreWorldEvent(FName(TEXT("n16_poster_hung"))));

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 4. N17 Top of the Board: 3 difficulties, repeatable, anti-exploit, death/reload
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestN17TopOfTheBoardTest,
	"Outpost.SideQuest.N17TopOfTheBoardRepeatDifficultiesNoExploitAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestN17TopOfTheBoardTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for N17"), H.Init(TEXT("N17Player"), FVector(4200.f, 2000.f, 100.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const FName N17Id(TEXT("n17_top_of_the_board"));
	TestTrue(TEXT("Accept N17 at Dunmore"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(4200.f, 2000.f, 0.f), NAME_None));
	TestTrue(TEXT("N17 active"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N17Id));
	TestTrue(TEXT("Dunmore offer N17-01 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N17-01"))));

	// Start Difficulty 0 (Standard: 30 targets, 60s, beat 15).
	TestTrue(TEXT("Start shooting range Difficulty 0"), H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, N17Id, 0));
	TestTrue(TEXT("Shooting range is active"), H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));

	const FName TargetTag = UOutpostQuestSubsystem::MakeShootingRangeTargetTag(H.PlayerKey, N17Id);
	UOutpostInventoryComponent* Inv = H.PS->GetInventory();
	const FOutpostItemInstance* MainWep = Inv ? Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) : nullptr;
	const int32 SoulBefore = MainWep ? MainWep->Soul : 0;
	const int32 LootBefore = Inv ? Inv->GetPersonalLootDrops().Num() : 0;

	// Hit 1 target and verify zero soul, zero loot, zero combat lock!
	AOutpostEnemy* FirstTarget = nullptr;
	for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == TargetTag)
		{
			FirstTarget = *It;
			break;
		}
	}
	if (TestNotNull(TEXT("Range target spawned"), FirstTarget))
	{
		TestTrue(TEXT("Target has IsRangeTarget() == true"), FirstTarget->IsRangeTarget());
		TestTrue(TEXT("Target suppresses soul & loot"), FirstTarget->IsLootAndSoulSuppressed());
		FirstTarget->ApplyHit(0, 50.f, FVector::ForwardVector, 0.f, H.Char);
	}
	const FOutpostItemInstance* MainWepAfter = Inv ? Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet()) : nullptr;
	TestEqual(TEXT("Range hit scored 1"), H.QuestSys->GetShootingRangeCurrentScore(H.PlayerKey), 1);
	TestEqual(TEXT("Range target grants 0 weapon soul"), MainWepAfter ? MainWepAfter->Soul : -1, SoulBefore);
	TestEqual(TEXT("Range target spawns 0 personal loot"), Inv ? Inv->GetPersonalLootDrops().Num() : -1, LootBefore);
	TestFalse(TEXT("Range target does not combat-lock inventory"), Inv && Inv->IsInCombat());

	// Real death mid-range cancels the range cleanly without trapping N17, and reload restores N17 active.
	TestTrue(TEXT("N17 survives real death & reload mid-run"), H.KillStandUpAndReload(FVector(4200.f, 2000.f, 100.f)));
	TestFalse(TEXT("Range cancelled cleanly after death/reload"), H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));
	TestTrue(TEXT("N17 still active for retry after reload"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N17Id));

	auto RunRangeAndScore = [&](int32 DiffIdx, int32 DesiredHits) -> bool
	{
		if (!H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, N17Id, DiffIdx))
		{
			return false;
		}
		int32 Hits = 0;
		for (int32 Guard = 0; Guard < 120 && Hits < DesiredHits && H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey); ++Guard)
		{
			for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
			{
				if (!It->IsStateDead() && It->GetQuestEnemyTag() == TargetTag)
				{
					It->ApplyHit(0, 50.f, FVector::ForwardVector, 0.f, H.Char);
					Hits++;
					break;
				}
			}
		}
		// Let remaining timer finish cleanly if DesiredHits < 30.
		for (int32 t = 0; t < 300 && H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey); ++t)
		{
			H.QuestSys->Tick(0.25f);
		}
		return Hits == DesiredHits;
	};

	const int32 MunBeforeDiff0 = H.CountBagItem(FName(TEXT("munition")));
	TestTrue(TEXT("Complete Difficulty 0 with 18/30 (beats 15)"), RunRangeAndScore(0, 18));
	TestTrue(TEXT("N17 completed"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, N17Id));
	TestEqual(TEXT("Difficulty 0 best score recorded as 18"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 0), 18);
	TestEqual(TEXT("N17 completion count is 1"), H.QuestSys->GetQuestCompletionCountForPlayer(H.PlayerKey, N17Id), 1);
	TestTrue(TEXT("Dunmore completion N17-02 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N17-02"))));
	const int32 MunAfterDiff0 = H.CountBagItem(FName(TEXT("munition")));
	TestEqual(TEXT("First clear of Difficulty 0 grants 1 munition"), MunAfterDiff0 - MunBeforeDiff0, 1);

	// REPEAT Difficulty 0: higher score updates best score & completion count, but grants ZERO extra munition!
	TestTrue(TEXT("Repeat Difficulty 0 with 25/30"), RunRangeAndScore(0, 25));
	TestEqual(TEXT("Difficulty 0 best score improved to 25"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 0), 25);
	TestEqual(TEXT("N17 completion count incremented to 2"), H.QuestSys->GetQuestCompletionCountForPlayer(H.PlayerKey, N17Id), 2);
	TestEqual(TEXT("Repeating Difficulty 0 grants ZERO extra munition (anti-exploit)"), H.CountBagItem(FName(TEXT("munition"))), MunAfterDiff0);

	// Complete Difficulty 1 (beat 22) and Difficulty 2 (beat 27).
	TestTrue(TEXT("Complete Difficulty 1 with 24/30"), RunRangeAndScore(1, 24));
	TestEqual(TEXT("Difficulty 1 first clear grants +1 munition"), H.CountBagItem(FName(TEXT("munition"))), MunAfterDiff0 + 1);
	TestTrue(TEXT("Complete Difficulty 2 with 29/30"), RunRangeAndScore(2, 29));
	TestEqual(TEXT("Difficulty 2 first clear grants +1 munition"), H.CountBagItem(FName(TEXT("munition"))), MunAfterDiff0 + 2);

	// Save + cold reload preserves all 3 difficulty best scores & completion count!
	TestTrue(TEXT("Reload preserves N17 best scores"), H.KillStandUpAndReload(FVector(4200.f, 2000.f, 100.f)));
	TestEqual(TEXT("Diff 0 best score 25 survived reload"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 0), 25);
	TestEqual(TEXT("Diff 1 best score 24 survived reload"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 1), 24);
	TestEqual(TEXT("Diff 2 best score 29 survived reload"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 2), 29);

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 5. N39 Known Offenders: sighting reveal, 4 elite traits, repeat anti-exploit
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestN39KnownOffendersTest,
	"Outpost.SideQuest.N39KnownOffendersSightingTraitsRepeatNoExploitAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestN39KnownOffendersTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for N39"), H.Init(TEXT("N39Player"), FVector(-3800.f, -9500.f, 120.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const FName N39Id(TEXT("n39_known_offenders"));
	TestFalse(TEXT("N39 not active before sighting"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	// Move near Old Tin's location -> sighting tick spawns Old Tin and reveals N39 automatically!
	H.Char->SetActorLocation(FVector(-3800.f, -10100.f, 160.f), false, nullptr, ETeleportType::TeleportPhysics);
	H.QuestSys->Tick(0.25f);
	TestTrue(TEXT("N39 auto-revealed upon sighting Old Tin"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	auto FindEliteByTag = [&](const TCHAR* TagStr) -> AOutpostEnemy*
	{
		const FName Tag(TagStr);
		for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == Tag)
			{
				return *It;
			}
		}
		return nullptr;
	};

	// 1. Old Tin: back shield reduces rear damage (75% reduction), front shot deals full damage.
	AOutpostEnemy* OldTin = FindEliteByTag(TEXT("Enemy.Side.N39.OldTin"));
	if (TestNotNull(TEXT("Old Tin spawned"), OldTin))
	{
		TestTrue(TEXT("Old Tin has back shield trait"), OldTin->HasBackShield());
		OldTin->SetActorRotation(FRotator(0.f, 0.f, 0.f)); // Facing +X
		const float HpBeforeRear = OldTin->GetHealth();
		OldTin->ApplyHit(0, 100.f, FVector(1.f, 0.f, 0.f), 0.f, H.Char); // Shot travelling +X hits back!
		TestTrue(TEXT("Rear shot flagged as back-shield blocked"), OldTin->WasLastShotBlockedByBackShield());
		TestTrue(TEXT("Rear shot reduced damage (~25 instead of 100)"), FMath::IsNearlyEqual(HpBeforeRear - OldTin->GetHealth(), 25.f, 1.f));

		const float HpBeforeFront = OldTin->GetHealth();
		OldTin->ApplyHit(0, 100.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char); // Shot travelling -X hits front!
		TestFalse(TEXT("Front shot bypasses back shield"), OldTin->WasLastShotBlockedByBackShield());
		TestTrue(TEXT("Front shot dealt full 100 damage"), FMath::IsNearlyEqual(HpBeforeFront - OldTin->GetHealth(), 100.f, 1.f));

		OldTin->ApplyHit(0, 1000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
		TestTrue(TEXT("Old Tin defeated"), OldTin->IsStateDead());
	}

	// 2. The Choirboy: high-pitch attack telegraph.
	H.Char->SetActorLocation(FVector(5000.f, -2800.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 t = 0; t < 6 && !FindEliteByTag(TEXT("Enemy.Side.N39.Choirboy")); ++t)
	{
		H.QuestSys->Tick(0.25f);
	}
	AOutpostEnemy* Choirboy = FindEliteByTag(TEXT("Enemy.Side.N39.Choirboy"));
	if (TestNotNull(TEXT("The Choirboy spawned"), Choirboy))
	{
		TestTrue(TEXT("The Choirboy has high-pitch attack telegraph trait"), Choirboy->HasHighPitchAttackTelegraph());
		Choirboy->RecordDamageContributor(H.Char);
		Choirboy->ApplyHit(0, 1000.f, FVector::ForwardVector, 0.f, H.Char);
		TestTrue(TEXT("The Choirboy defeated"), Choirboy->IsStateDead());
	}

	// Real death + standup + save + reload mid-hunt (2/4 elites defeated).
	TestTrue(TEXT("N39 survives real death & reload at 2/4"), H.KillStandUpAndReload(FVector(1400.f, 1400.f, 200.f)));
	TestTrue(TEXT("N39 still active after mid-hunt reload"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	// 3. Mother's Help: fast shepherd revive speed (1.0 s vs normal 2.8 s).
	H.Char->SetActorLocation(FVector(-1600.f, 4900.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 t = 0; t < 6 && !FindEliteByTag(TEXT("Enemy.Side.N39.MothersHelp")); ++t)
	{
		H.QuestSys->Tick(0.25f);
	}
	AOutpostEnemy* MothersHelp = FindEliteByTag(TEXT("Enemy.Side.N39.MothersHelp"));
	if (TestNotNull(TEXT("Mother's Help spawned"), MothersHelp))
	{
		TestTrue(TEXT("Mother's Help revives faster (<= 1.05s vs default 2.8s)"), MothersHelp->GetEffectiveReviveSeconds() <= 1.05f);
		MothersHelp->RecordDamageContributor(H.Char);
		MothersHelp->ApplyHit(0, 1000.f, FVector::ForwardVector, 0.f, H.Char);
		TestTrue(TEXT("Mother's Help defeated"), MothersHelp->IsStateDead());
	}

	// 4. Nine Lives: flees 3 times before it can finally fall.
	H.Char->SetActorLocation(FVector(-1800.f, -3800.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 t = 0; t < 6 && !FindEliteByTag(TEXT("Enemy.Side.N39.NineLives")); ++t)
	{
		H.QuestSys->Tick(0.25f);
	}
	AOutpostEnemy* NineLives = FindEliteByTag(TEXT("Enemy.Side.N39.NineLives"));
	if (TestNotNull(TEXT("Nine Lives spawned"), NineLives))
	{
		TestEqual(TEXT("Nine Lives configured for 3 flees"), NineLives->GetMaxFleeCount(), 3);
		for (int32 FleeIdx = 1; FleeIdx <= 3; ++FleeIdx)
		{
			NineLives->ApplyHit(0, 1000.f, FVector::ForwardVector, 0.f, H.Char);
			TestFalse(FString::Printf(TEXT("Nine Lives survives hit %d to flee"), FleeIdx), NineLives->IsStateDead());
			TestEqual(FString::Printf(TEXT("Nine Lives flee count == %d"), FleeIdx), NineLives->GetFleeCount(), FleeIdx);
			// Advance past brief flee invulnerability window (0.65 s).
			for (int32 w = 0; w < 16; ++w)
			{
				H.WorldWrapper.TickTestWorld(0.05f);
			}
		}
		// 4th fatal hit after 3 flees kills Nine Lives!
		NineLives->ApplyHit(0, 1000.f, FVector::ForwardVector, 0.f, H.Char);
		TestTrue(TEXT("Nine Lives falls after 3 flees"), NineLives->IsStateDead());
	}

	// Death + reload before turning in at notice board.
	TestTrue(TEXT("N39 survives real death & reload before turn-in"), H.KillStandUpAndReload(FVector(240.f, -320.f, 100.f)));

	const int32 MunBeforeFirst = H.CountBagItem(FName(TEXT("munition")));
	TestTrue(TEXT("Turn in N39 at Notice Board"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), NAME_None));
	TestTrue(TEXT("N39 completed"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, N39Id));
	TestEqual(TEXT("N39 completion count == 1"), H.QuestSys->GetQuestCompletionCountForPlayer(H.PlayerKey, N39Id), 1);
	TestTrue(TEXT("Notice Board completion N39-02 played"), H.DialogSys->GetPlayedLineHistory().Contains(FName(TEXT("N39-02"))));
	const int32 MunAfterFirst = H.CountBagItem(FName(TEXT("munition")));
	TestEqual(TEXT("First clear of N39 grants 1 munition"), MunAfterFirst - MunBeforeFirst, 1);

	// REPEAT N39: elites spawn with loot & soul suppressed, and 2nd completion grants ZERO extra items!
	TestTrue(TEXT("Re-accept N39 at Notice Board"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), FName(TEXT("Interact.Side.N39.NoticeBoard"))));
	TestTrue(TEXT("N39 active again for repeat run"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	const FVector EliteLocs[4] = {
		FVector(-3800.f, -10400.f, 120.f),
		FVector(5200.f, -2800.f, 100.f),
		FVector(-1600.f, 5200.f, 100.f),
		FVector(-1800.f, -4000.f, 100.f),
	};
	const TCHAR* EliteTags[4] = {
		TEXT("Enemy.Side.N39.OldTin"),
		TEXT("Enemy.Side.N39.Choirboy"),
		TEXT("Enemy.Side.N39.MothersHelp"),
		TEXT("Enemy.Side.N39.NineLives"),
	};
	for (int32 i = 0; i < 4; ++i)
	{
		H.Char->SetActorLocation(EliteLocs[i], false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 t = 0; t < 6 && !FindEliteByTag(EliteTags[i]); ++t)
		{
			H.QuestSys->Tick(0.25f);
		}
		AOutpostEnemy* RepeatElite = FindEliteByTag(EliteTags[i]);
		if (TestNotNull(FString::Printf(TEXT("Repeat elite %s spawned"), EliteTags[i]), RepeatElite))
		{
			TestTrue(FString::Printf(TEXT("Repeat elite %s suppresses loot & soul (anti-exploit)"), EliteTags[i]),
				RepeatElite->IsLootAndSoulSuppressed());
			for (int32 Hit = 0; Hit < 5 && !RepeatElite->IsStateDead(); ++Hit)
			{
				RepeatElite->ApplyHit(0, 1000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
				if (!RepeatElite->IsStateDead())
				{
					for (int32 w = 0; w < 16; ++w)
					{
						H.WorldWrapper.TickTestWorld(0.05f);
					}
				}
			}
			TestTrue(FString::Printf(TEXT("Repeat elite %s defeated"), EliteTags[i]), RepeatElite->IsStateDead());
		}
	}
	TestTrue(TEXT("Complete repeat N39 turn-in"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), NAME_None));
	TestEqual(TEXT("N39 completion count incremented to 2"), H.QuestSys->GetQuestCompletionCountForPlayer(H.PlayerKey, N39Id), 2);
	TestEqual(TEXT("Repeat N39 grants ZERO extra munition (anti-exploit)"), H.CountBagItem(FName(TEXT("munition"))), MunAfterFirst);

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 6. Isolation (Wave/Nest/Boss), Co-op & Late Join, Questbook UI & PlaytestBot
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestIsolationCoopQuestbookAndBotTest,
	"Outpost.SideQuest.IsolationCoopLateJoinQuestbookAndPlaytestBot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestIsolationCoopQuestbookAndBotTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for isolation/co-op/UI/bot test"), H.Init(TEXT("CoopHost"))))
	{
		return false;
	}
	H.UnlockAfterH2();

	// 1. Side quest never displaces main quest in PrimaryQuestId & Questbook separates Main vs Side.
	TestTrue(TEXT("Accept N4 while H2b main quests are active"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));
	FOutpostReplicatedQuestSummary Summary;
	TestTrue(TEXT("Read player summary"), H.QuestSys->GetPlayerSummary(H.PlayerKey, Summary));
	TestFalse(TEXT("Side quest does NOT displace main quest as PrimaryQuestId"), Summary.PrimaryQuestId == FName(TEXT("n4_tags")));

	TArray<FOutpostQuestBookEntry> Entries, MainList, SideList;
	H.QuestSys->GetQuestbookEntries(H.PlayerKey, Entries);
	OutpostQuestUiRules::PartitionEntriesByCategory(Entries, MainList, SideList);
	TestTrue(TEXT("Questbook has main entries"), !MainList.IsEmpty());
	TestTrue(TEXT("Questbook has separated side entry (n4_tags)"),
		SideList.ContainsByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n4_tags")); }));
	TestFalse(TEXT("Main list contains no side quests"),
		MainList.ContainsByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n4_tags")); }));

	// 2. Suppression in Nest (Z < -150) and during Great Wave (H7): side quests never block or interrupt main quests!
	H.Char->SetActorLocation(FVector(-4200.f, 1800.f, -2500.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Side quests suppressed inside Nest"), H.QuestSys->IsSideQuestContextSuppressedForPlayer(H.PlayerKey));
	TestFalse(TEXT("Cannot accept side quest inside Nest"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
	TestFalse(TEXT("Cannot start shooting range inside Nest"), H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, FName(TEXT("n17_top_of_the_board")), 0));

	// Return to surface, start N17 range, then trigger H7 Great Wave -> range must cancel cleanly!
	H.Char->SetActorLocation(FVector(4200.f, 2000.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	TestTrue(TEXT("Start N17 shooting range on surface"), H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, FName(TEXT("n17_top_of_the_board")), 0));
	TestTrue(TEXT("N17 range active before wave"), H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));

	TestTrue(TEXT("Jump to H7 Great Wave"), H.QuestSys->JumpToQuest(FName(TEXT("h7_great_wave")), H.PlayerKey, false));
	TestFalse(TEXT("N17 range cancelled when Great Wave starts"), H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));
	TestTrue(TEXT("Side quests suppressed during active Great Wave"), H.QuestSys->IsSideQuestContextSuppressedForPlayer(H.PlayerKey));
	TestFalse(TEXT("Cannot start N17 during Great Wave"), H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, FName(TEXT("n17_top_of_the_board")), 0));

	// Active Boss arena suppresses side quests too (The Porter in Raum 5).
	H.UnlockAfterH2();
	if (const UOutpostData* CoreData = UOutpostData::Find(H.World))
	{
		const int32 PorterDefIdx = CoreData->Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("porter"); });
		if (PorterDefIdx != INDEX_NONE)
		{
			FActorSpawnParameters BossParams;
			BossParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AOutpostEnemy* Porter = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-5400.f, 0.f, 100.f), FRotator::ZeroRotator, BossParams))
			{
				Porter->Activate(PorterDefIdx, FVector(-5400.f, 0.f, 100.f));
				H.Char->SetActorLocation(FVector(-5200.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				TestTrue(TEXT("Side quests suppressed inside active Porter boss arena"), H.QuestSys->IsSideQuestContextSuppressedForPlayer(H.PlayerKey));
				TestFalse(TEXT("Cannot accept side quest inside active boss fight"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
				Porter->Destroy();
			}
		}
	}
	H.Char->SetActorLocation(FVector(1400.f, 1400.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);

	// 3. Co-op party & late joiner receive side quest branch state cleanly.
	H.UnlockAfterH2();
	H.QuestSys->SetPlayerParty(H.PlayerKey, 1);
	H.QuestSys->RegisterOrRestorePlayer(TEXT("CoopMate"), 1);
	H.QuestSys->JumpToQuest(FName(TEXT("h2b_east_gun")), H.PlayerKey, false);
	H.QuestSys->SetPlayerParty(H.PlayerKey, 1);
	H.QuestSys->SetPlayerParty(TEXT("CoopMate"), 1);

	// Give CoopMate H2 completion too so both can run N2 together.
	FOutpostPlayerQuestSaveData HostSave;
	H.QuestSys->ExportPlayerQuestSave(H.PlayerKey, HostSave);
	HostSave.PlayerKey = TEXT("CoopMate");
	H.QuestSys->ImportPlayerQuestSave(HostSave, false);
	H.QuestSys->SetPlayerParty(TEXT("CoopMate"), 1);

	TestTrue(TEXT("Host accepts N2"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
	TestTrue(TEXT("Mate accepts N2"), H.QuestSys->AcceptSideQuestForPlayer(TEXT("CoopMate"), FName(TEXT("n2_one_short"))));
	TestTrue(TEXT("Host talks to Ennis (party advances)"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
	TestTrue(TEXT("Host reports Ennis at field radio (party completes)"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(2850.f, 2900.f, 0.f), NAME_None));
	TestTrue(TEXT("CoopMate also completed N2"), H.QuestSys->IsQuestCompletedForPlayer(TEXT("CoopMate"), FName(TEXT("n2_one_short"))));
	TestEqual(TEXT("CoopMate recorded branch report_ennis"),
		H.QuestSys->GetRecordedBranchChoiceForPlayer(TEXT("CoopMate"), FName(TEXT("n2_one_short")), FName(TEXT("n2_decide_ennis"))),
		FName(TEXT("report_ennis")));

	// Late joiner sees replicated core event on AOutpostQuestState.
	const AOutpostQuestState* RepState = AOutpostQuestState::Find(H.World);
	TestTrue(TEXT("Replicated quest state exposes n2_ennis_reported for late joiners"),
		RepState && RepState->HasCoreWorldEvent(FName(TEXT("n2_ennis_reported"))));

#if !UE_BUILD_SHIPPING
	// 4. PlaytestBot optional side-quest flag & main-quest timing comparability.
	const FOutpostPlaytestBotConfig DefaultBot = FOutpostPlaytestBotConfig::MakePreset(EOutpostPlaytestVariant::Normal);
	TestFalse(TEXT("PlaytestBot side quests are OFF by default"), DefaultBot.bIncludeSideQuests);

	FOutpostPlaytestBotConfig ParsedBot;
	TestTrue(TEXT("Parse -PlaytestBot -BotSideQuests"),
		FOutpostPlaytestBotConfig::ParseFromCommandLine(TEXT("-PlaytestBot -BotSideQuests"), ParsedBot));
	TestTrue(TEXT("ParsedBot enables bIncludeSideQuests"), ParsedBot.bIncludeSideQuests);

	FOutpostPlaytestBotReport Rep;
	Rep.bCompletedCampaign = true;
	Rep.TotalPlaytimeSeconds = 1200.0;
	Rep.BotPauseOverheadSeconds = 60.0;
	Rep.SideQuestPlaytimeSeconds = 200.0;
	Rep.EvaluateGoals();
	TestTrue(TEXT("NetPlaytimeSeconds excludes SideQuestPlaytimeSeconds (1200 - 60 - 200 == 940)"),
		FMath::IsNearlyEqual(Rep.NetPlaytimeSeconds, 940.0, 0.01));
	TestTrue(TEXT("Main-quest Jam 15-min goal evaluated cleanly without side-quest inflation"), Rep.bMeetsJam15MinRule);
#endif

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 7. No placeholders in Shipping: requiredAssets gate (Shipping hidden vs Dev warning)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestShippingAssetGateTest,
	"Outpost.SideQuest.ShippingAssetGateHidesMissingAndDevWarns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestShippingAssetGateTest::RunTest(const FString& Parameters)
{
	struct FWarningCaptureDevice final : public FOutputDevice
	{
		TArray<FString> Warnings;

		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			(void)Category;
			if (Verbosity == ELogVerbosity::Warning && V)
			{
				Warnings.Add(FString(V));
			}
		}
	};

	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for Shipping asset gate test"), H.Init(TEXT("ShipGateTester"))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(H.World);
	if (!TestNotNull(TEXT("QuestData loaded"), QuestData))
	{
		H.Cleanup(this);
		return false;
	}

	// 1. Every side quest in quests.json must declare non-empty requiredAssets.
	const FName SideIds[5] = {
		FName(TEXT("n2_one_short")),
		FName(TEXT("n4_tags")),
		FName(TEXT("n16_hold_that_pose")),
		FName(TEXT("n17_top_of_the_board")),
		FName(TEXT("n39_known_offenders")),
	};
	for (FName Id : SideIds)
	{
		const FOutpostQuestDef* Def = QuestData->FindQuest(Id);
		TestTrue(FString::Printf(TEXT("Side quest '%s' exists and declares requiredAssets"), *Id.ToString()),
			Def != nullptr && !Def->RequiredAssets.IsEmpty());
	}

	// 2. Simulate Shipping with ONLY N39's assets present and all SideQuests/* custom meshes missing:
	//    -> N39 must be offered and playable; N2, N4, N16, N17 must be completely hidden!
	H.QuestSys->SetShippingAssetGateOverrideForTests(true);
	H.QuestSys->SetAssetExistsOverrideForTests([](const FString& Path)
	{
		return !Path.Contains(TEXT("/SideQuests/"));
	});

	TArray<FName> AvailShip;
	H.QuestSys->GetAvailableSideQuestIdsForPlayer(H.PlayerKey, AvailShip);
	TestTrue(TEXT("Shipping: N39 available when all its requiredAssets exist"), AvailShip.Contains(FName(TEXT("n39_known_offenders"))));
	TestFalse(TEXT("Shipping: N2 hidden when SK_Npc_Ennis missing"), AvailShip.Contains(FName(TEXT("n2_one_short"))));
	TestFalse(TEXT("Shipping: N4 hidden when SM_Side_DogTags missing"), AvailShip.Contains(FName(TEXT("n4_tags"))));
	TestFalse(TEXT("Shipping: N16 hidden when Lyle/Camera/Poster missing"), AvailShip.Contains(FName(TEXT("n16_hold_that_pose"))));
	TestFalse(TEXT("Shipping: N17 hidden when SM_Side_RangeTarget missing"), AvailShip.Contains(FName(TEXT("n17_top_of_the_board"))));

	// Offer interact, direct accept, and shooting range start must all fail for missing-asset quests in Shipping.
	TestFalse(TEXT("Shipping: cannot accept N2 directly"),
		H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
	TestFalse(TEXT("Shipping: offer interact for N16 ignored"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(-3600.f, -5600.f, 0.f), FName(TEXT("Interact.Side.N16.Offer"))));
	TestFalse(TEXT("Shipping: N17 shooting range blocked when target mesh missing"),
		H.QuestSys->StartShootingRangeForPlayer(H.PlayerKey, FName(TEXT("n17_top_of_the_board")), 0));

	// Zero Questbook entry for hidden quests.
	TArray<FOutpostQuestBookEntry> ShipBook;
	H.QuestSys->GetQuestbookEntries(H.PlayerKey, ShipBook);
	TestFalse(TEXT("Shipping: no N2 entry in Questbook"),
		ShipBook.ContainsByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n2_one_short")); }));
	TestFalse(TEXT("Shipping: no N16 entry in Questbook"),
		ShipBook.ContainsByPredicate([](const FOutpostQuestBookEntry& E) { return E.EntryId == FName(TEXT("n16_hold_that_pose")); }));

	// Also verify sighting-based quest (N39) spawns ZERO ambient elites in Shipping when one of its assets is missing!
	H.QuestSys->SetAssetExistsOverrideForTests([](const FString&) { return false; });
	H.Char->SetActorLocation(FVector(-3800.f, -10100.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 t = 0; t < 4; ++t)
	{
		H.QuestSys->Tick(0.25f);
	}
	bool bAnyN39EliteSpawned = false;
	for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
	{
		if (It->GetQuestEnemyTag().ToString().StartsWith(TEXT("Enemy.Side.N39.")))
		{
			bAnyN39EliteSpawned = true;
			break;
		}
	}
	TestFalse(TEXT("Shipping: sighting quest spawns ZERO enemies/NPCs when an asset is missing"), bAnyN39EliteSpawned);
	TestFalse(TEXT("Shipping: N39 not auto-offered on sighting when an asset is missing"),
		H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n39_known_offenders"))));

	// 3. Outside Shipping: same missing assets remain playable AND emit a clear Warning!
	H.QuestSys->SetShippingAssetGateOverrideForTests(false);
	H.QuestSys->SetAssetExistsOverrideForTests([](const FString& Path)
	{
		return !Path.Contains(TEXT("/SideQuests/"));
	});

	FWarningCaptureDevice Capture;
	if (GLog)
	{
		GLog->AddOutputDevice(&Capture);
	}
	H.Char->SetActorLocation(FVector(1400.f, 1400.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bAcceptedInDev = H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n16_hold_that_pose")));
	if (GLog)
	{
		GLog->RemoveOutputDevice(&Capture);
	}
	TestTrue(TEXT("Non-Shipping: N16 stays playable with placeholder fallback"), bAcceptedInDev);
	TestTrue(TEXT("Non-Shipping: missing requiredAssets logged a Warning"),
		Capture.Warnings.ContainsByPredicate([](const FString& W)
		{
			return W.Contains(TEXT("n16_hold_that_pose")) && W.Contains(TEXT("SK_Npc_Lyle"));
		}));

	// Reset test overrides cleanly.
	H.QuestSys->SetShippingAssetGateOverrideForTests(TOptional<bool>());
	H.QuestSys->SetAssetExistsOverrideForTests(TFunction<bool(const FString&)>());

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// 8. Real-gameplay review verification: Main priority vs N4/Patience, HUD E-prompts,
//    range shot (no kill), N17 choices/disconnect/pending reload, Choirboy attack,
//    Mother's Help live revival, Nine Lives NavMesh flee, N39 no post-clear sighting,
//    N16 respawn anti-farm, and separated Ending main/side counts
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestRealGameplayReviewTest,
	"Outpost.SideQuest.RealGameplayPriorityHudElitesRangeAndEnding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestRealGameplayReviewTest::RunTest(const FString& Parameters)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for real-gameplay review test"), H.Init(TEXT("RealPlayTester"), FVector(1400.f, 1400.f, 200.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(H.World);
	const UOutpostData* CoreData = UOutpostData::Find(H.World);
	if (!TestNotNull(TEXT("QuestData loaded"), QuestData) || !TestNotNull(TEXT("CoreData loaded"), CoreData))
	{
		H.Cleanup(this);
		return false;
	}

	// 1. HUD "E" prompts for side-quest offers, N2 field radio, and N17 shooting range (+ hidden in Shipping!).
	{
		TArray<FOutpostQuestBookEntry> AuthEntries;
		FOutpostReplicatedQuestSummary Summary;
		H.QuestSys->GetQuestbookEntries(H.PlayerKey, AuthEntries);
		H.QuestSys->GetPlayerSummary(H.PlayerKey, Summary);

		FString PromptLabel;
		TestTrue(TEXT("HUD E-prompt shown at Dunmore N17 offer"),
			OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(4200.f, 2000.f, 0.f), &AuthEntries, &Summary, false, PromptLabel));
		TestTrue(TEXT("Dunmore offer prompt names Dunmore"), PromptLabel.Contains(TEXT("Dunmore")));

		// Simulate Shipping with missing SideQuests assets -> Dunmore offer prompt MUST disappear!
		H.QuestSys->SetShippingAssetGateOverrideForTests(true);
		H.QuestSys->SetAssetExistsOverrideForTests([](const FString& P) { return !P.Contains(TEXT("/SideQuests/")); });
		PromptLabel.Empty();
		TestFalse(TEXT("Shipping hides Dunmore E-prompt when SM_Side_RangeTarget is missing"),
			OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(4200.f, 2000.f, 0.f), &AuthEntries, &Summary, false, PromptLabel));
		H.QuestSys->SetShippingAssetGateOverrideForTests(TOptional<bool>());
		H.QuestSys->SetAssetExistsOverrideForTests(TFunction<bool(const FString&)>());

		// Active N2 field radio prompt (BranchChoice interact).
		TestTrue(TEXT("Accept N2"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestTrue(TEXT("Talk to Ennis"), H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
		H.QuestSys->GetQuestbookEntries(H.PlayerKey, AuthEntries);
		H.QuestSys->GetPlayerSummary(H.PlayerKey, Summary);
		PromptLabel.Empty();
		TestTrue(TEXT("HUD E-prompt shown at N2 field radio"),
			OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(2850.f, 2900.f, 0.f), &AuthEntries, &Summary, true, PromptLabel));
		TestTrue(TEXT("Field radio prompt is localized German"), PromptLabel.Contains(TEXT("Feldfunk")));

		// Active N17 shooting range prompt (shown before run, hidden during active run).
		TestTrue(TEXT("Accept N17"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n17_top_of_the_board"))));
		H.QuestSys->GetQuestbookEntries(H.PlayerKey, AuthEntries);
		H.QuestSys->GetPlayerSummary(H.PlayerKey, Summary);
		PromptLabel.Empty();
		TestTrue(TEXT("HUD E-prompt shown at N17 shooting range before run"),
			OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(4200.f, 2000.f, 0.f), &AuthEntries, &Summary, false, PromptLabel));
	}

	// 2. N4 & Patience simultaneously at the Shrine + active N2 resting during Great Wave!
	{
		H.UnlockAfterH2();
		TestTrue(TEXT("Accept N2 before wave"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestTrue(TEXT("Talk to Ennis before wave"), H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
		TestTrue(TEXT("Accept N4 before wave"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));
		for (int32 i = 0; i < 8; ++i)
		{
			TestTrue(TEXT("Collect N4 rifle before wave"),
				H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector::ZeroVector, FName(*FString::Printf(TEXT("n4_rifle_%d"), i))));
		}

		// Complete H2b trio to legitimately enter H7 while keeping N2 and N4 active!
		for (int32 Guard = 0; Guard < 20 && !H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("h7_great_wave"))); ++Guard)
		{
			H.QuestSys->CompleteCurrentObjectiveForPlayer(H.PlayerKey);
		}
		if (TestTrue(TEXT("H7 Great Wave active alongside N2 and N4"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("h7_great_wave")))))
		{
			// During Great Wave, walking into N2's walk_away exit [750, 2100, 0] MUST NOT decide N2!
			H.Char->SetActorLocation(FVector(750.f, 2100.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			H.QuestSys->Tick(0.2f);
			TestTrue(TEXT("N2 stays active (never self-decides during Great Wave)"),
				H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
			TestFalse(TEXT("N2 NOT completed during Great Wave"),
				H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));

			// Advance H7 stage 1 so h7_take_patience is the active objective at the Shrine [1400, 1400, 200].
			TestTrue(TEXT("Complete h7_hold_gate to reach h7_take_patience"), H.QuestSys->CompleteCurrentObjectiveForPlayer(H.PlayerKey));

			// Check HUD E-prompt at Shrine [1400, 1400, 200]: MUST show Patience (main quest), NEVER N4!
			TArray<FOutpostQuestBookEntry> Entries;
			FOutpostReplicatedQuestSummary Sum;
			H.QuestSys->GetQuestbookEntries(H.PlayerKey, Entries);
			H.QuestSys->GetPlayerSummary(H.PlayerKey, Sum);
			FString ShrinePrompt;
			TestTrue(TEXT("HUD E-prompt active at Shrine"),
				OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(1400.f, 1400.f, 200.f), &Entries, &Sum, false, ShrinePrompt));
			TestTrue(TEXT("Shrine E-prompt is Patience (main quest), not N4"),
				ShrinePrompt.Contains(TEXT("heavy gun")) || ShrinePrompt.Contains(TEXT("Patience")));

			// Press E at Shrine -> takes Patience, does NOT touch N4!
			TestTrue(TEXT("Press E at Shrine takes Patience"),
				H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1400.f, 1400.f, 200.f), NAME_None));
			TestTrue(TEXT("Player received Patience tag"),
				H.QuestSys->FindPlayerTags(H.PlayerKey)
				&& H.QuestSys->FindPlayerTags(H.PlayerKey)->HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Player.Weapon.Patience")), false)));
			TestTrue(TEXT("N4 still active (untouched by Patience interact at Shrine)"),
				H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n4_tags"))));
		}
	}

	// 3. N17: Dunmore 3-choice dialog, real line-trace shot on range_target (ShowHit returns false = no kill),
	//    disconnect cancels run without score, and PendingGrant survives reload!
	{
		H.UnlockAfterH2();
		const FName N17Id(TEXT("n17_top_of_the_board"));
		H.Char->SetActorLocation(FVector(4200.f, 2000.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("Interact at Dunmore opens N17-01 with 3 difficulty choices"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(4200.f, 2000.f, 0.f), NAME_None));
		// Choose Veteran (choice index 1 -> n17_diff_1) directly from Dunmore's dialog!
		TestTrue(TEXT("Select Veteran difficulty via Dunmore dialog choice"),
			H.DialogSys->SelectDialogChoiceForPlayer(H.PlayerKey, 1));
		TestTrue(TEXT("Veteran shooting range run started via dialog choice"),
			H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));

		// Real weapon trace shot against spawned range_target!
		const FName TargetTag = UOutpostQuestSubsystem::MakeShootingRangeTargetTag(H.PlayerKey, N17Id);
		AOutpostEnemy* Target = nullptr;
		for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
		{
			if (!It->IsStateDead() && It->GetQuestEnemyTag() == TargetTag)
			{
				Target = *It;
				break;
			}
		}
		if (TestNotNull(TEXT("Range target spawned for real trace shot"), Target))
		{
			const FVector TgtCenter = Target->GetActorLocation() + FVector(0.f, 0.f, 12.f);
			const FVector ShotOrigin = TgtCenter - FVector(400.f, 0.f, 0.f);
			const FVector ShotDir = (TgtCenter - ShotOrigin).GetSafeNormal();
			FHitResult Hit;
			FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(OutpostRangeShotTest), false, H.Char);
			const bool bTraced = H.World->LineTraceSingleByChannel(Hit, ShotOrigin, TgtCenter + ShotDir * 120.f, OUTPOST_WEAPON_TRACE, TraceParams);
			const int32 HitPart = (bTraced && Hit.GetActor() == Target) ? Target->FindPart(Hit.GetComponent()) : AOutpostEnemy::BodyPart;
			TestTrue(TEXT("Weapon trace / part resolution hits range target"), HitPart != INDEX_NONE);
			// ShowHit MUST return false so shooting-range targets NEVER trigger kill markers or count as kills!
			TestFalse(TEXT("ShowHit on range_target returns false (never counts as a kill)"),
				Target->ShowHit(HitPart, bTraced ? Hit.ImpactPoint : TgtCenter, ShotDir, 40.f));
			TestTrue(TEXT("ApplyHit destroys range target and registers range score"),
				Target->ApplyHit(HitPart, 40.f, ShotDir, 0.f, H.Char));
			TestEqual(TEXT("Shooting range score incremented to 1"), H.QuestSys->GetShootingRangeCurrentScore(H.PlayerKey), 1);
		}

		// Disconnect mid-run MUST cancel immediately without recording score or completion!
		H.QuestSys->NotifyPlayerDisconnected(H.PlayerKey);
		TestFalse(TEXT("Disconnect cancels active shooting range run"), H.QuestSys->IsShootingRangeActiveForPlayer(H.PlayerKey));
		TestEqual(TEXT("Disconnect leaves best score at 0 (no score recorded)"), H.QuestSys->GetShootingRangeBestScore(H.PlayerKey, N17Id, 1), 0);

		// PendingGrant reload survival for N17 difficulty first-clear reward:
		const FString PendingKey = TEXT("N17PendingReloadPlayer");
		H.QuestSys->RegisterOrRestorePlayer(PendingKey, 0);
		FOutpostPlayerQuestSaveData BaseSave;
		H.QuestSys->ExportPlayerQuestSave(H.PlayerKey, BaseSave);
		BaseSave.PlayerKey = PendingKey;
		BaseSave.ActiveQuests.Reset();
		H.QuestSys->ImportPlayerQuestSave(BaseSave, false);
		TestTrue(TEXT("Start N17 diff 0 for player without inventory"), H.QuestSys->StartShootingRangeForPlayer(PendingKey, N17Id, 0));
		const FName PendTag = UOutpostQuestSubsystem::MakeShootingRangeTargetTag(PendingKey, N17Id);
		for (int32 Guard = 0; Guard < 120 && H.QuestSys->IsShootingRangeActiveForPlayer(PendingKey); ++Guard)
		{
			for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
			{
				if (!It->IsStateDead() && It->GetQuestEnemyTag() == PendTag)
				{
					It->ApplyHit(0, 50.f, FVector::ForwardVector, 0.f, nullptr);
					break;
				}
			}
		}
		for (int32 t = 0; t < 260 && H.QuestSys->IsShootingRangeActiveForPlayer(PendingKey); ++t)
		{
			H.QuestSys->Tick(0.25f);
		}
		TestEqual(TEXT("N17 first-clear munition queued in PendingItemGrants"), H.QuestSys->GetPendingItemGrantCount(PendingKey), 1);
		FOutpostPlayerQuestSaveData PendSave;
		H.QuestSys->ExportPlayerQuestSave(PendingKey, PendSave);
		H.QuestSys->ImportPlayerQuestSave(PendSave, false);
		TestEqual(TEXT("N17 PendingItemGrant survived save & reload"), H.QuestSys->GetPendingItemGrantCount(PendingKey), 1);
	}

	// 4. The Choirboy real attack + replicated EliteFlags, Mother's Help live revival, Nine Lives NavMesh flee!
	{
		H.UnlockAfterH2();
		const int32 SpitterIdx = CoreData->Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("spitter"); });
		const int32 ShepherdIdx = CoreData->Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("shepherd"); });
		const int32 RunnerIdx = CoreData->Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("runner"); });
		const int32 ShooterIdx = CoreData->Enemies().IndexOfByPredicate([](const FOutpostEnemyDef& D) { return D.Id == TEXT("shooter"); });

		FActorSpawnParameters Sp;
		Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		// 4a. The Choirboy real attack triggers MulticastPlayTelegraphCue & replicates EliteFlags!
		if (SpitterIdx != INDEX_NONE)
		{
			if (AOutpostEnemy* Choirboy = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(5200.f, -2800.f, 100.f), FRotator::ZeroRotator, Sp))
			{
				Choirboy->Activate(SpitterIdx, FVector(5200.f, -2800.f, 100.f));
				FOutpostEnemyEliteTraits ChoirTraits;
				ChoirTraits.bHighPitchAttackTelegraph = true;
				Choirboy->ApplyEliteTraits(ChoirTraits);
				TestTrue(TEXT("Choirboy replicates HighPitchTelegraph bit in State.EliteFlags"), (Choirboy->GetReplicatedEliteFlags() & 0x02u) != 0);

				H.Char->SetActorLocation(FVector(5700.f, -2800.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				for (int32 i = 0; i < 20 && Choirboy->GetHighPitchTelegraphCount() == 0; ++i)
				{
					H.WorldWrapper.TickTestWorld(0.1f);
				}
				TestTrue(TEXT("The Choirboy played high-pitch multicast telegraph on real attack"), Choirboy->GetHighPitchTelegraphCount() >= 1);
				Choirboy->Destroy();
			}
		}

		// 4b. Mother's Help real fast revival brings a fallen runner back to life in ~1.0 s!
		if (ShepherdIdx != INDEX_NONE && RunnerIdx != INDEX_NONE)
		{
			AOutpostEnemy* Fallen = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-1600.f, 5200.f, 100.f), FRotator::ZeroRotator, Sp);
			AOutpostEnemy* Shepherd = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-1800.f, 5200.f, 100.f), FRotator::ZeroRotator, Sp);
			if (TestNotNull(TEXT("Fallen runner spawned"), Fallen) && TestNotNull(TEXT("Mother's Help spawned"), Shepherd))
			{
				Fallen->Activate(RunnerIdx, FVector(-1600.f, 5200.f, 100.f));
				Shepherd->Activate(ShepherdIdx, FVector(-1800.f, 5200.f, 100.f));
				FOutpostEnemyEliteTraits RevTraits;
				RevTraits.OverrideReviveSeconds = 1.0f;
				RevTraits.OverrideReviveCooldown = 2.0f;
				Shepherd->ApplyEliteTraits(RevTraits);
				TestTrue(TEXT("Mother's Help replicates FastRevive bit"), (Shepherd->GetReplicatedEliteFlags() & 0x04u) != 0);

				// Kill runner cleanly without overkill dismemberment so it can be revived.
				Fallen->ApplyHit(0, Fallen->GetHealth(), FVector::ForwardVector, 0.f, H.Char);
				TestTrue(TEXT("Fallen runner is dead and revivable"), Fallen->IsStateDead() && Fallen->CanBeRevived());

				// Keep player within notice/combat distance so Shepherd runs AI and revives Fallen.
				H.Char->SetActorLocation(FVector(-1100.f, 5200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				for (int32 i = 0; i < 24 && Fallen->IsStateDead(); ++i)
				{
					H.WorldWrapper.TickTestWorld(0.1f);
				}
				TestFalse(TEXT("Mother's Help revived fallen ally in live tick"), Fallen->IsStateDead());
				TestEqual(TEXT("Fallen ally revive count == 1"), Fallen->GetReviveCount(), 1);
				Fallen->Destroy();
				Shepherd->Destroy();
			}
		}

		// 4c. Nine Lives picks a stable flee goal away from attacker (no spinning in place) & replicates MultiFlee!
		if (ShooterIdx != INDEX_NONE)
		{
			if (AOutpostEnemy* NineLives = H.World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), FVector(-1800.f, -4000.f, 100.f), FRotator::ZeroRotator, Sp))
			{
				NineLives->Activate(ShooterIdx, FVector(-1800.f, -4000.f, 100.f));
				FOutpostEnemyEliteTraits FleeTraits;
				FleeTraits.MaxFleeCount = 3;
				NineLives->ApplyEliteTraits(FleeTraits);
				TestTrue(TEXT("Nine Lives replicates MultiFlee bit"), (NineLives->GetReplicatedEliteFlags() & 0x08u) != 0);

				H.Char->SetActorLocation(FVector(-1400.f, -4000.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				NineLives->ApplyHit(0, 1000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
				TestTrue(TEXT("Nine Lives entered flee burst with fixed reachable goal"), NineLives->IsFleeing() && NineLives->HasFleeGoal());
				const FVector GoalA = NineLives->GetFleeGoalLocation();
				TestTrue(TEXT("Flee goal moves away from attacker"), FVector::Dist2D(GoalA, H.Char->GetActorLocation()) > 450.f);
				H.WorldWrapper.TickTestWorld(0.1f);
				H.WorldWrapper.TickTestWorld(0.1f);
				TestTrue(TEXT("Flee goal remains stable across ticks (no spinning in place)"),
					FVector::DistSquared2D(GoalA, NineLives->GetFleeGoalLocation()) < 100.f);
				NineLives->Destroy();
			}
		}
	}

	// 5. Ending counts separate Main vs Side quests (and hide blocked side quests in Shipping) + Import skips blocked quests!
	{
		H.UnlockAfterH2();
		TestTrue(TEXT("Accept and complete N2 for ending count check"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, FName(TEXT("n2_one_short"))));
		TestTrue(TEXT("Talk to Ennis"), H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(1950.f, 3200.f, 0.f), NAME_None));
		TestTrue(TEXT("Report Ennis"), H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(2850.f, 2900.f, 0.f), NAME_None));

		FOutpostPlayerEndingInfo EndInfo;
		TestTrue(TEXT("Read ending info"), H.QuestSys->GetPlayerEndingInfo(H.PlayerKey, EndInfo));
		TestEqual(TEXT("Ending TotalQuestCount counts MAIN quests only"), EndInfo.TotalQuestCount, QuestData->CountMainQuests());
		TestEqual(TEXT("Ending CompletedSideQuestCount == 1"), EndInfo.CompletedSideQuestCount, 1);
		TestEqual(TEXT("Ending TotalSideQuestCount == 5 outside Shipping"), EndInfo.TotalSideQuestCount, 5);

		// In Shipping with all side quests missing assets, TotalSideQuestCount == 0 and ImportPlayerQuestSave skips blocked quests!
		H.QuestSys->SetShippingAssetGateOverrideForTests(true);
		H.QuestSys->SetAssetExistsOverrideForTests([](const FString&) { return false; });
		TestTrue(TEXT("Read ending info in Shipping"), H.QuestSys->GetPlayerEndingInfo(H.PlayerKey, EndInfo));
		TestEqual(TEXT("Shipping hides unavailable side quests from TotalSideQuestCount"), EndInfo.TotalSideQuestCount, 0);
		TestEqual(TEXT("Shipping hides unavailable side quests from CompletedSideQuestCount"), EndInfo.CompletedSideQuestCount, 0);

		FOutpostPlayerQuestSaveData BlockedSave;
		H.QuestSys->ExportPlayerQuestSave(H.PlayerKey, BlockedSave);
		FOutpostActiveQuestSaveData FakeActive;
		FakeActive.QuestId = FName(TEXT("n16_hold_that_pose"));
		BlockedSave.ActiveQuests.Add(FakeActive);
		H.QuestSys->ImportPlayerQuestSave(BlockedSave, false);
		TestFalse(TEXT("ImportPlayerQuestSave skips Shipping-blocked side quests"),
			H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, FName(TEXT("n16_hold_that_pose"))));

		H.QuestSys->SetShippingAssetGateOverrideForTests(TOptional<bool>());
		H.QuestSys->SetAssetExistsOverrideForTests(TFunction<bool(const FString&)>());
	}

	// 6. N39 after first clear: sighting MUST NOT auto-start N39 again!
	{
		H.UnlockAfterH2();
		const FName N39Id(TEXT("n39_known_offenders"));
		TestTrue(TEXT("Accept N39"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, N39Id));
		const FVector EliteLocs[4] = {
			FVector(-3800.f, -10400.f, 120.f),
			FVector(5200.f, -2800.f, 100.f),
			FVector(-1600.f, 5200.f, 100.f),
			FVector(-1800.f, -4000.f, 100.f),
		};
		const TCHAR* EliteTags[4] = {
			TEXT("Enemy.Side.N39.OldTin"),
			TEXT("Enemy.Side.N39.Choirboy"),
			TEXT("Enemy.Side.N39.MothersHelp"),
			TEXT("Enemy.Side.N39.NineLives"),
		};
		for (int32 i = 0; i < 4; ++i)
		{
			H.Char->SetActorLocation(EliteLocs[i], false, nullptr, ETeleportType::TeleportPhysics);
			const FName Tag(EliteTags[i]);
			AOutpostEnemy* Elite = nullptr;
			for (int32 t = 0; t < 8 && !Elite; ++t)
			{
				H.QuestSys->Tick(0.25f);
				for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
				{
					if (!It->IsStateDead() && It->GetQuestEnemyTag() == Tag)
					{
						Elite = *It;
						break;
					}
				}
			}
			if (TestNotNull(FString::Printf(TEXT("N39 elite %s spawned"), EliteTags[i]), Elite))
			{
				for (int32 Hit = 0; Hit < 5 && !Elite->IsStateDead(); ++Hit)
				{
					Elite->ApplyHit(0, 1000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
					if (!Elite->IsStateDead())
					{
						for (int32 w = 0; w < 16; ++w)
						{
							H.WorldWrapper.TickTestWorld(0.05f);
						}
					}
				}
			}
		}
		TestTrue(TEXT("Turn in N39 at Notice Board"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), NAME_None));
		TestTrue(TEXT("N39 completed once"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, N39Id));

		// Move directly to Old Tin's spot and tick past 2 Hz throttle -> MUST NOT auto-start N39!
		H.Char->SetActorLocation(FVector(-3800.f, -10100.f, 160.f), false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 k = 0; k < 4; ++k)
		{
			H.QuestSys->Tick(0.25f);
		}
		TestFalse(TEXT("After first clear, N39 does NOT auto-start on sighting"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));
		// Starting at the Notice Board still works!
		TestTrue(TEXT("Notice Board restarts N39 after first clear"),
			H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), FName(TEXT("Interact.Side.N39.NoticeBoard"))));
		TestTrue(TEXT("N39 active again via Notice Board"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));
	}

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// Stand 8 Nachbesserung Punkt 2:
// Mitspieler (Remote-Client ohne lokales Authority-Questsystem) sehen [E]-Hinweise
// an Nebenquest-Angeboten und folgen derselben Vorrangfolge wie der Server:
// Hauptquest (0) > laufende Nebenquest (1) > Nebenquest-Angebot (2) > Abstand.
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestStand8P2RemoteClientOfferAndPriorityTest,
	"Outpost.SideQuest.Stand8P2_RemoteClientSeesOffersAndPriorityOrder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestStand8P2RemoteClientOfferAndPriorityTest::RunTest(const FString&)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for Stand8 P2"), H.Init(TEXT("Stand8P2RemoteClient"), FVector(4200.f, 2000.f, 0.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const UOutpostQuestData* QuestData = UOutpostQuestData::Find(H.World);
	if (!TestNotNull(TEXT("QuestData loaded"), QuestData))
	{
		H.Cleanup(this);
		return false;
	}

	// Build authoritative replicated summary and strip PlayerKey (exact remote-client wire payload).
	FOutpostReplicatedQuestSummary RemoteSum;
	TestTrue(TEXT("GetPlayerSummary succeeds"), H.QuestSys->GetPlayerSummary(H.PlayerKey, RemoteSum));
	RemoteSum.PlayerKey.Empty();

	FString Prompt;
	TestTrue(TEXT("Remote client sees [E] offer prompt at Dunmore (N17)"),
		OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(4200.f, 2000.f, 0.f), nullptr, &RemoteSum, false, Prompt));
	TestTrue(TEXT("Dunmore offer prompt mentions Dunmore"), Prompt.Contains(TEXT("Dunmore")));

	Prompt.Empty();
	TestTrue(TEXT("Remote client sees [E] offer prompt at Ovid (N4)"),
		OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(2150.f, 950.f, 200.f), nullptr, &RemoteSum, false, Prompt));
	TestFalse(TEXT("Ovid offer prompt non-empty"), Prompt.IsEmpty());

	// Shipping with missing assets MUST omit blocked side-quest offers from replicated ActionableInteractTargets.
	H.QuestSys->SetShippingAssetGateOverrideForTests(true);
	H.QuestSys->SetAssetExistsOverrideForTests([](const FString& P) { return !P.Contains(TEXT("/SideQuests/")); });
	FOutpostReplicatedQuestSummary ShippingRemoteSum;
	TestTrue(TEXT("GetPlayerSummary in simulated Shipping"), H.QuestSys->GetPlayerSummary(H.PlayerKey, ShippingRemoteSum));
	ShippingRemoteSum.PlayerKey.Empty();
	Prompt.Empty();
	TestFalse(TEXT("Shipping remote client hides blocked Dunmore offer"),
		OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(4200.f, 2000.f, 0.f), nullptr, &ShippingRemoteSum, false, Prompt));
	H.QuestSys->SetShippingAssetGateOverrideForTests(TOptional<bool>());
	H.QuestSys->SetAssetExistsOverrideForTests(TFunction<bool(const FString&)>());

	// Priority order on remote client: Main (0) > Active Side (1) > Side Offer (2), even when Offer is closer!
	FOutpostReplicatedQuestSummary PrioritySum;
	FOutpostReplicatedInteractTarget OfferTgt;
	OfferTgt.QuestId = FName(TEXT("n4_tags"));
	OfferTgt.ObjectiveId = FName(TEXT("Offer"));
	OfferTgt.PriorityTier = 2;
	OfferTgt.LocationCm = FVector(1000.f, 1000.f, 0.f);
	OfferTgt.RadiusCm = 400.f;
	OfferTgt.LabelEn = TEXT("OfferPrompt");
	OfferTgt.LabelDe = TEXT("OfferPrompt");

	FOutpostReplicatedInteractTarget SideTgt;
	SideTgt.QuestId = FName(TEXT("n2_one_short"));
	SideTgt.ObjectiveId = FName(TEXT("n2_find_ennis"));
	SideTgt.PriorityTier = 1;
	SideTgt.LocationCm = FVector(1080.f, 1000.f, 0.f); // further than Offer
	SideTgt.RadiusCm = 400.f;
	SideTgt.LabelEn = TEXT("SidePrompt");
	SideTgt.LabelDe = TEXT("SidePrompt");

	FOutpostReplicatedInteractTarget MainTgt;
	MainTgt.QuestId = FName(TEXT("h7_great_wave"));
	MainTgt.ObjectiveId = FName(TEXT("h7_take_patience"));
	MainTgt.PriorityTier = 0;
	MainTgt.LocationCm = FVector(1200.f, 1000.f, 0.f); // furthest of all three
	MainTgt.RadiusCm = 400.f;
	MainTgt.LabelEn = TEXT("MainPrompt");
	MainTgt.LabelDe = TEXT("MainPrompt");

	PrioritySum.ActionableInteractTargets = { OfferTgt, SideTgt, MainTgt };
	Prompt.Empty();
	TestTrue(TEXT("Remote client resolves overlapping targets"),
		OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(1000.f, 1000.f, 0.f), nullptr, &PrioritySum, false, Prompt));
	TestEqual(TEXT("Main quest beats closer active side quest and offer"), Prompt, FString(TEXT("MainPrompt")));

	PrioritySum.ActionableInteractTargets = { OfferTgt, SideTgt };
	Prompt.Empty();
	TestTrue(TEXT("Remote client resolves side vs offer"),
		OutpostHudLayout::FindInteractPromptInRange(H.World, QuestData, FVector(1000.f, 1000.f, 0.f), nullptr, &PrioritySum, false, Prompt));
	TestEqual(TEXT("Active side quest beats closer side-quest offer"), Prompt, FString(TEXT("SidePrompt")));

	H.Cleanup(this);
	return !HasAnyErrors();
}

// ============================================================================
// Stand 8 Nachbesserung Punkt 4:
// Nach dem ersten Abschluss von N39 startet ein Abschuss eines der vier Eliten
// die Quest NICHT von selbst neu — Wiederholungen starten nur noch am Aushang.
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSideQuestStand8P4N39NoAutoRestartOnKillTest,
	"Outpost.SideQuest.Stand8P4_N39DoesNotAutoRestartOnEliteKillAfterCompletion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSideQuestStand8P4N39NoAutoRestartOnKillTest::RunTest(const FString&)
{
	FSideQuestTestHarness H;
	if (!TestTrue(TEXT("Init harness for Stand8 P4"), H.Init(TEXT("Stand8P4N39Kill"), FVector(240.f, -320.f, 100.f))))
	{
		return false;
	}
	H.UnlockAfterH2();

	const FName N39Id(TEXT("n39_known_offenders"));
	TestTrue(TEXT("Accept N39 first time"), H.QuestSys->AcceptSideQuestForPlayer(H.PlayerKey, N39Id));

	const FVector EliteLocs[4] = {
		FVector(-3800.f, -10400.f, 120.f),
		FVector(5200.f, -2800.f, 100.f),
		FVector(-1600.f, 5200.f, 100.f),
		FVector(-1800.f, -4000.f, 100.f),
	};
	static const TCHAR* EliteTags[4] = {
		TEXT("Enemy.Side.N39.OldTin"),
		TEXT("Enemy.Side.N39.Choirboy"),
		TEXT("Enemy.Side.N39.MothersHelp"),
		TEXT("Enemy.Side.N39.NineLives"),
	};
	for (int32 i = 0; i < 4; ++i)
	{
		H.Char->SetActorLocation(EliteLocs[i], false, nullptr, ETeleportType::TeleportPhysics);
		AOutpostEnemy* Elite = nullptr;
		for (int32 t = 0; t < 8 && !Elite; ++t)
		{
			H.QuestSys->Tick(0.25f);
			for (TActorIterator<AOutpostEnemy> It(H.World); It; ++It)
			{
				if (!It->IsStateDead() && It->GetQuestEnemyTag() == FName(EliteTags[i]))
				{
					Elite = *It;
					break;
				}
			}
		}
		if (TestNotNull(FString::Printf(TEXT("N39 elite %s spawned"), EliteTags[i]), Elite))
		{
			for (int32 Hit = 0; Hit < 5 && !Elite->IsStateDead(); ++Hit)
			{
				Elite->ApplyHit(0, 1000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
				if (!Elite->IsStateDead())
				{
					for (int32 w = 0; w < 16; ++w)
					{
						H.WorldWrapper.TickTestWorld(0.05f);
					}
				}
			}
		}
	}
	TestTrue(TEXT("Turn in N39 at Notice Board"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), NAME_None));
	TestTrue(TEXT("N39 completed once"), H.QuestSys->IsQuestCompletedForPlayer(H.PlayerKey, N39Id));
	TestFalse(TEXT("N39 not active after turn-in"), H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	// Spawn a fresh Old Tin elite and kill it via real ApplyHit -> NotifyEnemyKilled MUST NOT auto-restart N39!
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* FreshOldTin = H.World->SpawnActor<AOutpostEnemy>(
		AOutpostEnemy::StaticClass(), FVector(-3800.f, -10400.f, 120.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned fresh Old Tin elite"), FreshOldTin))
	{
		FreshOldTin->Activate(0, FVector(-3800.f, -10400.f, 120.f));
		FreshOldTin->SetQuestEnemyTag(FName(TEXT("Enemy.Side.N39.OldTin")));
		FreshOldTin->ApplyHit(0, 10000.f, FVector(-1.f, 0.f, 0.f), 0.f, H.Char);
		TestTrue(TEXT("Fresh Old Tin killed"), FreshOldTin->IsStateDead());
	}
	TestFalse(TEXT("Stand8 P4: Killing an N39 elite after first completion does NOT auto-restart N39"),
		H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	// Explicit Notice Board interaction still restarts N39 cleanly.
	TestTrue(TEXT("Notice Board explicitly restarts N39"),
		H.QuestSys->NotifyPlayerInteractByKey(H.PlayerKey, FVector(240.f, -320.f, 0.f), FName(TEXT("Interact.Side.N39.NoticeBoard"))));
	TestTrue(TEXT("N39 active again after explicit Notice Board interact"),
		H.QuestSys->IsQuestActiveForPlayer(H.PlayerKey, N39Id));

	H.Cleanup(this);
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
