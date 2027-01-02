#include "OutpostNpc.h"

#include "AI/NavigationSystemBase.h"
#include "Animation/AnimSequence.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostCharacterAnim.h"
#include "OutpostDialog.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyAnim.h"
#include "OutpostGate.h"
#include "OutpostQuest.h"
#include "OutpostShapes.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FString DescribeNpcCollisionHit(FName NpcId, const FVector& NpcPos, const FVector& GoalPos, const FHitResult& Hit)
	{
		const FString ActorName = Hit.GetActor() ? Hit.GetActor()->GetName() : TEXT("none");
		const FString CompName = Hit.GetComponent() ? Hit.GetComponent()->GetName() : TEXT("none");
		FString MeshName = TEXT("none");
		if (const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent()))
		{
			if (const UStaticMesh* Mesh = SMC->GetStaticMesh())
			{
				MeshName = Mesh->GetName();
			}
		}
		return FString::Printf(
			TEXT("npc=%s pos=(%.0f,%.0f,%.0f) goal=(%.0f,%.0f,%.0f) hit=(%.0f,%.0f,%.0f) nZ=%.2f actor=%s comp=%s mesh=%s"),
			*NpcId.ToString(),
			NpcPos.X, NpcPos.Y, NpcPos.Z,
			GoalPos.X, GoalPos.Y, GoalPos.Z,
			Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z,
			Hit.ImpactNormal.Z,
			*ActorName, *CompName, *MeshName);
	}

	bool ReadNpcVec3(const TArray<TSharedPtr<FJsonValue>>& Arr, FVector& Out)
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

	bool ReadNpcVec3Field(const FJsonObject& Obj, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		return Obj.TryGetArrayField(Field, Arr) && Arr && ReadNpcVec3(*Arr, Out);
	}

	bool ReadNpcColorField(const FJsonObject& Obj, const TCHAR* Field, FLinearColor& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr || Arr->Num() < 3)
		{
			return false;
		}
		double R = 0.2, G = 0.2, B = 0.2;
		if (!(*Arr)[0]->TryGetNumber(R) || !(*Arr)[1]->TryGetNumber(G) || !(*Arr)[2]->TryGetNumber(B))
		{
			return false;
		}
		Out = FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), 1.f);
		return true;
	}

	bool ParseNpcRole(const FString& Str, EOutpostNpcRole& OutRole)
	{
		if (Str.Equals(TEXT("worker"), ESearchCase::IgnoreCase)) { OutRole = EOutpostNpcRole::Worker; return true; }
		if (Str.Equals(TEXT("work_scene"), ESearchCase::IgnoreCase)) { OutRole = EOutpostNpcRole::WorkScene; return true; }
		if (Str.Equals(TEXT("guard"), ESearchCase::IgnoreCase)) { OutRole = EOutpostNpcRole::Guard; return true; }
		if (Str.Equals(TEXT("patrol"), ESearchCase::IgnoreCase) || Str.Equals(TEXT("patrol_soldier"), ESearchCase::IgnoreCase))
		{
			OutRole = EOutpostNpcRole::PatrolSoldier;
			return true;
		}
		return false;
	}

	void ParseWorkplacesArray(const TArray<TSharedPtr<FJsonValue>>& Arr, TMap<FName, FOutpostNpcWorkplaceDef>& OutMap)
	{
		for (const TSharedPtr<FJsonValue>& Val : Arr)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				continue;
			}
			FString NameStr;
			FOutpostNpcWorkplaceDef Wp;
			if (!(*Obj)->TryGetStringField(TEXT("name"), NameStr) || NameStr.IsEmpty()
				|| !ReadNpcVec3Field(**Obj, TEXT("standCm"), Wp.StandCm))
			{
				continue;
			}
			Wp.Name = FName(*NameStr);
			double YawVal = 0.0;
			if ((*Obj)->TryGetNumberField(TEXT("yaw"), YawVal))
			{
				Wp.Yaw = static_cast<float>(YawVal);
			}
			const bool bLeft = ReadNpcVec3Field(**Obj, TEXT("leftHandCm"), Wp.LeftHandCm);
			const bool bRight = ReadNpcVec3Field(**Obj, TEXT("rightHandCm"), Wp.RightHandCm);
			Wp.bHasHandTargets = bLeft && bRight;
			OutMap.Add(Wp.Name, Wp);
		}
	}

	void CmdNpcStatus(const TArray<FString>& Args, UWorld* World)
	{
		const UOutpostNpcSubsystem* Sys = UOutpostNpcSubsystem::Find(World);
		if (!Sys)
		{
			return;
		}
		TArray<AOutpostNpc*> Npcs;
		Sys->GetActiveNpcs(Npcs);
		UE_LOG(LogTemp, Display, TEXT("outpost.NpcStatus: total=%d combat=%d courtyard=%d"),
			Sys->GetTotalNpcCount(), Sys->GetActiveCombatNpcCount(), static_cast<int32>(AOutpostScene::GetCourtyardState(World)));
		for (const AOutpostNpc* Npc : Npcs)
		{
			UE_LOG(LogTemp, Display, TEXT("  [%s] role=%d state=%s lod=%d alive=%d pos=(%.0f,%.0f,%.0f)"),
				*Npc->GetNpcId().ToString(),
				static_cast<int32>(Npc->GetRole()),
				*Npc->GetActivityStateName().ToString(),
				static_cast<int32>(Npc->GetSimLod()),
				Npc->IsAlive() ? 1 : 0,
				Npc->GetActorLocation().X, Npc->GetActorLocation().Y, Npc->GetActorLocation().Z);
		}
	}

	void CmdNpcSimTest(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.NpcSimTest must run on the server"));
			return;
		}
		UOutpostNpcSubsystem* Sys = UOutpostNpcSubsystem::Find(World);
		if (!Sys)
		{
			return;
		}
		const float Minutes = Args.Num() > 0 ? FMath::Clamp(FCString::Atof(*Args[0]), 1.f, 60.f) : 30.f;
		const FOutpostNpcTimelapseReport Rep = Sys->RunTimelapseSimulation(Minutes * 60.f, 0.5f, true);
		UE_LOG(LogTemp, Display, TEXT("outpost.NpcSimTest (%.0f min): %s peakCombat=%d peakTotal=%d stuck=%d wallHits=%d switches=%d patrolWps=%d kills=%d deaths=%d replacements=%d reason='%s'"),
			Minutes, Rep.bSuccess ? TEXT("PASS") : TEXT("FAIL"),
			Rep.PeakCombatNpcs, Rep.PeakTotalNpcs, Rep.UnresolvedStuckCount, Rep.WallPenetrationCount,
			Rep.ScheduleTransitions, Rep.PatrolWaypointsReached, Rep.PatrolCombatKills, Rep.PatrolDeaths, Rep.PatrolReplacements,
			*Rep.FailureReason);
	}

	FAutoConsoleCommandWithWorldAndArgs CommandNpcStatus(
		TEXT("outpost.NpcStatus"),
		TEXT("Prints active living-world NPCs, their animation states, LOD tier and combat count"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdNpcStatus));

	FAutoConsoleCommandWithWorldAndArgs CommandNpcSimTest(
		TEXT("outpost.NpcSimTest"),
		TEXT("Runs a headless timelapse simulation of living-world NPCs: outpost.NpcSimTest [Minutes=30]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdNpcSimTest));
}

// ============================================================================
// OutpostNpcRules (pure, unit-testable)
// ============================================================================

bool OutpostNpcRules::ParseActivity(const FString& Value, EOutpostNpcActivity& OutActivity)
{
	if (Value.Equals(TEXT("bereit"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("idle"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Idle; return true; }
	if (Value.Equals(TEXT("gehen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("walking"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Walking; return true; }
	if (Value.Equals(TEXT("kochen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("cooking"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Cooking; return true; }
	if (Value.Equals(TEXT("schweissen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("welding"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Welding; return true; }
	if (Value.Equals(TEXT("funken"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("radioing"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Radioing; return true; }
	if (Value.Equals(TEXT("versorgen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("tending"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::TendingWounded; return true; }
	if (Value.Equals(TEXT("kisten_tragen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("carrying_crates"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::CarryingCrates; return true; }
	if (Value.Equals(TEXT("am_schrein"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("at_shrine"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::AtShrine; return true; }
	if (Value.Equals(TEXT("karte_pruefen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("planning"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Planning; return true; }
	if (Value.Equals(TEXT("wache"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("guarding"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Guarding; return true; }
	if (Value.Equals(TEXT("rasten"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("resting"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Resting; return true; }
	if (Value.Equals(TEXT("patrouille"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("patrolling"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Patrolling; return true; }
	if (Value.Equals(TEXT("kampf"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("fighting"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Fighting; return true; }
	if (Value.Equals(TEXT("gewehr_bergen"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("recovering_rifle"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::RecoveringRifle; return true; }
	if (Value.Equals(TEXT("tot"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("dead"), ESearchCase::IgnoreCase)) { OutActivity = EOutpostNpcActivity::Dead; return true; }
	return false;
}

FName OutpostNpcRules::ActivityToStateName(EOutpostNpcActivity Activity)
{
	switch (Activity)
	{
	case EOutpostNpcActivity::Idle: return TEXT("bereit");
	case EOutpostNpcActivity::Walking: return TEXT("gehen");
	case EOutpostNpcActivity::Cooking: return TEXT("kochen");
	case EOutpostNpcActivity::Welding: return TEXT("schweissen");
	case EOutpostNpcActivity::Radioing: return TEXT("funken");
	case EOutpostNpcActivity::TendingWounded: return TEXT("versorgen");
	case EOutpostNpcActivity::CarryingCrates: return TEXT("kisten_tragen");
	case EOutpostNpcActivity::AtShrine: return TEXT("am_schrein");
	case EOutpostNpcActivity::Planning: return TEXT("karte_pruefen");
	case EOutpostNpcActivity::Guarding: return TEXT("wache");
	case EOutpostNpcActivity::Resting: return TEXT("rasten");
	case EOutpostNpcActivity::Patrolling: return TEXT("patrouille");
	case EOutpostNpcActivity::Fighting: return TEXT("kampf");
	case EOutpostNpcActivity::RecoveringRifle: return TEXT("gewehr_bergen");
	case EOutpostNpcActivity::Dead: return TEXT("tot");
	}
	return TEXT("bereit");
}

EOutpostNpcSimLod OutpostNpcRules::ComputeSimLod(float NearestPlayerDistCm, float FullRadiusCm, float SleepRadiusCm)
{
	if (NearestPlayerDistCm <= FullRadiusCm)
	{
		return EOutpostNpcSimLod::Full;
	}
	if (NearestPlayerDistCm <= SleepRadiusCm)
	{
		return EOutpostNpcSimLod::Simplified;
	}
	return EOutpostNpcSimLod::Sleeping;
}

FVector OutpostNpcRules::ComputePlayerYieldVector(const FVector& NpcLocation, const FVector& PlayerLocation, float YieldRadiusCm)
{
	const FVector Delta = NpcLocation - PlayerLocation;
	const float Dist2D = Delta.Size2D();
	if (Dist2D <= 1.f || Dist2D >= YieldRadiusCm)
	{
		return FVector::ZeroVector;
	}
	const FVector Away = FVector(Delta.X, Delta.Y, 0.f).GetSafeNormal();
	const FVector Sidestep(-Away.Y, Away.X, 0.f);
	const float Strength = 1.f - (Dist2D / FMath::Max(1.f, YieldRadiusCm));
	return (Away * 0.65f + Sidestep * 0.35f).GetSafeNormal() * Strength;
}

bool OutpostNpcRules::ShouldExistForWorldState(EOutpostCourtyardState MinState, EOutpostCourtyardState CurrentState, bool bIsPatrol, bool bWaveActive)
{
	if (CurrentState == EOutpostCourtyardState::Ruine)
	{
		return false; // Nobody lives in the ruin before it is cleared.
	}
	if (bIsPatrol && bWaveActive)
	{
		return false; // No roaming patrols during H7 Great Wave.
	}
	return static_cast<uint8>(CurrentState) >= static_cast<uint8>(MinState);
}

bool OutpostNpcRules::CanPatrolEngageEnemy(
	bool bEnemyAlive,
	bool bEnemyProtectedQuest,
	float EnemyZCm,
	float NestForbiddenBelowZCm,
	float DistToEnemyCm,
	float DistFromRouteAnchorCm,
	float EngageRadiusCm,
	float LeashRadiusCm)
{
	if (!bEnemyAlive || bEnemyProtectedQuest)
	{
		return false;
	}
	if (EnemyZCm < NestForbiddenBelowZCm)
	{
		return false;
	}
	return DistToEnemyCm <= EngageRadiusCm && DistFromRouteAnchorCm <= LeashRadiusCm;
}

bool OutpostNpcRules::ParseNpcFile(const FString& NpcJsonPath, const FString& FallbackFertigJsonPath, FOutpostNpcFile& OutFile, FString* OutError)
{
	OutFile = FOutpostNpcFile();
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *NpcJsonPath))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Cannot read npcs.json: %s"), *NpcJsonPath);
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) *OutError = FString::Printf(TEXT("Invalid JSON in npcs.json: %s"), *NpcJsonPath);
		return false;
	}

	double Num = 0.0;
	if (Root->TryGetNumberField(TEXT("version"), Num)) OutFile.Version = FMath::RoundToInt(Num);
	Root->TryGetStringField(TEXT("workplacesSource"), OutFile.WorkplacesSource);

	// Load workplaces from fertig.json first so coordinates/hand targets stay single-source-of-truth.
	const FString FertigPath = !OutFile.WorkplacesSource.IsEmpty()
		? (FPaths::ProjectContentDir() / TEXT("Data") / OutFile.WorkplacesSource)
		: FallbackFertigJsonPath;
	FString FertigText;
	if (FFileHelper::LoadFileToString(FertigText, *FertigPath))
	{
		TSharedPtr<FJsonObject> FertigRoot;
		const TSharedRef<TJsonReader<>> FertigReader = TJsonReaderFactory<>::Create(FertigText);
		if (FJsonSerializer::Deserialize(FertigReader, FertigRoot) && FertigRoot.IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* WpArr = nullptr;
			if (FertigRoot->TryGetArrayField(TEXT("workplaces"), WpArr) && WpArr)
			{
				ParseWorkplacesArray(*WpArr, OutFile.Workplaces);
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* ExtraWpArr = nullptr;
	if (Root->TryGetArrayField(TEXT("extraWorkplaces"), ExtraWpArr) && ExtraWpArr)
	{
		ParseWorkplacesArray(*ExtraWpArr, OutFile.Workplaces);
	}

	const TSharedPtr<FJsonObject>* LimObj = nullptr;
	if (Root->TryGetObjectField(TEXT("limits"), LimObj) && LimObj && LimObj->IsValid())
	{
		if ((*LimObj)->TryGetNumberField(TEXT("maxCombatNpcs"), Num)) OutFile.Limits.MaxCombatNpcs = FMath::Clamp(FMath::RoundToInt(Num), 1, 15);
		if ((*LimObj)->TryGetNumberField(TEXT("maxTotalNpcs"), Num)) OutFile.Limits.MaxTotalNpcs = FMath::Max(1, FMath::RoundToInt(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("maxVisiblePatrols"), Num)) OutFile.Limits.MaxVisiblePatrols = FMath::Max(1, FMath::RoundToInt(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("maxVisibleWorkScenes"), Num)) OutFile.Limits.MaxVisibleWorkScenes = FMath::Max(1, FMath::RoundToInt(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("visibilityRadiusCm"), Num)) OutFile.Limits.VisibilityRadiusCm = FMath::Max(500.f, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("fullSimRadiusCm"), Num)) OutFile.Limits.FullSimRadiusCm = FMath::Max(500.f, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("sleepRadiusCm"), Num)) OutFile.Limits.SleepRadiusCm = FMath::Max(OutFile.Limits.FullSimRadiusCm, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("minDialogIntervalSeconds"), Num)) OutFile.Limits.MinDialogIntervalSeconds = FMath::Max(30.f, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("nestForbiddenBelowZCm"), Num)) OutFile.Limits.NestForbiddenBelowZCm = static_cast<float>(Num);
		if ((*LimObj)->TryGetNumberField(TEXT("patrolRespawnSeconds"), Num)) OutFile.Limits.PatrolRespawnSeconds = FMath::Max(5.f, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("patrolEngageRadiusCm"), Num)) OutFile.Limits.PatrolEngageRadiusCm = FMath::Max(200.f, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("patrolLeashRadiusCm"), Num)) OutFile.Limits.PatrolLeashRadiusCm = FMath::Max(OutFile.Limits.PatrolEngageRadiusCm, static_cast<float>(Num));
		if ((*LimObj)->TryGetNumberField(TEXT("playerYieldRadiusCm"), Num)) OutFile.Limits.PlayerYieldRadiusCm = FMath::Max(80.f, static_cast<float>(Num));
	}

	// Patrol routes
	const TArray<TSharedPtr<FJsonValue>>* RoutesArr = nullptr;
	if (Root->TryGetArrayField(TEXT("patrolRoutes"), RoutesArr) && RoutesArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *RoutesArr)
		{
			const TSharedPtr<FJsonObject>* RObj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(RObj) || !RObj || !RObj->IsValid())
			{
				continue;
			}
			FOutpostPatrolRouteDef Route;
			FString IdStr, MinStateStr;
			if (!(*RObj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
			{
				continue;
			}
			Route.Id = FName(*IdStr);
			(*RObj)->TryGetStringField(TEXT("nameEn"), Route.NameEn);
			(*RObj)->TryGetStringField(TEXT("nameDe"), Route.NameDe);
			if ((*RObj)->TryGetStringField(TEXT("minCourtyardState"), MinStateStr))
			{
				OutpostSceneRules::ParseCourtyardState(MinStateStr, Route.MinCourtyardState);
			}
			if ((*RObj)->TryGetNumberField(TEXT("initialDelaySeconds"), Num)) Route.InitialDelaySeconds = FMath::Max(0.f, static_cast<float>(Num));
			ReadNpcVec3Field(**RObj, TEXT("spawnPoint"), Route.SpawnPoint);

			const TArray<TSharedPtr<FJsonValue>>* WpsArr = nullptr;
			if ((*RObj)->TryGetArrayField(TEXT("waypoints"), WpsArr) && WpsArr)
			{
				for (const TSharedPtr<FJsonValue>& WVal : *WpsArr)
				{
					const TSharedPtr<FJsonObject>* WObj = nullptr;
					FOutpostPatrolWaypointDef Wp;
					if (WVal.IsValid() && WVal->TryGetObject(WObj) && WObj && WObj->IsValid()
						&& ReadNpcVec3Field(**WObj, TEXT("pos"), Wp.Pos))
					{
						if ((*WObj)->TryGetNumberField(TEXT("restSeconds"), Num)) Wp.RestSeconds = FMath::Max(0.f, static_cast<float>(Num));
						Route.Waypoints.Add(Wp);
					}
				}
			}
			OutFile.PatrolRoutes.Add(MoveTemp(Route));
		}
	}

	// Non-patrol NPCs (workers, work scenes, guards)
	const TArray<TSharedPtr<FJsonValue>>* NpcsArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("npcs"), NpcsArr) || !NpcsArr || NpcsArr->IsEmpty())
	{
		if (OutError) *OutError = TEXT("npcs.json missing or empty 'npcs' array");
		return false;
	}
	for (int32 i = 0; i < NpcsArr->Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* NObj = nullptr;
		if (!(*NpcsArr)[i].IsValid() || !(*NpcsArr)[i]->TryGetObject(NObj) || !NObj || !NObj->IsValid())
		{
			continue;
		}
		FOutpostNpcDef Def;
		FString IdStr, RoleStr, MinStateStr;
		if (!(*NObj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty()
			|| !(*NObj)->TryGetStringField(TEXT("role"), RoleStr) || !ParseNpcRole(RoleStr, Def.Role))
		{
			if (OutError) *OutError = FString::Printf(TEXT("npcs[%d] invalid id or role"), i);
			return false;
		}
		Def.Id = FName(*IdStr);
		(*NObj)->TryGetStringField(TEXT("displayName"), Def.DisplayName);
		if ((*NObj)->TryGetStringField(TEXT("minCourtyardState"), MinStateStr))
		{
			OutpostSceneRules::ParseCourtyardState(MinStateStr, Def.MinCourtyardState);
		}
		(*NObj)->TryGetStringField(TEXT("weaponId"), Def.WeaponId);
		ReadNpcColorField(**NObj, TEXT("armorColor"), Def.ArmorColor);
		ReadNpcColorField(**NObj, TEXT("accentColor"), Def.AccentColor);

		TArray<FString> DlgStrings;
		if ((*NObj)->TryGetStringArrayField(TEXT("dialogLineIds"), DlgStrings))
		{
			for (const FString& S : DlgStrings)
			{
				if (!S.IsEmpty()) Def.DialogLineIds.Add(FName(*S));
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* QuestPosArr = nullptr;
		if ((*NObj)->TryGetArrayField(TEXT("questPositions"), QuestPosArr) && QuestPosArr)
		{
			for (const TSharedPtr<FJsonValue>& QPVal : *QuestPosArr)
			{
				const TSharedPtr<FJsonObject>* QPObj = nullptr;
				if (!QPVal.IsValid() || !QPVal->TryGetObject(QPObj) || !QPObj || !QPObj->IsValid())
				{
					continue;
				}
				FOutpostNpcQuestPositionDef QP;
				FString QIdStr, ActStr;
				const TArray<TSharedPtr<FJsonValue>>* PosArr = nullptr;
				if ((*QPObj)->TryGetStringField(TEXT("questId"), QIdStr) && !QIdStr.IsEmpty()
					&& (*QPObj)->TryGetArrayField(TEXT("pos"), PosArr) && PosArr && ReadNpcVec3(*PosArr, QP.PosCm))
				{
					QP.QuestId = FName(*QIdStr);
					TArray<FString> ObjIdStrings;
					if ((*QPObj)->TryGetStringArrayField(TEXT("objectiveIds"), ObjIdStrings))
					{
						for (const FString& ObjS : ObjIdStrings)
						{
							if (!ObjS.IsEmpty())
							{
								QP.ObjectiveIds.Add(FName(*ObjS));
							}
						}
					}
					if ((*QPObj)->TryGetNumberField(TEXT("yaw"), Num)) QP.Yaw = static_cast<float>(Num);
					if ((*QPObj)->TryGetStringField(TEXT("activity"), ActStr)) ParseActivity(ActStr, QP.Activity);
					Def.QuestPositions.Add(MoveTemp(QP));
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* SchedArr = nullptr;
		if ((*NObj)->TryGetArrayField(TEXT("schedule"), SchedArr) && SchedArr)
		{
			for (const TSharedPtr<FJsonValue>& SVal : *SchedArr)
			{
				const TSharedPtr<FJsonObject>* SObj = nullptr;
				if (!SVal.IsValid() || !SVal->TryGetObject(SObj) || !SObj || !SObj->IsValid())
				{
					continue;
				}
				FOutpostNpcScheduleStepDef Step;
				FString WpStr, ActStr;
				if ((*SObj)->TryGetStringField(TEXT("workplace"), WpStr) && !WpStr.IsEmpty()) Step.Workplace = FName(*WpStr);
				if (!(*SObj)->TryGetStringField(TEXT("activity"), ActStr) || !ParseActivity(ActStr, Step.Activity))
				{
					if (OutError) *OutError = FString::Printf(TEXT("npc '%s' schedule has invalid activity '%s'"), *IdStr, *ActStr);
					return false;
				}
				if ((*SObj)->TryGetNumberField(TEXT("durationSeconds"), Num)) Step.DurationSeconds = FMath::Max(2.f, static_cast<float>(Num));

				const TArray<TSharedPtr<FJsonValue>>* StepWps = nullptr;
				if ((*SObj)->TryGetArrayField(TEXT("waypoints"), StepWps) && StepWps)
				{
					for (const TSharedPtr<FJsonValue>& PtVal : *StepWps)
					{
						const TArray<TSharedPtr<FJsonValue>>* VecArr = nullptr;
						FVector Pt = FVector::ZeroVector;
						if (PtVal.IsValid() && PtVal->TryGetArray(VecArr) && VecArr && ReadNpcVec3(*VecArr, Pt))
						{
							Step.Waypoints.Add(Pt);
						}
					}
				}
				Def.Schedule.Add(MoveTemp(Step));
			}
		}

		OutFile.Npcs.Add(MoveTemp(Def));
	}

	// Patrol squads
	const TArray<TSharedPtr<FJsonValue>>* SquadsArr = nullptr;
	if (Root->TryGetArrayField(TEXT("patrolSquads"), SquadsArr) && SquadsArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *SquadsArr)
		{
			const TSharedPtr<FJsonObject>* SqObj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(SqObj) || !SqObj || !SqObj->IsValid())
			{
				continue;
			}
			FOutpostPatrolSquadDef Sq;
			FString IdStr, RouteStr;
			if (!(*SqObj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty()
				|| !(*SqObj)->TryGetStringField(TEXT("routeId"), RouteStr) || RouteStr.IsEmpty())
			{
				continue;
			}
			Sq.Id = FName(*IdStr);
			Sq.RouteId = FName(*RouteStr);
			(*SqObj)->TryGetStringField(TEXT("weaponId"), Sq.WeaponId);
			if ((*SqObj)->TryGetNumberField(TEXT("health"), Num)) Sq.Health = FMath::Max(20.f, static_cast<float>(Num));
			if ((*SqObj)->TryGetNumberField(TEXT("attackDamage"), Num)) Sq.AttackDamage = FMath::Max(1.f, static_cast<float>(Num));
			if ((*SqObj)->TryGetNumberField(TEXT("fireIntervalSeconds"), Num)) Sq.FireIntervalSeconds = FMath::Max(0.15f, static_cast<float>(Num));
			if ((*SqObj)->TryGetNumberField(TEXT("walkSpeedCmPerSec"), Num)) Sq.WalkSpeedCmPerSec = FMath::Max(120.f, static_cast<float>(Num));

			TArray<FString> DlgStrings;
			if ((*SqObj)->TryGetStringArrayField(TEXT("dialogLineIds"), DlgStrings))
			{
				for (const FString& S : DlgStrings)
				{
					if (!S.IsEmpty()) Sq.DialogLineIds.Add(FName(*S));
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* MemArr = nullptr;
			if ((*SqObj)->TryGetArrayField(TEXT("members"), MemArr) && MemArr)
			{
				for (const TSharedPtr<FJsonValue>& MVal : *MemArr)
				{
					const TSharedPtr<FJsonObject>* MObj = nullptr;
					FOutpostPatrolMemberDef Mem;
					FString MIdStr;
					if (MVal.IsValid() && MVal->TryGetObject(MObj) && MObj && MObj->IsValid()
						&& (*MObj)->TryGetStringField(TEXT("id"), MIdStr) && !MIdStr.IsEmpty())
					{
						Mem.Id = FName(*MIdStr);
						(*MObj)->TryGetStringField(TEXT("callsign"), Mem.Callsign);
						Sq.Members.Add(MoveTemp(Mem));
					}
				}
			}
			OutFile.PatrolSquads.Add(MoveTemp(Sq));
		}
	}

	return true;
}

bool OutpostNpcRules::ValidateNpcFile(const FOutpostNpcFile& File, const UOutpostDialogData* DialogData, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (File.Limits.MaxCombatNpcs > 15)
	{
		OutErrors.Add(FString::Printf(TEXT("limits.maxCombatNpcs (%d) exceeds design cap of 15"), File.Limits.MaxCombatNpcs));
	}
	if (File.Workplaces.IsEmpty())
	{
		OutErrors.Add(TEXT("No workplaces loaded from fertig.json / extraWorkplaces"));
	}

	TSet<FName> RouteIds;
	for (const FOutpostPatrolRouteDef& R : File.PatrolRoutes)
	{
		RouteIds.Add(R.Id);
		if (R.Waypoints.Num() < 2)
		{
			OutErrors.Add(FString::Printf(TEXT("Patrol route '%s' needs at least 2 waypoints"), *R.Id.ToString()));
		}
		for (const FOutpostPatrolWaypointDef& Wp : R.Waypoints)
		{
			if (Wp.Pos.Z < File.Limits.NestForbiddenBelowZCm)
			{
				OutErrors.Add(FString::Printf(TEXT("Patrol route '%s' enters forbidden nest depth Z=%.0f"), *R.Id.ToString(), Wp.Pos.Z));
			}
		}
	}

	TSet<FName> SeenNpcIds;
	for (const FOutpostNpcDef& N : File.Npcs)
	{
		if (SeenNpcIds.Contains(N.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Duplicate npc id '%s'"), *N.Id.ToString()));
		}
		SeenNpcIds.Add(N.Id);
		if (N.Schedule.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("NPC '%s' has empty schedule"), *N.Id.ToString()));
		}
		for (const FOutpostNpcScheduleStepDef& St : N.Schedule)
		{
			if (!St.Workplace.IsNone() && !File.Workplaces.Contains(St.Workplace))
			{
				OutErrors.Add(FString::Printf(TEXT("NPC '%s' references unknown workplace '%s'"), *N.Id.ToString(), *St.Workplace.ToString()));
			}
		}
		if (DialogData && DialogData->IsLoaded())
		{
			for (FName DlgId : N.DialogLineIds)
			{
				if (!DialogData->FindLineById(DlgId))
				{
					OutErrors.Add(FString::Printf(TEXT("NPC '%s' references unknown dialog line '%s'"), *N.Id.ToString(), *DlgId.ToString()));
				}
			}
		}
	}

	int32 TotalCombatSoldiers = 0;
	for (const FOutpostPatrolSquadDef& Sq : File.PatrolSquads)
	{
		if (!RouteIds.Contains(Sq.RouteId))
		{
			OutErrors.Add(FString::Printf(TEXT("Patrol squad '%s' references unknown route '%s'"), *Sq.Id.ToString(), *Sq.RouteId.ToString()));
		}
		TotalCombatSoldiers += Sq.Members.Num();
		if (DialogData && DialogData->IsLoaded())
		{
			for (FName DlgId : Sq.DialogLineIds)
			{
				if (!DialogData->FindLineById(DlgId))
				{
					OutErrors.Add(FString::Printf(TEXT("Patrol squad '%s' references unknown dialog line '%s'"), *Sq.Id.ToString(), *DlgId.ToString()));
				}
			}
		}
	}

	if (TotalCombatSoldiers > File.Limits.MaxCombatNpcs)
	{
		OutErrors.Add(FString::Printf(TEXT("Total patrol combat soldiers (%d) exceeds maxCombatNpcs (%d)"), TotalCombatSoldiers, File.Limits.MaxCombatNpcs));
	}

	return OutErrors.IsEmpty();
}

// ============================================================================
// AOutpostNpc (placeholder shapes matching AOutpostCharacter + NavMesh AI)
// ============================================================================

AOutpostNpc::AOutpostNpc()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(12.f);
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	// Never block player movement, camera, or player weapon shots.
	GetCapsuleComponent()->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 480.f, 0.f);
	Move->MaxWalkSpeed = 300.f;
	Move->MaxAcceleration = 2000.f;
	Move->UpdateNavAgent(*GetCapsuleComponent());

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetCapsuleComponent());

	LeftHandPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftHand"));
	LeftHandPivot->SetupAttachment(BodyRoot);
	LeftHandPivot->SetRelativeLocation(FVector(28.f, -26.f, 22.f));

	RightHandPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightHand"));
	RightHandPivot->SetupAttachment(BodyRoot);
	RightHandPivot->SetRelativeLocation(FVector(28.f, 26.f, 22.f));

	MuzzleFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
	MuzzleFlash->SetupAttachment(RightHandPivot);
	MuzzleFlash->SetRelativeLocation(FVector(70.f, 0.f, 4.f));
	MuzzleFlash->SetLightColor(FLinearColor(1.f, 0.72f, 0.35f));
	MuzzleFlash->SetAttenuationRadius(600.f);
	MuzzleFlash->SetCastShadows(false);
	MuzzleFlash->SetIntensity(0.f);
}

void AOutpostNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostNpc, RepState);
}

void AOutpostNpc::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildPlaceholderBody();
		TryBuildRealNpcCharacter();
	}
	else if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetVisibility(false, true);
		SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		SkelMesh->SetComponentTickEnabled(false);
	}
	StuckCheckPos = GetActorLocation();
}

void AOutpostNpc::TryBuildRealNpcCharacter()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USkeletalMesh* SpareMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(OutpostCharacterAnimRules::SpareMeshPath);
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SpareMesh || !SkelMesh)
	{
		return;
	}

	const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	SkelMesh->SetSkeletalMesh(SpareMesh, true);
	SkelMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half), FRotator::ZeroRotator);
	SkelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkelMesh->SetGenerateOverlapEvents(false);
	SkelMesh->SetCanEverAffectNavigation(false);
	SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	SkelMesh->bEnableUpdateRateOptimizations = true;
	SkelMesh->OnAnimUpdateRateParamsCreated.BindLambda([](FAnimUpdateRateParameters* Params)
	{
		OutpostCharacterAnimRules::ConfigureCharacterUro(Params, false);
	});
	SkelMesh->SetAnimInstanceClass(UOutpostCharacterAnimInstance::StaticClass());
	SkelMesh->SetVisibility(true, true);

	if (USkeletalMesh* RifleMesh = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(OutpostCharacterAnimRules::RifleMeshPath))
	{
		NpcRealWeaponMesh = NewObject<USkeletalMeshComponent>(this);
		NpcRealWeaponMesh->SetupAttachment(SkelMesh, FName(TEXT("hand_r")));
		NpcRealWeaponMesh->SetSkeletalMesh(RifleMesh, true);
		NpcRealWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NpcRealWeaponMesh->SetGenerateOverlapEvents(false);
		NpcRealWeaponMesh->SetCanEverAffectNavigation(false);
		NpcRealWeaponMesh->SetRelativeTransform(OutpostCharacterAnimRules::ComputeSocketLocalToBone(
			OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
			OutpostCharacterAnimRules::GetSpareRestHandRCS()));
		NpcRealWeaponMesh->SetVisibility(RepState.bHasWeapon);
		NpcRealWeaponMesh->RegisterComponent();
		NpcRifleFireAnim = OutpostEnemyAnimRules::TryLoadOptionalAsset<UAnimSequence>(OutpostCharacterAnimRules::RifleFireAnimPath);
	}
	else if (WeaponMesh)
	{
		// Finding 5: If SK_Rifle is not imported yet, keep placeholder WeaponMesh mounted on hand_r instead of hiding it!
		WeaponMesh->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("hand_r")));
		WeaponMesh->SetRelativeTransform(OutpostCharacterAnimRules::ComputeSocketLocalToBone(
			OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
			OutpostCharacterAnimRules::GetSpareRestHandRCS()));
		WeaponMesh->SetVisibility(RepState.bHasWeapon && !RepState.bDead);
	}

	bUsingRealNpcModel = true;
	RebuildNpcModularAppearance();
	if (BodyRoot)
	{
		BodyRoot->SetVisibility(false, true);
	}
	if (WeaponMesh && NpcRealWeaponMesh)
	{
		WeaponMesh->SetVisibility(false);
	}
}

void AOutpostNpc::RebuildNpcModularAppearance()
{
	if (!bUsingRealNpcModel || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh)
	{
		return;
	}
	const FName EffectiveId = !RepState.NpcId.IsNone() ? RepState.NpcId : NpcId;
	const EOutpostNpcRole EffectiveRole = !RepState.NpcId.IsNone() ? RepState.Role : Role;
	if (bHasBuiltNpcModulesOnce && AppliedVisualNpcId == EffectiveId && AppliedVisualNpcRole == EffectiveRole)
	{
		ApplyNpcArmorTints();
		return;
	}
	bHasBuiltNpcModulesOnce = true;
	AppliedVisualNpcId = EffectiveId;
	AppliedVisualNpcRole = EffectiveRole;

	for (USkeletalMeshComponent* OldComp : NpcArmorSlotMeshes)
	{
		if (OldComp)
		{
			OldComp->DestroyComponent();
		}
	}
	NpcArmorSlotMeshes.Reset();
	NpcTintMaterials.Reset();

	// Finding 5: Select role-appropriate spare/modules AFTER RepState.NpcId & RepState.Role are populated (on server AND clients).
	const FOutpostCharacterAppearanceConfig Cfg = OutpostCharacterAnimRules::BuildNpcAppearanceConfig(
		EffectiveId, EffectiveRole, RepState.ArmorColor, RepState.AccentColor);

	for (int32 i = 0; i < static_cast<int32>(EOutpostCharacterArmorSlot::Count); ++i)
	{
		if (USkeletalMesh* SlotAsset = OutpostEnemyAnimRules::TryLoadOptionalAsset<USkeletalMesh>(Cfg.ArmorSlotMeshPaths[i]))
		{
			USkeletalMeshComponent* Comp = NewObject<USkeletalMeshComponent>(this);
			Comp->SetupAttachment(SkelMesh);
			Comp->SetSkeletalMesh(SlotAsset, true);
			Comp->SetLeaderPoseComponent(SkelMesh);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetGenerateOverlapEvents(false);
			Comp->SetCanEverAffectNavigation(false);
			Comp->RegisterComponent();
			NpcArmorSlotMeshes.Add(Comp);

			for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
			{
				if (UMaterialInstanceDynamic* Mid = Comp->CreateAndSetMaterialInstanceDynamic(m))
				{
					NpcTintMaterials.Add(Mid);
				}
			}
		}
	}

	// Finding 3: Never render SK_Spare underneath modular parts; keep leader invisible while ticking pose & bones!
	bHasNpcModularArmorMeshes = !NpcArmorSlotMeshes.IsEmpty();
	SkelMesh->SetRenderInMainPass(!bHasNpcModularArmorMeshes);
	SkelMesh->SetRenderInDepthPass(!bHasNpcModularArmorMeshes);
	SkelMesh->SetCastShadow(!bHasNpcModularArmorMeshes);
	SkelMesh->VisibilityBasedAnimTickOption = bHasNpcModularArmorMeshes
		? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
		: EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	if (!bHasNpcModularArmorMeshes)
	{
		for (int32 m = 0; m < SkelMesh->GetNumMaterials(); ++m)
		{
			if (UMaterialInstanceDynamic* Mid = SkelMesh->CreateAndSetMaterialInstanceDynamic(m))
			{
				NpcTintMaterials.Add(Mid);
			}
		}
	}
	ApplyNpcArmorTints();
}

bool AOutpostNpc::HasVisibleWeaponVisual() const
{
	if (NpcRealWeaponMesh && NpcRealWeaponMesh->IsVisible())
	{
		return true;
	}
	return WeaponMesh && WeaponMesh->IsVisible();
}

void AOutpostNpc::ApplyNpcArmorTints()
{
	for (UMaterialInstanceDynamic* Mid : NpcTintMaterials)
	{
		if (Mid)
		{
			Mid->SetVectorParameterValue(FName(TEXT("Ochre")), RepState.ArmorColor);
			Mid->SetVectorParameterValue(FName(TEXT("Bronze")), RepState.AccentColor);
		}
	}
}

void AOutpostNpc::BuildPlaceholderBody()
{
	using namespace OutpostShapes;
	const FLinearColor Armor = RepState.ArmorColor;
	const FLinearColor Accent = RepState.AccentColor;
	const FLinearColor Cloth(0.07f, 0.07f, 0.08f);
	const FLinearColor Steel(0.11f, 0.11f, 0.12f);

	// Same placeholder proportions as AOutpostCharacter so visuals remain consistent until 3D characters drop in.
	Add(this, BodyRoot, EShape::Cube, FVector(0, 0, 26), FVector(34, 50, 58), Armor);
	Add(this, BodyRoot, EShape::Cube, FVector(18, 0, 34), FVector(8, 22, 26), Accent);
	Add(this, BodyRoot, EShape::Sphere, FVector(0, 0, 74), FVector(30, 28, 34), Armor);
	Add(this, BodyRoot, EShape::Cube, FVector(13, 0, 75), FVector(8, 22, 7), Accent);
	Add(this, BodyRoot, EShape::Sphere, FVector(0, -33, 48), FVector(30, 24, 26), Armor);
	Add(this, BodyRoot, EShape::Sphere, FVector(0, 33, 48), FVector(30, 24, 26), Armor);
	Add(this, BodyRoot, EShape::Cube, FVector(0, -13, -45), FVector(20, 18, 88), Cloth);
	Add(this, BodyRoot, EShape::Cube, FVector(0, 13, -45), FVector(20, 18, 88), Cloth);

	Add(this, LeftHandPivot, EShape::Sphere, FVector::ZeroVector, FVector(12, 12, 12), Cloth);
	Add(this, RightHandPivot, EShape::Sphere, FVector::ZeroVector, FVector(12, 12, 12), Cloth);

	WeaponMesh = Add(this, RightHandPivot, EShape::Cube, FVector(26, 0, 2), FVector(64, 6, 10), Steel);
	WeaponMesh->SetVisibility(RepState.bHasWeapon);

	CrateMesh = Add(this, BodyRoot, EShape::Cube, FVector(36, 0, 22), FVector(34, 44, 30), FLinearColor(0.36f, 0.30f, 0.20f));
	CrateMesh->SetVisibility(RepState.bHasCrate);
}

void AOutpostNpc::InitializeWorker(const FOutpostNpcDef& Def, const FOutpostNpcWorkplaceDef* InitialWorkplace)
{
	NpcId = Def.Id;
	SquadId = NAME_None;
	Role = Def.Role;
	DialogLineIds = Def.DialogLineIds;
	Schedule = Def.Schedule;
	ScheduleIndex = 0;
	ScheduleWaypointIndex = 0;
	ScheduleTimer = 0.f;
	WalkSpeedCmPerSec = 260.f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeedCmPerSec;

	RepState.NpcId = Def.Id;
	RepState.Role = Def.Role;
	RepState.DisplayName = Def.DisplayName;
	RepState.ArmorColor = Def.ArmorColor;
	RepState.AccentColor = Def.AccentColor;
	RepState.bHasWeapon = !Def.WeaponId.IsEmpty();
	RepState.bDead = false;
	RepState.Health = 120.f;
	RepState.RifleGeneration = 1;

	if (InitialWorkplace)
	{
		RepState.TargetYaw = InitialWorkplace->Yaw;
		RepState.bHasHandTargets = InitialWorkplace->bHasHandTargets;
		RepState.LeftHandTargetCm = InitialWorkplace->LeftHandCm;
		RepState.RightHandTargetCm = InitialWorkplace->RightHandCm;
	}
	if (!Schedule.IsEmpty())
	{
		SetActivity(Schedule[0].Activity);
	}
	OnRep_RepState();
	ForceNetUpdate();
}

void AOutpostNpc::InitializePatrolSoldier(
	const FOutpostPatrolSquadDef& SquadDef,
	const FOutpostPatrolMemberDef& MemberDef,
	const FOutpostPatrolRouteDef& RouteDef,
	int32 SlotInSquad,
	uint8 InRifleGeneration)
{
	NpcId = MemberDef.Id;
	SquadId = SquadDef.Id;
	Role = EOutpostNpcRole::PatrolSoldier;
	DialogLineIds = SquadDef.DialogLineIds;
	PatrolRoute = RouteDef;
	PatrolWaypointIndex = 0;
	PatrolRestTimer = 0.f;
	SquadSlotIndex = SlotInSquad;
	AttackDamage = SquadDef.AttackDamage;
	FireIntervalSeconds = SquadDef.FireIntervalSeconds;
	WalkSpeedCmPerSec = SquadDef.WalkSpeedCmPerSec;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeedCmPerSec;

	RepState.NpcId = MemberDef.Id;
	RepState.Role = EOutpostNpcRole::PatrolSoldier;
	RepState.DisplayName = MemberDef.Callsign;
	RepState.ArmorColor = FLinearColor(0.20f, 0.22f, 0.18f);
	RepState.AccentColor = FLinearColor(0.65f, 0.42f, 0.12f);
	RepState.bHasWeapon = true;
	RepState.bHasCrate = false;
	RepState.bHasHandTargets = false;
	RepState.bDead = false;
	RepState.Health = SquadDef.Health;
	RepState.RifleGeneration = InRifleGeneration;
	SetActivity(EOutpostNpcActivity::Patrolling);
	OnRep_RepState();
	ForceNetUpdate();
}

void AOutpostNpc::SetSimLod(EOutpostNpcSimLod NewLod)
{
	if (RepState.SimLod == NewLod)
	{
		return;
	}
	RepState.SimLod = NewLod;
	const float NewFreq = (NewLod == EOutpostNpcSimLod::Full) ? 12.f : (NewLod == EOutpostNpcSimLod::Simplified ? 4.f : 1.f);
	SetNetUpdateFrequency(NewFreq);
	ForceNetUpdate();
}

void AOutpostNpc::SetActivity(EOutpostNpcActivity NewActivity)
{
	if (RepState.Activity != NewActivity)
	{
		RepState.Activity = NewActivity;
		RepState.bHasCrate = (NewActivity == EOutpostNpcActivity::CarryingCrates);
		ForceNetUpdate();
	}
}

bool AOutpostNpc::IsDunmoreNpc() const
{
	return NpcId == FName(TEXT("dunmore"))
		|| NpcId.ToString().Contains(TEXT("dunmore"), ESearchCase::IgnoreCase)
		|| RepState.DisplayName.Contains(TEXT("Dunmore"), ESearchCase::IgnoreCase);
}

void AOutpostNpc::ApplyEnemyDamage(float Damage)
{
	if (!HasAuthority() || RepState.bDead || Damage <= 0.f)
	{
		return;
	}
	// HW1 Nachtrag P7: Dunmore never dies; he drops briefly, calls R-02, and stands back up after a few seconds.
	if (IsDunmoreNpc())
	{
		RepState.Health = FMath::Max(1.f, RepState.Health - Damage);
		if (RepState.Health <= 1.f && DunmoreDownedRecoveryTimer <= 0.f)
		{
			bDunmoreWaveDownedOnce = true;
			DunmoreDownedRecoveryTimer = 5.0f;
			SetActivity(EOutpostNpcActivity::RecoveringRifle);
			ForceNetUpdate();
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
			{
				Dialog->TriggerDialog(TEXT("Dialog.Callout.DunmoreDown"));
			}
		}
		return;
	}
	RepState.Health = FMath::Max(0.f, RepState.Health - Damage);
	if (RepState.Health <= 0.f)
	{
		RepState.bDead = true;
		SetActivity(EOutpostNpcActivity::Dead);
		GetCharacterMovement()->DisableMovement();
		ForceNetUpdate();
		UE_LOG(LogTemp, Display, TEXT("outpost.Npc: patrol soldier '%s' (%s, rifle gen %d) fell in combat"),
			*RepState.DisplayName, *NpcId.ToString(), RepState.RifleGeneration);
	}
}

void AOutpostNpc::TriggerRifleRecovery(float DurationSeconds)
{
	if (!HasAuthority() || RepState.bDead)
	{
		return;
	}
	RecoveryTimer = FMath::Max(1.f, DurationSeconds);
	SetActivity(EOutpostNpcActivity::RecoveringRifle);
}

void AOutpostNpc::MulticastNpcShot_Implementation(FVector_NetQuantize EndPoint)
{
	if (GetNetMode() == NM_DedicatedServer || !RightHandPivot)
	{
		return;
	}
	FlashTimer = 0.08f;
	if (MuzzleFlash)
	{
		MuzzleFlash->SetIntensity(6500.f);
	}
	if (NpcRealWeaponMesh && NpcRifleFireAnim)
	{
		NpcRealWeaponMesh->PlayAnimation(NpcRifleFireAnim, false);
	}
	const FVector From = RightHandPivot->GetComponentLocation() + GetActorForwardVector() * 65.f;
	OutpostShapes::Tracer(GetWorld(), From, EndPoint);
	UOutpostAudio::PlayWeaponShot(this, TEXT("rifle"), FName(TEXT("assault_rifle")), EOutpostShotSourceKind::Companion, &From, 0.65f);
}

void AOutpostNpc::OnRep_RepState()
{
	if (bUsingRealNpcModel)
	{
		RebuildNpcModularAppearance();
	}
	if (WeaponMesh)
	{
		WeaponMesh->SetVisibility((!NpcRealWeaponMesh) && RepState.bHasWeapon && !RepState.bDead);
	}
	if (NpcRealWeaponMesh)
	{
		NpcRealWeaponMesh->SetVisibility(RepState.bHasWeapon && !RepState.bDead);
	}
	if (CrateMesh)
	{
		CrateMesh->SetVisibility(RepState.bHasCrate);
	}
}

bool AOutpostNpc::TrySafeTeleportToNav(const FVector& DesiredLocation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float CapHalfHeight = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f;
	const float CapRadius = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	const FCollisionShape FullCapsule = FCollisionShape::MakeCapsule(CapRadius, CapHalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostNpcSafeRescue), false, this);

	const FVector Current = GetActorLocation();
	FVector Candidate = DesiredLocation;
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(DesiredLocation, Projected, FVector(220.f, 220.f, 240.f), &GetNavAgentPropertiesRef()))
		{
			Candidate = Projected.Location;
		}
	}

	// Snap ONLY to genuinely upward-facing walkable ground (Normal.Z >= 0.70), never walls or ceilings.
	FHitResult GroundHit;
	if (World->LineTraceSingleByChannel(GroundHit, Candidate + FVector(0.f, 0.f, 120.f), Candidate - FVector(0.f, 0.f, 220.f), ECC_WorldStatic, Params)
		&& GroundHit.ImpactNormal.Z >= 0.70f)
	{
		Candidate.Z = GroundHit.ImpactPoint.Z + CapHalfHeight + 1.5f;
	}
	else
	{
		Candidate.Z = DesiredLocation.Z + CapHalfHeight + 1.5f;
	}

	// Review b69f198 Finding 10: NEVER teleport through a wall, even during stuck recovery!
	if (World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_WorldStatic, FullCapsule, Params))
	{
		return false;
	}
	FHitResult PathWallHit;
	if (World->SweepSingleByChannel(PathWallHit, Current, Candidate, FQuat::Identity, ECC_WorldStatic, FullCapsule, Params)
		&& PathWallHit.bBlockingHit && PathWallHit.ImpactNormal.Z < 0.70f)
	{
		// Wall stands between current position and rescue candidate — forbid wall-crossing rescue and force NavMesh repath.
		BlockedMoveCount++;
		RepathTimer = 0.f;
		PathPoints.Reset();
		PathIndex = 0;
		return false;
	}

	const bool bMoved = SetActorLocation(Candidate, false, nullptr, ETeleportType::TeleportPhysics);
	if (bMoved)
	{
		VerifyPostMoveIntegrity(Current, GetActorLocation(), DesiredLocation);
	}
	return bMoved;
}

void AOutpostNpc::VerifyPostMoveIntegrity(const FVector& PrevPos, const FVector& ActualNewPos, const FVector& Goal)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float CapHalfHeight = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f;
	const float CapRadius = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	// Full capsule inset by 1.5 cm solely to avoid grazing-contact false positives with flat floor beneath feet.
	const FCollisionShape InnerCapsule = FCollisionShape::MakeCapsule(FMath::Max(10.f, CapRadius - 1.5f), FMath::Max(20.f, CapHalfHeight - 1.5f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OutpostNpcIntegrityCheck), false, this);

	bool bPenetrated = false;
	FHitResult PenHit;
	if (World->OverlapBlockingTestByChannel(ActualNewPos, FQuat::Identity, ECC_WorldStatic, InnerCapsule, Params))
	{
		bPenetrated = true;
		// Capture hit details for diagnostics.
		World->SweepSingleByChannel(PenHit, PrevPos, ActualNewPos, FQuat::Identity, ECC_WorldStatic, InnerCapsule, Params);
	}
	else if (FVector::DistSquared(PrevPos, ActualNewPos) > FMath::Square(2.f))
	{
		if (World->SweepSingleByChannel(PenHit, PrevPos, ActualNewPos, FQuat::Identity, ECC_WorldStatic, InnerCapsule, Params)
			&& PenHit.bBlockingHit && !PenHit.bStartPenetrating && PenHit.ImpactNormal.Z < 0.70f && PenHit.Time < 0.98f)
		{
			bPenetrated = true;
		}
	}

	if (bPenetrated)
	{
		WallPenetrationCount++;
		if (CollisionDiagnostics.Num() < 16)
		{
			const FString Diag = DescribeNpcCollisionHit(NpcId, ActualNewPos, Goal, PenHit);
			CollisionDiagnostics.Add(FString::Printf(TEXT("PENETRATION: %s"), *Diag));
			UE_LOG(LogTemp, Error, TEXT("outpost.Npc PENETRATION #%d: %s"), WallPenetrationCount, *Diag);
		}
	}
}

bool AOutpostNpc::MoveTowardGoalNavMesh(
	const FVector& Goal,
	float DeltaSeconds,
	float AcceptanceCm,
	bool bSimplifiedStep,
	const TArray<FVector>& PlayerLocations,
	float YieldRadiusCm)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector Current = GetActorLocation();
	const FVector ToGoal = Goal - Current;
	if (ToGoal.Size2D() <= AcceptanceCm && FMath::Abs(ToGoal.Z) <= 180.f)
	{
		StuckElapsed = 0.f;
		StuckCheckPos = Current;
		return true;
	}

	// Recompute NavMesh path periodically when goal changes or path finishes; apply exponential backoff on failure (Finding 14).
	RepathTimer -= DeltaSeconds;
	const bool bGoalMoved = FVector::DistSquared(Goal, LastPathGoal) > FMath::Square(150.f);
	if (RepathTimer <= 0.f || bGoalMoved || (!bLastPathFailed && !PathPoints.IsValidIndex(PathIndex)))
	{
		LastPathGoal = Goal;
		if (UNavigationPath* NavPath = UNavigationSystemV1::FindPathToLocationSynchronously(World, Current, Goal, this))
		{
			if (NavPath->IsValid() && NavPath->PathPoints.Num() >= 2)
			{
				PathPoints = NavPath->PathPoints;
				PathIndex = 1;
				bLastPathFailed = false;
				ConsecutivePathFailures = 0;
				RepathTimer = bSimplifiedStep ? 1.5f : 0.75f;
			}
			else
			{
				PathPoints.Reset();
				PathIndex = 0;
				bLastPathFailed = true;
				ConsecutivePathFailures = FMath::Min(ConsecutivePathFailures + 1, 4);
				RepathTimer = FMath::Min(6.0f, 1.0f * static_cast<float>(1 << FMath::Min(ConsecutivePathFailures, 3)));
			}
		}
		else
		{
			PathPoints.Reset();
			PathIndex = 0;
			bLastPathFailed = true;
			ConsecutivePathFailures = FMath::Min(ConsecutivePathFailures + 1, 4);
			RepathTimer = FMath::Min(6.0f, 1.0f * static_cast<float>(1 << FMath::Min(ConsecutivePathFailures, 3)));
		}
	}

	while (PathPoints.IsValidIndex(PathIndex))
	{
		const FVector DeltaWp = PathPoints[PathIndex] - Current;
		if (DeltaWp.Size2D() <= 90.f && FMath::Abs(DeltaWp.Z) <= 160.f)
		{
			PathIndex++;
		}
		else
		{
			break;
		}
	}

	const FVector StepTarget = PathPoints.IsValidIndex(PathIndex) ? PathPoints[PathIndex] : Goal;
	FVector Dir = (StepTarget - Current).GetSafeNormal2D();

	// Yield gently to nearby players so NPCs never block corridors or doorways.
	for (const FVector& PlayerLoc : PlayerLocations)
	{
		const FVector Yield = OutpostNpcRules::ComputePlayerYieldVector(Current, PlayerLoc, YieldRadiusCm);
		if (!Yield.IsNearlyZero())
		{
			Dir = (Dir + Yield * 1.15f).GetSafeNormal2D();
		}
	}

	if (Dir.IsNearlyZero())
	{
		return false;
	}

	const float StepDist = FMath::Min(WalkSpeedCmPerSec * FMath::Max(0.01f, DeltaSeconds), (StepTarget - Current).Size2D());
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float CapHalfHeight = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f;
	const float CapRadius = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	// Review b69f198 Finding 10: check the FULL capsule against ECC_WorldStatic, accept ONLY upward-facing ground (Normal.Z >= 0.70),
	// and separate blocked attempts (BlockedMoveCount) from genuine wall overlaps/penetrations (WallPenetrationCount).
	const FCollisionShape FullCapsule = FCollisionShape::MakeCapsule(CapRadius, CapHalfHeight);
	FCollisionQueryParams SweepParams(SCENE_QUERY_STAT(OutpostNpcWallCheck), false, this);

	auto SnapToWalkableGround = [&](FVector& InOutPos) -> bool
	{
		const float TraceTopZ = FMath::Min(static_cast<float>(Current.Z) + 45.f, static_cast<float>(InOutPos.Z) + 65.f);
		const FVector Start(InOutPos.X, InOutPos.Y, TraceTopZ);
		const FVector End(InOutPos.X, InOutPos.Y, static_cast<float>(Current.Z) - 180.f);
		FHitResult GroundHit;
		if (World->LineTraceSingleByChannel(GroundHit, Start, End, ECC_WorldStatic, SweepParams)
			&& GroundHit.ImpactNormal.Z >= 0.70f)
		{
			InOutPos.Z = GroundHit.ImpactPoint.Z + CapHalfHeight + 1.5f;
			return true;
		}
		return false;
	};

	auto TryResolveFullCapsuleStep = [&](const FVector& From, FVector& InOutTo, FHitResult& OutHit) -> bool
	{
		FHitResult DirectHit;
		const bool bDirectBlocked = World->SweepSingleByChannel(DirectHit, From, InOutTo, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams);
		if (!bDirectBlocked && !World->OverlapBlockingTestByChannel(InOutTo, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams))
		{
			return true;
		}

		// Allow genuine walkable step-up (<= 32 cm) only when full-capsule lift, horizontal sweep, and downward landing on upward floor all succeed.
		constexpr float MaxStepUpCm = 32.f;
		const FVector LiftedFrom = From + FVector(0.f, 0.f, MaxStepUpCm);
		const FVector LiftedTo = FVector(InOutTo.X, InOutTo.Y, From.Z + MaxStepUpCm);
		FHitResult UpHit, AcrossHit, DownHit;
		if (!World->SweepSingleByChannel(UpHit, From, LiftedFrom, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams)
			&& !World->SweepSingleByChannel(AcrossHit, LiftedFrom, LiftedTo, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams))
		{
			FVector Landed = LiftedTo;
			if (World->SweepSingleByChannel(DownHit, LiftedTo, LiftedTo - FVector(0.f, 0.f, MaxStepUpCm + 48.f), FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams))
			{
				if (DownHit.ImpactNormal.Z >= 0.70f)
				{
					Landed = DownHit.Location + FVector(0.f, 0.f, 1.5f);
					if (!World->OverlapBlockingTestByChannel(Landed, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams))
					{
						InOutTo = Landed;
						return true;
					}
				}
			}
			else if (!World->OverlapBlockingTestByChannel(InOutTo, FQuat::Identity, ECC_WorldStatic, FullCapsule, SweepParams))
			{
				return true;
			}
		}

		OutHit = DirectHit;
		return false;
	};

	auto RecordObstacleDiagnostic = [&](const FHitResult& Hit)
	{
		if (CollisionDiagnostics.Num() >= 16)
		{
			return;
		}
		const FString BucketKey = FString::Printf(TEXT("%s_%d_%d_%s"),
			*NpcId.ToString(),
			FMath::RoundToInt(Hit.ImpactPoint.X / 200.f),
			FMath::RoundToInt(Hit.ImpactPoint.Y / 200.f),
			Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("none"));
		if (!LoggedCollisionKeys.Contains(BucketKey))
		{
			LoggedCollisionKeys.Add(BucketKey);
			const FString Diag = DescribeNpcCollisionHit(NpcId, Current, Goal, Hit);
			CollisionDiagnostics.Add(Diag);
			UE_LOG(LogTemp, Warning, TEXT("outpost.Npc blocked: %s"), *Diag);
		}
	};

	const float TargetZ = FMath::FInterpTo(static_cast<float>(Current.Z), static_cast<float>(StepTarget.Z + CapHalfHeight), DeltaSeconds, 6.f);
	FVector NextPos(Current.X + Dir.X * StepDist, Current.Y + Dir.Y * StepDist, TargetZ);
	SnapToWalkableGround(NextPos);

	FHitResult BlockHit;
	if (!TryResolveFullCapsuleStep(Current, NextPos, BlockHit))
	{
		BlockedMoveCount++;
		RecordObstacleDiagnostic(BlockHit);
		// Try steering 45/90/135 deg around local cover or 3D props using the same full-capsule check.
		bool bFoundDetour = false;
		static constexpr float DetourAngles[] = { 45.f, -45.f, 90.f, -90.f, 135.f, -135.f };
		for (float Deg : DetourAngles)
		{
			const FVector AltDir = Dir.RotateAngleAxis(Deg, FVector::UpVector);
			FVector AltPos(Current.X + AltDir.X * StepDist, Current.Y + AltDir.Y * StepDist, Current.Z);
			SnapToWalkableGround(AltPos);
			FHitResult DetourHit;
			if (TryResolveFullCapsuleStep(Current, AltPos, DetourHit))
			{
				NextPos = AltPos;
				Dir = AltDir;
				bFoundDetour = true;
				break;
			}
		}
		if (!bFoundDetour)
		{
			// Request fresh NavMesh route around obstacle; never teleport through a wall.
			RepathTimer = 0.f;
			StuckElapsed += DeltaSeconds;
			if (StuckElapsed >= 4.0f)
			{
				if (TrySafeTeleportToNav(StepTarget))
				{
					StuckElapsed = 0.f;
					StuckCheckPos = GetActorLocation();
					PathPoints.Reset();
					PathIndex = 0;
				}
				else
				{
					UnresolvedStuckCount++;
					StuckElapsed = 0.f;
				}
			}
			return false;
		}
	}

	SetActorLocationAndRotation(NextPos, Dir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	VerifyPostMoveIntegrity(Current, GetActorLocation(), Goal);

	if (FVector::DistSquared2D(NextPos, StuckCheckPos) > FMath::Square(35.f))
	{
		StuckCheckPos = NextPos;
		StuckElapsed = 0.f;
	}
	else
	{
		StuckElapsed += DeltaSeconds;
		if (StuckElapsed >= 6.0f)
		{
			if (TrySafeTeleportToNav(StepTarget))
			{
				StuckElapsed = 0.f;
				StuckCheckPos = GetActorLocation();
			}
			else
			{
				UnresolvedStuckCount++;
				StuckElapsed = 0.f;
			}
		}
	}
	return false;
}

void AOutpostNpc::SetQuestOverridePose(bool bEnable, const FVector& PosCm, float Yaw, EOutpostNpcActivity Activity)
{
	const bool bChanged = (bHasQuestOverridePose != bEnable)
		|| (bEnable && (FVector::DistSquared(QuestOverridePosCm, PosCm) > FMath::Square(50.f) || QuestOverrideActivity != Activity));
	bHasQuestOverridePose = bEnable;
	QuestOverridePosCm = PosCm;
	QuestOverrideYaw = Yaw;
	QuestOverrideActivity = Activity;
	if (bEnable && bChanged)
	{
		SetActorLocationAndRotation(PosCm + FVector(0.f, 0.f, 92.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		RepState.TargetYaw = Yaw;
		RepState.bHasHandTargets = false;
		SetActivity(Activity);
		PathPoints.Reset();
		PathIndex = 0;
		StuckElapsed = 0.f;
		StuckCheckPos = GetActorLocation();
	}
}

void AOutpostNpc::StepWorkerSchedule(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations)
{
	if (bHasQuestOverridePose)
	{
		RepState.TargetYaw = QuestOverrideYaw;
		SetActorRotation(FRotator(0.f, QuestOverrideYaw, 0.f));
		SetActivity(QuestOverrideActivity);
		return;
	}
	if (Schedule.IsEmpty())
	{
		return;
	}
	const UOutpostNpcData* Data = UOutpostNpcData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	const FOutpostNpcScheduleStepDef& Step = Schedule[ScheduleIndex % Schedule.Num()];
	const bool bSimplified = (RepState.SimLod != EOutpostNpcSimLod::Full);

	// Crate carriers walk their waypoint loop while visibly holding a crate.
	if (!Step.Waypoints.IsEmpty())
	{
		SetActivity(Step.Activity);
		const FVector Target = Step.Waypoints[ScheduleWaypointIndex % Step.Waypoints.Num()];
		if (MoveTowardGoalNavMesh(Target, DeltaSeconds, 110.f, bSimplified, PlayerLocations, Limits.PlayerYieldRadiusCm))
		{
			ScheduleWaypointIndex++;
			// Review a736475 Finding 10: count crate carrier loop waypoints separately from patrol soldier waypoints.
			CrateCarrierWaypointsReachedCount++;
			if (ScheduleWaypointIndex >= Step.Waypoints.Num())
			{
				ScheduleWaypointIndex = 0;
				ScheduleTimer = 0.f;
				ScheduleIndex = (ScheduleIndex + 1) % Schedule.Num();
				ScheduleTransitionCount++;
			}
		}
		return;
	}

	const FOutpostNpcWorkplaceDef* Wp = Data->FindWorkplace(Step.Workplace);
	if (!Wp)
	{
		return;
	}

	// Walk to workplace over NavMesh, then perform the named activity with hand targets from fertig.json.
	if (!MoveTowardGoalNavMesh(Wp->StandCm, DeltaSeconds, 85.f, bSimplified, PlayerLocations, Limits.PlayerYieldRadiusCm))
	{
		SetActivity(EOutpostNpcActivity::Walking);
		return;
	}

	RepState.TargetYaw = Wp->Yaw;
	RepState.bHasHandTargets = Wp->bHasHandTargets;
	RepState.LeftHandTargetCm = Wp->LeftHandCm;
	RepState.RightHandTargetCm = Wp->RightHandCm;
	SetActorRotation(FRotator(0.f, Wp->Yaw, 0.f));
	SetActivity(Step.Activity);

	// Even when standing at a workstation, yield briefly if a player walks directly into our spot.
	for (const FVector& PlayerLoc : PlayerLocations)
	{
		const FVector Yield = OutpostNpcRules::ComputePlayerYieldVector(GetActorLocation(), PlayerLoc, Limits.PlayerYieldRadiusCm * 0.65f);
		if (!Yield.IsNearlyZero())
		{
			const FVector SidePos = GetActorLocation() + Yield * 40.f * DeltaSeconds;
			FCollisionQueryParams SweepParams(SCENE_QUERY_STAT(OutpostNpcYield), false, this);
			if (!GetWorld()->SweepTestByChannel(GetActorLocation(), SidePos, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(28.f, 72.f), SweepParams))
			{
				SetActorLocation(SidePos, false, nullptr, ETeleportType::TeleportPhysics);
			}
			break;
		}
	}

	ScheduleTimer += DeltaSeconds;
	if (ScheduleTimer >= Step.DurationSeconds)
	{
		ScheduleTimer = 0.f;
		ScheduleIndex = (ScheduleIndex + 1) % Schedule.Num();
		ScheduleTransitionCount++;
	}
}

FVector AOutpostNpc::CurrentPatrolAnchor() const
{
	if (PatrolRoute.Waypoints.IsEmpty())
	{
		return PatrolRoute.SpawnPoint;
	}
	return PatrolRoute.Waypoints[PatrolWaypointIndex % PatrolRoute.Waypoints.Num()].Pos;
}

bool AOutpostNpc::HasLineOfSightToEnemy(const AOutpostEnemy* Enemy) const
{
	UWorld* World = GetWorld();
	if (!World || !Enemy || !Enemy->IsAlive())
	{
		return false;
	}
	// Solid walls and cover block patrol rifles (ECC_WorldStatic), while friendly squadmates do not block each other's LOS.
	FCollisionQueryParams LosQuery(SCENE_QUERY_STAT(OutpostNpcCombatLOS), false, this);
	LosQuery.AddIgnoredActor(Enemy);
	const FVector EyeStart = GetActorLocation() + FVector(0.f, 0.f, 55.f);
	const FVector TargetAim = Enemy->GetActorLocation() + FVector(0.f, 0.f, 45.f);
	return !World->LineTraceTestByChannel(EyeStart, TargetAim, ECC_WorldStatic, LosQuery);
}

bool AOutpostNpc::IsPatrolTargetStillValid(const AOutpostEnemy* Enemy, const FOutpostNpcLimitsDef& Limits) const
{
	if (!Enemy || !Enemy->IsAlive() || Enemy->IsInvulnerable())
	{
		return false;
	}
	const FVector MyLoc = GetActorLocation();
	const FVector Anchor = CurrentPatrolAnchor();
	const FVector EnemyLoc = Enemy->GetActorLocation();
	const float DistToEnemy = static_cast<float>(FVector::Dist(MyLoc, EnemyLoc));
	const float DistFromAnchor = static_cast<float>(FVector::Dist(Anchor, EnemyLoc));
	if (!OutpostNpcRules::CanPatrolEngageEnemy(
		Enemy->IsAlive() && !Enemy->IsInvulnerable(),
		Enemy->IsProtectedQuestEnemy(),
		static_cast<float>(EnemyLoc.Z),
		Limits.NestForbiddenBelowZCm,
		DistToEnemy,
		DistFromAnchor,
		Limits.PatrolEngageRadiusCm,
		Limits.PatrolLeashRadiusCm))
	{
		return false;
	}
	return HasLineOfSightToEnemy(Enemy);
}

AOutpostEnemy* AOutpostNpc::FindValidPatrolTarget(const FOutpostNpcLimitsDef& Limits) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	PatrolTargetScanCount++;
	const FVector MyLoc = GetActorLocation();
	const FVector Anchor = CurrentPatrolAnchor();
	AOutpostEnemy* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
	{
		AOutpostEnemy* Enemy = *It;
		if (!Enemy)
		{
			continue;
		}
		const FVector EnemyLoc = Enemy->GetActorLocation();
		const float DistToEnemy = static_cast<float>(FVector::Dist(MyLoc, EnemyLoc));
		const float DistFromAnchor = static_cast<float>(FVector::Dist(Anchor, EnemyLoc));
		if (!OutpostNpcRules::CanPatrolEngageEnemy(
			Enemy->IsAlive() && !Enemy->IsInvulnerable(),
			Enemy->IsProtectedQuestEnemy(),
			static_cast<float>(EnemyLoc.Z),
			Limits.NestForbiddenBelowZCm,
			DistToEnemy,
			DistFromAnchor,
			Limits.PatrolEngageRadiusCm,
			Limits.PatrolLeashRadiusCm))
		{
			continue;
		}
		if (!HasLineOfSightToEnemy(Enemy))
		{
			continue;
		}
		const float DistSq = DistToEnemy * DistToEnemy;
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Enemy;
		}
	}
	return Best;
}

void AOutpostNpc::StepPatrolSoldier(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations)
{
	if (RepState.bDead || PatrolRoute.Waypoints.IsEmpty())
	{
		return;
	}

	if (RecoveryTimer > 0.f)
	{
		RecoveryTimer -= DeltaSeconds;
		SetActivity(EOutpostNpcActivity::RecoveringRifle);
		if (RecoveryTimer <= 0.f)
		{
			SetActivity(EOutpostNpcActivity::Patrolling);
		}
		return;
	}

	// Engage real non-quest enemies within tight leash radius so patrols fight genuinely without chain-pulling.
	// HW1 P11: throttle patrol enemy scan to at most 4x per second (0.25 s) while validating cached target every tick.
	AOutpostEnemy* Target = CachedPatrolTarget.Get();
	if (Target && !IsPatrolTargetStillValid(Target, Limits))
	{
		Target = nullptr;
		CachedPatrolTarget.Reset();
	}
	PatrolTargetScanTimer += FMath::Clamp(DeltaSeconds, 0.f, 1.f);
	if (PatrolTargetScanTimer >= 0.25f)
	{
		PatrolTargetScanTimer = 0.f;
		Target = FindValidPatrolTarget(Limits);
		CachedPatrolTarget = Target;
	}
	if (Target)
	{
		SetActivity(EOutpostNpcActivity::Fighting);
		const FVector MyLoc = GetActorLocation();
		const FVector TargetLoc = Target->GetActorLocation();
		const FVector Dir = (TargetLoc - MyLoc).GetSafeNormal();
		SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));

		const bool bHasLos = HasLineOfSightToEnemy(Target);

		FireCooldown -= DeltaSeconds;
		if (bHasLos && FireCooldown <= 0.f)
		{
			FireCooldown = FireIntervalSeconds;
			MulticastNpcShot(TargetLoc);
			if (Target->ApplyNpcHit(AttackDamage, Dir, 110.f))
			{
				CombatKillCount++;
				if (UOutpostNpcSubsystem* NpcSub = UOutpostNpcSubsystem::Find(this))
				{
					NpcSub->NotifyPatrolCombatKill();
				}
			}
		}

		// Real counter-damage when enemies close in on patrol soldiers (so patrols can genuinely lose vs. large groups).
		const float DistToEnemy = static_cast<float>(FVector::Dist(MyLoc, TargetLoc));
		if (Target->IsAlive() && DistToEnemy <= Target->GetEffectiveAttackRange() + 180.f)
		{
			EnemyCounterDamageTimer += DeltaSeconds;
			if (EnemyCounterDamageTimer >= Target->Def().AttackInterval)
			{
				EnemyCounterDamageTimer = 0.f;
				ApplyEnemyDamage(Target->Def().AttackDamage);
			}
		}
		return;
	}

	EnemyCounterDamageTimer = 0.f;
	const FOutpostPatrolWaypointDef& Wp = PatrolRoute.Waypoints[PatrolWaypointIndex % PatrolRoute.Waypoints.Num()];
	// Small squad formation offset so 4 soldiers walk abreast without overlapping.
	const FVector FormationOffset(
		(SquadSlotIndex % 2 == 0 ? -75.f : 75.f),
		(SquadSlotIndex / 2 == 0 ? -75.f : 75.f),
		0.f);
	const FVector Goal = Wp.Pos + FormationOffset;

	const bool bSimplified = (RepState.SimLod != EOutpostNpcSimLod::Full);
	if (!MoveTowardGoalNavMesh(Goal, DeltaSeconds, 130.f, bSimplified, PlayerLocations, Limits.PlayerYieldRadiusCm))
	{
		SetActivity(EOutpostNpcActivity::Patrolling);
		return;
	}

	SetActivity(EOutpostNpcActivity::Resting);
	PatrolRestTimer += DeltaSeconds;
	if (PatrolRestTimer >= Wp.RestSeconds)
	{
		PatrolRestTimer = 0.f;
		PatrolWaypointIndex = (PatrolWaypointIndex + 1) % PatrolRoute.Waypoints.Num();
		WaypointsReachedCount++;
	}
}

bool AOutpostNpc::StepDunmoreWaveIncident(float DeltaSeconds, bool bWaveActive)
{
	if (!bWaveActive)
	{
		bDunmoreWaveDownedOnce = false;
		DunmoreWaveScanTimer = 0.f;
		if (DunmoreDownedRecoveryTimer > 0.f)
		{
			DunmoreDownedRecoveryTimer = 0.f;
			RepState.Health = 100.f;
			SetActivity(EOutpostNpcActivity::Guarding);
			ForceNetUpdate();
		}
		return false;
	}

	if (DunmoreDownedRecoveryTimer > 0.f)
	{
		DunmoreDownedRecoveryTimer = FMath::Max(0.f, DunmoreDownedRecoveryTimer - DeltaSeconds);
		if (DunmoreDownedRecoveryTimer <= 0.f)
		{
			RepState.Health = 100.f;
			SetActivity(EOutpostNpcActivity::Guarding);
			ForceNetUpdate();
			return false;
		}
		SetActivity(EOutpostNpcActivity::RecoveringRifle);
		return true;
	}

	if (bDunmoreWaveDownedOnce)
	{
		return false;
	}

	// Throttled <= 4x/sec proximity check: when a Great Wave enemy closes within 5.5 m of Dunmore,
	// he goes down briefly once, calls R-02, and stands back up after 5 seconds (never dies).
	DunmoreWaveScanTimer += FMath::Clamp(DeltaSeconds, 0.f, 1.f);
	if (DunmoreWaveScanTimer < 0.25f)
	{
		return false;
	}
	DunmoreWaveScanTimer = 0.f;

	if (UWorld* World = GetWorld())
	{
		constexpr float DunmoreThreatRadiusSq = 550.f * 550.f;
		const FVector MyLoc = GetActorLocation();
		for (TActorIterator<AOutpostEnemy> It(World); It; ++It)
		{
			const AOutpostEnemy* Enemy = *It;
			if (!Enemy || !Enemy->IsAlive())
			{
				continue;
			}
			if (FVector::DistSquared(MyLoc, Enemy->GetActorLocation()) <= DunmoreThreatRadiusSq)
			{
				bDunmoreWaveDownedOnce = true;
				DunmoreDownedRecoveryTimer = 5.0f;
				RepState.Health = 1.f;
				SetActivity(EOutpostNpcActivity::RecoveringRifle);
				ForceNetUpdate();
				if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
				{
					// Stand8 P6: Deliver R-02 strictly to active Great Wave participants (fallback to global only if no quest wave is active in isolated NPC tests).
					if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this); QuestSys && QuestSys->GetWaveState().bActive)
					{
						TArray<FString> Participants;
						QuestSys->GetActiveWaveParticipantKeys(Participants);
						for (const FString& PKey : Participants)
						{
							Dialog->TriggerDialogForPlayer(PKey, TEXT("Dialog.Callout.DunmoreDown"));
						}
					}
					else
					{
						Dialog->TriggerDialog(TEXT("Dialog.Callout.DunmoreDown"));
					}
				}
				return true;
			}
		}
	}
	return false;
}

void AOutpostNpc::StepServerBrain(float DeltaSeconds, const FOutpostNpcLimitsDef& Limits, const TArray<FVector>& PlayerLocations, bool bWaveActive)
{
	if (!HasAuthority() || RepState.bDead)
	{
		return;
	}
	if (IsDunmoreNpc() && StepDunmoreWaveIncident(DeltaSeconds, bWaveActive))
	{
		return;
	}
	if (Role == EOutpostNpcRole::PatrolSoldier)
	{
		if (!bWaveActive)
		{
			StepPatrolSoldier(DeltaSeconds, Limits, PlayerLocations);
		}
	}
	else
	{
		StepWorkerSchedule(DeltaSeconds, Limits, PlayerLocations);
	}
}

void AOutpostNpc::UpdatePlaceholderVisuals(float DeltaSeconds)
{
	if (FlashTimer > 0.f)
	{
		FlashTimer = FMath::Max(0.f, FlashTimer - DeltaSeconds);
		if (MuzzleFlash && FlashTimer <= 0.f)
		{
			MuzzleFlash->SetIntensity(0.f);
		}
	}

	// Finding 5: Sync mounted weapon relative transform from the real skeleton's Weapon_R bone offset!
	if (bUsingRealNpcModel)
	{
		if (USkeletalMeshComponent* SkelMesh = GetMesh())
		{
			if (const UOutpostCharacterAnimInstance* AnimInst = Cast<UOutpostCharacterAnimInstance>(SkelMesh->GetAnimInstance()))
			{
				const FTransform WeaponRel = AnimInst->GetWeaponRLocalToHandR();
				if (NpcRealWeaponMesh)
				{
					NpcRealWeaponMesh->SetRelativeTransform(WeaponRel);
				}
				else if (WeaponMesh && WeaponMesh->GetAttachParent() == SkelMesh)
				{
					WeaponMesh->SetRelativeTransform(WeaponRel);
				}
			}
		}
	}
	if (!BodyRoot)
	{
		return;
	}
	AnimPhase += DeltaSeconds * 4.5f;

	if (RepState.bDead)
	{
		BodyRoot->SetRelativeRotation(FMath::RInterpTo(BodyRoot->GetRelativeRotation(), FRotator(85.f, 0.f, 0.f), DeltaSeconds, 10.f));
		return;
	}
	BodyRoot->SetRelativeRotation(FMath::RInterpTo(BodyRoot->GetRelativeRotation(), FRotator::ZeroRotator, DeltaSeconds, 10.f));

	// Aim placeholder hands toward the exact leftHandCm/rightHandCm workstation targets from fertig.json when working.
	if (LeftHandPivot && RightHandPivot)
	{
		const bool bWorkingAtStation = RepState.bHasHandTargets
			&& (RepState.Activity == EOutpostNpcActivity::Cooking
				|| RepState.Activity == EOutpostNpcActivity::Welding
				|| RepState.Activity == EOutpostNpcActivity::Radioing
				|| RepState.Activity == EOutpostNpcActivity::TendingWounded
				|| RepState.Activity == EOutpostNpcActivity::AtShrine
				|| RepState.Activity == EOutpostNpcActivity::Planning);
		if (bWorkingAtStation)
		{
			const float WorkBob = FMath::Sin(AnimPhase) * 4.f;
			const FVector LocalL = GetActorTransform().InverseTransformPosition(RepState.LeftHandTargetCm) + FVector(0.f, 0.f, WorkBob);
			const FVector LocalR = GetActorTransform().InverseTransformPosition(RepState.RightHandTargetCm) + FVector(0.f, 0.f, -WorkBob);
			LeftHandPivot->SetRelativeLocation(FMath::VInterpTo(LeftHandPivot->GetRelativeLocation(), LocalL, DeltaSeconds, 10.f));
			RightHandPivot->SetRelativeLocation(FMath::VInterpTo(RightHandPivot->GetRelativeLocation(), LocalR, DeltaSeconds, 10.f));
		}
		else
		{
			LeftHandPivot->SetRelativeLocation(FMath::VInterpTo(LeftHandPivot->GetRelativeLocation(), FVector(28.f, -26.f, 22.f), DeltaSeconds, 10.f));
			RightHandPivot->SetRelativeLocation(FMath::VInterpTo(RightHandPivot->GetRelativeLocation(), FVector(28.f, 26.f, 22.f), DeltaSeconds, 10.f));
		}
	}
}

void AOutpostNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdatePlaceholderVisuals(DeltaSeconds);
	}
}

// ============================================================================
// UOutpostNpcData
// ============================================================================

void UOutpostNpcData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString NpcPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("npcs.json");
	const FString FertigPath = FPaths::ProjectContentDir() / TEXT("Data/World/zustaende/fertig.json");
	FString Error;
	bLoaded = OutpostNpcRules::ParseNpcFile(NpcPath, FertigPath, NpcFile, &Error);
	if (!bLoaded)
	{
		UE_LOG(LogTemp, Error, TEXT("outpost.Npc: failed to load npcs.json: %s"), *Error);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Npc: loaded npcs.json (%d workplaces, %d workers, %d patrol routes, %d patrol squads)"),
		NpcFile.Workplaces.Num(), NpcFile.Npcs.Num(), NpcFile.PatrolRoutes.Num(), NpcFile.PatrolSquads.Num());
}

const UOutpostNpcData* UOutpostNpcData::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostNpcData>() : nullptr;
}

const FOutpostPatrolRouteDef* UOutpostNpcData::FindRoute(FName RouteId) const
{
	return NpcFile.PatrolRoutes.FindByPredicate([RouteId](const FOutpostPatrolRouteDef& R) { return R.Id == RouteId; });
}

// ============================================================================
// UOutpostNpcSubsystem (server-authoritative living world)
// ============================================================================

void UOutpostNpcSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UOutpostNpcSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IsServerWorld())
	{
		SyncPopulationToWorldState();
	}
}

void UOutpostNpcSubsystem::Deinitialize()
{
	ClearAllNpcs();
	Super::Deinitialize();
}

TStatId UOutpostNpcSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostNpcSubsystem, STATGROUP_Tickables);
}

UOutpostNpcSubsystem* UOutpostNpcSubsystem::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostNpcSubsystem>() : nullptr;
}

bool UOutpostNpcSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UOutpostNpcSubsystem::ClearAllNpcs()
{
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (AOutpostNpc* Npc = WeakNpc.Get())
		{
			Npc->Destroy();
		}
	}
	SpawnedNpcs.Reset();
	HandledDeadMemberIds.Reset();
	SquadDelayTimers.Reset();
	PendingReplacements.Reset();
	ResetArchivedMetrics();
	bA2WeldingStarted = false;
	A2WeldingRemainingSeconds = 12.f;
	OverflightCooldownSeconds = 150.f;
	bHasSyncedOnce = false;
}

void UOutpostNpcSubsystem::ResetArchivedMetrics()
{
	ArchivedUnresolvedStuckCount = 0;
	ArchivedBlockedMoveCount = 0;
	ArchivedWallPenetrationCount = 0;
	ArchivedScheduleTransitions = 0;
	ArchivedPatrolWaypointsReached = 0;
	ArchivedCrateCarrierWaypointsReached = 0;
	ArchivedCollisionDiagnostics.Reset();
}

void UOutpostNpcSubsystem::ArchiveNpcMetricsBeforeDestroy(const AOutpostNpc* Npc)
{
	if (!Npc)
	{
		return;
	}
	ArchivedUnresolvedStuckCount += Npc->GetUnresolvedStuckCount();
	ArchivedBlockedMoveCount += Npc->GetBlockedMoveCount();
	ArchivedWallPenetrationCount += Npc->GetWallPenetrationCount();
	ArchivedScheduleTransitions += Npc->GetScheduleTransitionCount();
	if (Npc->IsCombatNpc())
	{
		ArchivedPatrolWaypointsReached += Npc->GetWaypointsReachedCount();
	}
	else
	{
		ArchivedCrateCarrierWaypointsReached += Npc->GetCrateCarrierWaypointsReachedCount();
	}
	for (const FString& Diag : Npc->GetCollisionDiagnostics())
	{
		if (ArchivedCollisionDiagnostics.Num() < 32)
		{
			ArchivedCollisionDiagnostics.Add(Diag);
		}
	}
}

int32 UOutpostNpcSubsystem::GetTotalNpcCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (WeakNpc.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

int32 UOutpostNpcSubsystem::GetActiveCombatNpcCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (const AOutpostNpc* Npc = WeakNpc.Get(); Npc && Npc->IsCombatNpc() && Npc->IsAlive())
		{
			Count++;
		}
	}
	return Count;
}

int32 UOutpostNpcSubsystem::GetNpcCountByRole(EOutpostNpcRole Role) const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (const AOutpostNpc* Npc = WeakNpc.Get(); Npc && Npc->GetRole() == Role)
		{
			Count++;
		}
	}
	return Count;
}

void UOutpostNpcSubsystem::GetActiveNpcs(TArray<AOutpostNpc*>& OutNpcs) const
{
	OutNpcs.Reset();
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (AOutpostNpc* Npc = WeakNpc.Get())
		{
			OutNpcs.Add(Npc);
		}
	}
}

void UOutpostNpcSubsystem::SpawnWorkerNpc(const FOutpostNpcDef& Def, const UOutpostNpcData& Data)
{
	if (GetTotalNpcCount() >= Data.File().Limits.MaxTotalNpcs)
	{
		return;
	}
	// Do not duplicate an already-spawned NPC.
	for (const TWeakObjectPtr<AOutpostNpc>& Existing : SpawnedNpcs)
	{
		if (Existing.IsValid() && Existing->GetNpcId() == Def.Id)
		{
			return;
		}
	}

	const FOutpostNpcWorkplaceDef* InitialWp = (!Def.Schedule.IsEmpty())
		? Data.FindWorkplace(Def.Schedule[0].Workplace)
		: nullptr;
	FVector SpawnLoc = InitialWp ? InitialWp->StandCm : FVector::ZeroVector;
	if (!InitialWp && !Def.Schedule.IsEmpty() && !Def.Schedule[0].Waypoints.IsEmpty())
	{
		SpawnLoc = Def.Schedule[0].Waypoints[0];
	}
	const FRotator SpawnRot(0.f, InitialWp ? InitialWp->Yaw : 0.f, 0.f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AOutpostNpc* Npc = GetWorld()->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), SpawnLoc + FVector(0.f, 0.f, 92.f), SpawnRot, Params))
	{
		Npc->InitializeWorker(Def, InitialWp);
		SpawnedNpcs.Add(Npc);
	}
}

AOutpostNpc* UOutpostNpcSubsystem::SpawnPatrolMember(
	const FOutpostPatrolSquadDef& SquadDef,
	const FOutpostPatrolMemberDef& MemberDef,
	const FOutpostPatrolRouteDef& RouteDef,
	int32 SlotIndex,
	uint8 RifleGen)
{
	const UOutpostNpcData* Data = UOutpostNpcData::Find(this);
	if (!Data || GetActiveCombatNpcCount() >= Data->File().Limits.MaxCombatNpcs
		|| GetTotalNpcCount() >= Data->File().Limits.MaxTotalNpcs)
	{
		return nullptr;
	}

	const FVector Offset((SlotIndex % 2 == 0 ? -80.f : 80.f), (SlotIndex / 2 == 0 ? -80.f : 80.f), 92.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostNpc* Npc = GetWorld()->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), RouteDef.SpawnPoint + Offset, FRotator::ZeroRotator, Params);
	if (Npc)
	{
		Npc->InitializePatrolSoldier(SquadDef, MemberDef, RouteDef, SlotIndex, RifleGen);
		SpawnedNpcs.Add(Npc);
	}
	return Npc;
}

void UOutpostNpcSubsystem::SpawnPatrolSquad(const FOutpostPatrolSquadDef& SquadDef, const UOutpostNpcData& Data)
{
	const FOutpostPatrolRouteDef* Route = Data.FindRoute(SquadDef.RouteId);
	if (!Route)
	{
		return;
	}
	for (int32 Slot = 0; Slot < SquadDef.Members.Num(); ++Slot)
	{
		const FOutpostPatrolMemberDef& Mem = SquadDef.Members[Slot];
		const bool bAlreadyExists = SpawnedNpcs.ContainsByPredicate([&Mem](const TWeakObjectPtr<AOutpostNpc>& W)
		{
			return W.IsValid() && W->GetNpcId() == Mem.Id && W->IsAlive();
		});
		if (!bAlreadyExists)
		{
			SpawnPatrolMember(SquadDef, Mem, *Route, Slot, 1);
		}
	}
}

void UOutpostNpcSubsystem::SyncQuestPositionedNpcs(const UOutpostNpcData& Data, const UOutpostQuestSubsystem* QuestSys)
{
	if (!QuestSys)
	{
		return;
	}
	// HW1 Nachtrag P10: Keep Ovid, Garrity, and Tully at the South Wall while Dialog.H7.Aftermath (H7-15..H7-27)
	// is still running after h7_bring_calder_rifle completes, until H7-27 finishes.
	bool bH7AftermathActive = false;
	if (const UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this))
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
			{
				const FString PKey = UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(*It);
				if (!PKey.IsEmpty()
					&& QuestSys->IsQuestCompletedForPlayer(PKey, FName(TEXT("h7_great_wave")))
					&& Dialog->IsPlayerInSafeConversation(PKey)
					&& !Dialog->HasLineFinishedForPlayer(PKey, FName(TEXT("H7-27"))))
				{
					bH7AftermathActive = true;
					break;
				}
			}
		}
	}

	for (const FOutpostNpcDef& Def : Data.File().Npcs)
	{
		if (Def.QuestPositions.IsEmpty())
		{
			continue;
		}
		const FOutpostNpcQuestPositionDef* ActivePos = nullptr;
		for (const FOutpostNpcQuestPositionDef& QP : Def.QuestPositions)
		{
			bool bMatches = false;
			if (QP.ObjectiveIds.IsEmpty())
			{
				bMatches = QuestSys->IsQuestActiveForAnyPlayer(QP.QuestId);
			}
			else
			{
				for (FName ReqObjId : QP.ObjectiveIds)
				{
					if (QuestSys->IsObjectiveActionableForAnyPlayer(QP.QuestId, ReqObjId)
						|| (bH7AftermathActive && QP.QuestId == FName(TEXT("h7_great_wave")) && ReqObjId == FName(TEXT("h7_bring_calder_rifle"))))
					{
						bMatches = true;
						break;
					}
				}
			}
			if (bMatches)
			{
				ActivePos = &QP;
				break;
			}
		}

		AOutpostNpc* ExistingNpc = nullptr;
		for (const TWeakObjectPtr<AOutpostNpc>& W : SpawnedNpcs)
		{
			if (AOutpostNpc* N = W.Get(); N && N->GetNpcId() == Def.Id)
			{
				ExistingNpc = N;
				break;
			}
		}

		if (ActivePos)
		{
			if (!ExistingNpc)
			{
				SpawnWorkerNpc(Def, Data);
				for (const TWeakObjectPtr<AOutpostNpc>& W : SpawnedNpcs)
				{
					if (AOutpostNpc* N = W.Get(); N && N->GetNpcId() == Def.Id)
					{
						ExistingNpc = N;
						break;
					}
				}
			}
			if (ExistingNpc)
			{
				ExistingNpc->SetQuestOverridePose(true, ActivePos->PosCm, ActivePos->Yaw, ActivePos->Activity);
			}
		}
		else if (ExistingNpc)
		{
			ExistingNpc->SetQuestOverridePose(false);
			const EOutpostCourtyardState CurrentCourtyard = AOutpostScene::GetCourtyardState(GetWorld());
			if (!OutpostNpcRules::ShouldExistForWorldState(Def.MinCourtyardState, CurrentCourtyard, false, false))
			{
				SpawnedNpcs.RemoveAll([ExistingNpc](const TWeakObjectPtr<AOutpostNpc>& W) { return W.Get() == ExistingNpc; });
				ExistingNpc->Destroy();
			}
		}
	}
}

