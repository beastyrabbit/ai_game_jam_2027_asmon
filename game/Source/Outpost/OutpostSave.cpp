#include "OutpostSave.h"

#include "JsonObjectConverter.h"

#include "CoreGlobals.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/CriticalSection.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Misc/SecureHash.h"
#include "OutpostHud.h"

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

	bool IsExistingEnvelopeValid(const FString& FilePath)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *FilePath))
		{
			return false;
		}
		uint32 DummyVer = 0;
		TArray<uint8> DummyPayload;
		return OutpostSaveStorage::UnwrapAndVerifyPayload(Bytes, DummyVer, DummyPayload);
	}

	/** Process-local registry ensuring two subsystems in the same process (e.g. PIE or unit tests) also honor exclusive profile locks. */
	FCriticalSection GActiveLockRegistryMutex;
	TSet<FString> GActiveLockPaths;
}

namespace OutpostSaveStorage
{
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

	FString ComputePublicIdentityHash(const FString& ClientKey)
	{
		const FTCHARToUTF8 Utf8(*ClientKey);
		uint8 Digest[FSHA1::DigestSize];
		FSHA1::HashBuffer(Utf8.Get(), static_cast<uint64>(Utf8.Length()), Digest);
		return BytesToHex(Digest, FSHA1::DigestSize).ToLower();
	}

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

	bool IsPlausibleUnrealSavePayload(const TArray<uint8>& RawPayload, FString* OutError)
	{
		// UE's UGameplayStatics::LoadGameFromMemory assumes FileTypeTag == 0x53415647 ("SAVG"); if missing,
		// FSaveGameHeader::Read seeks to 0 and reads the first 4 bytes as an FString length, crashing on corrupt payloads.
		constexpr uint32 UeSaveGameFileTypeTag = 0x53415647u; // "SAVG" (GameplayStatics.cpp:87)
		if (RawPayload.Num() < 24)
		{
			if (OutError) { *OutError = TEXT("USaveGame payload too small"); }
			return false;
		}
		const uint32 FileTypeTag = ReadUInt32LE(RawPayload.GetData());
		if (FileTypeTag != UeSaveGameFileTypeTag)
		{
			if (OutError) { *OutError = TEXT("USaveGame payload missing SAVG header tag"); }
			return false;
		}
		const uint32 FileVersion = ReadUInt32LE(RawPayload.GetData() + 4);
		if (FileVersion < 1 || FileVersion > 16)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("USaveGame payload has implausible file version %u"), FileVersion); }
			return false;
		}
		static const ANSICHAR ExpectedClassNeedle[] = "OutpostSaveGame";
		constexpr int32 NeedleLen = static_cast<int32>(sizeof(ExpectedClassNeedle) - 1);
		bool bFoundClass = false;
		const int32 MaxScan = FMath::Min(RawPayload.Num(), 4096);
		for (int32 i = 8; i + NeedleLen <= MaxScan; ++i)
		{
			if (FMemory::Memcmp(RawPayload.GetData() + i, ExpectedClassNeedle, NeedleLen) == 0)
			{
				bFoundClass = true;
				break;
			}
		}
		if (!bFoundClass)
		{
			if (OutError) { *OutError = TEXT("USaveGame payload does not reference OutpostSaveGame class"); }
			return false;
		}
		return true;
	}

	bool WriteFileAtomicWithBackup(
		const FString& FilePath,
		const TArray<uint8>& Bytes,
		FString* OutError,
		bool bRotateBackup)
	{
		if (FilePath.IsEmpty() || Bytes.IsEmpty())
		{
			if (OutError) { *OutError = TEXT("Invalid save target or empty payload"); }
			return false;
		}
		IFileManager& FM = IFileManager::Get();
		const FString Dir = FPaths::GetPath(FilePath);
		if (!Dir.IsEmpty() && !FM.MakeDirectory(*Dir, true))
		{
			if (OutError) { *OutError = TEXT("Save directory cannot be created (read-only)"); }
			return false;
		}

		// PID-unique temp file prevents two concurrent instances from clobbering each other's partial write.
		const uint32 Pid = FPlatformProcess::GetCurrentProcessId();
		const FString TmpPath = FString::Printf(TEXT("%s.%u.tmp"), *FilePath, Pid);
		const FString BakPath = FilePath + TEXT(".bak");

		// 1. Write complete payload to temporary file first.
		if (!FFileHelper::SaveArrayToFile(Bytes, *TmpPath))
		{
			FM.Delete(*TmpPath, false, true, true);
			if (OutError) { *OutError = TEXT("Failed to write temporary save file (read-only or disk full)"); }
			return false;
		}

		// 2. Rotate ONLY a verified, non-corrupted main file into .bak so repairing a damaged main file NEVER destroys the last good backup.
		bool bBackedUpPrevious = false;
		if (bRotateBackup && FM.FileExists(*FilePath) && IsExistingEnvelopeValid(FilePath))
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

	// Never touch real user save files during automated tests before SetStorageDirectoryOverrideForTests is configured.
	// Review 28441c8 Finding 1: do NOT load the Offline profile before the player chooses Play / PlayOffline or Online!
	if (!GIsAutomationTesting)
	{
		// Create/load accountless per-install identity key right on first launch (falls back cleanly if read-only).
		(void)GetOrCreateClientKey();
	}
}

