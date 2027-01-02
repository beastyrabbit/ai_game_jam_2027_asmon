#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSave.generated.h"

class UOutpostSaveSubsystem;

/** Strict separation between local offline character and server-backed online character. */
UENUM()
enum class EOutpostProfileMode : uint8
{
	Offline = 0,
	Online = 1,
};

/** Persistent quest, flag and courtyard progress saved by the quest system and session manager. */
USTRUCT()
struct FOutpostQuestProgressSave
{
	GENERATED_BODY()

	UPROPERTY() FName ActiveQuestId = NAME_None;
	UPROPERTY() int32 ActiveStageIndex = 0;
	UPROPERTY() TArray<FName> CompletedQuests;
	UPROPERTY() TArray<FName> Flags;
	UPROPERTY() TMap<FName, int32> Counters;
	/** 0 = Ruine, 1 = Vorposten, 2 = Fertig (matches EOutpostCourtyardState). */
	UPROPERTY() uint8 CourtyardState = 0;
};

/** Persistent equipment and weapon soul progression. */
USTRUCT()
struct FOutpostEquipmentSave
{
	GENERATED_BODY()

	UPROPERTY() FName PrimaryWeaponId = TEXT("carbine");
	UPROPERTY() FName SecondaryWeaponId = TEXT("heavy");
	UPROPERTY() FName SidearmWeaponId = TEXT("pistol");
	UPROPERTY() uint8 EquippedSlot = 0;
	UPROPERTY() TMap<FName, int32> WeaponSoul;
	UPROPERTY() TArray<FName> UnlockedItems;
	/** Serialized full bag, boxes, attachments, pending soul offers and equipment snapshot managed by UOutpostInventoryComponent. */
	UPROPERTY() FString InventorySnapshotJson;
};

/** Persistent last known location in the world (Unreal cm). */
USTRUCT()
struct FOutpostWorldPlaceSave
{
	GENERATED_BODY()

	UPROPERTY() bool bHasSavedPosition = false;
	UPROPERTY() FVector PositionCm = FVector::ZeroVector;
	UPROPERTY() float YawDegrees = 0.f;
	UPROPERTY() FName Zone = NAME_None;
};

/** Unreal USaveGame container serialized via UGameplayStatics::SaveGameToMemory and wrapped with checksum + version + atomic backup. */
UCLASS()
class UOutpostSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr uint32 CurrentSchemaVersion = 1;

	UPROPERTY() uint32 SchemaVersion = CurrentSchemaVersion;
	UPROPERTY() EOutpostProfileMode ProfileMode = EOutpostProfileMode::Offline;
	UPROPERTY() FOutpostQuestProgressSave QuestProgress;
	UPROPERTY() FOutpostEquipmentSave Equipment;
	UPROPERTY() FOutpostWorldPlaceSave WorldPlace;
	UPROPERTY() FDateTime SavedAtUtc;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutpostBeforeSave, UOutpostSaveSubsystem* /*SaveSubsystem*/);

/** Pure, unit-testable atomic persistence, SHA-1 integrity envelope, backup recovery, and log redaction helpers. */
namespace OutpostSaveStorage
{
	inline constexpr uint32 CurrentEnvelopeVersion = 1;

	/** Wraps raw USaveGame bytes with magic, version, length and SHA-1 checksum. */
	void WrapPayload(uint32 SchemaVersion, const TArray<uint8>& RawPayload, TArray<uint8>& OutEnvelope);

	/** Verifies magic, version, length and SHA-1 checksum before returning RawPayload. */
	bool UnwrapAndVerifyPayload(
		const TArray<uint8>& Envelope,
		uint32& OutSchemaVersion,
		TArray<uint8>& OutRawPayload,
		FString* OutError = nullptr);

	/**
	 * Writes bytes atomically via PID-scoped temp file + safe backup rotation.
	 * Never rotates a corrupted main file over a valid .bak; pass bRotateBackup=false when repairing from backup.
	 */
	/**
	 * Pre-validates raw USaveGame bytes before calling UGameplayStatics::LoadGameFromMemory so corrupt/non-SAVG
	 * payloads cannot trigger an unbounded FString allocation crash inside FSaveGameHeader::Read (GameplayStatics.cpp:172-216).
	 */
	bool IsPlausibleUnrealSavePayload(const TArray<uint8>& RawPayload, FString* OutError = nullptr);

	bool WriteFileAtomicWithBackup(
		const FString& FilePath,
		const TArray<uint8>& Bytes,
		FString* OutError = nullptr,
		bool bRotateBackup = true);

