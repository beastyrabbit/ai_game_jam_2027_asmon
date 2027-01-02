#include "OutpostDialog.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
#include "OutpostCharacter.h"
#include "OutpostMenu.h"
#include "OutpostQuest.h"
#include "OutpostScene.h"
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

		FString SceneModeStr;
		if ((*Obj)->TryGetStringField(TEXT("sceneMode"), SceneModeStr)
			&& (SceneModeStr.Equals(TEXT("conversation"), ESearchCase::IgnoreCase)
				|| SceneModeStr.Equals(TEXT("safe_conversation"), ESearchCase::IgnoreCase)))
		{
			Def.SceneMode = EOutpostDialogSceneMode::SafeConversation;
		}
		(*Obj)->TryGetStringField(TEXT("skipSummaryEn"), Def.SkipSummaryEn);
		(*Obj)->TryGetStringField(TEXT("skipSummaryDe"), Def.SkipSummaryDe);
		if ((*Obj)->TryGetNumberField(TEXT("postFinishHoldSeconds"), NumberVal))
		{
			Def.PostFinishHoldSeconds = FMath::Max(0.f, static_cast<float>(NumberVal));
		}

		const TArray<TSharedPtr<FJsonValue>>* ChoicesArr = nullptr;
		if ((*Obj)->TryGetArrayField(TEXT("choices"), ChoicesArr) && ChoicesArr)
		{
			for (const TSharedPtr<FJsonValue>& CVal : *ChoicesArr)
			{
				const TSharedPtr<FJsonObject>* CObj = nullptr;
				if (!CVal.IsValid() || !CVal->TryGetObject(CObj) || !CObj || !CObj->IsValid())
				{
					continue;
				}
				FOutpostDialogChoiceDef Choice;
				FString CIdStr, IconStr, AnimStr;
				if ((*CObj)->TryGetStringField(TEXT("id"), CIdStr) && !CIdStr.IsEmpty())
				{
					Choice.Id = FName(*CIdStr);
				}
				if ((*CObj)->TryGetStringField(TEXT("icon"), IconStr))
				{
					if (IconStr.Equals(TEXT("confirm"), ESearchCase::IgnoreCase)) Choice.Icon = EOutpostDialogChoiceIcon::Confirm;
					else if (IconStr.Equals(TEXT("ask"), ESearchCase::IgnoreCase)) Choice.Icon = EOutpostDialogChoiceIcon::Ask;
					else if (IconStr.Equals(TEXT("exit"), ESearchCase::IgnoreCase)) Choice.Icon = EOutpostDialogChoiceIcon::Exit;
					else Choice.Icon = EOutpostDialogChoiceIcon::Gesture;
				}
				(*CObj)->TryGetStringField(TEXT("labelEn"), Choice.LabelEn);
				(*CObj)->TryGetStringField(TEXT("labelDe"), Choice.LabelDe);
				if ((*CObj)->TryGetStringField(TEXT("gestureAnim"), AnimStr) && !AnimStr.IsEmpty())
				{
					Choice.GestureAnim = FName(*AnimStr);
				}
				(*CObj)->TryGetStringField(TEXT("followUpTrigger"), Choice.FollowUpTrigger);
				if (!Choice.Id.IsNone() && !Choice.LabelEn.IsEmpty())
				{
					Def.Choices.Add(MoveTemp(Choice));
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* SwitchesArr = nullptr;
		if ((*Obj)->TryGetArrayField(TEXT("onFinishSwitches"), SwitchesArr) && SwitchesArr)
		{
			for (const TSharedPtr<FJsonValue>& SVal : *SwitchesArr)
			{
				const TSharedPtr<FJsonObject>* SObj = nullptr;
				if (!SVal.IsValid() || !SVal->TryGetObject(SObj) || !SObj || !SObj->IsValid())
				{
					continue;
				}
				FOutpostDialogSwitchCueDef Cue;
				FString SwName;
				if (!(*SObj)->TryGetStringField(TEXT("name"), SwName) || SwName.IsEmpty())
				{
					continue;
				}
				Cue.SwitchName = FName(*SwName);
				if ((*SObj)->TryGetNumberField(TEXT("delaySeconds"), NumberVal))
				{
					Cue.DelaySeconds = FMath::Max(0.f, static_cast<float>(NumberVal));
				}
				const TArray<TSharedPtr<FJsonValue>>* OffArr = nullptr;
				if ((*SObj)->TryGetArrayField(TEXT("ringOffsets"), OffArr) && OffArr)
				{
					for (const TSharedPtr<FJsonValue>& OVal : *OffArr)
					{
						double OffNum = 0.0;
						if (OVal.IsValid() && OVal->TryGetNumber(OffNum))
						{
							Cue.RingOffsetsSeconds.Add(FMath::Max(0.f, static_cast<float>(OffNum)));
						}
					}
				}
				Def.OnFinishSwitches.Add(MoveTemp(Cue));
			}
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
	TArray<FPolyglotTextData> PolyglotEntries;
	PolyglotEntries.Reserve(DialogFile.Lines.Num());

	for (FOutpostDialogLineDef& Line : DialogFile.Lines)
	{
		if (!Line.Trigger.IsEmpty())
		{
			// Review a736475 Finding 5: resolve pre-registered GameplayTags from DefaultGameplayTags.ini
			// instead of calling AddNativeGameplayTag() late at subsystem initialization.
			Line.TriggerTag = FGameplayTag::RequestGameplayTag(FName(*Line.Trigger), false);
			if (!Line.TriggerTag.IsValid())
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost.Dialog: GameplayTag '%s' not registered in Config/DefaultGameplayTags.ini"), *Line.Trigger);
			}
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
	const double WorldTime = World ? World->GetTimeSeconds() : 0.0;
	return FMath::Max(WorldTime, AccumulatedTickSeconds);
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
	// Walkthrough fix: if a NEW distinct story/quest dialog trigger arrives while an older SafeConversation
	// is still paused waiting on a choice or manual advance (e.g. player walked past H2-14), cleanly flush the old one
	// so later story scenes like H9.RoofEnding can NEVER get stuck behind an earlier choice!
	if ((Channel.bWaitingForChoice || Channel.bWaitingForManualAdvance)
		&& Channel.bHasActiveLineDef
		&& !Channel.ActiveLineDef.Trigger.Equals(First.Trigger, ESearchCase::IgnoreCase))
	{
		EndConversationCleanlyForPlayer(PlayerKey, FName(TEXT("superseded_by_new_dialog")));
	}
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
		const bool bChannelIdle = !Channel.ActiveSubtitle.IsActive()
			&& !Channel.bWaitingForChoice
			&& !Channel.bWaitingForManualAdvance
			&& !Channel.bWaitingAutoDelay
			&& Channel.PostFinishHoldRemainingSeconds <= 0.f
			&& Channel.PendingQueue.IsEmpty();
		if (bChannelIdle)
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

void UOutpostDialogSubsystem::AppendLogEntry(FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bWasSkipped)
{
	FOutpostDialogLogEntry Entry;
	Entry.LineId = Line.Id;
	Entry.Speaker = Line.Speaker;
	Entry.TextEn = Line.TextEn;
	Entry.TextDe = Line.TextDe;
	Entry.bWasSkipped = bWasSkipped;
	Entry.bIsPlayerGesture = false;
	Channel.LogEntries.Add(MoveTemp(Entry));
	constexpr int32 MaxLogEntries = 128;
	if (Channel.LogEntries.Num() > MaxLogEntries)
	{
		Channel.LogEntries.RemoveAt(0, Channel.LogEntries.Num() - MaxLogEntries);
	}
}

void UOutpostDialogSubsystem::ExecuteSwitchCueNow(const FString& PlayerKey, const FOutpostDialogSwitchCueDef& Cue, int32 StepIndex)
{
	if (Cue.SwitchName.IsNone())
	{
		return;
	}
	UWorld* World = GetWorld();
	// KO1-N3: Only flip the global scene switch in solo play; on multiplayer servers each player sees horizon lights
	// after their OWN H9-11 via their per-player EndingHorizon state (never prematurely for latecomers).
	if (World && World->GetNetMode() == NM_Standalone)
	{
		AOutpostScene::SetSceneSwitchOnServer(World, Cue.SwitchName, true);
	}
	if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
	{
		QuestSys->NotifyHorizonBeaconTriggeredForPlayer(PlayerKey, Cue.SwitchName, StepIndex, Cue.RingOffsetsSeconds);
	}
	HorizonBeaconSwitchEvent.Broadcast(Cue.SwitchName, StepIndex, Cue.RingOffsetsSeconds);
	UE_LOG(LogTemp, Display, TEXT("OUTPOST_HORIZON_SWITCH name=%s step=%d rings=%d"),
		*Cue.SwitchName.ToString(), StepIndex, Cue.RingOffsetsSeconds.Num());
}

void UOutpostDialogSubsystem::DispatchLineFinishSwitches(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bImmediate)
{
	if (Line.OnFinishSwitches.IsEmpty())
	{
		return;
	}
	for (int32 i = 0; i < Line.OnFinishSwitches.Num(); ++i)
	{
		const FOutpostDialogSwitchCueDef& Cue = Line.OnFinishSwitches[i];
		if (bImmediate || Cue.DelaySeconds <= 0.f)
		{
			ExecuteSwitchCueNow(PlayerKey, Cue, i);
		}
		else
		{
			FPendingSwitchCue Pending;
			Pending.Cue = Cue;
			Pending.StepIndex = i;
			Pending.RemainingDelaySeconds = Cue.DelaySeconds;
			Channel.PendingSwitches.Add(MoveTemp(Pending));
		}
	}
}

void UOutpostDialogSubsystem::AdvanceQueueForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel)
{
	if (!Channel.PendingQueue.IsEmpty())
	{
		const FQueuedLine Next = Channel.PendingQueue[0];
		Channel.PendingQueue.RemoveAt(0);
		StartLineForPlayer(PlayerKey, Channel, Next.Line, Next.bRadioOverride);
	}
	else
	{
		Channel.ActiveSubtitle = FOutpostDialogActiveSubtitle();
		Channel.ActiveLineDef = FOutpostDialogLineDef();
		Channel.bHasActiveLineDef = false;
		Channel.bWaitingForManualAdvance = false;
		Channel.bWaitingForChoice = false;
		Channel.bWaitingAutoDelay = false;
		Channel.AutoDelayRemainingSeconds = 0.f;
		Channel.PostFinishHoldLineId = NAME_None;
		Channel.PostFinishHoldSerial = 0;
		Channel.bHasConversationOrigin = false;
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->BroadcastDialogLineForPlayer(PlayerKey, Channel.ActiveSubtitle);
		}
	}
}

void UOutpostDialogSubsystem::CompleteActiveLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, bool bWasSkipped, bool bImmediateSwitches)
{
	const FName FinishedId = Channel.ActiveSubtitle.LineId;
	const uint32 FinishedSerial = Channel.ActiveSubtitle.Serial;
	const FOutpostDialogLineDef LineCopy = Channel.ActiveLineDef;
	const bool bHadLineDef = Channel.bHasActiveLineDef;

	Channel.ActiveSubtitle.RemainingSeconds = 0.f;
	Channel.ActiveSubtitle.bWaitingForChoice = false;
	Channel.ActiveSubtitle.bHoldUntilAdvance = false;
	Channel.ActiveSubtitle.LineId = NAME_None;
	Channel.bWaitingForManualAdvance = false;
	Channel.bWaitingForChoice = false;
	Channel.bWaitingAutoDelay = false;
	Channel.AutoDelayRemainingSeconds = 0.f;

	if (bHadLineDef && !LineCopy.OnFinishSwitches.IsEmpty())
	{
		DispatchLineFinishSwitches(PlayerKey, Channel, LineCopy, bImmediateSwitches);
	}

	if (!FinishedId.IsNone())
	{
		Channel.FinishedHistory.Add(FinishedId);
		FinishedHistory.Add(FinishedId);
		PlayerLineFinishedEvent.Broadcast(PlayerKey, FinishedId, bWasSkipped);
		LineFinishedEvent.Broadcast(FinishedId, bWasSkipped);
	}

	// Re-lookup channel in case a listener mutated PlayerChannels.
	FPlayerDialogChannel* LiveChannel = PlayerChannels.Find(PlayerKey);
	if (!LiveChannel)
	{
		return;
	}

	if (!bWasSkipped && bHadLineDef && LineCopy.PostFinishHoldSeconds > 0.f && !LiveChannel->PendingQueue.IsEmpty())
	{
		// Hold next line (e.g. H9-12) for the scenic horizon-beacon reveal beat after H9-11.
		LiveChannel->PostFinishHoldRemainingSeconds = LineCopy.PostFinishHoldSeconds;
		LiveChannel->PostFinishHoldLineId = FinishedId;
		LiveChannel->PostFinishHoldSerial = FinishedSerial;
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->BroadcastDialogLineForPlayer(PlayerKey, LiveChannel->ActiveSubtitle);
		}
		return;
	}

	AdvanceQueueForPlayer(PlayerKey, *LiveChannel);
}

void UOutpostDialogSubsystem::StartLineForPlayer(const FString& PlayerKey, FPlayerDialogChannel& Channel, const FOutpostDialogLineDef& Line, bool bRadioOverride)
{
	float DurationSeconds = 2.f;
	bool bHasAudio = false;
	PlayLineAudioAndComputeDuration(Line, DurationSeconds, bHasAudio);

	const double Now = NowSeconds();
	Channel.LastPlayedTimeByLine.Add(Line.Id, Now);
	Channel.ActiveLineDef = Line;
	Channel.bHasActiveLineDef = true;
	Channel.bWaitingForManualAdvance = false;
	Channel.bWaitingForChoice = false;
	Channel.bWaitingAutoDelay = false;
	Channel.AutoDelayRemainingSeconds = 0.f;
	Channel.PostFinishHoldRemainingSeconds = 0.f;
	Channel.PostFinishHoldLineId = NAME_None;
	Channel.PostFinishHoldSerial = 0;
	if (Line.SceneMode == EOutpostDialogSceneMode::SafeConversation && !Channel.bHasConversationOrigin)
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AOutpostCharacter> It(World); It; ++It)
			{
				if (const AOutpostCharacter* Char = *It; Char && UOutpostQuestSubsystem::ResolvePlayerKeyForCharacter(Char).Equals(PlayerKey, ESearchCase::IgnoreCase))
				{
					Channel.ConversationOriginCm = Char->GetActorLocation();
					Channel.bHasConversationOrigin = true;
					break;
				}
			}
		}
	}

	Channel.ActiveSubtitle.LineId = Line.Id;
	Channel.ActiveSubtitle.Speaker = Line.Speaker;
	Channel.ActiveSubtitle.TextEn = Line.TextEn;
	Channel.ActiveSubtitle.TextDe = Line.TextDe;
	Channel.ActiveSubtitle.Priority = Line.Priority;
	Channel.ActiveSubtitle.bRadio = Line.bRadio || bRadioOverride;
	Channel.ActiveSubtitle.bCallout = Line.bCallout;
	Channel.ActiveSubtitle.bHasAudio = bHasAudio;
	Channel.ActiveSubtitle.SceneMode = Line.SceneMode;
	Channel.ActiveSubtitle.bWaitingForChoice = false;
	Channel.ActiveSubtitle.bHoldUntilAdvance = false;
	Channel.ActiveSubtitle.DurationSeconds = DurationSeconds;
	Channel.ActiveSubtitle.RemainingSeconds = DurationSeconds;
	Channel.ActiveSubtitle.Serial = NextSerial++;

	Channel.PlayedHistory.Add(Line.Id);
	PlayedHistory.Add(Line.Id);
	AppendLogEntry(Channel, Line, false);

	UE_LOG(LogTemp, Display, TEXT("outpost.Dialog [%s][%s] %s%s: %s (%.1fs%s)"),
		*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey),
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