void UOutpostSaveSubsystem::Deinitialize()
{
	if (bHasLoadedAnyProfile && !bLoadedWhileLocked && !bProfileLockedByOtherInstance && !bStorageReadOnly)
	{
		SaveActiveProfile(true);
	}
	ReleaseProfileLock();
	Super::Deinitialize();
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

FString UOutpostSaveSubsystem::GetProfileLockFilePath(EOutpostProfileMode Mode) const
{
	const TCHAR* FileName = (Mode == EOutpostProfileMode::Online)
		? TEXT("Outpost_Online.lock")
		: TEXT("Outpost_Offline.lock");
	return ResolveSaveDirectory() / FileName;
}

void UOutpostSaveSubsystem::SetStorageDirectoryOverrideForTests(const FString& InDirectory)
{
	ReleaseProfileLock();
	TestDirectoryOverride = InDirectory;
	CachedClientKey.Reset();
	bStorageReadOnly = false;
	bProfileLockedByOtherInstance = false;
	bLoadedWhileLocked = false;
	bHasLoadedAnyProfile = false;
	ProfileFileRevision++;
	StorageWarning = FText::GetEmpty();
}

void UOutpostSaveSubsystem::SetSimulateReadOnlyForTests(bool bInReadOnly)
{
	bSimulateReadOnlyForTests = bInReadOnly;
	if (bInReadOnly)
	{
		ReleaseProfileLock();
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
	}
	else
	{
		bStorageReadOnly = false;
		StorageWarning = FText::GetEmpty();
	}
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

void UOutpostSaveSubsystem::ReleaseProfileLock()
{
	if (ActiveProfileLockHandle.IsValid())
	{
		ActiveProfileLockHandle.Reset();
		if (!ActiveProfileLockPath.IsEmpty())
		{
			{
				FScopeLock Lock(&GActiveLockRegistryMutex);
				GActiveLockPaths.Remove(ActiveProfileLockPath);
			}
			IFileManager::Get().Delete(*ActiveProfileLockPath, false, true, true);
		}
	}
	ActiveProfileLockPath.Reset();
}

bool UOutpostSaveSubsystem::AcquireProfileLock(EOutpostProfileMode Mode)
{
	// Check read-only simulation FIRST before short-circuiting on any previously held lock handle!
	if (bSimulateReadOnlyForTests)
	{
		ReleaseProfileLock();
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		return false;
	}

	const FString TargetLock = FPaths::ConvertRelativePathToFull(GetProfileLockFilePath(Mode));
	if (ActiveProfileLockHandle.IsValid() && ActiveProfileLockPath == TargetLock)
	{
		bProfileLockedByOtherInstance = false;
		return true;
	}
	ReleaseProfileLock();

	{
		FScopeLock Lock(&GActiveLockRegistryMutex);
		if (GActiveLockPaths.Contains(TargetLock))
		{
			bProfileLockedByOtherInstance = true;
			StorageWarning = OutpostHudLayout::GetLocalizedText(
				TEXT("SaveProfileLockedNotice"),
				TEXT("Save profile is in use by another instance."));
			return false;
		}
	}

	const FString Dir = ResolveSaveDirectory();
	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
	if (!PF.CreateDirectoryTree(*Dir))
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		return false;
	}

	// OpenWrite(Filename, bAppend=false, bAllowRead=false) opens with exclusive sharing on Windows.
	IFileHandle* Handle = PF.OpenWrite(*TargetLock, false, false);
	if (!Handle)
	{
		if (PF.FileExists(*TargetLock))
		{
			bProfileLockedByOtherInstance = true;
			StorageWarning = OutpostHudLayout::GetLocalizedText(
				TEXT("SaveProfileLockedNotice"),
				TEXT("Save profile is in use by another instance."));
		}
		else
		{
			bStorageReadOnly = true;
			StorageWarning = OutpostHudLayout::GetLocalizedText(
				TEXT("SaveReadOnlyNotice"),
				TEXT("Save folder is read-only; playing offline without saving."));
		}
		return false;
	}

	const FString PidStr = FString::Printf(TEXT("%u\n"), FPlatformProcess::GetCurrentProcessId());
	const FTCHARToUTF8 Utf8(*PidStr);
	Handle->Write(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	Handle->Flush(true);

	{
		FScopeLock Lock(&GActiveLockRegistryMutex);
		GActiveLockPaths.Add(TargetLock);
	}
	ActiveProfileLockHandle.Reset(Handle);
	ActiveProfileLockPath = TargetLock;
	bProfileLockedByOtherInstance = false;
	bStorageReadOnly = false;
	StorageWarning = FText::GetEmpty();
	return true;
}

void UOutpostSaveSubsystem::SetActiveProfile(EOutpostProfileMode Mode)
{
	ActiveProfileMode = Mode;
	LoadProfile(Mode);
}

bool UOutpostSaveSubsystem::TryLoadAndDeserializeSaveFile(
	const FString& FilePath,
	UOutpostSaveGame*& OutSave,
	uint32& OutSchemaVersion,
	FString& OutError)
{
	OutSave = nullptr;
	OutSchemaVersion = 0;
	OutError.Reset();

	if (!IFileManager::Get().FileExists(*FilePath))
	{
		OutError = TEXT("File does not exist");
		return false;
	}
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FilePath))
	{
		OutError = TEXT("Failed to read file");
		return false;
	}
	TArray<uint8> RawPayload;
	if (!OutpostSaveStorage::UnwrapAndVerifyPayload(Bytes, OutSchemaVersion, RawPayload, &OutError))
	{
		return false;
	}
	if (!OutpostSaveStorage::IsPlausibleUnrealSavePayload(RawPayload, &OutError))
	{
		return false;
	}
	USaveGame* LoadedBase = UGameplayStatics::LoadGameFromMemory(RawPayload);
	OutSave = Cast<UOutpostSaveGame>(LoadedBase);
	if (!OutSave)
	{
		OutError = TEXT("Envelope valid but USaveGame payload failed to deserialize");
		return false;
	}
	return true;
}

