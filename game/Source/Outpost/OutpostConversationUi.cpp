#include "OutpostConversationUi.h"

#include "Brushes/SlateColorBrush.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAudio.h"
#include "OutpostCharacter.h"
#include "OutpostDialog.h"
#include "OutpostDroneBench.h"
#include "OutpostHud.h"
#include "OutpostInventoryUi.h"
#include "OutpostMenu.h"
#include "OutpostNpc.h"
#include "OutpostQuest.h"
#include "OutpostQuestController.h"
#include "OutpostQuestUi.h"
#include "OutpostSession.h"
#include "OutpostSettings.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	const FString ConvUiLocNamespace = TEXT("Outpost.ConvUi");

	struct FConvRect
	{
		float Left = 0.f;
		float Top = 0.f;
		float Width = 0.f;
		float Height = 0.f;
		float Right() const { return Left + Width; }
		float Bottom() const { return Top + Height; }
		bool Contains(const FVector2f& P) const
		{
			return P.X >= Left && P.X <= Right() && P.Y >= Top && P.Y <= Bottom();
		}
	};

	int32 CountWords(const FString& Text)
	{
		int32 Count = 0;
		bool bInWord = false;
		for (const TCHAR Ch : Text)
		{
			if (FChar::IsWhitespace(Ch))
			{
				bInWord = false;
			}
			else if (!bInWord)
			{
				bInWord = true;
				++Count;
			}
		}
		return FMath::Max(1, Count);
	}
}

// ---------------------------------------------------------------------------
// OutpostConversationRules
// ---------------------------------------------------------------------------

namespace OutpostConversationRules
{
	bool LoadConfigFromFile(const FString& FilePath, FOutpostConversationUiConfig& OutConfig, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *FilePath); }
			return false;
		}
		FOutpostConversationUiConfig Parsed;
		FText Reason;
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonText, &Parsed, 0, 0, false, &Reason))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid conversation_ui.json: %s"), *Reason.ToString()); }
			return false;
		}
		OutConfig = MoveTemp(Parsed);
		return true;
	}

	void RegisterLocalization(const FOutpostConversationUiConfig& Config)
	{
		TArray<FPolyglotTextData> Entries;
		Entries.Reserve(Config.Localization.Num());
		for (const FOutpostConvLocEntry& E : Config.Localization)
		{
			if (E.Key.IsEmpty() || E.En.IsEmpty()) { continue; }
			FPolyglotTextData Poly(ELocalizedTextSourceCategory::Game, ConvUiLocNamespace, E.Key, E.En, TEXT("en"));
			if (!E.De.IsEmpty()) { Poly.AddLocalizedString(TEXT("de"), E.De); }
			Entries.Add(MoveTemp(Poly));
		}
		if (!Entries.IsEmpty())
		{
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Entries, true);
		}
	}

	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish)
	{
		FText OutText;
		if (FText::FindTextInLiveTable_Advanced(ConvUiLocNamespace, Key, OutText))
		{
			return OutText;
		}
		return FText::FromString(FallbackEnglish);
	}

	bool ShouldUseCinematicConversation(
		bool bInSafeZone,
		bool bInNest,
		bool bIsRadio,
		bool bIsCallout,
		bool bIsSafeConversationMode)
	{
		// Finding 3 (a736475): Only lines with SceneMode == SafeConversation enter full-screen conversation.
		// SubtitleOnly lines (e.g. H1 chant, H7-04), combat callouts, radio and Nest lines stay non-blocking HUD subtitles.
		return bIsSafeConversationMode && bInSafeZone && !bInNest && !bIsRadio && !bIsCallout;
	}

	float ComputeAutoLineDurationSeconds(const FString& Text, float VoiceDurationSeconds, float PostPauseSeconds)
	{
		const float BaseDur = VoiceDurationSeconds > 0.05f
			? VoiceDurationSeconds
			: FMath::Clamp(static_cast<float>(CountWords(Text)) / 2.6f, 1.6f, 9.0f);
		return BaseDur + FMath::Max(0.f, PostPauseSeconds);
	}

	TArray<FOutpostConversationChoice> BuildH214SpareGestures()
	{
		FOutpostConversationChoice Nod;
		Nod.ChoiceTag = FName(TEXT("gesture_nod"));
		Nod.LabelEn = TEXT("Nod");
		Nod.LabelDe = GetLocalizedText(TEXT("GestureNod"), TEXT("Nicken")).ToString();
		Nod.Icon = EOutpostConvChoiceIcon::Gesture;
		Nod.bEndsConversation = false;

		FOutpostConversationChoice Shake;
		Shake.ChoiceTag = FName(TEXT("gesture_shake"));
		Shake.LabelEn = TEXT("Shake your head");
		Shake.LabelDe = GetLocalizedText(TEXT("GestureShake"), TEXT("Shake your head")).ToString();
		Shake.Icon = EOutpostConvChoiceIcon::Gesture;
		Shake.bEndsConversation = false;

		return { Nod, Shake };
	}

	FTransform ComputeSpeakerCameraTransform(const FVector& SpeakerLocation, const FRotator& SpeakerRotation)
	{
		// Upper-body framing (chest/shoulders at +45 cm above capsule center) until dedicated U4 close-up heads exist.
		const FVector Forward = SpeakerRotation.Vector().GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
		const FVector AimPoint = SpeakerLocation + FVector(0.f, 0.f, 42.f);
		const FVector CamPos = AimPoint + Forward * 155.f + Right * 28.f + FVector(0.f, 0.f, 10.f);
		const FRotator LookRot = (AimPoint - CamPos).Rotation();
		return FTransform(LookRot, CamPos, FVector::OneVector);
	}
}

// ---------------------------------------------------------------------------
// FOutpostConversationStateMachine
// ---------------------------------------------------------------------------

void FOutpostConversationStateMachine::Reset()
{
	bActive = false;
	bLogOpen = false;
	bWasSkipped = false;
	CurrentLineIndex = 0;
	SelectedChoiceIndex = 0;
	LineElapsedSeconds = 0.f;
	CurrentLineDurationSeconds = 2.1f;
	Scene = FOutpostConversationScene();
	LogEntries.Reset();
}

void FOutpostConversationStateMachine::Start(const FOutpostConversationScene& InScene, float PostPauseSeconds)
{
	Reset();
	if (InScene.Lines.IsEmpty())
	{
		return;
	}
	Scene = InScene;
	bActive = true;
	CurrentLineIndex = 0;
	EnterCurrentLine(PostPauseSeconds);
}

void FOutpostConversationStateMachine::EnterCurrentLine(float PostPauseSeconds)
{
	LineElapsedSeconds = 0.f;
	SelectedChoiceIndex = 0;
	const FOutpostConversationLine* Line = GetCurrentLine();
	if (!Line)
	{
		return;
	}
	CurrentLineDurationSeconds = OutpostConversationRules::ComputeAutoLineDurationSeconds(
		Line->TextEn, Line->VoiceDurationSeconds, PostPauseSeconds);

	FOutpostConversationLogEntry Entry;
	Entry.SpeakerEn = !Line->SpeakerNameEn.IsEmpty() ? Line->SpeakerNameEn : Line->SpeakerId;
	Entry.SpeakerDe = !Line->SpeakerNameDe.IsEmpty() ? Line->SpeakerNameDe : Entry.SpeakerEn;
	Entry.TextEn = Line->TextEn;
	Entry.TextDe = !Line->TextDe.IsEmpty() ? Line->TextDe : Line->TextEn;
	Entry.bIsPlayerAction = false;
	LogEntries.Add(MoveTemp(Entry));
}

const FOutpostConversationLine* FOutpostConversationStateMachine::GetCurrentLine() const
{
	return (bActive && Scene.Lines.IsValidIndex(CurrentLineIndex)) ? &Scene.Lines[CurrentLineIndex] : nullptr;
}

bool FOutpostConversationStateMachine::CurrentLineHasChoices() const
{
	const FOutpostConversationLine* Line = GetCurrentLine();
	return Line && !Line->Choices.IsEmpty();
}

bool FOutpostConversationStateMachine::AreChoicesVisible(float RevealDelaySeconds) const
{
	return CurrentLineHasChoices() && LineElapsedSeconds >= FMath::Max(0.f, RevealDelaySeconds);
}

float FOutpostConversationStateMachine::GetAutoProgress01() const
{
	if (!bActive || !bAutoAdvance || CurrentLineHasChoices() || CurrentLineDurationSeconds <= 0.01f)
	{
		return 0.f;
	}
	return FMath::Clamp(LineElapsedSeconds / CurrentLineDurationSeconds, 0.f, 1.f);
}

bool FOutpostConversationStateMachine::Tick(
	float DeltaSeconds,
	float PostPauseSeconds,
	TArray<FName>& OutCompletedLineIds,
	bool& bOutSceneFinished)
{
	bOutSceneFinished = false;
	if (!bActive || bLogOpen)
	{
		return false;
	}
	LineElapsedSeconds += FMath::Max(0.f, DeltaSeconds);
	if (bAutoAdvance && !CurrentLineHasChoices() && LineElapsedSeconds >= CurrentLineDurationSeconds)
	{
		return AdvanceLine(PostPauseSeconds, OutCompletedLineIds, bOutSceneFinished);
	}
	return false;
}

bool FOutpostConversationStateMachine::AdvanceLine(
	float PostPauseSeconds,
	TArray<FName>& OutCompletedLineIds,
	bool& bOutSceneFinished)
{
	bOutSceneFinished = false;
	if (!bActive || bLogOpen || CurrentLineHasChoices())
	{
		return false;
	}
	if (const FOutpostConversationLine* Cur = GetCurrentLine(); Cur && !Cur->LineId.IsNone())
	{
		OutCompletedLineIds.Add(Cur->LineId);
	}
	if (CurrentLineIndex + 1 < Scene.Lines.Num())
	{
		++CurrentLineIndex;
		EnterCurrentLine(PostPauseSeconds);
		return true;
	}
	bActive = false;
	bOutSceneFinished = true;
	return true;
}

