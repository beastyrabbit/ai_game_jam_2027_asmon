#include "OutpostGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "OutpostArena.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostEvents.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostLift.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostRescue.h"
#include "OutpostSave.h"
#include "OutpostScene.h"
#include "OutpostSession.h"

static TAutoConsoleVariable<int32> CVarEnemies(TEXT("outpost.Enemies"), 0, TEXT("Overrides the number of living enemies. 0 uses data defaults, <0 disables spawning"));
static TAutoConsoleVariable<FString> CVarBotSpread(TEXT("outpost.BotSpread"), FString(TEXT("clustered")), TEXT("Spawn distribution for loadtests: clustered or distributed"));
static TAutoConsoleVariable<float> CVarLoadReportSeconds(TEXT("outpost.LoadReportSeconds"), 10.f, TEXT("Seconds between OUTPOST_LOAD_STAT server telemetry reports"));
static TAutoConsoleVariable<int32> CVarFastSpawn(TEXT("outpost.FastSpawn"), 0, TEXT("1: rapidly fills enemies up to outpost.Enemies for loadtests"));
static TAutoConsoleVariable<int32> CVarGrayboxAmbientEnemies(TEXT("outpost.GrayboxAmbientEnemies"), 0, TEXT("0: quests control enemy population in graybox; 1: enable fixed graybox marker enemies for load benchmarks"));

namespace
{
	bool IsLowerLevelZoneName(FName ZoneName)
	{
		if (ZoneName.IsNone())
		{
			return false;
		}
		const FString Z = ZoneName.ToString();
		return Z.StartsWith(TEXT("raum"), ESearchCase::IgnoreCase)
			|| Z.Equals(TEXT("bodenplatte_porter"), ESearchCase::IgnoreCase);
	}

	// HW1 Nachtrag P12: Old saves created before sperre_untere_ebene existed may have stored a position
	// behind the now-closed barrier (Y > -6250 in lower level). Relocate those cleanly in front at Nordtor.
	bool IsSavedPositionBehindClosedLowerLevelGate(const UWorld* World, const FVector& PosCm, FName FloorZone)
	{
		if (!World)
		{
			return false;
		}
		const AOutpostGate* LowerGate = AOutpostGate::FindGate(World, FName(TEXT("sperre_untere_ebene")));
		if (!LowerGate || LowerGate->IsOpen())
		{
			return false;
		}
		if (IsLowerLevelZoneName(FloorZone))
		{
			return true;
		}
		return PosCm.Y > -6250.f && PosCm.Z >= -200.f && PosCm.Z < 2000.f;
	}

	FTransform MakeNordtorFrontTransform()
	{
		return FTransform(FRotator(0.f, 90.f, 0.f), FVector(-3800.f, -6650.f, 95.f));
	}

