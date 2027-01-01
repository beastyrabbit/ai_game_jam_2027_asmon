#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostData.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool LoadJsonText(const TCHAR* RelativeName, FString& OutText, FString& OutPath)
	{
		OutPath = FPaths::ProjectContentDir() / TEXT("Data") / RelativeName;
		return FFileHelper::LoadFileToString(OutText, *OutPath);
	}

	bool CheckColorRgb(const TArray<float>& Color)
	{
		if (Color.Num() != 3)
		{
			return false;
		}
		for (float Channel : Color)
		{
			if (!FMath::IsFinite(Channel) || Channel < 0.f || Channel > 1.f)
			{
				return false;
			}
		}
		return true;
	}

	bool FindNullJsonValue(const TSharedPtr<FJsonValue>& Value, const FString& Path, FString& OutNullPath)
	{
		if (!Value.IsValid() || Value->IsNull())
		{
			OutNullPath = Path;
			return true;
		}
		if (Value->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> Obj = Value->AsObject();
			if (Obj.IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
				{
					const FString ChildPath = Path.IsEmpty() ? Pair.Key : (Path + TEXT(".") + Pair.Key);
					if (FindNullJsonValue(Pair.Value, ChildPath, OutNullPath))
					{
						return true;
					}
				}
			}
		}
		else if (Value->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Value->AsArray();
			for (int32 i = 0; i < Arr.Num(); ++i)
			{
				const FString ChildPath = FString::Printf(TEXT("%s[%d]"), *Path, i);
				if (FindNullJsonValue(Arr[i], ChildPath, OutNullPath))
				{
					return true;
				}
			}
		}
		return false;
	}

	template <typename TStruct>
	bool StrictParseRejectingNullAndUnknown(const FString& JsonText, TStruct& OutStruct, FString& OutError)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			OutError = TEXT("invalid JSON syntax");
			return false;
		}
		FString NullPath;
		if (FindNullJsonValue(MakeShared<FJsonValueObject>(Root), FString(), NullPath))
		{
			OutError = FString::Printf(TEXT("null value at '%s'"), *NullPath);
			return false;
		}
		FText FailReason;
		TArray<FJsonImportDiagnostic> Diagnostics;
		const bool bOk = FJsonObjectConverter::JsonObjectToUStruct(
			Root.ToSharedRef(),
			&OutStruct,
			0,
			0,
			true,
			&FailReason,
			nullptr,
			&Diagnostics,
			EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
		if (!bOk)
		{
			OutError = FailReason.ToString();
			return false;
		}
		if (!Diagnostics.IsEmpty())
		{
			const FJsonImportDiagnostic& First = Diagnostics[0];
			OutError = FString::Printf(TEXT("diagnostic kind=%d path='%s' key='%s'"),
				static_cast<int32>(First.Kind), *First.Path, *First.JsonKey);
			return false;
		}
		return true;
	}

	bool CheckJsonVec3(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, bool bRequirePositive)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Field, Arr) || !Arr || Arr->Num() != 3)
		{
			return false;
		}
		for (const TSharedPtr<FJsonValue>& Elem : *Arr)
		{
			double Val = 0.0;
			if (!Elem.IsValid() || !Elem->TryGetNumber(Val) || !FMath::IsFinite(Val))
			{
				return false;
			}
			if (bRequirePositive && Val <= 0.0)
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostWeaponsAndEnemiesJsonTest,
	"Outpost.Data.WeaponsAndEnemiesJson",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostWeaponsAndEnemiesJsonTest::RunTest(const FString& Parameters)
{
	FString WeaponsText, WeaponsPath;
	if (!TestTrue(TEXT("weapons.json can be read"), LoadJsonText(TEXT("weapons.json"), WeaponsText, WeaponsPath)))
	{
		return false;
	}

	FOutpostWeaponFile WeaponFile;
	FString WeaponsError;
	const bool bWeaponsParsed = StrictParseRejectingNullAndUnknown(WeaponsText, WeaponFile, WeaponsError);
	if (!TestTrue(
		FString::Printf(TEXT("weapons.json strictly parses with no nulls or unknown keys (%s)"), *WeaponsError),
		bWeaponsParsed))
	{
		return false;
	}

	TestTrue(TEXT("weapons.json contains at least one weapon"), WeaponFile.Weapons.Num() > 0);

	TSet<FString> WeaponIds;
	for (const FOutpostWeaponDef& Def : WeaponFile.Weapons)
	{
		TestFalse(FString::Printf(TEXT("Weapon has non-empty Id (%s)"), *Def.Name), Def.Id.IsEmpty());
		TestFalse(FString::Printf(TEXT("Weapon %s has non-empty Name"), *Def.Id), Def.Name.IsEmpty());
		TestFalse(FString::Printf(TEXT("Weapon Id %s is unique"), *Def.Id), WeaponIds.Contains(Def.Id));
		WeaponIds.Add(Def.Id);

		TestTrue(FString::Printf(TEXT("%s: Damage > 0"), *Def.Id), Def.Damage > 0.f);
		TestTrue(FString::Printf(TEXT("%s: RoundsPerMinute > 0"), *Def.Id), Def.RoundsPerMinute > 0.f);
		TestTrue(FString::Printf(TEXT("%s: Magazine > 0"), *Def.Id), Def.Magazine > 0);
		TestTrue(FString::Printf(TEXT("%s: Reserve >= -1"), *Def.Id), Def.Reserve >= -1);
		TestTrue(FString::Printf(TEXT("%s: ReloadSeconds > 0"), *Def.Id), Def.ReloadSeconds > 0.f);
		TestTrue(FString::Printf(TEXT("%s: ReloadInsertAt in (0, 1]"), *Def.Id), Def.ReloadInsertAt > 0.f && Def.ReloadInsertAt <= 1.f);
		TestTrue(FString::Printf(TEXT("%s: WeakspotMultiplier >= 1"), *Def.Id), Def.WeakspotMultiplier >= 1.f);
		TestTrue(FString::Printf(TEXT("%s: RangeMeters > 0"), *Def.Id), Def.RangeMeters > 0.f);
		TestTrue(FString::Printf(TEXT("%s: SpreadHipDegrees >= 0"), *Def.Id), Def.SpreadHipDegrees >= 0.f);
		TestTrue(FString::Printf(TEXT("%s: SpreadAimDegrees in [0, SpreadHipDegrees]"), *Def.Id),
			Def.SpreadAimDegrees >= 0.f && Def.SpreadAimDegrees <= Def.SpreadHipDegrees);
		TestTrue(FString::Printf(TEXT("%s: Knockback >= 0"), *Def.Id), Def.Knockback >= 0.f);
		TestTrue(FString::Printf(TEXT("%s: RecoilPitch non-empty"), *Def.Id), Def.RecoilPitch.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s: RecoilYaw non-empty"), *Def.Id), Def.RecoilYaw.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s: RecoilRecovery in [0, 1]"), *Def.Id), Def.RecoilRecovery >= 0.f && Def.RecoilRecovery <= 1.f);
		TestFalse(FString::Printf(TEXT("%s: Sound non-empty"), *Def.Id), Def.Sound.IsEmpty());

		const FString SoundPath = FPaths::ProjectContentDir() / TEXT("Sounds") / (Def.Sound + TEXT(".wav"));
		TestTrue(FString::Printf(TEXT("%s: sound file exists (%s)"), *Def.Id, *Def.Sound), IFileManager::Get().FileExists(*SoundPath));
	}

	TestTrue(TEXT("weapons.json defines assault_rifle"), WeaponIds.Contains(TEXT("assault_rifle")));
	TestTrue(TEXT("weapons.json defines service_pistol"), WeaponIds.Contains(TEXT("service_pistol")));

	FString EnemiesText, EnemiesPath;
	if (!TestTrue(TEXT("enemies.json can be read"), LoadJsonText(TEXT("enemies.json"), EnemiesText, EnemiesPath)))
	{
		return false;
	}

	FOutpostEnemyFile EnemyFile;
	FString EnemiesError;
	const bool bEnemiesParsed = StrictParseRejectingNullAndUnknown(EnemiesText, EnemyFile, EnemiesError);
	if (!TestTrue(
		FString::Printf(TEXT("enemies.json strictly parses with no nulls or unknown keys (%s)"), *EnemiesError),
		bEnemiesParsed))
	{
		return false;
	}

	TestTrue(TEXT("enemies.json contains at least one enemy"), EnemyFile.Enemies.Num() > 0);

	TSet<FString> EnemyIds;
	for (const FOutpostEnemyDef& Def : EnemyFile.Enemies)
	{
		TestFalse(FString::Printf(TEXT("Enemy has non-empty Id (%s)"), *Def.Name), Def.Id.IsEmpty());
		TestFalse(FString::Printf(TEXT("Enemy %s has non-empty Name"), *Def.Id), Def.Name.IsEmpty());
		TestFalse(FString::Printf(TEXT("Enemy Id %s is unique"), *Def.Id), EnemyIds.Contains(Def.Id));
		EnemyIds.Add(Def.Id);

		TestTrue(FString::Printf(TEXT("%s: Health > 0"), *Def.Id), Def.Health > 0.f);
		TestTrue(FString::Printf(TEXT("%s: Scale > 0"), *Def.Id), Def.Scale > 0.f);
		TestTrue(FString::Printf(TEXT("%s: Speed > 0"), *Def.Id), Def.Speed > 0.f);
		TestTrue(FString::Printf(TEXT("%s: AttackDamage > 0"), *Def.Id), Def.AttackDamage > 0.f);
		TestTrue(FString::Printf(TEXT("%s: AttackRange > 0"), *Def.Id), Def.AttackRange > 0.f);
		TestTrue(FString::Printf(TEXT("%s: AttackWindup > 0"), *Def.Id), Def.AttackWindup > 0.f);
		TestTrue(FString::Printf(TEXT("%s: AttackInterval >= AttackWindup"), *Def.Id), Def.AttackInterval >= Def.AttackWindup);
		TestTrue(FString::Printf(TEXT("%s: PlateColor has 3 values in [0, 1]"), *Def.Id), CheckColorRgb(Def.PlateColor));
		TestTrue(FString::Printf(TEXT("%s: FleshColor has 3 values in [0, 1]"), *Def.Id), CheckColorRgb(Def.FleshColor));
		TestTrue(FString::Printf(TEXT("%s: CorpseSeconds > 0"), *Def.Id), Def.CorpseSeconds > 0.f);
	}

	TestTrue(TEXT("enemies.json defines runner"), EnemyIds.Contains(TEXT("runner")));
	TestTrue(TEXT("wave.alive > 0"), EnemyFile.Wave.Alive > 0);
	TestTrue(TEXT("wave.respawnSeconds > 0"), EnemyFile.Wave.RespawnSeconds > 0.f);
	TestTrue(TEXT("wave.oldEvery >= 0"), EnemyFile.Wave.OldEvery >= 0);

	// Negative checks: strict parser must explicitly reject null fields and unknown keys.
	{
		FOutpostWaveDef BadWave;
		FString BadErr;
		TestFalse(TEXT("Strict parser rejects null value"),
			StrictParseRejectingNullAndUnknown(TEXT("{\"alive\": null, \"respawnSeconds\": 1.5, \"oldEvery\": 7}"), BadWave, BadErr));
		TestFalse(TEXT("Strict parser rejects unknown key"),
			StrictParseRejectingNullAndUnknown(TEXT("{\"alive\": 10, \"respawnSeconds\": 1.5, \"oldEvery\": 7, \"typoKey\": 1}"), BadWave, BadErr));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostGrayboxJsonTest,
	"Outpost.Data.GrayboxJson",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostGrayboxJsonTest::RunTest(const FString& Parameters)
{
	FString GrayboxText, GrayboxPath;
	if (!TestTrue(TEXT("graybox.json can be read"), LoadJsonText(TEXT("graybox.json"), GrayboxText, GrayboxPath)))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(GrayboxText);
	if (!TestTrue(TEXT("graybox.json parses as JSON object"), FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid()))
	{
		return false;
	}

	FString UnitsStr;
	TestTrue(TEXT("graybox.json has non-empty units"), Root->TryGetStringField(TEXT("units"), UnitsStr) && !UnitsStr.IsEmpty());

	const TSharedPtr<FJsonObject>* OutsideObj = nullptr;
	const TSharedPtr<FJsonObject>* LiftObj = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* BoxesArr = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* MarkersArr = nullptr;

	if (!TestTrue(TEXT("graybox.json has outside object"), Root->TryGetObjectField(TEXT("outside"), OutsideObj) && OutsideObj && OutsideObj->IsValid())
		|| !TestTrue(TEXT("graybox.json has lift object"), Root->TryGetObjectField(TEXT("lift"), LiftObj) && LiftObj && LiftObj->IsValid())
		|| !TestTrue(TEXT("graybox.json has non-empty boxes array"), Root->TryGetArrayField(TEXT("boxes"), BoxesArr) && BoxesArr && BoxesArr->Num() > 0)
		|| !TestTrue(TEXT("graybox.json has non-empty markers array"), Root->TryGetArrayField(TEXT("markers"), MarkersArr) && MarkersArr && MarkersArr->Num() > 0))
	{
		return false;
	}

	static const TSet<FString> KnownKinds = {
		TEXT("floor"), TEXT("wall"), TEXT("ceiling"), TEXT("ramp"),
		TEXT("cover"), TEXT("door"), TEXT("rail"), TEXT("machine"), TEXT("egg")
	};

	TSet<FString> ZonesPresent;
	for (int32 i = 0; i < BoxesArr->Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* BoxObj = nullptr;
		if (!TestTrue(FString::Printf(TEXT("boxes[%d] is an object"), i), (*BoxesArr)[i].IsValid() && (*BoxesArr)[i]->TryGetObject(BoxObj) && BoxObj && BoxObj->IsValid()))
		{
			continue;
		}
		FString ZoneStr, KindStr;
		float YawVal = 0.f, PitchVal = 0.f;
		TestTrue(FString::Printf(TEXT("boxes[%d] has zone"), i), (*BoxObj)->TryGetStringField(TEXT("zone"), ZoneStr) && !ZoneStr.IsEmpty());
		TestTrue(FString::Printf(TEXT("boxes[%d] has known kind"), i), (*BoxObj)->TryGetStringField(TEXT("kind"), KindStr) && KnownKinds.Contains(KindStr));
		TestTrue(FString::Printf(TEXT("boxes[%d] has valid center"), i), CheckJsonVec3(*BoxObj, TEXT("center"), false));
		TestTrue(FString::Printf(TEXT("boxes[%d] has positive size"), i), CheckJsonVec3(*BoxObj, TEXT("size"), true));
		TestTrue(FString::Printf(TEXT("boxes[%d] has finite yaw"), i), (*BoxObj)->TryGetNumberField(TEXT("yaw"), YawVal) && FMath::IsFinite(YawVal));
		TestTrue(FString::Printf(TEXT("boxes[%d] has finite pitch"), i), (*BoxObj)->TryGetNumberField(TEXT("pitch"), PitchVal) && FMath::IsFinite(PitchVal));
		ZonesPresent.Add(ZoneStr);
	}

	TArray<FString> ArrivalOpen, OpenAfterH2, OuterGates, MovingZones, OpenAtBottom, OpenAtTop;
	FString RoofGate, LiftActivate;
	TestTrue(TEXT("outside.arrivalOpen is string array"), (*OutsideObj)->TryGetStringArrayField(TEXT("arrivalOpen"), ArrivalOpen));
	TestTrue(TEXT("outside.openAfterH2 is string array"), (*OutsideObj)->TryGetStringArrayField(TEXT("openAfterH2"), OpenAfterH2));
	TestTrue(TEXT("outside.outerGates is string array"), (*OutsideObj)->TryGetStringArrayField(TEXT("outerGates"), OuterGates));
	TestTrue(TEXT("outside.roofGate is non-empty"), (*OutsideObj)->TryGetStringField(TEXT("roofGate"), RoofGate) && !RoofGate.IsEmpty());
	TestTrue(TEXT("lift.activate is non-empty"), (*LiftObj)->TryGetStringField(TEXT("activate"), LiftActivate) && !LiftActivate.IsEmpty());
	TestTrue(TEXT("lift.movingZones is string array"), (*LiftObj)->TryGetStringArrayField(TEXT("movingZones"), MovingZones));
	TestTrue(TEXT("lift.openAtBottom is string array"), (*LiftObj)->TryGetStringArrayField(TEXT("openAtBottom"), OpenAtBottom));
	TestTrue(TEXT("lift.openAtTop is string array"), (*LiftObj)->TryGetStringArrayField(TEXT("openAtTop"), OpenAtTop));

	auto CheckZonesExist = [this, &ZonesPresent](const TCHAR* Source, const TArray<FString>& List)
	{
		for (const FString& Zone : List)
		{
			TestTrue(FString::Printf(TEXT("%s references existing zone '%s'"), Source, *Zone), ZonesPresent.Contains(Zone));
		}
	};
	CheckZonesExist(TEXT("outside.arrivalOpen"), ArrivalOpen);
	CheckZonesExist(TEXT("outside.openAfterH2"), OpenAfterH2);
	CheckZonesExist(TEXT("outside.outerGates"), OuterGates);
	TestTrue(TEXT("outside.roofGate exists in boxes"), ZonesPresent.Contains(RoofGate));
	CheckZonesExist(TEXT("lift.movingZones"), MovingZones);
	CheckZonesExist(TEXT("lift.openAtBottom"), OpenAtBottom);
	CheckZonesExist(TEXT("lift.openAtTop"), OpenAtTop);

	int32 PlayerCount = 0, EnemyCount = 0, LightCount = 0;
	bool bHasSoftLanding = false;
	for (int32 i = 0; i < MarkersArr->Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* MarkerObj = nullptr;
		if (!TestTrue(FString::Printf(TEXT("markers[%d] is an object"), i), (*MarkersArr)[i].IsValid() && (*MarkersArr)[i]->TryGetObject(MarkerObj) && MarkerObj && MarkerObj->IsValid()))
		{
			continue;
		}
		FString MarkerKind, MarkerName;
		TestTrue(FString::Printf(TEXT("markers[%d] has kind"), i), (*MarkerObj)->TryGetStringField(TEXT("kind"), MarkerKind) && !MarkerKind.IsEmpty());
		TestTrue(FString::Printf(TEXT("markers[%d] has name"), i), (*MarkerObj)->TryGetStringField(TEXT("name"), MarkerName) && !MarkerName.IsEmpty());
		TestTrue(FString::Printf(TEXT("markers[%d] has valid pos"), i), CheckJsonVec3(*MarkerObj, TEXT("pos"), false));
		if ((*MarkerObj)->HasField(TEXT("yaw")))
		{
			float OptionalYaw = 0.f;
			TestTrue(FString::Printf(TEXT("markers[%d] (%s) has finite optional yaw"), i, *MarkerName),
				(*MarkerObj)->TryGetNumberField(TEXT("yaw"), OptionalYaw) && FMath::IsFinite(OptionalYaw));
		}

		if (MarkerKind.Equals(TEXT("player"), ESearchCase::IgnoreCase))
		{
			PlayerCount++;
			float YawVal = 0.f;
			TestTrue(FString::Printf(TEXT("player marker '%s' has yaw"), *MarkerName), (*MarkerObj)->TryGetNumberField(TEXT("yaw"), YawVal) && FMath::IsFinite(YawVal));
			if (MarkerName.Equals(TEXT("Soft Landing"), ESearchCase::IgnoreCase))
			{
				bHasSoftLanding = true;
			}
		}
		else if (MarkerKind.Equals(TEXT("enemy"), ESearchCase::IgnoreCase))
		{
			EnemyCount++;
		}
		else if (MarkerKind.Equals(TEXT("light"), ESearchCase::IgnoreCase))
		{
			LightCount++;
		}
	}

	TestTrue(TEXT("graybox.json has at least one player spawn"), PlayerCount > 0);
	TestTrue(TEXT("graybox.json has Soft Landing player spawn"), bHasSoftLanding);
	TestTrue(TEXT("graybox.json has enemy spawns"), EnemyCount > 0);
	TestTrue(TEXT("graybox.json has light markers"), LightCount > 0);

	return !HasAnyErrors();
}

#endif
