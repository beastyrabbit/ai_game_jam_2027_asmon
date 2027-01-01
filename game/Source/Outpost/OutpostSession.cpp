#include "OutpostSession.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineLogs.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostGraybox.h"
#include "OutpostHud.h"
#include "OutpostInventory.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FText SessionText(const TCHAR* Key, const TCHAR* Fallback)
	{
		return OutpostHudLayout::GetLocalizedText(Key, Fallback);
	}

	/** Temporarily restricts LogNet/LogNetLifecycle verbosity while initiating ClientTravel so server addresses do not leak into logs. */
	struct FScopedSuppressNetTravelLogs
	{
		ELogVerbosity::Type PrevNet = ELogVerbosity::Log;
		ELogVerbosity::Type PrevLifecycle = ELogVerbosity::Warning;

		FScopedSuppressNetTravelLogs()
		{
			PrevNet = LogNet.GetVerbosity();
			PrevLifecycle = LogNetLifecycle.GetVerbosity();
			LogNet.SetVerbosity(ELogVerbosity::Error);
			LogNetLifecycle.SetVerbosity(ELogVerbosity::Error);
		}

		~FScopedSuppressNetTravelLogs()
		{
			LogNet.SetVerbosity(PrevNet);
			LogNetLifecycle.SetVerbosity(PrevLifecycle);
		}
	};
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
	// Owning client submits its accountless key once over a reliable RPC (never in travel URLs or logs).
	if (!HasAuthority() && !bSubmittedFromClient)
	{
		const APlayerController* PC = Cast<APlayerController>(GetOwner());
		if (PC && PC->IsLocalController())
		{
			if (UOutpostSaveSubsystem* Save = UOutpostSaveSubsystem::Find(this))
			{
				bSubmittedFromClient = true;
				ServerAuthenticateKey(Save->GetOrCreateClientKey());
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
	const bool bOk = ValidateAndAcceptKeyOnServer(ClientKey);
	if (bOk)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
		{
			if (AOutpostPlayerState* PS = AOutpostPlayerState::FromController(PC))
			{
				if (UOutpostInventoryComponent* Inv = PS->GetInventory())
				{
					// Initialize this player's isolated server profile strictly from the non-reversible SHA-1 identity hash.
					Inv->InitializeLoadout(AuthenticatedIdentityHash, true);
				}
			}
		}
	}
	ClientAuthResult(bOk);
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
	FString Addr;
	if (!Root->TryGetStringField(TEXT("address"), Addr))
	{
		return false;
	}
	Addr.TrimStartAndEndInline();
	if (Addr.IsEmpty())
	{
		return false;
	}
	OutAddress = MoveTemp(Addr);
	return true;
}

void UOutpostSessionSubsystem::LoadServerConfiguration()
{
	ConfiguredServerAddress.Reset();
	// Server address is loaded strictly from external Content/Data/server.json (gitignored, injected only during packaging)
	// and NEVER from the command line so UE never prints it in startup command-line logs or crash reports.
	const FString ExternalConfigPath = FPaths::ProjectContentDir() / TEXT("Data/server.json");
	LoadExternalServerAddress(ExternalConfigPath, ConfiguredServerAddress);
}

void UOutpostSessionSubsystem::ConfigureForTests(const FString& InServerAddress, bool bInSuppressActualTravelAndExit)
{
	ConfiguredServerAddress = InServerAddress.TrimStartAndEnd();
	bSuppressTravelAndExitForTests = bInSuppressActualTravelAndExit;
	ConnectAttemptCount = 0;
	TestClockOffsetSeconds = 0.0;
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
		if (World->GetNetMode() == NM_Client)
		{
			GEngine->ShutdownWorldNetDriver(World);
		}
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

	FName FloorZone = NAME_None;
	if (const ACharacter* Char = Cast<ACharacter>(Pawn))
	{
		if (const UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			FloorZone = OutpostGraybox::FindComponentZone(Move->CurrentFloor.HitResult.GetComponent());
		}
	}
	const float Yaw = PC ? PC->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw;
	SaveSubsystem->SetWorldPlaceInMemory(Pawn->GetActorLocation(), Yaw, FloorZone);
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

	if (!bSuppressTravelAndExitForTests)
	{
		if (UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Client)
		{
			UGameplayStatics::OpenLevel(World, TEXT("/Engine/Maps/Entry"), true);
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
	// Stop any in-flight pending server travel so a slow server can never hijack the player later.
	CancelPendingNetworkTravel();

	SearchDeadlineSeconds = 0.0;
	ReconnectDeadlineSeconds = 0.0;
	NextReconnectAttemptSeconds = 0.0;
	ReconnectSecondsRemaining = 0.f;

	FText EffectiveNotice = Notice;
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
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

	if (!bSuppressTravelAndExitForTests)
	{
		if (UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Client)
		{
			UGameplayStatics::OpenLevel(World, TEXT("/Engine/Maps/Entry"), true, TEXT("room=graybox"));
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
			// Restrict LogNet while initiating travel so the external server address is not printed to client logs.
			FScopedSuppressNetTravelLogs LogGuard;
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
		if (!bSuppressTravelAndExitForTests)
		{
			if (UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Client)
			{
				UGameplayStatics::OpenLevel(World, TEXT("/Engine/Maps/Entry"), true, TEXT("room=graybox"));
			}
		}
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
		const double Now = GetCurrentWallSeconds();
		ReconnectDeadlineSeconds = Now + static_cast<double>(DefaultReconnectWindowSeconds);
		// Defer the first reconnect attempt until UE finishes tearing down the broken NetDriver (avoids disconnect collision).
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
