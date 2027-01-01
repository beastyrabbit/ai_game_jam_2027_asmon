#include "OutpostDialog.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<FString> CVarDialogLang(
	TEXT("outpost.DialogLang"),
	FString(),
	TEXT("Optional subtitle language override (en or de). Empty uses active Unreal culture"));

namespace
{
	const FString DialogLocalizationNamespace = TEXT("Outpost.Dialog");

	void CmdDialog(const TArray<FString>& Args, UWorld* World)
	{
		UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
		if (!Dialog)
		{
			return;
		}
		if (Args.IsEmpty())
		{
			FOutpostDialogActiveSubtitle Sub;
			if (Dialog->GetCurrentSubtitle(Sub))
			{
				UE_LOG(LogTemp, Display, TEXT("outpost.Dialog: active [%s] %s (%.1fs left, queue=%d)"),
					*Sub.LineId.ToString(), *Dialog->GetActiveSubtitleFormatted(), Sub.RemainingSeconds, Dialog->GetQueuedLineCount());
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("outpost.Dialog: idle (usage: outpost.Dialog <trigger_or_line_id>)"));
			}
			return;
		}
		const int32 Accepted = Dialog->TriggerDialog(Args[0]);
		UE_LOG(LogTemp, Display, TEXT("outpost.Dialog: triggered '%s' -> %d line(s) queued"), *Args[0], Accepted);
	}

	void CmdDialogSkip(const TArray<FString>& Args, UWorld* World)
	{
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
		{
			Dialog->SkipCurrentLine();
			UE_LOG(LogTemp, Display, TEXT("outpost.DialogSkip: skipped current line"));
		}
	}

	void CmdDialogList(const TArray<FString>& Args, UWorld* World)
	{
		const UOutpostDialogData* Data = UOutpostDialogData::Find(World);
		if (!Data || !Data->IsLoaded())
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.DialogList: dialog.json not loaded"));
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("outpost.DialogList: %d lines loaded"), Data->Lines().Num());
		for (const FOutpostDialogLineDef& Line : Data->Lines())
		{
			UE_LOG(LogTemp, Display, TEXT("  [%s] (%s, prio=%d, trigger=%s) %s: %s"),
				*Line.Id.ToString(), *Line.Part, Line.Priority, *Line.Trigger, *Line.Speaker, *Line.TextEn);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandDialog(
		TEXT("outpost.Dialog"),
		TEXT("Triggers a dialog trigger tag or line id: outpost.Dialog <trigger_or_line_id>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdDialog));

	FAutoConsoleCommandWithWorldAndArgs CommandDialogSkip(
		TEXT("outpost.DialogSkip"),
		TEXT("Skips the currently playing dialog subtitle line"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdDialogSkip));

	FAutoConsoleCommandWithWorldAndArgs CommandDialogList(
		TEXT("outpost.DialogList"),
		TEXT("Lists all dialog lines loaded from Content/Data/dialog.json"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdDialogList));
}

bool OutpostDialogRules::ParseDialogFile(const FString& FilePath, FOutpostDialogFile& OutFile, FString* OutError)
{
	OutFile = FOutpostDialogFile();
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Cannot read dialog file: %s"), *FilePath);
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) *OutError = FString::Printf(TEXT("Invalid JSON in dialog file: %s"), *FilePath);
		return false;
	}

	double NumberVal = 0.0;
	if (Root->TryGetNumberField(TEXT("version"), NumberVal)) OutFile.Version = FMath::RoundToInt(NumberVal);
	if (Root->TryGetNumberField(TEXT("wordsPerSecond"), NumberVal) && NumberVal > 0.1) OutFile.WordsPerSecond = static_cast<float>(NumberVal);
	if (Root->TryGetNumberField(TEXT("minDurationSeconds"), NumberVal) && NumberVal > 0.1) OutFile.MinDurationSeconds = static_cast<float>(NumberVal);
	if (Root->TryGetNumberField(TEXT("maxDurationSeconds"), NumberVal) && NumberVal >= OutFile.MinDurationSeconds) OutFile.MaxDurationSeconds = static_cast<float>(NumberVal);
	if (Root->TryGetNumberField(TEXT("calloutGlobalCooldownSeconds"), NumberVal) && NumberVal >= 0.0) OutFile.CalloutGlobalCooldownSeconds = static_cast<float>(NumberVal);

	const TArray<TSharedPtr<FJsonValue>>* LinesArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("lines"), LinesArr) || !LinesArr || LinesArr->IsEmpty())
	{
		if (OutError) *OutError = TEXT("dialog.json missing or empty 'lines' array");
		return false;
	}

	OutFile.Lines.Reserve(LinesArr->Num());
	TSet<FName> SeenIds;
	for (int32 i = 0; i < LinesArr->Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!(*LinesArr)[i].IsValid() || !(*LinesArr)[i]->TryGetObject(Obj) || !Obj || !Obj->IsValid())
		{
			if (OutError) *OutError = FString::Printf(TEXT("dialog.json lines[%d] is not an object"), i);
			return false;
		}

		FOutpostDialogLineDef Def;
		FString IdStr;
		if (!(*Obj)->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty()
			|| !(*Obj)->TryGetStringField(TEXT("speaker"), Def.Speaker) || Def.Speaker.IsEmpty()
			|| !(*Obj)->TryGetStringField(TEXT("textEn"), Def.TextEn) || Def.TextEn.IsEmpty()
			|| !(*Obj)->TryGetStringField(TEXT("textDe"), Def.TextDe) || Def.TextDe.IsEmpty()
			|| !(*Obj)->TryGetStringField(TEXT("trigger"), Def.Trigger) || Def.Trigger.IsEmpty())
		{
			if (OutError) *OutError = FString::Printf(TEXT("dialog.json lines[%d] missing required string fields"), i);
			return false;
		}

		Def.Id = FName(*IdStr);
		if (SeenIds.Contains(Def.Id))
		{
			if (OutError) *OutError = FString::Printf(TEXT("dialog.json duplicate line id '%s'"), *IdStr);
			return false;
		}
		SeenIds.Add(Def.Id);

		(*Obj)->TryGetStringField(TEXT("part"), Def.Part);
		(*Obj)->TryGetStringField(TEXT("deStatus"), Def.DeStatus);
		if ((*Obj)->TryGetNumberField(TEXT("sequenceOrder"), NumberVal)) Def.SequenceOrder = FMath::RoundToInt(NumberVal);
		if ((*Obj)->TryGetNumberField(TEXT("priority"), NumberVal)) Def.Priority = FMath::RoundToInt(NumberVal);
		if ((*Obj)->TryGetNumberField(TEXT("cooldownSeconds"), NumberVal)) Def.CooldownSeconds = FMath::Max(0.f, static_cast<float>(NumberVal));
		(*Obj)->TryGetBoolField(TEXT("radio"), Def.bRadio);
		(*Obj)->TryGetBoolField(TEXT("callout"), Def.bCallout);
		if (!(*Obj)->TryGetStringField(TEXT("sound"), Def.Sound) || Def.Sound.IsEmpty())
		{
			Def.Sound = FString::Printf(TEXT("Dialog/%s"), *IdStr);
		}

		OutFile.Lines.Add(MoveTemp(Def));
	}

	return true;
}