void UOutpostNpcSubsystem::SyncPopulationToWorldState()
{
	if (!IsServerWorld())
	{
		return;
	}
	const UOutpostNpcData* Data = UOutpostNpcData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	const EOutpostCourtyardState Courtyard = AOutpostScene::GetCourtyardState(GetWorld());
	const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	const bool bWaveActive = QuestSys && QuestSys->GetWaveState().bActive;

	LastSyncedCourtyard = Courtyard;
	bLastWaveActive = bWaveActive;
	bHasSyncedOnce = true;

	// 1. In Ruine ambient courtyard population is empty; only active quest-positioned NPCs (e.g. Garrity at Nordtor) are placed.
	if (Courtyard == EOutpostCourtyardState::Ruine)
	{
		ClearAllNpcs();
		bHasSyncedOnce = true;
		SyncQuestPositionedNpcs(*Data, QuestSys);
		return;
	}

	// 2. Despawn NPCs that no longer belong to the current world state (e.g. patrols when H7 wave starts).
	for (int32 i = SpawnedNpcs.Num() - 1; i >= 0; --i)
	{
		AOutpostNpc* Npc = SpawnedNpcs[i].Get();
		if (!Npc)
		{
			SpawnedNpcs.RemoveAtSwap(i);
			continue;
		}
		if (Npc->IsCombatNpc())
		{
			const FOutpostPatrolSquadDef* Sq = Data->File().PatrolSquads.FindByPredicate(
				[Npc](const FOutpostPatrolSquadDef& S) { return S.Id == Npc->GetSquadId(); });
			const FOutpostPatrolRouteDef* Rt = Sq ? Data->FindRoute(Sq->RouteId) : nullptr;
			const EOutpostCourtyardState MinSt = Rt ? Rt->MinCourtyardState : EOutpostCourtyardState::Fertig;
			if (!OutpostNpcRules::ShouldExistForWorldState(MinSt, Courtyard, true, bWaveActive))
			{
				Npc->Destroy();
				SpawnedNpcs.RemoveAtSwap(i);
			}
		}
		else
		{
			const FOutpostNpcDef* Def = Data->File().Npcs.FindByPredicate(
				[Npc](const FOutpostNpcDef& D) { return D.Id == Npc->GetNpcId(); });
			if (!Def || !OutpostNpcRules::ShouldExistForWorldState(Def->MinCourtyardState, Courtyard, false, bWaveActive))
			{
				Npc->Destroy();
				SpawnedNpcs.RemoveAtSwap(i);
			}
		}
	}

	// 3. Spawn eligible workers/guards/work scenes.
	for (const FOutpostNpcDef& Def : Data->File().Npcs)
	{
		if (OutpostNpcRules::ShouldExistForWorldState(Def.MinCourtyardState, Courtyard, false, bWaveActive))
		{
			SpawnWorkerNpc(Def, *Data);
		}
	}

	// 4. Schedule staggered patrol squads when eligible (Fertig and not during active wave).
	for (const FOutpostPatrolSquadDef& Sq : Data->File().PatrolSquads)
	{
		const FOutpostPatrolRouteDef* Rt = Data->FindRoute(Sq.RouteId);
		if (!Rt) continue;
		if (!OutpostNpcRules::ShouldExistForWorldState(Rt->MinCourtyardState, Courtyard, true, bWaveActive))
		{
			SquadDelayTimers.Remove(Sq.Id);
			continue;
		}
		const bool bHasLivingMember = SpawnedNpcs.ContainsByPredicate([&Sq](const TWeakObjectPtr<AOutpostNpc>& W)
		{
			return W.IsValid() && W->GetSquadId() == Sq.Id && W->IsAlive();
		});
		if (!bHasLivingMember && !SquadDelayTimers.Contains(Sq.Id))
		{
			if (Rt->InitialDelaySeconds <= 0.f)
			{
				SpawnPatrolSquad(Sq, *Data);
			}
			else
			{
				SquadDelayTimers.Add(Sq.Id, Rt->InitialDelaySeconds);
			}
		}
	}

	SyncQuestPositionedNpcs(*Data, QuestSys);
}

