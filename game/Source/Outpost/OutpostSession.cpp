#include "OutpostSession.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostGameMode.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "OutpostLift.h"
#include "OutpostQuest.h"
#include "OutpostRescue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FText SessionText(const TCHAR* Key, const TCHAR* Fallback)
	{
		return OutpostHudLayout::GetLocalizedText(Key, Fallback);
	}
}

AOutpostSessionAuthProxy::AOutpostSessionAuthProxy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
}

void AOutpostSessionAuthProxy::BeginPlay()
{
	Super::BeginPlay();
	// KO1-8: Submit accountless key once for every locally-controlled player (remote clients AND listen-server host).
	if (!bSubmittedFromClient)
	{
		const APlayerController* PC = Cast<APlayerController>(GetOwner());
		if (PC && PC->IsLocalController())
		{
			if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
			{
				bSubmittedFromClient = true;
				const FString ClientKey = Save->GetOrCreateClientKey();
				if (HasAuthority())
				{
					ServerAuthenticateKey_Implementation(ClientKey);
				}
				else
				{
					ServerAuthenticateKey(ClientKey);
				}
			}
		}
	}
}

bool AOutpostSessionAuthProxy::ValidateAndAcceptKeyOnServer(const FString& CandidateKey)
{
	if (!HasAuthority())
	{
		return false;
	}
	// Identity may only be submitted ONCE per connection (cannot retry or swap identity mid-session).
	if (bAuthAttempted)
	{
		return false;
	}
	bAuthAttempted = true;

	if (!OutpostSaveStorage::IsValidIdentityKeyFormat(CandidateKey))
	{
		bAuthenticated = false;
		AuthenticatedIdentityHash.Reset();
		UE_LOG(LogTemp, Warning, TEXT("outpost auth: rejected malformed client identity key"));
		return false;
	}
	// Store ONLY a non-reversible SHA-1 hash; never store or log the raw key.
	AuthenticatedIdentityHash = OutpostSaveStorage::ComputePublicIdentityHash(CandidateKey);
	bAuthenticated = true;
	return true;
}

void AOutpostSessionAuthProxy::ServerAuthenticateKey_Implementation(const FString& ClientKey)
{
	const bool bValidKey = ValidateAndAcceptKeyOnServer(ClientKey);
	bool bRegistered = bValidKey;
	FString RejectReason;

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	AOutpostGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AOutpostGameMode>() : nullptr;
	if (bValidKey && GM && PC)
	{
		bRegistered = GM->RegisterAuthenticatedPlayer(PC, AuthenticatedIdentityHash, RejectReason);
		if (!bRegistered)
		{
			bAuthenticated = false;
			AuthenticatedIdentityHash.Reset();
			UE_LOG(LogTemp, Warning, TEXT("outpost auth: rejected connection (%s)"), *RejectReason);
		}
	}
	else if (bValidKey && PC)
	{
		if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(PC))
		{
			if (UOutpostInventoryComponent* Inv = PS->GetInventory())
			{
				Inv->InitializeLoadout(AuthenticatedIdentityHash, true);
			}
		}
	}

	ClientAuthResult(bRegistered);
	if (!bRegistered && GM && PC)
	{
		GM->RejectUnauthenticatedPlayer(PC, SessionText(TEXT("SessionOfflineNotice"), TEXT("Authentication failed.")));
	}
}

void AOutpostSessionAuthProxy::ClientAuthResult_Implementation(bool bAccepted)
{
	if (bAccepted)
	{
		if (UOutpostSessionSubsystem* Session = UOutpostSessionSubsystem::Find(this))
		{
			Session->NotifyOnlineConnected();
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost auth: server rejected client identity"));
		if (UOutpostSessionSubsystem* Session = UOutpostSessionSubsystem::Find(this))
		{
			Session->HandleConnectionFailure(ENetworkFailure::ConnectionLost, TEXT("Authentication rejected"));
		}
	}
}

void UOutpostSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSaveSubsystem>();

	LoadServerConfiguration();

	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		BeforeSaveHandle = Save->OnBeforeSave().AddUObject(this, &UOutpostSessionSubsystem::HandleBeforeSave);
	}

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UOutpostSessionSubsystem::OnEngineNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UOutpostSessionSubsystem::OnEngineTravelFailure);
	}
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UOutpostSessionSubsystem::HandleCoreTick), 0.1f);
}