float OutpostDialogRules::ComputeTextDurationSeconds(const FString& Text, float WordsPerSecond, float MinSeconds, float MaxSeconds)
{
	int32 WordCount = 0;
	bool bInWord = false;
	for (TCHAR Ch : Text)
	{
		if (FChar::IsWhitespace(Ch))
		{
			bInWord = false;
		}
		else if (!bInWord)
		{
			bInWord = true;
			WordCount++;
		}
	}
	const float SafeWps = FMath::Max(0.5f, WordsPerSecond);
	const float RawSeconds = 0.7f + static_cast<float>(WordCount) / SafeWps;
	return FMath::Clamp(RawSeconds, FMath::Max(0.5f, MinSeconds), FMath::Max(MinSeconds, MaxSeconds));
}

bool OutpostDialogRules::TryReadWavDurationSeconds(const FString& FullPath, float& OutSeconds)
{
	OutSeconds = 0.f;
	if (FullPath.IsEmpty() || !IFileManager::Get().FileExists(*FullPath))
	{
		return false;
	}
	TArray<uint8> Bytes;
	constexpr int32 HeaderSize = 44;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath) || Bytes.Num() <= HeaderSize)
	{
		return false;
	}
	if (Bytes[0] != 'R' || Bytes[1] != 'I' || Bytes[2] != 'F' || Bytes[3] != 'F'
		|| Bytes[8] != 'W' || Bytes[9] != 'A' || Bytes[10] != 'V' || Bytes[11] != 'E')
	{
		return false;
	}
	uint16 Channels = 1;
	uint32 SampleRate = 0;
	uint32 ByteRate = 0;
	uint16 BitsPerSample = 16;
	FMemory::Memcpy(&Channels, Bytes.GetData() + 22, sizeof(uint16));
	FMemory::Memcpy(&SampleRate, Bytes.GetData() + 24, sizeof(uint32));
	FMemory::Memcpy(&ByteRate, Bytes.GetData() + 28, sizeof(uint32));
	FMemory::Memcpy(&BitsPerSample, Bytes.GetData() + 34, sizeof(uint16));

	const uint32 EffectiveByteRate = ByteRate > 0
		? ByteRate
		: (SampleRate * static_cast<uint32>(FMath::Max<uint16>(1, Channels)) * static_cast<uint32>(FMath::Max<uint16>(8, BitsPerSample) / 8));
	if (EffectiveByteRate == 0)
	{
		return false;
	}
	const int32 DataBytes = Bytes.Num() - HeaderSize;
	OutSeconds = FMath::Max(0.25f, static_cast<float>(DataBytes) / static_cast<float>(EffectiveByteRate));
	return true;
}