	void CmdSetRoom(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		AOutpostGameMode* Mode = World->GetAuthGameMode<AOutpostGameMode>();
		if (!Mode)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetRoom must be executed on the server"));
			return;
		}
		if (Args.IsEmpty())
		{
			const AOutpostGameState* State = World->GetGameState<AOutpostGameState>();
			UE_LOG(LogTemp, Display, TEXT("outpost.SetRoom: current room is %s (use graybox or range)"),
				State && !State->IsUsingGraybox() ? TEXT("range") : TEXT("graybox"));
			return;
		}
		bool bUseGraybox = true;
		if (!OutpostGraybox::ParseRoomArg(Args[0], bUseGraybox))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetRoom: expected graybox or range, got '%s'"), *Args[0]);
			return;
		}
		Mode->SetRoomMode(bUseGraybox);
	}

	void CmdSpawn(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
		if (!Data || !Data->IsLoaded())
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Spawn: graybox data is not loaded"));
			return;
		}
		if (Args.IsEmpty() || Args[0].Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			const TArray<FOutpostGrayboxMarker>& Spawns = Data->PlayerSpawns();
			for (int32 i = 0; i < Spawns.Num(); ++i)
			{
				UE_LOG(LogTemp, Display, TEXT("outpost.Spawn [%d]: %s @ (%.0f, %.0f, %.0f) yaw %.1f"),
					i, *Spawns[i].Name, Spawns[i].Pos.X, Spawns[i].Pos.Y, Spawns[i].Pos.Z, Spawns[i].Yaw);
			}
			return;
		}
		AOutpostGameMode* Mode = World->GetAuthGameMode<AOutpostGameMode>();
		if (!Mode)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Spawn must be executed on the server"));
			return;
		}
		const FString Query = FString::Join(Args, TEXT(" "));
		if (!Mode->SetActiveSpawnPoint(Query))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Spawn: unknown spawn '%s' (use 'outpost.Spawn list')"), *Query);
		}
	}

	void CmdSetCourtyard(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		AOutpostGameState* State = World->GetGameState<AOutpostGameState>();
		if (!State || !State->HasAuthority())
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetCourtyard must be executed on the server"));
			return;
		}
		if (Args.IsEmpty())
		{
			UE_LOG(LogTemp, Display, TEXT("outpost.SetCourtyard: current state is %d (use ruine, vorposten, or fertig)"),
				static_cast<int32>(State->GetCourtyardState()));
			return;
		}
		EOutpostCourtyardState NewState = EOutpostCourtyardState::Ruine;
		if (!OutpostSceneRules::ParseCourtyardState(Args[0], NewState))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetCourtyard: expected ruine, vorposten, or fertig, got '%s'"), *Args[0]);
			return;
		}
		State->SetCourtyardState(NewState);
	}

	FAutoConsoleCommandWithWorldAndArgs CommandSetRoom(
		TEXT("outpost.SetRoom"),
		TEXT("Switches between graybox and shooting range on the server: outpost.SetRoom <graybox|range>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSetRoom));

	void CmdSetSwitch(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() < 2)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetSwitch: usage outpost.SetSwitch <name> <0|1>"));
			return;
		}
		const bool bVisible = Args[1].Equals(TEXT("1")) || Args[1].Equals(TEXT("true"), ESearchCase::IgnoreCase) || Args[1].Equals(TEXT("on"), ESearchCase::IgnoreCase);
		if (!AOutpostScene::SetSceneSwitchOnServer(World, FName(*Args[0]), bVisible))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetSwitch must be executed on the server"));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandSetCourtyard(
		TEXT("outpost.SetCourtyard"),
		TEXT("Switches the replicated courtyard state on the server: outpost.SetCourtyard <ruine|vorposten|fertig>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSetCourtyard));

	FAutoConsoleCommandWithWorldAndArgs CommandSetSwitch(
		TEXT("outpost.SetSwitch"),
		TEXT("Toggles a replicated scene switch on the server: outpost.SetSwitch <name> <0|1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSetSwitch));

	FAutoConsoleCommandWithWorldAndArgs CommandSpawn(
		TEXT("outpost.Spawn"),
		TEXT("Lists or selects a graybox player spawn marker: outpost.Spawn [list|<index>|<name>]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSpawn));
}

void AOutpostGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostGameState, RoomMode);
	DOREPLIFETIME(AOutpostGameState, CourtyardState);
	DOREPLIFETIME(AOutpostGameState, SwitchOverrides);
	DOREPLIFETIME(AOutpostGameState, WorldEvents);
	DOREPLIFETIME(AOutpostGameState, WorldResetEpoch);
}

bool AOutpostGameState::TriggerLukeOeffnen()
{
	if (!HasAuthority())
	{
		return false;
	}
	if (WorldEvents.HatchOpenStartTime < 0.0)
	{
		WorldEvents.HatchOpenStartTime = GetServerWorldTimeSeconds();
		SyncWorldEvents();
		ForceNetUpdate();
	}
	return true;
}

bool AOutpostGameState::TriggerRaeumerSchieben()
{
	if (!HasAuthority())
	{
		return false;
	}
	if (WorldEvents.RaeumerPushStartTime < 0.0)
	{
		WorldEvents.RaeumerPushStartTime = GetServerWorldTimeSeconds();
		SyncWorldEvents();
		ForceNetUpdate();
	}
	return true;
}

bool AOutpostGameState::TriggerUhrStarten()
{
	if (!HasAuthority())
	{
		return false;
	}
	if (WorldEvents.ClockStartTime < 0.0)
	{
		WorldEvents.ClockStartTime = GetServerWorldTimeSeconds();
		SetSceneSwitch(TEXT("uhrlicht"), true);
		SyncWorldEvents();
		ForceNetUpdate();
	}
	return true;
}

bool AOutpostGameState::TriggerGlockeSchlagen(int32 Strikes)
{
	if (!HasAuthority())
	{
		return false;
	}
	WorldEvents.BellRingStartTime = GetServerWorldTimeSeconds();
	WorldEvents.BellRingStrikes = static_cast<uint8>(FMath::Clamp(Strikes, 1, 3));
	WorldEvents.BellRingSeq++;
	SyncWorldEvents();
	ForceNetUpdate();
	return true;
}

bool AOutpostGameState::TriggerBodenBrechen()
{
	if (!HasAuthority())
	{
		return false;
	}
	if (WorldEvents.FloorBreakStartTime < 0.0)
	{
		WorldEvents.FloorBreakStartTime = GetServerWorldTimeSeconds();
		SetSceneSwitch(TEXT("bruch"), true);
		SyncWorldEvents();
		ForceNetUpdate();
	}
	return true;
}

void AOutpostGameState::OnRep_WorldEvents()
{
	if (HasActorBegunPlay())
	{
		SyncWorldEvents();
	}
}

void AOutpostGameState::SyncWorldEvents()
{
	if (Arena)
	{
		if (AOutpostEvents* Ev = Arena->GetEvents())
		{
			Ev->SyncFromReplicatedState(WorldEvents);
		}
	}
}

void AOutpostGameState::SetSceneSwitch(FName SwitchName, bool bVisible)
{
	if (!HasAuthority() || SwitchName.IsNone())
	{
		return;
	}
	bool bUpdated = false;
	for (FOutpostSceneSwitchState& Entry : SwitchOverrides)
	{
		if (Entry.SwitchName == SwitchName)
		{
			if (Entry.bVisible == bVisible)
			{
				return;
			}
			Entry.bVisible = bVisible;
			bUpdated = true;
			break;
		}
	}
	if (!bUpdated)
	{
		FOutpostSceneSwitchState NewEntry;
		NewEntry.SwitchName = SwitchName;
		NewEntry.bVisible = bVisible;
		SwitchOverrides.Add(NewEntry);
	}
	if (HasActorBegunPlay())
	{
		SyncSwitches();
	}
	ForceNetUpdate();
}

void AOutpostGameState::ClearSceneSwitchesWithPrefix(const FString& Prefix)
{
	if (!HasAuthority() || Prefix.IsEmpty())
	{
		return;
	}
	const int32 Removed = SwitchOverrides.RemoveAll([&Prefix](const FOutpostSceneSwitchState& Entry)
	{
		return Entry.SwitchName.ToString().StartsWith(Prefix, ESearchCase::CaseSensitive);
	});
	if (Removed > 0)
	{
		ForceNetUpdate();
	}
}

void AOutpostGameState::ResetWorldStateToArrival()
{
	if (!HasAuthority())
	{
		return;
	}
	WorldEvents = FOutpostWorldEventsState();
	SwitchOverrides.Reset();
	CourtyardState = EOutpostCourtyardState::Ruine;
	WorldResetEpoch++;
	if (HasActorBegunPlay())
	{
		LastAppliedResetEpoch = WorldResetEpoch;
		SyncCourtyard();
		if (AOutpostScene* Scene = Arena ? Arena->GetScene() : AOutpostScene::FindScene(GetWorld()))
		{
			Scene->ResetAllSwitchesToInitial();
		}
		SyncWorldEvents();
	}
	ForceNetUpdate();
}

void AOutpostGameState::SimulateClientWorldResetRepForTests()
{
	LastAppliedResetEpoch = 0;
	OnRep_WorldResetEpoch();
	OnRep_SwitchOverrides();
	OnRep_WorldEvents();
}

void AOutpostGameState::OnRep_WorldResetEpoch()
{
	if (HasActorBegunPlay() && LastAppliedResetEpoch != WorldResetEpoch)
	{
		LastAppliedResetEpoch = WorldResetEpoch;
		if (AOutpostScene* Scene = Arena ? Arena->GetScene() : AOutpostScene::FindScene(GetWorld()))
		{
			Scene->ResetAllSwitchesToInitial();
		}
		SyncCourtyard();
		SyncSwitches();
		SyncWorldEvents();
	}
}

void AOutpostGameState::OnRep_SwitchOverrides()
{
	if (HasActorBegunPlay())
	{
		SyncSwitches();
	}
}

void AOutpostGameState::SyncSwitches()
{
	if (AOutpostScene* Scene = Arena ? Arena->GetScene() : AOutpostScene::FindScene(GetWorld()))
	{
		if (SwitchOverrides.IsEmpty() || LastAppliedResetEpoch != WorldResetEpoch)
		{
			LastAppliedResetEpoch = WorldResetEpoch;
			Scene->ResetAllSwitchesToInitial();
		}
		for (const FOutpostSceneSwitchState& Entry : SwitchOverrides)
		{
			Scene->ApplySwitchState(Entry.SwitchName, Entry.bVisible);
		}
	}
}

void AOutpostGameState::SetCourtyardState(EOutpostCourtyardState NewState)
{
	if (!HasAuthority())
	{
		return;
	}
	if (CourtyardState == NewState)
	{
		return;
	}
	CourtyardState = NewState;
	if (HasActorBegunPlay())
	{
		SyncCourtyard();
	}
	ForceNetUpdate();
}

void AOutpostGameState::OnRep_CourtyardState()
{
	if (HasActorBegunPlay())
	{
		SyncCourtyard();
	}
}

void AOutpostGameState::SyncCourtyard()
{
	if (Arena)
	{
		if (AOutpostScene* Scene = Arena->GetScene())
		{
			Scene->SetCourtyardState(CourtyardState);
		}
	}
}

void AOutpostGameState::SetUseGraybox(bool bInUseGraybox)
{
	if (!HasAuthority())
	{
		return;
	}
	const uint8 NewMode = bInUseGraybox ? 2 : 1;
	if (RoomMode == NewMode)
	{
		return;
	}
	RoomMode = NewMode;
	if (HasActorBegunPlay())
	{
		SyncArena();
	}
	ForceNetUpdate();
}

void AOutpostGameState::OnRep_RoomMode()
{
	if (HasActorBegunPlay())
	{
		SyncArena();
	}
}

void AOutpostGameState::BeginPlay()
{
	Super::BeginPlay();
	// Online connection is confirmed ONLY after AOutpostSessionAuthProxy::ClientAuthResult(true), never early in BeginPlay.
	if (GetNetMode() == NM_Standalone)
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			// Guarantee the Offline profile is active before any local offline world reads progress.
			if (Save->GetActiveProfile() != EOutpostProfileMode::Offline)
			{
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
			}
			const uint8 SavedState = Save->GetQuestProgress().CourtyardState;
			if (SavedState <= static_cast<uint8>(EOutpostCourtyardState::Fertig))
			{
				CourtyardState = static_cast<EOutpostCourtyardState>(SavedState);
			}
		}
	}
	if (HasAuthority() && RoomMode == 0)
	{
		const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
		const bool bGrayboxAvailable = Data && Data->IsLoaded();
		const bool bWantGraybox = OutpostGraybox::ResolveUseGraybox(FString());
		if (bWantGraybox && !bGrayboxAvailable)
		{
			UE_LOG(LogTemp, Error, TEXT("outpost: graybox.json is missing or invalid; falling back to shooting range"));
		}
		RoomMode = (bWantGraybox && bGrayboxAvailable) ? 2 : 1;
	}
	SyncArena();
}

void AOutpostGameState::SyncArena()
{
	if (RoomMode == 0 || RoomMode == BuiltRoomMode)
	{
		return;
	}
	BuiltRoomMode = RoomMode;
	if (Arena)
	{
		Arena->Destroy();
		Arena = nullptr;
	}

	const bool bGraybox = RoomMode == 2;
	Arena = GetWorld()->SpawnActorDeferred<AOutpostArena>(
		AOutpostArena::StaticClass(),
		FTransform::Identity,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Arena)
	{
		Arena->SetUseGraybox(bGraybox);
		Arena->FinishSpawning(FTransform::Identity);
	}

	const bool bBuiltGraybox = Arena && Arena->IsUsingGraybox();
	if (HasAuthority())
	{
		if (bBuiltGraybox)
		{
			const int32 GateBoxes = AOutpostGate::SpawnAllGates(GetWorld());
			if (AOutpostLift* Lift = Arena ? Arena->GetLift() : nullptr)
			{
				// Re-check persisted boss victory / lift unlock AFTER arena & gates are built so bottom entry is always open on reload.
				if (GetWorld()->GetNetMode() == NM_Standalone)
				{
					const UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this);
					const bool bSavedBoss = Save && (Save->HasFlag(TEXT("broodmother_dead")) || Save->HasFlag(TEXT("lift_arrived_top")));
					if (bSavedBoss && !Lift->IsBossDead())
					{
						Lift->ActivateAfterBossDead();
					}
				}
				Lift->ReapplyDoorAndGateStates();
			}
			const int32 StaticBoxes = Arena ? Arena->GetBuiltBoxCount() : 0;
			UE_LOG(LogTemp, Display, TEXT("outpost: graybox total built boxes = %d (%d static + %d gate)"),
				StaticBoxes + GateBoxes, StaticBoxes, GateBoxes);
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(GetWorld()))
			{
				QuestSys->OnArenaGatesReady();
			}
		}
		else
		{
			AOutpostGate::DestroyAllGates(GetWorld());
		}
	}
}