void UOutpostSessionSubsystem::Deinitialize()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		if (BeforeSaveHandle.IsValid())
		{
			Save->OnBeforeSave().Remove(BeforeSaveHandle);
			BeforeSaveHandle.Reset();
		}
	}
	if (GEngine)
	{
		if (NetworkFailureHandle.IsValid())
		{
			GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
			NetworkFailureHandle.Reset();
		}
		if (TravelFailureHandle.IsValid())
		{
			GEngine->OnTravelFailure().Remove(TravelFailureHandle);
			TravelFailureHandle.Reset();
		}
	}
	Super::Deinitialize();
}

UOutpostSessionSubsystem* UOutpostSessionSubsystem::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostSessionSubsystem>() : nullptr;
}

double UOutpostSessionSubsystem::GetCurrentWallSeconds() const
{
	return FPlatformTime::Seconds() + TestClockOffsetSeconds;
}

bool UOutpostSessionSubsystem::IsValidServerAddressFormat(const FString& Candidate)
{
	if (Candidate.IsEmpty() || Candidate.Len() > 260)
	{
		return false;
	}
	// Reject any whitespace, control chars or URL/query characters.
	for (TCHAR Ch : Candidate)
	{
		if (Ch <= 0x20 || Ch == TEXT('/') || Ch == TEXT('\\') || Ch == TEXT('?') || Ch == TEXT('#') || Ch == TEXT('@'))
		{
			return false;
		}
	}

	FString HostPart;
	FString PortPart;
	if (Candidate.StartsWith(TEXT("[")))
	{
		int32 CloseBracket = INDEX_NONE;
		if (!Candidate.FindChar(TEXT(']'), CloseBracket) || CloseBracket <= 1)
		{
			return false;
		}
		HostPart = Candidate.Mid(1, CloseBracket - 1);
		if (CloseBracket + 2 >= Candidate.Len() || Candidate[CloseBracket + 1] != TEXT(':'))
		{
			return false;
		}
		PortPart = Candidate.Mid(CloseBracket + 2);
		for (TCHAR Ch : HostPart)
		{
			const bool bOk = (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| (Ch >= TEXT('a') && Ch <= TEXT('f'))
				|| (Ch >= TEXT('A') && Ch <= TEXT('F'))
				|| Ch == TEXT(':') || Ch == TEXT('.');
			if (!bOk) { return false; }
		}
	}
	else
	{
		int32 ColonIdx = INDEX_NONE;
		if (!Candidate.FindLastChar(TEXT(':'), ColonIdx) || ColonIdx <= 0 || ColonIdx + 1 >= Candidate.Len())
		{
			return false;
		}
		HostPart = Candidate.Left(ColonIdx);
		PortPart = Candidate.Mid(ColonIdx + 1);
		// Reject extra colons outside bracketed IPv6, and validate DNS/IPv4 host characters.
		bool bHasAlphaNum = false;
		for (TCHAR Ch : HostPart)
		{
			const bool bAlphaNum = (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| (Ch >= TEXT('a') && Ch <= TEXT('z'))
				|| (Ch >= TEXT('A') && Ch <= TEXT('Z'));
			if (bAlphaNum) { bHasAlphaNum = true; continue; }
			if (Ch != TEXT('.') && Ch != TEXT('-'))
			{
				return false;
			}
		}
		if (!bHasAlphaNum || HostPart.StartsWith(TEXT(".")) || HostPart.EndsWith(TEXT(".")) || HostPart.Contains(TEXT("..")))
		{
			return false;
		}
	}

	if (PortPart.IsEmpty() || PortPart.Len() > 5 || !PortPart.IsNumeric())
	{
		return false;
	}
	const int32 PortNum = FCString::Atoi(*PortPart);
	return PortNum >= 1 && PortNum <= 65535;
}

bool UOutpostSessionSubsystem::LoadExternalServerAddress(const FString& ServerJsonPath, FString& OutAddress)
{
	OutAddress.Reset();
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *ServerJsonPath))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	// Strictly require "address" to be a JSON string (never number/bool/object/array) matching host:port!
	const TSharedPtr<FJsonValue> AddrVal = Root->TryGetField(TEXT("address"));
	if (!AddrVal.IsValid() || AddrVal->Type != EJson::String)
	{
		return false;
	}
	FString Addr = AddrVal->AsString();
	Addr.TrimStartAndEndInline();
	if (!IsValidServerAddressFormat(Addr))
	{
		return false;
	}
	OutAddress = MoveTemp(Addr);
	return true;
}

