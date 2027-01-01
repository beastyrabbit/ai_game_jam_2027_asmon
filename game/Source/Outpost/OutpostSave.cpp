#include "OutpostSave.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

namespace
{
	constexpr uint8 SaveMagic[4] = { 'D', 'C', 'H', 'S' };
	constexpr int32 SaveHeaderBytes = 4 + 4 + 4 + 4 + FSHA1::DigestSize; // 36 bytes

	void WriteUInt32LE(TArray<uint8>& Buffer, uint32 Value)
	{
		Buffer.Add(static_cast<uint8>(Value & 0xFFu));
		Buffer.Add(static_cast<uint8>((Value >> 8) & 0xFFu));
		Buffer.Add(static_cast<uint8>((Value >> 16) & 0xFFu));
		Buffer.Add(static_cast<uint8>((Value >> 24) & 0xFFu));
	}

	uint32 ReadUInt32LE(const uint8* Ptr)
	{
		return static_cast<uint32>(Ptr[0])
			| (static_cast<uint32>(Ptr[1]) << 8)
			| (static_cast<uint32>(Ptr[2]) << 16)
			| (static_cast<uint32>(Ptr[3]) << 24);
	}

	void ComputeEnvelopeDigest(uint32 SchemaVersion, const uint8* PayloadData, int32 PayloadSize, uint8 OutDigest[FSHA1::DigestSize])
	{
		FSHA1 Sha;
		uint8 VerBytes[4] = {
			static_cast<uint8>(SchemaVersion & 0xFFu),
			static_cast<uint8>((SchemaVersion >> 8) & 0xFFu),
			static_cast<uint8>((SchemaVersion >> 16) & 0xFFu),
			static_cast<uint8>((SchemaVersion >> 24) & 0xFFu),
		};
		Sha.Update(VerBytes, 4);
		if (PayloadData && PayloadSize > 0)
		{
			Sha.Update(PayloadData, static_cast<uint64>(PayloadSize));
		}
		Sha.Final();
		Sha.GetHash(OutDigest);
	}

	bool IsValidIdentityKeyFormat(const FString& Candidate)
	{
		if (Candidate.Len() != 64)
		{
			return false;
		}
		for (TCHAR Ch : Candidate)
		{
			const bool bHex = (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| (Ch >= TEXT('a') && Ch <= TEXT('f'))
				|| (Ch >= TEXT('A') && Ch <= TEXT('F'));
			if (!bHex)
			{
				return false;
			}
		}
		return true;
	}
}

namespace OutpostSaveStorage
{
	void WrapPayload(uint32 SchemaVersion, const TArray<uint8>& RawPayload, TArray<uint8>& OutEnvelope)
	{
		OutEnvelope.Reset(SaveHeaderBytes + RawPayload.Num());
		OutEnvelope.Append(SaveMagic, 4);
		WriteUInt32LE(OutEnvelope, CurrentEnvelopeVersion);
		WriteUInt32LE(OutEnvelope, SchemaVersion);
		WriteUInt32LE(OutEnvelope, static_cast<uint32>(RawPayload.Num()));

		uint8 Digest[FSHA1::DigestSize];
		ComputeEnvelopeDigest(SchemaVersion, RawPayload.GetData(), RawPayload.Num(), Digest);
		OutEnvelope.Append(Digest, FSHA1::DigestSize);
		OutEnvelope.Append(RawPayload);
	}

