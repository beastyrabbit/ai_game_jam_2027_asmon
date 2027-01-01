#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Net/Core/Connection/NetEnums.h"
#include "OutpostSave.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSession.generated.h"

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
 * Manages server discovery, seamless offline fallback, 30-second reconnect after network drop,
 * and external (non-repo) server address loading.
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
	static constexpr float DefaultReconnectAttemptIntervalSeconds = 5.0f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UOutpostSessionSubsystem* Find(const UObject* WorldContext);

	// --- Public Menu API (jam/menue calls these) ---

	/** "Spielen": briefly looks for the externally configured server; falls back seamlessly to local offline play if unreachable or unconfigured. */
	void Play();

	/** Starts (or continues in) local offline play directly with the Offline save profile. */
	void PlayOffline();

	/** "Abbrechen": aborts an active server search or 30s reconnect window and returns cleanly to Idle. */
	void Cancel();

	/** Saves the active profile, leaves the current match/server, and returns to Idle (menu). */
	void QuitToMenu();

	/** "Beenden": saves the active profile cleanly and exits the application. */
	void QuitGame();

	// --- State queries & events for UI ---

	EOutpostSessionState GetState() const { return State; }
	bool IsOnline() const { return State == EOutpostSessionState::PlayingOnline; }
	bool IsOffline() const { return State == EOutpostSessionState::PlayingOffline; }
	bool IsReconnecting() const { return State == EOutpostSessionState::Reconnecting; }
	bool CanOfferOfflineFallback() const { return State == EOutpostSessionState::ReconnectTimedOut; }
	float GetReconnectSecondsRemaining() const { return ReconnectSecondsRemaining; }
	const FText& GetStatusNotice() const { return StatusNotice; }

	/** True when an external server address was supplied via command line or packaged Content/Data/server.json. */
	bool HasConfiguredServer() const { return !ConfiguredServerAddress.IsEmpty(); }

	/** Delegate broadcast whenever State or StatusNotice changes. */
	FOnOutpostSessionStateChanged& OnStateChanged() { return StateChangedEvent; }

	// --- Deterministic hooks for network events & automated tests ---

	/** Advances search/reconnect timers (driven by core ticker in game, callable directly in unit tests). */
	void TickSession(float DeltaSeconds);

	/** Called when GEngine reports a network/travel failure during search or active online play. */
	void HandleConnectionFailure(ENetworkFailure::Type FailureType, const FString& RawErrorString);

	/** Marks an online connection as established (called once client enters an online world). */
	void NotifyOnlineConnected();

	/** Configures a test server address and disables actual ClientTravel/RequestExit calls inside unit tests. */
	void ConfigureForTests(const FString& InServerAddress, bool bInSuppressActualTravelAndExit);

	/** Parses an external server.json file ({"address": "host:port"}) without ever logging the address. */
	static bool LoadExternalServerAddress(const FString& ServerJsonPath, FString& OutAddress);

private:
	void LoadServerConfiguration();
	void StartLocalOfflineSession(const FText& Notice);
	void BeginConnectAttempt();
	void TransitionState(EOutpostSessionState NewState, const FText& NewNotice);
	void OnEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void OnEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	bool HandleCoreTick(float DeltaSeconds);

	EOutpostSessionState State = EOutpostSessionState::Idle;
	FText StatusNotice;
	FOnOutpostSessionStateChanged StateChangedEvent;

	/** Loaded only from outside the repo (CLI -OutpostServer= or packaged server.json). Never logged. */
	FString ConfiguredServerAddress;

	float SearchElapsedSeconds = 0.f;
	float ReconnectSecondsRemaining = 0.f;
	float ReconnectAttemptCooldown = 0.f;
	bool bSuppressTravelAndExitForTests = false;

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	FTSTicker::FDelegateHandle TickerHandle;
};