FString OutpostDialogRules::SelectLocalizedText(const FString& TextEn, const FString& TextDe, const FString& CultureCode)
{
	if (!TextDe.IsEmpty() && CultureCode.StartsWith(TEXT("de"), ESearchCase::IgnoreCase))
	{
		return TextDe;
	}
	return TextEn;
}

bool OutpostDialogRules::CanAcceptLine(
	const FOutpostDialogLineDef& Candidate,
	bool bHasActiveLine,
	int32 ActivePriority,
	bool bActiveIsCallout,
	double NowSeconds,
	double LastCalloutTimeSeconds,
	double GlobalCalloutCooldownSeconds,
	double LastSameLineTimeSeconds)
{
	if (Candidate.CooldownSeconds > 0.f && LastSameLineTimeSeconds >= 0.0
		&& (NowSeconds - LastSameLineTimeSeconds) < static_cast<double>(Candidate.CooldownSeconds))
	{
		return false;
	}
	if (Candidate.bCallout)
	{
		// Callouts never interrupt or run alongside quest lines and observe the global 60s minimum spacing.
		if (bHasActiveLine && !bActiveIsCallout)
		{
			return false;
		}
		if (LastCalloutTimeSeconds >= 0.0
			&& (NowSeconds - LastCalloutTimeSeconds) < GlobalCalloutCooldownSeconds)
		{
			return false;
		}
	}
	if (bHasActiveLine && Candidate.Priority < ActivePriority && Candidate.bCallout)
	{
		return false;
	}
	return true;
}

void UOutpostDialogData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("dialog.json");
	FString Error;
	bLoaded = OutpostDialogRules::ParseDialogFile(Path, DialogFile, &Error);
	if (!bLoaded)
	{
		UE_LOG(LogTemp, Error, TEXT("outpost: failed to load dialog.json: %s"), *Error);
		return;
	}

	IdToIndex.Reset();
	TriggerToIndices.Reset();
	for (int32 i = 0; i < DialogFile.Lines.Num(); ++i)
	{
		const FOutpostDialogLineDef& Line = DialogFile.Lines[i];
		IdToIndex.Add(Line.Id, i);
		TriggerToIndices.FindOrAdd(FName(*Line.Trigger)).Add(i);
	}
	for (TPair<FName, TArray<int32>>& Pair : TriggerToIndices)
	{
		Pair.Value.Sort([this](int32 A, int32 B)
		{
			return DialogFile.Lines[A].SequenceOrder < DialogFile.Lines[B].SequenceOrder;
		});
	}

	RegisterTagsAndLocalization();
	UE_LOG(LogTemp, Display, TEXT("outpost: loaded dialog.json (%d lines, %d triggers)"),
		DialogFile.Lines.Num(), TriggerToIndices.Num());
}

void UOutpostDialogData::RegisterTagsAndLocalization()
{
	UGameplayTagsManager& TagManager = UGameplayTagsManager::Get();
	TArray<FPolyglotTextData> PolyglotEntries;
	PolyglotEntries.Reserve(DialogFile.Lines.Num());

	for (FOutpostDialogLineDef& Line : DialogFile.Lines)
	{
		if (!Line.Trigger.IsEmpty())
		{
			Line.TriggerTag = TagManager.AddNativeGameplayTag(FName(*Line.Trigger), TEXT("Outpost dialog trigger"));
		}

		FPolyglotTextData Entry(
			ELocalizedTextSourceCategory::Game,
			DialogLocalizationNamespace,
			Line.Id.ToString(),
			Line.TextEn,
			TEXT("en"));
		if (!Line.TextDe.IsEmpty())
		{
			Entry.AddLocalizedString(TEXT("de"), Line.TextDe);
		}
		PolyglotEntries.Add(MoveTemp(Entry));
	}

	if (!PolyglotEntries.IsEmpty())
	{
		FTextLocalizationManager::Get().RegisterPolyglotTextData(PolyglotEntries, true);
	}
}

const UOutpostDialogData* UOutpostDialogData::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostDialogData>() : nullptr;
}

const UOutpostDialogData& UOutpostDialogData::Get(const UObject* WorldContext)
{
	const UOutpostDialogData* Data = Find(WorldContext);
	checkf(Data != nullptr, TEXT("UOutpostDialogData::Get requires a valid WorldContext"));
	return *Data;
}

const FOutpostDialogLineDef* UOutpostDialogData::FindLineById(FName LineId) const
{
	if (const int32* Index = IdToIndex.Find(LineId))
	{
		return &DialogFile.Lines[*Index];
	}
	return nullptr;
}