void UOutpostDialogSubsystem::SkipCurrentLineForPlayer(const FString& PlayerKey, FName ExpectedLineId, uint32 ExpectedSerial)
{
	if (PlayerKey.IsEmpty())
	{
		if (ExpectedLineId.IsNone() && ExpectedSerial == 0)
		{
			SkipCurrentLine();
		}
		return;
	}
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		return;
	}
	if (Channel->PostFinishHoldRemainingSeconds > 0.f)
	{
		if ((!ExpectedLineId.IsNone() && Channel->PostFinishHoldLineId != ExpectedLineId)
			|| (ExpectedSerial != 0 && Channel->PostFinishHoldSerial != ExpectedSerial))
		{
			return;
		}
		if (!Channel->PendingSwitches.IsEmpty())
		{
			TArray<FPendingSwitchCue> Due = MoveTemp(Channel->PendingSwitches);
			Channel->PendingSwitches.Reset();
			for (const FPendingSwitchCue& P : Due)
			{
				ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
			}
		}
		Channel->PostFinishHoldRemainingSeconds = 0.f;
		Channel->PostFinishHoldLineId = NAME_None;
		Channel->PostFinishHoldSerial = 0;
		AdvanceQueueForPlayer(PlayerKey, *Channel);
		return;
	}
	if (Channel->ActiveSubtitle.LineId.IsNone())
	{
		return;
	}
	// KO1-4: Never skip the next line if the server already advanced past the line the player pressed Skip on.
	if ((!ExpectedLineId.IsNone() && Channel->ActiveSubtitle.LineId != ExpectedLineId)
		|| (ExpectedSerial != 0 && Channel->ActiveSubtitle.Serial != ExpectedSerial))
	{
		return;
	}
	if (!Channel->PendingSwitches.IsEmpty())
	{
		TArray<FPendingSwitchCue> Due = MoveTemp(Channel->PendingSwitches);
		Channel->PendingSwitches.Reset();
		for (const FPendingSwitchCue& P : Due)
		{
			ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
		}
	}
	CompleteActiveLineForPlayer(PlayerKey, *Channel, true, true);
}