void UOutpostNpcSubsystem::HandleFallenPatrolMember(AOutpostNpc* Fallen, const UOutpostNpcData& Data)
{
	if (!Fallen || HandledDeadMemberIds.Contains(Fallen->GetNpcId()))
	{
		return;
	}
	HandledDeadMemberIds.Add(Fallen->GetNpcId());
	TotalPatrolDeaths++;

	// A surviving squadmate briefly recovers the fallen soldier's rifle (story undertone: same rifle, same name).
	for (const TWeakObjectPtr<AOutpostNpc>& WeakMate : SpawnedNpcs)
	{
		if (AOutpostNpc* Mate = WeakMate.Get(); Mate && Mate != Fallen && Mate->IsAlive() && Mate->GetSquadId() == Fallen->GetSquadId())
		{
			Mate->TriggerRifleRecovery(2.5f);
			break;
		}
	}

	int32 SlotIdx = 0;
	if (const FOutpostPatrolSquadDef* Sq = Data.File().PatrolSquads.FindByPredicate(
		[Fallen](const FOutpostPatrolSquadDef& S) { return S.Id == Fallen->GetSquadId(); }))
	{
		for (int32 i = 0; i < Sq->Members.Num(); ++i)
		{
			if (Sq->Members[i].Id == Fallen->GetNpcId())
			{
				SlotIdx = i;
				break;
			}
		}
	}

	FPendingReplacement Repl;
	Repl.SquadId = Fallen->GetSquadId();
	Repl.MemberId = Fallen->GetNpcId();
	Repl.SlotIndex = SlotIdx;
	Repl.NextRifleGeneration = static_cast<uint8>(FMath::Min<int32>(255, Fallen->GetRifleGeneration() + 1));
	Repl.RemainingSeconds = Data.File().Limits.PatrolRespawnSeconds;
	PendingReplacements.Add(Repl);
}