void UOutpostDialogData::FindLinesByTrigger(const FString& TriggerOrLineId, TArray<const FOutpostDialogLineDef*>& OutLines) const
{
	OutLines.Reset();
	if (TriggerOrLineId.IsEmpty())
	{
		return;
	}
	const FName Key(*TriggerOrLineId);
	if (const TArray<int32>* Indices = TriggerToIndices.Find(Key))
	{
		for (int32 Idx : *Indices)
		{
			OutLines.Add(&DialogFile.Lines[Idx]);
		}
		return;
	}
	if (const FOutpostDialogLineDef* Single = FindLineById(Key))
	{
		OutLines.Add(Single);
	}
}

void UOutpostDialogData::FindLinesByTag(const FGameplayTag& TriggerTag, TArray<const FOutpostDialogLineDef*>& OutLines) const
{
	OutLines.Reset();
	if (!TriggerTag.IsValid())
	{
		return;
	}
	FindLinesByTrigger(TriggerTag.GetTagName().ToString(), OutLines);
}

FText UOutpostDialogData::GetLocalizedSubtitleText(FName LineId) const
{
	const FOutpostDialogLineDef* Line = FindLineById(LineId);
	if (!Line)
	{
		return FText::GetEmpty();
	}
	FText Found;
	if (FText::FindTextInLiveTable_Advanced(FTextKey(DialogLocalizationNamespace), FTextKey(LineId.ToString()), Found))
	{
		return Found;
	}
	return FText::FromString(OutpostDialogRules::SelectLocalizedText(Line->TextEn, Line->TextDe, UOutpostDialogSubsystem::GetActiveLanguageCode()));
}

void UOutpostDialogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetDialogState();
}

void UOutpostDialogSubsystem::Deinitialize()
{
	ResetDialogState();
	Super::Deinitialize();
}

TStatId UOutpostDialogSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostDialogSubsystem, STATGROUP_Tickables);
}

UOutpostDialogSubsystem* UOutpostDialogSubsystem::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOutpostDialogSubsystem>() : nullptr;
}

double UOutpostDialogSubsystem::NowSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

FString UOutpostDialogSubsystem::GetActiveLanguageCode()
{
	const FString Override = CVarDialogLang.GetValueOnGameThread();
	if (!Override.IsEmpty())
	{
		return Override;
	}
	const FCultureRef Culture = FInternationalization::Get().GetCurrentLanguage();
	return Culture->GetTwoLetterISOLanguageName();
}

int32 UOutpostDialogSubsystem::TriggerDialogByTag(const FGameplayTag& TriggerTag, bool bRadioOverride)
{
	if (!TriggerTag.IsValid())
	{
		return 0;
	}
	return TriggerDialog(TriggerTag.GetTagName().ToString(), bRadioOverride);
}

int32 UOutpostDialogSubsystem::TriggerDialog(const FString& TriggerOrLineId, bool bRadioOverride)
{
	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return 0;
	}

	TArray<const FOutpostDialogLineDef*> Lines;
	Data->FindLinesByTrigger(TriggerOrLineId, Lines);
	if (Lines.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost.Dialog: unknown trigger or line id '%s'"), *TriggerOrLineId);
		return 0;
	}

	const double Now = NowSeconds();
	const double GlobalCalloutCooldown = static_cast<double>(Data->File().CalloutGlobalCooldownSeconds);

	// Check acceptance against the first line in the sequence (so multi-line quest dialogues stay atomic).
	const FOutpostDialogLineDef& First = *Lines[0];
	const double* LastFirstTimePtr = LastPlayedTimeByLine.Find(First.Id);
	const double LastFirstTime = LastFirstTimePtr ? *LastFirstTimePtr : -1000.0;

	if (!OutpostDialogRules::CanAcceptLine(
		First,
		ActiveSubtitle.IsActive(),
		ActiveSubtitle.Priority,
		ActiveSubtitle.bCallout,
		Now,
		LastCalloutTime,
		GlobalCalloutCooldown,
		LastFirstTime))
	{
		return 0;
	}

	// Higher-priority story/boss lines preempt an active callout immediately without stalling gameplay.
	const bool bPreemptActive = ActiveSubtitle.IsActive()
		&& ActiveSubtitle.bCallout
		&& !First.bCallout
		&& First.Priority > ActiveSubtitle.Priority;

	if (bPreemptActive)
	{
		ActiveSubtitle = FOutpostDialogActiveSubtitle();
		PendingQueue.RemoveAll([](const FQueuedLine& Q) { return Q.Line.bCallout; });
	}

	int32 Accepted = 0;
	for (const FOutpostDialogLineDef* Line : Lines)
	{
		if (!Line)
		{
			continue;
		}
		if (!ActiveSubtitle.IsActive() && PendingQueue.IsEmpty())
		{
			StartLine(*Line, bRadioOverride, true);
		}
		else
		{
			PendingQueue.Add({ *Line, bRadioOverride });
		}
		Accepted++;
	}
	return Accepted;
}