bool UOutpostDialogSubsystem::AdvanceLineForPlayer(const FString& PlayerKey, FName ExpectedLineId, uint32 ExpectedSerial)
{
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		return false;
	}
	if (Channel->bWaitingForChoice)
	{
		return false; // Player must pick a gesture/response option explicitly.
	}
	if (Channel->PostFinishHoldRemainingSeconds > 0.f)
	{
		if ((!ExpectedLineId.IsNone() && Channel->PostFinishHoldLineId != ExpectedLineId)
			|| (ExpectedSerial != 0 && Channel->PostFinishHoldSerial != ExpectedSerial))
		{
			return false;
		}
		// Flush remaining horizon/scene switch cues in exact order and move to the next line.
		TArray<FPendingSwitchCue> Remaining = MoveTemp(Channel->PendingSwitches);
		Channel->PendingSwitches.Reset();
		for (const FPendingSwitchCue& P : Remaining)
		{
			ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
		}
		Channel->PostFinishHoldRemainingSeconds = 0.f;
		Channel->PostFinishHoldLineId = NAME_None;
		Channel->PostFinishHoldSerial = 0;
		AdvanceQueueForPlayer(PlayerKey, *Channel);
		return true;
	}
	if (Channel->ActiveSubtitle.LineId.IsNone())
	{
		return false;
	}
	// KO1-4: Never advance the next line if the server already moved on before this request arrived.
	if ((!ExpectedLineId.IsNone() && Channel->ActiveSubtitle.LineId != ExpectedLineId)
		|| (ExpectedSerial != 0 && Channel->ActiveSubtitle.Serial != ExpectedSerial))
	{
		return false;
	}
	// If line has choices and is still speaking, finish speaking and immediately present the choices.
	if (Channel->bHasActiveLineDef && !Channel->ActiveLineDef.Choices.IsEmpty() && Channel->ActiveSubtitle.RemainingSeconds > 0.f)
	{
		Channel->ActiveSubtitle.RemainingSeconds = 0.f;
		Channel->ActiveSubtitle.bWaitingForChoice = true;
		Channel->bWaitingForChoice = true;
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->BroadcastDialogLineForPlayer(PlayerKey, Channel->ActiveSubtitle);
		}
		return true;
	}
	CompleteActiveLineForPlayer(PlayerKey, *Channel, false, false);
	return true;
}