void UOutpostNpcSubsystem::TickPatrolReplacements(float DeltaSeconds, const UOutpostNpcData& Data, bool bAllowPatrols)
{
	if (!bAllowPatrols)
	{
		return;
	}

	// Staggered squad departures
	TArray<FName> ReadySquads;
	for (TPair<FName, float>& Pair : SquadDelayTimers)
	{
		Pair.Value -= DeltaSeconds;
		if (Pair.Value <= 0.f)
		{
			ReadySquads.Add(Pair.Key);
		}
	}
	for (FName SqId : ReadySquads)
	{
		SquadDelayTimers.Remove(SqId);
		if (const FOutpostPatrolSquadDef* Sq = Data.File().PatrolSquads.FindByPredicate(
			[SqId](const FOutpostPatrolSquadDef& S) { return S.Id == SqId; }))
		{
			SpawnPatrolSquad(*Sq, Data);
		}
	}

	// Individual fallen patrol replacements arriving from the outpost
	for (int32 i = PendingReplacements.Num() - 1; i >= 0; --i)
	{
		PendingReplacements[i].RemainingSeconds -= DeltaSeconds;
		if (PendingReplacements[i].RemainingSeconds > 0.f)
		{
			continue;
		}
		const FPendingReplacement Repl = PendingReplacements[i];
		PendingReplacements.RemoveAtSwap(i);

		// Clean up old corpse actor for this member id before spawning replacement.
		// Review a736475 Finding 10: preserve the fallen soldier's accumulated metrics BEFORE Destroy()!
		for (int32 j = SpawnedNpcs.Num() - 1; j >= 0; --j)
		{
			if (AOutpostNpc* Old = SpawnedNpcs[j].Get(); Old && Old->GetNpcId() == Repl.MemberId && !Old->IsAlive())
			{
				ArchiveNpcMetricsBeforeDestroy(Old);
				Old->Destroy();
				SpawnedNpcs.RemoveAtSwap(j);
			}
		}
		HandledDeadMemberIds.Remove(Repl.MemberId);

		const FOutpostPatrolSquadDef* Sq = Data.File().PatrolSquads.FindByPredicate(
			[&Repl](const FOutpostPatrolSquadDef& S) { return S.Id == Repl.SquadId; });
		const FOutpostPatrolRouteDef* Rt = Sq ? Data.FindRoute(Sq->RouteId) : nullptr;
		if (Sq && Rt)
		{
			const FOutpostPatrolMemberDef* Mem = Sq->Members.FindByPredicate(
				[&Repl](const FOutpostPatrolMemberDef& M) { return M.Id == Repl.MemberId; });
			if (Mem && SpawnPatrolMember(*Sq, *Mem, *Rt, Repl.SlotIndex, Repl.NextRifleGeneration))
			{
				TotalPatrolReplacements++;
			}
		}
	}
}