bool UOutpostSaveSubsystem::LoadProfile(EOutpostProfileMode Mode)
{
	ActiveProfileMode = Mode;
	bLastLoadRecoveredFromBackup = false;
	bHasLoadedAnyProfile = true;

	const bool bGotLock = AcquireProfileLock(Mode);
	// Profiles loaded while locked by another instance stay strictly read-only until explicitly reloaded with a lock!
	bLoadedWhileLocked = !bGotLock && bProfileLockedByOtherInstance;

	const FString FilePath = GetProfileFilePath(Mode);
	const FString BakPath = FilePath + TEXT(".bak");
	UOutpostSaveGame* Loaded = nullptr;
	uint32 SchemaVersion = 0;
	FString PrimaryErr;

	if (TryLoadAndDeserializeSaveFile(FilePath, Loaded, SchemaVersion, PrimaryErr))
	{
		Loaded->ProfileMode = Mode;
		Loaded->SchemaVersion = SchemaVersion;
		ActiveSave = Loaded;
		return true;
	}

	// Fall back to .bak BOTH when primary envelope is damaged AND when primary envelope is valid but payload cannot deserialize!
	FString BakErr;
	if (TryLoadAndDeserializeSaveFile(BakPath, Loaded, SchemaVersion, BakErr))
	{
		bLastLoadRecoveredFromBackup = true;
		Loaded->ProfileMode = Mode;
		Loaded->SchemaVersion = SchemaVersion;
		ActiveSave = Loaded;
		UE_LOG(LogTemp, Warning, TEXT("outpost save: recovered %s profile from backup (%s)"),
			Mode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"), *PrimaryErr);
		// Repair corrupted primary file WITHOUT rotating it over the valid .bak (and only if we own the lock).
		if (!bLoadedWhileLocked)
		{
			WriteActiveProfileBytes(/*bRotateBackup=*/false);
		}
		return true;
	}

	if (IFileManager::Get().FileExists(*FilePath) || IFileManager::Get().FileExists(*BakPath))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost save: could not verify/deserialize %s profile (%s; backup: %s), starting fresh"),
			Mode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"), *PrimaryErr, *BakErr);
	}

	ActiveSave = NewObject<UOutpostSaveGame>(this);
	ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
	ActiveSave->ProfileMode = Mode;
	return false;
}

bool UOutpostSaveSubsystem::WriteActiveProfileBytes(bool bRotateBackup)
{
	EnsureActiveSaveObject();
	if (bSimulateReadOnlyForTests)
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		return false;
	}
	// Never overwrite a profile that was loaded while locked by another instance, even if the first instance exits later!
	if (bLoadedWhileLocked)
	{
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveProfileLockedNotice"),
			TEXT("Save profile is in use by another instance."));
		return false;
	}
	if (!AcquireProfileLock(ActiveProfileMode))
	{
		return false;
	}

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
	if (!OutpostSaveStorage::WriteFileAtomicWithBackup(GetProfileFilePath(ActiveProfileMode), Envelope, &WriteErr, bRotateBackup))
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		UE_LOG(LogTemp, Warning, TEXT("outpost save: write failed for %s profile (%s); continuing in-memory"),
			ActiveProfileMode == EOutpostProfileMode::Online ? TEXT("online") : TEXT("offline"), *WriteErr);
		return false;
	}

	bStorageReadOnly = false;
	ProfileFileRevision++;
	return true;
}