bool UOutpostDialogSubsystem::SkipToNextChoiceOrEndForPlayer(const FString& PlayerKey, FString* OutSummaryEn, FString* OutSummaryDe)
{
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		return false;
	}
	if (Channel->bWaitingForChoice)
	{
		// Already stopped at a choice (e.g. H2-14).
		if (OutSummaryEn) *OutSummaryEn = Channel->LastSkipSummaryEn;
		if (OutSummaryDe) *OutSummaryDe = Channel->LastSkipSummaryDe;
		return false;
	}

	bool bDidSkipAny = false;
	FString SummaryEn;
	FString SummaryDe;

	// Flush any pending timed switches immediately in exact order.
	if (!Channel->PendingSwitches.IsEmpty())
	{
		TArray<FPendingSwitchCue> Due = MoveTemp(Channel->PendingSwitches);
		Channel->PendingSwitches.Reset();
		for (const FPendingSwitchCue& P : Due)
		{
			ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
		}
	}
	if (Channel->PostFinishHoldRemainingSeconds > 0.f)
	{
		Channel->PostFinishHoldRemainingSeconds = 0.f;
		bDidSkipAny = true;
		AdvanceQueueForPlayer(PlayerKey, *Channel);
	}

	int32 Safety = 0;
	while ((Channel = PlayerChannels.Find(PlayerKey)) != nullptr && Safety++ < 128)
	{
		if (Channel->ActiveSubtitle.LineId.IsNone())
		{
			break;
		}
		if (Channel->bHasActiveLineDef)
		{
			if (!Channel->ActiveLineDef.SkipSummaryEn.IsEmpty()) SummaryEn = Channel->ActiveLineDef.SkipSummaryEn;
			if (!Channel->ActiveLineDef.SkipSummaryDe.IsEmpty()) SummaryDe = Channel->ActiveLineDef.SkipSummaryDe;

			// Stop at the first line carrying player choices/gestures (e.g. H2-14) so the player can choose.
			if (!Channel->ActiveLineDef.Choices.IsEmpty())
			{
				Channel->ActiveSubtitle.RemainingSeconds = 0.f;
				Channel->ActiveSubtitle.bWaitingForChoice = true;
				Channel->bWaitingForChoice = true;
				Channel->bWaitingAutoDelay = false;
				Channel->bWaitingForManualAdvance = false;
				if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
				{
					QuestSys->BroadcastDialogLineForPlayer(PlayerKey, Channel->ActiveSubtitle);
				}
				break;
			}
		}

		// Mark the already-logged active line as skipped and fire ALL line consequences & switches identically to listening.
		if (!Channel->LogEntries.IsEmpty() && Channel->LogEntries.Last().LineId == Channel->ActiveSubtitle.LineId)
		{
			Channel->LogEntries.Last().bWasSkipped = true;
		}
		bDidSkipAny = true;
		CompleteActiveLineForPlayer(PlayerKey, *Channel, true, true);
	}

	if (FPlayerDialogChannel* FinalChannel = PlayerChannels.Find(PlayerKey))
	{
		if (!SummaryEn.IsEmpty()) FinalChannel->LastSkipSummaryEn = SummaryEn;
		if (!SummaryDe.IsEmpty()) FinalChannel->LastSkipSummaryDe = SummaryDe;
		if (OutSummaryEn) *OutSummaryEn = FinalChannel->LastSkipSummaryEn;
		if (OutSummaryDe) *OutSummaryDe = FinalChannel->LastSkipSummaryDe;
	}
	return bDidSkipAny;
}

