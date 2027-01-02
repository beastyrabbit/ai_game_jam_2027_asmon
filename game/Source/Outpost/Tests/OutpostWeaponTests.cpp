#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostInputRouter.h"
#include "OutpostInventory.h"
#include "OutpostItems.h"
#include "OutpostSettings.h"
#include "Tests/AutomationCommon.h"

namespace
{
	bool LoadWeaponAndEnemyFiles(FOutpostWeaponFile& OutWeapons, FOutpostEnemyFile& OutEnemies)
	{
		FString WeaponsText, EnemiesText;
		const FString WeaponsPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("weapons.json");
		const FString EnemiesPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("enemies.json");
		return FFileHelper::LoadFileToString(WeaponsText, *WeaponsPath)
			&& FFileHelper::LoadFileToString(EnemiesText, *EnemiesPath)
			&& FJsonObjectConverter::JsonObjectStringToUStruct(WeaponsText, &OutWeapons)
			&& FJsonObjectConverter::JsonObjectStringToUStruct(EnemiesText, &OutEnemies);
	}

	const FOutpostWeaponDef* FindWeaponById(const FOutpostWeaponFile& File, const TCHAR* Id)
	{
		return File.Weapons.FindByPredicate([Id](const FOutpostWeaponDef& Def)
		{
			return Def.Id.Equals(Id, ESearchCase::IgnoreCase);
		});
	}

	const FOutpostEnemyDef* FindEnemyById(const FOutpostEnemyFile& File, const TCHAR* Id)
	{
		return File.Enemies.FindByPredicate([Id](const FOutpostEnemyDef& Def)
		{
			return Def.Id.Equals(Id, ESearchCase::IgnoreCase);
		});
	}