	bool UnwrapAndVerifyPayload(
		const TArray<uint8>& Envelope,
		uint32& OutSchemaVersion,
		TArray<uint8>& OutRawPayload,
		FString* OutError)
	{
		OutSchemaVersion = 0;
		OutRawPayload.Reset();

		if (Envelope.Num() < SaveHeaderBytes)
		{
			if (OutError) { *OutError = TEXT("Save file truncated (smaller than header)"); }
			return false;
		}
		const uint8* Data = Envelope.GetData();
		if (FMemory::Memcmp(Data, SaveMagic, 4) != 0)
		{
			if (OutError) { *OutError = TEXT("Save file has invalid magic header"); }
			return false;
		}
		const uint32 EnvVersion = ReadUInt32LE(Data + 4);
		if (EnvVersion != CurrentEnvelopeVersion)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Unsupported save envelope version %u"), EnvVersion); }
			return false;
		}
		const uint32 SchemaVersion = ReadUInt32LE(Data + 8);
		if (SchemaVersion == 0 || SchemaVersion > UOutpostSaveGame::CurrentSchemaVersion)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Unsupported save schema version %u"), SchemaVersion); }
			return false;
		}
		const uint32 DeclaredLen = ReadUInt32LE(Data + 12);
		const int32 ActualLen = Envelope.Num() - SaveHeaderBytes;
		if (DeclaredLen != static_cast<uint32>(ActualLen) || ActualLen <= 0)
		{
			if (OutError) { *OutError = TEXT("Save file length mismatch (interrupted write)"); }
			return false;
		}

		const uint8* StoredDigest = Data + 16;
		const uint8* PayloadPtr = Data + SaveHeaderBytes;
		uint8 ComputedDigest[FSHA1::DigestSize];
		ComputeEnvelopeDigest(SchemaVersion, PayloadPtr, ActualLen, ComputedDigest);
		if (FMemory::Memcmp(StoredDigest, ComputedDigest, FSHA1::DigestSize) != 0)
		{
			if (OutError) { *OutError = TEXT("Save file checksum mismatch (corrupted data)"); }
			return false;
		}

		OutSchemaVersion = SchemaVersion;
		OutRawPayload.Append(PayloadPtr, ActualLen);
		return true;
	}

	bool WriteFileAtomicWithBackup(const FString& FilePath, const TArray<uint8>& Bytes, FString* OutError)
	{
		if (FilePath.IsEmpty() || Bytes.IsEmpty())
		{
			if (OutError) { *OutError = TEXT("Invalid save target or empty payload"); }
			return false;
		}
		IFileManager& FM = IFileManager::Get();
		const FString Dir = FPaths::GetPath(FilePath);
		if (!Dir.IsEmpty())
		{
			FM.MakeDirectory(*Dir, true);
		}

		const FString TmpPath = FilePath + TEXT(".tmp");
		const FString BakPath = FilePath + TEXT(".bak");

		// 1. Write complete payload to temporary file first.
		if (!FFileHelper::SaveArrayToFile(Bytes, *TmpPath))
		{
			if (OutError) { *OutError = TEXT("Failed to write temporary save file"); }
			return false;
		}

		// 2. Rotate previous verified save into .bak before replacing main file.
		bool bBackedUpPrevious = false;
		if (FM.FileExists(*FilePath))
		{
			bBackedUpPrevious = FM.Move(*BakPath, *FilePath, true, true, false, false);
		}

		// 3. Move completed temporary file into place.
		if (!FM.Move(*FilePath, *TmpPath, true, true, false, false))
		{
			FM.Delete(*TmpPath, false, true, true);
			if (bBackedUpPrevious && FM.FileExists(*BakPath) && !FM.FileExists(*FilePath))
			{
				FM.Move(*FilePath, *BakPath, true, true, false, false);
			}
			if (OutError) { *OutError = TEXT("Failed to atomically replace save file"); }
			return false;
		}
		return true;
	}

	bool ReadVerifiedFileWithBackup(
		const FString& FilePath,
		uint32& OutSchemaVersion,
		TArray<uint8>& OutRawPayload,
		bool& bOutRecoveredFromBackup,
		FString* OutError)
	{
		bOutRecoveredFromBackup = false;
		IFileManager& FM = IFileManager::Get();
		FString PrimaryError;

		if (FM.FileExists(*FilePath))
		{
			TArray<uint8> Bytes;
			if (FFileHelper::LoadFileToArray(Bytes, *FilePath)
				&& UnwrapAndVerifyPayload(Bytes, OutSchemaVersion, OutRawPayload, &PrimaryError))
			{
				return true;
			}
		}

		const FString BakPath = FilePath + TEXT(".bak");
		if (FM.FileExists(*BakPath))
		{
			TArray<uint8> BakBytes;
			FString BakError;
			if (FFileHelper::LoadFileToArray(BakBytes, *BakPath)
				&& UnwrapAndVerifyPayload(BakBytes, OutSchemaVersion, OutRawPayload, &BakError))
			{
				bOutRecoveredFromBackup = true;
				return true;
			}
			if (OutError)
			{
				*OutError = PrimaryError.IsEmpty() ? BakError : (PrimaryError + TEXT("; backup: ") + BakError);
			}
			return false;
		}

		if (OutError)
		{
			*OutError = PrimaryError.IsEmpty() ? TEXT("Save file does not exist") : PrimaryError;
		}
		return false;
	}

	FString GenerateRandomIdentityKey()
	{
		// Two 128-bit GUIDs yield 256 bits (64 hex chars) of local per-install identity entropy without external dependencies.
		const FGuid PartA = FGuid::NewGuid();
		const FGuid PartB = FGuid::NewGuid();
		return (PartA.ToString(EGuidFormats::DigitsLower) + PartB.ToString(EGuidFormats::DigitsLower)).Left(64);
	}

	FString RedactSensitiveTokens(const FString& Input, const FString& SecretKey, const FString& ServerAddress)
	{
		FString Sanitized = Input;
		if (!SecretKey.IsEmpty())
		{
			Sanitized.ReplaceInline(*SecretKey, TEXT("[REDACTED_KEY]"), ESearchCase::IgnoreCase);
		}
		if (!ServerAddress.IsEmpty())
		{
			Sanitized.ReplaceInline(*ServerAddress, TEXT("[REDACTED_SERVER]"), ESearchCase::IgnoreCase);
			FString HostOnly;
			FString PortOnly;
			if (ServerAddress.Split(TEXT(":"), &HostOnly, &PortOnly) && HostOnly.Len() >= 3)
			{
				Sanitized.ReplaceInline(*HostOnly, TEXT("[REDACTED_SERVER]"), ESearchCase::IgnoreCase);
			}
		}
		return Sanitized;
	}
}

void UOutpostSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	EnsureActiveSaveObject();
	LoadProfile(EOutpostProfileMode::Offline);
}

UOutpostSaveSubsystem* UOutpostSaveSubsystem::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostSaveSubsystem>() : nullptr;
}

FString UOutpostSaveSubsystem::ResolveSaveDirectory() const
{
	if (!TestDirectoryOverride.IsEmpty())
	{
		return TestDirectoryOverride;
	}
	return FPaths::ProjectSavedDir() / TEXT("SaveGames/Outpost");
}

FString UOutpostSaveSubsystem::GetProfileFilePath(EOutpostProfileMode Mode) const
{
	const TCHAR* FileName = (Mode == EOutpostProfileMode::Online)
		? TEXT("Outpost_Online.sav")
		: TEXT("Outpost_Offline.sav");
	return ResolveSaveDirectory() / FileName;
}

FString UOutpostSaveSubsystem::GetClientKeyFilePath() const
{
	return ResolveSaveDirectory() / TEXT("Outpost_Identity.key");
}

void UOutpostSaveSubsystem::SetStorageDirectoryOverrideForTests(const FString& InDirectory)
{
	TestDirectoryOverride = InDirectory;
	CachedClientKey.Reset();
}

void UOutpostSaveSubsystem::EnsureActiveSaveObject()
{
	if (!ActiveSave)
	{
		ActiveSave = NewObject<UOutpostSaveGame>(this);
		ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
		ActiveSave->ProfileMode = ActiveProfileMode;
	}
}

void UOutpostSaveSubsystem::SetActiveProfile(EOutpostProfileMode Mode)
{
	ActiveProfileMode = Mode;
	LoadProfile(Mode);
}