bool UOutpostDialogSubsystem::SelectDialogChoiceForPlayer(const FString& PlayerKey, int32 ChoiceIndex)
{
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel || !Channel->bHasActiveLineDef || !Channel->ActiveLineDef.Choices.IsValidIndex(ChoiceIndex))
	{
		return false;
	}
	const FName LineId = Channel->ActiveLineDef.Id;
	const FOutpostDialogChoiceDef Choice = Channel->ActiveLineDef.Choices[ChoiceIndex];

	// Record Spare's silent gesture into the conversation log (Spare never speaks).
	FOutpostDialogLogEntry GestureLog;
	GestureLog.LineId = Choice.Id;
	GestureLog.Speaker = TEXT("Spare");
	GestureLog.TextEn = Choice.LabelEn;
	GestureLog.TextDe = Choice.LabelDe;
	GestureLog.bWasSkipped = false;
	GestureLog.bIsPlayerGesture = true;
	GestureLog.GestureAnim = Choice.GestureAnim;
	Channel->LogEntries.Add(MoveTemp(GestureLog));

	PlayerDialogGestureEvent.Broadcast(PlayerKey, LineId, Choice.Id, Choice.GestureAnim);
	UE_LOG(LogTemp, Display, TEXT("OUTPOST_DIALOG_GESTURE [%s] line=%s choice=%s anim=%s"),
		*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), *LineId.ToString(), *Choice.Id.ToString(), *Choice.GestureAnim.ToString());

	// Gestures at H2-14 never alter the story outcome: continue smoothly to H2-15.
	CompleteActiveLineForPlayer(PlayerKey, *Channel, false, false);
	if (!Choice.FollowUpTrigger.IsEmpty())
	{
		TriggerDialogForPlayer(PlayerKey, Choice.FollowUpTrigger);
	}
	return true;
}

void UOutpostDialogSubsystem::SetAutoAdvanceForPlayer(const FString& PlayerKey, bool bEnabled)
{
	if (PlayerKey.IsEmpty()) return;
	FPlayerDialogChannel& Channel = PlayerChannels.FindOrAdd(PlayerKey);
	Channel.bAutoAdvance = bEnabled;
	if (bEnabled && Channel.bWaitingForManualAdvance && !Channel.bWaitingForChoice)
	{
		Channel.bWaitingForManualAdvance = false;
		Channel.bWaitingAutoDelay = true;
		Channel.AutoDelayRemainingSeconds = OutpostDialogRules::AutoPostLineDelaySeconds;
	}
	else if (!bEnabled && Channel.bWaitingAutoDelay)
	{
		Channel.bWaitingAutoDelay = false;
		Channel.AutoDelayRemainingSeconds = 0.f;
		Channel.bWaitingForManualAdvance = true;
	}
}

bool UOutpostDialogSubsystem::ToggleAutoAdvanceForPlayer(const FString& PlayerKey)
{
	const bool bNewState = !IsAutoAdvanceEnabledForPlayer(PlayerKey);
	SetAutoAdvanceForPlayer(PlayerKey, bNewState);
	return bNewState;
}

bool UOutpostDialogSubsystem::IsAutoAdvanceEnabledForPlayer(const FString& PlayerKey) const
{
	if (const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey))
	{
		return Channel->bAutoAdvance;
	}
	return true; // Default ON per I6a spec
}

void UOutpostDialogSubsystem::SetConversationLogOpenForPlayer(const FString& PlayerKey, bool bOpen)
{
	if (PlayerKey.IsEmpty()) return;
	PlayerChannels.FindOrAdd(PlayerKey).bLogOpenPaused = bOpen;
}

void UOutpostDialogSubsystem::EndConversationCleanlyForPlayer(const FString& PlayerKey, FName Reason)
{
	FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		return;
	}
	Channel->bLogOpenPaused = false;

	// Flush ALL remaining switches and lines (even past choices) so disconnect/death/walk-away/reload NEVER hangs or loses quest consequences!
	if (!Channel->PendingSwitches.IsEmpty())
	{
		TArray<FPendingSwitchCue> Due = MoveTemp(Channel->PendingSwitches);
		Channel->PendingSwitches.Reset();
		for (const FPendingSwitchCue& P : Due)
		{
			ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
		}
	}
	if (Channel->PostFinishHoldRemainingSeconds > 0.f)
	{
		Channel->PostFinishHoldRemainingSeconds = 0.f;
		AdvanceQueueForPlayer(PlayerKey, *Channel);
	}

	int32 Safety = 0;
	while ((Channel = PlayerChannels.Find(PlayerKey)) != nullptr && !Channel->ActiveSubtitle.LineId.IsNone() && Safety++ < 128)
	{
		if (!Channel->LogEntries.IsEmpty() && Channel->LogEntries.Last().LineId == Channel->ActiveSubtitle.LineId)
		{
			Channel->LogEntries.Last().bWasSkipped = true;
		}
		CompleteActiveLineForPlayer(PlayerKey, *Channel, true, true);
	}
	if (FPlayerDialogChannel* FinalChan = PlayerChannels.Find(PlayerKey))
	{
		FinalChan->PendingQueue.Reset();
		FinalChan->PendingSwitches.Reset();
		FinalChan->PostFinishHoldRemainingSeconds = 0.f;
		FinalChan->bWaitingForChoice = false;
		FinalChan->bWaitingForManualAdvance = false;
		FinalChan->bWaitingAutoDelay = false;
		FinalChan->ActiveSubtitle = FOutpostDialogActiveSubtitle();
		FinalChan->bHasActiveLineDef = false;
		FinalChan->bHasConversationOrigin = false;
		if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
		{
			QuestSys->BroadcastDialogLineForPlayer(PlayerKey, FinalChan->ActiveSubtitle);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Dialog [%s]: conversation ended cleanly (reason=%s)"),
		*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), *Reason.ToString());
}