bool UOutpostSaveSubsystem::SaveActiveProfile(bool bCollectLiveState)
{
	if (!bHasLoadedAnyProfile)
	{
		return false;
	}
	EnsureActiveSaveObject();
	if (bCollectLiveState && !bCollectingLiveState)
	{
		TGuardValue<bool> CollectingGuard(bCollectingLiveState, true);
		BeforeSaveEvent.Broadcast(this);
	}
	return WriteActiveProfileBytes(/*bRotateBackup=*/true);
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
	if (bSimulateReadOnlyForTests)
	{
		return false;
	}
	if (Mode == ActiveProfileMode && bLoadedWhileLocked)
	{
		return false;
	}
	// Honor exclusive lock before deleting another instance's profile.
	const FString TargetLock = FPaths::ConvertRelativePathToFull(GetProfileLockFilePath(Mode));
	const bool bAlreadyOwnLock = ActiveProfileLockHandle.IsValid() && ActiveProfileLockPath == TargetLock;
	TUniquePtr<IFileHandle> TempDeleteLock;
	if (!bAlreadyOwnLock)
	{
		{
			FScopeLock Lock(&GActiveLockRegistryMutex);
			if (GActiveLockPaths.Contains(TargetLock))
			{
				return false;
			}
		}
		IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
		const FString Dir = ResolveSaveDirectory();
		PF.CreateDirectoryTree(*Dir);
		IFileHandle* Handle = PF.OpenWrite(*TargetLock, false, false);
		if (!Handle)
		{
			return false;
		}
		TempDeleteLock.Reset(Handle);
	}

	const FString FilePath = GetProfileFilePath(Mode);
	IFileManager& FM = IFileManager::Get();
	FM.Delete(*FilePath, false, true, true);
	FM.Delete(*(FilePath + TEXT(".bak")), false, true, true);
	if (TempDeleteLock.IsValid())
	{
		TempDeleteLock.Reset();
		FM.Delete(*TargetLock, false, true, true);
	}

	if (ActiveProfileMode == Mode)
	{
		ActiveSave = NewObject<UOutpostSaveGame>(this);
		ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
		ActiveSave->ProfileMode = Mode;
	}
	ProfileFileRevision++;
	return true;
}