AOutpostGameMode::AOutpostGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AOutpostCharacter::StaticClass();
	PlayerControllerClass = AOutpostPlayerController::StaticClass();
	GameStateClass = AOutpostGameState::StaticClass();
	PlayerStateClass = AOutpostPlayerState::StaticClass();
	HUDClass = AOutpostHUD::StaticClass();
}

void AOutpostGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	LastRoomCVar = OutpostGraybox::GetRoomCVar();
	bUseGraybox = OutpostGraybox::ResolveUseGraybox(Options);
	const FString SpreadOption = UGameplayStatics::ParseOption(Options, TEXT("spread"));
	const FString SpreadValue = SpreadOption.IsEmpty() ? CVarBotSpread.GetValueOnGameThread() : SpreadOption;
	bDistributedSpawns = SpreadValue.Equals(TEXT("distributed"), ESearchCase::IgnoreCase)
		|| SpreadValue.Equals(TEXT("verteilt"), ESearchCase::IgnoreCase);
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	if (bUseGraybox && (!Data || !Data->IsLoaded()))
	{
		UE_LOG(LogTemp, Error, TEXT("outpost: graybox.json is missing or invalid; falling back to shooting range"));
		bUseGraybox = false;
	}
}

void AOutpostGameMode::InitGameState()
{
	Super::InitGameState();
	if (AOutpostGameState* State = GetGameState<AOutpostGameState>())
	{
		State->SetUseGraybox(bUseGraybox);
	}
}

bool AOutpostGameMode::IsPlayerAuthenticated(const AController* Controller) const
{
	if (!bForceRequireAuthForTests && GetNetMode() == NM_Standalone)
	{
		return true;
	}
	const APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		return false;
	}
	const FString* Hash = AuthenticatedPlayersByController.Find(PC);
	return Hash != nullptr && !Hash->IsEmpty();
}

FString AOutpostGameMode::GetAuthenticatedPlayerKey(const AController* Controller) const
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		return FString();
	}
	const FString* Hash = AuthenticatedPlayersByController.Find(PC);
	return (Hash && !Hash->IsEmpty()) ? *Hash : FString();
}