	/** Loads and verifies FilePath; automatically falls back to FilePath + ".bak" if the main file is corrupted or truncated. */
	bool ReadVerifiedFileWithBackup(
		const FString& FilePath,
		uint32& OutSchemaVersion,
		TArray<uint8>& OutRawPayload,
		bool& bOutRecoveredFromBackup,
		FString* OutError = nullptr);

	/** Generates a fresh 256-bit (64 hex chars) accountless identity key on first launch. */
	FString GenerateRandomIdentityKey();

	/** Validates that Candidate is a 64-character hexadecimal client identity key. */
	bool IsValidIdentityKeyFormat(const FString& Candidate);

	/** Computes a non-reversible SHA-1 hex digest of ClientKey suitable for safe server-side player IDs & logs. */
	FString ComputePublicIdentityHash(const FString& ClientKey);

	/** Redacts secret client key and server address so neither ever leaks into logs or error messages. */
	FString RedactSensitiveTokens(const FString& Input, const FString& SecretKey, const FString& ServerAddress);
}

/**
 * Manages separate Offline and Online character saves (quest progress, equipment, weapon soul, world place),
 * exclusive per-profile file locks, read-only fallback handling, central pre-save state collection,
 * and the accountless first-launch client key.
 */
UCLASS()
class UOutpostSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UOutpostSaveSubsystem* Find(const UObject* WorldContext);

	/** Switches between Offline and Online save profiles, acquires the exclusive profile lock, and loads from disk. */
	void SetActiveProfile(EOutpostProfileMode Mode);
	EOutpostProfileMode GetActiveProfile() const { return ActiveProfileMode; }
	bool HasLoadedAnyProfile() const { return bHasLoadedAnyProfile; }

	/** Loads the given profile from disk (or initializes a clean default profile if none exists). */
	bool LoadProfile(EOutpostProfileMode Mode);

	/**
	 * Broadcasts OnBeforeSave() so registered systems (inventory, world position, quests) push their latest state,
	 * then atomically writes the active profile to disk with version + SHA-1 + verified backup rotation.
	 */
	bool SaveActiveProfile(bool bCollectLiveState = true);

	/** Returns true when a valid save file (or backup) exists on disk for Mode. */
	bool HasSavedProfile(EOutpostProfileMode Mode) const;

	/** Removes main and backup save files for Mode and resets in-memory state if active. */
	bool DeleteProfile(EOutpostProfileMode Mode);

	/** Moves an existing save for Mode to a timestamped backup file (preserving it) and resets in-memory state for New Game. */
	bool ArchiveProfileForNewGame(EOutpostProfileMode Mode, FString* OutBackupPath = nullptr);

	/** Monotonic counter incremented whenever a profile file is saved, deleted, archived, or test directory changes (for menu caching). */
	uint64 GetProfileFileRevision() const { return ProfileFileRevision; }

	/**
	 * Central pre-save hook: gameplay systems (inventory, position, quests on jam/quests) bind here and push
	 * their live state via Set*InMemory() before every save (including QuitToMenu, QuitGame, and Deinitialize).
	 */
	FOnOutpostBeforeSave& OnBeforeSave() { return BeforeSaveEvent; }

	// --- Quest-system & gameplay persistence API (used by jam/quests, OutpostInventory and OutpostSession) ---

	const FOutpostQuestProgressSave& GetQuestProgress() const;
	bool SaveQuestProgress(const FOutpostQuestProgressSave& InProgress);
	void SetQuestProgressInMemory(const FOutpostQuestProgressSave& InProgress);

	const FOutpostEquipmentSave& GetEquipment() const;
	bool SaveEquipment(const FOutpostEquipmentSave& InEquipment);
	void SetEquipmentInMemory(const FOutpostEquipmentSave& InEquipment);

	const FOutpostWorldPlaceSave& GetWorldPlace() const;
	bool SaveWorldPlace(const FVector& PositionCm, float YawDegrees, FName Zone);
	void SetWorldPlaceInMemory(const FVector& PositionCm, float YawDegrees, FName Zone);

	bool SetFlag(FName FlagName, bool bSaveNow = true);
	bool HasFlag(FName FlagName) const;

	int32 GetWeaponSoul(FName WeaponId) const;
	bool AddWeaponSoul(FName WeaponId, int32 Delta, bool bSaveNow = true);

	/** Returns the accountless per-installation key (created on first launch). NEVER log or display this value. */
	FString GetOrCreateClientKey();
	bool HasClientKey() const;

	/** Read-only / multi-instance storage status so the game always remains playable with a clear notice. */
	bool IsStorageReadOnly() const { return bStorageReadOnly; }
	bool IsProfileLockedByOtherInstance() const { return bProfileLockedByOtherInstance; }
	bool IsActiveProfileWriteBlockedByLock() const { return bLoadedWhileLocked || bProfileLockedByOtherInstance; }
	const FText& GetStorageWarning() const { return StorageWarning; }
	void SetSimulateReadOnlyForTests(bool bInReadOnly);

	/** Overrides the storage directory (used by automated tests so they never touch user saves). */
	void SetStorageDirectoryOverrideForTests(const FString& InDirectory);

	/** Returns the save file path for Mode (Offline and Online always use distinct files). */
	FString GetProfileFilePath(EOutpostProfileMode Mode) const;

	/**
	 * Server-side per-player persistence (strictly isolated per authenticated player identity hash).
	 * Derives a safe SHA-1 storage ID so a raw client key or unsafe string NEVER enters file names or logs.
	 */
	static FString DeriveSafePlayerStorageId(const FString& RawPlayerIdentity);
	FString GetServerPlayerProfileFilePath(const FString& PlayerIdentity) const;
	FString GetServerPlayerWorldPlaceFilePath(const FString& PlayerIdentity) const;
	FString GetServerPlayerQuestFilePath(const FString& PlayerIdentity) const;
	bool SaveServerPlayerInventorySnapshot(const FString& PlayerIdentity, const FString& SnapshotJson, FString* OutError = nullptr);
	bool LoadServerPlayerInventorySnapshot(const FString& PlayerIdentity, FString& OutSnapshotJson, bool& bOutFileExistedButCorrupt, FString* OutError = nullptr);
	/** Per-player server quest progress persistence with atomic backup and corruption detection (mirrors inventory persistence). */
	bool SaveServerPlayerQuestProgress(const FString& PlayerIdentity, const FOutpostQuestProgressSave& QuestProgress, FString* OutError = nullptr);
	bool LoadServerPlayerQuestProgress(const FString& PlayerIdentity, FOutpostQuestProgressSave& OutQuestProgress, bool& bOutFileExistedButCorrupt, FString* OutError = nullptr);
	/** B11: Per-player server world place persistence (stores safe point if disconnecting while downed). */
	bool SaveServerPlayerWorldPlace(const FString& PlayerIdentity, const FVector& PositionCm, float YawDegrees, FName Zone, FString* OutError = nullptr);
	bool LoadServerPlayerWorldPlace(const FString& PlayerIdentity, FOutpostWorldPlaceSave& OutWorldPlace, FString* OutError = nullptr);

	/** Moves a corrupted save file to <FilePath>.corrupt.<timestamp> instead of silently overwriting it with defaults. */
	bool QuarantineCorruptFile(const FString& FilePath, FString* OutQuarantinePath = nullptr) const;

	/** Returns true if the last load had to recover from the .bak file due to corruption. */
	bool WasLastLoadRecoveredFromBackup() const { return bLastLoadRecoveredFromBackup; }