bool UOutpostDialogSubsystem::RestartDialogFromLineForPlayer(
	const FString& PlayerKey,
	const FString& TriggerOrLineId,
	FName ResumeFromLineId,
	bool bStartAfterLine)
{
	if (PlayerKey.IsEmpty())
	{
		return false;
	}
	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	if (!Data || !Data->IsLoaded())
	{
		return false;
	}

	TArray<const FOutpostDialogLineDef*> Lines;
	if (!TriggerOrLineId.IsEmpty())
	{
		Data->FindLinesByTrigger(TriggerOrLineId, Lines);
	}
	if (Lines.IsEmpty() && !ResumeFromLineId.IsNone())
	{
		Data->FindLinesByTrigger(ResumeFromLineId.ToString(), Lines);
	}
	if (Lines.IsEmpty())
	{
		return false;
	}

	int32 StartIdx = 0;
	if (!ResumeFromLineId.IsNone())
	{
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			if (Lines[i] && Lines[i]->Id == ResumeFromLineId)
			{
				StartIdx = bStartAfterLine ? (i + 1) : i;
				break;
			}
		}
		if (StartIdx >= Lines.Num())
		{
			// If ResumeFromLineId was already the final line and is not marked finished yet, replay that final line.
			const FOutpostDialogLineDef* LastLine = Lines.Last();
			if (LastLine && !HasLineFinishedForPlayer(PlayerKey, LastLine->Id))
			{
				StartIdx = Lines.Num() - 1;
			}
			else
			{
				return false;
			}
		}
	}

	FPlayerDialogChannel& Channel = PlayerChannels.FindOrAdd(PlayerKey);

	// Preserve any already-queued timed world switches (e.g. horizon beacons) before resetting stalled state.
	if (!Channel.PendingSwitches.IsEmpty())
	{
		TArray<FPendingSwitchCue> Due = MoveTemp(Channel.PendingSwitches);
		Channel.PendingSwitches.Reset();
		for (const FPendingSwitchCue& P : Due)
		{
			ExecuteSwitchCueNow(PlayerKey, P.Cue, P.StepIndex);
		}
	}

	Channel.bLogOpenPaused = false;
	Channel.bAutoAdvance = true;
	Channel.bWaitingForChoice = false;
	Channel.bWaitingForManualAdvance = false;
	Channel.bWaitingAutoDelay = false;
	Channel.AutoDelayRemainingSeconds = 0.f;
	Channel.PostFinishHoldRemainingSeconds = 0.f;
	Channel.PostFinishHoldLineId = NAME_None;
	Channel.PostFinishHoldSerial = 0;
	Channel.PendingQueue.Reset();
	Channel.ActiveSubtitle = FOutpostDialogActiveSubtitle();
	Channel.ActiveLineDef = FOutpostDialogLineDef();
	Channel.bHasActiveLineDef = false;

	bool bStartedAny = false;
	int32 QueuedCount = 0;
	for (int32 i = StartIdx; i < Lines.Num(); ++i)
	{
		const FOutpostDialogLineDef* Line = Lines[i];
		if (!Line)
		{
			continue;
		}
		if (!bStartedAny)
		{
			StartLineForPlayer(PlayerKey, Channel, *Line, false);
			bStartedAny = true;
		}
		else
		{
			Channel.PendingQueue.Add({ *Line, false });
		}
		QueuedCount++;
	}

	if (bStartedAny)
	{
		UE_LOG(LogTemp, Display, TEXT("outpost.Dialog [%s]: restarted '%s' from line '%s' (%d lines)"),
			*UOutpostQuestSubsystem::RedactPlayerKeyForLog(PlayerKey), *TriggerOrLineId, *Channel.ActiveSubtitle.LineId.ToString(), QueuedCount);
	}
	return bStartedAny;
}

bool UOutpostDialogSubsystem::IsPlayerInSafeConversation(const FString& PlayerKey) const
{
	const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		return false;
	}
	const bool bHasActiveSafe = Channel->bHasActiveLineDef
		&& Channel->ActiveLineDef.SceneMode == EOutpostDialogSceneMode::SafeConversation
		&& (!Channel->ActiveSubtitle.LineId.IsNone() || Channel->bWaitingForChoice || Channel->bWaitingForManualAdvance || Channel->bWaitingAutoDelay);
	const bool bInSafeBeat = Channel->PostFinishHoldRemainingSeconds > 0.f
		&& !Channel->PendingQueue.IsEmpty()
		&& Channel->PendingQueue[0].Line.SceneMode == EOutpostDialogSceneMode::SafeConversation;
	return bHasActiveSafe || bInSafeBeat;
}

bool UOutpostDialogSubsystem::GetSafeConversationOrigin(const FString& PlayerKey, FVector& OutOriginCm) const
{
	if (const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
		Channel && Channel->bHasConversationOrigin && IsPlayerInSafeConversation(PlayerKey))
	{
		OutOriginCm = Channel->ConversationOriginCm;
		return true;
	}
	return false;
}