void UOutpostNpcSubsystem::TickAmbientDialog(float DeltaSeconds, const UOutpostNpcData& Data, const TArray<FVector>& PlayerLocations)
{
	AmbientDialogCooldown = FMath::Max(0.f, AmbientDialogCooldown - DeltaSeconds);
	if (AmbientDialogCooldown > 0.f || PlayerLocations.IsEmpty())
	{
		return;
	}
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(this);
	if (!Dialog || Dialog->HasActiveSubtitle())
	{
		return; // Never interrupt quest lines.
	}

	// Pick one nearby living NPC with a configured dialog line ID (max 1 line per 120s).
	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		const AOutpostNpc* Npc = WeakNpc.Get();
		if (!Npc || !Npc->IsAlive() || Npc->GetDialogLineIds().IsEmpty())
		{
			continue;
		}
		bool bNearPlayer = false;
		for (const FVector& PLoc : PlayerLocations)
		{
			if (FVector::DistSquared(Npc->GetActorLocation(), PLoc) <= FMath::Square(2500.f))
			{
				bNearPlayer = true;
				break;
			}
		}
		if (bNearPlayer)
		{
			const FName LineId = Npc->GetDialogLineIds()[AmbientDialogTriggeredCount % Npc->GetDialogLineIds().Num()];
			if (Dialog->TriggerDialog(LineId.ToString()) > 0)
			{
				AmbientDialogCooldown = Data.File().Limits.MinDialogIntervalSeconds;
				AmbientDialogTriggeredCount++;
				break;
			}
		}
	}
}

void UOutpostNpcSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!IsServerWorld())
	{
		return;
	}
	const UOutpostNpcData* Data = UOutpostNpcData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}

	const EOutpostCourtyardState CurrentCourtyard = AOutpostScene::GetCourtyardState(GetWorld());
	UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this);
	const bool bWaveActive = QuestSys && QuestSys->GetWaveState().bActive;
	if (!bHasSyncedOnce || CurrentCourtyard != LastSyncedCourtyard || bWaveActive != bLastWaveActive)
	{
		SyncPopulationToWorldState();
	}
	SyncQuestPositionedNpcs(*Data, QuestSys);

	const float Dt = FMath::Clamp(DeltaTime, 0.f, 0.5f);
	const FOutpostNpcLimitsDef& Limits = Data->File().Limits;

	TArray<FVector> PlayerLocations;
	for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive())
		{
			PlayerLocations.Add(It->GetActorLocation());
		}
	}

	const bool bAllowPatrols = (CurrentCourtyard == EOutpostCourtyardState::Fertig) && !bWaveActive;
	TickPatrolReplacements(Dt, *Data, bAllowPatrols);

	for (int32 i = SpawnedNpcs.Num() - 1; i >= 0; --i)
	{
		AOutpostNpc* Npc = SpawnedNpcs[i].Get();
		if (!Npc)
		{
			SpawnedNpcs.RemoveAtSwap(i);
			continue;
		}
		if (!Npc->IsAlive())
		{
			if (Npc->IsCombatNpc())
			{
				HandleFallenPatrolMember(Npc, *Data);
			}
			continue;
		}

		// Compute nearest player distance -> Full / Simplified / Sleeping LOD tier.
		float NearestDist = TNumericLimits<float>::Max();
		for (const FVector& PLoc : PlayerLocations)
		{
			NearestDist = FMath::Min(NearestDist, static_cast<float>(FVector::Dist(Npc->GetActorLocation(), PLoc)));
		}
		const EOutpostNpcSimLod Lod = PlayerLocations.IsEmpty()
			? EOutpostNpcSimLod::Simplified
			: OutpostNpcRules::ComputeSimLod(NearestDist, Limits.FullSimRadiusCm, Limits.SleepRadiusCm);
		Npc->SetSimLod(Lod);

		if (Lod == EOutpostNpcSimLod::Sleeping)
		{
			continue; // Distant NPCs sleep to conserve server CPU and bandwidth.
		}
		Npc->StepServerBrain(Dt, Limits, PlayerLocations, bWaveActive);
	}

	TickAmbientDialog(Dt, *Data, PlayerLocations);
	TickLivingWorldCoreEvents(Dt, CurrentCourtyard, bWaveActive, PlayerLocations, QuestSys);
}

