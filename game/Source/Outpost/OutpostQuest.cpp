#include "OutpostQuest.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostArena.h"
#include "OutpostAudio.h"
#include "OutpostBoss.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostDroneData.h"
#include "OutpostEnemy.h"
#include "OutpostEvents.h"
#include "OutpostGameMode.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostInventory.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostQuestController.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	static TAutoConsoleVariable<int32> CVarClockGroundFallback(
		TEXT("outpost.ClockGroundFallback"),
		0,
		TEXT("Review a736475 Finding 6: enables ground fallback interact at ladder base (0 = off, ladder & upper walkway required; 1 = fallback active)."),
		ECVF_Default);

	bool GGroundFallbackInteractOverride = false;
	bool GHasGroundFallbackInteractOverride = false;

	/** Resolves a pre-registered GameplayTag from Config/DefaultGameplayTags.ini without calling AddNativeGameplayTag at runtime. */
	FGameplayTag ResolveRegisteredGameplayTag(const FString& TagStr)
	{
		if (TagStr.IsEmpty())
		{
			return FGameplayTag();
		}
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
		if (!Tag.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: GameplayTag '%s' is not registered in Config/DefaultGameplayTags.ini"), *TagStr);
		}
		return Tag;
	}

	bool ReadJsonVec3(const TArray<TSharedPtr<FJsonValue>>& Arr, FVector& Out)
	{
		if (Arr.Num() != 3)
		{
			return false;
		}
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!Arr[0].IsValid() || !Arr[1].IsValid() || !Arr[2].IsValid()
			|| !Arr[0]->TryGetNumber(X) || !Arr[1]->TryGetNumber(Y) || !Arr[2]->TryGetNumber(Z)
			|| !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Z))
		{
			return false;
		}
		Out = FVector(X, Y, Z);
		return true;
	}

	bool ReadJsonVec3Field(const FJsonObject& Obj, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		return Obj.TryGetArrayField(Field, Arr) && Arr && ReadJsonVec3(*Arr, Out);
	}

	bool ReadJsonColorField(const FJsonObject& Obj, const TCHAR* Field, FLinearColor& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr || (Arr->Num() != 3 && Arr->Num() != 4))
		{
			return false;
		}
		double R = 1.0, G = 1.0, B = 1.0, A = 1.0;
		if (!(*Arr)[0]->TryGetNumber(R) || !(*Arr)[1]->TryGetNumber(G) || !(*Arr)[2]->TryGetNumber(B))
		{
			return false;
		}
		if (Arr->Num() == 4)
		{
			(*Arr)[3]->TryGetNumber(A);
		}
		Out = FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(A));
		return true;
	}

	bool ReadJsonNameArray(const FJsonObject& Obj, const TCHAR* Field, TArray<FName>& Out)
	{
		TArray<FString> Strings;
		if (!Obj.TryGetStringArrayField(Field, Strings))
		{
			return false;
		}
		Out.Reset(Strings.Num());
		for (const FString& Value : Strings)
		{
			if (!Value.IsEmpty())
			{
				Out.Add(FName(*Value));
			}
		}
		return true;
	}

	bool ParseObjectiveType(const FString& Str, EOutpostObjectiveType& OutType)
	{
		if (Str.Equals(TEXT("reach_location"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::ReachLocation; return true; }
		if (Str.Equals(TEXT("interact"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::Interact; return true; }
		if (Str.Equals(TEXT("defeat_enemies"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::DefeatEnemies; return true; }
		if (Str.Equals(TEXT("collect_and_install"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::CollectAndInstall; return true; }
		if (Str.Equals(TEXT("survive_time"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::SurviveTime; return true; }
		if (Str.Equals(TEXT("talk_to"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::TalkTo; return true; }
		if (Str.Equals(TEXT("branch_choice"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::BranchChoice; return true; }
		if (Str.Equals(TEXT("shooting_range"), ESearchCase::IgnoreCase)) { OutType = EOutpostObjectiveType::ShootingRange; return true; }
		return false;
	}

	bool ParseEffectType(const FString& Str, EOutpostEffectType& OutType)
	{
		if (Str.Equals(TEXT("set_gate"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::SetGate; return true; }
		if (Str.Equals(TEXT("set_courtyard_state"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::SetCourtyardState; return true; }
		if (Str.Equals(TEXT("set_scene_switch"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::SetSceneSwitch; return true; }
		if (Str.Equals(TEXT("trigger_event"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::TriggerEvent; return true; }
		if (Str.Equals(TEXT("core_world_event"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::CoreWorldEvent; return true; }
		if (Str.Equals(TEXT("spawn_enemies"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::SpawnEnemies; return true; }
		if (Str.Equals(TEXT("trigger_dialog"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::TriggerDialog; return true; }
		if (Str.Equals(TEXT("trigger_light"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::TriggerLight; return true; }
		if (Str.Equals(TEXT("trigger_sound"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::TriggerSound; return true; }
		if (Str.Equals(TEXT("start_wave"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::StartWave; return true; }
		if (Str.Equals(TEXT("resume_wave"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::ResumeWave; return true; }
		if (Str.Equals(TEXT("add_world_tag"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::AddWorldTag; return true; }
		if (Str.Equals(TEXT("add_player_tag"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::AddPlayerTag; return true; }
		if (Str.Equals(TEXT("grant_item"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::GrantItem; return true; }
		if (Str.Equals(TEXT("grant_weapon_soul"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::GrantWeaponSoul; return true; }
		if (Str.Equals(TEXT("start_quest"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::StartQuest; return true; }
		if (Str.Equals(TEXT("show_ending"), ESearchCase::IgnoreCase)) { OutType = EOutpostEffectType::ShowEnding; return true; }
		return false;
	}

	bool ParseEffectsArray(const FJsonObject& Parent, const TCHAR* Field, TArray<FOutpostQuestEffectDef>& OutEffects, FString* OutError)
	{
		OutEffects.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Parent.TryGetArrayField(Field, Arr) || !Arr)
		{
			return true; // Optional array
		}
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*Arr)[i].IsValid() || !(*Arr)[i]->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				if (OutError) *OutError = FString::Printf(TEXT("%s[%d] is not an object"), Field, i);
				return false;
			}
			FString TypeStr;
			FOutpostQuestEffectDef Eff;
			if (!(*Obj)->TryGetStringField(TEXT("type"), TypeStr) || !ParseEffectType(TypeStr, Eff.Type))
			{
				if (OutError) *OutError = FString::Printf(TEXT("%s[%d] has invalid effect type '%s'"), Field, i, *TypeStr);
				return false;
			}
			(*Obj)->TryGetStringField(TEXT("target"), Eff.Target);
			(*Obj)->TryGetBoolField(TEXT("boolValue"), Eff.bBoolValue);
			(*Obj)->TryGetBoolField(TEXT("persist"), Eff.bPersist);
			(*Obj)->TryGetBoolField(TEXT("radio"), Eff.bRadioOverride);
			(*Obj)->TryGetBoolField(TEXT("equip"), Eff.bAutoEquip);
			(*Obj)->TryGetStringField(TEXT("sight"), Eff.SightDefId);
			FString WaitLineStr;
			if ((*Obj)->TryGetStringField(TEXT("waitForDialogLineId"), WaitLineStr) && !WaitLineStr.IsEmpty())
			{
				Eff.WaitForDialogLineId = FName(*WaitLineStr);
			}
			double Num = 0.0;
			if ((*Obj)->TryGetNumberField(TEXT("intValue"), Num)) Eff.IntValue = FMath::RoundToInt(Num);
			if ((*Obj)->TryGetNumberField(TEXT("perExtraPlayer"), Num)) Eff.PerExtraPlayer = FMath::RoundToInt(Num);
			if ((*Obj)->TryGetNumberField(TEXT("floatValue"), Num)) Eff.FloatValue = static_cast<float>(Num);
			(*Obj)->TryGetStringField(TEXT("markerName"), Eff.MarkerName);
			Eff.bHasLocation = ReadJsonVec3Field(**Obj, TEXT("location"), Eff.Location);
			Eff.bHasColor = ReadJsonColorField(**Obj, TEXT("color"), Eff.Color);
			(*Obj)->TryGetStringField(TEXT("labelEn"), Eff.LabelEn);
			(*Obj)->TryGetStringField(TEXT("labelDe"), Eff.LabelDe);
			(*Obj)->TryGetStringField(TEXT("enemyId"), Eff.EnemyId);
			(*Obj)->TryGetStringField(TEXT("enemyTag"), Eff.EnemyTag);
			if ((*Obj)->TryGetNumberField(TEXT("spreadRadiusCm"), Num)) Eff.SpreadRadiusCm = static_cast<float>(Num);
			(*Obj)->TryGetStringField(TEXT("overrideName"), Eff.OverrideName);
			if ((*Obj)->TryGetNumberField(TEXT("overrideHealth"), Num)) Eff.OverrideHealth = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("overrideScale"), Num)) Eff.OverrideScale = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("overrideSpeed"), Num)) Eff.OverrideSpeed = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("overrideAttackDamage"), Num)) Eff.OverrideAttackDamage = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("overrideAttackRange"), Num)) Eff.OverrideAttackRange = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("soulValue"), Num)) Eff.SoulValue = FMath::Max(1, FMath::RoundToInt(Num));
			(*Obj)->TryGetBoolField(TEXT("eliteBackShield"), Eff.bEliteBackShield);
			(*Obj)->TryGetBoolField(TEXT("eliteHighPitchTelegraph"), Eff.bEliteHighPitchTelegraph);
			if ((*Obj)->TryGetNumberField(TEXT("eliteReviveSeconds"), Num)) Eff.EliteReviveSeconds = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("eliteReviveCooldown"), Num)) Eff.EliteReviveCooldown = static_cast<float>(Num);
			if ((*Obj)->TryGetNumberField(TEXT("eliteMaxFleeCount"), Num)) Eff.EliteMaxFleeCount = FMath::Max(0, FMath::RoundToInt(Num));
			(*Obj)->TryGetBoolField(TEXT("suppressLootAndSoul"), Eff.bSuppressLootAndSoul);
			(*Obj)->TryGetBoolField(TEXT("suppressLootAndSoulOnRepeat"), Eff.bSuppressLootAndSoulOnRepeat);
			Eff.bHasGoalLocation = ReadJsonVec3Field(**Obj, TEXT("goalLocation"), Eff.GoalLocation);
			OutEffects.Add(MoveTemp(Eff));
		}
		return true;
	}

	bool IsQuestOwnedSaveFlag(FName Flag)
	{
		const FString S = Flag.ToString();
		return S.StartsWith(TEXT("ObjDone:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("Part:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("Prox:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("WorldTag:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("PlayerTag:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("Track:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("CoreEvent:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("SupplyClaim:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("EndingReached:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("EndingSeen:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("EndingPending:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("GrantedItem:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("PendingGrant:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("ActiveQuest:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("BranchChoice:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("RepeatSuppressed:"), ESearchCase::IgnoreCase);
	}

	bool IsQuestOwnedSaveCounter(FName CounterKey)
	{
		const FString S = CounterKey.ToString();
		return S.StartsWith(TEXT("ObjCount:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("QuestDoneCount:"), ESearchCase::IgnoreCase)
			|| S.StartsWith(TEXT("RangeBest:"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("PlaytimeSec"), ESearchCase::IgnoreCase)
			|| S.Equals(TEXT("PendingEndingElapsedMs"), ESearchCase::IgnoreCase);
	}

	FString GetPrimaryPlayerKeyInWorld(const UWorld* World)
	{
		if (!World)
		{
			return TEXT("local");
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				return UOutpostQuestSubsystem::ResolvePlayerKey(PC);
			}
		}
		return TEXT("local");
	}

	AOutpostCharacter* FindCharacterForPlayerKey(const UWorld* World, const FString& PlayerKey)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
		{
			if (UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(*It).Equals(PlayerKey, ESearchCase::IgnoreCase))
			{
				return *It;
			}
		}
		return nullptr;
	}

	void CmdQuestStatus(const TArray<FString>& Args, UWorld* World)
	{
		const UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World);
		if (!Sys)
		{
			return;
		}
		const FString PlayerKey = Args.Num() > 0 ? Args[0] : GetPrimaryPlayerKeyInWorld(World);
		TArray<FName> ActiveIds, CompletedIds;
		Sys->GetActiveQuestIdsForPlayer(PlayerKey, ActiveIds);
		Sys->GetCompletedQuestIdsForPlayer(PlayerKey, CompletedIds);

		FOutpostReplicatedQuestSummary Summary;
		const bool bHasSummary = Sys->GetPlayerSummary(PlayerKey, Summary);
		const FOutpostReplicatedWaveState& Wave = Sys->GetWaveState();
		UE_LOG(LogTemp, Display, TEXT("outpost.QuestStatus [%s] party=%d active=%d completed=%d courtyard=%d waveActive=%d stage=%d/%d ended=%d"),
			*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey),
			Sys->GetPlayerParty(PlayerKey),
			ActiveIds.Num(),
			CompletedIds.Num(),
			static_cast<int32>(AOutpostScene::GetCourtyardState(World)),
			Wave.bActive ? 1 : 0,
			Wave.CurrentStageIndex,
			Wave.TotalStages,
			Sys->GetEndingState().bEnded ? 1 : 0);

		for (FName Id : ActiveIds)
		{
			UE_LOG(LogTemp, Display, TEXT("  Active: %s"), *Id.ToString());
		}
		if (bHasSummary && !Summary.PrimaryQuestId.IsNone())
		{
			UE_LOG(LogTemp, Display, TEXT("  Objective: [%s / %s] %s (%d/%d) @ (%.0f, %.0f, %.0f)"),
				*Summary.PrimaryQuestId.ToString(),
				*Summary.PrimaryObjectiveId.ToString(),
				*Summary.ObjectiveLabelEn,
				Summary.ProgressCurrent,
				Summary.ProgressRequired,
				Summary.TargetLocation.X, Summary.TargetLocation.Y, Summary.TargetLocation.Z);
		}
	}

	void CmdQuestJump(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestJump must be executed on the server"));
			return;
		}
		UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World);
		const UOutpostQuestData* Data = UOutpostQuestData::Find(World);
		if (!Sys || !Data || !Data->IsLoaded())
		{
			return;
		}
		if (Args.IsEmpty() || Args[0].Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			for (const FOutpostQuestDef& Q : Data->Quests())
			{
				UE_LOG(LogTemp, Display, TEXT("  outpost.QuestJump %s  (%s / %s)"), *Q.Id.ToString(), *Q.TitleEn, *Q.TitleDe);
			}
			return;
		}
		const FName TargetId(*Args[0]);
		const bool bTeleport = !(Args.Num() >= 2 && Args[1].Equals(TEXT("notp"), ESearchCase::IgnoreCase));
		const FString PlayerKey = GetPrimaryPlayerKeyInWorld(World);
		if (Sys->JumpToQuest(TargetId, PlayerKey, bTeleport))
		{
			UE_LOG(LogTemp, Display, TEXT("outpost.QuestJump: jumped '%s' to '%s'"),
				*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), *TargetId.ToString());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestJump: unknown quest '%s' (use 'outpost.QuestJump list')"), *Args[0]);
		}
	}

	void CmdQuestComplete(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestComplete must be executed on the server"));
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			const FString PlayerKey = Args.Num() > 0 ? Args[0] : GetPrimaryPlayerKeyInWorld(World);
			const bool bOk = Sys->CompleteCurrentObjectiveForPlayer(PlayerKey);
			UE_LOG(LogTemp, Display, TEXT("outpost.QuestComplete [%s]: %s"),
				*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), bOk ? TEXT("progressed") : TEXT("nothing active"));
		}
	}

	void CmdQuestReset(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.QuestReset must be executed on the server"));
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			Sys->ResetAllProgress();
			UE_LOG(LogTemp, Display, TEXT("outpost.QuestReset: all quest progress reset"));
		}
	}

	void CmdInteract(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Interact must be executed on the server"));
			return;
		}
		UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World);
		if (!Sys)
		{
			return;
		}
		const FName Tag = Args.Num() > 0 ? FName(*Args[0]) : NAME_None;
		const FString PlayerKey = GetPrimaryPlayerKeyInWorld(World);
		AOutpostCharacter* Char = FindCharacterForPlayerKey(World, PlayerKey);
		const bool bOk = Char
			? Sys->NotifyPlayerInteract(Char, Tag)
			: Sys->NotifyPlayerInteractByKey(PlayerKey, FVector::ZeroVector, Tag);
		UE_LOG(LogTemp, Display, TEXT("outpost.Interact [%s]: %s"),
			*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), bOk ? TEXT("ok") : TEXT("no matching target in range"));
	}

	void CmdWaveFail(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			const bool bOk = Sys->ForceFailActiveWave();
			UE_LOG(LogTemp, Display, TEXT("outpost.WaveFail: %s"), bOk ? TEXT("wave failed, retry scheduled") : TEXT("no active wave"));
		}
	}

	void CmdParty(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client || Args.IsEmpty())
		{
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			const int32 PartyId = FCString::Atoi(*Args[0]);
			const FString PlayerKey = Args.Num() >= 2 ? Args[1] : GetPrimaryPlayerKeyInWorld(World);
			Sys->SetPlayerParty(PlayerKey, PartyId);
			UE_LOG(LogTemp, Display, TEXT("outpost.Party: '%s' -> party %d"),
				*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), PartyId);
		}
	}

	void CmdQuestTrack(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client || Args.IsEmpty())
		{
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			const FString PlayerKey = GetPrimaryPlayerKeyInWorld(World);
			const FName EntryId(*Args[0]);
			const bool bTrack = !(Args.Num() >= 2 && (Args[1].Equals(TEXT("off"), ESearchCase::IgnoreCase) || Args[1] == TEXT("0")));
			FName Evicted = NAME_None;
			const bool bOk = Sys->RequestSetQuestTracked(PlayerKey, EntryId, bTrack, &Evicted);
			UE_LOG(LogTemp, Display, TEXT("outpost.QuestTrack [%s] %s -> %s (ok=%d, evicted=%s)"),
				*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), *EntryId.ToString(), bTrack ? TEXT("on") : TEXT("off"), bOk ? 1 : 0, *Evicted.ToString());
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandQuestStatus(
		TEXT("outpost.QuestStatus"),
		TEXT("Prints active and completed quests, active objective, courtyard and wave state"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestStatus));

	FAutoConsoleCommandWithWorldAndArgs CommandQuestJump(
		TEXT("outpost.QuestJump"),
		TEXT("Jumps to any quest from quests.json on the server: outpost.QuestJump <list|QuestId> [notp]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestJump));

	FAutoConsoleCommandWithWorldAndArgs CommandQuestComplete(
		TEXT("outpost.QuestComplete"),
		TEXT("Completes the player's current quest objective on the server"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestComplete));

	FAutoConsoleCommandWithWorldAndArgs CommandQuestReset(
		TEXT("outpost.QuestReset"),
		TEXT("Resets all quest, wave, gate and dialog state to arrival defaults"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestReset));

	FAutoConsoleCommandWithWorldAndArgs CommandInteract(
		TEXT("outpost.Interact"),
		TEXT("Triggers quest interaction/pickup/talk near the player: outpost.Interact [InteractTag]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdInteract));

	FAutoConsoleCommandWithWorldAndArgs CommandWaveFail(
		TEXT("outpost.WaveFail"),
		TEXT("Forces the active wave to fail so retry flow can be tested immediately"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdWaveFail));

	FAutoConsoleCommandWithWorldAndArgs CommandParty(
		TEXT("outpost.Party"),
		TEXT("Assigns a player to a multiplayer party id: outpost.Party <PartyId> [PlayerKey]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdParty));

	void CmdCoreEvent(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client || Args.IsEmpty())
		{
			return;
		}
		if (UOutpostQuestSubsystem* Sys = UOutpostQuestSubsystem::Find(World))
		{
			const bool bInstant = Args.Num() >= 2 && Args[1].Equals(TEXT("instant"), ESearchCase::IgnoreCase);
			const bool bOk = Sys->TriggerCoreWorldEvent(FName(*Args[0]), bInstant);
			UE_LOG(LogTemp, Display, TEXT("outpost.CoreEvent %s (instant=%d) -> %d"), *Args[0], bInstant ? 1 : 0, bOk ? 1 : 0);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandQuestTrack(
		TEXT("outpost.QuestTrack"),
		TEXT("Tracks or untracks a quest/group in the Questbook (max 3): outpost.QuestTrack <EntryId> [on|off]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdQuestTrack));

	FAutoConsoleCommandWithWorldAndArgs CommandCoreEvent(
		TEXT("outpost.CoreEvent"),
		TEXT("Triggers any named K1 core world event on the server: outpost.CoreEvent <EventName> [instant]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdCoreEvent));

	bool ParseTargetKindString(const FString& Str, EOutpostQuestTargetKind& OutKind)
	{
		if (Str.IsEmpty() || Str.Equals(TEXT("point"), ESearchCase::IgnoreCase))
		{
			OutKind = EOutpostQuestTargetKind::Point;
			return true;
		}
		if (Str.Equals(TEXT("search_circle"), ESearchCase::IgnoreCase))
		{
			OutKind = EOutpostQuestTargetKind::SearchCircle;
			return true;
		}
		return false;
	}
}

bool OutpostQuestRules::ParseQuestFile(const FString& FilePath, FOutpostQuestFile& OutFile, FString* OutError)
{
	OutFile = FOutpostQuestFile();
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Cannot read quest file: %s"), *FilePath);
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) *OutError = FString::Printf(TEXT("Invalid JSON in quest file: %s"), *FilePath);
		return false;
	}

	double Num = 0.0;
	if (Root->TryGetNumberField(TEXT("version"), Num)) OutFile.Version = FMath::RoundToInt(Num);
	if (!ReadJsonNameArray(*Root, TEXT("entryQuestIds"), OutFile.EntryQuestIds) || OutFile.EntryQuestIds.IsEmpty())
	{
		if (OutError) *OutError = TEXT("quests.json missing or empty 'entryQuestIds'");
		return false;
	}

	// Parse optional quest groups (e.g. H2b trio displayed and tracked as a single Questbook entry)
	const TArray<TSharedPtr<FJsonValue>>* GroupsArr = nullptr;
	if (Root->TryGetArrayField(TEXT("groups"), GroupsArr) && GroupsArr)
	{
		for (int32 g = 0; g < GroupsArr->Num(); ++g)
		{
			const TSharedPtr<FJsonObject>* GObj = nullptr;
			if (!(*GroupsArr)[g].IsValid() || !(*GroupsArr)[g]->TryGetObject(GObj) || !GObj || !GObj->IsValid())
			{
				if (OutError) *OutError = FString::Printf(TEXT("groups[%d] is not an object"), g);
				return false;
			}
			FOutpostQuestGroupDef Group;
			FString GIdStr;
			if (!(*GObj)->TryGetStringField(TEXT("id"), GIdStr) || GIdStr.IsEmpty())
			{
				if (OutError) *OutError = FString::Printf(TEXT("groups[%d] missing id"), g);
				return false;
			}
			Group.Id = FName(*GIdStr);
			(*GObj)->TryGetStringField(TEXT("category"), Group.Category);
			(*GObj)->TryGetStringField(TEXT("titleEn"), Group.TitleEn);
			(*GObj)->TryGetStringField(TEXT("titleDe"), Group.TitleDe);
			(*GObj)->TryGetStringField(TEXT("titleStatus"), Group.TitleStatus);
			(*GObj)->TryGetBoolField(TEXT("anyOrder"), Group.bAnyOrder);
			(*GObj)->TryGetStringField(TEXT("orderHintEn"), Group.OrderHintEn);
			(*GObj)->TryGetStringField(TEXT("orderHintDe"), Group.OrderHintDe);
			(*GObj)->TryGetStringField(TEXT("giverEn"), Group.GiverEn);
			(*GObj)->TryGetStringField(TEXT("giverDe"), Group.GiverDe);
			FString StrTmp;
			if ((*GObj)->TryGetStringField(TEXT("giverId"), StrTmp) && !StrTmp.IsEmpty()) Group.GiverId = FName(*StrTmp);
			(*GObj)->TryGetStringField(TEXT("placeNameEn"), Group.PlaceNameEn);
			(*GObj)->TryGetStringField(TEXT("placeNameDe"), Group.PlaceNameDe);
			if ((*GObj)->TryGetStringField(TEXT("placeImageId"), StrTmp) && !StrTmp.IsEmpty()) Group.PlaceImageId = FName(*StrTmp);
			(*GObj)->TryGetStringField(TEXT("summaryEn"), Group.SummaryEn);
			(*GObj)->TryGetStringField(TEXT("summaryDe"), Group.SummaryDe);
			(*GObj)->TryGetStringField(TEXT("rewardEn"), Group.RewardEn);
			(*GObj)->TryGetStringField(TEXT("rewardDe"), Group.RewardDe);
			ReadJsonNameArray(**GObj, TEXT("memberQuestIds"), Group.MemberQuestIds);
			OutFile.Groups.Add(MoveTemp(Group));
		}
	}

	// Parse optional waves
	const TArray<TSharedPtr<FJsonValue>>* WavesArr = nullptr;
	if (Root->TryGetArrayField(TEXT("waves"), WavesArr) && WavesArr)
	{
		for (int32 w = 0; w < WavesArr->Num(); ++w)
		{
			const TSharedPtr<FJsonObject>* WObj = nullptr;
			if (!(*WavesArr)[w].IsValid() || !(*WavesArr)[w]->TryGetObject(WObj) || !WObj || !WObj->IsValid())
			{
				if (OutError) *OutError = FString::Printf(TEXT("waves[%d] is not an object"), w);
				return false;
			}
			FOutpostWaveConfigDef Wave;
			FString IdStr;
			if (!(*WObj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
			{
				if (OutError) *OutError = FString::Printf(TEXT("waves[%d] missing id"), w);
				return false;
			}
			Wave.Id = FName(*IdStr);
			(*WObj)->TryGetStringField(TEXT("nameEn"), Wave.NameEn);
			(*WObj)->TryGetStringField(TEXT("nameDe"), Wave.NameDe);
			ReadJsonVec3Field(**WObj, TEXT("breachPoint"), Wave.BreachPoint);
			if ((*WObj)->TryGetNumberField(TEXT("breachRadiusCm"), Num)) Wave.BreachRadiusCm = static_cast<float>(Num);
			if ((*WObj)->TryGetNumberField(TEXT("maxBreaches"), Num)) Wave.MaxBreaches = FMath::Max(1, FMath::RoundToInt(Num));
			if ((*WObj)->TryGetNumberField(TEXT("maxConcurrentEnemies"), Num)) Wave.MaxConcurrentEnemies = FMath::Clamp(FMath::RoundToInt(Num), 4, 100);
			if ((*WObj)->TryGetNumberField(TEXT("maxScaledPlayers"), Num)) Wave.MaxScaledPlayers = FMath::Clamp(FMath::RoundToInt(Num), 1, 20);
			if ((*WObj)->TryGetNumberField(TEXT("waveAreaRadiusCm"), Num)) Wave.WaveAreaRadiusCm = FMath::Max(2000.f, static_cast<float>(Num));
			(*WObj)->TryGetStringField(TEXT("skipPausePlayerTag"), Wave.SkipPausePlayerTag);
			if ((*WObj)->TryGetNumberField(TEXT("retryDelaySeconds"), Num)) Wave.RetryDelaySeconds = FMath::Max(0.5f, static_cast<float>(Num));
			if ((*WObj)->TryGetNumberField(TEXT("clockWarningSeconds"), Num)) Wave.ClockWarningSeconds = FMath::Max(0.f, static_cast<float>(Num));
			(*WObj)->TryGetStringField(TEXT("clockRepairTag"), Wave.ClockRepairTag);
			(*WObj)->TryGetStringField(TEXT("eastGunRepairTag"), Wave.EastGunRepairTag);
			(*WObj)->TryGetStringField(TEXT("speakersRepairTag"), Wave.SpeakersRepairTag);
			FString EastFrontStr;
			if ((*WObj)->TryGetStringField(TEXT("eastGunFrontId"), EastFrontStr) && !EastFrontStr.IsEmpty())
			{
				Wave.EastGunFrontId = FName(*EastFrontStr);
			}
			if ((*WObj)->TryGetNumberField(TEXT("eastGunKillIntervalSeconds"), Num))
			{
				Wave.EastGunKillIntervalSeconds = FMath::Max(0.5f, static_cast<float>(Num));
			}

			if (!ParseEffectsArray(**WObj, TEXT("onFailEffects"), Wave.OnFailEffects, OutError)
				|| !ParseEffectsArray(**WObj, TEXT("onWinEffects"), Wave.OnWinEffects, OutError))
			{
				return false;
			}

			const TArray<TSharedPtr<FJsonValue>>* FrontsArr = nullptr;
			if ((*WObj)->TryGetArrayField(TEXT("fronts"), FrontsArr) && FrontsArr)
			{
				for (int32 f = 0; f < FrontsArr->Num(); ++f)
				{
					const TSharedPtr<FJsonObject>* FObj = nullptr;
					if (!(*FrontsArr)[f].IsValid() || !(*FrontsArr)[f]->TryGetObject(FObj) || !FObj || !FObj->IsValid())
					{
						if (OutError) *OutError = FString::Printf(TEXT("waves[%d].fronts[%d] is not an object"), w, f);
						return false;
					}
					FOutpostWaveFrontDef Front;
					FString FrontIdStr, GateStr;
					if (!(*FObj)->TryGetStringField(TEXT("id"), FrontIdStr) || FrontIdStr.IsEmpty())
					{
						if (OutError) *OutError = FString::Printf(TEXT("waves[%d].fronts[%d] missing id"), w, f);
						return false;
					}
					Front.Id = FName(*FrontIdStr);
					(*FObj)->TryGetStringField(TEXT("nameEn"), Front.NameEn);
					(*FObj)->TryGetStringField(TEXT("nameDe"), Front.NameDe);
					if ((*FObj)->TryGetNumberField(TEXT("bellStrokes"), Num)) Front.BellStrokes = FMath::Clamp(FMath::RoundToInt(Num), 1, 3);
					if ((*FObj)->TryGetStringField(TEXT("gateId"), GateStr) && !GateStr.IsEmpty()) Front.GateId = FName(*GateStr);
					ReadJsonVec3Field(**FObj, TEXT("goalPoint"), Front.GoalPoint);

					const TArray<TSharedPtr<FJsonValue>>* SpawnsArr = nullptr;
					if ((*FObj)->TryGetArrayField(TEXT("spawnPoints"), SpawnsArr) && SpawnsArr)
					{
						for (const TSharedPtr<FJsonValue>& PtVal : *SpawnsArr)
						{
							const TArray<TSharedPtr<FJsonValue>>* VecArr = nullptr;
							FVector Pt = FVector::ZeroVector;
							if (PtVal.IsValid() && PtVal->TryGetArray(VecArr) && VecArr && ReadJsonVec3(*VecArr, Pt))
							{
								Front.SpawnPoints.Add(Pt);
							}
						}
					}
					Wave.Fronts.Add(MoveTemp(Front));
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* StagesArr = nullptr;
			if ((*WObj)->TryGetArrayField(TEXT("stages"), StagesArr) && StagesArr)
			{
				for (int32 s = 0; s < StagesArr->Num(); ++s)
				{
					const TSharedPtr<FJsonObject>* SObj = nullptr;
					if (!(*StagesArr)[s].IsValid() || !(*StagesArr)[s]->TryGetObject(SObj) || !SObj || !SObj->IsValid())
					{
						if (OutError) *OutError = FString::Printf(TEXT("waves[%d].stages[%d] is not an object"), w, s);
						return false;
					}
					FOutpostWaveStageDef Stage;
					Stage.StageIndex = s;
					if ((*SObj)->TryGetNumberField(TEXT("stageIndex"), Num)) Stage.StageIndex = FMath::RoundToInt(Num);
					(*SObj)->TryGetStringField(TEXT("nameEn"), Stage.NameEn);
					(*SObj)->TryGetStringField(TEXT("nameDe"), Stage.NameDe);
					if ((*SObj)->TryGetNumberField(TEXT("bellStrokes"), Num)) Stage.BellStrokes = FMath::Clamp(FMath::RoundToInt(Num), 1, 3);
					(*SObj)->TryGetBoolField(TEXT("pauseAfterStage"), Stage.bPauseAfterStage);

					if (!ParseEffectsArray(**SObj, TEXT("onWarningEffects"), Stage.OnWarningEffects, OutError)
						|| !ParseEffectsArray(**SObj, TEXT("onStartEffects"), Stage.OnStartEffects, OutError)
						|| !ParseEffectsArray(**SObj, TEXT("onCompleteEffects"), Stage.OnCompleteEffects, OutError))
					{
						return false;
					}

					const TArray<TSharedPtr<FJsonValue>>* SpArr = nullptr;
					if ((*SObj)->TryGetArrayField(TEXT("spawns"), SpArr) && SpArr)
					{
						for (int32 k = 0; k < SpArr->Num(); ++k)
						{
							const TSharedPtr<FJsonObject>* SpObj = nullptr;
							if (!(*SpArr)[k].IsValid() || !(*SpArr)[k]->TryGetObject(SpObj) || !SpObj || !SpObj->IsValid())
							{
								continue;
							}
							FOutpostWaveSpawnDef Sp;
							FString FIdStr;
							if ((*SpObj)->TryGetStringField(TEXT("frontId"), FIdStr)) Sp.FrontId = FName(*FIdStr);
							(*SpObj)->TryGetStringField(TEXT("enemyId"), Sp.EnemyId);
							if ((*SpObj)->TryGetNumberField(TEXT("baseCount"), Num)) Sp.BaseCount = FMath::Max(1, FMath::RoundToInt(Num));
							if ((*SpObj)->TryGetNumberField(TEXT("perExtraPlayer"), Num)) Sp.PerExtraPlayer = FMath::Max(0, FMath::RoundToInt(Num));
							if ((*SpObj)->TryGetNumberField(TEXT("spawnIntervalSeconds"), Num)) Sp.SpawnIntervalSeconds = FMath::Max(0.1f, static_cast<float>(Num));
							(*SpObj)->TryGetStringField(TEXT("tag"), Sp.Tag);
							Stage.Spawns.Add(MoveTemp(Sp));
						}
					}
					Wave.Stages.Add(MoveTemp(Stage));
				}
			}

			OutFile.Waves.Add(MoveTemp(Wave));
		}
	}

	// Parse quests
	const TArray<TSharedPtr<FJsonValue>>* QuestsArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("quests"), QuestsArr) || !QuestsArr || QuestsArr->IsEmpty())
	{
		if (OutError) *OutError = TEXT("quests.json missing or empty 'quests' array");
		return false;
	}

	for (int32 q = 0; q < QuestsArr->Num(); ++q)
	{
		const TSharedPtr<FJsonObject>* QObj = nullptr;
		if (!(*QuestsArr)[q].IsValid() || !(*QuestsArr)[q]->TryGetObject(QObj) || !QObj || !QObj->IsValid())
		{
			if (OutError) *OutError = FString::Printf(TEXT("quests[%d] is not an object"), q);
			return false;
		}
		FOutpostQuestDef Quest;
		FString QIdStr;
		if (!(*QObj)->TryGetStringField(TEXT("id"), QIdStr) || QIdStr.IsEmpty())
		{
			if (OutError) *OutError = FString::Printf(TEXT("quests[%d] missing id"), q);
			return false;
		}
		Quest.Id = FName(*QIdStr);
		FString QTmpStr;
		if ((*QObj)->TryGetStringField(TEXT("groupId"), QTmpStr) && !QTmpStr.IsEmpty()) Quest.GroupId = FName(*QTmpStr);
		(*QObj)->TryGetStringField(TEXT("tag"), Quest.TagString);
		(*QObj)->TryGetStringField(TEXT("category"), Quest.Category);
		(*QObj)->TryGetStringField(TEXT("titleEn"), Quest.TitleEn);
		(*QObj)->TryGetStringField(TEXT("titleDe"), Quest.TitleDe);
		(*QObj)->TryGetStringField(TEXT("titleStatus"), Quest.TitleStatus);
		(*QObj)->TryGetBoolField(TEXT("autoStart"), Quest.bAutoStart);
		(*QObj)->TryGetBoolField(TEXT("repeatable"), Quest.bRepeatable);
		(*QObj)->TryGetBoolField(TEXT("firstClearRewardsOnly"), Quest.bFirstClearRewardsOnly);
		(*QObj)->TryGetBoolField(TEXT("autoOfferOnSighting"), Quest.bAutoOfferOnSighting);
		if ((*QObj)->TryGetNumberField(TEXT("sightingRadiusCm"), Num)) Quest.SightingRadiusCm = FMath::Max(300.f, static_cast<float>(Num));
		const TSharedPtr<FJsonObject>* OfferObj = nullptr;
		if ((*QObj)->TryGetObjectField(TEXT("offer"), OfferObj) && OfferObj && OfferObj->IsValid())
		{
			Quest.bHasOffer = true;
			ReadJsonVec3Field(**OfferObj, TEXT("location"), Quest.OfferLocation);
			if ((*OfferObj)->TryGetNumberField(TEXT("radiusCm"), Num)) Quest.OfferRadiusCm = FMath::Max(100.f, static_cast<float>(Num));
			(*OfferObj)->TryGetStringField(TEXT("interactTag"), Quest.OfferInteractTag);
			(*OfferObj)->TryGetStringField(TEXT("dialogTrigger"), Quest.OfferDialogTrigger);
			FString OfferLayerStr;
			if ((*OfferObj)->TryGetStringField(TEXT("mapLayer"), OfferLayerStr) && !OfferLayerStr.IsEmpty())
			{
				Quest.OfferMapLayer = FName(*OfferLayerStr);
			}
		}
		if (!ParseEffectsArray(**QObj, TEXT("worldAmbientSpawns"), Quest.WorldAmbientSpawns, OutError))
		{
			return false;
		}
		(*QObj)->TryGetStringField(TEXT("giverEn"), Quest.GiverEn);
		(*QObj)->TryGetStringField(TEXT("giverDe"), Quest.GiverDe);
		if ((*QObj)->TryGetStringField(TEXT("giverId"), QTmpStr) && !QTmpStr.IsEmpty()) Quest.GiverId = FName(*QTmpStr);
		(*QObj)->TryGetStringField(TEXT("placeNameEn"), Quest.PlaceNameEn);
		(*QObj)->TryGetStringField(TEXT("placeNameDe"), Quest.PlaceNameDe);
		if ((*QObj)->TryGetStringField(TEXT("placeImageId"), QTmpStr) && !QTmpStr.IsEmpty()) Quest.PlaceImageId = FName(*QTmpStr);
		(*QObj)->TryGetStringField(TEXT("summaryEn"), Quest.SummaryEn);
		(*QObj)->TryGetStringField(TEXT("summaryDe"), Quest.SummaryDe);
		(*QObj)->TryGetStringField(TEXT("rewardEn"), Quest.RewardEn);
		(*QObj)->TryGetStringField(TEXT("rewardDe"), Quest.RewardDe);
		Quest.bHasRespawnLocation = ReadJsonVec3Field(**QObj, TEXT("respawnLocation"), Quest.RespawnLocation);
		if ((*QObj)->TryGetNumberField(TEXT("respawnYaw"), Num)) Quest.RespawnYaw = static_cast<float>(Num);

		const TSharedPtr<FJsonObject>* PreObj = nullptr;
		if ((*QObj)->TryGetObjectField(TEXT("prerequisites"), PreObj) && PreObj && PreObj->IsValid())
		{
			ReadJsonNameArray(**PreObj, TEXT("allOf"), Quest.AllOfPrerequisites);
			ReadJsonNameArray(**PreObj, TEXT("anyOf"), Quest.AnyOfPrerequisites);
		}

		if (!ParseEffectsArray(**QObj, TEXT("onStart"), Quest.OnStart, OutError)
			|| !ParseEffectsArray(**QObj, TEXT("onComplete"), Quest.OnComplete, OutError))
		{
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* ReqAssetsArr = nullptr;
		if ((*QObj)->TryGetArrayField(TEXT("requiredAssets"), ReqAssetsArr) && ReqAssetsArr)
		{
			for (const TSharedPtr<FJsonValue>& Val : *ReqAssetsArr)
			{
				FString PathStr;
				if (Val.IsValid() && Val->TryGetString(PathStr))
				{
					PathStr.TrimStartAndEndInline();
					if (!PathStr.IsEmpty())
					{
						Quest.RequiredAssets.Add(MoveTemp(PathStr));
					}
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* ObjArr = nullptr;
		if (!(*QObj)->TryGetArrayField(TEXT("objectives"), ObjArr) || !ObjArr || ObjArr->IsEmpty())
		{
			if (OutError) *OutError = FString::Printf(TEXT("quest '%s' missing or empty 'objectives'"), *QIdStr);
			return false;
		}
		for (int32 o = 0; o < ObjArr->Num(); ++o)
		{
			const TSharedPtr<FJsonObject>* OObj = nullptr;
			if (!(*ObjArr)[o].IsValid() || !(*ObjArr)[o]->TryGetObject(OObj) || !OObj || !OObj->IsValid())
			{
				if (OutError) *OutError = FString::Printf(TEXT("quest '%s' objectives[%d] is not an object"), *QIdStr, o);
				return false;
			}
			FOutpostQuestObjectiveDef ObjDef;
			FString OIdStr, TypeStr;
			if (!(*OObj)->TryGetStringField(TEXT("id"), OIdStr) || OIdStr.IsEmpty()
				|| !(*OObj)->TryGetStringField(TEXT("type"), TypeStr) || !ParseObjectiveType(TypeStr, ObjDef.Type))
			{
				if (OutError) *OutError = FString::Printf(TEXT("quest '%s' objectives[%d] invalid id or type '%s'"), *QIdStr, o, *TypeStr);
				return false;
			}
			ObjDef.Id = FName(*OIdStr);
			(*OObj)->TryGetStringField(TEXT("labelEn"), ObjDef.LabelEn);
			(*OObj)->TryGetStringField(TEXT("labelDe"), ObjDef.LabelDe);
			(*OObj)->TryGetStringField(TEXT("alternativeHintEn"), ObjDef.AlternativeHintEn);
			(*OObj)->TryGetStringField(TEXT("alternativeHintDe"), ObjDef.AlternativeHintDe);
			(*OObj)->TryGetBoolField(TEXT("hideInHud"), ObjDef.bHideInHud);
			(*OObj)->TryGetStringField(TEXT("markerName"), ObjDef.MarkerName);
			ReadJsonVec3Field(**OObj, TEXT("location"), ObjDef.Location);
			if ((*OObj)->TryGetNumberField(TEXT("radiusCm"), Num)) ObjDef.RadiusCm = FMath::Max(50.f, static_cast<float>(Num));
			ObjDef.bHasFallbackLocation = ReadJsonVec3Field(**OObj, TEXT("fallbackCm"), ObjDef.FallbackLocation);
			if ((*OObj)->TryGetNumberField(TEXT("fallbackRadiusCm"), Num)) ObjDef.FallbackRadiusCm = FMath::Max(50.f, static_cast<float>(Num));
			else ObjDef.FallbackRadiusCm = ObjDef.RadiusCm;
			FString TargetKindStr, MapLayerStr;
			if ((*OObj)->TryGetStringField(TEXT("targetKind"), TargetKindStr) && !ParseTargetKindString(TargetKindStr, ObjDef.TargetKind))
			{
				if (OutError) *OutError = FString::Printf(TEXT("quest '%s' objective '%s' invalid targetKind '%s'"), *QIdStr, *OIdStr, *TargetKindStr);
				return false;
			}
			if ((*OObj)->TryGetNumberField(TEXT("searchRadiusCm"), Num)) ObjDef.SearchRadiusCm = FMath::Max(0.f, static_cast<float>(Num));
			if ((*OObj)->TryGetStringField(TEXT("mapLayer"), MapLayerStr) && !MapLayerStr.IsEmpty()) ObjDef.MapLayer = FName(*MapLayerStr);
			FString GroupStr;
			if ((*OObj)->TryGetStringField(TEXT("parallelGroup"), GroupStr) && !GroupStr.IsEmpty())
			{
				ObjDef.ParallelGroup = FName(*GroupStr);
			}
			(*OObj)->TryGetStringField(TEXT("interactTag"), ObjDef.InteractTag);
			(*OObj)->TryGetStringField(TEXT("speakerName"), ObjDef.SpeakerName);
			(*OObj)->TryGetStringField(TEXT("dialogTrigger"), ObjDef.DialogTrigger);
			FString DeferDlgStr;
			if ((*OObj)->TryGetStringField(TEXT("deferStartUntilDialogLineId"), DeferDlgStr) && !DeferDlgStr.IsEmpty())
			{
				ObjDef.DeferStartUntilDialogLineId = FName(*DeferDlgStr);
			}
			(*OObj)->TryGetStringField(TEXT("enemyTag"), ObjDef.EnemyTag);
			(*OObj)->TryGetStringField(TEXT("enemyId"), ObjDef.EnemyId);
			(*OObj)->TryGetStringField(TEXT("requiredClearEnemyTag"), ObjDef.RequiredClearEnemyTag);
			ReadJsonNameArray(**OObj, TEXT("requiredProximityTriggers"), ObjDef.RequiredProximityTriggers);
			(*OObj)->TryGetStringField(TEXT("firstKillDialogTrigger"), ObjDef.FirstKillDialogTrigger);
			(*OObj)->TryGetStringField(TEXT("firstKillFollowUpDialogTrigger"), ObjDef.FirstKillFollowUpDialogTrigger);
			(*OObj)->TryGetStringField(TEXT("firstKillRequiredWeaponId"), ObjDef.FirstKillRequiredWeaponId);
			if ((*OObj)->TryGetNumberField(TEXT("requiredCount"), Num)) ObjDef.RequiredCount = FMath::Max(1, FMath::RoundToInt(Num));
			if ((*OObj)->TryGetNumberField(TEXT("durationSeconds"), Num)) ObjDef.DurationSeconds = FMath::Max(0.1f, static_cast<float>(Num));
			const TSharedPtr<FJsonObject>* ViewConeObj = nullptr;
			if ((*OObj)->TryGetObjectField(TEXT("viewCone"), ViewConeObj) && ViewConeObj && ViewConeObj->IsValid())
			{
				ObjDef.bRequireKillInViewCone = true;
				ReadJsonVec3Field(**ViewConeObj, TEXT("origin"), ObjDef.ViewOriginLocation);
				if ((*ViewConeObj)->TryGetNumberField(TEXT("yaw"), Num)) ObjDef.ViewDirectionYaw = static_cast<float>(Num);
				if ((*ViewConeObj)->TryGetNumberField(TEXT("halfAngleDeg"), Num)) ObjDef.ViewHalfAngleDegrees = FMath::Clamp(static_cast<float>(Num), 5.f, 180.f);
				if ((*ViewConeObj)->TryGetNumberField(TEXT("rangeCm"), Num)) ObjDef.ViewRangeCm = FMath::Max(100.f, static_cast<float>(Num));
			}
			const TArray<TSharedPtr<FJsonValue>>* BranchesArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("branches"), BranchesArr) && BranchesArr)
			{
				for (const TSharedPtr<FJsonValue>& BVal : *BranchesArr)
				{
					const TSharedPtr<FJsonObject>* BObj = nullptr;
					if (!BVal.IsValid() || !BVal->TryGetObject(BObj) || !BObj || !BObj->IsValid())
					{
						continue;
					}
					FOutpostQuestBranchDef Branch;
					FString BIdStr;
					if ((*BObj)->TryGetStringField(TEXT("id"), BIdStr) && !BIdStr.IsEmpty())
					{
						Branch.Id = FName(*BIdStr);
						(*BObj)->TryGetStringField(TEXT("kind"), Branch.Kind);
						(*BObj)->TryGetStringField(TEXT("labelEn"), Branch.LabelEn);
						(*BObj)->TryGetStringField(TEXT("labelDe"), Branch.LabelDe);
						(*BObj)->TryGetStringField(TEXT("markerName"), Branch.MarkerName);
						ReadJsonVec3Field(**BObj, TEXT("location"), Branch.Location);
						if ((*BObj)->TryGetNumberField(TEXT("radiusCm"), Num)) Branch.RadiusCm = FMath::Max(50.f, static_cast<float>(Num));
						(*BObj)->TryGetStringField(TEXT("interactTag"), Branch.InteractTag);
						FString BKindStr, BLayerStr;
						if ((*BObj)->TryGetStringField(TEXT("targetKind"), BKindStr) && !ParseTargetKindString(BKindStr, Branch.TargetKind))
						{
							if (OutError) *OutError = FString::Printf(TEXT("quest '%s' branch '%s' invalid targetKind '%s'"), *QIdStr, *BIdStr, *BKindStr);
							return false;
						}
						if ((*BObj)->TryGetNumberField(TEXT("searchRadiusCm"), Num)) Branch.SearchRadiusCm = FMath::Max(0.f, static_cast<float>(Num));
						if ((*BObj)->TryGetStringField(TEXT("mapLayer"), BLayerStr) && !BLayerStr.IsEmpty()) Branch.MapLayer = FName(*BLayerStr);
						if (!ParseEffectsArray(**BObj, TEXT("onChoose"), Branch.OnChoose, OutError))
						{
							return false;
						}
						ObjDef.Branches.Add(MoveTemp(Branch));
					}
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* SpotsArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("rangeTargetSpots"), SpotsArr) && SpotsArr)
			{
				for (const TSharedPtr<FJsonValue>& SVal : *SpotsArr)
				{
					const TArray<TSharedPtr<FJsonValue>>* VecArr = nullptr;
					FVector Pt = FVector::ZeroVector;
					if (SVal.IsValid() && SVal->TryGetArray(VecArr) && VecArr && ReadJsonVec3(*VecArr, Pt))
					{
						ObjDef.RangeTargetSpots.Add(Pt);
					}
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* DiffsArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("rangeDifficulties"), DiffsArr) && DiffsArr)
			{
				for (int32 d = 0; d < DiffsArr->Num(); ++d)
				{
					const TSharedPtr<FJsonObject>* DObj = nullptr;
					if (!(*DiffsArr)[d].IsValid() || !(*DiffsArr)[d]->TryGetObject(DObj) || !DObj || !DObj->IsValid())
					{
						continue;
					}
					FOutpostShootingRangeDifficultyDef Diff;
					Diff.DifficultyIndex = d;
					FString DIdStr;
					if ((*DObj)->TryGetStringField(TEXT("id"), DIdStr) && !DIdStr.IsEmpty()) Diff.Id = FName(*DIdStr);
					(*DObj)->TryGetStringField(TEXT("labelEn"), Diff.LabelEn);
					(*DObj)->TryGetStringField(TEXT("labelDe"), Diff.LabelDe);
					if ((*DObj)->TryGetNumberField(TEXT("targetCount"), Num)) Diff.TargetCount = FMath::Max(1, FMath::RoundToInt(Num));
					if ((*DObj)->TryGetNumberField(TEXT("durationSeconds"), Num)) Diff.DurationSeconds = FMath::Max(5.f, static_cast<float>(Num));
					if ((*DObj)->TryGetNumberField(TEXT("scoreToBeat"), Num)) Diff.ScoreToBeat = FMath::Clamp(FMath::RoundToInt(Num), 1, Diff.TargetCount);
					if ((*DObj)->TryGetNumberField(TEXT("targetScale"), Num)) Diff.TargetScale = FMath::Clamp(static_cast<float>(Num), 0.35f, 2.f);
					if ((*DObj)->TryGetNumberField(TEXT("maxSimultaneousTargets"), Num)) Diff.MaxSimultaneousTargets = FMath::Clamp(FMath::RoundToInt(Num), 1, 15);
					if (!ParseEffectsArray(**DObj, TEXT("firstClearRewards"), Diff.FirstClearRewards, OutError))
					{
						return false;
					}
					ObjDef.RangeDifficulties.Add(MoveTemp(Diff));
				}
			}
			FString WaveIdStr;
			if ((*OObj)->TryGetStringField(TEXT("waveId"), WaveIdStr) && !WaveIdStr.IsEmpty()) ObjDef.WaveId = FName(*WaveIdStr);
			if ((*OObj)->TryGetNumberField(TEXT("waveStageIndex"), Num)) ObjDef.WaveStageIndex = FMath::RoundToInt(Num);

			const TArray<TSharedPtr<FJsonValue>>* PartsArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("parts"), PartsArr) && PartsArr)
			{
				for (const TSharedPtr<FJsonValue>& PVal : *PartsArr)
				{
					const TSharedPtr<FJsonObject>* PObj = nullptr;
					if (!PVal.IsValid() || !PVal->TryGetObject(PObj) || !PObj || !PObj->IsValid())
					{
						continue;
					}
					FOutpostQuestPartDef Part;
					FString PIdStr;
					if ((*PObj)->TryGetStringField(TEXT("id"), PIdStr) && !PIdStr.IsEmpty())
					{
						Part.Id = FName(*PIdStr);
						(*PObj)->TryGetStringField(TEXT("labelEn"), Part.LabelEn);
						(*PObj)->TryGetStringField(TEXT("labelDe"), Part.LabelDe);
						(*PObj)->TryGetStringField(TEXT("markerName"), Part.MarkerName);
						ReadJsonVec3Field(**PObj, TEXT("location"), Part.Location);
						if ((*PObj)->TryGetNumberField(TEXT("radiusCm"), Num)) Part.RadiusCm = FMath::Max(50.f, static_cast<float>(Num));
						FString PKindStr, PLayerStr;
						if ((*PObj)->TryGetStringField(TEXT("targetKind"), PKindStr) && !ParseTargetKindString(PKindStr, Part.TargetKind))
						{
							if (OutError) *OutError = FString::Printf(TEXT("quest '%s' part '%s' invalid targetKind '%s'"), *QIdStr, *PIdStr, *PKindStr);
							return false;
						}
						if ((*PObj)->TryGetNumberField(TEXT("searchRadiusCm"), Num)) Part.SearchRadiusCm = FMath::Max(0.f, static_cast<float>(Num));
						if ((*PObj)->TryGetStringField(TEXT("mapLayer"), PLayerStr) && !PLayerStr.IsEmpty()) Part.MapLayer = FName(*PLayerStr);
						FString PartCoreEvStr;
						if ((*PObj)->TryGetStringField(TEXT("coreEvent"), PartCoreEvStr) && !PartCoreEvStr.IsEmpty())
						{
							Part.CoreEvent = FName(*PartCoreEvStr);
						}
						ObjDef.Parts.Add(MoveTemp(Part));
					}
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* ProxArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("proximityTriggers"), ProxArr) && ProxArr)
			{
				for (const TSharedPtr<FJsonValue>& PVal : *ProxArr)
				{
					const TSharedPtr<FJsonObject>* PObj = nullptr;
					if (!PVal.IsValid() || !PVal->TryGetObject(PObj) || !PObj || !PObj->IsValid())
					{
						continue;
					}
					FOutpostProximityTriggerDef Prox;
					FString PIdStr;
					if ((*PObj)->TryGetStringField(TEXT("id"), PIdStr) && !PIdStr.IsEmpty())
					{
						Prox.Id = FName(*PIdStr);
						(*PObj)->TryGetStringField(TEXT("markerName"), Prox.MarkerName);
						ReadJsonVec3Field(**PObj, TEXT("location"), Prox.Location);
						if ((*PObj)->TryGetNumberField(TEXT("radiusCm"), Num)) Prox.RadiusCm = FMath::Max(50.f, static_cast<float>(Num));
						ReadJsonNameArray(**PObj, TEXT("requireTriggers"), Prox.RequiredTriggers);
						(*PObj)->TryGetStringField(TEXT("requireZeroLivingTag"), Prox.RequiredZeroLivingTag);
						if (!ParseEffectsArray(**PObj, TEXT("effects"), Prox.Effects, OutError))
						{
							return false;
						}
						ObjDef.ProximityTriggers.Add(MoveTemp(Prox));
					}
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* HtArr = nullptr;
			if ((*OObj)->TryGetArrayField(TEXT("healthTriggers"), HtArr) && HtArr)
			{
				for (const TSharedPtr<FJsonValue>& HVal : *HtArr)
				{
					const TSharedPtr<FJsonObject>* HObj = nullptr;
					if (!HVal.IsValid() || !HVal->TryGetObject(HObj) || !HObj || !HObj->IsValid())
					{
						continue;
					}
					FOutpostHealthTriggerDef Ht;
					if ((*HObj)->TryGetNumberField(TEXT("fraction"), Num)) Ht.Fraction = FMath::Clamp(static_cast<float>(Num), 0.01f, 0.99f);
					if (!ParseEffectsArray(**HObj, TEXT("effects"), Ht.Effects, OutError))
					{
						return false;
					}
					ObjDef.HealthTriggers.Add(MoveTemp(Ht));
				}
			}

			if (!ParseEffectsArray(**OObj, TEXT("encounterSpawns"), ObjDef.EncounterSpawns, OutError)
				|| !ParseEffectsArray(**OObj, TEXT("onStart"), ObjDef.OnStart, OutError)
				|| !ParseEffectsArray(**OObj, TEXT("onComplete"), ObjDef.OnComplete, OutError))
			{
				return false;
			}
			ReadJsonNameArray(**OObj, TEXT("resetCoreEventsOnWipe"), ObjDef.ResetCoreEventsOnWipe);
			Quest.Objectives.Add(MoveTemp(ObjDef));
		}

		OutFile.Quests.Add(MoveTemp(Quest));
	}

	// Parse optional data-driven K1 supply crates (no hardcoded names in C++).
	const TArray<TSharedPtr<FJsonValue>>* CratesArr = nullptr;
	if (Root->TryGetArrayField(TEXT("supplyCrates"), CratesArr) && CratesArr)
	{
		for (int32 c = 0; c < CratesArr->Num(); ++c)
		{
			const TSharedPtr<FJsonObject>* CObj = nullptr;
			if (!(*CratesArr)[c].IsValid() || !(*CratesArr)[c]->TryGetObject(CObj) || !CObj || !CObj->IsValid())
			{
				if (OutError) *OutError = FString::Printf(TEXT("supplyCrates[%d] is not an object"), c);
				return false;
			}
			FOutpostSupplyCrateDef Crate;
			FString CIdStr, OpenEvStr;
			if (!(*CObj)->TryGetStringField(TEXT("id"), CIdStr) || CIdStr.IsEmpty())
			{
				if (OutError) *OutError = FString::Printf(TEXT("supplyCrates[%d] missing id"), c);
				return false;
			}
			Crate.Id = FName(*CIdStr);
			if ((*CObj)->TryGetStringField(TEXT("openEvent"), OpenEvStr) && !OpenEvStr.IsEmpty())
			{
				Crate.OpenEvent = FName(*OpenEvStr);
			}
			else
			{
				Crate.OpenEvent = Crate.Id;
			}
			(*CObj)->TryGetStringField(TEXT("labelEn"), Crate.LabelEn);
			(*CObj)->TryGetStringField(TEXT("labelDe"), Crate.LabelDe);
			ReadJsonVec3Field(**CObj, TEXT("location"), Crate.Location);
			if ((*CObj)->TryGetNumberField(TEXT("radiusCm"), Num)) Crate.RadiusCm = FMath::Max(50.f, static_cast<float>(Num));

			const TArray<TSharedPtr<FJsonValue>>* ContentsArr = nullptr;
			if ((*CObj)->TryGetArrayField(TEXT("contents"), ContentsArr) && ContentsArr)
			{
				for (const TSharedPtr<FJsonValue>& Val : *ContentsArr)
				{
					const TSharedPtr<FJsonObject>* ItemObj = nullptr;
					if (!Val.IsValid() || !Val->TryGetObject(ItemObj) || !ItemObj || !ItemObj->IsValid())
					{
						continue;
					}
					FOutpostSupplyCrateContentDef Content;
					FString IdStr, ItemStr, EvStr;
					if ((*ItemObj)->TryGetStringField(TEXT("id"), IdStr) && !IdStr.IsEmpty()) Content.Id = FName(*IdStr);
					if ((*ItemObj)->TryGetStringField(TEXT("itemId"), ItemStr) && !ItemStr.IsEmpty()) Content.ItemId = FName(*ItemStr);
					if ((*ItemObj)->TryGetStringField(TEXT("eventName"), EvStr) && !EvStr.IsEmpty()) Content.EventName = FName(*EvStr);
					if (!Content.Id.IsNone() || !Content.ItemId.IsNone() || !Content.EventName.IsNone())
					{
						Crate.Contents.Add(MoveTemp(Content));
					}
				}
			}
			OutFile.SupplyCrates.Add(MoveTemp(Crate));
		}
	}

	return true;
}

bool OutpostQuestRules::ValidateQuestFile(
	const FOutpostQuestFile& File,
	const UOutpostGrayboxData* GrayboxData,
	const UOutpostDialogData* DialogData,
	TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	TMap<FName, const FOutpostQuestDef*> QuestMap;
	for (const FOutpostQuestDef& Q : File.Quests)
	{
		if (Q.Id.IsNone())
		{
			OutErrors.Add(TEXT("Quest has empty id"));
			continue;
		}
		if (QuestMap.Contains(Q.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Duplicate quest id '%s'"), *Q.Id.ToString()));
			continue;
		}
		QuestMap.Add(Q.Id, &Q);
	}

	TSet<FName> WaveIds;
	for (const FOutpostWaveConfigDef& W : File.Waves)
	{
		if (W.Id.IsNone())
		{
			OutErrors.Add(TEXT("Wave has empty id"));
		}
		else if (WaveIds.Contains(W.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Duplicate wave id '%s'"), *W.Id.ToString()));
		}
		WaveIds.Add(W.Id);

		TSet<FName> FrontIds;
		for (const FOutpostWaveFrontDef& F : W.Fronts)
		{
			FrontIds.Add(F.Id);
			if (F.SpawnPoints.IsEmpty())
			{
				OutErrors.Add(FString::Printf(TEXT("Wave '%s' front '%s' has no spawnPoints"), *W.Id.ToString(), *F.Id.ToString()));
			}
		}
		if (W.Stages.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Wave '%s' has no stages"), *W.Id.ToString()));
		}
		for (const FOutpostWaveStageDef& S : W.Stages)
		{
			for (const FOutpostWaveSpawnDef& Sp : S.Spawns)
			{
				if (!FrontIds.Contains(Sp.FrontId))
				{
					OutErrors.Add(FString::Printf(TEXT("Wave '%s' stage %d references unknown front '%s'"),
						*W.Id.ToString(), S.StageIndex, *Sp.FrontId.ToString()));
				}
			}
		}
	}

	for (FName EntryId : File.EntryQuestIds)
	{
		if (!QuestMap.Contains(EntryId))
		{
			OutErrors.Add(FString::Printf(TEXT("entryQuestIds references unknown quest '%s'"), *EntryId.ToString()));
		}
	}

	auto CheckEffects = [&OutErrors, &WaveIds, GrayboxData, DialogData](const TArray<FOutpostQuestEffectDef>& Effects, const FString& Context)
	{
		for (const FOutpostQuestEffectDef& E : Effects)
		{
			if (E.Type == EOutpostEffectType::SetGate && GrayboxData && GrayboxData->IsLoaded())
			{
				if (!E.Target.Equals(TEXT("openAfterH2"), ESearchCase::IgnoreCase)
					&& !E.Target.Equals(TEXT("roofGate"), ESearchCase::IgnoreCase)
					&& !E.Target.Equals(TEXT("arrivalReset"), ESearchCase::IgnoreCase)
					&& !GrayboxData->IsGateZone(FName(*E.Target)))
				{
					OutErrors.Add(FString::Printf(TEXT("%s: set_gate references unknown gate '%s'"), *Context, *E.Target));
				}
			}
			else if (E.Type == EOutpostEffectType::SetCourtyardState)
			{
				EOutpostCourtyardState Parsed;
				if (!OutpostSceneRules::ParseCourtyardState(E.Target, Parsed))
				{
					OutErrors.Add(FString::Printf(TEXT("%s: set_courtyard_state invalid target '%s'"), *Context, *E.Target));
				}
			}
			else if (E.Type == EOutpostEffectType::TriggerDialog && DialogData && DialogData->IsLoaded())
			{
				TArray<const FOutpostDialogLineDef*> Found;
				DialogData->FindLinesByTrigger(E.Target, Found);
				if (Found.IsEmpty())
				{
					OutErrors.Add(FString::Printf(TEXT("%s: trigger_dialog unknown trigger '%s'"), *Context, *E.Target));
				}
			}
			else if ((E.Type == EOutpostEffectType::StartWave || E.Type == EOutpostEffectType::ResumeWave) && !WaveIds.Contains(FName(*E.Target)))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: wave effect references unknown wave '%s'"), *Context, *E.Target));
			}
			else if (E.Type == EOutpostEffectType::CoreWorldEvent && E.Target.IsEmpty())
			{
				OutErrors.Add(FString::Printf(TEXT("%s: core_world_event missing target event name"), *Context));
			}
		}
	};

	TSet<FName> GroupIds;
	for (const FOutpostQuestGroupDef& G : File.Groups)
	{
		if (G.Id.IsNone())
		{
			OutErrors.Add(TEXT("Quest group has empty id"));
			continue;
		}
		if (GroupIds.Contains(G.Id) || QuestMap.Contains(G.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Quest group id '%s' collides with another group or quest"), *G.Id.ToString()));
			continue;
		}
		GroupIds.Add(G.Id);
		if (G.MemberQuestIds.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Quest group '%s' has no memberQuestIds"), *G.Id.ToString()));
		}
		for (FName MemberId : G.MemberQuestIds)
		{
			const FOutpostQuestDef* const* MemberPtr = QuestMap.Find(MemberId);
			if (!MemberPtr)
			{
				OutErrors.Add(FString::Printf(TEXT("Quest group '%s' references unknown member '%s'"), *G.Id.ToString(), *MemberId.ToString()));
			}
			else if ((*MemberPtr)->GroupId != G.Id)
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' listed in group '%s' does not set matching groupId"), *MemberId.ToString(), *G.Id.ToString()));
			}
		}
	}

	for (const FOutpostQuestDef& Q : File.Quests)
	{
		if (!Q.GroupId.IsNone() && !GroupIds.Contains(Q.GroupId))
		{
			OutErrors.Add(FString::Printf(TEXT("Quest '%s' references unknown groupId '%s'"), *Q.Id.ToString(), *Q.GroupId.ToString()));
		}
		for (FName Pre : Q.AllOfPrerequisites)
		{
			if (!QuestMap.Contains(Pre))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' allOf references unknown quest '%s'"), *Q.Id.ToString(), *Pre.ToString()));
			}
		}
		for (FName Pre : Q.AnyOfPrerequisites)
		{
			if (!QuestMap.Contains(Pre))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' anyOf references unknown quest '%s'"), *Q.Id.ToString(), *Pre.ToString()));
			}
		}
		CheckEffects(Q.OnStart, Q.Id.ToString() + TEXT(".onStart"));
		CheckEffects(Q.OnComplete, Q.Id.ToString() + TEXT(".onComplete"));
		const bool bIsSideCategory = !Q.Category.IsEmpty() && !Q.Category.Equals(TEXT("main"), ESearchCase::IgnoreCase);
		if (bIsSideCategory && Q.RequiredAssets.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Side quest '%s' must list its required models/characters in 'requiredAssets' (never placeholders in Shipping)"), *Q.Id.ToString()));
		}
		for (const FString& AssetPath : Q.RequiredAssets)
		{
			if (!AssetPath.StartsWith(TEXT("/Game/")) && !AssetPath.StartsWith(TEXT("Content/")))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' requiredAsset '%s' must start with '/Game/' or 'Content/'"), *Q.Id.ToString(), *AssetPath));
			}
		}

		TSet<FName> ObjIds;
		for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
		{
			if (ObjIds.Contains(Obj.Id))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' has duplicate objective id '%s'"), *Q.Id.ToString(), *Obj.Id.ToString()));
			}
			ObjIds.Add(Obj.Id);
			if (Obj.Type == EOutpostObjectiveType::CollectAndInstall && Obj.Parts.IsEmpty())
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' collect_and_install has no parts"), *Q.Id.ToString(), *Obj.Id.ToString()));
			}
			if (Obj.Type == EOutpostObjectiveType::SurviveTime && Obj.DurationSeconds <= 0.f)
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' survive_time needs durationSeconds > 0"), *Q.Id.ToString(), *Obj.Id.ToString()));
			}
			if (Obj.Type == EOutpostObjectiveType::BranchChoice && Obj.Branches.Num() < 2)
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' branch_choice needs at least 2 branches"), *Q.Id.ToString(), *Obj.Id.ToString()));
			}
			for (const FOutpostQuestBranchDef& Br : Obj.Branches)
			{
				if (!IsValidMapLayer(Br.MapLayer))
				{
					OutErrors.Add(FString::Printf(TEXT("Quest '%s' branch '%s' has invalid mapLayer '%s'"), *Q.Id.ToString(), *Br.Id.ToString(), *Br.MapLayer.ToString()));
				}
				CheckEffects(Br.OnChoose, Q.Id.ToString() + TEXT(".") + Obj.Id.ToString() + TEXT(".") + Br.Id.ToString());
			}
			if (Obj.Type == EOutpostObjectiveType::ShootingRange)
			{
				if (Obj.RangeTargetSpots.IsEmpty() || Obj.RangeDifficulties.IsEmpty())
				{
					OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' shooting_range needs rangeTargetSpots and rangeDifficulties"), *Q.Id.ToString(), *Obj.Id.ToString()));
				}
				for (const FOutpostShootingRangeDifficultyDef& Diff : Obj.RangeDifficulties)
				{
					CheckEffects(Diff.FirstClearRewards, Q.Id.ToString() + TEXT(".") + Obj.Id.ToString() + TEXT(".diff_") + FString::FromInt(Diff.DifficultyIndex));
				}
			}
			if (!IsValidMapLayer(Obj.MapLayer))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' has invalid mapLayer '%s' (expected outside|hall|nest)"),
					*Q.Id.ToString(), *Obj.Id.ToString(), *Obj.MapLayer.ToString()));
			}
			if (Obj.TargetKind == EOutpostQuestTargetKind::SearchCircle && Obj.SearchRadiusCm <= 0.f)
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' search_circle needs searchRadiusCm > 0"),
					*Q.Id.ToString(), *Obj.Id.ToString()));
			}
			for (const FOutpostQuestPartDef& Part : Obj.Parts)
			{
				if (!IsValidMapLayer(Part.MapLayer))
				{
					OutErrors.Add(FString::Printf(TEXT("Quest '%s' part '%s' has invalid mapLayer '%s'"),
						*Q.Id.ToString(), *Part.Id.ToString(), *Part.MapLayer.ToString()));
				}
				if (Part.TargetKind == EOutpostQuestTargetKind::SearchCircle && Part.SearchRadiusCm <= 0.f)
				{
					OutErrors.Add(FString::Printf(TEXT("Quest '%s' part '%s' search_circle needs searchRadiusCm > 0"),
						*Q.Id.ToString(), *Part.Id.ToString()));
				}
			}
			if (!Obj.WaveId.IsNone() && !WaveIds.Contains(Obj.WaveId))
			{
				OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' references unknown wave '%s'"), *Q.Id.ToString(), *Obj.Id.ToString(), *Obj.WaveId.ToString()));
			}
			if (!Obj.DialogTrigger.IsEmpty() && DialogData && DialogData->IsLoaded())
			{
				TArray<const FOutpostDialogLineDef*> Found;
				DialogData->FindLinesByTrigger(Obj.DialogTrigger, Found);
				if (Found.IsEmpty())
				{
					OutErrors.Add(FString::Printf(TEXT("Quest '%s' objective '%s' unknown dialogTrigger '%s'"), *Q.Id.ToString(), *Obj.Id.ToString(), *Obj.DialogTrigger));
				}
			}
			CheckEffects(Obj.OnStart, Q.Id.ToString() + TEXT(".") + Obj.Id.ToString() + TEXT(".onStart"));
			CheckEffects(Obj.OnComplete, Q.Id.ToString() + TEXT(".") + Obj.Id.ToString() + TEXT(".onComplete"));
			for (const FOutpostProximityTriggerDef& Prox : Obj.ProximityTriggers)
			{
				CheckEffects(Prox.Effects, Q.Id.ToString() + TEXT(".") + Prox.Id.ToString());
			}
			for (const FOutpostHealthTriggerDef& Ht : Obj.HealthTriggers)
			{
				CheckEffects(Ht.Effects, Q.Id.ToString() + TEXT(".") + Obj.Id.ToString() + TEXT(".healthTrigger"));
			}
		}
	}

	// Cycle detection in prerequisite graph (DFS with 3 colors: 0 unvisited, 1 visiting, 2 done)
	TMap<FName, uint8> Color;
	TFunction<bool(FName)> HasCycle = [&](FName Id) -> bool
	{
		Color.Add(Id, 1);
		if (const FOutpostQuestDef* const* Found = QuestMap.Find(Id))
		{
			const FOutpostQuestDef& Q = **Found;
			auto CheckDep = [&](FName Dep) -> bool
			{
				const uint8 State = Color.FindRef(Dep);
				if (State == 1)
				{
					OutErrors.Add(FString::Printf(TEXT("Cycle detected involving quest '%s' -> '%s'"), *Id.ToString(), *Dep.ToString()));
					return true;
				}
				if (State == 0 && HasCycle(Dep))
				{
					return true;
				}
				return false;
			};
			for (FName Pre : Q.AllOfPrerequisites) { if (CheckDep(Pre)) return true; }
			for (FName Pre : Q.AnyOfPrerequisites) { if (CheckDep(Pre)) return true; }
		}
		Color.Add(Id, 2);
		return false;
	};
	for (const FOutpostQuestDef& Q : File.Quests)
	{
		if (Color.FindRef(Q.Id) == 0)
		{
			HasCycle(Q.Id);
		}
	}

	return OutErrors.IsEmpty();
}

bool OutpostQuestRules::IsValidMapLayer(FName MapLayer)
{
	return MapLayer == TEXT("outside") || MapLayer == TEXT("hall") || MapLayer == TEXT("nest");
}

bool OutpostQuestRules::DoesRequiredAssetExist(const FString& AssetPath)
{
	const FString Trimmed = AssetPath.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}
	if (Trimmed.StartsWith(TEXT("/Game/")))
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(Trimmed);
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName);
	}
	if (Trimmed.StartsWith(TEXT("Content/")))
	{
		const FString FullPath = FPaths::ProjectContentDir() / Trimmed.RightChop(8);
		return IFileManager::Get().FileExists(*FullPath);
	}
	return false;
}

bool OutpostQuestRules::IsPointInsideViewCone(
	const FVector& Point,
	const FVector& Origin,
	float DirectionYawDeg,
	float HalfAngleDeg,
	float MaxRangeCm)
{
	const FVector Delta = Point - Origin;
	const float DistSq = Delta.SizeSquared2D();
	if (DistSq > FMath::Square(FMath::Max(1.f, MaxRangeCm)))
	{
		return false;
	}
	if (FMath::Abs(Delta.Z) > 650.f)
	{
		return false;
	}
	if (DistSq < 1.f)
	{
		return true;
	}
	const float YawRad = FMath::DegreesToRadians(DirectionYawDeg);
	const FVector2D Forward(FMath::Cos(YawRad), FMath::Sin(YawRad));
	const FVector2D ToPoint = FVector2D(Delta.X, Delta.Y).GetSafeNormal();
	const float CosLimit = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfAngleDeg, 1.f, 180.f)));
	return FVector2D::DotProduct(Forward, ToPoint) >= CosLimit;
}

bool OutpostQuestRules::FindTrackReplaceCandidate(
	const TArray<FName>& Tracked,
	FName EntryId,
	TFunctionRef<bool(FName)> IsMainFn,
	FName& OutReplacedEntryId)
{
	OutReplacedEntryId = NAME_None;
	if (EntryId.IsNone() || Tracked.Contains(EntryId) || Tracked.Num() < MaxTrackedQuests)
	{
		return false;
	}
	// Replace the lowest tracked side quest; never evict a main quest.
	for (int32 i = Tracked.Num() - 1; i >= 0; --i)
	{
		if (!IsMainFn(Tracked[i]))
		{
			OutReplacedEntryId = Tracked[i];
			return true;
		}
	}
	return false;
}

bool OutpostQuestRules::ApplyTrackRequest(
	TArray<FName>& InOutTracked,
	FName EntryId,
	bool bTrack,
	TFunctionRef<bool(FName)> IsMainFn,
	FName* OutEvictedEntryId)
{
	if (OutEvictedEntryId)
	{
		*OutEvictedEntryId = NAME_None;
	}
	if (EntryId.IsNone())
	{
		return false;
	}
	if (!bTrack)
	{
		return InOutTracked.Remove(EntryId) > 0;
	}
	if (InOutTracked.Contains(EntryId))
	{
		return true;
	}

	const bool bNewIsMain = IsMainFn(EntryId);
	if (InOutTracked.Num() >= MaxTrackedQuests)
	{
		FName ToEvict = NAME_None;
		if (!FindTrackReplaceCandidate(InOutTracked, EntryId, IsMainFn, ToEvict))
		{
			// Full with main quests only: never replace a main quest automatically.
			return false;
		}
		const int32 EvictIdx = InOutTracked.IndexOfByKey(ToEvict);
		if (EvictIdx != INDEX_NONE)
		{
			InOutTracked.RemoveAt(EvictIdx);
			if (OutEvictedEntryId)
			{
				*OutEvictedEntryId = ToEvict;
			}
		}
	}

	// Keep main quests ahead of side quests so slot 1 is the main quest and the bottom slot is always the lowest side quest.
	if (bNewIsMain)
	{
		int32 InsertIdx = 0;
		while (InsertIdx < InOutTracked.Num() && IsMainFn(InOutTracked[InsertIdx]))
		{
			InsertIdx++;
		}
		InOutTracked.Insert(EntryId, InsertIdx);
	}
	else
	{
		InOutTracked.Add(EntryId);
	}
	return true;
}

int32 OutpostQuestRules::ComputeScaledWaveCount(int32 BaseCount, int32 PerExtraPlayer, int32 PlayerCount)
{
	const int32 Extra = FMath::Max(0, PlayerCount - 1);
	return FMath::Max(1, BaseCount + FMath::Max(0, PerExtraPlayer) * Extra);
}

bool OutpostQuestRules::ArePrerequisitesMet(const FOutpostQuestDef& Quest, const TSet<FName>& CompletedQuests)
{
	for (FName Req : Quest.AllOfPrerequisites)
	{
		if (!CompletedQuests.Contains(Req))
		{
			return false;
		}
	}
	if (!Quest.AnyOfPrerequisites.IsEmpty())
	{
		bool bAnyMet = false;
		for (FName Opt : Quest.AnyOfPrerequisites)
		{
			if (CompletedQuests.Contains(Opt))
			{
				bAnyMet = true;
				break;
			}
		}
		if (!bAnyMet)
		{
			return false;
		}
	}
	return true;
}

bool OutpostQuestRules::IsOneTimeWorldEvent(FName EventName)
{
	return EventName == TEXT("luke_oeffnen")
		|| EventName == TEXT("raeumer_schieben")
		|| EventName == TEXT("uhr_starten")
		|| EventName == TEXT("boden_brechen")
		|| EventName == TEXT("aufzug_freigeben");
}

FName OutpostQuestRules::MakeWorldEventFlagName(FName EventName)
{
	return EventName.IsNone()
		? NAME_None
		: FName(*FString::Printf(TEXT("Event:%s"), *EventName.ToString()));
}

void OutpostQuestRules::DispatchNamedWorldEvent(UWorld* World, FName EventName, int32 Count, bool bBypassOnceFlag)
{
	if (!World || EventName.IsNone())
	{
		return;
	}

	const bool bOneTime = IsOneTimeWorldEvent(EventName);
	const FName EventFlag = bOneTime ? MakeWorldEventFlagName(EventName) : NAME_None;
	UOutpostSaveSubsystem* Save = (bOneTime && World->GetNetMode() != NM_DedicatedServer)
		? UOutpostSaveSubsystem::Find(World)
		: nullptr;
	if (bOneTime && !bBypassOnceFlag && Save && Save->HasFlag(EventFlag))
	{
		UE_LOG(LogTemp, Verbose, TEXT("outpost.Quest: skipping already-completed one-time event '%s'"), *EventName.ToString());
		return;
	}

	bool bDispatched = false;
	if (EventName == TEXT("luke_oeffnen"))
	{
		bDispatched = AOutpostEvents::luke_oeffnen(World);
	}
	else if (EventName == TEXT("raeumer_schieben"))
	{
		bDispatched = AOutpostEvents::raeumer_schieben(World);
	}
	else if (EventName == TEXT("uhr_starten"))
	{
		bDispatched = AOutpostEvents::uhr_starten(World);
	}
	else if (EventName == TEXT("glocke_schlagen"))
	{
		bDispatched = AOutpostEvents::glocke_schlagen(World, FMath::Clamp(Count <= 0 ? 1 : Count, 1, 3));
	}
	else if (EventName == TEXT("boden_brechen"))
	{
		bDispatched = AOutpostEvents::boden_brechen(World);
	}
	else if (EventName == TEXT("aufzug_freigeben"))
	{
		bDispatched = AOutpostLift::TriggerBroodmotherDead(World, 0);
		for (TActorIterator<AOutpostLift> It(World); It; ++It)
		{
			if (It->HasAuthority() && !It->IsBossDead())
			{
				It->ActivateAfterBossDead();
				bDispatched = true;
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: unknown world event '%s'"), *EventName.ToString());
	}

	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(World))
	{
		QuestSys->RecordWorldEvent(EventName, Count);
		if (bOneTime && Save && !bBypassOnceFlag)
		{
			// Proximity-only one-time events (raeumer_schieben) flush immediately; objective-bound events persist with the objective save.
			const bool bSaveNow = (EventName == TEXT("raeumer_schieben")) && QuestSys->IsAutoSaveEnabled();
			Save->SetFlag(EventFlag, bSaveNow);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("OUTPOST_WORLD_EVENT name=%s count=%d dispatched=%d"),
		*EventName.ToString(), Count, bDispatched ? 1 : 0);
}

bool OutpostQuestRules::AreReplicatedSummariesEqual(const FOutpostReplicatedQuestSummary& A, const FOutpostReplicatedQuestSummary& B)
{
	if (A.PlayerKey != B.PlayerKey
		|| A.PartyId != B.PartyId
		|| A.bIsPartyLeader != B.bIsPartyLeader
		|| A.bHasPendingPartyInvite != B.bHasPendingPartyInvite
		|| A.PendingInviteId != B.PendingInviteId
		|| A.PendingInviteFromName != B.PendingInviteFromName
		|| FMath::CeilToInt(FMath::Max(0.f, A.PendingInviteRemainingSeconds)) != FMath::CeilToInt(FMath::Max(0.f, B.PendingInviteRemainingSeconds))
		|| A.PrimaryQuestId != B.PrimaryQuestId
		|| A.PrimaryObjectiveId != B.PrimaryObjectiveId
		|| A.QuestTitleEn != B.QuestTitleEn
		|| A.QuestTitleDe != B.QuestTitleDe
		|| A.ObjectiveLabelEn != B.ObjectiveLabelEn
		|| A.ObjectiveLabelDe != B.ObjectiveLabelDe
		|| A.ProgressCurrent != B.ProgressCurrent
		|| A.ProgressRequired != B.ProgressRequired
		|| A.bHasTargetLocation != B.bHasTargetLocation
		|| !A.TargetLocation.Equals(B.TargetLocation, 1.f)
		|| A.PrimaryTargetKind != B.PrimaryTargetKind
		|| !FMath::IsNearlyEqual(A.PrimarySearchRadiusCm, B.PrimarySearchRadiusCm, 1.f)
		|| A.PrimaryMapLayer != B.PrimaryMapLayer
		|| A.bHideInHud != B.bHideInHud
		|| A.ActiveQuestCount != B.ActiveQuestCount
		|| A.CompletedQuestCount != B.CompletedQuestCount
		|| A.TotalQuestCount != B.TotalQuestCount
		|| A.CompletedSideQuestCount != B.CompletedSideQuestCount
		|| A.TotalSideQuestCount != B.TotalSideQuestCount
		|| A.bInSafeConversation != B.bInSafeConversation
		|| A.bCampaignEnded != B.bCampaignEnded
		|| A.bEndingSeen != B.bEndingSeen
		|| A.bShouldShowEnding != B.bShouldShowEnding
		|| A.EndingId != B.EndingId
		|| A.EndingTitleEn != B.EndingTitleEn
		|| A.EndingTitleDe != B.EndingTitleDe
		|| A.ClaimedSupplyCrateIds != B.ClaimedSupplyCrateIds)
	{
		return false;
	}
	if (A.ActiveDialog.LineId != B.ActiveDialog.LineId
		|| A.ActiveDialog.Serial != B.ActiveDialog.Serial
		|| A.ActiveDialog.bWaitingForChoice != B.ActiveDialog.bWaitingForChoice
		|| A.ActiveDialog.bIsSafeConversation != B.ActiveDialog.bIsSafeConversation
		|| !FMath::IsNearlyEqual(A.ActiveDialog.ServerEndTimeSeconds, B.ActiveDialog.ServerEndTimeSeconds, 0.05))
	{
		return false;
	}
	if (A.EndingHorizon.LitCount != B.EndingHorizon.LitCount
		|| A.EndingHorizon.bForbearanceLit != B.EndingHorizon.bForbearanceLit
		|| A.EndingHorizon.bDeepKindnessLit != B.EndingHorizon.bDeepKindnessLit
		|| A.EndingHorizon.bSafeArrivalLit != B.EndingHorizon.bSafeArrivalLit)
	{
		return false;
	}
	if (A.PartyMembers.Num() != B.PartyMembers.Num())
	{
		return false;
	}
	for (int32 i = 0; i < A.PartyMembers.Num(); ++i)
	{
		const FOutpostReplicatedPartyMember& MA = A.PartyMembers[i];
		const FOutpostReplicatedPartyMember& MB = B.PartyMembers[i];
		if (MA.DisplayName != MB.DisplayName
			|| FMath::RoundToInt(MA.Health) != FMath::RoundToInt(MB.Health)
			|| FMath::RoundToInt(MA.MaxHealth) != FMath::RoundToInt(MB.MaxHealth)
			|| MA.bIsLeader != MB.bIsLeader
			|| MA.bAlive != MB.bAlive
			|| MA.bDowned != MB.bDowned
			|| MA.bConnected != MB.bConnected
			|| MA.bIsSelf != MB.bIsSelf)
		{
			return false;
		}
	}
	if (A.TrackedQuests.Num() != B.TrackedQuests.Num())
	{
		return false;
	}
	for (int32 i = 0; i < A.TrackedQuests.Num(); ++i)
	{
		const FOutpostTrackedQuestRef& TA = A.TrackedQuests[i];
		const FOutpostTrackedQuestRef& TB = B.TrackedQuests[i];
		if (TA.TrackSlot != TB.TrackSlot
			|| TA.EntryId != TB.EntryId
			|| TA.bIsMain != TB.bIsMain
			|| TA.ActiveStepEn != TB.ActiveStepEn
			|| TA.ProgressCurrent != TB.ProgressCurrent
			|| TA.ProgressRequired != TB.ProgressRequired
			|| TA.bHasTarget != TB.bHasTarget
			|| TA.PrimaryTarget.Kind != TB.PrimaryTarget.Kind
			|| TA.PrimaryTarget.MapLayer != TB.PrimaryTarget.MapLayer
			|| !TA.PrimaryTarget.LocationCm.Equals(TB.PrimaryTarget.LocationCm, 1.f))
		{
			return false;
		}
	}
	if (A.ActionableInteractTargets.Num() != B.ActionableInteractTargets.Num())
	{
		return false;
	}
	for (int32 i = 0; i < A.ActionableInteractTargets.Num(); ++i)
	{
		const FOutpostReplicatedInteractTarget& IA = A.ActionableInteractTargets[i];
		const FOutpostReplicatedInteractTarget& IB = B.ActionableInteractTargets[i];
		if (IA.QuestId != IB.QuestId
			|| IA.ObjectiveId != IB.ObjectiveId
			|| IA.PartId != IB.PartId
			|| IA.PriorityTier != IB.PriorityTier
			|| !IA.LocationCm.Equals(IB.LocationCm, 1.f)
			|| !FMath::IsNearlyEqual(IA.RadiusCm, IB.RadiusCm, 1.f)
			|| IA.LabelEn != IB.LabelEn
			|| IA.LabelDe != IB.LabelDe)
		{
			return false;
		}
	}
	return true;
}

// ============================================================================
// AOutpostQuestState (replicated to all clients and late joiners)
// ============================================================================

AOutpostQuestState::AOutpostQuestState()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AOutpostQuestState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostQuestState, WorldTags);
	DOREPLIFETIME(AOutpostQuestState, WaveState);
	DOREPLIFETIME(AOutpostQuestState, LightState);
	DOREPLIFETIME(AOutpostQuestState, EndingState);
	DOREPLIFETIME(AOutpostQuestState, EndingHorizonState);
	DOREPLIFETIME(AOutpostQuestState, DialogState);
	DOREPLIFETIME(AOutpostQuestState, PlayerSummaries);
	DOREPLIFETIME(AOutpostQuestState, AppliedCoreEvents);
}

void AOutpostQuestState::BeginPlay()
{
	Super::BeginPlay();
	if (LightState.Revision > 0)
	{
		ApplyLightStateLocally();
	}
	if (DialogState.Serial > 0)
	{
		ApplyDialogStateLocally();
	}
}

AOutpostQuestState* AOutpostQuestState::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	if (TActorIterator<AOutpostQuestState> It(World); It)
	{
		return *It;
	}
	return nullptr;
}

void AOutpostQuestState::SetWorldTags(const FGameplayTagContainer& InTags)
{
	if (!HasAuthority() || WorldTags == InTags) return;
	WorldTags = InTags;
	ForceNetUpdate();
}

void AOutpostQuestState::SetWaveState(const FOutpostReplicatedWaveState& InWaveState)
{
	if (!HasAuthority()) return;
	const bool bSame = WaveState.WaveId == InWaveState.WaveId
		&& WaveState.bActive == InWaveState.bActive
		&& WaveState.bWarningPhase == InWaveState.bWarningPhase
		&& WaveState.bWaitingForResume == InWaveState.bWaitingForResume
		&& WaveState.bFailed == InWaveState.bFailed
		&& WaveState.bWon == InWaveState.bWon
		&& WaveState.CurrentStageIndex == InWaveState.CurrentStageIndex
		&& WaveState.TotalStages == InWaveState.TotalStages
		&& WaveState.BellStrokes == InWaveState.BellStrokes
		&& FMath::CeilToInt(WaveState.WarningRemainingSeconds) == FMath::CeilToInt(InWaveState.WarningRemainingSeconds)
		&& WaveState.BreachCount == InWaveState.BreachCount
		&& WaveState.MaxBreaches == InWaveState.MaxBreaches
		&& WaveState.RemainingEnemies == InWaveState.RemainingEnemies
		&& FMath::CeilToInt(WaveState.RetryRemainingSeconds) == FMath::CeilToInt(InWaveState.RetryRemainingSeconds)
		&& WaveState.AttemptNumber == InWaveState.AttemptNumber
		&& WaveState.FailNoticeEn == InWaveState.FailNoticeEn;
	if (bSame) return;
	WaveState = InWaveState;
	ForceNetUpdate();
}

void AOutpostQuestState::SetLightState(const FOutpostReplicatedLightState& InLightState)
{
	if (!HasAuthority()) return;
	if (LightState.Revision == InLightState.Revision
		&& LightState.PresetName == InLightState.PresetName
		&& LightState.bHasLocation == InLightState.bHasLocation)
	{
		return;
	}
	LightState = InLightState;
	if (HasActorBegunPlay())
	{
		ApplyLightStateLocally();
	}
	ForceNetUpdate();
}

void AOutpostQuestState::SetEndingState(const FOutpostReplicatedEndingState& InEndingState)
{
	if (!HasAuthority()) return;
	if (EndingState.bEnded == InEndingState.bEnded
		&& EndingState.EndingId == InEndingState.EndingId
		&& EndingState.TitleEn == InEndingState.TitleEn
		&& EndingState.TitleDe == InEndingState.TitleDe)
	{
		return;
	}
	EndingState = InEndingState;
	ForceNetUpdate();
}

void AOutpostQuestState::SetEndingHorizonState(const FOutpostEndingHorizonState& InHorizonState)
{
	if (!HasAuthority()) return;
	const bool bChanged = EndingHorizonState.bForbearanceLit != InHorizonState.bForbearanceLit
		|| EndingHorizonState.bDeepKindnessLit != InHorizonState.bDeepKindnessLit
		|| EndingHorizonState.bSafeArrivalLit != InHorizonState.bSafeArrivalLit
		|| EndingHorizonState.LitCount != InHorizonState.LitCount;
	if (!bChanged) return;
	EndingHorizonState = InHorizonState;
	ForceNetUpdate();
	EndingHorizonChangedEvent.Broadcast(EndingHorizonState);
}

void AOutpostQuestState::OnRep_EndingHorizonState()
{
	EndingHorizonChangedEvent.Broadcast(EndingHorizonState);
}

void AOutpostQuestState::SetDialogState(const FOutpostReplicatedDialogState& InDialogState)
{
	if (!HasAuthority()) return;
	if (DialogState.LineId == InDialogState.LineId
		&& DialogState.Serial == InDialogState.Serial
		&& DialogState.bWaitingForChoice == InDialogState.bWaitingForChoice)
	{
		return;
	}
	DialogState = InDialogState;
	ForceNetUpdate();
}

void AOutpostQuestState::SetPlayerSummaries(const TArray<FOutpostReplicatedQuestSummary>& InSummaries)
{
	if (!HasAuthority()) return;
	bool bSame = (PlayerSummaries.Num() == InSummaries.Num());
	if (bSame)
	{
		for (int32 i = 0; i < PlayerSummaries.Num(); ++i)
		{
			if (!OutpostQuestRules::AreReplicatedSummariesEqual(PlayerSummaries[i], InSummaries[i]))
			{
				bSame = false;
				break;
			}
		}
	}
	if (bSame) return;
	PlayerSummaries = InSummaries;
	ForceNetUpdate();
	QuestStateChangedEvent.Broadcast();
}

void AOutpostQuestState::SetAppliedCoreEvents(const TArray<FName>& InEvents, bool bInstantReplay)
{
	if (!HasAuthority()) return;
	if (AppliedCoreEvents == InEvents && !bInstantReplay)
	{
		return;
	}
	AppliedCoreEvents = InEvents;
	if (AppliedCoreEvents.IsEmpty())
	{
		bHasReceivedInitialCoreEvents = false;
	}
	ForceNetUpdate();
	DispatchPendingCoreEvents(bInstantReplay);
}

void AOutpostQuestState::MulticastTransientCoreWorldEvent_Implementation(FName EventName)
{
	if (EventName.IsNone())
	{
		return;
	}
	// Never added to AppliedCoreEvents or NotifiedCoreEvents so it is repeatable, never persisted, and never replayed to late joiners.
	CoreWorldEventDelegate.Broadcast(EventName, false);
}

void AOutpostQuestState::DispatchPendingCoreEvents(bool bInstant)
{
	// First revert any previously notified core events that were removed (e.g. h8_brood_release on boss encounter reset).
	TArray<FName> RemovedEvents;
	for (FName PrevEvent : NotifiedCoreEvents)
	{
		if (!AppliedCoreEvents.Contains(PrevEvent))
		{
			RemovedEvents.Add(PrevEvent);
		}
	}
	for (FName RemovedEvent : RemovedEvents)
	{
		NotifiedCoreEvents.Remove(RemovedEvent);
		CoreWorldEventResetDelegate.Broadcast(RemovedEvent);
	}

	for (FName EventName : AppliedCoreEvents)
	{
		if (EventName.IsNone() || NotifiedCoreEvents.Contains(EventName))
		{
			continue;
		}
		NotifiedCoreEvents.Add(EventName);
		CoreWorldEventDelegate.Broadcast(EventName, bInstant);
	}
}

void AOutpostQuestState::OnRep_AppliedCoreEvents()
{
	// Late joiners receive all pre-existing events on initial replication with bInstant=true (no replay animation).
	const bool bIsInitialLateJoinSync = !bHasReceivedInitialCoreEvents;
	bHasReceivedInitialCoreEvents = true;
	DispatchPendingCoreEvents(bIsInitialLateJoinSync);
}

void AOutpostQuestState::OnRep_PlayerSummaries()
{
	RefreshLocalClientState();
}

void AOutpostQuestState::RefreshLocalClientState()
{
	if (HasActorBegunPlay() || (GetWorld() && GetWorld()->GetNetMode() == NM_Client))
	{
		ApplyLocalPlayerDialogFromSummaries();
	}
	QuestStateChangedEvent.Broadcast();
}

void AOutpostQuestState::ApplyLocalPlayerDialogFromSummaries()
{
	UWorld* World = GetWorld();
	UOutpostDialogSubsystem* Dialog = World ? UOutpostDialogSubsystem::Find(World) : nullptr;
	if (!World || !Dialog)
	{
		return;
	}
	// Resolve strictly the LOCAL controller's own player key; never fall back to another player's summary!
	const APlayerController* LocalPC = World->GetFirstPlayerController();
	if (!LocalPC || !LocalPC->IsLocalController())
	{
		return;
	}
	const FString LocalKey = UOutpostQuestSubsystem::ResolvePlayerKey(LocalPC);
	if (LocalKey.IsEmpty() && World->GetNetMode() != NM_Client)
	{
		return;
	}
	const FOutpostReplicatedQuestSummary* MySummary = FindPlayerSummary(LocalKey);
	if (!MySummary)
	{
		return;
	}
	const FOutpostReplicatedDialogState& Personal = MySummary->ActiveDialog;
	if (!Personal.LineId.IsNone() && Personal.Serial != 0)
	{
		Dialog->ApplyReplicatedDialog(
			Personal.LineId,
			Personal.Speaker,
			Personal.TextEn,
			Personal.TextDe,
			Personal.Priority,
			Personal.bRadio,
			Personal.DurationSeconds,
			Personal.ServerEndTimeSeconds,
			Personal.Serial,
			Personal.bWaitingForChoice,
			Personal.bIsSafeConversation);
	}
	else if (World->GetNetMode() == NM_Client)
	{
		Dialog->ClearReplicatedPersonalDialog();
	}
}

const FOutpostReplicatedQuestSummary* AOutpostQuestState::FindPlayerSummary(const FString& PlayerKey) const
{
	// KO1-N8 & N9: Prefer owner-only replicated personal summary on the player's own UOutpostQuestControllerComponent
	// so personal objectives, party, invites and PlayerKey are never broadcast to other clients.
	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* LocalPC = World->GetFirstPlayerController(); LocalPC && LocalPC->IsLocalController())
		{
			if (const UOutpostQuestControllerComponent* LocalCtrl = LocalPC->FindComponentByClass<UOutpostQuestControllerComponent>();
				LocalCtrl && LocalCtrl->HasPersonalQuestSummary())
			{
				const FString LocalKey = UOutpostQuestSubsystem::ResolvePlayerKey(LocalPC);
				if ((World->GetNetMode() == NM_Client && PlayerKey.IsEmpty())
					|| (!PlayerKey.IsEmpty() && LocalKey.Equals(PlayerKey, ESearchCase::IgnoreCase)))
				{
					return &LocalCtrl->GetPersonalQuestSummary();
				}
			}
		}
		if (HasAuthority() && !PlayerKey.IsEmpty())
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (const APlayerController* PC = It->Get())
				{
					if (UOutpostQuestSubsystem::ResolvePlayerKey(PC).Equals(PlayerKey, ESearchCase::IgnoreCase))
					{
						if (const UOutpostQuestControllerComponent* Ctrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>();
							Ctrl && Ctrl->HasPersonalQuestSummary())
						{
							return &Ctrl->GetPersonalQuestSummary();
						}
					}
				}
			}
		}
	}
	for (const FOutpostReplicatedQuestSummary& S : PlayerSummaries)
	{
		if (S.PlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase))
		{
			return &S;
		}
	}
	return nullptr;
}

void AOutpostQuestState::OnRep_LightState()
{
	if (HasActorBegunPlay())
	{
		ApplyLightStateLocally();
	}
}

void AOutpostQuestState::OnRep_DialogState()
{
	if (HasActorBegunPlay())
	{
		ApplyDialogStateLocally();
	}
}

void AOutpostQuestState::ApplyLightStateLocally()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || LightState.PresetName.IsNone())
	{
		return;
	}

	if (LightState.bHasLocation)
	{
		if (!DynamicEventLight)
		{
			DynamicEventLight = NewObject<UPointLightComponent>(this);
			DynamicEventLight->SetMobility(EComponentMobility::Movable);
			DynamicEventLight->SetupAttachment(RootComponent);
			DynamicEventLight->SetUseInverseSquaredFalloff(false);
			DynamicEventLight->SetLightFalloffExponent(2.0f);
			DynamicEventLight->SetAttenuationRadius(2600.f);
			DynamicEventLight->SetCastShadows(false);
			DynamicEventLight->RegisterComponent();
		}
		DynamicEventLight->SetWorldLocation(LightState.Location);
		DynamicEventLight->SetLightColor(LightState.Color);
		DynamicEventLight->SetIntensity(FMath::Max(0.f, LightState.Intensity));
		return;
	}

	// Global directional sunlight adjustment (day / night / finished outpost)
	for (TActorIterator<AOutpostArena> It(World); It; ++It)
	{
		if (UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>())
		{
			Sun->SetLightColor(LightState.Color);
			Sun->SetIntensity(FMath::Max(0.1f, LightState.Intensity));
		}
	}
}

void AOutpostQuestState::ApplyDialogStateLocally()
{
	const UWorld* World = GetWorld();
	// On multiplayer clients, the global DialogState channel carries ONLY shared combat callouts (Priority <= 25);
	// personal quest/story lines arrive strictly through the local player's own PlayerSummary.ActiveDialog!
	if (World && World->GetNetMode() == NM_Client && DialogState.Priority > OutpostDialogRules::PriorityCallout)
	{
		return;
	}
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->ApplyReplicatedDialog(
			DialogState.LineId,
			DialogState.Speaker,
			DialogState.TextEn,
			DialogState.TextDe,
			DialogState.Priority,
			DialogState.bRadio,
			DialogState.DurationSeconds,
			DialogState.ServerEndTimeSeconds,
			DialogState.Serial);
	}
}

// ============================================================================
// UOutpostQuestData
// ============================================================================

void UOutpostQuestData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("quests.json");
	FString Error;
	bLoaded = OutpostQuestRules::ParseQuestFile(Path, QuestFile, &Error);
	if (!bLoaded)
	{
		UE_LOG(LogTemp, Error, TEXT("outpost: failed to load quests.json: %s"), *Error);
		return;
	}

	GroupIdToIndex.Reset();
	for (int32 i = 0; i < QuestFile.Groups.Num(); ++i)
	{
		GroupIdToIndex.Add(QuestFile.Groups[i].Id, i);
	}
	QuestIdToIndex.Reset();
	for (int32 i = 0; i < QuestFile.Quests.Num(); ++i)
	{
		QuestIdToIndex.Add(QuestFile.Quests[i].Id, i);
	}
	WaveIdToIndex.Reset();
	for (int32 i = 0; i < QuestFile.Waves.Num(); ++i)
	{
		WaveIdToIndex.Add(QuestFile.Waves[i].Id, i);
	}
	SupplyCrateIdToIndex.Reset();
	for (int32 i = 0; i < QuestFile.SupplyCrates.Num(); ++i)
	{
		SupplyCrateIdToIndex.Add(QuestFile.SupplyCrates[i].Id, i);
	}

	RegisterGameplayTags();
	UE_LOG(LogTemp, Display, TEXT("outpost: loaded quests.json (%d quests, %d waves, %d supply crates)"),
		QuestFile.Quests.Num(), QuestFile.Waves.Num(), QuestFile.SupplyCrates.Num());
}

void UOutpostQuestData::RegisterGameplayTags()
{
	// Review a736475 Finding 5: GameplayTags are declared in Config/DefaultGameplayTags.ini so we NEVER call
	// AddNativeGameplayTag() late during gameplay/subsystem init — only resolve existing tags here.
	auto LookupTag = [](const FString& TagStr) -> FGameplayTag
	{
		return ResolveRegisteredGameplayTag(TagStr);
	};
	auto VerifyEffects = [&LookupTag](const TArray<FOutpostQuestEffectDef>& Effects)
	{
		for (const FOutpostQuestEffectDef& E : Effects)
		{
			if (E.Type == EOutpostEffectType::AddWorldTag || E.Type == EOutpostEffectType::AddPlayerTag)
			{
				LookupTag(E.Target);
			}
			if (!E.EnemyTag.IsEmpty())
			{
				LookupTag(E.EnemyTag);
			}
		}
	};

	for (const FOutpostWaveConfigDef& W : QuestFile.Waves)
	{
		LookupTag(W.ClockRepairTag);
		LookupTag(W.EastGunRepairTag);
		LookupTag(W.SpeakersRepairTag);
		LookupTag(W.SkipPausePlayerTag);
		VerifyEffects(W.OnFailEffects);
		VerifyEffects(W.OnWinEffects);
		for (const FOutpostWaveStageDef& S : W.Stages)
		{
			VerifyEffects(S.OnWarningEffects);
			VerifyEffects(S.OnStartEffects);
			VerifyEffects(S.OnCompleteEffects);
			for (const FOutpostWaveSpawnDef& Sp : S.Spawns)
			{
				LookupTag(Sp.Tag);
			}
		}
	}

	for (FOutpostQuestDef& Q : QuestFile.Quests)
	{
		Q.QuestTag = LookupTag(Q.TagString);
		VerifyEffects(Q.OnStart);
		VerifyEffects(Q.OnComplete);
		for (const FOutpostQuestObjectiveDef& O : Q.Objectives)
		{
			LookupTag(O.InteractTag);
			LookupTag(O.EnemyTag);
			VerifyEffects(O.OnStart);
			VerifyEffects(O.OnComplete);
			VerifyEffects(O.EncounterSpawns);
			for (const FOutpostProximityTriggerDef& P : O.ProximityTriggers)
			{
				VerifyEffects(P.Effects);
			}
			for (const FOutpostHealthTriggerDef& H : O.HealthTriggers)
			{
				VerifyEffects(H.Effects);
			}
		}
	}
}

const UOutpostQuestData* UOutpostQuestData::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostQuestData>() : nullptr;
}

const UOutpostQuestData& UOutpostQuestData::Get(const UObject* WorldContext)
{
	const UOutpostQuestData* Data = Find(WorldContext);
	checkf(Data != nullptr, TEXT("UOutpostQuestData::Get requires a valid WorldContext"));
	return *Data;
}

const FOutpostQuestGroupDef* UOutpostQuestData::FindGroup(FName GroupId) const
{
	if (const int32* Idx = GroupIdToIndex.Find(GroupId))
	{
		return &QuestFile.Groups[*Idx];
	}
	return nullptr;
}

const FOutpostQuestDef* UOutpostQuestData::FindQuest(FName QuestId) const
{
	if (const int32* Idx = QuestIdToIndex.Find(QuestId))
	{
		return &QuestFile.Quests[*Idx];
	}
	return nullptr;
}

const FOutpostWaveConfigDef* UOutpostQuestData::FindWave(FName WaveId) const
{
	if (const int32* Idx = WaveIdToIndex.Find(WaveId))
	{
		return &QuestFile.Waves[*Idx];
	}
	return nullptr;
}

const FOutpostSupplyCrateDef* UOutpostQuestData::FindSupplyCrate(FName CrateId) const
{
	if (const int32* Idx = SupplyCrateIdToIndex.Find(CrateId))
	{
		return &QuestFile.SupplyCrates[*Idx];
	}
	return nullptr;
}

int32 UOutpostQuestData::CountMainQuests() const
{
	int32 Count = 0;
	for (const FOutpostQuestDef& Q : QuestFile.Quests)
	{
		if (Q.Category.IsEmpty() || Q.Category.Equals(TEXT("main"), ESearchCase::IgnoreCase))
		{
			Count++;
		}
	}
	return Count;
}

FVector UOutpostQuestData::ResolveLocation(const UObject* WorldContext, const FString& MarkerName, const FVector& FallbackLocation)
{
	if (!MarkerName.IsEmpty())
	{
		if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(WorldContext); Graybox && Graybox->IsLoaded())
		{
			for (const FOutpostGrayboxMarker& M : Graybox->Markers())
			{
				if (M.Name.Equals(MarkerName, ESearchCase::IgnoreCase))
				{
					return M.Pos;
				}
			}
		}
	}
	return FallbackLocation;
}

// ============================================================================
// UOutpostQuestSubsystem (server authoritative, multiplayer, data-driven)
// ============================================================================

void UOutpostQuestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UOutpostQuestSubsystem::HandlePostLogin);
	LogoutHandle = FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &UOutpostQuestSubsystem::HandleLogout);
}

void UOutpostQuestSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IsServerWorld())
	{
		EnsureQuestStateActor();
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(&InWorld))
		{
			DialogFinishedHandle = Dialog->OnLineFinished().AddUObject(this, &UOutpostQuestSubsystem::HandleDialogLineFinished);
			PlayerDialogFinishedHandle = Dialog->OnPlayerLineFinished().AddUObject(this, &UOutpostQuestSubsystem::HandlePlayerDialogLineFinished);
			PlayerDialogGestureHandle = Dialog->OnPlayerDialogGesture().AddUObject(this, &UOutpostQuestSubsystem::HandlePlayerDialogGesture);
		}
		bArenaGatesReady = AOutpostGate::FindGate(&InWorld, TEXT("sperre_osttor")) != nullptr;
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(&InWorld))
		{
			BeforeSaveHandle = Save->OnBeforeSave().AddUObject(this, &UOutpostQuestSubsystem::HandleBeforeSave);
		}
		// Register any already-connected & authenticated local or server player controllers.
		const AOutpostGameMode* OutpostGM = InWorld.GetAuthGameMode<AOutpostGameMode>();
		for (FConstPlayerControllerIterator It = InWorld.GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (OutpostGM && !OutpostGM->IsPlayerAuthenticated(PC))
				{
					continue;
				}
				RegisterOrRestorePlayer(ResolvePlayerKey(PC));
			}
		}
		SyncReplicatedState();
	}
}

void UOutpostQuestSubsystem::Deinitialize()
{
	// Flush per-player server quest progress before server shutdown/restart so no progress is lost.
	if (IsServerWorld() && UsePerPlayerServerStorage() && bAutoSaveEnabled)
	{
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (HasUniqueServerPlayerKey(Pair.Key))
			{
				SavePlayerProgressToSaveSubsystem(Pair.Key);
			}
		}
	}
	if (BeforeSaveHandle.IsValid())
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			Save->OnBeforeSave().Remove(BeforeSaveHandle);
		}
		BeforeSaveHandle.Reset();
	}
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->OnLineFinished().Remove(DialogFinishedHandle);
		Dialog->OnPlayerLineFinished().Remove(PlayerDialogFinishedHandle);
		Dialog->OnPlayerDialogGesture().Remove(PlayerDialogGestureHandle);
	}
	DialogFinishedHandle.Reset();
	PlayerDialogFinishedHandle.Reset();
	PlayerDialogGestureHandle.Reset();
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	FGameModeEvents::OnGameModeLogoutEvent().Remove(LogoutHandle);
	PostLoginHandle.Reset();
	LogoutHandle.Reset();
	Super::Deinitialize();
}

TStatId UOutpostQuestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostQuestSubsystem, STATGROUP_Tickables);
}

UOutpostQuestSubsystem* UOutpostQuestSubsystem::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostQuestSubsystem>() : nullptr;
}

bool UOutpostQuestSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UOutpostQuestSubsystem::EnsureQuestStateActor()
{
	if (!IsServerWorld() || QuestStateActor.IsValid())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (AOutpostQuestState* Existing = AOutpostQuestState::Find(World))
	{
		QuestStateActor = Existing;
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	QuestStateActor = World->SpawnActor<AOutpostQuestState>(AOutpostQuestState::StaticClass(), FTransform::Identity, Params);
}

FString UOutpostQuestSubsystem::ResolvePlayerKey(const AController* Controller)
{
	if (!Controller)
	{
		return TEXT("local");
	}
	// KO1-N2-2: Check server-side GameMode session auth FIRST so ResolvePlayerKey works during RegisterAuthenticatedPlayer
	// before UOutpostInventoryComponent::InitializeLoadout populates OwnerPlayerId.
	if (const UWorld* World = Controller->GetWorld())
	{
		if (const AOutpostGameMode* OutpostGM = World->GetAuthGameMode<AOutpostGameMode>())
		{
			const FString AuthKey = OutpostGM->GetAuthenticatedPlayerKey(Controller);
			if (!AuthKey.IsEmpty())
			{
				return AuthKey;
			}
		}
	}
	// Primary source of truth on clients / solo: authenticated session identity from PlayerState inventory.
	if (const AOutpostPlayerState* OutpostPS = AOutpostPlayerState::FromController(Controller))
	{
		if (const UOutpostInventoryComponent* Inv = OutpostPS->GetInventory(); Inv && !Inv->GetOwnerPlayerId().IsEmpty())
		{
			return Inv->GetOwnerPlayerId();
		}
	}
	if (const UWorld* World = Controller->GetWorld(); World && World->GetNetMode() == NM_Standalone)
	{
		const AOutpostGameMode* OutpostGM = World->GetAuthGameMode<AOutpostGameMode>();
		if (!OutpostGM || OutpostGM->IsPlayerAuthenticated(Controller))
		{
			return TEXT("local");
		}
	}
	if (const APlayerState* PS = Controller->PlayerState)
	{
		const FUniqueNetIdRepl& NetId = PS->GetUniqueId();
		if (NetId.IsValid())
		{
			const FString IdStr = NetId.ToString();
			if (!IdStr.IsEmpty())
			{
				return IdStr;
			}
		}
		const FString Name = PS->GetPlayerName();
		if (!Name.IsEmpty())
		{
			return Name;
		}
		return FString::Printf(TEXT("Player_%d"), PS->GetPlayerId());
	}
	return Controller->GetName();
}

FString UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(const AOutpostCharacter* Character)
{
	if (!Character)
	{
		return TEXT("local");
	}
	if (const AController* Ctrl = Character->GetController())
	{
		if (const UWorld* World = Ctrl->GetWorld())
		{
			if (const AOutpostGameMode* OutpostGM = World->GetAuthGameMode<AOutpostGameMode>())
			{
				const FString AuthKey = OutpostGM->GetAuthenticatedPlayerKey(Ctrl);
				if (!AuthKey.IsEmpty())
				{
					return AuthKey;
				}
			}
		}
	}
	if (const AOutpostPlayerState* OutpostPS = AOutpostPlayerState::FromPawn(Character))
	{
		if (const UOutpostInventoryComponent* Inv = OutpostPS->GetInventory(); Inv && !Inv->GetOwnerPlayerId().IsEmpty())
		{
			return Inv->GetOwnerPlayerId();
		}
	}
	if (const AController* Ctrl = Character->GetController())
	{
		return ResolvePlayerKey(Ctrl);
	}
	if (const APlayerState* PS = Character->GetPlayerState())
	{
		const FUniqueNetIdRepl& NetId = PS->GetUniqueId();
		if (NetId.IsValid() && !NetId.ToString().IsEmpty())
		{
			return NetId.ToString();
		}
		if (!PS->GetPlayerName().IsEmpty())
		{
			return PS->GetPlayerName();
		}
		return FString::Printf(TEXT("Player_%d"), PS->GetPlayerId());
	}
	return Character->GetName();
}

void UOutpostQuestSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !NewPlayer)
	{
		return;
	}
	// On authenticated multiplayer servers, wait until AOutpostGameMode::RegisterAuthenticatedPlayer establishes the verified IdentityHash.
	if (const AOutpostGameMode* OutpostGM = Cast<AOutpostGameMode>(GameMode); OutpostGM && !OutpostGM->IsPlayerAuthenticated(NewPlayer))
	{
		return;
	}
	EnsureQuestStateActor();
	RegisterOrRestorePlayer(ResolvePlayerKey(NewPlayer));
}

void UOutpostQuestSubsystem::HandleLogout(AGameModeBase* GameMode, AController* Exiting)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !Exiting)
	{
		return;
	}
	NotifyPlayerDisconnected(ResolvePlayerKey(Exiting));
}

bool UOutpostQuestSubsystem::IsSoloMainMenuActive() const
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone)
	{
		return false; // Multiplayer servers always keep running.
	}
	if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World))
	{
		return Menu->IsSoloMainMenuSimulationHeld(World);
	}
	return false;
}

void UOutpostQuestSubsystem::RegisterOrRestorePlayer(const FString& PlayerKey, int32 DefaultPartyId)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return;
	}
	// Hold solo story/wave/dialog startup until the player actually leaves the Main Menu via "Spielen".
	if (IsSoloMainMenuActive())
	{
		bPausedForSoloMainMenu = true;
		const bool bAlreadyQueued = PendingMenuStartPlayers.ContainsByPredicate(
			[&PlayerKey](const TPair<FString, int32>& P) { return P.Key.Equals(PlayerKey, ESearchCase::IgnoreCase); });
		if (!bAlreadyQueued)
		{
			PendingMenuStartPlayers.Emplace(PlayerKey, DefaultPartyId);
		}
		return;
	}
	EnsureQuestStateActor();

	FPlayerProgress* Existing = PlayersByKey.Find(PlayerKey);
	if (Existing)
	{
		// Reconnect: restore complete quest and objective state without losing anything.
		Existing->bConnected = true;
		if (const bool* PendingDecline = PendingDeclinePartyInvitesByKey.Find(PlayerKey))
		{
			Existing->bDeclinePartyInvites = *PendingDecline;
		}
		EvaluateAutoStartQuests(*Existing, true);
		bStateDirty = true;
		SyncReplicatedState();
		return;
	}

	FPlayerProgress& Created = PlayersByKey.Add(PlayerKey);
	Created.PlayerKey = PlayerKey;
	Created.PartyId = DefaultPartyId;
	Created.bConnected = true;
	if (const bool* PendingDecline = PendingDeclinePartyInvitesByKey.Find(PlayerKey))
	{
		Created.bDeclinePartyInvites = *PendingDecline;
	}

	if (PrimarySavedPlayerKey.IsEmpty() && !UsePerPlayerServerStorage())
	{
		PrimarySavedPlayerKey = PlayerKey;
	}

	// On multiplayer servers, load this player's dedicated per-player quest save file before starting fresh at H1.
	if (UsePerPlayerServerStorage() && bAutoSaveEnabled && HasUniqueServerPlayerKey(PlayerKey))
	{
		if (LoadPlayerProgressFromSaveSubsystem(PlayerKey, false))
		{
			return;
		}
	}

	// On first local login in solo play, restore saved progress from UOutpostSaveSubsystem if present.
	if (!UsePerPlayerServerStorage() && !bInitialSaveChecked && ShouldAutoPersistForPlayer(PlayerKey))
	{
		bInitialSaveChecked = true;
		if (const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			const FOutpostQuestProgressSave& Saved = Save->GetQuestProgress();
			if (!Saved.CompletedQuests.IsEmpty() || !Saved.ActiveQuestId.IsNone() || !Saved.Flags.IsEmpty())
			{
				if (LoadPlayerProgressFromSaveSubsystem(PlayerKey, false))
				{
					return;
				}
			}
		}
	}

	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (Data && Data->IsLoaded())
	{
		for (FName EntryId : Data->File().EntryQuestIds)
		{
			if (const FOutpostQuestDef* Def = Data->FindQuest(EntryId))
			{
				StartQuestForPlayer(Created, *Def, true);
			}
		}
		EvaluateAutoStartQuests(Created, true);
	}
	bStateDirty = true;
	SyncReplicatedState();
}

void UOutpostQuestSubsystem::NotifyPlayerDisconnected(const FString& PlayerKey)
{
	CancelShootingRangeForPlayer(PlayerKey, true);
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		// I6a rule: disconnect cleanly ends any active conversation without hanging or losing quest consequences.
		Dialog->EndConversationCleanlyForPlayer(PlayerKey, FName(TEXT("disconnect")));
	}
	if (FPlayerProgress* Existing = PlayersByKey.Find(PlayerKey))
	{
		// Persist per-player server quest progress before disconnect so a server restart keeps their exact progress.
		if (UsePerPlayerServerStorage() && ShouldAutoPersistForPlayer(PlayerKey))
		{
			SavePlayerProgressToSaveSubsystem(PlayerKey);
		}
		// Cancel pending party invites involving the disconnecting player, but KEEP their party membership for seamless reconnect!
		PendingPartyInvites.RemoveAll([&PlayerKey](const FPendingPartyInvite& Inv)
		{
			return Inv.InviterKey.Equals(PlayerKey, ESearchCase::IgnoreCase)
				|| Inv.TargetKey.Equals(PlayerKey, ESearchCase::IgnoreCase);
		});
		Existing->bConnected = false;
		bStateDirty = true;
	}
}

void UOutpostQuestSubsystem::SetPlayerParty(const FString& PlayerKey, int32 NewPartyId)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return;
	}
	if (!PlayersByKey.Contains(PlayerKey))
	{
		RegisterOrRestorePlayer(PlayerKey, NewPartyId);
		if (NewPartyId > 0)
		{
			FPartyRecord& Rec = PartiesById.FindOrAdd(NewPartyId);
			Rec.PartyId = NewPartyId;
			if (Rec.LeaderPlayerKey.IsEmpty()) { Rec.LeaderPlayerKey = PlayerKey; }
			Rec.MemberKeys.AddUnique(PlayerKey);
			SyncPlayerStatePartyIds();
		}
		return;
	}
	const int32 OldPartyId = PlayersByKey[PlayerKey].PartyId;
	if (OldPartyId == NewPartyId)
	{
		if (NewPartyId > 0)
		{
			FPartyRecord& Rec = PartiesById.FindOrAdd(NewPartyId);
			Rec.PartyId = NewPartyId;
			if (Rec.LeaderPlayerKey.IsEmpty()) { Rec.LeaderPlayerKey = PlayerKey; }
			Rec.MemberKeys.AddUnique(PlayerKey);
		}
		return;
	}
	if (OldPartyId > 0)
	{
		if (FPartyRecord* OldRec = PartiesById.Find(OldPartyId))
		{
			OldRec->MemberKeys.RemoveAll([&PlayerKey](const FString& K) { return K.Equals(PlayerKey, ESearchCase::IgnoreCase); });
			if (OldRec->MemberKeys.IsEmpty())
			{
				PartiesById.Remove(OldPartyId);
			}
			else if (OldRec->LeaderPlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase))
			{
				OldRec->LeaderPlayerKey = OldRec->MemberKeys[0];
			}
		}
	}
	PlayersByKey[PlayerKey].PartyId = NewPartyId;
	if (NewPartyId > 0)
	{
		FPartyRecord& NewRec = PartiesById.FindOrAdd(NewPartyId);
		NewRec.PartyId = NewPartyId;
		if (NewRec.LeaderPlayerKey.IsEmpty())
		{
			NewRec.LeaderPlayerKey = PlayerKey;
		}
		NewRec.MemberKeys.AddUnique(PlayerKey);
		NextPartyId = FMath::Max(NextPartyId, NewPartyId + 1);
	}
	SyncPlayerStatePartyIds();
	bStateDirty = true;
}

int32 UOutpostQuestSubsystem::GetPlayerParty(const FString& PlayerKey) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found ? Found->PartyId : 0;
}

FString UOutpostQuestSubsystem::SanitizePlayerDisplayName(const FString& RawName, int32 FallbackIndex)
{
	auto IsLikelySecretOrHash = [](const FString& Candidate) -> bool
	{
		const FString Trimmed = Candidate.TrimStartAndEnd();
		if (Trimmed.Len() == 40 || Trimmed.Len() == 64)
		{
			bool bAllHex = true;
			for (TCHAR Ch : Trimmed)
			{
				if (!((Ch >= TEXT('0') && Ch <= TEXT('9'))
					|| (Ch >= TEXT('a') && Ch <= TEXT('f'))
					|| (Ch >= TEXT('A') && Ch <= TEXT('F'))))
				{
					bAllHex = false;
					break;
				}
			}
			if (bAllHex) { return true; }
		}
		return Trimmed.Contains(TEXT("://")) || Trimmed.Contains(TEXT(":"));
	};

	const FString Trimmed = RawName.TrimStartAndEnd();
	if (!Trimmed.IsEmpty() && !IsLikelySecretOrHash(Trimmed))
	{
		return Trimmed.Left(20);
	}
	return FString::Printf(TEXT("Spare %d"), FMath::Max(1, FallbackIndex));
}

FString UOutpostQuestSubsystem::RedactPlayerKeyForLog(const FString& PlayerKey)
{
	if (PlayerKey.IsEmpty() || PlayerKey.Equals(TEXT("LocalPlayer"), ESearchCase::IgnoreCase))
	{
		return TEXT("local");
	}
	const uint32 ShortHash = FCrc::StrCrc32(*PlayerKey) % 10000u;
	return FString::Printf(TEXT("slot#%04u"), ShortHash);
}

FString UOutpostQuestSubsystem::ResolveSafePlayerDisplayName(const UWorld* World, const FString& PlayerKey, int32 FallbackIndex)
{
	if (World && !PlayerKey.IsEmpty())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (ResolvePlayerKey(PC).Equals(PlayerKey, ESearchCase::IgnoreCase))
				{
					if (const APlayerState* PS = PC->PlayerState)
					{
						const int32 FallbackId = PS->GetPlayerId() > 0 ? PS->GetPlayerId() : FallbackIndex;
						return SanitizePlayerDisplayName(PS->GetPlayerName(), FallbackId);
					}
					break;
				}
			}
		}
	}
	return FString::Printf(TEXT("Spare %d"), FMath::Max(1, FallbackIndex));
}

void UOutpostQuestSubsystem::SyncPlayerStatePartyIds() const
{
	const UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(PC))
			{
				const FString Key = ResolvePlayerKey(PC);
				PS->SetPartyId(GetPlayerParty(Key));
			}
		}
	}
}

bool UOutpostQuestSubsystem::InvitePlayerToParty(const FString& InviterKey, const FString& TargetKey, FString* OutReason)
{
	if (!IsServerWorld() || InviterKey.IsEmpty() || TargetKey.IsEmpty() || InviterKey.Equals(TargetKey, ESearchCase::IgnoreCase))
	{
		if (OutReason) { *OutReason = TEXT("invalid_players"); }
		return false;
	}
	const FPlayerProgress* Inviter = PlayersByKey.Find(InviterKey);
	const FPlayerProgress* Target = PlayersByKey.Find(TargetKey);
	if (!Inviter || !Target || !Inviter->bConnected || !Target->bConnected)
	{
		if (OutReason) { *OutReason = TEXT("player_offline"); }
		return false;
	}
	if (Target->PartyId > 0)
	{
		if (OutReason) { *OutReason = TEXT("target_in_party"); }
		return false;
	}
	if (Target->bDeclinePartyInvites)
	{
		if (OutReason) { *OutReason = TEXT("target_declines_invites"); }
		return false;
	}
	// KO1-N4: Never overwrite an existing pending invite for TargetKey.
	if (PendingPartyInvites.ContainsByPredicate([&TargetKey](const FPendingPartyInvite& Existing)
	{
		return Existing.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase);
	}))
	{
		if (OutReason) { *OutReason = TEXT("target_has_pending_invite"); }
		return false;
	}
	// KO1-N4: Enforce 60-second cooldown after a decline for the same inviter -> target pair.
	if (PartyInviteCooldowns.ContainsByPredicate([&InviterKey, &TargetKey](const FPartyInviteCooldown& Cd)
	{
		return Cd.RemainingSeconds > 0.f
			&& Cd.InviterKey.Equals(InviterKey, ESearchCase::IgnoreCase)
			&& Cd.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase);
	}))
	{
		if (OutReason) { *OutReason = TEXT("invite_cooldown"); }
		return false;
	}
	if (Inviter->PartyId > 0)
	{
		const FPartyRecord* Rec = PartiesById.Find(Inviter->PartyId);
		if (!Rec || !Rec->LeaderPlayerKey.Equals(InviterKey, ESearchCase::IgnoreCase))
		{
			if (OutReason) { *OutReason = TEXT("not_leader"); }
			return false;
		}
		if (Rec->MemberKeys.Num() >= OutpostQuestRules::MaxPartySize)
		{
			if (OutReason) { *OutReason = TEXT("party_full"); }
			return false;
		}
	}
	// KO1-N4: Both inviter and target must have living pawns, be within 8 m, and have clear line of sight.
	UWorld* World = GetWorld();
	const AOutpostCharacter* InviterChar = FindCharacterForPlayerKey(World, InviterKey);
	const AOutpostCharacter* TargetChar = FindCharacterForPlayerKey(World, TargetKey);
	if (!World || !InviterChar || !TargetChar)
	{
		if (OutReason) { *OutReason = TEXT("no_pawn"); }
		return false;
	}
	if (!InviterChar->IsAlive() || !TargetChar->IsAlive())
	{
		if (OutReason) { *OutReason = TEXT("not_alive"); }
		return false;
	}
	if (FVector::DistSquared(InviterChar->GetActorLocation(), TargetChar->GetActorLocation())
		> FMath::Square(OutpostQuestRules::PartyInviteRangeCm))
	{
		if (OutReason) { *OutReason = TEXT("too_far"); }
		return false;
	}
	{
		const FVector StartEye = InviterChar->GetActorLocation() + FVector(0.f, 0.f, 60.f);
		const FVector EndEye = TargetChar->GetActorLocation() + FVector(0.f, 0.f, 60.f);
		FCollisionQueryParams LosParams(SCENE_QUERY_STAT(OutpostPartyInviteLOS), false);
		LosParams.AddIgnoredActor(InviterChar);
		LosParams.AddIgnoredActor(TargetChar);
		FHitResult LosHit;
		if (World->LineTraceSingleByChannel(LosHit, StartEye, EndEye, ECC_Visibility, LosParams))
		{
			if (OutReason) { *OutReason = TEXT("no_line_of_sight"); }
			return false;
		}
	}

	if (NextPartyInviteId == 0)
	{
		NextPartyInviteId = 1;
	}
	FPendingPartyInvite Inv;
	Inv.InviteId = NextPartyInviteId++;
	Inv.InviterKey = InviterKey;
	Inv.InviterDisplayName = ResolveSafePlayerDisplayName(World, InviterKey, 1);
	Inv.TargetKey = TargetKey;
	Inv.PartyId = Inviter->PartyId;
	Inv.RemainingSeconds = OutpostQuestRules::PartyInviteTimeoutSeconds;
	PendingPartyInvites.Add(MoveTemp(Inv));
	bStateDirty = true;
	SyncReplicatedState();
	return true;
}

bool UOutpostQuestSubsystem::RespondToPartyInvite(const FString& TargetKey, uint32 InviteId, bool bAccept)
{
	if (!IsServerWorld() || TargetKey.IsEmpty() || InviteId == 0)
	{
		return false;
	}
	const int32 Idx = PendingPartyInvites.IndexOfByPredicate([&TargetKey, InviteId](const FPendingPartyInvite& Inv)
	{
		return Inv.InviteId == InviteId && Inv.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase);
	});
	if (Idx == INDEX_NONE)
	{
		return false;
	}
	const FPendingPartyInvite Invite = PendingPartyInvites[Idx];
	PendingPartyInvites.RemoveAt(Idx);

	if (!bAccept)
	{
		// KO1-N4: Record 60-second cooldown for the same (Inviter -> Target) pair after declining.
		bool bUpdatedCooldown = false;
		for (FPartyInviteCooldown& Cd : PartyInviteCooldowns)
		{
			if (Cd.InviterKey.Equals(Invite.InviterKey, ESearchCase::IgnoreCase)
				&& Cd.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase))
			{
				Cd.RemainingSeconds = OutpostQuestRules::PartyInviteDeclineCooldownSeconds;
				bUpdatedCooldown = true;
				break;
			}
		}
		if (!bUpdatedCooldown)
		{
			FPartyInviteCooldown Cd;
			Cd.InviterKey = Invite.InviterKey;
			Cd.TargetKey = TargetKey;
			Cd.RemainingSeconds = OutpostQuestRules::PartyInviteDeclineCooldownSeconds;
			PartyInviteCooldowns.Add(MoveTemp(Cd));
		}
		bStateDirty = true;
		SyncReplicatedState();
		return true;
	}

	FPlayerProgress* Inviter = PlayersByKey.Find(Invite.InviterKey);
	FPlayerProgress* Target = PlayersByKey.Find(TargetKey);
	if (!Inviter || !Target || !Inviter->bConnected || !Target->bConnected || Target->PartyId > 0)
	{
		bStateDirty = true;
		SyncReplicatedState();
		return false;
	}

	int32 TargetPartyId = Inviter->PartyId;
	if (TargetPartyId <= 0)
	{
		TargetPartyId = NextPartyId++;
		FPartyRecord& NewRec = PartiesById.Add(TargetPartyId);
		NewRec.PartyId = TargetPartyId;
		NewRec.LeaderPlayerKey = Invite.InviterKey;
		NewRec.MemberKeys.Add(Invite.InviterKey);
		NewRec.MemberKeys.Add(TargetKey);
		Inviter->PartyId = TargetPartyId;
		Target->PartyId = TargetPartyId;
	}
	else
	{
		FPartyRecord* Rec = PartiesById.Find(TargetPartyId);
		if (!Rec || !Rec->LeaderPlayerKey.Equals(Invite.InviterKey, ESearchCase::IgnoreCase)
			|| Rec->MemberKeys.Num() >= OutpostQuestRules::MaxPartySize)
		{
			bStateDirty = true;
			SyncReplicatedState();
			return false;
		}
		Rec->MemberKeys.AddUnique(TargetKey);
		Target->PartyId = TargetPartyId;
	}

	// Clear any stale invites targeting or sent by the newly joined member.
	PendingPartyInvites.RemoveAll([&TargetKey](const FPendingPartyInvite& Other)
	{
		return Other.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase)
			|| Other.InviterKey.Equals(TargetKey, ESearchCase::IgnoreCase);
	});
	SyncPlayerStatePartyIds();
	bStateDirty = true;
	SyncReplicatedState();
	return true;
}

bool UOutpostQuestSubsystem::LeaveParty(const FString& PlayerKey)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return false;
	}
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress || Progress->PartyId <= 0)
	{
		return false;
	}
	const int32 OldPartyId = Progress->PartyId;
	Progress->PartyId = 0;

	if (FPartyRecord* Rec = PartiesById.Find(OldPartyId))
	{
		Rec->MemberKeys.RemoveAll([&PlayerKey](const FString& K) { return K.Equals(PlayerKey, ESearchCase::IgnoreCase); });
		if (Rec->MemberKeys.Num() <= 1)
		{
			// A party has 2..5 players; dissolve cleanly when only 0 or 1 member remains.
			for (const FString& RemainingKey : Rec->MemberKeys)
			{
				if (FPlayerProgress* RemProg = PlayersByKey.Find(RemainingKey))
				{
					RemProg->PartyId = 0;
				}
			}
			PartiesById.Remove(OldPartyId);
		}
		else if (Rec->LeaderPlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase))
		{
			// Promote the first connected remaining member (or first member if all currently reconnecting).
			FString NewLeader = Rec->MemberKeys[0];
			for (const FString& Candidate : Rec->MemberKeys)
			{
				if (const FPlayerProgress* CandProg = PlayersByKey.Find(Candidate); CandProg && CandProg->bConnected)
				{
					NewLeader = Candidate;
					break;
				}
			}
			Rec->LeaderPlayerKey = NewLeader;
		}
	}

	PendingPartyInvites.RemoveAll([&PlayerKey, OldPartyId](const FPendingPartyInvite& Inv)
	{
		return Inv.InviterKey.Equals(PlayerKey, ESearchCase::IgnoreCase)
			|| (Inv.PartyId == OldPartyId && OldPartyId > 0);
	});
	SyncPlayerStatePartyIds();
	bStateDirty = true;
	SyncReplicatedState();
	return true;
}

FString UOutpostQuestSubsystem::GetPartyLeader(int32 PartyId) const
{
	if (const FPartyRecord* Rec = PartiesById.Find(PartyId))
	{
		return Rec->LeaderPlayerKey;
	}
	return FString();
}

int32 UOutpostQuestSubsystem::GetPartyMemberCount(int32 PartyId) const
{
	if (const FPartyRecord* Rec = PartiesById.Find(PartyId))
	{
		return Rec->MemberKeys.Num();
	}
	return 0;
}

void UOutpostQuestSubsystem::SetPlayerDeclinePartyInvites(const FString& PlayerKey, bool bDecline)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return;
	}
	PendingDeclinePartyInvitesByKey.Add(PlayerKey, bDecline);
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress)
	{
		return;
	}
	Progress->bDeclinePartyInvites = bDecline;
	if (bDecline)
	{
		const int32 Removed = PendingPartyInvites.RemoveAll([&PlayerKey](const FPendingPartyInvite& Inv)
		{
			return Inv.TargetKey.Equals(PlayerKey, ESearchCase::IgnoreCase);
		});
		if (Removed > 0)
		{
			bStateDirty = true;
			SyncReplicatedState();
		}
	}
}

bool UOutpostQuestSubsystem::IsPlayerDecliningPartyInvites(const FString& PlayerKey) const
{
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	return Progress && Progress->bDeclinePartyInvites;
}

bool UOutpostQuestSubsystem::HasPendingPartyInvite(const FString& TargetKey, FString* OutInviterKey, uint32* OutInviteId) const
{
	for (const FPendingPartyInvite& Inv : PendingPartyInvites)
	{
		if (Inv.TargetKey.Equals(TargetKey, ESearchCase::IgnoreCase))
		{
			if (OutInviterKey) { *OutInviterKey = Inv.InviterKey; }
			if (OutInviteId) { *OutInviteId = Inv.InviteId; }
			return true;
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::ExportPlayerQuestSave(const FString& PlayerKey, FOutpostPlayerQuestSaveData& OutSave) const
{
	OutSave = FOutpostPlayerQuestSaveData();
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	if (!Found)
	{
		return false;
	}
	OutSave.PlayerKey = Found->PlayerKey;
	OutSave.PartyId = Found->PartyId;
	OutSave.CompletedQuestIds = Found->CompletedQuests.Array();
	OutSave.CompletedQuestIds.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });

	for (const FActiveQuestInstance& Active : Found->ActiveQuests)
	{
		FOutpostActiveQuestSaveData QSave;
		QSave.QuestId = Active.QuestId;
		for (const FObjectiveProgress& Obj : Active.Objectives)
		{
			FOutpostQuestObjectiveSaveData OSave;
			OSave.ObjectiveId = Obj.ObjectiveId;
			OSave.bCompleted = Obj.bCompleted;
			OSave.Count = Obj.Count;
			OSave.ElapsedSeconds = Obj.ElapsedSeconds;
			OSave.CollectedParts = Obj.CollectedParts.Array();
			OSave.FiredProximityTriggers = Obj.FiredProximityTriggers.Array();
			OSave.FiredHealthTriggers = Obj.FiredHealthTriggers.Array();
			OSave.ChosenBranchId = Obj.ChosenBranchId;
			QSave.Objectives.Add(MoveTemp(OSave));
		}
		OutSave.ActiveQuests.Add(MoveTemp(QSave));
	}

	for (const FGameplayTag& Tag : Found->PlayerTags)
	{
		OutSave.PlayerTagNames.Add(Tag.GetTagName().ToString());
	}
	OutSave.TrackedEntryIds = Found->TrackedEntryIds;
	OutSave.bHasSavedTrackState = Found->bHasExplicitTrackState;
	OutSave.bCampaignEnded = Found->bCampaignEnded;
	OutSave.bEndingSeen = Found->bEndingSeen;
	OutSave.bPendingEnding = Found->bPendingEnding;
	OutSave.PendingEndingElapsedSeconds = 0.f; // Review 28441c8 Finding 1: never persist closing-dialog wait time.
	OutSave.EndingId = Found->PendingEndingId;
	OutSave.PendingEndingWaitLineId = Found->PendingEndingWaitLineId;
	OutSave.EndingTitleEn = Found->EndingTitleEn;
	OutSave.EndingTitleDe = Found->EndingTitleDe;
	OutSave.PlaytimeSeconds = Found->PlaytimeSeconds;
	for (const FGameplayTag& Tag : WorldTags)
	{
		OutSave.WorldTagNames.Add(Tag.GetTagName().ToString());
	}
	OutSave.GrantedItemKeys = Found->GrantedItemKeys.Array();
	OutSave.GrantedItemKeys.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	for (const FPendingQuestItemGrant& Pending : Found->PendingItemGrants)
	{
		if (!Pending.GrantKey.IsNone())
		{
			OutSave.PendingGrantKeys.AddUnique(Pending.GrantKey);
		}
	}
	OutSave.AppliedCoreEventNames = AppliedCoreWorldEvents;
	OutSave.ClaimedSupplyCrateIds = Found->ClaimedSupplyCrates.Array();
	OutSave.ClaimedSupplyCrateIds.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	OutSave.QuestCompletionCounts = Found->QuestCompletionCounts;
	OutSave.ShootingRangeBestScores = Found->ShootingRangeBestScores;
	OutSave.RecordedBranchChoices = Found->RecordedBranchChoices;
	return true;
}

bool UOutpostQuestSubsystem::ImportPlayerQuestSave(const FOutpostPlayerQuestSaveData& InSave, bool bReapplyWorldState)
{
	if (!IsServerWorld() || InSave.PlayerKey.IsEmpty())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return false;
	}

	EnsureQuestStateActor();
	CancelShootingRangeForPlayer(InSave.PlayerKey, true);

	FPlayerProgress& Progress = PlayersByKey.FindOrAdd(InSave.PlayerKey);
	Progress = FPlayerProgress();
	Progress.PlayerKey = InSave.PlayerKey;
	Progress.PartyId = InSave.PartyId;
	Progress.bConnected = true;

	for (FName DoneId : InSave.CompletedQuestIds)
	{
		if (Data->FindQuest(DoneId))
		{
			Progress.CompletedQuests.Add(DoneId);
		}
	}

	for (const FOutpostActiveQuestSaveData& QSave : InSave.ActiveQuests)
	{
		const FOutpostQuestDef* Def = Data->FindQuest(QSave.QuestId);
		if (!Def || Progress.CompletedQuests.Contains(QSave.QuestId) || IsQuestBlockedByMissingAssets(*Def))
		{
			continue;
		}
		FActiveQuestInstance Inst;
		Inst.QuestId = QSave.QuestId;
		for (const FOutpostQuestObjectiveDef& ObjDef : Def->Objectives)
		{
			FObjectiveProgress ObjProg;
			ObjProg.ObjectiveId = ObjDef.Id;
			for (const FOutpostQuestObjectiveSaveData& SavedObj : QSave.Objectives)
			{
				if (SavedObj.ObjectiveId == ObjDef.Id)
				{
					ObjProg.bCompleted = SavedObj.bCompleted;
					ObjProg.Count = SavedObj.Count;
					ObjProg.ElapsedSeconds = SavedObj.ElapsedSeconds;
					for (FName P : SavedObj.CollectedParts) ObjProg.CollectedParts.Add(P);
					for (FName T : SavedObj.FiredProximityTriggers) ObjProg.FiredProximityTriggers.Add(T);
					for (int32 H : SavedObj.FiredHealthTriggers) ObjProg.FiredHealthTriggers.Add(H);
					ObjProg.ChosenBranchId = SavedObj.ChosenBranchId;
					break;
				}
			}
			Inst.Objectives.Add(MoveTemp(ObjProg));
		}
		Progress.ActiveQuests.Add(MoveTemp(Inst));
	}

	for (const FString& TagStr : InSave.PlayerTagNames)
	{
		const FGameplayTag Tag = ResolveRegisteredGameplayTag(TagStr);
		if (Tag.IsValid())
		{
			Progress.PlayerTags.AddTag(Tag);
		}
	}
	for (const FString& TagStr : InSave.WorldTagNames)
	{
		const FGameplayTag Tag = ResolveRegisteredGameplayTag(TagStr);
		if (Tag.IsValid())
		{
			WorldTags.AddTag(Tag);
		}
	}
	Progress.TrackedEntryIds = InSave.TrackedEntryIds;
	Progress.bHasExplicitTrackState = InSave.bHasSavedTrackState;
	Progress.bCampaignEnded = InSave.bCampaignEnded;
	Progress.bEndingSeen = InSave.bEndingSeen;
	Progress.bPendingEnding = InSave.bPendingEnding;
	Progress.PendingEndingElapsedSeconds = 0.f; // Review 28441c8 Finding 1: wait time is never restored across loads.
	Progress.PendingEndingLastActiveLineId = NAME_None;
	Progress.PendingEndingLastFinishedLineId = NAME_None;
	Progress.PendingEndingRecoveryAttempts = 0;
	Progress.PendingEndingId = InSave.EndingId;
	Progress.PendingEndingWaitLineId = InSave.PendingEndingWaitLineId;
	Progress.EndingTitleEn = InSave.EndingTitleEn;
	Progress.EndingTitleDe = InSave.EndingTitleDe;
	Progress.PlaytimeSeconds = FMath::Max(0.f, InSave.PlaytimeSeconds);
	for (FName Key : InSave.GrantedItemKeys)
	{
		if (!Key.IsNone()) { Progress.GrantedItemKeys.Add(Key); }
	}
	for (FName PendingKey : InSave.PendingGrantKeys)
	{
		if (PendingKey.IsNone() || Progress.GrantedItemKeys.Contains(PendingKey)) { continue; }
		for (const FOutpostQuestDef& Q : Data->Quests())
		{
			for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
			{
				for (const FOutpostQuestEffectDef& E : Obj.OnComplete)
				{
					if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
						&& MakeGrantItemKey(Q.Id, Obj.Id, E) == PendingKey)
					{
						Progress.PendingItemGrants.Add({ PendingKey, E });
					}
				}
				for (const FOutpostQuestBranchDef& Br : Obj.Branches)
				{
					for (const FOutpostQuestEffectDef& E : Br.OnChoose)
					{
						if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
							&& MakeGrantItemKey(Q.Id, Obj.Id, E) == PendingKey)
						{
							Progress.PendingItemGrants.Add({ PendingKey, E });
						}
					}
				}
				for (const FOutpostShootingRangeDifficultyDef& Diff : Obj.RangeDifficulties)
				{
					const FName DiffCtx(*FString::Printf(TEXT("%s_diff%d"), *Obj.Id.ToString(), Diff.DifficultyIndex));
					for (const FOutpostQuestEffectDef& E : Diff.FirstClearRewards)
					{
						if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
							&& MakeGrantItemKey(Q.Id, DiffCtx, E) == PendingKey)
						{
							Progress.PendingItemGrants.Add({ PendingKey, E });
						}
					}
				}
			}
			for (const FOutpostQuestEffectDef& E : Q.OnComplete)
			{
				if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
					&& MakeGrantItemKey(Q.Id, NAME_None, E) == PendingKey)
				{
					Progress.PendingItemGrants.Add({ PendingKey, E });
				}
			}
		}
	}
	Progress.ClaimedSupplyCrates.Reset();
	for (FName CrateId : InSave.ClaimedSupplyCrateIds)
	{
		if (!CrateId.IsNone())
		{
			Progress.ClaimedSupplyCrates.Add(CrateId);
		}
	}
	Progress.QuestCompletionCounts = InSave.QuestCompletionCounts;
	Progress.ShootingRangeBestScores = InSave.ShootingRangeBestScores;
	Progress.RecordedBranchChoices = InSave.RecordedBranchChoices;
	Progress.RepeatLootSuppressedQuests.Reset();
	for (const TPair<FName, int32>& DoneCnt : Progress.QuestCompletionCounts)
	{
		if (DoneCnt.Value > 0)
		{
			Progress.RepeatLootSuppressedQuests.Add(DoneCnt.Key);
		}
	}

	if (bReapplyWorldState)
	{
		AppliedCoreWorldEvents.Reset();
		// Re-apply idempotent world consequences ONLY (gates, courtyard, switches, tags, K1 core events; never replay ShowEnding).
		for (const FOutpostQuestDef& Q : Data->Quests())
		{
			if (!Progress.CompletedQuests.Contains(Q.Id))
			{
				continue;
			}
			auto ReplayWorldOnly = [this, &InSave, &Q](const TArray<FOutpostQuestEffectDef>& Effects, FName ObjId)
			{
				for (const FOutpostQuestEffectDef& E : Effects)
				{
					if (E.Type == EOutpostEffectType::SetGate
						|| E.Type == EOutpostEffectType::SetCourtyardState
						|| E.Type == EOutpostEffectType::SetSceneSwitch
						|| E.Type == EOutpostEffectType::AddWorldTag
						|| E.Type == EOutpostEffectType::TriggerLight)
					{
						ExecuteSingleEffect(E, InSave.PlayerKey, Q.Id, ObjId);
					}
					else if (E.Type == EOutpostEffectType::CoreWorldEvent && E.bPersist && !E.Target.IsEmpty())
					{
						TriggerCoreWorldEvent(FName(*E.Target), true);
					}
				}
			};
			ReplayWorldOnly(Q.OnStart, NAME_None);
			for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
			{
				for (const FOutpostQuestPartDef& Part : Obj.Parts)
				{
					if (!Part.CoreEvent.IsNone())
					{
						TriggerCoreWorldEvent(Part.CoreEvent, true);
					}
				}
				if (const FName* ChosenBrId = Progress.RecordedBranchChoices.Find(MakeBranchRecordKey(Q.Id, Obj.Id)))
				{
					for (const FOutpostQuestBranchDef& Br : Obj.Branches)
					{
						if (Br.Id == *ChosenBrId)
						{
							ReplayWorldOnly(Br.OnChoose, Obj.Id);
							break;
						}
					}
				}
				ReplayWorldOnly(Obj.OnComplete, Obj.Id);
			}
			ReplayWorldOnly(Q.OnComplete, NAME_None);
		}
		for (FName SavedCoreEv : InSave.AppliedCoreEventNames)
		{
			if (!SavedCoreEv.IsNone())
			{
				TriggerCoreWorldEvent(SavedCoreEv, true);
			}
		}
		if (Progress.bPendingEnding && !Progress.bCampaignEnded)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(GetWorld()))
			{
				const FString ClosingTrigger = FindClosingDialogTriggerForPlayer(Progress);
				if (!ClosingTrigger.IsEmpty())
				{
					Dialog->RestartDialogFromLineForPlayer(Progress.PlayerKey, ClosingTrigger, NAME_None, false);
				}
			}
		}
	}

	EvaluateAutoStartQuests(Progress, false);
	if (bReapplyWorldState)
	{
		// Review 28441c8 Finding 2: share the exact checkpoint-restore path with LoadPlayerProgressFromSaveSubsystem
		// so active enemy groups (Porter + 3 adds, H8 shaft 4 runners + 1 spitter, waves) rebuild identically without duplicates.
		RestoreActiveCheckpointsForProgress(Progress);
	}
	PruneAndAutoTrack(Progress, !Progress.bHasExplicitTrackState && Progress.TrackedEntryIds.IsEmpty());
	SyncCharacterQuestBuffs();
	bStateDirty = true;
	SyncReplicatedState();
	NotifyQuestbookChangedForPlayer(Progress.PlayerKey);
	return true;
}

bool UOutpostQuestSubsystem::UsePerPlayerServerStorage() const
{
	if (bForcePerPlayerServerStorageForTests)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Standalone;
}

bool UOutpostQuestSubsystem::HasUniqueServerPlayerKey(const FString& PlayerKey)
{
	return !PlayerKey.IsEmpty() && !PlayerKey.Equals(TEXT("local"), ESearchCase::IgnoreCase);
}

bool UOutpostQuestSubsystem::ShouldAutoPersistForPlayer(const FString& PlayerKey) const
{
	if (!bAutoSaveEnabled || !IsServerWorld())
	{
		return false;
	}
	if (UsePerPlayerServerStorage())
	{
		return HasUniqueServerPlayerKey(PlayerKey);
	}
	return PrimarySavedPlayerKey.IsEmpty() || PrimarySavedPlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase);
}

bool UOutpostQuestSubsystem::IsSavedLocationCompatibleWithProgress(const FString& PlayerKey, const FVector& PositionCm, FName Zone) const
{
	if (PositionCm.ContainsNaN())
	{
		return false;
	}
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress)
	{
		return true;
	}

	auto HasCompleted = [Progress](const TCHAR* QuestIdStr) -> bool
	{
		return Progress->CompletedQuests.Contains(FName(QuestIdStr));
	};
	auto HasStartedOrCompleted = [Progress](const TCHAR* QuestIdStr) -> bool
	{
		const FName QId(QuestIdStr);
		if (Progress->CompletedQuests.Contains(QId))
		{
			return true;
		}
		return Progress->ActiveQuests.ContainsByPredicate(
			[QId](const FActiveQuestInstance& Inst) { return Inst.QuestId == QId; });
	};
	auto HasObjectiveDone = [Progress](const TCHAR* QuestIdStr, const TCHAR* ObjIdStr) -> bool
	{
		const FName QId(QuestIdStr);
		if (Progress->CompletedQuests.Contains(QId))
		{
			return true;
		}
		const FName OId(ObjIdStr);
		for (const FActiveQuestInstance& Inst : Progress->ActiveQuests)
		{
			if (Inst.QuestId == QId)
			{
				for (const FObjectiveProgress& Obj : Inst.Objectives)
				{
					if (Obj.ObjectiveId == OId)
					{
						return Obj.bCompleted;
					}
				}
			}
		}
		return false;
	};

	const FString ZoneStr = Zone.IsNone() ? FString() : Zone.ToString();
	const bool bInNestOrUnderground = PositionCm.Z < -100.f
		|| ZoneStr.StartsWith(TEXT("nest"), ESearchCase::IgnoreCase)
		|| ZoneStr.StartsWith(TEXT("schleusentor"), ESearchCase::IgnoreCase)
		|| ZoneStr.Equals(TEXT("wandbild"), ESearchCase::IgnoreCase);
	if (bInNestOrUnderground && !HasStartedOrCompleted(TEXT("h8_down_into_nest")))
	{
		return false;
	}

	const bool bOnRoof = ZoneStr.Equals(TEXT("aussen_dach"), ESearchCase::IgnoreCase)
		|| (PositionCm.Z > 1100.f && PositionCm.Z < 2700.f
			&& PositionCm.X >= -1000.f && PositionCm.X <= 4200.f
			&& PositionCm.Y >= 800.f && PositionCm.Y <= 3500.f);
	if (bOnRoof && !HasCompleted(TEXT("h8_down_into_nest")))
	{
		return false;
	}

	const bool bOnClockTower = ZoneStr.Equals(TEXT("aussen_uhrturm"), ESearchCase::IgnoreCase)
		|| (PositionCm.Z > 2600.f && PositionCm.X > 2600.f);
	if (bOnClockTower && !HasCompleted(TEXT("h2_lower_level")))
	{
		return false;
	}

	const bool bBehindLastDoor = ZoneStr.Equals(TEXT("raum6_quartier"), ESearchCase::IgnoreCase)
		|| (PositionCm.X < -6300.f && PositionCm.Y > -1500.f && PositionCm.Y < 900.f);
	if (bBehindLastDoor && !HasObjectiveDone(TEXT("h2_lower_level"), TEXT("h2_open_last_door")))
	{
		return false;
	}

	const bool bInOuterCourtyard = ZoneStr.Equals(TEXT("aussen_hof"), ESearchCase::IgnoreCase)
		|| (PositionCm.X > 2800.f && PositionCm.Y > -3000.f)
		|| PositionCm.Y > 2650.f;
	if (bInOuterCourtyard && !HasCompleted(TEXT("h2_lower_level")))
	{
		return false;
	}

	const bool bInsideOutpostOrLowerLevel = PositionCm.Y > -6100.f
		|| ZoneStr.StartsWith(TEXT("raum"), ESearchCase::IgnoreCase)
		|| ZoneStr.Equals(TEXT("rueckweg"), ESearchCase::IgnoreCase);
	if (bInsideOutpostOrLowerLevel && !HasCompleted(TEXT("h1_impact")))
	{
		return false;
	}

	return true;
}

FName UOutpostQuestSubsystem::DetectZoneUnderCharacter(const AOutpostCharacter* Character) const
{
	if (!Character || !GetWorld())
	{
		return NAME_None;
	}
	const FVector Start = Character->GetActorLocation();
	const FVector End = Start - FVector(0.f, 0.f, 350.f);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostSaveZoneTrace), false, Character);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Query) && Hit.Component.IsValid())
	{
		return OutpostGraybox::FindComponentZone(Hit.Component.Get());
	}
	return NAME_None;
}

void UOutpostQuestSubsystem::BuildOutpostQuestProgressSave(const FPlayerProgress& Progress, FOutpostQuestProgressSave& OutSave, bool bIncludeSoloForeignFlags) const
{
	OutSave = FOutpostQuestProgressSave();

	// Preserve foreign flags (e.g. broodmother_dead, lift_arrived_top, Event:*) and counters in solo mode only (never bleed solo state into per-player server saves).
	if (bIncludeSoloForeignFlags)
	{
		if (const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			const FOutpostQuestProgressSave& Existing = Save->GetQuestProgress();
			for (FName Flag : Existing.Flags)
			{
				if (!IsQuestOwnedSaveFlag(Flag))
				{
					OutSave.Flags.AddUnique(Flag);
				}
			}
			for (const TPair<FName, int32>& Counter : Existing.Counters)
			{
				if (!IsQuestOwnedSaveCounter(Counter.Key))
				{
					OutSave.Counters.Add(Counter.Key, Counter.Value);
				}
			}
		}
	}

	OutSave.CompletedQuests = Progress.CompletedQuests.Array();
	OutSave.CompletedQuests.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	// KO1-N2: Per-player server saves contain ONLY this player's own progress (never global CourtyardState/WorldTags/WorldEvents);
	// on load the server derives courtyard, gates, events & world tags strictly from this player's own progress.
	OutSave.CourtyardState = bIncludeSoloForeignFlags
		? static_cast<uint8>(AOutpostScene::GetCourtyardState(GetWorld()))
		: 0;

	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Progress.ActiveQuests.IsEmpty())
	{
		OutSave.ActiveQuestId = Progress.ActiveQuests[0].QuestId;
		OutSave.ActiveStageIndex = 0;
		for (int32 i = 0; i < Progress.ActiveQuests[0].Objectives.Num(); ++i)
		{
			if (!Progress.ActiveQuests[0].Objectives[i].bCompleted)
			{
				OutSave.ActiveStageIndex = i;
				break;
			}
		}
	}

	// Encode parallel active quests, per-objective completion, parts, proximity triggers and counters cleanly into Flags/Counters.
	for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("ActiveQuest:%s"), *Inst.QuestId.ToString())));
		const FOutpostQuestDef* Def = Data ? Data->FindQuest(Inst.QuestId) : nullptr;
		for (int32 i = 0; i < Inst.Objectives.Num(); ++i)
		{
			const FObjectiveProgress& Obj = Inst.Objectives[i];
			const FString Prefix = FString::Printf(TEXT("%s:%s"), *Inst.QuestId.ToString(), *Obj.ObjectiveId.ToString());
			if (Obj.bCompleted)
			{
				OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("ObjDone:%s"), *Prefix)));
			}
			if (Obj.Count > 0)
			{
				OutSave.Counters.Add(FName(*FString::Printf(TEXT("ObjCount:%s"), *Prefix)), Obj.Count);
			}
			else if (Def && Def->Objectives.IsValidIndex(i)
				&& Def->Objectives[i].Type == EOutpostObjectiveType::SurviveTime && Obj.ElapsedSeconds > 0.5f)
			{
				OutSave.Counters.Add(FName(*FString::Printf(TEXT("ObjCount:%s"), *Prefix)), FMath::FloorToInt(Obj.ElapsedSeconds));
			}
			for (FName PartId : Obj.CollectedParts)
			{
				OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("Part:%s:%s"), *Prefix, *PartId.ToString())));
			}
			for (FName ProxId : Obj.FiredProximityTriggers)
			{
				OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("Prox:%s:%s"), *Inst.QuestId.ToString(), *ProxId.ToString())));
			}
			if (!Obj.ChosenBranchId.IsNone())
			{
				OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("BranchChoice:%s:%s"), *Prefix, *Obj.ChosenBranchId.ToString())));
			}
		}
	}
	for (const TPair<FName, FName>& BrPair : Progress.RecordedBranchChoices)
	{
		if (!BrPair.Key.IsNone() && !BrPair.Value.IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("BranchChoice:%s:%s"), *BrPair.Key.ToString(), *BrPair.Value.ToString())));
		}
	}
	for (const TPair<FName, int32>& CntPair : Progress.QuestCompletionCounts)
	{
		if (!CntPair.Key.IsNone() && CntPair.Value > 0)
		{
			OutSave.Counters.Add(FName(*FString::Printf(TEXT("QuestDoneCount:%s"), *CntPair.Key.ToString())), CntPair.Value);
		}
	}
	for (const TPair<FName, int32>& BestPair : Progress.ShootingRangeBestScores)
	{
		if (!BestPair.Key.IsNone() && BestPair.Value > 0)
		{
			OutSave.Counters.Add(FName(*FString::Printf(TEXT("RangeBest:%s"), *BestPair.Key.ToString())), BestPair.Value);
		}
	}
	for (FName SuppressedQ : Progress.RepeatLootSuppressedQuests)
	{
		if (!SuppressedQ.IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("RepeatSuppressed:%s"), *SuppressedQ.ToString())));
		}
	}

	if (bIncludeSoloForeignFlags)
	{
		for (const FGameplayTag& Tag : WorldTags)
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("WorldTag:%s"), *Tag.GetTagName().ToString())));
		}
	}
	for (const FGameplayTag& Tag : Progress.PlayerTags)
	{
		OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("PlayerTag:%s"), *Tag.GetTagName().ToString())));
	}
	if (bIncludeSoloForeignFlags)
	{
		for (const FOutpostTriggeredWorldEvent& Ev : TriggeredWorldEvents)
		{
			if (OutpostQuestRules::IsOneTimeWorldEvent(Ev.EventName))
			{
				OutSave.Flags.AddUnique(OutpostQuestRules::MakeWorldEventFlagName(Ev.EventName));
			}
		}
		for (FName CoreEv : AppliedCoreWorldEvents)
		{
			if (!CoreEv.IsNone())
			{
				OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("CoreEvent:%s"), *CoreEv.ToString())));
			}
		}
	}
	for (FName ClaimedCrate : Progress.ClaimedSupplyCrates)
	{
		if (!ClaimedCrate.IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("SupplyClaim:%s"), *ClaimedCrate.ToString())));
		}
	}
	OutSave.Flags.AddUnique(FName(TEXT("Track:Saved")));
	for (int32 SlotIdx = 0; SlotIdx < Progress.TrackedEntryIds.Num() && SlotIdx < OutpostQuestRules::MaxTrackedQuests; ++SlotIdx)
	{
		if (!Progress.TrackedEntryIds[SlotIdx].IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("Track:%d:%s"),
				SlotIdx + 1, *Progress.TrackedEntryIds[SlotIdx].ToString())));
		}
	}
	if (Progress.bCampaignEnded)
	{
		const FName EndId = Progress.PendingEndingId.IsNone() ? FName(TEXT("core_ending")) : Progress.PendingEndingId;
		OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("EndingReached:%s"), *EndId.ToString())));
		if (Progress.bEndingSeen)
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("EndingSeen:%s"), *EndId.ToString())));
		}
	}
	else if (Progress.bPendingEnding)
	{
		const FName EndId = Progress.PendingEndingId.IsNone() ? FName(TEXT("core_ending")) : Progress.PendingEndingId;
		OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("EndingPending:%s:%s"),
			*EndId.ToString(), *Progress.PendingEndingWaitLineId.ToString())));
		// Review 28441c8 Finding 1: never persist PendingEndingElapsedMs so reloading never shortcuts the closing dialog.
	}
	for (FName GrantedKey : Progress.GrantedItemKeys)
	{
		if (!GrantedKey.IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("GrantedItem:%s"), *GrantedKey.ToString())));
		}
	}
	for (const FPendingQuestItemGrant& Pending : Progress.PendingItemGrants)
	{
		if (!Pending.GrantKey.IsNone())
		{
			OutSave.Flags.AddUnique(FName(*FString::Printf(TEXT("PendingGrant:%s"), *Pending.GrantKey.ToString())));
		}
	}
	if (Progress.PlaytimeSeconds > 0.f)
	{
		OutSave.Counters.Add(FName(TEXT("PlaytimeSec")), FMath::FloorToInt(Progress.PlaytimeSeconds));
	}
}

void UOutpostQuestSubsystem::OnArenaGatesReady()
{
	if (!IsServerWorld())
	{
		return;
	}
	bArenaGatesReady = true;
	if (!bPendingWorldStateApply)
	{
		return;
	}
	bPendingWorldStateApply = false;
	const FString Key = PendingWorldApplyPlayerKey;
	const TArray<FName> Flags = MoveTemp(PendingSavedFlags);
	const uint8 SavedCourtyard = PendingSavedCourtyardState;
	const bool bResetFirst = bPendingWorldApplyResetFirst;
	PendingWorldApplyPlayerKey.Reset();
	PendingSavedFlags.Reset();
	bPendingWorldApplyResetFirst = true;
	if (const FPlayerProgress* Progress = PlayersByKey.Find(Key))
	{
		ReapplyWorldStateForProgress(*Progress, Flags, SavedCourtyard, bResetFirst);
		bStateDirty = true;
		SyncReplicatedState();
	}
}

void UOutpostQuestSubsystem::ReapplyWorldStateForProgress(const FPlayerProgress& Progress, const TArray<FName>& SavedFlags, uint8 SavedCourtyardState, bool bResetWorldFirst)
{
	UWorld* World = GetWorld();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!World || !IsServerWorld() || !Data || !Data->IsLoaded())
	{
		return;
	}

	// Finding 1: If AOutpostGameState::SyncArena has not spawned gates yet, defer world-state application until OnArenaGatesReady().
	const bool bGatesExistNow = bArenaGatesReady || AOutpostGate::FindGate(World, TEXT("sperre_osttor")) != nullptr;
	if (!bGatesExistNow)
	{
		bPendingWorldStateApply = true;
		bPendingWorldApplyResetFirst = bResetWorldFirst;
		PendingWorldApplyPlayerKey = Progress.PlayerKey;
		PendingSavedFlags = SavedFlags;
		PendingSavedCourtyardState = SavedCourtyardState;
		return;
	}
	bArenaGatesReady = true;
	bPendingWorldStateApply = false;

	if (bResetWorldFirst)
	{
		AOutpostGate::ResetGatesToArrival(World);
		AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Ruine);
		AppliedCoreWorldEvents.Reset();
		ReplicatedHorizon = FOutpostEndingHorizonState();
		if (AOutpostQuestState* State = QuestStateActor.Get())
		{
			State->SetAppliedCoreEvents(AppliedCoreWorldEvents, true);
			State->SetEndingHorizonState(ReplicatedHorizon);
		}
	}

	TSet<FName> EventsToRestore;
	TArray<FName> CoreEventsToRestore;
	const bool bPerPlayerServer = UsePerPlayerServerStorage();
	auto ReplayPersistentEffects = [this, World, bResetWorldFirst, &Progress, &EventsToRestore, &CoreEventsToRestore](const TArray<FOutpostQuestEffectDef>& Effects, FName QuestId)
	{
		for (const FOutpostQuestEffectDef& E : Effects)
		{
			if (!bResetWorldFirst)
			{
				// Additive multiplayer load: never close already-open gates, regress courtyard state, or flip active night back to day!
				if (E.Type == EOutpostEffectType::SetGate && !E.bBoolValue)
				{
					continue;
				}
				if (E.Type == EOutpostEffectType::SetCourtyardState)
				{
					// KO1-N7: Courtyard state lives in E.Target.
					EOutpostCourtyardState Target = EOutpostCourtyardState::Ruine;
					const EOutpostCourtyardState Current = AOutpostScene::GetCourtyardState(World);
					if (!OutpostSceneRules::ParseCourtyardState(E.Target, Target)
						|| static_cast<uint8>(Target) <= static_cast<uint8>(Current))
					{
						continue;
					}
				}
				if (E.Type == EOutpostEffectType::SetSceneSwitch && !E.bBoolValue)
				{
					const FName SwName(*E.Target);
					if (AOutpostScene::IsSceneSwitchActive(World, SwName))
					{
						continue;
					}
				}
				if (E.Type == EOutpostEffectType::TriggerLight)
				{
					auto LightRank = [](const FString& Preset) -> int32
					{
						if (Preset.IsEmpty() || Preset.Equals(TEXT("day"), ESearchCase::IgnoreCase)) return 0;
						if (Preset.Equals(TEXT("night"), ESearchCase::IgnoreCase)) return 1;
						if (Preset.Equals(TEXT("breach"), ESearchCase::IgnoreCase)) return 2;
						if (Preset.Equals(TEXT("outpost_finished"), ESearchCase::IgnoreCase)) return 3;
						return 4;
					};
					if (ActiveWave.bActive && !E.Target.Equals(TEXT("night"), ESearchCase::IgnoreCase))
					{
						continue;
					}
					if (!ReplicatedLight.PresetName.IsNone()
						&& LightRank(E.Target) < LightRank(ReplicatedLight.PresetName.ToString()))
					{
						continue;
					}
				}
			}
			if (E.Type == EOutpostEffectType::SetGate
				|| E.Type == EOutpostEffectType::SetCourtyardState
				|| E.Type == EOutpostEffectType::SetSceneSwitch
				|| E.Type == EOutpostEffectType::AddWorldTag
				|| E.Type == EOutpostEffectType::AddPlayerTag
				|| E.Type == EOutpostEffectType::TriggerLight)
			{
				ExecuteSingleEffect(E, Progress.PlayerKey, QuestId);
			}
			else if (E.Type == EOutpostEffectType::TriggerEvent
				&& OutpostQuestRules::IsOneTimeWorldEvent(FName(*E.Target)))
			{
				EventsToRestore.Add(FName(*E.Target));
			}
			else if (E.Type == EOutpostEffectType::CoreWorldEvent && E.bPersist && !E.Target.IsEmpty())
			{
				CoreEventsToRestore.AddUnique(FName(*E.Target));
			}
		}
	};

	// 1. Replay world state for all completed quests in definition order.
	for (const FOutpostQuestDef& Q : Data->Quests())
	{
		if (!Progress.CompletedQuests.Contains(Q.Id))
		{
			continue;
		}
		ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("QStart:%s"), *Q.Id.ToString())));
		ReplayPersistentEffects(Q.OnStart, Q.Id);
		for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
		{
			ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("OStart:%s:%s"), *Q.Id.ToString(), *Obj.Id.ToString())));
			ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("OComplete:%s:%s"), *Q.Id.ToString(), *Obj.Id.ToString())));
			for (const FOutpostQuestPartDef& Part : Obj.Parts)
			{
				if (!Part.CoreEvent.IsNone())
				{
					CoreEventsToRestore.AddUnique(Part.CoreEvent);
				}
			}
			ReplayPersistentEffects(Obj.OnStart, Q.Id);
			if (const FName* ChosenBrId = Progress.RecordedBranchChoices.Find(MakeBranchRecordKey(Q.Id, Obj.Id)))
			{
				for (const FOutpostQuestBranchDef& Br : Obj.Branches)
				{
					if (Br.Id == *ChosenBrId)
					{
						ReplayPersistentEffects(Br.OnChoose, Q.Id);
						break;
					}
				}
			}
			ReplayPersistentEffects(Obj.OnComplete, Q.Id);
		}
		ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("QComplete:%s"), *Q.Id.ToString())));
		ReplayPersistentEffects(Q.OnComplete, Q.Id);
	}

	// 2. Replay OnStart, already-collected parts, and already-completed objectives of currently active quests.
	for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		const FOutpostQuestDef* Q = Data->FindQuest(Inst.QuestId);
		if (!Q)
		{
			continue;
		}
		ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("QStart:%s"), *Q->Id.ToString())));
		ReplayPersistentEffects(Q->OnStart, Q->Id);
		for (int32 i = 0; i < Q->Objectives.Num() && i < Inst.Objectives.Num(); ++i)
		{
			const FOutpostQuestObjectiveDef& Obj = Q->Objectives[i];
			for (const FOutpostQuestPartDef& Part : Obj.Parts)
			{
				if (!Part.CoreEvent.IsNone() && Inst.Objectives[i].CollectedParts.Contains(Part.Id))
				{
					CoreEventsToRestore.AddUnique(Part.CoreEvent);
				}
			}
			if (Inst.Objectives[i].bCompleted)
			{
				ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("OStart:%s:%s"), *Q->Id.ToString(), *Obj.Id.ToString())));
				ExecutedWorldEffectKeys.Add(FName(*FString::Printf(TEXT("OComplete:%s:%s"), *Q->Id.ToString(), *Obj.Id.ToString())));
				ReplayPersistentEffects(Obj.OnStart, Q->Id);
				ReplayPersistentEffects(Obj.OnComplete, Q->Id);
			}
		}
	}

	// 3. Honor saved CourtyardState only in solo saves (on servers it is derived strictly from this player's own quest progress).
	if (!bPerPlayerServer && SavedCourtyardState <= static_cast<uint8>(EOutpostCourtyardState::Fertig))
	{
		const EOutpostCourtyardState Current = AOutpostScene::GetCourtyardState(World);
		const EOutpostCourtyardState SavedState = static_cast<EOutpostCourtyardState>(SavedCourtyardState);
		if (static_cast<uint8>(SavedState) > static_cast<uint8>(Current))
		{
			AOutpostScene::SetCourtyardStateOnServer(World, SavedState);
		}
	}

	// 4. Restore one-time animated world events & generic K1 core world events.
	// KO1-N2: On servers, derive strictly from this player's replayed quests/parts above (ignore any legacy Event:/CoreEvent: flags).
	if (!bPerPlayerServer)
	{
		for (FName Flag : SavedFlags)
		{
			const FString FlagStr = Flag.ToString();
			if (FlagStr.StartsWith(TEXT("Event:"), ESearchCase::IgnoreCase))
			{
				const FName EvName(*FlagStr.RightChop(6));
				if (OutpostQuestRules::IsOneTimeWorldEvent(EvName))
				{
					EventsToRestore.Add(EvName);
				}
			}
			else if (FlagStr.StartsWith(TEXT("CoreEvent:"), ESearchCase::IgnoreCase))
			{
				const FName CoreName(*FlagStr.RightChop(10));
				if (!CoreName.IsNone())
				{
					CoreEventsToRestore.AddUnique(CoreName);
				}
			}
		}
	}
	for (FName EvName : EventsToRestore)
	{
		OutpostQuestRules::DispatchNamedWorldEvent(World, EvName, 0, true);
	}
	for (FName CoreEvName : CoreEventsToRestore)
	{
		TriggerCoreWorldEvent(CoreEvName, true);
	}

	// Restore I6c horizon beacon state if already lit in saved progress / core events (bInstant, without re-animating).
	// KO1-N3: Only apply global scene switches in solo play; on multiplayer servers each player owns their own EndingHorizon.
	if (!bPerPlayerServer)
	{
		if (AppliedCoreWorldEvents.Contains(FName(TEXT("h9_forbearance"))))
		{
			AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("h9_forbearance")), true);
			ReplicatedHorizon.bForbearanceLit = true;
		}
		if (AppliedCoreWorldEvents.Contains(FName(TEXT("h9_deep_kindness"))))
		{
			AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("h9_deep_kindness")), true);
			ReplicatedHorizon.bDeepKindnessLit = true;
		}
		if (AppliedCoreWorldEvents.Contains(FName(TEXT("h9_safe_arrival"))))
		{
			AOutpostScene::SetSceneSwitchOnServer(World, FName(TEXT("h9_safe_arrival")), true);
			ReplicatedHorizon.bSafeArrivalLit = true;
			ReplicatedHorizon.RingOffsetsSeconds = { 0.f, 0.38f, 0.76f };
		}
		ReplicatedHorizon.LitCount = (ReplicatedHorizon.bForbearanceLit ? 1 : 0)
			+ (ReplicatedHorizon.bDeepKindnessLit ? 1 : 0)
			+ (ReplicatedHorizon.bSafeArrivalLit ? 1 : 0);
		if (AOutpostQuestState* State = QuestStateActor.Get())
		{
			State->SetEndingHorizonState(ReplicatedHorizon);
		}
	}
	else if (FPlayerProgress* MutableHorizonProg = PlayersByKey.Find(Progress.PlayerKey))
	{
		if (MutableHorizonProg->bCampaignEnded || MutableHorizonProg->bEndingSeen)
		{
			MutableHorizonProg->EndingHorizon.bForbearanceLit = true;
			MutableHorizonProg->EndingHorizon.bDeepKindnessLit = true;
			MutableHorizonProg->EndingHorizon.bSafeArrivalLit = true;
			MutableHorizonProg->EndingHorizon.LitCount = 3;
			MutableHorizonProg->EndingHorizon.RingOffsetsSeconds = { 0.f, 0.38f, 0.76f };
		}
	}

	// 5. Restore reached or pending campaign ending cleanly (respect per-player bEndingSeen & saved PendingEndingElapsedSeconds).
	if (FPlayerProgress* MutableProg = PlayersByKey.Find(Progress.PlayerKey))
	{
		for (const FOutpostQuestDef& Q : Data->Quests())
		{
			if (!MutableProg->CompletedQuests.Contains(Q.Id))
			{
				continue;
			}
			for (const FOutpostQuestEffectDef& E : Q.OnComplete)
			{
				if (E.Type != EOutpostEffectType::ShowEnding)
				{
					continue;
				}
				if (MutableProg->bCampaignEnded)
				{
					// Restore title/id cleanly without re-triggering the ending overlay when already seen by this player.
					MutableProg->bPendingEnding = false;
					MutableProg->PendingEndingId = FName(*E.Target);
					MutableProg->PendingEndingWaitLineId = NAME_None;
					MutableProg->EndingTitleEn = E.LabelEn;
					MutableProg->EndingTitleDe = E.LabelDe;
					if (!MutableProg->bEndingSeen)
					{
						ReplicatedEnding.bEnded = true;
						ReplicatedEnding.EndingId = MutableProg->PendingEndingId;
						ReplicatedEnding.TitleEn = E.LabelEn;
						ReplicatedEnding.TitleDe = E.LabelDe;
					}
				}
				else
				{
					// Review 28441c8 Finding 1 / Auftrag F2 A.5: reset wait timer & recovery counter on reload and cleanly
					// restart the closing dialog so H9-14 can finish. Never activate ending immediately on restart failure
					// when a wait line is configured; keep bPendingEnding active so Tick() runs two recovery retries first.
					MutableProg->bPendingEnding = true;
					MutableProg->PendingEndingElapsedSeconds = 0.f;
					MutableProg->PendingEndingLastActiveLineId = NAME_None;
					MutableProg->PendingEndingLastFinishedLineId = NAME_None;
					MutableProg->PendingEndingRecoveryAttempts = 0;
					MutableProg->PendingEndingId = FName(*E.Target);
					MutableProg->PendingEndingWaitLineId = E.WaitForDialogLineId;
					MutableProg->EndingTitleEn = E.LabelEn;
					MutableProg->EndingTitleDe = E.LabelDe;
					bool bRestartedDialog = false;
					if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
					{
						for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
						{
							if (Obj.Type == EOutpostObjectiveType::TalkTo && !Obj.DialogTrigger.IsEmpty())
							{
								bRestartedDialog = Dialog->RestartDialogFromLineForPlayer(
									MutableProg->PlayerKey, Obj.DialogTrigger, NAME_None, false);
								break;
							}
						}
					}
					if (E.WaitForDialogLineId.IsNone())
					{
						ActivateEndingForPlayer(*MutableProg, FName(*E.Target), E.LabelEn, E.LabelDe);
					}
					else if (!bRestartedDialog)
					{
						UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] closing dialog restart failed during reload (waitLine='%s'); keeping pending ending for recovery retries"),
							*RedactPlayerKeyForLog(MutableProg->PlayerKey), *E.WaitForDialogLineId.ToString());
					}
				}
			}
		}
	}

	// 6. Rebuild active combat/boss/wave/survive checkpoints cleanly on load (Porter, H2b gun defenders, Wave, Brood Mother).
	RestoreActiveCheckpointsForProgress(Progress);

	SyncCharacterQuestBuffs();
}

void UOutpostQuestSubsystem::RestoreActiveCheckpointsForProgress(const FPlayerProgress& Progress)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		const FOutpostQuestDef* Q = Data->FindQuest(Inst.QuestId);
		if (!Q) continue;
		TArray<int32> Actionable;
		GetCurrentActionableObjectiveIndices(Inst, *Q, Actionable);
		for (int32 ObjIdx : Actionable)
		{
			const FOutpostQuestObjectiveDef& Obj = Q->Objectives[ObjIdx];
			if (!Obj.WaveId.IsNone())
			{
				if (!ActiveWave.bActive || ActiveWave.WaveId != Obj.WaveId)
				{
					const FOutpostWaveConfigDef* WaveCfg = Data->FindWave(Obj.WaveId);
					const bool bHasResumeTag = WaveCfg && !WaveCfg->SkipPausePlayerTag.IsEmpty()
						&& Progress.PlayerTags.HasTag(FGameplayTag::RequestGameplayTag(FName(*WaveCfg->SkipPausePlayerTag), false));
					const int32 StartStage = (Obj.WaveStageIndex >= 2 || bHasResumeTag) ? 2 : 0;
					StartWave(Obj.WaveId, StartStage);
				}
			}
			else if (!Obj.EncounterSpawns.IsEmpty())
			{
				// Review a736475 Finding 4 + Review 28441c8 Finding 2: restore every missing enemy tag group defined in EncounterSpawns
				// (e.g. Porter + Porter's 3 adds in H2, and the 4 runners + 1 spitter in the H8 shaft) with zero duplicates on double load.
				EnsureEncounterSpawnsForObjective(Obj, Progress.PlayerKey, Q->Id);
			}
			else
			{
				// If loaded at an interact objective that resumes a paused wave (e.g. Patience handover), restore paused wave state.
				for (const FOutpostQuestEffectDef& Eff : Obj.OnComplete)
				{
					if (Eff.Type == EOutpostEffectType::ResumeWave && !Eff.Target.IsEmpty())
					{
						if (!ActiveWave.bActive || ActiveWave.WaveId != FName(*Eff.Target))
						{
							ActiveWave = FWaveRuntime();
							ActiveWave.bActive = true;
							ActiveWave.WaveId = FName(*Eff.Target);
							ActiveWave.StageIndex = FMath::Max(0, Eff.IntValue - 1);
							ActiveWave.bWaitingForResume = true;
							ActiveWave.bResumedInAttempt = false;
							ActiveWave.AttemptNumber = 1;
						}
						break;
					}
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem)
{
	if (!SaveSubsystem || !IsServerWorld() || !GetWorld())
	{
		return;
	}
	if (UsePerPlayerServerStorage())
	{
		if (bAutoSaveEnabled)
		{
			for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
			{
				if (HasUniqueServerPlayerKey(Pair.Key))
				{
					SavePlayerProgressToSaveSubsystem(Pair.Key);
				}
			}
		}
		return;
	}
	const FString TargetKey = !PrimarySavedPlayerKey.IsEmpty()
		? PrimarySavedPlayerKey
		: GetPrimaryPlayerKeyInWorld(GetWorld());
	const FPlayerProgress* Progress = PlayersByKey.Find(TargetKey);
	if (!Progress)
	{
		return;
	}
	if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), TargetKey))
	{
		if (Char->IsAlive())
		{
			SaveSubsystem->SetWorldPlaceInMemory(
				Char->GetActorLocation(),
				Char->GetActorRotation().Yaw,
				DetectZoneUnderCharacter(Char));
		}
		else
		{
			// Paper-walkthrough / I6b rule: leaving the game while downed saves the last safe checkpoint so reload never traps the player.
			FTransform SafeTf;
			if (ResolveSafeRespawnTransform(TargetKey, SafeTf))
			{
				SaveSubsystem->SetWorldPlaceInMemory(
					SafeTf.GetLocation(),
					SafeTf.Rotator().Yaw,
					NAME_None);
			}
		}
	}
	FOutpostQuestProgressSave SaveStruct;
	BuildOutpostQuestProgressSave(*Progress, SaveStruct, true);
	SaveSubsystem->SetQuestProgressInMemory(SaveStruct);
}

bool UOutpostQuestSubsystem::SavePlayerProgressToSaveSubsystem(const FString& PlayerKey)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return false;
	}
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Save || !Progress)
	{
		return false;
	}

	if (UsePerPlayerServerStorage())
	{
		if (!HasUniqueServerPlayerKey(PlayerKey))
		{
			return false;
		}
		FOutpostQuestProgressSave SaveStruct;
		BuildOutpostQuestProgressSave(*Progress, SaveStruct, false);
		FString WriteErr;
		const bool bSaved = Save->SaveServerPlayerQuestProgress(PlayerKey, SaveStruct, &WriteErr);
		if (bSaved)
		{
			DiskSaveCount++;
			// KO1-N10: Persist this player's safe world place alongside their server quest progress so hard crashes never desync place & quest.
			if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), PlayerKey))
			{
				if (Char->IsDowned())
				{
					FOutpostSafePointInfo SafePt;
					if (UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(Char, SafePt))
					{
						Save->SaveServerPlayerWorldPlace(PlayerKey, SafePt.Location, SafePt.Yaw, SafePt.ZoneId);
					}
				}
				else if (Char->IsAlive())
				{
					FVector SaveLoc = Char->GetActorLocation();
					float SaveYaw = Char->GetActorRotation().Yaw;
					FName SaveZone = DetectZoneUnderCharacter(Char);
					const AOutpostLift* Lift = AOutpostLift::FindLift(GetWorld(), 0);
					const TArray<FVector> DefaultPath = {
						FVector(800.f, 1800.f, -2600.f),
						FVector(800.f, 3500.f, -600.f),
						FVector(-4600.f, 3500.f, -600.f),
						FVector(-4600.f, 2000.f, 0.f),
					};
					const TArray<FVector>& LiftPath = (Lift && !Lift->GetPath().IsEmpty()) ? Lift->GetPath() : DefaultPath;
					if (OutpostLiftRules::IsPointInLiftShaftOrNest(LiftPath, SaveLoc) && !OutpostLiftRules::IsPointInLowerNest(SaveLoc))
					{
						const FTransform TopExit = Lift
							? Lift->GetSafeTopExitTransform()
							: FTransform(FRotator(0.f, -90.f, 0.f), OutpostLiftRules::ResolveSafeTopExitPosition(LiftPath.Last()));
						SaveLoc = TopExit.GetLocation();
						SaveYaw = TopExit.GetRotation().Rotator().Yaw;
						SaveZone = FName(TEXT("raum5_porter"));
					}
					Save->SaveServerPlayerWorldPlace(PlayerKey, SaveLoc, SaveYaw, SaveZone);
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: failed to persist per-player server quest progress (%s)"), *WriteErr);
		}
		return bSaved;
	}

	if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), PlayerKey); Char && Char->IsAlive())
	{
		const FVector Loc = Char->GetActorLocation();
		const float Yaw = Char->GetActorRotation().Yaw;
		const FName Zone = DetectZoneUnderCharacter(Char);
		Save->SetWorldPlaceInMemory(Loc, Yaw, Zone);
	}

	FOutpostQuestProgressSave SaveStruct;
	BuildOutpostQuestProgressSave(*Progress, SaveStruct, true);
	const bool bSaved = Save->SaveQuestProgress(SaveStruct);
	if (bSaved)
	{
		DiskSaveCount++;
	}
	return bSaved;
}

bool UOutpostQuestSubsystem::LoadPlayerProgressFromSaveSubsystem(const FString& PlayerKey, bool bRestoreWorldPlace)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return false;
	}
	UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Save || !Data || !Data->IsLoaded())
	{
		return false;
	}

	if (UsePerPlayerServerStorage())
	{
		bLastServerQuestLoadCorrupt = false;
		if (!HasUniqueServerPlayerKey(PlayerKey))
		{
			return false;
		}
		FOutpostQuestProgressSave Saved;
		bool bExistedButCorrupt = false;
		FString ReadErr;
		const bool bReadOk = Save->LoadServerPlayerQuestProgress(PlayerKey, Saved, bExistedButCorrupt, &ReadErr);
		if (!bReadOk)
		{
			if (bExistedButCorrupt)
			{
				FString QuarantinePath;
				Save->QuarantineCorruptFile(Save->GetServerPlayerQuestFilePath(PlayerKey), &QuarantinePath);
				bLastServerQuestLoadCorrupt = true;
				UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: quarantined corrupt per-player server quest file (%s)"), *ReadErr);
			}
			return false;
		}
		const bool bResetWorldFirst = PlayersByKey.Num() <= 1;
		return ApplySavedQuestProgressStruct(PlayerKey, Saved, bRestoreWorldPlace, bResetWorldFirst);
	}

	return ApplySavedQuestProgressStruct(PlayerKey, Save->GetQuestProgress(), bRestoreWorldPlace, true);
}

bool UOutpostQuestSubsystem::ApplySavedQuestProgressStruct(
	const FString& PlayerKey,
	const FOutpostQuestProgressSave& Saved,
	bool bRestoreWorldPlace,
	bool bResetWorldFirst)
{
	const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Save || !Data || !Data->IsLoaded())
	{
		return false;
	}

	if (Saved.CompletedQuests.IsEmpty() && Saved.ActiveQuestId.IsNone() && Saved.Flags.IsEmpty())
	{
		return false;
	}

	EnsureQuestStateActor();
	CancelShootingRangeForPlayer(PlayerKey, true);

	FPlayerProgress& Progress = PlayersByKey.FindOrAdd(PlayerKey);
	const int32 PreservedParty = Progress.PartyId;
	Progress = FPlayerProgress();
	Progress.PlayerKey = PlayerKey;
	Progress.PartyId = PreservedParty;
	Progress.bConnected = true;

	for (FName DoneId : Saved.CompletedQuests)
	{
		if (Data->FindQuest(DoneId))
		{
			Progress.CompletedQuests.Add(DoneId);
		}
	}

	// Restore world & player gameplay tags from Flags (KO1-N2: ignore global WorldTag:* on per-player server loads).
	const bool bLoadGlobalWorldFlags = !UsePerPlayerServerStorage();
	for (FName Flag : Saved.Flags)
	{
		const FString FlagStr = Flag.ToString();
		if (bLoadGlobalWorldFlags && FlagStr.StartsWith(TEXT("WorldTag:"), ESearchCase::IgnoreCase))
		{
			const FGameplayTag Tag = ResolveRegisteredGameplayTag(FlagStr.RightChop(9));
			if (Tag.IsValid())
			{
				WorldTags.AddTag(Tag);
			}
		}
		else if (FlagStr.StartsWith(TEXT("PlayerTag:"), ESearchCase::IgnoreCase))
		{
			const FGameplayTag Tag = ResolveRegisteredGameplayTag(FlagStr.RightChop(10));
			if (Tag.IsValid())
			{
				Progress.PlayerTags.AddTag(Tag);
			}
		}
		else if (FlagStr.StartsWith(TEXT("SupplyClaim:"), ESearchCase::IgnoreCase))
		{
			const FName CrateId(*FlagStr.RightChop(12));
			if (!CrateId.IsNone())
			{
				Progress.ClaimedSupplyCrates.Add(CrateId);
			}
		}
	}

	// Rebuild active quests from saved ActiveQuestId, explicit ActiveQuest:<Id> flags (for non-autoStart side quests),
	// and all auto-start quests whose prerequisites are met (e.g. parallel H2b trio).
	if (!Saved.ActiveQuestId.IsNone() && !Progress.CompletedQuests.Contains(Saved.ActiveQuestId))
	{
		if (const FOutpostQuestDef* PrimaryDef = Data->FindQuest(Saved.ActiveQuestId))
		{
			StartQuestForPlayer(Progress, *PrimaryDef, false);
		}
	}
	for (FName Flag : Saved.Flags)
	{
		const FString FlagStr = Flag.ToString();
		if (FlagStr.StartsWith(TEXT("ActiveQuest:"), ESearchCase::IgnoreCase))
		{
			const FName ActiveId(*FlagStr.RightChop(12));
			if (!ActiveId.IsNone())
			{
				if (const FOutpostQuestDef* ActiveDef = Data->FindQuest(ActiveId))
				{
					if (IsQuestBlockedByMissingAssets(*ActiveDef))
					{
						continue;
					}
					// Repeatable quests may also be in CompletedQuests from a prior clear while active again.
					if (ActiveDef->bRepeatable && Progress.CompletedQuests.Contains(ActiveId))
					{
						Progress.CompletedQuests.Remove(ActiveId);
					}
					StartQuestForPlayer(Progress, *ActiveDef, false);
				}
			}
		}
		else if (FlagStr.StartsWith(TEXT("BranchChoice:"), ESearchCase::IgnoreCase))
		{
			const FString Rest = FlagStr.RightChop(13);
			int32 LastColon = INDEX_NONE;
			if (Rest.FindLastChar(TEXT(':'), LastColon) && LastColon > 0 && LastColon + 1 < Rest.Len())
			{
				const FName Key(*Rest.Left(LastColon));
				const FName BranchId(*Rest.Mid(LastColon + 1));
				Progress.RecordedBranchChoices.Add(Key, BranchId);
			}
		}
		else if (FlagStr.StartsWith(TEXT("RepeatSuppressed:"), ESearchCase::IgnoreCase))
		{
			const FName SupQ(*FlagStr.RightChop(17));
			if (!SupQ.IsNone())
			{
				Progress.RepeatLootSuppressedQuests.Add(SupQ);
			}
		}
	}
	for (const TPair<FName, int32>& Counter : Saved.Counters)
	{
		const FString KeyStr = Counter.Key.ToString();
		if (KeyStr.StartsWith(TEXT("QuestDoneCount:"), ESearchCase::IgnoreCase))
		{
			const FName QId(*KeyStr.RightChop(15));
			if (!QId.IsNone() && Counter.Value > 0)
			{
				Progress.QuestCompletionCounts.Add(QId, Counter.Value);
				Progress.RepeatLootSuppressedQuests.Add(QId);
			}
		}
		else if (KeyStr.StartsWith(TEXT("RangeBest:"), ESearchCase::IgnoreCase))
		{
			const FName BestKey(*KeyStr.RightChop(10));
			if (!BestKey.IsNone() && Counter.Value > 0)
			{
				Progress.ShootingRangeBestScores.Add(BestKey, Counter.Value);
			}
		}
	}
	EvaluateAutoStartQuests(Progress, false);

	// Restore per-objective completion, counters, parts and proximity triggers.
	for (FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
		for (int32 i = 0; i < Inst.Objectives.Num(); ++i)
		{
			FObjectiveProgress& Obj = Inst.Objectives[i];
			const FString Prefix = FString::Printf(TEXT("%s:%s"), *Inst.QuestId.ToString(), *Obj.ObjectiveId.ToString());
			const FName DoneFlag(*FString::Printf(TEXT("ObjDone:%s"), *Prefix));
			if (Saved.Flags.Contains(DoneFlag))
			{
				Obj.bCompleted = true;
			}
			else if (Inst.QuestId == Saved.ActiveQuestId && i < Saved.ActiveStageIndex)
			{
				Obj.bCompleted = true;
			}

			if (const int32* SavedCount = Saved.Counters.Find(FName(*FString::Printf(TEXT("ObjCount:%s"), *Prefix))))
			{
				Obj.Count = *SavedCount;
				if (Def && Def->Objectives.IsValidIndex(i) && Def->Objectives[i].Type == EOutpostObjectiveType::SurviveTime)
				{
					Obj.ElapsedSeconds = static_cast<float>(*SavedCount);
				}
			}

			const FString PartPrefix = FString::Printf(TEXT("Part:%s:"), *Prefix);
			const FString ProxPrefix = FString::Printf(TEXT("Prox:%s:"), *Inst.QuestId.ToString());
			if (const FName* SavedBr = Progress.RecordedBranchChoices.Find(MakeBranchRecordKey(Inst.QuestId, Obj.ObjectiveId)))
			{
				Obj.ChosenBranchId = *SavedBr;
			}
			for (FName Flag : Saved.Flags)
			{
				const FString FlagStr = Flag.ToString();
				if (FlagStr.StartsWith(PartPrefix, ESearchCase::IgnoreCase))
				{
					Obj.CollectedParts.Add(FName(*FlagStr.RightChop(PartPrefix.Len())));
				}
				else if (FlagStr.StartsWith(ProxPrefix, ESearchCase::IgnoreCase))
				{
					Obj.FiredProximityTriggers.Add(FName(*FlagStr.RightChop(ProxPrefix.Len())));
				}
			}
		}
	}

	// Restore tracked quest/group slots (1..3), ending state and playtime from Saved.Flags / Saved.Counters.
	TArray<TPair<int32, FName>> SavedTracked;
	bool bSawTrackSavedFlag = false;
	for (FName Flag : Saved.Flags)
	{
		const FString FlagStr = Flag.ToString();
		if (FlagStr.Equals(TEXT("Track:Saved"), ESearchCase::IgnoreCase)
			|| FlagStr.Equals(TEXT("Track:Empty"), ESearchCase::IgnoreCase))
		{
			bSawTrackSavedFlag = true;
		}
		else if (FlagStr.StartsWith(TEXT("Track:"), ESearchCase::IgnoreCase))
		{
			bSawTrackSavedFlag = true;
			const FString Rest = FlagStr.RightChop(6);
			int32 ColonIdx = INDEX_NONE;
			if (Rest.FindChar(TEXT(':'), ColonIdx) && ColonIdx > 0 && ColonIdx + 1 < Rest.Len())
			{
				const int32 SlotNum = FCString::Atoi(*Rest.Left(ColonIdx));
				const FName TrackId = CanonicalizeEntryId(FName(*Rest.Mid(ColonIdx + 1)));
				if (SlotNum >= 1 && SlotNum <= OutpostQuestRules::MaxTrackedQuests && !TrackId.IsNone())
				{
					SavedTracked.Add({ SlotNum, TrackId });
				}
			}
		}
		else if (FlagStr.StartsWith(TEXT("EndingReached:"), ESearchCase::IgnoreCase))
		{
			Progress.bCampaignEnded = true;
			Progress.bPendingEnding = false;
			Progress.PendingEndingId = FName(*FlagStr.RightChop(14));
		}
		else if (FlagStr.StartsWith(TEXT("EndingSeen:"), ESearchCase::IgnoreCase))
		{
			Progress.bEndingSeen = true;
		}
		else if (FlagStr.StartsWith(TEXT("EndingPending:"), ESearchCase::IgnoreCase))
		{
			const FString Rest = FlagStr.RightChop(14);
			int32 ColonIdx = INDEX_NONE;
			if (Rest.FindChar(TEXT(':'), ColonIdx) && ColonIdx > 0)
			{
				Progress.bPendingEnding = true;
				Progress.PendingEndingId = FName(*Rest.Left(ColonIdx));
				Progress.PendingEndingWaitLineId = FName(*Rest.Mid(ColonIdx + 1));
			}
		}
		else if (FlagStr.StartsWith(TEXT("GrantedItem:"), ESearchCase::IgnoreCase))
		{
			const FName Key(*FlagStr.RightChop(12));
			if (!Key.IsNone())
			{
				Progress.GrantedItemKeys.Add(Key);
			}
		}
		else if (FlagStr.StartsWith(TEXT("PendingGrant:"), ESearchCase::IgnoreCase))
		{
			const FName PendingKey(*FlagStr.RightChop(13));
			if (!PendingKey.IsNone())
			{
				for (const FOutpostQuestDef& Q : Data->Quests())
				{
					for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
					{
						for (const FOutpostQuestEffectDef& E : Obj.OnComplete)
						{
							if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
								&& MakeGrantItemKey(Q.Id, Obj.Id, E) == PendingKey)
							{
								const bool bExists = Progress.PendingItemGrants.ContainsByPredicate(
									[PendingKey](const FPendingQuestItemGrant& P) { return P.GrantKey == PendingKey; });
								if (!bExists)
								{
									Progress.PendingItemGrants.Add({ PendingKey, E });
								}
							}
						}
						for (const FOutpostQuestBranchDef& Br : Obj.Branches)
						{
							for (const FOutpostQuestEffectDef& E : Br.OnChoose)
							{
								if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
									&& MakeGrantItemKey(Q.Id, Obj.Id, E) == PendingKey)
								{
									const bool bExists = Progress.PendingItemGrants.ContainsByPredicate(
										[PendingKey](const FPendingQuestItemGrant& P) { return P.GrantKey == PendingKey; });
									if (!bExists)
									{
										Progress.PendingItemGrants.Add({ PendingKey, E });
									}
								}
							}
						}
						for (const FOutpostShootingRangeDifficultyDef& Diff : Obj.RangeDifficulties)
						{
							const FName DiffCtx(*FString::Printf(TEXT("%s_diff%d"), *Obj.Id.ToString(), Diff.DifficultyIndex));
							for (const FOutpostQuestEffectDef& E : Diff.FirstClearRewards)
							{
								if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
									&& MakeGrantItemKey(Q.Id, DiffCtx, E) == PendingKey)
								{
									const bool bExists = Progress.PendingItemGrants.ContainsByPredicate(
										[PendingKey](const FPendingQuestItemGrant& P) { return P.GrantKey == PendingKey; });
									if (!bExists)
									{
										Progress.PendingItemGrants.Add({ PendingKey, E });
									}
								}
							}
						}
					}
					for (const FOutpostQuestEffectDef& E : Q.OnComplete)
					{
						if ((E.Type == EOutpostEffectType::GrantItem || E.Type == EOutpostEffectType::GrantWeaponSoul)
							&& MakeGrantItemKey(Q.Id, NAME_None, E) == PendingKey)
						{
							const bool bExists = Progress.PendingItemGrants.ContainsByPredicate(
								[PendingKey](const FPendingQuestItemGrant& P) { return P.GrantKey == PendingKey; });
							if (!bExists)
							{
								Progress.PendingItemGrants.Add({ PendingKey, E });
							}
						}
					}
				}
			}
		}
	}
	Progress.PendingItemGrants.RemoveAll([&Progress](const FPendingQuestItemGrant& P) { return Progress.GrantedItemKeys.Contains(P.GrantKey); });
	if (const int32* SavedPlaytime = Saved.Counters.Find(FName(TEXT("PlaytimeSec"))))
	{
		Progress.PlaytimeSeconds = static_cast<float>(FMath::Max(0, *SavedPlaytime));
	}
	// Review 28441c8 Finding 1: ignore any legacy PendingEndingElapsedMs counter; always restart closing wait fresh at 0s.
	Progress.PendingEndingElapsedSeconds = 0.f;
	Progress.PendingEndingLastActiveLineId = NAME_None;
	Progress.PendingEndingLastFinishedLineId = NAME_None;
	Progress.PendingEndingRecoveryAttempts = 0;
	if (bSawTrackSavedFlag)
	{
		Progress.TrackedEntryIds.Reset();
	}
	SavedTracked.Sort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FName>& Pair : SavedTracked)
	{
		Progress.TrackedEntryIds.AddUnique(Pair.Value);
	}
	Progress.bHasExplicitTrackState = bSawTrackSavedFlag;
	// Finding 13: if the player intentionally saved an empty tracking list (Track:Saved), do NOT auto-refill it on load.
	PruneAndAutoTrack(Progress, !bSawTrackSavedFlag && SavedTracked.IsEmpty());

	ReapplyWorldStateForProgress(Progress, Saved.Flags, Saved.CourtyardState, bResetWorldFirst);
	// Review 28441c8 Finding 1: immediately propagate Player.Weapon.Patience unlock BEFORE any inventory magazine clamp.
	SyncCharacterQuestBuffs();

	if (bRestoreWorldPlace)
	{
		FOutpostWorldPlaceSave Place;
		bool bHasPlace = false;
		if (UsePerPlayerServerStorage())
		{
			if (UOutpostSaveSubsystem* MutableSave = UOutpostSaveSubsystem::Find(this))
			{
				bHasPlace = MutableSave->LoadServerPlayerWorldPlace(PlayerKey, Place) && Place.bHasSavedPosition;
			}
		}
		else
		{
			Place = Save->GetWorldPlace();
			bHasPlace = Place.bHasSavedPosition;
		}
		if (bHasPlace && !Place.PositionCm.ContainsNaN())
		{
			if (AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), PlayerKey))
			{
				FVector Dest = Place.PositionCm;
				FRotator Rot(0.f, Place.YawDegrees, 0.f);
				if (!IsSavedLocationCompatibleWithProgress(PlayerKey, Dest, Place.Zone))
				{
					FTransform SafeTf;
					if (ResolveSafeRespawnTransform(PlayerKey, SafeTf))
					{
						Dest = SafeTf.GetLocation();
						Rot = SafeTf.GetRotation().Rotator();
					}
				}
				GetWorld()->FindTeleportSpot(Char, Dest, Rot);
				Char->TeleportTo(Dest, Rot, false, true);
			}
		}
	}

	bStateDirty = true;
	SyncReplicatedState();
	NotifyQuestbookChangedForPlayer(PlayerKey);
	return true;
}

void UOutpostQuestSubsystem::CollectPartyMembers(
	const FString& SourcePlayerKey,
	TArray<FPlayerProgress*>& OutMembers,
	const FVector* OptionalProximityOrigin,
	float MaxProximityCm)
{
	OutMembers.Reset();
	FPlayerProgress* Source = PlayersByKey.Find(SourcePlayerKey);
	if (!Source)
	{
		return;
	}
	OutMembers.Add(Source);
	// PartyId 0 means solo (no shared quest progress with other solo players).
	if (Source->PartyId <= 0)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const float MaxDistSq = FMath::Square(FMath::Max(100.f, MaxProximityCm));
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		if (&Pair.Value != Source && Pair.Value.bConnected && Pair.Value.PartyId == Source->PartyId)
		{
			if (OptionalProximityOrigin && World)
			{
				// KO1-1: Shared quest progress & kills count only for party members nearby (headless tests without pawns remain compatible).
				if (const AOutpostCharacter* MemberChar = FindCharacterForPlayerKey(World, Pair.Value.PlayerKey))
				{
					const FVector MemberLoc = MemberChar->GetActorLocation();
					if (FVector::DistSquared(MemberLoc, *OptionalProximityOrigin) > MaxDistSq
						|| FMath::Abs(MemberLoc.Z - OptionalProximityOrigin->Z) > OutpostQuestRules::PartyShareMaxDeltaZCm)
					{
						continue;
					}
				}
			}
			OutMembers.Add(&Pair.Value);
		}
	}
}

void UOutpostQuestSubsystem::CollectEligiblePartyMembers(const FString& SourcePlayerKey, FName RequiredQuestId, bool bAllowCompleted, TArray<FPlayerProgress*>& OutMembers, FName RequiredObjectiveId)
{
	OutMembers.Reset();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	TArray<FPlayerProgress*> Party;
	const AOutpostCharacter* SourceChar = FindCharacterForPlayerKey(GetWorld(), SourcePlayerKey);
	const FVector SourceLoc = SourceChar ? SourceChar->GetActorLocation() : FVector::ZeroVector;
	CollectPartyMembers(SourcePlayerKey, Party, SourceChar ? &SourceLoc : nullptr);
	for (FPlayerProgress* Member : Party)
	{
		if (!Member) continue;
		if (Member->PlayerKey.Equals(SourcePlayerKey, ESearchCase::IgnoreCase) || RequiredQuestId.IsNone())
		{
			OutMembers.Add(Member);
			continue;
		}
		const FActiveQuestInstance* ActiveInst = Member->ActiveQuests.FindByPredicate(
			[RequiredQuestId](const FActiveQuestInstance& I) { return I.QuestId == RequiredQuestId; });
		const bool bHasDone = bAllowCompleted && Member->CompletedQuests.Contains(RequiredQuestId);
		if (bHasDone)
		{
			OutMembers.Add(Member);
			continue;
		}
		if (!ActiveInst)
		{
			continue;
		}
		// Review b69f198 Finding 8: when scoped to a specific objective (e.g. h7_take_patience), do NOT grant tags/items
		// to a teammate still stuck on an earlier objective (e.g. h7_hold_gate) — only if that objective is actionable or completed for them.
		if (!RequiredObjectiveId.IsNone() && Data && Data->IsLoaded())
		{
			if (const FOutpostQuestDef* QDef = Data->FindQuest(RequiredQuestId))
			{
				const int32 TargetObjIdx = QDef->Objectives.IndexOfByPredicate(
					[RequiredObjectiveId](const FOutpostQuestObjectiveDef& O) { return O.Id == RequiredObjectiveId; });
				if (TargetObjIdx != INDEX_NONE && ActiveInst->Objectives.IsValidIndex(TargetObjIdx))
				{
					const bool bObjDone = ActiveInst->Objectives[TargetObjIdx].bCompleted;
					const bool bObjReady = ArePriorObjectivesComplete(*ActiveInst, *QDef, TargetObjIdx);
					if (!bObjDone && !bObjReady)
					{
						continue;
					}
				}
			}
		}
		OutMembers.Add(Member);
	}
}

void UOutpostQuestSubsystem::EvaluateAutoStartQuests(FPlayerProgress& Progress, bool bExecuteEffects)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		if (!Def.bAutoStart || Progress.CompletedQuests.Contains(Def.Id))
		{
			continue;
		}
		const bool bAlreadyActive = Progress.ActiveQuests.ContainsByPredicate(
			[&Def](const FActiveQuestInstance& Inst) { return Inst.QuestId == Def.Id; });
		if (bAlreadyActive)
		{
			continue;
		}
		if (Def.AllOfPrerequisites.IsEmpty() && Def.AnyOfPrerequisites.IsEmpty()
			&& !Data->File().EntryQuestIds.Contains(Def.Id))
		{
			continue;
		}
		if (OutpostQuestRules::ArePrerequisitesMet(Def, Progress.CompletedQuests))
		{
			StartQuestForPlayer(Progress, Def, bExecuteEffects);
		}
	}
}

bool UOutpostQuestSubsystem::StartQuestForPlayer(FPlayerProgress& Progress, const FOutpostQuestDef& Def, bool bExecuteEffects)
{
	if (IsQuestBlockedByMissingAssets(Def))
	{
		return false;
	}
	if (Progress.CompletedQuests.Contains(Def.Id))
	{
		return false;
	}
	const bool bAlreadyActive = Progress.ActiveQuests.ContainsByPredicate(
		[&Def](const FActiveQuestInstance& Inst) { return Inst.QuestId == Def.Id; });
	if (bAlreadyActive)
	{
		return false;
	}

	FActiveQuestInstance Inst;
	Inst.QuestId = Def.Id;
	Inst.Objectives.Reserve(Def.Objectives.Num());
	for (const FOutpostQuestObjectiveDef& ObjDef : Def.Objectives)
	{
		FObjectiveProgress ObjProg;
		ObjProg.ObjectiveId = ObjDef.Id;
		Inst.Objectives.Add(MoveTemp(ObjProg));
	}
	const int32 NewIndex = Progress.ActiveQuests.Add(MoveTemp(Inst));
	PruneAndAutoTrack(Progress, !Progress.bHasExplicitTrackState || !Progress.TrackedEntryIds.IsEmpty());
	bStateDirty = true;
	NotifyQuestbookChangedForPlayer(Progress.PlayerKey);

	UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] started '%s'"),
		*RedactPlayerKeyForLog(Progress.PlayerKey), *Def.Id.ToString());

	if (bExecuteEffects)
	{
		const FName WorldKey(*FString::Printf(TEXT("QStart:%s"), *Def.Id.ToString()));
		if (!ExecutedWorldEffectKeys.Contains(WorldKey))
		{
			ExecutedWorldEffectKeys.Add(WorldKey);
			ExecuteEffects(Def.OnStart, Progress.PlayerKey, Def.Id);
		}
		else
		{
			// Still apply per-player tags, items and personal dialog if another player already triggered world-level start effects.
			for (const FOutpostQuestEffectDef& E : Def.OnStart)
			{
				if (E.Type == EOutpostEffectType::AddPlayerTag
					|| E.Type == EOutpostEffectType::GrantItem
					|| E.Type == EOutpostEffectType::TriggerDialog)
				{
					ExecuteSingleEffect(E, Progress.PlayerKey, Def.Id);
				}
			}
		}
	}

	StartEligibleObjectives(Progress, Progress.ActiveQuests[NewIndex], Def, bExecuteEffects);
	return true;
}

bool UOutpostQuestSubsystem::ArePriorObjectivesComplete(const FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, int32 ObjectiveIndex) const
{
	const FName MyGroup = Def.Objectives[ObjectiveIndex].ParallelGroup;
	for (int32 i = 0; i < ObjectiveIndex; ++i)
	{
		if (Instance.Objectives[i].bCompleted)
		{
			continue;
		}
		const FName OtherGroup = Def.Objectives[i].ParallelGroup;
		if (!MyGroup.IsNone() && MyGroup == OtherGroup)
		{
			continue; // Same parallel group can be completed in any order.
		}
		return false;
	}
	return true;
}

void UOutpostQuestSubsystem::GetCurrentActionableObjectiveIndices(const FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	for (int32 i = 0; i < Def.Objectives.Num() && i < Instance.Objectives.Num(); ++i)
	{
		if (!Instance.Objectives[i].bCompleted && ArePriorObjectivesComplete(Instance, Def, i))
		{
			OutIndices.Add(i);
		}
	}
}

bool UOutpostQuestSubsystem::IsDefeatEnemiesObjectiveReadyToComplete(const FOutpostQuestObjectiveDef& ObjDef, const FObjectiveProgress& ObjProg) const
{
	if (ObjProg.Count < ObjDef.RequiredCount)
	{
		return false;
	}
	for (FName ReqProxId : ObjDef.RequiredProximityTriggers)
	{
		if (!ObjProg.FiredProximityTriggers.Contains(ReqProxId))
		{
			return false;
		}
	}
	if (!ObjDef.RequiredClearEnemyTag.IsEmpty()
		&& CountLivingEnemiesWithTag(FName(*ObjDef.RequiredClearEnemyTag)) > 0)
	{
		return false;
	}
	return true;
}

void UOutpostQuestSubsystem::ComputeDefeatEnemiesProgress(
	const FOutpostQuestObjectiveDef& ObjDef,
	const FObjectiveProgress* ObjProg,
	int32& OutCurrent,
	int32& OutRequired) const
{
	const int32 BaseRequired = FMath::Max(1, ObjDef.RequiredCount);
	const int32 BaseCount = ObjProg ? ObjProg->Count : 0;
	if (ObjDef.RequiredClearEnemyTag.IsEmpty())
	{
		OutRequired = BaseRequired;
		OutCurrent = BaseCount;
		return;
	}

	int32 RequiredTagTotal = 0;
	bool bRequiredTagSpawned = false;
	for (const FOutpostProximityTriggerDef& Prox : ObjDef.ProximityTriggers)
	{
		int32 ProxTagSum = 0;
		for (const FOutpostQuestEffectDef& Eff : Prox.Effects)
		{
			if (Eff.Type == EOutpostEffectType::SpawnEnemies
				&& Eff.EnemyTag.Equals(ObjDef.RequiredClearEnemyTag, ESearchCase::IgnoreCase))
			{
				ProxTagSum += FMath::Max(1, Eff.IntValue);
			}
		}
		if (ProxTagSum > 0)
		{
			RequiredTagTotal += ProxTagSum;
			if (ObjProg && ObjProg->FiredProximityTriggers.Contains(Prox.Id))
			{
				bRequiredTagSpawned = true;
			}
		}
	}

	const int32 LivingRequired = CountLivingEnemiesWithTag(FName(*ObjDef.RequiredClearEnemyTag));
	if (LivingRequired > 0)
	{
		bRequiredTagSpawned = true;
	}

	const int32 TotalRequired = BaseRequired + RequiredTagTotal;
	const int32 MissingBase = FMath::Max(0, BaseRequired - BaseCount);
	const int32 Remaining = bRequiredTagSpawned
		? FMath::Max(MissingBase, LivingRequired)
		: (MissingBase + RequiredTagTotal);

	OutRequired = FMath::Max(TotalRequired, Remaining);
	OutCurrent = FMath::Clamp(OutRequired - Remaining, 0, OutRequired);
}

bool UOutpostQuestSubsystem::IsObjectiveStartDeferredByDialog(const FString& PlayerKey, const FOutpostQuestObjectiveDef& ObjDef) const
{
	if (ObjDef.DeferStartUntilDialogLineId.IsNone())
	{
		return false;
	}
	const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	if (!Dialog || Dialog->HasLineFinishedForPlayer(PlayerKey, ObjDef.DeferStartUntilDialogLineId))
	{
		return false;
	}
	FOutpostDialogActiveSubtitle ActiveSub;
	return Dialog->GetCurrentSubtitleForPlayer(PlayerKey, ActiveSub) && ActiveSub.IsActive();
}

void UOutpostQuestSubsystem::TickDeferredObjectiveStarts()
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Prog = Pair.Value;
		for (int32 qIdx = Prog.ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
		{
			FActiveQuestInstance& Inst = Prog.ActiveQuests[qIdx];
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			bool bProgressed = false;
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				if (ObjDef.DeferStartUntilDialogLineId.IsNone())
				{
					continue;
				}
				if (IsObjectiveStartDeferredByDialog(Prog.PlayerKey, ObjDef))
				{
					continue;
				}
				if (!ObjDef.OnStart.IsEmpty())
				{
					const FName WorldKey(*FString::Printf(TEXT("OStart:%s:%s"), *Def->Id.ToString(), *ObjDef.Id.ToString()));
					if (!ExecutedWorldEffectKeys.Contains(WorldKey))
					{
						ExecutedWorldEffectKeys.Add(WorldKey);
						ExecuteEffects(ObjDef.OnStart, Prog.PlayerKey, Def->Id, ObjDef.Id);
						// HW1 Nachtrag P11: If the player already ran far ahead during the deferred dialog (e.g. H1-09..14),
						// relocate the freshly spawned single-target enemy onto their path ahead so they never miss it.
						if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.RequiredCount == 1 && !ObjDef.EnemyTag.IsEmpty())
						{
							if (UWorld* World = GetWorld())
							{
								const AOutpostCharacter* TriggerChar = nullptr;
								for (TActorIterator<AOutpostCharacter> PIt(World); PIt; ++PIt)
								{
									if (*PIt && ResolvePlayerKeyForCharacter(*PIt).Equals(Prog.PlayerKey, ESearchCase::IgnoreCase))
									{
										TriggerChar = *PIt;
										break;
									}
								}
								if (TriggerChar)
								{
									const FName TargetTag(*ObjDef.EnemyTag);
									const FVector PlayerLoc = TriggerChar->GetActorLocation();
									for (TActorIterator<AOutpostEnemy> EIt(World); EIt; ++EIt)
									{
										AOutpostEnemy* Spawned = *EIt;
										if (!Spawned || !Spawned->IsAlive() || Spawned->GetQuestEnemyTag() != TargetTag)
										{
											continue;
										}
										if (FVector::Dist2D(PlayerLoc, Spawned->GetActorLocation()) > 2200.f)
										{
											FVector AheadDir = TriggerChar->GetActorForwardVector().GetSafeNormal2D();
											if (AheadDir.IsNearlyZero())
											{
												AheadDir = (FVector(-3800.f, -6480.f, 0.f) - PlayerLoc).GetSafeNormal2D();
											}
											const FVector PathSpot = FindFreeSpawnPoint(PlayerLoc + AheadDir * 900.f, 180.f, 0);
											Spawned->SetActorLocation(PathSpot, false, nullptr, ETeleportType::TeleportPhysics);
											Spawned->SetHomeLocation(PathSpot);
											bStateDirty = true;
										}
									}
								}
							}
						}
					}
				}
				// HW1 Nachtrag P4: Credit early kills recorded while this player's start was deferred
				// (e.g. coop teammate skipped H1-14 and killed the first monster already).
				if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.WaveId.IsNone()
					&& (!ObjDef.EnemyTag.IsEmpty() || !ObjDef.RequiredClearEnemyTag.IsEmpty()))
				{
					FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];
					auto ApplyDeferredEarlyTag = [&](const FString& TagStr)
					{
						if (TagStr.IsEmpty()) return;
						const FName TagKey(*TagStr);
						if (int32* Early = Prog.EarlyKillsByTag.Find(TagKey))
						{
							const int32 Apply = FMath::Min(*Early, FMath::Max(0, ObjDef.RequiredCount - ObjProg.Count));
							if (Apply > 0)
							{
								ObjProg.Count += Apply;
								*Early -= Apply;
								bStateDirty = true;
								bProgressed = true;
							}
							if (*Early <= 0)
							{
								Prog.EarlyKillsByTag.Remove(TagKey);
							}
						}
					};
					ApplyDeferredEarlyTag(ObjDef.EnemyTag);
					if (!ObjDef.RequiredClearEnemyTag.IsEmpty() && !ObjDef.RequiredClearEnemyTag.Equals(ObjDef.EnemyTag, ESearchCase::IgnoreCase))
					{
						ApplyDeferredEarlyTag(ObjDef.RequiredClearEnemyTag);
					}
					if (bProgressed && IsDefeatEnemiesObjectiveReadyToComplete(ObjDef, ObjProg))
					{
						CompleteObjective(Prog, Inst, *Def, ObjIdx, true);
					}
				}
			}
			if (bProgressed)
			{
				TryCompleteQuest(Prog, qIdx, true);
			}
		}
	}
}

void UOutpostQuestSubsystem::StartEligibleObjectives(FPlayerProgress& Progress, FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, bool bExecuteEffects)
{
	TArray<int32> Actionable;
	GetCurrentActionableObjectiveIndices(Instance, Def, Actionable);
	for (int32 ObjIdx : Actionable)
	{
		const FOutpostQuestObjectiveDef& ObjDef = Def.Objectives[ObjIdx];
		FObjectiveProgress& ObjProg = Instance.Objectives[ObjIdx];

		// Credit any early kills recorded for this specific quest enemy tag before the objective activated.
		if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.WaveId.IsNone()
			&& (!ObjDef.EnemyTag.IsEmpty() || !ObjDef.RequiredClearEnemyTag.IsEmpty()))
		{
			auto ApplyEarlyTag = [&](const FString& TagStr)
			{
				if (TagStr.IsEmpty()) return;
				const FName TagKey(*TagStr);
				if (int32* Early = Progress.EarlyKillsByTag.Find(TagKey))
				{
					const int32 Apply = FMath::Min(*Early, FMath::Max(0, ObjDef.RequiredCount - ObjProg.Count));
					if (Apply > 0)
					{
						ObjProg.Count += Apply;
						*Early -= Apply;
						if (*Early <= 0)
						{
							Progress.EarlyKillsByTag.Remove(TagKey);
						}
						bStateDirty = true;
					}
				}
			};
			ApplyEarlyTag(ObjDef.EnemyTag);
			ApplyEarlyTag(ObjDef.RequiredClearEnemyTag);
			if (IsDefeatEnemiesObjectiveReadyToComplete(ObjDef, ObjProg))
			{
				CompleteObjective(Progress, Instance, Def, ObjIdx, bExecuteEffects);
				continue;
			}
		}

		if (!bExecuteEffects || ObjDef.OnStart.IsEmpty())
		{
			continue;
		}
		if (IsObjectiveStartDeferredByDialog(Progress.PlayerKey, ObjDef))
		{
			continue;
		}
		const FName WorldKey(*FString::Printf(TEXT("OStart:%s:%s"), *Def.Id.ToString(), *ObjDef.Id.ToString()));
		if (!ExecutedWorldEffectKeys.Contains(WorldKey))
		{
			ExecutedWorldEffectKeys.Add(WorldKey);
			ExecuteEffects(ObjDef.OnStart, Progress.PlayerKey, Def.Id);
		}
		else
		{
			for (const FOutpostQuestEffectDef& E : ObjDef.OnStart)
			{
				if (E.Type == EOutpostEffectType::TriggerDialog || E.Type == EOutpostEffectType::AddPlayerTag || E.Type == EOutpostEffectType::GrantItem)
				{
					ExecuteSingleEffect(E, Progress.PlayerKey, Def.Id);
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::CompleteObjective(FPlayerProgress& Progress, FActiveQuestInstance& Instance, const FOutpostQuestDef& Def, int32 ObjIndex, bool bExecuteEffects)
{
	if (!Instance.Objectives.IsValidIndex(ObjIndex) || Instance.Objectives[ObjIndex].bCompleted)
	{
		return;
	}
	const FOutpostQuestObjectiveDef& ObjDef = Def.Objectives[ObjIndex];

	// Guarantee required quest weapons/items (e.g. H1 carbine, H7 Patience) are granted exactly once per player & objective
	// BEFORE the objective is marked complete or subsequent wave/event effects fire.
	// If character/inventory is not spawned yet, the grant is queued in PendingItemGrants (NOT marked granted) and delivered on Tick once available.
	if (bExecuteEffects)
	{
		for (const FOutpostQuestEffectDef& E : ObjDef.OnComplete)
		{
			if (E.Type == EOutpostEffectType::GrantItem && !E.Target.IsEmpty())
			{
				const FName GrantKey = MakeGrantItemKey(Def.Id, ObjDef.Id, E);
				bool bDeferredMissingInv = false;
				if (!GrantQuestItemEffectForPlayer(Progress.PlayerKey, E, GrantKey, &bDeferredMissingInv) && !bDeferredMissingInv)
				{
					UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] deferred completion of '%s.%s' because GrantItem '%s' failed"),
						*RedactPlayerKeyForLog(Progress.PlayerKey), *Def.Id.ToString(), *ObjDef.Id.ToString(), *E.Target);
					return;
				}
			}
		}
	}

	Instance.Objectives[ObjIndex].bCompleted = true;
	bStateDirty = true;

	UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] completed objective '%s.%s'"),
		*RedactPlayerKeyForLog(Progress.PlayerKey), *Def.Id.ToString(), *ObjDef.Id.ToString());

	if (bExecuteEffects)
	{
		if (ObjDef.Type == EOutpostObjectiveType::TalkTo && !ObjDef.DialogTrigger.IsEmpty())
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
			{
				Dialog->TriggerDialogForPlayer(Progress.PlayerKey, ObjDef.DialogTrigger);
			}
		}

		const FName WorldKey(*FString::Printf(TEXT("OComplete:%s:%s"), *Def.Id.ToString(), *ObjDef.Id.ToString()));
		if (!ExecutedWorldEffectKeys.Contains(WorldKey))
		{
			ExecutedWorldEffectKeys.Add(WorldKey);
			ExecuteEffects(ObjDef.OnComplete, Progress.PlayerKey, Def.Id, ObjDef.Id);
		}
		else
		{
			// Per-player rewards, personal dialog, ending and per-attempt resume_wave MUST run for later players too (Findings 3, 9, 10).
			for (const FOutpostQuestEffectDef& E : ObjDef.OnComplete)
			{
				if (E.Type == EOutpostEffectType::AddPlayerTag
					|| E.Type == EOutpostEffectType::GrantItem
					|| E.Type == EOutpostEffectType::ShowEnding
					|| E.Type == EOutpostEffectType::ResumeWave
					|| E.Type == EOutpostEffectType::TriggerDialog)
				{
					ExecuteSingleEffect(E, Progress.PlayerKey, Def.Id, ObjDef.Id);
				}
			}
		}
	}

	StartEligibleObjectives(Progress, Instance, Def, bExecuteEffects);
	NotifyQuestbookChangedForPlayer(Progress.PlayerKey);

	// Persist after each completed objective (if the quest itself is finishing now, TryCompleteQuest saves once with the new state).
	const bool bHasRemainingObjectives = Instance.Objectives.ContainsByPredicate(
		[](const FObjectiveProgress& O) { return !O.bCompleted; });
	if (bExecuteEffects && bHasRemainingObjectives && ShouldAutoPersistForPlayer(Progress.PlayerKey))
	{
		SavePlayerProgressToSaveSubsystem(Progress.PlayerKey);
	}
}

void UOutpostQuestSubsystem::TryCompleteQuest(FPlayerProgress& Progress, int32 ActiveQuestIndex, bool bExecuteEffects)
{
	if (!Progress.ActiveQuests.IsValidIndex(ActiveQuestIndex))
	{
		return;
	}
	const FActiveQuestInstance& Inst = Progress.ActiveQuests[ActiveQuestIndex];
	for (const FObjectiveProgress& Obj : Inst.Objectives)
	{
		if (!Obj.bCompleted)
		{
			return;
		}
	}

	const FName CompletedId = Inst.QuestId;
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = Data ? Data->FindQuest(CompletedId) : nullptr;

	Progress.ActiveQuests.RemoveAt(ActiveQuestIndex);
	Progress.CompletedQuests.Add(CompletedId);
	Progress.QuestCompletionCounts.FindOrAdd(CompletedId)++;
	if (Def && Def->bRepeatable)
	{
		Progress.RepeatLootSuppressedQuests.Add(CompletedId);
	}
	PruneAndAutoTrack(Progress, false);
	bStateDirty = true;
	NotifyQuestbookChangedForPlayer(Progress.PlayerKey);

	UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] completed quest '%s' (count=%d)"),
		*RedactPlayerKeyForLog(Progress.PlayerKey), *CompletedId.ToString(), Progress.QuestCompletionCounts.FindRef(CompletedId));

	if (Def && bExecuteEffects)
	{
		const FName WorldKey(*FString::Printf(TEXT("QComplete:%s"), *CompletedId.ToString()));
		if (!ExecutedWorldEffectKeys.Contains(WorldKey))
		{
			ExecutedWorldEffectKeys.Add(WorldKey);
			ExecuteEffects(Def->OnComplete, Progress.PlayerKey, CompletedId);
		}
		else
		{
			for (const FOutpostQuestEffectDef& E : Def->OnComplete)
			{
				if (E.Type == EOutpostEffectType::AddPlayerTag
					|| E.Type == EOutpostEffectType::GrantItem
					|| E.Type == EOutpostEffectType::GrantWeaponSoul
					|| E.Type == EOutpostEffectType::ShowEnding
					|| E.Type == EOutpostEffectType::ResumeWave
					|| E.Type == EOutpostEffectType::TriggerDialog)
				{
					ExecuteSingleEffect(E, Progress.PlayerKey, CompletedId);
				}
			}
		}
	}

	EvaluateAutoStartQuests(Progress, bExecuteEffects);

	if (bExecuteEffects && ShouldAutoPersistForPlayer(Progress.PlayerKey))
	{
		SavePlayerProgressToSaveSubsystem(Progress.PlayerKey);
	}
}

FName UOutpostQuestSubsystem::MakeGrantItemKey(FName QuestId, FName ObjectiveId, const FOutpostQuestEffectDef& Effect)
{
	return FName(*FString::Printf(TEXT("%s:%s:%s"),
		QuestId.IsNone() ? TEXT("global") : *QuestId.ToString(),
		ObjectiveId.IsNone() ? TEXT("quest") : *ObjectiveId.ToString(),
		!Effect.Target.IsEmpty() ? *Effect.Target : TEXT("soul")));
}

FName UOutpostQuestSubsystem::MakeBranchRecordKey(FName QuestId, FName ObjectiveId)
{
	return FName(*FString::Printf(TEXT("%s:%s"), *QuestId.ToString(), *ObjectiveId.ToString()));
}

FName UOutpostQuestSubsystem::MakeRangeBestKey(FName QuestId, int32 DifficultyIndex)
{
	return FName(*FString::Printf(TEXT("%s:%d"), *QuestId.ToString(), DifficultyIndex));
}

bool UOutpostQuestSubsystem::IsQuestMainCategory(const FOutpostQuestDef& Def) const
{
	return Def.Category.IsEmpty() || Def.Category.Equals(TEXT("main"), ESearchCase::IgnoreCase);
}

bool UOutpostQuestSubsystem::GrantWeaponSoulEffectForPlayer(const FString& PlayerKey, const FOutpostQuestEffectDef& Effect, FName GrantKey, bool* bOutDeferredMissingInventory)
{
	if (bOutDeferredMissingInventory)
	{
		*bOutDeferredMissingInventory = false;
	}
	const int32 DeltaSoul = FMath::Max(0, Effect.IntValue);
	if (DeltaSoul <= 0)
	{
		return true;
	}
	const FName EffectiveKey = GrantKey.IsNone() ? MakeGrantItemKey(NAME_None, NAME_None, Effect) : GrantKey;
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (Progress && Progress->GrantedItemKeys.Contains(EffectiveKey))
	{
		return true; // Strictly once per player & quest reward (no reload/repeat exploit).
	}

	auto QueuePending = [&]()
	{
		if (bOutDeferredMissingInventory)
		{
			*bOutDeferredMissingInventory = true;
		}
		if (Progress)
		{
			const bool bAlreadyQueued = Progress->PendingItemGrants.ContainsByPredicate(
				[EffectiveKey](const FPendingQuestItemGrant& P) { return P.GrantKey == EffectiveKey; });
			if (!bAlreadyQueued)
			{
				Progress->PendingItemGrants.Add({ EffectiveKey, Effect });
			}
		}
	};

	UWorld* World = GetWorld();
	AOutpostCharacter* Char = World ? FindCharacterForPlayerKey(World, PlayerKey) : nullptr;
	UOutpostInventoryComponent* Inv = Char ? AOutpostPlayerState::FindInventory(Char) : nullptr;
	if (!Inv)
	{
		QueuePending();
		return false;
	}

	const int32 ActiveSet = Inv->GetActiveWeaponSet();
	const FOutpostItemInstance* TargetWeapon = Inv->ResolveMainWeaponForSet(ActiveSet);
	if (!TargetWeapon)
	{
		TargetWeapon = Inv->ResolveSidearmForSet(ActiveSet);
	}
	if (!TargetWeapon)
	{
		QueuePending();
		return false;
	}

	const EOutpostInventoryOpResult Res = Inv->AddSoul(TargetWeapon->InstanceId, DeltaSoul);
	if (Res != EOutpostInventoryOpResult::Success)
	{
		return false;
	}
	if (Progress)
	{
		Progress->GrantedItemKeys.Add(EffectiveKey);
		Progress->PendingItemGrants.RemoveAll([EffectiveKey](const FPendingQuestItemGrant& P) { return P.GrantKey == EffectiveKey; });
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] granted +%d weapon soul to '%s' (key=%s)"),
		*RedactPlayerKeyForLog(PlayerKey), DeltaSoul, *TargetWeapon->DefId.ToString(), *EffectiveKey.ToString());
	return true;
}

bool UOutpostQuestSubsystem::GrantQuestItemEffectForPlayer(const FString& PlayerKey, const FOutpostQuestEffectDef& Effect, FName GrantKey, bool* bOutDeferredMissingInventory)
{
	if (bOutDeferredMissingInventory)
	{
		*bOutDeferredMissingInventory = false;
	}
	if (Effect.Target.IsEmpty())
	{
		return true;
	}
	const FName EffectiveKey = GrantKey.IsNone() ? MakeGrantItemKey(NAME_None, NAME_None, Effect) : GrantKey;
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (Progress && Progress->GrantedItemKeys.Contains(EffectiveKey))
	{
		// Already granted once for this player & objective — never duplicate.
		return true;
	}

	auto QueuePending = [&]()
	{
		if (bOutDeferredMissingInventory)
		{
			*bOutDeferredMissingInventory = true;
		}
		if (Progress)
		{
			const bool bAlreadyQueued = Progress->PendingItemGrants.ContainsByPredicate(
				[EffectiveKey](const FPendingQuestItemGrant& P) { return P.GrantKey == EffectiveKey; });
			if (!bAlreadyQueued)
			{
				Progress->PendingItemGrants.Add({ EffectiveKey, Effect });
			}
		}
	};

	UWorld* World = GetWorld();
	if (!World)
	{
		QueuePending();
		return false;
	}
	AOutpostCharacter* Char = FindCharacterForPlayerKey(World, PlayerKey);
	if (!Char)
	{
		QueuePending();
		return false;
	}
	UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char);
	if (!Inv)
	{
		QueuePending();
		return false;
	}
	const FName ItemDefId(*Effect.Target);
	const FName SightDefId = Effect.SightDefId.IsEmpty() ? NAME_None : FName(*Effect.SightDefId);
	// Review a736475 Finding 3: unlock Patience BEFORE ServerGrantQuestItem triggers InventoryChanged -> SyncAmmoWithInventory,
	// so WeaponForSlot(0) immediately resolves Patience (75/600) instead of falling back to the 30/240 carbine!
	const bool bIsPatience = (ItemDefId == FName(TEXT("patience")));
	const bool bWasPatienceUnlocked = bIsPatience ? Char->HasPatienceUnlocked() : false;
	if (bIsPatience && !bWasPatienceUnlocked)
	{
		Char->SetPatienceUnlocked(true);
	}
	const int64 GrantedId = Inv->ServerGrantQuestItem(ItemDefId, Effect.IntValue, -1, Effect.bAutoEquip, SightDefId);
	if (GrantedId <= 0)
	{
		if (bIsPatience && !bWasPatienceUnlocked)
		{
			Char->SetPatienceUnlocked(false);
		}
		return false;
	}
	if (Effect.bAutoEquip)
	{
		const FOutpostItemInstance* ActiveMain = Inv->ResolveMainWeaponForSet(Inv->GetActiveWeaponSet());
		const FOutpostItemInstance* ActiveSide = Inv->ResolveSidearmForSet(Inv->GetActiveWeaponSet());
		const bool bEquipped = (ActiveMain && ActiveMain->DefId == ItemDefId)
			|| (ActiveSide && ActiveSide->DefId == ItemDefId);
		if (!bEquipped)
		{
			if (bIsPatience && !bWasPatienceUnlocked)
			{
				Char->SetPatienceUnlocked(false);
			}
			return false;
		}
	}
	if (bIsPatience)
	{
		Char->SetPatienceUnlocked(true);
	}
	if (Progress)
	{
		Progress->GrantedItemKeys.Add(EffectiveKey);
		Progress->PendingItemGrants.RemoveAll([EffectiveKey](const FPendingQuestItemGrant& P) { return P.GrantKey == EffectiveKey; });
	}
	return true;
}

void UOutpostQuestSubsystem::ProcessPendingItemGrants()
{
	if (!IsServerWorld())
	{
		return;
	}
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Prog = Pair.Value;
		if (!Prog.bConnected || Prog.PendingItemGrants.IsEmpty())
		{
			continue;
		}
		TArray<FPendingQuestItemGrant> PendingCopy = Prog.PendingItemGrants;
		bool bAnyDelivered = false;
		for (const FPendingQuestItemGrant& Pending : PendingCopy)
		{
			const bool bOk = (Pending.Effect.Type == EOutpostEffectType::GrantWeaponSoul)
				? GrantWeaponSoulEffectForPlayer(Prog.PlayerKey, Pending.Effect, Pending.GrantKey)
				: GrantQuestItemEffectForPlayer(Prog.PlayerKey, Pending.Effect, Pending.GrantKey);
			if (bOk)
			{
				bAnyDelivered = true;
				UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] delivered deferred quest reward '%s'"),
					*RedactPlayerKeyForLog(Prog.PlayerKey), *Pending.GrantKey.ToString());
			}
		}
		if (bAnyDelivered)
		{
			bStateDirty = true;
			if (ShouldAutoPersistForPlayer(Prog.PlayerKey))
			{
				SavePlayerProgressToSaveSubsystem(Prog.PlayerKey);
			}
		}
	}
}

void UOutpostQuestSubsystem::ExecuteEffects(const TArray<FOutpostQuestEffectDef>& Effects, const FString& ContextPlayerKey, FName ContextQuestId, FName ContextObjectiveId)
{
	for (const FOutpostQuestEffectDef& Eff : Effects)
	{
		ExecuteSingleEffect(Eff, ContextPlayerKey, ContextQuestId, ContextObjectiveId);
	}
}

void UOutpostQuestSubsystem::ExecuteSingleEffect(const FOutpostQuestEffectDef& Effect, const FString& ContextPlayerKey, FName ContextQuestId, FName ContextObjectiveId)
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}

	switch (Effect.Type)
	{
	case EOutpostEffectType::SetGate:
	{
		if (Effect.Target.Equals(TEXT("openAfterH2"), ESearchCase::IgnoreCase))
		{
			AOutpostGate::ApplyQuestH2(World, Effect.bBoolValue);
		}
		else if (Effect.Target.Equals(TEXT("roofGate"), ESearchCase::IgnoreCase))
		{
			AOutpostGate::ApplyBossDead(World, Effect.bBoolValue);
		}
		else if (Effect.Target.Equals(TEXT("arrivalReset"), ESearchCase::IgnoreCase))
		{
			AOutpostGate::ResetGatesToArrival(World);
		}
		else if (Effect.Target.Equals(TEXT("nest_sperre"), ESearchCase::IgnoreCase)
			|| Effect.Target.Equals(TEXT("nest_einstieg"), ESearchCase::IgnoreCase)
			|| Effect.Target.Equals(TEXT("porter_sperre"), ESearchCase::IgnoreCase)
			|| Effect.Target.Equals(TEXT("nest_ausstieg"), ESearchCase::IgnoreCase))
		{
			// HW1 P2: The four elevator doors/barriers are controlled exclusively by AOutpostLift.
			UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: ignoring set_gate on lift-owned door '%s'"), *Effect.Target);
		}
		else
		{
			AOutpostGate::SetGateOpenByName(World, FName(*Effect.Target), Effect.bBoolValue);
		}
		break;
	}
	case EOutpostEffectType::SetCourtyardState:
	{
		EOutpostCourtyardState NewState = EOutpostCourtyardState::Ruine;
		if (OutpostSceneRules::ParseCourtyardState(Effect.Target, NewState))
		{
			// Courtyard state never regresses during live multiplayer play (e.g. when a late party starts H1 while another is in Fertig).
			const EOutpostCourtyardState Current = AOutpostScene::GetCourtyardState(World);
			if (static_cast<uint8>(NewState) > static_cast<uint8>(Current))
			{
				AOutpostScene::SetCourtyardStateOnServer(World, NewState);
			}
		}
		break;
	}
	case EOutpostEffectType::SetSceneSwitch:
	{
		if (!Effect.Target.IsEmpty())
		{
			const FName SwName(*Effect.Target);
			// KO1-N2-6: On multiplayer servers where other players are already further ahead, an H1 newcomer must never switch off bruch/luke/zeichen/bolzen.
			const bool bIsH1ResetSwitch = !Effect.bBoolValue && (
				SwName == FName(TEXT("bruch"))
				|| SwName == FName(TEXT("luke"))
				|| SwName == FName(TEXT("zeichen"))
				|| SwName == FName(TEXT("bolzen")));
			if (UsePerPlayerServerStorage() && bIsH1ResetSwitch && AOutpostScene::IsSceneSwitchActive(World, SwName))
			{
				break;
			}
			AOutpostScene::SetSceneSwitchOnServer(World, SwName, Effect.bBoolValue);
		}
		break;
	}
	case EOutpostEffectType::TriggerEvent:
	{
		OutpostQuestRules::DispatchNamedWorldEvent(World, FName(*Effect.Target), Effect.IntValue);
		break;
	}
	case EOutpostEffectType::CoreWorldEvent:
	{
		if (!Effect.Target.IsEmpty())
		{
			if (Effect.bPersist)
			{
				TriggerCoreWorldEvent(FName(*Effect.Target), false);
			}
			else
			{
				TriggerTransientCoreWorldEvent(FName(*Effect.Target));
			}
		}
		break;
	}
	case EOutpostEffectType::SpawnEnemies:
	{
		const int32 ScaledPlayers = FMath::Min(6, CountActivePlayers());
		const int32 Total = OutpostQuestRules::ComputeScaledWaveCount(
			FMath::Max(1, Effect.IntValue),
			Effect.PerExtraPlayer,
			ScaledPlayers);
		const FVector BaseLoc = UOutpostQuestData::ResolveLocation(this, Effect.MarkerName, Effect.Location);
		bool bSuppressLoot = Effect.bSuppressLootAndSoul;
		if (!bSuppressLoot && Effect.bSuppressLootAndSoulOnRepeat && !ContextQuestId.IsNone())
		{
			if (const FPlayerProgress* CtxProg = PlayersByKey.Find(ContextPlayerKey))
			{
				bSuppressLoot = CtxProg->RepeatLootSuppressedQuests.Contains(ContextQuestId)
					|| CtxProg->QuestCompletionCounts.FindRef(ContextQuestId) > 0;
			}
		}
		for (int32 i = 0; i < Total; ++i)
		{
			const FVector SpawnLoc = FindFreeSpawnPoint(BaseLoc, Effect.SpreadRadiusCm, i);
			if (AOutpostEnemy* Spawned = SpawnQuestEnemy(Effect, SpawnLoc); Spawned && bSuppressLoot)
			{
				Spawned->SetSuppressLootAndSoul(true);
			}
		}
		break;
	}
	case EOutpostEffectType::TriggerDialog:
	{
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
		{
			if (!ContextPlayerKey.IsEmpty())
			{
				Dialog->TriggerDialogForPlayer(ContextPlayerKey, Effect.Target, Effect.bRadioOverride);
			}
			else
			{
				Dialog->TriggerDialog(Effect.Target, Effect.bRadioOverride);
			}
		}
		break;
	}
	case EOutpostEffectType::TriggerLight:
	{
		// KO1-N2-4: While the Great Wave is active, keep night. Afterwards, only block light presets from an earlier quest stage
		// than the current light (so H8 breach and H9 outpost_finished advance normally after H7 night, while H1 day cannot regress).
		if (UsePerPlayerServerStorage())
		{
			auto LightRank = [](const FString& Preset) -> int32
			{
				if (Preset.IsEmpty() || Preset.Equals(TEXT("day"), ESearchCase::IgnoreCase)) return 0;
				if (Preset.Equals(TEXT("night"), ESearchCase::IgnoreCase)) return 1;
				if (Preset.Equals(TEXT("breach"), ESearchCase::IgnoreCase)) return 2;
				if (Preset.Equals(TEXT("outpost_finished"), ESearchCase::IgnoreCase)) return 3;
				return 4;
			};
			if (ActiveWave.bActive && !Effect.Target.Equals(TEXT("night"), ESearchCase::IgnoreCase))
			{
				break;
			}
			const bool bAllowWaveStartNight = Effect.Target.Equals(TEXT("night"), ESearchCase::IgnoreCase)
				&& ContextQuestId == FName(TEXT("h7_great_wave"));
			if (!bAllowWaveStartNight
				&& !ReplicatedLight.PresetName.IsNone()
				&& LightRank(Effect.Target) < LightRank(ReplicatedLight.PresetName.ToString()))
			{
				break;
			}
		}
		ReplicatedLight.PresetName = FName(*Effect.Target);
		ReplicatedLight.bHasLocation = Effect.bHasLocation;
		ReplicatedLight.Location = Effect.Location;
		ReplicatedLight.Color = Effect.bHasColor ? Effect.Color : FLinearColor::White;
		ReplicatedLight.Intensity = Effect.FloatValue > 0.f ? Effect.FloatValue : 7.f;
		ReplicatedLight.Revision++;
		bStateDirty = true;
		break;
	}
	case EOutpostEffectType::TriggerSound:
	{
		if (!Effect.Target.IsEmpty())
		{
			// Review a736475 Finding 9: resolve sound targets against the T1 sounds.json catalog first (PlayCue),
			// then direct Content/Sounds/<target>.wav files, with safe fallback aliases for legacy cue names.
			FString EffectiveCue = Effect.Target;
			if (EffectiveCue.Equals(TEXT("alarm_fail"), ESearchCase::IgnoreCase)) { EffectiveCue = TEXT("world_clock_bell"); }
			else if (EffectiveCue.Equals(TEXT("speakers_on"), ESearchCase::IgnoreCase)) { EffectiveCue = TEXT("world_speaker_hum"); }
			else if (EffectiveCue.Equals(TEXT("patience_music"), ESearchCase::IgnoreCase)) { EffectiveCue = TEXT("world_speaker_hum"); }
			else if (EffectiveCue.Equals(TEXT("ending_music"), ESearchCase::IgnoreCase)) { EffectiveCue = TEXT("ui_quest_update"); }

			const FVector* LocPtr = Effect.bHasLocation ? &Effect.Location : nullptr;
			const float Vol = Effect.FloatValue > 0.f ? Effect.FloatValue : 0.85f;
			bool bPlayedFromCatalog = false;
			if (const UOutpostAudio* Audio = UOutpostAudio::Get(this))
			{
				for (const FOutpostSoundCueConfig& Cue : Audio->GetConfig().Cues)
				{
					if (Cue.Id.Equals(EffectiveCue, ESearchCase::IgnoreCase))
					{
						UOutpostAudio::PlayCue(this, FName(*Cue.Id), LocPtr, Vol, false);
						bPlayedFromCatalog = true;
						break;
					}
				}
			}
			if (!bPlayedFromCatalog)
			{
				const FString WavPath = FPaths::ProjectContentDir() / TEXT("Sounds") / (EffectiveCue + TEXT(".wav"));
				if (IFileManager::Get().FileExists(*WavPath))
				{
					UOutpostAudio::Play(this, EffectiveCue, LocPtr, Vol, 0.02f);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: sound cue '%s' (resolved '%s') not found in sounds.json or Content/Sounds/"),
						*Effect.Target, *EffectiveCue);
				}
			}
		}
		break;
	}
	case EOutpostEffectType::StartWave:
	{
		StartWave(FName(*Effect.Target), Effect.IntValue);
		break;
	}
	case EOutpostEffectType::ResumeWave:
	{
		ResumeWave(FName(*Effect.Target), Effect.IntValue);
		break;
	}
	case EOutpostEffectType::AddWorldTag:
	{
		if (!Effect.Target.IsEmpty())
		{
			const FGameplayTag Tag = ResolveRegisteredGameplayTag(Effect.Target);
			if (Tag.IsValid())
			{
				WorldTags.AddTag(Tag);
				SyncCharacterQuestBuffs();
				bStateDirty = true;
			}
		}
		break;
	}
	case EOutpostEffectType::AddPlayerTag:
	{
		if (!Effect.Target.IsEmpty())
		{
			const FGameplayTag Tag = ResolveRegisteredGameplayTag(Effect.Target);
			if (Tag.IsValid())
			{
				// Finding 9 & b69f198 Finding 8: grant player tags (e.g. Player.Weapon.Patience) ONLY to party members who have reached this objective.
				TArray<FPlayerProgress*> Eligible;
				CollectEligiblePartyMembers(ContextPlayerKey, ContextQuestId, true, Eligible, ContextObjectiveId);
				for (FPlayerProgress* Member : Eligible)
				{
					Member->PlayerTags.AddTag(Tag);
				}
				SyncCharacterQuestBuffs();
				bStateDirty = true;
			}
		}
		break;
	}
	case EOutpostEffectType::GrantItem:
	{
		if (!Effect.Target.IsEmpty())
		{
			const FName GrantKey = MakeGrantItemKey(ContextQuestId, ContextObjectiveId, Effect);
			TArray<FPlayerProgress*> Eligible;
			CollectEligiblePartyMembers(ContextPlayerKey, ContextQuestId, true, Eligible, ContextObjectiveId);
			for (FPlayerProgress* Member : Eligible)
			{
				GrantQuestItemEffectForPlayer(Member->PlayerKey, Effect, GrantKey);
			}
		}
		break;
	}
	case EOutpostEffectType::GrantWeaponSoul:
	{
		if (Effect.IntValue > 0)
		{
			const FName GrantKey = MakeGrantItemKey(ContextQuestId, ContextObjectiveId, Effect);
			TArray<FPlayerProgress*> Eligible;
			CollectEligiblePartyMembers(ContextPlayerKey, ContextQuestId, true, Eligible, ContextObjectiveId);
			for (FPlayerProgress* Member : Eligible)
			{
				GrantWeaponSoulEffectForPlayer(Member->PlayerKey, Effect, GrantKey);
			}
		}
		break;
	}
	case EOutpostEffectType::StartQuest:
	{
		if (const UOutpostQuestData* Data = UOutpostQuestData::Find(this))
		{
			if (const FOutpostQuestDef* Def = Data->FindQuest(FName(*Effect.Target)))
			{
				TArray<FPlayerProgress*> Eligible;
				CollectEligiblePartyMembers(ContextPlayerKey, ContextQuestId, true, Eligible);
				for (FPlayerProgress* Member : Eligible)
				{
					StartQuestForPlayer(*Member, *Def, true);
				}
			}
		}
		break;
	}
	case EOutpostEffectType::ShowEnding:
	{
		const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
		// Finding 9: ending applies ONLY to players who actually completed this quest (never bystanders in party).
		TArray<FPlayerProgress*> Eligible;
		CollectEligiblePartyMembers(ContextPlayerKey, ContextQuestId, true, Eligible);
		for (FPlayerProgress* Member : Eligible)
		{
			if (!ContextQuestId.IsNone() && !Member->CompletedQuests.Contains(ContextQuestId)
				&& !Member->PlayerKey.Equals(ContextPlayerKey, ESearchCase::IgnoreCase))
			{
				continue;
			}
			if (Member->bCampaignEnded)
			{
				continue;
			}
			const bool bWaitForLine = !Effect.WaitForDialogLineId.IsNone()
				&& (!Dialog || !Dialog->HasLineFinishedForPlayer(Member->PlayerKey, Effect.WaitForDialogLineId));
			if (bWaitForLine)
			{
				Member->bPendingEnding = true;
				Member->PendingEndingElapsedSeconds = 0.f;
				Member->PendingEndingLastActiveLineId = NAME_None;
				Member->PendingEndingLastFinishedLineId = NAME_None;
				Member->PendingEndingRecoveryAttempts = 0;
				Member->PendingEndingId = FName(*Effect.Target);
				Member->PendingEndingWaitLineId = Effect.WaitForDialogLineId;
				Member->EndingTitleEn = Effect.LabelEn;
				Member->EndingTitleDe = Effect.LabelDe;
			}
			else
			{
				ActivateEndingForPlayer(*Member, FName(*Effect.Target), Effect.LabelEn, Effect.LabelDe);
			}
		}
		bStateDirty = true;
		break;
	}
	}
}

int32 UOutpostQuestSubsystem::ResolveEnemyDefIndex(const FString& EnemyId) const
{
	const UOutpostData* Data = UOutpostData::Find(this);
	if (!Data || Data->Enemies().IsEmpty())
	{
		return 0;
	}
	const TArray<FOutpostEnemyDef>& Defs = Data->Enemies();
	for (int32 i = 0; i < Defs.Num(); ++i)
	{
		if (Defs[i].Id.Equals(EnemyId, ESearchCase::IgnoreCase))
		{
			return i;
		}
	}
	return Defs.Num() > 1 && !EnemyId.Equals(TEXT("runner"), ESearchCase::IgnoreCase) ? 1 : 0;
}

FVector UOutpostQuestSubsystem::FindFreeSpawnPoint(const FVector& BaseLoc, float SpreadRadiusCm, int32 SpawnIndex) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return BaseLoc;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	TArray<FVector> LivingPlayerEyes;
	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		if (It->IsAlive())
		{
			LivingPlayerEyes.Add(It->GetActorLocation() + FVector(0.f, 0.f, 60.f));
		}
	}

	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(50.f, 62.f);
	FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(OutpostQuestSpawnCheck), false);
	const bool bHasWorldFloor = World->LineTraceTestByChannel(
		BaseLoc + FVector(0.f, 0.f, 120.f),
		BaseLoc - FVector(0.f, 0.f, 220.f),
		ECC_WorldStatic,
		OverlapParams);

	FVector BestOpenSpot = BaseLoc;
	bool bFoundAnyFree = false;
	// HW1 Nachtrag P2: honor small spreadRadiusCm (e.g. 110 cm on gallery ring) so enemies never spill off ledges.
	const float MaxSpread = SpreadRadiusCm > 0.f ? SpreadRadiusCm : 160.f;

	for (int32 Try = 0; Try < 12; ++Try)
	{
		const float Angle = (static_cast<float>(SpawnIndex + Try) * 2.39996f); // golden-angle spread
		const float Radius = (Try == 0 && SpawnIndex == 0)
			? 0.f
			: FMath::Min(MaxSpread, FMath::Min(MaxSpread * 0.45f, 140.f) + static_cast<float>(SpawnIndex + Try) * FMath::Min(45.f, MaxSpread * 0.2f));
		FVector Candidate = BaseLoc + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);

		if (NavSys)
		{
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(Candidate, Projected, FVector(FMath::Min(MaxSpread, 220.f), FMath::Min(MaxSpread, 220.f), 260.f)))
			{
				Candidate = Projected.Location;
			}
		}
		const FVector CheckCenter = Candidate + FVector(0.f, 0.f, 70.f);
		if (World->OverlapBlockingTestByChannel(CheckCenter, FQuat::Identity, ECC_WorldStatic, Capsule, OverlapParams))
		{
			continue; // Inside cover or wall; skip.
		}
		if (bHasWorldFloor
			&& !World->LineTraceTestByChannel(CheckCenter, Candidate - FVector(0.f, 0.f, 180.f), ECC_WorldStatic, OverlapParams))
		{
			continue; // Open air / off ledge (e.g. courtyard gallery inner well); skip.
		}

		// Prefer a free spot without direct line of sight to any living player (Finding 8).
		bool bSeenByPlayer = false;
		for (const FVector& Eye : LivingPlayerEyes)
		{
			if (!World->LineTraceTestByChannel(Eye, CheckCenter, ECC_WorldStatic, OverlapParams))
			{
				bSeenByPlayer = true;
				break;
			}
		}
		if (!bSeenByPlayer)
		{
			return Candidate;
		}
		if (!bFoundAnyFree)
		{
			BestOpenSpot = Candidate;
			bFoundAnyFree = true;
		}
	}
	return BestOpenSpot;
}

AOutpostEnemy* UOutpostQuestSubsystem::SpawnQuestEnemy(const FOutpostQuestEffectDef& Effect, const FVector& SpawnLoc)
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* Enemy = World->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params);
	if (!Enemy)
	{
		return nullptr;
	}
	const int32 DefIdx = ResolveEnemyDefIndex(Effect.EnemyId);
	Enemy->Activate(DefIdx, SpawnLoc);

	if (Effect.OverrideHealth > 0.f || Effect.OverrideScale > 0.f || Effect.OverrideSpeed > 0.f
		|| Effect.OverrideAttackDamage > 0.f || Effect.OverrideAttackRange > 0.f)
	{
		Enemy->ApplyStatOverrides(
			Effect.OverrideHealth,
			Effect.OverrideScale,
			Effect.OverrideSpeed,
			Effect.OverrideAttackDamage,
			Effect.OverrideAttackRange);
	}
	if (!Effect.EnemyTag.IsEmpty())
	{
		Enemy->SetQuestEnemyTag(FName(*Effect.EnemyTag));
	}
	else if (!Effect.EnemyId.IsEmpty())
	{
		Enemy->SetQuestEnemyTag(FName(*Effect.EnemyId));
	}
	if (Effect.SoulValue > 0)
	{
		Enemy->SetSoulValue(Effect.SoulValue);
	}
	if (Effect.bEliteBackShield || Effect.bEliteHighPitchTelegraph
		|| Effect.EliteReviveSeconds > 0.f || Effect.EliteReviveCooldown > 0.f
		|| Effect.EliteMaxFleeCount > 0)
	{
		FOutpostEnemyEliteTraits Traits;
		Traits.bHasBackShield = Effect.bEliteBackShield;
		Traits.bHighPitchAttackTelegraph = Effect.bEliteHighPitchTelegraph;
		Traits.OverrideReviveSeconds = Effect.EliteReviveSeconds;
		Traits.OverrideReviveCooldown = Effect.EliteReviveCooldown;
		Traits.MaxFleeCount = Effect.EliteMaxFleeCount;
		Enemy->ApplyEliteTraits(Traits);
	}
	if (Effect.bHasGoalLocation)
	{
		Enemy->SetWaveGoal(Effect.GoalLocation);
	}

	FVector SafeLoc = Enemy->GetActorLocation();
	if (World->FindTeleportSpot(Enemy, SafeLoc, Enemy->GetActorRotation()))
	{
		Enemy->SetActorLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
	}
	Enemy->SetHomeLocation(Enemy->GetActorLocation());
	ManagedQuestEnemies.Add(Enemy);
	return Enemy;
}

int32 UOutpostQuestSubsystem::CountActivePlayers() const
{
	int32 Count = 0;
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		if (Pair.Value.bConnected)
		{
			Count++;
		}
	}
	return FMath::Max(1, Count);
}

void UOutpostQuestSubsystem::NotifyEnemyKilled(AOutpostEnemy* Enemy, const TArray<TWeakObjectPtr<AOutpostCharacter>>& Contributors)
{
	if (!IsServerWorld() || !Enemy)
	{
		return;
	}
	// Patrol NPC kills without player participation never steal quest progress or weapon soul.
	if (Contributors.IsEmpty() && Enemy->WasKilledByNpcOnly())
	{
		return;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	const FName KilledTag = Enemy->GetQuestEnemyTag();
	const FString KilledDefId = Enemy->Def().Id;
	const FVector EnemyLoc = Enemy->GetActorLocation();

	// Shooting-range target hits (e.g. N17 Top of the Board): credit strictly to the owning range session.
	if (Enemy->IsRangeTarget())
	{
		for (TPair<FString, FShootingRangeRuntime>& Pair : ActiveShootingRanges)
		{
			FShootingRangeRuntime& Range = Pair.Value;
			if (!Range.bActive) continue;
			if (KilledTag == MakeShootingRangeTargetTag(Range.PlayerKey, Range.QuestId))
			{
				Range.TargetsHit++;
				Range.ActiveTargets.RemoveAll([Enemy](const TWeakObjectPtr<AOutpostEnemy>& Ptr) { return !Ptr.IsValid() || Ptr.Get() == Enemy; });
				if (FPlayerProgress* Prog = PlayersByKey.Find(Range.PlayerKey))
				{
					const FName BestKey = MakeRangeBestKey(Range.QuestId, Range.DifficultyIndex);
					if (Range.TargetsHit > Prog->ShootingRangeBestScores.FindRef(BestKey))
					{
						Prog->ShootingRangeBestScores.Add(BestKey, Range.TargetsHit);
					}
					for (FActiveQuestInstance& Inst : Prog->ActiveQuests)
					{
						if (Inst.QuestId == Range.QuestId)
						{
							for (FObjectiveProgress& ObjP : Inst.Objectives)
							{
								if (ObjP.ObjectiveId == Range.ObjectiveId)
								{
									ObjP.Count = Range.TargetsHit;
									break;
								}
							}
							break;
						}
					}
				}
				if (Range.TargetsHit >= Range.TotalTargets)
				{
					CompleteShootingRangeRun(Range, Range.TargetsHit >= Range.ScoreToBeat);
				}
				else if (const FOutpostQuestDef* QDef = Data->FindQuest(Range.QuestId))
				{
					for (const FOutpostQuestObjectiveDef& ObjDef : QDef->Objectives)
					{
						if (ObjDef.Id == Range.ObjectiveId)
						{
							SpawnShootingRangeTargetsIfNeeded(Range, ObjDef);
							break;
						}
					}
				}
				bStateDirty = true;
				return;
			}
		}
		return;
	}
	const bool bHasSpecificQuestTag = !KilledTag.IsNone()
		&& !KilledTag.ToString().Equals(KilledDefId, ESearchCase::IgnoreCase)
		&& KilledTag.ToString().Contains(TEXT("."));
	QuietMomentSeconds = 0.f;

	// Note: Kill weapon soul is granted strictly once through AOutpostEnemy::ApplyHit -> AOutpostPlayerState::NotifyEnemyKilled
	// -> UOutpostInventoryComponent::AddSoul (using Enemy->GetSoulValue() from quests.json for The Porter / Brood Mother).
	// Do NOT call UOutpostSaveSubsystem::AddWeaponSoul here to avoid double-counting.

	// Collect unique recipient players:
	// 1. Every direct contributor + connected members of their party (PartyId > 0).
	// 2. Nearby bystanders (only for shared single-target boss/miniboss encounters — Finding 9 prevents kill-sharing for solo PartyId 0).
	TSet<FPlayerProgress*> DirectRecipients;
	for (const TWeakObjectPtr<AOutpostCharacter>& WeakChar : Contributors)
	{
		if (const AOutpostCharacter* Char = WeakChar.Get())
		{
			const FString Key = ResolvePlayerKeyForCharacter(Char);
			TArray<FPlayerProgress*> Party;
			CollectPartyMembers(Key, Party, &EnemyLoc, OutpostQuestRules::PartyShareProximityRadiusCm);
			for (FPlayerProgress* M : Party)
			{
				DirectRecipients.Add(M);
			}
		}
	}
	TSet<FPlayerProgress*> Recipients = DirectRecipients;
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		const AOutpostCharacter* Char = *It;
		if (!Char || !Char->IsAlive())
		{
			continue;
		}
		const FString Key = ResolvePlayerKeyForCharacter(Char);
		if (FPlayerProgress* Nearby = PlayersByKey.Find(Key); Nearby && Nearby->bConnected)
		{
			if (FVector::DistSquared(Char->GetActorLocation(), EnemyLoc) <= FMath::Square(2800.f))
			{
				Recipients.Add(Nearby);
			}
		}
	}
	if (Recipients.IsEmpty() && Contributors.IsEmpty())
	{
		for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (Pair.Value.bConnected)
			{
				Recipients.Add(&Pair.Value);
			}
		}
	}

	const bool bIsActiveWaveEnemy = ActiveWave.bActive && ActiveWave.SpawnedEnemies.ContainsByPredicate(
		[Enemy](const FWaveEnemyEntry& E) { return E.Enemy.Get() == Enemy; });
	const FName KillingWeaponId = Enemy->GetLastKillingWeaponDefId();

	for (FPlayerProgress* Progress : Recipients)
	{
		const bool bIsDirectContributor = DirectRecipients.Contains(Progress) || Contributors.IsEmpty();

		// Auto-reveal sighting-based side quests (e.g. N39 Known Offenders) if a player snipes a target from beyond sighting range
		// BEFORE the first completion. After completing once, repeatable hunts only restart explicitly at the notice board (Stand8 P4).
		if (bIsDirectContributor && bHasSpecificQuestTag && !IsSideQuestContextSuppressedForPlayer(Progress->PlayerKey))
		{
			for (const FOutpostQuestDef& CandDef : Data->Quests())
			{
				if (!CandDef.bAutoOfferOnSighting
					|| Progress->QuestCompletionCounts.FindRef(CandDef.Id) > 0
					|| Progress->CompletedQuests.Contains(CandDef.Id)
					|| !IsQuestAvailableToAcceptForPlayer(Progress->PlayerKey, CandDef.Id))
				{
					continue;
				}
				const bool bTargetMatches = CandDef.Objectives.ContainsByPredicate([&KilledTag](const FOutpostQuestObjectiveDef& O)
				{
					return !O.EnemyTag.IsEmpty() && FName(*O.EnemyTag) == KilledTag;
				});
				if (bTargetMatches)
				{
					AcceptSideQuestForPlayer(Progress->PlayerKey, CandDef.Id, true);
					Progress = PlayersByKey.Find(Progress->PlayerKey);
					if (!Progress) { break; }
				}
			}
			if (!Progress) { continue; }
		}

		bool bMatchedActiveObjectiveForTag = false;
		bool bDeferredMatchingObjective = false;
		for (int32 qIdx = Progress->ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
		{
			FActiveQuestInstance& Inst = Progress->ActiveQuests[qIdx];
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def)
			{
				continue;
			}
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			bool bProgressed = false;
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				if (IsObjectiveStartDeferredByDialog(Progress->PlayerKey, ObjDef))
				{
					if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies
						&& ((!ObjDef.EnemyTag.IsEmpty() && KilledTag == FName(*ObjDef.EnemyTag))
							|| (!ObjDef.RequiredClearEnemyTag.IsEmpty() && KilledTag == FName(*ObjDef.RequiredClearEnemyTag))))
					{
						bDeferredMatchingObjective = true;
					}
					continue;
				}
				if (ObjDef.Type != EOutpostObjectiveType::DefeatEnemies)
				{
					continue;
				}
				FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];
				if (!ObjDef.WaveId.IsNone())
				{
					// Wave-coupled objectives complete when their wave stage finishes;
					// HW1 Nachtrag P5: if a Patience kill arrives before TickWave observed the salvo, trigger for ALL participants.
					const bool bWeaponMatches = ObjDef.FirstKillRequiredWeaponId.IsEmpty()
						|| KillingWeaponId.ToString().Equals(ObjDef.FirstKillRequiredWeaponId, ESearchCase::IgnoreCase);
					if (bIsDirectContributor
						&& bIsActiveWaveEnemy
						&& ActiveWave.WaveId == ObjDef.WaveId
						&& ActiveWave.StageIndex == ObjDef.WaveStageIndex
						&& !ObjDef.FirstKillDialogTrigger.IsEmpty()
						&& !ActiveWave.bStageFirstSalvoDialogFired
						&& !ObjProg.bFirstKillDialogFired
						&& bWeaponMatches)
					{
						FireWaveStageFirstSalvoDialogs(ActiveWave.WaveId, ActiveWave.StageIndex, /*bIncludeFirstSalvoLine=*/true);
					}
					continue;
				}
				// Finding 9: Solo (PartyId 0) bystanders never steal regular kills; only shared 1-target boss/miniboss encounters count for nearby non-contributors.
				const bool bIsSharedBossEncounter = (ObjDef.RequiredCount == 1 && !ObjDef.EncounterSpawns.IsEmpty());
				if (!bIsDirectContributor && !bIsSharedBossEncounter)
				{
					continue;
				}
				const bool bMatchesTag = (!ObjDef.EnemyTag.IsEmpty()
					&& (KilledTag == FName(*ObjDef.EnemyTag)
						|| (!bHasSpecificQuestTag && !ObjDef.EnemyTag.Contains(TEXT(".")) && KilledDefId.Equals(ObjDef.EnemyTag, ESearchCase::IgnoreCase))))
					|| (!ObjDef.RequiredClearEnemyTag.IsEmpty() && KilledTag == FName(*ObjDef.RequiredClearEnemyTag));
				const bool bMatchesId = ObjDef.EnemyTag.IsEmpty()
					&& ObjDef.RequiredClearEnemyTag.IsEmpty()
					&& (ObjDef.EnemyId.IsEmpty() || KilledDefId.Equals(ObjDef.EnemyId, ESearchCase::IgnoreCase));
				if (!bMatchesTag && !bMatchesId)
				{
					continue;
				}
				if (ObjDef.bRequireKillInViewCone)
				{
					if (!OutpostQuestRules::IsPointInsideViewCone(
						EnemyLoc,
						ObjDef.ViewOriginLocation,
						ObjDef.ViewDirectionYaw,
						ObjDef.ViewHalfAngleDegrees,
						ObjDef.ViewRangeCm))
					{
						continue;
					}
				}
				if (!bHasSpecificQuestTag && ObjDef.RadiusCm > 0.f)
				{
					const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
					if (FVector::DistSquared(EnemyLoc, TargetLoc) > FMath::Square(ObjDef.RadiusCm))
					{
						continue;
					}
				}
				bMatchedActiveObjectiveForTag = true;
				const bool bWeaponMatches = ObjDef.FirstKillRequiredWeaponId.IsEmpty()
					|| KillingWeaponId.ToString().Equals(ObjDef.FirstKillRequiredWeaponId, ESearchCase::IgnoreCase);
				if (!ObjDef.FirstKillDialogTrigger.IsEmpty() && !ObjProg.bFirstKillDialogFired && bWeaponMatches)
				{
					ObjProg.bFirstKillDialogFired = true;
					if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
					{
						Dialog->TriggerDialogForPlayer(Progress->PlayerKey, ObjDef.FirstKillDialogTrigger);
						if (!ObjDef.FirstKillFollowUpDialogTrigger.IsEmpty())
						{
							Dialog->TriggerDialogForPlayer(Progress->PlayerKey, ObjDef.FirstKillFollowUpDialogTrigger);
						}
					}
				}
				ObjProg.Count++;
				bStateDirty = true;
				bProgressed = true;
				if (IsDefeatEnemiesObjectiveReadyToComplete(ObjDef, ObjProg))
				{
					CompleteObjective(*Progress, Inst, *Def, ObjIdx, true);
				}
			}
			if (bProgressed)
			{
				TryCompleteQuest(*Progress, qIdx, true);
			}
		}

		// Record early kills of specific quest-tagged enemies if a later (or dialog-deferred coop) objective expects them.
		if ((bIsDirectContributor || bDeferredMatchingObjective) && bHasSpecificQuestTag && !bMatchedActiveObjectiveForTag)
		{
			bool bNeededLater = false;
			for (const FActiveQuestInstance& Inst : Progress->ActiveQuests)
			{
				const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
				if (!Def) continue;
				for (int32 i = 0; i < Def->Objectives.Num() && i < Inst.Objectives.Num(); ++i)
				{
					if (!Inst.Objectives[i].bCompleted
						&& Def->Objectives[i].Type == EOutpostObjectiveType::DefeatEnemies
						&& (Def->Objectives[i].EnemyTag.Equals(KilledTag.ToString(), ESearchCase::IgnoreCase)
							|| Def->Objectives[i].RequiredClearEnemyTag.Equals(KilledTag.ToString(), ESearchCase::IgnoreCase)))
					{
						bNeededLater = true;
						break;
					}
				}
				if (bNeededLater) break;
			}
			if (bNeededLater)
			{
				Progress->EarlyKillsByTag.FindOrAdd(KilledTag)++;
			}
		}
	}
}

bool UOutpostQuestSubsystem::TriggerCoreWorldEvent(FName EventName, bool bInstant)
{
	if (!IsServerWorld() || EventName.IsNone())
	{
		return false;
	}
	EnsureQuestStateActor();
	const bool bAdded = !AppliedCoreWorldEvents.Contains(EventName);
	if (bAdded)
	{
		AppliedCoreWorldEvents.Add(EventName);
	}
	RecordWorldEvent(EventName, bInstant ? 0 : 1);

	const bool bHasAnyListener = CoreWorldEventDelegate.IsBound()
		|| (QuestStateActor.IsValid() && QuestStateActor->OnCoreWorldEvent().IsBound());
	if (!bHasAnyListener)
	{
		// K1 rule: missing scene model or listener logs a warning and NEVER blocks quest progression.
		UE_LOG(LogTemp, Warning, TEXT("OUTPOST_CORE_EVENT name=%s instant=%d (no OutpostScene listener bound yet; state stored & replicated)"),
			*EventName.ToString(), bInstant ? 1 : 0);
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("OUTPOST_CORE_EVENT name=%s instant=%d"), *EventName.ToString(), bInstant ? 1 : 0);
	}

	if (bAdded || bInstant)
	{
		CoreWorldEventDelegate.Broadcast(EventName, bInstant);
	}
	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		State->SetAppliedCoreEvents(AppliedCoreWorldEvents, bInstant);
	}
	bStateDirty = true;
	return true;
}

bool UOutpostQuestSubsystem::ResetCoreWorldEvent(FName EventName)
{
	if (!IsServerWorld() || EventName.IsNone())
	{
		return false;
	}
	const bool bWasApplied = AppliedCoreWorldEvents.Remove(EventName) > 0;
	EnsureQuestStateActor();
	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		State->SetAppliedCoreEvents(AppliedCoreWorldEvents, true);
	}
	if (bWasApplied)
	{
		UE_LOG(LogTemp, Display, TEXT("OUTPOST_CORE_EVENT_RESET name=%s"), *EventName.ToString());
		CoreWorldEventResetDelegate.Broadcast(EventName);
		bStateDirty = true;
	}
	return bWasApplied;
}

bool UOutpostQuestSubsystem::TriggerTransientCoreWorldEvent(FName EventName)
{
	if (!IsServerWorld() || EventName.IsNone())
	{
		return false;
	}
	EnsureQuestStateActor();
	const bool bHasAnyListener = CoreWorldEventDelegate.IsBound()
		|| (QuestStateActor.IsValid() && QuestStateActor->OnCoreWorldEvent().IsBound());
	if (!bHasAnyListener)
	{
		UE_LOG(LogTemp, Warning, TEXT("OUTPOST_CORE_EVENT_TRANSIENT name=%s (no OutpostScene listener bound yet; non-blocking)"),
			*EventName.ToString());
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("OUTPOST_CORE_EVENT_TRANSIENT name=%s"), *EventName.ToString());
	}
	CoreWorldEventDelegate.Broadcast(EventName, false);
	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		State->MulticastTransientCoreWorldEvent(EventName);
	}
	return true;
}

bool UOutpostQuestSubsystem::HasCoreWorldEvent(FName EventName) const
{
	if (EventName.IsNone())
	{
		return false;
	}
	if (AppliedCoreWorldEvents.Contains(EventName))
	{
		return true;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		return State->HasCoreWorldEvent(EventName);
	}
	return false;
}

bool UOutpostQuestSubsystem::IsSupplyCrateOpen(FName CrateId) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostSupplyCrateDef* Crate = (Data && Data->IsLoaded()) ? Data->FindSupplyCrate(CrateId) : nullptr;
	const FName OpenEv = Crate ? Crate->OpenEvent : CrateId;
	return HasCoreWorldEvent(OpenEv);
}

bool UOutpostQuestSubsystem::HasPlayerClaimedSupplyCrate(const FString& PlayerKey, FName CrateId) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found && Found->ClaimedSupplyCrates.Contains(CrateId);
}

bool UOutpostQuestSubsystem::TryInteractSupplyCrateForPlayer(const FString& PlayerKey, const FVector& Location, FName OptionalCrateId)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Data || !Data->IsLoaded() || !Progress)
	{
		return false;
	}

	const FOutpostSupplyCrateDef* MatchedCrate = nullptr;
	if (!OptionalCrateId.IsNone())
	{
		MatchedCrate = Data->FindSupplyCrate(OptionalCrateId);
	}
	else
	{
		float BestDistSq = TNumericLimits<float>::Max();
		for (const FOutpostSupplyCrateDef& Crate : Data->SupplyCrates())
		{
			const float DistSq = FVector::DistSquared(Location, Crate.Location);
			if (DistSq <= FMath::Square(Crate.RadiusCm) && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				MatchedCrate = &Crate;
			}
		}
	}
	if (!MatchedCrate)
	{
		return false;
	}

	// K1 rule 1: Supply crates give nothing until the lid has been opened (first interact opens lid only).
	if (!HasCoreWorldEvent(MatchedCrate->OpenEvent))
	{
		TriggerCoreWorldEvent(MatchedCrate->OpenEvent, false);
		if (ShouldAutoPersistForPlayer(PlayerKey))
		{
			SavePlayerProgressToSaveSubsystem(PlayerKey);
		}
		return true;
	}

	// K1 rule 2: Contents count once per player (co-op players each get their own claim from an open crate).
	if (Progress->ClaimedSupplyCrates.Contains(MatchedCrate->Id))
	{
		return false;
	}

	Progress->ClaimedSupplyCrates.Add(MatchedCrate->Id);
	for (const FOutpostSupplyCrateContentDef& Content : MatchedCrate->Contents)
	{
		if (!Content.ItemId.IsNone())
		{
			FOutpostQuestEffectDef GrantEff;
			GrantEff.Type = EOutpostEffectType::GrantItem;
			GrantEff.Target = Content.ItemId.ToString();
			GrantEff.IntValue = 0;
			GrantEff.bAutoEquip = false;
			const FName SupplyGrantKey(*FString::Printf(TEXT("SupplyCrate:%s:%s"), *MatchedCrate->Id.ToString(), *Content.ItemId.ToString()));
			GrantQuestItemEffectForPlayer(PlayerKey, GrantEff, SupplyGrantKey);
		}
		if (!Content.EventName.IsNone())
		{
			TriggerCoreWorldEvent(Content.EventName, false);
		}
	}

	UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] claimed supply crate '%s'"),
		*RedactPlayerKeyForLog(PlayerKey), *MatchedCrate->Id.ToString());
	if (ShouldAutoPersistForPlayer(PlayerKey))
	{
		SavePlayerProgressToSaveSubsystem(PlayerKey);
	}
	bStateDirty = true;
	SyncReplicatedState();
	return true;
}

void UOutpostQuestSubsystem::SetGroundFallbackInteractEnabled(bool bEnabled)
{
	GGroundFallbackInteractOverride = bEnabled;
	GHasGroundFallbackInteractOverride = true;
}

bool UOutpostQuestSubsystem::IsGroundFallbackInteractEnabled()
{
	if (GHasGroundFallbackInteractOverride)
	{
		return GGroundFallbackInteractOverride;
	}
	return CVarClockGroundFallback.GetValueOnAnyThread() != 0;
}

bool UOutpostQuestSubsystem::IsFallbackLocationActiveForHud(const FOutpostQuestObjectiveDef& ObjDef)
{
	return ObjDef.bHasFallbackLocation && IsGroundFallbackInteractEnabled();
}

bool UOutpostQuestSubsystem::NotifyPlayerInteract(AOutpostCharacter* Player, FName OptionalInteractTag)
{
	if (!IsServerWorld() || !Player || !Player->IsAlive())
	{
		return false;
	}
	// Review a736475 Finding 6: climbable ladders always have priority over world interact prompts on the shared 'Use' (E) key.
	if (OptionalInteractTag.IsNone() && (Player->IsClimbing() || Player->CanMountNearbyLadder()))
	{
		return false;
	}
	return NotifyPlayerInteractByKey(ResolvePlayerKeyForCharacter(Player), Player->GetActorLocation(), OptionalInteractTag);
}

bool UOutpostQuestSubsystem::NotifyPlayerInteractByKey(const FString& PlayerKey, const FVector& Location, FName OptionalInteractTag)
{
	if (!IsServerWorld())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	FPlayerProgress* Source = PlayersByKey.Find(PlayerKey);
	if (!Data || !Data->IsLoaded() || !Source)
	{
		return false;
	}

	TArray<FPlayerProgress*> Party;
	CollectPartyMembers(PlayerKey, Party, &Location, OutpostQuestRules::PartyShareProximityRadiusCm);

	bool bAnyProgressed = false;
	bool bTriggeredRoofFinale = false;
	FVector RoofFinaleLocation = FVector::ZeroVector;
	const bool bSideSuppressed = IsSideQuestContextSuppressedForPlayer(PlayerKey);
	// Pass 0 checks ALL active main quests first; Pass 1 checks active side quests only when no main quest matched
	// and side quests are not suppressed (wave/nest/boss). Each party member stops after their first matched interaction,
	// while shared party main/side objectives still advance all eligible party members.
	for (int32 Pass = 0; Pass < 2 && !bAnyProgressed; ++Pass)
	{
		const bool bWantMain = (Pass == 0);
		if (!bWantMain && bSideSuppressed)
		{
			break;
		}
		bool bPartyWideBranchHandled = false;
		for (FPlayerProgress* Member : Party)
		{
			bool bMemberProgressed = false;
			for (int32 qIdx = Member->ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
			{
				FActiveQuestInstance& Inst = Member->ActiveQuests[qIdx];
				const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
				if (!Def || IsQuestMainCategory(*Def) != bWantMain)
				{
					continue;
				}
				TArray<int32> Actionable;
				GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
				bool bQuestProgressed = false;
				bool bBranchHandledExternally = false;

				for (int32 ObjIdx : Actionable)
				{
					const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
					FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];

					if (ObjDef.Type == EOutpostObjectiveType::Interact || ObjDef.Type == EOutpostObjectiveType::TalkTo)
					{
						const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						const bool bTagMatch = !OptionalInteractTag.IsNone() && OptionalInteractTag == FName(*ObjDef.InteractTag);
						const bool bInPrimaryRange = OptionalInteractTag.IsNone()
							&& FVector::DistSquared(Location, TargetLoc) <= FMath::Square(ObjDef.RadiusCm);
						const bool bInFallbackRange = OptionalInteractTag.IsNone()
							&& IsFallbackLocationActiveForHud(ObjDef)
							&& FVector::DistSquared(Location, ObjDef.FallbackLocation) <= FMath::Square(ObjDef.FallbackRadiusCm);
						if (bTagMatch || bInPrimaryRange || bInFallbackRange)
						{
							// KO1-5: Roof ending talk (H9 Garrity on roof Z >= 2000 cm) only pulls party members who are
							// actually on the roof; teammates below receive a hint and can come up afterward.
							const bool bIsRoofEndingTalk = (ObjDef.Id == FName(TEXT("h9_report_foreman")))
								|| (ObjDef.Type == EOutpostObjectiveType::TalkTo && TargetLoc.Z >= 2000.f);
							if (bIsRoofEndingTalk && !Member->PlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase))
							{
								if (const AOutpostCharacter* MemberChar = FindCharacterForPlayerKey(GetWorld(), Member->PlayerKey))
								{
									const FVector MLoc = MemberChar->GetActorLocation();
									if (MLoc.Z < 2000.f || FVector::Dist2D(MLoc, TargetLoc) > 3500.f)
									{
										continue;
									}
								}
							}
							ObjProg.Count = ObjDef.RequiredCount;
							CompleteObjective(*Member, Inst, *Def, ObjIdx, true);
							bQuestProgressed = true;
							bMemberProgressed = true;
							bAnyProgressed = true;
							if (bIsRoofEndingTalk)
							{
								bTriggeredRoofFinale = true;
								RoofFinaleLocation = TargetLoc;
							}
							break;
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::CollectAndInstall)
					{
						// First check if player is at an uncollected part.
						bool bCollectedPart = false;
						for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
						{
							if (ObjProg.CollectedParts.Contains(Part.Id))
							{
								continue;
							}
							const FVector PartLoc = UOutpostQuestData::ResolveLocation(this, Part.MarkerName, Part.Location);
							const bool bTagMatch = !OptionalInteractTag.IsNone() && OptionalInteractTag == Part.Id;
							const bool bInRange = OptionalInteractTag.IsNone()
								&& FVector::DistSquared(Location, PartLoc) <= FMath::Square(Part.RadiusCm);
							if (bTagMatch || bInRange)
							{
								ObjProg.CollectedParts.Add(Part.Id);
								ObjProg.Count = ObjProg.CollectedParts.Num();
								bCollectedPart = true;
								bStateDirty = true;
								bMemberProgressed = true;
								bAnyProgressed = true;
								if (!Part.CoreEvent.IsNone())
								{
									TriggerCoreWorldEvent(Part.CoreEvent, false);
								}
								UE_LOG(LogTemp, Display, TEXT("outpost.Quest: [%s] collected part '%s' (%d/%d)"),
									*RedactPlayerKeyForLog(Member->PlayerKey), *Part.Id.ToString(), ObjProg.CollectedParts.Num(), ObjDef.Parts.Num());
								break;
							}
						}
						if (bCollectedPart)
						{
							break;
						}

						// Once all parts are collected, check install location (primary upper location or explicitly enabled fallbackCm).
						if (ObjProg.CollectedParts.Num() >= ObjDef.Parts.Num())
						{
							const FVector InstallLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
							const bool bTagMatch = !OptionalInteractTag.IsNone() && OptionalInteractTag == FName(*ObjDef.InteractTag);
							const bool bInPrimaryRange = OptionalInteractTag.IsNone()
								&& FVector::DistSquared(Location, InstallLoc) <= FMath::Square(ObjDef.RadiusCm);
							const bool bInFallbackRange = OptionalInteractTag.IsNone()
								&& IsFallbackLocationActiveForHud(ObjDef)
								&& FVector::DistSquared(Location, ObjDef.FallbackLocation) <= FMath::Square(ObjDef.FallbackRadiusCm);
							if (bTagMatch || bInPrimaryRange || bInFallbackRange)
							{
								CompleteObjective(*Member, Inst, *Def, ObjIdx, true);
								bQuestProgressed = true;
								bMemberProgressed = true;
								bAnyProgressed = true;
								break;
							}
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice && Member->PlayerKey == PlayerKey)
					{
						for (const FOutpostQuestBranchDef& Branch : ObjDef.Branches)
						{
							if (!Branch.Kind.Equals(TEXT("interact"), ESearchCase::IgnoreCase))
							{
								continue;
							}
							const FVector BranchLoc = UOutpostQuestData::ResolveLocation(this, Branch.MarkerName, Branch.Location);
							const bool bTagMatch = !OptionalInteractTag.IsNone() && OptionalInteractTag == FName(*Branch.InteractTag);
							const bool bInRange = OptionalInteractTag.IsNone()
								&& FVector::DistSquared(Location, BranchLoc) <= FMath::Square(Branch.RadiusCm);
							if (bTagMatch || bInRange)
							{
								CompleteBranchChoiceForParty(PlayerKey, Def->Id, ObjIdx, Branch);
								bBranchHandledExternally = true;
								bPartyWideBranchHandled = true;
								bMemberProgressed = true;
								bAnyProgressed = true;
								break;
							}
						}
						if (bBranchHandledExternally)
						{
							break;
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::ShootingRange && Member->PlayerKey == PlayerKey)
					{
						const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						const FString TagStr = OptionalInteractTag.ToString();
						int32 ExplicitDiff = INDEX_NONE;
						if (!OptionalInteractTag.IsNone())
						{
							for (const FOutpostShootingRangeDifficultyDef& D : ObjDef.RangeDifficulties)
							{
								if (TagStr.EndsWith(FString::Printf(TEXT(".Diff%d"), D.DifficultyIndex), ESearchCase::IgnoreCase))
								{
									ExplicitDiff = D.DifficultyIndex;
									break;
								}
							}
						}
						const bool bTagMatch = ExplicitDiff != INDEX_NONE
							|| (!OptionalInteractTag.IsNone() && (OptionalInteractTag == FName(*ObjDef.InteractTag) || OptionalInteractTag == FName(*Def->OfferInteractTag)));
						const bool bInRange = OptionalInteractTag.IsNone()
							&& FVector::DistSquared(Location, TargetLoc) <= FMath::Square(ObjDef.RadiusCm);
						if ((bTagMatch || bInRange) && !IsShootingRangeActiveForPlayer(PlayerKey))
						{
							if (ExplicitDiff != INDEX_NONE)
							{
								if (StartShootingRangeForPlayer(PlayerKey, Def->Id, ExplicitDiff))
								{
									bMemberProgressed = true;
									bAnyProgressed = true;
								}
							}
							else if (!Def->OfferDialogTrigger.IsEmpty())
							{
								// Open Dunmore's conversation so all 3 difficulties remain freely selectable every time.
								if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
								{
									Dialog->TriggerDialogForPlayer(PlayerKey, Def->OfferDialogTrigger);
									bMemberProgressed = true;
									bAnyProgressed = true;
								}
							}
							else if (StartShootingRangeForPlayer(PlayerKey, Def->Id, 0))
							{
								bMemberProgressed = true;
								bAnyProgressed = true;
							}
							if (bMemberProgressed)
							{
								break;
							}
						}
					}
				}

				if (bQuestProgressed && !bBranchHandledExternally)
				{
					TryCompleteQuest(*Member, qIdx, true);
				}
				if (bMemberProgressed)
				{
					break;
				}
			}
			if (bPartyWideBranchHandled)
			{
				break;
			}
		}
	}

	// KO1-5: Notify connected party members who were NOT on the roof when H9 began so they know they can climb up and join.
	if (bTriggeredRoofFinale && Source->PartyId > 0)
	{
		TArray<FPlayerProgress*> FullParty;
		CollectPartyMembers(PlayerKey, FullParty, nullptr);
		static uint32 RoofNoticeSerial = 900000;
		for (FPlayerProgress* Mate : FullParty)
		{
			if (!Mate || Mate->PlayerKey.Equals(PlayerKey, ESearchCase::IgnoreCase))
			{
				continue;
			}
			const AOutpostCharacter* MateChar = FindCharacterForPlayerKey(GetWorld(), Mate->PlayerKey);
			const bool bMateOnRoof = !MateChar
				|| (MateChar->GetActorLocation().Z >= 2000.f && FVector::Dist2D(MateChar->GetActorLocation(), RoofFinaleLocation) <= 3500.f);
			if (!bMateOnRoof && !Mate->bCampaignEnded && !Mate->bPendingEnding)
			{
				FOutpostDialogActiveSubtitle Notice;
				Notice.LineId = FName(TEXT("H9.RoofWaitingNotice"));
				Notice.Speaker = TEXT("Garrity");
				Notice.TextEn = TEXT("Your squad is on the roof — come up to Garrity to join the finale.");
				Notice.TextDe = TEXT("Deine Gruppe wartet auf dem Dach — komm zu Garrity hinauf.");
				Notice.Priority = 45;
				Notice.bRadio = true;
				Notice.bCallout = false;
				Notice.SceneMode = EOutpostDialogSceneMode::SubtitleOnly;
				Notice.DurationSeconds = 6.0f;
				Notice.RemainingSeconds = 6.0f;
				Notice.Serial = ++RoofNoticeSerial;
				BroadcastDialogLineForPlayer(Mate->PlayerKey, Notice);
			}
		}
	}

	if (!bAnyProgressed)
	{
		// Side-quest giver / radio / notice-board offer interact (suppressed during wave, nest, or boss).
		bAnyProgressed = TryAcceptSideQuestOfferByInteract(PlayerKey, Location, OptionalInteractTag);
	}
	if (!bAnyProgressed)
	{
		// K1: If no quest objective matched, check data-driven supply crates (open lid first, then claim once per player).
		bAnyProgressed = TryInteractSupplyCrateForPlayer(PlayerKey, Location, OptionalInteractTag);
	}
	else
	{
		SyncReplicatedState();
	}
	return bAnyProgressed;
}

void UOutpostQuestSubsystem::BroadcastDialogLine(const FOutpostDialogActiveSubtitle& Subtitle)
{
	if (!IsServerWorld())
	{
		return;
	}
	EnsureQuestStateActor();
	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
		FOutpostReplicatedDialogState Rep;
		Rep.LineId = Subtitle.LineId;
		Rep.Speaker = Subtitle.Speaker;
		Rep.TextEn = Subtitle.TextEn;
		Rep.TextDe = Subtitle.TextDe;
		Rep.Priority = Subtitle.Priority;
		Rep.bRadio = Subtitle.bRadio;
		Rep.bWaitingForChoice = Subtitle.bWaitingForChoice;
		Rep.bIsSafeConversation = (Subtitle.SceneMode == EOutpostDialogSceneMode::SafeConversation);
		Rep.DurationSeconds = Subtitle.DurationSeconds;
		// KO1-N11: SafeConversation lines (incl. H9-12..H9-14) stay visible until the server explicitly advances or clears them.
		Rep.ServerEndTimeSeconds = (Subtitle.bWaitingForChoice || Subtitle.bHoldUntilAdvance || Rep.bIsSafeConversation)
			? 0.0
			: (ServerNow + static_cast<double>(Subtitle.DurationSeconds));
		Rep.Serial = Subtitle.Serial;
		State->SetDialogState(Rep);
	}
}

void UOutpostQuestSubsystem::BroadcastDialogLineForPlayer(const FString& PlayerKey, const FOutpostDialogActiveSubtitle& Subtitle)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return;
	}
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress)
	{
		return;
	}
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);

	FOutpostReplicatedDialogState Rep;
	if (Subtitle.IsActive())
	{
		Rep.LineId = Subtitle.LineId;
		Rep.Speaker = Subtitle.Speaker;
		Rep.TextEn = Subtitle.TextEn;
		Rep.TextDe = Subtitle.TextDe;
		Rep.Priority = Subtitle.Priority;
		Rep.bRadio = Subtitle.bRadio;
		Rep.bWaitingForChoice = Subtitle.bWaitingForChoice;
		Rep.bIsSafeConversation = (Subtitle.SceneMode == EOutpostDialogSceneMode::SafeConversation);
		Rep.DurationSeconds = Subtitle.DurationSeconds;
		// KO1-N11: SafeConversation lines (incl. H9-12..H9-14) stay visible until the server explicitly advances or clears them.
		Rep.ServerEndTimeSeconds = (Subtitle.bWaitingForChoice || Subtitle.bHoldUntilAdvance || Rep.bIsSafeConversation)
			? 0.0
			: (ServerNow + static_cast<double>(Subtitle.DurationSeconds));
		Rep.Serial = Subtitle.Serial;
	}
	Progress->ActiveDialog = Rep;
	bStateDirty = true;
}

void UOutpostQuestSubsystem::NotifyHorizonBeaconTriggeredForPlayer(
	const FString& PlayerKey,
	FName SwitchName,
	int32 StepIndex,
	const TArray<float>& RingOffsets)
{
	if (!IsServerWorld() || SwitchName.IsNone())
	{
		return;
	}
	const FString SwStr = SwitchName.ToString();
	auto ApplyToHorizonState = [&](FOutpostEndingHorizonState& Horizon) -> bool
	{
		bool bChanged = false;
		if (SwStr.Equals(TEXT("h9_forbearance"), ESearchCase::IgnoreCase))
		{
			Horizon.bForbearanceLit = true;
			bChanged = true;
		}
		else if (SwStr.Equals(TEXT("h9_deep_kindness"), ESearchCase::IgnoreCase))
		{
			Horizon.bDeepKindnessLit = true;
			bChanged = true;
		}
		else if (SwStr.Equals(TEXT("h9_safe_arrival"), ESearchCase::IgnoreCase))
		{
			if (!Horizon.bSafeArrivalLit)
			{
				const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
				Horizon.SafeArrivalStartServerTime = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
			}
			Horizon.bSafeArrivalLit = true;
			if (!RingOffsets.IsEmpty())
			{
				Horizon.RingOffsetsSeconds = RingOffsets;
			}
			bChanged = true;
		}
		if (bChanged)
		{
			Horizon.LitCount = (Horizon.bForbearanceLit ? 1 : 0)
				+ (Horizon.bDeepKindnessLit ? 1 : 0)
				+ (Horizon.bSafeArrivalLit ? 1 : 0);
		}
		return bChanged;
	};

	bool bAnyUpdated = false;
	if (!PlayerKey.IsEmpty())
	{
		if (FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey))
		{
			bAnyUpdated |= ApplyToHorizonState(Progress->EndingHorizon);
		}
	}
	// KO1-N3: Only update global ReplicatedHorizon & global K1 core events in solo play (or explicit global call),
	// never leaking one player's horizon beacons to multiplayer latecomers before their own H9-11.
	const bool bUpdateGlobalHorizon = !UsePerPlayerServerStorage() || PlayerKey.IsEmpty();
	if (bUpdateGlobalHorizon)
	{
		bAnyUpdated |= ApplyToHorizonState(ReplicatedHorizon);
	}
	if (bAnyUpdated)
	{
		if (bUpdateGlobalHorizon)
		{
			TriggerCoreWorldEvent(SwitchName, false);
			EnsureQuestStateActor();
			if (AOutpostQuestState* State = QuestStateActor.Get())
			{
				State->SetEndingHorizonState(ReplicatedHorizon);
			}
		}
		bStateDirty = true;
	}
	(void)StepIndex;
}

void UOutpostQuestSubsystem::NotifyHorizonBeaconTriggered(FName SwitchName, int32 StepIndex, const TArray<float>& RingOffsets)
{
	NotifyHorizonBeaconTriggeredForPlayer(FString(), SwitchName, StepIndex, RingOffsets);
}

bool UOutpostQuestSubsystem::GetPlayerEndingInfo(const FString& PlayerKey, FOutpostPlayerEndingInfo& OutInfo) const
{
	OutInfo = FOutpostPlayerEndingInfo();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (Data && Data->IsLoaded())
	{
		for (const FOutpostQuestDef& Def : Data->Quests())
		{
			if (IsQuestMainCategory(Def))
			{
				OutInfo.TotalQuestCount++;
			}
			else if (!IsQuestBlockedByMissingAssets(Def))
			{
				OutInfo.TotalSideQuestCount++;
			}
		}
	}

	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		OutInfo.bEndingReached = Found->bCampaignEnded;
		OutInfo.bEndingSeen = Found->bEndingSeen;
		OutInfo.EndingId = Found->PendingEndingId;
		OutInfo.TitleEn = Found->EndingTitleEn;
		OutInfo.TitleDe = Found->EndingTitleDe;
		OutInfo.PlaytimeSeconds = Found->PlaytimeSeconds;
		OutInfo.CompletedQuestIds = Found->CompletedQuests.Array();
		OutInfo.CompletedQuestIds.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
		int32 MainDone = 0;
		int32 SideDone = 0;
		for (FName DoneId : OutInfo.CompletedQuestIds)
		{
			const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(DoneId) : nullptr;
			if (!Def || IsQuestMainCategory(*Def))
			{
				MainDone++;
			}
			else if (!IsQuestBlockedByMissingAssets(*Def))
			{
				SideDone++;
			}
		}
		OutInfo.CompletedQuestCount = MainDone;
		OutInfo.CompletedSideQuestCount = SideDone;
		return true;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			OutInfo.bEndingReached = Rep->bCampaignEnded;
			OutInfo.bEndingSeen = Rep->bEndingSeen;
			OutInfo.EndingId = Rep->EndingId;
			OutInfo.TitleEn = Rep->EndingTitleEn;
			OutInfo.TitleDe = Rep->EndingTitleDe;
			OutInfo.PlaytimeSeconds = Rep->PlaytimeSeconds;
			OutInfo.CompletedQuestCount = Rep->CompletedQuestCount;
			OutInfo.TotalQuestCount = Rep->TotalQuestCount;
			OutInfo.CompletedSideQuestCount = Rep->CompletedSideQuestCount;
			OutInfo.TotalSideQuestCount = Rep->TotalSideQuestCount;
			return true;
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::ResolveSafeRespawnTransform(const FString& PlayerKey, FTransform& OutTransform) const
{
	const UWorld* World = GetWorld();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!World || !Data || !Data->IsLoaded() || !Progress)
	{
		return false;
	}

	// Pick the active MAIN quest's configured safe respawn checkpoint first (side quests never hijack main respawn),
	// then completed main quests, then any quest with a respawn checkpoint as fallback.
	FVector BaseLoc = FVector::ZeroVector;
	float Yaw = 0.f;
	bool bFound = false;

	for (int32 Pass = 0; Pass < 2 && !bFound; ++Pass)
	{
		const bool bMainOnly = (Pass == 0);
		for (const FActiveQuestInstance& Inst : Progress->ActiveQuests)
		{
			if (const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
				Def && Def->bHasRespawnLocation && (!bMainOnly || IsQuestMainCategory(*Def)))
			{
				BaseLoc = Def->RespawnLocation;
				Yaw = Def->RespawnYaw;
				bFound = true;
				break;
			}
		}
	}
	if (!bFound)
	{
		for (int32 Pass = 0; Pass < 2 && !bFound; ++Pass)
		{
			const bool bMainOnly = (Pass == 0);
			for (int32 i = Data->Quests().Num() - 1; i >= 0; --i)
			{
				const FOutpostQuestDef& Def = Data->Quests()[i];
				if (Progress->CompletedQuests.Contains(Def.Id) && Def.bHasRespawnLocation
					&& (!bMainOnly || IsQuestMainCategory(Def)))
				{
					BaseLoc = Def.RespawnLocation;
					Yaw = Def.RespawnYaw;
					bFound = true;
					break;
				}
			}
		}
	}
	if (!bFound)
	{
		return false;
	}

	// If THIS player is underground or inside the elevator shaft after personally defeating Brood Mother,
	// honor per-player post-boss recovery so nobody gets stuck below (and other players without boss kill are unaffected).
	const AOutpostLift* Lift = AOutpostLift::FindLift(const_cast<UWorld*>(World), 0);
	const bool bInNestOrShaft = Lift
		? OutpostLiftRules::IsPointInLiftShaftOrNest(Lift->GetPath(), BaseLoc)
		: OutpostLiftRules::IsPointInLowerNest(BaseLoc);
	if (BaseLoc.Z < -100.f || bInNestOrShaft)
	{
		FTransform LiftTransform;
		if (AOutpostLift::ResolvePostBossSafeSpawnForPlayerKey(const_cast<UWorld*>(World), PlayerKey, LiftTransform, 0))
		{
			OutTransform = LiftTransform;
			return true;
		}
	}

	OutTransform = FTransform(FRotator(0.f, Yaw, 0.f), BaseLoc);
	return true;
}

bool UOutpostQuestSubsystem::ResolveSafeRespawnTransformForCharacter(const AOutpostCharacter* Character, FTransform& OutTransform) const
{
	if (!Character)
	{
		return false;
	}
	return ResolveSafeRespawnTransform(ResolvePlayerKeyForCharacter(Character), OutTransform);
}

void UOutpostQuestSubsystem::SyncCharacterQuestBuffs()
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	const FGameplayTag PatienceTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Player.Weapon.Patience")), false);
	const FGameplayTag SpeakersMusicTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Outpost.Buff.SpeakersMusic")), false);
	const FGameplayTag RepairSpeakersTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Outpost.Repair.Speakers")), false);
	const FGameplayTag WaveDefeatedTag = FGameplayTag::RequestGameplayTag(FName(TEXT("World.H7.WaveDefeated")), false);

	const bool bSpeakersRepaired = RepairSpeakersTag.IsValid() && WorldTags.HasTag(RepairSpeakersTag);
	const EOutpostCourtyardState Courtyard = AOutpostScene::GetCourtyardState(World);
	// Stand8 P9: On multiplayer servers only each player's own quest progress unlocks Gleaner/Watchbill,
	// not the shared world state (solo keeps world-state catch-up as before).
	const bool bUseWorldMilestones = !UsePerPlayerServerStorage();
	const bool bWorldWaveDone = bUseWorldMilestones
		&& ((WaveDefeatedTag.IsValid() && WorldTags.HasTag(WaveDefeatedTag))
			|| Courtyard >= EOutpostCourtyardState::Fertig);
	const bool bWorldPorterDone = bUseWorldMilestones
		&& (bWorldWaveDone || Courtyard >= EOutpostCourtyardState::Vorposten);

	// H2b repair bonuses (game-design.md:156):
	// - Only while the military song plays during the Great Wave (Outpost.Repair.Speakers + Outpost.Buff.SpeakersMusic),
	//   all players reload 25% faster (1.25x). East gun and clock have their own world effects; no lasting reload bonus outside the wave.
	const bool bSpeakersWaveBuff = ActiveWave.bActive && bSpeakersRepaired
		&& SpeakersMusicTag.IsValid() && WorldTags.HasTag(SpeakersMusicTag);
	const float ReloadMult = bSpeakersWaveBuff ? 1.25f : 1.0f;

	for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (!Char) continue;
		const FString Key = ResolvePlayerKeyForCharacter(Char);
		const FPlayerProgress* Progress = PlayersByKey.Find(Key);
		const bool bHasPatience = Progress && PatienceTag.IsValid() && Progress->PlayerTags.HasTag(PatienceTag);
		if (Char->HasPatienceUnlocked() != bHasPatience)
		{
			Char->SetPatienceUnlocked(bHasPatience);
		}
		if (!FMath::IsNearlyEqual(Char->GetReloadSpeedMultiplier(), ReloadMult, 0.005f))
		{
			Char->SetReloadSpeedMultiplier(ReloadMult);
		}

		// Auftrag D1: sync story drone blueprint unlocks (Mote always, Gleaner after Porter, Watchbill after H7),
		// including late-joining players who join a world/save already past those milestones.
		if (UOutpostInventoryComponent* Inv = AOutpostPlayerState::FindInventory(Char))
		{
			bool bPorterObjDone = false;
			if (Progress)
			{
				if (Progress->EarlyKillsByTag.FindRef(FName(TEXT("Enemy.Miniboss.Porter"))) > 0)
				{
					bPorterObjDone = true;
				}
				for (const FActiveQuestInstance& AQ : Progress->ActiveQuests)
				{
					if (AQ.QuestId == FName(TEXT("h2_lower_level")))
					{
						for (const FObjectiveProgress& Obj : AQ.Objectives)
						{
							if (Obj.ObjectiveId == FName(TEXT("h2_kill_porter")) && Obj.bCompleted)
							{
								bPorterObjDone = true;
								break;
							}
						}
					}
				}
			}
			const bool bPlayerWaveDone = bWorldWaveDone || (Progress && (Progress->bCampaignEnded
				|| Progress->CompletedQuests.Contains(FName(TEXT("h7_great_wave")))
				|| Progress->CompletedQuests.Contains(FName(TEXT("h8_down_into_nest")))
				|| Progress->CompletedQuests.Contains(FName(TEXT("h9_report")))));
			const bool bPlayerPorterDone = bWorldPorterDone || bPlayerWaveDone || bPorterObjDone
				|| (Progress && Progress->CompletedQuests.Contains(FName(TEXT("h2_lower_level"))));
			OutpostDroneRules::SyncStoryBlueprintUnlocks(*Inv, bPlayerPorterDone, bPlayerWaveDone);
		}
	}
}

bool UOutpostQuestSubsystem::HasPlayerDefeatedBroodmother(const FString& PlayerKey) const
{
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		return Found->bCampaignEnded
			|| Found->CompletedQuests.Contains(FName(TEXT("h8_down_into_nest")))
			|| Found->CompletedQuests.Contains(FName(TEXT("h9_report")));
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			return Rep->bCampaignEnded || Rep->PrimaryQuestId == FName(TEXT("h9_report"));
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::HasPlayerReachedEnding(const FString& PlayerKey) const
{
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		return Found->bCampaignEnded;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			return Rep->bCampaignEnded;
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::HasPlayerPendingEnding(const FString& PlayerKey) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found && Found->bPendingEnding;
}

bool UOutpostQuestSubsystem::HasPlayerSeenEnding(const FString& PlayerKey) const
{
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		return Found->bEndingSeen;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			return Rep->bEndingSeen;
		}
	}
	return false;
}

void UOutpostQuestSubsystem::MarkEndingSeenForPlayer(const FString& PlayerKey)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty())
	{
		return;
	}
	if (FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey))
	{
		if (!Progress->bEndingSeen)
		{
			Progress->bEndingSeen = true;
			bStateDirty = true;
			if (ShouldAutoPersistForPlayer(PlayerKey))
			{
				SavePlayerProgressToSaveSubsystem(PlayerKey);
			}
			SyncReplicatedState();
		}
	}
}

int32 UOutpostQuestSubsystem::GetPendingItemGrantCount(const FString& PlayerKey) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found ? Found->PendingItemGrants.Num() : 0;
}

bool UOutpostQuestSubsystem::HasGrantedItemKey(const FString& PlayerKey, FName GrantKey) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found && Found->GrantedItemKeys.Contains(GrantKey);
}

void UOutpostQuestSubsystem::ActivateEndingForPlayer(FPlayerProgress& Progress, FName EndingId, const FString& TitleEn, const FString& TitleDe)
{
	Progress.bPendingEnding = false;
	Progress.PendingEndingElapsedSeconds = 0.f;
	Progress.PendingEndingLastActiveLineId = NAME_None;
	Progress.PendingEndingLastFinishedLineId = NAME_None;
	Progress.PendingEndingRecoveryAttempts = 0;
	Progress.PendingEndingId = EndingId;
	Progress.PendingEndingWaitLineId = NAME_None;
	Progress.bCampaignEnded = true;
	Progress.EndingTitleEn = TitleEn;
	Progress.EndingTitleDe = TitleDe;

	// Update legacy global summary for HUD compatibility, while per-player summaries hold individual completion.
	ReplicatedEnding.bEnded = true;
	ReplicatedEnding.EndingId = EndingId;
	ReplicatedEnding.TitleEn = TitleEn;
	ReplicatedEnding.TitleDe = TitleDe;
	bStateDirty = true;

	UE_LOG(LogTemp, Display, TEXT("OUTPOST_ENDING [%s] id=%s title='%s' playtime=%.0fs completed=%d"),
		*RedactPlayerKeyForLog(Progress.PlayerKey), *EndingId.ToString(), *TitleEn, Progress.PlaytimeSeconds, Progress.CompletedQuests.Num());
}

FString UOutpostQuestSubsystem::FindClosingDialogTriggerForPlayer(const FPlayerProgress& Progress) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return FString();
	}
	for (const FOutpostQuestDef& Q : Data->Quests())
	{
		if (!Progress.CompletedQuests.Contains(Q.Id))
		{
			continue;
		}
		bool bMatchesEnding = false;
		for (const FOutpostQuestEffectDef& E : Q.OnComplete)
		{
			if (E.Type == EOutpostEffectType::ShowEnding
				&& (Progress.PendingEndingId.IsNone() || FName(*E.Target) == Progress.PendingEndingId))
			{
				bMatchesEnding = true;
				break;
			}
		}
		if (!bMatchesEnding)
		{
			continue;
		}
		for (const FOutpostQuestObjectiveDef& Obj : Q.Objectives)
		{
			if (Obj.Type == EOutpostObjectiveType::TalkTo && !Obj.DialogTrigger.IsEmpty())
			{
				return Obj.DialogTrigger;
			}
		}
	}
	return FString();
}

void UOutpostQuestSubsystem::HandlePlayerDialogLineFinished(const FString& PlayerKey, FName LineId, bool /*bWasSkipped*/)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty() || LineId.IsNone())
	{
		return;
	}
	// HW1 Nachtrag P10 & Stand8 P6: Record H7-27 static event on server; audio cue plays locally on each client in UOutpostDialogSubsystem.
	if (LineId == FName(TEXT("H7-26")))
	{
		RecordWorldEvent(FName(TEXT("sound:h7_27_radio_static")), 1);
	}
	if (FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey))
	{
		if (Progress->bPendingEnding)
		{
			// Any closing-dialog progress resets the per-line stall timer so normal/slow playback never cuts off early.
			Progress->PendingEndingLastFinishedLineId = LineId;
			Progress->PendingEndingLastActiveLineId = NAME_None;
			Progress->PendingEndingElapsedSeconds = 0.f;
			if (Progress->PendingEndingWaitLineId == LineId)
			{
				ActivateEndingForPlayer(*Progress, Progress->PendingEndingId, Progress->EndingTitleEn, Progress->EndingTitleDe);
				SyncReplicatedState();
				if (ShouldAutoPersistForPlayer(PlayerKey))
				{
					SavePlayerProgressToSaveSubsystem(PlayerKey);
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::HandleDialogLineFinished(FName LineId, bool /*bWasSkipped*/)
{
	// Per-player dialog channels fire HandlePlayerDialogLineFinished directly;
	// this fallback only handles legacy single-player TriggerDialog() calls without a player key.
	if (!IsServerWorld() || LineId.IsNone())
	{
		return;
	}
	const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	bool bAnyActivated = false;
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Progress = Pair.Value;
		if (Progress.bPendingEnding && Progress.PendingEndingWaitLineId == LineId
			&& (!Dialog || Dialog->HasLineFinishedForPlayer(Progress.PlayerKey, LineId)))
		{
			ActivateEndingForPlayer(Progress, Progress.PendingEndingId, Progress.EndingTitleEn, Progress.EndingTitleDe);
			bAnyActivated = true;
		}
	}
	if (bAnyActivated)
	{
		SyncReplicatedState();
	}
}

void UOutpostQuestSubsystem::GetActiveWaveParticipantKeys(TArray<FString>& OutKeys) const
{
	OutKeys.Reset();
	if (!ActiveWave.bActive)
	{
		return;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = (Data && Data->IsLoaded()) ? Data->FindWave(ActiveWave.WaveId) : nullptr;
	if (!Config)
	{
		return;
	}
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		if (IsPlayerParticipatingInWave(Pair.Value, *Config, *Data, false, false))
		{
			OutKeys.Add(Pair.Key);
		}
	}
}

bool UOutpostQuestSubsystem::IsPlayerParticipatingInWave(
	const FPlayerProgress& Progress,
	const FOutpostWaveConfigDef& Config,
	const UOutpostQuestData& Data,
	bool bRequireActionableObjective,
	bool bRequireAlivePawn) const
{
	// KO1-N6: Only connected players with an active wave objective who are in the wave area participate.
	if (!Progress.bConnected)
	{
		return false;
	}
	bool bHasWaveObjective = false;
	for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		const FOutpostQuestDef* Def = Data.FindQuest(Inst.QuestId);
		if (!Def) continue;
		if (bRequireActionableObjective)
		{
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			for (int32 ObjIdx : Actionable)
			{
				if (Def->Objectives[ObjIdx].WaveId == Config.Id)
				{
					bHasWaveObjective = true;
					break;
				}
			}
		}
		else
		{
			for (int32 ObjIdx = 0; ObjIdx < Def->Objectives.Num() && ObjIdx < Inst.Objectives.Num(); ++ObjIdx)
			{
				if (!Inst.Objectives[ObjIdx].bCompleted && Def->Objectives[ObjIdx].WaveId == Config.Id)
				{
					bHasWaveObjective = true;
					break;
				}
			}
		}
		if (bHasWaveObjective) break;
	}
	if (!bHasWaveObjective)
	{
		return false;
	}

	const float AreaSq = FMath::Square(FMath::Max(1000.f, Config.WaveAreaRadiusCm));
	if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), Progress.PlayerKey))
	{
		if (FVector::DistSquared(Char->GetActorLocation(), Config.BreachPoint) > AreaSq)
		{
			return false;
		}
		if (bRequireAlivePawn && !Char->IsAlive())
		{
			return false;
		}
	}
	return true;
}

int32 UOutpostQuestSubsystem::CountWaveParticipants(const FOutpostWaveConfigDef& Config) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	int32 ParticipantCount = 0;
	if (Data)
	{
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (IsPlayerParticipatingInWave(Pair.Value, Config, *Data, true, true))
			{
				ParticipantCount++;
			}
		}
	}

	const int32 MaxScaled = FMath::Max(1, Config.MaxScaledPlayers);
	return FMath::Clamp(FMath::Max(1, ParticipantCount), 1, MaxScaled);
}

bool UOutpostQuestSubsystem::ShouldSkipWavePause(const FOutpostWaveConfigDef& Config) const
{
	if (Config.SkipPausePlayerTag.IsEmpty())
	{
		return false;
	}
	const FGameplayTag SkipTag = FGameplayTag::RequestGameplayTag(FName(*Config.SkipPausePlayerTag), false);
	if (!SkipTag.IsValid())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data)
	{
		return false;
	}

	int32 WavePlayers = 0;
	int32 PlayersWithSkipTag = 0;
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		if (!Pair.Value.bConnected)
		{
			continue;
		}
		bool bOnWaveQuest = false;
		for (const FActiveQuestInstance& Inst : Pair.Value.ActiveQuests)
		{
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			for (const FOutpostQuestObjectiveDef& Obj : Def->Objectives)
			{
				if (Obj.WaveId == Config.Id)
				{
					bOnWaveQuest = true;
					break;
				}
			}
			if (bOnWaveQuest) break;
		}
		if (bOnWaveQuest)
		{
			WavePlayers++;
			if (Pair.Value.PlayerTags.HasTag(SkipTag))
			{
				PlayersWithSkipTag++;
			}
		}
	}
	return WavePlayers > 0 && PlayersWithSkipTag == WavePlayers;
}

int32 UOutpostQuestSubsystem::CountLivingEnemiesForObjective(const FOutpostQuestObjectiveDef& ObjDef) const
{
	int32 Count = 0;
	const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
	const float CheckRadiusSq = FMath::Square(FMath::Max(ObjDef.RadiusCm, 2500.f));

	// Support both DefeatEnemies (ObjDef.EnemyTag) and SurviveTime with EncounterSpawns (e.g. H2b gun defenders).
	FString EffectiveTag = ObjDef.EnemyTag;
	if (EffectiveTag.IsEmpty() && !ObjDef.EncounterSpawns.IsEmpty())
	{
		EffectiveTag = ObjDef.EncounterSpawns[0].EnemyTag;
	}

	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		if (It->IsStateDead())
		{
			continue;
		}
		const bool bTagMatch = (!EffectiveTag.IsEmpty()
			&& It->GetQuestEnemyTag() == FName(*EffectiveTag))
			|| (!ObjDef.RequiredClearEnemyTag.IsEmpty()
				&& It->GetQuestEnemyTag() == FName(*ObjDef.RequiredClearEnemyTag));
		const bool bIdMatch = EffectiveTag.IsEmpty()
			&& (ObjDef.EnemyId.IsEmpty() || It->Def().Id.Equals(ObjDef.EnemyId, ESearchCase::IgnoreCase))
			&& FVector::DistSquared(It->GetActorLocation(), TargetLoc) <= CheckRadiusSq;
		if (bTagMatch || bIdMatch)
		{
			Count++;
		}
	}
	return Count;
}

int32 UOutpostQuestSubsystem::CountLivingEnemiesWithTag(FName EnemyTag) const
{
	if (EnemyTag.IsNone() || !GetWorld())
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		if (!It->IsStateDead() && It->GetQuestEnemyTag() == EnemyTag)
		{
			Count++;
		}
	}
	return Count;
}

void UOutpostQuestSubsystem::EnsureEncounterSpawnsForObjective(const FOutpostQuestObjectiveDef& ObjDef, const FString& PlayerKey, FName QuestId)
{
	if (ObjDef.EncounterSpawns.IsEmpty())
	{
		return;
	}
	// Group encounter spawns by EnemyTag and restore every tag group that currently has 0 living enemies in the world.
	// This ensures Porter + his 3 adds (H2) and the 4 runners + 1 spitter in the H8 shaft are all restored cleanly on load
	// without double-spawning any enemy group that is already alive.
	TArray<FName> CheckedTags;
	TSet<FName> MissingTags;
	bool bHasUntaggedSpawns = false;

	for (const FOutpostQuestEffectDef& Eff : ObjDef.EncounterSpawns)
	{
		if (Eff.Type != EOutpostEffectType::SpawnEnemies)
		{
			continue;
		}
		if (Eff.EnemyTag.IsEmpty())
		{
			bHasUntaggedSpawns = true;
			continue;
		}
		const FName Tag(*Eff.EnemyTag);
		if (!CheckedTags.Contains(Tag))
		{
			CheckedTags.Add(Tag);
			if (CountLivingEnemiesWithTag(Tag) == 0)
			{
				MissingTags.Add(Tag);
			}
		}
	}

	const bool bNeedUntagged = bHasUntaggedSpawns && (CountLivingEnemiesForObjective(ObjDef) == 0);
	TArray<FOutpostQuestEffectDef> EffectsToRun;
	for (const FOutpostQuestEffectDef& Eff : ObjDef.EncounterSpawns)
	{
		if (Eff.Type != EOutpostEffectType::SpawnEnemies)
		{
			EffectsToRun.Add(Eff);
			continue;
		}
		if (Eff.EnemyTag.IsEmpty())
		{
			if (bNeedUntagged)
			{
				EffectsToRun.Add(Eff);
			}
		}
		else if (MissingTags.Contains(FName(*Eff.EnemyTag)))
		{
			EffectsToRun.Add(Eff);
		}
	}

	if (!EffectsToRun.IsEmpty())
	{
		ExecuteEffects(EffectsToRun, PlayerKey, QuestId, ObjDef.Id);
	}
}

// ============================================================================
// Great Wave runtime (3 fronts, staged, player-scaled, fail & retry)
// ============================================================================

void UOutpostQuestSubsystem::StartWave(FName WaveId, int32 StartStageIndex)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = Data ? Data->FindWave(WaveId) : nullptr;
	if (!Config || Config->Stages.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost.Wave: unknown wave '%s'"), *WaveId.ToString());
		return;
	}
	CleanupWaveEnemies();
	// Cancel any active side-quest shooting range runs so side quests never interfere with the Great Wave.
	TArray<FString> ActiveRangeKeys;
	ActiveShootingRanges.GetKeys(ActiveRangeKeys);
	for (const FString& RangeKey : ActiveRangeKeys)
	{
		CancelShootingRangeForPlayer(RangeKey, true);
	}
	const int32 PrevAttempts = (ActiveWave.WaveId == WaveId) ? ActiveWave.AttemptNumber : 0;
	ActiveWave = FWaveRuntime();
	ActiveWave.bActive = true;
	ActiveWave.WaveId = WaveId;
	ActiveWave.AttemptNumber = PrevAttempts + 1;
	ActiveWave.bResumedInAttempt = false;
	BeginWaveStage(*Config, FMath::Clamp(StartStageIndex, 0, Config->Stages.Num() - 1));
	SyncCharacterQuestBuffs();
	bStateDirty = true;
}

void UOutpostQuestSubsystem::ResumeWave(FName WaveId, int32 NextStageIndex)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = Data ? Data->FindWave(WaveId) : nullptr;
	if (!Config || !Config->Stages.IsValidIndex(NextStageIndex))
	{
		return;
	}
	if (!ActiveWave.bActive || ActiveWave.WaveId != WaveId)
	{
		StartWave(WaveId, NextStageIndex);
		return;
	}
	// Finding 3: resume_wave triggers once per waiting wave attempt (or advances an earlier stage when Patience is handed over).
	if (ActiveWave.bResumedInAttempt)
	{
		return;
	}
	if (!ActiveWave.bWaitingForResume && ActiveWave.StageIndex >= NextStageIndex)
	{
		return;
	}
	// Review b69f198 Finding 8: if another connected player is still actively holding an earlier wave stage
	// (e.g. holding the gate in Stage 0/1 while a teammate takes Patience), do NOT abort their running stage!
	// Record bResumedInAttempt so once the current stage finishes it transitions straight into NextStageIndex without pausing.
	if (!ActiveWave.bWaitingForResume && ActiveWave.StageIndex < NextStageIndex)
	{
		bool bAnotherPlayerOnEarlierStage = false;
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (!Pair.Value.bConnected) continue;
			for (const FActiveQuestInstance& Inst : Pair.Value.ActiveQuests)
			{
				const FOutpostQuestDef* QDef = Data->FindQuest(Inst.QuestId);
				if (!QDef) continue;
				TArray<int32> Actionable;
				GetCurrentActionableObjectiveIndices(Inst, *QDef, Actionable);
				for (int32 ObjIdx : Actionable)
				{
					const FOutpostQuestObjectiveDef& Obj = QDef->Objectives[ObjIdx];
					if (Obj.WaveId == WaveId && Obj.WaveStageIndex != INDEX_NONE && Obj.WaveStageIndex < NextStageIndex)
					{
						bAnotherPlayerOnEarlierStage = true;
						break;
					}
				}
				if (bAnotherPlayerOnEarlierStage) break;
			}
			if (bAnotherPlayerOnEarlierStage) break;
		}
		if (bAnotherPlayerOnEarlierStage)
		{
			ActiveWave.bResumedInAttempt = true;
			bStateDirty = true;
			return;
		}
	}
	ActiveWave.bResumedInAttempt = true;
	ActiveWave.bWaitingForResume = false;
	BeginWaveStage(*Config, NextStageIndex);
	bStateDirty = true;
}

void UOutpostQuestSubsystem::ExecuteWaveEffects(
	const FOutpostWaveConfigDef& Config,
	const TArray<FOutpostQuestEffectDef>& Effects,
	const TArray<FString>* OptionalParticipantKeys)
{
	if (Effects.IsEmpty())
	{
		return;
	}
	TArray<FString> ParticipantKeys;
	if (OptionalParticipantKeys && !OptionalParticipantKeys->IsEmpty())
	{
		ParticipantKeys = *OptionalParticipantKeys;
	}
	else if (const UOutpostQuestData* Data = UOutpostQuestData::Find(this))
	{
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (IsPlayerParticipatingInWave(Pair.Value, Config, *Data, false, false))
			{
				ParticipantKeys.Add(Pair.Key);
			}
		}
	}
	const FString PrimaryKey = !ParticipantKeys.IsEmpty()
		? ParticipantKeys[0]
		: GetPrimaryPlayerKeyInWorld(GetWorld());
	for (const FOutpostQuestEffectDef& Effect : Effects)
	{
		// KO1-N2-7: Deliver wave radio/dialog cues to ALL wave participants, not only the first player in the world.
		if (Effect.Type == EOutpostEffectType::TriggerDialog && !ParticipantKeys.IsEmpty())
		{
			for (const FString& PKey : ParticipantKeys)
			{
				ExecuteSingleEffect(Effect, PKey, FName(TEXT("h7_great_wave")));
			}
		}
		else
		{
			ExecuteSingleEffect(Effect, PrimaryKey, FName(TEXT("h7_great_wave")));
		}
	}
}

void UOutpostQuestSubsystem::BeginWaveStage(const FOutpostWaveConfigDef& Config, int32 StageIdx)
{
	if (!Config.Stages.IsValidIndex(StageIdx))
	{
		return;
	}
	const FOutpostWaveStageDef& Stage = Config.Stages[StageIdx];
	ActiveWave.StageIndex = StageIdx;
	ActiveWave.bWarningPhase = true;
	ActiveWave.bWaitingForResume = false;
	ActiveWave.bFailed = false;
	ActiveWave.bWon = false;
	ActiveWave.bStageFirstSalvoDialogFired = false;
	ActiveWave.LastObservedStageWeaponMagByPlayer.Reset();
	ActiveWave.FailNoticeEn.Reset();
	ActiveWave.FailNoticeDe.Reset();

	const bool bClockRepaired = !Config.ClockRepairTag.IsEmpty()
		&& WorldTags.HasTag(FGameplayTag::RequestGameplayTag(FName(*Config.ClockRepairTag), false));
	ActiveWave.WarningTimer = bClockRepaired ? Config.ClockWarningSeconds : FMath::Min(3.f, Config.ClockWarningSeconds);
	ActiveWave.StageSpawns.Reset();

	const int32 PlayerCount = CountWaveParticipants(Config);
	for (const FOutpostWaveSpawnDef& Sp : Stage.Spawns)
	{
		FWaveSpawnRuntime Rt;
		Rt.Def = Sp;
		Rt.TotalToSpawn = OutpostQuestRules::ComputeScaledWaveCount(Sp.BaseCount, Sp.PerExtraPlayer, PlayerCount);
		Rt.SpawnedSoFar = 0;
		Rt.NextSpawnTimer = 0.25f;
		ActiveWave.StageSpawns.Add(MoveTemp(Rt));
	}

	ExecuteWaveEffects(Config, Stage.OnWarningEffects);
	bStateDirty = true;

	UE_LOG(LogTemp, Display, TEXT("outpost.Wave '%s' attempt %d: stage %d warning (%.1fs, bells=%d, players=%d)"),
		*Config.Id.ToString(), ActiveWave.AttemptNumber, StageIdx, ActiveWave.WarningTimer, Stage.BellStrokes, PlayerCount);
}

void UOutpostQuestSubsystem::CleanupWaveEnemies()
{
	for (const FWaveEnemyEntry& Entry : ActiveWave.SpawnedEnemies)
	{
		if (AOutpostEnemy* E = Entry.Enemy.Get())
		{
			E->Destroy();
		}
	}
	ActiveWave.SpawnedEnemies.Reset();
}

void UOutpostQuestSubsystem::FailActiveWave(const FOutpostWaveConfigDef& Config, const FString& Reason)
{
	if (!ActiveWave.bActive || ActiveWave.bFailed)
	{
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("outpost.Wave '%s' FAILED (attempt %d): %s — retrying in %.1fs"),
		*Config.Id.ToString(), ActiveWave.AttemptNumber, *Reason, Config.RetryDelaySeconds);
	CleanupWaveEnemies();
	ActiveWave.bFailed = true;
	ActiveWave.bWarningPhase = false;
	ActiveWave.bWaitingForResume = false;
	ActiveWave.RetryTimer = Config.RetryDelaySeconds;

	// Review a736475 Finding 9: always show a clear visible notice when the Great Wave fails (replicated in WaveState + subtitle channel).
	const bool bDownedReason = Reason.Contains(TEXT("downed"), ESearchCase::IgnoreCase);
	if (bDownedReason)
	{
		ActiveWave.FailNoticeEn = TEXT("Defense failed — wave restarts once you are back on your feet.");
		ActiveWave.FailNoticeDe = TEXT("Verteidigung gescheitert — Welle startet nach dem Aufstehen neu.");
	}
	else
	{
		const int32 RetrySec = FMath::Max(1, FMath::RoundToInt(Config.RetryDelaySeconds));
		ActiveWave.FailNoticeEn = FString::Printf(TEXT("Defense failed — wave restarts in %ds."), RetrySec);
		ActiveWave.FailNoticeDe = FString::Printf(TEXT("Verteidigung gescheitert — Welle startet in %ds neu."), RetrySec);
	}
	FOutpostDialogActiveSubtitle FailNotice;
	FailNotice.LineId = FName(TEXT("Wave.Failed"));
	FailNotice.Speaker = TEXT("Post Relief");
	FailNotice.TextEn = ActiveWave.FailNoticeEn;
	FailNotice.TextDe = ActiveWave.FailNoticeDe;
	FailNotice.Priority = OutpostDialogRules::PriorityCritical;
	FailNotice.bRadio = true;
	FailNotice.DurationSeconds = 5.0f;
	FailNotice.RemainingSeconds = 5.0f;
	BroadcastDialogLine(FailNotice);

	ExecuteWaveEffects(Config, Config.OnFailEffects);
	bStateDirty = true;
}

bool UOutpostQuestSubsystem::ForceFailActiveWave()
{
	if (!IsServerWorld() || !ActiveWave.bActive || ActiveWave.bFailed || ActiveWave.bWon)
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = Data ? Data->FindWave(ActiveWave.WaveId) : nullptr;
	if (!Config)
	{
		return false;
	}
	FailActiveWave(*Config, TEXT("forced failure"));
	SyncReplicatedState();
	return true;
}

void UOutpostQuestSubsystem::FireWaveStageFirstSalvoDialogs(FName WaveId, int32 StageIdx, bool bIncludeFirstSalvoLine)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	const FOutpostWaveConfigDef* WaveConfig = Data->FindWave(WaveId);
	ActiveWave.bStageFirstSalvoDialogFired = true;

	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Prog = Pair.Value;
		if (!Prog.bConnected
			|| (WaveConfig && !IsPlayerParticipatingInWave(Prog, *WaveConfig, *Data, false, false)))
		{
			continue;
		}
		for (FActiveQuestInstance& Inst : Prog.ActiveQuests)
		{
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				if (ObjDef.WaveId == WaveId && ObjDef.WaveStageIndex == StageIdx)
				{
					FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];
					if (ObjProg.bFirstKillDialogFired)
					{
						continue;
					}
					ObjProg.bFirstKillDialogFired = true;
					if (Dialog)
					{
						if (bIncludeFirstSalvoLine && !ObjDef.FirstKillDialogTrigger.IsEmpty())
						{
							Dialog->TriggerDialogForPlayer(Prog.PlayerKey, ObjDef.FirstKillDialogTrigger);
						}
						if (!ObjDef.FirstKillFollowUpDialogTrigger.IsEmpty())
						{
							Dialog->TriggerDialogForPlayer(Prog.PlayerKey, ObjDef.FirstKillFollowUpDialogTrigger);
						}
					}
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::CompleteWaveStageObjectives(FName WaveId, int32 CompletedStageIndex)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = Data ? Data->FindWave(WaveId) : nullptr;
	if (!Data || !Data->IsLoaded() || !Config)
	{
		return;
	}
	// HW1 Nachtrag P5: If nobody fired Patience during the stage, still trigger Calder's death (H7-10..13)
	// strictly BEFORE completing the stage and starting H7-14 (without H7-09).
	if (!ActiveWave.bStageFirstSalvoDialogFired)
	{
		FireWaveStageFirstSalvoDialogs(WaveId, CompletedStageIndex, /*bIncludeFirstSalvoLine=*/false);
	}
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Progress = Pair.Value;
		// KO1-N6: Only connected players who are in the wave area with an active wave objective receive wave stage progress.
		if (!IsPlayerParticipatingInWave(Progress, *Config, *Data, true, false))
		{
			continue;
		}
		for (int32 qIdx = Progress.ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
		{
			FActiveQuestInstance& Inst = Progress.ActiveQuests[qIdx];
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			bool bChanged = false;
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				// Review b69f198 Finding 8: completing a later wave stage also satisfies any open earlier stage of the same wave
				// so a co-op teammate who held the gate never stalls when another player already advanced to the next stage.
				if (ObjDef.WaveId == WaveId && ObjDef.WaveStageIndex != INDEX_NONE && ObjDef.WaveStageIndex <= CompletedStageIndex)
				{
					Inst.Objectives[ObjIdx].Count = ObjDef.RequiredCount;
					CompleteObjective(Progress, Inst, *Def, ObjIdx, true);
					bChanged = true;
				}
			}
			if (bChanged)
			{
				TryCompleteQuest(Progress, qIdx, true);
			}
		}
	}
}

void UOutpostQuestSubsystem::TickWave(float DeltaSeconds)
{
	if (!ActiveWave.bActive)
	{
		return;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* Config = Data ? Data->FindWave(ActiveWave.WaveId) : nullptr;
	if (!Config || !Config->Stages.IsValidIndex(ActiveWave.StageIndex))
	{
		ActiveWave.bActive = false;
		bStateDirty = true;
		return;
	}

	// KO1-N6: Count ONLY actual wave participants (connected AND active wave objective AND within waveAreaRadiusCm).
	auto CountWaveParticipants = [&](int32& OutInWorld, int32& OutLiving)
	{
		OutInWorld = 0;
		OutLiving = 0;
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (!IsPlayerParticipatingInWave(Pair.Value, *Config, *Data, false, false))
			{
				continue;
			}
			if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), Pair.Key))
			{
				OutInWorld++;
				if (Char->IsAlive())
				{
					OutLiving++;
				}
			}
		}
	};

	if (ActiveWave.bFailed)
	{
		// Review a736475 Finding 1: do NOT restart a failed wave while all wave participants are still downed/dead.
		// Wait until at least one wave participant has stood back up (IsAlive()) before counting down and restarting.
		int32 RetryParticipantsInWorld = 0;
		int32 RetryLivingParticipants = 0;
		CountWaveParticipants(RetryParticipantsInWorld, RetryLivingParticipants);
		if (RetryParticipantsInWorld > 0 && RetryLivingParticipants == 0)
		{
			return;
		}
		ActiveWave.RetryTimer -= DeltaSeconds;
		bStateDirty = true;
		if (ActiveWave.RetryTimer <= 0.f)
		{
			// Retry cleanly: if players already passed the Patience checkpoint, restart at Stage 2 without re-waiting on Patience.
			const int32 Stage2Idx = FMath::Min(2, Config->Stages.Num() - 1);
			const int32 RestartStage = ((ActiveWave.StageIndex >= 2) || ShouldSkipWavePause(*Config)) ? Stage2Idx : 0;
			ActiveWave.BreachCount = 0;
			ActiveWave.bResumedInAttempt = false;
			ActiveWave.AttemptNumber++;
			BeginWaveStage(*Config, RestartStage);
		}
		return;
	}

	if (ActiveWave.bWon)
	{
		return;
	}

	// Review a736475 Finding 1: preserve the Patience handover pause across player death/respawn —
	// never fail the wave or fall back to Stage 0 while waiting for h7_take_patience.
	if (ActiveWave.bWaitingForResume)
	{
		return;
	}

	// Findings 9 & 16: Check wave-participant wipe during active/warning phases,
	// counting ONLY actual wave participants (within waveAreaRadiusCm or holding an active wave objective).
	int32 WaveParticipantsInWorld = 0;
	int32 LivingWaveParticipants = 0;
	CountWaveParticipants(WaveParticipantsInWorld, LivingWaveParticipants);
	if (WaveParticipantsInWorld > 0 && LivingWaveParticipants == 0)
	{
		FailActiveWave(*Config, TEXT("all wave participants downed"));
		return;
	}

	const FOutpostWaveStageDef& Stage = Config->Stages[ActiveWave.StageIndex];

	if (ActiveWave.bWarningPhase)
	{
		ActiveWave.WarningTimer -= DeltaSeconds;
		bStateDirty = true;
		if (ActiveWave.WarningTimer <= 0.f)
		{
			ActiveWave.bWarningPhase = false;
			ExecuteWaveEffects(*Config, Stage.OnStartEffects);
		}
		return;
	}

	// HW1 Nachtrag P5: Fire H7-09 (+ H7-10..13) on the FIRST SALVO fired with Patience by ANY wave participant
	// (no kill required!), broadcasting to all participants on this wave stage.
	if (!ActiveWave.bStageFirstSalvoDialogFired)
	{
		FString RequiredSalvoWeapon;
		bool bStageHasSalvoTrigger = false;
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (!Pair.Value.bConnected) continue;
			for (const FActiveQuestInstance& Inst : Pair.Value.ActiveQuests)
			{
				const FOutpostQuestDef* QDef = Data->FindQuest(Inst.QuestId);
				if (!QDef) continue;
				TArray<int32> Actionable;
				GetCurrentActionableObjectiveIndices(Inst, *QDef, Actionable);
				for (int32 ObjIdx : Actionable)
				{
					const FOutpostQuestObjectiveDef& ObjDef = QDef->Objectives[ObjIdx];
					if (ObjDef.WaveId == ActiveWave.WaveId
						&& ObjDef.WaveStageIndex == ActiveWave.StageIndex
						&& !ObjDef.FirstKillDialogTrigger.IsEmpty())
					{
						bStageHasSalvoTrigger = true;
						RequiredSalvoWeapon = ObjDef.FirstKillRequiredWeaponId;
						break;
					}
				}
				if (bStageHasSalvoTrigger) break;
			}
			if (bStageHasSalvoTrigger) break;
		}
		if (bStageHasSalvoTrigger)
		{
			for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
			{
				const AOutpostCharacter* Char = *It;
				if (!Char || !Char->IsAlive()) continue;
				if (!RequiredSalvoWeapon.IsEmpty() && !Char->Weapon().Id.Equals(RequiredSalvoWeapon, ESearchCase::IgnoreCase))
				{
					continue;
				}
				const FString CharKey = ResolvePlayerKeyForCharacter(Char);
				const FPlayerProgress* CharProg = PlayersByKey.Find(CharKey);
				if (!CharProg || !IsPlayerParticipatingInWave(*CharProg, *Config, *Data, true, false))
				{
					continue;
				}
				const int32 CurMag = Char->GetMagazine();
				if (int32* PrevMag = ActiveWave.LastObservedStageWeaponMagByPlayer.Find(CharKey))
				{
					if (CurMag < *PrevMag)
					{
						FireWaveStageFirstSalvoDialogs(ActiveWave.WaveId, ActiveWave.StageIndex, /*bIncludeFirstSalvoLine=*/true);
						break;
					}
					*PrevMag = CurMag;
				}
				else
				{
					// Stand8 P8: Record baseline magazine count; an already-spent magazine does not count as the first salvo.
					ActiveWave.LastObservedStageWeaponMagByPlayer.Add(CharKey, CurMag);
				}
			}
		}
	}

	// Check alive count, stuck wave enemy rescue/silent despawn (Finding 7) and breach condition at Porter's hall floor.
	int32 AliveWaveEnemies = 0;
	const float BreachRadiusSq = FMath::Square(Config->BreachRadiusCm);
	for (int32 i = ActiveWave.SpawnedEnemies.Num() - 1; i >= 0; --i)
	{
		AOutpostEnemy* Enemy = ActiveWave.SpawnedEnemies[i].Enemy.Get();
		if (!Enemy || !Enemy->IsAlive())
		{
			ActiveWave.SpawnedEnemies.RemoveAtSwap(i);
			continue;
		}
		if (Enemy->GetStuckResetCount() >= 3)
		{
			if (Enemy->GetWaveRescueAttempts() >= 3)
			{
				// Finding 7: After 3 failed rescues, enemy dies silently (counts as cleared for wave, gives no soul/loot/kill).
				Enemy->SilentDespawnStuckWaveEnemy();
				ActiveWave.SpawnedEnemies.RemoveAtSwap(i);
				continue;
			}
			Enemy->AcknowledgeStuckRescue();
			const FName FrontId = ActiveWave.SpawnedEnemies[i].FrontId;
			const FOutpostWaveFrontDef* Front = Config->Fronts.FindByPredicate(
				[FrontId](const FOutpostWaveFrontDef& F) { return F.Id == FrontId; });
			if (Front && !Front->SpawnPoints.IsEmpty())
			{
				const int32 RescueIdx = Enemy->GetWaveRescueAttempts() % Front->SpawnPoints.Num();
				FVector ReinsertLoc = FindFreeSpawnPoint(Front->SpawnPoints[RescueIdx], 220.f, RescueIdx);
				GetWorld()->FindTeleportSpot(Enemy, ReinsertLoc, Enemy->GetActorRotation());
				Enemy->TeleportTo(ReinsertLoc, Enemy->GetActorRotation(), false, true);
			}
		}
		if (FVector::DistSquared(Enemy->GetActorLocation(), Config->BreachPoint) <= BreachRadiusSq)
		{
			ActiveWave.BreachCount++;
			ActiveWave.SpawnedEnemies.RemoveAtSwap(i);
			Enemy->Destroy();
			bStateDirty = true;
			if (ActiveWave.BreachCount >= Config->MaxBreaches)
			{
				FailActiveWave(*Config, TEXT("breach limit reached at Porter hall"));
				return;
			}
			continue;
		}
		AliveWaveEnemies++;
	}

	// Spawn pending enemies along their configured fronts while respecting the concurrent cap and free non-LOS spots.
	const int32 MaxConcurrent = FMath::Max(1, Config->MaxConcurrentEnemies);
	int32 PendingToSpawn = 0;
	for (FWaveSpawnRuntime& Rt : ActiveWave.StageSpawns)
	{
		const int32 Remaining = Rt.TotalToSpawn - Rt.SpawnedSoFar;
		if (Remaining <= 0)
		{
			continue;
		}
		PendingToSpawn += Remaining;
		Rt.NextSpawnTimer -= DeltaSeconds;
		if (Rt.NextSpawnTimer <= 0.f && AliveWaveEnemies < MaxConcurrent)
		{
			Rt.NextSpawnTimer = Rt.Def.SpawnIntervalSeconds;
			const FOutpostWaveFrontDef* Front = Config->Fronts.FindByPredicate(
				[&Rt](const FOutpostWaveFrontDef& F) { return F.Id == Rt.Def.FrontId; });
			if (Front && !Front->SpawnPoints.IsEmpty())
			{
				const FVector BasePt = Front->SpawnPoints[Rt.SpawnedSoFar % Front->SpawnPoints.Num()];
				const FVector SpawnPt = FindFreeSpawnPoint(BasePt, 240.f, Rt.SpawnedSoFar);
				FOutpostQuestEffectDef SpawnEff;
				SpawnEff.Type = EOutpostEffectType::SpawnEnemies;
				SpawnEff.EnemyId = Rt.Def.EnemyId;
				SpawnEff.EnemyTag = Rt.Def.Tag;
				SpawnEff.GoalLocation = Front->GoalPoint;
				SpawnEff.bHasGoalLocation = true;
				if (AOutpostEnemy* Enemy = SpawnQuestEnemy(SpawnEff, SpawnPt))
				{
					ActiveWave.SpawnedEnemies.Add({ Enemy, Front->Id });
					AliveWaveEnemies++;
				}
			}
			Rt.SpawnedSoFar++;
		}
	}

	// Repaired east gun assists automatically on the east front.
	const bool bEastGunActive = !Config->EastGunRepairTag.IsEmpty()
		&& WorldTags.HasTag(FGameplayTag::RequestGameplayTag(FName(*Config->EastGunRepairTag), false));
	if (bEastGunActive && !Config->EastGunFrontId.IsNone())
	{
		ActiveWave.EastGunTimer += DeltaSeconds;
		if (ActiveWave.EastGunTimer >= Config->EastGunKillIntervalSeconds)
		{
			ActiveWave.EastGunTimer = 0.f;
			for (const FWaveEnemyEntry& Entry : ActiveWave.SpawnedEnemies)
			{
				AOutpostEnemy* Enemy = Entry.Enemy.Get();
				if (Enemy && Enemy->IsAlive() && Entry.FrontId == Config->EastGunFrontId)
				{
					Enemy->ApplyHit(0, Enemy->GetMaxHealth() * 0.6f, FVector::ForwardVector, 50.f);
					break;
				}
			}
		}
	}

	bStateDirty = true;

	// Stage complete when all enemies have spawned and been defeated.
	if (PendingToSpawn == 0 && AliveWaveEnemies == 0)
	{
		const int32 FinishedStage = ActiveWave.StageIndex;
		// Snapshot active wave participants BEFORE CompleteWaveStageObjectives completes h7_great_wave so OnWinEffects reaches all winners.
		TArray<FString> StageParticipants;
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (IsPlayerParticipatingInWave(Pair.Value, *Config, *Data, false, false))
			{
				StageParticipants.Add(Pair.Key);
			}
		}
		const bool bWillPause = Stage.bPauseAfterStage && !ShouldSkipWavePause(*Config) && !ActiveWave.bResumedInAttempt;
		const bool bHasNextStage = !bWillPause && Config->Stages.IsValidIndex(FinishedStage + 1);
		const bool bWaveWonNow = !bWillPause && !bHasNextStage;
		if (bWaveWonNow)
		{
			// Mark wave finished BEFORE CompleteWaveStageObjectives so auto-started H8 (breach light) sees ActiveWave.bActive == false!
			ActiveWave.bWon = true;
			ActiveWave.bActive = false;
		}
		ExecuteWaveEffects(*Config, Stage.OnCompleteEffects, &StageParticipants);
		CompleteWaveStageObjectives(ActiveWave.WaveId, FinishedStage);

		if (bWillPause)
		{
			ActiveWave.bWaitingForResume = true;
			UE_LOG(LogTemp, Display, TEXT("outpost.Wave '%s': stage %d complete, waiting for resume_wave"),
				*Config->Id.ToString(), FinishedStage);
		}
		else if (bHasNextStage)
		{
			BeginWaveStage(*Config, FinishedStage + 1);
		}
		else
		{
			SyncCharacterQuestBuffs();
			ExecuteWaveEffects(*Config, Config->OnWinEffects, &StageParticipants);
			UE_LOG(LogTemp, Display, TEXT("outpost.Wave '%s': WON on attempt %d"),
				*Config->Id.ToString(), ActiveWave.AttemptNumber);
		}
	}
}

void UOutpostQuestSubsystem::TickPlayersProximityAndTimers(float DeltaSeconds)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		AOutpostCharacter* Char = *It;
		if (!Char || !Char->IsAlive())
		{
			continue;
		}
		const FString PlayerKey = ResolvePlayerKeyForCharacter(Char);
		if (!PlayersByKey.Contains(PlayerKey))
		{
			RegisterOrRestorePlayer(PlayerKey);
		}
		const FVector PlayerLoc = Char->GetActorLocation();

		TArray<FPlayerProgress*> Party;
		CollectPartyMembers(PlayerKey, Party, &PlayerLoc, OutpostQuestRules::PartyShareProximityRadiusCm);
		const bool bSideSuppressed = IsSideQuestContextSuppressedForPlayer(PlayerKey);

		for (FPlayerProgress* Member : Party)
		{
			for (int32 qIdx = Member->ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
			{
				FActiveQuestInstance& Inst = Member->ActiveQuests[qIdx];
				const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
				if (!Def) continue;
				if (!IsQuestMainCategory(*Def) && bSideSuppressed)
				{
					// Already-active side quests rest completely during wave, nest, or boss (e.g. N2 never auto-decides).
					continue;
				}

				TArray<int32> Actionable;
				GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
				bool bQuestChanged = false;
				bool bQuestRemovedByBranch = false;

				for (int32 ObjIdx : Actionable)
				{
					const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
					FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];

					// Evaluate optional proximity triggers along the route (e.g., light without cable, mural, A1 bulldozer).
					for (const FOutpostProximityTriggerDef& Prox : ObjDef.ProximityTriggers)
					{
						if (ObjProg.FiredProximityTriggers.Contains(Prox.Id))
						{
							continue;
						}
						bool bPrereqsMet = true;
						for (FName ReqTrig : Prox.RequiredTriggers)
						{
							if (!ObjProg.FiredProximityTriggers.Contains(ReqTrig))
							{
								bPrereqsMet = false;
								break;
							}
						}
						if (!bPrereqsMet)
						{
							continue;
						}
						if (!Prox.RequiredZeroLivingTag.IsEmpty()
							&& CountLivingEnemiesWithTag(FName(*Prox.RequiredZeroLivingTag)) > 0)
						{
							continue;
						}
						const FVector ProxLoc = UOutpostQuestData::ResolveLocation(this, Prox.MarkerName, Prox.Location);
						if (FVector::DistSquared(PlayerLoc, ProxLoc) <= FMath::Square(Prox.RadiusCm))
						{
							ObjProg.FiredProximityTriggers.Add(Prox.Id);
							bStateDirty = true;
							const FName WorldKey(*FString::Printf(TEXT("Prox:%s:%s"), *Def->Id.ToString(), *Prox.Id.ToString()));
							if (!ExecutedWorldEffectKeys.Contains(WorldKey))
							{
								ExecutedWorldEffectKeys.Add(WorldKey);
								ExecuteEffects(Prox.Effects, PlayerKey);
							}
						}
					}

					if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.WaveId.IsNone()
						&& !ObjDef.RequiredProximityTriggers.IsEmpty()
						&& !ObjProg.bCompleted
						&& IsDefeatEnemiesObjectiveReadyToComplete(ObjDef, ObjProg))
					{
						CompleteObjective(*Member, Inst, *Def, ObjIdx, true);
						bQuestChanged = true;
					}
					else if (ObjDef.Type == EOutpostObjectiveType::ReachLocation)
					{
						const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						if (FVector::DistSquared(PlayerLoc, TargetLoc) <= FMath::Square(ObjDef.RadiusCm))
						{
							ObjProg.Count = 1;
							CompleteObjective(*Member, Inst, *Def, ObjIdx, true);
							bQuestChanged = true;
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice && Member->PlayerKey == PlayerKey)
					{
						for (const FOutpostQuestBranchDef& Branch : ObjDef.Branches)
						{
							if (!Branch.Kind.Equals(TEXT("reach_location"), ESearchCase::IgnoreCase))
							{
								continue;
							}
							const FVector BranchLoc = UOutpostQuestData::ResolveLocation(this, Branch.MarkerName, Branch.Location);
							if (FVector::DistSquared(PlayerLoc, BranchLoc) <= FMath::Square(Branch.RadiusCm))
							{
								CompleteBranchChoiceForParty(PlayerKey, Def->Id, ObjIdx, Branch);
								bQuestChanged = false;
								bQuestRemovedByBranch = true;
								break;
							}
						}
						if (bQuestRemovedByBranch)
						{
							break;
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::SurviveTime && Member->PlayerKey == PlayerKey)
					{
						const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						const bool bInArea = ObjDef.RadiusCm <= 0.f
							|| FVector::DistSquared(PlayerLoc, TargetLoc) <= FMath::Square(ObjDef.RadiusCm);
						if (bInArea)
						{
							ObjProg.ElapsedSeconds += DeltaSeconds;
							ObjProg.Count = FMath::FloorToInt(ObjProg.ElapsedSeconds);
							bStateDirty = true;
							if (ObjProg.ElapsedSeconds >= ObjDef.DurationSeconds)
							{
								// Sync completion to all party members on the same objective.
								for (FPlayerProgress* Ally : Party)
								{
									for (int32 aqIdx = Ally->ActiveQuests.Num() - 1; aqIdx >= 0; --aqIdx)
									{
										if (Ally->ActiveQuests[aqIdx].QuestId == Def->Id)
										{
											Ally->ActiveQuests[aqIdx].Objectives[ObjIdx].ElapsedSeconds = ObjDef.DurationSeconds;
											CompleteObjective(*Ally, Ally->ActiveQuests[aqIdx], *Def, ObjIdx, true);
											TryCompleteQuest(*Ally, aqIdx, true);
											break;
										}
									}
								}
								bQuestChanged = false; // Already handled in loop above
								break;
							}
						}
					}
				}

				if (bQuestRemovedByBranch)
				{
					break;
				}
				if (bQuestChanged)
				{
					TryCompleteQuest(*Member, qIdx, true);
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::TickBossHealthTriggers()
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	struct FPendingHealthTrigger
	{
		TArray<FOutpostQuestEffectDef> Effects;
		FString PlayerKey;
	};
	TArray<FPendingHealthTrigger> PendingEffects;

	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Progress = Pair.Value;
		for (FActiveQuestInstance& Inst : Progress.ActiveQuests)
		{
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				if (ObjDef.HealthTriggers.IsEmpty() || ObjDef.EnemyTag.IsEmpty())
				{
					continue;
				}
				const FName WantedTag(*ObjDef.EnemyTag);
				for (const TWeakObjectPtr<AOutpostEnemy>& WeakEnemy : ManagedQuestEnemies)
				{
					const AOutpostEnemy* Enemy = WeakEnemy.Get();
					if (!Enemy || !Enemy->IsAlive() || Enemy->GetQuestEnemyTag() != WantedTag)
					{
						continue;
					}
					const float Frac = Enemy->GetHealthFraction();
					for (int32 h = 0; h < ObjDef.HealthTriggers.Num(); ++h)
					{
						if (!Inst.Objectives[ObjIdx].FiredHealthTriggers.Contains(h)
							&& Frac <= ObjDef.HealthTriggers[h].Fraction)
						{
							Inst.Objectives[ObjIdx].FiredHealthTriggers.Add(h);
							const FName WorldKey(*FString::Printf(TEXT("HP:%s:%s:%d"), *Def->Id.ToString(), *ObjDef.Id.ToString(), h));
							if (!ExecutedWorldEffectKeys.Contains(WorldKey))
							{
								ExecutedWorldEffectKeys.Add(WorldKey);
								PendingEffects.Add({ ObjDef.HealthTriggers[h].Effects, Progress.PlayerKey });
							}
						}
					}
				}
			}
		}
	}

	// Execute collected effects strictly after iterating ManagedQuestEnemies so spawning adds never invalidates the loop.
	for (const FPendingHealthTrigger& Pending : PendingEffects)
	{
		ExecuteEffects(Pending.Effects, Pending.PlayerKey);
	}
}

void UOutpostQuestSubsystem::TickEncounterRespawns(float DeltaSeconds)
{
	EncounterRespawnTimer += DeltaSeconds;
	if (EncounterRespawnTimer < 1.0f)
	{
		return;
	}
	EncounterRespawnTimer = 0.f;

	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	TSet<FName> RespawnedObjectiveKeys;
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		const AOutpostCharacter* Char = *It;
		if (!Char || !Char->IsAlive())
		{
			continue;
		}
		const FString PlayerKey = ResolvePlayerKeyForCharacter(Char);
		const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
		if (!Progress)
		{
			continue;
		}
		const FVector PlayerLoc = Char->GetActorLocation();

		for (const FActiveQuestInstance& Inst : Progress->ActiveQuests)
		{
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def) continue;
			if (!IsQuestMainCategory(*Def) && IsSideQuestContextSuppressedForPlayer(PlayerKey))
			{
				continue;
			}
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			for (int32 ObjIdx : Actionable)
			{
				const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
				if (IsObjectiveStartDeferredByDialog(PlayerKey, ObjDef))
				{
					continue;
				}
				if (ObjDef.Type != EOutpostObjectiveType::DefeatEnemies
					&& (ObjDef.Type != EOutpostObjectiveType::SurviveTime || ObjDef.EncounterSpawns.IsEmpty()))
				{
					continue;
				}
				const FName ObjUniqueKey(*FString::Printf(TEXT("%s:%s"), *Def->Id.ToString(), *ObjDef.Id.ToString()));
				if (RespawnedObjectiveKeys.Contains(ObjUniqueKey))
				{
					continue;
				}

				if (!ObjDef.WaveId.IsNone())
				{
					if (!ActiveWave.bActive)
					{
						if (const FOutpostWaveConfigDef* WaveCfg = Data->FindWave(ObjDef.WaveId))
						{
							if (FVector::DistSquared(PlayerLoc, WaveCfg->BreachPoint) <= FMath::Square(WaveCfg->WaveAreaRadiusCm))
							{
								const int32 StartStage = (ObjDef.WaveStageIndex >= 2 || ShouldSkipWavePause(*WaveCfg)) ? 2 : 0;
								StartWave(ObjDef.WaveId, StartStage);
								RespawnedObjectiveKeys.Add(ObjUniqueKey);
							}
						}
					}
				}
				else if (!ObjDef.EncounterSpawns.IsEmpty())
				{
					const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
					const float TriggerRadius = FMath::Max(ObjDef.RadiusCm, 2600.f);
					if (FVector::DistSquared(PlayerLoc, TargetLoc) <= FMath::Square(TriggerRadius))
					{
						const bool bNeedsMoreKills = (ObjDef.Type != EOutpostObjectiveType::DefeatEnemies)
							|| (Inst.Objectives[ObjIdx].Count < ObjDef.RequiredCount);
						if (CountLivingEnemiesForObjective(ObjDef) == 0)
						{
							if (bNeedsMoreKills)
							{
								EnsureEncounterSpawnsForObjective(ObjDef, PlayerKey, Def->Id);
								RespawnedObjectiveKeys.Add(ObjUniqueKey);
							}
						}
						else
						{
							// Review b69f198 Finding 12: mandatory enemies stuck behind static collision MUST be relocated to a verified spot!
							RescueUnreachableObjectiveEnemies(ObjDef, PlayerLoc, TargetLoc);
						}
					}
				}
				else if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies)
				{
					const FVector TargetLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
					const float TriggerRadius = FMath::Max(ObjDef.RadiusCm, 2600.f);
					if (FVector::DistSquared(PlayerLoc, TargetLoc) <= FMath::Square(TriggerRadius))
					{
						RescueUnreachableObjectiveEnemies(ObjDef, PlayerLoc, TargetLoc);
					}
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::RescueUnreachableObjectiveEnemies(const FOutpostQuestObjectiveDef& ObjDef, const FVector& PlayerLoc, const FVector& TargetLoc)
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	FString EffectiveTag = ObjDef.EnemyTag;
	if (EffectiveTag.IsEmpty() && !ObjDef.EncounterSpawns.IsEmpty())
	{
		EffectiveTag = ObjDef.EncounterSpawns[0].EnemyTag;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const FCollisionShape EnemyCapsule = FCollisionShape::MakeCapsule(44.f, 58.f);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(OutpostQuestEnemyReachCheck), false);

	int32 RelocateIdx = 0;
	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy || !Enemy->IsAlive())
		{
			continue;
		}
		const bool bTagMatch = (!EffectiveTag.IsEmpty() && Enemy->GetQuestEnemyTag() == FName(*EffectiveTag))
			|| (!ObjDef.RequiredClearEnemyTag.IsEmpty() && Enemy->GetQuestEnemyTag() == FName(*ObjDef.RequiredClearEnemyTag));
		const bool bIdMatch = EffectiveTag.IsEmpty()
			&& (ObjDef.EnemyId.IsEmpty() || Enemy->Def().Id.Equals(ObjDef.EnemyId, ESearchCase::IgnoreCase));
		if (!bTagMatch && !bIdMatch)
		{
			continue;
		}

		// Review a736475 Finding 2: exclude ceiling-hanging and crashing bosses (e.g. Brood Mother at ~1020 cm ceiling height)
		// from ground NavMesh rescue so they are never yanked down to the ground target marker.
		if (const UOutpostBossComponent* BossComp = Enemy->GetBossComponent(); BossComp && BossComp->IsActiveBoss())
		{
			const FOutpostBossDef* BossDef = BossComp->GetBossDef();
			const bool bCeilingBoss = (BossComp->GetBossKind() == EOutpostBossKind::BroodMother)
				|| (BossDef && BossDef->CeilingAnchorZ > BossDef->FloorZ + 300.f);
			if (bCeilingBoss || BossComp->IsFallingToDeath() || BossComp->GetBossAction() == EOutpostBossAction::CeilingFall)
			{
				continue;
			}
		}
		if (Enemy->GetQuestEnemyTag() == FName(TEXT("Enemy.Boss.BroodMother"))
			&& Enemy->GetActorLocation().Z > TargetLoc.Z + 300.f)
		{
			continue;
		}

		const FVector EnemyLoc = Enemy->GetActorLocation();
		const FVector ProbeCenter = EnemyLoc + FVector(0.f, 0.f, 62.f);
		FCollisionQueryParams SelfParams = QueryParams;
		SelfParams.AddIgnoredActor(Enemy);

		const bool bEmbeddedInWorldStatic = World->OverlapBlockingTestByChannel(ProbeCenter, FQuat::Identity, ECC_WorldStatic, EnemyCapsule, SelfParams);
		// HW1 Nachtrag P2: ALWAYS recover mandatory enemies that fell too low OR got stuck >= 3 times.
		const bool bFallenTooLow = (EnemyLoc.Z < TargetLoc.Z - 350.f);
		const bool bRepeatedlyStuck = (Enemy->GetStuckResetCount() >= 3);
		bool bOffNavOrUnreachable = false;
		if (NavSys && FMath::Abs(PlayerLoc.Z - EnemyLoc.Z) < 1200.f)
		{
			FNavLocation NavProj;
			const bool bOnNav = NavSys->ProjectPointToNavigation(EnemyLoc, NavProj, FVector(220.f, 220.f, 260.f));
			if (!bOnNav)
			{
				bOffNavOrUnreachable = true;
			}
			else if (Enemy->GetStuckResetCount() >= 2)
			{
				if (UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, PlayerLoc, NavProj.Location))
				{
					bOffNavOrUnreachable = !Path->IsValid() || Path->IsPartial();
				}
			}
		}

		if (bEmbeddedInWorldStatic || bFallenTooLow || bRepeatedlyStuck || bOffNavOrUnreachable)
		{
			const FVector SafeBase = TargetLoc;
			FVector SafeSpot = FindFreeSpawnPoint(SafeBase, 420.f, RelocateIdx++);
			const bool bHasSpot = World->FindTeleportSpot(Enemy, SafeSpot, Enemy->GetActorRotation());
			if (!bHasSpot)
			{
				SafeSpot = SafeBase + FVector(0.f, 0.f, 92.f);
			}
			Enemy->SetActorLocation(SafeSpot, false, nullptr, ETeleportType::TeleportPhysics);
			Enemy->SetHomeLocation(SafeSpot);
			Enemy->ResetStuckTrackingAfterRelocation();
			UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: relocated unreachable mandatory enemy '%s' (embedded=%d, low=%d, stuck=%d, offNav=%d) to (%.0f,%.0f,%.0f)"),
				*Enemy->GetQuestEnemyTag().ToString(), bEmbeddedInWorldStatic ? 1 : 0, bFallenTooLow ? 1 : 0,
				bRepeatedlyStuck ? 1 : 0, bOffNavOrUnreachable ? 1 : 0,
				SafeSpot.X, SafeSpot.Y, SafeSpot.Z);
		}
	}
}

bool UOutpostQuestSubsystem::ResetBossEncounterForArena(FName BossQuestTag, const FVector& ArenaCenter, bool bDestroyBossActor)
{
	UWorld* World = GetWorld();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!World || !IsServerWorld() || !Data || !Data->IsLoaded())
	{
		return false;
	}

	bool bResetAny = false;
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		for (int32 ObjIdx = 0; ObjIdx < Def.Objectives.Num(); ++ObjIdx)
		{
			const FOutpostQuestObjectiveDef& ObjDef = Def.Objectives[ObjIdx];
			if (ObjDef.Type != EOutpostObjectiveType::DefeatEnemies
				|| ObjDef.RequiredCount != 1
				|| ObjDef.EncounterSpawns.IsEmpty()
				|| ObjDef.EnemyTag.IsEmpty())
			{
				continue;
			}

			const FName ObjBossTag(*ObjDef.EnemyTag);
			const bool bMatchesTag = !BossQuestTag.IsNone() && ObjBossTag == BossQuestTag;
			const bool bMatchesArena = BossQuestTag.IsNone() && !ArenaCenter.IsNearlyZero()
				&& FVector::DistSquared(UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location), ArenaCenter) <= FMath::Square(3500.f);
			if (!bMatchesTag && !bMatchesArena)
			{
				continue;
			}

			// Victory lock (HW1 Nachtrag P3): never reset a boss encounter once the boss died, entered CeilingFall, or is victory-locked.
			bool bAnyVictoryLockedOrDead = false;
			for (TActorIterator<AOutpostEnemy> VIt(World); VIt; ++VIt)
			{
				if (VIt->GetQuestEnemyTag() == ObjBossTag)
				{
					const UOutpostBossComponent* BossComp = VIt->GetBossComponent();
					if (!VIt->IsAlive() || (BossComp && (BossComp->IsFallingToDeath() || BossComp->IsVictoryLocked())))
					{
						bAnyVictoryLockedOrDead = true;
						break;
					}
				}
			}
			if (bAnyVictoryLockedOrDead)
			{
				continue;
			}

			// Collect helper/add/egg tags belonging strictly to this boss arena.
			TSet<FName> TagsToClear;
			if (bDestroyBossActor)
			{
				TagsToClear.Add(ObjBossTag);
			}
			for (const FOutpostQuestEffectDef& Sp : ObjDef.EncounterSpawns)
			{
				if (!Sp.EnemyTag.IsEmpty() && (bDestroyBossActor || FName(*Sp.EnemyTag) != ObjBossTag))
				{
					TagsToClear.Add(FName(*Sp.EnemyTag));
				}
			}
			for (const FOutpostHealthTriggerDef& Ht : ObjDef.HealthTriggers)
			{
				for (const FOutpostQuestEffectDef& E : Ht.Effects)
				{
					if (E.Type == EOutpostEffectType::SpawnEnemies && !E.EnemyTag.IsEmpty()
						&& (bDestroyBossActor || FName(*E.EnemyTag) != ObjBossTag))
					{
						TagsToClear.Add(FName(*E.EnemyTag));
					}
				}
			}
			if (ObjBossTag == FName(TEXT("Enemy.Miniboss.Porter")))
			{
				TagsToClear.Add(FName(TEXT("Enemy.Miniboss.PorterAdd")));
				TagsToClear.Add(FName(TEXT("Enemy.H2.PorterAdds")));
			}
			else if (ObjBossTag == FName(TEXT("Enemy.Boss.BroodMother")))
			{
				TagsToClear.Add(FName(TEXT("Enemy.Boss.BroodEgg")));
				TagsToClear.Add(FName(TEXT("Enemy.Boss.BroodHatchling")));
				TagsToClear.Add(FName(TEXT("Enemy.Boss.Broodlings")));
			}

			for (TActorIterator<AOutpostEnemy> EIt(World); EIt; ++EIt)
			{
				if (TagsToClear.Contains(EIt->GetQuestEnemyTag()))
				{
					EIt->Destroy();
				}
			}

			for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
			{
				for (FActiveQuestInstance& Inst : Pair.Value.ActiveQuests)
				{
					if (Inst.QuestId == Def.Id && Inst.Objectives.IsValidIndex(ObjIdx))
					{
						Inst.Objectives[ObjIdx].FiredHealthTriggers.Reset();
					}
				}
			}
			for (int32 h = 0; h < ObjDef.HealthTriggers.Num(); ++h)
			{
				ExecutedWorldEffectKeys.Remove(FName(*FString::Printf(TEXT("HP:%s:%s:%d"),
					*Def.Id.ToString(), *ObjDef.Id.ToString(), h)));
			}
			for (FName ResetEv : ObjDef.ResetCoreEventsOnWipe)
			{
				ResetCoreWorldEvent(ResetEv);
			}
			bStateDirty = true;
			bResetAny = true;
			UE_LOG(LogTemp, Display, TEXT("outpost.Quest: reset boss encounter '%s.%s' for arena wipe (destroyBoss=%d)"),
				*Def.Id.ToString(), *ObjDef.Id.ToString(), bDestroyBossActor ? 1 : 0);
		}
	}
	return bResetAny;
}

void UOutpostQuestSubsystem::ResetBossEncountersOnWipe()
{
	UWorld* World = GetWorld();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!World || !IsServerWorld() || !Data || !Data->IsLoaded())
	{
		return;
	}

	// Paper walkthrough / I6b rule: if solo (or all participants on an active boss/miniboss objective) are downed,
	// reset the boss encounter cleanly (destroy wounded boss + adds and clear health-trigger locks) WITHOUT losing quest progress.
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		for (int32 ObjIdx = 0; ObjIdx < Def.Objectives.Num(); ++ObjIdx)
		{
			const FOutpostQuestObjectiveDef& ObjDef = Def.Objectives[ObjIdx];
			if (ObjDef.Type != EOutpostObjectiveType::DefeatEnemies
				|| ObjDef.RequiredCount != 1
				|| ObjDef.EncounterSpawns.IsEmpty()
				|| ObjDef.EnemyTag.IsEmpty())
			{
				continue;
			}

			int32 ActiveParticipants = 0;
			int32 LivingParticipants = 0;
			for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
			{
				const AOutpostCharacter* Char = *It;
				if (!Char) continue;
				const FString Key = ResolvePlayerKeyForCharacter(Char);
				if (FPlayerProgress* Prog = PlayersByKey.Find(Key))
				{
					for (FActiveQuestInstance& Inst : Prog->ActiveQuests)
					{
						if (Inst.QuestId != Def.Id) continue;
						TArray<int32> Actionable;
						GetCurrentActionableObjectiveIndices(Inst, Def, Actionable);
						if (Actionable.Contains(ObjIdx))
						{
							ActiveParticipants++;
							if (Char->IsAlive())
							{
								LivingParticipants++;
							}
						}
					}
				}
			}

			if (ActiveParticipants > 0 && LivingParticipants == 0 && CountLivingEnemiesForObjective(ObjDef) > 0)
			{
				ResetBossEncounterForArena(FName(*ObjDef.EnemyTag),
					UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location),
					/*bDestroyBossActor=*/true);
			}
		}
	}
}

void UOutpostQuestSubsystem::TickCleanupDeadQuestEnemies()
{
	for (int32 i = ManagedQuestEnemies.Num() - 1; i >= 0; --i)
	{
		AOutpostEnemy* Enemy = ManagedQuestEnemies[i].Get();
		if (!Enemy)
		{
			ManagedQuestEnemies.RemoveAtSwap(i);
			continue;
		}
		if (Enemy->IsStateDead() && Enemy->IsReusable())
		{
			Enemy->Destroy();
			ManagedQuestEnemies.RemoveAtSwap(i);
		}
	}
}

void UOutpostQuestSubsystem::TickAmbientCallouts(float DeltaSeconds)
{
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	if (!Dialog)
	{
		return;
	}

	bool bAnyLivingPlayer = false;
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		const AOutpostCharacter* Char = *It;
		if (!Char || !Char->IsAlive())
		{
			continue;
		}
		bAnyLivingPlayer = true;
		if (Char->GetHealth() <= 35.f)
		{
			Dialog->TriggerDialog(TEXT("Dialog.Callout.LowHealth"));
			break;
		}
	}

	if (bAnyLivingPlayer && !ActiveWave.bActive && !Dialog->HasActiveSubtitle())
	{
		QuietMomentSeconds += DeltaSeconds;
		if (QuietMomentSeconds >= 45.f)
		{
			Dialog->TriggerDialog(TEXT("Dialog.Callout.Quiet"));
			QuietMomentSeconds = 0.f;
		}
	}
	else
	{
		QuietMomentSeconds = 0.f;
	}
}

void UOutpostQuestSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!IsServerWorld())
	{
		return;
	}
	const float Dt = FMath::Clamp(DeltaTime, 0.f, 0.25f);

	// Pause solo progression, wave timers, playtime and ending presentation while in Main Menu (servers keep running).
	if (IsSoloMainMenuActive())
	{
		if (!bPausedForSoloMainMenu)
		{
			bPausedForSoloMainMenu = true;
			bStateDirty = true;
			SyncReplicatedState();
		}
		return;
	}
	if (bPausedForSoloMainMenu || !PendingMenuStartPlayers.IsEmpty())
	{
		bPausedForSoloMainMenu = false;
		const TArray<TPair<FString, int32>> Queued = MoveTemp(PendingMenuStartPlayers);
		PendingMenuStartPlayers.Reset();
		// Review 28441c8 Finding 1: restore quest progress & unlock Patience FIRST, then load deferred solo inventory!
		for (const TPair<FString, int32>& Entry : Queued)
		{
			RegisterOrRestorePlayer(Entry.Key, Entry.Value);
		}
		SyncCharacterQuestBuffs();
		if (UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Standalone)
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get())
				{
					if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(PC))
					{
						if (UOutpostInventoryComponent* Inv = PS->GetInventory(); Inv && Inv->GetEquippedItems().IsEmpty())
						{
							Inv->InitializeLoadout(TEXT("local"), true);
						}
					}
				}
			}
			SyncCharacterQuestBuffs();
		}
		bStateDirty = true;
		SyncReplicatedState();
	}

	// Finding 1 safety fallback: apply deferred world state as soon as arena gates exist.
	if (bPendingWorldStateApply && AOutpostGate::FindGate(GetWorld(), TEXT("sperre_osttor")) != nullptr)
	{
		OnArenaGatesReady();
	}

	// Track per-player playtime until campaign ending is reached.
	// Review 28441c8 Finding 1: bind title card strictly to confirmed H9-14 completion; reset stall timer whenever
	// dialog lines advance; on 90s genuine stall, first recover dialog from the stalled line; only activate ending
	// fallback if recovery itself fails or stalls again so nobody ever gets stuck.
	UOutpostDialogSubsystem* DialogSubForEnding = UOutpostDialogSubsystem::Find(this);
	for (TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		FPlayerProgress& Prog = Pair.Value;
		if (!Prog.bConnected || Prog.bCampaignEnded)
		{
			continue;
		}
		Prog.PlaytimeSeconds += Dt;
		if (Prog.bPendingEnding)
		{
			if (DialogSubForEnding && !Prog.PendingEndingWaitLineId.IsNone()
				&& DialogSubForEnding->HasLineFinishedForPlayer(Prog.PlayerKey, Prog.PendingEndingWaitLineId))
			{
				ActivateEndingForPlayer(Prog, Prog.PendingEndingId, Prog.EndingTitleEn, Prog.EndingTitleDe);
				bStateDirty = true;
				if (ShouldAutoPersistForPlayer(Prog.PlayerKey))
				{
					SavePlayerProgressToSaveSubsystem(Prog.PlayerKey);
				}
				continue;
			}

			FName CurrentActiveLineId = NAME_None;
			if (DialogSubForEnding)
			{
				FOutpostDialogConversationSnapshot ConvSnap;
				DialogSubForEnding->GetConversationSnapshotForPlayer(Prog.PlayerKey, ConvSnap);
				CurrentActiveLineId = ConvSnap.ActiveLine.LineId;
				if (!CurrentActiveLineId.IsNone() && CurrentActiveLineId != Prog.PendingEndingLastActiveLineId)
				{
					Prog.PendingEndingLastActiveLineId = CurrentActiveLineId;
					Prog.PendingEndingElapsedSeconds = 0.f;
				}
			}

			Prog.PendingEndingElapsedSeconds += Dt;
			constexpr float ClosingDialogStallTimeoutSeconds = 90.0f;
			constexpr int32 MaxClosingDialogRecoveryAttempts = 2;
			if (Prog.PendingEndingElapsedSeconds >= ClosingDialogStallTimeoutSeconds)
			{
				if (Prog.PendingEndingRecoveryAttempts < MaxClosingDialogRecoveryAttempts)
				{
					Prog.PendingEndingRecoveryAttempts++;
					Prog.PendingEndingElapsedSeconds = 0.f;

					FName ResumeLineId = CurrentActiveLineId;
					bool bStartAfter = false;
					if (ResumeLineId.IsNone() && DialogSubForEnding)
					{
						TArray<FOutpostDialogLineDef> Queued;
						DialogSubForEnding->GetPendingQueueForPlayer(Prog.PlayerKey, Queued);
						if (!Queued.IsEmpty())
						{
							ResumeLineId = Queued[0].Id;
						}
					}
					if (ResumeLineId.IsNone() && !Prog.PendingEndingLastFinishedLineId.IsNone())
					{
						ResumeLineId = Prog.PendingEndingLastFinishedLineId;
						bStartAfter = true;
					}
					if (ResumeLineId.IsNone())
					{
						ResumeLineId = Prog.PendingEndingLastActiveLineId;
					}

					const FString ClosingTrigger = FindClosingDialogTriggerForPlayer(Prog);
					const FString TriggerOrFallback = !ClosingTrigger.IsEmpty()
						? ClosingTrigger
						: Prog.PendingEndingWaitLineId.ToString();

					const bool bRecovered = DialogSubForEnding
						&& !TriggerOrFallback.IsEmpty()
						&& DialogSubForEnding->RestartDialogFromLineForPlayer(
							Prog.PlayerKey, TriggerOrFallback, ResumeLineId, bStartAfter);

					if (bRecovered)
					{
						FOutpostDialogConversationSnapshot PostRecoverSnap;
						DialogSubForEnding->GetConversationSnapshotForPlayer(Prog.PlayerKey, PostRecoverSnap);
						Prog.PendingEndingLastActiveLineId = PostRecoverSnap.ActiveLine.LineId;
						UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] closing dialog stalled for 90s; recovery %d/%d restarted '%s' from '%s'"),
							*RedactPlayerKeyForLog(Prog.PlayerKey), Prog.PendingEndingRecoveryAttempts, MaxClosingDialogRecoveryAttempts,
							*TriggerOrFallback, *Prog.PendingEndingLastActiveLineId.ToString());
					}
					else if (Prog.PendingEndingRecoveryAttempts >= MaxClosingDialogRecoveryAttempts)
					{
						UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] closing dialog recovery failed %d/%d ('%s', waitLine='%s'); activating last-resort ending fallback"),
							*RedactPlayerKeyForLog(Prog.PlayerKey), Prog.PendingEndingRecoveryAttempts, MaxClosingDialogRecoveryAttempts,
							*TriggerOrFallback, *Prog.PendingEndingWaitLineId.ToString());
						ActivateEndingForPlayer(Prog, Prog.PendingEndingId, Prog.EndingTitleEn, Prog.EndingTitleDe);
						bStateDirty = true;
						if (ShouldAutoPersistForPlayer(Prog.PlayerKey))
						{
							SavePlayerProgressToSaveSubsystem(Prog.PlayerKey);
						}
					}
					else
					{
						UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] closing dialog recovery %d/%d failed ('%s', waitLine='%s'); retrying before fallback"),
							*RedactPlayerKeyForLog(Prog.PlayerKey), Prog.PendingEndingRecoveryAttempts, MaxClosingDialogRecoveryAttempts,
							*TriggerOrFallback, *Prog.PendingEndingWaitLineId.ToString());
					}
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("outpost.Quest: [%s] closing dialog still stalled 90s after %d failed recoveries (waitLine='%s'); activating last-resort ending fallback"),
						*RedactPlayerKeyForLog(Prog.PlayerKey), Prog.PendingEndingRecoveryAttempts, *Prog.PendingEndingWaitLineId.ToString());
					ActivateEndingForPlayer(Prog, Prog.PendingEndingId, Prog.EndingTitleEn, Prog.EndingTitleDe);
					bStateDirty = true;
					if (ShouldAutoPersistForPlayer(Prog.PlayerKey))
					{
						SavePlayerProgressToSaveSubsystem(Prog.PlayerKey);
					}
				}
			}
		}
	}

	// I6a safety: if any player in a SafeConversation dies OR walks away (> 12 m), cleanly terminate it so nothing hangs.
	if (UOutpostDialogSubsystem* DialogSub = UOutpostDialogSubsystem::Find(this))
	{
		constexpr float WalkAwayDistanceCm = 1200.f;
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			const AOutpostCharacter* Char = *It;
			if (!Char) continue;
			const FString Key = ResolvePlayerKeyForCharacter(Char);
			if (!DialogSub->IsPlayerInSafeConversation(Key))
			{
				continue;
			}
			if (!Char->IsAlive())
			{
				DialogSub->EndConversationCleanlyForPlayer(Key, FName(TEXT("player_dead")));
			}
			else
			{
				FVector ConvOrigin = FVector::ZeroVector;
				if (DialogSub->GetSafeConversationOrigin(Key, ConvOrigin)
					&& FVector::DistSquared(Char->GetActorLocation(), ConvOrigin) > FMath::Square(WalkAwayDistanceCm))
				{
					DialogSub->EndConversationCleanlyForPlayer(Key, FName(TEXT("walked_away")));
				}
			}
		}
	}

	// HW1 P11: throttle boss-wipe scan to at most 4x per second (0.25 s).
	BossWipeCheckTimer += Dt;
	if (BossWipeCheckTimer >= 0.25f)
	{
		BossWipeCheckTimer = 0.f;
		BossWipeScanCount++;
		ResetBossEncountersOnWipe();
	}
	ProcessPendingItemGrants();
	TickDeferredObjectiveStarts();

	// KO1-1 & KO1-N4: Expire pending party invites and decline cooldowns.
	if (!PartyInviteCooldowns.IsEmpty())
	{
		for (int32 i = PartyInviteCooldowns.Num() - 1; i >= 0; --i)
		{
			PartyInviteCooldowns[i].RemainingSeconds -= Dt;
			if (PartyInviteCooldowns[i].RemainingSeconds <= 0.f)
			{
				PartyInviteCooldowns.RemoveAt(i);
			}
		}
	}
	if (!PendingPartyInvites.IsEmpty())
	{
		const int32 BeforeCount = PendingPartyInvites.Num();
		for (int32 i = PendingPartyInvites.Num() - 1; i >= 0; --i)
		{
			PendingPartyInvites[i].RemainingSeconds -= Dt;
			if (PendingPartyInvites[i].RemainingSeconds <= 0.f)
			{
				PendingPartyInvites.RemoveAt(i);
			}
		}
		if (PendingPartyInvites.Num() != BeforeCount)
		{
			bStateDirty = true;
		}
	}
	if (!PartiesById.IsEmpty() || !PendingPartyInvites.IsEmpty())
	{
		PartyHudRefreshTimer += Dt;
		if (PartyHudRefreshTimer >= 0.25f)
		{
			PartyHudRefreshTimer = 0.f;
			// KO1-N8: Only mark dirty when party member HP/state or invite countdown seconds ACTUALLY changed.
			if (CheckPartyOrInviteVisualChanged())
			{
				bStateDirty = true;
			}
		}
	}
	else
	{
		LastPartyMemberVisualHashByKey.Reset();
		LastPendingInviteSecondByTarget.Reset();
	}
	TickPlayersProximityAndTimers(Dt);
	TickSideQuestSightingOffers(Dt);
	TickShootingRanges(Dt);
	TickEncounterRespawns(Dt);
	TickBossHealthTriggers();
	TickWave(Dt);
	TickCleanupDeadQuestEnemies();
	TickAmbientCallouts(Dt);
	SyncCharacterQuestBuffs();

	if (bStateDirty)
	{
		SyncReplicatedState();
	}
}

FName UOutpostQuestSubsystem::CanonicalizeEntryId(FName RawEntryId) const
{
	if (RawEntryId.IsNone())
	{
		return NAME_None;
	}
	if (const UOutpostQuestData* Data = UOutpostQuestData::Find(this); Data && Data->IsLoaded())
	{
		if (const FOutpostQuestDef* Quest = Data->FindQuest(RawEntryId))
		{
			return UOutpostQuestData::GetEntryIdForQuest(*Quest);
		}
	}
	return RawEntryId;
}

bool UOutpostQuestSubsystem::IsEntryMainQuest(FName EntryId) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded() || EntryId.IsNone())
	{
		return false;
	}
	if (const FOutpostQuestGroupDef* Group = Data->FindGroup(EntryId))
	{
		return Group->Category.IsEmpty() || Group->Category.Equals(TEXT("main"), ESearchCase::IgnoreCase);
	}
	if (const FOutpostQuestDef* Quest = Data->FindQuest(EntryId))
	{
		return Quest->Category.IsEmpty() || Quest->Category.Equals(TEXT("main"), ESearchCase::IgnoreCase);
	}
	return false;
}

bool UOutpostQuestSubsystem::IsEntryActiveForPlayer(const FPlayerProgress& Progress, FName EntryId) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded() || EntryId.IsNone())
	{
		return false;
	}
	if (const FOutpostQuestGroupDef* Group = Data->FindGroup(EntryId))
	{
		for (FName MemberId : Group->MemberQuestIds)
		{
			if (Progress.ActiveQuests.ContainsByPredicate([MemberId](const FActiveQuestInstance& I) { return I.QuestId == MemberId; }))
			{
				return true;
			}
		}
		return false;
	}
	return Progress.ActiveQuests.ContainsByPredicate([EntryId](const FActiveQuestInstance& I) { return I.QuestId == EntryId; });
}

void UOutpostQuestSubsystem::PruneAndAutoTrack(FPlayerProgress& Progress, bool bAutoTrackMain)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	// Remove entries that are no longer active, canonicalize grouped member IDs to their GroupId, and deduplicate.
	TArray<FName> Cleaned;
	for (FName RawId : Progress.TrackedEntryIds)
	{
		const FName Id = CanonicalizeEntryId(RawId);
		if (!Id.IsNone() && IsEntryActiveForPlayer(Progress, Id) && !Cleaned.Contains(Id))
		{
			Cleaned.Add(Id);
		}
	}
	if (Cleaned.Num() > OutpostQuestRules::MaxTrackedQuests)
	{
		Cleaned.SetNum(OutpostQuestRules::MaxTrackedQuests);
	}
	Progress.TrackedEntryIds = MoveTemp(Cleaned);

	if (bAutoTrackMain)
	{
		auto IsMainFn = [this](FName Id) { return IsEntryMainQuest(Id); };
		for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
		{
			if (const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId))
			{
				const FName EntryId = UOutpostQuestData::GetEntryIdForQuest(*Def);
				if (IsEntryMainQuest(EntryId) && !Progress.TrackedEntryIds.Contains(EntryId))
				{
					OutpostQuestRules::ApplyTrackRequest(Progress.TrackedEntryIds, EntryId, true, IsMainFn);
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::NotifyQuestbookChangedForPlayer(const FString& PlayerKey)
{
	if (!PlayerKey.IsEmpty())
	{
		QuestbookChangedEvent.Broadcast(PlayerKey);
	}
}

void UOutpostQuestSubsystem::BuildStepFromObjective(
	const FOutpostQuestDef& Def,
	const FActiveQuestInstance* ActiveInst,
	int32 ObjIdx,
	const TArray<int32>& ActionableIndices,
	FOutpostQuestBookStep& OutStep) const
{
	const FOutpostQuestObjectiveDef& ObjDef = Def.Objectives[ObjIdx];
	OutStep = FOutpostQuestBookStep();
	OutStep.QuestId = Def.Id;
	OutStep.StepId = ObjDef.Id;
	OutStep.LabelEn = ObjDef.LabelEn;
	OutStep.LabelDe = ObjDef.LabelDe;
	OutStep.AlternativeHintEn = ObjDef.AlternativeHintEn;
	OutStep.AlternativeHintDe = ObjDef.AlternativeHintDe;

	const FObjectiveProgress* ObjProg = (ActiveInst && ActiveInst->Objectives.IsValidIndex(ObjIdx))
		? &ActiveInst->Objectives[ObjIdx]
		: nullptr;
	OutStep.bCompleted = (ActiveInst == nullptr) || (ObjProg && ObjProg->bCompleted);
	OutStep.bActionable = (ActiveInst != nullptr) && ActionableIndices.Contains(ObjIdx);

	if (ObjDef.Type == EOutpostObjectiveType::CollectAndInstall)
	{
		OutStep.ProgressRequired = ObjDef.Parts.Num();
		OutStep.ProgressCurrent = OutStep.bCompleted ? ObjDef.Parts.Num() : (ObjProg ? ObjProg->CollectedParts.Num() : 0);
		bool bAddedPartTargets = false;
		if (!OutStep.bCompleted)
		{
			for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
			{
				if (!ObjProg || !ObjProg->CollectedParts.Contains(Part.Id))
				{
					FOutpostQuestTargetInfo T;
					T.Kind = Part.TargetKind;
					T.LocationCm = UOutpostQuestData::ResolveLocation(this, Part.MarkerName, Part.Location);
					T.SearchRadiusCm = (Part.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? Part.SearchRadiusCm : 0.f;
					T.MapLayer = Part.MapLayer;
					T.LabelEn = Part.LabelEn;
					T.LabelDe = Part.LabelDe;
					OutStep.Targets.Add(MoveTemp(T));
					bAddedPartTargets = true;
				}
			}
		}
		if (!bAddedPartTargets)
		{
			FOutpostQuestTargetInfo InstallTarget;
			InstallTarget.Kind = ObjDef.TargetKind;
			InstallTarget.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			InstallTarget.SearchRadiusCm = (ObjDef.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? ObjDef.SearchRadiusCm : 0.f;
			InstallTarget.MapLayer = ObjDef.MapLayer;
			InstallTarget.LabelEn = ObjDef.LabelEn;
			InstallTarget.LabelDe = ObjDef.LabelDe;
			OutStep.Targets.Add(MoveTemp(InstallTarget));
		}
	}
	else if (ObjDef.Type == EOutpostObjectiveType::SurviveTime)
	{
		OutStep.ProgressRequired = FMath::Max(1, FMath::CeilToInt(ObjDef.DurationSeconds));
		OutStep.ProgressCurrent = OutStep.bCompleted ? OutStep.ProgressRequired : (ObjProg ? FMath::FloorToInt(ObjProg->ElapsedSeconds) : 0);
		FOutpostQuestTargetInfo T;
		T.Kind = ObjDef.TargetKind;
		T.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
		T.SearchRadiusCm = (ObjDef.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? ObjDef.SearchRadiusCm : 0.f;
		T.MapLayer = ObjDef.MapLayer;
		T.LabelEn = ObjDef.LabelEn;
		T.LabelDe = ObjDef.LabelDe;
		OutStep.Targets.Add(MoveTemp(T));
	}
	else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice)
	{
		OutStep.ProgressRequired = 1;
		OutStep.ProgressCurrent = OutStep.bCompleted ? 1 : 0;
		for (const FOutpostQuestBranchDef& Br : ObjDef.Branches)
		{
			FOutpostQuestTargetInfo T;
			T.Kind = Br.TargetKind;
			T.LocationCm = UOutpostQuestData::ResolveLocation(this, Br.MarkerName, Br.Location);
			T.SearchRadiusCm = (Br.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? Br.SearchRadiusCm : 0.f;
			T.MapLayer = Br.MapLayer;
			T.LabelEn = !Br.LabelEn.IsEmpty() ? Br.LabelEn : ObjDef.LabelEn;
			T.LabelDe = !Br.LabelDe.IsEmpty() ? Br.LabelDe : ObjDef.LabelDe;
			OutStep.Targets.Add(MoveTemp(T));
		}
	}
	else if (ObjDef.Type == EOutpostObjectiveType::ShootingRange)
	{
		const int32 DefaultGoal = !ObjDef.RangeDifficulties.IsEmpty() ? ObjDef.RangeDifficulties[0].ScoreToBeat : FMath::Max(1, ObjDef.RequiredCount);
		OutStep.ProgressRequired = DefaultGoal;
		OutStep.ProgressCurrent = OutStep.bCompleted ? DefaultGoal : (ObjProg ? ObjProg->Count : 0);
		FOutpostQuestTargetInfo T;
		T.Kind = ObjDef.TargetKind;
		T.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
		T.SearchRadiusCm = (ObjDef.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? ObjDef.SearchRadiusCm : 0.f;
		T.MapLayer = ObjDef.MapLayer;
		T.LabelEn = ObjDef.LabelEn;
		T.LabelDe = ObjDef.LabelDe;
		OutStep.Targets.Add(MoveTemp(T));
	}
	else
	{
		if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && !ObjDef.RequiredClearEnemyTag.IsEmpty())
		{
			ComputeDefeatEnemiesProgress(ObjDef, ObjProg, OutStep.ProgressCurrent, OutStep.ProgressRequired);
			if (OutStep.bCompleted)
			{
				OutStep.ProgressCurrent = OutStep.ProgressRequired;
			}
		}
		else
		{
			OutStep.ProgressRequired = FMath::Max(1, ObjDef.RequiredCount);
			OutStep.ProgressCurrent = OutStep.bCompleted ? OutStep.ProgressRequired : (ObjProg ? ObjProg->Count : 0);
		}
		FOutpostQuestTargetInfo T;
		T.Kind = ObjDef.TargetKind;
		T.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
		if (!OutStep.bCompleted && ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.RequiredCount == 1 && !ObjDef.EnemyTag.IsEmpty())
		{
			const FName LiveTag(*ObjDef.EnemyTag);
			for (TActorIterator<AOutpostEnemy> EIt(GetWorld()); EIt; ++EIt)
			{
				if (*EIt && EIt->IsAlive() && EIt->GetQuestEnemyTag() == LiveTag)
				{
					T.LocationCm = EIt->GetActorLocation();
					break;
				}
			}
		}
		T.SearchRadiusCm = (ObjDef.TargetKind == EOutpostQuestTargetKind::SearchCircle) ? ObjDef.SearchRadiusCm : 0.f;
		T.MapLayer = ObjDef.MapLayer;
		T.LabelEn = ObjDef.LabelEn;
		T.LabelDe = ObjDef.LabelDe;
		OutStep.Targets.Add(MoveTemp(T));
	}
}

void UOutpostQuestSubsystem::GetQuestbookEntries(const FString& PlayerKey, TArray<FOutpostQuestBookEntry>& OutEntries) const
{
	OutEntries.Reset();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Data || !Data->IsLoaded() || !Progress)
	{
		return;
	}

	auto FindActiveInst = [Progress](FName QuestId) -> const FActiveQuestInstance*
	{
		return Progress->ActiveQuests.FindByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; });
	};

	TSet<FName> EmittedEntries;

	// Helper to emit a group entry (e.g. H2b "Somebody Lives Here") once for all its members.
	auto EmitGroupEntry = [&](const FOutpostQuestGroupDef& Group)
	{
		if (EmittedEntries.Contains(Group.Id))
		{
			return;
		}
		bool bAnyActive = false;
		bool bAnyCompleted = false;
		bool bAllCompleted = !Group.MemberQuestIds.IsEmpty();
		for (FName MemberId : Group.MemberQuestIds)
		{
			const FOutpostQuestDef* MemberDef = Data->FindQuest(MemberId);
			if (!MemberDef || IsQuestBlockedByMissingAssets(*MemberDef)) continue;
			const bool bIsDone = Progress->CompletedQuests.Contains(MemberId);
			const bool bIsAct = FindActiveInst(MemberId) != nullptr;
			bAnyActive |= bIsAct;
			bAnyCompleted |= bIsDone;
			bAllCompleted &= bIsDone;
		}
		if (!bAnyActive && !bAnyCompleted)
		{
			return;
		}
		EmittedEntries.Add(Group.Id);

		FOutpostQuestBookEntry Entry;
		Entry.EntryId = Group.Id;
		Entry.Category = Group.Category.IsEmpty() ? FName(TEXT("main")) : FName(*Group.Category);
		Entry.State = bAllCompleted ? EOutpostQuestBookState::Completed : EOutpostQuestBookState::Active;
		Entry.bIsGroup = true;
		Entry.bAnyOrder = Group.bAnyOrder;
		Entry.TrackSlot = GetTrackSlotForEntry(PlayerKey, Group.Id);
		Entry.TitleEn = Group.TitleEn;
		Entry.TitleDe = Group.TitleDe;
		Entry.TitleStatus = Group.TitleStatus;
		Entry.OrderHintEn = Group.OrderHintEn;
		Entry.OrderHintDe = Group.OrderHintDe;
		Entry.GiverEn = Group.GiverEn;
		Entry.GiverDe = Group.GiverDe;
		Entry.GiverId = Group.GiverId;
		Entry.PlaceNameEn = Group.PlaceNameEn;
		Entry.PlaceNameDe = Group.PlaceNameDe;
		Entry.PlaceImageId = Group.PlaceImageId;
		Entry.SummaryEn = Group.SummaryEn;
		Entry.SummaryDe = Group.SummaryDe;
		Entry.RewardEn = Group.RewardEn;
		Entry.RewardDe = Group.RewardDe;
		Entry.MemberQuestIds = Group.MemberQuestIds;

		for (FName MemberId : Group.MemberQuestIds)
		{
			const FOutpostQuestDef* MemberDef = Data->FindQuest(MemberId);
			if (!MemberDef) continue;
			const FActiveQuestInstance* Inst = FindActiveInst(MemberId);
			const bool bDone = Progress->CompletedQuests.Contains(MemberId);
			if (!Inst && !bDone) continue;

			TArray<int32> Actionable;
			if (Inst)
			{
				GetCurrentActionableObjectiveIndices(*Inst, *MemberDef, Actionable);
			}
			for (int32 i = 0; i < MemberDef->Objectives.Num(); ++i)
			{
				FOutpostQuestBookStep Step;
				BuildStepFromObjective(*MemberDef, Inst, i, Actionable, Step);
				Entry.Steps.Add(MoveTemp(Step));
			}
		}
		OutEntries.Add(MoveTemp(Entry));
	};

	auto EmitSingleEntry = [&](const FOutpostQuestDef& Def, const FActiveQuestInstance* Inst)
	{
		if (EmittedEntries.Contains(Def.Id) || IsQuestBlockedByMissingAssets(Def))
		{
			return;
		}
		EmittedEntries.Add(Def.Id);

		FOutpostQuestBookEntry Entry;
		Entry.EntryId = Def.Id;
		Entry.Category = Def.Category.IsEmpty() ? FName(TEXT("main")) : FName(*Def.Category);
		Entry.State = (Inst != nullptr) ? EOutpostQuestBookState::Active : EOutpostQuestBookState::Completed;
		Entry.bIsGroup = false;
		Entry.bAnyOrder = false;
		Entry.bRepeatable = Def.bRepeatable;
		Entry.TrackSlot = GetTrackSlotForEntry(PlayerKey, Def.Id);
		Entry.TitleEn = Def.TitleEn;
		Entry.TitleDe = Def.TitleDe;
		Entry.TitleStatus = Def.TitleStatus;
		Entry.GiverEn = Def.GiverEn;
		Entry.GiverDe = Def.GiverDe;
		Entry.GiverId = Def.GiverId;
		Entry.PlaceNameEn = Def.PlaceNameEn;
		Entry.PlaceNameDe = Def.PlaceNameDe;
		Entry.PlaceImageId = Def.PlaceImageId;
		Entry.SummaryEn = Def.SummaryEn;
		Entry.SummaryDe = Def.SummaryDe;
		Entry.RewardEn = Def.RewardEn;
		Entry.RewardDe = Def.RewardDe;
		Entry.MemberQuestIds.Add(Def.Id);

		TArray<int32> Actionable;
		if (Inst)
		{
			GetCurrentActionableObjectiveIndices(*Inst, Def, Actionable);
		}
		for (int32 i = 0; i < Def.Objectives.Num(); ++i)
		{
			FOutpostQuestBookStep Step;
			BuildStepFromObjective(Def, Inst, i, Actionable, Step);
			Entry.Steps.Add(MoveTemp(Step));
		}
		OutEntries.Add(MoveTemp(Entry));
	};

	// Emit active entries first (main quests before side quests), then completed entries (main before side).
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const bool bWantMain = (Pass == 0);
		for (const FActiveQuestInstance& Inst : Progress->ActiveQuests)
		{
			const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
			if (!Def || IsQuestMainCategory(*Def) != bWantMain) continue;
			if (!Def->GroupId.IsNone())
			{
				if (const FOutpostQuestGroupDef* Group = Data->FindGroup(Def->GroupId))
				{
					EmitGroupEntry(*Group);
					continue;
				}
			}
			EmitSingleEntry(*Def, &Inst);
		}
	}

	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const bool bWantMain = (Pass == 0);
		for (const FOutpostQuestDef& Def : Data->Quests())
		{
			if (!Progress->CompletedQuests.Contains(Def.Id) || IsQuestMainCategory(Def) != bWantMain)
			{
				continue;
			}
			if (!Def.GroupId.IsNone())
			{
				if (const FOutpostQuestGroupDef* Group = Data->FindGroup(Def.GroupId))
				{
					EmitGroupEntry(*Group);
					continue;
				}
			}
			EmitSingleEntry(Def, nullptr);
		}
	}
}

void UOutpostQuestSubsystem::BuildTrackedQuestRefs(const FPlayerProgress& Progress, TArray<FOutpostTrackedQuestRef>& OutTracked) const
{
	OutTracked.Reset();
	TArray<FOutpostQuestBookEntry> Entries;
	GetQuestbookEntries(Progress.PlayerKey, Entries);

	for (int32 SlotIdx = 0; SlotIdx < Progress.TrackedEntryIds.Num() && SlotIdx < OutpostQuestRules::MaxTrackedQuests; ++SlotIdx)
	{
		const FName EntryId = Progress.TrackedEntryIds[SlotIdx];
		const FOutpostQuestBookEntry* Found = Entries.FindByPredicate(
			[EntryId](const FOutpostQuestBookEntry& E) { return E.EntryId == EntryId && E.State == EOutpostQuestBookState::Active; });
		if (!Found)
		{
			continue;
		}
		FOutpostTrackedQuestRef Ref;
		Ref.TrackSlot = SlotIdx + 1;
		Ref.EntryId = Found->EntryId;
		Ref.bIsMain = Found->Category == FName(TEXT("main"));
		Ref.TitleEn = Found->TitleEn;
		Ref.TitleDe = Found->TitleDe;

		for (const FOutpostQuestBookStep& Step : Found->Steps)
		{
			if (Step.bActionable && !Step.bCompleted)
			{
				Ref.ActiveStepEn = Step.LabelEn;
				Ref.ActiveStepDe = Step.LabelDe;
				Ref.ProgressCurrent = Step.ProgressCurrent;
				Ref.ProgressRequired = Step.ProgressRequired;
				if (!Step.Targets.IsEmpty())
				{
					Ref.bHasTarget = true;
					Ref.PrimaryTarget = Step.Targets[0];
				}
				break;
			}
		}
		OutTracked.Add(MoveTemp(Ref));
	}
}

void UOutpostQuestSubsystem::GetTrackedQuests(const FString& PlayerKey, TArray<FOutpostTrackedQuestRef>& OutTracked) const
{
	OutTracked.Reset();
	if (const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey))
	{
		BuildTrackedQuestRefs(*Progress, OutTracked);
		return;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			OutTracked = Rep->TrackedQuests;
		}
	}
}

bool UOutpostQuestSubsystem::RequestSetQuestTracked(const FString& PlayerKey, FName RawEntryId, bool bTrack, FName* OutEvictedEntryId)
{
	if (OutEvictedEntryId)
	{
		*OutEvictedEntryId = NAME_None;
	}
	const FName EntryId = CanonicalizeEntryId(RawEntryId);
	if (!IsServerWorld() || PlayerKey.IsEmpty() || EntryId.IsNone())
	{
		return false;
	}
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress)
	{
		return false;
	}
	if (bTrack && !IsEntryActiveForPlayer(*Progress, EntryId))
	{
		return false;
	}
	auto IsMainFn = [this](FName Id) { return IsEntryMainQuest(Id); };
	const bool bChanged = OutpostQuestRules::ApplyTrackRequest(Progress->TrackedEntryIds, EntryId, bTrack, IsMainFn, OutEvictedEntryId);
	if (bChanged)
	{
		Progress->bHasExplicitTrackState = true;
		bStateDirty = true;
		SyncReplicatedState();
		NotifyQuestbookChangedForPlayer(PlayerKey);
		if (ShouldAutoPersistForPlayer(PlayerKey))
		{
			SavePlayerProgressToSaveSubsystem(PlayerKey);
		}
	}
	return bChanged;
}

bool UOutpostQuestSubsystem::GetTrackReplaceCandidate(const FString& PlayerKey, FName RawEntryId, FName& OutReplacedEntryId) const
{
	OutReplacedEntryId = NAME_None;
	const FName EntryId = CanonicalizeEntryId(RawEntryId);
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress || EntryId.IsNone() || !IsEntryActiveForPlayer(*Progress, EntryId))
	{
		return false;
	}
	auto IsMainFn = [this](FName Id) { return IsEntryMainQuest(Id); };
	return OutpostQuestRules::FindTrackReplaceCandidate(Progress->TrackedEntryIds, EntryId, IsMainFn, OutReplacedEntryId);
}

int32 UOutpostQuestSubsystem::GetTrackSlotForEntry(const FString& PlayerKey, FName RawEntryId) const
{
	const FName EntryId = CanonicalizeEntryId(RawEntryId);
	if (const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey))
	{
		const int32 Idx = Progress->TrackedEntryIds.IndexOfByKey(EntryId);
		return (Idx != INDEX_NONE && Idx < OutpostQuestRules::MaxTrackedQuests) ? (Idx + 1) : 0;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			for (const FOutpostTrackedQuestRef& Ref : Rep->TrackedQuests)
			{
				if (Ref.EntryId == EntryId)
				{
					return Ref.TrackSlot;
				}
			}
		}
	}
	return 0;
}

FOutpostReplicatedQuestSummary UOutpostQuestSubsystem::BuildPlayerSummary(const FPlayerProgress& Progress) const
{
	FOutpostReplicatedQuestSummary Out;
	Out.PlayerKey = Progress.PlayerKey;
	Out.PartyId = Progress.PartyId;
	if (Progress.PartyId > 0)
	{
		const FPartyRecord* Rec = PartiesById.Find(Progress.PartyId);
		const FString LeaderKey = Rec ? Rec->LeaderPlayerKey : FString();
		Out.bIsPartyLeader = !LeaderKey.IsEmpty() && LeaderKey.Equals(Progress.PlayerKey, ESearchCase::IgnoreCase);
		const TArray<FString>* OrderedKeys = Rec ? &Rec->MemberKeys : nullptr;
		int32 FallbackIdx = 1;
		auto AppendMember = [&](const FString& MemberKey)
		{
			const FPlayerProgress* MProg = PlayersByKey.Find(MemberKey);
			FOutpostReplicatedPartyMember M;
			M.DisplayName = ResolveSafePlayerDisplayName(GetWorld(), MemberKey, FallbackIdx++);
			M.bIsLeader = !LeaderKey.IsEmpty() && LeaderKey.Equals(MemberKey, ESearchCase::IgnoreCase);
			M.bConnected = MProg ? MProg->bConnected : false;
			M.bIsSelf = MemberKey.Equals(Progress.PlayerKey, ESearchCase::IgnoreCase);
			if (const AOutpostCharacter* MChar = FindCharacterForPlayerKey(GetWorld(), MemberKey))
			{
				M.Health = MChar->GetHealth();
				M.MaxHealth = FMath::Max(1.f, MChar->GetMaxHealth());
				M.bAlive = MChar->IsAlive();
				M.bDowned = MChar->IsDowned();
			}
			else
			{
				M.Health = M.bConnected ? 100.f : 0.f;
				M.MaxHealth = 100.f;
				M.bAlive = M.bConnected;
				M.bDowned = false;
			}
			Out.PartyMembers.Add(MoveTemp(M));
		};
		if (OrderedKeys)
		{
			for (const FString& MemberKey : *OrderedKeys)
			{
				AppendMember(MemberKey);
			}
		}
		else
		{
			for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
			{
				if (Pair.Value.PartyId == Progress.PartyId)
				{
					AppendMember(Pair.Key);
				}
			}
		}
	}
	for (const FPendingPartyInvite& Inv : PendingPartyInvites)
	{
		if (Inv.TargetKey.Equals(Progress.PlayerKey, ESearchCase::IgnoreCase))
		{
			Out.bHasPendingPartyInvite = true;
			Out.PendingInviteId = Inv.InviteId;
			Out.PendingInviteFromName = Inv.InviterDisplayName;
			Out.PendingInviteRemainingSeconds = FMath::Max(0.f, Inv.RemainingSeconds);
			break;
		}
	}
	Out.PlaytimeSeconds = Progress.PlaytimeSeconds;
	Out.ActiveDialog = Progress.ActiveDialog;
	if (const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Out.bInSafeConversation = Dialog->IsPlayerInSafeConversation(Progress.PlayerKey);
	}
	// Never clear bCampaignEnded while solo Main Menu is open — otherwise HUD resets its local seen-flag!
	Out.bCampaignEnded = Progress.bCampaignEnded;
	Out.bEndingSeen = Progress.bEndingSeen;
	Out.bShouldShowEnding = Progress.bCampaignEnded && !Progress.bEndingSeen && !IsSoloMainMenuActive();
	Out.EndingId = Progress.PendingEndingId;
	Out.EndingTitleEn = Progress.EndingTitleEn;
	Out.EndingTitleDe = Progress.EndingTitleDe;
	Out.ClaimedSupplyCrateIds = Progress.ClaimedSupplyCrates.Array();
	Out.EndingHorizon = Progress.EndingHorizon;
	BuildTrackedQuestRefs(Progress, Out.TrackedQuests);

	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (Data && Data->IsLoaded())
	{
		for (const FOutpostQuestDef& Def : Data->Quests())
		{
			if (IsQuestMainCategory(Def))
			{
				Out.TotalQuestCount++;
			}
			else if (!IsQuestBlockedByMissingAssets(Def))
			{
				Out.TotalSideQuestCount++;
			}
		}
		for (FName DoneId : Progress.CompletedQuests)
		{
			const FOutpostQuestDef* DoneDef = Data->FindQuest(DoneId);
			if (!DoneDef || IsQuestMainCategory(*DoneDef))
			{
				Out.CompletedQuestCount++;
			}
			else if (!IsQuestBlockedByMissingAssets(*DoneDef))
			{
				Out.CompletedSideQuestCount++;
			}
		}

		// KO1-6, NQ1 & Stand8 P2: Replicate ALL currently actionable interact targets across main quests (tier 0),
		// active side quests (tier 1), and available side-quest offers (tier 2) — strictly matching server E priority.
		const bool bSideSuppressed = IsSideQuestContextSuppressedForPlayer(Progress.PlayerKey);
		const bool bRangeActive = IsShootingRangeActiveForPlayer(Progress.PlayerKey);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const bool bWantMain = (Pass == 0);
			const uint8 Tier = bWantMain ? 0 : 1;
			if (!bWantMain && bSideSuppressed)
			{
				continue;
			}
			for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
			{
				const FOutpostQuestDef* QDef = Data->FindQuest(Inst.QuestId);
				if (!QDef || IsQuestMainCategory(*QDef) != bWantMain || IsQuestBlockedByMissingAssets(*QDef)) { continue; }
				TArray<int32> ActionableIds;
				GetCurrentActionableObjectiveIndices(Inst, *QDef, ActionableIds);
				for (int32 ObjIdx : ActionableIds)
				{
					if (!QDef->Objectives.IsValidIndex(ObjIdx) || !Inst.Objectives.IsValidIndex(ObjIdx)) { continue; }
					const FOutpostQuestObjectiveDef& ObjDef = QDef->Objectives[ObjIdx];
					const FObjectiveProgress& ObjProg = Inst.Objectives[ObjIdx];
					if (ObjDef.Type == EOutpostObjectiveType::Interact || ObjDef.Type == EOutpostObjectiveType::TalkTo)
					{
						FString ResolvedEn = ObjDef.LabelEn;
						FString ResolvedDe = ObjDef.LabelDe;
						if (ObjDef.Type == EOutpostObjectiveType::TalkTo && !ObjDef.SpeakerName.IsEmpty())
						{
							if (ResolvedEn.IsEmpty()) { ResolvedEn = FString::Printf(TEXT("Talk to %s"), *ObjDef.SpeakerName); }
							if (ResolvedDe.IsEmpty()) { ResolvedDe = FString::Printf(TEXT("Mit %s sprechen"), *ObjDef.SpeakerName); }
						}
						FOutpostReplicatedInteractTarget Tgt;
						Tgt.QuestId = QDef->Id;
						Tgt.ObjectiveId = ObjDef.Id;
						Tgt.PriorityTier = Tier;
						Tgt.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						Tgt.RadiusCm = FMath::Max(1.f, ObjDef.RadiusCm);
						Tgt.LabelEn = ResolvedEn;
						Tgt.LabelDe = ResolvedDe;
						Out.ActionableInteractTargets.Add(MoveTemp(Tgt));

						if (IsFallbackLocationActiveForHud(ObjDef))
						{
							FOutpostReplicatedInteractTarget Fb;
							Fb.QuestId = QDef->Id;
							Fb.ObjectiveId = ObjDef.Id;
							Fb.PriorityTier = Tier;
							Fb.LocationCm = ObjDef.FallbackLocation;
							Fb.RadiusCm = FMath::Max(1.f, ObjDef.FallbackRadiusCm);
							Fb.LabelEn = ResolvedEn;
							Fb.LabelDe = ResolvedDe;
							Out.ActionableInteractTargets.Add(MoveTemp(Fb));
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::CollectAndInstall)
					{
						const bool bAllCollected = ObjDef.Parts.Num() > 0 && ObjProg.CollectedParts.Num() >= ObjDef.Parts.Num();
						if (!bAllCollected)
						{
							for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
							{
								if (ObjProg.CollectedParts.Contains(Part.Id))
								{
									continue; // Already collected: never show [E] prompt on clients!
								}
								FOutpostReplicatedInteractTarget Tgt;
								Tgt.QuestId = QDef->Id;
								Tgt.ObjectiveId = ObjDef.Id;
								Tgt.PartId = Part.Id;
								Tgt.PriorityTier = Tier;
								Tgt.LocationCm = UOutpostQuestData::ResolveLocation(this, Part.MarkerName, Part.Location);
								Tgt.RadiusCm = FMath::Max(1.f, Part.RadiusCm);
								Tgt.LabelEn = Part.LabelEn;
								Tgt.LabelDe = Part.LabelDe;
								Out.ActionableInteractTargets.Add(MoveTemp(Tgt));
							}
						}
						else
						{
							FOutpostReplicatedInteractTarget Tgt;
							Tgt.QuestId = QDef->Id;
							Tgt.ObjectiveId = ObjDef.Id;
							Tgt.PriorityTier = Tier;
							Tgt.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
							Tgt.RadiusCm = FMath::Max(1.f, ObjDef.RadiusCm);
							Tgt.LabelEn = ObjDef.LabelEn;
							Tgt.LabelDe = ObjDef.LabelDe;
							Out.ActionableInteractTargets.Add(MoveTemp(Tgt));
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice)
					{
						for (const FOutpostQuestBranchDef& Branch : ObjDef.Branches)
						{
							if (!Branch.Kind.Equals(TEXT("interact"), ESearchCase::IgnoreCase))
							{
								continue;
							}
							FOutpostReplicatedInteractTarget Tgt;
							Tgt.QuestId = QDef->Id;
							Tgt.ObjectiveId = ObjDef.Id;
							Tgt.PartId = Branch.Id;
							Tgt.PriorityTier = Tier;
							Tgt.LocationCm = UOutpostQuestData::ResolveLocation(this, Branch.MarkerName, Branch.Location);
							Tgt.RadiusCm = FMath::Max(1.f, Branch.RadiusCm);
							Tgt.LabelEn = Branch.LabelEn;
							Tgt.LabelDe = Branch.LabelDe;
							Out.ActionableInteractTargets.Add(MoveTemp(Tgt));
						}
					}
					else if (ObjDef.Type == EOutpostObjectiveType::ShootingRange && !bRangeActive)
					{
						FOutpostReplicatedInteractTarget Tgt;
						Tgt.QuestId = QDef->Id;
						Tgt.ObjectiveId = ObjDef.Id;
						Tgt.PriorityTier = Tier;
						Tgt.LocationCm = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
						Tgt.RadiusCm = FMath::Max(1.f, ObjDef.RadiusCm);
						Tgt.LabelEn = ObjDef.LabelEn;
						Tgt.LabelDe = ObjDef.LabelDe;
						Out.ActionableInteractTargets.Add(MoveTemp(Tgt));
					}
				}
			}
		}

		// Stand8 P2: Replicate available side-quest offers (tier 2) so remote clients see [E] prompts at givers/radios/notice board.
		if (!bSideSuppressed)
		{
			for (const FOutpostQuestDef& QDef : Data->Quests())
			{
				if (IsQuestMainCategory(QDef) || !QDef.bHasOffer)
				{
					continue;
				}
				if (!IsQuestAvailableToAcceptForPlayer(Progress.PlayerKey, QDef.Id))
				{
					continue;
				}
				const FString OfferEn = !QDef.GiverEn.IsEmpty() ? QDef.GiverEn : QDef.TitleEn;
				const FString OfferDe = !QDef.GiverDe.IsEmpty() ? QDef.GiverDe : QDef.TitleDe;
				if (OfferEn.IsEmpty() && OfferDe.IsEmpty())
				{
					continue;
				}
				FOutpostReplicatedInteractTarget OfferTgt;
				OfferTgt.QuestId = QDef.Id;
				OfferTgt.ObjectiveId = FName(TEXT("Offer"));
				OfferTgt.PriorityTier = 2;
				OfferTgt.LocationCm = QDef.OfferLocation;
				OfferTgt.RadiusCm = FMath::Max(1.f, QDef.OfferRadiusCm);
				OfferTgt.LabelEn = OfferEn;
				OfferTgt.LabelDe = OfferDe;
				Out.ActionableInteractTargets.Add(MoveTemp(OfferTgt));
			}
		}
	}
	else
	{
		Out.CompletedQuestCount = Progress.CompletedQuests.Num();
	}
	// Count distinct Questbook entries (so H2b trio counts as 1 active entry — Finding 13).
	TSet<FName> DistinctActiveEntries;
	if (Data && Data->IsLoaded())
	{
		for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
		{
			if (const FOutpostQuestDef* QDef = Data->FindQuest(Inst.QuestId); QDef && !IsQuestBlockedByMissingAssets(*QDef))
			{
				DistinctActiveEntries.Add(UOutpostQuestData::GetEntryIdForQuest(*QDef));
			}
		}
	}
	Out.ActiveQuestCount = DistinctActiveEntries.Num();
	if (!Data || !Data->IsLoaded() || Progress.ActiveQuests.IsEmpty())
	{
		return Out;
	}

	const FActiveQuestInstance* PrimaryPtr = nullptr;
	// Side quests NEVER displace an active main quest as PrimaryQuestId; Shipping-blocked quests stay hidden.
	for (const FActiveQuestInstance& Inst : Progress.ActiveQuests)
	{
		if (const FOutpostQuestDef* CandDef = Data->FindQuest(Inst.QuestId); CandDef && !IsQuestBlockedByMissingAssets(*CandDef))
		{
			if (IsQuestMainCategory(*CandDef))
			{
				PrimaryPtr = &Inst;
				break;
			}
			if (!PrimaryPtr)
			{
				PrimaryPtr = &Inst;
			}
		}
	}
	if (!PrimaryPtr)
	{
		return Out;
	}
	const FActiveQuestInstance& Primary = *PrimaryPtr;
	const FOutpostQuestDef* Def = Data->FindQuest(Primary.QuestId);
	if (!Def)
	{
		return Out;
	}
	Out.PrimaryQuestId = Def->Id;
	Out.QuestTitleEn = Def->TitleEn;
	Out.QuestTitleDe = Def->TitleDe;

	TArray<int32> Actionable;
	GetCurrentActionableObjectiveIndices(Primary, *Def, Actionable);
	if (!Actionable.IsEmpty())
	{
		const int32 ObjIdx = Actionable[0];
		const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
		const FObjectiveProgress& ObjProg = Primary.Objectives[ObjIdx];
		Out.PrimaryObjectiveId = ObjDef.Id;
		Out.ObjectiveLabelEn = ObjDef.LabelEn;
		Out.ObjectiveLabelDe = ObjDef.LabelDe;
		Out.bHideInHud = ObjDef.bHideInHud;

		if (ObjDef.Type == EOutpostObjectiveType::CollectAndInstall)
		{
			Out.ProgressCurrent = ObjProg.CollectedParts.Num();
			Out.ProgressRequired = ObjDef.Parts.Num();
			// Point marker at next uncollected part, or install location once all parts are held.
			bool bFoundPart = false;
			for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
			{
				if (!ObjProg.CollectedParts.Contains(Part.Id))
				{
					Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, Part.MarkerName, Part.Location);
					Out.bHasTargetLocation = true;
					Out.PrimaryTargetKind = Part.TargetKind;
					Out.PrimarySearchRadiusCm = Part.SearchRadiusCm;
					Out.PrimaryMapLayer = Part.MapLayer;
					bFoundPart = true;
					break;
				}
			}
			if (!bFoundPart)
			{
				Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
				Out.bHasTargetLocation = true;
				Out.PrimaryTargetKind = ObjDef.TargetKind;
				Out.PrimarySearchRadiusCm = ObjDef.SearchRadiusCm;
				Out.PrimaryMapLayer = ObjDef.MapLayer;
			}
		}
		else if (ObjDef.Type == EOutpostObjectiveType::SurviveTime)
		{
			Out.ProgressCurrent = FMath::FloorToInt(ObjProg.ElapsedSeconds);
			Out.ProgressRequired = FMath::CeilToInt(ObjDef.DurationSeconds);
			Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			Out.bHasTargetLocation = true;
			Out.PrimaryTargetKind = ObjDef.TargetKind;
			Out.PrimarySearchRadiusCm = ObjDef.SearchRadiusCm;
			Out.PrimaryMapLayer = ObjDef.MapLayer;
		}
		else if (ObjDef.Type == EOutpostObjectiveType::BranchChoice && !ObjDef.Branches.IsEmpty())
		{
			Out.ProgressCurrent = 0;
			Out.ProgressRequired = 1;
			const FOutpostQuestBranchDef& FirstBr = ObjDef.Branches[0];
			Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, FirstBr.MarkerName, FirstBr.Location);
			Out.bHasTargetLocation = true;
			Out.PrimaryTargetKind = FirstBr.TargetKind;
			Out.PrimarySearchRadiusCm = FirstBr.SearchRadiusCm;
			Out.PrimaryMapLayer = FirstBr.MapLayer;
		}
		else if (ObjDef.Type == EOutpostObjectiveType::ShootingRange)
		{
			const int32 Goal = !ObjDef.RangeDifficulties.IsEmpty() ? ObjDef.RangeDifficulties[0].ScoreToBeat : FMath::Max(1, ObjDef.RequiredCount);
			Out.ProgressCurrent = ObjProg.Count;
			Out.ProgressRequired = Goal;
			Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			Out.bHasTargetLocation = true;
			Out.PrimaryTargetKind = ObjDef.TargetKind;
			Out.PrimarySearchRadiusCm = ObjDef.SearchRadiusCm;
			Out.PrimaryMapLayer = ObjDef.MapLayer;
		}
		else
		{
			if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && !ObjDef.RequiredClearEnemyTag.IsEmpty())
			{
				ComputeDefeatEnemiesProgress(ObjDef, &ObjProg, Out.ProgressCurrent, Out.ProgressRequired);
			}
			else
			{
				Out.ProgressCurrent = ObjProg.Count;
				Out.ProgressRequired = ObjDef.RequiredCount;
			}
			Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies && ObjDef.RequiredCount == 1 && !ObjDef.EnemyTag.IsEmpty())
			{
				const FName LiveTag(*ObjDef.EnemyTag);
				for (TActorIterator<AOutpostEnemy> EIt(GetWorld()); EIt; ++EIt)
				{
					if (*EIt && EIt->IsAlive() && EIt->GetQuestEnemyTag() == LiveTag)
					{
						Out.TargetLocation = EIt->GetActorLocation();
						break;
					}
				}
			}
			Out.bHasTargetLocation = true;
			Out.PrimaryTargetKind = ObjDef.TargetKind;
			Out.PrimarySearchRadiusCm = ObjDef.SearchRadiusCm;
			Out.PrimaryMapLayer = ObjDef.MapLayer;
			if (ObjDef.Type == EOutpostObjectiveType::DefeatEnemies
				&& !ObjDef.RequiredProximityTriggers.IsEmpty()
				&& ObjProg.Count >= ObjDef.RequiredCount
				&& (ObjDef.RequiredClearEnemyTag.IsEmpty() || CountLivingEnemiesWithTag(FName(*ObjDef.RequiredClearEnemyTag)) == 0))
			{
				for (FName ReqProxId : ObjDef.RequiredProximityTriggers)
				{
					if (!ObjProg.FiredProximityTriggers.Contains(ReqProxId))
					{
						if (const FOutpostProximityTriggerDef* ReqProx = ObjDef.ProximityTriggers.FindByPredicate(
							[ReqProxId](const FOutpostProximityTriggerDef& P) { return P.Id == ReqProxId; }))
						{
							Out.TargetLocation = UOutpostQuestData::ResolveLocation(this, ReqProx->MarkerName, ReqProx->Location);
							Out.PrimaryTargetKind = EOutpostQuestTargetKind::Point;
							Out.PrimarySearchRadiusCm = 0.f;
						}
						break;
					}
				}
			}
		}
	}
	return Out;
}

bool UOutpostQuestSubsystem::CheckPartyOrInviteVisualChanged()
{
	bool bChanged = false;
	TMap<FString, uint32> CurrentMemberHashes;
	for (const TPair<int32, FPartyRecord>& PartyPair : PartiesById)
	{
		for (const FString& MemberKey : PartyPair.Value.MemberKeys)
		{
			const FPlayerProgress* MProg = PlayersByKey.Find(MemberKey);
			const bool bConn = MProg && MProg->bConnected;
			const bool bLeader = PartyPair.Value.LeaderPlayerKey.Equals(MemberKey, ESearchCase::IgnoreCase);
			int32 HpInt = bConn ? 100 : 0;
			int32 MaxHpInt = 100;
			bool bAlive = bConn;
			bool bDowned = false;
			if (const AOutpostCharacter* MChar = FindCharacterForPlayerKey(GetWorld(), MemberKey))
			{
				HpInt = FMath::RoundToInt(MChar->GetHealth());
				MaxHpInt = FMath::Max(1, FMath::RoundToInt(MChar->GetMaxHealth()));
				bAlive = MChar->IsAlive();
				bDowned = MChar->IsDowned();
			}
			uint32 Hash = HashCombine(GetTypeHash(PartyPair.Key), GetTypeHash(HpInt));
			Hash = HashCombine(Hash, GetTypeHash(MaxHpInt));
			Hash = HashCombine(Hash, GetTypeHash((bConn ? 1 : 0) | (bLeader ? 2 : 0) | (bAlive ? 4 : 0) | (bDowned ? 8 : 0)));
			CurrentMemberHashes.Add(MemberKey, Hash);
			const uint32* Prev = LastPartyMemberVisualHashByKey.Find(MemberKey);
			if (!Prev || *Prev != Hash)
			{
				bChanged = true;
			}
		}
	}
	if (CurrentMemberHashes.Num() != LastPartyMemberVisualHashByKey.Num())
	{
		bChanged = true;
	}
	LastPartyMemberVisualHashByKey = MoveTemp(CurrentMemberHashes);

	TMap<FString, int32> CurrentInviteSecs;
	for (const FPendingPartyInvite& Inv : PendingPartyInvites)
	{
		const int32 Sec = FMath::Max(0, FMath::CeilToInt(Inv.RemainingSeconds));
		CurrentInviteSecs.Add(Inv.TargetKey, Sec);
		const int32* PrevSec = LastPendingInviteSecondByTarget.Find(Inv.TargetKey);
		if (!PrevSec || *PrevSec != Sec)
		{
			bChanged = true;
		}
	}
	if (CurrentInviteSecs.Num() != LastPendingInviteSecondByTarget.Num())
	{
		bChanged = true;
	}
	LastPendingInviteSecondByTarget = MoveTemp(CurrentInviteSecs);
	return bChanged;
}

void UOutpostQuestSubsystem::SyncReplicatedState()
{
	if (!IsServerWorld())
	{
		return;
	}
	EnsureQuestStateActor();
	bStateDirty = false;

	// Update replicated wave snapshot
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostWaveConfigDef* WaveCfg = (Data && !ActiveWave.WaveId.IsNone()) ? Data->FindWave(ActiveWave.WaveId) : nullptr;
	ReplicatedWave.WaveId = ActiveWave.WaveId;
	ReplicatedWave.bActive = ActiveWave.bActive;
	ReplicatedWave.bWarningPhase = ActiveWave.bWarningPhase;
	ReplicatedWave.bWaitingForResume = ActiveWave.bWaitingForResume;
	ReplicatedWave.bFailed = ActiveWave.bFailed;
	ReplicatedWave.bWon = ActiveWave.bWon;
	ReplicatedWave.CurrentStageIndex = ActiveWave.StageIndex;
	ReplicatedWave.TotalStages = WaveCfg ? WaveCfg->Stages.Num() : 0;
	ReplicatedWave.BellStrokes = (WaveCfg && WaveCfg->Stages.IsValidIndex(ActiveWave.StageIndex))
		? WaveCfg->Stages[ActiveWave.StageIndex].BellStrokes : 0;
	ReplicatedWave.WarningRemainingSeconds = FMath::Max(0.f, ActiveWave.WarningTimer);
	ReplicatedWave.BreachCount = ActiveWave.BreachCount;
	ReplicatedWave.MaxBreaches = WaveCfg ? WaveCfg->MaxBreaches : 0;
	ReplicatedWave.RetryRemainingSeconds = FMath::Max(0.f, ActiveWave.RetryTimer);
	ReplicatedWave.AttemptNumber = ActiveWave.AttemptNumber;
	ReplicatedWave.FailNoticeEn = ActiveWave.FailNoticeEn;
	ReplicatedWave.FailNoticeDe = ActiveWave.FailNoticeDe;

	int32 Rem = 0;
	for (const FWaveSpawnRuntime& Rt : ActiveWave.StageSpawns)
	{
		Rem += FMath::Max(0, Rt.TotalToSpawn - Rt.SpawnedSoFar);
	}
	for (const FWaveEnemyEntry& Entry : ActiveWave.SpawnedEnemies)
	{
		if (Entry.Enemy.IsValid() && Entry.Enemy->IsAlive()) Rem++;
	}
	ReplicatedWave.RemainingEnemies = Rem;

	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		State->SetWorldTags(WorldTags);
		State->SetWaveState(ReplicatedWave);
		State->SetLightState(ReplicatedLight);
		FOutpostReplicatedEndingState EffectiveEnding = ReplicatedEnding;
		bool bAnyUnseenEnding = false;
		for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
		{
			if (Pair.Value.bConnected && Pair.Value.bCampaignEnded && !Pair.Value.bEndingSeen)
			{
				bAnyUnseenEnding = true;
				break;
			}
		}
		if (IsSoloMainMenuActive() || !bAnyUnseenEnding)
		{
			EffectiveEnding.bEnded = false;
		}
		State->SetEndingState(EffectiveEnding);
		State->SetEndingHorizonState(ReplicatedHorizon);

		// KO1-N8 & N9: Push each player's personal quest/party/invite/dialog summary via COND_OwnerOnly
		// on their own UOutpostQuestControllerComponent (with PlayerKey stripped on the wire).
		// On multiplayer servers, never broadcast personal summaries or PlayerKeys to all clients via AOutpostQuestState.
		if (const UWorld* World = GetWorld())
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get())
				{
					if (UOutpostQuestControllerComponent* Ctrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
					{
						const FString Key = ResolvePlayerKey(PC);
						if (const FPlayerProgress* Prog = PlayersByKey.Find(Key))
						{
							Ctrl->SetPersonalQuestSummaryOnServer(BuildPlayerSummary(*Prog));
						}
					}
				}
			}
		}

		if (UsePerPlayerServerStorage())
		{
			State->SetPlayerSummaries(TArray<FOutpostReplicatedQuestSummary>());
		}
		else
		{
			TArray<FOutpostReplicatedQuestSummary> Summaries;
			Summaries.Reserve(PlayersByKey.Num());
			for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
			{
				Summaries.Add(BuildPlayerSummary(Pair.Value));
			}
			State->SetPlayerSummaries(Summaries);
		}
		State->SetAppliedCoreEvents(AppliedCoreWorldEvents, false);
		SyncPlayerStatePartyIds();
	}
}

bool UOutpostQuestSubsystem::GetPlayerSummary(const FString& PlayerKey, FOutpostReplicatedQuestSummary& OutSummary) const
{
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		OutSummary = BuildPlayerSummary(*Found);
		return true;
	}
	if (const AOutpostQuestState* State = AOutpostQuestState::Find(GetWorld()))
	{
		if (const FOutpostReplicatedQuestSummary* Rep = State->FindPlayerSummary(PlayerKey))
		{
			OutSummary = *Rep;
			return true;
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::IsQuestActiveForPlayer(const FString& PlayerKey, FName QuestId) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found && Found->ActiveQuests.ContainsByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; });
}

bool UOutpostQuestSubsystem::IsQuestActiveForAnyPlayer(FName QuestId) const
{
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		if (Pair.Value.ActiveQuests.ContainsByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; }))
		{
			return true;
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::IsObjectiveActionableForAnyPlayer(FName QuestId, FName ObjectiveId) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	if (!Def || ObjectiveId.IsNone())
	{
		return false;
	}
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		for (const FActiveQuestInstance& Inst : Pair.Value.ActiveQuests)
		{
			if (Inst.QuestId != QuestId) continue;
			TArray<int32> Actionable;
			GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
			for (int32 ObjIdx : Actionable)
			{
				if (Def->Objectives.IsValidIndex(ObjIdx) && Def->Objectives[ObjIdx].Id == ObjectiveId)
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::IsQuestCompletedForPlayer(const FString& PlayerKey, FName QuestId) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found && Found->CompletedQuests.Contains(QuestId);
}

void UOutpostQuestSubsystem::GetActiveQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const
{
	OutQuestIds.Reset();
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		for (const FActiveQuestInstance& I : Found->ActiveQuests)
		{
			OutQuestIds.Add(I.QuestId);
		}
	}
}

void UOutpostQuestSubsystem::GetCompletedQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const
{
	OutQuestIds.Reset();
	if (const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey))
	{
		OutQuestIds = Found->CompletedQuests.Array();
	}
}

const FGameplayTagContainer* UOutpostQuestSubsystem::FindPlayerTags(const FString& PlayerKey) const
{
	const FPlayerProgress* Found = PlayersByKey.Find(PlayerKey);
	return Found ? &Found->PlayerTags : nullptr;
}

void UOutpostQuestSubsystem::RecordWorldEvent(FName EventName, int32 Count)
{
	FOutpostTriggeredWorldEvent Rec;
	Rec.EventName = EventName;
	Rec.Count = Count;
	Rec.TimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	TriggeredWorldEvents.Add(Rec);
}

void UOutpostQuestSubsystem::ResetAllProgress()
{
	if (!IsServerWorld())
	{
		return;
	}
	CleanupWaveEnemies();
	TArray<FString> ResetRangeKeys;
	ActiveShootingRanges.GetKeys(ResetRangeKeys);
	for (const FString& RangeKey : ResetRangeKeys)
	{
		CancelShootingRangeForPlayer(RangeKey, true);
	}
	ActiveShootingRanges.Reset();
	for (const TWeakObjectPtr<AOutpostEnemy>& E : ManagedQuestEnemies)
	{
		if (AOutpostEnemy* Enemy = E.Get())
		{
			Enemy->Destroy();
		}
	}
	ManagedQuestEnemies.Reset();
	ActiveWave = FWaveRuntime();
	ReplicatedWave = FOutpostReplicatedWaveState();
	ReplicatedLight = FOutpostReplicatedLightState();
	ReplicatedEnding = FOutpostReplicatedEndingState();
	ReplicatedHorizon = FOutpostEndingHorizonState();
	WorldTags.Reset();
	ExecutedWorldEffectKeys.Reset();
	TriggeredWorldEvents.Reset();
	AppliedCoreWorldEvents.Reset();
	PendingPartyInvites.Reset();
	PartyInviteCooldowns.Reset();
	PartiesById.Reset();
	LastPartyMemberVisualHashByKey.Reset();
	LastPendingInviteSecondByTarget.Reset();
	PendingDeclinePartyInvitesByKey.Reset();
	CachedRequiredAssetExists.Reset();
	WarnedMissingAssetQuests.Reset();
	SightingCheckTimer = 0.f;
	if (AOutpostQuestState* State = QuestStateActor.Get())
	{
		State->SetWorldTags(WorldTags);
		State->SetWaveState(ReplicatedWave);
		State->SetLightState(ReplicatedLight);
		State->SetEndingState(ReplicatedEnding);
		State->SetAppliedCoreEvents(AppliedCoreWorldEvents, true);
		State->SetEndingHorizonState(ReplicatedHorizon);
	}
	EncounterRespawnTimer = 0.f;
	BossWipeCheckTimer = 0.f;
	BossWipeScanCount = 0;
	QuietMomentSeconds = 0.f;
	DiskSaveCount = 0;
	bInitialSaveChecked = true;
	bPendingWorldStateApply = false;
	PendingWorldApplyPlayerKey.Reset();
	PendingSavedFlags.Reset();
	bArenaGatesReady = AOutpostGate::FindGate(GetWorld(), TEXT("sperre_osttor")) != nullptr;

	if (UWorld* World = GetWorld())
	{
		AOutpostGate::ResetGatesToArrival(World);
		if (AOutpostBroodReleaseState* BroodRelease = AOutpostBroodReleaseState::Find(World))
		{
			BroodRelease->ResetReleaseOnServer();
		}
	}
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->ResetDialogState();
	}

	TArray<TPair<FString, int32>> KnownPlayers;
	for (const TPair<FString, FPlayerProgress>& Pair : PlayersByKey)
	{
		KnownPlayers.Add({ Pair.Key, Pair.Value.PartyId });
	}
	PlayersByKey.Reset();
	for (const TPair<FString, int32>& P : KnownPlayers)
	{
		RegisterOrRestorePlayer(P.Key, P.Value);
	}
	// Reset GameState/Scene switches AFTER re-registering known players so h1_impact's
	// initial set_scene_switch(..., false) effects do not re-populate SwitchOverrides.
	if (UWorld* World = GetWorld())
	{
		if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>())
		{
			GS->ResetWorldStateToArrival();
		}
		else
		{
			AOutpostScene::SetCourtyardStateOnServer(World, EOutpostCourtyardState::Ruine);
			if (AOutpostScene* Scene = AOutpostScene::FindScene(World))
			{
				Scene->ResetAllSwitchesToInitial();
			}
		}
	}
	bStateDirty = true;
	SyncReplicatedState();
}

bool UOutpostQuestSubsystem::JumpToQuest(FName TargetQuestId, const FString& InPlayerKey, bool bTeleportPlayer)
{
	if (!IsServerWorld())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* TargetDef = Data ? Data->FindQuest(TargetQuestId) : nullptr;
	if (!TargetDef)
	{
		return false;
	}

	const FString PlayerKey = InPlayerKey.IsEmpty() ? GetPrimaryPlayerKeyInWorld(GetWorld()) : InPlayerKey;
	const int32 SavedParty = GetPlayerParty(PlayerKey);
	ResetAllProgress();
	RegisterOrRestorePlayer(PlayerKey, SavedParty);

	// Collect all transitive prerequisites in topological order.
	TArray<FName> OrderedPrereqs;
	TSet<FName> Visited;
	TFunction<void(FName)> Visit = [&](FName Id)
	{
		if (Visited.Contains(Id)) return;
		Visited.Add(Id);
		if (const FOutpostQuestDef* Def = Data->FindQuest(Id))
		{
			for (FName Pre : Def->AllOfPrerequisites)
			{
				Visit(Pre);
			}
			if (!Def->AnyOfPrerequisites.IsEmpty())
			{
				Visit(Def->AnyOfPrerequisites[0]);
			}
			if (Id != TargetQuestId)
			{
				OrderedPrereqs.Add(Id);
			}
		}
	};
	Visit(TargetQuestId);

	FPlayerProgress* ProgressPtr = PlayersByKey.Find(PlayerKey);
	if (!ProgressPtr)
	{
		return false;
	}
	FPlayerProgress& Progress = *ProgressPtr;
	Progress.ActiveQuests.Reset();
	Progress.CompletedQuests.Reset();
	Progress.TrackedEntryIds.Reset();
	// RegisterOrRestorePlayer above auto-starts h1_impact and queues its opening dialog (H1-01..H1-03);
	// clear that unwanted intro dialog before jumping to TargetQuestId.
	if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		Dialog->ResetDialogState();
	}

	// Mark prerequisite quests done and replay their non-spawning world consequences (gates, courtyard, switches, tags).
	for (FName PreId : OrderedPrereqs)
	{
		Progress.CompletedQuests.Add(PreId);
		if (const FOutpostQuestDef* PreDef = Data->FindQuest(PreId))
		{
			auto ReplaySetup = [this, &PlayerKey](const TArray<FOutpostQuestEffectDef>& Effects)
			{
				for (const FOutpostQuestEffectDef& E : Effects)
				{
					if (E.Type == EOutpostEffectType::SetGate
						|| E.Type == EOutpostEffectType::SetCourtyardState
						|| E.Type == EOutpostEffectType::SetSceneSwitch
						|| E.Type == EOutpostEffectType::AddWorldTag
						|| E.Type == EOutpostEffectType::AddPlayerTag
						|| E.Type == EOutpostEffectType::TriggerLight)
					{
						ExecuteSingleEffect(E, PlayerKey);
					}
				}
			};
			ReplaySetup(PreDef->OnStart);
			for (const FOutpostQuestObjectiveDef& Obj : PreDef->Objectives)
			{
				ReplaySetup(Obj.OnComplete);
			}
			ReplaySetup(PreDef->OnComplete);
		}
	}

	StartQuestForPlayer(Progress, *TargetDef, true);
	EvaluateAutoStartQuests(Progress, false);
	SyncReplicatedState();

	if (bTeleportPlayer)
	{
		FOutpostReplicatedQuestSummary Summary;
		if (GetPlayerSummary(PlayerKey, Summary) && Summary.bHasTargetLocation)
		{
			if (AOutpostCharacter* Char = FindCharacterForPlayerKey(GetWorld(), PlayerKey))
			{
				FVector Dest = Summary.TargetLocation + FVector(0.f, 0.f, 110.f);
				GetWorld()->FindTeleportSpot(Char, Dest, Char->GetActorRotation());
				Char->TeleportTo(Dest, Char->GetActorRotation(), false, true);
			}
		}
	}
	return true;
}

bool UOutpostQuestSubsystem::CompleteCurrentObjectiveForPlayer(const FString& PlayerKey)
{
	if (!IsServerWorld())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Data || !Progress || Progress->ActiveQuests.IsEmpty())
	{
		return false;
	}
	int32 TargetActiveIdx = 0;
	for (int32 i = 0; i < Progress->ActiveQuests.Num(); ++i)
	{
		if (const FOutpostQuestDef* Cand = Data->FindQuest(Progress->ActiveQuests[i].QuestId); Cand && IsQuestMainCategory(*Cand))
		{
			TargetActiveIdx = i;
			break;
		}
	}
	FActiveQuestInstance& Inst = Progress->ActiveQuests[TargetActiveIdx];
	const FOutpostQuestDef* Def = Data->FindQuest(Inst.QuestId);
	if (!Def)
	{
		return false;
	}
	TArray<int32> Actionable;
	GetCurrentActionableObjectiveIndices(Inst, *Def, Actionable);
	if (Actionable.IsEmpty())
	{
		return false;
	}
	CompleteObjective(*Progress, Inst, *Def, Actionable[0], true);
	TryCompleteQuest(*Progress, TargetActiveIdx, true);
	SyncReplicatedState();
	return true;
}

FOutpostPlaythroughReport UOutpostQuestSubsystem::RunAutomatedPlaythrough(
	const FString& PlayerKey,
	const TArray<FName>& PreferredChoiceOrder,
	bool bTestWaveFailureAndRetry,
	bool bIncludeSideQuests)
{
	FOutpostPlaythroughReport Report;
	if (!IsServerWorld())
	{
		Report.FailureReason = TEXT("Automated playthrough must run on server");
		return Report;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		Report.FailureReason = TEXT("quests.json not loaded");
		return Report;
	}

	const bool bPrevAutoSave = bAutoSaveEnabled;
	bAutoSaveEnabled = false;
	RegisterOrRestorePlayer(PlayerKey);

	// Ensure a test character exists in the world for proximity, combat and wave checks.
	AOutpostCharacter* ActorChar = FindCharacterForPlayerKey(GetWorld(), PlayerKey);
	bool bSpawnedTempChar = false;
	if (!ActorChar)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ActorChar = GetWorld()->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(-3800.f, -21200.f, 900.f), FRotator::ZeroRotator, SpawnParams);
		if (ActorChar)
		{
			bSpawnedTempChar = true;
		}
	}

	const FString EffectiveKey = ActorChar ? ResolvePlayerKeyForCharacter(ActorChar) : PlayerKey;
	if (EffectiveKey != PlayerKey)
	{
		RegisterOrRestorePlayer(EffectiveKey);
	}

	bool bTestedWaveFailure = !bTestWaveFailureAndRetry;
	constexpr int32 MaxSteps = 250;
	int32 StagnantSteps = 0;

	for (int32 Step = 0; Step < MaxSteps; ++Step)
	{
		FPlayerProgress* Progress = PlayersByKey.Find(EffectiveKey);
		if (!Progress)
		{
			Report.FailureReason = TEXT("Player progress disappeared during playthrough");
			break;
		}

		if (Progress->ActiveQuests.IsEmpty())
		{
			if (Progress->bPendingEnding)
			{
				// Let the closing dialog sequence (up to waitForDialogLineId) finish on this player's channel before marking the campaign ended.
				if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
				{
					FOutpostDialogActiveSubtitle PersonalSub;
					for (int32 LineGuard = 0; LineGuard < 256 && Progress->bPendingEnding && Dialog->GetCurrentSubtitleForPlayer(EffectiveKey, PersonalSub); ++LineGuard)
					{
						Dialog->SkipCurrentLineForPlayer(EffectiveKey);
					}
				}
			}
			if (!Progress->bPendingEnding)
			{
				Report.bSuccess = true;
				break;
			}
			Report.FailureReason = FString::Printf(TEXT("Pending ending never activated (waiting for dialog '%s')"),
				*Progress->PendingEndingWaitLineId.ToString());
			break;
		}

		// Pick active quest honoring PreferredChoiceOrder when multiple branch quests are active in parallel.
		// When bIncludeSideQuests is false, skip side quests so core main-quest playthrough stays comparable.
		int32 ChosenActiveIdx = INDEX_NONE;
		for (FName Pref : PreferredChoiceOrder)
		{
			const int32 FoundIdx = Progress->ActiveQuests.IndexOfByPredicate(
				[&](const FActiveQuestInstance& I)
				{
					const FOutpostQuestDef* QDef = Data->FindQuest(I.QuestId);
					return I.QuestId == Pref && QDef && (bIncludeSideQuests || IsQuestMainCategory(*QDef));
				});
			if (FoundIdx != INDEX_NONE)
			{
				ChosenActiveIdx = FoundIdx;
				break;
			}
		}
		if (ChosenActiveIdx == INDEX_NONE)
		{
			for (int32 idx = 0; idx < Progress->ActiveQuests.Num(); ++idx)
			{
				const FOutpostQuestDef* QDef = Data->FindQuest(Progress->ActiveQuests[idx].QuestId);
				if (QDef && (bIncludeSideQuests || IsQuestMainCategory(*QDef)))
				{
					ChosenActiveIdx = idx;
					break;
				}
			}
		}
		if (ChosenActiveIdx == INDEX_NONE)
		{
			if (Progress->bPendingEnding)
			{
				if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
				{
					FOutpostDialogActiveSubtitle PersonalSub;
					for (int32 LineGuard = 0; LineGuard < 256 && Progress->bPendingEnding && Dialog->GetCurrentSubtitleForPlayer(EffectiveKey, PersonalSub); ++LineGuard)
					{
						Dialog->SkipCurrentLineForPlayer(EffectiveKey);
					}
				}
			}
			if (!Progress->bPendingEnding)
			{
				Report.bSuccess = true;
				break;
			}
			Report.FailureReason = FString::Printf(TEXT("Pending ending never activated (waiting for dialog '%s')"),
				*Progress->PendingEndingWaitLineId.ToString());
			break;
		}

		const FName QuestId = Progress->ActiveQuests[ChosenActiveIdx].QuestId;
		const FOutpostQuestDef* Def = Data->FindQuest(QuestId);
		if (!Def)
		{
			Report.StuckQuestId = QuestId;
			Report.FailureReason = FString::Printf(TEXT("Active quest '%s' missing definition"), *QuestId.ToString());
			break;
		}

		TArray<int32> Actionable;
		GetCurrentActionableObjectiveIndices(Progress->ActiveQuests[ChosenActiveIdx], *Def, Actionable);
		if (Actionable.IsEmpty())
		{
			Report.StuckQuestId = QuestId;
			Report.FailureReason = FString::Printf(TEXT("Quest '%s' has no actionable objectives but did not complete"), *QuestId.ToString());
			break;
		}

		const int32 ObjIdx = Actionable[0];
		const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
		const FObjectiveProgress& ObjProg = Progress->ActiveQuests[ChosenActiveIdx].Objectives[ObjIdx];
		const int32 CompletedBefore = Progress->CompletedQuests.Num();
		const int32 CountBefore = ObjProg.Count;
		const int32 PartsBefore = ObjProg.CollectedParts.Num();
		const int32 ProxBefore = ObjProg.FiredProximityTriggers.Num();
		const float ElapsedBefore = ObjProg.ElapsedSeconds;
		const bool bWasDoneBefore = ObjProg.bCompleted;

		Report.StepsExecuted++;

		auto MoveCharTo = [ActorChar](const FVector& Pos)
		{
			if (ActorChar)
			{
				ActorChar->SetActorLocation(Pos + FVector(0.f, 0.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
		};

		// If this objective waits for a preceding dialog line (e.g. H1-14 before first monster), finish the pending lines cleanly first.
		if (IsObjectiveStartDeferredByDialog(EffectiveKey, ObjDef))
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
			{
				FOutpostDialogActiveSubtitle PersonalSub;
				for (int32 LineGuard = 0; LineGuard < 64 && IsObjectiveStartDeferredByDialog(EffectiveKey, ObjDef) && Dialog->GetCurrentSubtitleForPlayer(EffectiveKey, PersonalSub); ++LineGuard)
				{
					Dialog->SkipCurrentLineForPlayer(EffectiveKey);
				}
			}
			Tick(0.05f);
		}

		// Fire any proximity triggers on this objective along the way.
		bool bCompletedByProximity = false;
		for (const FOutpostProximityTriggerDef& Prox : ObjDef.ProximityTriggers)
		{
			const FPlayerProgress* CurP = PlayersByKey.Find(EffectiveKey);
			const FActiveQuestInstance* CurQ = CurP ? CurP->ActiveQuests.FindByPredicate(
				[QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; }) : nullptr;
			if (!CurQ || !CurQ->Objectives.IsValidIndex(ObjIdx) || CurQ->Objectives[ObjIdx].bCompleted)
			{
				bCompletedByProximity = true;
				break;
			}
			if (!CurQ->Objectives[ObjIdx].FiredProximityTriggers.Contains(Prox.Id))
			{
				MoveCharTo(UOutpostQuestData::ResolveLocation(this, Prox.MarkerName, Prox.Location));
				Tick(0.05f);
			}
		}
		if (!bCompletedByProximity)
		{
			const FPlayerProgress* CurP = PlayersByKey.Find(EffectiveKey);
			const FActiveQuestInstance* CurQ = CurP ? CurP->ActiveQuests.FindByPredicate(
				[QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; }) : nullptr;
			bCompletedByProximity = !CurQ || !CurQ->Objectives.IsValidIndex(ObjIdx) || CurQ->Objectives[ObjIdx].bCompleted;
		}

		if (!bCompletedByProximity)
		switch (ObjDef.Type)
		{
		case EOutpostObjectiveType::ReachLocation:
		{
			MoveCharTo(UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location));
			Tick(0.05f);
			break;
		}
		case EOutpostObjectiveType::Interact:
		case EOutpostObjectiveType::TalkTo:
		{
			const FVector Loc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			MoveCharTo(Loc);
			NotifyPlayerInteractByKey(EffectiveKey, Loc, NAME_None);
			break;
		}
		case EOutpostObjectiveType::CollectAndInstall:
		{
			bool bPicked = false;
			for (const FOutpostQuestPartDef& Part : ObjDef.Parts)
			{
				if (!ObjProg.CollectedParts.Contains(Part.Id))
				{
					const FVector PartLoc = UOutpostQuestData::ResolveLocation(this, Part.MarkerName, Part.Location);
					MoveCharTo(PartLoc);
					NotifyPlayerInteractByKey(EffectiveKey, PartLoc, NAME_None);
					bPicked = true;
					break;
				}
			}
			if (!bPicked)
			{
				const FVector InstallLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
				MoveCharTo(InstallLoc);
				NotifyPlayerInteractByKey(EffectiveKey, InstallLoc, NAME_None);
			}
			break;
		}
		case EOutpostObjectiveType::SurviveTime:
		{
			MoveCharTo(UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location));
			const float Remaining = FMath::Max(0.1f, ObjDef.DurationSeconds - ObjProg.ElapsedSeconds);
			const int32 SubTicks = FMath::CeilToInt(Remaining / 0.25f) + 1;
			for (int32 t = 0; t < SubTicks; ++t)
			{
				Tick(0.25f);
			}
			break;
		}
		case EOutpostObjectiveType::BranchChoice:
		{
			if (!ObjDef.Branches.IsEmpty())
			{
				const FOutpostQuestBranchDef& Br = ObjDef.Branches[0];
				const FVector Loc = UOutpostQuestData::ResolveLocation(this, Br.MarkerName, Br.Location);
				MoveCharTo(Loc);
				if (Br.Kind.Equals(TEXT("reach_location"), ESearchCase::IgnoreCase))
				{
					Tick(0.05f);
				}
				else
				{
					NotifyPlayerInteractByKey(EffectiveKey, Loc, NAME_None);
				}
			}
			break;
		}
		case EOutpostObjectiveType::ShootingRange:
		{
			const FVector Loc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
			MoveCharTo(Loc);
			if (!IsShootingRangeActiveForPlayer(EffectiveKey))
			{
				StartShootingRangeForPlayer(EffectiveKey, QuestId, 0);
			}
			const FName RangeTag = MakeShootingRangeTargetTag(EffectiveKey, QuestId);
			for (int32 r = 0; r < 40 && IsShootingRangeActiveForPlayer(EffectiveKey); ++r)
			{
				for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
				{
					if (!It->IsStateDead() && It->GetQuestEnemyTag() == RangeTag)
					{
						It->ApplyHit(0, 100.f, FVector::ForwardVector, 0.f, ActorChar);
						break;
					}
				}
				Tick(0.05f);
			}
			break;
		}
		case EOutpostObjectiveType::DefeatEnemies:
		{
			if (!ObjDef.WaveId.IsNone())
			{
				MoveCharTo(UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location));
				if (!ActiveWave.bActive)
				{
					for (int32 w = 0; w < 6 && !ActiveWave.bActive; ++w)
					{
						Tick(0.25f);
					}
				}
				// Advance warning phase, optionally exercise failure+retry once active combat begins, then defeat wave enemies until stage finishes.
				for (int32 t = 0; t < 400 && ActiveWave.bActive && !ActiveWave.bWaitingForResume && !ActiveWave.bWon; ++t)
				{
					Tick(0.25f);
					if (!bTestedWaveFailure && ActiveWave.bActive && !ActiveWave.bWarningPhase && !ActiveWave.bFailed)
					{
						ForceFailActiveWave();
						bTestedWaveFailure = true;
						for (int32 r = 0; r < 60 && ActiveWave.bFailed; ++r)
						{
							Tick(0.25f);
						}
						continue;
					}
					for (int32 e = ActiveWave.SpawnedEnemies.Num() - 1; e >= 0; --e)
					{
						if (AOutpostEnemy* Enemy = ActiveWave.SpawnedEnemies[e].Enemy.Get(); Enemy && Enemy->IsAlive())
						{
							Enemy->RecordDamageContributor(ActorChar);
							Enemy->ApplyHit(0, Enemy->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, ActorChar);
						}
					}
					if (!IsQuestActiveForPlayer(EffectiveKey, QuestId))
					{
						break;
					}
					if (const FPlayerProgress* CheckP = PlayersByKey.Find(EffectiveKey))
					{
						const FActiveQuestInstance* CheckQ = CheckP->ActiveQuests.FindByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; });
						if (!CheckQ || CheckQ->Objectives[ObjIdx].bCompleted)
						{
							break;
						}
					}
				}
			}
			else
			{
				// Move player into the encounter area so real encounter respawns trigger if needed; never fabricate fake enemies.
				const FVector ObjLoc = UOutpostQuestData::ResolveLocation(this, ObjDef.MarkerName, ObjDef.Location);
				MoveCharTo(ObjLoc);

				auto FindMatchingEnemies = [&]()
				{
					TArray<AOutpostEnemy*> ClearPriority;
					TArray<AOutpostEnemy*> Found;
					for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
					{
						if (It->IsStateDead()) continue;
						const bool bClearTagMatch = !ObjDef.RequiredClearEnemyTag.IsEmpty()
							&& It->GetQuestEnemyTag() == FName(*ObjDef.RequiredClearEnemyTag);
						if (bClearTagMatch)
						{
							ClearPriority.Add(*It);
							continue;
						}
						const bool bTagMatch = !ObjDef.EnemyTag.IsEmpty()
							&& (It->GetQuestEnemyTag() == FName(*ObjDef.EnemyTag)
								|| (!ObjDef.EnemyTag.Contains(TEXT(".")) && It->Def().Id.Equals(ObjDef.EnemyTag, ESearchCase::IgnoreCase)));
						const bool bIdMatch = ObjDef.EnemyTag.IsEmpty()
							&& ObjDef.RequiredClearEnemyTag.IsEmpty()
							&& (ObjDef.EnemyId.IsEmpty() || It->Def().Id.Equals(ObjDef.EnemyId, ESearchCase::IgnoreCase));
						if (bTagMatch || bIdMatch)
						{
							Found.Add(*It);
						}
					}
					return !ClearPriority.IsEmpty() ? ClearPriority : Found;
				};

				TArray<AOutpostEnemy*> Matching = FindMatchingEnemies();
				if (Matching.IsEmpty())
				{
					// Advance encounter respawn check naturally (1.2s in 0.25s steps) before giving up.
					for (int32 r = 0; r < 6 && Matching.IsEmpty(); ++r)
					{
						Tick(0.25f);
						Matching = FindMatchingEnemies();
					}
				}
				if (!Matching.IsEmpty())
				{
					AOutpostEnemy* Target = Matching[0];
					if (!ObjDef.HealthTriggers.IsEmpty())
					{
						// Step damage down by 25% chunks to exercise every health threshold trigger.
						const float Chunk = Target->GetMaxHealth() * 0.28f;
						for (int32 Hit = 0; Hit < 5 && Target->IsAlive() && !Target->StepFallingBossIfNeeded(0.f); ++Hit)
						{
							Target->RecordDamageContributor(ActorChar);
							Target->ApplyHit(0, Chunk, FVector::ForwardVector, 10.f, ActorChar);
							Tick(0.05f);
						}
					}
					else
					{
						Target->RecordDamageContributor(ActorChar);
						Target->ApplyHit(0, Target->GetMaxHealth() + 100.f, FVector::ForwardVector, 10.f, ActorChar);
						Tick(0.05f);
					}
					// A4 / Auftrag F2 A.2: When a boss finishes via deferred CeilingFall (Brood Mother),
					// drive the gravity fall all the way past 0.400 s release (where IsAlive() becomes false)
					// to 1.933 s floor impact (where IsStateDead() becomes true).
					if (!Target->IsStateDead() && Target->StepFallingBossIfNeeded(0.f))
					{
						for (int32 FallStep = 0; FallStep < 120 && !Target->IsStateDead() && Target->StepFallingBossIfNeeded(0.05f); ++FallStep)
						{
						}
						Tick(0.05f);
					}
				}
			}
			break;
		}
		}

		// Record newly completed quests in exact completion order.
		Progress = PlayersByKey.Find(EffectiveKey);
		if (Progress && Progress->CompletedQuests.Num() > CompletedBefore)
		{
			if (Progress->CompletedQuests.Contains(QuestId) && !Report.CompletedQuestOrder.Contains(QuestId))
			{
				Report.CompletedQuestOrder.Add(QuestId);
			}
			StagnantSteps = 0;
		}
		else if (Progress)
		{
			const FActiveQuestInstance* StillActive = Progress->ActiveQuests.FindByPredicate(
				[QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; });
			const bool bObjAdvanced = !StillActive
				|| StillActive->Objectives[ObjIdx].bCompleted != bWasDoneBefore
				|| StillActive->Objectives[ObjIdx].Count != CountBefore
				|| StillActive->Objectives[ObjIdx].CollectedParts.Num() != PartsBefore
				|| StillActive->Objectives[ObjIdx].FiredProximityTriggers.Num() != ProxBefore
				|| !FMath::IsNearlyEqual(StillActive->Objectives[ObjIdx].ElapsedSeconds, ElapsedBefore);
			if (bObjAdvanced)
			{
				StagnantSteps = 0;
			}
			else
			{
				StagnantSteps++;
				if (StagnantSteps >= 3)
				{
					Report.StuckQuestId = QuestId;
					Report.StuckObjectiveId = ObjDef.Id;
					Report.FailureReason = FString::Printf(
						TEXT("Stalled on quest '%s' objective '%s' (type=%d, count=%d/%d, parts=%d/%d, elapsed=%.1f/%.1f)"),
						*QuestId.ToString(),
						*ObjDef.Id.ToString(),
						static_cast<int32>(ObjDef.Type),
						StillActive ? StillActive->Objectives[ObjIdx].Count : -1,
						ObjDef.RequiredCount,
						StillActive ? StillActive->Objectives[ObjIdx].CollectedParts.Num() : -1,
						ObjDef.Parts.Num(),
						StillActive ? StillActive->Objectives[ObjIdx].ElapsedSeconds : 0.f,
						ObjDef.DurationSeconds);
					break;
				}
			}
		}
	}

	if (!Report.bSuccess && Report.FailureReason.IsEmpty())
	{
		Report.FailureReason = TEXT("Exceeded max playthrough steps without completing all quests");
	}
	if (bSpawnedTempChar && ActorChar)
	{
		ActorChar->Destroy();
	}
	bAutoSaveEnabled = bPrevAutoSave;
	SyncReplicatedState();
	return Report;
}

// ============================================================================
// Side quests: offers, sighting reveals, branching outcomes & shooting range
// ============================================================================

bool UOutpostQuestSubsystem::IsSideQuestContextSuppressedForPlayer(const FString& PlayerKey) const
{
	if (ActiveWave.bActive)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(World, PlayerKey))
	{
		if (!Char->IsAlive())
		{
			return true;
		}
		const FVector Loc = Char->GetActorLocation();
		// Underground nest (below -150 cm) suppresses surface side-quest offers/spawns.
		if (Loc.Z < -150.f)
		{
			return true;
		}
		// Active boss encounter suppresses side-quest offers/spawns while the player is inside any live boss arena (Stand8 P5a: O(active bosses)).
		TArray<UOutpostBossComponent*> ActiveBosses;
		UOutpostBossComponent::GetActiveBosses(World, ActiveBosses);
		for (const UOutpostBossComponent* BossComp : ActiveBosses)
		{
			if (!BossComp || !BossComp->IsActiveBoss())
			{
				continue;
			}
			if (const FOutpostBossDef* BossDef = BossComp->GetBossDef();
				BossDef && UOutpostBossComponent::IsPointInsideBossArena(*BossDef, Loc))
			{
				return true;
			}
		}
	}
	return false;
}

bool UOutpostQuestSubsystem::IsShippingAssetGateActive() const
{
#if UE_BUILD_SHIPPING
	return true;
#else
	return TestShippingAssetGateOverride.IsSet() ? TestShippingAssetGateOverride.GetValue() : false;
#endif
}

bool UOutpostQuestSubsystem::AreQuestRequiredAssetsPresent(const FOutpostQuestDef& Def, TArray<FString>* OutMissing) const
{
	if (OutMissing)
	{
		OutMissing->Reset();
	}
	if (Def.RequiredAssets.IsEmpty())
	{
		return true;
	}
	bool bAllPresent = true;
	for (const FString& AssetPath : Def.RequiredAssets)
	{
		bool bExists = false;
		if (const bool* Cached = CachedRequiredAssetExists.Find(AssetPath))
		{
			bExists = *Cached;
		}
		else
		{
			bExists =
#if !UE_BUILD_SHIPPING
				TestAssetExistsOverride ? TestAssetExistsOverride(AssetPath) :
#endif
				OutpostQuestRules::DoesRequiredAssetExist(AssetPath);
			CachedRequiredAssetExists.Add(AssetPath, bExists);
		}
		if (!bExists)
		{
			bAllPresent = false;
			if (OutMissing)
			{
				OutMissing->Add(AssetPath);
			}
		}
	}
	return bAllPresent;
}

bool UOutpostQuestSubsystem::IsQuestBlockedByMissingAssets(const FOutpostQuestDef& Def) const
{
	if (Def.RequiredAssets.IsEmpty())
	{
		return false;
	}
	TArray<FString> Missing;
	if (AreQuestRequiredAssetsPresent(Def, &Missing))
	{
		return false;
	}
	if (IsShippingAssetGateActive())
	{
		return true;
	}
	if (!WarnedMissingAssetQuests.Contains(Def.Id))
	{
		WarnedMissingAssetQuests.Add(Def.Id);
		UE_LOG(LogTemp, Warning,
			TEXT("outpost.Quest: Side quest '%s' is missing %d required asset(s) (%s) — playable outside Shipping with placeholder fallback; hidden in Shipping."),
			*Def.Id.ToString(), Missing.Num(), *FString::Join(Missing, TEXT(", ")));
	}
	return false;
}

void UOutpostQuestSubsystem::SetShippingAssetGateOverrideForTests(TOptional<bool> bSimulateShipping)
{
#if !UE_BUILD_SHIPPING
	TestShippingAssetGateOverride = bSimulateShipping;
	WarnedMissingAssetQuests.Reset();
#else
	(void)bSimulateShipping;
#endif
}

void UOutpostQuestSubsystem::SetAssetExistsOverrideForTests(TFunction<bool(const FString&)> InPredicate)
{
#if !UE_BUILD_SHIPPING
	TestAssetExistsOverride = MoveTemp(InPredicate);
	CachedRequiredAssetExists.Reset();
	WarnedMissingAssetQuests.Reset();
#else
	(void)InPredicate;
#endif
}

bool UOutpostQuestSubsystem::FindNearbySideQuestOfferPrompt(
	const FString& PlayerKey,
	const FVector& PlayerLocation,
	bool bGerman,
	FString& OutLabel) const
{
	OutLabel.Empty();
	if (PlayerKey.IsEmpty() || IsSideQuestContextSuppressedForPlayer(PlayerKey))
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return false;
	}
	float BestDistSq = TNumericLimits<float>::Max();
	bool bFound = false;
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		if (IsQuestMainCategory(Def) || !Def.bHasOffer)
		{
			continue;
		}
		if (!IsQuestAvailableToAcceptForPlayer(PlayerKey, Def.Id))
		{
			continue;
		}
		const float DistSq = static_cast<float>(FVector::DistSquared(PlayerLocation, Def.OfferLocation));
		if (DistSq <= FMath::Square(FMath::Max(1.f, Def.OfferRadiusCm)) && DistSq < BestDistSq)
		{
			const FString& Giver = (bGerman && !Def.GiverDe.IsEmpty()) ? Def.GiverDe : Def.GiverEn;
			const FString& Title = (bGerman && !Def.TitleDe.IsEmpty()) ? Def.TitleDe : Def.TitleEn;
			OutLabel = !Giver.IsEmpty() ? Giver : Title;
			if (!OutLabel.IsEmpty())
			{
				BestDistSq = DistSq;
				bFound = true;
			}
		}
	}
	return bFound;
}

bool UOutpostQuestSubsystem::IsQuestAvailableToAcceptForPlayer(const FString& PlayerKey, FName QuestId) const
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Def || !Progress)
	{
		return false;
	}
	if (IsQuestBlockedByMissingAssets(*Def))
	{
		return false;
	}
	if (Progress->ActiveQuests.ContainsByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; }))
	{
		return false;
	}
	if (!Def->bRepeatable && Progress->CompletedQuests.Contains(QuestId))
	{
		return false;
	}
	return OutpostQuestRules::ArePrerequisitesMet(*Def, Progress->CompletedQuests);
}

void UOutpostQuestSubsystem::GetAvailableSideQuestIdsForPlayer(const FString& PlayerKey, TArray<FName>& OutQuestIds) const
{
	OutQuestIds.Reset();
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		if (!IsQuestMainCategory(Def) && IsQuestAvailableToAcceptForPlayer(PlayerKey, Def.Id))
		{
			OutQuestIds.Add(Def.Id);
		}
	}
}

int32 UOutpostQuestSubsystem::GetQuestCompletionCountForPlayer(const FString& PlayerKey, FName QuestId) const
{
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	return Progress ? Progress->QuestCompletionCounts.FindRef(QuestId) : 0;
}

FName UOutpostQuestSubsystem::GetRecordedBranchChoiceForPlayer(const FString& PlayerKey, FName QuestId, FName ObjectiveId) const
{
	const FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Progress)
	{
		return NAME_None;
	}
	return Progress->RecordedBranchChoices.FindRef(MakeBranchRecordKey(QuestId, ObjectiveId));
}

bool UOutpostQuestSubsystem::AcceptSideQuestForPlayer(const FString& PlayerKey, FName QuestId, bool bAllowRepeat)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty() || QuestId.IsNone())
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Def || !Progress)
	{
		return false;
	}
	if (!IsQuestMainCategory(*Def) && IsSideQuestContextSuppressedForPlayer(PlayerKey))
	{
		return false;
	}
	const bool bAlreadyCompleted = Progress->CompletedQuests.Contains(QuestId);
	if (bAlreadyCompleted && (!Def->bRepeatable || !bAllowRepeat))
	{
		return false;
	}
	if (!IsQuestAvailableToAcceptForPlayer(PlayerKey, QuestId))
	{
		return false;
	}

	if (bAlreadyCompleted && Def->bRepeatable)
	{
		// Clear CompletedQuests membership for the new active run while keeping QuestCompletionCounts,
		// GrantedItemKeys, ShootingRangeBestScores and RepeatLootSuppressedQuests intact (anti-exploit).
		Progress->CompletedQuests.Remove(QuestId);
		Progress->RepeatLootSuppressedQuests.Add(QuestId);
		// Allow per-quest repeatable world effect keys to execute again (except GrantedItemKeys!).
		ExecutedWorldEffectKeys.Remove(FName(*FString::Printf(TEXT("QStart:%s"), *QuestId.ToString())));
		ExecutedWorldEffectKeys.Remove(FName(*FString::Printf(TEXT("QComplete:%s"), *QuestId.ToString())));
		for (const FOutpostQuestObjectiveDef& Obj : Def->Objectives)
		{
			ExecutedWorldEffectKeys.Remove(FName(*FString::Printf(TEXT("OStart:%s:%s"), *QuestId.ToString(), *Obj.Id.ToString())));
			ExecutedWorldEffectKeys.Remove(FName(*FString::Printf(TEXT("OComplete:%s:%s"), *QuestId.ToString(), *Obj.Id.ToString())));
		}
	}

	if (!StartQuestForPlayer(*Progress, *Def, true))
	{
		return false;
	}

	if (!Def->OfferDialogTrigger.IsEmpty())
	{
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
		{
			Dialog->TriggerDialogForPlayer(PlayerKey, Def->OfferDialogTrigger);
		}
	}

	if (ShouldAutoPersistForPlayer(PlayerKey))
	{
		SavePlayerProgressToSaveSubsystem(PlayerKey);
	}
	bStateDirty = true;
	SyncReplicatedState();
	return true;
}

bool UOutpostQuestSubsystem::TryAcceptSideQuestOfferByInteract(const FString& PlayerKey, const FVector& Location, FName OptionalInteractTag)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty() || IsSideQuestContextSuppressedForPlayer(PlayerKey))
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return false;
	}
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		if (IsQuestMainCategory(Def) || !Def.bHasOffer)
		{
			continue;
		}
		if (!IsQuestAvailableToAcceptForPlayer(PlayerKey, Def.Id))
		{
			continue;
		}
		int32 ExplicitRangeDiff = INDEX_NONE;
		if (!OptionalInteractTag.IsNone())
		{
			const FString TagStr = OptionalInteractTag.ToString();
			for (const FOutpostQuestObjectiveDef& Obj : Def.Objectives)
			{
				if (Obj.Type == EOutpostObjectiveType::ShootingRange)
				{
					for (const FOutpostShootingRangeDifficultyDef& D : Obj.RangeDifficulties)
					{
						if (TagStr.EndsWith(FString::Printf(TEXT(".Diff%d"), D.DifficultyIndex), ESearchCase::IgnoreCase))
						{
							ExplicitRangeDiff = D.DifficultyIndex;
							break;
						}
					}
				}
			}
		}
		const bool bTagMatch = ExplicitRangeDiff != INDEX_NONE
			|| (!OptionalInteractTag.IsNone() && OptionalInteractTag == FName(*Def.OfferInteractTag));
		const bool bInRange = OptionalInteractTag.IsNone()
			&& FVector::DistSquared(Location, Def.OfferLocation) <= FMath::Square(Def.OfferRadiusCm);
		if (bTagMatch || bInRange)
		{
			if (ExplicitRangeDiff != INDEX_NONE)
			{
				return StartShootingRangeForPlayer(PlayerKey, Def.Id, ExplicitRangeDiff);
			}
			return AcceptSideQuestForPlayer(PlayerKey, Def.Id, true);
		}
	}
	return false;
}

void UOutpostQuestSubsystem::TickSideQuestSightingOffers(float DeltaSeconds)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	UWorld* World = GetWorld();
	if (!World || !Data || !Data->IsLoaded() || ActiveWave.bActive)
	{
		return;
	}
	// Throttle sighting & ambient-spawn checks to at most 2 Hz (every 0.5 s; runs immediately on first tick).
	if (SightingCheckTimer > 0.f)
	{
		SightingCheckTimer -= DeltaSeconds;
		if (SightingCheckTimer > 0.f)
		{
			return;
		}
	}
	SightingCheckTimer = 0.5f;

	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		if (IsQuestMainCategory(Def) || !Def.bAutoOfferOnSighting || IsQuestBlockedByMissingAssets(Def))
		{
			continue;
		}
		// Check if any connected player has prerequisites met, has NOT completed this quest yet (after first clear,
		// repeatable hunts like N39 start only at the notice board), and is not suppressed (wave/boss/nest).
		TArray<AOutpostCharacter*> EligibleChars;
		for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
		{
			AOutpostCharacter* Char = *It;
			if (!Char || !Char->IsAlive()) continue;
			const FString Key = ResolvePlayerKeyForCharacter(Char);
			if (IsSideQuestContextSuppressedForPlayer(Key)) continue;
			if (GetQuestCompletionCountForPlayer(Key, Def.Id) > 0) continue;
			if (const FPlayerProgress* Prog = PlayersByKey.Find(Key); Prog && Prog->CompletedQuests.Contains(Def.Id)) continue;
			if (IsQuestAvailableToAcceptForPlayer(Key, Def.Id))
			{
				EligibleChars.Add(Char);
			}
		}
		if (EligibleChars.IsEmpty())
		{
			continue;
		}

		// Ensure ambient sighting targets exist in the world when a player approaches their area.
		for (const FOutpostQuestEffectDef& SpawnEff : Def.WorldAmbientSpawns)
		{
			if (SpawnEff.Type != EOutpostEffectType::SpawnEnemies || SpawnEff.EnemyTag.IsEmpty())
			{
				continue;
			}
			const FName Tag(*SpawnEff.EnemyTag);
			if (CountLivingEnemiesWithTag(Tag) > 0)
			{
				continue;
			}
			const FVector BaseLoc = UOutpostQuestData::ResolveLocation(this, SpawnEff.MarkerName, SpawnEff.Location);
			const float SpawnDistSq = FMath::Square(FMath::Max(Def.SightingRadiusCm * 1.6f, 4200.f));
			for (const AOutpostCharacter* Char : EligibleChars)
			{
				if (FVector::DistSquared(Char->GetActorLocation(), BaseLoc) <= SpawnDistSq)
				{
					const FString Key = ResolvePlayerKeyForCharacter(Char);
					ExecuteSingleEffect(SpawnEff, Key, Def.Id, NAME_None);
					break;
				}
			}
		}

		// Reveal & start the quest as soon as an eligible player spots any of the quest's managed targets.
		TSet<FName> SightingTags;
		for (const FOutpostQuestEffectDef& SpawnEff : Def.WorldAmbientSpawns)
		{
			if (!SpawnEff.EnemyTag.IsEmpty())
			{
				SightingTags.Add(FName(*SpawnEff.EnemyTag));
			}
		}
		for (const FOutpostQuestObjectiveDef& Obj : Def.Objectives)
		{
			if (!Obj.EnemyTag.IsEmpty())
			{
				SightingTags.Add(FName(*Obj.EnemyTag));
			}
		}
		if (SightingTags.IsEmpty())
		{
			continue;
		}
		const float SightSq = FMath::Square(FMath::Max(400.f, Def.SightingRadiusCm));
		FCollisionQueryParams LosParams(SCENE_QUERY_STAT(OutpostSideQuestSighting), false);
		for (AOutpostCharacter* Char : EligibleChars)
		{
			const FVector Eye = Char->GetActorLocation() + FVector(0.f, 0.f, 65.f);
			bool bSpotted = false;
			for (const TWeakObjectPtr<AOutpostEnemy>& WeakEnemy : ManagedQuestEnemies)
			{
				const AOutpostEnemy* Enemy = WeakEnemy.Get();
				if (!Enemy || Enemy->IsStateDead() || !SightingTags.Contains(Enemy->GetQuestEnemyTag()))
				{
					continue;
				}
				const FVector EnemyCenter = Enemy->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				if (FVector::DistSquared(Eye, EnemyCenter) <= SightSq)
				{
					FCollisionQueryParams SelfLos = LosParams;
					SelfLos.AddIgnoredActor(Char);
					SelfLos.AddIgnoredActor(Enemy);
					if (!World->LineTraceTestByChannel(Eye, EnemyCenter, ECC_WorldStatic, SelfLos))
					{
						bSpotted = true;
						break;
					}
				}
			}
			if (bSpotted)
			{
				AcceptSideQuestForPlayer(ResolvePlayerKeyForCharacter(Char), Def.Id, true);
			}
		}
	}
}

void UOutpostQuestSubsystem::HandlePlayerDialogGesture(const FString& PlayerKey, FName LineId, FName ChoiceId, FName GestureAnim)
{
	(void)LineId;
	(void)GestureAnim;
	if (!IsServerWorld() || PlayerKey.IsEmpty() || ChoiceId.IsNone())
	{
		return;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	const FString ChoiceStr = ChoiceId.ToString();
	for (const FOutpostQuestDef& Def : Data->Quests())
	{
		for (const FOutpostQuestObjectiveDef& Obj : Def.Objectives)
		{
			if (Obj.Type != EOutpostObjectiveType::ShootingRange)
			{
				continue;
			}
			for (const FOutpostShootingRangeDifficultyDef& Diff : Obj.RangeDifficulties)
			{
				if (ChoiceStr.Equals(FString::Printf(TEXT("n17_diff_%d"), Diff.DifficultyIndex), ESearchCase::IgnoreCase)
					|| ChoiceStr.Equals(FString::Printf(TEXT("%s_diff_%d"), *Def.Id.ToString(), Diff.DifficultyIndex), ESearchCase::IgnoreCase))
				{
					StartShootingRangeForPlayer(PlayerKey, Def.Id, Diff.DifficultyIndex);
					return;
				}
			}
		}
	}
}

void UOutpostQuestSubsystem::CompleteBranchChoiceForParty(
	const FString& SourcePlayerKey,
	FName QuestId,
	int32 ObjIdx,
	const FOutpostQuestBranchDef& Branch)
{
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	if (!Def || !Def->Objectives.IsValidIndex(ObjIdx))
	{
		return;
	}
	const FOutpostQuestObjectiveDef& ObjDef = Def->Objectives[ObjIdx];
	const FName RecordKey = MakeBranchRecordKey(QuestId, ObjDef.Id);

	TArray<FPlayerProgress*> Eligible;
	CollectEligiblePartyMembers(SourcePlayerKey, QuestId, false, Eligible, ObjDef.Id);

	// Execute branch-specific effects once for the choosing player / party.
	ExecuteEffects(Branch.OnChoose, SourcePlayerKey, QuestId, ObjDef.Id);

	for (FPlayerProgress* Member : Eligible)
	{
		if (!Member) continue;
		Member->RecordedBranchChoices.Add(RecordKey, Branch.Id);
		for (int32 qIdx = Member->ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
		{
			if (Member->ActiveQuests[qIdx].QuestId == QuestId
				&& Member->ActiveQuests[qIdx].Objectives.IsValidIndex(ObjIdx)
				&& !Member->ActiveQuests[qIdx].Objectives[ObjIdx].bCompleted)
			{
				Member->ActiveQuests[qIdx].Objectives[ObjIdx].ChosenBranchId = Branch.Id;
				Member->ActiveQuests[qIdx].Objectives[ObjIdx].Count = 1;
				CompleteObjective(*Member, Member->ActiveQuests[qIdx], *Def, ObjIdx, true);
				TryCompleteQuest(*Member, qIdx, true);
				break;
			}
		}
	}
	bStateDirty = true;
	SyncReplicatedState();
}

FName UOutpostQuestSubsystem::MakeShootingRangeTargetTag(const FString& PlayerKey, FName QuestId)
{
	return FName(*FString::Printf(TEXT("RangeTarget.%s.%s"), *QuestId.ToString(), *PlayerKey));
}

bool UOutpostQuestSubsystem::StartShootingRangeForPlayer(const FString& PlayerKey, FName QuestId, int32 DifficultyIndex)
{
	if (!IsServerWorld() || PlayerKey.IsEmpty() || QuestId.IsNone())
	{
		return false;
	}
	if (IsSideQuestContextSuppressedForPlayer(PlayerKey))
	{
		return false;
	}
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	if (!Def || !Progress || IsQuestBlockedByMissingAssets(*Def))
	{
		return false;
	}
	// If the repeatable shooting range quest was already completed, auto-reaccept it cleanly on start.
	if (!Progress->ActiveQuests.ContainsByPredicate([QuestId](const FActiveQuestInstance& I) { return I.QuestId == QuestId; }))
	{
		if (!AcceptSideQuestForPlayer(PlayerKey, QuestId, true))
		{
			return false;
		}
		Progress = PlayersByKey.Find(PlayerKey);
		if (!Progress) return false;
	}

	const FOutpostQuestObjectiveDef* RangeObj = nullptr;
	for (const FOutpostQuestObjectiveDef& Obj : Def->Objectives)
	{
		if (Obj.Type == EOutpostObjectiveType::ShootingRange)
		{
			RangeObj = &Obj;
			break;
		}
	}
	if (!RangeObj || RangeObj->RangeDifficulties.IsEmpty() || RangeObj->RangeTargetSpots.IsEmpty())
	{
		return false;
	}
	const int32 ClampedDiff = FMath::Clamp(DifficultyIndex, 0, RangeObj->RangeDifficulties.Num() - 1);
	const FOutpostShootingRangeDifficultyDef& Diff = RangeObj->RangeDifficulties[ClampedDiff];

	CancelShootingRangeForPlayer(PlayerKey, true);

	FShootingRangeRuntime& Range = ActiveShootingRanges.FindOrAdd(PlayerKey);
	Range = FShootingRangeRuntime();
	Range.bActive = true;
	Range.PlayerKey = PlayerKey;
	Range.QuestId = QuestId;
	Range.ObjectiveId = RangeObj->Id;
	Range.DifficultyIndex = Diff.DifficultyIndex;
	Range.RemainingSeconds = Diff.DurationSeconds;
	Range.TargetsSpawned = 0;
	Range.TargetsHit = 0;
	Range.TotalTargets = Diff.TargetCount;
	Range.ScoreToBeat = Diff.ScoreToBeat;
	Range.TargetScale = Diff.TargetScale;
	Range.MaxSimultaneous = Diff.MaxSimultaneousTargets;
	Range.RangeOrigin = UOutpostQuestData::ResolveLocation(this, RangeObj->MarkerName, RangeObj->Location);

	// Reset objective live counter for this attempt.
	for (FActiveQuestInstance& Inst : Progress->ActiveQuests)
	{
		if (Inst.QuestId == QuestId)
		{
			for (FObjectiveProgress& ObjP : Inst.Objectives)
			{
				if (ObjP.ObjectiveId == RangeObj->Id)
				{
					ObjP.Count = 0;
					break;
				}
			}
			break;
		}
	}

	SpawnShootingRangeTargetsIfNeeded(Range, *RangeObj);
	bStateDirty = true;
	SyncReplicatedState();
	UE_LOG(LogTemp, Display, TEXT("outpost.Range: [%s] started '%s' difficulty=%d (goal %d/%d in %.0fs)"),
		*RedactPlayerKeyForLog(PlayerKey), *QuestId.ToString(), Range.DifficultyIndex, Range.ScoreToBeat, Range.TotalTargets, Range.RemainingSeconds);
	return true;
}

void UOutpostQuestSubsystem::CancelShootingRangeForPlayer(const FString& PlayerKey, bool bCleanupTargets)
{
	FShootingRangeRuntime* Found = ActiveShootingRanges.Find(PlayerKey);
	if (!Found)
	{
		return;
	}
	if (bCleanupTargets)
	{
		for (const TWeakObjectPtr<AOutpostEnemy>& Ptr : Found->ActiveTargets)
		{
			if (AOutpostEnemy* Target = Ptr.Get())
			{
				Target->Destroy();
			}
		}
	}
	Found->ActiveTargets.Reset();
	Found->bActive = false;
	ActiveShootingRanges.Remove(PlayerKey);
	bStateDirty = true;
}

bool UOutpostQuestSubsystem::IsShootingRangeActiveForPlayer(const FString& PlayerKey) const
{
	const FShootingRangeRuntime* Found = ActiveShootingRanges.Find(PlayerKey);
	return Found && Found->bActive;
}

int32 UOutpostQuestSubsystem::GetShootingRangeBestScore(const FString& PlayerKey, FName QuestId, int32 DifficultyIndex) const
{
	const FPlayerProgress* Prog = PlayersByKey.Find(PlayerKey);
	return Prog ? Prog->ShootingRangeBestScores.FindRef(MakeRangeBestKey(QuestId, DifficultyIndex)) : 0;
}

int32 UOutpostQuestSubsystem::GetShootingRangeCurrentScore(const FString& PlayerKey) const
{
	const FShootingRangeRuntime* Found = ActiveShootingRanges.Find(PlayerKey);
	return (Found && Found->bActive) ? Found->TargetsHit : 0;
}

float UOutpostQuestSubsystem::GetShootingRangeRemainingSeconds(const FString& PlayerKey) const
{
	const FShootingRangeRuntime* Found = ActiveShootingRanges.Find(PlayerKey);
	return (Found && Found->bActive) ? FMath::Max(0.f, Found->RemainingSeconds) : 0.f;
}

void UOutpostQuestSubsystem::SpawnShootingRangeTargetsIfNeeded(FShootingRangeRuntime& Range, const FOutpostQuestObjectiveDef& ObjDef)
{
	if (!Range.bActive || ObjDef.RangeTargetSpots.IsEmpty())
	{
		return;
	}
	Range.ActiveTargets.RemoveAll([](const TWeakObjectPtr<AOutpostEnemy>& Ptr)
	{
		return !Ptr.IsValid() || Ptr->IsStateDead();
	});

	const FName TargetTag = MakeShootingRangeTargetTag(Range.PlayerKey, Range.QuestId);
	while (Range.ActiveTargets.Num() < Range.MaxSimultaneous && Range.TargetsSpawned < Range.TotalTargets)
	{
		const FVector Spot = ObjDef.RangeTargetSpots[Range.TargetsSpawned % ObjDef.RangeTargetSpots.Num()];
		FOutpostQuestEffectDef SpawnEff;
		SpawnEff.Type = EOutpostEffectType::SpawnEnemies;
		SpawnEff.EnemyId = TEXT("range_target");
		SpawnEff.EnemyTag = TargetTag.ToString();
		SpawnEff.OverrideHealth = 1.f;
		SpawnEff.OverrideScale = Range.TargetScale;
		if (AOutpostEnemy* Target = SpawnQuestEnemy(SpawnEff, Spot))
		{
			Target->SetSuppressLootAndSoul(true);
			Target->SetSoulValue(0);
			Range.ActiveTargets.Add(Target);
		}
		Range.TargetsSpawned++;
	}
}

void UOutpostQuestSubsystem::CompleteShootingRangeRun(FShootingRangeRuntime& Range, bool bBeatScore)
{
	const FString PlayerKey = Range.PlayerKey;
	const FName QuestId = Range.QuestId;
	const FName ObjectiveId = Range.ObjectiveId;
	const int32 DiffIdx = Range.DifficultyIndex;
	const int32 FinalScore = Range.TargetsHit;

	// Destroy remaining targets cleanly before firing completion effects.
	for (const TWeakObjectPtr<AOutpostEnemy>& Ptr : Range.ActiveTargets)
	{
		if (AOutpostEnemy* Target = Ptr.Get())
		{
			Target->Destroy();
		}
	}
	Range.ActiveTargets.Reset();
	Range.bActive = false;
	ActiveShootingRanges.Remove(PlayerKey);

	FPlayerProgress* Progress = PlayersByKey.Find(PlayerKey);
	const UOutpostQuestData* Data = UOutpostQuestData::Find(this);
	const FOutpostQuestDef* Def = (Data && Data->IsLoaded()) ? Data->FindQuest(QuestId) : nullptr;
	if (!Progress || !Def)
	{
		return;
	}

	const FName BestKey = MakeRangeBestKey(QuestId, DiffIdx);
	if (FinalScore > Progress->ShootingRangeBestScores.FindRef(BestKey))
	{
		Progress->ShootingRangeBestScores.Add(BestKey, FinalScore);
	}

	UE_LOG(LogTemp, Display, TEXT("outpost.Range: [%s] finished '%s' diff=%d score=%d (beat=%d)"),
		*RedactPlayerKeyForLog(PlayerKey), *QuestId.ToString(), DiffIdx, FinalScore, bBeatScore ? 1 : 0);

	if (bBeatScore)
	{
		// Grant first-clear rewards for this difficulty strictly ONCE per player (anti-exploit via GrantedItemKeys).
		for (const FOutpostQuestObjectiveDef& ObjDef : Def->Objectives)
		{
			if (ObjDef.Id == ObjectiveId && ObjDef.RangeDifficulties.IsValidIndex(DiffIdx))
			{
				const FOutpostShootingRangeDifficultyDef& Diff = ObjDef.RangeDifficulties[DiffIdx];
				const FName DiffRewardContext(*FString::Printf(TEXT("%s_diff%d"), *ObjectiveId.ToString(), DiffIdx));
				ExecuteEffects(Diff.FirstClearRewards, PlayerKey, QuestId, DiffRewardContext);
				break;
			}
		}

		// Complete active shooting range objective and quest.
		for (int32 qIdx = Progress->ActiveQuests.Num() - 1; qIdx >= 0; --qIdx)
		{
			if (Progress->ActiveQuests[qIdx].QuestId == QuestId)
			{
				for (int32 oIdx = 0; oIdx < Def->Objectives.Num() && oIdx < Progress->ActiveQuests[qIdx].Objectives.Num(); ++oIdx)
				{
					if (Def->Objectives[oIdx].Id == ObjectiveId && !Progress->ActiveQuests[qIdx].Objectives[oIdx].bCompleted)
					{
						Progress->ActiveQuests[qIdx].Objectives[oIdx].Count = FinalScore;
						CompleteObjective(*Progress, Progress->ActiveQuests[qIdx], *Def, oIdx, true);
						TryCompleteQuest(*Progress, qIdx, true);
						break;
					}
				}
				break;
			}
		}
	}
	else if (ShouldAutoPersistForPlayer(PlayerKey))
	{
		SavePlayerProgressToSaveSubsystem(PlayerKey);
	}

	bStateDirty = true;
	SyncReplicatedState();
}

void UOutpostQuestSubsystem::TickShootingRanges(float DeltaSeconds)
{
	if (ActiveShootingRanges.IsEmpty())
	{
		return;
	}
	const UWorld* World = GetWorld();
	TArray<FString> Keys;
	ActiveShootingRanges.GetKeys(Keys);
	for (const FString& Key : Keys)
	{
		FShootingRangeRuntime* Range = ActiveShootingRanges.Find(Key);
		if (!Range || !Range->bActive)
		{
			continue;
		}
		if (ActiveWave.bActive)
		{
			CancelShootingRangeForPlayer(Key, true);
			continue;
		}
		if (const AOutpostCharacter* Char = FindCharacterForPlayerKey(World, Key))
		{
			if (!Char->IsAlive() || FVector::DistSquared(Char->GetActorLocation(), Range->RangeOrigin) > FMath::Square(2500.f))
			{
				CancelShootingRangeForPlayer(Key, true);
				continue;
			}
		}
		const int32 PrevWholeSecond = FMath::CeilToInt(FMath::Max(0.f, Range->RemainingSeconds));
		Range->RemainingSeconds -= DeltaSeconds;
		const int32 NewWholeSecond = FMath::CeilToInt(FMath::Max(0.f, Range->RemainingSeconds));
		// Stand8 P5c: Replicate shooting range timer only on whole-second changes (plus start/hit/cancel/complete).
		if (NewWholeSecond != PrevWholeSecond)
		{
			bStateDirty = true;
		}
		if (Range->RemainingSeconds <= 0.f)
		{
			const bool bBeat = Range->TargetsHit >= Range->ScoreToBeat;
			CompleteShootingRangeRun(*Range, bBeat);
		}
	}
}
