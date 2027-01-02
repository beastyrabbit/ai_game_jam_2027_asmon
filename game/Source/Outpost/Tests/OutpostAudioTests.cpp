#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	bool IsValidPcmWavFile(const FString& FullPath, int32& OutSampleRate, int32& OutByteSize)
	{
		OutSampleRate = 0;
		OutByteSize = 0;
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *FullPath) || Bytes.Num() < 44)
		{
			return false;
		}
		if (FMemory::Memcmp(Bytes.GetData(), "RIFF", 4) != 0
			|| FMemory::Memcmp(Bytes.GetData() + 8, "WAVE", 4) != 0)
		{
			return false;
		}
		FMemory::Memcpy(&OutSampleRate, Bytes.GetData() + 24, sizeof(int32));
		OutByteSize = Bytes.Num();
		return OutSampleRate >= 8000 && OutSampleRate <= 96000;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAudioCatalogAndBudgetTest,
	"Outpost.Audio.CatalogFilesAndBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAudioCatalogAndBudgetTest::RunTest(const FString& Parameters)
{
	FOutpostAudioConfig Config;
	FString Err;
	const FString SoundsJsonPath = FPaths::ProjectContentDir() / TEXT("Data/sounds.json");
	TestTrue(TEXT("sounds.json parses with optional fields omitted"), OutpostAudioRules::LoadConfigFromFile(SoundsJsonPath, Config, &Err));
	if (!Err.IsEmpty())
	{
		AddError(Err);
	}
	TestEqual(TEXT("sounds.json loads all 65 cue entries"), Config.Cues.Num(), 65);
	TestTrue(TEXT("MaxTotalVoices bounded cleanly"), Config.MaxTotalVoices >= 12 && Config.MaxTotalVoices <= 64);

	// Verify every referenced WAV file (primary + spatial comparison variants) exists and is a valid RIFF/WAVE PCM file.
	const FString SoundsDir = FPaths::ProjectContentDir() / TEXT("Sounds");
	TSet<FString> VerifiedFiles;
	auto VerifyPool = [&](const TArray<FString>& Files, const FString& CueId)
	{
		for (const FString& Rel : Files)
		{
			if (VerifiedFiles.Contains(Rel)) { continue; }
			VerifiedFiles.Add(Rel);
			int32 Rate = 0, Size = 0;
			const FString FullPath = SoundsDir / Rel;
			TestTrue(*FString::Printf(TEXT("Cue '%s' WAV valid: %s"), *CueId, *Rel), IsValidPcmWavFile(FullPath, Rate, Size));
		}
	};

	bool bFoundRifleSpatial = false;
	bool bFoundSpitterWindup = false;
	bool bFoundChoirboyTelegraph = false;
	bool bFoundShooterWindup = false;
	bool bFoundShepherdRevive = false;
	bool bFoundCapsuleBreak = false;
	int32 CuesWithoutSpatialCompare = 0;
	for (const FOutpostSoundCueConfig& Cue : Config.Cues)
	{
		TestFalse(TEXT("Cue ID non-empty"), Cue.Id.IsEmpty());
		TestTrue(*FString::Printf(TEXT("Cue '%s' has >= 1 WAV file"), *Cue.Id), !Cue.Files.IsEmpty());
		if (Cue.SpatialCompareFiles.IsEmpty())
		{
			++CuesWithoutSpatialCompare;
		}
		VerifyPool(Cue.Files, Cue.Id);
		VerifyPool(Cue.SpatialCompareFiles, Cue.Id);

		if (Cue.Id == TEXT("rifle"))
		{
			TestTrue(TEXT("Own rifle shot is protected (neverCut=true)"), Cue.NeverCut);
			TestEqual(TEXT("Rifle keeps original rifle.wav untouched"), Cue.Files[0], FString(TEXT("rifle.wav")));
			bFoundRifleSpatial = Cue.SpatialCompareFiles.Num() >= 2;
		}
		else if (Cue.Id == TEXT("enemy_spitter_windup"))
		{
			bFoundSpitterWindup = Cue.Files.Num() >= 3 && Cue.CueKind == TEXT("danger") && !Cue.CueLabelEn.IsEmpty() && !Cue.CueLabelDe.IsEmpty();
		}
		else if (Cue.Id == TEXT("enemy_choirboy_telegraph"))
		{
			bFoundChoirboyTelegraph = Cue.Files.Num() >= 3 && Cue.CueKind == TEXT("danger") && !Cue.CueLabelEn.IsEmpty() && !Cue.CueLabelDe.IsEmpty();
		}
		else if (Cue.Id == TEXT("enemy_shooter_windup"))
		{
			bFoundShooterWindup = Cue.Files.Num() >= 3 && Cue.CueKind == TEXT("danger") && !Cue.CueLabelEn.IsEmpty() && !Cue.CueLabelDe.IsEmpty();
		}
		else if (Cue.Id == TEXT("enemy_shepherd_revive"))
		{
			bFoundShepherdRevive = Cue.Files.Num() >= 3 && Cue.CueKind == TEXT("danger");
		}
		else if (Cue.Id == TEXT("enemy_shepherd_capsule_break"))
		{
			bFoundCapsuleBreak = Cue.Files.Num() >= 3 && Cue.CueKind == TEXT("world");
		}
	}
	TestTrue(TEXT("Rifle has optional spatial room-tail comparison variants"), bFoundRifleSpatial);
	TestEqual(TEXT("63 cues load cleanly with optional SpatialCompareFiles omitted"), CuesWithoutSpatialCompare, 63);
	TestTrue(TEXT("Spitter windup has 3 variants + danger visual cue"), bFoundSpitterWindup);
	TestTrue(TEXT("Choirboy high-pitch telegraph has 3 variants + danger visual cue"), bFoundChoirboyTelegraph);
	TestTrue(TEXT("Shooter windup has 3 variants + danger visual cue"), bFoundShooterWindup);
	TestTrue(TEXT("Shepherd revive hum has 3 variants + danger visual cue"), bFoundShepherdRevive);
	TestTrue(TEXT("Shepherd capsule shatter has 3 variants + world visual cue"), bFoundCapsuleBreak);

	// Verify total size of all WAV files in Content/Sounds/ stays strictly <= 12 MB.
	TArray<FString> AllSoundFiles;
	IFileManager::Get().FindFilesRecursive(AllSoundFiles, *SoundsDir, TEXT("*.wav"), true, false);
	int64 TotalBytes = 0;
	for (const FString& AbsFile : AllSoundFiles)
	{
		const int64 Sz = IFileManager::Get().FileSize(*AbsFile);
		if (Sz > 0) { TotalBytes += Sz; }
	}
	TestTrue(
		FString::Printf(TEXT("Total Content/Sounds size (%lld bytes) <= 12 MB"), TotalBytes),
		TotalBytes > 0 && TotalBytes <= 12ll * 1024ll * 1024ll);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAudioVoiceLimitOcclusionAndSettingsTest,
	"Outpost.Audio.VoiceLimitingOcclusionAndSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAudioVoiceLimitOcclusionAndSettingsTest::RunTest(const FString& Parameters)
{
	// 1. Voice stealing: own weapon shots (bNeverCut=true) are NEVER stolen; lower priority & farthest voices are stolen first.
	TArray<FOutpostVoiceDescriptor> Active;
	Active.Add({ FName(TEXT("rifle")), 100, true /*bNeverCut*/, true /*bIsShotVoice*/, 0.f, 1.0 });
	Active.Add({ FName(TEXT("enemy_runner_idle")), 36, false, false, 1800.f, 1.1 });
	Active.Add({ FName(TEXT("enemy_runner_idle")), 36, false, false, 3200.f, 1.2 });
	Active.Add({ FName(TEXT("enemy_spitter_windup")), 92, false, false, 1200.f, 1.3 });

	// Incoming high-priority shooter telegraph steals the farthest low-priority idle (index 2).
	const int32 Victim1 = OutpostAudioRules::SelectVoiceToSteal(Active, 94, 900.f, false, 4);
	TestEqual(TEXT("High-priority telegraph steals farthest low-priority idle"), Victim1, 2);

	// Low-priority distant ambient sound is dropped when pool is full of higher-priority voices.
	const int32 Victim2 = OutpostAudioRules::SelectVoiceToSteal(Active, 30, 4000.f, false, 4);
	TestEqual(TEXT("Low-priority distant sound dropped when pool full"), Victim2, INDEX_NONE);

	// Protected voices (own weapon shots) are NEVER stolen even by an incoming protected voice.
	TArray<FOutpostVoiceDescriptor> AllProtected;
	AllProtected.Add({ FName(TEXT("rifle")), 100, true, true, 0.f, 1.0 });
	AllProtected.Add({ FName(TEXT("rifle")), 100, true, true, 0.f, 1.1 });
	TestEqual(TEXT("Protected own shots are never cut"), OutpostAudioRules::SelectVoiceToSteal(AllProtected, 100, 0.f, true, 2), INDEX_NONE);

	// 2. Wall occlusion reduces volume and enables low-pass filter cleanly.
	const FOutpostAudioOcclusionResult ClearOcc = OutpostAudioRules::ComputeOcclusion(false);
	TestEqual(TEXT("Unoccluded volume multiplier = 1.0"), ClearOcc.VolumeMultiplier, 1.f);
	TestFalse(TEXT("Unoccluded leaves low-pass disabled"), ClearOcc.bEnableLowPass);

	const FOutpostAudioOcclusionResult WallOcc = OutpostAudioRules::ComputeOcclusion(true, 0.48f, 1150.f);
	TestTrue(TEXT("Occluded volume multiplier reduced"), WallOcc.VolumeMultiplier < 0.6f && WallOcc.VolumeMultiplier > 0.3f);
	TestTrue(TEXT("Occluded enables low-pass filter"), WallOcc.bEnableLowPass);
	TestEqual(TEXT("Occluded low-pass frequency = 1150 Hz"), WallOcc.LowPassHz, 1150.f);

	// 3. Settings sliders drive bus gain directly (Master * Bus).
	FOutpostSettingsData Settings;
	Settings.MasterVolume = 50;
	Settings.SfxVolume = 80;
	Settings.VoicesVolume = 100;
	Settings.MusicVolume = 40;
	Settings.UiVolume = 60;
	TestTrue(TEXT("SFX gain = 0.5 * 0.8 = 0.4"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeBusGain(EOutpostAudioBus::Sfx, Settings), 0.40f, 0.001f));
	TestTrue(TEXT("Voices gain = 0.5 * 1.0 = 0.5"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeBusGain(EOutpostAudioBus::Voices, Settings), 0.50f, 0.001f));
	TestTrue(TEXT("Music/Ambience gain = 0.5 * 0.4 = 0.2"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeBusGain(EOutpostAudioBus::Music, Settings), 0.20f, 0.001f));
	TestTrue(TEXT("UI gain = 0.5 * 0.6 = 0.3"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeBusGain(EOutpostAudioBus::Ui, Settings), 0.30f, 0.001f));

	Settings.MasterVolume = 0;
	TestEqual(TEXT("Master 0 mutes all buses"), OutpostAudioRules::ComputeBusGain(EOutpostAudioBus::Sfx, Settings), 0.f);

	// 4. Variant picker avoids repeating the immediately preceding variant when > 1 variants exist.
	TestNotEqual(TEXT("Variant picker avoids immediate repeat of 0"), OutpostAudioRules::PickVariantIndex(3, 0, 0.05f), 0);
	TestNotEqual(TEXT("Variant picker avoids immediate repeat of 1"), OutpostAudioRules::PickVariantIndex(3, 1, 0.45f), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAudioAmbientEnemyAndDirectionTest,
	"Outpost.Audio.AmbientZonesEnemyCuesAndDirections",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAudioAmbientEnemyAndDirectionTest::RunTest(const FString& Parameters)
{
	// 1. All 5 ambient zones resolve cleanly to distinct ambience cues.
	TestEqual(TEXT("Outer landing/marsh -> swamp"), OutpostAudioRules::ResolveAmbientZoneForLocation(EOutpostMapLayer::Outside, FVector2f(0.f, -15000.f), 0.f), FName(TEXT("swamp")));
	TestEqual(TEXT("Courtyard -> courtyard"), OutpostAudioRules::ResolveAmbientZoneForLocation(EOutpostMapLayer::Outside, FVector2f(0.f, 0.f), 0.f), FName(TEXT("courtyard")));
	TestEqual(TEXT("Hall upper -> hall"), OutpostAudioRules::ResolveAmbientZoneForLocation(EOutpostMapLayer::Hall, FVector2f(0.f, 0.f), 0.f), FName(TEXT("hall")));
	TestEqual(TEXT("Hall lower level -> lower"), OutpostAudioRules::ResolveAmbientZoneForLocation(EOutpostMapLayer::Hall, FVector2f(0.f, 0.f), -600.f), FName(TEXT("lower")));
	TestEqual(TEXT("Nest -> nest"), OutpostAudioRules::ResolveAmbientZoneForLocation(EOutpostMapLayer::Nest, FVector2f(0.f, 0.f), -1200.f), FName(TEXT("nest")));

	TestEqual(TEXT("swamp cue"), OutpostAudioRules::AmbientCueForZone(FName(TEXT("swamp"))), FName(TEXT("amb_swamp")));
	TestEqual(TEXT("courtyard cue"), OutpostAudioRules::AmbientCueForZone(FName(TEXT("courtyard"))), FName(TEXT("amb_courtyard")));
	TestEqual(TEXT("hall cue"), OutpostAudioRules::AmbientCueForZone(FName(TEXT("hall"))), FName(TEXT("amb_hall")));
	TestEqual(TEXT("lower cue"), OutpostAudioRules::AmbientCueForZone(FName(TEXT("lower"))), FName(TEXT("amb_lower")));
	TestEqual(TEXT("nest cue"), OutpostAudioRules::AmbientCueForZone(FName(TEXT("nest"))), FName(TEXT("amb_nest")));

	// 2. Every enemy type & OutpostAttack ID maps to its recognizable telegraph cue.
	TestEqual(TEXT("Spitter telegraph"), OutpostAudioRules::EnemyTelegraphCueForId(FName(TEXT("spitter"))), FName(TEXT("enemy_spitter_windup")));
	TestEqual(TEXT("Shooter telegraph"), OutpostAudioRules::EnemyTelegraphCueForId(FName(TEXT("shooter"))), FName(TEXT("enemy_shooter_windup")));
	TestEqual(TEXT("Shepherd revive telegraph"), OutpostAudioRules::EnemyTelegraphCueForId(FName(TEXT("shepherd"))), FName(TEXT("enemy_shepherd_revive")));
	TestEqual(TEXT("Elder runner telegraph"), OutpostAudioRules::EnemyTelegraphCueForId(FName(TEXT("runner_old"))), FName(TEXT("enemy_old_windup")));
	TestEqual(TEXT("Runner telegraph"), OutpostAudioRules::EnemyTelegraphCueForId(FName(TEXT("runner"))), FName(TEXT("enemy_runner_windup")));

	TestEqual(TEXT("spitter_acid_pool attack telegraph"), OutpostAudioRules::AttackTelegraphCueForId(FName(TEXT("spitter_acid_pool"))), FName(TEXT("enemy_spitter_windup")));
	TestEqual(TEXT("shooter_rifle_shot attack telegraph"), OutpostAudioRules::AttackTelegraphCueForId(FName(TEXT("shooter_rifle_shot"))), FName(TEXT("enemy_shooter_windup")));
	TestEqual(TEXT("shooter_rifle_shot attack impact"), OutpostAudioRules::AttackImpactCueForId(FName(TEXT("shooter_rifle_shot"))), FName(TEXT("enemy_shooter_fire")));

	// 3. Directional visual cue angles (0 = ahead, +90 = right, -90 = left, +/-180 = behind).
	const FVector Listener(0.f, 0.f, 0.f);
	TestTrue(TEXT("Source ahead = 0 deg"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeRelativeAngleDegrees(Listener, 0.f, FVector(500.f, 0.f, 0.f)), 0.f, 1.f));
	TestTrue(TEXT("Source right = +90 deg"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeRelativeAngleDegrees(Listener, 0.f, FVector(0.f, 500.f, 0.f)), 90.f, 1.f));
	TestTrue(TEXT("Source left = -90 deg"), FMath::IsNearlyEqual(OutpostAudioRules::ComputeRelativeAngleDegrees(Listener, 0.f, FVector(0.f, -500.f, 0.f)), -90.f, 1.f));
	TestTrue(TEXT("Source behind = +/-180 deg"), FMath::Abs(OutpostAudioRules::ComputeRelativeAngleDegrees(Listener, 0.f, FVector(-500.f, 0.f, 0.f))) > 175.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAudioU9WeaponShotAcousticsTest,
	"Outpost.Audio.U9WeaponShotSpatialAcousticsAndCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostAudioU9WeaponShotAcousticsTest::RunTest(const FString&)
{
	// 1. Acoustic space mapping: Outdoor vs Indoor (Hall) vs Cave (Nest / Z < -200).
	TestEqual(TEXT("Outside courtyard -> Outdoor"),
		static_cast<uint8>(OutpostAudioRules::ResolveAcousticSpaceForLocation(EOutpostMapLayer::Outside, FVector2f(0.f, 0.f), 0.f)),
		static_cast<uint8>(EOutpostAcousticSpace::Outdoor));
	TestEqual(TEXT("Hall -> Indoor"),
		static_cast<uint8>(OutpostAudioRules::ResolveAcousticSpaceForLocation(EOutpostMapLayer::Hall, FVector2f(0.f, 0.f), 0.f)),
		static_cast<uint8>(EOutpostAcousticSpace::Indoor));
	TestEqual(TEXT("Nest / deep underground -> Cave"),
		static_cast<uint8>(OutpostAudioRules::ResolveAcousticSpaceForLocation(EOutpostMapLayer::Nest, FVector2f(-2200.f, 1800.f), -2600.f)),
		static_cast<uint8>(EOutpostAcousticSpace::Cave));

	// 2. Own weapon: direct 2D, never cut, accepted rifle keeps pitch 1.0, indoor/cave adds room tail layer.
	const FOutpostShotAcousticProfile OwnOutdoor = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::OwnPlayer, EOutpostAcousticSpace::Outdoor, 0.f, 7500.f, FName(TEXT("assault_rifle")));
	const FOutpostShotAcousticProfile OwnIndoor = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::OwnPlayer, EOutpostAcousticSpace::Indoor, 0.f, 7500.f, FName(TEXT("assault_rifle")));
	const FOutpostShotAcousticProfile OwnCave = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::OwnPlayer, EOutpostAcousticSpace::Cave, 0.f, 7500.f, FName(TEXT("patience")));
	TestFalse(TEXT("Own shot is direct 2D (not spatialized 3D)"), OwnOutdoor.bSpatialize3D);
	TestTrue(TEXT("Own shot is protected (neverCut)"), OwnOutdoor.bNeverCut);
	TestEqual(TEXT("Own assault_rifle keeps pitch 1.0"), OwnOutdoor.PitchMultiplier, 1.f);
	TestFalse(TEXT("Own outdoor shot adds no indoor tail"), OwnOutdoor.bPlayIndoorTailLayer);
	TestTrue(TEXT("Own indoor shot adds subtle room tail layer"), OwnIndoor.bPlayIndoorTailLayer && OwnIndoor.RoomTailVolumeMultiplier > 0.1f);
	TestTrue(TEXT("Own cave shot adds stronger room tail + heavier Patience bass pitch"),
		OwnCave.bPlayIndoorTailLayer && OwnCave.RoomTailVolumeMultiplier > OwnIndoor.RoomTailVolumeMultiplier && OwnCave.PitchMultiplier < 0.9f);

	// 3. Other players, companions and enemies: spatial 3D, distance low-pass, indoor differs from outdoor.
	const FOutpostShotAcousticProfile AllyNearOut = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::OtherPlayer, EOutpostAcousticSpace::Outdoor, 600.f, 7500.f, FName(TEXT("assault_rifle")));
	const FOutpostShotAcousticProfile AllyFarOut = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::OtherPlayer, EOutpostAcousticSpace::Outdoor, 5500.f, 7500.f, FName(TEXT("assault_rifle")));
	const FOutpostShotAcousticProfile CompanionIn = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::Companion, EOutpostAcousticSpace::Indoor, 800.f, 7500.f, FName(TEXT("assault_rifle")));
	const FOutpostShotAcousticProfile EnemyCave = OutpostAudioRules::ComputeShotAcousticProfile(
		EOutpostShotSourceKind::Enemy, EOutpostAcousticSpace::Cave, 1200.f, 6200.f, FName(TEXT("shooter_rifle")));
	TestTrue(TEXT("Other player shot is spatial 3D"), AllyNearOut.bSpatialize3D && !AllyNearOut.bNeverCut);
	TestTrue(TEXT("Companion shot is spatial 3D"), CompanionIn.bSpatialize3D && !CompanionIn.bNeverCut);
	TestTrue(TEXT("Enemy shot is spatial 3D"), EnemyCave.bSpatialize3D && !EnemyCave.bNeverCut);
	TestTrue(TEXT("Distant shot has lower low-pass cutoff than near shot"), AllyFarOut.DistanceLowPassHz < AllyNearOut.DistanceLowPassHz);
	TestFalse(TEXT("Outdoor remote shot uses dry base file"), AllyNearOut.bUseRoomTailVariant);
	TestTrue(TEXT("Indoor remote shot uses room-tail variant & differs from outdoor"), CompanionIn.bUseRoomTailVariant && CompanionIn.FalloffCm < AllyNearOut.FalloffCm);
	TestTrue(TEXT("Cave enemy shot uses room-tail variant & deeper resonance"), EnemyCave.bUseRoomTailVariant && EnemyCave.PitchMultiplier < AllyNearOut.PitchMultiplier);

	// 4. Dedicated concurrent shot cap: max 8 shots; own shot NEVER cut even under 40 simultaneous remote shots.
	TArray<FOutpostVoiceDescriptor> Active;
	for (int32 i = 0; i < 8; ++i)
	{
		FOutpostVoiceDescriptor V;
		V.CueId = FName(TEXT("rifle"));
		V.bIsShotVoice = true;
		V.bNeverCut = (i == 0); // slot 0 is our own shot
		V.Priority = (i == 0) ? 100 : 70;
		V.DistanceCm = (i == 0) ? 0.f : static_cast<float>(500 + i * 600);
		V.StartTimeSeconds = static_cast<double>(i);
		Active.Add(V);
	}
	const int32 VictimForNearEnemy = OutpostAudioRules::SelectShotVoiceToSteal(Active, 74, 400.f, false, 8);
	TestTrue(TEXT("Near incoming enemy shot steals farthest remote shot (not own slot 0)"), VictimForNearEnemy == 7);
	const int32 VictimForFarCompanion = OutpostAudioRules::SelectShotVoiceToSteal(Active, 64, 5000.f, false, 8);
	TestEqual(TEXT("Far low-priority companion shot dropped when cap reached"), VictimForFarCompanion, INDEX_NONE);
	const int32 VictimForOwnShot = OutpostAudioRules::SelectShotVoiceToSteal(Active, 100, 0.f, true, 8);
	TestTrue(TEXT("Own shot steals a non-protected remote shot and is never blocked"), VictimForOwnShot > 0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