void UOutpostNpcSubsystem::TickLivingWorldCoreEvents(
	float DeltaSeconds,
	EOutpostCourtyardState CurrentCourtyard,
	bool bWaveActive,
	const TArray<FVector>& PlayerLocations,
	UOutpostQuestSubsystem* QuestSys)
{
	if (!QuestSys || CurrentCourtyard == EOutpostCourtyardState::Ruine)
	{
		return;
	}

	// 1. Work scene A2 (lebendige-welt.md): starts once a player comes near the east-wall welding spot after H2 (Vorposten+),
	//    finishes even if the player walks away, and fires persistent K1 event 'a2_welded' (hide a2_gear, show a2_plate).
	static const FName A2WeldedEvent(TEXT("a2_welded"));
	if (!QuestSys->HasCoreWorldEvent(A2WeldedEvent))
	{
		if (!bA2WeldingStarted && !bWaveActive)
		{
			const FVector WeldSpot(6227.f, -4482.f, 0.f);
			constexpr float TriggerRadiusSq = 3500.f * 3500.f;
			for (const FVector& PLoc : PlayerLocations)
			{
				if (FVector::DistSquared2D(PLoc, WeldSpot) <= TriggerRadiusSq && PLoc.Z > -150.f)
				{
					bA2WeldingStarted = true;
					A2WeldingRemainingSeconds = 12.f;
					break;
				}
			}
		}
		if (bA2WeldingStarted)
		{
			A2WeldingRemainingSeconds -= DeltaSeconds;
			if (A2WeldingRemainingSeconds <= 0.f)
			{
				QuestSys->TriggerCoreWorldEvent(A2WeldedEvent, false);
				bA2WeldingStarted = false;
			}
		}
	}

	// 2. Sky backdrop 'overflight' (kern-einbau.md / lebendige-welt.md): repeatable 2-second streaks, NEVER persisted.
	//    Only runs outdoors (Z > -150 cm) and never during the Great Wave.
	if (!bWaveActive && !PlayerLocations.IsEmpty())
	{
		bool bAnyPlayerOutdoors = false;
		for (const FVector& PLoc : PlayerLocations)
		{
			if (PLoc.Z > -150.f)
			{
				bAnyPlayerOutdoors = true;
				break;
			}
		}
		if (bAnyPlayerOutdoors)
		{
			OverflightCooldownSeconds -= DeltaSeconds;
			if (OverflightCooldownSeconds <= 0.f)
			{
				OverflightCooldownSeconds = 180.f;
				QuestSys->TriggerTransientCoreWorldEvent(FName(TEXT("overflight")));
			}
		}
	}
}