bool FOutpostConversationStateMachine::SelectChoice(
	int32 ChoiceIndex,
	float PostPauseSeconds,
	FName& OutChosenTag,
	FName& OutLineId,
	bool& bOutSceneFinished,
	bool& bOutDeclinedQuest)
{
	OutChosenTag = NAME_None;
	OutLineId = NAME_None;
	bOutSceneFinished = false;
	bOutDeclinedQuest = false;

	const FOutpostConversationLine* Cur = GetCurrentLine();
	if (!Cur || !Cur->Choices.IsValidIndex(ChoiceIndex))
	{
		return false;
	}
	const FOutpostConversationChoice Choice = Cur->Choices[ChoiceIndex];
	OutChosenTag = Choice.ChoiceTag;
	OutLineId = Cur->LineId;

	FOutpostConversationLogEntry PlayerEntry;
	PlayerEntry.SpeakerEn = TEXT("You");
	PlayerEntry.SpeakerDe = TEXT("Du");
	PlayerEntry.TextEn = Choice.LabelEn;
	PlayerEntry.TextDe = !Choice.LabelDe.IsEmpty() ? Choice.LabelDe : Choice.LabelEn;
	PlayerEntry.bIsPlayerAction = true;
	LogEntries.Add(MoveTemp(PlayerEntry));

	if (Choice.bEndsConversation)
	{
		bOutDeclinedQuest = Choice.bDeclinesQuest;
		bActive = false;
		bOutSceneFinished = true;
		return true;
	}
	const int32 TargetIdx = (Choice.NextLineIndex != INDEX_NONE) ? Choice.NextLineIndex : (CurrentLineIndex + 1);
	if (Scene.Lines.IsValidIndex(TargetIdx))
	{
		CurrentLineIndex = TargetIdx;
		EnterCurrentLine(PostPauseSeconds);
		return true;
	}
	bActive = false;
	bOutSceneFinished = true;
	return true;
}

bool FOutpostConversationStateMachine::SkipToNextChoiceOrEnd(
	float PostPauseSeconds,
	TArray<FName>& OutSkippedLineIds,
	bool& bOutSceneFinished)
{
	bOutSceneFinished = false;
	if (!bActive || bLogOpen || CurrentLineHasChoices())
	{
		return false;
	}
	bWasSkipped = true;

	// Complete current line
	if (const FOutpostConversationLine* Cur = GetCurrentLine(); Cur && !Cur->LineId.IsNone())
	{
		OutSkippedLineIds.Add(Cur->LineId);
	}

	int32 NextIdx = CurrentLineIndex + 1;
	while (NextIdx < Scene.Lines.Num() && Scene.Lines[NextIdx].Choices.IsEmpty())
	{
		const FOutpostConversationLine& Skipped = Scene.Lines[NextIdx];
		FOutpostConversationLogEntry Entry;
		Entry.SpeakerEn = !Skipped.SpeakerNameEn.IsEmpty() ? Skipped.SpeakerNameEn : Skipped.SpeakerId;
		Entry.SpeakerDe = !Skipped.SpeakerNameDe.IsEmpty() ? Skipped.SpeakerNameDe : Entry.SpeakerEn;
		Entry.TextEn = Skipped.TextEn;
		Entry.TextDe = !Skipped.TextDe.IsEmpty() ? Skipped.TextDe : Skipped.TextEn;
		LogEntries.Add(MoveTemp(Entry));
		if (!Skipped.LineId.IsNone())
		{
			OutSkippedLineIds.Add(Skipped.LineId);
		}
		++NextIdx;
	}

	if (NextIdx < Scene.Lines.Num())
	{
		CurrentLineIndex = NextIdx;
		EnterCurrentLine(PostPauseSeconds);
		return true;
	}

	bActive = false;
	bOutSceneFinished = true;
	return true;
}

// ---------------------------------------------------------------------------
// SOutpostConversationWidget (pure Slate)
// ---------------------------------------------------------------------------

class SOutpostConversationWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOutpostConversationWidget)
		: _Owner(nullptr)
	{}
		SLATE_ARGUMENT(UOutpostConversationSubsystem*, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPtr = InArgs._Owner;
		LoadFonts();
		SetVisibility(EVisibility::Collapsed);
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	bool HandleKeyDown(const FKeyEvent& KeyEvent)
	{
		UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsConversationActive())
		{
			return false;
		}
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance()); Menu && Menu->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = KeyEvent.GetKey();
		if (Key == EKeys::Gamepad_Special_Right)
		{
			// Start opens Escape menu
			return false;
		}
		if (KeyEvent.IsRepeat())
		{
			if (Owner->IsLogOpen() && (Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down))
			{
				LogScrollLines = FMath::Max(0, LogScrollLines + ((Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down) ? 1 : -1));
			}
			return true;
		}

		// Controller: A continue/confirm, Y Auto, X Skip, View Log, B close log / exit
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
		{
			Owner->HandleBackOrLeave();
			return true;
		}
		if (Key == EKeys::Gamepad_Special_Left || Key == EKeys::H)
		{
			Owner->HandleToggleLog();
			return true;
		}
		if (Owner->IsLogOpen())
		{
			if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up) { LogScrollLines = FMath::Max(0, LogScrollLines - 1); }
			else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down) { ++LogScrollLines; }
			return true;
		}

		if (Key == EKeys::Gamepad_FaceButton_Top || Key == EKeys::R)
		{
			Owner->HandleToggleAuto();
			return true;
		}
		if (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::X || Key == EKeys::Tab)
		{
			Owner->HandleSkip();
			return true;
		}
		if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up)
		{
			Owner->HandleNavigateChoice(-1);
			return true;
		}
		if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down)
		{
			Owner->HandleNavigateChoice(1);
			return true;
		}
		if (Key == EKeys::E || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			Owner->HandleContinueOrConfirm();
			return true;
		}
		return true;
	}

	bool HandleAnalogInput(const FAnalogInputEvent& AnalogEvent)
	{
		UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsConversationActive()) { return false; }
		if (const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance()); Menu && Menu->IsMenuOpen())
		{
			return false;
		}
		const FKey Key = AnalogEvent.GetKey();
		const float Val = AnalogEvent.GetAnalogValue();
		if (Key == EKeys::Gamepad_LeftY || Key == EKeys::Gamepad_RightY)
		{
			if (FMath::Abs(Val) < 0.55f)
			{
				LastAnalogDirY = 0;
				return true;
			}
			const int32 Dir = (Val > 0.f) ? -1 : 1;
			const double Now = FPlatformTime::Seconds();
			if (Dir != LastAnalogDirY || Now >= NextAnalogRepeatSec)
			{
				LastAnalogDirY = Dir;
				NextAnalogRepeatSec = Now + 0.24;
				const FOutpostConversationStateMachine& SM = Owner->GetStateMachine();
				if (SM.bLogOpen)
				{
					LogScrollLines = FMath::Max(0, LogScrollLines + Dir);
				}
				else if (SM.AreChoicesVisible(Owner->GetConfig().ChoiceRevealDelaySeconds))
				{
					Owner->HandleNavigateChoice(Dir);
				}
			}
			return true;
		}
		return false;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !Owner->IsConversationActive() || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		const FVector2f Pos(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		if (CachedAutoBtn.Contains(Pos)) { Owner->HandleToggleAuto(); return FReply::Handled(); }
		if (CachedSkipBtn.Contains(Pos)) { Owner->HandleSkip(); return FReply::Handled(); }
		if (CachedLogBtn.Contains(Pos)) { Owner->HandleToggleLog(); return FReply::Handled(); }
		if (Owner->IsLogOpen())
		{
			return FReply::Handled();
		}
		for (int32 i = 0; i < CachedChoiceRects.Num(); ++i)
		{
			if (CachedChoiceRects[i].Contains(Pos))
			{
				Owner->HandleSelectChoice(i);
				return FReply::Handled();
			}
		}
		if (!Owner->GetStateMachine().CurrentLineHasChoices())
		{
			Owner->HandleContinueOrConfirm();
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& MouseEvent) override
	{
		UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		if (Owner && Owner->IsLogOpen())
		{
			LogScrollLines = FMath::Max(0, LogScrollLines + (MouseEvent.GetWheelDelta() < 0.f ? 2 : -2));
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		const UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		if (!Owner || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
		{
			return LayerId;
		}
		const FVector2f View(AllottedGeometry.GetLocalSize());
		if (View.X < 64.f || View.Y < 64.f) { return LayerId; }

		const FOutpostConversationUiConfig& Cfg = Owner->GetConfig();
		const float S = FMath::Min(View.X / FMath::Max(1.f, Cfg.ReferenceWidth), View.Y / FMath::Max(1.f, Cfg.ReferenceHeight));
		EnsureFonts(S);
		const FSlateRenderTransform& T = AllottedGeometry.GetAccumulatedRenderTransform();
		const FSlateResourceHandle WhiteHandle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);

		const FLinearColor Shade = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.BottomShade, FLinearColor(0.031f, 0.027f, 0.024f, 0.84f));
		const FLinearColor PanelBg = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.PanelBg, FLinearColor(0.059f, 0.055f, 0.049f, 0.94f));
		const FLinearColor Border = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.Border, FLinearColor(0.435f, 0.400f, 0.345f, 1.f));
		const FLinearColor Ink = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.Ink, FLinearColor(0.941f, 0.902f, 0.808f, 1.f));
		const FLinearColor InkBright = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.InkBright, FLinearColor(1.f, 0.965f, 0.863f, 1.f));
		const FLinearColor Dim = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.Dim, FLinearColor(0.710f, 0.667f, 0.569f, 1.f));
		const FLinearColor Gold = FOutpostConvColorsConfig::ToLinear(Cfg.Colors.Gold, FLinearColor(1.f, 0.776f, 0.361f, 1.f));

		// Brief skip summary pill after skipping a main scene
		if (!Owner->IsConversationActive())
		{
			if (!Owner->GetActiveSkipSummary().IsEmpty())
			{
				const float W = FMath::Min(760.f * S, View.X - 128.f * S);
				const float H = 56.f * S;
				const float X = (View.X - W) * 0.5f;
				const float Y = View.Y * 0.14f;
				Verts.Reset(); Indices.Reset();
				AppendRect(T, X, Y, W, H, PanelBg, 0.92f);
				AppendOutline(T, X, Y, W, H, 1.5f * S, Gold);
				Flush(OutDrawElements, LayerId++, WhiteHandle);
				DrawText(AllottedGeometry, OutDrawElements, LayerId, Owner->GetActiveSkipSummary(), FontBody,
					FVector2f(View.X * 0.5f, Y + H * 0.5f), 0.5f, 0.5f, InkBright);
				return LayerId + 1;
			}
			return LayerId;
		}

		const FOutpostConversationStateMachine& SM = Owner->GetStateMachine();
		const FOutpostConversationLine* Line = SM.GetCurrentLine();
		if (!Line) { return LayerId; }

		const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
		const UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(Owner->GetGameInstance());
		const bool bPad = Menu && Menu->IsUsingGamepad();
		const float SafeX = FMath::Max(64.f * S, (View.X - 1920.f * S) * 0.5f + 64.f * S);
		const float SafeR = View.X - SafeX;
		const float SafeT = 42.f * S;
		const float SafeB = View.Y - 48.f * S;

		// Top-right control bar: Auto (Y/R), Skip (X/Tab), Log (View/H)
		const float BtnH = 40.f * S;
		const float Gap = 12.f * S;
		const float LogW = 138.f * S;
		const float SkipW = 154.f * S;
		const float AutoW = 166.f * S;
		CachedLogBtn = { SafeR - LogW, SafeT, LogW, BtnH };
		CachedSkipBtn = { CachedLogBtn.Left - Gap - SkipW, SafeT, SkipW, BtnH };
		CachedAutoBtn = { CachedSkipBtn.Left - Gap - AutoW, SafeT, AutoW, BtnH };

		// Bottom subtitle strip
		const float StripH = 148.f * S;
		const float StripY = View.Y - StripH;

		// Right-aligned choice stack (key badge on LEFT, label on RIGHT)
		CachedChoiceRects.Reset();
		const bool bShowChoices = SM.AreChoicesVisible(Cfg.ChoiceRevealDelaySeconds);
		const float ChoiceW = FMath::Min(460.f * S, (SafeR - SafeX) * 0.40f);
		const float ChoiceH = 62.f * S;
		const float ChoiceGap = 10.f * S;
		if (bShowChoices)
		{
			const int32 N = Line->Choices.Num();
			float Cy = StripY - 24.f * S - N * ChoiceH - FMath::Max(0, N - 1) * ChoiceGap;
			for (int32 i = 0; i < N; ++i)
			{
				CachedChoiceRects.Add({ SafeR - ChoiceW, Cy, ChoiceW, ChoiceH });
				Cy += ChoiceH + ChoiceGap;
			}
		}

		Verts.Reset();
		Indices.Reset();
		AppendRect(T, 0.f, StripY, View.X, StripH, Shade);
		AppendRect(T, SafeX, StripY, SafeR - SafeX, 1.5f * S, Border, 0.65f);

		// Auto progress indicator bar along top edge of subtitle strip
		if (SM.bAutoAdvance && !SM.CurrentLineHasChoices())
		{
			AppendRect(T, SafeX, StripY, (SafeR - SafeX) * SM.GetAutoProgress01(), 3.f * S, Gold);
		}

		// Top-right buttons
		auto DrawBtnBox = [&](const FConvRect& R, bool bLit)
		{
			AppendRect(T, R.Left, R.Top, R.Width, R.Height, bLit ? FLinearColor(0.20f, 0.16f, 0.08f, 0.94f) : PanelBg);
			AppendOutline(T, R.Left, R.Top, R.Width, R.Height, 1.5f * S, bLit ? Gold : Border);
		};
		DrawBtnBox(CachedAutoBtn, SM.bAutoAdvance);
		DrawBtnBox(CachedSkipBtn, false);
		DrawBtnBox(CachedLogBtn, SM.bLogOpen);

		// Choice cards on right
		for (int32 i = 0; i < CachedChoiceRects.Num(); ++i)
		{
			const FConvRect& R = CachedChoiceRects[i];
			const bool bSel = (i == SM.SelectedChoiceIndex);
			AppendRect(T, R.Left, R.Top, R.Width, R.Height, bSel ? FLinearColor(0.16f, 0.13f, 0.09f, 0.96f) : PanelBg);
			AppendOutline(T, R.Left, R.Top, R.Width, R.Height, bSel ? 2.5f * S : 1.5f * S, bSel ? Gold : Border);
			if (bSel)
			{
				const float KeySz = 34.f * S;
				AppendRect(T, R.Left + 14.f * S, R.Top + (R.Height - KeySz) * 0.5f, KeySz, KeySz, Gold);
			}
		}

		// Log overlay modal
		FConvRect LogRect;
		if (SM.bLogOpen)
		{
			const float Lw = FMath::Min(820.f * S, View.X - 160.f * S);
			const float Lh = FMath::Min(680.f * S, View.Y - 220.f * S);
			LogRect = { (View.X - Lw) * 0.5f, (View.Y - Lh) * 0.5f, Lw, Lh };
			AppendRect(T, 0.f, 0.f, View.X, View.Y, FLinearColor(0.015f, 0.013f, 0.011f, 0.65f));
			AppendRect(T, LogRect.Left, LogRect.Top, LogRect.Width, LogRect.Height, PanelBg);
			AppendOutline(T, LogRect.Left, LogRect.Top, LogRect.Width, LogRect.Height, 2.f * S, Gold);
		}
		Flush(OutDrawElements, LayerId++, WhiteHandle);

		// Top-right button labels
		const FString AutoKey = bPad ? TEXT("Y") : TEXT("R");
		const FString SkipKey = bPad ? TEXT("X") : TEXT("Tab");
		const FString LogKey = bPad ? TEXT("View") : TEXT("H");
		const FString AutoLabel = FString::Printf(TEXT("[%s] %s"), *AutoKey,
			*OutpostConversationRules::GetLocalizedText(SM.bAutoAdvance ? TEXT("AutoOn") : TEXT("AutoOff"), SM.bAutoAdvance ? TEXT("Auto: On") : TEXT("Auto: Off")).ToString());
		const FString SkipLabel = FString::Printf(TEXT("[%s] %s"), *SkipKey,
			*OutpostConversationRules::GetLocalizedText(TEXT("Skip"), TEXT("Skip")).ToString());
		const FString LogLabel = FString::Printf(TEXT("[%s] %s"), *LogKey,
			*OutpostConversationRules::GetLocalizedText(TEXT("Log"), TEXT("Log")).ToString());
		DrawText(AllottedGeometry, OutDrawElements, LayerId, AutoLabel, FontSmall, FVector2f(CachedAutoBtn.Left + CachedAutoBtn.Width * 0.5f, CachedAutoBtn.Top + BtnH * 0.5f), 0.5f, 0.5f, SM.bAutoAdvance ? Gold : Ink);
		DrawText(AllottedGeometry, OutDrawElements, LayerId, SkipLabel, FontSmall, FVector2f(CachedSkipBtn.Left + CachedSkipBtn.Width * 0.5f, CachedSkipBtn.Top + BtnH * 0.5f), 0.5f, 0.5f, Ink);
		DrawText(AllottedGeometry, OutDrawElements, LayerId, LogLabel, FontSmall, FVector2f(CachedLogBtn.Left + CachedLogBtn.Width * 0.5f, CachedLogBtn.Top + BtnH * 0.5f), 0.5f, 0.5f, SM.bLogOpen ? Gold : Ink);

		// Subtitle text
		const FString Speaker = (bGerman && !Line->SpeakerNameDe.IsEmpty()) ? Line->SpeakerNameDe
			: (!Line->SpeakerNameEn.IsEmpty() ? Line->SpeakerNameEn : Line->SpeakerId);
		const FString Body = (bGerman && !Line->TextDe.IsEmpty()) ? Line->TextDe : Line->TextEn;
		DrawText(AllottedGeometry, OutDrawElements, LayerId, Speaker, FontSpeaker, FVector2f(SafeX, StripY + 20.f * S), 0.f, 0.f, Gold);
		DrawText(AllottedGeometry, OutDrawElements, LayerId, Body, FontBody, FVector2f(SafeX, StripY + 58.f * S), 0.f, 0.f, InkBright);

		if (!SM.CurrentLineHasChoices())
		{
			const FString ContKey = bPad ? TEXT("A") : TEXT("E");
			const FString ContTxt = FString::Printf(TEXT("[%s] %s"), *ContKey,
				*OutpostConversationRules::GetLocalizedText(TEXT("ContinueHint"), TEXT("Continue")).ToString());
			DrawText(AllottedGeometry, OutDrawElements, LayerId, ContTxt, FontSmall, FVector2f(SafeR, SafeB), 1.f, 1.f, Dim);
		}

		// Choices text
		for (int32 i = 0; i < CachedChoiceRects.Num() && i < Line->Choices.Num(); ++i)
		{
			const FConvRect& R = CachedChoiceRects[i];
			const FOutpostConversationChoice& Ch = Line->Choices[i];
			const bool bSel = (i == SM.SelectedChoiceIndex);
			if (bSel)
			{
				const FString SelKey = bPad ? TEXT("A") : TEXT("E");
				DrawText(AllottedGeometry, OutDrawElements, LayerId, SelKey, FontSmall,
					FVector2f(R.Left + 14.f * S + 17.f * S, R.Top + R.Height * 0.5f), 0.5f, 0.5f, FLinearColor(0.05f, 0.04f, 0.03f, 1.f));
			}
			const FString ChLabel = (bGerman && !Ch.LabelDe.IsEmpty()) ? Ch.LabelDe : Ch.LabelEn;
			const FString ChSub = (bGerman && !Ch.SubLabelDe.IsEmpty()) ? Ch.SubLabelDe : Ch.SubLabelEn;
			const float Tx = R.Left + 62.f * S;
			if (ChSub.IsEmpty())
			{
				DrawText(AllottedGeometry, OutDrawElements, LayerId, ChLabel, FontBody, FVector2f(Tx, R.Top + R.Height * 0.5f), 0.f, 0.5f, bSel ? InkBright : Ink);
			}
			else
			{
				DrawText(AllottedGeometry, OutDrawElements, LayerId, ChLabel, FontBody, FVector2f(Tx, R.Top + 12.f * S), 0.f, 0.f, bSel ? InkBright : Ink);
				DrawText(AllottedGeometry, OutDrawElements, LayerId, ChSub, FontSmall, FVector2f(Tx, R.Top + 38.f * S), 0.f, 0.f, Gold);
			}
		}

		// Log overlay text
		if (SM.bLogOpen)
		{
			DrawText(AllottedGeometry, OutDrawElements, LayerId,
				OutpostConversationRules::GetLocalizedText(TEXT("LogTitle"), TEXT("Conversation log")).ToString(),
				FontSpeaker, FVector2f(LogRect.Left + 24.f * S, LogRect.Top + 18.f * S), 0.f, 0.f, Gold);
			const int32 MaxVisible = FMath::Max(1, FMath::FloorToInt((LogRect.Height - 90.f * S) / (44.f * S)));
			const int32 StartIdx = FMath::Clamp(LogScrollLines, 0, FMath::Max(0, SM.LogEntries.Num() - MaxVisible));
			float Ly = LogRect.Top + 64.f * S;
			for (int32 i = StartIdx; i < SM.LogEntries.Num() && i < StartIdx + MaxVisible; ++i)
			{
				const FOutpostConversationLogEntry& E = SM.LogEntries[i];
				const FString Sp = bGerman ? E.SpeakerDe : E.SpeakerEn;
				const FString Tx = bGerman ? E.TextDe : E.TextEn;
				DrawText(AllottedGeometry, OutDrawElements, LayerId, FString::Printf(TEXT("%s: %s"), *Sp, *Tx),
					FontSmall, FVector2f(LogRect.Left + 24.f * S, Ly), 0.f, 0.f, E.bIsPlayerAction ? Gold : Ink);
				Ly += 42.f * S;
			}
		}

		return LayerId + 1;
	}