void UOutpostSessionSubsystem::LoadServerConfiguration()
{
	ConfiguredServerAddress.Reset();
	// Server address is loaded strictly from external Content/Data/server.json (gitignored, injected only during packaging).
	// Any missing or invalid file silently leaves ConfiguredServerAddress empty so the game falls back cleanly to solo play.
	const FString ExternalConfigPath = FPaths::ProjectContentDir() / TEXT("Data/server.json");
	LoadExternalServerAddress(ExternalConfigPath, ConfiguredServerAddress);
}

void UOutpostSessionSubsystem::ConfigureForTests(const FString& InServerAddress, bool bInSuppressActualTravelAndExit)
{
	const FString Trimmed = InServerAddress.TrimStartAndEnd();
	ConfiguredServerAddress = IsValidServerAddressFormat(Trimmed) ? Trimmed : FString();
	bSuppressTravelAndExitForTests = bInSuppressActualTravelAndExit;
	ConnectAttemptCount = 0;
	LocalWorldReloadCountForTests = 0;
	TestClockOffsetSeconds = 0.0;
	bDisconnectPendingForTests = false;
}

void UOutpostSessionSubsystem::CancelPendingNetworkTravel()
{
	if (bSuppressTravelAndExitForTests || !GEngine)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		GEngine->CancelPending(World);
		// Also clear any queued TravelURL on the WorldContext so UE cannot travel on the next tick!
		if (FWorldContext* Ctx = GEngine->GetWorldContextFromWorld(World))
		{
			Ctx->TravelURL.Empty();
		}
		if (World->GetNetMode() == NM_Client)
		{
			GEngine->ShutdownWorldNetDriver(World);
		}
	}
}

bool UOutpostSessionSubsystem::IsDisconnectCompleted() const
{
	if (bSuppressTravelAndExitForTests)
	{
		return !bDisconnectPendingForTests;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	if (World->GetNetDriver() != nullptr)
	{
		return false;
	}
	if (GEngine)
	{
		if (const FWorldContext* Ctx = GEngine->GetWorldContextFromWorld(World))
		{
			if (Ctx->PendingNetGame != nullptr || !Ctx->TravelURL.IsEmpty())
			{
				return false;
			}
		}
	}
	return true;
}

void UOutpostSessionSubsystem::RequestLocalWorldReload(const TCHAR* Options)
{
	LocalWorldReloadCountForTests++;
	if (bSuppressTravelAndExitForTests)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, TEXT("/Engine/Maps/Entry"), true, Options ? Options : TEXT(""));
	}
}