bool AOutpostGameMode::RegisterAuthenticatedPlayer(APlayerController* PC, const FString& IdentityHash, FString& OutRejectReason)
{
	OutRejectReason.Reset();
	if (!PC || IdentityHash.Len() != 40)
	{
		OutRejectReason = TEXT("Invalid player controller or identity hash");
		return false;
	}
	// Identity may only be established ONCE per connection (cannot swap keys mid-session).
	if (AuthenticatedPlayersByController.Contains(PC))
	{
		OutRejectReason = TEXT("Connection already authenticated");
		return false;
	}

	// Prune stale controller pointers before duplicate-session check.
	for (auto It = ActiveControllerByIdentityHash.CreateIterator(); It; ++It)
	{
		if (!It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	// Reject duplicate concurrent sessions for the same identity hash!
	if (const TWeakObjectPtr<APlayerController>* Existing = ActiveControllerByIdentityHash.Find(IdentityHash))
	{
		if (Existing->IsValid() && Existing->Get() != PC)
		{
			OutRejectReason = TEXT("Identity already connected in another active session");
			return false;
		}
	}

	AuthenticatedPlayersByController.Add(PC, IdentityHash);
	ActiveControllerByIdentityHash.Add(IdentityHash, PC);

	// Review 28441c8 Finding 1: restore quest progress (including Patience unlock) BEFORE loadout & pawn spawn.
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->RegisterOrRestorePlayer(IdentityHash);
	}
	// Load this player's isolated server profile keyed strictly by their SHA-1 identity hash.
	if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(PC))
	{
		if (UOutpostInventoryComponent* Inv = PS->GetInventory())
		{
			Inv->InitializeLoadout(IdentityHash, true);
		}
	}

	// Now that authentication succeeded, allow the player to enter the world and spawn their pawn.
	if (!PC->GetPawn())
	{
		Super::HandleStartingNewPlayer_Implementation(PC);
	}
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->SyncPlayerWeaponUnlocks();
		// KO1-N2-2: Explicitly push personal quest & party state after login/inventory/pawn setup.
		QuestSys->SyncReplicatedStateNow();
	}
	// B11 / KO1-2 / KO1-3: Restore this specific player's persisted safe world place on multiplayer rejoin
	// using the EXACT same lift-shaft & post-boss safety checks as solo, plus quest-progress compatibility.
	if (APawn* SpawnedPawn = PC->GetPawn())
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			FOutpostWorldPlaceSave SavedPlace;
			if (Save->LoadServerPlayerWorldPlace(IdentityHash, SavedPlace) && SavedPlace.bHasSavedPosition)
			{
				FTransform SafeTransform;
				if (!ResolveSafeSavedWorldPlace(SavedPlace, IdentityHash, true, SafeTransform))
				{
					FindSafeSpawnTransform(SpawnedPawn, 0, SafeTransform);
				}
				FVector TargetLoc = SafeTransform.GetLocation();
				const FRotator TargetRot = SafeTransform.GetRotation().Rotator();
				if (UWorld* World = GetWorld())
				{
					World->FindTeleportSpot(SpawnedPawn, TargetLoc, TargetRot);
				}
				SpawnedPawn->TeleportTo(TargetLoc, TargetRot, false, true);
				PC->ClientSetRotation(TargetRot, true);
				PC->SetControlRotation(TargetRot);
			}
		}
	}
	return true;
}

void AOutpostGameMode::RejectUnauthenticatedPlayer(APlayerController* PC, const FText& Reason)
{
	if (!PC)
	{
		return;
	}
	if (GameSession)
	{
		GameSession->KickPlayer(PC, Reason);
	}
}

void AOutpostGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// In solo offline play there is no authentication gate; start immediately without delay.
	if (!bForceRequireAuthForTests && GetNetMode() == NM_Standalone)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		return;
	}
	// On multiplayer servers, hold spawning until AOutpostSessionAuthProxy confirms a unique valid identity.
	if (!IsPlayerAuthenticated(NewPlayer))
	{
		return;
	}
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

bool AOutpostGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	if ((bForceRequireAuthForTests || GetNetMode() != NM_Standalone) && !IsPlayerAuthenticated(Player))
	{
		return false;
	}
	return Super::PlayerCanRestart_Implementation(Player);
}

void AOutpostGameMode::InitializeStandalonePlayerLoadoutIfReady(APlayerController* NewPlayer)
{
	if (!NewPlayer || bForceRequireAuthForTests || GetNetMode() != NM_Standalone)
	{
		return;
	}
	// Review 28441c8 Finding 1: defer solo loadout loading while the solo Main Menu is active;
	// UOutpostQuestSubsystem unlocks Patience first and initializes solo loadout once the player clicks Play!
	const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(this);
	if (Menu && Menu->IsSoloMainMenuSimulationHeld(GetWorld()))
	{
		return;
	}
	bool bJustLoadedProfile = false;
	if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
	{
		if (!Save->HasLoadedAnyProfile())
		{
			Save->SetActiveProfile(EOutpostProfileMode::Offline);
			bJustLoadedProfile = true;
		}
	}
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->RegisterOrRestorePlayer(TEXT("local"));
		QuestSys->SyncPlayerWeaponUnlocks();
	}
	if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(NewPlayer))
	{
		if (UOutpostInventoryComponent* Inv = PS->GetInventory())
		{
			Inv->InitializeLoadout(TEXT("local"), true);
		}
	}
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->SyncPlayerWeaponUnlocks();
		// KO1-N2-2: Explicitly push personal quest & party state after login/inventory/pawn setup.
		QuestSys->SyncReplicatedStateNow();
	}
	// N1: On direct solo start without Main Menu (outpost.StartInMenu 0 / autopilot), RestartPlayer ran before the
	// Offline profile was loaded. Restore the saved world place once now unless an explicit room/spawn override is set.
	if (bJustLoadedProfile && bUseGraybox && !bDistributedSpawns && ActivePlayerSpawnIndex == INDEX_NONE && NewPlayer->GetPawn())
	{
		TeleportPlayerToSafeSpawn(NewPlayer, 0);
	}
}

void AOutpostGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (!NewPlayer)
	{
		return;
	}
	if (!bForceRequireAuthForTests && GetNetMode() == NM_Standalone)
	{
		InitializeStandalonePlayerLoadoutIfReady(NewPlayer);
		return;
	}
	// Spawn an owner-only auth proxy on multiplayer servers so clients authenticate via accountless key RPC (never URL/log).
	// Player pawn spawning stays gated until RegisterAuthenticatedPlayer succeeds.
	if (GetWorld())
	{
		FActorSpawnParameters Params;
		Params.Owner = NewPlayer;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<AOutpostSessionAuthProxy>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
}