private:
	void LoadFonts()
	{
		const UOutpostConversationSubsystem* Owner = OwnerPtr.Get();
		const FString DisplayRel = Owner ? Owner->GetConfig().DisplayFontFile : TEXT("Fonts/Rokkitt[wght].ttf");
		const FString BodyRel = Owner ? Owner->GetConfig().BodyFontFile : TEXT("Fonts/LibreFranklin[wght].ttf");
		auto MakeComp = [](const FString& Rel) -> TSharedPtr<FStandaloneCompositeFont>
		{
			const FString Full = FPaths::ProjectContentDir() / Rel;
			if (!IFileManager::Get().FileExists(*Full)) { return nullptr; }
			TSharedPtr<FStandaloneCompositeFont> F = MakeShared<FStandaloneCompositeFont>();
			FTypefaceEntry& Entry = F->DefaultTypeface.Fonts.AddDefaulted_GetRef();
			Entry.Name = FName(TEXT("Regular"));
			Entry.Font = FFontData(Full, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			return F;
		};
		DisplayFont = MakeComp(DisplayRel);
		BodyFont = MakeComp(BodyRel);
	}

	void EnsureFonts(float S) const
	{
		const float Q = FMath::RoundToFloat(S * 50.f) / 50.f;
		if (FMath::IsNearlyEqual(CachedScale, Q)) { return; }
		CachedScale = Q;
		auto MakeInfo = [&](const TSharedPtr<FStandaloneCompositeFont>& Font, float Pt) -> FSlateFontInfo
		{
			const int32 SizedPt = FMath::Max(12, FMath::RoundToInt(Pt * Q));
			FSlateFontInfo Info = Font.IsValid() ? FSlateFontInfo(Font, SizedPt) : FCoreStyle::GetDefaultFontStyle("Regular", SizedPt);
			Info.OutlineSettings.OutlineSize = 1;
			Info.OutlineSettings.OutlineColor = FLinearColor(0.02f, 0.02f, 0.02f, 0.85f);
			return Info;
		};
		FontSpeaker = MakeInfo(DisplayFont, 28.f);
		FontBody = MakeInfo(BodyFont, 22.f);
		FontSmall = MakeInfo(BodyFont, 16.f);
	}

	static FColor ToVertCol(const FLinearColor& C, float Alpha = 1.f)
	{
		FLinearColor R = C;
		R.A = FMath::Clamp(C.A * Alpha, 0.f, 1.f);
		return R.ToFColor(true);
	}

	void AppendRect(const FSlateRenderTransform& T, float X, float Y, float W, float H, const FLinearColor& C, float Alpha = 1.f) const
	{
		if (W <= 0.5f || H <= 0.5f) { return; }
		const FColor VC = ToVertCol(C, Alpha);
		const SlateIndex Base = static_cast<SlateIndex>(Verts.Num());
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y), FVector2f::ZeroVector, VC));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y), FVector2f::ZeroVector, VC));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X + W, Y + H), FVector2f::ZeroVector, VC));
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(T, FVector2f(X, Y + H), FVector2f::ZeroVector, VC));
		Indices.Add(Base + 0); Indices.Add(Base + 1); Indices.Add(Base + 2);
		Indices.Add(Base + 0); Indices.Add(Base + 2); Indices.Add(Base + 3);
	}

	void AppendOutline(const FSlateRenderTransform& T, float X, float Y, float W, float H, float Thick, const FLinearColor& C, float Alpha = 1.f) const
	{
		AppendRect(T, X, Y, W, Thick, C, Alpha);
		AppendRect(T, X, Y + H - Thick, W, Thick, C, Alpha);
		AppendRect(T, X, Y + Thick, Thick, H - 2.f * Thick, C, Alpha);
		AppendRect(T, X + W - Thick, Y + Thick, Thick, H - 2.f * Thick, C, Alpha);
	}

	void Flush(FSlateWindowElementList& Out, int32 LayerId, const FSlateResourceHandle& Handle) const
	{
		if (Verts.IsEmpty() || Indices.IsEmpty()) { return; }
		FSlateDrawElement::MakeCustomVerts(Out, LayerId, Handle, Verts, Indices, nullptr, 0, 0, ESlateDrawEffect::None);
	}

	void DrawText(const FGeometry& Geom, FSlateWindowElementList& Out, int32 LayerId, const FString& Text, const FSlateFontInfo& Font,
		FVector2f Pos, float AlignX, float AlignY, const FLinearColor& Col) const
	{
		if (Text.IsEmpty()) { return; }
		const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2f Sz(M->Measure(Text, Font));
		const FVector2f TL(Pos.X - Sz.X * AlignX, Pos.Y - Sz.Y * AlignY);
		FSlateDrawElement::MakeText(Out, LayerId, Geom.ToPaintGeometry(Sz, FSlateLayoutTransform(TL)), Text, Font, ESlateDrawEffect::None, Col);
	}

	TWeakObjectPtr<UOutpostConversationSubsystem> OwnerPtr;
	TSharedPtr<FStandaloneCompositeFont> DisplayFont;
	TSharedPtr<FStandaloneCompositeFont> BodyFont;
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);

	mutable float CachedScale = -1.f;
	mutable FSlateFontInfo FontSpeaker;
	mutable FSlateFontInfo FontBody;
	mutable FSlateFontInfo FontSmall;
	mutable int32 LogScrollLines = 0;
	mutable int32 LastAnalogDirY = 0;
	mutable double NextAnalogRepeatSec = 0.0;

	mutable FConvRect CachedAutoBtn;
	mutable FConvRect CachedSkipBtn;
	mutable FConvRect CachedLogBtn;
	mutable TArray<FConvRect> CachedChoiceRects;
	mutable TArray<FSlateVertex> Verts;
	mutable TArray<SlateIndex> Indices;
};

// ---------------------------------------------------------------------------
// Input processor for I6a
// ---------------------------------------------------------------------------

class FOutpostConversationInputProcessor : public IInputProcessor
{
public:
	explicit FOutpostConversationInputProcessor(UOutpostConversationSubsystem* InOwner) : OwnerPtr(InOwner) {}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& InKeyEvent) override
	{
		if (UOutpostConversationSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostConversationWidget>(W)->HandleKeyDown(InKeyEvent);
			}
		}
		return false;
	}
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& InAnalogEvent) override
	{
		if (UOutpostConversationSubsystem* Owner = OwnerPtr.Get())
		{
			if (TSharedPtr<SWidget> W = Owner->GetFocusWidget())
			{
				return StaticCastSharedPtr<SOutpostConversationWidget>(W)->HandleAnalogInput(InAnalogEvent);
			}
		}
		return false;
	}