void UOutpostSessionSubsystem::HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem)
{
	if (!SaveSubsystem)
	{
		return;
	}
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	FVector SaveLocation = Pawn->GetActorLocation();
	float SaveYaw = PC ? PC->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw;
	FName FloorZone = NAME_None;
	if (const ACharacter* Char = Cast<ACharacter>(Pawn))
	{
		if (const UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			FloorZone = OutpostGraybox::FindComponentZone(Move->CurrentFloor.HitResult.GetComponent());
		}
	}

	// B11: Resolve owning AOutpostCharacter even if PC currently views/possesses a rescue drone, and persist
	// its designated safe point (e.g. Airlock in Nest) whenever saving or quitting while downed.
	const AOutpostCharacter* OutpostChar = Cast<AOutpostCharacter>(Pawn);
	if (!OutpostChar)
	{
		if (const AOutpostRescueDrone* Drone = Cast<AOutpostRescueDrone>(Pawn))
		{
			OutpostChar = Drone->GetOwningCharacter();
		}
	}
	if (OutpostChar && OutpostChar->IsDowned())
	{
		FOutpostSafePointInfo SafePt;
		if (UOutpostRescueSubsystem::ResolveSafeSaveLocationForDownedPlayer(OutpostChar, SafePt))
		{
			SaveSubsystem->SetWorldPlaceInMemory(SafePt.Location, SafePt.Yaw, SafePt.ZoneId);
			return;
		}
	}

	// Single authoritative world-place writer: if saving while riding or standing inside the lift/shaft,
	// substitute a guaranteed safe station spot so reloading never drops the player into the shaft.
	if (const AOutpostLift* Lift = AOutpostLift::FindLift(World, 0))
	{
		const TArray<FVector>& LiftPath = Lift->GetPath();
		const bool bInsideCabin = OutpostLiftRules::IsPointInsideCabin(Lift->GetActorLocation(), SaveLocation);
		const bool bInShaftOrNest = !LiftPath.IsEmpty() && OutpostLiftRules::IsPointInLiftShaftOrNest(LiftPath, SaveLocation);
		const EOutpostLiftPhase Phase = Lift->GetPhase();
		const bool bMovingOrTop = (Phase == EOutpostLiftPhase::MovingUp
			|| Phase == EOutpostLiftPhase::ArrivedAtTop
			|| Phase == EOutpostLiftPhase::ReturningDown);

		if (bInsideCabin || (bInShaftOrNest && (bMovingOrTop || SaveLocation.Z > -1800.f)))
		{
			if (bMovingOrTop || SaveLocation.Z > -1800.f)
			{
				const FTransform SafeTop = Lift->GetSafeTopExitTransform();
				SaveLocation = SafeTop.GetLocation();
				SaveYaw = SafeTop.GetRotation().Rotator().Yaw;
				FloorZone = TEXT("raum5_porter");
			}
			else if (!LiftPath.IsEmpty())
			{
				SaveLocation = LiftPath[0] + FVector(-500.f, 0.f, 95.f);
				FloorZone = TEXT("nest6_hoehle");
			}
		}
	}

	SaveSubsystem->SetWorldPlaceInMemory(SaveLocation, SaveYaw, FloorZone);
}

void UOutpostSessionSubsystem::Play()
{
	if (State == EOutpostSessionState::SearchingServer)
	{
		return;
	}
	if (ConfiguredServerAddress.IsEmpty())
	{
		StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		return;
	}

	const double Now = GetCurrentWallSeconds();
	SearchDeadlineSeconds = Now + static_cast<double>(DefaultSearchTimeoutSeconds);
	ReconnectDeadlineSeconds = 0.0;
	NextReconnectAttemptSeconds = 0.0;
	ReconnectSecondsRemaining = 0.f;
	TransitionState(EOutpostSessionState::SearchingServer, SessionText(TEXT("SessionSearching"), TEXT("Checking server...")));
	BeginConnectAttempt();
}

void UOutpostSessionSubsystem::PlayOffline()
{
	StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
}

