#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/Actor.h"
#include "Net/Core/Connection/NetEnums.h"
#include "OutpostSave.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSession.generated.h"

class APlayerController;
class UNetDriver;
class UWorld;

/** Connection and play-mode lifecycle state exposed to menus (jam/menue) and HUD. */
UENUM()
enum class EOutpostSessionState : uint8
{
	Idle = 0,
	SearchingServer = 1,
	PlayingOnline = 2,
	PlayingOffline = 3,
	Reconnecting = 4,
	ReconnectTimedOut = 5,
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOutpostSessionStateChanged, EOutpostSessionState /*NewState*/, const FText& /*StatusNotice*/);

/**
 * Owner-only replicated proxy spawned by AOutpostGameMode::PostLogin to perform accountless client-key
 * authentication over a reliable server RPC without ever placing the secret key into travel URLs or logs.
 */
UCLASS(NotBlueprintable)
class AOutpostSessionAuthProxy : public AActor
{
	GENERATED_BODY()

public:
	AOutpostSessionAuthProxy();

	virtual void BeginPlay() override;

	/** Server-only query: non-reversible SHA-1 hash identifying the authenticated client (empty until verified). */
	const FString& GetAuthenticatedIdentityHash() const { return AuthenticatedIdentityHash; }
	bool IsAuthenticated() const { return bAuthenticated; }

	/** Server-side validation helper (also directly callable in automated tests). */
	bool ValidateAndAcceptKeyOnServer(const FString& CandidateKey);

	UFUNCTION(Server, Reliable)
	void ServerAuthenticateKey(const FString& ClientKey);

	UFUNCTION(Client, Reliable)
	void ClientAuthResult(bool bAccepted);

private:
	FString AuthenticatedIdentityHash;
	bool bAuthenticated = false;
	bool bSubmittedFromClient = false;
};

/**
 * Manages server discovery, seamless offline fallback, 30-second reconnect after network drop,
 * wall-clock deadlines, pending-travel cancellation, and external (non-repo) server.json loading.
 *
 * Menu interface (for jam/menue): Play(), PlayOffline(), Cancel(), QuitToMenu(), QuitGame(),
 * plus GetState(), GetReconnectSecondsRemaining(), GetStatusNotice(), OnStateChanged().
 */
UCLASS()
class UOutpostSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float DefaultSearchTimeoutSeconds = 4.0f;
	static constexpr float DefaultReconnectWindowSeconds = 30.0f;
	static constexpr float DefaultFirstReconnectDelaySeconds = 1.5f;
	static constexpr float DefaultReconnectAttemptIntervalSeconds = 5.0f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UOutpostSessionSubsystem* Find(const UObject* WorldContext);

	// --- Public Menu API (jam/menue calls these) ---

	/** "Spielen": briefly looks for the externally configured server; falls back seamlessly to local offline play if unreachable or unconfigured. */
	void Play();

	/** Starts (or continues in) local offline play directly with the Offline save profile. */
	void PlayOffline();

	/** "Abbrechen": aborts any active server search, pending travel, or 30s reconnect window and returns cleanly to Idle. */
	void Cancel();

	/** Saves the active profile, cancels any network session, switches to Offline profile, and returns to Idle (menu). */
	void QuitToMenu();

	/** "Beenden": saves the active profile (including live inventory/position/quests) cleanly and exits the application. */
	void QuitGame();

	// --- State queries & events for UI ---

	EOutpostSessionState GetState() const { return State; }
	bool IsOnline() const { return State == EOutpostSessionState::PlayingOnline; }
	bool IsOffline() const { return State == EOutpostSessionState::PlayingOffline; }
	bool IsReconnecting() const { return State == EOutpostSessionState::Reconnecting; }
	bool CanOfferOfflineFallback() const { return State == EOutpostSessionState::ReconnectTimedOut; }
	float GetReconnectSecondsRemaining() const { return ReconnectSecondsRemaining; }
	const FText& GetStatusNotice() const { return StatusNotice; }

	/** True when an external server address was supplied via packaged Content/Data/server.json (never CLI or repo). */
	bool HasConfiguredServer() const { return !ConfiguredServerAddress.IsEmpty(); }

	/** Delegate broadcast whenever State or StatusNotice changes. */
	FOnOutpostSessionStateChanged& OnStateChanged() { return StateChangedEvent; }

	// --- Deterministic hooks for network events & automated tests ---

	/** Advances wall-clock/test timers (driven by core ticker in game, callable directly in unit tests). */
	void TickSession(float DeltaSeconds);

	/**
	 * Test helper simulating FTSTicker firing at a fixed wall-clock interval (e.g. 0.1s)
	 * while passing a single frame delta (e.g. 0.016s) to verify wall-clock deadline accuracy.
	 */
	void SimulateCoreTickForTests(float FrameDeltaSeconds, double WallAdvanceSeconds);

	/** Called when GEngine reports a network/travel failure during search or active online play. */
	void HandleConnectionFailure(ENetworkFailure::Type FailureType, const FString& RawErrorString);

	/**
	 * Marks an online connection as established ONLY if the session is actively expecting one (SearchingServer or Reconnecting).
	 * Late connections arriving after Cancel() or PlayOffline() are rejected immediately.
	 */
	bool NotifyOnlineConnected();

	/** Configures a test server address and disables actual ClientTravel/RequestExit calls inside unit tests. */
	void ConfigureForTests(const FString& InServerAddress, bool bInSuppressActualTravelAndExit);

	/** Number of outbound connect attempts triggered (for automated verification of delayed reconnect & cancel). */
	int32 GetConnectAttemptCountForTests() const { return ConnectAttemptCount; }

	/** Parses an external server.json file ({"address": "host:port"}) without ever logging the address. */
	static bool LoadExternalServerAddress(const FString& ServerJsonPath, FString& OutAddress);

private:
	void LoadServerConfiguration();
	void StartLocalOfflineSession(const FText& Notice);
	void BeginConnectAttempt();
	void CancelPendingNetworkTravel();
	void TransitionState(EOutpostSessionState NewState, const FText& NewNotice);
	void HandleBeforeSave(UOutpostSaveSubsystem* SaveSubsystem);
	void OnEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void OnEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	bool HandleCoreTick(float DeltaSeconds);
	double GetCurrentWallSeconds() const;

	EOutpostSessionState State = EOutpostSessionState::Idle;
	FText StatusNotice;
	FOnOutpostSessionStateChanged StateChangedEvent;

	/** Loaded strictly from external packaged Content/Data/server.json (never from repo or command line). Never logged. */
	FString ConfiguredServerAddress;

	double SearchDeadlineSeconds = 0.0;
	double ReconnectDeadlineSeconds = 0.0;
	double NextReconnectAttemptSeconds = 0.0;
	double TestClockOffsetSeconds = 0.0;
	float ReconnectSecondsRemaining = 0.f;
	int32 ConnectAttemptCount = 0;
	bool bSuppressTravelAndExitForTests = false;

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	FDelegateHandle BeforeSaveHandle;
	FTSTicker::FDelegateHandle TickerHandle;
};