private:
	TWeakObjectPtr<UOutpostConversationSubsystem> OwnerPtr;
};

// ---------------------------------------------------------------------------
// UOutpostConversationSubsystem
// ---------------------------------------------------------------------------

UOutpostConversationSubsystem* UOutpostConversationSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContext))
	{
		return GI->GetSubsystem<UOutpostConversationSubsystem>();
	}
	if (const UWorld* World = WorldContext->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UOutpostConversationSubsystem>();
		}
	}
	return nullptr;
}

void UOutpostConversationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Err;
	if (!OutpostConversationRules::LoadConfigFromFile(FPaths::ProjectContentDir() / TEXT("Data/conversation_ui.json"), Config, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost conv ui: %s (using defaults)"), *Err);
	}
	OutpostConversationRules::RegisterLocalization(Config);

	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UOutpostConversationSubsystem::OnWorldBeginTearDown);
	if (FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FOutpostConversationInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 1);
	}
}

void UOutpostConversationSubsystem::Deinitialize()
{
	AbortConversation(TEXT("Deinitialize"));
	RemoveWidget();
	if (WorldTearDownHandle.IsValid())
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
		WorldTearDownHandle.Reset();
	}
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();
	Super::Deinitialize();
}

void UOutpostConversationSubsystem::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		AbortConversation(TEXT("WorldTearDown"));
		RemoveWidget();
	}
}

bool UOutpostConversationSubsystem::IsTickable() const
{
	return !IsTemplate() && GetGameInstance() != nullptr;
}

TStatId UOutpostConversationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOutpostConversationSubsystem, STATGROUP_Tickables);
}

UWorld* UOutpostConversationSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

TSharedPtr<SWidget> UOutpostConversationSubsystem::GetFocusWidget() const
{
	return Widget;
}

void UOutpostConversationSubsystem::EnsureWidgetAttached()
{
	if (Widget.IsValid() || !FSlateApplication::IsInitialized()) { return; }
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	UGameViewportClient* VP = World->GetGameViewport();
	if (!VP) { return; }
	Widget = SNew(SOutpostConversationWidget).Owner(this);
	VP->AddViewportWidgetContent(Widget.ToSharedRef(), 34);
	AttachedViewport = VP;
}

void UOutpostConversationSubsystem::RemoveWidget()
{
	if (!Widget.IsValid()) { return; }
	if (UGameViewportClient* VP = AttachedViewport.Get())
	{
		VP->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	AttachedViewport.Reset();
	Widget.Reset();
}

bool UOutpostConversationSubsystem::StartConversation(const FOutpostConversationScene& Scene)
{
	if (Scene.Lines.IsEmpty()) { return false; }
	if (Machine.bActive)
	{
		AbortConversation(TEXT("Replaced"));
	}

	if (UOutpostInventoryUiSubsystem* Inv = UOutpostInventoryUiSubsystem::Get(GetGameInstance()))
	{
		Inv->CloseAllWindows();
	}
	if (UOutpostQuestUiSubsystem* Q = UOutpostQuestUiSubsystem::Get(GetGameInstance()))
	{
		Q->CloseQuestbook();
	}
	if (UOutpostDroneBenchSubsystem* Bench = UOutpostDroneBenchSubsystem::Get(GetGameInstance()))
	{
		Bench->CloseBench();
	}

	bool StartConversationResult = true;
	ActiveSkipSummary.Empty();
	SkipSummaryRemainingSec = 0.f;
	bSceneHadAnchorActor = Scene.AnchorActor.IsValid();
	Machine.Start(Scene, Config.AutoPostLinePauseSeconds);

	EnsureWidgetAttached();
	if (Widget.IsValid())
	{
		Widget->SetVisibility(EVisibility::Visible);
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PushUiLayer(EOutpostUiLayer::Dialogue);
	}
	ApplyDamageProtectionToLocalPlayer(true);
	OnProtectionChanged.Broadcast(true);
	UpdateSpeakerCamera(false);
	return StartConversationResult;
}

bool UOutpostConversationSubsystem::TrySyncFromDialogChannel(UWorld* World, const FString& OverridePlayerKey)
{
	if (Machine.bActive || !World || !World->IsGameWorld())
	{
		return false;
	}
	UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);
	if (!Dialog)
	{
		return false;
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	const FString PlayerKey = !OverridePlayerKey.IsEmpty()
		? OverridePlayerKey
		: (PC ? UOutpostQuestSubsystem::ResolvePlayerKey(PC) : FString());
	if (PlayerKey.IsEmpty())
	{
		return false;
	}

	FOutpostDialogActiveSubtitle ActiveSub;
	if (!Dialog->GetCurrentSubtitleForPlayer(PlayerKey, ActiveSub) || !ActiveSub.IsActive())
	{
		return false;
	}
	if (ActiveSub.Serial != 0 && ActiveSub.Serial == LastHandledDialogSerial)
	{
		return false;
	}

	// Finding 3 (a736475): Strictly honor SceneMode so SubtitleOnly lines (e.g. H1 chant, H7-04) NEVER lock controls!
	// On network clients, ApplyReplicatedDialog may not replicate SceneMode, so fall back to UOutpostDialogData::FindLineById.
	const UOutpostDialogData* DialogData = UOutpostDialogData::Find(World);
	const FOutpostDialogLineDef* ActiveLineDef = DialogData ? DialogData->FindLineById(ActiveSub.LineId) : nullptr;
	EOutpostDialogSceneMode EffectiveSceneMode = ActiveSub.SceneMode;
	if (ActiveLineDef && World->GetNetMode() == NM_Client)
	{
		EffectiveSceneMode = ActiveLineDef->SceneMode;
	}
	if (EffectiveSceneMode != EOutpostDialogSceneMode::SafeConversation)
	{
		return false;
	}

	// Exclude H9 roof finale lines (H9-07..H9-14): those belong to the live I6c roof ending scene.
	const FString LineIdStr = ActiveSub.LineId.ToString();
	if (LineIdStr.StartsWith(TEXT("H9-07")) || LineIdStr.StartsWith(TEXT("H9-08")) || LineIdStr.StartsWith(TEXT("H9-09"))
		|| LineIdStr.StartsWith(TEXT("H9-10")) || LineIdStr.StartsWith(TEXT("H9-11")) || LineIdStr.StartsWith(TEXT("H9-12"))
		|| LineIdStr.StartsWith(TEXT("H9-13")) || LineIdStr.StartsWith(TEXT("H9-14")))
	{
		return false;
	}

	// Gate strictly to safe-zone SafeConversation, non-radio, non-callout, non-Nest conversations.
	// KO1-4: A line that requires a player choice (such as H2-14 Nod / Shake your head) MUST still appear even during combat!
	const bool bLineHasChoices = ActiveSub.bWaitingForChoice
		|| (ActiveLineDef && !ActiveLineDef->Choices.IsEmpty())
		|| ActiveSub.LineId == FName(TEXT("H2-14"));
	bool bInNest = false;
	bool bInCombat = false;
	if (PC)
	{
		if (const AOutpostHUD* Hud = Cast<AOutpostHUD>(PC->GetHUD()))
		{
			bInNest = (Hud->GetSnapshot().ActiveMapLayer == EOutpostMapLayer::Nest);
		}
		if (const AOutpostCharacter* Player = Cast<AOutpostCharacter>(PC->GetPawn()))
		{
			if (!Player->IsAlive() || Player->GetActorLocation().Z <= -150.f)
			{
				bInNest = true;
			}
			bInCombat = (Player->GetHurtAge() >= 0.f && Player->GetHurtAge() < 4.0f) || Player->GetAttackerCount() > 0;
		}
	}
	if (!OutpostConversationRules::ShouldUseCinematicConversation(
		!bInCombat || bLineHasChoices, bInNest, ActiveSub.bRadio, ActiveSub.bCallout, EffectiveSceneMode == EOutpostDialogSceneMode::SafeConversation))
	{
		return false;
	}

	auto FindSpeakerNpc = [World](const FString& SpeakerName) -> AActor*
	{
		if (SpeakerName.IsEmpty()) { return nullptr; }
		for (TActorIterator<AOutpostNpc> It(World); It; ++It)
		{
			AOutpostNpc* Npc = *It;
			if (!Npc || !Npc->IsAlive()) { continue; }
			if (Npc->GetNpcId().ToString().Equals(SpeakerName, ESearchCase::IgnoreCase)
				|| SpeakerName.Contains(Npc->GetNpcId().ToString(), ESearchCase::IgnoreCase))
			{
				return Npc;
			}
		}
		return nullptr;
	};

	auto MakeConvLine = [&](FName LineId, const FString& Speaker, const FString& TextEn, const FString& TextDe, float DurSec) -> FOutpostConversationLine
	{
		FOutpostConversationLine L;
		L.LineId = LineId;
		L.SpeakerId = Speaker;
		L.SpeakerNameEn = Speaker;
		L.SpeakerNameDe = Speaker;
		L.TextEn = TextEn;
		L.TextDe = TextDe;
		L.VoiceDurationSeconds = DurSec;
		L.SpeakerActor = FindSpeakerNpc(Speaker);
		if (const FOutpostDialogLineDef* Def = DialogData ? DialogData->FindLineById(LineId) : nullptr; Def && !Def->Choices.IsEmpty())
		{
			for (const FOutpostDialogChoiceDef& C : Def->Choices)
			{
				FOutpostConversationChoice Choice;
				Choice.ChoiceTag = C.Id;
				Choice.LabelEn = C.LabelEn;
				Choice.LabelDe = C.LabelDe;
				L.Choices.Add(MoveTemp(Choice));
			}
		}
		else if (LineId == FName(TEXT("H2-14")))
		{
			L.Choices = OutpostConversationRules::BuildH214SpareGestures();
		}
		return L;
	};

	FOutpostConversationScene Scene;
	Scene.SceneId = ActiveSub.LineId;
	Scene.bIsMainStory = true;
	Scene.bAllowEarlyExit = false;
	if (ActiveLineDef)
	{
		Scene.SkipSummaryEn = ActiveLineDef->SkipSummaryEn;
		Scene.SkipSummaryDe = ActiveLineDef->SkipSummaryDe;
	}
	Scene.Lines.Add(MakeConvLine(ActiveSub.LineId, ActiveSub.Speaker, ActiveSub.TextEn, ActiveSub.TextDe, ActiveSub.DurationSeconds));

	TArray<FOutpostDialogLineDef> Pending;
	Dialog->GetPendingQueueForPlayer(PlayerKey, Pending);
	for (const FOutpostDialogLineDef& Def : Pending)
	{
		if (Def.SceneMode != EOutpostDialogSceneMode::SafeConversation || Def.bRadio || Def.bCallout) { break; }
		const FString PendingId = Def.Id.ToString();
		if (PendingId.StartsWith(TEXT("H9-07")) || PendingId.StartsWith(TEXT("H9-08")) || PendingId.StartsWith(TEXT("H9-09"))
			|| PendingId.StartsWith(TEXT("H9-10")) || PendingId.StartsWith(TEXT("H9-11")) || PendingId.StartsWith(TEXT("H9-12"))
			|| PendingId.StartsWith(TEXT("H9-13")) || PendingId.StartsWith(TEXT("H9-14")))
		{
			break;
		}
		Scene.Lines.Add(MakeConvLine(Def.Id, Def.Speaker, Def.TextEn, Def.TextDe, 0.f));
	}

	if (!Scene.Lines.IsEmpty() && Scene.Lines[0].SpeakerActor.IsValid())
	{
		Scene.AnchorActor = Scene.Lines[0].SpeakerActor;
	}

	LastHandledDialogSerial = ActiveSub.Serial;
	bBoundToDialogChannel = true;
	BoundPlayerKey = PlayerKey;
	BoundActiveLineId = ActiveSub.LineId;
	BoundActiveLineSerial = ActiveSub.Serial;
	BoundWorld = World;

	// KO1-4: Do NOT pause the server dialog channel; the server drives all conversation pacing identically in solo and co-op.
	if (!StartConversation(Scene))
	{
		bBoundToDialogChannel = false;
		BoundPlayerKey.Empty();
		BoundActiveLineId = NAME_None;
		BoundActiveLineSerial = 0;
		BoundWorld.Reset();
		return false;
	}
	if (ActiveSub.bWaitingForChoice)
	{
		Machine.LineElapsedSeconds = FMath::Max(Machine.LineElapsedSeconds, Config.ChoiceRevealDelaySeconds);
	}
	return true;
}

void UOutpostConversationSubsystem::ApplyDamageProtectionToLocalPlayer(bool bProtected)
{
	UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
	if (!World || !World->IsGameWorld()) { return; }
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	if (PC)
	{
		if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
		{
			QuestCtrl->RequestSetConversationProtected(bProtected);
			return;
		}
		if (AOutpostCharacter* Player = Cast<AOutpostCharacter>(PC->GetPawn()); Player && Player->HasAuthority())
		{
			Player->SetConversationProtected(bProtected);
		}
	}
}

void UOutpostConversationSubsystem::UpdateSpeakerCamera(bool bInstant)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || !World->IsGameWorld()) { return; }
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC) { return; }

	const FOutpostConversationLine* Line = Machine.GetCurrentLine();
	AActor* Speaker = (Line && Line->SpeakerActor.IsValid()) ? Line->SpeakerActor.Get() : Machine.Scene.AnchorActor.Get();
	if (!Speaker || Speaker == LastFramedSpeaker.Get())
	{
		return;
	}
	LastFramedSpeaker = Speaker;

	if (!PreviousViewTarget.IsValid())
	{
		PreviousViewTarget = PC->GetViewTarget();
	}
	if (!ConversationCamera.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* Cam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
		if (Cam && Cam->GetCameraComponent())
		{
			Cam->GetCameraComponent()->SetFieldOfView(52.f);
			Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		ConversationCamera = Cam;
	}
	if (ACameraActor* Cam = ConversationCamera.Get())
	{
		Cam->SetActorTransform(OutpostConversationRules::ComputeSpeakerCameraTransform(Speaker->GetActorLocation(), Speaker->GetActorRotation()));
		const UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance());
		const bool bStill = bInstant || (Settings && Settings->IsReducedMotionEnabled());
		PC->SetViewTargetWithBlend(Cam, bStill ? 0.f : 0.35f, VTBlend_Cubic);
	}
}