void AOutpostGameMode::Logout(AController* Exiting)
{
	if (APlayerController* PC = Cast<APlayerController>(Exiting))
	{
		FString ExitingHash;
		if (AuthenticatedPlayersByController.RemoveAndCopyValue(PC, ExitingHash))
		{
			// B11: Persist per-player world place on server disconnect; if downed, ALWAYS store the designated safe point (e.g. Airlock)!
			if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
			{
				if (const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(PC->GetPawn()))
				{
					if (OutpostChar->IsDowned())
					{
						FOutpostSafePointInfo SafePt;
						if (UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(OutpostChar, SafePt))
						{
							Save->SaveServerPlayerWorldPlace(ExitingHash, SafePt.Location, SafePt.Yaw, SafePt.ZoneId);
						}
					}
					else
					{
						FVector SaveLoc = OutpostChar->GetActorLocation();
						float SaveYaw = PC->GetControlRotation().Yaw;
						FName FloorZone = OutpostChar->GetCharacterMovement()
							? OutpostGraybox::FindComponentZone(OutpostChar->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent())
							: NAME_None;
						// KO1-3: Disconnecting mid-ride in the elevator shaft stores the safe top exit in raum5_porter
						// (same lift-shaft safety rule as solo play) so the player never falls into the empty shaft on rejoin.
						const AOutpostLift* Lift = AOutpostLift::FindLift(GetWorld(), 0);
						const TArray<FVector> DefaultPath = {
							FVector(800.f, 1800.f, -2600.f),
							FVector(800.f, 3500.f, -600.f),
							FVector(-4600.f, 3500.f, -600.f),
							FVector(-4600.f, 2000.f, 0.f),
						};
						const TArray<FVector>& LiftPath = (Lift && !Lift->GetPath().IsEmpty()) ? Lift->GetPath() : DefaultPath;
						const bool bInShaftOrNest = OutpostLiftRules::IsPointInLiftShaftOrNest(LiftPath, SaveLoc);
						const bool bMidShaft = bInShaftOrNest && !OutpostLiftRules::IsPointInLowerNest(SaveLoc);
						if (bMidShaft)
						{
							const FTransform TopExit = Lift
								? Lift->GetSafeTopExitTransform()
								: FTransform(FRotator(0.f, -90.f, 0.f), OutpostLiftRules::ResolveSafeTopExitPosition(LiftPath.Last()));
							SaveLoc = TopExit.GetLocation();
							SaveYaw = TopExit.GetRotation().Rotator().Yaw;
							FloorZone = FName(TEXT("raum5_porter"));
						}
						Save->SaveServerPlayerWorldPlace(ExitingHash, SaveLoc, SaveYaw, FloorZone);
					}
				}
			}
			if (const TWeakObjectPtr<APlayerController>* Mapped = ActiveControllerByIdentityHash.Find(ExitingHash))
			{
				if (!Mapped->IsValid() || Mapped->Get() == PC)
				{
					ActiveControllerByIdentityHash.Remove(ExitingHash);
				}
			}
			if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
			{
				QuestSys->NotifyPlayerDisconnected(ExitingHash);
			}
		}
	}
	if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(Exiting))
	{
		if (UOutpostInventoryComponent* Inv = PS->GetInventory())
		{
			Inv->FlushPendingSave();
		}
	}
	DisconnectCount++;
	Super::Logout(Exiting);
}

void AOutpostGameMode::SetRoomMode(bool bInUseGraybox)
{
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	if (bInUseGraybox && (!Data || !Data->IsLoaded()))
	{
		UE_LOG(LogTemp, Error, TEXT("outpost: cannot switch to graybox because graybox.json is missing or invalid; staying in shooting range"));
		bInUseGraybox = false;
	}
	bUseGraybox = bInUseGraybox;
	if (AOutpostGameState* State = GetGameState<AOutpostGameState>())
	{
		State->SetUseGraybox(bUseGraybox);
	}
	for (AOutpostEnemy* Enemy : Pool)
	{
		if (Enemy)
		{
			Enemy->Destroy();
		}
	}
	Pool.Reset();
	bGrayboxEnemiesSpawned = false;
	GrayboxPlayerSlot = 0;
	NextGrayboxEnemyMarker = 0;
	SpawnTimer = 1.f;

	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
	{
		TeleportPlayerToSafeSpawn(*It, GrayboxPlayerSlot++);
	}
	UE_LOG(LogTemp, Display, TEXT("outpost: switched room to %s"), bUseGraybox ? TEXT("graybox") : TEXT("range"));
}