FOutpostNpcTimelapseReport UOutpostNpcSubsystem::RunTimelapseSimulation(float DurationSeconds, float StepSeconds, bool bInjectPatrolCombat)
{
	FOutpostNpcTimelapseReport Report;
	if (!IsServerWorld())
	{
		Report.FailureReason = TEXT("RunTimelapseSimulation must run on server");
		return Report;
	}
	const UOutpostNpcData* Data = UOutpostNpcData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		Report.FailureReason = TEXT("npcs.json not loaded");
		return Report;
	}

	const float SafeStep = FMath::Clamp(StepSeconds, 0.1f, 0.5f);
	const int32 TotalSteps = FMath::Max(1, FMath::CeilToInt(DurationSeconds / SafeStep));

	// Place courtyard in Fertig so all workers and all 3 patrols are active throughout the 30-minute run.
	AOutpostScene::SetCourtyardStateOnServer(GetWorld(), EOutpostCourtyardState::Fertig);
	AOutpostGate::ApplyQuestH2(GetWorld(), true);
	ClearAllNpcs();
	TotalPatrolDeaths = 0;
	TotalPatrolReplacements = 0;
	TotalPatrolCombatKills = 0;
	AmbientDialogTriggeredCount = 0;
	SyncPopulationToWorldState();

	bool bInjectedFixedNorthEncounter = false;
	bool bInjectedFixedSecondEncounter = false;
	bool bInjectedLethalAmbush = false;
	TArray<TWeakObjectPtr<AOutpostEnemy>> SimEnemies;

	// Review b69f198 Finding 11: spawn skirmish enemies at FIXED encounter points along real patrol routes (NOT right in front of a soldier).
	auto SpawnFixedEncounterAt = [&](const FVector& GroundAnchor, int32 Count)
	{
		FVector BasePos = GroundAnchor;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(OutpostNpcFixedEncounter), false);
		FHitResult GHit;
		if (GetWorld()->LineTraceSingleByChannel(GHit, GroundAnchor + FVector(0.f, 0.f, 300.f), GroundAnchor - FVector(0.f, 0.f, 300.f), ECC_WorldStatic, GroundParams)
			&& GHit.ImpactNormal.Z >= 0.70f)
		{
			BasePos.Z = GHit.ImpactPoint.Z + 95.f;
		}
		else
		{
			BasePos.Z = GroundAnchor.Z + 95.f;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		for (int32 k = 0; k < Count; ++k)
		{
			const FVector Pos = BasePos + FVector(k * 110.f, 0.f, 0.f);
			if (AOutpostEnemy* E = GetWorld()->SpawnActor<AOutpostEnemy>(AOutpostEnemy::StaticClass(), Pos, FRotator::ZeroRotator, Params))
			{
				E->Activate(0, Pos);
				E->SetQuestEnemyTag(TEXT("runner"));
				SimEnemies.Add(E);
			}
		}
	};

	const FVector FixedNorthEncounter = (!Data->File().PatrolRoutes.IsEmpty() && !Data->File().PatrolRoutes[0].Waypoints.IsEmpty())
		? Data->File().PatrolRoutes[0].Waypoints[Data->File().PatrolRoutes[0].Waypoints.Num() / 2].Pos
		: FVector(-3800.f, -8200.f, 0.f);
	const FVector FixedSecondEncounter = (Data->File().PatrolRoutes.Num() >= 2 && !Data->File().PatrolRoutes[1].Waypoints.IsEmpty())
		? Data->File().PatrolRoutes[1].Waypoints[Data->File().PatrolRoutes[1].Waypoints.Num() / 2].Pos
		: FVector(3800.f, -1200.f, 0.f);

	for (int32 Step = 0; Step < TotalSteps; ++Step)
	{
		const float Elapsed = Step * SafeStep;

		// At 3 min: spawn 2 non-quest runners at fixed encounter spot on patrol route 1 (patrol must walk there, detect with LOS, and defeat them).
		if (bInjectPatrolCombat && !bInjectedFixedNorthEncounter && Elapsed >= 180.f)
		{
			bInjectedFixedNorthEncounter = true;
			SpawnFixedEncounterAt(FixedNorthEncounter, 2);
		}

		// At 9 min: spawn 2 more non-quest runners at fixed encounter spot on patrol route 2 to verify sustained patrol combat across the full run.
		if (bInjectPatrolCombat && !bInjectedFixedSecondEncounter && Elapsed >= 540.f)
		{
			bInjectedFixedSecondEncounter = true;
			SpawnFixedEncounterAt(FixedSecondEncounter, 2);
		}

		// At 6 min: inflict lethal combat damage on one patrol soldier to verify rifle recovery + replacement from outpost.
		if (bInjectPatrolCombat && !bInjectedLethalAmbush && Elapsed >= 360.f)
		{
			bInjectedLethalAmbush = true;
			for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
			{
				if (AOutpostNpc* Soldier = WeakNpc.Get(); Soldier && Soldier->IsCombatNpc() && Soldier->IsAlive())
				{
					Soldier->ApplyEnemyDamage(500.f);
					break;
				}
			}
		}

		Tick(SafeStep);
		Report.SimulatedSeconds += SafeStep;

		const int32 CombatNow = GetActiveCombatNpcCount();
		const int32 TotalNow = GetTotalNpcCount();
		Report.PeakCombatNpcs = FMath::Max(Report.PeakCombatNpcs, CombatNow);
		Report.PeakTotalNpcs = FMath::Max(Report.PeakTotalNpcs, TotalNow);

		if (CombatNow > Data->File().Limits.MaxCombatNpcs)
		{
			Report.FailureReason = FString::Printf(TEXT("Combat NPC cap exceeded at %.0fs: %d > %d"),
				Elapsed, CombatNow, Data->File().Limits.MaxCombatNpcs);
			break;
		}
	}

	// Review a736475 Finding 10: include metrics archived from fallen/replaced patrol soldiers before Destroy(),
	// and count patrol soldier waypoints strictly separately from crate carrier waypoints.
	Report.UnresolvedStuckCount = ArchivedUnresolvedStuckCount;
	Report.BlockedMoveCount = ArchivedBlockedMoveCount;
	Report.WallPenetrationCount = ArchivedWallPenetrationCount;
	Report.ScheduleTransitions = ArchivedScheduleTransitions;
	Report.PatrolWaypointsReached = ArchivedPatrolWaypointsReached;
	Report.CrateCarrierWaypointsReached = ArchivedCrateCarrierWaypointsReached;
	for (const FString& Diag : ArchivedCollisionDiagnostics)
	{
		if (Report.CollisionDiagnostics.Num() < 32)
		{
			Report.CollisionDiagnostics.Add(Diag);
		}
	}

	for (const TWeakObjectPtr<AOutpostNpc>& WeakNpc : SpawnedNpcs)
	{
		if (const AOutpostNpc* Npc = WeakNpc.Get())
		{
			Report.UnresolvedStuckCount += Npc->GetUnresolvedStuckCount();
			Report.BlockedMoveCount += Npc->GetBlockedMoveCount();
			Report.WallPenetrationCount += Npc->GetWallPenetrationCount();
			Report.ScheduleTransitions += Npc->GetScheduleTransitionCount();
			if (Npc->IsCombatNpc())
			{
				Report.PatrolWaypointsReached += Npc->GetWaypointsReachedCount();
			}
			else
			{
				Report.CrateCarrierWaypointsReached += Npc->GetCrateCarrierWaypointsReachedCount();
			}
			for (const FString& Diag : Npc->GetCollisionDiagnostics())
			{
				if (Report.CollisionDiagnostics.Num() < 32)
				{
					Report.CollisionDiagnostics.Add(Diag);
				}
			}
		}
	}
	// Count ALL patrol combat kills across the full 30-minute run (including soldiers who later fell and were replaced).
	Report.PatrolCombatKills = TotalPatrolCombatKills;
	Report.PatrolDeaths = TotalPatrolDeaths;
	Report.PatrolReplacements = TotalPatrolReplacements;
	Report.AmbientDialogLines = AmbientDialogTriggeredCount;

	for (const TWeakObjectPtr<AOutpostEnemy>& WeakE : SimEnemies)
	{
		if (AOutpostEnemy* E = WeakE.Get())
		{
			E->Destroy();
		}
	}

	const bool bRequirePatrolProgress = !Data->File().PatrolSquads.IsEmpty();
	OutpostNpcRules::EvaluateTimelapseReport(Report, bRequirePatrolProgress);
	return Report;
}

void OutpostNpcRules::EvaluateTimelapseReport(FOutpostNpcTimelapseReport& InOutReport, bool bRequirePatrolProgress)
{
	InOutReport.bSuccess = false;
	if (!InOutReport.FailureReason.IsEmpty())
	{
		return;
	}
	if (InOutReport.UnresolvedStuckCount > 0)
	{
		InOutReport.FailureReason = FString::Printf(TEXT("%d unresolved stuck NPC event(s)"), InOutReport.UnresolvedStuckCount);
	}
	else if (InOutReport.WallPenetrationCount > 0)
	{
		InOutReport.FailureReason = FString::Printf(TEXT("%d wall penetration(s) detected"), InOutReport.WallPenetrationCount);
	}
	else if (bRequirePatrolProgress && InOutReport.PatrolWaypointsReached <= 0)
	{
		InOutReport.FailureReason = TEXT("Patrol soldiers made zero waypoint progress (0 patrol waypoints reached)");
	}
	else
	{
		InOutReport.bSuccess = true;
	}
}