bool UOutpostSaveSubsystem::ArchiveProfileForNewGame(EOutpostProfileMode Mode, FString* OutBackupPath)
{
	if (OutBackupPath)
	{
		OutBackupPath->Empty();
	}
	if (bSimulateReadOnlyForTests)
	{
		return false;
	}
	if (Mode == ActiveProfileMode && bLoadedWhileLocked)
	{
		return false;
	}
	const FString TargetLock = FPaths::ConvertRelativePathToFull(GetProfileLockFilePath(Mode));
	const bool bAlreadyOwnLock = ActiveProfileLockHandle.IsValid() && ActiveProfileLockPath == TargetLock;

	// HW1 Nachtrag P13: Always release and remove any temporary lock file on EVERY exit path.
	struct FTempArchiveLockGuard
	{
		TUniquePtr<IFileHandle> Handle;
		FString LockPath;
		~FTempArchiveLockGuard()
		{
			if (Handle.IsValid())
			{
				Handle.Reset();
				IFileManager::Get().Delete(*LockPath, false, true, true);
			}
		}
	};
	FTempArchiveLockGuard TempLock;
	if (!bAlreadyOwnLock)
	{
		{
			FScopeLock Lock(&GActiveLockRegistryMutex);
			if (GActiveLockPaths.Contains(TargetLock))
			{
				return false;
			}
		}
		IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
		PF.CreateDirectoryTree(*ResolveSaveDirectory());
		IFileHandle* Handle = PF.OpenWrite(*TargetLock, false, false);
		if (!Handle)
		{
			return false;
		}
		TempLock.Handle.Reset(Handle);
		TempLock.LockPath = TargetLock;
	}

	const FString FilePath = GetProfileFilePath(Mode);
	const FString BakPath = FilePath + TEXT(".bak");
	IFileManager& FM = IFileManager::Get();

	auto MakeUniqueArchivePath = [&FM](const FString& BasePath, const FString& Stamp) -> FString
	{
		FString Candidate = FString::Printf(TEXT("%s.before_new_game.%s.bak"), *BasePath, *Stamp);
		for (int32 Suffix = 1; FM.FileExists(*Candidate) && Suffix < 10000; ++Suffix)
		{
			Candidate = FString::Printf(TEXT("%s.before_new_game.%s_%d.bak"), *BasePath, *Stamp, Suffix);
		}
		while (FM.FileExists(*Candidate))
		{
			Candidate = FString::Printf(TEXT("%s.before_new_game.%s_%s.bak"),
				*BasePath, *Stamp, *FGuid::NewGuid().ToString(EGuidFormats::Digits));
		}
		return Candidate;
	};

	const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString ArchivePath = MakeUniqueArchivePath(FilePath, Stamp);

	bool bArchived = false;
	if (FM.FileExists(*FilePath))
	{
		// bReplace = false guarantees an older backup can NEVER be overwritten.
		if (!FM.Move(*ArchivePath, *FilePath, /*bReplace=*/false, /*bEvenIfReadOnly=*/true, false, false))
		{
			return false;
		}
		bArchived = true;
		if (FM.FileExists(*BakPath))
		{
			FString PrevPath = ArchivePath + TEXT(".prev");
			for (int32 Suffix = 1; FM.FileExists(*PrevPath) && Suffix < 10000; ++Suffix)
			{
				PrevPath = FString::Printf(TEXT("%s.prev_%d"), *ArchivePath, Suffix);
			}
			if (!FM.FileExists(*PrevPath))
			{
				FM.Move(*PrevPath, *BakPath, /*bReplace=*/false, /*bEvenIfReadOnly=*/true, false, false);
			}
		}
	}
	else if (FM.FileExists(*BakPath))
	{
		if (!FM.Move(*ArchivePath, *BakPath, /*bReplace=*/false, /*bEvenIfReadOnly=*/true, false, false))
		{
			return false;
		}
		bArchived = true;
	}

	if (bArchived && OutBackupPath)
	{
		*OutBackupPath = ArchivePath;
	}

	if (ActiveProfileMode == Mode)
	{
		ActiveSave = NewObject<UOutpostSaveGame>(this);
		ActiveSave->SchemaVersion = UOutpostSaveGame::CurrentSchemaVersion;
		ActiveSave->ProfileMode = Mode;
		bHasLoadedAnyProfile = false;
	}
	ProfileFileRevision++;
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

void UOutpostSaveSubsystem::SetQuestProgressInMemory(const FOutpostQuestProgressSave& InProgress)
{
	EnsureActiveSaveObject();
	ActiveSave->QuestProgress = InProgress;
}

bool UOutpostSaveSubsystem::SaveQuestProgress(const FOutpostQuestProgressSave& InProgress)
{
	SetQuestProgressInMemory(InProgress);
	return SaveActiveProfile(false);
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

void UOutpostSaveSubsystem::SetEquipmentInMemory(const FOutpostEquipmentSave& InEquipment)
{
	EnsureActiveSaveObject();
	ActiveSave->Equipment = InEquipment;
}

bool UOutpostSaveSubsystem::SaveEquipment(const FOutpostEquipmentSave& InEquipment)
{
	SetEquipmentInMemory(InEquipment);
	return SaveActiveProfile(false);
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

void UOutpostSaveSubsystem::SetWorldPlaceInMemory(const FVector& PositionCm, float YawDegrees, FName Zone)
{
	EnsureActiveSaveObject();
	ActiveSave->WorldPlace.bHasSavedPosition = true;
	ActiveSave->WorldPlace.PositionCm = PositionCm;
	ActiveSave->WorldPlace.YawDegrees = YawDegrees;
	ActiveSave->WorldPlace.Zone = Zone;
}

bool UOutpostSaveSubsystem::SaveWorldPlace(const FVector& PositionCm, float YawDegrees, FName Zone)
{
	SetWorldPlaceInMemory(PositionCm, YawDegrees, Zone);
	return SaveActiveProfile(false);
}

bool UOutpostSaveSubsystem::SetFlag(FName FlagName, bool bSaveNow)
{
	if (FlagName.IsNone())
	{
		return false;
	}
	EnsureActiveSaveObject();
	ActiveSave->QuestProgress.Flags.AddUnique(FlagName);
	return bSaveNow ? SaveActiveProfile(false) : true;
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
	return bSaveNow ? SaveActiveProfile(false) : true;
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
	if (OutpostSaveStorage::IsValidIdentityKeyFormat(CachedClientKey))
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
		if (OutpostSaveStorage::IsValidIdentityKeyFormat(LoadedKey))
		{
			CachedClientKey = MoveTemp(LoadedKey);
			return CachedClientKey;
		}
	}

	// First launch (or damaged key file): acquire an exclusive lock around identity key creation so two instances never race.
	// SECURITY: Never log CachedClientKey anywhere. If the folder is read-only or locked, keep key in RAM and show a notice.
	if (bSimulateReadOnlyForTests)
	{
		CachedClientKey = OutpostSaveStorage::GenerateRandomIdentityKey();
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		return CachedClientKey;
	}

	const FString KeyLockPath = FPaths::ConvertRelativePathToFull(KeyPath + TEXT(".lock"));
	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
	PF.CreateDirectoryTree(*ResolveSaveDirectory());

	bool bKeyLockHeldInProcess = false;
	{
		FScopeLock Lock(&GActiveLockRegistryMutex);
		bKeyLockHeldInProcess = GActiveLockPaths.Contains(KeyLockPath);
		if (!bKeyLockHeldInProcess)
		{
			GActiveLockPaths.Add(KeyLockPath);
		}
	}
	TUniquePtr<IFileHandle> KeyLockHandle;
	if (!bKeyLockHeldInProcess)
	{
		KeyLockHandle.Reset(PF.OpenWrite(*KeyLockPath, false, false));
	}

	if (!KeyLockHandle.IsValid())
	{
		if (!bKeyLockHeldInProcess)
		{
			FScopeLock Lock(&GActiveLockRegistryMutex);
			GActiveLockPaths.Remove(KeyLockPath);
		}
		// Another instance is initializing the key or folder is read-only: re-read once, otherwise use session-only key without clobbering.
		if (OutpostSaveStorage::ReadVerifiedFileWithBackup(KeyPath, SchemaVersion, RawPayload, bRecovered))
		{
			const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(RawPayload.GetData()), RawPayload.Num());
			FString LoadedKey(Conv.Length(), Conv.Get());
			LoadedKey.TrimStartAndEndInline();
			if (OutpostSaveStorage::IsValidIdentityKeyFormat(LoadedKey))
			{
				CachedClientKey = MoveTemp(LoadedKey);
				return CachedClientKey;
			}
		}
		CachedClientKey = OutpostSaveStorage::GenerateRandomIdentityKey();
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		return CachedClientKey;
	}

	// Re-check after acquiring the key lock in case a sibling instance just finished writing it.
	if (OutpostSaveStorage::ReadVerifiedFileWithBackup(KeyPath, SchemaVersion, RawPayload, bRecovered))
	{
		const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(RawPayload.GetData()), RawPayload.Num());
		FString LoadedKey(Conv.Length(), Conv.Get());
		LoadedKey.TrimStartAndEndInline();
		if (OutpostSaveStorage::IsValidIdentityKeyFormat(LoadedKey))
		{
			CachedClientKey = MoveTemp(LoadedKey);
			KeyLockHandle.Reset();
			{
				FScopeLock Lock(&GActiveLockRegistryMutex);
				GActiveLockPaths.Remove(KeyLockPath);
			}
			IFileManager::Get().Delete(*KeyLockPath, false, true, true);
			return CachedClientKey;
		}
	}

	CachedClientKey = OutpostSaveStorage::GenerateRandomIdentityKey();
	const FTCHARToUTF8 Utf8(*CachedClientKey);
	TArray<uint8> KeyBytes;
	KeyBytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, KeyBytes, Envelope);

	FString KeyErr;
	if (!OutpostSaveStorage::WriteFileAtomicWithBackup(KeyPath, Envelope, &KeyErr, true))
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		UE_LOG(LogTemp, Warning, TEXT("outpost save: identity key could not be persisted (%s); using session-only key"), *KeyErr);
	}
	KeyLockHandle.Reset();
	{
		FScopeLock Lock(&GActiveLockRegistryMutex);
		GActiveLockPaths.Remove(KeyLockPath);
	}
	IFileManager::Get().Delete(*KeyLockPath, false, true, true);
	return CachedClientKey;
}

