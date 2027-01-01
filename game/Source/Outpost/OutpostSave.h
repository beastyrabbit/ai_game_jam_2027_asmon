#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSave.generated.h"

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

	/** Writes bytes atomically via temp file + backup rotation so crashes mid-write never corrupt the previous good save. */
	bool WriteFileAtomicWithBackup(const FString& FilePath, const TArray<uint8>& Bytes, FString* OutError = nullptr);

	/** Loads and verifies FilePath; automatically falls back to FilePath + ".bak" if the main file is corrupted or truncated. */
	bool ReadVerifiedFileWithBackup(
		const FString& FilePath,
		uint32& OutSchemaVersion,
		TArray<uint8>& OutRawPayload,
		bool& bOutRecoveredFromBackup,
		FString* OutError = nullptr);

	/** Generates a fresh 256-bit (64 hex chars) accountless identity key on first launch. */
	FString GenerateRandomIdentityKey();

	/** Redacts secret client key and server address so neither ever leaks into logs or error messages. */
	FString RedactSensitiveTokens(const FString& Input, const FString& SecretKey, const FString& ServerAddress);
}

/**
 * Manages separate Offline and Online character saves (quest progress, equipment, weapon soul, world place)
 * and the accountless first-launch client key. Safe against interrupted writes and corrupted files.
 */
UCLASS()
class UOutpostSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UOutpostSaveSubsystem* Find(const UObject* WorldContext);

	/** Switches between Offline and Online save profiles and loads the selected profile from disk. */
	void SetActiveProfile(EOutpostProfileMode Mode);
	EOutpostProfileMode GetActiveProfile() const { return ActiveProfileMode; }

	/** Loads the given profile from disk (or initializes a clean default profile if none exists). */
	bool LoadProfile(EOutpostProfileMode Mode);

	/** Atomically writes the currently active profile to disk with version + checksum + backup. */
	bool SaveActiveProfile();

	/** Returns true when a valid save file (or backup) exists on disk for Mode. */
	bool HasSavedProfile(EOutpostProfileMode Mode) const;

	/** Removes main and backup save files for Mode and resets in-memory state if active. */
	bool DeleteProfile(EOutpostProfileMode Mode);

	// --- Quest-system & gameplay persistence API (used by jam/quests and OutpostSession) ---

	const FOutpostQuestProgressSave& GetQuestProgress() const;
	bool SaveQuestProgress(const FOutpostQuestProgressSave& InProgress);

	const FOutpostEquipmentSave& GetEquipment() const;
	bool SaveEquipment(const FOutpostEquipmentSave& InEquipment);

	const FOutpostWorldPlaceSave& GetWorldPlace() const;
	bool SaveWorldPlace(const FVector& PositionCm, float YawDegrees, FName Zone);

	bool SetFlag(FName FlagName, bool bSaveNow = true);
	bool HasFlag(FName FlagName) const;

	int32 GetWeaponSoul(FName WeaponId) const;
	bool AddWeaponSoul(FName WeaponId, int32 Delta, bool bSaveNow = true);

	/** Returns the accountless per-installation key (created on first launch). NEVER log or display this value. */
	FString GetOrCreateClientKey();
	bool HasClientKey() const;

	/** Overrides the storage directory (used by automated tests so they never touch user saves). */
	void SetStorageDirectoryOverrideForTests(const FString& InDirectory);

	/** Returns the save file path for Mode (Offline and Online always use distinct files). */
	FString GetProfileFilePath(EOutpostProfileMode Mode) const;

	/** Returns true if the last load had to recover from the .bak file due to corruption. */
	bool WasLastLoadRecoveredFromBackup() const { return bLastLoadRecoveredFromBackup; }

private:
	FString ResolveSaveDirectory() const;
	FString GetClientKeyFilePath() const;
	void EnsureActiveSaveObject();

	UPROPERTY()
	TObjectPtr<UOutpostSaveGame> ActiveSave;

	EOutpostProfileMode ActiveProfileMode = EOutpostProfileMode::Offline;
	FString CachedClientKey;
	FString TestDirectoryOverride;
	bool bLastLoadRecoveredFromBackup = false;
};