bool AOutpostGameMode::SetActiveSpawnPoint(const FString& Query)
{
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return false;
	}
	const FOutpostGrayboxMarker* Found = Data->FindPlayerSpawn(Query);
	if (!Found)
	{
		return false;
	}
	const TArray<FOutpostGrayboxMarker>& Spawns = Data->PlayerSpawns();
	ActivePlayerSpawnIndex = static_cast<int32>(Found - Spawns.GetData());
	GrayboxPlayerSlot = 0;
	if (bUseGraybox)
	{
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		{
			TeleportPlayerToSafeSpawn(*It, GrayboxPlayerSlot++);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Spawn: selected [%d] %s"), ActivePlayerSpawnIndex, *Found->Name);
	return true;
}

bool AOutpostGameMode::ResolveSafeSavedWorldPlace(
	const FOutpostWorldPlaceSave& SavedPlace,
	const FString& PlayerKey,
	bool bCheckQuestCompatibility,
	FTransform& OutTransform) const
{
	const AOutpostLift* Lift = AOutpostLift::FindLift(GetWorld(), 0);
	const TArray<FVector> DefaultPath = {
		FVector(800.f, 1800.f, -2600.f),
		FVector(800.f, 3500.f, -600.f),
		FVector(-4600.f, 3500.f, -600.f),
		FVector(-4600.f, 2000.f, 0.f),
	};
	const TArray<FVector>& LiftPath = (Lift && !Lift->GetPath().IsEmpty()) ? Lift->GetPath() : DefaultPath;
	const bool bSavedValid = SavedPlace.bHasSavedPosition && !SavedPlace.PositionCm.ContainsNaN();
	const bool bSavedInShaftOrNest = bSavedValid
		&& OutpostLiftRules::IsPointInLiftShaftOrNest(LiftPath, SavedPlace.PositionCm);
	const bool bSavedMidShaft = bSavedInShaftOrNest && !OutpostLiftRules::IsPointInLowerNest(SavedPlace.PositionCm);

	// KO1-2: Check saved-location vs quest-progress compatibility first so a player reset to H1 never spawns behind locked doors.
	if (bCheckQuestCompatibility && bSavedValid && !PlayerKey.IsEmpty())
	{
		if (const UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			if (!QuestSys->IsSavedLocationCompatibleWithProgress(PlayerKey, SavedPlace.PositionCm, SavedPlace.Zone))
			{
				if (QuestSys->ResolveSafeRespawnTransform(PlayerKey, OutTransform))
				{
					UE_LOG(LogTemp, Warning, TEXT("outpost: saved location did not match player quest progress; resuming at safe checkpoint"));
					return true;
				}
				return false;
			}
		}
	}

	// KO1-3: Mid-shaft saved position ALWAYS resumes safely at the top exit in raum5_porter (identical for solo and multiplayer).
	if (bSavedMidShaft)
	{
		OutTransform = Lift
			? Lift->GetSafeTopExitTransform()
			: FTransform(FRotator(0.f, -90.f, 0.f), OutpostLiftRules::ResolveSafeTopExitPosition(LiftPath.Last()));
		return true;
	}

	FTransform SafePostBoss;
	const bool bHasPostBoss = !PlayerKey.IsEmpty()
		? AOutpostLift::ResolvePostBossSafeSpawnForPlayerKey(GetWorld(), PlayerKey, SafePostBoss, 0)
		: AOutpostLift::ResolvePostBossSafeSpawn(GetWorld(), SafePostBoss);
	if (bHasPostBoss && (!bSavedValid || bSavedInShaftOrNest))
	{
		OutTransform = SafePostBoss;
		return true;
	}

	if (bSavedValid)
	{
		if (IsSavedPositionBehindClosedLowerLevelGate(GetWorld(), SavedPlace.PositionCm, SavedPlace.Zone))
		{
			OutTransform = MakeNordtorFrontTransform();
			return true;
		}
		OutTransform = FTransform(FRotator(0.f, SavedPlace.YawDegrees, 0.f), SavedPlace.PositionCm);
		return true;
	}
	return false;
}

FTransform AOutpostGameMode::GrayboxSpawnTransform(int32 Slot) const
{
	// In solo offline play, resume at the saved world place strictly from the Offline profile,
	// guaranteeing players who beat the Broodmother or quit in the lift shaft never spawn trapped.
	if (Slot == 0 && !bDistributedSpawns && ActivePlayerSpawnIndex == INDEX_NONE && GetNetMode() == NM_Standalone)
	{
		if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
		{
			if (Save->GetActiveProfile() != EOutpostProfileMode::Offline)
			{
				Save->SetActiveProfile(EOutpostProfileMode::Offline);
			}
			FTransform ResolvedSaved;
			if (ResolveSafeSavedWorldPlace(Save->GetWorldPlace(), FString(), false, ResolvedSaved))
			{
				return ResolvedSaved;
			}
		}
	}

	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	const FOutpostGrayboxMarker* Marker = nullptr;
	int32 LocalSlot = Slot;
	if (Data && Data->IsLoaded())
	{
		const TArray<FOutpostGrayboxMarker>& Spawns = Data->PlayerSpawns();
		if (bDistributedSpawns && Spawns.Num() > 0)
		{
			const TArray<FOutpostGrayboxMarker>& EnemySpawns = Data->EnemySpawns();
			const int32 TotalAnchors = Spawns.Num() + EnemySpawns.Num();
			const int32 AnchorIndex = TotalAnchors > 0 ? (Slot % TotalAnchors) : 0;
			LocalSlot = TotalAnchors > 0 ? (Slot / TotalAnchors) : Slot;
			Marker = AnchorIndex < Spawns.Num() ? &Spawns[AnchorIndex] : &EnemySpawns[AnchorIndex - Spawns.Num()];
		}
		else
		{
			Marker = Spawns.IsValidIndex(ActivePlayerSpawnIndex)
				? &Spawns[ActivePlayerSpawnIndex]
				: Data->FindDefaultPlayerSpawn();
		}
	}
	if (!Marker)
	{
		return RangeSpawnTransform(Slot);
	}

	const FRotator Rot(0.f, Marker->bHasYaw ? Marker->Yaw : 0.f, 0.f);
	FVector Loc = Marker->Pos + FVector(0.f, 0.f, 95.f);
	if (LocalSlot > 0)
	{
		const int32 Row = LocalSlot / 5;
		const int32 ColSlot = LocalSlot % 5;
		const int32 ColStep = (ColSlot + 1) / 2;
		const float Side = (ColSlot % 2 == 1) ? 1.f : -1.f;
		const FRotationMatrix Basis(Rot);
		Loc += Basis.GetUnitAxis(EAxis::Y) * (ColSlot > 0 ? Side * ColStep * 110.f : 0.f);
		Loc += Basis.GetUnitAxis(EAxis::X) * (Row * 120.f);
	}
	return FTransform(Rot, Loc);
}

FTransform AOutpostGameMode::RangeSpawnTransform(int32 Slot) const
{
	if (bDistributedSpawns)
	{
		// Distribute evenly across a wide grid inside the shooting range.
		constexpr int32 GridSide = 12;
		constexpr float Span = AOutpostArena::HalfSize - 500.f;
		const int32 Cell = Slot % (GridSide * GridSide);
		const int32 Gx = Cell % GridSide;
		const int32 Gy = Cell / GridSide;
		const float X = FMath::Lerp(-Span, Span, static_cast<float>(Gx) / static_cast<float>(GridSide - 1));
		const float Y = FMath::Lerp(-Span, Span, static_cast<float>(Gy) / static_cast<float>(GridSide - 1));
		const FRotator Rot(0.f, (Slot * 37) % 360, 0.f);
		return FTransform(Rot, FVector(X, Y, 110.f));
	}
	const float Angle = (Slot % 12) * 30.f;
	const float Radius = 300.f + (Slot / 12) * 140.f;
	const FRotator Rot(0.f, Angle, 0.f);
	return FTransform(Rot, Rot.Vector() * Radius + FVector(0.f, 0.f, 110.f));
}

bool AOutpostGameMode::FindSafeSpawnTransform(const AActor* ActorToPlace, int32 Slot, FTransform& OutTransform) const
{
	const FTransform Base = bUseGraybox ? GrayboxSpawnTransform(Slot) : RangeSpawnTransform(Slot);
	const FRotator Rot = Base.GetRotation().Rotator();
	FVector Candidate = Base.GetLocation();

	if (!ActorToPlace || GetWorld()->FindTeleportSpot(ActorToPlace, Candidate, Rot))
	{
		OutTransform = FTransform(Rot, Candidate);
		return true;
	}

	const FRotationMatrix Basis(Rot);
	const FVector Forward = Basis.GetUnitAxis(EAxis::X);
	const FVector Right = Basis.GetUnitAxis(EAxis::Y);
	for (int32 Ring = 1; Ring <= 3; ++Ring)
	{
		const float Dist = Ring * 120.f;
		for (int32 Dir = 0; Dir < 8; ++Dir)
		{
			const float Rad = FMath::DegreesToRadians(Dir * 45.f);
			Candidate = Base.GetLocation() + (Forward * FMath::Cos(Rad) + Right * FMath::Sin(Rad)) * Dist;
			if (GetWorld()->FindTeleportSpot(ActorToPlace, Candidate, Rot))
			{
				OutTransform = FTransform(Rot, Candidate);
				return true;
			}
		}
	}

	OutTransform = Base;
	return false;
}

bool AOutpostGameMode::TeleportPlayerToSafeSpawn(APlayerController* PC, int32 Slot) const
{
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	FTransform Target;
	const bool bHasSpot = FindSafeSpawnTransform(Pawn, Slot, Target);
	const FRotator TargetRot = Target.GetRotation().Rotator();
	if (!bHasSpot || !Pawn->TeleportTo(Target.GetLocation(), TargetRot, false, false))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost: no unobstructed spawn spot found for player '%s' at slot %d"), *GetNameSafe(PC), Slot);
		return false;
	}
	PC->ClientSetRotation(TargetRot, true);
	PC->SetControlRotation(TargetRot);
	return true;
}