void UOutpostConversationSubsystem::RestorePlayerCamera()
{
	UWorld* World = GetTickableGameObjectWorld();
	if (World && World->IsGameWorld())
	{
		if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
		{
			AActor* Target = PreviousViewTarget.IsValid() ? PreviousViewTarget.Get() : PC->GetPawn();
			if (Target)
			{
				const UOutpostSettings* Settings = UOutpostSettings::Get(GetGameInstance());
				const bool bStill = Settings && Settings->IsReducedMotionEnabled();
				PC->SetViewTargetWithBlend(Target, bStill ? 0.f : 0.25f, VTBlend_Cubic);
			}
		}
	}
	if (ACameraActor* Cam = ConversationCamera.Get())
	{
		Cam->Destroy();
	}
	ConversationCamera.Reset();
	PreviousViewTarget.Reset();
	LastFramedSpeaker.Reset();
}

void UOutpostConversationSubsystem::DispatchCompletedLines(const TArray<FName>& LineIds, bool bSkipped)
{
	UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
	if (bBoundToDialogChannel && World)
	{
		APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
		UOutpostQuestControllerComponent* QuestCtrl = PC ? PC->FindComponentByClass<UOutpostQuestControllerComponent>() : nullptr;
		UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World);

		for (const FName LineId : LineIds)
		{
			if (Dialog && World->GetNetMode() != NM_Client)
			{
				Dialog->SkipCurrentLineForPlayer(BoundPlayerKey, LineId, BoundActiveLineSerial);
			}
			else if (QuestCtrl)
			{
				QuestCtrl->RequestSkipDialog(LineId, BoundActiveLineSerial);
			}
			OnLineCompleted.Broadcast(LineId, bSkipped);
		}
		return;
	}

	for (const FName LineId : LineIds)
	{
		OnLineCompleted.Broadcast(LineId, bSkipped);
	}
}