FString UOutpostSaveSubsystem::DeriveSafePlayerStorageId(const FString& RawPlayerIdentity)
{
	FString Trimmed = RawPlayerIdentity.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return FString();
	}
	// If already a 40-char lowercase SHA-1 public identity hash (never a 64-char secret key!), keep it directly.
	if (Trimmed.Len() == 40)
	{
		bool bAllHex = true;
		for (TCHAR Ch : Trimmed)
		{
			const bool bHex = (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| (Ch >= TEXT('a') && Ch <= TEXT('f'))
				|| (Ch >= TEXT('A') && Ch <= TEXT('F'));
			if (!bHex)
			{
				bAllHex = false;
				break;
			}
		}
		if (bAllHex)
		{
			return Trimmed.ToLower();
		}
	}
	// Hash any other input (including accidental raw keys or arbitrary test IDs) so raw secrets never appear in file names or logs.
	return OutpostSaveStorage::ComputePublicIdentityHash(Trimmed);
}

FString UOutpostSaveSubsystem::GetServerPlayerProfileFilePath(const FString& PlayerIdentity) const
{
	const FString SafeId = DeriveSafePlayerStorageId(PlayerIdentity);
	if (SafeId.IsEmpty())
	{
		return FString();
	}
	return ResolveSaveDirectory() / TEXT("Players") / FString::Printf(TEXT("Outpost_Player_%s.sav"), *SafeId);
}

FString UOutpostSaveSubsystem::GetServerPlayerWorldPlaceFilePath(const FString& PlayerIdentity) const
{
	const FString SafeId = DeriveSafePlayerStorageId(PlayerIdentity);
	if (SafeId.IsEmpty())
	{
		return FString();
	}
	return ResolveSaveDirectory() / TEXT("Players") / FString::Printf(TEXT("Outpost_Place_%s.sav"), *SafeId);
}

FString UOutpostSaveSubsystem::GetServerPlayerQuestFilePath(const FString& PlayerIdentity) const
{
	const FString SafeId = DeriveSafePlayerStorageId(PlayerIdentity);
	if (SafeId.IsEmpty())
	{
		return FString();
	}
	return ResolveSaveDirectory() / TEXT("Players") / FString::Printf(TEXT("Outpost_Quest_%s.sav"), *SafeId);
}