void AOutpostGameMode::RestartPlayer(AController* Player)
{
	if (!Player)
	{
		return;
	}
	if ((bForceRequireAuthForTests || GetNetMode() != NM_Standalone) && !IsPlayerAuthenticated(Player))
	{
		return;
	}
	const int32 Slot = GrayboxPlayerSlot++;
	const FTransform InitialTransform = bUseGraybox ? GrayboxSpawnTransform(Slot) : RangeSpawnTransform(Slot);
	RestartPlayerAtTransform(Player, InitialTransform);
	if (APawn* NewPawn = Player->GetPawn())
	{
		FTransform SafeTransform;
		if (FindSafeSpawnTransform(NewPawn, Slot, SafeTransform)
			&& !SafeTransform.GetLocation().Equals(NewPawn->GetActorLocation(), 1.f))
		{
			const FRotator SafeRot = SafeTransform.GetRotation().Rotator();
			if (NewPawn->TeleportTo(SafeTransform.GetLocation(), SafeRot, false, false))
			{
				Player->ClientSetRotation(SafeRot, true);
				Player->SetControlRotation(SafeRot);
			}
		}
	}
}

FVector AOutpostGameMode::SpawnPoint() const
{
	// At the edge, and away from every player.
	FVector Best = FVector::ZeroVector;
	float BestDistance = -1.f;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		const FVector Point = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * (AOutpostArena::HalfSize - 350.f);
		float Nearest = TNumericLimits<float>::Max();
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), Point));
		}
		if (Nearest > BestDistance)
		{
			BestDistance = Nearest;
			Best = Point;
		}
	}
	return Best;
}

void AOutpostGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (UOutpostRescueSubsystem* RescueSub = UOutpostRescueSubsystem::Find(this))
	{
		RescueSub->ServerTickRescues(DeltaSeconds);
	}

	const FString CurrentRoomCVar = OutpostGraybox::GetRoomCVar();
	if (CurrentRoomCVar != LastRoomCVar)
	{
		LastRoomCVar = CurrentRoomCVar;
		bool bRequestedGraybox = bUseGraybox;
		if (OutpostGraybox::ParseRoomArg(CurrentRoomCVar, bRequestedGraybox) && bRequestedGraybox != bUseGraybox)
		{
			SetRoomMode(bRequestedGraybox);
		}
	}

	WorstTick = FMath::Max(WorstTick, DeltaSeconds);
	TickSamplesMs.Add(DeltaSeconds * 1000.f);
	PeakPlayers = FMath::Max(PeakPlayers, GetNumPlayers());
	ReportTimer += DeltaSeconds;
	const float ReportInterval = FMath::Max(1.f, CVarLoadReportSeconds.GetValueOnGameThread());
	if (ReportTimer >= ReportInterval)
	{
		int32 Kills = 0, Alive = 0, Awake = 0, PingCount = 0;
		float Lowest = 100.f, PingSum = 0.f;
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			Kills += It->GetKills();
			Lowest = FMath::Min(Lowest, It->GetHealth());
			if (const APlayerState* PS = It->GetPlayerState())
			{
				PingSum += PS->GetPingInMilliseconds();
				PingCount++;
			}
		}
		for (const AOutpostEnemy* Enemy : Pool)
		{
			if (Enemy && Enemy->IsAlive())
			{
				Alive++;
				if (Enemy->IsAwake())
				{
					Awake++;
				}
			}
		}

		float AvgTickMs = 0.f;
		float P99TickMs = 0.f;
		if (TickSamplesMs.Num() > 0)
		{
			double SumMs = 0.0;
			// Emit raw per-tick samples in compact chunks so loadtest.ps1 can compute true steady-state p99 across the full window.
			FString TickLine;
			TickLine.Reserve(512);
			for (int32 i = 0; i < TickSamplesMs.Num(); ++i)
			{
				const float SampleMs = TickSamplesMs[i];
				SumMs += SampleMs;
				if (!TickLine.IsEmpty())
				{
					TickLine.AppendChar(TEXT(' '));
				}
				TickLine.Append(FString::Printf(TEXT("%.2f"), SampleMs));
				if ((i + 1) % 64 == 0 || i + 1 == TickSamplesMs.Num())
				{
					UE_LOG(LogTemp, Display, TEXT("OUTPOST_LOAD_TICK_MS %s"), *TickLine);
					TickLine.Reset();
				}
			}
			AvgTickMs = static_cast<float>(SumMs / static_cast<double>(TickSamplesMs.Num()));
			TickSamplesMs.Sort();
			const int32 P99Index = FMath::Clamp(FMath::CeilToInt(TickSamplesMs.Num() * 0.99f) - 1, 0, TickSamplesMs.Num() - 1);
			P99TickMs = TickSamplesMs[P99Index];
		}

		double AvgOutKbits = 0.0;
		double AvgInKbits = 0.0;
		int32 ConnCount = 0;
		if (UNetDriver* NetDriver = GetWorld()->GetNetDriver())
		{
			double TotalOutBytes = 0.0;
			double TotalInBytes = 0.0;
			for (const UNetConnection* Conn : NetDriver->ClientConnections)
			{
				if (Conn)
				{
					TotalOutBytes += static_cast<double>(Conn->OutBytesPerSecond);
					TotalInBytes += static_cast<double>(Conn->InBytesPerSecond);
					ConnCount++;
				}
			}
			if (ConnCount > 0)
			{
				AvgOutKbits = (TotalOutBytes / static_cast<double>(ConnCount)) * 8.0 / 1000.0;
				AvgInKbits = (TotalInBytes / static_cast<double>(ConnCount)) * 8.0 / 1000.0;
			}
		}
		const double MemMB = static_cast<double>(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024.0);
		const float AvgPingMs = PingCount > 0 ? (PingSum / static_cast<float>(PingCount)) : 0.f;

		UE_LOG(LogTemp, Display, TEXT("outpost: players %d, kills %d, lowest health %.0f, enemies %d of %d (awake %d), avg tick %.1f ms, p99 %.1f ms, worst tick %.1f ms, avg ping %.0f ms"),
			GetNumPlayers(), Kills, Lowest, Alive, Pool.Num(), Awake, AvgTickMs, P99TickMs, WorstTick * 1000.f, AvgPingMs);
		UE_LOG(LogTemp, Display, TEXT("OUTPOST_LOAD_STAT players=%d peak=%d conns=%d disconnects=%d alive=%d awake=%d tick_avg_ms=%.2f tick_p99_ms=%.2f tick_max_ms=%.2f out_kbits=%.1f in_kbits=%.1f mem_mb=%.1f ping_avg_ms=%.1f"),
			GetNumPlayers(), PeakPlayers, ConnCount, DisconnectCount, Alive, Awake,
			AvgTickMs, P99TickMs, WorstTick * 1000.f, AvgOutKbits, AvgInKbits, MemMB, AvgPingMs);

		TickSamplesMs.Reset();
		ReportTimer = WorstTick = 0.f;
	}

	if (GetNumPlayers() == 0)
	{
		return;
	}
	if (CVarEnemies.GetValueOnGameThread() < 0)
	{
		return;
	}
	if (bUseGraybox)
	{
		TickGrayboxEnemies(DeltaSeconds);
		return;
	}
	const FOutpostWaveDef& Wave = UOutpostData::Get(this).Wave();
	const int32 Wanted = CVarEnemies.GetValueOnGameThread() > 0 ? CVarEnemies.GetValueOnGameThread() : Wave.Alive + 4 * (GetNumPlayers() - 1);
	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer > 0.f)
	{
		return;
	}

	int32 Alive = 0;
	for (AOutpostEnemy* Enemy : Pool)
	{
		Alive += Enemy && Enemy->IsAlive();
	}
	if (Alive >= Wanted)
	{
		return;
	}
	const bool bFastSpawn = CVarFastSpawn.GetValueOnGameThread() > 0;
	const int32 Batch = bFastSpawn ? FMath::Min(8, Wanted - Alive) : 1;
	SpawnTimer = bFastSpawn ? 0.05f : (Alive < Wanted / 2 ? 0.15f : Wave.RespawnSeconds);
	for (int32 i = 0; i < Batch; ++i)
	{
		AOutpostEnemy* Free = AcquirePooledEnemy();
		if (!Free)
		{
			break;
		}
		Spawned++;
		const bool bOld = Wave.OldEvery > 0 && Spawned % Wave.OldEvery == 0 && UOutpostData::Get(this).Enemies().Num() > 1;
		Free->Activate(bOld ? 1 : 0, SpawnPoint());
	}
}

