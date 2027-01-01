#include "OutpostSession.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OutpostHud.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FText SessionText(const TCHAR* Key, const TCHAR* Fallback)
	{
		return OutpostHudLayout::GetLocalizedText(Key, Fallback);
	}
}

void UOutpostSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UOutpostSaveSubsystem>();

	LoadServerConfiguration();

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

	// 1. Optional runtime override from command line (-OutpostServer=host:port) — never logged.
	FString CliServer;
	if (FParse::Value(FCommandLine::Get(), TEXT("OutpostServer="), CliServer))
	{
		CliServer.TrimStartAndEndInline();
		if (!CliServer.IsEmpty())
		{
			ConfiguredServerAddress = MoveTemp(CliServer);
			return;
		}
	}

	// 2. Optional external file injected only during packaging (ignored by Git).
	const FString ExternalConfigPath = FPaths::ProjectContentDir() / TEXT("Data/server.json");
	LoadExternalServerAddress(ExternalConfigPath, ConfiguredServerAddress);
}

void UOutpostSessionSubsystem::ConfigureForTests(const FString& InServerAddress, bool bInSuppressActualTravelAndExit)
{
	ConfiguredServerAddress = InServerAddress.TrimStartAndEnd();
	bSuppressTravelAndExitForTests = bInSuppressActualTravelAndExit;
}

void UOutpostSessionSubsystem::Play()
{
	if (State == EOutpostSessionState::SearchingServer)
	{
		return;
	}
	if (ConfiguredServerAddress.IsEmpty())
	{
		// No external server configured -> seamless solo offline start with a brief notice.
		StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		return;
	}

	SearchElapsedSeconds = 0.f;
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
		SearchElapsedSeconds = 0.f;
		ReconnectSecondsRemaining = 0.f;
		ReconnectAttemptCooldown = 0.f;
		TransitionState(EOutpostSessionState::Idle, SessionText(TEXT("SessionCancelled"), TEXT("Connection cancelled.")));
	}
}

void UOutpostSessionSubsystem::QuitToMenu()
{
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SaveActiveProfile();
	}
	SearchElapsedSeconds = 0.f;
	ReconnectSecondsRemaining = 0.f;
	ReconnectAttemptCooldown = 0.f;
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
		Save->SaveActiveProfile();
	}
	if (!bSuppressTravelAndExitForTests)
	{
		FGenericPlatformMisc::RequestExit(false);
	}
}

void UOutpostSessionSubsystem::StartLocalOfflineSession(const FText& Notice)
{
	SearchElapsedSeconds = 0.f;
	ReconnectSecondsRemaining = 0.f;
	ReconnectAttemptCooldown = 0.f;

	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SetActiveProfile(EOutpostProfileMode::Offline);
	}
	TransitionState(EOutpostSessionState::PlayingOffline, Notice);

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
	if (ConfiguredServerAddress.IsEmpty() || bSuppressTravelAndExitForTests)
	{
		return;
	}
	// Ensure the accountless per-installation key exists locally on first online attempt.
	// SECURITY: Never place the key in the travel URL because UE logs Browse URLs; send it only via RPC after connect.
	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		(void)Save->GetOrCreateClientKey();
	}

	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->ClientTravel(ConfiguredServerAddress, TRAVEL_Absolute);
		}
	}
}

void UOutpostSessionSubsystem::NotifyOnlineConnected()
{
	SearchElapsedSeconds = 0.f;
	ReconnectSecondsRemaining = 0.f;
	ReconnectAttemptCooldown = 0.f;

	if (UOutpostSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UOutpostSaveSubsystem>() : nullptr)
	{
		Save->SetActiveProfile(EOutpostProfileMode::Online);
	}
	TransitionState(EOutpostSessionState::PlayingOnline, FText::GetEmpty());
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
		// Initial server check failed -> fall back seamlessly to local offline play.
		StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		return;
	}

	if (State == EOutpostSessionState::PlayingOnline)
	{
		if (Save)
		{
			Save->SaveActiveProfile();
		}
		ReconnectSecondsRemaining = DefaultReconnectWindowSeconds;
		ReconnectAttemptCooldown = DefaultReconnectAttemptIntervalSeconds;
		TransitionState(
			EOutpostSessionState::Reconnecting,
			SessionText(TEXT("SessionReconnecting"), TEXT("Connection lost. Reconnecting...")));
		BeginConnectAttempt();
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

bool UOutpostSessionSubsystem::HandleCoreTick(float DeltaSeconds)
{
	TickSession(DeltaSeconds);
	return true;
}

void UOutpostSessionSubsystem::TickSession(float DeltaSeconds)
{
	const float Dt = FMath::Max(0.f, DeltaSeconds);
	if (State == EOutpostSessionState::SearchingServer)
	{
		SearchElapsedSeconds += Dt;
		if (SearchElapsedSeconds >= DefaultSearchTimeoutSeconds)
		{
			StartLocalOfflineSession(SessionText(TEXT("SessionOfflineNotice"), TEXT("Playing solo offline.")));
		}
	}
	else if (State == EOutpostSessionState::Reconnecting)
	{
		ReconnectSecondsRemaining = FMath::Max(0.f, ReconnectSecondsRemaining - Dt);
		if (ReconnectSecondsRemaining <= 0.f)
		{
			TransitionState(
				EOutpostSessionState::ReconnectTimedOut,
				SessionText(TEXT("SessionReconnectTimedOut"), TEXT("Server unreachable. Continue offline?")));
			return;
		}
		ReconnectAttemptCooldown -= Dt;
		if (ReconnectAttemptCooldown <= 0.f)
		{
			ReconnectAttemptCooldown = DefaultReconnectAttemptIntervalSeconds;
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