void UOutpostSessionSubsystem::Cancel()
{
	if (State == EOutpostSessionState::SearchingServer
		|| State == EOutpostSessionState::Reconnecting
		|| State == EOutpostSessionState::ReconnectTimedOut)
	{
		CancelPendingNetworkTravel();
		SearchDeadlineSeconds = 0.0;
		ReconnectDeadlineSeconds = 0.0;
		NextReconnectAttemptSeconds = 0.0;
		ReconnectSecondsRemaining = 0.f;
		TransitionState(EOutpostSessionState::Idle, SessionText(TEXT("SessionCancelled"), TEXT("Connection cancelled.")));
	}
}

void UOutpostSessionSubsystem::QuitToMenu()
{
	const UWorld* World = GetWorld();
	// Remember prior network involvement BEFORE CancelPendingNetworkTravel shuts down the NetDriver!
	const bool bWasNetworkActive = (State == EOutpostSessionState::SearchingServer
		|| State == EOutpostSessionState::PlayingOnline
		|| State == EOutpostSessionState::Reconnecting
		|| State == EOutpostSessionState::ReconnectTimedOut
		|| (World && World->GetNetMode() == NM_Client));

	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SaveActiveProfile(true);
		// Always return to Offline profile before returning to a local world so Online data can never leak into Offline.
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
	}
	CancelPendingNetworkTravel();
	SearchDeadlineSeconds = 0.0;
	ReconnectDeadlineSeconds = 0.0;
	NextReconnectAttemptSeconds = 0.0;
	ReconnectSecondsRemaining = 0.f;
	TransitionState(EOutpostSessionState::Idle, FText::GetEmpty());

	if (bWasNetworkActive)
	{
		RequestLocalWorldReload(TEXT(""));
	}
	else if (UWorld* LocalWorld = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		// Halt the solo simulation immediately on return to Main Menu (never pause multiplayer servers!).
		if (LocalWorld->IsGameWorld() && LocalWorld->GetNetMode() == NM_Standalone)
		{
			if (APlayerController* PC = LocalWorld->GetFirstPlayerController())
			{
				PC->SetPause(true);
			}
		}
	}
}

void UOutpostSessionSubsystem::QuitGame()
{
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SaveActiveProfile(true);
	}
	CancelPendingNetworkTravel();
	if (!bSuppressTravelAndExitForTests)
	{
		FGenericPlatformMisc::RequestExit(false);
	}
}

void UOutpostSessionSubsystem::StartLocalOfflineSession(const FText& Notice)
{
	const UWorld* World = GetWorld();
	// Remember prior network involvement BEFORE CancelPendingNetworkTravel shuts down the NetDriver!
	// Decision: anyone who was online or attempting to connect ALWAYS reloads a clean local world.
	const bool bWasNetworkActive = (State == EOutpostSessionState::SearchingServer
		|| State == EOutpostSessionState::PlayingOnline
		|| State == EOutpostSessionState::Reconnecting
		|| State == EOutpostSessionState::ReconnectTimedOut
		|| (World && World->GetNetMode() == NM_Client));

	CancelPendingNetworkTravel();

	SearchDeadlineSeconds = 0.0;
	ReconnectDeadlineSeconds = 0.0;
	NextReconnectAttemptSeconds = 0.0;
	ReconnectSecondsRemaining = 0.f;

	FText EffectiveNotice = Notice;
	bool bHadLoadedProfileBefore = false;
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		bHadLoadedProfileBefore = Save->HasLoadedAnyProfile();
		// Switch to Offline profile BEFORE any local world opens so the Online character never enters an Offline world.
		if (Save->GetActiveProfile() != EOutpostProfileMode::Offline)
		{
			Save->SaveActiveProfile(true);
		}
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
		if (Save->IsStorageReadOnly() && !Save->GetStorageWarning().IsEmpty())
		{
			EffectiveNotice = Save->GetStorageWarning();
		}
	}

	TransitionState(EOutpostSessionState::PlayingOffline, EffectiveNotice);

	if (bWasNetworkActive)
	{
		RequestLocalWorldReload(TEXT("room=graybox"));
	}
	else if (UWorld* LocalWorld = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		if (LocalWorld->IsGameWorld() && LocalWorld->GetNetMode() == NM_Standalone)
		{
			if (APlayerController* PC = LocalWorld->GetFirstPlayerController())
			{
				// Unpause standalone solo simulation once Play / PlayOffline starts gameplay.
				if (LocalWorld->IsPaused())
				{
					PC->SetPause(false);
				}
				// Auftrag F2 A.3: On first solo start after deferred Main Menu profile load,
				// place the existing player once via TeleportPlayerToSafeSpawn(PC, 0) so saved
				// position, mid-shaft lift exit, post-boss safe spawn, and spot clearance apply.
				if (!bHadLoadedProfileBefore)
				{
					// Restore saved quest progress and world gates (e.g. sperre_untere_ebene) BEFORE
					// TeleportPlayerToSafeSpawn evaluates saved-position gate safety.
					if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(LocalWorld))
					{
						QuestSys->Tick(0.f);
						const FString SoloKey = UOutpostQuestSubsystem::ResolvePlayerKey(PC);
						if (!SoloKey.IsEmpty())
						{
							QuestSys->RegisterOrRestorePlayer(SoloKey);
						}
					}
					if (AOutpostGameMode* GM = LocalWorld->GetAuthGameMode<AOutpostGameMode>())
					{
						GM->TeleportPlayerToSafeSpawn(PC, 0);
					}
				}
			}
		}
	}
}