int32 AOutpostGameMode::ResolveEnemyDefIndex(const FString& MarkerName)
{
	const TArray<FOutpostEnemyDef>& Defs = UOutpostData::Get(this).Enemies();
	for (int32 i = 0; i < Defs.Num(); ++i)
	{
		if (Defs[i].Id.Equals(MarkerName, ESearchCase::IgnoreCase))
		{
			return i;
		}
	}
	// Fallback until Auftrag 4 defines spitter, shepherd and porter in enemies.json.
	const int32 FallbackIndex = Defs.Num() > 1 && !MarkerName.Equals(TEXT("runner"), ESearchCase::IgnoreCase) ? 1 : 0;
	const FString Key = MarkerName.ToLower();
	if (!WarnedMissingEnemyDefs.Contains(Key))
	{
		WarnedMissingEnemyDefs.Add(Key);
		const FString FallbackId = Defs.IsValidIndex(FallbackIndex) ? Defs[FallbackIndex].Id : TEXT("none");
		UE_LOG(LogTemp, Warning, TEXT("outpost: enemy type '%s' missing in enemies.json, falling back to '%s'"), *MarkerName, *FallbackId);
	}
	return FallbackIndex;
}

AOutpostEnemy* AOutpostGameMode::AcquirePooledEnemy()
{
	for (AOutpostEnemy* Enemy : Pool)
	{
		if (Enemy && Enemy->IsReusable())
		{
			return Enemy;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* SpawnedEnemy = GetWorld()->SpawnActor<AOutpostEnemy>(FVector(0, 0, -5000), FRotator::ZeroRotator, Params);
	if (SpawnedEnemy)
	{
		Pool.Add(SpawnedEnemy);
	}
	return SpawnedEnemy;
}

void AOutpostGameMode::ActivateEnemyAtMarker(AOutpostEnemy* Enemy, const FOutpostGrayboxMarker& Marker)
{
	if (!Enemy)
	{
		return;
	}
	const int32 DefIndex = ResolveEnemyDefIndex(Marker.Name);
	Enemy->Activate(DefIndex, Marker.Pos);
	Enemy->SetQuestEnemyTag(FName(*Marker.Name));
	// Guard against markers slightly intersecting cover boxes until graybox.json is adjusted.
	FVector SafeLocation = Enemy->GetActorLocation();
	if (GetWorld()->FindTeleportSpot(Enemy, SafeLocation, Enemy->GetActorRotation()))
	{
		Enemy->SetActorLocation(SafeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	}
	Enemy->SetHomeLocation(Enemy->GetActorLocation());
}

void AOutpostGameMode::TickGrayboxEnemies(float DeltaSeconds)
{
	// In the core campaign, quests determine the enemy population (no duplicate fixed graybox spawns).
	if (CVarGrayboxAmbientEnemies.GetValueOnGameThread() <= 0 && UOutpostQuestSubsystem::Find(GetWorld()) != nullptr)
	{
		return;
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	const TArray<FOutpostGrayboxMarker>& EnemySpawns = Data->EnemySpawns();
	if (EnemySpawns.IsEmpty())
	{
		return;
	}

	const int32 OverrideWanted = CVarEnemies.GetValueOnGameThread();
	if (OverrideWanted == 0)
	{
		if (bGrayboxEnemiesSpawned)
		{
			return;
		}
		bGrayboxEnemiesSpawned = true;
		int32 FallbackCount = 0;
		const TArray<FOutpostEnemyDef>& Defs = UOutpostData::Get(this).Enemies();
		for (const FOutpostGrayboxMarker& Marker : EnemySpawns)
		{
			const bool bExact = Defs.ContainsByPredicate([&Marker](const FOutpostEnemyDef& D)
			{
				return D.Id.Equals(Marker.Name, ESearchCase::IgnoreCase);
			});
			if (!bExact)
			{
				FallbackCount++;
			}
			ActivateEnemyAtMarker(AcquirePooledEnemy(), Marker);
		}
		UE_LOG(LogTemp, Display, TEXT("outpost: spawned %d graybox enemies (%d using fallback enemy def)"),
			EnemySpawns.Num(), FallbackCount);
		return;
	}

	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer > 0.f)
	{
		return;
	}
	int32 Alive = 0;
	for (AOutpostEnemy* Enemy : Pool)
	{
		Alive += Enemy && Enemy->IsAlive();
	}
	if (Alive >= OverrideWanted)
	{
		return;
	}
	const FOutpostWaveDef& Wave = UOutpostData::Get(this).Wave();
	const bool bFastSpawn = CVarFastSpawn.GetValueOnGameThread() > 0;
	const int32 Batch = bFastSpawn ? FMath::Min(8, OverrideWanted - Alive) : 1;
	SpawnTimer = bFastSpawn ? 0.05f : (Alive < OverrideWanted / 2 ? 0.15f : Wave.RespawnSeconds);
	for (int32 i = 0; i < Batch; ++i)
	{
		const FOutpostGrayboxMarker& Marker = EnemySpawns[NextGrayboxEnemyMarker % EnemySpawns.Num()];
		NextGrayboxEnemyMarker++;
		ActivateEnemyAtMarker(AcquirePooledEnemy(), Marker);
	}
}
