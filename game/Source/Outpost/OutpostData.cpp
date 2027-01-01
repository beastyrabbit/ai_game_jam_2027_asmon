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
	checkf(WeaponFile.Weapons.Num() > 0 && WeaponFile.Sights.Num() > 0 && EnemyFile.Enemies.Num() > 0, TEXT("weapons.json or enemies.json is empty"));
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