void UOutpostSessionSubsystem::BeginConnectAttempt()
{
	if (ConfiguredServerAddress.IsEmpty())
	{
		return;
	}
	ConnectAttemptCount++;
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		(void)Save->GetOrCreateClientKey();
	}
	if (bSuppressTravelAndExitForTests)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			// Shipping builds compile with NO_LOGGING=1; only the player key is secret (never placed in URLs).
			PC->ClientTravel(ConfiguredServerAddress, TRAVEL_Absolute);
		}
	}
}

bool UOutpostSessionSubsystem::NotifyOnlineConnected()
{
	// Reject late connections that arrive after Cancel() or after falling back to PlayingOffline.
	if (State != EOutpostSessionState::SearchingServer
		&& State != EOutpostSessionState::Reconnecting
		&& State != EOutpostSessionState::PlayingOnline)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost session: rejecting late online connection while in state %d"), static_cast<int32>(State));
		CancelPendingNetworkTravel();
		RequestLocalWorldReload(TEXT("room=graybox"));
		return false;
	}

	SearchDeadlineSeconds = 0.0;
	ReconnectDeadlineSeconds = 0.0;
	NextReconnectAttemptSeconds = 0.0;
	ReconnectSecondsRemaining = 0.f;

	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SetActiveProfile(EOutpostProfileMode::Online);
	}
	TransitionState(EOutpostSessionState::PlayingOnline, FText::GetEmpty());
	return true;
}

void UOutpostSessionSubsystem::HandleConnectionFailure(ENetworkFailure::Type FailureType, const FString& RawErrorString)
{
	UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr;
	const FString KeyForRedaction = (Save && Save->HasClientKey()) ? Save->GetOrCreateClientKey() : FString();
	const FString SafeErr = OutpostSaveStorage::RedactSensitiveTokens(RawErrorString, KeyForRedaction, ConfiguredServerAddress);

	UE_LOG(LogTemp, Warning, TEXT("outpost session: network failure (%s) while in state %d: %s"),
		ENetworkFailure::ToString(FailureType), static_cast<int32>(State), *SafeErr);

	if (State == EOutpostSessionState::SearchingServer)
	{
		StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		return;
	}

	if (State == EOutpostSessionState::PlayingOnline)
	{
		if (Save)
		{
			Save->SaveActiveProfile(true);
		}
		// Actively tear down the broken NetDriver/pending travel, then wait until IsDisconnectCompleted() is true before reconnecting.
		CancelPendingNetworkTravel();
		const double Now = GetCurrentWallSeconds();
		ReconnectDeadlineSeconds = Now + static_cast<double>(DefaultReconnectWindowSeconds);
		NextReconnectAttemptSeconds = Now + static_cast<double>(DefaultFirstReconnectDelaySeconds);
		ReconnectSecondsRemaining = DefaultReconnectWindowSeconds;
		TransitionState(
			EOutpostSessionState::Reconnecting,
			SessionText(TEXT("SessionReconnecting"), TEXT("Connection lost. Reconnecting...")));
	}
}