bool UOutpostSaveSubsystem::LoadProfile(EOutpostProfileMode Mode)
{
	ActiveProfileMode = Mode;
	bLastLoadRecoveredFromBackup = false;

	const FString FilePath = GetProfileFilePath(Mode);
	uint32 SchemaVersion = 0;
	TArray<uint8> RawPayload;
	FString Error;
	if (OutpostSaveStorage::ReadVerifiedFileWithBackup(FilePath, SchemaVersion, RawPayload, bLastLoadRecoveredFromBackup, &Error))
	{
		USaveGame* LoadedBase = UGameplayStatics::LoadGameFromMemory(RawPayload);
		if (UOutpostSaveGame* Loaded = Cast<UOutpostSaveGame>(LoadedBase))
		{
			Loaded->ProfileMode = Mode;
			Loaded->SchemaVersion = SchemaVersion;
			ActiveSave = Loaded;
			if (bLastLoadRecoveredFromBackup)
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost save: recovered %s profile from backup after primary file corruption"),
					Mode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"));
				// Repair the corrupted primary file with the verified backup copy.
				SaveActiveProfile();
			}
			return true;
		}
		UE_LOG(LogTemp, Warning, TEXT("outpost save: failed to deserialize %s profile, starting fresh"),
			Mode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"));
	}
	else if (IFileManager::Get().FileExists(*FilePath) || IFileManager::Get().FileExists(*(FilePath + TEXT(".bak"))))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost save: could not verify %s profile (%s), starting fresh"),
			Mode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"), *Error);
	}

	ActiveSave = NewObject<UOutpostSaveGame>(this);
	ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
	ActiveSave->ProfileMode = Mode;
	return false;
}