int32 UOutpostDialogSubsystem::TriggerDialogForPlayer(const FString& PlayerKey, const FString& TriggerOrLineId, bool bRadioOverride)
{
	if (PlayerKey.IsEmpty())
	{
		return TriggerDialog(TriggerOrLineId, bRadioOverride);
	}
	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return 0;
	}
	TArray<const FOutpostDialogLineDef*> Lines;
	Data->FindLinesByTrigger(TriggerOrLineId, Lines);
	if (Lines.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost.Dialog: unknown trigger or line id '%s'"), *TriggerOrLineId);
		return 0;
	}

	const FOutpostDialogLineDef& First = *Lines[0];
	// Combat callouts stay shared across players, unless this player is currently in a quest line.
	if (First.bCallout)
	{
		if (const FPlayerDialogChannel* Existing = PlayerChannels.Find(PlayerKey); Existing && Existing->ActiveSubtitle.IsActive() && !Existing->ActiveSubtitle.bCallout)
		{
			return 0;
		}
		return TriggerDialog(TriggerOrLineId, bRadioOverride);
	}

	FPlayerDialogChannel& Channel = PlayerChannels.FindOrAdd(PlayerKey);
	const double Now = NowSeconds();
	const double GlobalCalloutCooldown = static_cast<double>(Data->File().CalloutGlobalCooldownSeconds);
	const double* LastFirstPtr = Channel.LastPlayedTimeByLine.Find(First.Id);
	const double LastFirstTime = LastFirstPtr ? *LastFirstPtr : -1000.0;

	if (!OutpostDialogRules::CanAcceptLine(
		First,
		Channel.ActiveSubtitle.IsActive(),
		Channel.ActiveSubtitle.Priority,
		Channel.ActiveSubtitle.bCallout,
		Now,
		LastCalloutTime,
		GlobalCalloutCooldown,
		LastFirstTime))
	{
		return 0;
	}

	int32 Accepted = 0;
	for (const FOutpostDialogLineDef* Line : Lines)
	{
		if (!Line)
		{
			continue;
		}
		if (!Channel.ActiveSubtitle.IsActive() && Channel.PendingQueue.IsEmpty())
		{
			StartLineForPlayer(PlayerKey, Channel, *Line, bRadioOverride);
		}
		else
		{
			Channel.PendingQueue.Add({ *Line, bRadioOverride });
		}
		Accepted++;
	}
	return Accepted;
}

void UOutpostDialogSubsystem::StartLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bRadioOverride)
{
	float DurationSeconds = 2.f;
	bool bHasAudio = false;
	PlayLineAudioAndComputeDuration(Line, DurationSeconds, bHasAudio);

	const double Now = NowSeconds();
	Channel.LastPlayedTimeByLine.Add(Line.Id, Now);

	Channel.ActiveSubtitle.LineId = Line.Id;
	Channel.ActiveSubtitle.Speaker = Line.Speaker;
	Channel.ActiveSubtitle.TextEn = Line.TextEn;
	Channel.ActiveSubtitle.TextDe = Line.TextDe;
	Channel.ActiveSubtitle.Priority = Line.Priority;
	Channel.ActiveSubtitle.bRadio = Line.bRadio || bRadioOverride;
	Channel.ActiveSubtitle.bCallout = Line.bCallout;
	Channel.ActiveSubtitle.bHasAudio = bHasAudio;
	Channel.ActiveSubtitle.DurationSeconds = DurationSeconds;
	Channel.ActiveSubtitle.RemainingSeconds = DurationSeconds;
	Channel.ActiveSubtitle.Serial = NextSerial++;

	Channel.PlayedHistory.Add(Line.Id);
	PlayedHistory.Add(Line.Id);

	UE_LOG(LogTemp, Display, TEXT("outpost.Dialog [%s][%s] %s%s: %s (%.1fs%s)"),
		*PlayerKey,
		*Line.Id.ToString(),
		*Line.Speaker,
		Channel.ActiveSubtitle.bRadio ? TEXT(" [Radio]") : TEXT(""),
		*Line.TextEn,
		DurationSeconds,
		bHasAudio ? TEXT(", audio") : TEXT(", text-timed"));

	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->BroadcastDialogLineForPlayer(PlayerKey, Channel.ActiveSubtitle);
	}
}