void UOutpostSessionSubsystem::OnEngineNetworkFailure(
	UWorld* World,
	UNetDriver* NetDriver,
	ENetworkFailure::Type FailureType,
	const FString& ErrorString)
{
	if (World && GetWorld() && World != GetWorld())
	{
		return;
	}
	HandleConnectionFailure(FailureType, ErrorString);
}

void UOutpostSessionSubsystem::OnEngineTravelFailure(
	UWorld* World,
	ETravelFailure::Type FailureType,
	const FString& ErrorString)
{
	if (World && GetWorld() && World != GetWorld())
	{
		return;
	}
	HandleConnectionFailure(ENetworkFailure::PendingConnectionFailure, ErrorString);
}

bool UOutpostSessionSubsystem::HandleCoreTick(float /*DeltaSeconds*/)
{
	// Ignore FTSTicker's frame-delta parameter; evaluate against real FPlatformTime::Seconds() wall clock!
	TickSession(0.f);
	return true;
}

void UOutpostSessionSubsystem::SimulateCoreTickForTests(float FrameDeltaSeconds, double WallAdvanceSeconds)
{
	if (bSuppressTravelAndExitForTests && WallAdvanceSeconds > 0.0)
	{
		TestClockOffsetSeconds += WallAdvanceSeconds;
	}
	HandleCoreTick(FrameDeltaSeconds);
}

void UOutpostSessionSubsystem::TickSession(float DeltaSeconds)
{
	if (DeltaSeconds > 0.f && bSuppressTravelAndExitForTests)
	{
		TestClockOffsetSeconds += static_cast<double>(DeltaSeconds);
	}
	const double Now = GetCurrentWallSeconds();

	if (State == EOutpostSessionState::SearchingServer)
	{
		if (Now >= SearchDeadlineSeconds)
		{
			StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		}
	}
	else if (State == EOutpostSessionState::Reconnecting)
	{
		const double Remaining = ReconnectDeadlineSeconds - Now;
		ReconnectSecondsRemaining = static_cast<float>(FMath::Max(0.0, Remaining));
		if (Remaining <= 0.0)
		{
			CancelPendingNetworkTravel();
			NextReconnectAttemptSeconds = 0.0;
			TransitionState(
				EOutpostSessionState::ReconnectTimedOut,
				SessionText(TEXT("SessionReconnectTimedOut"), TEXT("Server unreachable. Continue offline?")));
			return;
		}
		if (NextReconnectAttemptSeconds > 0.0 && Now >= NextReconnectAttemptSeconds)
		{
			// Only start the next reconnect attempt once UE has actually finished tearing down the previous NetDriver/PendingNetGame!
			if (!IsDisconnectCompleted())
			{
				CancelPendingNetworkTravel();
				return;
			}
			NextReconnectAttemptSeconds = Now + static_cast<double>(DefaultReconnectAttemptIntervalSeconds);
			BeginConnectAttempt();
		}
	}
}

void UOutpostSessionSubsystem::TransitionState(EOutpostSessionState NewState, const FText& NewNotice)
{
	const bool bChanged = (State != NewState) || !StatusNotice.EqualTo(NewNotice);
	State = NewState;
	StatusNotice = NewNotice;
	if (bChanged)
	{
		StateChangedEvent.Broadcast(State, StatusNotice);
	}
}