void UOutpostConversationSubsystem::SyncBoundConversationFromServer(float DeltaTime)
{
	UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
	UOutpostDialogSubsystem* Dialog = World ? UOutpostDialogSubsystem::Find(World) : nullptr;
	if (!World || !Dialog)
	{
		FinishConversationInternal(true, Machine.bWasSkipped);
		return;
	}

	auto IsRoofFinaleLine = [](FName Id) -> bool
	{
		const FString S = Id.ToString();
		return S.StartsWith(TEXT("H9-07")) || S.StartsWith(TEXT("H9-08")) || S.StartsWith(TEXT("H9-09"))
			|| S.StartsWith(TEXT("H9-10")) || S.StartsWith(TEXT("H9-11")) || S.StartsWith(TEXT("H9-12"))
			|| S.StartsWith(TEXT("H9-13")) || S.StartsWith(TEXT("H9-14"));
	};

	const UOutpostDialogData* DialogData = UOutpostDialogData::Find(World);
	auto SyncUiToLine = [&](FName ActiveId, uint32 ActiveSerial, const FString& Speaker, const FString& TextEn, const FString& TextDe, float DurSec, bool bWaitingChoice)
	{
		if (ActiveId != BoundActiveLineId || (ActiveSerial != 0 && ActiveSerial != BoundActiveLineSerial))
		{
			if (!BoundActiveLineId.IsNone())
			{
				OnLineCompleted.Broadcast(BoundActiveLineId, false);
			}
			int32 FoundIdx = INDEX_NONE;
			for (int32 i = 0; i < Machine.Scene.Lines.Num(); ++i)
			{
				if (Machine.Scene.Lines[i].LineId == ActiveId)
				{
					FoundIdx = i;
					break;
				}
			}
			if (FoundIdx == INDEX_NONE)
			{
				FOutpostConversationLine NewLine;
				NewLine.LineId = ActiveId;
				NewLine.SpeakerId = Speaker;
				NewLine.SpeakerNameEn = Speaker;
				NewLine.SpeakerNameDe = Speaker;
				NewLine.TextEn = TextEn;
				NewLine.TextDe = TextDe;
				NewLine.VoiceDurationSeconds = DurSec;
				if (const FOutpostDialogLineDef* Def = DialogData ? DialogData->FindLineById(ActiveId) : nullptr; Def && !Def->Choices.IsEmpty())
				{
					for (const FOutpostDialogChoiceDef& C : Def->Choices)
					{
						FOutpostConversationChoice Choice;
						Choice.ChoiceTag = C.Id;
						Choice.LabelEn = C.LabelEn;
						Choice.LabelDe = C.LabelDe;
						NewLine.Choices.Add(MoveTemp(Choice));
					}
				}
				else if (ActiveId == FName(TEXT("H2-14")))
				{
					NewLine.Choices = OutpostConversationRules::BuildH214SpareGestures();
				}
				FoundIdx = Machine.Scene.Lines.Add(MoveTemp(NewLine));
			}
			Machine.CurrentLineIndex = FoundIdx;
			Machine.SelectedChoiceIndex = 0;
			Machine.LineElapsedSeconds = bWaitingChoice ? Config.ChoiceRevealDelaySeconds : 0.f;
			Machine.CurrentLineDurationSeconds = OutpostConversationRules::ComputeAutoLineDurationSeconds(TextEn, DurSec, Config.AutoPostLinePauseSeconds);
			BoundActiveLineId = ActiveId;
			BoundActiveLineSerial = ActiveSerial;
			if (ActiveSerial != 0)
			{
				LastHandledDialogSerial = ActiveSerial;
			}
			FOutpostConversationLogEntry LogE;
			LogE.SpeakerEn = Speaker;
			LogE.SpeakerDe = Speaker;
			LogE.TextEn = TextEn;
			LogE.TextDe = TextDe;
			Machine.LogEntries.Add(MoveTemp(LogE));
			UpdateSpeakerCamera(false);
		}
		else
		{
			Machine.LineElapsedSeconds += FMath::Max(0.f, DeltaTime);
			if (bWaitingChoice)
			{
				Machine.LineElapsedSeconds = FMath::Max(Machine.LineElapsedSeconds, Config.ChoiceRevealDelaySeconds);
			}
		}
	};

	if (World->GetNetMode() != NM_Client)
	{
		// Authority / Standalone: UOutpostDialogSubsystem is the single authoritative clock.
		// In headless automation tests that tick Conv->Tick() without ticking World, forward DeltaTime to Dialog->TickForAutomation().
		if (GIsAutomationTesting && DeltaTime > 0.f && Dialog->GetLastRealTickFrame() != GFrameCounter)
		{
			Dialog->TickForAutomation(DeltaTime);
		}

		FOutpostDialogConversationSnapshot Snap;
		Dialog->GetConversationSnapshotForPlayer(BoundPlayerKey, Snap);
		Machine.bAutoAdvance = Snap.bAutoAdvance;
		Machine.bLogOpen = Snap.bLogOpenPaused;

		if (!Snap.bInConversation || !Snap.bIsSafeScene || IsRoofFinaleLine(Snap.ActiveLine.LineId))
		{
			if (!BoundActiveLineId.IsNone())
			{
				OnLineCompleted.Broadcast(BoundActiveLineId, Machine.bWasSkipped);
			}
			if (!Snap.LastSkipSummaryEn.IsEmpty() && Machine.Scene.SkipSummaryEn.IsEmpty())
			{
				Machine.Scene.SkipSummaryEn = Snap.LastSkipSummaryEn;
			}
			if (!Snap.LastSkipSummaryDe.IsEmpty() && Machine.Scene.SkipSummaryDe.IsEmpty())
			{
				Machine.Scene.SkipSummaryDe = Snap.LastSkipSummaryDe;
			}
			FinishConversationInternal(true, Machine.bWasSkipped);
			return;
		}

		if (!Snap.ActiveLine.LineId.IsNone())
		{
			SyncUiToLine(
				Snap.ActiveLine.LineId,
				Snap.ActiveLine.Serial,
				Snap.ActiveLine.Speaker,
				Snap.ActiveLine.TextEn,
				Snap.ActiveLine.TextDe,
				Snap.ActiveLine.DurationSeconds,
				Snap.bWaitingForChoice);
		}
		return;
	}

	// Network Client: mirror the server's replicated personal dialog state (never auto-advance or send timer-driven skips).
	FName ServerLineId = NAME_None;
	uint32 ServerSerial = 0;
	FString ServerSpeaker;
	FString ServerTextEn;
	FString ServerTextDe;
	float ServerDur = 0.f;
	bool bServerWaitingChoice = false;
	bool bServerSafe = false;

	if (const AOutpostQuestState* QuestState = AOutpostQuestState::Find(World))
	{
		if (const FOutpostReplicatedQuestSummary* MySummary = QuestState->FindPlayerSummary(BoundPlayerKey))
		{
			const FOutpostReplicatedDialogState& Rep = MySummary->ActiveDialog;
			if (!Rep.LineId.IsNone() && Rep.Serial != 0)
			{
				ServerLineId = Rep.LineId;
				ServerSerial = Rep.Serial;
				ServerSpeaker = Rep.Speaker;
				ServerTextEn = Rep.TextEn;
				ServerTextDe = Rep.TextDe;
				ServerDur = Rep.DurationSeconds;
				bServerWaitingChoice = Rep.bWaitingForChoice;
				bServerSafe = Rep.bIsSafeConversation;
				if (!bServerSafe && DialogData)
				{
					if (const FOutpostDialogLineDef* Def = DialogData->FindLineById(ServerLineId))
					{
						bServerSafe = (Def->SceneMode == EOutpostDialogSceneMode::SafeConversation);
					}
				}
			}
		}
	}
	if (ServerLineId.IsNone())
	{
		FOutpostDialogActiveSubtitle ActiveSub;
		if (Dialog->GetCurrentSubtitleForPlayer(BoundPlayerKey, ActiveSub) && ActiveSub.IsActive() && !ActiveSub.bCallout)
		{
			ServerLineId = ActiveSub.LineId;
			ServerSerial = ActiveSub.Serial;
			ServerSpeaker = ActiveSub.Speaker;
			ServerTextEn = ActiveSub.TextEn;
			ServerTextDe = ActiveSub.TextDe;
			ServerDur = ActiveSub.DurationSeconds;
			bServerWaitingChoice = ActiveSub.bWaitingForChoice;
			bServerSafe = (ActiveSub.SceneMode == EOutpostDialogSceneMode::SafeConversation);
			if (!bServerSafe && DialogData)
			{
				if (const FOutpostDialogLineDef* Def = DialogData->FindLineById(ServerLineId))
				{
					bServerSafe = (Def->SceneMode == EOutpostDialogSceneMode::SafeConversation);
				}
			}
		}
	}

	if (ServerLineId.IsNone() || !bServerSafe || IsRoofFinaleLine(ServerLineId))
	{
		if (!BoundActiveLineId.IsNone())
		{
			OnLineCompleted.Broadcast(BoundActiveLineId, Machine.bWasSkipped);
		}
		FinishConversationInternal(true, Machine.bWasSkipped);
		return;
	}

	SyncUiToLine(ServerLineId, ServerSerial, ServerSpeaker, ServerTextEn, ServerTextDe, ServerDur, bServerWaitingChoice);
}

void UOutpostConversationSubsystem::FinishConversationInternal(bool bCompletedNormally, bool bWasSkipped)
{
	const FName FinishedSceneId = Machine.Scene.SceneId;
	const bool bGerman = UOutpostDialogSubsystem::GetActiveLanguageCode().StartsWith(TEXT("de"));
	if (bWasSkipped && bCompletedNormally)
	{
		const FString Sum = (bGerman && !Machine.Scene.SkipSummaryDe.IsEmpty()) ? Machine.Scene.SkipSummaryDe : Machine.Scene.SkipSummaryEn;
		if (!Sum.IsEmpty())
		{
			ActiveSkipSummary = Sum;
			SkipSummaryRemainingSec = Config.SkipSummaryDurationSeconds;
		}
	}

	if (bBoundToDialogChannel)
	{
		if (Machine.bLogOpen)
		{
			NotifyServerDialogLogOpen(false);
		}
		bBoundToDialogChannel = false;
		BoundPlayerKey.Empty();
		BoundActiveLineId = NAME_None;
		BoundActiveLineSerial = 0;
		BoundWorld.Reset();
	}
	bSceneHadAnchorActor = false;

	Machine.Reset();
	RestorePlayerCamera();

	if (Widget.IsValid())
	{
		Widget->SetVisibility(ActiveSkipSummary.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	}
	if (UOutpostMenuSubsystem* Menu = UOutpostMenuSubsystem::Get(GetGameInstance()))
	{
		Menu->PopUiLayer(EOutpostUiLayer::Dialogue);
	}
	ApplyDamageProtectionToLocalPlayer(false);
	OnProtectionChanged.Broadcast(false);
	if (!FinishedSceneId.IsNone())
	{
		OnConversationFinished.Broadcast(FinishedSceneId, bCompletedNormally, bWasSkipped);
	}
}

void UOutpostConversationSubsystem::AbortConversation(const FString& Reason)
{
	if (!Machine.bActive)
	{
		RestorePlayerCamera();
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("outpost conv ui: aborting scene '%s' (%s)"), *Machine.Scene.SceneId.ToString(), *Reason);
	FinishConversationInternal(false, false);
}

void UOutpostConversationSubsystem::HandleContinueOrConfirm()
{
	if (!Machine.bActive || Machine.bLogOpen) { return; }
	if (Machine.CurrentLineHasChoices())
	{
		if (Machine.AreChoicesVisible(Config.ChoiceRevealDelaySeconds))
		{
			HandleSelectChoice(Machine.SelectedChoiceIndex);
		}
		return;
	}
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (bBoundToDialogChannel)
	{
		UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
			{
				Dialog->AdvanceLineForPlayer(BoundPlayerKey, BoundActiveLineId, BoundActiveLineSerial);
				SyncBoundConversationFromServer(0.f);
			}
		}
		else if (World)
		{
			if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
			{
				if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
				{
					QuestCtrl->RequestAdvanceDialog(BoundActiveLineId, BoundActiveLineSerial);
				}
			}
		}
		return;
	}
	TArray<FName> Done;
	bool bFinished = false;
	if (Machine.AdvanceLine(Config.AutoPostLinePauseSeconds, Done, bFinished))
	{
		DispatchCompletedLines(Done, false);
		if (bFinished) { FinishConversationInternal(true, Machine.bWasSkipped); }
		else { UpdateSpeakerCamera(false); }
	}
}