void UOutpostDialogSubsystem::SkipCurrentLineForPlayer(const FString& PlayerKey)
{
	if (PlayerKey.IsEmpty())
	{
		SkipCurrentLine();
		return;
	}
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel || !Channel->ActiveSubtitle.IsActive())
	{
		return;
	}
	const FName FinishedId = Channel->ActiveSubtitle.LineId;
	Channel->ActiveSubtitle.RemainingSeconds = 0.f;
	Channel->ActiveSubtitle.LineId = NAME_None;
	if (!FinishedId.IsNone())
	{
		Channel->FinishedHistory.Add(FinishedId);
		FinishedHistory.Add(FinishedId);
		PlayerLineFinishedEvent.Broadcast(PlayerKey, FinishedId, true);
		LineFinishedEvent.Broadcast(FinishedId, true);
	}
	if (!Channel->PendingQueue.IsEmpty())
	{
		const FQueuedLine Next = Channel->PendingQueue[0];
		Channel->PendingQueue.RemoveAt(0);
		StartLineForPlayer(PlayerKey, *Channel, Next.Line, Next.bRadioOverride);
	}
	else if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->BroadcastDialogLineForPlayer(PlayerKey, Channel->ActiveSubtitle);
	}
}

bool UOutpostDialogSubsystem::HasLineFinishedForPlayer(const FString& PlayerKey, FName LineId) const
{
	if (LineId.IsNone())
	{
		return false;
	}
	if (const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey))
	{
		return Channel->FinishedHistory.Contains(LineId);
	}
	return false;
}

bool UOutpostDialogSubsystem::GetCurrentSubtitleForPlayer(const FString& PlayerKey, FOutpostDialogActiveSubtitle& OutSubtitle) const
{
	if (const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey); Channel && Channel->ActiveSubtitle.IsActive())
	{
		OutSubtitle = Channel->ActiveSubtitle;
		return true;
	}
	// Fall back to shared combat callout / default channel when no personal quest line is playing.
	return GetCurrentSubtitle(OutSubtitle);
}

void UOutpostDialogSubsystem::GetPendingQueueForPlayer(const FString& PlayerKey, TArray<FOutpostDialogLineDef>& OutQueue) const
{
	OutQueue.Reset();
	if (const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey))
	{
		OutQueue.Reserve(Channel->PendingQueue.Num());
		for (const FQueuedLine& Q : Channel->PendingQueue)
		{
			OutQueue.Add(Q.Line);
		}
	}
}

void UOutpostDialogSubsystem::SetPlayerConversationPaused(const FString& PlayerKey, bool bPaused)
{
	if (FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey))
	{
		Channel->bPausedByConversation = bPaused;
	}
}

void UOutpostDialogSubsystem::PlayLineAudioAndComputeDuration(const FOutpostDialogLineDef& Line, float& OutDurationSeconds, bool& bOutHasAudio) const
{
	bOutHasAudio = false;
	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	const float Wps = Data ? Data->File().WordsPerSecond : 2.6f;
	const float MinSec = Data ? Data->File().MinDurationSeconds : 1.6f;
	const float MaxSec = Data ? Data->File().MaxDurationSeconds : 9.0f;

	const FString WavPath = FPaths::ProjectContentDir() / TEXT("Sounds") / (Line.Sound + TEXT(".wav"));
	float WavDuration = 0.f;
	if (OutpostDialogRules::TryReadWavDurationSeconds(WavPath, WavDuration))
	{
		bOutHasAudio = true;
		OutDurationSeconds = FMath::Max(MinSec, WavDuration);
		if (GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer)
		{
			UOutpostAudio::Play(this, Line.Sound, nullptr, 0.9f, 0.f);
		}
		return;
	}

	const FString ActiveText = OutpostDialogRules::SelectLocalizedText(Line.TextEn, Line.TextDe, GetActiveLanguageCode());
	OutDurationSeconds = OutpostDialogRules::ComputeTextDurationSeconds(ActiveText, Wps, MinSec, MaxSec);
}

void UOutpostDialogSubsystem::StartLine(const FOutpostDialogLineDef& Line, bool bRadioOverride, bool bBroadcastToQuestState)
{
	float DurationSeconds = 2.f;
	bool bHasAudio = false;
	PlayLineAudioAndComputeDuration(Line, DurationSeconds, bHasAudio);

	const double Now = NowSeconds();
	LastPlayedTimeByLine.Add(Line.Id, Now);
	if (Line.bCallout)
	{
		LastCalloutTime = Now;
	}

	ActiveSubtitle.LineId = Line.Id;
	ActiveSubtitle.Speaker = Line.Speaker;
	ActiveSubtitle.TextEn = Line.TextEn;
	ActiveSubtitle.TextDe = Line.TextDe;
	ActiveSubtitle.Priority = Line.Priority;
	ActiveSubtitle.bRadio = Line.bRadio || bRadioOverride;
	ActiveSubtitle.bCallout = Line.bCallout;
	ActiveSubtitle.bHasAudio = bHasAudio;
	ActiveSubtitle.DurationSeconds = DurationSeconds;
	ActiveSubtitle.RemainingSeconds = DurationSeconds;
	ActiveSubtitle.Serial = NextSerial++;

	PlayedHistory.Add(Line.Id);

	UE_LOG(LogTemp, Display, TEXT("outpost.Dialog [%s] %s%s: %s (%.1fs%s)"),
		*Line.Id.ToString(),
		*Line.Speaker,
		ActiveSubtitle.bRadio ? TEXT(" [Radio]") : TEXT(""),
		*Line.TextEn,
		DurationSeconds,
		bHasAudio ? TEXT(", audio") : TEXT(", text-timed"));

	if (bBroadcastToQuestState)
	{
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->BroadcastDialogLine(ActiveSubtitle);
		}
	}
}