bool UOutpostSaveSubsystem::SaveServerPlayerWorldPlace(
	const FString& PlayerIdentity,
	const FVector& PositionCm,
	float YawDegrees,
	FName Zone,
	FString* OutError)
{
	const FString FilePath = GetServerPlayerWorldPlaceFilePath(PlayerIdentity);
	if (FilePath.IsEmpty() || PositionCm.ContainsNaN())
	{
		if (OutError) { *OutError = TEXT("Invalid player identity or world place"); }
		return false;
	}
	if (bSimulateReadOnlyForTests)
	{
		bStorageReadOnly = true;
		if (OutError) { *OutError = TEXT("Storage is read-only"); }
		return false;
	}
	FOutpostWorldPlaceSave Place;
	Place.bHasSavedPosition = true;
	Place.PositionCm = PositionCm;
	Place.YawDegrees = YawDegrees;
	Place.Zone = Zone;

	FString JsonStr;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Place, JsonStr, 0, 0, 0, nullptr, false))
	{
		if (OutError) { *OutError = TEXT("Failed to serialize per-player world place"); }
		return false;
	}
	const FTCHARToUTF8 Utf8(*JsonStr);
	TArray<uint8> Payload;
	Payload.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, Payload, Envelope);
	return OutpostSaveStorage::WriteFileAtomicWithBackup(FilePath, Envelope, OutError, true);
}

bool UOutpostSaveSubsystem::LoadServerPlayerWorldPlace(
	const FString& PlayerIdentity,
	FOutpostWorldPlaceSave& OutWorldPlace,
	FString* OutError)
{
	OutWorldPlace = FOutpostWorldPlaceSave();
	const FString FilePath = GetServerPlayerWorldPlaceFilePath(PlayerIdentity);
	if (FilePath.IsEmpty() || (!FPaths::FileExists(FilePath) && !FPaths::FileExists(FilePath + TEXT(".bak"))))
	{
		return false;
	}
	uint32 SchemaVersion = 0;
	TArray<uint8> Payload;
	bool bRecovered = false;
	if (!OutpostSaveStorage::ReadVerifiedFileWithBackup(FilePath, SchemaVersion, Payload, bRecovered, OutError))
	{
		return false;
	}
	FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(Payload.GetData()), Payload.Num());
	const FString JsonStr(Conv.Length(), Conv.Get());
	return FJsonObjectConverter::JsonObjectStringToUStruct(JsonStr, &OutWorldPlace, 0, 0)
		&& OutWorldPlace.bHasSavedPosition
		&& !OutWorldPlace.PositionCm.ContainsNaN();
}

bool UOutpostSaveSubsystem::SaveServerPlayerInventorySnapshot(const FString& PlayerIdentity, const FString& SnapshotJson, FString* OutError)
{
	const FString FilePath = GetServerPlayerProfileFilePath(PlayerIdentity);
	if (FilePath.IsEmpty() || SnapshotJson.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Invalid player identity or empty inventory snapshot"); }
		return false;
	}
	if (bSimulateReadOnlyForTests)
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		if (OutError) { *OutError = TEXT("Storage is read-only"); }
		return false;
	}

	const FTCHARToUTF8 Utf8(*SnapshotJson);
	TArray<uint8> Payload;
	Payload.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, Payload, Envelope);

	FString WriteErr;
	if (!OutpostSaveStorage::WriteFileAtomicWithBackup(FilePath, Envelope, &WriteErr, true))
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		if (OutError) { *OutError = WriteErr; }
		return false;
	}
	return true;
}

bool UOutpostSaveSubsystem::LoadServerPlayerInventorySnapshot(
	const FString& PlayerIdentity,
	FString& OutSnapshotJson,
	bool& bOutFileExistedButCorrupt,
	FString* OutError)
{
	OutSnapshotJson.Reset();
	bOutFileExistedButCorrupt = false;
	const FString FilePath = GetServerPlayerProfileFilePath(PlayerIdentity);
	if (FilePath.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Invalid player identity"); }
		return false;
	}

	IFileManager& FM = IFileManager::Get();
	const bool bAnyFileExists = FM.FileExists(*FilePath) || FM.FileExists(*(FilePath + TEXT(".bak")));
	uint32 SchemaVersion = 0;
	TArray<uint8> RawPayload;
	bool bRecovered = false;
	FString ReadErr;
	if (!OutpostSaveStorage::ReadVerifiedFileWithBackup(FilePath, SchemaVersion, RawPayload, bRecovered, &ReadErr))
	{
		bOutFileExistedButCorrupt = bAnyFileExists;
		if (OutError) { *OutError = ReadErr; }
		return false;
	}

	const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(RawPayload.GetData()), RawPayload.Num());
	OutSnapshotJson = FString(Conv.Length(), Conv.Get());
	if (bRecovered)
	{
		TArray<uint8> RepairedEnvelope;
		OutpostSaveStorage::WrapPayload(SchemaVersion, RawPayload, RepairedEnvelope);
		OutpostSaveStorage::WriteFileAtomicWithBackup(FilePath, RepairedEnvelope, nullptr, /*bRotateBackup=*/false);
	}
	return !OutSnapshotJson.IsEmpty();
}

