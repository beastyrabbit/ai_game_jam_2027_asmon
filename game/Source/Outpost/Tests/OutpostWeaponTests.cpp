#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostItems.h"
#include "OutpostSettings.h"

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

	return !HasAnyErrors();
}

#endif