	int32 SimulateAutomaticBurst(const FOutpostWeaponDef& Weapon, double DurationSeconds, const TArray<float>& FrameDurations)
	{
		double Now = 0.0;
		double NextShot = 0.0;
		double LastShot = -100.0;
		int32 TotalShots = 0;
		int32 FrameIndex = 0;
		while (Now + UE_KINDA_SMALL_NUMBER < DurationSeconds)
		{
			const float RawDt = FrameDurations[FrameIndex % FrameDurations.Num()];
			const float Dt = static_cast<float>(FMath::Min(static_cast<double>(RawDt), DurationSeconds - Now));
			Now += static_cast<double>(Dt);
			TotalShots += Weapon.ComputeDueShots(Now, Dt, NextShot, LastShot, 10000);
			FrameIndex++;
		}
		return TotalShots;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostWeaponTimeToKillTest,
	"Outpost.Weapons.TimeToKill",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostWeaponTimeToKillTest::RunTest(const FString& Parameters)
{
	FOutpostWeaponFile WeaponFile;
	FOutpostEnemyFile EnemyFile;
	if (!TestTrue(TEXT("weapons.json and enemies.json load"), LoadWeaponAndEnemyFiles(WeaponFile, EnemyFile)))
	{
		return false;
	}

	const FOutpostEnemyDef* Runner = FindEnemyById(EnemyFile, TEXT("runner"));
	if (!TestNotNull(TEXT("runner exists in enemies.json"), Runner))
	{
		return false;
	}
	TestEqual(TEXT("runner health matches waffen.md baseline (100)"), Runner->Health, 100.f, 0.01f);

	// Expected values from _bmad-output/spieldetails/waffen.md ("Startwerte", against 100 HP runner, no weakspot, no reload):
	// Sturmgewehr: 25 dmg, 600 rpm -> 4 shots, 0.3 s TTK, 250 DPS
	// Dienstpistole: 30 dmg, 300 rpm -> 4 shots, 0.6 s TTK, 150 DPS
	struct FExpectedTtk
	{
		const TCHAR* WeaponId;
		int32 ShotsToKill;
		float TimeToKillSeconds;
		float Dps;
	};
	static const FExpectedTtk Expected[] = {
		{ TEXT("assault_rifle"), 4, 0.3f, 250.f },
		{ TEXT("service_pistol"), 4, 0.6f, 150.f },
	};

	for (const FExpectedTtk& Spec : Expected)
	{
		const FOutpostWeaponDef* Weapon = FindWeaponById(WeaponFile, Spec.WeaponId);
		if (!TestNotNull(FString::Printf(TEXT("Weapon '%s' exists"), Spec.WeaponId), Weapon))
		{
			continue;
		}
		const int32 Shots = FMath::CeilToInt(Runner->Health / Weapon->Damage);
		const float Ttk = static_cast<float>(FMath::Max(0, Shots - 1)) * Weapon->ShotInterval();
		const float Dps = Weapon->Damage / Weapon->ShotInterval();

		TestEqual(FString::Printf(TEXT("%s: shots to kill runner"), Spec.WeaponId), Shots, Spec.ShotsToKill);
		TestEqual(FString::Printf(TEXT("%s: time to kill runner matches waffen.md"), Spec.WeaponId), Ttk, Spec.TimeToKillSeconds, 0.001f);
		TestEqual(FString::Printf(TEXT("%s: DPS matches waffen.md"), Spec.WeaponId), Dps, Spec.Dps, 0.1f);

		const int32 WeakShots = FMath::CeilToInt(Runner->Health / (Weapon->Damage * Weapon->WeakspotMultiplier));
		TestTrue(FString::Printf(TEXT("%s: weakspot reduces shots to kill"), Spec.WeaponId), WeakShots < Shots);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostWeaponFireRateIndependenceTest,
	"Outpost.Weapons.FireRateFrameRateIndependent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostWeaponFireRateIndependenceTest::RunTest(const FString& Parameters)
{
	FOutpostWeaponFile WeaponFile;
	FOutpostEnemyFile EnemyFile;
	if (!TestTrue(TEXT("weapons.json and enemies.json load"), LoadWeaponAndEnemyFiles(WeaponFile, EnemyFile)))
	{
		return false;
	}

	const FOutpostWeaponDef* Rifle = FindWeaponById(WeaponFile, TEXT("assault_rifle"));
	if (!TestNotNull(TEXT("assault_rifle exists"), Rifle))
	{
		return false;
	}
	TestTrue(TEXT("assault_rifle is automatic"), Rifle->Automatic);

	constexpr double BurstDuration = 2.0;
	const int32 ExpectedShots = FMath::FloorToInt(BurstDuration / static_cast<double>(Rifle->ShotInterval())) + 1;

	struct FFrameRateProfile
	{
		const TCHAR* Label;
		TArray<float> FrameDurations;
	};
	const TArray<FFrameRateProfile> Profiles = {
		{ TEXT("15 FPS"), { 1.f / 15.f } },
		{ TEXT("30 FPS"), { 1.f / 30.f } },
		{ TEXT("60 FPS"), { 1.f / 60.f } },
		{ TEXT("144 FPS"), { 1.f / 144.f } },
		{ TEXT("240 FPS"), { 1.f / 240.f } },
		{ TEXT("Variable with 180 ms hitches"), { 1.f / 120.f, 1.f / 120.f, 0.18f, 1.f / 60.f } },
	};

	int32 MinShots = TNumericLimits<int32>::Max();
	int32 MaxShots = 0;
	for (const FFrameRateProfile& Profile : Profiles)
	{
		const int32 Shots = SimulateAutomaticBurst(*Rifle, BurstDuration, Profile.FrameDurations);
		MinShots = FMath::Min(MinShots, Shots);
		MaxShots = FMath::Max(MaxShots, Shots);
		TestTrue(
			FString::Printf(TEXT("assault_rifle at %s fired %d shots in %.1fs (expected %d +- 1)"),
				Profile.Label, Shots, BurstDuration, ExpectedShots),
			FMath::Abs(Shots - ExpectedShots) <= 1);
	}
	TestTrue(FString::Printf(TEXT("Shot spread across all frame rates is <= 1 (min=%d, max=%d)"), MinShots, MaxShots),
		MaxShots - MinShots <= 1);

	// Semi-automatic weapons must fire at most once per trigger frame, even during a long frame hitch.
	const FOutpostWeaponDef* Pistol = FindWeaponById(WeaponFile, TEXT("service_pistol"));
	if (TestNotNull(TEXT("service_pistol exists"), Pistol))
	{
		TestFalse(TEXT("service_pistol is semi-automatic"), Pistol->Automatic);
		double NextShot = 0.0;
		double LastShot = -100.0;
		const int32 SemiShots = Pistol->ComputeDueShots(0.5, 0.5f, NextShot, LastShot, Pistol->Magazine);
		TestEqual(TEXT("service_pistol fires exactly 1 shot on a 0.5s frame"), SemiShots, 1);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterReloadAmmoSensitivityAndMeleeRulesTest,
	"Outpost.Weapons.ReloadValidationPistolMagAimSensAndMeleeBite",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterReloadAmmoSensitivityAndMeleeRulesTest::RunTest(const FString&)
{
	// 1. Server reload validation: rejects dead, unstarted, wrong weapon, or too-early insert; accepts after reload window with 250 ms lag grace.
	TestFalse(TEXT("Reject reload insert when dead"),
		AOutpostCharacter::IsServerReloadInsertAllowed(false, true, 0, 0, 0, 12.0, 10.0, 2.0f, 0.65f));
	TestFalse(TEXT("Reject reload insert when no reload pending"),
		AOutpostCharacter::IsServerReloadInsertAllowed(true, false, 0, 0, 0, 12.0, 10.0, 2.0f, 0.65f));
	TestFalse(TEXT("Reject reload insert for wrong weapon index"),
		AOutpostCharacter::IsServerReloadInsertAllowed(true, true, 0, 1, 0, 12.0, 10.0, 2.0f, 0.65f));
	TestFalse(TEXT("Reject too-early reload insert (0.4 s vs 1.3 s required - 0.25 s grace)"),
		AOutpostCharacter::IsServerReloadInsertAllowed(true, true, 0, 0, 0, 10.4, 10.0, 2.0f, 0.65f));
	TestTrue(TEXT("Accept reload insert within 250 ms lag grace (1.10 s >= 1.05 s)"),
		AOutpostCharacter::IsServerReloadInsertAllowed(true, true, 0, 0, 0, 11.10, 10.0, 2.0f, 0.65f));

	// 2. Pistol magazine consistency: items.json pistole MUST have 12 rounds (matching weapons.json service_pistol).
	UGameInstance* TestGI = NewObject<UGameInstance>();
	UOutpostItemDatabase* ItemDb = TestGI ? NewObject<UOutpostItemDatabase>(TestGI) : nullptr;
	FString DbErr;
	const FString ItemsPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("items.json");
	if (TestTrue(TEXT("items.json loads cleanly"), ItemDb && ItemDb->LoadFromFile(ItemsPath, &DbErr)))
	{
		const FOutpostItemDef* PistolDef = ItemDb->FindItem(FName(TEXT("pistole")));
		if (TestNotNull(TEXT("pistole exists in items.json"), PistolDef))
		{
			const float* MagPtr = PistolDef->BaseStats.Find(FName(TEXT("mag")));
			TestTrue(TEXT("items.json pistole mag == 12"), MagPtr && FMath::RoundToInt(*MagPtr) == 12);
		}
	}

	// 3. Aim sensitivity default matches accepted shooting feel (scale == 1.0 at default slider 45).
	const FOutpostSettingsData DefaultSettings;
	TestEqual(TEXT("Default MouseSensitivity slider is 45"), DefaultSettings.MouseSensitivity, 45);
	TestEqual(TEXT("Default MouseAimSensitivity slider is 45 (scale 1.0, not 0.795)"), DefaultSettings.MouseAimSensitivity, 45);
	TestTrue(TEXT("Default aim mouse scale equals 1.0"),
		FMath::IsNearlyEqual(OutpostSettingsRules::MouseSliderToScale(DefaultSettings.MouseAimSensitivity), 1.0f, 0.005f));

	// 4. Unified OutpostAttack melee bite timing: 0.45 s runner bite with 150 ms lag (0.30 s visible) is accepted on client,
	// while ground telegraphs still enforce >= 0.60 s visible warning!
	TestTrue(TEXT("Melee bite (non-ground) accepts 0.30 s visible warning under 150 ms lag"),
		OutpostAttackRules::HasSufficientVisibleWarning(10.15, 10.45, false));
	TestFalse(TEXT("Melee bite rejects late packet with < 0.25 s visible warning"),
		OutpostAttackRules::HasSufficientVisibleWarning(10.30, 10.45, false));
	TestFalse(TEXT("Ground telegraph still rejects < 0.60 s visible warning"),
		OutpostAttackRules::HasSufficientVisibleWarning(10.50, 11.00, true));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostInventoryEquippedWeaponResolutionTest,
	"Outpost.Weapons.InventoryEquippedWeaponResolution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostInventoryEquippedWeaponResolutionTest::RunTest(const FString&)
{
	FOutpostWeaponFile WeaponFile;
	FOutpostEnemyFile EnemyFile;
	if (!TestTrue(TEXT("weapons.json loads with extended weapon entries"), LoadWeaponAndEnemyFiles(WeaponFile, EnemyFile)))
	{
		return false;
	}

	// Accepted Karabiner (assault_rifle) values must remain exact.
	const FOutpostWeaponDef* Rifle = FindWeaponById(WeaponFile, TEXT("assault_rifle"));
	if (TestNotNull(TEXT("assault_rifle present"), Rifle))
	{
		TestEqual(TEXT("assault_rifle damage unchanged (25)"), Rifle->Damage, 25.f, 0.001f);
		TestEqual(TEXT("assault_rifle rpm unchanged (600)"), Rifle->RoundsPerMinute, 600.f, 0.001f);
		TestEqual(TEXT("assault_rifle magazine unchanged (30)"), Rifle->Magazine, 30);
	}

	// Patience proposal + other inventory weapon classes must exist in weapons.json.
	const FOutpostWeaponDef* Patience = FindWeaponById(WeaponFile, TEXT("patience"));
	if (TestNotNull(TEXT("patience defined in weapons.json"), Patience))
	{
		TestTrue(TEXT("patience is automatic heavy MG"), Patience->Automatic);
		TestTrue(TEXT("patience has larger magazine than karabiner"), Patience->Magazine > 30);
		TestTrue(TEXT("patience deals higher per-shot damage than karabiner"), Patience->Damage > 25.f);
	}
	TestNotNull(TEXT("maschinenpistole defined"), FindWeaponById(WeaponFile, TEXT("maschinenpistole")));
	TestNotNull(TEXT("scharfschuetze defined"), FindWeaponById(WeaponFile, TEXT("scharfschuetze")));
	TestNotNull(TEXT("schrotflinte defined"), FindWeaponById(WeaponFile, TEXT("schrotflinte")));

	// Inventory -> weapon mapping rules.
	TestEqual(TEXT("karabiner maps to accepted assault_rifle"),
		AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName(TEXT("karabiner")), false, false),
		FName(TEXT("assault_rifle")));
	TestEqual(TEXT("patience stays assault_rifle while locked"),
		AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName(TEXT("patience")), false, false),
		FName(TEXT("assault_rifle")));
	TestEqual(TEXT("patience resolves to patience once unlocked"),
		AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName(TEXT("patience")), false, true),
		FName(TEXT("patience")));
	TestEqual(TEXT("maschinenpistole resolves to maschinenpistole"),
		AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName(TEXT("maschinenpistole")), false, false),
		FName(TEXT("maschinenpistole")));
	TestEqual(TEXT("sidearm always resolves to service_pistol"),
		AOutpostCharacter::ResolveWeaponDefIdForInventoryItem(FName(TEXT("pistole")), true, true),
		FName(TEXT("service_pistol")));

	// 1. Slow weapons (sniper 1.20 s, shotgun 0.632 s) must NEVER starve on the old 0.5 s server credit cap.
	const FOutpostWeaponDef* Sniper = FindWeaponById(WeaponFile, TEXT("scharfschuetze"));
	const FOutpostWeaponDef* Shotgun = FindWeaponById(WeaponFile, TEXT("schrotflinte"));
	if (TestNotNull(TEXT("scharfschuetze loaded"), Sniper) && TestNotNull(TEXT("schrotflinte loaded"), Shotgun))
	{
		for (const FOutpostWeaponDef* SlowWeapon : { Sniper, Shotgun })
		{
			double Credit = 0.0, CreditTime = 0.0, LastShot = -100.0, LastInterval = 0.0;
			int32 Burst = 0;
			bool bInit = false;
			int32 Accepted = 0;
			const double Step = static_cast<double>(SlowWeapon->ShotInterval());
			for (int32 i = 0; i < 6; ++i)
			{
				if (AOutpostCharacter::ConsumeServerShotCredit(*SlowWeapon, 10.0 + i * Step, Credit, CreditTime, LastShot, Burst, LastInterval, bInit))
				{
					Accepted++;
				}
			}
			TestEqual(FString::Printf(TEXT("%s fires all 6 honest shots without 0.5s cap starvation"), *SlowWeapon->Id), Accepted, 6);
		}
	}

	// 2. Patience spin-up + 150 ms lag / 2% packet loss simulation:
	//    0 honest shots lost for rifle, patience, sniper, shotgun; 10% speed-hack rejected!
	if (TestNotNull(TEXT("patience loaded"), Patience) && TestNotNull(TEXT("rifle loaded"), Rifle))
	{
		TestTrue(TEXT("Patience shot 0 interval > base (spin-up)"),
			AOutpostCharacter::ComputeEffectiveShotInterval(*Patience, 0) > Patience->ShotInterval() * 1.4f);
		TestTrue(TEXT("Patience shot 3 interval == base (sustained)"),
			FMath::IsNearlyEqual(AOutpostCharacter::ComputeEffectiveShotInterval(*Patience, 3), Patience->ShotInterval(), 0.0001f));
		TestTrue(TEXT("Karabiner shot 0 interval == exact base (unchanged)"),
			FMath::IsNearlyEqual(AOutpostCharacter::ComputeEffectiveShotInterval(*Rifle, 0), Rifle->ShotInterval(), 0.0001f));

		for (const FOutpostWeaponDef* TestDef : { Rifle, Patience, Sniper, Shotgun })
		{
			if (!TestDef) { continue; }
			// Honest client burst under 150 ms one-way lag + deterministic +/- 45 ms jitter + 2% retransmit delay (+150 ms every 50th packet).
			double Credit = 0.0, CreditTime = 0.0, LastShot = -100.0, LastInterval = 0.0;
			int32 Burst = 0;
			bool bInit = false;
			double ClientTime = 5.0;
			double PrevArrival = 0.0;
			int32 Accepted = 0;
			constexpr int32 TotalHonestShots = 25;
			for (int32 i = 0; i < TotalHonestShots; ++i)
			{
				const double Jitter = ((i % 5) - 2) * 0.022; // -44 ms .. +44 ms
				const double Retransmit = (i % 50 == 17) ? 0.15 : 0.0; // 2% packet loss retransmit
				const double Arrival = FMath::Max(PrevArrival, ClientTime + 0.15 + Jitter + Retransmit);
				PrevArrival = Arrival;
				if (AOutpostCharacter::ConsumeServerShotCredit(*TestDef, Arrival, Credit, CreditTime, LastShot, Burst, LastInterval, bInit))
				{
					Accepted++;
				}
				ClientTime += static_cast<double>(AOutpostCharacter::ComputeEffectiveShotInterval(*TestDef, i));
			}
			TestEqual(FString::Printf(TEXT("%s: 0 honest shots lost under 150ms lag + 2%% loss"), *TestDef->Id), Accepted, TotalHonestShots);

			// Instant burst exploit at t=5.0: NEVER allow 2+ shots in one tick!
			double BurstCredit = 0.0, BurstCreditTime = 0.0, BurstLastShot = -100.0, BurstLastInterval = 0.0;
			int32 BurstCount = 0;
			bool bBurstInit = false;
			int32 InstantAccepted = 0;
			for (int32 i = 0; i < 4; ++i)
			{
				if (AOutpostCharacter::ConsumeServerShotCredit(*TestDef, 5.0, BurstCredit, BurstCreditTime, BurstLastShot, BurstCount, BurstLastInterval, bBurstInit))
				{
					InstantAccepted++;
				}
			}
			TestEqual(FString::Printf(TEXT("%s: instant t=0 burst allows strictly 1 shot (never 4)"), *TestDef->Id), InstantAccepted, 1);

			// Patience spin-up skip attempt (firing first 4 shots at sustained base interval): MUST reject!
			if (TestDef->Id.Equals(TEXT("patience"), ESearchCase::IgnoreCase))
			{
				double SpinCredit = 0.0, SpinCreditTime = 0.0, SpinLastShot = -100.0, SpinLastInterval = 0.0;
				int32 SpinBurst = 0;
				bool bSpinInit = false;
				int32 SpinSkippedAccepted = 0;
				for (int32 i = 0; i < 4; ++i)
				{
					if (AOutpostCharacter::ConsumeServerShotCredit(*TestDef, 5.0 + i * static_cast<double>(TestDef->ShotInterval()), SpinCredit, SpinCreditTime, SpinLastShot, SpinBurst, SpinLastInterval, bSpinInit))
					{
						SpinSkippedAccepted++;
					}
				}
				TestTrue(FString::Printf(TEXT("Patience spin-up skip rejected (%d < 4)"), SpinSkippedAccepted), SpinSkippedAccepted < 4);
			}

			// 10% speed-hack attempt (firing at 0.90x interval over 30 shots) MUST lose cheated shots on server!
			double HackCredit = 0.0, HackCreditTime = 0.0, HackLastShot = -100.0, HackLastInterval = 0.0;
			int32 HackBurst = 0;
			bool bHackInit = false;
			double HackTime = 5.0;
			int32 HackAccepted = 0;
			constexpr int32 TotalHackShots = 30;
			for (int32 i = 0; i < TotalHackShots; ++i)
			{
				if (AOutpostCharacter::ConsumeServerShotCredit(*TestDef, HackTime, HackCredit, HackCreditTime, HackLastShot, HackBurst, HackLastInterval, bHackInit))
				{
					HackAccepted++;
				}
				HackTime += static_cast<double>(TestDef->ShotInterval()) * 0.90;
			}
			TestTrue(
				FString::Printf(TEXT("%s: 10%% speed-hack rejected (accepted %d < %d)"), *TestDef->Id, HackAccepted, TotalHackShots),
				HackAccepted < TotalHackShots);
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostRealInventoryWeaponsSwapEmptyAndReloadTest,
	"Outpost.Weapons.RealInventoryShotsSwapEmptySlotAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostRealInventoryWeaponsSwapEmptyAndReloadTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create real game world for weapon/inventory test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in weapon/inventory test world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 200.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("PS spawned"), PS) || !TestNotNull(TEXT("Char spawned"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	PC->PlayerState = PS;
	PC->Possess(Char);
	UOutpostInventoryComponent* Inv = PS->GetInventory();
	if (!TestNotNull(TEXT("Inventory component attached to PlayerState"), Inv))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Inv->InitializeLoadout(TEXT("weapon_test_player"), false);
	Char->SyncAmmoWithInventory();

	// 1. Fresh starter loadout has EMPTY main slot -> active weapon MUST be sidearm pistol (slot 1), slot 0 blocked!
	TestFalse(TEXT("Fresh start has no main weapon equipped"), Char->HasEquippedMainWeapon());
	TestEqual(TEXT("Empty main slot forces WeaponIndex == 1 (sidearm)"), Char->GetWeaponIndex(), 1);
	TestEqual(TEXT("Active weapon on empty main slot is service_pistol"), Char->Weapon().Id, FString(TEXT("service_pistol")));
	TestEqual(TEXT("Pistol magazine starts at 12"), Char->GetMagazine(), 12);
	TestEqual(TEXT("Pistol reserve stays unlimited (-1)"), Char->GetReserve(), -1);
	Char->SelectWeaponForTest(0);
	TestEqual(TEXT("Selecting empty slot 0 is rejected"), Char->GetWeaponIndex(), 1);
	Char->FireOnceForTest();
	TestEqual(TEXT("Firing pistol reduces pistol magazine to 11"), Char->GetMagazine(), 11);

	// 2. Equip maschinenpistole on slot 0 -> MUST NOT be mistaken for a pistol despite "pistol" substring!
	const int64 MpId = Inv->ServerGrantQuestItem(FName(TEXT("maschinenpistole")), 3, 0, true);
	TestTrue(TEXT("maschinenpistole granted and equipped"), MpId > 0);
	Char->SyncAmmoWithInventory();
	TestTrue(TEXT("Main weapon now equipped"), Char->HasEquippedMainWeapon());
	TestEqual(TEXT("Auto-selected slot 0 when first main weapon granted"), Char->GetWeaponIndex(), 0);
	TestEqual(TEXT("Active weapon resolves to maschinenpistole"), Char->Weapon().Id, FString(TEXT("maschinenpistole")));
	TestEqual(TEXT("maschinenpistole magazine is 40"), Char->GetMagazine(), 40);
	TestTrue(TEXT("maschinenpistole has FINITE reserve in graybox (not -1 pistol reserve)"), Char->GetReserve() > 0);

	// 3. Two identical karabiner instances: independent per-InstanceId ammo, swapping never refills and cancels active reload!
	const int64 RifleAId = Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 3, 0, true);
	const int64 RifleBId = Inv->ServerGrantItem(FName(TEXT("karabiner")), 3, 0, 1, false);
	TestTrue(TEXT("Two distinct karabiner instances created"), RifleAId > 0 && RifleBId > 0 && RifleAId != RifleBId);
	Char->SyncAmmoWithInventory();
	TestEqual(TEXT("Karabiner A active"), Char->GetActiveWeaponInstanceId(0), RifleAId);
	const int32 StartMagA = Char->GetMagazine();
	Char->FireOnceForTest();
	Char->FireOnceForTest();
	TestEqual(TEXT("Karabiner A spent 2 rounds"), Char->GetMagazine(), StartMagA - 2);
	Char->StartReloadForTest();
	TestTrue(TEXT("Reload started on Karabiner A"), Char->IsReloading());

	// Swap to Karabiner B -> cancels reload on A, B has full magazine!
	TestEqual(TEXT("Equip Karabiner B into WeaponSet1Main"),
		static_cast<uint8>(Inv->RequestEquipItem(RifleBId, EOutpostEquipSlot::WeaponSet1Main, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Char->SyncAmmoWithInventory();
	TestEqual(TEXT("Karabiner B active"), Char->GetActiveWeaponInstanceId(0), RifleBId);
	TestFalse(TEXT("Swapping main weapon cancels active reload"), Char->IsReloading());
	TestEqual(TEXT("Identical Karabiner B keeps its own full magazine"), Char->GetMagazine(), StartMagA);

	// Swap back to Karabiner A -> retains exact spent magazine (no free refill on swap)!
	TestEqual(TEXT("Re-equip Karabiner A into WeaponSet1Main"),
		static_cast<uint8>(Inv->RequestEquipItem(RifleAId, EOutpostEquipSlot::WeaponSet1Main, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Char->SyncAmmoWithInventory();
	TestEqual(TEXT("Karabiner A active again"), Char->GetActiveWeaponInstanceId(0), RifleAId);
	TestEqual(TEXT("Swapping back to Karabiner A does NOT refill magazine"), Char->GetMagazine(), StartMagA - 2);

	// 4. SetPatienceUnlocked(true) must NOT grant a duplicate Patience into inventory (quest H7 owns granting).
	int32 PatienceCountBefore = 0;
	for (const FOutpostItemInstance& It : Inv->GetBagItems()) { if (It.DefId == FName(TEXT("patience"))) { PatienceCountBefore++; } }
	for (const FOutpostEquippedSlotEntry& Eq : Inv->GetEquippedItems()) { if (Eq.Item.DefId == FName(TEXT("patience"))) { PatienceCountBefore++; } }
	Char->SetPatienceUnlocked(true);
	int32 PatienceCountAfter = 0;
	for (const FOutpostItemInstance& It : Inv->GetBagItems()) { if (It.DefId == FName(TEXT("patience"))) { PatienceCountAfter++; } }
	for (const FOutpostEquippedSlotEntry& Eq : Inv->GetEquippedItems()) { if (Eq.Item.DefId == FName(TEXT("patience"))) { PatienceCountAfter++; } }
	TestEqual(TEXT("SetPatienceUnlocked does not duplicate Patience in inventory"), PatienceCountAfter, PatienceCountBefore);

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSightViewAndAllTwelveSightsTest,
	"Outpost.Weapons.SightViewAndAllTwelveSights",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSightViewAndAllTwelveSightsTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable ViewCVar(TEXT("outpost.View"));
	ViewCVar.Set(TEXT("1"));
	FTestConsoleVariable SightCVar(TEXT("outpost.Sight"));
	SightCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create world for Z2 sight-view test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in Z2 sight-view world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	const UOutpostItemDatabase* Db = UOutpostItemDatabase::Find(World);
	if (!TestNotNull(TEXT("ItemDatabase loaded"), Db))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	const TArray<FOutpostSightDef>& BaseSights = UOutpostData::Get(World).Sights();

	// 1. Verify ALL 12 sights in items.json + no sight + missing-field fallback against Z2 decision table.
	struct FSightExpectation
	{
		const TCHAR* Id;
		bool bLookThrough;
		float ExpectedZoom;
		const TCHAR* ExpectedPicture;
	};
	static const FSightExpectation ExpectedSights[] = {
		{ TEXT("visier-eisen"),   false,  1.0f, TEXT("none")  },
		{ TEXT("visier-ring"),    false,  1.0f, TEXT("none")  },
		{ TEXT("visier-punkt"),   true,   1.0f, TEXT("dot")   },
		{ TEXT("visier-rohr"),    true,   1.0f, TEXT("dot")   },
		{ TEXT("visier-fenster"), true,   1.0f, TEXT("dot")   },
		{ TEXT("visier-prisma"),  true,   2.0f, TEXT("scope") },
		{ TEXT("visier-vier"),    true,   4.0f, TEXT("scope") },
		{ TEXT("visier-nacht"),   true,   3.0f, TEXT("scope") },
		{ TEXT("visier-alt"),     true,   5.0f, TEXT("scope") },
		{ TEXT("visier-sechs"),   true,   6.0f, TEXT("scope") },
		{ TEXT("visier-lang"),    true,   8.0f, TEXT("scope") },
		{ TEXT("visier-mond"),    true,  12.0f, TEXT("scope") },
	};

	// No sight mounted -> shoulder view
	{
		bool bLook = true;
		const FOutpostSightDef NoneResolved = AOutpostCharacter::ResolveSightForItemDef(nullptr, BaseSights, bLook);
		TestFalse(TEXT("No sight: shoulder view (bLookThrough == false)"), bLook);
		TestEqual(TEXT("No sight: picture == none"), NoneResolved.Picture, FString(TEXT("none")));
		TestEqual(TEXT("No sight: magnification == 1.0"), NoneResolved.Magnification, 1.f, 0.001f);
	}
	// Missing lookThrough field defaults to shoulder view
	{
		FOutpostItemDef MissingFieldDef;
		MissingFieldDef.Id = FName(TEXT("visier-unbekannt"));
		MissingFieldDef.Zoom = 6.f;
		MissingFieldDef.bLookThrough = false;
		MissingFieldDef.bHasLookThroughField = false;
		bool bLook = true;
		AOutpostCharacter::ResolveSightForItemDef(&MissingFieldDef, BaseSights, bLook);
		TestFalse(TEXT("Missing lookThrough field defaults to shoulder view"), bLook);
	}

	for (const FSightExpectation& Spec : ExpectedSights)
	{
		const FOutpostItemDef* Def = Db->FindItem(FName(Spec.Id));
		if (!TestNotNull(FString::Printf(TEXT("Sight '%s' exists in items.json"), Spec.Id), Def))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("Sight '%s' explicitly defines lookThrough in items.json"), Spec.Id), Def->bHasLookThroughField);
		bool bLook = !Spec.bLookThrough;
		const FOutpostSightDef Resolved = AOutpostCharacter::ResolveSightForItemDef(Def, BaseSights, bLook);
		TestEqual(FString::Printf(TEXT("Sight '%s' lookThrough matches Z2 rule"), Spec.Id), bLook, Spec.bLookThrough);
		TestEqual(FString::Printf(TEXT("Sight '%s' exact magnification matches items.json"), Spec.Id), Resolved.Magnification, Spec.ExpectedZoom, 0.001f);
		TestEqual(FString::Printf(TEXT("Sight '%s' picture matches type"), Spec.Id), Resolved.Picture, FString(Spec.ExpectedPicture));
	}

	// 2. Live switching while aiming: swapping sights and weapons updates camera view & FOV immediately!
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 200.f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("PC spawned"), PC) && TestNotNull(TEXT("PS spawned"), PS) && TestNotNull(TEXT("Char spawned"), Char))
	{
		PC->PlayerState = PS;
		PC->Possess(Char);
		UOutpostInventoryComponent* Inv = PS->GetInventory();
		Inv->InitializeLoadout(TEXT("z2_sight_tester"), false);
		const int64 SniperId = Inv->ServerGrantQuestItem(FName(TEXT("scharfschuetze")), 8, 0, true, FName(TEXT("visier-eisen")));
		TestTrue(TEXT("Sniper equipped with visier-eisen"), SniperId > 0);
		Char->SyncAmmoWithInventory();

		// Aiming with visier-eisen -> stays shoulder view!
		Char->SetAimForTest(true);
		for (int32 i = 0; i < 12; ++i) { Char->UpdateSightAndCameraForTest(0.05f); }
		TestFalse(TEXT("Aiming with visier-eisen stays in shoulder view"), Char->IsSightUpForTest());
		TestTrue(TEXT("EyeBlend stays 0 on shoulder view"), Char->GetEyeBlendForTest() < 0.05f);

		// Detach visier-eisen and mount visier-mond (12x) while STILL aiming -> switches immediately to sight view with 12x magnification & narrow FOV!
		TestEqual(TEXT("Detach visier-eisen from Sniper"),
			static_cast<uint8>(Inv->RequestDetachWeaponPart(SniperId, EOutpostWeaponAttachSlot::Sight, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		const int64 MoonId = Inv->ServerGrantItem(FName(TEXT("visier-mond")), 8, 0, 1, false);
		TestEqual(TEXT("Attach visier-mond onto Sniper"),
			static_cast<uint8>(Inv->RequestAttachWeaponPart(SniperId, MoonId, Inv->GetTransactionSeq())),
			static_cast<uint8>(EOutpostInventoryOpResult::Success));
		for (int32 i = 0; i < 15; ++i) { Char->UpdateSightAndCameraForTest(0.05f); }
		TestTrue(TEXT("Aiming with visier-mond switches immediately to sight view"), Char->IsSightUpForTest());
		TestTrue(TEXT("IsLookingThroughSight true after blend"), Char->IsLookingThroughSight());
		TestEqual(TEXT("Active sight magnification is exact 12x"), Char->Sight().Magnification, 12.f, 0.01f);
		const float Expected12xFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(45.f)) / 12.f));
		TestTrue(FString::Printf(TEXT("Camera FOV converged near 12x FOV (%.2f vs %.2f)"), Char->GetCameraFovForTest(), Expected12xFov),
			FMath::Abs(Char->GetCameraFovForTest() - Expected12xFov) < 2.0f);

		// Switch to sidearm pistol (which has visier-eisen) while STILL aiming -> returns immediately to shoulder view!
		Char->SelectWeaponForTest(1);
		for (int32 i = 0; i < 15; ++i) { Char->UpdateSightAndCameraForTest(0.05f); }
		TestFalse(TEXT("Switching to pistol with visier-eisen returns immediately to shoulder view"), Char->IsSightUpForTest());
		TestTrue(TEXT("EyeBlend returned to 0 for shoulder view"), Char->GetEyeBlendForTest() < 0.05f);

		// First-person view (View=2) still works as selectable view: EyeBlend -> 1 even without aiming.
		Char->SetAimForTest(false);
		ViewCVar.Set(TEXT("2"));
		for (int32 i = 0; i < 15; ++i) { Char->UpdateSightAndCameraForTest(0.05f); }
		TestTrue(TEXT("First-person view keeps EyeBlend at 1.0"), Char->GetEyeBlendForTest() > 0.95f);
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSpreadMatchesAccepted7f5a804Test,
	"Outpost.Weapons.SpreadMatchesAccepted7f5a804Curve",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSpreadMatchesAccepted7f5a804Test::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));
	FTestConsoleVariable ViewCVar(TEXT("outpost.View"));
	ViewCVar.Set(TEXT("1"));
	FTestConsoleVariable SightCVar(TEXT("outpost.Sight"));
	SightCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create shooting-range world for 7f5a804 spread check"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in shooting-range world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("Char spawned"), Char))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	PC->Possess(Char);

	// Shooting range keeps unlimited rifle reserve (-1) while graybox uses 240.
	TestEqual(TEXT("Shooting range keeps unlimited rifle reserve (-1)"), Char->GetReserve(), -1);

	const FOutpostWeaponDef& Rifle = Char->Weapon();
	constexpr float HipFovRef = 90.f;
	constexpr float AimFovRef = 62.f;
	float RefFov = HipFovRef;

	auto ExpectedSpreadForFovAndSpeed = [&](float Fov, float Speed2D) -> float
	{
		// Exact accepted 7f5a804 OutpostCharacter.cpp:411-413 order: clamp Aimed ONLY in Lerp, never before Moving!
		const float Aimed = FMath::GetRangePct(HipFovRef, AimFovRef, Fov);
		const float Moving = 1.f + 0.5f * FMath::Min(1.f, Speed2D / 572.f) * (1.f - Aimed);
		return FMath::Lerp(Rifle.SpreadHipDegrees, Rifle.SpreadAimDegrees, FMath::Clamp(Aimed, 0.f, 1.f)) * Moving;
	};

	// Check multiple timestamps while aiming IN (ADS) against exact 7f5a804 FInterpTo(..., 20.f) FOV curve!
	Char->SetAimForTest(true);
	constexpr float StepDt = 0.025f;
	const TArray<int32> AimInCheckSteps = { 1, 2, 4, 6, 12 }; // 25ms, 50ms, 100ms, 150ms, 300ms
	for (int32 Step = 1; Step <= 12; ++Step)
	{
		Char->UpdateSightAndCameraForTest(StepDt);
		RefFov = FMath::FInterpTo(RefFov, AimFovRef, StepDt, 20.f);
		if (AimInCheckSteps.Contains(Step))
		{
			TestEqual(
				FString::Printf(TEXT("Aim-in spread at %.0f ms matches exact 7f5a804 FOV curve"), Step * StepDt * 1000.f),
				Char->CurrentSpread(), ExpectedSpreadForFovAndSpeed(RefFov, 0.f), 0.002f);
		}
	}

	// Check multiple timestamps while aiming OUT (un-ADS) against exact 7f5a804 FOV curve!
	Char->SetAimForTest(false);
	const TArray<int32> AimOutCheckSteps = { 1, 2, 4, 8 }; // 25ms, 50ms, 100ms, 200ms
	for (int32 Step = 1; Step <= 8; ++Step)
	{
		Char->UpdateSightAndCameraForTest(StepDt);
		RefFov = FMath::FInterpTo(RefFov, HipFovRef, StepDt, 20.f);
		if (AimOutCheckSteps.Contains(Step))
		{
			TestEqual(
				FString::Printf(TEXT("Aim-out spread at %.0f ms matches exact 7f5a804 FOV curve"), Step * StepDt * 1000.f),
				Char->CurrentSpread(), ExpectedSpreadForFovAndSpeed(RefFov, 0.f), 0.002f);
		}
	}

	// Full 3x3 matrix: Stand (0), Walk (350), Sprint (572) x Shoulder (View=1), Through-Sight (View=1, Sight=0/1), First-Person (View=2, 100 deg FOV)!
	struct FSpreadViewCase
	{
		const TCHAR* Label;
		int32 ViewMode;
		int32 SightOverride;
		bool bAiming;
	};
	static const FSpreadViewCase ViewCases[] = {
		{ TEXT("Shoulder_Hip"),       1, -1, false },
		{ TEXT("Shoulder_ADS"),       1, -1, true  },
		{ TEXT("ThroughSight_Dot"),   1,  0, true  },
		{ TEXT("ThroughSight_Scope"), 1,  1, true  },
		{ TEXT("FirstPerson_100FOV"), 2, -1, false },
	};
	static const float Speeds[] = { 0.f, 350.f, 572.f };
	for (const FSpreadViewCase& Case : ViewCases)
	{
		ViewCVar.Set(FString::FromInt(Case.ViewMode));
		SightCVar.Set(FString::FromInt(Case.SightOverride));
		Char->SetAimForTest(Case.bAiming);
		for (int32 i = 0; i < 25; ++i)
		{
			Char->UpdateSightAndCameraForTest(0.04f);
		}
		const float SettledFov = Char->GetCameraFovForTest();
		for (float Speed : Speeds)
		{
			Char->GetCharacterMovement()->Velocity = FVector(Speed, 0.f, 0.f);
			const float Actual = Char->CurrentSpread();
			const float Expected = ExpectedSpreadForFovAndSpeed(SettledFov, Speed);
			TestEqual(
				FString::Printf(TEXT("7f5a804 spread match %s @ %.0f cm/s (FOV=%.1f)"), Case.Label, Speed, SettledFov),
				Actual, Expected, 0.002f);
		}
	}
	// Explicit regression guard: First-Person 100 deg FOV at 572 cm/s gives Moving = 1.6786 (not 1.500)!
	ViewCVar.Set(TEXT("2"));
	SightCVar.Set(TEXT("-1"));
	Char->SetAimForTest(false);
	for (int32 i = 0; i < 25; ++i) { Char->UpdateSightAndCameraForTest(0.04f); }
	Char->GetCharacterMovement()->Velocity = FVector(572.f, 0.f, 0.f);
	const float Expected100Sprint = Rifle.SpreadHipDegrees * (1.f + 0.5f * (1.f - FMath::GetRangePct(90.f, 62.f, 100.f)));
	TestEqual(TEXT("First-person 100 deg FOV sprint spread == 1.6786x hip (exact 7f5a804)"),
		Char->CurrentSpread(), Expected100Sprint, 0.005f);
	Char->GetCharacterMovement()->Velocity = FVector::ZeroVector;

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostWeaponRealWorldTicksFullMagAndReloadViaInputTest,
	"Outpost.Weapons.RealWorldTicksFullMagAndReloadViaInput",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostWeaponRealWorldTicksFullMagAndReloadViaInputTest::RunTest(const FString&)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create real game world for weapon input test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in weapon input test world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APlayerController* PC = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 200.f), FRotator::ZeroRotator, Params);
	UOutpostInputRouter* Router = UOutpostInputRouter::Get(World);
	if (!TestNotNull(TEXT("PC spawned"), PC)
		|| !TestNotNull(TEXT("PS spawned"), PS)
		|| !TestNotNull(TEXT("Char spawned"), Char)
		|| !TestNotNull(TEXT("InputRouter available"), Router))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(World->GetGameInstance());
	PC->PlayerState = PS;
	PC->SetPlayer(LocalPlayer);
	PC->SetControlRotation(FRotator::ZeroRotator);
	PC->ResetIgnoreInputFlags();
	PC->Possess(Char);
	TestTrue(TEXT("Possessed weapon character is locally controlled"), Char->IsLocallyControlled());

	UOutpostInventoryComponent* Inv = PS->GetInventory();
	if (!TestNotNull(TEXT("Inventory attached to PlayerState"), Inv))
	{
		LocalPlayer->PlayerController = nullptr;
		PC->Player = nullptr;
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	Inv->InitializeLoadout(TEXT("weapon_input_tick_tester"), false);
	const int64 RifleId = Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 3, 0, true);
	TestTrue(TEXT("Karabiner granted and equipped"), RifleId > 0);
	Char->SyncAmmoWithInventory();

	const int32 StartMag = Char->GetMagazine();
	const int32 StartReserve = Char->GetReserve();
	TestEqual(TEXT("Karabiner starts with full 30-round magazine"), StartMag, 30);
	TestEqual(TEXT("Karabiner starts with 240 reserve rounds in graybox"), StartReserve, 240);

	// 1. Hold real LeftMouseButton via OutpostInputRouter and tick real world frames until full magazine empties and auto-reload starts!
	Router->ResetAllGameplayInputs();
	FOutpostInputRouterCore& InputCore = Router->GetCore();
	InputCore.HandleKeyDown(EKeys::LeftMouseButton);

	bool bSawReloadStart = false;
	for (int32 Tick = 0; Tick < 100; ++Tick) // up to 5.0 s (> 2.9 s full 30-round mag)
	{
		WorldWrapper.TickTestWorld(0.05f);
		if (Char->IsReloading())
		{
			bSawReloadStart = true;
			break;
		}
	}
	InputCore.HandleKeyUp(EKeys::LeftMouseButton);
	TestTrue(TEXT("Holding LMB emptied full magazine and triggered reload"), bSawReloadStart);
	TestEqual(TEXT("Magazine reached 0 when reload started"), Char->GetMagazine(), 0);

	// 2. Continue real world ticks through the full reload duration -> magazine refilled & reserve reduced by exact 30!
	for (int32 Tick = 0; Tick < 80 && Char->IsReloading(); ++Tick) // up to 4.0 s (> 2.2 s reload)
	{
		WorldWrapper.TickTestWorld(0.05f);
	}
	TestFalse(TEXT("Reload completed cleanly via real world ticks"), Char->IsReloading());
	TestEqual(TEXT("Magazine refilled to 30 after reload"), Char->GetMagazine(), StartMag);
	TestEqual(TEXT("Reserve reduced by exact 30 after reload"), Char->GetReserve(), StartReserve - StartMag);

	// 3. B2 persistence check: updated ammo is persisted on the weapon InstanceId inside inventory!
	int32 PersistedMag = -999;
	int32 PersistedRes = -999;
	TestTrue(TEXT("Weapon ammo persisted by InstanceId in inventory"), Inv->GetItemAmmo(RifleId, PersistedMag, PersistedRes));
	TestEqual(TEXT("Persisted magazine == 30"), PersistedMag, StartMag);
	TestEqual(TEXT("Persisted reserve == 210"), PersistedRes, StartReserve - StartMag);

	// Verify accepted 7f5a804 First-Person Hand position (Z=-15, FOV-driven Aimed, NOT -19/-16 or separate AimBlend)
	// so ballistic Muzzle() stays bit-for-bit identical for both rifle and pistol while Z2 optical sight view remains active.
	TestTrue(TEXT("7f5a804 Hand at hip 1P FOV (100 deg) == (42, 20, -20)"),
		AOutpostCharacter::ComputeAcceptedFirstPersonHandHold(100.f).Equals(FVector(42.f, 20.f, -20.f), 0.01f));
	TestTrue(TEXT("7f5a804 Hand at mid-aim FOV (80 deg) == (41, 10, -17.5)"),
		AOutpostCharacter::ComputeAcceptedFirstPersonHandHold(80.f).Equals(FVector(41.f, 10.f, -17.5f), 0.01f));
	TestTrue(TEXT("7f5a804 Hand at full aim FOV (60 deg) == (40, 0, -15) (never -19/-16)"),
		AOutpostCharacter::ComputeAcceptedFirstPersonHandHold(60.f).Equals(FVector(40.f, 0.f, -15.f), 0.01f));

	Router->ResetAllGameplayInputs();
	PC->UnPossess();
	LocalPlayer->PlayerController = nullptr;
	PC->Player = nullptr;
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostWeaponSwapCreditResetAndBufferedOrderTest,
	"Outpost.Weapons.SwapCreditResetNoLostOrDoubleShots",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostWeaponSwapCreditResetAndBufferedOrderTest::RunTest(const FString&)
{
	FOutpostWeaponFile WeaponFile;
	FOutpostEnemyFile EnemyFile;
	if (!TestTrue(TEXT("weapons.json and enemies.json load"), LoadWeaponAndEnemyFiles(WeaponFile, EnemyFile)))
	{
		return false;
	}
	const FOutpostWeaponDef* Rifle = FindWeaponById(WeaponFile, TEXT("assault_rifle"));
	const FOutpostWeaponDef* Pistol = FindWeaponById(WeaponFile, TEXT("service_pistol"));
	const FOutpostWeaponDef* Patience = FindWeaponById(WeaponFile, TEXT("patience"));
	if (!TestNotNull(TEXT("assault_rifle exists"), Rifle)
		|| !TestNotNull(TEXT("service_pistol exists"), Pistol)
		|| !TestNotNull(TEXT("patience exists"), Patience))
	{
		return false;
	}

	// 1. Exact math example 1 (Pistol 200 ms -> Rifle 100 ms):
	//    Pistol shot at t=10.000, swap at t=10.000, honest Rifle shot at t=10.120 (+120 ms).
	//    Old bug: 50 ms + 120 ms = 170 ms credit < 200 ms old pistol interval -> honest shot dropped!
	{
		double Credit = 0.0, CreditTime = 0.0, LastShot = -100.0, LastInterval = 0.0;
		int32 Burst = 0;
		bool bInit = false;
		bool bAfterSwap = false;

		TestTrue(TEXT("Pistol initial shot at 10.000 accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.000, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestTrue(TEXT("Pistol set LastInterval == 0.200 s"), FMath::IsNearlyEqual(LastInterval, 0.200, 1e-4));

		// Real weapon swap Pistol -> Rifle
		bAfterSwap = true;
		TestTrue(TEXT("Honest Rifle shot 120 ms after Pistol->Rifle swap accepted (never dropped at 170ms < 200ms)"),
			AOutpostCharacter::ConsumeServerShotCredit(*Rifle, 10.120, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestFalse(TEXT("Swap credit reset flag consumed by first valid shot"), bAfterSwap);
		TestTrue(TEXT("LastInterval switched to Rifle 0.100 s"), FMath::IsNearlyEqual(LastInterval, 0.100, 1e-4));
		TestTrue(TEXT("CreditTime reset to 10.120"), FMath::IsNearlyEqual(CreditTime, 10.120, 1e-4));
		TestFalse(TEXT("Second Rifle shot in same tick (10.120) rejected"),
			AOutpostCharacter::ConsumeServerShotCredit(*Rifle, 10.120, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestTrue(TEXT("Honest second Rifle shot at 10.220 (+100 ms) accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Rifle, 10.220, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
	}

	// 2. Exact math example 2 (Rifle 100 ms -> Pistol 200 ms):
	//    Rifle shot at t=10.000 (45 ms slack), swap at t=10.140, Pistol shots at t=10.260 (+260 ms after Rifle).
	//    Old bug: 45 ms + 260 ms = 305 ms credit; 1st shot paid old 100 ms -> 205 ms left -> 2nd Pistol shot accepted in SAME tick!
	{
		double Credit = 0.0, CreditTime = 0.0, LastShot = -100.0, LastInterval = 0.0;
		int32 Burst = 0;
		bool bInit = false;
		bool bAfterSwap = false;

		TestTrue(TEXT("Rifle initial shot at 10.000 accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Rifle, 10.000, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestTrue(TEXT("Rifle set LastInterval == 0.100 s"), FMath::IsNearlyEqual(LastInterval, 0.100, 1e-4));

		// Real weapon swap Rifle -> Pistol at 10.140, first Pistol shot at 10.260
		bAfterSwap = true;
		TestTrue(TEXT("First valid Pistol shot at 10.260 after Rifle->Pistol swap accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.260, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestFalse(TEXT("Swap credit reset flag consumed"), bAfterSwap);
		TestTrue(TEXT("LastInterval switched to Pistol 0.200 s"), FMath::IsNearlyEqual(LastInterval, 0.200, 1e-4));
		TestTrue(TEXT("Credit capped to Pistol slack <= 0.050 s (not 205 ms)"), Credit <= 0.0501);
		TestFalse(TEXT("Second Pistol shot in SAME tick (10.260) strictly rejected (no double shot)"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.260, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestFalse(TEXT("Pistol shot at old Rifle cadence (+100 ms = 10.360) rejected"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.360, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestTrue(TEXT("Honest second Pistol shot at +200 ms (10.460) accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.460, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
	}

	// 3. Swapping to Patience enforces Patience's spin-up interval on the first shot.
	{
		double Credit = 0.0, CreditTime = 0.0, LastShot = -100.0, LastInterval = 0.0;
		int32 Burst = 0;
		bool bInit = false;
		bool bAfterSwap = false;

		TestTrue(TEXT("Pistol shot before Patience swap accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Pistol, 10.000, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		bAfterSwap = true;
		TestTrue(TEXT("First Patience shot after swap accepted"),
			AOutpostCharacter::ConsumeServerShotCredit(*Patience, 10.120, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
		TestTrue(TEXT("Patience spin-up interval applied after swap"),
			LastInterval > static_cast<double>(Patience->ShotInterval()) * 1.4);
		TestFalse(TEXT("Second Patience shot in same tick rejected"),
			AOutpostCharacter::ConsumeServerShotCredit(*Patience, 10.120, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap));
	}

	// 4. Real AOutpostCharacter world test: both swap directions, fake same-slot swap rejection, and buffered shot ordering.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Game world for weapon swap server credit test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Spawned AOutpostCharacter"), Char))
	{
		WorldWrapper.DestroyTestWorld(true);
		return false;
	}
	const FVector AimEnd = Char->GetActorLocation() + FVector(1500.f, 0.f, 40.f);

	// 4a. Pistol -> Rifle after exact 120 ms swap cooldown: honest Rifle shot MUST succeed (never lost).
	Char->ServerSelectWeaponForTest(1, 2);
	WorldWrapper.TickTestWorld(0.13f);
	const int32 PistolMag0 = Char->GetMagazine();
	Char->ServerShootForTest(1, AimEnd, 2);
	TestEqual(TEXT("World: Pistol shot accepted"), Char->GetMagazine(), PistolMag0 - 1);

	Char->ServerSelectWeaponForTest(0, 3);
	const int32 RifleMag0 = Char->GetMagazine();
	WorldWrapper.TickTestWorld(0.12f);
	Char->ServerShootForTest(0, AimEnd, 3);
	TestEqual(TEXT("World: Honest Rifle shot 120 ms after Pistol->Rifle swap accepted"), Char->GetMagazine(), RifleMag0 - 1);
	Char->ServerShootForTest(0, AimEnd, 3);
	TestEqual(TEXT("World: Second Rifle shot in same tick rejected"), Char->GetMagazine(), RifleMag0 - 1);

	// 4b. Rifle -> Pistol (140 ms delay before swap + 120 ms cooldown = 260 ms): strictly 1 Pistol shot in same tick!
	WorldWrapper.TickTestWorld(0.14f);
	Char->ServerSelectWeaponForTest(1, 4);
	const int32 PistolMag1 = Char->GetMagazine();
	WorldWrapper.TickTestWorld(0.12f);
	Char->ServerShootForTest(1, AimEnd, 4);
	Char->ServerShootForTest(1, AimEnd, 4);
	TestEqual(TEXT("World: Rifle->Pistol accepts strictly ONE shot in same tick (no double shot)"), Char->GetMagazine(), PistolMag1 - 1);

	// 4c. Fake same-slot ServerSelectWeapon(1, 5) while already on slot 1 MUST NOT reset credit or swap sequence!
	const uint16 SeqBeforeFake = Char->GetServerWeaponSwapSeqForTest();
	Char->ServerSelectWeaponForTest(1, 5);
	TestEqual(TEXT("World: Same-slot fake swap ignored"), Char->GetServerWeaponSwapSeqForTest(), SeqBeforeFake);
	Char->ServerShootForTest(1, AimEnd, SeqBeforeFake);
	TestEqual(TEXT("World: Fake same-slot swap grants zero extra shots"), Char->GetMagazine(), PistolMag1 - 1);

	// 4d. Buffered shot ordering: early shot during cooldown flushes FIRST when due, overlapping second shot rejected,
	//     while a genuinely spaced follow-up shot executes SECOND in order (including when RPC arrives before Actor::Tick!).
	WorldWrapper.TickTestWorld(0.30f);
	Char->ServerSelectWeaponForTest(0, 6);
	const int32 RifleMag1 = Char->GetMagazine();
	WorldWrapper.TickTestWorld(0.08f);
	Char->ServerShootForTest(0, AimEnd, 6); // Buffered (80 ms < 120 ms)
	TestTrue(TEXT("World: Early Rifle shot buffered during 120 ms swap cooldown"), Char->HasPendingSwapShotForTest());

	// Simulate RPC arriving right after ReadyTime (+130 ms) BEFORE Actor::Tick runs FlushPendingSwapShot():
	Char->SetActorTickEnabled(false);
	WorldWrapper.TickTestWorld(0.05f);
	TestTrue(TEXT("World: Buffered Shot #1 still pending before pre-Tick RPC"), Char->HasPendingSwapShotForTest());
	Char->ServerShootForTest(0, AimEnd, 6); // Must flush Shot #1 FIRST and reject overlapping Shot #2!
	Char->SetActorTickEnabled(true);
	TestFalse(TEXT("World: Pre-Tick RPC flushed due buffered Shot #1"), Char->HasPendingSwapShotForTest());
	TestEqual(TEXT("World: Strictly 1 round fired (Shot #1 flushed, overlapping Shot #2 rejected)"), Char->GetMagazine(), RifleMag1 - 1);

	// Honest spaced Shot #2 after +100 ms executes cleanly:
	WorldWrapper.TickTestWorld(0.10f);
	Char->ServerShootForTest(0, AimEnd, 6);
	TestEqual(TEXT("World: Honest spaced Shot #2 accepted in order after +100 ms"), Char->GetMagazine(), RifleMag1 - 2);

	// Second buffered-order check: early Shot #1 buffered (+80 ms), then server hitches to +220 ms (100 ms past ReadyTime)
	// before Actor::Tick runs and honest Shot #2 arrives -> Shot #1 flushes FIRST, Shot #2 executes SECOND, Shot #3 rejected!
	WorldWrapper.TickTestWorld(0.30f);
	Char->ServerSelectWeaponForTest(1, 7);
	WorldWrapper.TickTestWorld(0.13f);
	Char->ServerSelectWeaponForTest(0, 8);
	const int32 RifleMag2 = Char->GetMagazine();
	WorldWrapper.TickTestWorld(0.08f);
	Char->ServerShootForTest(0, AimEnd, 8); // Buffered Shot #1
	TestTrue(TEXT("World: Second test buffered Shot #1"), Char->HasPendingSwapShotForTest());
	Char->SetActorTickEnabled(false);
	WorldWrapper.TickTestWorld(0.14f); // Now at +220 ms (+100 ms past ReadyTime)
	Char->ServerShootForTest(0, AimEnd, 8); // Flushes Shot #1 (at ReadyTime) then accepts honest Shot #2 (at +220 ms)
	Char->ServerShootForTest(0, AimEnd, 8); // Third shot in same tick MUST be rejected
	Char->SetActorTickEnabled(true);
	TestFalse(TEXT("World: Buffered Shot #1 flushed during hitch RPC"), Char->HasPendingSwapShotForTest());
	TestEqual(TEXT("World: Exactly 2 shots fired in order (Shot #1 + spaced Shot #2, Shot #3 rejected)"), Char->GetMagazine(), RifleMag2 - 2);

	WorldWrapper.DestroyTestWorld(true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostRapidSwapSeqLagInventoryAndWrapTest,
	"Outpost.Weapons.RapidSwapSeqLagInventoryAndWrapAround",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostRapidSwapSeqLagInventoryAndWrapTest::RunTest(const FString&)
{
	// 1. Pure cyclic sequence & wrap-around rules (1..65535, wrapping 65535 -> 1)
	TestEqual(TEXT("AdvanceWeaponSwapSeq wraps 65535 -> 1"), AOutpostCharacter::AdvanceWeaponSwapSeq(65535), static_cast<uint16>(1));
	TestEqual(TEXT("AdvanceWeaponSwapSeq advances 0 -> 1"), AOutpostCharacter::AdvanceWeaponSwapSeq(0), static_cast<uint16>(1));
	TestEqual(TEXT("AdvanceWeaponSwapSeq advances 41 -> 42"), AOutpostCharacter::AdvanceWeaponSwapSeq(41), static_cast<uint16>(42));

	TestTrue(TEXT("1 is strictly newer than 65535 across wrap"), AOutpostCharacter::IsWeaponSwapSeqNewer(1, 65535));
	TestFalse(TEXT("65535 is NOT newer than 1 across wrap"), AOutpostCharacter::IsWeaponSwapSeqNewer(65535, 1));
	TestTrue(TEXT("2 is strictly newer than 65534 across wrap"), AOutpostCharacter::IsWeaponSwapSeqNewer(2, 65534));
	TestFalse(TEXT("65534 is NOT newer than 2 across wrap"), AOutpostCharacter::IsWeaponSwapSeqNewer(65534, 2));
	TestFalse(TEXT("Equal sequence is not strictly newer"), AOutpostCharacter::IsWeaponSwapSeqNewer(7, 7));

	// Server never regresses even if an older client SwapSeq arrives after concurrent server inventory swaps
	TestEqual(TEXT("Server adopts newer client seq (1 -> 2)"),
		AOutpostCharacter::ResolveNextServerWeaponSwapSeq(1, 2), static_cast<uint16>(2));
	TestEqual(TEXT("Server advances +1 instead of regressing when client seq < server seq (S=3, Req=2 -> 4)"),
		AOutpostCharacter::ResolveNextServerWeaponSwapSeq(3, 2), static_cast<uint16>(4));
	TestEqual(TEXT("Server advances +1 when client seq == server seq after inventory swap (S=2, Req=2 -> 3)"),
		AOutpostCharacter::ResolveNextServerWeaponSwapSeq(2, 2), static_cast<uint16>(3));
	TestEqual(TEXT("Server wrap-around advances 65535 -> 1 on inventory swap (Req=0)"),
		AOutpostCharacter::ResolveNextServerWeaponSwapSeq(65535, 0), static_cast<uint16>(1));
	TestEqual(TEXT("Server wrap-around never regresses on stale seq (S=2, Req=65535 -> 3)"),
		AOutpostCharacter::ResolveNextServerWeaponSwapSeq(2, 65535), static_cast<uint16>(3));

	// Client OnRep never regresses to stale acks (including across wrap-around)
	TestEqual(TEXT("Client OnRep ignores stale ack 2 when client already at 3"),
		AOutpostCharacter::ResolveClientWeaponSwapSeqOnRep(3, 2), static_cast<uint16>(3));
	TestEqual(TEXT("Client OnRep ignores stale ack 65535 when client wrapped to 1"),
		AOutpostCharacter::ResolveClientWeaponSwapSeqOnRep(1, 65535), static_cast<uint16>(1));
	TestEqual(TEXT("Client OnRep advances client across wrap (65535 -> 1)"),
		AOutpostCharacter::ResolveClientWeaponSwapSeqOnRep(65535, 1), static_cast<uint16>(1));

	// Client rejection sync reconciles when no newer swap was issued, preserves newer in-flight swap
	TestEqual(TEXT("Client rejection sync snaps back when no newer local swap exists (C=3, Auth=2, Rej=3 -> 2)"),
		AOutpostCharacter::ResolveClientWeaponSwapSeqOnRejection(3, 2, 3), static_cast<uint16>(2));
	TestEqual(TEXT("Client rejection sync preserves newer in-flight swap (C=4, Auth=2, Rej=3 -> 4)"),
		AOutpostCharacter::ResolveClientWeaponSwapSeqOnRejection(4, 2, 3), static_cast<uint16>(4));

	// 2. Real AOutpostCharacter world tests: 2 rapid swaps, 3 rapid swaps, concurrent inventory swaps, and 65535->1 wrap!
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Game world for N2 swap sequence test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostPlayerState* PS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("PS spawned"), PS) || !TestNotNull(TEXT("Char spawned"), Char))
	{
		WorldWrapper.DestroyTestWorld(true);
		return false;
	}
	Char->SetPlayerState(PS);
	UOutpostInventoryComponent* Inv = PS->GetInventory();
	if (!TestNotNull(TEXT("Inventory attached"), Inv))
	{
		WorldWrapper.DestroyTestWorld(true);
		return false;
	}
	Inv->InitializeLoadout(TEXT("n2_swap_seq_tester"), false);
	const int64 RifleAId = Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 3, 0, true);
	const int64 RifleBId = Inv->ServerGrantItem(FName(TEXT("schrotflinte")), 3, 0, 1, false);
	const int64 RifleCId = Inv->ServerGrantItem(FName(TEXT("maschinenpistole")), 3, 0, 1, false);
	TestTrue(TEXT("Granted main weapons for N2 test"), RifleAId > 0 && RifleBId > 0 && RifleCId > 0);
	Char->SyncAmmoWithInventory();
	const FVector AimEnd = Char->GetActorLocation() + FVector(1500.f, 0.f, 40.f);

	// 2a. TWO rapid swaps (0 -> 1 -> 0) under 150 ms RTT: delayed OnRep of swap #1 MUST NOT regress client seq!
	Char->SetWeaponSwapSeqForTest(1, 1);
	WorldWrapper.TickTestWorld(0.20f);
	// Client issues swap 1 (slot 1, seq 2) then swap 2 (slot 0, seq 3) before first ack returns:
	Char->ServerSelectWeaponForTest(1, 2);
	const uint16 AckSwap1 = Char->GetServerWeaponSwapSeqForTest(); // 2
	Char->ServerSelectWeaponForTest(0, 3);
	const uint16 AckSwap2 = Char->GetServerWeaponSwapSeqForTest(); // 3
	// Client currently sits at seq 3; delayed replication of AckSwap1 (2) arrives first!
	Char->SetWeaponSwapSeqForTest(3, AckSwap2);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(AckSwap1);
	// Restore authoritative server seq (3) after simulating OnRep on the single test actor:
	const uint16 ClientSeqAfterStaleAck = Char->GetClientWeaponSwapSeqForTest();
	Char->SetWeaponSwapSeqForTest(ClientSeqAfterStaleAck, AckSwap2);
	TestEqual(TEXT("2 rapid swaps: delayed OnRep(2) does NOT regress ClientWeaponSwapSeq from 3"), ClientSeqAfterStaleAck, static_cast<uint16>(3));
	WorldWrapper.TickTestWorld(0.13f);
	const int32 MagBefore2SwapShot = Char->GetMagazine();
	Char->ServerShootForTest(0, AimEnd, ClientSeqAfterStaleAck);
	TestEqual(TEXT("2 rapid swaps: honest shot after delayed ack accepted on server"), Char->GetMagazine(), MagBefore2SwapShot - 1);

	// 2b. THREE rapid swaps (0 -> 1 -> 0 -> 1) under 150 ms RTT: delayed OnReps of #1 and #2 never regress client seq!
	Char->SetWeaponSwapSeqForTest(3, 3);
	Char->ServerSelectWeaponForTest(1, 4);
	const uint16 ThreeAck1 = Char->GetServerWeaponSwapSeqForTest(); // 4
	Char->ServerSelectWeaponForTest(0, 5);
	const uint16 ThreeAck2 = Char->GetServerWeaponSwapSeqForTest(); // 5
	Char->ServerSelectWeaponForTest(1, 6);
	const uint16 ThreeAck3 = Char->GetServerWeaponSwapSeqForTest(); // 6
	Char->SetWeaponSwapSeqForTest(6, ThreeAck3);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(ThreeAck1);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(ThreeAck2);
	const uint16 ClientSeqAfter3Swaps = Char->GetClientWeaponSwapSeqForTest();
	Char->SetWeaponSwapSeqForTest(ClientSeqAfter3Swaps, ThreeAck3);
	TestEqual(TEXT("3 rapid swaps: delayed OnRep(4) and OnRep(5) keep ClientWeaponSwapSeq == 6"), ClientSeqAfter3Swaps, static_cast<uint16>(6));
	WorldWrapper.TickTestWorld(0.13f);
	const int32 MagBefore3SwapShot = Char->GetMagazine();
	Char->ServerShootForTest(1, AimEnd, ClientSeqAfter3Swaps);
	TestEqual(TEXT("3 rapid swaps: honest shot on slot 1 accepted"), Char->GetMagazine(), MagBefore3SwapShot - 1);

	// 2c. Simultaneous client swap + 2 server inventory swaps: Server NEVER regresses, Client & Server converge with 0 lockout!
	Char->ServerSelectWeaponForTest(0, 7);
	WorldWrapper.TickTestWorld(0.15f);
	Char->SetWeaponSwapSeqForTest(10, 10);
	// Client starts swap 0 -> 1 with seq 11 while in flight:
	uint16 ClientSeqRace = 11;
	// Server performs TWO inventory swaps on slot 0 BEFORE client's Select(1, 11) arrives!
	TestEqual(TEXT("Equip RifleB on server"),
		static_cast<uint8>(Inv->RequestEquipItem(RifleBId, EOutpostEquipSlot::WeaponSet1Main, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Char->SyncAmmoWithInventory(); // ServerSeq -> 11
	TestEqual(TEXT("Equip RifleC on server"),
		static_cast<uint8>(Inv->RequestEquipItem(RifleCId, EOutpostEquipSlot::WeaponSet1Main, Inv->GetTransactionSeq())),
		static_cast<uint8>(EOutpostInventoryOpResult::Success));
	Char->SyncAmmoWithInventory(); // ServerSeq -> 12
	const uint16 ServerSeqAfter2InvSwaps = Char->GetServerWeaponSwapSeqForTest();
	TestEqual(TEXT("Server advanced to 12 after 2 inventory swaps"), ServerSeqAfter2InvSwaps, static_cast<uint16>(12));

	// Now client's delayed Select(1, 11) arrives on server (11 < 12!):
	// Server MUST advance strictly forward (12 -> 13), NEVER regress to 11!
	Char->ServerSelectWeaponForTest(1, ClientSeqRace);
	const uint16 ServerSeqAfterRacedClientSwap = Char->GetServerWeaponSwapSeqForTest();
	TestEqual(TEXT("Server advanced to 13 instead of regressing to 11"), ServerSeqAfterRacedClientSwap, static_cast<uint16>(13));
	// Client receives OnRep(12) then OnRep(13): converges cleanly to 13!
	Char->SetWeaponSwapSeqForTest(ClientSeqRace, ServerSeqAfterRacedClientSwap);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(ServerSeqAfter2InvSwaps);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(ServerSeqAfterRacedClientSwap);
	TestEqual(TEXT("Client converged to ServerSeq 13 after concurrent inventory + client swap"),
		Char->GetClientWeaponSwapSeqForTest(), ServerSeqAfterRacedClientSwap);
	WorldWrapper.TickTestWorld(0.13f);
	const int32 MagAfterInvRace = Char->GetMagazine();
	Char->ServerShootForTest(1, AimEnd, Char->GetClientWeaponSwapSeqForTest());
	TestEqual(TEXT("Honest shot succeeds immediately after concurrent inventory + client swap (zero lockout)"),
		Char->GetMagazine(), MagAfterInvRace - 1);

	// 2d. Rejected client swap race (e.g. server unequipped slot 0 while client sent Select(0, 20) from seq 19):
	//     ClientSyncWeaponSwapSeq reconciles Client back to ServerSeq 19 -> zero permanent lockout!
	Char->SetWeaponSwapSeqForTest(20, 19);
	Char->SimulateClientRejectionSyncForTest(19, 20);
	TestEqual(TEXT("Rejected swap race reconciles ClientWeaponSwapSeq back to 19"),
		Char->GetClientWeaponSwapSeqForTest(), static_cast<uint16>(19));
	WorldWrapper.TickTestWorld(0.25f);
	const int32 MagAfterRejSync = Char->GetMagazine();
	Char->ServerShootForTest(1, AimEnd, Char->GetClientWeaponSwapSeqForTest());
	TestEqual(TEXT("Honest shot succeeds after rejected-swap reconciliation"), Char->GetMagazine(), MagAfterRejSync - 1);

	// 2e. Wrap-around 65535 -> 1 -> 2 on real AOutpostCharacter with delayed OnRep(65535) and OnRep(1)!
	Char->ServerSelectWeaponForTest(0, 20);
	WorldWrapper.TickTestWorld(0.15f);
	Char->SetWeaponSwapSeqForTest(65535, 65535);
	Char->ServerSelectWeaponForTest(1, 1);
	const uint16 WrapAck1 = Char->GetServerWeaponSwapSeqForTest(); // 1
	Char->ServerSelectWeaponForTest(0, 2);
	const uint16 WrapAck2 = Char->GetServerWeaponSwapSeqForTest(); // 2
	TestEqual(TEXT("Wrap-around swap #1 set ServerSeq == 1"), WrapAck1, static_cast<uint16>(1));
	TestEqual(TEXT("Wrap-around swap #2 set ServerSeq == 2"), WrapAck2, static_cast<uint16>(2));
	Char->SetWeaponSwapSeqForTest(2, WrapAck2);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(65535);
	Char->SimulateClientOnRepWeaponSwapSeqForTest(WrapAck1);
	const uint16 ClientAfterWrapAcks = Char->GetClientWeaponSwapSeqForTest();
	Char->SetWeaponSwapSeqForTest(ClientAfterWrapAcks, WrapAck2);
	TestEqual(TEXT("Wrap-around: stale OnRep(65535) and OnRep(1) never regress Client from 2"), ClientAfterWrapAcks, static_cast<uint16>(2));
	WorldWrapper.TickTestWorld(0.13f);
	const int32 MagAfterWrap = Char->GetMagazine();
	Char->ServerShootForTest(0, AimEnd, ClientAfterWrapAcks);
	TestEqual(TEXT("Wrap-around: honest shot at seq 2 accepted"), Char->GetMagazine(), MagAfterWrap - 1);

	Char->SetPlayerState(nullptr);
	PS->Destroy();
	WorldWrapper.DestroyTestWorld(true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostBufferedSwapBackdateRateBoundWithHitchesTest,
	"Outpost.Weapons.BufferedSwapBackdateRateBoundWithHitches",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostBufferedSwapBackdateRateBoundWithHitchesTest::RunTest(const FString&)
{
	FOutpostWeaponFile WeaponFile;
	FOutpostEnemyFile EnemyFile;
	if (!TestTrue(TEXT("weapons.json and enemies.json load"), LoadWeaponAndEnemyFiles(WeaponFile, EnemyFile)))
	{
		return false;
	}
	const FOutpostWeaponDef* Rifle = FindWeaponById(WeaponFile, TEXT("assault_rifle"));
	const FOutpostWeaponDef* Pistol = FindWeaponById(WeaponFile, TEXT("service_pistol"));
	if (!TestNotNull(TEXT("assault_rifle exists"), Rifle) || !TestNotNull(TEXT("service_pistol exists"), Pistol))
	{
		return false;
	}

	// 1. Long sequence with repeated server hitches (150 ms, 250 ms, 380 ms) using the exact 0.15 s clamp:
	//    NEVER more accepted shots than floor((TimeSinceReady + 0.050) / Interval) + 1!
	for (const FOutpostWeaponDef* Def : { Pistol, Rifle })
	{
		const double Interval = static_cast<double>(Def->ShotInterval());
		const double ReadyTime = 10.120;
		double Credit = 0.0, CreditTime = 10.000, LastShot = 9.900, LastInterval = 0.100;
		int32 Burst = 0;
		bool bInit = true;
		bool bAfterSwap = true;

		// Initial server hitch of 250 ms right across ReadyTime: buffered shot executes at clamped EffectiveShotTime!
		const TArray<double> HitchSteps = { 0.250, 0.020, 0.050, 0.150, 0.030, 0.380, 0.016, 0.016, 0.260, 0.040, 0.150, 0.080, 0.310, 0.050, 0.200, 0.250, 0.100, 0.380, 0.120, 0.150 };
		double Now = ReadyTime;
		int32 TotalAccepted = 0;
		bool bBufferedFlushed = false;

		for (double Step : HitchSteps)
		{
			Now += Step;
			if (!bBufferedFlushed)
			{
				bBufferedFlushed = true;
				const double EffectiveShotTime = FMath::Min(Now, FMath::Max(ReadyTime, Now - 0.15));
				TestTrue(FString::Printf(TEXT("%s: clamped EffectiveShotTime never precedes ReadyTime"), *Def->Id),
					EffectiveShotTime >= ReadyTime - 1e-6);
				if (AOutpostCharacter::ConsumeServerShotCredit(*Def, EffectiveShotTime, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap))
				{
					TotalAccepted++;
				}
			}
			// Attempt aggressive multi-shot burst on EVERY hitch arrival tick:
			for (int32 Attempt = 0; Attempt < 4; ++Attempt)
			{
				if (AOutpostCharacter::ConsumeServerShotCredit(*Def, Now, Credit, CreditTime, LastShot, Burst, LastInterval, bInit, &bAfterSwap))
				{
					TotalAccepted++;
				}
			}
			const double TimeSinceReady = Now - ReadyTime;
			const int32 MaxAllowed = FMath::FloorToInt((TimeSinceReady + 0.050 + 1e-4) / Interval) + 1;
			TestTrue(
				FString::Printf(TEXT("%s @ +%.3fs with hitches: accepted %d <= max allowed %d (floor((t+50ms)/interval)+1)"),
					*Def->Id, TimeSinceReady, TotalAccepted, MaxAllowed),
				TotalAccepted <= MaxAllowed);
		}
		TestTrue(FString::Printf(TEXT("%s: sequence accepted sustained shots across hitches (%d >= 10)"), *Def->Id, TotalAccepted),
			TotalAccepted >= 10);
	}

	// 2. Real AOutpostCharacter world test with 0.15 s clamp across repeated hitches for BOTH Pistol and Rifle:
	//    verifies exact rate bound AND confirms honest shots survive a 150 ms / 250 ms hitch cleanly!
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Game world for hitch rate-bound test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Spawned AOutpostCharacter"), Char))
	{
		WorldWrapper.DestroyTestWorld(true);
		return false;
	}
	const FVector AimEnd = Char->GetActorLocation() + FVector(1500.f, 0.f, 40.f);

	struct FHitchWeaponSpec
	{
		uint8 Slot;
		double Interval;
		const TCHAR* Name;
	};
	static const FHitchWeaponSpec Specs[] = {
		{ 1, 0.200, TEXT("service_pistol") },
		{ 0, 0.100, TEXT("assault_rifle") },
	};
	uint16 Seq = 1;
	for (const FHitchWeaponSpec& Spec : Specs)
	{
		WorldWrapper.TickTestWorld(0.30f);
		Seq = AOutpostCharacter::AdvanceWeaponSwapSeq(Seq);
		Char->ServerSelectWeaponForTest(Spec.Slot, Seq);
		const double ReadyTime = Char->GetServerWeaponSwapReadyTimeForTest();
		const int32 StartMag = Char->GetMagazine();

		// Buffer honest Shot #1 at +80 ms (40 ms before ReadyTime)
		WorldWrapper.TickTestWorld(0.08f);
		Char->ServerShootForTest(Spec.Slot, AimEnd, Seq);
		TestTrue(FString::Printf(TEXT("World %s: early shot buffered"), Spec.Name), Char->HasPendingSwapShotForTest());

		// Repeated server hitches (250 ms, 150 ms, 380 ms, 200 ms, 250 ms) with aggressive spam attempts each tick:
		const TArray<float> WorldHitches = { 0.29f, 0.15f, 0.38f, 0.20f, 0.25f, 0.18f };
		for (float Dt : WorldHitches)
		{
			Char->SetActorTickEnabled(false);
			WorldWrapper.TickTestWorld(Dt);
			for (int32 k = 0; k < 3; ++k)
			{
				Char->ServerShootForTest(Spec.Slot, AimEnd, Seq);
			}
			Char->SetActorTickEnabled(true);
			const double ElapsedSinceReady = FMath::Max(0.0, World->GetTimeSeconds() - ReadyTime);
			const int32 Fired = StartMag - Char->GetMagazine();
			const int32 MaxAllowed = FMath::FloorToInt((ElapsedSinceReady + 0.050 + 1e-4) / Spec.Interval) + 1;
			TestTrue(
				FString::Printf(TEXT("World %s @ +%.3fs: fired %d <= max allowed %d"), Spec.Name, ElapsedSinceReady, Fired, MaxAllowed),
				Fired <= MaxAllowed);
		}
		TestTrue(FString::Printf(TEXT("World %s: fired honest shots across hitches (%d >= 4)"), Spec.Name, StartMag - Char->GetMagazine()),
			(StartMag - Char->GetMagazine()) >= 4);
	}

	WorldWrapper.DestroyTestWorld(true);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