void UOutpostConversationSubsystem::HandleSelectChoice(int32 ChoiceIndex)
{
	if (!Machine.bActive || Machine.bLogOpen) { return; }
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (bBoundToDialogChannel)
	{
		const FOutpostConversationLine* CurLine = Machine.GetCurrentLine();
		if (!CurLine || !CurLine->Choices.IsValidIndex(ChoiceIndex))
		{
			return;
		}
		const FName SceneId = Machine.Scene.SceneId;
		const FName LineId = CurLine->LineId;
		const FName Tag = CurLine->Choices[ChoiceIndex].ChoiceTag;
		UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
			{
				if (Dialog->SelectDialogChoiceForPlayer(BoundPlayerKey, ChoiceIndex))
				{
					OnChoiceSelected.Broadcast(SceneId, LineId, Tag);
					SyncBoundConversationFromServer(0.f);
				}
			}
		}
		else if (World)
		{
			if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
			{
				if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
				{
					QuestCtrl->RequestSelectDialogChoice(ChoiceIndex);
					OnChoiceSelected.Broadcast(SceneId, LineId, Tag);
				}
			}
		}
		return;
	}
	FName Tag, LineId;
	bool bFinished = false, bDeclined = false;
	const FName SceneId = Machine.Scene.SceneId;
	if (Machine.SelectChoice(ChoiceIndex, Config.AutoPostLinePauseSeconds, Tag, LineId, bFinished, bDeclined))
	{
		if (!LineId.IsNone())
		{
			DispatchCompletedLines({ LineId }, false);
		}
		OnChoiceSelected.Broadcast(SceneId, LineId, Tag);
		if (bFinished) { FinishConversationInternal(!bDeclined, Machine.bWasSkipped); }
		else { UpdateSpeakerCamera(false); }
	}
}

void UOutpostConversationSubsystem::HandleNavigateChoice(int32 Delta)
{
	const FOutpostConversationLine* Line = Machine.GetCurrentLine();
	if (!Line || Line->Choices.IsEmpty()) { return; }
	const int32 N = Line->Choices.Num();
	Machine.SelectedChoiceIndex = (Machine.SelectedChoiceIndex + Delta + N) % N;
}

void UOutpostConversationSubsystem::HandleToggleAuto()
{
	if (!Machine.bActive) { return; }
	Machine.bAutoAdvance = !Machine.bAutoAdvance;
	Machine.LineElapsedSeconds = 0.f;
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (bBoundToDialogChannel)
	{
		UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
			{
				Dialog->SetAutoAdvanceForPlayer(BoundPlayerKey, Machine.bAutoAdvance);
			}
		}
		else if (World)
		{
			if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
			{
				if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
				{
					QuestCtrl->RequestSetDialogAuto(Machine.bAutoAdvance);
				}
			}
		}
	}
}

void UOutpostConversationSubsystem::HandleSkip()
{
	if (!Machine.bActive || Machine.bLogOpen || Machine.CurrentLineHasChoices()) { return; }
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	if (bBoundToDialogChannel)
	{
		Machine.bWasSkipped = true;
		UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
			{
				FString SumEn, SumDe;
				Dialog->SkipToNextChoiceOrEndForPlayer(BoundPlayerKey, &SumEn, &SumDe);
				if (!SumEn.IsEmpty() && Machine.Scene.SkipSummaryEn.IsEmpty()) { Machine.Scene.SkipSummaryEn = SumEn; }
				if (!SumDe.IsEmpty() && Machine.Scene.SkipSummaryDe.IsEmpty()) { Machine.Scene.SkipSummaryDe = SumDe; }
				SyncBoundConversationFromServer(0.f);
			}
		}
		else if (World)
		{
			if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
			{
				if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
				{
					QuestCtrl->RequestSkipConversation();
				}
			}
		}
		return;
	}
	TArray<FName> Skipped;
	bool bFinished = false;
	if (Machine.SkipToNextChoiceOrEnd(Config.AutoPostLinePauseSeconds, Skipped, bFinished))
	{
		DispatchCompletedLines(Skipped, true);
		if (bFinished) { FinishConversationInternal(true, true); }
		else { UpdateSpeakerCamera(false); }
	}
}

void UOutpostConversationSubsystem::NotifyServerDialogLogOpen(bool bOpen)
{
	if (!bBoundToDialogChannel)
	{
		return;
	}
	UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
	if (World && World->GetNetMode() != NM_Client)
	{
		if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
		{
			Dialog->SetConversationLogOpenForPlayer(BoundPlayerKey, bOpen);
		}
	}
	else if (World)
	{
		if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
		{
			if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
			{
				QuestCtrl->RequestSetDialogLogOpen(bOpen);
			}
		}
	}
}

void UOutpostConversationSubsystem::HandleToggleLog()
{
	if (!Machine.bActive) { return; }
	Machine.bLogOpen = !Machine.bLogOpen;
	UOutpostAudio::PlayUi(this, FName(TEXT("ui_click")));
	NotifyServerDialogLogOpen(Machine.bLogOpen);
}

void UOutpostConversationSubsystem::HandleBackOrLeave()
{
	if (!Machine.bActive) { return; }
	if (Machine.bLogOpen)
	{
		Machine.bLogOpen = false;
		NotifyServerDialogLogOpen(false);
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_back")));
		return;
	}
	if (Machine.Scene.bAllowEarlyExit)
	{
		UOutpostAudio::PlayUi(this, FName(TEXT("ui_back")));
		if (bBoundToDialogChannel)
		{
			UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld();
			if (World && World->GetNetMode() != NM_Client)
			{
				if (UOutpostDialogSubsystem* Dialog = UOutpostDialogSubsystem::Find(World))
				{
					Dialog->EndConversationCleanlyForPlayer(BoundPlayerKey, FName(TEXT("player_exit")));
				}
			}
			else if (World)
			{
				if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)
				{
					if (UOutpostQuestControllerComponent* QuestCtrl = PC->FindComponentByClass<UOutpostQuestControllerComponent>())
					{
						QuestCtrl->RequestEndConversation();
					}
				}
			}
		}
		FinishConversationInternal(false, false);
	}
}

void UOutpostConversationSubsystem::Tick(float DeltaTime)
{
	if (SkipSummaryRemainingSec > 0.f)
	{
		SkipSummaryRemainingSec = FMath::Max(0.f, SkipSummaryRemainingSec - DeltaTime);
		if (SkipSummaryRemainingSec <= 0.f)
		{
			ActiveSkipSummary.Empty();
			if (!Machine.bActive && Widget.IsValid())
			{
				Widget->SetVisibility(EVisibility::Collapsed);
			}
		}
	}

	if (!Machine.bActive)
	{
		if (UWorld* World = GetTickableGameObjectWorld(); World && World->IsGameWorld())
		{
			TrySyncFromDialogChannel(World);
		}
		return;
	}

	// Fail-safe abort guards: disconnect, player death, dead/destroyed speaker or anchor, walking away
	if (const UOutpostSessionSubsystem* Session = UOutpostSessionSubsystem::Find(GetGameInstance()))
	{
		const EOutpostSessionState St = Session->GetState();
		if (St == EOutpostSessionState::Reconnecting || St == EOutpostSessionState::ReconnectTimedOut)
		{
			AbortConversation(TEXT("Disconnected"));
			return;
		}
	}

	// Abort cleanly if the anchor actor or active speaker died or vanished mid-conversation (finding #7).
	auto IsActorDeadOrGone = [](const TWeakObjectPtr<AActor>& WeakActor, bool bExpectedValid) -> bool
	{
		if (!WeakActor.IsValid())
		{
			return bExpectedValid;
		}
		AActor* Actor = WeakActor.Get();
		if (Actor->IsActorBeingDestroyed())
		{
			return true;
		}
		if (const AOutpostNpc* Npc = Cast<AOutpostNpc>(Actor); Npc && !Npc->IsAlive())
		{
			return true;
		}
		if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Actor); Char && !Char->IsAlive())
		{
			return true;
		}
		return false;
	};
	if (IsActorDeadOrGone(Machine.Scene.AnchorActor, bSceneHadAnchorActor))
	{
		AbortConversation(TEXT("AnchorSpeakerDeadOrGone"));
		return;
	}
	if (const FOutpostConversationLine* CurLine = Machine.GetCurrentLine())
	{
		if (IsActorDeadOrGone(CurLine->SpeakerActor, false))
		{
			AbortConversation(TEXT("ActiveSpeakerDeadOrGone"));
			return;
		}
	}

	if (UWorld* World = BoundWorld.IsValid() ? BoundWorld.Get() : GetTickableGameObjectWorld(); World && World->IsGameWorld())
	{
		if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World))
		{
			if (const AOutpostCharacter* Player = Cast<AOutpostCharacter>(PC->GetPawn()))
			{
				if (!Player->IsAlive())
				{
					AbortConversation(TEXT("PlayerDowned"));
					return;
				}
				if (AActor* Anchor = Machine.Scene.AnchorActor.Get())
				{
					if (FVector::Dist2D(Player->GetActorLocation(), Anchor->GetActorLocation()) > Config.MaxSpeakerDistanceCm)
					{
						AbortConversation(TEXT("WalkedAway"));
						return;
					}
				}
			}
		}
	}

	if (bBoundToDialogChannel)
	{
		SyncBoundConversationFromServer(DeltaTime);
		return;
	}

	TArray<FName> Done;
	bool bFinished = false;
	if (Machine.Tick(DeltaTime, Config.AutoPostLinePauseSeconds, Done, bFinished))
	{
		DispatchCompletedLines(Done, false);
		if (bFinished) { FinishConversationInternal(true, Machine.bWasSkipped); }
		else { UpdateSpeakerCamera(false); }
	}
}