bool UOutpostSaveSubsystem::SaveServerPlayerQuestProgress(
	const FString& PlayerIdentity,
	const FOutpostQuestProgressSave& QuestProgress,
	FString* OutError)
{
	const FString FilePath = GetServerPlayerQuestFilePath(PlayerIdentity);
	if (FilePath.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Invalid player identity"); }
		return false;
	}
	if (bSimulateReadOnlyForTests)
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		if (OutError) { *OutError = TEXT("Storage is read-only"); }
		return false;
	}

	FString JsonStr;
	if (!FJsonObjectConverter::UStructToJsonObjectString(QuestProgress, JsonStr, 0, 0, 0, nullptr, false) || JsonStr.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Failed to serialize per-player quest progress"); }
		return false;
	}

	const FTCHARToUTF8 Utf8(*JsonStr);
	TArray<uint8> Payload;
	Payload.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	TArray<uint8> Envelope;
	OutpostSaveStorage::WrapPayload(UOutpostSaveGame::CurrentSchemaVersion, Payload, Envelope);

	FString WriteErr;
	if (!OutpostSaveStorage::WriteFileAtomicWithBackup(FilePath, Envelope, &WriteErr, true))
	{
		bStorageReadOnly = true;
		StorageWarning = OutpostHudLayout::GetLocalizedText(
			TEXT("SaveReadOnlyNotice"),
			TEXT("Save folder is read-only; playing offline without saving."));
		if (OutError) { *OutError = WriteErr; }
		return false;
	}
	return true;
}

bool UOutpostSaveSubsystem::LoadServerPlayerQuestProgress(
	const FString& PlayerIdentity,
	FOutpostQuestProgressSave& OutQuestProgress,
	bool& bOutFileExistedButCorrupt,
	FString* OutError)
{
	OutQuestProgress = FOutpostQuestProgressSave();
	bOutFileExistedButCorrupt = false;
	const FString FilePath = GetServerPlayerQuestFilePath(PlayerIdentity);
	if (FilePath.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Invalid player identity"); }
		return false;
	}

	IFileManager& FM = IFileManager::Get();
	const bool bAnyFileExists = FM.FileExists(*FilePath) || FM.FileExists(*(FilePath + TEXT(".bak")));
	uint32 SchemaVersion = 0;
	TArray<uint8> RawPayload;
	bool bRecovered = false;
	FString ReadErr;
	if (!OutpostSaveStorage::ReadVerifiedFileWithBackup(FilePath, SchemaVersion, RawPayload, bRecovered, &ReadErr))
	{
		bOutFileExistedButCorrupt = bAnyFileExists;
		if (OutError) { *OutError = ReadErr; }
		return false;
	}

	const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(RawPayload.GetData()), RawPayload.Num());
	const FString JsonStr(Conv.Length(), Conv.Get());
	if (JsonStr.IsEmpty() || !FJsonObjectConverter::JsonObjectStringToUStruct(JsonStr, &OutQuestProgress, 0, 0))
	{
		bOutFileExistedButCorrupt = true;
		if (OutError) { *OutError = TEXT("Corrupt per-player quest progress JSON"); }
		return false;
	}

	if (bRecovered)
	{
		TArray<uint8> RepairedEnvelope;
		OutpostSaveStorage::WrapPayload(SchemaVersion, RawPayload, RepairedEnvelope);
		OutpostSaveStorage::WriteFileAtomicWithBackup(FilePath, RepairedEnvelope, nullptr, false);
	}
	return true;
}

bool UOutpostSaveSubsystem::QuarantineCorruptFile(const FString& FilePath, FString* OutQuarantinePath) const
{
	if (FilePath.IsEmpty() || bSimulateReadOnlyForTests)
	{
		return false;
	}
	IFileManager& FM = IFileManager::Get();
	const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"));
	bool bMovedAny = false;
	if (FM.FileExists(*FilePath))
	{
		const FString QuarantinePath = FString::Printf(TEXT("%s.corrupt.%s"), *FilePath, *Stamp);
		if (FM.Move(*QuarantinePath, *FilePath, true, true, false, false))
		{
			bMovedAny = true;
			if (OutQuarantinePath)
			{
				*OutQuarantinePath = QuarantinePath;
			}
		}
	}
	// KO1-N10: Quarantine any accompanying corrupt .bak file as well so stale corrupt backups never linger on disk.
	const FString BackupPath = FilePath + TEXT(".bak");
	if (FM.FileExists(*BackupPath))
	{
		const FString BackupQuarantinePath = FString::Printf(TEXT("%s.corrupt.%s"), *BackupPath, *Stamp);
		if (FM.Move(*BackupQuarantinePath, *BackupPath, true, true, false, false))
		{
			bMovedAny = true;
			if (OutQuarantinePath && OutQuarantinePath->IsEmpty())
			{
				*OutQuarantinePath = BackupQuarantinePath;
			}
		}
	}
	return bMovedAny;
}