bool UOutpostSaveSubsystem::SaveActiveProfile()
{
	EnsureActiveSaveObject();
	ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
	ActiveSave->ProfileMode = ActiveProfileMode;
	ActiveSave->SavedAtUtc = FDateTime::UtcNow();

	TArray<uint8> RawPayload;
	if (!UGameplayStatics::SaveGameToMemory(ActiveSave, RawPayload) || RawPayload.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("outpost save: SaveGameToMemory failed for %s profile"),
			ActiveProfileMode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"));
		return false;
	}

	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(ActiveSave->SchemaVersion, RawPayload, Envelope);

	FString WriteErr;
	if (!OutpostSaveStorage::WriteFileAtomicWithBackup(GetProfileFilePath(ActiveProfileMode), Envelope, &WriteErr))
	{
		UE_LOG(LogTemp, Error, TEXT("outpost save: atomic write failed for %s profile (%s)"),
			ActiveProfileMode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"), *WriteErr);
		return false;
	}
	return true;
}

bool UOutpostSaveSubsystem::HasSavedProfile(EOutpostProfileMode Mode) const
{
	const FString FilePath = GetProfileFilePath(Mode);
	uint32 SchemaVersion = 0;
	TArray<uint8> RawPayload;
	bool bRecovered = false;
	return OutpostSaveStorage::ReadVerifiedFileWithBackup(FilePath, SchemaVersion, RawPayload, bRecovered);
}

bool UOutpostSaveSubsystem::DeleteProfile(EOutpostProfileMode Mode)
{
	const FString FilePath = GetProfileFilePath(Mode);
	IFileManager& FM = IFileManager::Get();
	FM.Delete(*FilePath, false, true, true);
	FM.Delete(*(FilePath + TEXT(".bak")), false, true, true);
	FM.Delete(*(FilePath + TEXT(".tmp")), false, true, true);

	if (ActiveProfileMode == Mode)
	{
		ActiveSave = NewObject<UOutpostSaveGame>(this);
		ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
		ActiveSave->ProfileMode = Mode;
	}
	return true;
}

const FOutpostQuestProgressSave& UOutpostSaveSubsystem::GetQuestProgress() const
{
	if (ActiveSave)
	{
		return ActiveSave->QuestProgress;
	}
	static const FOutpostQuestProgressSave Empty;
	return Empty;
}

bool UOutpostSaveSubsystem::SaveQuestProgress(const FOutpostQuestProgressSave& InProgress)
{
	EnsureActiveSaveObject();
	ActiveSave->QuestProgress = InProgress;
	return SaveActiveProfile();
}

const FOutpostEquipmentSave& UOutpostSaveSubsystem::GetEquipment() const
{
	if (ActiveSave)
	{
		return ActiveSave->Equipment;
	}
	static const FOutpostEquipmentSave Empty;
	return Empty;
}

bool UOutpostSaveSubsystem::SaveEquipment(const FOutpostEquipmentSave& InEquipment)
{
	EnsureActiveSaveObject();
	ActiveSave->Equipment = InEquipment;
	return SaveActiveProfile();
}

const FOutpostWorldPlaceSave& UOutpostSaveSubsystem::GetWorldPlace() const
{
	if (ActiveSave)
	{
		return ActiveSave->WorldPlace;
	}
	static const FOutpostWorldPlaceSave Empty;
	return Empty;
}

bool UOutpostSaveSubsystem::SaveWorldPlace(const FVector& PositionCm, float YawDegrees, FName Zone)
{
	EnsureActiveSaveObject();
	ActiveSave->WorldPlace.bHasSavedPosition = true;
	ActiveSave->WorldPlace.PositionCm = PositionCm;
	ActiveSave->WorldPlace.YawDegrees = YawDegrees;
	ActiveSave->WorldPlace.Zone = Zone;
	return SaveActiveProfile();
}

bool UOutpostSaveSubsystem::SetFlag(FName FlagName, bool bSaveNow)
{
	if (FlagName.IsNone())
	{
		return false;
	}
	EnsureActiveSaveObject();
	ActiveSave->QuestProgress.Flags.AddUnique(FlagName);
	return bSaveNow ? SaveActiveProfile() : true;
}

bool UOutpostSaveSubsystem::HasFlag(FName FlagName) const
{
	return ActiveSave && !FlagName.IsNone() && ActiveSave->QuestProgress.Flags.Contains(FlagName);
}

int32 UOutpostSaveSubsystem::GetWeaponSoul(FName WeaponId) const
{
	if (!ActiveSave || WeaponId.IsNone())
	{
		return 0;
	}
	return ActiveSave->Equipment.WeaponSoul.FindRef(WeaponId);
}

bool UOutpostSaveSubsystem::AddWeaponSoul(FName WeaponId, int32 Delta, bool bSaveNow)
{
	if (WeaponId.IsNone())
	{
		return false;
	}
	EnsureActiveSaveObject();
	int32& Current = ActiveSave->Equipment.WeaponSoul.FindOrAdd(WeaponId);
	Current = FMath::Max(0, Current + Delta);
	return bSaveNow ? SaveActiveProfile() : true;
}

bool UOutpostSaveSubsystem::HasClientKey() const
{
	if (!CachedClientKey.IsEmpty())
	{
		return true;
	}
	const FString KeyPath = GetClientKeyFilePath();
	return IFileManager::Get().FileExists(*KeyPath) || IFileManager::Get().FileExists(*(KeyPath + TEXT(".bak")));
}

FString UOutpostSaveSubsystem::GetOrCreateClientKey()
{
	if (IsValidIdentityKeyFormat(CachedClientKey))
	{
		return CachedClientKey;
	}

	const FString KeyPath = GetClientKeyFilePath();
	uint32 SchemaVersion = 0;
	TArray<uint8> RawPayload;
	bool bRecovered = false;
	if (OutpostSaveStorage::ReadVerifiedFileWithBackup(KeyPath, SchemaVersion, RawPayload, bRecovered))
	{
		const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(RawPayload.GetData()), RawPayload.Num());
		FString LoadedKey(Conv.Length(), Conv.Get());
		LoadedKey.TrimStartAndEndInline();
		if (IsValidIdentityKeyFormat(LoadedKey))
		{
			CachedClientKey = MoveTemp(LoadedKey);
			return CachedClientKey;
		}
	}

	// First launch (or damaged key file): generate a fresh 256-bit key and persist atomically.
	// SECURITY: Never log CachedClientKey anywhere.
	CachedClientKey = OutpostSaveStorage::GenerateRandomIdentityKey();
	const FTCHARToUTF8 Utf8(*CachedClientKey);
	TArray<uint8> KeyBytes;
	KeyBytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, KeyBytes, Envelope);
	OutpostSaveStorage::WriteFileAtomicWithBackup(KeyPath, Envelope);
	return CachedClientKey;
}
