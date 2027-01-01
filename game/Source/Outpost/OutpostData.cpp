#include "OutpostData.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	template <typename T>
	void LoadFile(const TCHAR* Name, T& Out)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / Name;
		FString Text;
		// A missing or broken data file must stop the run, otherwise the game starts with made-up values.
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonObjectConverter::JsonObjectStringToUStruct(Text, &Out))
		{
			UE_LOG(LogTemp, Fatal, TEXT("Cannot read game data: %s"), *Path);
		}
	}
}

void UOutpostData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadFile(TEXT("weapons.json"), WeaponFile);
	LoadFile(TEXT("enemies.json"), EnemyFile);
	LoadFile(TEXT("attacks.json"), AttackFile);
	LoadFile(TEXT("bosses.json"), BossFile);
	checkf(WeaponFile.Weapons.Num() > 0 && WeaponFile.Sights.Num() > 0 && EnemyFile.Enemies.Num() > 0
		&& AttackFile.Attacks.Num() > 0 && BossFile.Bosses.Num() > 0,
		TEXT("weapons.json, enemies.json, attacks.json or bosses.json is empty"));
}

const FOutpostAttackDef* UOutpostData::FindAttack(const FString& AttackId) const
{
	return AttackFile.Attacks.FindByPredicate([&AttackId](const FOutpostAttackDef& Def)
	{
		return Def.Id.Equals(AttackId, ESearchCase::IgnoreCase);
	});
}

const FOutpostBossDef* UOutpostData::FindBossById(const FString& BossId) const
{
	const int32 Index = FindBossIndexById(BossId);
	return BossFile.Bosses.IsValidIndex(Index) ? &BossFile.Bosses[Index] : nullptr;
}

int32 UOutpostData::FindBossIndexById(const FString& BossId) const
{
	return BossFile.Bosses.IndexOfByPredicate([&BossId](const FOutpostBossDef& Def)
	{
		return Def.Id.Equals(BossId, ESearchCase::IgnoreCase);
	});
}

int32 UOutpostData::FindBossIndexByQuestTag(FName QuestTag) const
{
	if (QuestTag.IsNone())
	{
		return INDEX_NONE;
	}
	const FString TagStr = QuestTag.ToString();
	return BossFile.Bosses.IndexOfByPredicate([&TagStr](const FOutpostBossDef& Def)
	{
		return !Def.QuestTag.IsEmpty() && Def.QuestTag.Equals(TagStr, ESearchCase::IgnoreCase);
	});
}

int32 UOutpostData::FindEnemyIndex(const FString& EnemyId) const
{
	return EnemyFile.Enemies.IndexOfByPredicate([&EnemyId](const FOutpostEnemyDef& Def)
	{
		return Def.Id.Equals(EnemyId, ESearchCase::IgnoreCase);
	});
}

const UOutpostData* UOutpostData::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UOutpostData>() : nullptr;
}

const UOutpostData& UOutpostData::Get(const UObject* WorldContext)
{
	const UOutpostData* Data = Find(WorldContext);
	checkf(Data != nullptr, TEXT("UOutpostData::Get requires a valid WorldContext with an initialized GameInstance"));
	return *Data;
}