void UOutpostDialogSubsystem::ApplyReplicatedDialog(
	FName LineId,
	const FString& Speaker,
	const FString& TextEn,
	const FString& TextDe,
	int32 Priority,
	bool bRadio,
	float DurationSeconds,
	double ServerEndTimeSeconds,
	uint32 Serial)
{
	if (LineId.IsNone() || Serial == 0 || Serial == LastAppliedReplicatedSerial)
	{
		return;
	}
	LastAppliedReplicatedSerial = Serial;

	// Discard expired broadcasts so late joiners never replay old lines.
	double EffectiveDuration = static_cast<double>(DurationSeconds);
	if (ServerEndTimeSeconds > 0.0)
	{
		const UWorld* World = GetWorld();
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		const double ServerNow = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
		const double Remaining = ServerEndTimeSeconds - ServerNow;
		if (Remaining <= 0.15)
		{
			return;
		}
		EffectiveDuration = FMath::Min(EffectiveDuration, Remaining);
	}

	// Deduplicate if the server already started this exact line locally; otherwise show for clients and late-joiner tests.
	if (ActiveSubtitle.IsActive() && ActiveSubtitle.LineId == LineId && ActiveSubtitle.Serial == Serial)
	{
		return;
	}

	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	bool bHasAudio = false;
	if (const FOutpostDialogLineDef* Def = Data ? Data->FindLineById(LineId) : nullptr)
	{
		float LocalDur = static_cast<float>(EffectiveDuration);
		PlayLineAudioAndComputeDuration(*Def, LocalDur, bHasAudio);
		if (bHasAudio && ServerEndTimeSeconds <= 0.0)
		{
			EffectiveDuration = LocalDur;
		}
	}

	ActiveSubtitle.LineId = LineId;
	ActiveSubtitle.Speaker = Speaker;
	ActiveSubtitle.TextEn = TextEn;
	ActiveSubtitle.TextDe = TextDe;
	ActiveSubtitle.Priority = Priority;
	ActiveSubtitle.bRadio = bRadio;
	ActiveSubtitle.bCallout = Priority <= 25;
	ActiveSubtitle.bHasAudio = bHasAudio;
	ActiveSubtitle.DurationSeconds = FMath::Max(0.25f, static_cast<float>(EffectiveDuration));
	ActiveSubtitle.RemainingSeconds = ActiveSubtitle.DurationSeconds;
	ActiveSubtitle.Serial = Serial;
	PlayedHistory.Add(LineId);
}

void UOutpostDialogSubsystem::ClearReplicatedPersonalDialog()
{
	if (ActiveSubtitle.IsActive() && !ActiveSubtitle.bCallout)
	{
		ActiveSubtitle = FOutpostDialogActiveSubtitle();
	}
}

void UOutpostDialogSubsystem::SkipCurrentLine()
{
	if (!ActiveSubtitle.IsActive())
	{
		return;
	}
	const FName FinishedId = ActiveSubtitle.LineId;
	ActiveSubtitle.RemainingSeconds = 0.f;
	ActiveSubtitle.LineId = NAME_None;
	if (!FinishedId.IsNone())
	{
		FinishedHistory.Add(FinishedId);
		LineFinishedEvent.Broadcast(FinishedId, true);
	}
	if (!PendingQueue.IsEmpty())
	{
		const FQueuedLine Next = PendingQueue[0];
		PendingQueue.RemoveAt(0);
		StartLine(Next.Line, Next.bRadioOverride, true);
	}
}

void UOutpostDialogSubsystem::ResetDialogState()
{
	ActiveSubtitle = FOutpostDialogActiveSubtitle();
	PendingQueue.Reset();
	LastPlayedTimeByLine.Reset();
	PlayerChannels.Reset();
	LastCalloutTime = -1000.0;
	LastAppliedReplicatedSerial = 0;
	PlayedHistory.Reset();
	FinishedHistory.Reset();
}