void UOutpostDialogSubsystem::GetConversationSnapshotForPlayer(const FString& PlayerKey, FOutpostDialogConversationSnapshot& OutSnapshot) const
{
	OutSnapshot = FOutpostDialogConversationSnapshot();
	const FPlayerDialogChannel* Channel = PlayerChannels.Find(PlayerKey);
	if (!Channel)
	{
		OutSnapshot.bAutoAdvance = true;
		return;
	}
	OutSnapshot.bAutoAdvance = Channel->bAutoAdvance;
	OutSnapshot.bLogOpenPaused = Channel->bLogOpenPaused;
	OutSnapshot.bWaitingForManualAdvance = Channel->bWaitingForManualAdvance;
	OutSnapshot.bWaitingForChoice = Channel->bWaitingForChoice;
	OutSnapshot.bInPostFinishBeat = Channel->PostFinishHoldRemainingSeconds > 0.f;
	OutSnapshot.bInConversation = !Channel->ActiveSubtitle.LineId.IsNone()
		|| Channel->bWaitingForChoice
		|| Channel->bWaitingForManualAdvance
		|| Channel->bWaitingAutoDelay
		|| OutSnapshot.bInPostFinishBeat;
	OutSnapshot.bIsSafeScene = IsPlayerInSafeConversation(PlayerKey);
	OutSnapshot.ActiveLine = Channel->ActiveSubtitle;
	if (Channel->bWaitingAutoDelay && OutpostDialogRules::AutoPostLineDelaySeconds > 0.f)
	{
		OutSnapshot.AutoRingProgress = FMath::Clamp(
			1.f - (Channel->AutoDelayRemainingSeconds / OutpostDialogRules::AutoPostLineDelaySeconds),
			0.f, 1.f);
	}
	if (Channel->bHasActiveLineDef && !Channel->ActiveLineDef.Choices.IsEmpty())
	{
		OutSnapshot.Choices = Channel->ActiveLineDef.Choices;
	}
	OutSnapshot.LastSkipSummaryEn = Channel->LastSkipSummaryEn;
	OutSnapshot.LastSkipSummaryDe = Channel->LastSkipSummaryDe;
	OutSnapshot.LogEntries = Channel->LogEntries;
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

void UOutpostDialogSubsystem::SetPlayerConversationPaused(const FString& /*PlayerKey*/, bool /*bPaused*/)
{
	// KO1-4: Deprecated no-op. The server dialog channel always drives conversation pauses and horizon beats identically in solo and co-op.
}

void UOutpostDialogSubsystem::PlayLineAudioAndComputeDuration(const FOutpostDialogLineDef& Line, float& OutDurationSeconds, bool& bOutHasAudio) const
{
	bOutHasAudio = false;
	// Stand8 P6 / HW1 N10: Each client plays the H7-27 radio static cue locally (never server-only).
	if (Line.Id == FName(TEXT("H7-27")) && GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer)
	{
		const FVector SoundLoc(-1450.f, 5600.f, 120.f);
		UOutpostAudio::PlayCue(this, FName(TEXT("world_speaker_hum")), &SoundLoc, 0.70f);
	}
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
	uint32 Serial,
	bool bWaitingForChoice,
	bool bIsSafeConversation)
{
	if (LineId.IsNone() || Serial == 0)
	{
		return;
	}
	if (Serial == LastAppliedReplicatedSerial)
	{
		// Still propagate transition into bWaitingForChoice on the same line (e.g. H2-14 waiting for Nod/Shake).
		if (bWaitingForChoice && ActiveSubtitle.LineId == LineId)
		{
			ActiveSubtitle.bWaitingForChoice = true;
			if (bIsSafeConversation)
			{
				ActiveSubtitle.SceneMode = EOutpostDialogSceneMode::SafeConversation;
			}
		}
		return;
	}
	LastAppliedReplicatedSerial = Serial;

	// Discard expired broadcasts so late joiners never replay old lines, UNLESS the server is waiting for a player choice
	// or holding a SafeConversation line (e.g. H9-12..H9-14) until the server advances or clears it.
	double EffectiveDuration = static_cast<double>(DurationSeconds);
	if (!bWaitingForChoice && !bIsSafeConversation && ServerEndTimeSeconds > 0.0)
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
		ActiveSubtitle.bWaitingForChoice = bWaitingForChoice;
		ActiveSubtitle.bHoldUntilAdvance = bIsSafeConversation;
		return;
	}

	const UOutpostDialogData* Data = UOutpostDialogData::Find(this);
	bool bHasAudio = false;
	EOutpostDialogSceneMode ResolvedSceneMode = bIsSafeConversation
		? EOutpostDialogSceneMode::SafeConversation
		: EOutpostDialogSceneMode::SubtitleOnly;
	if (const FOutpostDialogLineDef* Def = Data ? Data->FindLineById(LineId) : nullptr)
	{
		ResolvedSceneMode = Def->SceneMode;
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
	ActiveSubtitle.SceneMode = ResolvedSceneMode;
	ActiveSubtitle.bWaitingForChoice = bWaitingForChoice;
	ActiveSubtitle.bHoldUntilAdvance = bIsSafeConversation || (ResolvedSceneMode == EOutpostDialogSceneMode::SafeConversation);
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
	if (UOutpostQuestSubsystem* Quest = UOutpostQuestSubsystem::Find(this))
	{
		const FOutpostDialogActiveSubtitle EmptySub;
		for (const TPair<FString, FPlayerDialogChannel>& Pair : PlayerChannels)
		{
			Quest->BroadcastDialogLineForPlayer(Pair.Key, EmptySub);
		}
		Quest->BroadcastDialogLine(EmptySub);
	}
	ActiveSubtitle = FOutpostDialogActiveSubtitle();
	PendingQueue.Reset();
	LastPlayedTimeByLine.Reset();
	PlayerChannels.Reset();
	LastCalloutTime = -1000.0;
	const UWorld* World = GetWorld();
	AccumulatedTickSeconds = World ? World->GetTimeSeconds() : 0.0;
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
	LastRealTickFrame = GFrameCounter;
	TickInternal(DeltaTime);
}

void UOutpostDialogSubsystem::TickForAutomation(float DeltaTime)
{
	TickInternal(DeltaTime);
}

void UOutpostDialogSubsystem::TickInternal(float DeltaTime)
{
	// In solo play, pause all dialog timers and queues while the Main Menu is open (servers keep running).
	if (const UWorld* World = GetWorld(); World && World->GetNetMode() == NM_Standalone)
	{
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(World); Menu && Menu->GetScreen() == EOutpostMenuScreen::MainMenu)
		{
			return;
		}
	}
	const float Dt = FMath::Max(0.f, DeltaTime);
	const UWorld* WorldForClock = GetWorld();
	const double BaseNow = FMath::Max(WorldForClock ? WorldForClock->GetTimeSeconds() : 0.0, AccumulatedTickSeconds);
	AccumulatedTickSeconds = BaseNow + static_cast<double>(Dt);

	if (ActiveSubtitle.IsActive() && !ActiveSubtitle.bWaitingForChoice && !ActiveSubtitle.bHoldUntilAdvance)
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
		if (!Channel || Channel->bLogOpenPaused)
		{
			continue;
		}

		// 1. Advance pending timed world switches (e.g. H9-11 -> h9_forbearance, h9_deep_kindness, h9_safe_arrival).
		if (!Channel->PendingSwitches.IsEmpty())
		{
			TArray<FPendingSwitchCue> ReadyCues;
			for (int32 i = 0; i < Channel->PendingSwitches.Num(); )
			{
				Channel->PendingSwitches[i].RemainingDelaySeconds -= Dt;
				if (Channel->PendingSwitches[i].RemainingDelaySeconds <= 0.f)
				{
					ReadyCues.Add(Channel->PendingSwitches[i]);
					Channel->PendingSwitches.RemoveAt(i);
				}
				else
				{
					++i;
				}
			}
			for (const FPendingSwitchCue& Ready : ReadyCues)
			{
				ExecuteSwitchCueNow(Key, Ready.Cue, Ready.StepIndex);
			}
			Channel = PlayerChannels.Find(Key);
			if (!Channel)
			{
				continue;
			}
		}

		// 2. Advance scenic post-finish hold beat (e.g. 2.6s between H9-11 and H9-12 while the 3 horizon beacons light up).
		if (Channel->PostFinishHoldRemainingSeconds > 0.f)
		{
			Channel->PostFinishHoldRemainingSeconds = FMath::Max(0.f, Channel->PostFinishHoldRemainingSeconds - Dt);
			if (Channel->PostFinishHoldRemainingSeconds <= 0.f)
			{
				AdvanceQueueForPlayer(Key, *Channel);
			}
			continue;
		}

		// 3. Advance 0.5-second Auto post-line ring delay for SafeConversation lines.
		if (Channel->bWaitingAutoDelay)
		{
			Channel->AutoDelayRemainingSeconds = FMath::Max(0.f, Channel->AutoDelayRemainingSeconds - Dt);
			if (Channel->AutoDelayRemainingSeconds <= 0.f)
			{
				CompleteActiveLineForPlayer(Key, *Channel, false, false);
			}
			continue;
		}

		// 4. Waiting at a choice (e.g. H2-14 Nod / Shake your head) or manual advance (Auto OFF).
		if (Channel->bWaitingForChoice || Channel->bWaitingForManualAdvance)
		{
			continue;
		}

		if (!Channel->ActiveSubtitle.IsActive())
		{
			continue;
		}

		Channel->ActiveSubtitle.RemainingSeconds = FMath::Max(0.f, Channel->ActiveSubtitle.RemainingSeconds - Dt);
		if (Channel->ActiveSubtitle.RemainingSeconds <= 0.f)
		{
			const bool bHasChoices = Channel->bHasActiveLineDef && !Channel->ActiveLineDef.Choices.IsEmpty();
			const bool bIsSafeScene = Channel->bHasActiveLineDef && Channel->ActiveLineDef.SceneMode == EOutpostDialogSceneMode::SafeConversation;
			if (bHasChoices)
			{
				// I6a rule: Auto pauses at player choices (H2-14 Nod / Shake your head) and replicates waiting state to clients.
				Channel->bWaitingForChoice = true;
				Channel->ActiveSubtitle.bWaitingForChoice = true;
				if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
				{
					QuestSys->BroadcastDialogLineForPlayer(Key, Channel->ActiveSubtitle);
				}
			}
			else if (bIsSafeScene)
			{
				// KO1-N11: Keep SafeConversation subtitles (incl. H9-12..H9-14) visible until actually advanced!
				Channel->ActiveSubtitle.bHoldUntilAdvance = true;
				if (Channel->bAutoAdvance)
				{
					// I6a rule: Auto waits for voice/line duration + exact 0.5 seconds before advancing.
					Channel->bWaitingAutoDelay = true;
					Channel->AutoDelayRemainingSeconds = OutpostDialogRules::AutoPostLineDelaySeconds;
				}
				else
				{
					Channel->bWaitingForManualAdvance = true;
				}
				if (UOutpostQuestSubsystem* QuestSys = UOutpostQuestSubsystem::Find(this))
				{
					QuestSys->BroadcastDialogLineForPlayer(Key, Channel->ActiveSubtitle);
				}
			}
			else
			{
				// Non-blocking subtitle-only lines (combat, radio, nest) advance immediately.
				CompleteActiveLineForPlayer(Key, *Channel, false, false);
			}
		}
	}
}