private:
	FString ResolveSaveDirectory() const;
	FString GetClientKeyFilePath() const;
	FString GetProfileLockFilePath(EOutpostProfileMode Mode) const;
	bool AcquireProfileLock(EOutpostProfileMode Mode);
	void ReleaseProfileLock();
	bool TryLoadAndDeserializeSaveFile(const FString& FilePath, UOutpostSaveGame*& OutSave, uint32& OutSchemaVersion, FString& OutError);
	void EnsureActiveSaveObject();
	bool WriteActiveProfileBytes(bool bRotateBackup);

	UPROPERTY()
	TObjectPtr<UOutpostSaveGame> ActiveSave;

	EOutpostProfileMode ActiveProfileMode = EOutpostProfileMode::Offline;
	FString CachedClientKey;
	FString TestDirectoryOverride;
	bool bLastLoadRecoveredFromBackup = false;
	bool bStorageReadOnly = false;
	bool bProfileLockedByOtherInstance = false;
	bool bLoadedWhileLocked = false;
	bool bSimulateReadOnlyForTests = false;
	bool bCollectingLiveState = false;
	bool bHasLoadedAnyProfile = false;
	uint64 ProfileFileRevision = 0;
	FText StorageWarning;

	TUniquePtr<IFileHandle> ActiveProfileLockHandle;
	FString ActiveProfileLockPath;
	FOnOutpostBeforeSave BeforeSaveEvent;
};