bool UOutpostDialogSubsystem::GetCurrentSubtitle(FOutpostDialogActiveSubtitle& OutSubtitle) const
{
	// On local-player worlds (solo, listen-server host, client), prefer strictly THIS local player's personal
	// dialog channel and never leak another player's personal quest dialog into the local HUD.
	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* LocalPC = World->GetFirstPlayerController(); LocalPC && LocalPC->IsLocalController())
		{
			const FString LocalKey = UOutpostQuestSubsystem::ResolvePlayerKey(LocalPC);
			if (!LocalKey.IsEmpty())
			{
				if (const FPlayerDialogChannel* LocalChan = PlayerChannels.Find(LocalKey); LocalChan && LocalChan->ActiveSubtitle.IsActive())
				{
					OutSubtitle = LocalChan->ActiveSubtitle;
					return true;
				}
			}
			if (ActiveSubtitle.IsActive())
			{
				OutSubtitle = ActiveSubtitle;
				return true;
			}
			return false;
		}
	}
	if (ActiveSubtitle.IsActive())
	{
		OutSubtitle = ActiveSubtitle;
		return true;
	}
	// Headless single-channel tests without a local PlayerController: fall back only when unambiguous.
	if (PlayerChannels.Num() == 1)
	{
		for (const TPair<FString, FPlayerDialogChannel>& Pair : PlayerChannels)
		{
			if (Pair.Value.ActiveSubtitle.IsActive())
			{
				OutSubtitle = Pair.Value.ActiveSubtitle;
				return true;
			}
		}
	}
	return false;
}

FString UOutpostDialogSubsystem::GetActiveSubtitleFormatted() const
{
	FOutpostDialogActiveSubtitle Cur;
	if (!GetCurrentSubtitle(Cur))
	{
		return FString();
	}
	const FString Text = OutpostDialogRules::SelectLocalizedText(Cur.TextEn, Cur.TextDe, GetActiveLanguageCode());
	return FString::Printf(TEXT("%s%s: %s"),
		*Cur.Speaker,
		Cur.bRadio ? TEXT(" (Radio)") : TEXT(""),
		*Text);
}

void UOutpostDialogSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// In solo play, pause all dialog timers and queues while the Main Menu is open (servers keep running).
	if (const UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Standalone)
	{
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World); Menu && Menu->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			return;
		}
	}
	const float Dt = FMath::Max(0.f, DeltaTime);

	if (ActiveSubtitle.IsActive())
	{
		ActiveSubtitle.RemainingSeconds = FMath::Max(0.f, ActiveSubtitle.RemainingSeconds - Dt);
		if (ActiveSubtitle.RemainingSeconds <= 0.f)
		{
			const FName FinishedId = ActiveSubtitle.LineId;
			ActiveSubtitle.LineId = NAME_None;
			if (!FinishedId.IsNone())
			{
				FinishedHistory.Add(FinishedId);
				LineFinishedEvent.Broadcast(FinishedId, false);
			}
			if (!PendingQueue.IsEmpty())
			{
				const FQueuedLine Next = PendingQueue[0];
				PendingQueue.RemoveAt(0);
				StartLine(Next.Line, Next.bRadioOverride, true);
			}
		}
	}

	// Tick every per-player quest dialog channel independently (collect keys first to stay safe against callback mutations).
	TArray<FString> ChannelKeys;
	PlayerChannels.GetKeys(ChannelKeys);
	for (const FString& Key : ChannelKeys)
	{
		FPlayerDialogChannel* Channel = PlayerChannels.Find(Key);
		if (!Channel || !Channel->ActiveSubtitle.IsActive() || Channel->bPausedByConversation)
		{
			continue;
		}
		Channel->ActiveSubtitle.RemainingSeconds = FMath::Max(0.f, Channel->ActiveSubtitle.RemainingSeconds - Dt);
		if (Channel->ActiveSubtitle.RemainingSeconds <= 0.f)
		{
			const FName FinishedId = Channel->ActiveSubtitle.LineId;
			Channel->ActiveSubtitle.LineId = NAME_None;
			if (!FinishedId.IsNone())
			{
				Channel->FinishedHistory.Add(FinishedId);
				FinishedHistory.Add(FinishedId);
				PlayerLineFinishedEvent.Broadcast(Key, FinishedId, false);
				LineFinishedEvent.Broadcast(FinishedId, false);
			}
			// Re-lookup channel pointer in case a listener mutated PlayerChannels.
			Channel = PlayerChannels.Find(Key);
			if (!Channel)
			{
				continue;
			}
			if (!Channel->PendingQueue.IsEmpty())
			{
				const FQueuedLine Next = Channel->PendingQueue[0];
				Channel->PendingQueue.RemoveAt(0);
				StartLineForPlayer(Key, *Channel, Next.Line, Next.bRadioOverride);
			}
			else if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
			{
				QuestSys->BroadcastDialogLineForPlayer(Key, Channel->ActiveSubtitle);
			}
		}
	}
}
